#include "studio_tools.h"
#include "armistice/armistice_bootstrap.h"
#include "armistice/armistice_filament.h"
#include "armistice/armistice_theme.h"
#include <QPainterPath>
#include <QSplitter>
#include <QResizeEvent>
#include <QShortcut>
#include <QScrollArea>
#include <QRandomGenerator>

namespace {
const QStringList titles={"Sculptura","Equatio","Navigatio","Genesis","Speculum","Inquisitio","Cinema","Opificium"};
const QStringList purpose={"Materials, lighting and cuts","Rules, seeds and projections","Flight, recording and journeys","Branching and particle motion","Linked views and measurements","Orbit search and parameter maps","Keyframes and movie rendering","Prints, clouds and meshes"};
class Destination final:public QPushButton{
    int n;
    QColor on;
public:
    Destination(int index,QColor chosen):QPushButton(spaces[index]),n(index),on(chosen){
        setCheckable(true);setCursor(Qt::PointingHandCursor);setAccessibleName(spaces[n]);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);setFixedHeight(58);
        setAttribute(Qt::WA_Hover);
        setToolTip(titles[n]+"  ·  "+purpose[n]+"    Ctrl+"+QString::number(n+1));
        setStyleSheet("background:transparent;border:none;");
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        bool label=width()>=68 && height()>=54;
        bool live=underMouse()||hasFocus();
        QColor ink=isChecked()?on:live?Armistice::Palette::PRUINA:Armistice::Palette::CINIS;
        // The fleet's nav row: a faint ground and an identity bar on the chosen one.
        if(isChecked()||live)p.fillRect(rect(),QColor(255,255,255,isChecked()?10:hasFocus()?15:6));
        if(isChecked())p.fillRect(0,0,2,height(),on);
        p.setPen(QPen(ink,1.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.setBrush(Qt::NoBrush);
        p.save();p.translate(width()*.5,height()*.5-(label?8:0));
        if(n==0){for(int j=0;j<3;++j){p.drawEllipse(QRectF(-11,-5,22,10));p.rotate(60);}}
        if(n==1){
            QPainterPath path;path.moveTo(-10,9);path.cubicTo(1,14,-6,-14,7,-10);
            p.drawPath(path);p.drawLine(-7,-2,3,-2);p.drawLine(3,3,10,10);p.drawLine(10,3,3,10);
        }
        if(n==2){p.drawPolygon(QPolygonF{{-11,1},{10,-10},{2,11},{-2,3}});p.drawLine(-2,3,10,-10);}
        if(n==3){
            for(int j=0;j<3;++j){p.drawLine(0,0,0,-6);p.drawLine(0,-6,-4,-10);p.drawLine(0,-6,4,-10);p.rotate(120);}
        }
        if(n==4){QPainterPath e;e.moveTo(-12,0);e.quadTo(0,-15,12,0);e.quadTo(0,15,-12,0);p.drawPath(e);p.drawEllipse(QPoint(),4,4);}
        if(n==5){p.drawEllipse(QPoint(-2,-2),8,8);p.drawLine(4,4,11,11);p.drawLine(-6,0,-2,-4);p.drawLine(-2,-4,1,-2);}
        if(n==6){p.drawRoundedRect(-11,-8,22,16,2,2);p.drawPolygon(QPolygonF{{-2,-4},{4,0},{-2,4}});}
        if(n==7){p.drawPolygon(QPolygonF{{0,-11},{10,-5},{10,6},{0,11},{-10,6},{-10,-5}});
            p.drawLine(-10,-5,0,0);p.drawLine(0,0,10,-5);p.drawLine(0,0,0,11);}
        p.restore();
        if(label){
            QFont f(QString::fromLatin1(Armistice::Fonts::BODY));f.setPixelSize(11);f.setWeight(QFont::DemiBold);p.setFont(f);
            p.drawText(0,height()/2+9,width(),16,Qt::AlignCenter,titles[n]);
        }
    }
};
}
QIcon materialIcon(int i){
    QPixmap icon(66,66);icon.fill(Qt::transparent);
    QColor pigment(QStringList{"#8cbdf2","#ffb74d","#67d7dd","#888694","#de80ff","#f4d6ad","#4fd49b","#eb744e","#e7dfd6","#ffa64d","#bbaeb8"}[i]);
    QPainter p(&icon);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
    QRadialGradient g(32,32,31,21,15);
    g.setColorAt(0,pigment.lighter(200));g.setColorAt(.32,pigment);
    g.setColorAt(.84,pigment.darker(315));g.setColorAt(1,pigment.lighter(116));
    p.setBrush(g);
    if(i==0||i==4||i>=9){
        for(int j=0;j<108;++j){
            double a=j*2.39996,r=sqrt(j)*2.75;
            p.drawEllipse(QPointF(33+r*cos(a),33+r*sin(a)),i>=9?4.:2.25,i>=9?4.:2.25);
        }
    }else{
        p.drawEllipse(QRectF(2,2,62,62));
        if(i==8){p.setPen(QPen(QColor("#70676c"),2));p.drawPolyline(QPolygonF{{8,15},{24,28},{35,24},{53,49}});}
    }
    p.end();return QIcon(icon);
}

void ArchitectusStudio::buildShell(QVBoxLayout* col){
    // Mast: identity, source and the four scene actions. One slim band.
    mast=new QWidget;mast->setObjectName("mast");mast->setAttribute(Qt::WA_StyledBackground,true);
    mast->setStyleSheet("#mast{background:#07060a;border-bottom:1px solid rgba(255,255,255,0.06);}");
    col->addWidget(mast);
    auto actions=row(stack(mast),10);actions->setContentsMargins(14,7,14,7);
    auto sigil=new Armistice::ArmisticeSigil(Armistice::Filament::signature(IDENTITY_LAT,IDENTITY_LAT),accent,30);
    actions->addWidget(sigil);
    auto brand=new QLabel(IDENTITY_LAT);brand->setAlignment(Qt::AlignCenter);
    brand->setStyleSheet(QString("color:%1;font-family:%2;font-weight:700;font-size:15px;letter-spacing:3px;"
        "padding:0px 12px 0px 2px;background:transparent;").arg(tone::on(accent),tone::title()));
    brand->setObjectName("identity"); actions->addWidget(brand);
    systems=new Menu;
    systems->updateAccent(accent);
    systems->setAccessibleName("Attractor system");
    systems->setMinimumHeight(34);
    for(const auto &p:numinosum::presets()) systems->addItem(p.isMap?"Cosmopoiesis":p.name);
    actions->addWidget(systems,3);
    systems->setToolTip("Cosmopoiesis opens the equation lab. Other systems use their own integrators.");
    connect(systems,&Menu::currentIndexChanged,this,&ArchitectusStudio::setSystem);
    auto host=new QWidget;
    actions->addWidget(host,4);
    auto find=new QHBoxLayout(host);find->setContentsMargins(0,0,0,0);find->setSpacing(4);
    auto field=new QWidget;find->addWidget(field,1);
    const QString catalogName=usingSampleCatalog?"Sample entities":"Grand Codex";
    source=search(stack(field),QString("%1  ·  %2 entries").arg(catalogName).arg(catalog.size()),
                  [this](const Entity& e){selectEntity(e);});
    auto draw=quiet("Draw");pin(draw,54);
    draw->setToolTip("Draw a random entry from the current catalog");
    connect(draw,&Button::clicked,this,[this]{
        selectEntity(catalog[QRandomGenerator::global()->bounded(int(catalog.size()))]);
    });
    find->addWidget(draw);
    host->setMaximumWidth(450);
    systems->setMaximumWidth(260);
    actions->addStretch(1);
    auto buttons=new QWidget;
    buttons->setFixedWidth(340);auto tools=row(stack(buttons));actions->addWidget(buttons);
    auto open=action(tools,"Open",[this]{openRecipe(QFileDialog::getOpenFileName(this,"Open scene or cloud",{},"NUMINOSUM (*.png *.json *.ply)"));});
    open->setToolTip("Open a print, scene, scout sheet or point cloud");
    tools->setStretch(0,6);
    compare=button("Compare",true);
    compare->setToolTip("Freeze the left side, then edit the right. Drag the divider to compare. Each cloud fits its own cube.");
    connect(compare,&Button::clicked,this,[this](bool on){
        if(on) pinnedName=(current.name.isEmpty()?QString("Custom"):current.name)+" / "+materials[canvas->finish.material];
        canvas->pin(on);
        compare->setChecked(canvas->comparing());
        compare->setText(canvas->comparing()?"Unpin":"Compare");
        updateView();
    });
    tools->addWidget(compare,9);
    exportButton=button("Export PNG",false,true);
    exportButton->setToolTip("Save the viewport as a reopenable print   Ctrl+E");
    connect(exportButton,&Button::clicked,this,&ArchitectusStudio::screenshot);
    tools->addWidget(exportButton,11);
    // Quiet: the inspector beside it already shows whether it is open.
    collapse=quiet("Tools");collapse->setCheckable(true);collapse->setChecked(true);tools->addWidget(collapse,7);
    collapse->setToolTip("Show or hide the inspector   Ctrl+B");
    auto content=row(col,0);col->setStretch(2,1);
    // Workspace rail: eight destinations stacked from the top.
    switcher=new QWidget;switcher->setObjectName("switcher");switcher->setAttribute(Qt::WA_StyledBackground,true);
    switcher->setStyleSheet("#switcher{background:#07060a;border-right:1px solid rgba(255,255,255,0.06);}");
    content->addWidget(switcher);
    auto nav=stack(switcher);nav->setSpacing(2);nav->setContentsMargins(0,8,1,8);
    for(int i=0;i<8;++i){
        auto tab=tabs[i]=new Destination(i,QColor(tone::on(accent)));nav->addWidget(tab);
        connect(tab,&Button::clicked,this,[this,i]{if(focusMode)focusStage(false);collapse->setChecked(true);setPage(i);});
    }
    nav->addStretch(1);
    auto stage=new QWidget;content->addWidget(stage,1);
    rail=new ArmisticeSidebar(IDENTITY_LAT,376);
    Armistice::setStudioGlow(rail,accent,Armistice::identityColors(IDENTITY_LAT).second,.14);
    // Docked right: the identity edge faces the stage.
    rail->setStyleSheet(rail->styleSheet().replace("border-right","border-left"));
    content->addWidget(rail);
    connect(collapse,&Button::toggled,this,[this](bool on){rail->setVisible(on);resizeTools();});
    buildStage(stack(stage));
    buildRail(rail->contentLayout());
    auto focus=new QShortcut(QKeySequence("F11"),this);
    connect(focus,&QShortcut::activated,this,[this]{focusStage(!focusMode);});
    resizeTools();
}
void ArchitectusStudio::focusStage(bool on){
    focusMode=on;
    for(auto w:{mast,switcher,cameraBar})w->setVisible(!on);
    rail->setVisible(!on && collapse->isChecked());
    layoutWorkspace();canvas->setFocus();
}
void ArchitectusStudio::layoutWorkspace(){
    if(!inspectorTitle)return;
    inspectorTitle->setText(spaces[page]);inspectorSub->setText(purpose[page]);
    bool show=!focusMode;
    // Only views sit under or beside the canvas. Every control lives in the inspector.
    observers->setVisible(show && page==4);
    atlas->setVisible(show && page==5);
    deck->setVisible(show && page==6);
    canvas->showSelection=page==4 && show;
    resizeTools();canvas->update();
}
void ArchitectusStudio::resizeEvent(QResizeEvent* e){
    QMainWindow::resizeEvent(e);resizeTools();
}
bool ArchitectusStudio::eventFilter(QObject* o,QEvent* e){
    if(e->type()==QEvent::Resize){
        if(o==canvas)placeOverlays();
        if(o==atlas)fitMap();
        if(sheet && o==sheet->viewport()){
            // Spread the thumbnails across the pane, so their columns meet the map's edges.
            // The list keeps a few pixels of its own, so leave it that slack or it wraps a column early.
            int w=sheet->viewport()->width()-10,columns=std::max(1,w/124);
            QSize cell(w/columns,102);
            if(sheet->gridSize()!=cell)sheet->setGridSize(cell);
        }
    }
    // Left unaccepted, the wheel goes on to scroll the inspector.
    if(e->type()==QEvent::Wheel && qobject_cast<QComboBox*>(o)){e->ignore();return true;}
    return QMainWindow::eventFilter(o,e);
}
void ArchitectusStudio::fitMap(){
    // The atlas is 128 × 72 samples. Hold that shape instead of stretching it.
    if(!mapPlot || !resultsLayout)return;
    bool beside=resultsLayout->direction()==QBoxLayout::LeftToRight;
    int w=std::clamp(atlas->height()*16/9,160,std::max(160,atlas->width()*11/20));
    int h=std::clamp(atlas->width()*9/16,100,std::max(100,atlas->height()*11/20));
    QSize low=beside?QSize(w,0):QSize(0,h),high=beside?QSize(w,QWIDGETSIZE_MAX):QSize(QWIDGETSIZE_MAX,h);
    if(mapPlot->minimumSize()==low && mapPlot->maximumSize()==high)return;
    mapPlot->setMinimumSize(low);mapPlot->setMaximumSize(high);
}
void ArchitectusStudio::showHint(const QString& text,int seconds){
    hintText=text;hintLive=!text.isEmpty();
    if(seconds>0)hintTimer.start(seconds*1000);else hintTimer.stop();
    placeOverlays();
}
void ArchitectusStudio::placeOverlays(){
    if(!hint)return;
    // A long message shortens in the middle instead of leaving the canvas.
    hint->ensurePolished();
    hint->setText(hint->fontMetrics().elidedText(hintText,Qt::ElideMiddle,std::max(40,canvas->width()-42)));
    hint->adjustSize();
    hint->move(12,canvas->height()-hint->height()-12);
    hint->setVisible(hintLive && !focusMode && canvas->height()>=300);
}
void ArchitectusStudio::resizeTools(){
    if(!inspectorTitle)return;
    bool narrow=width()<1170;
    rail->setFixedWidth(narrow?344:width()<1500?376:400);
    switcher->setFixedWidth(narrow?56:76);
    for(auto t:tabs)t->setFixedHeight(narrow?46:58);
    mast->findChild<QLabel*>("identity")->setVisible(width()>=1100);
    int margin=narrow?18:24;rail->contentLayout()->setContentsMargins(margin,20,margin,20);
    bool shortView=height()<820;
    timeline->setFixedHeight(shortView?76:100);
    timeline->setIconSize(shortView?QSize(64,36):QSize(96,54));
    code->setFixedHeight(shortView?84:118);
    int stageWidth=width()-(rail->isHidden()?0:rail->width())-(switcher->isHidden()?0:switcher->width());
    // Four plots share the stage width at the 420 × 320 shape of their images.
    observers->setFixedHeight(std::clamp(int((stageWidth-39)/4/1.3125)+14,118,236));
    if(auto split=qobject_cast<QSplitter*>(atlasPane)){
        bool wide=stageWidth>830;
        split->setOrientation(wide?Qt::Horizontal:Qt::Vertical);
        resultsLayout->setDirection(wide?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
        if(page==5 && !focusMode){
            int extent=wide?stageWidth:std::max(330,height()-124);
            int second=wide?std::clamp(int(extent*.42),300,640):std::clamp(int(extent*.40),150,320);
            // Fit once per layout so a dragged divider stays where it was left.
            QString key=QString("%1/%2").arg(wide).arg(extent);
            if(split->property("fit").toString()!=key){split->setProperty("fit",key);split->setSizes({extent-second,second});}
        }else split->setProperty("fit",QString());
        fitMap();
    }
    placeOverlays();
}
