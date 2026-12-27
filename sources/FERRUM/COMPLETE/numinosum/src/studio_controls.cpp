#include "studio_tools.h"
#include "armistice/armistice_dialog.h"
#include "armistice/armistice_export_notice.h"
#include "armistice/armistice_paths.h"
#include "armistice/armistice_png.h"
#include "armistice/armistice_ui_state.h"
#include <QDir>
#include <QFileDialog>
#include <QKeyEvent>
#include <QScrollArea>
#include <algorithm>

void ArchitectusStudio::setPage(int idx){
    if(page==2 && idx!=2 && flightRecorder.isActive()){flightRecorder.stop();findChild<QPushButton*>("track")->setText("Record flight");}
    if(page==6 && idx!=6 && playTimer.isActive()) play->click();
    page=idx;
    // A message about the page being left does not follow to the next one.
    if(hintTimer.isActive() && hintText!=modeTip)showHint({},0);
    layoutWorkspace();
    if(idx==4)observe();
    pages->setCurrentIndex(idx);
    for(int i=0;i<8;++i) {
        tabs[i]->setChecked(i==idx);
        pages->widget(i)->setSizePolicy(QSizePolicy::Ignored,i==idx?QSizePolicy::Preferred:QSizePolicy::Ignored);
    }
    pages->updateGeometry();
    if(auto s=rail->findChild<QScrollArea*>()) s->ensureVisible(0,0);
}
void ArchitectusStudio::setSystem(int id){
    if(id<0 || id>=int(numinosum::presets().size())) return;
    cloudPath.clear();
    playRoute(false);
    systemId=id;
    const auto& p=numinosum::presets()[id];
    current={id?QString(p.name):QString(""),p.p0Default,p.p1Default,p.p2Default};
    equation={};
    viscosity=numinosum::V_VISC_LEGACY;
    if(!id) {
        viscosity=numinosum::V_VISC;
        equation.seed[2]+=.000000000001; // also permits a useful first TRIQUETRA view
        for(const auto& e:catalog)
            if(e.name=="FERRITE LATTICE" || e.name=="FERRITE_LATTICE") { current=e;break; }
    }
    start=current;
    goal={};
    mix->show(0);
    mix->row->setEnabled(false);
    route->setEnabled(false);
    noteRoute({});
    destination->clear();
    source->setText(systemId?QString():current.name);
    equations->setVisible(!id);
    journey->setVisible(!id);
    coupling->row->setVisible(!id);
    viscosityPresets->setVisible(!id);
    const char* tokens[]={p.p0Label,p.p1Label,p.p2Label};
    for(int i=0;i<3;++i){
        auto d=coords[i];
        QString key=id?QString(tokens[i]):QStringList{"Alpha","Mu","Epsilon"}[i];
        d->row->setVisible(!key.startsWith('_'));
        d->label->setText(key);
        d->edit->setAccessibleName(key+" value");
        d->slider->setAccessibleName(key);
        auto range=numinosum::paramRange(tokens[i]);
        d->low=id?range.lo:-6.;
        d->high=id?range.hi:6.;
        if(key=="tau"){d->low=.1;d->high=100;}
    }
    refresh();
    schedule();
}
void ArchitectusStudio::selectEntity(const Entity& item){
    cloudPath.clear();
    if(systemId) systems->setCurrentIndex(0);
    playRoute(false);
    current=start=item;
    source->setText(item.name);
    mix->show(0);
    if(!goal.name.isEmpty()) noteRoute(item.name+"  →  "+goal.name);
    refresh();
    schedule();
}
void ArchitectusStudio::refresh() {
    const double values[]={current.a,current.m,current.e};
    for(int i=0;i<3;++i) {
        auto d=coords[i];
        d->low=std::min(d->low,values[i]);
        d->high=std::max(d->high,values[i]);
        d->show(values[i]);
    }
    for(int i=0;i<int(equation.seed.size());++i) {
        seed[i]->show(equation.seed[i]);
        seed[i]->row->setVisible(i<equation.dimensions);
    }
    seedNudge->setVisible(equation.dimensions>=3);
    seedPad->update();
    coupling->show(viscosity);
    spin->show(equation.spin);
    anchor->show(equation.anchor);
    rotation->show(equation.projection);
    rotation->row->setVisible(equation.dimensions>=4);
    dim->setChecked(equation.dimensions==4);
    syncTools();
    updateRule();
    layoutWorkspace();
    updateView();
}
void ArchitectusStudio::updateRule(){
    int n=std::min(4,equation.dimensions);
    for(int i=0;i<4;++i) {
        rules[i]->setVisible(i<n);
        if(i>=n) continue;
        const auto sign=[this,i](int b){return equation.row[i]&(1<<b)?QString("−"):QString("+");};
        QString x=QString("xyzw").mid(i,1),y=QString("xyzw").mid((i+1)%n,1);
        QString a=QString("abcd").mid(i,1);
        terms[i][0]->setText(sign(0)+"sin("+a+y+")");
        terms[i][1]->setText(sign(1)+"μcos("+a+x+")");
        terms[i][2]->setText(sign(2)+"ε");
        terms[i][3]->setText((equation.row[i]&8?"cos(V":"sin(V")+x+y+")");
        for(int k=0;k<4;++k) terms[i][k]->setChecked(equation.row[i]&(1<<k));
    }
    // Magnetic ring runs the same rows, so its pattern shows as chosen too.
    bool classic=(equation.model==numinosum::Ring || equation.model==numinosum::Magnet) && equation.word=="A" && !equation.transform && !equation.turn && n==3 && !equation.spin && !equation.anchor && !equation.row[0] && !equation.row[2];
    patterns[0]->setChecked(classic && equation.row[1]==10);
    patterns[1]->setChecked(classic && equation.row[1]==0);
    ruleNote->setText(QString("a = α + Spin   b = α − Spin   %1 = α").arg(n==4?"c, d":"c"));
    updateView();
}
void ArchitectusStudio::material(int id){
    auto &s=canvas->finish;
    if(id==5 && s.material!=5 && s.cut<=-1.7f) s.cut=0;
    if(id!=5 && s.material==5 && s.cut==0) s.cut=-1.8f;
    s.material=id;
    section->show(s.cut);
    for(int i=0;i<11;++i) finishes[i]->setChecked(id==i);
    const bool particles=id==0 || id==4;
    size->row->setVisible(particles);
    density->row->setVisible(!particles);
    light->row->setVisible(!particles);
    colorGroup->setVisible(particles);
    updateView();
    canvas->update();
}
void ArchitectusStudio::updateView(){
    int mode=canvas->motion();
    for(int i=0;i<4;++i) views[i]->setChecked(i==mode);
    run->setChecked(canvas->autoRotate());
    run->setText(canvas->autoRotate()?"Pause":mode==0?"Rotate":mode==1?"Cruise":"Play");
    QString name=current.name;
    if(!cloudPath.isEmpty())name+="  /  PLY";
    else if(!systemId) {
        QString family=equation.model?models[equation.model]:patterns[0]->isChecked()?"NUMINOSUM":patterns[1]->isChecked()?"TRIQUETRA":
                       QString("Custom %1D").arg(equation.dimensions);
        name=(name.isEmpty()?QString("Custom"):name)+"  /  "+family;
    }
    if(growth)name+="  /  "+growthBox->currentText();
    if(canvas->comparing()) name=pinnedName+"   |   "+name;
    caption->setText(name+"  /  "+materials[canvas->finish.material]);
    const auto &preset=numinosum::presets()[systemId];
    QString info=systemId ? QString("Integration step  %1").arg(preset.dt)
                          : QString("V = %1").arg(viscosity,0,'g',17);
    info+=QString("\nParameters  %1, %2, %3\nWarmup  %4    Samples  %5")
        .arg(current.a,0,'g',16).arg(current.m,0,'g',16).arg(current.e,0,'g',16)
        .arg(warmup).arg(samples);
    // The band may shorten the scene line. Its tooltip always carries all of it.
    const QString full=caption->text()+"\n"+info;
    caption->setToolTip(full);
    caption->update();
    status->setToolTip(canvas->diagnostic().isEmpty()?full:canvas->diagnostic());
    QStringList tips={"Drag to orbit   ·   Right-drag to pan   ·   Wheel to zoom   ·   Double-click to descend",
                      "Drag to look   ·   WASD to fly   ·   Q / E down and up   ·   Shift boosts   ·   R returns",
                      "Descending to the selected region   ·   Space pauses   ·   WASD takes over",
                      "Following the orbit   ·   Drag to look   ·   Space pauses   ·   R returns"};
    // Say how to move when the way of moving changes, then give the canvas back.
    QString tip=(canvas->comparing()?QString("Drag the seam   ·   "):QString())+tips[mode];
    if(tip!=modeTip){modeTip=tip;showHint(tip);}
}
void ArchitectusStudio::playRoute(bool on){
    route->setChecked(on);
    route->setText(on?"Pause journey":"Begin journey");
    if(!on) {routeTimer.stop();return;}
    if(mix->slider->value()>=1000) mix->slider->setValue(0);
    routeTimer.start(85);
}
void ArchitectusStudio::blendRoute(int percent){
    if(goal.name.isEmpty()) return;
    double t=percent*.01;
    auto lerp=[t](double a,double b){return (1-t)*a+t*b;};
    current={percent==0?start.name:percent==100?goal.name:QString("Journey %1%").arg(percent),
             lerp(start.a,goal.a),lerp(start.m,goal.m),lerp(start.e,goal.e)};
    source->setText(current.name);
    refresh();
    schedule(percent<100);
}
void ArchitectusStudio::schedule(bool quick){
    if(closing || restoring) return;
    ++epoch;
    preview=quick;
    if(quick) refine.start(200); else refine.stop();
    if(!dispatch.isActive()) dispatch.start(quick?20:0);
    if(worker->isRunning() && !quick) worker->requestInterruption();
    status->setText("COMPUTING");
    exportButton->setEnabled(false);
    compare->setEnabled(canvas->comparing());
    updateView();
}
void ArchitectusStudio::launch(){
    if(closing) return;
    if(worker->isRunning()) { dispatch.start(8); return; }
    if(!cloudPath.isEmpty() && rawPts){finished(epoch,rawPts,rawColors,int(rawPts->size()/3),false,false,rawField);return;}
    worker->configure(epoch,systemId,preview?std::min(64000,samples):samples,warmup,
                      current.a,current.m,current.e,viscosity,color,equation);
    worker->start();
}
void ArchitectusStudio::finished(quint64 id,numinosum::Buffer pts,numinosum::Buffer cols,
                                int n,bool diverged,bool cancelled,numinosum::Volume field){
    if(closing || cancelled) return;
    if(id!=epoch) {
        // Keep a moving slider responsive even when edits outpace integration.
        // Only transient previews can draw here. Export stays disabled.
        if(preview && dispatch.isActive() && n>0 && n<=64000 && field)
            canvas->setData(std::move(pts),std::move(cols),field);
        return;
    }
    displayed=id;
    rawPts=pts;rawColors=cols;rawField=field;
    generate(true);
    status->setText(!canvas->diagnostic().isEmpty()?"GL ERROR":diverged?"DIVERGED":
                    !n?"EMPTY":preview?"PREVIEW":QString("%1k SAMPLES").arg(n/1000));
    if(n>0 && !preview && growth && !diverged)status->setText(QString("%1 NODES").arg(tree.roots+(int(tree.nodes.size())-tree.roots)*percent/100));
    exportButton->setEnabled(n>0 && !preview);
    compare->setEnabled(canvas->comparing() || (n>0 && !preview));
}
void ArchitectusStudio::screenshot(){
    if(!canvas->ready() || epoch!=displayed || preview) return;
    QImage img=canvas->photograph(resolution->currentIndex()==0?canvas->size()*canvas->devicePixelRatioF():
        QSize(1920,1080)*(1<<(resolution->currentIndex()-1)));
    embed(img);
    const Armistice::UiState ui(QStringLiteral("numinosum"));
    auto name=Armistice::exportPngName("NUMINOSUM",current.name.isEmpty()?"CUSTOM":current.name);
    auto folder=ui.exportFolder(Armistice::Paths::exportPath("CANON/MATERIA/APP/NUMINOSUM"));
    if(folder.isEmpty()) {Armistice::warning(this,"Export unavailable","No writable folder.");return;}
    QDir().mkpath(folder);
    auto path=QFileDialog::getSaveFileName(this,"Export PNG",folder+"/"+name,"PNG Image (*.png)");
    if(path.isEmpty()) return;
    QString reason;
    if(Armistice::savePngAtomic(img,path,&reason)){
        ui.rememberExport(path);
        Armistice::showExportNotice(this,path);
    }else Armistice::warning(this,"Export failed",reason);
}

void ArchitectusStudio::keyPressEvent(QKeyEvent* e) {
    if(e->isAutoRepeat()) return;
    int k=e->key();
    if(focusMode && k==Qt::Key_Escape){focusStage(false);return;}
    if(e->modifiers()&Qt::ControlModifier) {
        if(k>=Qt::Key_1 && k<=Qt::Key_8){setPage(k-Qt::Key_1);return;}
        if(k==Qt::Key_E || k==Qt::Key_S) {screenshot();return;}
        if(k==Qt::Key_B) {collapse->click();return;}
        if(k==Qt::Key_F) {if(focusMode)focusStage(false);source->setFocus();source->selectAll();return;}
    } else if(k==Qt::Key_Escape) {
        if(routeTimer.isActive()){playRoute(false);return;}
        if(canvas->motion()!=0){canvas->resetCamera();return;}
        if(dispatch.isActive() || refine.isActive() || worker->isRunning()){
            ++epoch; dispatch.stop();refine.stop();worker->requestInterruption();
            status->setText("STOPPED");return;
        }
        Armistice::confirmEscape(this,e);return;
    } else if(k==Qt::Key_Space) {run->click();return;}
    else if(k==Qt::Key_R) {canvas->resetCamera();return;}
    else if(k==Qt::Key_P) {setSystem(systemId);return;}
    else if(k==Qt::Key_V) {canvas->setMotion((canvas->motion()+1)%4);return;}
    QMainWindow::keyPressEvent(e);
}
