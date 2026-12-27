// GPU and controls exercise for a desktop session. Off-screen Qt widget,
// no OS pointer or keyboard injection. --studio-check <output directory>
#include "studio_tools.h"
#include <QDateTime>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QOpenGLContext>
#include <QTextStream>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>

int ArchitectusStudio::exercise(const QString& folder) {
    QDir output(folder);
    if(!output.mkpath(".")) return 2;
    QFile file(output.filePath("studio_check.txt"));
    if(!file.open(QIODevice::WriteOnly|QIODevice::Text)) return 3;
    QTextStream log(&file);
    bool ok=true;
    auto check=[&](bool pass,QString what){
        log<<(pass?"PASS  ":"FAIL  ")<<what<<Qt::endl;
        ok&=pass;
    };
    auto settle=[&]{
        QElapsedTimer timer;
        timer.start();
        do {
            QApplication::processEvents(QEventLoop::AllEvents,25);
            QThread::msleep(4);
        } while((displayed!=epoch || preview || worker->isRunning()) && timer.elapsed()<10000);
        check(canvas->ready() && displayed==epoch && !preview,QString("render %1 ms  %2  %3")
            .arg(timer.elapsed()).arg(caption->text(),canvas->diagnostic()));
    };
    auto save=[&](QString tag,bool studio=false){
        if(studio)QApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);
        auto image=studio?grab().toImage():canvas->grabFramebuffer();
        check(!image.isNull() && image.save(output.filePath("NUMINOSUM_"+tag+".png")),tag);
        if(studio) return;
        int lit=0;
        for(int y=0;y<image.height();y+=4) for(int x=0;x<image.width();x+=4)
            lit+=qGray(image.pixel(x,y))>38;
        check(lit>10,QString("illuminated grid samples %1").arg(lit));
    };
    canvas->setAutoRotate(false);
    settle();
    if(!canvas->ready()) return 4;
    check(catalog.size()>=2,QString("%1 catalog entries").arg(catalog.size()));
    check(canvas->finish.material==0 && finishes[0]->isChecked() && size->row->isVisible(),
          "AETHER is the opening finish with particle controls");
    if(qEnvironmentVariableIsSet("NUMINOSUM_GALLERY")){
        // Named entities under every rule type, material and growth law, as recipe PNGs.
        // NUMINOSUM_GALLERY holds the entity names, separated by semicolons.
        const QStringList types={"NUMINOSUM","TRIQUETRA","RING_4D","MAGNETIC_RING","QUATERNION_JULIA","BICOMPLEX_JULIA","JULIA_BULB_8"};
        for(QString want:qEnvironmentVariable("NUMINOSUM_GALLERY").split(';',Qt::SkipEmptyParts)){
            want=want.trimmed();
            const Entity* found=nullptr;
            for(const auto& e:catalog)if(!e.name.compare(want,Qt::CaseInsensitive)){found=&e;break;}
            if(!found)for(const auto& e:catalog)if(e.name.startsWith(want,Qt::CaseInsensitive)){found=&e;break;}
            check(found!=nullptr,want);
            if(!found)continue;
            const Entity entity=*found;
            const QString tag=QString(want).replace(' ','_');
            auto print=[&](QString kind){
                auto image=canvas->photograph({1080,1080});embed(image);
                check(!image.isNull() && image.save(output.filePath("NUMINOSUM_"+tag+"_"+kind+".png")),tag+"  "+kind);
            };
            for(int t=0;t<types.size();++t){
                setSystem(0);
                patterns[t==1]->click();
                if(t==2){dim->click();rotation->slider->setValue(625);}
                if(t>=3)selectModel(t);
                selectEntity(entity);
                canvas->resetCamera();
                settle();
                for(int m=0;m<(t?2:int(materials.size()));++m){material(m);print(types[t]+"_"+materials[m]);}
                if(t)continue;
                material(1);save(tag+"_STUDIO",true);
                material(6);
                for(int g=1;g<growthBox->count();++g){
                    growthBox->setCurrentIndex(g);
                    print("GROWTH_"+growthBox->itemText(g).section(' ',0,0));
                }
                growthBox->setCurrentIndex(0);
            }
        }
        return ok?0:5;
    }
    save("STUDIO",true);
    auto fits=[this]{
        QPoint at=exportButton->mapTo(mast,QPoint(0,0));
        return exportButton->width()>=84 && mast->rect().contains(QRect(at,exportButton->size())) && !compare->geometry().intersects(exportButton->geometry());
    };
    check(fits(),"Header actions fit at desktop width");
    focusStage(true);QApplication::processEvents();
    check(!rail->isVisible()&&!switcher->isVisible()&&canvas->isVisible(),"Focus view");
    focusStage(false);QApplication::processEvents();
    for(int i:{1,0,2,3,4,5}) {
        finishes[i]->click();
        save(finishes[i]->text());
    }
    finishes[1]->click();
    compare->click();
    tabs[1]->click();
    patterns[1]->click();
    findChild<Armistice::ArmisticeDisclosure*>("seedPanel")->setExpanded(true);
    findChild<QPushButton*>("carbon")->click();
    settle();
    check(equation.seed[0]==equation.seed[2] && current.name=="CARBON","Precision experiment");
    findChild<QPushButton*>("seed1")->click();
    check(equation.seed[0]!=equation.seed[2],"Nudge button");
    findChild<Armistice::ArmisticeDisclosure*>("seedPanel")->setExpanded(false);
    settle();
    check(canvas->comparing(),"Pinned reference");
    save("EQUATION",true);
    compare->click();
    save("CARBON");
    terms[1][1]->click();
    terms[1][3]->click();
    dim->click();
    rotation->slider->setValue(625);
    settle();
    check(equation.dimensions==4 && equation.row[1]==10 && equation.projection==45,"4D ring and switches");
    save("RING");
    tabs[2]->click();
    views[1]->click();
    auto startPos=canvas->position();
    QKeyEvent down(QEvent::KeyPress,Qt::Key_W,Qt::NoModifier);
    QKeyEvent up(QEvent::KeyRelease,Qt::Key_W,Qt::NoModifier);
    QApplication::sendEvent(canvas,&down);
    QElapsedTimer travel;
    travel.start();
    while(travel.elapsed()<220) {QApplication::processEvents();QThread::msleep(4);}
    QApplication::sendEvent(canvas,&up);
    check((startPos-canvas->position()).length()>.01,"W advances the camera");
    save("FLIGHT",true);
    canvas->setSpeed(5);
    views[2]->click();
    check(canvas->motion()==NuminosumCanvas::Descent,"Descent");
    travel.restart();
    while(canvas->motion()==NuminosumCanvas::Descent && travel.elapsed()<4500) {
        QApplication::processEvents(); QThread::msleep(5);
    }
    check(canvas->motion()==NuminosumCanvas::Fly && canvas->position().length()<.0001f,"Reached the interior");
    save("INTERIOR");
    views[3]->click();
    check(canvas->motion()==NuminosumCanvas::Witness,"Witness");
    auto firstEye=canvas->position();
    travel.restart();
    while(travel.elapsed()<350) {QApplication::processEvents(); QThread::msleep(5);}
    check((firstEye-canvas->position()).length()>.001,"Orbit camera advanced");
    canvas->setAutoRotate(false);
    save("WITNESS");
    canvas->resetCamera();
    destination->setText("FERRITE LATTICE");
    QMetaObject::invokeMethod(destination,"returnPressed");
    check(!goal.name.isEmpty() && route->isEnabled(),"Destination selected");
    mix->slider->setValue(980);
    route->click();
    travel.restart();
    while(routeTimer.isActive() && travel.elapsed()<4000) {
        QApplication::processEvents(); QThread::msleep(5);
    }
    settle();
    check(!routeTimer.isActive() && current.a==goal.a && current.e==goal.e,"Pilgrimage arrived");
    canvas->setBreathing(true);
    travel.restart();
    auto before=canvas->grabFramebuffer();
    while(travel.elapsed()<300) {QApplication::processEvents();QThread::msleep(4);}
    check(canvas->grabFramebuffer()!=before,"Breathe animates the surface");
    canvas->setBreathing(false);
    systems->setCurrentIndex(1);
    settle();
    check(systemId==1,"Lorenz");
    save("LORENZ");
    systems->setCurrentIndex(6);
    settle();
    save("AIZAWA");
    resize(1000,720);
    tabs[1]->click();
    systems->setCurrentIndex(0);
    settle();
    save("COMPACT",true);
    check(fits() && livePanel->isVisible(),"Header actions and ring grid at compact width");
    auto seedDisclosure=findChild<Armistice::ArmisticeDisclosure*>("seedPanel");
    auto viewport=rail->findChild<QScrollArea*>()->viewport();
    auto inInspector=[viewport](QWidget* widget){
        return widget->isVisible() &&
            viewport->rect().contains(QRect(widget->mapTo(viewport,QPoint()),widget->size()));
    };
    check(inInspector(seedDisclosure),"Seed & precision visible without scrolling at compact width");
    seedDisclosure->setExpanded(true);
    QApplication::processEvents();
    check(inInspector(seed[2]->row) && inInspector(seedNudge) && seed[3]->row->isHidden(),
          "3D seed inputs and precision nudge fit at compact width");
    save("COMPACT_SEED",true);
    seedDisclosure->setExpanded(false);
    code->setPlainText("-y; x");
    selectModel(numinosum::Formula);
    check(codeBox->isVisible() && rk4StepRow->isHidden() && seed[2]->row->isHidden() && seedNudge->isHidden(),
          "2D map shows only the relevant seed and expression controls");
    selectModel(numinosum::Flow);
    check(rk4StepRow->isVisible(),"RK4 flow shows its integration step");
    selectModel(numinosum::Formula);
    check(rk4StepRow->isHidden(),"Returning to map hides the RK4 step");
    setSystem(0);
    settle();
    for(int p=0;p<8;++p){
        tabs[p]->click();QApplication::processEvents();
        check(canvas->width()>=260 && canvas->height()>=170 && width()<=1100 && height()<=765,spaces[p]+" compact stage");
    }
    resize(2048,1152);
    tabs[1]->click();QApplication::processEvents();
    save("WIDE",true);
    check(fits(),"Header actions fit when maximized");
    resize(1410,940);
    for(int i=0;i<8;++i){
        tabs[i]->click();QApplication::processEvents();
        check(pages->currentIndex()==i && tabs[i]->isChecked() && tabs[i]->isVisible(),spaces[i]);
    }
    auto nums=numinosum::Equation{};
    std::string reason;
    auto parse=[&](std::string s){return numinosum::compile(s,nums.dimensions,reason);};
    check(!parse("sqrt(x);bogus(z)") && !parse("x;") && !parse("x + (;y"),"Invalid rules held");
    nums.program=parse("x^2+y;lx+1");nums.model=numinosum::Formula;
    auto path=numinosum::iterateLab(nums,3,0,0,0,0,0);
    check(path.n==3 && std::abs(path.points[0]-.11)<1e-6 && std::abs(path.points[7]-1.11)<1e-6,"Expression power and delayed reads");
    nums.program=parse("-y;x");nums.model=numinosum::Flow;nums.dt=.01;nums.seed={1,0};
    path=numinosum::iterateLab(nums,100,0,0,0,0,0);
    check(path.n==100 && std::abs(path.points[297]-cos(1.))<1e-6,"RK4 harmonic orbit");
    tabs[1]->click();
    pointsDial->changed(50000/1000);
    code->setPlainText("sin(y)+1; cos(x); sin(w); sin(u); cos(v); sin(2*x)");
    selectModel(numinosum::Formula);
    settle();check(equation.dimensions==6,"6D constructor");save("CONSTRUCTOR",true);
    for(int model:{3,4,5,6}){
        selectModel(model);
        if(model==3)magnetPad->select({.4,.39});
        else selectEntity({"JULIA",-.424,.36,.21});
        settle();
        check(points && points->size()==150000,models[model]);
        if(model==3)save("MAGNET",true);
        if(model==5)save("BICOMPLEX",true);
    }
    setSystem(0);
    settle();
    for(int i=6;i<=10;++i){material(i);save(materials[i]);}
    material(6);canvas->finish.aperture=2;
    tabs[3]->click();
    for(int i=1;i<=8;++i){
        growthBox->setCurrentIndex(i);
        bool valid=int(tree.nodes.size())>tree.roots;
        for(int k=tree.roots;k<int(tree.nodes.size());++k)valid&=tree.nodes[k].parent>=0 && tree.nodes[k].parent<k;
        check(valid,growthBox->currentText()+"  "+QString::number(tree.nodes.size()));
    }
    save("GENESIS",true);
    auto sculpture=canvas->photograph({1920,1080});embed(sculpture);sculpture.save(output.filePath("NUMINOSUM_MYCELIUM.png"));
    auto xyz=*points;
    percent=20;generate(false);check(points->size()<xyz.size(),"Rewind");
    percent=100;generate(false);check(*points==xyz,"Deterministic regrowth");
    emitBox->setCurrentIndex(1);
    canvas->finish.animate=false;
    auto staticFrame=canvas->grabFramebuffer();
    canvas->finish.seconds=1;canvas->update();
    check(canvas->grabFramebuffer()!=staticFrame,"GPU particle motion");
    save("PARTICLES",true);
    emitBox->setCurrentIndex(0);material(6);
    tabs[7]->click();
    auto asset=[&](QString suffix){return output.filePath("NUMINOSUM_MYCELIUM."+suffix);};
    for(QString ext:QStringList{"stl","obj","glb"}){
        meshExport(asset(ext));
        check(QFileInfo(asset(ext)).size()>1000 && forgeInfo->text().contains("0 edge defects"),ext+"   "+forgeInfo->text());
    }
    for(QString ext:QStringList{"csv","ply"}){
        pointExport(asset(ext));check(QFileInfo(asset(ext)).size()>1000,ext);
    }
    auto size=points->size();loadCloud(asset("ply"));settle();
    check(!cloudPath.isEmpty() && points->size()==size && *points==xyz,"PLY round trip");
    setSystem(0);settle();
    tabs[4]->click();selectSample(127);
    check(chosen==127 && !projections[0].empty() && !projections[2].empty(),"Linked inspection");
    save("SPECULUM",true);
    tabs[5]->click();beginMap();
    travel.restart();
    while(mapTimer.isActive() && travel.elapsed()<13000){QApplication::processEvents();QThread::msleep(2);}
    check(mapRow==72,"Finite exponent plane");
    mapPlot->select({.4,.6});settle();
    scouting->click();
    while(scoutTimer.isActive() && accepted<10){QApplication::processEvents();QThread::msleep(2);}
    if(scoutTimer.isActive())scouting->click();
    check(sheet->count()>=10,"Scout contact sheet");

    if(sheet->count())sheet->itemClicked(sheet->item(0));settle();
    save("INQUISITIO",true);
    // The tall canvas with a particle material: framing and exposure follow the shorter side.
    {int was=canvas->finish.material;material(0);settle();save("TALL",true);material(was);settle();}
    mapMode->setCurrentIndex(3);beginMap();
    while(mapTimer.isActive())mapStep();
    check(mapRow==128,"Reverse continuation");
    setSystem(0);settle();canvas->resetCamera();material(8);
    tabs[6]->click();
    composeOrbit(true);
    check(shots.size()==7,"Fly-through sequence");
    shots={};composeOrbit(false);
    check(shots.size()==9,"Orbit sequence");
    shots={};captureFlight();canvas->look(42,-9);captureFlight();
    check(shots.size()==2 && !shots.first().toObject()["still"].toString().isEmpty(),"Flight keys and filmstrip");
    syncShots();
    movieSize->setCurrentIndex(3);shotFrames=8;frameRate=8;syncTools();
    auto take=output.filePath("NUMINOSUM_TAKE_"+QDateTime::currentDateTime().toString("hhmmsszzz"));
    movie(take,true);settle();
    check(QFileInfo(take+"/NUMINOSUM.mp4").size()>500 && QFileInfo::exists(take+"/NUMINOSUM_00007.png"),"8 frames + MP4 "+take);
    save("CINEMA",true);
    tabs[7]->click();
    auto orig=scene();
    auto print=canvas->photograph(QSize(3840,2160));embed(print);
    check(!print.isNull() && print.save(output.filePath("NUMINOSUM_MARMOR.png")) && print.pixel(0,0)!=print.pixel(1700,1300),"4K tiled print");
    material(1);current.a+=1;shots={};
    openRecipe(output.filePath("NUMINOSUM_MARMOR.png"));settle();
    check(current.a==orig["a"].toDouble() && canvas->finish.material==8 && shots.size()==2 && canvas->camera().yaw==42,"PNG recovers scene, view and timeline");
    save("OPIFICIUM",true);
    if(qEnvironmentVariableIsSet("NUMINOSUM_REEL")){
        systems->setCurrentIndex(6);
        samples=420000;
        canvas->finish.aperture=0;
        canvas->resetCamera();
        canvas->look(-40,-19);
        material(0);
        schedule();
        settle();
        if(!points || current.name!="Aizawa"){
            check(false,"Aizawa showcase");
            return 5;
        }
        tabs[0]->click();
        save("SHOWCASE_SCULPTURA",true);

        tabs[4]->click();
        selectSample(int(points->size()/6));
        save("SHOWCASE_SPECULUM",true);

        tabs[3]->click();
        material(6);
        growthBox->setCurrentIndex(8);
        save("SHOWCASE_GENESIS",true);
        growthBox->setCurrentIndex(0);
        material(0);
        shots={};
        tabs[6]->click();composeOrbit(false);
        movieSize->setCurrentIndex(0);shotFrames=144;frameRate=24;shutter=2;syncTools();
        save("SHOWCASE_CINEMA",true);
        auto print=canvas->photograph({7680,4320});embed(print);
        check(!print.isNull() && print.save(output.filePath("NUMINOSUM_AIZAWA_AETHER.png")),"8K Aizawa print with nine orbit keys");
        auto reel=output.filePath("NUMINOSUM_ORBIT_"+QDateTime::currentDateTime().toString("hhmmsszzz"));
        movie(reel,true);
        check(QFileInfo(reel+"/NUMINOSUM.mp4").size()>20000,"Six second HD orbit "+reel);
    }
    return ok?0:5;
}
