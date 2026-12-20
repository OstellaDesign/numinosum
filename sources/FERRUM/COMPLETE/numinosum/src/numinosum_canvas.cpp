/*
 * numinosum_canvas.cpp -- Raster point cloud and orbit camera.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include "numinosum_canvas.h"

#include <QMatrix4x4>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr QRgb kBackground = qRgb(5, 4, 4);
constexpr float kDegreesToRadians = 0.01745329252f;
}

NuminosumCanvas::NuminosumCanvas(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(400, 400);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_rotateTimer.setInterval(32);
    connect(&m_rotateTimer, &QTimer::timeout, this, [this]() {
        if (m_autoRotate && !m_colors.empty() && isVisible()) {
            m_azimuth += 0.36f;
            invalidateFrame();
        }
    });
    m_rotateTimer.start();
}

void NuminosumCanvas::invalidateFrame() {
    m_frameDirty = true;
    update();
}

void NuminosumCanvas::paintEvent(QPaintEvent *) {
    const QImage image = canvasImage();
    QPainter painter(this);
    if (image.isNull()) {
        painter.fillRect(rect(), QColor::fromRgb(kBackground));
        return;
    }
    painter.drawImage(QPoint(0, 0), image);
}

QImage NuminosumCanvas::canvasImage() {
    renderFrame();
    return m_frame;
}

void NuminosumCanvas::renderFrame() {
    const qreal scale = devicePixelRatioF();
    const QSize pixels = size() * scale;
    if (pixels.isEmpty()) {
        m_frame = QImage();
        return;
    }
    if (!m_frameDirty && m_frame.size() == pixels && m_frame.devicePixelRatio() == scale) return;
    if (m_frame.size() != pixels) m_frame = QImage(pixels, QImage::Format_RGB32);
    if (m_frame.isNull()) return;

    m_frame.setDevicePixelRatio(scale);
    m_frame.fill(kBackground);
    m_frameDirty = false;
    if (m_colors.empty()) return;

    const int rows = pixels.height();
    const int columns = pixels.width();
    m_depth.resize(static_cast<size_t>(rows) * columns);
    std::fill(m_depth.begin(), m_depth.end(), std::numeric_limits<float>::infinity());
    auto *base = reinterpret_cast<QRgb *>(m_frame.bits());
    const qsizetype stride = m_frame.bytesPerLine() / sizeof(QRgb);

    QMatrix4x4 projection;
    projection.perspective(45.0f, static_cast<float>(columns) / rows, 0.1f, 10000.0f);
    QMatrix4x4 view;
    view.translate(0.0f, 0.0f, -m_camDist);
    view.rotate(m_elevation, 1, 0, 0);
    view.rotate(m_azimuth, 0, 1, 0);
    view.translate(-m_target);
    const QMatrix4x4 mvp = projection * view;
    const float *matrix = mvp.constData();   // Column-major.
    const float radius = std::max(1.0f, m_pointSize) * 0.5f;
    const float inverseRadius = 1.0f / radius;

    for (size_t i = 0; i < m_colors.size(); ++i) {
        const float x = (*m_points)[i * 3];
        const float y = (*m_points)[i * 3 + 1];
        const float z = (*m_points)[i * 3 + 2];
        const float w = matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15];
        if (!(w > 0.0f)) continue;
        const float clipX = matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12];
        const float clipY = matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13];
        const float clipZ = matrix[2] * x + matrix[6] * y + matrix[10] * z + matrix[14];
        if (!(std::abs(clipX) <= w && std::abs(clipY) <= w && std::abs(clipZ) <= w)) continue;

        const float inverseW = 1.0f / w;
        const float centerX = columns * 0.5f * (1.0f + clipX * inverseW);
        const float centerY = rows * 0.5f * (1.0f - clipY * inverseW);
        const float depth = clipZ * inverseW;
        const int left = std::max(0, static_cast<int>(std::floor(centerX - radius)));
        const int right = std::min(columns, static_cast<int>(std::ceil(centerX + radius)));
        const int top = std::max(0, static_cast<int>(std::floor(centerY - radius)));
        const int bottom = std::min(rows, static_cast<int>(std::ceil(centerY + radius)));
        const QRgb color = m_colors[i];

        for (int row = top; row < bottom; ++row) {
            const float dy = (row + 0.5f - centerY) * inverseRadius;
            const float dy2 = dy * dy;
            QRgb *line = base + row * stride;
            float *depthLine = m_depth.data() + static_cast<size_t>(row) * columns;
            for (int column = left; column < right; ++column) {
                if (depth >= depthLine[column]) continue;
                const float dx = (column + 0.5f - centerX) * inverseRadius;
                const float distance2 = dx * dx + dy2;
                if (distance2 >= 1.0f) continue;
                depthLine[column] = depth;
                if (distance2 <= 0.36f) {
                    line[column] = color;
                    continue;
                }
                // Match the original point shader's smooth outer edge.
                const float edge = (std::sqrt(distance2) - 0.6f) / 0.4f;
                const float opacity = 1.0f - edge * edge * (3.0f - 2.0f * edge);
                const float background = 1.0f - opacity;
                const QRgb underneath = line[column];
                line[column] = qRgb(qRound(qRed(color) * opacity + qRed(underneath) * background),
                                    qRound(qGreen(color) * opacity + qGreen(underneath) * background),
                                    qRound(qBlue(color) * opacity + qBlue(underneath) * background));
            }
        }
    }
}

void NuminosumCanvas::setData(numinosum::Buffer points,
                              numinosum::Buffer colors, int n)
{
    const size_t count = std::min({static_cast<size_t>(std::max(n, 0)), points ? points->size() / 3 : size_t(0), colors ? colors->size() / 3 : size_t(0)});
    m_points = points;
    m_colors.resize(count);
    if (count > 0) {
        double cx = 0.0, cy = 0.0, cz = 0.0;
        for (size_t i = 0; i < count; ++i) {
            const size_t component = i * 3;
            cx += (*points)[component];
            cy += (*points)[component + 1];
            cz += (*points)[component + 2];
            m_colors[i] = qRgb(qRound(std::clamp((*colors)[component], 0.0f, 1.0f) * 255.0f),
                               qRound(std::clamp((*colors)[component + 1], 0.0f, 1.0f) * 255.0f),
                               qRound(std::clamp((*colors)[component + 2], 0.0f, 1.0f) * 255.0f));
        }
        m_target = QVector3D(static_cast<float>(cx / count), static_cast<float>(cy / count),
                             static_cast<float>(cz / count));
    }
    invalidateFrame();
}

void NuminosumCanvas::setCamDistance(float distance) {
    m_camDist = std::clamp(distance, 0.5f, 5000.0f);
    invalidateFrame();
}

void NuminosumCanvas::setPointSize(float size) {
    m_pointSize = std::clamp(size, 0.5f, 12.0f);
    invalidateFrame();
}

void NuminosumCanvas::setAutoRotate(bool on) {
    if (m_autoRotate == on) return;
    m_autoRotate = on;
    emit autoRotateChanged(on);
}

void NuminosumCanvas::resetCamera() {
    m_azimuth = 45.0f;
    m_elevation = 30.0f;
    invalidateFrame();
}

void NuminosumCanvas::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_lastLeft = event->pos();
        m_draggingLeft = true;
        setAutoRotate(false);
    } else if (event->button() == Qt::RightButton) {
        m_lastRight = event->pos();
        m_draggingRight = true;
    }
}

void NuminosumCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) m_draggingLeft = false;
    if (event->button() == Qt::RightButton) m_draggingRight = false;
}

void NuminosumCanvas::mouseMoveEvent(QMouseEvent *event) {
    if (m_draggingLeft) {
        const QPoint delta = event->pos() - m_lastLeft;
        m_azimuth += delta.x() * 0.4f;
        m_elevation = std::clamp(m_elevation + delta.y() * 0.4f, -89.0f, 89.0f);
        m_lastLeft = event->pos();
        invalidateFrame();
    }
    if (m_draggingRight) {
        const QPoint delta = event->pos() - m_lastRight;
        const float scale = m_camDist * 0.002f;
        const float azimuth = m_azimuth * kDegreesToRadians;
        m_target.setX(m_target.x() - delta.x() * scale * std::cos(azimuth));
        m_target.setZ(m_target.z() + delta.x() * scale * std::sin(azimuth));
        m_target.setY(m_target.y() + delta.y() * scale);
        m_lastRight = event->pos();
        invalidateFrame();
    }
}

void NuminosumCanvas::wheelEvent(QWheelEvent *event) {
    const int delta = event->angleDelta().y();
    if (delta == 0) return;
    setCamDistance(m_camDist * (delta > 0 ? 0.9f : 1.1f));
    event->accept();
}
