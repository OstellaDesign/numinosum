#include "studio_tools.h"
#include "armistice/armistice_png.h"
#include <QApplication>
#include <QBuffer>
#include <QJsonDocument>
#include <QFileInfo>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QDialog>
#include <QGridLayout>
#include <QProcess>
#include <QSaveFile>
#include <QElapsedTimer>
#include <QDateTime>
#include <QImageReader>
#include <QStandardPaths>
using namespace numinosum;
namespace {
template<typename A> QJsonArray values(const A& a){
    QJsonArray result;for(auto v:a)result.append(v);return result;
}
template<typename A> bool read(const QJsonValue& v,A& a,double limit=10000){
    auto src=v.toArray();if(int(a.size())!=src.size())return false;
    int i=0;
    for(auto& x:a){
        if(!src[i].isDouble() || std::abs(src[i].toDouble())>limit)return false;
        x=static_cast<typename A::value_type>(src[i++].toDouble());
    }
    return true;
}
QSize movieResolution(int i){return QList<QSize>{{1280,720},{1920,1080},{3840,2160},{640,360}}[i];}
QString ffmpegPath(){
    const QDir appDir(QCoreApplication::applicationDirPath());
    const auto bundled=QStringList{
        appDir.absoluteFilePath("ffmpeg.exe"),
        appDir.absoluteFilePath("../../ANIMA/ARCHIVE/bin/ffmpeg/bin/ffmpeg.exe"),
    };
    for(const auto& path:bundled){
        const QFileInfo file(path);
        if(file.isFile() && file.isExecutable()) return file.absoluteFilePath();
    }
    return QStandardPaths::findExecutable("ffmpeg.exe");
}
}
QJsonObject ArchitectusStudio::scene()const{
    const auto& e=equation;const auto& f=canvas->finish;auto cam=canvas->camera();
    QJsonObject out{
        {"numinosum",2},{"system",systemId},{"name",current.name},{"a",current.a},{"b",current.m},{"c",current.e},
        {"viscosity",viscosity},{"samples",samples},{"warmup",warmup},{"color",int(color)},
        {"row",values(e.row)},{"seed",values(e.seed)},{"angles",values(e.angles)},
        {"word",QString::fromStdString(e.word)},{"source",QString::fromStdString(e.source)},
        {"growth",growth},{"count",count},{"spores",spores},{"percent",percent},{"random",random},
        {"low",rgb(f.low).name()},{"high",rgb(f.high).name()},{"speed",canvas->speed},{"fov",canvas->fov},{"phase",canvas->breathPhase()},
        {"breathing",breathe->isChecked()},{"cloud",QFileInfo(cloudPath).fileName()},
        {"eye",QJsonArray{cam.pos.x(),cam.pos.y(),cam.pos.z()}},{"yaw",cam.yaw},{"pitch",cam.pitch},
        {"distance",cam.distance},{"motion",cam.mode},{"index",cam.index}
    };
    QJsonArray poles;for(auto& p:e.poles)poles.append(values(p));out["poles"]=poles;
    out["model"]=e.model;
    out["dimensions"]=e.dimensions;
    out["projection"]=e.projection;
    out["spin"]=e.spin;
    out["anchor"]=e.anchor;
    out["delay"]=e.delay;
    out["depth"]=e.depth;
    out["branch"]=e.branch;
    out["transform"]=e.transform;
    out["randomSeed"]=e.randomSeed;
    out["dt"]=e.dt;
    out["fourth"]=e.fourth;
    out["turn"]=e.turn;
    out["fold"]=e.fold;
    out["material"]=f.material;
    out["grain"]=f.grain;
    out["cut"]=f.cut;
    out["threshold"]=f.threshold;
    out["exposure"]=f.exposure;
    out["light"]=f.light;
    out["rough"]=f.rough;
    out["fill"]=f.fill;
    out["scatter"]=f.scatter;
    out["bloom"]=f.bloom;
    out["focus"]=f.focus;
    out["aperture"]=f.aperture;
    out["cutX"]=f.cutX;
    out["cutY"]=f.cutY;
    out["cutZ"]=f.cutZ;
    out["palette"]=f.palette;
    out["emission"]=f.emission;
    out["trails"]=f.trails;
    out["streams"]=f.streams;
    out["seconds"]=f.seconds;
    out["life"]=f.life;
    out["gravity"]=f.gravity;
    out["wind"]=f.wind;
    out["friction"]=f.friction;
    out["turbulence"]=f.turbulence;
    out["pull"]=f.pull;
    out["animate"]=f.animate;
    return out;
}
bool ArchitectusStudio::restore(const QJsonObject& o,bool quick){
    if(o["numinosum"].toInt()!=2)return false;
    auto num=[&](const char* k,double lo,double hi){return std::clamp(o[k].toDouble(),lo,hi);};
    auto integer=[&](const char* k,int lo,int hi){return std::clamp(o[k].toInt(),lo,hi);};
    Equation e;
    if(!read(o["row"],e.row,15) || !read(o["seed"],e.seed,1e8) || !read(o["angles"],e.angles,180))return false;
    auto poles=o["poles"].toArray();if(poles.size()!=4)return false;
    for(int i=0;i<4;++i)if(!read(poles[i],e.poles[i]))return false;
    e.word=o["word"].toString().toStdString();e.source=o["source"].toString().toStdString();
    if(e.word.empty() || e.word.size()>64 || e.word.find_first_not_of("AB")!=std::string::npos || e.source.size()>2048)return false;
    e.model=integer("model",0,6);
    e.dimensions=integer("dimensions",2,8);
    e.delay=integer("delay",1,4096);
    e.depth=integer("depth",2,512);
    e.branch=integer("branch",0,3);
    e.transform=integer("transform",0,3);
    e.randomSeed=integer("randomSeed",1,1000000);
    e.projection=num("projection",-180,180);
    e.spin=num("spin",-4,4);
    e.anchor=num("anchor",-4,4);
    e.fourth=num("fourth",-2,2);
    e.dt=num("dt",0.0001,0.05);
    e.turn=num("turn",-180,180);
    e.fold=num("fold",-180,180);
    if(e.model==Formula || e.model==Flow){
        std::string err;
        if(e.source==equation.source && equation.program && e.dimensions==equation.dimensions)e.program=equation.program;
        else e.program=numinosum::compile(e.source,e.dimensions,err);
        if(!e.program)return false;
    }else if((e.model<=Magnet && e.dimensions!=3 && e.dimensions!=4)
        || (e.model>=Quaternion && e.dimensions!=(e.model==Bulb?3:4)))return false;
    std::array<float,3> pos{};
    if(!read(o["eye"],pos,1e7))return false;
    QString cloud=o["cloud"].toString();
    if(!cloud.isEmpty() && (cloudPath.isEmpty() || QFileInfo(cloudPath).fileName()!=cloud))return false;
    int id=integer("system",0,int(presets().size())-1);
    auto before=scene();
    restoring=true;
    formulaTimer.stop();playRoute(false);growthTimer.stop();growthPlay->setChecked(false);
    if(id!=systemId)systems->setCurrentIndex(id);
    if(cloud.isEmpty())cloudPath.clear();
    current=start={o["name"].toString().left(256),num("a",-1e4,1e4),num("b",-1e4,1e4),num("c",id==29?.1:-1e4,id==29?100:1e4)};
    source->setText(id?QString():current.name);
    goal={};destination->clear();route->setEnabled(false);mix->row->setEnabled(false);mix->show(0);
    equation=e;viscosity=num("viscosity",0,2);samples=integer("samples",50000,2000000);
    warmup=integer("warmup",0,5000);color=ColorMode(integer("color",0,2));
    growth=integer("growth",0,8);count=integer("count",250,30000);spores=integer("spores",1,100);
    random=integer("random",1,1000000);percent=integer("percent",0,100);
    auto& f=canvas->finish;
    f.material=integer("material",0,10);
    f.emission=integer("emission",0,3);
    f.trails=integer("trails",1,8);
    f.streams=integer("streams",1,12);
    f.palette=integer("palette",0,1);
    f.grain=num("grain",0.6,9);
    f.cut=num("cut",-1.8,1.8);
    f.threshold=num("threshold",0.05,1.6);
    f.exposure=num("exposure",0.1,4);
    f.light=num("light",0,360);
    f.rough=num("rough",0.09,1);
    f.fill=num("fill",0,3);
    f.scatter=num("scatter",0,2);
    f.bloom=num("bloom",0,2);
    f.focus=num("focus",0,8);
    f.aperture=num("aperture",0,14);
    f.cutX=num("cutX",-1.01,1);
    f.cutY=num("cutY",-1.01,1);
    f.cutZ=num("cutZ",-1.01,1);
    f.seconds=num("seconds",0,10000000);
    f.life=num("life",0.1,15);
    f.gravity=num("gravity",-1,1);
    f.wind=num("wind",-1,1);
    f.friction=num("friction",0,2);
    f.turbulence=num("turbulence",0,1);
    f.pull=num("pull",-1,1);
    f.animate=o["animate"].toBool();
    f.low=vec(QColor(o["low"].toString()));f.high=vec(QColor(o["high"].toString()));
    canvas->fov=float(num("fov",25,110));
    canvas->speed=float(num("speed",.05,5));breathe->setChecked(o["breathing"].toBool());canvas->setBreathing(breathe->isChecked());canvas->setPhase(float(num("phase",0,1e7)));
    canvas->restoreCamera({{pos[0],pos[1],pos[2]},float(num("yaw",-1e7,1e7)),float(num("pitch",-89.8,89.8)),float(num("distance",.012,25)),integer("motion",0,3),num("index",0,2e6)});
    refresh();material(f.material);restoring=false;
    // A restored scene that emits shows what shapes its particles.
    if(f.emission && !before["emission"].toInt())forces->setExpanded(true);
    bool same=epoch==displayed && !preview && rawField;
    for(auto key:{"cloud","system","a","b","c","seed","row","angles","delay","depth","branch","randomSeed","dt","fourth","fold","turn","spin","anchor","projection","poles","word","model","dimensions","source","transform","viscosity","samples","warmup","color"})
        if(before[key]!=o[key])same=false;
    if(!same)schedule(quick);
    else if(before["growth"]!=growth || before["random"]!=random || before["spores"]!=spores || before["count"]!=count)generate(true);
    else if(before["percent"]!=percent)generate(false);
    return true;
}
void ArchitectusStudio::embed(QImage& img,bool frame)const{
    auto data=scene();
    if(!frame){data["shots"]=shots;data["frames"]=shotFrames;data["fps"]=frameRate;data["shutter"]=shutter;}
    img.setText("NUMINOSUM",QString::fromLatin1(QJsonDocument(data).toJson(QJsonDocument::Compact).toBase64()));
}
void ArchitectusStudio::openRecipe(const QString& path){
    if(path.isEmpty())return;
    if(path.endsWith(".ply",Qt::CaseInsensitive)){loadCloud(path);return;}
    QByteArray bytes;
    if(path.endsWith(".png",Qt::CaseInsensitive)){
        QImageReader reader(path,"PNG");bytes=QByteArray::fromBase64(reader.text("NUMINOSUM").toLatin1());
        if(bytes.isEmpty() && reader.size().isValid() && reader.size().width()<=8192 && reader.size().height()<=8192)
            bytes=QByteArray::fromBase64(reader.read().text("NUMINOSUM").toLatin1());
    }else{
        QFile f(path);if(f.open(QIODevice::ReadOnly) && f.size()<=16000000)bytes=f.readAll();
    }
    auto doc=QJsonDocument::fromJson(bytes);
    if(doc.isArray()){
        for(auto entry:doc.array()){
            if(sheet->count()>=512)break;
            auto obj=entry.toObject();if(obj["numinosum"].toInt()!=2)continue;
            QPixmap icon;auto png=QByteArray::fromBase64(obj["thumbnail"].toString().toLatin1());
            QBuffer data(&png);data.open(QIODevice::ReadOnly);QImageReader reader(&data,"PNG");
            if(reader.size()==QSize(200,142))icon=QPixmap::fromImage(reader.read());
            auto item=new QListWidgetItem(QIcon(icon),obj["label"].toString("α "+QString::number(obj["a"].toDouble(),'g',5)),sheet);
            item->setData(Qt::UserRole,obj);
        }
        setPage(5);return;
    }
    auto obj=doc.object();
    if(!restore(obj)){
        Armistice::warning(this,"Could not restore","Choose a NUMINOSUM PNG or JSON. For an imported cloud, open its original PLY first.");return;
    }
    if(obj.contains("shots")){
        shots=obj["shots"].toArray();while(shots.size()>128)shots.removeLast();
        shotFrames=std::clamp(obj["frames"].toInt(),2,3600);frameRate=std::clamp(obj["fps"].toInt(),1,60);
        shutter=std::clamp(obj["shutter"].toInt(),1,8);syncShots();syncTools();
    }
    status->setText("RECIPE LOADED");
}
void ArchitectusStudio::dragEnterEvent(QDragEnterEvent* e){if(!recording && e->mimeData()->hasUrls())e->acceptProposedAction();}
void ArchitectusStudio::dropEvent(QDropEvent* e){
    auto list=e->mimeData()->urls();
    if(!recording && !list.isEmpty() && list.first().isLocalFile()){openRecipe(list.first().toLocalFile());e->acceptProposedAction();}
}
void ArchitectusStudio::buildCinema(QVBoxLayout* l){
    sectionTitle(l,"KEYS");
    // One grid of three columns, so reordering and composing sit under the key actions.
    auto keys=new QGridLayout;keys->setContentsMargins(0,0,0,0);keys->setHorizontalSpacing(2);keys->setVerticalSpacing(RowGap);
    l->addLayout(keys);
    for(int c=0;c<3;++c)keys->setColumnStretch(c,1);
    auto put=[keys](int r,int c,QPushButton* b,const char* tip){b->setToolTip(tip);keys->addWidget(b,r,c);};
    put(0,0,make("Add key",[this]{if(shots.size()<128)shots.append(captureKey());syncShots();timeline->setCurrentRow(int(shots.size()-1));},Command),
        "Add the current camera and scene after the last key");
    put(0,1,make("Replace",[this]{int i=timeline->currentRow();if(i>=0){shots[i]=captureKey();syncShots();timeline->setCurrentRow(i);}}),
        "Overwrite the selected key with the current camera and scene");
    put(0,2,make("Remove",[this]{int i=timeline->currentRow();if(i>=0){shots.removeAt(i);syncShots();}}),
        "Delete the selected key");
    auto heading=[keys](int r,const char* name){auto t=new QLabel(name);t->setStyleSheet(tone::label());keys->addWidget(t,r,0);};
    heading(1,"Order");
    for(int dir:{-1,1})put(1,dir<0?1:2,make(dir<0?"Earlier":"Later",[this,dir]{
        int i=timeline->currentRow(),j=i+dir;
        if(i>=0 && j>=0 && j<shots.size()){auto item=shots.takeAt(i);shots.insert(j,item);syncShots();timeline->setCurrentRow(j);}
    }),dir<0?"Move the selected key one place earlier":"Move the selected key one place later");
    heading(2,"Compose");
    put(2,1,make("Orbit",[this]{composeOrbit(false);}),"Append a nine-key orbit around the sculpture");
    put(2,2,make("Fly-through",[this]{composeOrbit(true);}),"Append a seven-key dive through the sculpture");
    connect(&flightRecorder,&QTimer::timeout,this,[this]{
        if(shots.size()<128){shots.append(captureKey());syncShots();}
        if(shots.size()>=128)captureFlight();
    });
    timeline=new QListWidget;timeline->setStyleSheet(tone::list(accent));
    timeline->setViewMode(QListView::IconMode);timeline->setMovement(QListView::Static);
    timeline->setWrapping(false);timeline->setSpacing(3);
    timeline->setAccessibleName("Timeline");
    timeline->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    timeline->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);timeline->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    filmLayout->addWidget(timeline);
    connect(timeline,&QListWidget::itemClicked,this,[this]{int i=timeline->currentRow();if(i>=0){restore(shots[i].toObject());position=100.*i/std::max(1,int(shots.size())-1);frameDial->show(position);}});
    // Transport under the timeline: preview beside the scrubber it drives.
    auto scrub=new QWidget;filmLayout->addWidget(scrub);
    auto transport=new QHBoxLayout(scrub);transport->setContentsMargins(0,0,0,0);transport->setSpacing(10);
    play=button("Preview",true);pin(play,84);transport->addWidget(play);
    play->setToolTip("Play the film in the viewport");
    auto time=new QWidget;transport->addWidget(time,1);
    frameDial=bindValue(stack(time),"Time %",0,100,position,[this]{showFrame(position*.01);},5);
    connect(play,&Button::clicked,this,[this](bool on){
        if(on && shots.size()>=2){
            if(position>=100)position=0;
            canvas->frozen=true;playTimer.start(1000/frameRate);
        }else{playTimer.stop();canvas->frozen=false;play->setChecked(false);}
    });
    connect(&playTimer,&QTimer::timeout,this,[this]{
        if(worker->isRunning()||dispatch.isActive())return;
        position=std::min(100.,position+100./(shotFrames-1));frameDial->show(position);
        showFrame(position*.01,position<100);
        if(position>=100)play->click();
    });
    sectionTitle(l,"RENDER");
    movieSize=choice(l,{"HD · 1280 × 720","Full HD · 1920 × 1080","4K · 3840 × 2160","Draft · 640 × 360"},{},"Frame size");
    bindValue(l,"Frames",2,3600,shotFrames,{},0);bindValue(l,"FPS",1,60,frameRate,{},0);
    bindValue(l,"Shutter",1,8,shutter,{},0)->row->setToolTip("Sub-frames blended into each frame for motion blur");
    auto audio=labelled(l,"Sound");audio->setSpacing(2);
    audio->setStretchFactor(action(audio,"Choose…",[this]{
        auto file=QFileDialog::getOpenFileName(this,"Choose a local soundtrack",{},"Audio (*.wav *.flac *.mp3 *.m4a)");
        if(!file.isEmpty()){audioPath=file;audioLabel->setText(QFileInfo(file).fileName());audioLabel->setToolTip(QDir::toNativeSeparators(file));}
    }),1);
    audio->setStretchFactor(action(audio,"Clear",[this]{audioPath.clear();audioLabel->clear();audioLabel->setToolTip({});}),1);
    // The chosen file has the full width, so its name is readable.
    audioLabel=new QLineEdit;audioLabel->setReadOnly(true);audioLabel->setStyleSheet(Armistice::textFieldCss(accent));
    audioLabel->setMinimumHeight(28);audioLabel->setPlaceholderText("Silent");audioLabel->setAccessibleName("Soundtrack");
    l->addWidget(audioLabel);
    l->addSpacing(2);
    auto output=row(l);
    for(bool encode:{false,true})output->setStretchFactor(action(output,encode?"MP4 + frames":"PNG sequence",[this,encode]{
        if(shots.size()<2){status->setText("ADD TWO KEYS");return;}
        auto path=QFileDialog::getExistingDirectory(this,"Choose a parent folder for a new take");
        if(!path.isEmpty())movie(QDir(path).filePath("NUMINOSUM_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz")),encode);
    },encode?Primary:Quiet),encode?3:2);
    // Where the last take went. It stays after the canvas message has left.
    takeInfo=info(l);takeInfo->hide();
    l->addSpacing(8);
    notes(l,"Add a key, move the camera or edit the scene, then add another. Camera positions follow a spline. Parameters, growth and lighting interpolate. Rule and finish changes cut at keys.");
}
void ArchitectusStudio::syncShots(){
    timeline->clear();
    for(int i=0;i<shots.size();++i){
        auto shot=shots[i].toObject();
        auto label=shot["name"].toString();if(label.isEmpty())label="Custom";
        auto image=QByteArray::fromBase64(shot["still"].toString().toLatin1());
        QPixmap preview;QBuffer bytes(&image);bytes.open(QIODevice::ReadOnly);QImageReader reader(&bytes,"PNG");
        if(reader.size()==QSize(176,99))preview=QPixmap::fromImage(reader.read());
        auto item=new QListWidgetItem(QIcon(preview),QString("%1  %2").arg(i+1,2,10,QChar('0')).arg(materials[std::clamp(shot["material"].toInt(),0,10)]),timeline);
        item->setToolTip(label);item->setTextAlignment(Qt::AlignHCenter);
    }
}
bool ArchitectusStudio::showFrame(double t,bool quick){
    int n=int(shots.size());if(n<2)return false;
    double q=std::clamp(t,0.,1.)*(n-1);int i=std::min(n-2,int(q));double f=q-i;
    auto a=shots[i].toObject(),b=shots[i+1].toObject();
    auto out=f>=1?b:a;
    for(auto key:{a,b})if(key["eye"].toArray().size()!=3 || key["seed"].toArray().size()!=8 || key["angles"].toArray().size()!=5)return false;
    auto blend=[f](double l,double r){return l+(r-l)*f;};
    if(f>0 && f<1){
        auto before=shots[std::max(i-1,0)].toObject(),after=shots[std::min(n-1,i+2)].toObject();
        auto A=before["eye"].toArray(),B=a["eye"].toArray(),C=b["eye"].toArray(),D=after["eye"].toArray();
        QJsonArray eye;
        for(int j=0;j<3;++j){
            double o=A[j].toDouble(),x=B[j].toDouble(),y=C[j].toDouble(),p=D[j].toDouble();
            eye.append(x+.5*f*((y-o)+f*((2*o-5*x+4*y-p)+f*(3*(x-y)+p-o))));
        }
        out["eye"]=eye;
        for(auto key:{"pitch","fov","distance","light","exposure","threshold","grain","cut","cutX","cutY","cutZ","rough","fill","scatter","bloom","focus","aperture","wind","friction","pull","turbulence","gravity","life","seconds","phase"})
            out[key]=blend(a[key].toDouble(),b[key].toDouble());
        double ya=a["yaw"].toDouble();
        out["yaw"]=ya+f*std::remainder(b["yaw"].toDouble()-ya,360.);
        out["percent"]=qRound(blend(a["percent"].toDouble(),b["percent"].toDouble()));
        if(a["system"]==b["system"] && a["model"]==b["model"]){
            for(auto key:{"a","b","c","viscosity","turn","spin","anchor","projection","fourth","fold","dt"})
                out[key]=blend(a[key].toDouble(),b[key].toDouble());
            if(a["name"]!=b["name"])out["name"]="Transition";
            for(auto key:{"angles","seed"}){
                auto left=a[key].toArray(),right=b[key].toArray();
                for(int j=0;j<left.size();++j)left[j]=blend(left[j].toDouble(),right[j].toDouble());
                out[key]=left;
            }
        }
    }
    if(a["animate"].toBool() && b["seconds"]==a["seconds"])out["seconds"]=a["seconds"].toDouble()+t*(shotFrames-1)/frameRate;
    if(a["breathing"].toBool() && b["phase"]==a["phase"])out["phase"]=a["phase"].toDouble()+.76*t*(shotFrames-1)/frameRate;
    return restore(out,quick);
}
void ArchitectusStudio::movie(const QString& folder,bool encode){
    if(shots.size()<2 || recording || QFileInfo::exists(folder) || !QDir().mkpath(folder)){status->setText("TAKE UNAVAILABLE");return;}
    for(auto shot:shots){
        auto key=shot.toObject();
        if(key["cloud"].toString()!=QFileInfo(cloudPath).fileName() || key["numinosum"].toInt()!=2){
            status->setText("CHECK KEY SOURCES");return;
        }
    }
    if(playTimer.isActive())play->click();
    if(scoutTimer.isActive())scouting->click();mapTimer.stop();
    auto original=scene();
    recording=true;canvas->frozen=true;
    // A modal sheet with the fleet progress bar: frames, then encoding. Cancel or Escape stops.
    QDialog progress(this,Qt::Dialog|Qt::FramelessWindowHint);
    progress.setObjectName("take");progress.setWindowModality(Qt::ApplicationModal);
    progress.setAttribute(Qt::WA_DontShowOnScreen,testAttribute(Qt::WA_DontShowOnScreen));
    progress.setStyleSheet(QString("#take{background:%1;border:1px solid %2;}").arg(tone::hex(Armistice::Palette::SERAPH),tone::tint(accent,.44)));
    auto sheetBox=new QVBoxLayout(&progress);sheetBox->setContentsMargins(18,14,18,18);sheetBox->setSpacing(10);
    sheetBox->addWidget(new Armistice::ArmisticeSectionLabel("RENDERING TAKE"));
    auto bar=new Armistice::ArmisticeProgressBar;bar->setCancelable(true);sheetBox->addWidget(bar);
    progress.setFixedWidth(440);
    bool cancelled=false;
    connect(bar,&Armistice::ArmisticeProgressBar::canceled,&progress,[&cancelled]{cancelled=true;});
    connect(&progress,&QDialog::rejected,&progress,[&cancelled]{cancelled=true;});
    progress.show();
    QSize sz=movieResolution(movieSize->currentIndex());
    QString result="FRAMES SAVED";
    bool complete=true;
    for(int i=0;i<shotFrames && complete;++i){
        bar->setValue(100.*i/(shotFrames+1));bar->setLabel(QString("Frame %1 / %2").arg(i+1).arg(shotFrames));
        QApplication::processEvents();
        QImage img;
        std::vector<quint16> accum;
        if(shutter>1)accum.resize(size_t(sz.width())*sz.height()*4);
        for(int j=0;j<shutter;++j){
            double time=(i+.5*((j+.5)/shutter-.5))/(shotFrames-1);
            if(!showFrame(time,false)){complete=false;break;}
            QElapsedTimer timer;timer.start();
            while((epoch!=displayed || worker->isRunning() || preview) && timer.elapsed()<30000 && !cancelled){
                QApplication::processEvents(QEventLoop::AllEvents,10);QThread::msleep(2);
            }
            if(cancelled || displayed!=epoch || !canvas->ready() || preview){complete=false;break;}
            img=canvas->photograph(sz);
            if(img.isNull()){complete=false;break;}
            if(shutter>1){auto raw=img.constBits();for(size_t k=0;k<accum.size();++k)accum[k]+=raw[k];}
        }
        if(!complete)break;
        if(shutter>1){
            auto raw=img.bits();for(size_t k=0;k<accum.size();++k)raw[k]=uchar(accum[k]/shutter);
        }
        embed(img,true);
        complete=Armistice::savePngAtomic(img,QDir(folder).filePath(QString("NUMINOSUM_%1.png").arg(i,5,10,QChar('0'))));
    }
    if(!complete)result=cancelled?"TAKE STOPPED":"FRAME FAILED";
    const auto encoderPath=complete && encode?ffmpegPath():QString();
    if(complete && encode && encoderPath.isEmpty()){
        result="FFMPEG MISSING · FRAMES SAVED";
    }else if(complete && encode){
        bar->setLabel("Encoding MP4");bar->setValue(100.*shotFrames/(shotFrames+1));
        QProcess encoder;encoder.setWorkingDirectory(folder);
        QStringList args={"-nostdin","-loglevel","error","-framerate",QString::number(frameRate),"-i","NUMINOSUM_%05d.png"};
        if(!audioPath.isEmpty())args<<"-i"<<audioPath<<"-af"<<"apad"<<"-shortest"<<"-c:a"<<"aac";
        args<<"-c:v"<<"libx264"<<"-crf"<<"17"<<"-pix_fmt"<<"yuv420p"<<"-movflags"<<"+faststart"<<"NUMINOSUM.mp4";
        encoder.start(encoderPath,args);
        bool started=encoder.waitForStarted();
        while(started && encoder.state()!=QProcess::NotRunning){
            encoder.waitForFinished(80);QApplication::processEvents();
            if(cancelled){encoder.kill();encoder.waitForFinished();break;}
        }
        result=started && encoder.exitStatus()==QProcess::NormalExit && encoder.exitCode()==0?"MP4 + FRAMES SAVED":"ENCODE FAILED · FRAMES KEPT";
        if(result.startsWith("ENCODE"))qWarning()<<encoder.errorString()<<encoder.readAllStandardError();
    }
    progress.hide();restore(original);canvas->frozen=false;recording=false;
    status->setText(result);
    takeInfo->setText(result+"\n"+QFileInfo(folder).fileName());takeInfo->setToolTip(QDir::toNativeSeparators(folder));takeInfo->show();
    showHint(QDir::toNativeSeparators(folder),14);
}

void ArchitectusStudio::captureFlight(){
    auto button=findChild<QPushButton*>("track");
    if(flightRecorder.isActive()){
        flightRecorder.stop();
        if(shots.size()<128)shots.append(captureKey());
        shotFrames=std::clamp(int((shots.size()-1)*frameRate/2),2,3600);
        syncShots();syncTools();button->setText("Record flight");setPage(6);return;
    }
    if(shots.size()>=127){status->setText("TIMELINE FULL");return;}
    shots.append(captureKey());flightRecorder.start(500);
    button->setText("Stop recording");canvas->setFocus();
}
void ArchitectusStudio::composeOrbit(bool dive){
    int steps=dive?6:8;
    if(!canvas->ready() || shots.size()+steps+1>128)return;
    auto obj=scene();auto cam=canvas->camera();auto fov=canvas->fov;
    if(dive)canvas->fov=62;
    auto center=cam.pos;
    auto dir=[](double a,double b){
        a=qDegreesToRadians(a);b=qDegreesToRadians(b);
        return QVector3D(float(sin(a)*cos(b)),float(sin(b)),float(-cos(a)*cos(b)));
    };
    auto front=dir(cam.yaw,cam.pitch);
    center+=front*cam.distance;
    if(cam.mode!=NuminosumCanvas::Orbit)center={};
    if(dive && points){
        int j=chosen>=0 && chosen<int(points->size()/3)?chosen:int(points->size()/9);
        for(int k=0;k<3;++k)center[k]=float(((*points)[3*j+k]-field->center[k])/field->radius);
    }
    for(int i=0;i<=steps;++i){
        double t=double(i)/steps;
        double a=cam.yaw+(dive?0.:360*t),b=cam.pitch;
        auto p=center-dir(a,b)*(dive?float(2.6-4.4*t):cam.distance);
        if(dive){obj["motion"]=1;obj["fov"]=62.;}
        obj["eye"]=QJsonArray{p.x(),p.y(),p.z()};obj["yaw"]=a;obj["pitch"]=b;
        canvas->restoreCamera({p,float(a),float(b),cam.distance,dive?1:0,0});
        auto still=captureKey();
        obj["still"]=still["still"];shots.append(obj);
    }
    canvas->fov=fov;canvas->restoreCamera(cam);
    syncShots();timeline->setCurrentRow(int(shots.size())-steps-1);
}

QJsonObject ArchitectusStudio::captureKey(){
    auto key=scene();
    if(canvas->ready()){
        auto img=canvas->photograph({352,198}).scaled(176,99,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        QBuffer buffer;buffer.open(QIODevice::WriteOnly);
        img.copy((img.width()-176)/2,(img.height()-99)/2,176,99).save(&buffer,"PNG");
        key["still"]=QString::fromLatin1(buffer.data().toBase64());
    }
    return key;
}
