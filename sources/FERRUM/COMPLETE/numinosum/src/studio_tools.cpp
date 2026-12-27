#include "studio_tools.h"
#include <QColorDialog>
#include <QRegularExpressionValidator>
using namespace numinosum;
ArchitectusStudio::Menu* ArchitectusStudio::choice(QVBoxLayout* l,QStringList names,std::function<void(int)> changed,QString name){
    auto b=new Menu;b->updateAccent(accent);
    b->addItems(names);l->addWidget(b);
    if(!name.isEmpty()){b->setAccessibleName(name);b->setToolTip(name);}
    if(changed)connect(b,&Menu::currentIndexChanged,this,changed);
    // The wheel scrolls the inspector. It never steps a menu, focused or not.
    for(auto c:b->findChildren<QComboBox*>())c->installEventFilter(this);
    return b;
}
QPushButton* ArchitectusStudio::make(QString name,std::function<void()> fn,Tier tier){
    auto b=tier==Quiet?quiet(name):button(name,false,tier==Primary);
    connect(b,&Button::clicked,this,fn);return b;
}
QPushButton* ArchitectusStudio::action(QBoxLayout* l,QString name,std::function<void()> fn,Tier tier){
    auto b=make(name,fn,tier);l->addWidget(b);return b;
}
QVBoxLayout* ArchitectusStudio::fold(QVBoxLayout* l,QString name,bool open){
    auto f=new Armistice::ArmisticeDisclosure(name,"",accent);
    auto w=new QWidget;auto b=stack(w);f->setBody(w);f->setExpanded(open);l->addWidget(f);return b;
}
// Help prose stays one click away, so the controls keep the panel.
void ArchitectusStudio::notes(QVBoxLayout* l,QString text){
    prose(fold(l,"Notes"),text);
}
ArchitectusStudio::Toggle* ArchitectusStudio::toggle(QVBoxLayout* l,QString name,QString tip){
    auto w=new QWidget;auto h=new QHBoxLayout(w);h->setContentsMargins(0,0,0,0);h->setSpacing(RowGap);
    auto label=new QLabel(name);label->setStyleSheet(tone::label());
    auto t=new Toggle(accent);t->setAccessibleName(name);
    h->addWidget(label,1);h->addWidget(t);
    if(!tip.isEmpty())w->setToolTip(tip);
    l->addWidget(w);return t;
}
void ArchitectusStudio::buildEngine(QVBoxLayout* l){
    codeBox=new QWidget;l->addWidget(codeBox);auto c=stack(codeBox);
    code=new QPlainTextEdit;
    code->setStyleSheet(tone::editor(accent));
    code->setFixedHeight(118);c->addWidget(code);
    code->setAccessibleName("Expressions");
    code->setPlaceholderText("One expression per axis, separated by ;");
    code->setPlainText("sin(a*y)+b*cos(a*x);\nsin(a*z)-b*cos(a*y);\nsin(a*x)+c*cos(a*z)");
    recipeInfo=info(c);
    formulaTimer.setSingleShot(true);
    connect(code,&QPlainTextEdit::textChanged,this,[this]{formulaTimer.start(300);});
    connect(&formulaTimer,&QTimer::timeout,this,[this]{
        if(!systemId && (modeBox->currentIndex()==Flow || modeBox->currentIndex()==Formula))compileRule(modeBox->currentIndex());
    });
    auto r=labelled(c,"Examples");r->setSpacing(2);
    action(r,"2D map",[this]{code->setPlainText("1-1.4*x^2+y; 0.3*x");selectModel(Formula);});
    action(r,"4D flow",[this]{code->setPlainText("-y-z; x+0.25*y+w;\n3+x*z; -0.5*z+0.05*w");selectModel(Flow);});
    action(r,"6D ring",[this]{code->setPlainText("sin(2*y)+cos(x);sin(2*z)+cos(y);\nsin(2*w)+cos(z);sin(2*u)+cos(w);\nsin(2*v)+cos(u);sin(2*x)+cos(v)");equation.seed[4]=.07;selectModel(Formula);});
    auto recalc=[this]{schedule(true);};
    auto insert=fold(c,"Syntax & terms");
    prose(insert,"Rows follow x y z w u v r s. Use a b c for the three parameters, k for viscosity, t for step or time. lx, ly… read delayed values. Use * for multiplication.");
    insert->addSpacing(4);
    QHBoxLayout* keys=nullptr;
    int key=0;
    for(QString text:QStringList{"sin","cos","tanh","abs","exp","sqrt","log","atan","tan","cbrt","^","phi","e","root3","pi","lx"}){
        if(key%4==0)keys=row(insert,2);
        auto b=action(keys,text,[this,text,func=key<10]{
            auto cursor=code->textCursor();auto sel=cursor.selectedText();
            cursor.insertText(func?text+"("+(sel.isEmpty()?"x":sel)+")":text);
            code->setFocus();
        });
        b->setStyleSheet(b->styleSheet()+QString("QPushButton{font-family:%1;}").arg(tone::mono()));
        ++key;
    }
    bindValue(c,"Lag",1,4096,equation.delay,recalc,0)->row->setToolTip("Steps of history that lx, ly… read");
    rk4StepRow=bindValue(c,"RK4 dt",.0001,.05,equation.dt,recalc,6)->row;
    rk4StepRow->setToolTip("Integration step for Expression · RK4");

    inverseBox=new QWidget;l->addWidget(inverseBox);auto b=stack(inverseBox);
    branchBox=choice(b,{"All branches","Even sectors / + root","Odd sectors / − root","Alternating parity"},[this](int i){equation.branch=i;schedule();},"Preimage branch");
    branchBox->setToolTip("Preimage branch. Each step samples one preimage. The bulb uses three coordinates.");
    bindValue(b,"W",-2,2,equation.fourth,recalc)->row->setToolTip("Fourth part of the Julia constant. Alpha, Mu and Epsilon set the other three.");
    bindValue(b,"Depth",2,512,equation.depth,recalc,0)->row->setToolTip("Depth restarts the branch at the seed.");
    bindValue(b,"Random",1,1000000,equation.randomSeed,recalc,0)->row->setToolTip("Reproduces the branch sequence");
    action(presetRow(b),"Set Julia constant",[this]{equation.fourth=.14;selectEntity({"JULIA",-.424,.36,.21});})
        ->setToolTip("−.424,  .36,  .21  with W  .14");
    magBox=new QWidget;l->addWidget(magBox);auto m=stack(magBox);
    auto poles=labelled(m,"Pole");poles->setSpacing(2);
    for(int i=0;i<4;++i){
        poleTabs[i]=tab(QStringList{"I","II","III","IV"}[i]);poleTabs[i]->setAccessibleName(QString("Pole %1").arg(i+1));
        poles->addWidget(poleTabs[i],1);
        connect(poleTabs[i],&Button::clicked,this,[this,i]{pole=i;syncTools();});
    }
    magnetPad=new Plot;m->addWidget(magnetPad);magnetPad->setFixedHeight(132);
    magnetPad->setToolTip("Drag the selected pole. Negative force repels.");
    magnetPad->overlay=[this](QPainter& p){
        p.setRenderHint(QPainter::Antialiasing);
        QFont f=tone::monoFont(10);f.setBold(true);p.setFont(f);
        // Each pole carries its own numeral, so close poles never borrow a neighbour's.
        for(int i=0;i<4;++i){
            const auto& a=equation.poles[i];
            QPointF point((.5+a[0]/12)*magnetPad->width(),(.5-a[1]/12)*magnetPad->height());
            p.setPen(QPen(i==pole?Armistice::Palette::LUMEN:Armistice::Palette::STYGIAN,i==pole?1.6:1.));
            p.setBrush(a[3]>0?Armistice::Palette::HALCYON:Armistice::Palette::VISCERA);
            p.drawEllipse(point,7.5,7.5);
            p.setPen(Armistice::Palette::STYGIAN);
            p.drawText(QRectF(point.x()-8,point.y()-8,16,16),Qt::AlignCenter,QString::number(i+1));
        }
    };
    magnetPad->select=[this](QPointF p){
        auto& a=equation.poles[pole];a[0]=12*(p.x()-.5);a[1]=12*(.5-p.y());
        for(int i=0;i<2;++i)poleDials[i]->show(a[i]);magnetPad->update();schedule(true);
    };
    search(m,"Place pole from Grand Codex",[this](const Entity& item){
        auto& a=equation.poles[pole];a[0]=item.a;a[1]=item.m;a[2]=item.e;syncTools();schedule();
    });
    for(int i=0;i<4;++i)poleDials[i]=dial(m,QStringList{"X","Y","Z","Force"}[i],-6,6,0,[this,i](double x){
        equation.poles[pole][i]=x;magnetPad->update();schedule(true);
    });
    notes(m,"Drag the selected pole. Negative force repels. The Codex places a pole at an entity’s three coordinates.");
    l->addSpacing(4);
    // Everything that turns a 4D+ orbit before it is shown sits together.
    projectionBox=new QWidget;l->addWidget(projectionBox);auto planes=stack(projectionBox);
    rotation=dial(planes,"XW turn",-180,180,0,[this](double x){equation.projection=x;schedule(true);},5);
    rotation->row->setToolTip("Rotate the x–w plane in degrees before displaying x, y, z. The orbit stays four-dimensional.");
    auto project=fold(planes,"Projection planes");
    for(int i=0;i<5;++i)bindValue(project,QStringList{"YW","ZW","XY","XZ","YZ"}[i],-180,180,equation.angles[i],recalc,4);
    bindValue(project,"5D+",-180,180,equation.fold,recalc,4);
    auto law=fold(l,"Rule word & feedback");
    auto wordRow=labelled(law,"Word");
    word=new QLineEdit;word->setStyleSheet(Armistice::textFieldCss(accent));word->setMinimumHeight(28);wordRow->addWidget(word,1);
    word->setAccessibleName("Rule word");
    word->setToolTip("Letters A and B. A runs the rows above, B runs the all-positive ring. The word repeats.");
    word->setValidator(new QRegularExpressionValidator(QRegularExpression("[AB]{1,64}"),word));
    connect(word,&QLineEdit::textEdited,this,[this](QString s){equation.word=s.isEmpty()?"A":s.toStdString();updateRule();schedule(true);});
    transformBox=choice(law,{"No permutation","Cycle axes","Reflect X","Swap X and Y"},[this](int i){equation.transform=i;updateRule();schedule();},"Feedback after each step");
    bindValue(law,"XY turn",-180,180,equation.turn,[this]{updateRule();schedule(true);});
    prose(law,"For Ring, A runs the rows above and B runs the all-positive ring. The word repeats. Feedback acts after each ring, magnet or expression step.");
}
bool ArchitectusStudio::compileRule(int id){
    int n=0;std::string err;
    auto text=code->toPlainText().toStdString();
    auto prog=numinosum::compile(text,n,err);
    if(!prog){layoutWorkspace();recipeInfo->setText(QString::fromStdString(err)+" · Last valid scene held");return false;}
    equation.program=prog;equation.source=text;equation.dimensions=n;equation.model=id;
    recipeInfo->setText(QString("%1D   ·   %2   ·   compiled").arg(n).arg(id==Flow?"RK4":"map"));
    formulaTimer.stop();refresh();schedule(true);return true;
}
void ArchitectusStudio::selectModel(int i){
    setIndex(modeBox,i);
    rk4StepRow->setVisible(i==Flow);
    cloudPath.clear();
    if(i==Formula || i==Flow){
        codeBox->show();inverseBox->hide();magBox->hide();ringBox->hide();
        compileRule(i);return;
    }
    equation.program.reset();equation.source.clear();
    equation.model=i;equation.dimensions=i==Quaternion || i==Bicomplex?4:3;
    refresh();schedule();
}
void ArchitectusStudio::syncTools(){
    for(auto& sync:syncs)sync();
    auto& e=equation;auto& f=canvas->finish;
    if(auto button=findChild<QPushButton*>("unload"))button->setVisible(!cloudPath.isEmpty());
    equations->setEnabled(cloudPath.isEmpty());
    for(auto d:coords)d->row->setEnabled(cloudPath.isEmpty());
    coupling->row->setEnabled(cloudPath.isEmpty());
    viscosityPresets->setEnabled(cloudPath.isEmpty());
    setIndex(modeBox,e.model);setIndex(transformBox,e.transform);setIndex(branchBox,e.branch);
    ringBox->setVisible(e.model==Ring || e.model==Magnet);
    magBox->setVisible(e.model==Magnet);inverseBox->setVisible(e.model>=Quaternion);
    projectionBox->setVisible(e.dimensions>=4);
    codeBox->setVisible(e.model==Formula||e.model==Flow);
    rk4StepRow->setVisible(e.model==Flow);
    if(!e.source.empty() && code->toPlainText()!=QString::fromStdString(e.source)){
        QSignalBlocker block(code);code->setPlainText(QString::fromStdString(e.source));
    }
    if(e.model==Formula||e.model==Flow)recipeInfo->setText(QString("%1D · compiled").arg(e.dimensions));
    word->setText(QString::fromStdString(e.word));
    for(int i=0;i<4;++i){poleDials[i]->show(e.poles[pole][i]);poleTabs[i]->setChecked(i==pole);}
    magnetPad->update();
    setIndex(growthBox,growth);setIndex(emitBox,f.emission);
    emitOn->setChecked(f.animate);
    pigment->setChecked(f.palette!=0);
    for(int i=0;i<2;++i){
        QColor fill=rgb(i?f.high:f.low);
        swatches[i]->setStyleSheet(QString("QPushButton{font:600 11px 'Inter';background:%1;color:%2;border:1px solid %3;border-radius:3px;}"
            "QPushButton:hover,QPushButton:focus{border-color:%4;}")
            .arg(fill.name(),tone::hex(qGray(fill.rgb())>140?Armistice::Palette::SERAPH:Armistice::Palette::ARGENT),
                 tone::hex(Armistice::Palette::OBOLUS),tone::hex(accent)));
    }
    pointsDial->show(samples/1000);
    section->show(f.cut);density->show(f.threshold);light->show(f.light);size->show(f.grain);
    for(int i=0;i<3;++i)colors[i]->setChecked(i==int(color));
}
void ArchitectusStudio::buildOptics(QVBoxLayout* l){
    auto b=fold(l,"Light, lens & palette");
    auto redraw=[this]{canvas->update();};auto& s=canvas->finish;
    bindValue(b,"Fill",0,3,s.fill,redraw);
    bindValue(b,"Gloss α",.09,1,s.rough,redraw)->row->setToolTip("Jade, wax and marble use roughness and scattering.");
    bindValue(b,"Scatter",0,2,s.scatter,redraw)->row->setToolTip("Jade, wax and marble use roughness and scattering.");
    bindValue(b,"Bloom",0,2,s.bloom,redraw);
    bindValue(b,"Focus",0,8,s.focus,redraw)->row->setToolTip("Focal blur follows surface depth.");
    bindValue(b,"Blur",0,14,s.aperture,redraw)->row->setToolTip("Focal blur follows surface depth.");
    pigment=toggle(b,"Custom palette","Colour by the two swatches below, from low to high.");
    connect(pigment,&QAbstractButton::clicked,this,[this](bool on){canvas->finish.palette=on;canvas->update();});
    auto colors=labelled(b,"Swatches");
    for(int i=0;i<2;++i){
        swatches[i]=action(colors,i?"High":"Low",[this,i]{
            auto& f=canvas->finish;auto& c=i?f.high:f.low;
            QColor chosen=QColorDialog::getColor(rgb(c),this);
            if(chosen.isValid()){c=vec(chosen);f.palette=1;syncTools();canvas->update();}
        });
        swatches[i]->setFixedHeight(24);colors->setStretch(i+1,1);
        swatches[i]->setToolTip(i?"Choose the colour of the high end":"Choose the colour of the low end");
    }
    b=fold(l,"World cuts");
    bindValue(b,"Cut X",-1.01,1,s.cutX,redraw);
    bindValue(b,"Cut Y",-1.01,1,s.cutY,redraw);
    bindValue(b,"Cut Z",-1.01,1,s.cutZ,redraw);
    action(b,"Clear world cuts",[this]{auto& f=canvas->finish;f.cutX=f.cutY=f.cutZ=-1.01f;syncTools();canvas->update();});
}
void ArchitectusStudio::buildGenesis(QVBoxLayout* l){
    sectionTitle(l,"GROWTH");
    growthBox=choice(l,{"Source orbit","DLA · random walkers","FULGUR · lightning","DENDRITES · branching","CORALLIUM · coral","CRYSTALLUM · axial","PRUINA · frost","RADIX · roots","MYCELIUM · bridges"},[this](int i){
        growth=i;percent=100;growthDial->show(percent);generate(true);
    },"Growth law");
    auto rebuild=[this]{generate(true);};
    bindValue(l,"Nodes",250,30000,count,rebuild,0);
    bindValue(l,"Sources",1,100,spores,rebuild,0);
    bindValue(l,"Seed",1,1000000,random,rebuild,0);
    growthDial=bindValue(l,"Growth %",0,100,percent,[this]{generate(false);},0);
    growthDial->row->setToolTip("Scrub the history of the growth.");
    auto buttons=row(l);growthPlay=button("Grow",true,true);buttons->addWidget(growthPlay,2);
    growthPlay->setToolTip("Grow from dense regions of the source orbit");
    connect(growthPlay,&Button::clicked,this,[this](bool on){
        if(!on){growthTimer.stop();return;}
        if(!growth)growthBox->setCurrentIndex(1);
        if(percent>=100)percent=0;
        growthTimer.start(65);
    });
    connect(&growthTimer,&QTimer::timeout,this,[this]{
        percent=std::min(100,percent+2);growthDial->show(percent);generate(false);
        if(percent==100){growthTimer.stop();growthPlay->setChecked(false);}
    });
    action(buttons,"Reseed",[this]{random=random%1000000+1;syncTools();generate(true);})->setToolTip("Grow again from the next random seed");
    action(buttons,"Original",[this]{growthBox->setCurrentIndex(0);emitBox->setCurrentIndex(0);})->setToolTip("Return to the source orbit without growth or emission");
    buttons->setStretch(1,1);buttons->setStretch(2,1);
    sectionTitle(l,"PARTICLES");
    auto& f=canvas->finish;
    emitBox=choice(l,{"Static","Emit · cycle","Accumulate · loop","Dissolve & return"},[this](int i){
        auto& a=canvas->finish;
        a.emission=i;a.seconds=0;a.animate=i>0;emitOn->setChecked(a.animate);
        if(i && a.material!=0 && a.material!=4)material(4);
        if(i)forces->setExpanded(true);
        canvas->update();
    },"Particle emission");
    emitOn=toggle(l,"Run particles","Aether and Plasma animate the displayed particles.");
    auto clock=new QTimer(this);
    connect(clock,&QTimer::timeout,this,[this]{
        if(page==3 && canvas->finish.animate && !timeDial->edit->hasFocus())timeDial->show(std::fmod(canvas->finish.seconds,60.f));
    });
    clock->start(100);
    connect(emitOn,&QAbstractButton::clicked,this,[this](bool on){
        if(!canvas->finish.emission && on)emitBox->setCurrentIndex(1);
        canvas->finish.animate=on;timeDial->show(std::fmod(canvas->finish.seconds,60.f));canvas->update();
    });
    auto redraw=[this]{canvas->update();};
    timeDial=bindValue(l,"Clock",0,60,f.seconds,[this]{canvas->finish.animate=false;emitOn->setChecked(false);canvas->update();});
    timeDial->row->setToolTip("Seconds into the emission. Scrubbing pauses the particles.");
    l->addSpacing(4);
    forces=new Armistice::ArmisticeDisclosure("Forces & lifetime","",accent);
    auto body=new QWidget;auto particle=stack(body);forces->setBody(body);l->addWidget(forces);
    bindValue(particle,"Streams",1,12,f.streams,redraw,0);
    bindValue(particle,"Trails",1,8,f.trails,redraw,0);
    bindValue(particle,"Life",.1,15,f.life,redraw);
    particle->addSpacing(6);
    bindValue(particle,"Wind",-1,1,f.wind,redraw);bindValue(particle,"Gravity",-1,1,f.gravity,redraw);
    bindValue(particle,"Drag",0,2,f.friction,redraw);bindValue(particle,"Turbulence",0,1,f.turbulence,redraw);bindValue(particle,"Pull",-1,1,f.pull,redraw);
    notes(l,"Growth starts on dense regions of the source orbit. Scrub its history, enter with Descent or take it to Opificium.\n\n"
            "Aether and Plasma animate the displayed particles. Measurements and geometry retain the source positions.");
}
void ArchitectusStudio::generate(bool rebuild){
    points=rawPts;tints=rawColors;field=rawField;
    if(growth && field && (!preview || !rebuild)){
        if(rebuild || tree.nodes.empty())tree.generate(*field,growth-1,count,random,spores);
        if(!tree.nodes.empty())tree.slice(percent,points,tints,field);
    }
    canvas->setData(points,tints,field);
    if(page==4)observe();updateView();
    if(!preview && points)status->setText(growth?QString("%1 NODES").arg(tree.roots+(int(tree.nodes.size())-tree.roots)*percent/100):QString("%1k SAMPLES").arg(points->size()/3000));
}
