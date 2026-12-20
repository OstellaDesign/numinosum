#pragma once
#include "numinosum_engine.h"
/*
 * numinosum_canvas.h -- Raster point-cloud widget with orbit camera.
 *
 * Draws depth-tested, soft points with per-vertex RGB colors into a QImage.
 * Orbit camera: left-drag rotates, right-drag pans, wheel zooms. Auto-rotate
 * when no mouse interaction.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include <QImage>
#include <QPoint>
#include <QTimer>
#include <QVector3D>
#include <QWidget>

#include <vector>

class NuminosumCanvas : public QWidget {
    Q_OBJECT
public:
    explicit NuminosumCanvas(QWidget *parent = nullptr);

    /* Set the point cloud. Points and colors are interleaved XYZ and RGB triples. */
    void setData(numinosum::Buffer points,
                 numinosum::Buffer colors,
                 int n);

    void setCamDistance(float d);
    void setPointSize(float s);
    void setAutoRotate(bool on);
    bool autoRotate() const { return m_autoRotate; }
    void resetCamera();
    float camDistance() const { return m_camDist; }
    QImage canvasImage();

signals:
    void autoRotateChanged(bool on);

protected:
    void paintEvent(QPaintEvent *event) override;

    void mousePressEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void wheelEvent(QWheelEvent *ev) override;

private:
    void invalidateFrame();
    void renderFrame();

    numinosum::Buffer m_points;
    std::vector<QRgb> m_colors;
    std::vector<float> m_depth;
    QImage m_frame;
    bool m_frameDirty = true;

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
    QTimer m_rotateTimer;
};
