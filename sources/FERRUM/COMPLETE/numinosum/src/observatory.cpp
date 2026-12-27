#include "studio_tools.h"
#include <QRandomGenerator>
#include <QSplitter>
#include <QJsonDocument>
#include <QSaveFile>
#include <QBuffer>
#include <unordered_set>
using namespace numinosum;
namespace {
using Pts=std::vector<float>;
QString fmt(double v){return QString::number(v,'g',5);}
struct Metrics {
    int period=0,islands=0;
    double dimension=0,symmetry=0;
    State mean{};
};
Metrics measure(const Pts& pts){
    Metrics m;
    int n=int(pts.size()/3);if(!n)return m;
    State c{},hi{},lo{};
    for(int i=0;i<3;++i)hi[i]=lo[i]=pts[i];
    for(int i=0;i<n;++i)for(int d=0;d<3;++d){
        double v=pts[i*3+d];m.mean[d]+=v/n;hi[d]=std::max(hi[d],v);lo[d]=std::min(lo[d],v);
    }
    double scale=1e-9;
    for(int d=0;d<3;++d){scale=std::max(scale,hi[d]-lo[d]);c[d]=(hi[d]+lo[d])/2;}
    for(int p=1;p<=128 && n>=4*p;++p){
        bool repeats=true;
        for(int i=0;i<std::min(3*p+64,n-p)*3;++i)if(std::abs(pts[3*n-1-i]-pts[3*(n-p)-1-i])>scale*1e-5){
            repeats=false;break;
        }
        if(repeats){m.period=p;break;}
    }
    std::unordered_set<int> fine,coarse;
    for(int i=0;i<n;i+=std::max(1,n/80000)){
        int id=0,small=0;
        for(int d=0;d<3;++d){
            int b=std::clamp(int(32*((pts[i*3+d]-c[d])/scale+.5)),0,31);
            id=id*32+b;small=small*16+b/2;
        }
        fine.insert(id);coarse.insert(small);
    }
    m.dimension=std::log2(double(fine.size())/coarse.size());
    for(int id:coarse)m.symmetry+=coarse.count(((id%256)*16+id/256))/double(coarse.size());
    while(!coarse.empty()){
        std::vector<int> queue{*coarse.begin()};coarse.erase(queue[0]);++m.islands;
        while(!queue.empty()){
            int a=queue.back();queue.pop_back();
            for(int d:{1,16,256})for(int k:{-1,1}){
                int j=(a/d)%16+k;if(j>=0 && j<16 && coarse.erase(a+d*k))queue.push_back(a+d*k);
            }
        }
    }
    return m;
}
// Renormalized finite difference in the full ring state. Skip the transient
// in lockstep with the alternating word, then average logs per iteration.
double exponent(const Equation& eq,double a,double b,double c,double v,int warm,int steps){
    State x=eq.seed,d{.71,-.48,.37,.1};double sum=0;
    for(int j=0;j<warm+steps;++j){
        auto y=ringStep(eq,x,a,b,c,v,j);
        if(j>=warm){
            double norm=0;for(int k=0;k<eq.dimensions;++k)norm+=d[k]*d[k];
            if(!(norm>0))return NAN;
            for(int k=0;k<eq.dimensions;++k)x[k]+=1e-7*d[k]/sqrt(norm);
            auto z=ringStep(eq,x,a,b,c,v,j);
            double len=0;
            for(int k=0;k<eq.dimensions;++k){d[k]=z[k]-y[k];len+=d[k]*d[k];}
            if(!(len>0))return NAN;
            sum+=log(sqrt(len)*1e7);
        }
        x=y;
    }
    return sum/steps;
}
QPointF plane(const Pts& pts,const Field& f,int i,int chart){
    auto val=[&](int j,int k){return (pts[3*j+k]-f.center[k])/f.radius*.47;};
    if(chart==1)return {.5+val(i,0),.5-val(i,2)};
    if(chart==2)return {.5+val(i,0),.5-val(i+1,0)};
    if(chart==3){
        double t=-val(i,2)/(val(i+1,2)-val(i,2));
        return {.5+(1-t)*val(i,0)+t*val(i+1,0),.5-(1-t)*val(i,1)-t*val(i+1,1)};
    }
    return {.5+val(i,0),.5-val(i,1)};
}
QImage thumbnail(const Pts& pts){
    QImage img(200,142,QImage::Format_RGB32);img.fill(Armistice::Palette::SERAPH);
    double width=1e-9;for(float x:pts)width=std::max(width,double(abs(x)));
    QPainter p(&img);
    p.setPen(QColor(255,198,125,144));
    for(size_t i=0;i+2<pts.size();i+=3)p.drawPoint(QPointF(100+(pts[i]-.4*pts[i+2])*65/width,71-(pts[i+1]+.15*pts[i+2])*58/width));
    return img;
}
}
void ArchitectusStudio::buildPlots(QVBoxLayout* stage){
    auto split=new QSplitter(Qt::Horizontal);atlasPane=split;
    split->setChildrenCollapsible(false);split->setHandleWidth(5);
    split->setStyleSheet(QString("QSplitter::handle{background:%1;} QSplitter::handle:hover{background:%2;}")
        .arg(tone::hex(Armistice::Palette::EIGENGRAU),tone::hex(Armistice::Palette::OBOLUS)));
    split->addWidget(canvas);canvas->setMinimumSize(260,170);
    // Inquisitio's results share one pane beside the canvas: the map over its contact sheet.
    atlas=new QWidget;resultsLayout=new QBoxLayout(QBoxLayout::TopToBottom,atlas);
    resultsLayout->setContentsMargins(0,0,0,0);resultsLayout->setSpacing(5);
    mapPlot=new Plot;mapPlot->title="Map current ring to explore";
    resultsLayout->addWidget(mapPlot);
    sheet=new QListWidget;resultsLayout->addWidget(sheet,1);sheet->setStyleSheet(tone::list(accent));
    sheet->setViewMode(QListView::IconMode);sheet->setMovement(QListView::Static);sheet->setFlow(QListView::LeftToRight);
    sheet->setResizeMode(QListView::Adjust);sheet->setIconSize({108,76});sheet->setGridSize({124,102});
    sheet->setWordWrap(false);sheet->setWrapping(true);sheet->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    sheet->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);sheet->setMinimumSize(130,90);
    sheet->setAccessibleName("Scout results");
    connect(sheet,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){
        restore(item->data(Qt::UserRole).toJsonObject());
    });
    split->addWidget(atlas);atlas->installEventFilter(this);sheet->viewport()->installEventFilter(this);
    stage->addWidget(split,1);
    // Cinema keeps its timeline under the canvas. It is a view of the film, with its scrubber.
    deck=new QWidget;stage->addWidget(deck);
    auto controls=stack(deck);controls->setContentsMargins(12,8,12,6);
    trackPanel=new QWidget;controls->addWidget(trackPanel);filmLayout=stack(trackPanel);
    observers=new QWidget;stage->addWidget(observers);
    observers->setFixedHeight(181);
    auto views=stack(observers);views->setContentsMargins(12,6,12,8);
    auto line=row(views,5);
    for(int k=0;k<4;++k){
        auto plot=plots[k]=new Plot;line->addWidget(plot);
        plot->title=QStringList{"XY","XZ","Return · xₙ → xₙ₊₁","Section · z ↑ midpoint"}[k];
        plot->select=[this,k](QPointF pos){
            double best=1e5;int index=-1;
            for(auto& sample:projections[k]){
                auto d=sample.second-pos;
                double r=QPointF::dotProduct(d,d);if(r<best){best=r;index=sample.first;}
            }
            if(index>=0)selectSample(index);
        };
        plot->overlay=[this,k,plot](QPainter& p){
            if(chosen<0 || !field || !points || (chosen+(k>=2?1:0))>=int(points->size()/3))return;
            if(k==3 && !((*points)[chosen*3+2]<field->center[2] && (*points)[chosen*3+5]>=field->center[2]))return;
            auto v=plane(*points,*field,chosen,k);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(Armistice::Palette::OPHANIM,2));p.drawEllipse(QPointF(v.x()*plot->width(),v.y()*plot->height()),6,6);
        };
    }
    connect(canvas,&NuminosumCanvas::picked,this,&ArchitectusStudio::selectSample);
}
void ArchitectusStudio::buildSpeculum(QVBoxLayout* l){
    sectionTitle(l,"MEASUREMENTS");
    readout=info(l);
    sectionTitle(l,"SAMPLE");
    sampleDial=dial(l,"Sample",0,100,0,[this](double v){selectSample(int(v));},0);
    sampleDial->row->setToolTip("Pick a sample in any plot, or Shift-click the sculpture.");
    inspection=info(l);
    auto r=row(l);
    action(r,"Descend",[this]{if(chosen>=0)canvas->focusPoint(chosen,true);},Primary)->setToolTip("Fly down to the selected sample");
    action(r,"Follow",[this]{
        if(chosen<0 || !field)return;
        auto cam=canvas->camera();cam.mode=NuminosumCanvas::Witness;cam.index=chosen;
        canvas->restoreCamera(cam);canvas->setAutoRotate(true);
    })->setToolTip("Witness the orbit in order from the selected sample");
    action(presetRow(l),"Use sample as ring seed",[this]{
        if(!points || chosen<0 || growth || systemId || !cloudPath.isEmpty() || equation.dimensions!=3)return;
        for(int j=0;j<3;++j)equation.seed[j]=(*points)[3*chosen+j];refresh();schedule();
    })->setToolTip("Restart the three-dimensional ring from this point");
    l->addSpacing(8);
    notes(l,"Pick a sample in any plot or Shift-click the sculpture. The yellow ring follows the same index. The section interpolates upward crossings, linked to the earlier sample.\n\n"
            "Period checks up to 128 lags on projected coordinates. λ uses 1,536 renormalized perturbations after warmup on ring maps. Box slope compares grids of 16 and 32 per side. Symmetry counts cyclic overlap of centered occupied cells. Islands use six-neighbor adjacency at 16³.");
}
void ArchitectusStudio::selectSample(int i){
    if(!points || !field)return;
    chosen=std::clamp(i,0,int(points->size()/3)-1);sampleDial->show(chosen);
    QString s=QString("XYZ").leftJustified(17)+QString("%1  %2  %3").arg(fmt((*points)[3*chosen]),fmt((*points)[3*chosen+1]),fmt((*points)[3*chosen+2]));
    inspection->setText(s);canvas->focusPoint(chosen);
    for(auto plot:plots)plot->update();
}
void ArchitectusStudio::observe(){
    chosen=-1;canvas->selected=-1;
    for(int k=0;k<4;++k){projections[k].clear();plots[k]->img={};plots[k]->update();}
    if(!field || !points || preview){readout->setText("Waiting for full resolution");inspection->clear();return;}
    int n=int(points->size()/3);
    auto m=measure(*points);
    // One measurement per line, values in one column.
    auto entry=[](QString key,QString value){return key.leftJustified(17)+value;};
    QStringList s={entry("Points",QString::number(n)),entry("Grid islands",QString::number(m.islands)),
                   entry("Box slope",fmt(m.dimension)),entry("Cyclic overlap",QString("%1%").arg(qRound(m.symmetry*100)))};
    if(!growth && cloudPath.isEmpty() && (systemId || equation.model<Quaternion)){
        s<<entry("Period",m.period?QString::number(m.period):"none ≤ 128");
        if(!systemId && equation.model==Ring){
            double lambda=exponent(equation,current.a,current.m,current.e,viscosity,warmup,1536);
            s<<entry("λ / step",std::isfinite(lambda)?fmt(lambda):"unresolved");
        }
    }else s<<"Sample order only · no orbit inference";
    readout->setText(s.join('\n'));
    for(int k=0;k<4;++k){
        QImage img(420,320,QImage::Format_RGB32);img.fill(Armistice::Palette::SERAPH);QPainter p(&img);
        p.setPen(Armistice::blend(Armistice::Palette::SERAPH,Armistice::Palette::OBOLUS,.5));p.drawLine(0,160,420,160);p.drawLine(210,0,210,320);
        p.setPen(QColor(147,219,234,165));
        int stride=k==3?1:std::max(1,n/40000);
        for(int i=0;i<n-int(k>=2);i+=stride){
            if(k==3 && !((*points)[3*i+2]<field->center[2] && (*points)[3*i+5]>=field->center[2]))continue;
            auto v=plane(*points,*field,i,k);
            projections[k].emplace_back(i,v);p.drawPoint(QPointF(v.x()*420,v.y()*320));
            if(projections[k].size()>=60000)break;
        }
        p.end();plots[k]->img=img;plots[k]->update();
    }
    sampleDial->high=std::max(1,n-1);selectSample(0);
}
void ArchitectusStudio::buildScout(QVBoxLayout* l){
    sectionTitle(l,"ORBIT SCOUT");
    distribution=choice(l,{"Around this ring","Random Codex entries","Across −6 … 6"},{},"Where to sample");
    filter=choice(l,{"Open forms · no short repeat","Short cycles","Separated islands","Seed-sensitive means","Near zero λ","Cyclic symmetry","Filaments","Rare box slopes","NUMINOSUM vs TRIQUETRA"},{},"What to keep");
    bindValue(l,"Span ±",.05,6,spread)->row->setToolTip("Half-width of the search around this ring, and of each atlas axis.");
    bindValue(l,"Random",1,1000000,random,[this]{if(growth)generate(true);},0);
    scouting=button("Start scouting",true,true);l->addWidget(scouting);
    scouting->setToolTip("Each scan samples a ring with the current A/B word. Select a result to load its full recipe.");
    scoutInfo=info(l);
    connect(scouting,&Button::clicked,this,[this](bool on){
        if(!on){scoutTimer.stop();scouting->setText("Start scouting");return;}
        if(systemId || equation.model!=Ring || !cloudPath.isEmpty())systems->setCurrentIndex(0);
        if(equation.model!=Ring || !cloudPath.isEmpty())setSystem(0);
        scoutBase=scene();scoutBase["growth"]=0;scoutEq=equation;scoutSpan=spread;
        rng.seed(random);attempts=accepted=0;
        scouting->setText("Pause scouting");scoutTimer.start(20);
    });
    connect(&scoutTimer,&QTimer::timeout,this,&ArchitectusStudio::scoutStep);
    auto r=row(l);
    action(r,"Save sheet",[this]{
        auto name=QFileDialog::getSaveFileName(this,"Save scout results","scout.json","Study (*.json)");
        if(name.isEmpty())return;
        QJsonArray results;
        for(int i=0;i<sheet->count();++i)results.append(sheet->item(i)->data(Qt::UserRole).toJsonObject());
        QSaveFile file(name);
        auto bytes=QJsonDocument(results).toJson();
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())scoutInfo->setText("Could not save sheet");
    });
    action(r,"Clear sheet",[this]{sheet->clear();});
    sectionTitle(l,"PARAMETER ATLAS");
    mapMode=choice(l,{"α × μ · finite λ","x × y seed · basin proxy","α → x · forward continuation","α → x · reverse continuation"},{},"What to map");
    action(l,"Map current ring",[this]{beginMap();},Command)
        ->setToolTip("Click a calculated cell or column to enter it. Span sets each half-width.");
    mapInfo=info(l);
    l->addSpacing(8);
    notes(l,"Scout uses 2,048 samples after the selected warmup. Filters use projected cell counts and two-seed mean shifts as leads. Gold marks positive finite λ, blue negative. Basin colors encode finite means. Continuation carries the full ring state into the next column and restarts the rule word.");
    connect(&mapTimer,&QTimer::timeout,this,&ArchitectusStudio::mapStep);
    mapPlot->select=[this](QPointF p){
        if(mapBase.isEmpty())return;
        int x=int(p.x()*128),y=int(p.y()*72),index=mapKind<2?y:mapKind==3?127-x:x;
        if(index>=mapRow)return;
        auto obj=mapBase;auto seed=obj["seed"].toArray();
        double a=mapSpan*(2.*x/127-1.),b=mapSpan*(1.-2.*y/71);
        if(mapKind==1){seed[0]=seed[0].toDouble()+a;seed[1]=seed[1].toDouble()+b;}
        else obj["a"]=obj["a"].toDouble()+a;
        if(!mapKind)obj["b"]=obj["b"].toDouble()+b;
        if(mapKind>=2)for(int i=0;i<8;++i)seed[i]=mapSeeds[x][i];
        obj["seed"]=seed;obj["name"]="";restore(obj);
    };
}
void ArchitectusStudio::scoutStep(){
    auto obj=scoutBase;
    auto pick=[&](QString key){double t=2.*rng()/rng.max()-1.;return distribution->currentIndex()==2?6*t:obj[key].toDouble()+t*scoutSpan;};
    Entity src{"",pick("a"),pick("b"),pick("c")};
    if(distribution->currentIndex()==1)src=catalog[rng()%catalog.size()];
    auto [name,a,b,c]=src;
    double v=obj["viscosity"].toDouble();int w=obj["warmup"].toInt();
    int filterId=filter->currentIndex();
    auto rule=scoutEq;
    if(filterId==8){rule={};rule.seed=scoutEq.seed;obj["row"]=QJsonArray{0,10,0,0};obj["dimensions"]=3;obj["word"]="A";for(auto key:{"turn","spin","anchor","transform"})obj[key]=0;}
    auto tr=iterateLab(rule,2048,w,a,b,c,v);
    auto m=measure(tr.points);
    bool keep=false;
    switch(filterId){
        case 0:keep=!m.period;break;
        case 1:keep=m.period>1;break;
        case 2:keep=m.islands>1 && !m.period;break;
        case 3:case 8:{
            if(filterId==8)rule.row.fill(0);else rule.seed[2]+=.000001;
            auto other=measure(iterateLab(rule,2048,w,a,b,c,v).points);
            for(int i=0;i<3;++i)keep|=std::abs(other.mean[i]-m.mean[i])>.25;
            break;
        }
        case 4:keep=std::abs(exponent(rule,a,b,c,v,w,768))<.035;break;
        case 5:keep=m.symmetry>.76 && !m.period;break;
        case 6:keep=std::abs(m.dimension-1)<.15 && !m.period;break;
        case 7:keep=(m.dimension>1.58 || m.dimension<.55) && !m.period;break;
    }
    ++attempts;
    if(keep && tr.n==2048){
        obj["a"]=a;obj["b"]=b;obj["c"]=c;obj["name"]=name;
        auto label=m.period?QString("Period %1").arg(m.period):"D ≈ "+fmt(m.dimension);
        auto preview=thumbnail(tr.points);
        QByteArray jpg;
        QBuffer buffer(&jpg);buffer.open(QIODevice::WriteOnly);
        preview.save(&buffer,"PNG");
        obj["thumbnail"]=QString::fromLatin1(jpg.toBase64());obj["label"]=label;
        auto item=new QListWidgetItem(QIcon(QPixmap::fromImage(preview)),label,sheet);
        item->setData(Qt::UserRole,obj);item->setToolTip(name+"  "+fmt(a)+" / "+fmt(b)+" / "+fmt(c));
        ++accepted;
    }
    scoutInfo->setText(QString("%1 selections from %2 trials   ·   seed %3").arg(accepted).arg(attempts).arg(random));
    if(attempts>=1200 || accepted>=32 || sheet->count()>=512)scouting->click();
}
void ArchitectusStudio::beginMap(){
    if(systemId || equation.model!=Ring || !cloudPath.isEmpty()){systems->setCurrentIndex(0);setSystem(0);}
    mapEq=equation;mapBase=scene();mapBase["growth"]=0;mapSpan=spread;mapKind=mapMode->currentIndex();mapRow=0;
    mapPlot->img=QImage(128,72,QImage::Format_RGB32);mapPlot->img.fill(Armistice::Palette::SERAPH);
    mapPlot->title=mapMode->currentText();mapSeeds.resize(128);continuation=equation.seed;
    mapTimer.start(2);
}
void ArchitectusStudio::mapStep(){
    auto rule=mapEq;
    double a=mapBase["a"].toDouble(),b=mapBase["b"].toDouble(),c=mapBase["c"].toDouble(),v=mapBase["viscosity"].toDouble();
    if(mapKind<2){
        double dy=mapSpan*(1.-2.*mapRow/71.);
        for(int x=0;x<128;++x){
            double dx=mapSpan*(2.*x/127.-1.);
            QColor color;
            if(!mapKind){
                double ly=exponent(rule,a+dx,b+dy,c,v,128,192);
                color=std::isfinite(ly)?QColor::fromHsv(ly>0?31:207,164,std::min(255,40+int(std::abs(ly)*250))):Armistice::blend(Armistice::Palette::SERAPH,Armistice::Palette::OBOLUS,.5);
            }else{
                rule.seed=mapEq.seed;rule.seed[0]+=dx;rule.seed[1]+=dy;
                auto s=iterateLab(rule,96,180,a,b,c,v);
                double mean[3]={};for(int i=0;i<s.n*3;++i)mean[i%3]+=s.points[i]/s.n;
                auto hue=[&](int i){return int(127+120*tanh(mean[i]));};
                color=QColor(hue(0),hue(1),hue(2));
            }
            mapPlot->img.setPixelColor(x,mapRow,color);
        }
    }else{
        int x=mapKind==3?127-mapRow:mapRow;
        double alpha=a+mapSpan*(2.*x/127.-1.);
        mapSeeds[x]=continuation;
        int w=mapBase["warmup"].toInt();
        for(int i=0;i<w+160;++i){
            continuation=ringStep(rule,continuation,alpha,b,c,v,i);
            if(i>=w){
                int y=std::clamp(int(36-34*continuation[0]/(1+abs(b)+abs(c)+abs(rule.anchor))),0,71);
                mapPlot->img.setPixelColor(x,y,QColor("#ffcf86"));
            }
        }
    }
    ++mapRow;int total=mapKind<2?72:128;
    if(mapRow==total)mapTimer.stop();
    mapPlot->update();mapInfo->setText(QString("%1 / %2   ·   %3 ± %4\n%5").arg(mapRow).arg(total).arg(mapKind==1?"Seed XY":"Alpha "+fmt(a),fmt(mapSpan),mapKind==0?"Mu "+fmt(b)+" ± "+fmt(mapSpan):"Click to load the orbit"));
}
