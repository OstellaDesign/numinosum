/*
 * numinosum_canvas.cpp -- Modern-GL point cloud + orbit camera.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include "numinosum_canvas.h"

#include <QMouseEvent>
#include <QWheelEvent>
#include <cmath>

static const char *kVertSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aCol;
uniform mat4 uMVP;
uniform float uPointSize;
out vec3 vCol;
void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
    gl_PointSize = uPointSize;
    vCol = aCol;
}
)";

static const char *kFragSrc = R"(
#version 330 core
in vec3 vCol;
out vec4 FragColor;
void main() {
    /* Soft circular sprite -- discard outside unit disc. */
    vec2 c = gl_PointCoord * 2.0 - 1.0;
    float d2 = dot(c, c);
    if (d2 > 1.0) discard;
    float a = 1.0 - smoothstep(0.6, 1.0, sqrt(d2));
    FragColor = vec4(vCol, a);
}
)";

NuminosumCanvas::NuminosumCanvas(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(400, 400);
    setFocusPolicy(Qt::StrongFocus);
    m_rotateTimer.setInterval(16);
    connect(&m_rotateTimer, &QTimer::timeout, this, [this]() {
        if (m_autoRotate && m_nPoints > 0) {
            m_azimuth += m_rotateSpeed;
            update();
        }
    });
    m_rotateTimer.start();
}

NuminosumCanvas::~NuminosumCanvas() {
    makeCurrent();
    if (m_vao.isCreated()) m_vao.destroy();
    if (m_vbo.isCreated()) m_vbo.destroy();
    if (m_cbo.isCreated()) m_cbo.destroy();
    delete m_prog;
    doneCurrent();
}

void NuminosumCanvas::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(5.0f / 255.0f, 4.0f / 255.0f, 4.0f / 255.0f, 1.0f);   /* VOID */
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(0x8642); /* GL_PROGRAM_POINT_SIZE */

    m_prog = new QOpenGLShaderProgram;
    m_prog->addShaderFromSourceCode(QOpenGLShader::Vertex, kVertSrc);
    m_prog->addShaderFromSourceCode(QOpenGLShader::Fragment, kFragSrc);
    if (!m_prog->link()) {
        qWarning("NUMINOSUM shader link failed: %s",
                 m_prog->log().toUtf8().constData());
    }

    /* Core profile 3.3 REQUIRES a bound VAO for any draw call. Without
       this the VBO bindings are silently ignored and nothing renders. */
    m_vao.create();
    m_vbo.create();
    m_cbo.create();
}

void NuminosumCanvas::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
}

void NuminosumCanvas::uploadVBO() {
    if (m_pendingPts.empty() || m_pendingCols.empty()) {
        m_nPoints = 0;
        return;
    }
    m_vbo.bind();
    m_vbo.allocate(m_pendingPts.data(),
                   static_cast<int>(m_pendingPts.size() * sizeof(float)));
    m_vbo.release();
    m_cbo.bind();
    m_cbo.allocate(m_pendingCols.data(),
                   static_cast<int>(m_pendingCols.size() * sizeof(float)));
    m_cbo.release();
    m_nPoints = static_cast<int>(m_pendingPts.size() / 3);

    /* Recenter camera on cloud centroid. */
    double cx = 0, cy = 0, cz = 0;
    for (int i = 0; i < m_nPoints; ++i) {
        cx += m_pendingPts[i * 3 + 0];
        cy += m_pendingPts[i * 3 + 1];
        cz += m_pendingPts[i * 3 + 2];
    }
    if (m_nPoints > 0) {
        m_target = QVector3D(
            static_cast<float>(cx / m_nPoints),
            static_cast<float>(cy / m_nPoints),
            static_cast<float>(cz / m_nPoints));
    }

    m_pendingPts.clear();
    m_pendingCols.clear();
    m_pendingUpload = false;
}

void NuminosumCanvas::paintGL() {
    if (m_pendingUpload) uploadVBO();

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (m_nPoints < 1 || !m_prog) return;

    /* Build MVP. Right-handed, Y up. */
    QMatrix4x4 proj;
    const float aspect = static_cast<float>(width()) / std::max(1, height());
    proj.perspective(45.0f, aspect, 0.1f, 10000.0f);

    QMatrix4x4 view;
    view.translate(0.0f, 0.0f, -m_camDist);
    view.rotate(m_elevation, 1, 0, 0);
    view.rotate(m_azimuth,   0, 1, 0);
    view.translate(-m_target);

    const QMatrix4x4 mvp = proj * view;

    m_prog->bind();
    m_prog->setUniformValue("uMVP", mvp);
    m_prog->setUniformValue("uPointSize", m_pointSize);

    m_vao.bind();

    m_vbo.bind();
    m_prog->enableAttributeArray(0);
    m_prog->setAttributeBuffer(0, GL_FLOAT, 0, 3, 0);

    m_cbo.bind();
    m_prog->enableAttributeArray(1);
    m_prog->setAttributeBuffer(1, GL_FLOAT, 0, 3, 0);

    glDrawArrays(GL_POINTS, 0, m_nPoints);

    m_vbo.release();
    m_cbo.release();
    m_vao.release();
    m_prog->release();
}

void NuminosumCanvas::setData(const std::vector<float> &points,
                              const std::vector<float> &colors, int n)
{
    m_pendingPts = points;
    m_pendingCols = colors;
    m_pendingUpload = true;
    (void)n;
    update();
}

void NuminosumCanvas::setCamDistance(float d) {
    m_camDist = std::clamp(d, 0.5f, 5000.0f);
    update();
}

void NuminosumCanvas::setPointSize(float s) {
    m_pointSize = std::clamp(s, 0.5f, 12.0f);
    update();
}

void NuminosumCanvas::setAutoRotate(bool on) {
    if (m_autoRotate == on) return;
    m_autoRotate = on;
    emit autoRotateChanged(on);
}

void NuminosumCanvas::resetCamera() {
    m_azimuth   = 45.0f;
    m_elevation = 30.0f;
    update();
}

void NuminosumCanvas::mousePressEvent(QMouseEvent *ev) {
    if (ev->button() == Qt::LeftButton) {
        m_lastLeft = ev->pos();
        m_draggingLeft = true;
        setAutoRotate(false);
    } else if (ev->button() == Qt::RightButton) {
        m_lastRight = ev->pos();
        m_draggingRight = true;
    }
}

void NuminosumCanvas::mouseReleaseEvent(QMouseEvent *ev) {
    if (ev->button() == Qt::LeftButton)  m_draggingLeft  = false;
    if (ev->button() == Qt::RightButton) m_draggingRight = false;
}

void NuminosumCanvas::mouseMoveEvent(QMouseEvent *ev) {
    if (m_draggingLeft) {
        const int dx = ev->pos().x() - m_lastLeft.x();
        const int dy = ev->pos().y() - m_lastLeft.y();
        m_azimuth   += dx * 0.4f;
        m_elevation = std::clamp(m_elevation + dy * 0.4f, -89.0f, 89.0f);
        m_lastLeft = ev->pos();
        update();
    }
    if (m_draggingRight) {
        const int dx = ev->pos().x() - m_lastRight.x();
        const int dy = ev->pos().y() - m_lastRight.y();
        const float scale = m_camDist * 0.002f;
        const float azRad = m_azimuth * static_cast<float>(M_PI) / 180.0f;
        m_target.setX(m_target.x() - dx * scale * std::cos(azRad));
        m_target.setZ(m_target.z() + dx * scale * std::sin(azRad));
        m_target.setY(m_target.y() + dy * scale);
        m_lastRight = ev->pos();
        update();
    }
}

void NuminosumCanvas::wheelEvent(QWheelEvent *ev) {
    const float delta = ev->angleDelta().y();
    const float factor = (delta > 0) ? 0.9f : 1.1f;
    setCamDistance(m_camDist * factor);
    ev->accept();
}
