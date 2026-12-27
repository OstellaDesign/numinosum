#include "studio_tools.h"
#include "armistice/armistice_bootstrap.h"
#include "armistice/armistice_studio_style.h"
#include "armistice/armistice_theme.h"
#include "armistice/armistice_toast.h"
#include "armistice/entity_variants.h"
extern "C" {
#include "core/forge_common.h"
}
#include <QApplication>
#include <QCloseEvent>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

using Armistice::ArmisticeSectionLabel;
QIcon materialIcon(int);
namespace {
const QStringList motions={"Orbit","Fly","Descent","Witness"};
class SeedPad : public QWidget {
public:
    numinosum::Equation& eq;
    std::function<void()> onMove;
    SeedPad(numinosum::Equation& e):eq(e) {
        setFixedHeight(92);
        setCursor(Qt::CrossCursor);
        setToolTip("Drag the seed in the x–y plane. Enter precise values below.");
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),Armistice::Palette::SERAPH);
        for(int i=1;i<12;i++){
            p.setPen(i==6?Armistice::Palette::OBOLUS:Armistice::Palette::EIGENGRAU);
            p.drawLine(width()*i/12,0,width()*i/12,height());
            p.drawLine(0,height()*i/12,width(),height()*i/12);
        }
        QPointF pos(width()*(.5+eq.seed[0]/6),height()*(.5-eq.seed[1]/6));
        p.setPen(QPen(Armistice::Palette::EIGENGRAU,1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(rect().adjusted(0,0,-1,-1));
        p.setFont(tone::monoFont(11));
        p.setPen(Armistice::Palette::CINIS);
        p.drawText(8,16,"+y");
        p.drawText(width()-26,height()-8,"+x");
        p.setPen(Qt::NoPen);
        p.setBrush(Armistice::Palette::LUMEN);
        p.drawEllipse(pos,4,4);
    }
    void moveSeed(QMouseEvent* e) {
        eq.seed[0]=std::clamp(6*e->position().x()/width()-3.,-3.,3.);
        eq.seed[1]=std::clamp(3.-6*e->position().y()/height(),-3.,3.);
        onMove();
        update();
    }
    void mouseMoveEvent(QMouseEvent* e) override {if(e->buttons()&Qt::LeftButton) moveSeed(e);}
    void mousePressEvent(QMouseEvent* e) override {if(e->button()==Qt::LeftButton) moveSeed(e);}
};
}

ArchitectusStudio::ArchitectusStudio(QWidget* parent):QMainWindow(parent) {
    setWindowTitle(IDENTITY_LAT);
    applyWindowPreset(this,WindowPreset::Canvas);
    armisticeFramelessSetup(this,WindowKey::CloseX|WindowKey::Maximize);
    setStatusBar(nullptr);
    setAttribute(Qt::WA_TranslucentBackground,false);
    setAttribute(Qt::WA_DeleteOnClose,true);
    auto root=new QWidget;
    setCentralWidget(root);
    root->setObjectName("studio");
    root->setStyleSheet("#studio{background:#07060a;}");
    auto col=stack(root);
    col->setSpacing(0);
    col->addWidget(new ArmisticeTitleBar(this,IDENTITY_LAT,IDENTITY_LAT));
    setAcceptDrops(true);
    const auto pair=Armistice::identityColors(IDENTITY_LAT);
    accent=pair.first;
    canvas=new NuminosumCanvas;
    canvas->setMouseTracking(true);
    loadCodex();
    buildShell(col);
    worker=new NuminosumWorker(this);
    connect(worker,&NuminosumWorker::resultReady,this,&ArchitectusStudio::finished);
    dispatch.setSingleShot(true);
    refine.setSingleShot(true);
    connect(&dispatch,&QTimer::timeout,this,&ArchitectusStudio::launch);
    connect(&refine,&QTimer::timeout,this,[this]{schedule(false);});
    connect(&routeTimer,&QTimer::timeout,this,[this]{
        if(worker->isRunning() || dispatch.isActive()) return;
        int step=mix->slider->value()+10;
        mix->slider->setValue(std::min(1000,step));
        if(step>=1000) playRoute(false);
    });
    connect(canvas,&NuminosumCanvas::failed,this,[this](const QString& msg){
        status->setText("GL ERROR");
        status->setToolTip(msg);
        showHint(msg,0);
        qWarning().noquote()<<msg;
    });
    setPage(0);
    setSystem(0);
    material(canvas->finish.material);
    ArmisticeGeometry::restore(this);
    if(qEnvironmentVariableIsSet("ARMISTICE_CINEMATIC")) {
        resize(1920,1080);
        auto tour=new QTimer(this);
        connect(tour,&QTimer::timeout,this,[this,i=0]() mutable {
            static const int ids[]={0,1,6,2};
            systems->setCurrentIndex(ids[++i%4]);
        });
        QTimer::singleShot(8000,this,[tour]{tour->start(3000);});
    }
}

ArchitectusStudio::~ArchitectusStudio(){shutdown();}
void ArchitectusStudio::shutdown(){
    if(closing) return;
    closing=true;
    ++epoch;
    dispatch.stop(); refine.stop(); routeTimer.stop();
    disconnect(worker,nullptr,this,nullptr);
    worker->requestInterruption();
    worker->wait();
}
void ArchitectusStudio::closeEvent(QCloseEvent* e){
    if(recording){e->ignore();return;}
    shutdown();
    QMainWindow::closeEvent(e);
}

QPushButton* ArchitectusStudio::button(QString text,bool checkable,bool primary) {
    auto b=new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setCheckable(checkable);
    b->setMinimumHeight(30);
    b->setStyleSheet(Armistice::studioCommandCss(accent,primary));
    b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    b->setAccessibleName(text);
    return b;
}
QPushButton* ArchitectusStudio::quiet(QString text) {
    auto b=button(text);
    b->setMinimumHeight(28);
    b->setStyleSheet(tone::quiet(accent));
    return b;
}
QPushButton* ArchitectusStudio::tab(QString text) {
    auto b=button(text,true);
    b->setMinimumHeight(28);
    b->setStyleSheet(tone::tab(accent));
    return b;
}

void ArchitectusStudio::Dial::show(double v) {
    QSignalBlocker block(slider);
    slider->setValue(qRound(std::clamp((v-low)/(high-low),0.,1.)*1000));
    edit->setText(QString::number(v,'g',digits==0?9:digits));
    edit->setCursorPosition(0);
    edit->setToolTip(QString::number(v,'g',17));
}

ArchitectusStudio::Dial* ArchitectusStudio::dial(QVBoxLayout* l,QString name,double lo,double hi,
                                                 double v,std::function<void(double)> fn,int digits) {
    auto d=new Dial{new QWidget,new QLabel(name),new QSlider(Qt::Horizontal),new QLineEdit,
                    lo,hi,digits,std::move(fn)};
    auto h=new QHBoxLayout(d->row);
    h->setContentsMargins(0,0,0,0);
    h->setSpacing(RowGap);
    d->row->setMinimumHeight(26);
    d->label->setFixedWidth(LabelColumn);
    d->label->setStyleSheet(tone::label());
    d->slider->setStyleSheet(Armistice::sliderCss(accent));
    d->slider->setRange(0,1000);
    d->slider->setAccessibleName(name);
    d->edit->setAccessibleName(name+" value");
    // One value column, so every slider on a page ends on the same line. Only the
    // long seed values, in their own disclosure, take a wider one.
    d->edit->setFixedWidth(digits>=15?140:digits>=12?118:84);
    d->edit->setAlignment(Qt::AlignRight);
    // Readouts rest in argent without a rule. Hover and focus show they can be edited.
    d->edit->setStyleSheet(Armistice::inputCss(Armistice::Palette::ARGENT)
        +"QLineEdit{font-size:12px;font-weight:500;border-bottom:1px solid transparent;}");
    h->addWidget(d->label);
    h->addWidget(d->slider,1);
    h->addWidget(d->edit);
    l->addWidget(d->row);
    d->show(v);
    connect(d->slider,&QSlider::valueChanged,this,[d](int i){
        double x=d->low+(d->high-d->low)*i/1000.;
        if(!d->digits) x=std::round(x);
        d->show(x); d->changed(x);
    });
    connect(d->edit,&QLineEdit::editingFinished,this,[d]{
        if(!d->edit->isModified()) return;
        bool ok=false;
        double x=d->edit->text().toDouble(&ok);
        if(!ok || !std::isfinite(x) || x<d->low || x>d->high) {
            d->show(d->edit->toolTip().toDouble());
            QToolTip::showText(d->edit->mapToGlobal(QPoint(0,0)),QString("Enter %1 to %2").arg(d->low).arg(d->high),d->edit);
            return;
        }
        if(!d->digits) x=std::round(x);
        d->show(x); d->changed(x);
    });
    connect(d->row,&QObject::destroyed,[d]{delete d;});
    return d;
}

void ArchitectusStudio::loadCodex() {
    Armistice::EntityVariants variants;
    for(const auto &src:Armistice::grandCodexSources()) {
        auto book=codex_load(src.path.toUtf8().constData());
        if(!book) continue;
        for(int i=0;i<book->count;i++){
            const auto& e=book->entities[i];
            QString name=variants.add(QString::fromUtf8(e.name),src.pillar,e.alpha,e.mu,e.eps);
            if(!name.isEmpty() && std::isfinite(e.alpha) && std::isfinite(e.mu) && std::isfinite(e.eps))
                catalog.append(Entity{name,e.alpha,e.mu,e.eps});
        }
        codex_free(book);
    }
    usingSampleCatalog=catalog.isEmpty();
    if(usingSampleCatalog) catalog={{"CARBON",-2.55,.6,.1},{"FERRITE LATTICE",1.1065,1.1065,.012}};
}
QLineEdit* ArchitectusStudio::search(QVBoxLayout* l,QString label,std::function<void(const Entity&)> fn) {
    auto entry=new QLineEdit;
    entry->setMaxLength(256);
    entry->setStyleSheet(Armistice::textFieldCss(accent));
    entry->setPlaceholderText(label);
    entry->setClearButtonEnabled(true);
    entry->setAccessibleName(label);
    entry->setMinimumHeight(34);
    QStringList names;
    for(const auto& item:catalog) names<<item.name;
    auto completion=new QCompleter(names,entry);
    completion->setCaseSensitivity(Qt::CaseInsensitive);
    completion->setFilterMode(Qt::MatchContains);
    completion->setMaxVisibleItems(12);
    completion->popup()->setStyleSheet(tone::list(accent,"QListView"));
    entry->setCompleter(completion);
    entry->setToolTip("Type part of a name and choose a result. Ctrl+F focuses the source.");
    connect(entry,&QLineEdit::textEdited,this,[this,entry]{
        if(entry==destination) {
            playRoute(false);
            goal={};
            route->setEnabled(false);
            mix->row->setEnabled(false);
            noteRoute({});
        }
    });
    auto apply=[this,entry,fn](const QString& text){
        for(const auto& item:catalog) if(item.name.compare(text,Qt::CaseInsensitive)==0){
            entry->setText(item.name);
            fn(item);
            return;
        }
    };
    connect(completion,qOverload<const QString&>(&QCompleter::activated),this,apply);
    connect(entry,&QLineEdit::returnPressed,this,[entry,apply]{apply(entry->text());});
    l->addWidget(entry);
    return entry;
}
void ArchitectusStudio::buildStage(QVBoxLayout* stage) {
    stage->setSpacing(0);
    buildPlots(stage);
    // One transport band under the canvas: camera, playback, scene readout.
    cameraBar=new QWidget;
    cameraBar->setObjectName("transport");
    cameraBar->setAttribute(Qt::WA_StyledBackground,true);
    cameraBar->setStyleSheet("#transport{background:#07060a;border-top:1px solid rgba(255,255,255,0.06);}");
    cameraBar->setFixedHeight(42);
    auto bar=new QHBoxLayout(cameraBar);
    bar->setContentsMargins(12,0,12,0);
    bar->setSpacing(2);
    const QStringList reach={"Orbit the sculpture   ·   right-drag pans, the wheel zooms   ·   V cycles","Fly through it   ·   W A S D",
                             "Descend to a region   ·   W A S D takes over","Follow the orbit in order"};
    for(int i=0;i<4;++i){
        views[i]=tab(motions[i]);
        // As wide as its word, so the four names keep one gap between them.
        views[i]->setStyleSheet(views[i]->styleSheet()+"QPushButton{padding-left:10px;padding-right:10px;}");
        views[i]->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        views[i]->setToolTip(reach[i]);
        bar->addWidget(views[i]);
        connect(views[i],&Button::clicked,this,[this,i]{canvas->setMotion(i);});
    }
    bar->addSpacing(12);
    run=quiet("Pause");
    run->setCheckable(true);
    pin(run,62);
    run->setToolTip("Play or pause the camera   Space");
    auto home=quiet("Reset");
    pin(home,56);
    bar->addWidget(run);
    bar->addWidget(home);
    home->setToolTip("Fit the sculpture and return to Orbit   R");
    connect(home,&Button::clicked,canvas,&NuminosumCanvas::resetCamera);
    connect(run,&Button::clicked,this,[this]{canvas->setAutoRotate(!canvas->autoRotate()); canvas->setFocus();});
    connect(canvas,&NuminosumCanvas::autoRotateChanged,this,[this]{updateView();});
    connect(canvas,&NuminosumCanvas::motionChanged,this,[this]{updateView();});
    bar->addSpacing(12);
    caption=new ElideLabel;
    bar->addWidget(caption,1);
    bar->addSpacing(12);
    status=new QLabel;
    status->setStyleSheet(tone::data(QColor(tone::on(accent))));
    // Room for the usual readout, so a changing count never clips or shoves its neighbours.
    status->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    status->setMinimumWidth(QFontMetrics(tone::monoFont(11)).horizontalAdvance("2000k SAMPLES"));
    bar->addWidget(status);
    bar->addSpacing(8);
    auto isolate=quiet("Focus");
    pin(isolate,56);
    isolate->setToolTip("Show the sculpture alone. F11 or Escape returns.");
    connect(isolate,&Button::clicked,this,[this]{focusStage(true);});
    bar->addWidget(isolate);
    stage->addWidget(cameraBar);
    // Guidance arrives over the canvas when the camera mode changes, then leaves.
    hint=new QLabel(canvas);
    hint->setAttribute(Qt::WA_TransparentForMouseEvents);
    hint->setTextFormat(Qt::PlainText);
    hint->setStyleSheet(Armistice::labelCss(Armistice::LabelRole::Body,Armistice::Palette::ASPHODEL,11)
        +"background:rgba(5,4,4,0.80);border-radius:2px;padding:4px 9px;");
    hint->hide();
    hintTimer.setSingleShot(true);
    connect(&hintTimer,&QTimer::timeout,this,[this]{hintLive=false;placeOverlays();});
    canvas->installEventFilter(this);
    canvas->setFocus();
}
void ArchitectusStudio::buildRail(QVBoxLayout* l) {
    l->setSpacing(RowGap);
    // The workspace header echoes the fleet identity block: carved title, caption, rule.
    inspectorTitle=new QLabel;
    inspectorTitle->setAlignment(Qt::AlignCenter);
    inspectorTitle->setStyleSheet(QString("color:%1;font-family:%2;font-weight:700;font-size:17px;"
        "letter-spacing:4px;background:transparent;").arg(tone::on(accent),tone::title()));
    inspectorSub=new QLabel;
    inspectorSub->setAlignment(Qt::AlignCenter);
    inspectorSub->setStyleSheet(tone::prose());
    l->addWidget(inspectorTitle);
    l->addWidget(inspectorSub);
    l->addWidget(new ArmisticeDivider(QString(),Armistice::identityColors(IDENTITY_LAT).second));
    pages=new QStackedWidget;
    for(int i=0;i<8;++i) {
        auto w=new QWidget;
        pages->addWidget(w);
        auto layout=stack(w);
        if(i==0) buildSculpture(layout);
        if(i==1) buildLab(layout);
        if(i==2) buildFlight(layout);
        if(i==3)buildGenesis(layout);
        if(i==4)buildSpeculum(layout);
        if(i==5)buildScout(layout);
        if(i==6)buildCinema(layout);
        if(i==7)buildForge(layout);
        layout->addStretch(1);
    }
    l->addWidget(pages);
    l->addStretch(1);
}
void ArchitectusStudio::buildSculpture(QVBoxLayout* l) {
    sectionTitle(l,"MATERIAL");
    QStringList tooltip={"Translucent particles","Polished gold","Translucent relief",
                        "Matte charcoal","Luminous particles","Ivory cutaway","Jade","Wax","Veined marble","Luminous volume","Smoke volume"};
    auto grid=new QGridLayout;
    grid->setContentsMargins(0,0,0,0);
    grid->setSpacing(3);
    l->addLayout(grid);
    for(int i=0;i<11;++i) {
        finishes[i]=button(materials[i],true);
        finishes[i]->setFixedHeight(28);
        finishes[i]->setStyleSheet(tone::chip(accent));
        finishes[i]->setIcon(materialIcon(i));
        finishes[i]->setIconSize({16,16});
        finishes[i]->setToolTip(tooltip[i]);
        connect(finishes[i],&Button::clicked,this,[this,i]{material(i);});
        grid->addWidget(finishes[i],i/3,i%3);
    }
    for(int c=0;c<3;++c) grid->setColumnStretch(c,1);
    sectionTitle(l,"SURFACE");
    auto &s=canvas->finish;
    light=dial(l,"Light",0,360,s.light,[this](double x){canvas->finish.light=float(x); canvas->update();},0);
    density=dial(l,"Density",.05,1.6,s.threshold,[this](double x){canvas->finish.threshold=float(x); canvas->update();});
    density->row->setToolTip("Raise the density threshold to isolate frequently visited regions.");
    size=dial(l,"Grain",.6,9,s.grain,[this](double x){canvas->finish.grain=float(x); canvas->update();});
    bindValue(l,"Exposure",.1,4,s.exposure,[this]{canvas->update();});
    section=dial(l,"Cut",-1.8,1.8,s.cut,[this](double x){canvas->finish.cut=float(x); canvas->update();});
    section->row->setToolTip("Slide the cutting plane from front to back. Zero passes through the centre.");
    auto cuts=presetRow(l);
    for(auto pair:{std::pair{"Whole",-1.8f},{"Half",0.f},{"Core",.35f}}) {
        auto b=quiet(pair.first);
        b->setToolTip(QString("Cut  %1").arg(pair.second));
        cuts->addWidget(b,1);
        connect(b,&Button::clicked,this,[this,pair]{section->show(pair.second); section->changed(pair.second);});
    }
    colorGroup=new QWidget;
    auto colorRow=labelled(stack(colorGroup),"Colour");
    colorRow->setSpacing(2);
    const QStringList pigments={"Velocity","Time","Position"};
    for(int i=0;i<3;++i) {
        colors[i]=tab(pigments[i]);
        colors[i]->setChecked(i==0);
        colorRow->addWidget(colors[i],1);
        connect(colors[i],&Button::clicked,this,[this,i]{
            color=numinosum::ColorMode(i);
            for(int j=0;j<3;++j) colors[j]->setChecked(i==j);
            schedule();
        });
    }
    l->addWidget(colorGroup);
    breathe=toggle(l,"Breathe","Slowly vary the displayed density contour or the light in the particles. Leaves the equation unchanged.");
    connect(breathe,&QAbstractButton::clicked,canvas,&NuminosumCanvas::setBreathing);
    l->addSpacing(4);
    buildOptics(l);
    sectionTitle(l,"SAMPLING");
    pointsDial=dial(l,"Points · k",50,2000,samples/1000,[this](double x){samples=int(x)*1000;schedule(true);},0);
    bindValue(l,"Warmup",0,5000,warmup,[this]{schedule(true);},0);
}
void ArchitectusStudio::buildLab(QVBoxLayout* l) {
    sectionTitle(l,"PARAMETERS");
    for(int i=0;i<3;++i) {
        coords[i]=dial(l,QStringList{"Alpha","Mu","Epsilon"}[i],-6,6,0,[this,i](double x){
            if(routeTimer.isActive()) playRoute(false);
            (i==0?current.a:i==1?current.m:current.e)=x;
            if(!systemId) {current.name.clear();source->clear();}
            start=current;
            mix->show(0);
            if(!goal.name.isEmpty()) noteRoute("Custom  →  "+goal.name);
            schedule(true);
        },7);
    }
    coupling=dial(l,"Viscosity",0,2,viscosity,[this](double x){viscosity=x; schedule(true);},7);
    // The coordinates are the sculpture. They alone carry the identity ink.
    for(auto d:{coords[0],coords[1],coords[2],coupling})
        d->edit->setStyleSheet(Armistice::inputCss(QColor(tone::on(accent)))
            +"QLineEdit{font-size:12px;font-weight:600;border-bottom:1px solid transparent;}");
    viscosityPresets=new QWidget;
    auto vRow=presetRow(stack(viscosityPresets));
    for(auto pair:{std::pair{"Canon",numinosum::V_VISC},{"Legacy",.3},{"Day Zero",1.}}) {
        auto b=quiet(pair.first);
        vRow->addWidget(b,1);
        b->setToolTip("Viscosity  "+QString::number(pair.second,'g',17));
        connect(b,&Button::clicked,this,[this,pair]{coupling->show(pair.second);coupling->changed(pair.second);});
    }
    l->addWidget(viscosityPresets);
    equations=new QWidget;
    auto lab=stack(equations);
    lab->addSpacing(12);
    lab->addWidget(new ArmisticeSectionLabel("RULE"));
    modeBox=choice(lab,models,[this](int i){selectModel(i);},"Rule");
    ringBox=new QWidget; lab->addWidget(ringBox);
    auto ring=stack(ringBox);
    auto models=row(ring,2);
    for(int i=0;i<2;++i) {
        patterns[i]=tab(i?"TRIQUETRA":"NUMINOSUM");
        models->addWidget(patterns[i],1);
        connect(patterns[i],&Button::clicked,this,[this,i]{
            auto seedState=equation.seed;
            auto magnets=equation.poles;
            bool magnetic=equation.model==numinosum::Magnet;
            equation={};equation.seed=seedState;
            if(magnetic){equation.model=numinosum::Magnet;equation.poles=magnets;}
            equation.row={0,i?0:10,0,0};
            equation.dimensions=3;
            equation.anchor=equation.spin=equation.projection=0;
            refresh();
            schedule();
        });
    }
    models->addSpacing(10);
    dim=tab("4D");
    dim->setToolTip("Add a fourth axis w to the ring");
    models->addWidget(dim);
    pin(dim,44);
    connect(dim,&Button::clicked,this,[this](bool four){
        equation.dimensions=four?4:3;
        refresh(); schedule();
    });
    // The live rule sits with the controls that shape it.
    livePanel=new QWidget;
    ring->addWidget(livePanel);
    auto live=stack(livePanel);
    live->setSpacing(3);
    for(int i=0;i<4;++i) {
        auto w=rules[i]=new QWidget;
        auto h=new QHBoxLayout(w);
        h->setContentsMargins(0,0,0,0);
        h->setSpacing(3);
        QString name=QString("xyzw").mid(i,1);
        auto label=new QLabel(name+"′ =");
        label->setFixedWidth(30);
        label->setStyleSheet(tone::data(Armistice::Palette::PRUINA)+"font-size:12px;");
        h->addWidget(label);
        for(int k=0;k<4;++k) {
            auto b=terms[i][k]=button("",true);
            b->setAccessibleName(name+" · "+QStringList{"leading sign","weight sign","coupling sign","coupling function"}[k]);
            b->setToolTip(k==3?"Change sine to cosine or back":"Reverse this term");
            b->setFixedHeight(26);
            b->setStyleSheet(tone::term(accent));
            h->addWidget(b,k==2?3:k==1?10:9);
            connect(b,&Button::clicked,this,[this,i,k]{
                equation.row[i]^=1<<k;
                updateRule();
                schedule(true);
            });
        }
        live->addWidget(w);
    }
    ruleNote=info(ring);
    ruleNote->setStyleSheet(tone::data(Armistice::Palette::CINIS));
    ruleNote->setToolTip("Click a term to flip its sign or function. Anchor adds to each signed μ before multiplication.");
    spin=dial(ring,"Spin",-4,4,0,[this](double x){equation.spin=x;updateRule();schedule(true);},5);
    anchor=dial(ring,"Anchor",-4,4,0,[this](double x){equation.anchor=x;updateRule();schedule(true);},5);
    anchor->row->setToolTip("Anchor adds to each signed μ before multiplication.");
    buildEngine(lab);
    auto seeds=new Armistice::ArmisticeDisclosure("Seed & precision","",accent);
    seeds->setObjectName("seedPanel");
    auto seedPanel=new QWidget;
    auto sl=stack(seedPanel);
    auto pad=new SeedPad(equation);
    seedPad=pad;
    sl->addWidget(pad);
    for(int i=0;i<int(equation.seed.size());++i)
        seed[i]=dial(sl,"Seed "+QString("xyzwuvrs").mid(i,1),-3,3,equation.seed[i],
            [this,i](double x){equation.seed[i]=x;seedPad->update();schedule(true);},i<4?15:12);
    pad->onMove=[this]{seed[0]->show(equation.seed[0]);seed[1]->show(equation.seed[1]);schedule(true);};
    auto choices=row(sl,2);
    const QStringList shortcuts={"Diagonal","z + 10⁻¹²","Scatter"};
    const QStringList effect={"Set every seed coordinate to 0.1","Nudge the z seed by 10⁻¹²","Scatter every seed coordinate in −1 … 1"};
    for(int i=0;i<3;++i){
        auto b=quiet(shortcuts[i]);
        b->setObjectName(QString("seed%1").arg(i));
        if(i==1) seedNudge=b;
        b->setToolTip(effect[i]);
        choices->addWidget(b,1);
        connect(b,&Button::clicked,this,[this,i]{
            if(i==0) equation.seed.fill(.1);
            if(i==1) equation.seed[2]+=1e-12;
            if(i==2) for(auto& v:equation.seed) v=2*QRandomGenerator::global()->generateDouble()-1;
            refresh(); schedule();
        });
    }
    auto carbon=button("CARBON  ·  diagonal experiment");
    carbon->setObjectName("carbon");
    carbon->setToolTip("On CARBON, try the diagonal, then nudge z. The camera fits each result independently.");
    sl->addWidget(carbon);
    connect(carbon,&Button::clicked,this,[this]{
        equation={};
        equation.row.fill(0);
        viscosity=numinosum::V_VISC;
        selectEntity({"CARBON",-2.55,.6,.1});
    });
    seeds->setBody(seedPanel);
    lab->insertWidget(0,seeds);
    l->addWidget(equations);
    l->addSpacing(6);
    auto activate=button("Return to equation from imported PLY");
    activate->setObjectName("unload");
    connect(activate,&Button::clicked,this,[this]{setSystem(0);});
    l->addWidget(activate);
    auto reset=quiet("Reset parameters");
    reset->setToolTip("Return this system to its defaults   P");
    presetRow(l)->addWidget(reset,1);
    connect(reset,&Button::clicked,this,[this]{setSystem(systemId);});
}
void ArchitectusStudio::buildFlight(QVBoxLayout* l) {
    sectionTitle(l,"FLIGHT");
    bindValue(l,"Speed",.05,5,canvas->speed);
    bindValue(l,"FOV",25,110,canvas->fov,[this]{canvas->update();},4);
    auto views=labelled(l,"View");
    views->setSpacing(2);
    const QStringList angles={"Corner","Face","Oblique"};
    for(int i=0;i<3;++i) {
        auto b=quiet(angles[i]);
        views->addWidget(b,1);
        connect(b,&Button::clicked,this,[this,i]{
            canvas->resetCamera();
            canvas->look(i==0?-45.f:i==1?0.f:-55.f,i==0?-35.26439f:i==1?0.f:-20.f);
        });
    }
    auto map=toggle(l,"Flight map","Show the orbit from above, eye position, heading, height and pitch in flight. Excluded from exports.");
    map->setChecked(true);
    connect(map,&QAbstractButton::toggled,canvas,&NuminosumCanvas::setNavigator);
    sectionTitle(l,"RECORD");
    auto takes=row(l);
    action(takes,"Save position as key",[this]{
        if(shots.size()>=128)return;
        shots.append(captureKey());syncShots();status->setText(QString("KEY %1 SAVED").arg(shots.size()));
    })->setToolTip("Add the current camera and scene to the Cinema timeline");
    auto track=action(takes,"Record flight", [this]{captureFlight();},Command);
    track->setObjectName("track");
    track->setToolTip("Sample the camera twice per second. Stop to open the flight in Cinema. Up to 128 keys.");
    journey=new QWidget;
    auto j=stack(journey);
    sectionTitle(j,"PILGRIMAGE");
    j->insertSpacing(0,12);
    destination=search(j,"Choose a destination…",[this](const Entity& e){
        playRoute(false);
        start=current;
        goal=e;
        mix->show(0);
        route->setEnabled(true);
        mix->row->setEnabled(true);
        noteRoute((start.name.isEmpty()?"Custom":start.name)+"  →  "+goal.name);
    });
    destination->setToolTip("Choose an endpoint from the Grand Codex. The journey moves between the two sets of coordinates with the current rule and seed.");
    // The route appears once there is one.
    routeNote=prose(j,{});routeNote->hide();
    mix=dial(j,"Path %",0,100,0,[this](double x){blendRoute(qRound(x));},0);
    mix->row->setEnabled(false);
    route=button("Begin journey",true,true);
    route->setEnabled(false);
    connect(route,&Button::clicked,this,&ArchitectusStudio::playRoute);
    j->addWidget(route);
    l->addWidget(journey);
    l->addSpacing(8);
    auto keys=fold(l,"Controls & keys");
    prose(keys,"In Orbit, drag to turn, right-drag to pan and use the wheel to zoom.\n\n"
               "Drag to look around. In flight use W A S D to move and Q / E to descend or rise. Shift accelerates. During a descent, W A S D takes over.\n\n"
               "Double-click a feature to descend. Witness follows the samples in order, interpolating only the camera.");
    info(keys,"Space    Play / pause\nR        Reset view\nV        Cycle camera\nP        Reset parameters\n"
              "F11      Focus the stage\nCtrl+B   Hide the inspector\nCtrl+E   Export PNG\nCtrl+F   Search the Codex\nCtrl+1…8 Workspaces");
}
