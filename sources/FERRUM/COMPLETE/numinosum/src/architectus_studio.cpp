/*
 * ARCHITECTUS STUDIO -- Full ARMISTICE chrome + 3D strange-attractor viz.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include "architectus_studio.h"
#include <QMessageBox>
#include "armistice/armistice_paths.h"

#include "armistice/armistice_anim.h"
#include "armistice/armistice_bootstrap.h"   /* identityColors */
#include "armistice/armistice_chrome.h"
#include "armistice/armistice_theme.h"
#include "armistice/armistice_toast.h"       /* ArmisticeGeometry */
#include "armistice/armistice_widgets.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <string>

using Armistice::Palette;
using Armistice::toHex;
using Armistice::ArmisticeDropdown;
using Armistice::ArmisticeIdentityHeader;
using Armistice::ArmisticeSectionLabel;
using Armistice::ArmisticeSigil;

static inline int valToPos(double v, double lo, double hi) {
    const double span = std::max(1e-9, hi - lo);
    return std::clamp(static_cast<int>((v - lo) / span * 1000.0 + 0.5), 0, 1000);
}
static inline double posToVal(int p, double lo, double hi) {
    return lo + (p / 1000.0) * (hi - lo);
}

/* =========================================================================
 * ArchitectusStudio
 * ========================================================================= */

ArchitectusStudio::ArchitectusStudio(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("NUMINOSUM // 3D Strange Attractors");
    applyWindowPreset(this, WindowPreset::Canvas);
    armisticeFramelessSetup(this);
    setStatusBar(nullptr);
    setAttribute(Qt::WA_TranslucentBackground, false);
    /* QA-swarm fix: delete the studio (and its GL context + worker) on close
       instead of leaking a full compute window per launch. The destructor /
       closeEvent above joins the worker thread first, so this is safe. */
    setAttribute(Qt::WA_DeleteOnClose, true);

    QWidget *container = new QWidget;
    setCentralWidget(container);
    QVBoxLayout *rootLayout = new QVBoxLayout(container);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_titleBar = new ArmisticeTitleBar(this, "NUMINOSUM", IDENTITY_LAT);
    rootLayout->addWidget(m_titleBar);

    connect(m_titleBar, &ArmisticeTitleBar::minimizeClicked, this, [this]() {
        ArmisticeAnim::minimize(this);
    });
    connect(m_titleBar, &ArmisticeTitleBar::maximizeClicked, this, [this]() {
        if (isMaximized()) ArmisticeAnim::unmaximize(this);
        else               ArmisticeAnim::maximize(this);
    });
    connect(m_titleBar, &ArmisticeTitleBar::closeClicked, this, [this]() {
        ArmisticeAnim::closeFade(this);   // fade-to-void, mirror of minimize
    });

    QWidget *content = new QWidget;
    QHBoxLayout *contentLayout = new QHBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    rootLayout->addWidget(content, 1);

    const auto [identityC1, identityC2] = Armistice::identityColors(IDENTITY_LAT);

    m_sidebar = new ArmisticeSidebar(IDENTITY_LAT);
    if (!Armistice::prefersHighContrast()) {
        const QColor rail(0x07, 0x06, 0x0a);
        m_sidebar->setStyleSheet(QStringLiteral(
            "ArmisticeSidebar {background:qradialgradient(cx:0.50,cy:0.08,radius:0.52,"
            "fx:0.50,fy:0.08,stop:0 %1,stop:0.43 %2,stop:0.90 %3,stop:1 %3);"
            "border:none; border-right:1px solid %4;}")
            .arg(toHex(Armistice::blend(rail, identityC1, 0.15)),
                 toHex(Armistice::blend(rail, identityC2, 0.035)), toHex(rail),
                 toHex(Armistice::blend(rail, identityC1, 0.35))));
    }
    auto *sideLayout = m_sidebar->contentLayout();
    contentLayout->addWidget(m_sidebar);

    m_canvas = new NuminosumCanvas;
    m_canvas->setToolTip("Drag to orbit, right-drag to pan, and scroll to zoom. Space toggles rotation; R resets the view.");
    contentLayout->addWidget(m_canvas, 1);

    container->setStyleSheet(QString("background-color: %1;").arg(toHex(Palette::STYGIAN)));

    buildSidebar(sideLayout, identityC1);

    m_worker = new NuminosumWorker(this);
    connect(m_worker, &NuminosumWorker::resultReady,
            this, &ArchitectusStudio::onWorkerFinished);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(180);
    connect(&m_debounce, &QTimer::timeout, this, &ArchitectusStudio::recompute);

    /* Initialize with preset 0 (Cosmopoiesis 3D) and render once. */
    applyPresetDefaults(0);
    ArmisticeGeometry::restore(this);
    QTimer::singleShot(60, this, [this]() { scheduleRecompute(0); });

    /* CINEMATIC self-play seam (OBSCURA showcase harness): when launched with
       ARMISTICE_CINEMATIC set, auto-tour a curated set of attractor systems on a
       timer while the canvas keeps auto-rotating -- a hands-free demo reel to
       screen-record into a GIF. Gated on the env var, so default behaviour is
       byte-for-byte unchanged. Driven via setCurrentIndex so the sidebar, params
       and recompute all follow the exact path a click would take. */
    if (qEnvironmentVariableIsSet("ARMISTICE_CINEMATIC")) {
        /* Boot straight to an HD window at the origin so a recorder captures
           true 1080p with no mid-take resize (fits any >= 1080p monitor). */
        move(0, 0);
        resize(1920, 1080);
        if (m_canvas) m_canvas->setAutoRotate(true);
        int *step = new int(0);   // app-lifetime; the tour loops forever
        QTimer *cine = new QTimer(this);
        connect(cine, &QTimer::timeout, this, [this, step]() {
            static const int tour[] = {0, 1, 6, 2};  // Cosmopoiesis, Lorenz, Aizawa, Rossler
            static const int N = int(sizeof(tour) / sizeof(tour[0]));
            *step = (*step + 1) % N;
            if (m_systemCombo) m_systemCombo->setCurrentIndex(tour[*step]);
        });
        /* Hold the hero (Cosmopoiesis) long enough that a recorder reliably
           opens on it, then advance every 3s once each system has settled. */
        QTimer::singleShot(8000, this, [cine]() { cine->start(3000); });
    }
}

ArchitectusStudio::~ArchitectusStudio() {
    /* QA-swarm fix: join the compute thread before the parent chain tears
       m_worker down -- otherwise ~QThread on a still-running thread aborts
       via std::terminate ("QThread: Destroyed while thread is still running").
       Disconnect first so a late finished() emit can't reach a half-dead
       owner, then ask the integration loop to bail and wait for it. */
    if (m_worker) {
        disconnect(m_worker, nullptr, this, nullptr);
        m_worker->requestInterruption();
        m_worker->quit();
        m_worker->wait();
    }
}

void ArchitectusStudio::closeEvent(QCloseEvent *event) {
    /* QA-swarm fix: drain the worker on close too, so a close-during-compute
       (e.g. once WA_DeleteOnClose deletes the studio) joins the thread before
       teardown rather than destroying a running QThread. */
    if (m_worker && m_worker->isRunning()) {
        m_worker->requestInterruption();
        m_worker->quit();
        m_worker->wait();
    }
    QMainWindow::closeEvent(event);
}

void ArchitectusStudio::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    if (m_sidebar) {
        auto *rail = m_sidebar->contentLayout();
        const int spacing = height() < 780 ? 5 : 10;
        if (rail->spacing() != spacing) rail->setSpacing(spacing);
    }
}

/* =========================================================================
 * Sidebar
 * ========================================================================= */

void ArchitectusStudio::buildSidebar(QVBoxLayout *lay, const QColor &c1) {
    lay->setSpacing(10);
    /* Centered identity sigil */
    lay->addWidget(new Armistice::ArmisticeIdentityHeader("NUMINOSUM", IDENTITY_LAT));

    /* System dropdown */
    lay->addWidget(new ArmisticeSectionLabel("SYSTEM"));
    m_systemCombo = new ArmisticeDropdown;
    m_systemCombo->updateAccent(c1);
    QStringList names;
    for (const auto &p : numinosum::presets()) names << p.name;
    m_systemCombo->addItems(names);
    m_systemCombo->setMinimumHeight(34);
    m_systemCombo->setAccessibleName("Attractor system");
    connect(m_systemCombo, &ArmisticeDropdown::currentTextChanged,
            this, [this](const QString &name) {
                const auto &presets = numinosum::presets();
                for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
                    if (name == presets[i].name) { onSystemChanged(i); break; }
                }
            });
    lay->addWidget(m_systemCombo);
    lay->addSpacing(4);

    /* Slider/label CSS */
    constexpr int keyWidth = 60;
    constexpr int valueWidth = 70;
    const bool highContrast = Armistice::prefersHighContrast();
    const QColor secondary = Armistice::identityColors(IDENTITY_LAT).second;
    const QString focus = Armistice::ensureContrast(secondary, Palette::SERAPH, 3.0);
    const QString sliderCss = Armistice::sliderCss(c1);
    const QString keyCss = QString(
        "font-family: 'Inter'; font-size: 11px; font-weight: 700;"
        "letter-spacing: 2px; color: %1; background: transparent;"
    ).arg(toHex(Palette::ASPHODEL));
    const QString valueCss = QString(
        "font-family: 'JetBrains Mono', monospace; font-size: 12px;"
        "color: %1; background: transparent;"
    ).arg(toHex(Palette::PRUINA));

    QVBoxLayout *rowTarget = lay;
    auto addSliderRow = [&](QLabel *&keyLabel, QSlider *&slider, QLabel *&valLabel,
                            const QString &keyText, int initPos,
                            const QString &initVal) -> QWidget * {
        QWidget *row = new QWidget;
        row->setStyleSheet("background: transparent;");
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(8);
        keyLabel = new QLabel(keyText);
        keyLabel->setMinimumWidth(keyWidth);
        keyLabel->setStyleSheet(keyCss);
        slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 1000);
        slider->setValue(initPos);
        slider->setStyleSheet(sliderCss);
        slider->setAccessibleName(keyText);
        keyLabel->setBuddy(slider);
        valLabel = new QLabel(initVal);
        valLabel->setFixedWidth(valueWidth);
        valLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valLabel->setStyleSheet(valueCss);
        rl->addWidget(keyLabel);
        rl->addWidget(slider, 1);
        rl->addWidget(valLabel);
        rowTarget->addWidget(row);
        return row;
    };

    lay->addWidget(new ArmisticeSectionLabel("PARAMETERS"));
    m_p0Row = addSliderRow(m_p0Key, m_p0Slider, m_p0Val, "", 500, "");
    m_p1Row = addSliderRow(m_p1Key, m_p1Slider, m_p1Val, "", 500, "");
    m_p2Row = addSliderRow(m_p2Key, m_p2Slider, m_p2Val, "", 500, "");
    const int viscosityDefault = valToPos(numinosum::V_VISC_LEGACY, 0.0, 1.0);
    m_vRow = addSliderRow(m_vKey, m_vSlider, m_vVal, "V-TAX", viscosityDefault,
                         QString::number(numinosum::V_VISC_LEGACY, 'f', 3));
    m_vSlider->setToolTip(tr("Viscosity coupling. Operational default is %1.")
                              .arg(numinosum::V_VISC_LEGACY, 0, 'f', 3));
    connect(m_p0Slider, &QSlider::valueChanged, this, [this](int) { onParamChanged(); });
    connect(m_p1Slider, &QSlider::valueChanged, this, [this](int) { onParamChanged(); });
    connect(m_p2Slider, &QSlider::valueChanged, this, [this](int) { onParamChanged(); });
    connect(m_vSlider,  &QSlider::valueChanged,
            this, &ArchitectusStudio::onViscositySliderChanged);
    Armistice::enhanceSlider(m_p0Slider, 500);
    Armistice::enhanceSlider(m_p1Slider, 500);
    Armistice::enhanceSlider(m_p2Slider, 500);
    Armistice::enhanceSlider(m_vSlider, viscosityDefault);

    /* Rendering appearance is independent of the system's coordinates. */
    auto *appearanceBody = new QWidget;
    auto *appearanceLayout = new QVBoxLayout(appearanceBody);
    appearanceLayout->setContentsMargins(0, 0, 0, 0);
    appearanceLayout->setSpacing(10);
    rowTarget = appearanceLayout;
    appearanceLayout->addWidget(new ArmisticeSectionLabel("COLOR"));
    {
        QWidget *row = new QWidget;
        row->setStyleSheet("background: transparent;");
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(8);
        m_colorVel  = new QPushButton("Velocity");
        m_colorTime = new QPushButton("Time");
        m_colorCrd  = new QPushButton("Position");
        /* Canonical selector chip — matches Asterion's MODE/PILLAR styling. */
        for (QPushButton *b : { m_colorVel, m_colorTime, m_colorCrd }) {
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setMinimumHeight(32);
        }
        m_colorVel->setChecked(true);
        connect(m_colorVel,  &QPushButton::clicked, this, [this]() { onColorModeChanged(0); });
        connect(m_colorTime, &QPushButton::clicked, this, [this]() { onColorModeChanged(1); });
        connect(m_colorCrd,  &QPushButton::clicked, this, [this]() { onColorModeChanged(2); });
        rl->addWidget(m_colorVel, 1);
        rl->addWidget(m_colorTime, 1);
        rl->addWidget(m_colorCrd, 1);
        appearanceLayout->addWidget(row);
    }

    /* Point size + iterations */
    appearanceLayout->addWidget(new ArmisticeSectionLabel("POINT SIZE"));
    {
        QLabel *key;
        const int defaultSize = valToPos(1.6, 0.5, 7.0);
        addSliderRow(key, m_pointSlider, m_pointVal, "Size", defaultSize, "1.6");
        connect(m_pointSlider, &QSlider::valueChanged, this, &ArchitectusStudio::onPointSizeChanged);
        Armistice::enhanceSlider(m_pointSlider, defaultSize);
    }
    rowTarget = lay;
    lay->addWidget(new ArmisticeSectionLabel("SAMPLING"));
    {
        QLabel *key;
        addSliderRow(key, m_iterSlider, m_iterVal, "Points", 200, "200k");
        m_iterSlider->setRange(50, 1000);   /* 50k..1M iterations */
        m_iterSlider->setValue(200);
        connect(m_iterSlider, &QSlider::valueChanged, this, &ArchitectusStudio::onIterChanged);
        Armistice::enhanceSlider(m_iterSlider, 200);
    }
    auto *appearance = new Armistice::ArmisticeDisclosure("Appearance", QString(), c1);
    appearance->setObjectName("numinosum/appearance");
    appearance->setBody(appearanceBody);
    lay->addWidget(appearance);

    /* Phase + meta */
    {
        QWidget *row = new QWidget;
        row->setStyleSheet("background: transparent;");
        auto *hl = new QHBoxLayout(row);
        hl->setContentsMargins(0, 6, 0, 0);
        hl->setSpacing(8);
        auto *statusKey = new QLabel("STATUS");
        statusKey->setStyleSheet(keyCss);
        m_phaseLabel = new QLabel("READY");
        m_phaseLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_phaseLabel->setStyleSheet(QString(
            "font-family: 'Inter'; font-size: 11px; font-weight: 700;"
            "letter-spacing: 2px; color: %1; background: transparent;"
        ).arg(toHex(Palette::OPHANIM)));
        hl->addWidget(statusKey, 1);
        hl->addWidget(m_phaseLabel);
        lay->addWidget(row);
    }

    m_metaLabel = new QLabel;
    m_metaLabel->setTextFormat(Qt::PlainText);
    m_metaLabel->setWordWrap(true);
    m_metaLabel->setMinimumHeight(94);
    m_metaLabel->setMinimumWidth(0);
    m_metaLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_metaLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_metaLabel->setStyleSheet(QString(
        "font-family: 'JetBrains Mono', monospace; font-size: 11px;"
        "color: %1; background: transparent;"
    ).arg(toHex(Palette::CINIS)));
    m_metaLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *integration = new Armistice::ArmisticeDisclosure("Integration details", QString(), c1);
    integration->setObjectName("numinosum/integrationDetails");
    integration->setBody(m_metaLabel);
    lay->addWidget(integration);

    lay->addStretch(1);

    const auto commandStyle = [&](bool primary) {
        if (highContrast) return QString();
        const QColor surface = primary ? Armistice::blend(Palette::SERAPH, c1, 0.13)
                                       : Palette::SERAPH;
        const QString selection = toHex(Armistice::blend(Palette::SERAPH, c1, 0.55));
        return QStringLiteral(
            "QPushButton {font-family:'Inter','Segoe UI';font-size:12px;font-weight:%1;"
            "color:%2;background:%3;border:1px solid %4;border-radius:3px;padding:5px 8px;}"
            "QPushButton:hover {background:%5;}"
            "QPushButton:checked {color:%6;background:%5;border-color:%7;}"
            "QPushButton:pressed {background:%8;}"
            "QPushButton:focus {border-color:%9;}")
            .arg(primary ? QStringLiteral("700") : QStringLiteral("600"),
                 toHex(Palette::PRUINA), toHex(surface),
                 primary ? selection : toHex(Palette::EIGENGRAU),
                 toHex(Armistice::blend(surface, c1, 0.11)),
                 Armistice::ensureContrast(c1, Palette::SERAPH, 4.5), selection,
                 toHex(Armistice::blend(surface, c1, 0.21)), focus);
    };
    const QString primaryCss = commandStyle(true);
    const QString secondaryCss = commandStyle(false);
    for (QPushButton *button : {m_colorVel, m_colorTime, m_colorCrd})
        button->setStyleSheet(secondaryCss);

    m_btnRotate = new QPushButton("Auto-rotate");
    m_btnRotate->setMinimumHeight(34);
    m_btnRotate->setToolTip("Rotate the camera automatically. Space toggles rotation; dragging the canvas pauses it.");
    m_btnRotate->setCheckable(true);
    m_btnRotate->setChecked(true);
    m_btnRotate->setCursor(Qt::PointingHandCursor);
    m_btnRotate->setStyleSheet(secondaryCss);
    connect(m_btnRotate, &QPushButton::toggled, this, [this](bool on) {
        if (m_canvas) m_canvas->setAutoRotate(on);
    });
    connect(m_canvas, &NuminosumCanvas::autoRotateChanged, m_btnRotate, &QPushButton::setChecked);
    auto *cameraRow = new QHBoxLayout;
    cameraRow->setSpacing(8);
    cameraRow->addWidget(m_btnRotate, 1);
    auto *resetView = new QPushButton("Reset view");
    resetView->setMinimumHeight(34);
    resetView->setCursor(Qt::PointingHandCursor);
    resetView->setStyleSheet(secondaryCss);
    resetView->setToolTip("Restore the camera orientation. Shortcut: R.");
    connect(resetView, &QPushButton::clicked, m_canvas, &NuminosumCanvas::resetCamera);
    cameraRow->addWidget(resetView, 1);
    lay->addLayout(cameraRow);

    m_btnReset = new QPushButton("Reset parameters");
    m_btnReset->setMinimumHeight(34);
    m_btnReset->setCursor(Qt::PointingHandCursor);
    m_btnReset->setStyleSheet(secondaryCss);
    connect(m_btnReset, &QPushButton::clicked, this, [this]() {
        applyPresetDefaults(m_presetIdx);
        scheduleRecompute();
    });
    lay->addWidget(m_btnReset);

    m_btnShot = new QPushButton("Save canvas PNG");
    m_btnShot->setMinimumHeight(34);
    m_btnShot->setCursor(Qt::PointingHandCursor);
    m_btnShot->setToolTip(tr("Export the current canvas as PNG (Ctrl+S)."));
    m_btnShot->setStyleSheet(primaryCss);
    connect(m_btnShot, &QPushButton::clicked, this, &ArchitectusStudio::screenshot);
    lay->addWidget(m_btnShot);
}

/* =========================================================================
 * Preset / param helpers
 * ========================================================================= */

void ArchitectusStudio::applyPresetDefaults(int idx) {
    const auto &presets = numinosum::presets();
    if (idx < 0 || idx >= static_cast<int>(presets.size())) return;
    m_presetIdx = idx;
    const auto &ps = presets[idx];
    m_p0 = ps.p0Default; m_p1 = ps.p1Default; m_p2 = ps.p2Default;
    m_vVisc = numinosum::V_VISC_LEGACY;

    updateParamVisibility();

    const auto r0 = numinosum::paramRange(ps.p0Label);
    const auto r1 = numinosum::paramRange(ps.p1Label);
    const auto r2 = numinosum::paramRange(ps.p2Label);

    QSignalBlocker b0(m_p0Slider), b1(m_p1Slider), b2(m_p2Slider), bv(m_vSlider);
    m_p0Slider->setValue(valToPos(m_p0, r0.lo, r0.hi));
    m_p1Slider->setValue(valToPos(m_p1, r1.lo, r1.hi));
    m_p2Slider->setValue(valToPos(m_p2, r2.lo, r2.hi));
    m_vSlider ->setValue(valToPos(m_vVisc, 0.0, 1.0));

    if (m_canvas) m_canvas->setCamDistance(static_cast<float>(ps.camDist));
    if (m_systemCombo && m_systemCombo->currentIndex() != idx) {
        m_systemCombo->setCurrentIndex(idx);
    }

    updateSliderLabels();
    updateMeta();
}

void ArchitectusStudio::updateSliderLabels() {
    const auto &ps = numinosum::presets()[m_presetIdx];
    m_p0Key->setText(QString(ps.p0Label).toUpper());
    m_p1Key->setText(QString(ps.p1Label).toUpper());
    m_p2Key->setText(QString(ps.p2Label).toUpper());
    m_p0Slider->setAccessibleName(m_p0Key->text());
    m_p1Slider->setAccessibleName(m_p1Key->text());
    m_p2Slider->setAccessibleName(m_p2Key->text());
    m_p0Val->setText(QString::number(m_p0, 'f', 3));
    m_p1Val->setText(QString::number(m_p1, 'f', 3));
    m_p2Val->setText(QString::number(m_p2, 'f', 3));
    m_vVal->setText(QString::number(m_vVisc, 'f', 3));
}

void ArchitectusStudio::updateParamVisibility() {
    const auto &ps = numinosum::presets()[m_presetIdx];
    auto isInert = [](const char *l) {
        return l && (std::string(l) == "_" || std::string(l) == "__");
    };
    if (m_p0Row) m_p0Row->setVisible(!isInert(ps.p0Label));
    if (m_p1Row) m_p1Row->setVisible(!isInert(ps.p1Label));
    if (m_p2Row) m_p2Row->setVisible(!isInert(ps.p2Label));
    if (m_vRow)  m_vRow ->setVisible(ps.hasVSlider);
}

void ArchitectusStudio::updateMeta() {
    const auto &ps = numinosum::presets()[m_presetIdx];
    QString meta = QString(
        "SYSTEM : %1\n"
        "dt     : %2\n"
        "ITER   : %3k\n"
        "COLOR  : %4"
    ).arg(ps.name)
     .arg(ps.dt, 0, 'g', 3)
     .arg(m_nIter / 1000)
     .arg(m_colorMode == 0 ? "VELOCITY" : m_colorMode == 1 ? "TIME" : "COORD");
    if (ps.hasVSlider)
        meta += QString("\nV-TAX  : %1").arg(m_vVisc, 0, 'f', 3);
    if (m_metaLabel) m_metaLabel->setText(meta);
}

/* =========================================================================
 * Slot wiring
 * ========================================================================= */

void ArchitectusStudio::onSystemChanged(int idx) {
    applyPresetDefaults(idx);
    scheduleRecompute(0);
}

void ArchitectusStudio::onParamChanged() {
    const auto &ps = numinosum::presets()[m_presetIdx];
    const auto r0 = numinosum::paramRange(ps.p0Label);
    const auto r1 = numinosum::paramRange(ps.p1Label);
    const auto r2 = numinosum::paramRange(ps.p2Label);
    m_p0 = posToVal(m_p0Slider->value(), r0.lo, r0.hi);
    m_p1 = posToVal(m_p1Slider->value(), r1.lo, r1.hi);
    m_p2 = posToVal(m_p2Slider->value(), r2.lo, r2.hi);
    updateSliderLabels();
    updateMeta();
    scheduleRecompute();
}

void ArchitectusStudio::onViscositySliderChanged(int val) {
    m_vVisc = posToVal(val, 0.0, 1.0);
    updateSliderLabels();
    updateMeta();
    scheduleRecompute();
}

void ArchitectusStudio::onColorModeChanged(int mode) {
    m_colorMode = static_cast<numinosum::ColorMode>(mode);
    m_colorVel ->setChecked(mode == 0);
    m_colorTime->setChecked(mode == 1);
    m_colorCrd ->setChecked(mode == 2);
    updateMeta();
    scheduleRecompute();
}

void ArchitectusStudio::onPointSizeChanged(int val) {
    const float sz = 0.5f + (val / 1000.0f) * 6.5f;   /* 0.5 .. 7.0 */
    m_pointVal->setText(QString::number(sz, 'f', 1));
    if (m_canvas) m_canvas->setPointSize(sz);
}

void ArchitectusStudio::onIterChanged(int val) {
    m_nIter = val * 1000;     /* slider in 'k' units */
    m_iterVal->setText(QString::number(val) + QStringLiteral("k"));
    updateMeta();
    scheduleRecompute();
}

void ArchitectusStudio::scheduleRecompute(int delayMs) {
    ++m_requestEpoch;
    if (m_worker && m_worker->isRunning())
        m_worker->requestInterruption();
    m_debounce.start(std::max(0, delayMs));
}

void ArchitectusStudio::recompute() {
    if (!m_worker) return;
    if (m_worker->isRunning()) {
        /* A compute is already in flight; queue another via debounce. */
        m_debounce.start();
        return;
    }
    m_phaseLabel->setText("COMPUTING");
    m_phaseLabel->setStyleSheet(QString(
        "font-family: 'Inter'; font-size: 11px; font-weight: 700;"
        "letter-spacing: 2px; color: %1; background: transparent;"
    ).arg(toHex(Palette::VENENUM)));
    m_worker->configure(m_requestEpoch, m_presetIdx, m_nIter, m_nWarmup,
                        m_p0, m_p1, m_p2, m_vVisc, m_colorMode);
    m_worker->start();
}

void ArchitectusStudio::onWorkerFinished(quint64 epoch,
                                         std::vector<float> pts,
                                         std::vector<float> cols,
                                         int n, bool diverged,
                                         bool cancelled)
{
    if (cancelled || epoch != m_requestEpoch) return;
    if (m_canvas) m_canvas->setData(pts, cols, n);
    m_phaseLabel->setText(diverged ? "DIVERGED" : (n > 0 ? "READY" : "EMPTY"));
    m_phaseLabel->setStyleSheet(QString(
        "font-family: 'Inter'; font-size: 11px; font-weight: 700;"
        "letter-spacing: 2px; color: %1; background: transparent;"
    ).arg(toHex(diverged ? Palette::RUBEDO : Palette::OPHANIM)));
}

void ArchitectusStudio::screenshot() {
    if (!m_canvas) return;
    const QImage img = m_canvas->canvasImage();
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    const QString outDir = Armistice::Paths::exportPath(QStringLiteral("CANON/MATERIA/APP/NUMINOSUM"));
    if (outDir.isEmpty()) { QMessageBox::warning(this, "Export unavailable", "No writable export directory is available. Check user-profile permissions."); return; }
    QDir().mkpath(outDir);
    const QString defaultName = QString("NUMINOSUM_%1_%2.png")
        .arg(numinosum::presets()[m_presetIdx].name).arg(stamp);
    QString clean = defaultName; clean.replace(' ', '_');
    const QString path = QFileDialog::getSaveFileName(this, "Secure PNG",
                                                      outDir + "/" + clean,
                                                      "PNG Image (*.png)");
    if (path.isEmpty()) return;
    /* QA-swarm fix: honor img.save()'s return so a write to a read-only/full
       location surfaces a failure instead of silently reporting success. */
    const bool ok = img.save(path, "PNG");
    if (m_phaseLabel) {
        m_phaseLabel->setText(ok ? "SAVED" : "SAVE FAILED");
        m_phaseLabel->setStyleSheet(QString(
            "font-family: 'Inter'; font-size: 11px; font-weight: 700;"
            "letter-spacing: 2px; color: %1; background: transparent;"
        ).arg(toHex(ok ? Palette::OPHANIM : Palette::RUBEDO)));
    }
}

void ArchitectusStudio::toggleAutoRotate() {
    if (m_btnRotate) m_btnRotate->setChecked(!m_btnRotate->isChecked());
}

void ArchitectusStudio::keyPressEvent(QKeyEvent *event) {
    const int k = event->key();
    if (k == Qt::Key_Escape) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastEscTime < 500) { close(); return; }
        m_lastEscTime = now;
        return;
    }
    if (k == Qt::Key_X && !(event->modifiers() & Qt::ControlModifier)) { close(); return; }
    if (k == Qt::Key_F || k == Qt::Key_F11) {
        if (isFullScreen()) showNormal(); else showFullScreen();
        return;
    }
    if (k == Qt::Key_Space) { toggleAutoRotate(); return; }
    if (k == Qt::Key_R && !(event->modifiers() & Qt::ControlModifier)) {
        if (m_canvas) m_canvas->resetCamera();
        return;
    }
    if (k == Qt::Key_P && !(event->modifiers() & Qt::ControlModifier)) {
        applyPresetDefaults(m_presetIdx);
        scheduleRecompute();
        return;
    }
    if (k == Qt::Key_S && (event->modifiers() & Qt::ControlModifier)) { screenshot(); return; }
    if (k == Qt::Key_B && (event->modifiers() & Qt::ControlModifier)) {
        if (m_sidebar) Armistice::toggleSidebar(m_sidebar, 0);
        return;
    }
    QMainWindow::keyPressEvent(event);
}
