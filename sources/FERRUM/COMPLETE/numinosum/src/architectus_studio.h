#pragma once

#include "numinosum_canvas.h"
#include "numinosum_worker.h"
#include "armistice/armistice_chrome.h"
#include "armistice/armistice_widgets.h"
#include <QMainWindow>
#include <QLineEdit>
#include <QSlider>
#include <QPushButton>
#include <QLabel>
#include <QTimer>
#include <QStackedWidget>
#include <functional>
#include "genesis.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QComboBox>
#include <random>
class Plot;
inline const QStringList materials={"AETHER","AURUM","VITRUM","CINIS","PLASMA","OSSA","JADE","CERA","MARMOR","NEBULA","FUMUS"};
inline const QStringList models={"Ring","Expression · map","Expression · RK4","Magnetic ring","Quaternion Julia","Bicomplex Julia","Julia bulb · 8"};
inline const QStringList spaces={"SCULPTURA","EQUATIO","NAVIGATIO","GENESIS","SPECULUM","INQUISITIO","CINEMA","OPIFICIUM"};

class ArchitectusStudio final : public QMainWindow {
    Q_OBJECT
public:
    static constexpr const char* IDENTITY_LAT="NUMINOSUM";
    explicit ArchitectusStudio(QWidget* parent=nullptr);
    ~ArchitectusStudio() override;
    int exercise(const QString& folder);
protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void closeEvent(QCloseEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;
private:
    using Menu=Armistice::ArmisticeDropdown;
    using Button=QPushButton;
    struct Dial {
        QWidget* row;
        QLabel* label;
        QSlider* slider;
        QLineEdit* edit;
        double low,high;
        int digits;
        std::function<void(double)> changed;
        void show(double value);
    };
    struct Entity {
        QString name;
        double a=0,m=0,e=0;
    };
    void buildShell(QVBoxLayout*);
    void layoutWorkspace();
    void focusStage(bool on);
    void resizeTools();
    QJsonObject captureKey();
    QWidget *mast=nullptr,*switcher=nullptr,*cameraBar=nullptr,*deck=nullptr,*trackPanel=nullptr;
    QWidget *livePanel=nullptr,*atlasPane=nullptr,*viscosityPresets=nullptr;
    QVBoxLayout *filmLayout=nullptr;
    QBoxLayout *resultsLayout=nullptr;
    QLabel *inspectorTitle=nullptr,*inspectorSub=nullptr;
    Button *collapse=nullptr;
    bool focusMode=false,hintLive=false;
    QString modeTip,hintText;
    QTimer hintTimer;
    // Transient guidance over the canvas. seconds<=0 holds it until replaced.
    void showHint(const QString&,int seconds=8);
    void placeOverlays();
    void fitMap();
    void buildRail(QVBoxLayout*);
    void buildSculpture(QVBoxLayout*);
    void buildLab(QVBoxLayout*);
    void buildFlight(QVBoxLayout*);
    void buildStage(QVBoxLayout*);
    // Three action tiers: Quiet text, bordered Command, one tinted Primary per group.
    enum Tier{Quiet,Command,Primary};
    using Toggle=Armistice::ArmisticeToggle;
    Button* button(QString text,bool checkable=false,bool primary=false);
    Button* quiet(QString text);
    Button* tab(QString text);
    Dial* dial(QVBoxLayout*,QString name,double lo,double hi,double value,
               std::function<void(double)>,int digits=3);
    QLineEdit* search(QVBoxLayout*,QString placeholder,std::function<void(const Entity&)>);
    void loadCodex();
    void selectEntity(const Entity&);
    void setSystem(int);
    void setPage(int);
    void refresh();
    void updateRule();
    void updateView();
    void material(int);
    void schedule(bool quick=false);
    void launch();
    void finished(quint64,numinosum::Buffer,numinosum::Buffer,int,bool,bool,numinosum::Volume);
    void shutdown();
    void screenshot();
    void playRoute(bool);
    void blendRoute(int);

    void buildEngine(QVBoxLayout*);
    void buildOptics(QVBoxLayout*);
    void buildGenesis(QVBoxLayout*);
    void buildSpeculum(QVBoxLayout*);
    void buildScout(QVBoxLayout*);
    void buildCinema(QVBoxLayout*);
    void buildForge(QVBoxLayout*);
    void buildPlots(QVBoxLayout*);
    void syncTools();
    void selectModel(int);
    bool compileRule(int);
    void generate(bool rebuild);
    void observe();
    void selectSample(int);
    void scoutStep();
    void mapStep();
    void beginMap();
    void openRecipe(const QString&);
    void embed(QImage&,bool movie=false) const;
    QJsonObject scene() const;
    bool restore(const QJsonObject&,bool quick=false);
    bool showFrame(double,bool quick=true);
    void movie(const QString&,bool encode);
    void meshExport(QString);
    void pointExport(QString);
    void loadCloud(QString);
    void syncShots();
    void captureFlight();
    void composeOrbit(bool dive);
    QTimer flightRecorder;

    Menu* choice(QVBoxLayout*,QStringList,std::function<void(int)>,QString name={});
    Button* make(QString,std::function<void()>,Tier tier=Quiet);
    Button* action(QBoxLayout*,QString,std::function<void()>,Tier tier=Quiet);
    void noteRoute(const QString& text){routeNote->setText(text);routeNote->setVisible(!text.isEmpty());}
    QVBoxLayout* fold(QVBoxLayout*,QString,bool open=false);
    void notes(QVBoxLayout*,QString);
    Toggle* toggle(QVBoxLayout*,QString name,QString tip={});
    template<typename T> Dial* bindValue(QVBoxLayout* box,QString name,double a,double b,T& var,
             std::function<void()> changed={},int digits=3){
        Dial* d=dial(box,name,a,b,double(var),[&var,changed](double v){var=T(v);if(changed)changed();},digits);
        syncs.push_back([d,&var]{d->show(double(var));});
        return d;
    }
    std::vector<std::function<void()>> syncs;
    numinosum::Buffer rawPts,rawColors,points,tints;
    numinosum::Volume rawField,field;
    numinosum::Growth tree;
    int growth=0,count=6500,spores=18,percent=100,random=17,pole=0,chosen=-1;
    int shotFrames=90,frameRate=30,printStep=2,wall=0,shutter=1;
    int mapRow=-1,attempts=0,accepted=0;
    double spread=1.25,position=0;
    bool restoring=false,recording=false;
    QString cloudPath,audioPath;
    QJsonObject mapBase,scoutBase;
    numinosum::Equation mapEq,scoutEq;
    numinosum::State continuation{};
    double mapSpan=1,scoutSpan=1;
    int mapKind=0;
    std::vector<numinosum::State> mapSeeds;
    std::vector<std::pair<int,QPointF>> projections[4];
    QJsonArray shots;
    QTimer growthTimer,scoutTimer,mapTimer,playTimer,formulaTimer;
    std::mt19937 rng;
    Menu *modeBox=nullptr,*branchBox=nullptr,*transformBox=nullptr,*growthBox=nullptr,*emitBox=nullptr;
    Menu *filter=nullptr,*mapMode=nullptr,*resolution=nullptr,*movieSize=nullptr,*distribution=nullptr;
    QWidget *magBox=nullptr,*inverseBox=nullptr,*codeBox=nullptr,*ringBox=nullptr,*projectionBox=nullptr,*observers=nullptr,*atlas=nullptr;
    Plot *plots[4]{},*mapPlot=nullptr,*magnetPad=nullptr;
    QLabel *readout=nullptr,*inspection=nullptr,*scoutInfo=nullptr,*mapInfo=nullptr,*recipeInfo=nullptr,*forgeInfo=nullptr,*takeInfo=nullptr;
    QPlainTextEdit* code=nullptr;
    QLineEdit *word=nullptr,*audioLabel=nullptr;
    QListWidget *sheet=nullptr,*timeline=nullptr;
    Toggle *emitOn=nullptr,*breathe=nullptr,*pigment=nullptr;
    Button *growthPlay=nullptr,*scouting=nullptr,*play=nullptr,*swatches[2]{},*poleTabs[4]{};
    Armistice::ArmisticeDisclosure* forces=nullptr;
    Dial *timeDial=nullptr,*growthDial=nullptr,*frameDial=nullptr,*poleDials[4]{},*sampleDial=nullptr,*pointsDial=nullptr;
    QWidget* rk4StepRow=nullptr;
    QColor accent;
    ArmisticeSidebar* rail=nullptr;
    NuminosumCanvas* canvas=nullptr;
    NuminosumWorker* worker=nullptr;
    QStackedWidget* pages=nullptr;
    Menu* systems=nullptr;
    QLineEdit* source=nullptr;
    QLineEdit* destination=nullptr;
    QLabel *caption=nullptr,*hint=nullptr,*status=nullptr,*ruleNote=nullptr,*routeNote=nullptr;
    Button *tabs[8]{},*finishes[11]{},*colors[3]{},*views[4]{};
    Button *run=nullptr,*compare=nullptr,*route=nullptr,*exportButton=nullptr,*dim=nullptr;
    Button *terms[4][4]{},*patterns[2]{};
    QWidget *rules[4]{},*equations=nullptr,*journey=nullptr,*colorGroup=nullptr,*seedPad=nullptr;
    Dial *coords[3]{},*seed[8]{},*coupling=nullptr,*spin=nullptr,*anchor=nullptr,*rotation=nullptr;
    Button* seedNudge=nullptr;
    Dial *size=nullptr,*density=nullptr,*light=nullptr,*section=nullptr,*mix=nullptr;
    QList<Entity> catalog;
    bool usingSampleCatalog=false;
    Entity current,start,goal;
    numinosum::Equation equation;
    numinosum::ColorMode color=numinosum::COLOR_VELOCITY;
    double viscosity=numinosum::V_VISC;
    int systemId=0, samples=420000,warmup=500,page=0;
    quint64 epoch=0, displayed=0;
    QTimer dispatch,refine,routeTimer;
    bool preview=false,closing=false;
    QString pinnedName;
};
