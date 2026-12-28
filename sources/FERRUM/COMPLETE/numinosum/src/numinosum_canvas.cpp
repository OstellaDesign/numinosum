#include "numinosum_canvas.h"
#include "sculpture_shaders.h"
#include "armistice/armistice_theme.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>

using V = QVector3D;

NuminosumCanvas::NuminosumCanvas(QWidget* parent):QOpenGLWidget(parent) {
    setMinimumSize(320,300);
    navigator=new QWidget(this);
    navigator->setAttribute(Qt::WA_TransparentForMouseEvents);
    navigator->setStyleSheet("background:transparent;");
    navigator->setFixedSize(162,180);
    navigator->installEventFilter(this);
    navigator->hide();
    setFocusPolicy(Qt::StrongFocus);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer,&QTimer::timeout,this,[this]{
        const float dt=std::min(.06f,float(clock.restart())*.001f);
        if(frozen)return;
        if(finish.animate && finish.emission){finish.seconds+=dt;update();}
        if(!isVisible() || !live.field) return;
        if(dragNeedsFrame){
            dragNeedsFrame=false;
            if(navigator->isVisible()) navigator->update();
            update();
        }
        if(breathing) {
            phase=std::fmod(phase+dt*.76f,6.2831853f);
            update();
        }
        if(running || !keys.empty()) tick(dt);
    });
    clock.start();
    timer.start(16);
}
NuminosumCanvas::~NuminosumCanvas() {
    if(context()) disconnect(context(),nullptr,this,nullptr);
    cleanup();
}
void NuminosumCanvas::cleanup() {
    if(!context() || (!screen && !dots)) return;
    makeCurrent();
    for(auto c:{&live,&reference}) {
        if(c->texture) glDeleteTextures(1,&c->texture);
        c->texture=0;
        c->xyz.destroy();
        c->rgb.destroy();
        c->dirty=true;
    }
    hdr.reset(); film.reset(); post.reset();
    screen.reset();
    dots.reset();
    vao.destroy();
    doneCurrent();
}
void NuminosumCanvas::initializeGL() {
    initializeOpenGLFunctions();
    connect(context(),&QOpenGLContext::aboutToBeDestroyed,this,&NuminosumCanvas::cleanup,Qt::DirectConnection);
    error.clear();
    auto program=[this](const char* vertex,const char* fragment) {
        auto p=std::make_unique<QOpenGLShaderProgram>();
        if(!p->addShaderFromSourceCode(QOpenGLShader::Vertex,vertex) ||
           !p->addShaderFromSourceCode(QOpenGLShader::Fragment,fragment) || !p->link())
            error+=p->log();
        return p;
    };
    screen=program(sculpture::screen,sculpture::fragment);
    post=program(sculpture::screen,sculpture::optics);
    dots=program(sculpture::vertex,sculpture::particle);
    if(!vao.create()) error+="OpenGL vertex array unavailable.";
    if(!error.isEmpty()) emit failed(error);
}

void NuminosumCanvas::setData(numinosum::Buffer pts,numinosum::Buffer colors,numinosum::Volume field) {
    live.dirty=true;
    live.points=std::move(pts);
    live.colors=std::move(colors);
    live.field=std::move(field);
    if(!live.field || !live.points || !live.colors || live.points->empty() ||
        live.points->size()!=live.colors->size()) live.field.reset();
    if(live.field && mode==Witness) index=std::fmod(index,live.points->size()/3.);
    updateNavigator();
    update();
}
void NuminosumCanvas::pin(bool on) {
    reference.points=on?live.points:nullptr;
    reference.colors=on?live.colors:nullptr;
    reference.field=on?live.field:nullptr;
    reference.style=breathing?live.style:finish;
    reference.style.animate=false;
    reference.dirty=true;
    seam=.5f;
    update();
}
void NuminosumCanvas::upload(Cloud& c) {
    c.dirty=false;
    if(!c.texture) glGenTextures(1,&c.texture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_3D,c.texture);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    for(auto a:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
        glTexParameteri(GL_TEXTURE_3D,a,GL_CLAMP_TO_EDGE);
    int n=c.field->side;
    glTexImage3D(GL_TEXTURE_3D,0,GL_R16F,n,n,n,0,GL_RED,GL_FLOAT,c.field->density.data());
    glActiveTexture(GL_TEXTURE0);
    auto buffer=[](QOpenGLBuffer& v,const numinosum::Buffer& b){
        if(!v.isCreated()) v.create();
        v.bind();
        v.allocate(b->data(),int(b->size()*sizeof(float)));
        v.release();
    };
    buffer(c.xyz,c.points);
    buffer(c.rgb,c.colors);
}
// The field of view spans the shorter side, so a tall canvas widens the view
// instead of cropping the sculpture at its edges.
static float lensFor(float fov,QSize s){
    return std::tan(qDegreesToRadians(.5f*fov))*std::max(1.f,float(s.height())/std::max(s.width(),1));
}
float NuminosumCanvas::lensValue()const{return lensFor(fov,size());}
void NuminosumCanvas::render(Cloud& c,int left,int w) {
    const float lens=lensFor(fov,frame);
    if(!c.field || w<1) return;
    if(c.dirty) upload(c);
    const int W=frame.width(),H=frame.height();
    const float scale=tile?std::clamp(H/960.f,.5f,4.5f):float(devicePixelRatioF());
    const auto &s=c.style;
    const bool particles=s.material==0 || s.material==4;
    float sampleGain=1.f;
    const V f=forward(), r=right(), up=V::crossProduct(r,f);
    auto common=[&](QOpenGLShaderProgram& p){
        p.setUniformValue("front",f);
        p.setUniformValue("rightDir",r);
        p.setUniformValue("upDir",up);
        p.setUniformValue("eye",position());
        p.setUniformValue("aspect",float(W)/H);
        p.setUniformValue("cut",s.cut);
        p.setUniformValue("lens",lens);
        p.setUniformValue("cuts",V(s.cutX,s.cutY,s.cutZ));
        p.setUniformValue("palette",s.palette);
        p.setUniformValue("low",s.low);
        p.setUniformValue("high",s.high);
    };
    if(tile)glScissor(0,0,area.width(),area.height());else glScissor(left,0,w,H);
    if(particles) {
        if(!hdr || hdr->size()!=area){
            QOpenGLFramebufferObjectFormat format;
            format.setInternalTextureFormat(GL_RGBA16F);
            hdr=std::make_unique<QOpenGLFramebufferObject>(area,format);
        }
        if(!hdr->isValid() || !hdr->bind()){
            error="Floating-point particle buffer unavailable.";
            emit failed(error);
            return;
        }
        glClearColor(0,0,0,0);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE);
        glEnable(GL_PROGRAM_POINT_SIZE);
        dots->bind();
        common(*dots);
        const auto &o=c.field->center;
        dots->setUniformValue("center",V(float(o[0]),float(o[1]),float(o[2])));
        dots->setUniformValue("radius",float(c.field->radius));
        const float grain=s.grain*scale;
        const int count=int(c.points->size()/3);
        const int trails=s.emission?s.trails:1;
        // The whole scene remains in the buffers for picking, plots and print.
        // Bound live sprite work across trails and both panes of Compare.
        const float viewportBudget=comparing()?375000.f:750000.f;
        const float grainWeight=std::clamp(grain/3.25f,1.f,3.f);
        const int stride=tile?1:std::clamp(int(std::ceil(count*trails*grainWeight/viewportBudget)),1,128);
        const int drawn=(count+stride-1)/stride;
        const int strideBytes=int(3*sizeof(float))*stride;
        sampleGain=float(count)/drawn;
        dots->setUniformValue("grain",grain);
        dots->setUniformValue("count",float(count));
        dots->setUniformValue("sampleStep",float(stride));
        dots->setUniformValue("emission",s.emission);
        dots->setUniformValue("streams",float(s.streams));
        dots->setUniformValue("seconds",s.seconds);
        dots->setUniformValue("life",s.life);
        dots->setUniformValue("gravity",s.gravity);
        dots->setUniformValue("wind",s.wind);
        dots->setUniformValue("friction",s.friction);
        dots->setUniformValue("pull",s.pull);
        dots->setUniformValue("turbulence",s.turbulence);
        c.xyz.bind(); dots->enableAttributeArray(0); dots->setAttributeBuffer(0,GL_FLOAT,0,3,strideBytes);
        c.rgb.bind(); dots->enableAttributeArray(1); dots->setAttributeBuffer(1,GL_FLOAT,0,3,strideBytes);
        for(int j=0;j<trails;++j){
            dots->setUniformValue("trail",.017f*j);
            glDrawArrays(GL_POINTS,0,drawn);
        }
        dots->disableAttributeArray(0);
        dots->disableAttributeArray(1);
        c.rgb.release();
        dots->release();
        glDisable(GL_BLEND);
        film->bind();
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,particles?hdr->texture():0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_3D,c.texture);
    screen->bind();
    common(*screen);
    screen->setUniformValue("sparks",0);
    screen->setUniformValue("volume",1);
    screen->setUniformValue("material",s.material);
    screen->setUniformValue("rough",s.rough);
    screen->setUniformValue("kicker",s.fill);
    screen->setUniformValue("scatter",s.scatter);
    screen->setUniformValue("cell",2.f/c.field->side);
    screen->setUniformValue("lightAngle",qDegreesToRadians(s.light));
    screen->setUniformValue("exposure",s.exposure);
    screen->setUniformValue("threshold",s.threshold);
    // The cloud is sized by the shorter side, so its exposure is too.
    const float side=float(std::min(W,H));
    screen->setUniformValue("gain",sampleGain*std::clamp(side*side/(scale*scale)/float(c.points->size()),.10f,2.4f));
    glDrawArrays(GL_TRIANGLES,0,3);
    screen->release();
    glBindFramebuffer(GL_FRAMEBUFFER,tile?tile:defaultFramebufferObject());
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,film->texture());
    post->bind();
    post->setUniformValue("film",0);
    post->setUniformValue("bloom",s.bloom);
    post->setUniformValue("aperture",s.aperture);
    post->setUniformValue("focus",s.focus);
    post->setUniformValue("scale",scale);
    QVector2D marker(-500,-500);
    if(!tile && &c==&live && showSelection && selected>=0){
        V rel=sample(selected)-position(); float z=V::dotProduct(rel,f);
        if(z>.008f)marker={W*.5f+H*.5f*V::dotProduct(rel,r)/lens/z,H*.5f*(1+V::dotProduct(rel,up)/lens/z)};
    }
    post->setUniformValue("marker",marker);
    glDrawArrays(GL_TRIANGLES,0,3);
    post->release();
    glActiveTexture(GL_TEXTURE0);
}
void NuminosumCanvas::paintGL() {
    if(!tile){frame=area=QSize(qRound(width()*devicePixelRatioF()),qRound(height()*devicePixelRatioF()));offset={};}
    const int W=frame.width(),H=frame.height();
    glViewport(-offset.x(),-offset.y(),W,H);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glClearColor(.025f,.02f,.045f,1);
    glClear(GL_COLOR_BUFFER_BIT);
    if(!ready() || W<1 || H<1) return;
    if(!film || film->size()!=area)film=std::make_unique<QOpenGLFramebufferObject>(area);
    if(!film->isValid())return;
    vao.bind();
    glEnable(GL_SCISSOR_TEST);
    live.style=finish;
    if(breathing) {
        const float pulse=std::sin(phase);
        live.style.threshold*=1.f+.36f*pulse;
        live.style.grain*=1.f+.24f*pulse;
        live.style.exposure*=1.f+.19f*pulse;
    }
    const int x=comparing() && !tile?int(W*seam):0;
    film->bind();
    if(tile){
        glDisable(GL_SCISSOR_TEST);
        glClearColor(.025f,.02f,.045f,0);glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);
    }
    if(x) render(reference,0,x);
    film->bind();
    render(live,x,W-x);
    if(x) {
        glScissor(x-1,0,2,H);
        glClearColor(.92f,.85f,.65f,1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
    vao.release();
}

V NuminosumCanvas::forward() const {
    float a=qDegreesToRadians(yaw),b=qDegreesToRadians(pitch);
    return {std::sin(a)*std::cos(b),std::sin(b),-std::cos(a)*std::cos(b)};
}
V NuminosumCanvas::right() const { return V::crossProduct(forward(),{0,1,0}).normalized(); }
V NuminosumCanvas::position() const { return mode==Orbit ? target-distance*forward() : eye; }

V NuminosumCanvas::sample(int i) const {
    const auto& p=*live.points;
    int j=(i%int(p.size()/3))*3;
    const auto &c=live.field->center;
    return V(float(p[j]-c[0]),float(p[j+1]-c[1]),float(p[j+2]-c[2]))/float(live.field->radius);
}

void NuminosumCanvas::setAutoRotate(bool on) {
    if(on==running) return;
    running=on;
    emit autoRotateChanged(on);
}
void NuminosumCanvas::setAngles(float a,float b) {
    yaw=a;
    pitch=std::clamp(b,-89.8f,89.8f);
}

void NuminosumCanvas::look(float a,float b) {
    setAngles(a,b);
    if(navigator->isVisible()) navigator->update();
    update();
}
void NuminosumCanvas::resetCamera() {
    target={};
    distance=3.4f;
    look(-33,-19);
    setMotion(Orbit);
    setAutoRotate(false);
}
void NuminosumCanvas::setMotion(int m) {
    keys.clear();
    eye=position();
    mode=m;
    if(m==Descent) {
        origin=eye;
        end=target;
        progress=0;
    }
    if(m==Witness) index=0;
    if(m==Orbit) target={};
    setAutoRotate(m==Descent || m==Witness);
    emit motionChanged(m);
    updateNavigator();
    setFocus();
    update();
}
void NuminosumCanvas::dive(QPointF pt,bool pick) {
    const float lens=lensValue();
    V r=right(),f=forward(),up=V::crossProduct(r,f);
    V ray=(f+lens*(r*float((2*pt.x()-width())/height())+
                    up*float(1.-2*pt.y()/height()))).normalized();
    V from=position(),goal=target;
    float best=1.e9f;int point=-1;
    // Pick the first visible lobe close to the cursor, including sparse loops.
    const auto &cloud=(!pick && comparing() && pt.x()<seam*width())?reference:live;
    const auto &c=cloud.field->center;
    auto &points=*cloud.points;
    for(int i=0;i<int(points.size());i+=3) {
        V p=V(float(points[i]-c[0]),float(points[i+1]-c[1]),float(points[i+2]-c[2]))/float(cloud.field->radius);
        V d=p-from;
        float z=V::dotProduct(ray,d);
        if(z<=.008f || V::dotProduct(p,f)<cloud.style.cut || p.x()<cloud.style.cutX || p.y()<cloud.style.cutY || p.z()<cloud.style.cutZ) continue;
        float score=(d-ray*z).lengthSquared()/(z*z)+.00015f*z;
        if(score<best) {best=score; goal=p;point=i/3;}
    }
    if(pick){if(point>=0)emit picked(point);return;}
    setMotion(Descent);
    end=goal;
}
void NuminosumCanvas::tick(float dt) {
    float step=dt*speed;
    if(mode==Orbit) yaw=std::fmod(yaw+step*10.f,360.f);
    if(mode==Fly) {
        auto held=[this](int k){return int(keys.contains(k));};
        V delta=forward()*(held(Qt::Key_W)-held(Qt::Key_S))
            +right()*(held(Qt::Key_D)-held(Qt::Key_A))
            +V(0,float(held(Qt::Key_E)-held(Qt::Key_Q)),0);
        eye+=step*(delta.normalized()*(held(Qt::Key_Shift)?1.6f:.52f)+forward()*(running?.16f:0.f));
    }
    if(mode==Descent) {
        progress=std::min(1.f,progress+step*.18f);
        float k=progress*progress*(3-2*progress);
        eye=origin+(end-origin)*k;
        if(progress>=1) setMotion(Fly);
    }
    if(mode==Witness) {
        int n=int(live.points->size()/3);
        // Follow orbit order. Smooth the camera only, never insert samples
        // in the density field or make a discrete jump into a flow.
        int i=int(index);
        float t=float(index-i), stride=(sample(i+1)-sample(i)).length();
        V p=sample(i)*(1-t)+sample(i+1)*t;
        eye=p-forward()*.11f;
        index=std::fmod(index+step*std::min(75.f,.64f/std::max(.002f,stride)),double(n));
    }
    if(navigator->isVisible()) navigator->update();
    update();
}
void NuminosumCanvas::mousePressEvent(QMouseEvent *e) {
    if(showSelection && live.field && e->modifiers()&Qt::ShiftModifier){dive(e->position(),true);return;}
    last=e->pos();
    draggingSeam=comparing() && std::abs(last.x()-seam*width())<12;
    if(mode==Orbit && !draggingSeam) setAutoRotate(false);
    setFocus();
}
void NuminosumCanvas::mouseReleaseEvent(QMouseEvent*) {draggingSeam=false;}
void NuminosumCanvas::mouseDoubleClickEvent(QMouseEvent *e) {
    if(live.field && e->button()==Qt::LeftButton) dive(e->position());
}
void NuminosumCanvas::mouseMoveEvent(QMouseEvent *e) {
    QPoint d=e->pos()-last;
    last=e->pos();
    if(!draggingSeam && !(e->buttons() & (Qt::LeftButton | Qt::RightButton))){
        setCursor(comparing() && std::abs(last.x()-seam*width())<12?Qt::SplitHCursor:Qt::ArrowCursor);
        return;
    }
    if(d.isNull()) return;
    if(draggingSeam) seam=std::clamp(float(last.x())/width(),.02f,.98f);
    else if(e->buttons() & Qt::LeftButton) {
        float k=mode==Orbit?-.32f:.22f;
        setAngles(yaw+k*d.x(),pitch-k*d.y());
    } else if(e->buttons() & Qt::RightButton) {
        V dir=right()*float(-d.x())+V::crossProduct(right(),forward())*float(d.y());
        if(mode==Orbit) target+=dir*distance*2*lensValue()/height();
        else {if(mode!=Fly) setMotion(Fly); eye+=dir*.0018f;}
    }
    // Keep every camera delta while issuing at most one drag redraw per tick.
    dragNeedsFrame=true;
}
void NuminosumCanvas::wheelEvent(QWheelEvent *e) {
    float clicks=e->angleDelta().y()/120.f;
    if(mode==Orbit) distance=std::clamp(distance*std::pow(.88f,clicks),.012f,25.f);
    else { if(mode!=Fly) setMotion(Fly); eye+=forward()*clicks*.085f*speed; }
    update();
}
void NuminosumCanvas::keyPressEvent(QKeyEvent *e) {
    int k=e->key();
    if(!(e->modifiers()&(Qt::ControlModifier|Qt::AltModifier)) &&
       (k==Qt::Key_W || k==Qt::Key_A || k==Qt::Key_S || k==Qt::Key_D ||
        k==Qt::Key_E || k==Qt::Key_Q || (k==Qt::Key_Shift && mode==Fly))) {
        if(mode!=Fly) setMotion(Fly);
        keys.insert(k);
        e->accept();
    } else QOpenGLWidget::keyPressEvent(e);
}
void NuminosumCanvas::keyReleaseEvent(QKeyEvent *e) {
    if(!e->isAutoRepeat()) keys.remove(e->key());
    QOpenGLWidget::keyReleaseEvent(e);
}
void NuminosumCanvas::focusOutEvent(QFocusEvent *e) {
    keys.clear();
    QOpenGLWidget::focusOutEvent(e);
}

void NuminosumCanvas::resizeEvent(QResizeEvent* e) {
    QOpenGLWidget::resizeEvent(e);
    navigator->move(width()-navigator->width()-16,16);
    updateNavigator();
}
void NuminosumCanvas::setNavigator(bool on) {
    showNavigator=on;
    updateNavigator();
}
void NuminosumCanvas::updateNavigator() {
    navigator->setVisible(showNavigator && live.field && mode!=Orbit && width()>=440 && height()>=360);
    navigator->update();
}

// XZ plan with an independent altitude gauge. As a child widget this is
// intentionally excluded from the GL framebuffer used for print export.
bool NuminosumCanvas::eventFilter(QObject* obj,QEvent* event) {
    if(obj!=navigator || event->type()!=QEvent::Paint || !live.field)
        return QOpenGLWidget::eventFilter(obj,event);
    using Armistice::Palette;
    QPainter p(navigator);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(5,4,4,204));
    p.setPen(Palette::OBOLUS);
    p.drawRoundedRect(QRectF(1,1,160,178),2,2);
    QFont face(QString::fromLatin1(Armistice::Fonts::MONO));face.setPixelSize(11);
    p.setFont(face);
    p.setPen(Palette::ASPHODEL);
    p.drawText(11,18,mode==Witness?QString("WITNESS  %1").arg(int(index)+1):"FLIGHT   X / Z");
    const V pos=position(),dir=forward();
    const float scale=58.f/std::max(1.25f,std::max(std::abs(pos.x()),std::abs(pos.z())));
    auto map=[scale](V v){return QPointF(73+v.x()*scale,89+v.z()*scale);};
    p.setBrush(Qt::NoBrush);
    p.setPen(Palette::OBOLUS);
    p.drawEllipse(QPointF(73,89),59,59);
    p.drawLine(12,89,134,89);
    p.drawLine(73,28,73,150);
    QColor dust=Palette::ASPHODEL;dust.setAlpha(96);
    p.setPen(QPen(dust,1.1));
    const int count=int(live.points->size()/3);
    const int stride=std::max(1,count/2100);
    for(int i=0;i<count;i+=stride) p.drawPoint(map(sample(i)));
    const QPointF at=map(pos);
    const QPointF facing(dir.x(),dir.z());
    const QPointF wing(-dir.z(),dir.x());
    QColor cone=Palette::LUMEN;cone.setAlpha(80);
    p.setBrush(cone);
    p.setPen(Palette::LUMEN);
    p.drawPolygon(QPolygonF{at,at+facing*16+wing*6,at+facing*16-wing*6});
    p.setBrush(Palette::LUMEN);
    p.drawEllipse(at,2.8,2.8);
    p.setPen(Palette::CINIS);
    p.drawLine(146,30,146,148);
    p.setPen(QPen(Palette::LUMEN,2));
    int y=89-qRound(57*std::clamp(pos.y(),-1.f,1.f));
    p.drawLine(141,y,151,y);
    p.setPen(Palette::ASPHODEL);
    p.drawText(11,167,QString("Y  %1    %2°").arg(pos.y(),0,'f',2).arg(qRound(pitch)));
    return true;
}

void NuminosumCanvas::focusPoint(int i,bool enter){
    if(!live.field || i<0)return;
    selected=i;
    if(enter){setMotion(Descent);end=sample(i);}
    update();
}
void NuminosumCanvas::restoreCamera(const Camera& cam){
    keys.clear();setAutoRotate(false);
    look(cam.yaw,cam.pitch); distance=cam.distance; eye=cam.pos;
    mode=cam.mode==Descent?Fly:cam.mode;
    index=live.field?std::fmod(std::max(0.,cam.index),double(live.points->size()/3)):0;
    target=eye+distance*forward();
    emit motionChanged(mode);updateNavigator();update();
}
// Negative viewport origins preserve the global ray and point projections.
// A guard band contains the widest bloom and defocus taps on either side.
QImage NuminosumCanvas::photograph(QSize sz){
    if(!ready() || sz.isEmpty() || sz.width()>8192 || sz.height()>8192)return {};
    QImage image(sz,QImage::Format_RGB32);
    if(image.isNull())return {};
    makeCurrent();
    {
        QPainter p(&image);
        constexpr int step=1536,pad=72;
        frame=sz;area=QSize(std::min(step,sz.width())+2*pad,std::min(step,sz.height())+2*pad);
        QOpenGLFramebufferObject out(area);
        if(!out.isValid()){doneCurrent();return {};}
        tile=out.handle();
        for(int y=0;y<sz.height();y+=step)for(int x=0;x<sz.width();x+=step){
            offset={x-pad,y-pad};out.bind();paintGL();
            int w=std::min(step,sz.width()-x),h=std::min(step,sz.height()-y);
            p.drawImage(QPoint(x,sz.height()-y-h),out.toImage(),QRect(pad,area.height()-pad-h,w,h));
        }
        tile=0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER,defaultFramebufferObject());doneCurrent();update();return image;
}
