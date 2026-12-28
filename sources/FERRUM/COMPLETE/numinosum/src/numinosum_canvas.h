#pragma once
#include "sculpture.h"
#include <QElapsedTimer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLWidget>
#include <QOpenGLBuffer>
#include <QOpenGLFramebufferObject>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QSet>
#include <QTimer>
#include <QVector3D>

class NuminosumCanvas final : public QOpenGLWidget, protected QOpenGLExtraFunctions {
    Q_OBJECT
public:
    explicit NuminosumCanvas(QWidget* parent=nullptr);
    ~NuminosumCanvas() override;
    enum Motion { Orbit, Fly, Descent, Witness };
    struct Finish {
        int material=0;
        float grain=2.6f, cut=-1.8f, threshold=.44f, exposure=1.25f, light=125;
        float rough=.34f, fill=.65f, scatter=.6f, bloom=.12f, focus=3.4f, aperture=0;
        float cutX=-1.01f,cutY=-1.01f,cutZ=-1.01f;
        int palette=0, emission=0, trails=1, streams=1;
        QVector3D low{.08f,.29f,.65f},high{1,.65f,.14f};
        float seconds=0, life=4, gravity=.08f,wind=.04f, friction=.35f, turbulence=.05f, pull=.08f;
        bool animate=false;
    } finish;
    struct Camera {
        QVector3D pos;
        float yaw,pitch,distance;
        int mode;
        double index;
    };
    Camera camera() const {return {position(),yaw,pitch,distance,mode,index};}
    void restoreCamera(const Camera&);
    void focusPoint(int i,bool enter=false);
    QImage photograph(QSize size);
    bool frozen=false;
    float breathPhase()const{return phase;}
    void setPhase(float f){phase=f;update();}
    int selected=-1;
    bool showSelection=false;
    void setData(numinosum::Buffer pts,numinosum::Buffer colors,numinosum::Volume field);
    void setMotion(int mode);
    void setNavigator(bool on);
    bool eventFilter(QObject*,QEvent*) override;
    void setAutoRotate(bool playing);
    void setBreathing(bool on) {breathing=on; phase=0; update();}
    void resetCamera();
    void pin(bool on);
    void setSpeed(float value) { speed=value; }
    void look(float yaw,float pitch);
    int motion() const {return mode;}
    bool autoRotate() const {return running;}
    bool comparing() const {return bool(reference.field);}
    bool ready() const {return live.field && error.isEmpty() && screen && screen->isLinked();}
    QString diagnostic() const {return error;}
    QVector3D position() const;
    float speed=1,fov=45;
    float seam=.5f;

signals:
    void autoRotateChanged(bool);
    void motionChanged(int);
    void picked(int index);
    void failed(const QString&);
protected:
    void resizeEvent(QResizeEvent*) override;
    void initializeGL() override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
    void focusOutEvent(QFocusEvent*) override;

private:
    struct Cloud {
        numinosum::Buffer points,colors;
        numinosum::Volume field;
        QOpenGLBuffer xyz,rgb;
        GLuint texture=0;
        bool dirty=true;
        Finish style;
    } live,reference;
    void upload(Cloud&);
    void render(Cloud&,int,int);
    void cleanup();
    void tick(float);
    void dive(QPointF,bool pick=false);
    void setAngles(float yaw,float pitch);
    QVector3D forward() const;
    QVector3D right() const;
    QVector3D sample(int i) const;
    std::unique_ptr<QOpenGLShaderProgram> screen,dots,post;
    std::unique_ptr<QOpenGLFramebufferObject> film;
    GLuint tile=0;
    QSize frame,area;
    QPoint offset;
    QOpenGLVertexArrayObject vao;
    std::unique_ptr<QOpenGLFramebufferObject> hdr;
    void updateNavigator();
    QWidget* navigator=nullptr;
    bool showNavigator=true;
    QString error;
    QTimer timer;
    QElapsedTimer clock;
    QSet<int> keys;
    QVector3D eye, target, end, origin;
    QPoint last;
    int mode=Orbit;
    bool running=true, draggingSeam=false, breathing=false;
    bool dragNeedsFrame=false;
    float phase=0;
    float yaw=-33, pitch=-19, distance=3.4f, progress=0;
    double index=0;
    float lensValue()const;
};
