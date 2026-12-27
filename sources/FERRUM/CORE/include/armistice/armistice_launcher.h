/*
 * ARMISTICE LAUNCHER -- Phyllotactic Bloom Splash Screen
 * Filament projects the golden-angle spiral onto the app's own flower.
 *
 * AUTHOR: Star Seeker
 * IDENTITY: Interpres
 */

#ifndef ARMISTICE_LAUNCHER_H
#define ARMISTICE_LAUNCHER_H

#include "armistice_filament.h"
#include <QMainWindow>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QColor>
#include <QGraphicsOpacityEffect>
#include <memory>
#include <functional>

class QPainter;

class ArmisticeLauncher : public QMainWindow {
    Q_OBJECT
public:
    explicit ArmisticeLauncher(
        const QString& title,
        const QString& subtitle,
        const QString& identityLat = "INTERPRES",
        const QString& launchText = "[1] INITIALIZE SEQUENCE",
        QWidget* parent = nullptr
    );

    virtual void launchAction();

signals:
    void launched(const QString& filepath);

protected:
    virtual QString bloomKey() const { return m_identityLat; }
    void showEvent(QShowEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private slots:
    void tickBloom();
    void tickFadeIn();
    void tickPulse();

private:
    void buildUi(const QString& title, const QString& subtitle, const QString& launchText);
    QString gradientHtml(const QString& text);
    void syncMotionState();
    void finishEntrance();

    // Identity
    QString m_identityLat;
    QColor m_c1, m_c2;

    std::unique_ptr<Armistice::Filament::Bloom> m_bloom;

    // Animation state
    QTimer* m_bloomTimer = nullptr;
    QTimer* m_fadeTimer = nullptr;
    QTimer* m_pulseTimer = nullptr;
    int m_animFrame = 0;
    static constexpr int ANIM_MAX = Armistice::Filament::FrameCount;
    bool m_animActive = true;
    double m_fadeVal = 0.0;
    double m_pulsePhase = 0.0;

    QGraphicsOpacityEffect* m_titleOpacity = nullptr;
    int m_titleAlphaKey = 256;
    int m_minTitleAlphaKey = 166;

    // UI elements
    QWidget* m_centralWidget = nullptr;
    QLabel* m_titleLabel = nullptr;
    QPushButton* m_btnLoad = nullptr;
    QPushButton* m_btnQuit = nullptr;
    QGraphicsOpacityEffect* m_centralOpacity = nullptr;

    // Identity-derived button colors
    QColor m_btnRest;
    QColor m_btnHover;
    QColor m_orgBorder;
    QColor m_orgHover;
    QColor m_quitHover;
    QColor m_quitPressed;

    // Window placement and drag
    bool m_startupPlaced = false;
    QPoint m_dragPos;
    bool m_dragging = false;
    int m_escCount = 0;

    // Detach lifecycle callbacks before other members and QWidget tear down.
    std::unique_ptr<QObject> m_animationObserver;
};

namespace Armistice {
// Runs a single-launch studio. The caller retains its launcher and any
// special argument handling. The factory transfers the top-level window.
int runApp(ArmisticeLauncher& launcher, std::function<QMainWindow*(const QString&)> factory);
}

#endif
