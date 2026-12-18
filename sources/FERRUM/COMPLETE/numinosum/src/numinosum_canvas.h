#pragma once
/*
 * numinosum_canvas.h -- OpenGL point-cloud widget with orbit camera.
 *
 * Ports AttractorGLWidget from numinosum.py. Uses modern Qt6 OpenGL
 * (QOpenGLWidget + QOpenGLFunctions + QOpenGLBuffer + QOpenGLShaderProgram)
 * instead of fixed-function GL. Draws N points with per-vertex RGB colors.
 * Orbit camera: left-drag rotates, right-drag pans, wheel zooms. Auto-rotate
 * when no mouse interaction.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include <QMatrix4x4>
#include <QOpenGLBuffer>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QPoint>
#include <QTimer>
#include <QVector3D>

class NuminosumCanvas : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit NuminosumCanvas(QWidget *parent = nullptr);
    ~NuminosumCanvas();

    /* Upload new point cloud. points is interleaved xyzxyz..., colors rgbrgb... */
    void setData(const std::vector<float> &points,
                 const std::vector<float> &colors,
                 int n);

    void setCamDistance(float d);
    void setPointSize(float s);
    void setAutoRotate(bool on);
    bool autoRotate() const { return m_autoRotate; }
    void resetCamera();
    float camDistance() const { return m_camDist; }

signals:
    void autoRotateChanged(bool on);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

    void mousePressEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void wheelEvent(QWheelEvent *ev) override;

private:
    void uploadVBO();

    /* GPU state */
    QOpenGLShaderProgram *m_prog = nullptr;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer m_cbo{QOpenGLBuffer::VertexBuffer};
    int  m_nPoints = 0;
    bool m_pendingUpload = false;
    std::vector<float> m_pendingPts;
    std::vector<float> m_pendingCols;

    /* Camera */
    float     m_camDist = 60.0f;
    float     m_azimuth = 45.0f;
    float     m_elevation = 30.0f;
    QVector3D m_target{0, 0, 0};
    float     m_pointSize = 1.6f;

    /* Interaction */
    QPoint m_lastLeft;
    QPoint m_lastRight;
    bool   m_draggingLeft = false;
    bool   m_draggingRight = false;

    /* Auto-rotate */
    bool   m_autoRotate = true;
    float  m_rotateSpeed = 0.18f;
    QTimer m_rotateTimer;
};
