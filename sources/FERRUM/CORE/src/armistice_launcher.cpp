/*
 * ARMISTICE LAUNCHER -- Implementation
 * The phyllotactic bloom: golden-angle spiral + Cosmopoiesis distortion.
 */

#include "armistice/armistice_launcher.h"
#include "armistice/armistice_theme.h"
#include "armistice/armistice_bootstrap.h"
#include "armistice/armistice_chrome.h"
#include "armistice/armistice_startup_trace.h"
#include "armistice/armistice_motion.h"
#include <QPainter>
#include <QPainterPath>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <QApplication>
#include <QIcon>
#include <QFileInfo>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QPointer>
#include <algorithm>
#include <cmath>

// Identity-derived button colors -- computed in constructor from C1/C2
// Replaces hardcoded INTERPRES theme with identity-aware tints

ArmisticeLauncher::ArmisticeLauncher(
    const QString& title, const QString& subtitle,
    const QString& identityLat, const QString& launchText,
    QWidget* parent)
    : QMainWindow(parent), m_identityLat(identityLat.toUpper())
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_NoSystemBackground);

    Armistice::loadBundledFonts();  // qrc Inter -> the gradient title resolves Inter (incl. Black)

#if ARMISTICE_QA_HOOKS
    // Headless harnesses: ARMISTICE_AUTO_GRAB (contact-sheet grab),
    // ARMISTICE_AUTO_EXERCISE (interaction gauntlet), or
    // ARMISTICE_AUTO_CHAT (twins chat smoke) -- any of them skips the
    // splash and advances straight into the app so its main window can be
    // driven (the harness logic lives in armisticeFramelessSetup / the
    // twins' studio ctors). Fires once the event loop starts -- by then
    // main() has connected launched() and the derived launchAction()
    // resolves. NB: launchers that open a file/pick dialog in
    // launchAction (vitreous) are driven via direct file args instead.
    if (qEnvironmentVariableIsSet("ARMISTICE_AUTO_GRAB") ||
        qEnvironmentVariableIsSet("ARMISTICE_AUTO_EXERCISE") ||
        qEnvironmentVariableIsSet("ARMISTICE_AUTO_CHAT") ||
        qEnvironmentVariableIsSet("ARMISTICE_AUTO_CHAT_SCRIPT")) {
        QTimer::singleShot(350, this, [this]() { launchAction(); });
    }

#endif
    const auto colors = Armistice::studioColors(title.section("//", -1).trimmed(), m_identityLat);
    m_c1 = colors.first;
    m_c2 = colors.second;

    // Derive button colors from identity: blend STYGIAN toward C1/C2
    // This tints the buttons toward the bloom's color palette
    auto stygian = Armistice::Palette::STYGIAN;
    auto rubedo = Armistice::Palette::RUBEDO;
    m_btnRest    = Armistice::blend(stygian, m_c1, 0.15);  // 15% C1 tint
    m_btnHover   = Armistice::blend(stygian, m_c1, 0.28);  // deeper on hover
    m_orgBorder  = Armistice::blend(stygian, m_c2, 0.10);  // C2-tinted border
    m_orgHover   = Armistice::blend(stygian, m_c2, 0.12);  // C2-tinted hover border
    m_quitHover  = Armistice::blend(stygian, rubedo, 0.15);
    m_quitPressed = Armistice::blend(stygian, rubedo, 0.25);


    // Window setup
    resize(650, 420);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, false);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor("#050404"));
    setPalette(pal);
    setFocusPolicy(Qt::StrongFocus);

    Armistice::applyApplicationIcon(this);

    // Build UI (hidden during bloom)
    buildUi(title, subtitle, launchText);

    // Hide central widget during bloom
    m_centralOpacity = new QGraphicsOpacityEffect(m_centralWidget);
    m_centralOpacity->setOpacity(0.0);
    m_centralWidget->setGraphicsEffect(m_centralOpacity);

    // One parent-owned timer per stage; hidden launchers do no decorative work.
    m_bloomTimer = new QTimer(this);
    m_bloomTimer->setObjectName(QStringLiteral("launcherBloomTimer"));
    m_bloomTimer->setInterval(Armistice::Filament::FrameMs);
    connect(m_bloomTimer, &QTimer::timeout, this, &ArmisticeLauncher::tickBloom);
    m_fadeTimer = new QTimer(this);
    m_fadeTimer->setObjectName(QStringLiteral("launcherFadeTimer"));
    m_fadeTimer->setInterval(20);  // matches the Python entrance fade
    connect(m_fadeTimer, &QTimer::timeout, this, &ArmisticeLauncher::tickFadeIn);
    m_pulseTimer = new QTimer(this);
    m_pulseTimer->setObjectName(QStringLiteral("launcherPulseTimer"));
    m_pulseTimer->setInterval(50);
    connect(m_pulseTimer, &QTimer::timeout, this, &ArmisticeLauncher::tickPulse);

    /* FLEET DEV/VERIFY ESCAPE HATCH -- boot straight into the studio, skipping
     * the bloom splash, when launched with `--no-launcher` (or the env var
     * ARMISTICE_NO_LAUNCHER=1). launchAction() is exactly what the [1] button /
     * key fires; we defer it to the next event-loop tick so main()'s
     * launched->studio connection is live and show() has already run. Gated on
     * the flag, so the default interactive behaviour is byte-for-byte unchanged.
     * This is what lets screenshot/verify scripts grab the studio directly
     * instead of fighting the launcher->studio window handoff. */
    if (QCoreApplication::arguments().contains(QStringLiteral("--no-launcher"))
        || qEnvironmentVariableIsSet("ARMISTICE_NO_LAUNCHER")) {
        QTimer::singleShot(0, this, [this]{ launchAction(); });
    }

    Armistice::installStartupTrace(
        this, Armistice::StartupSurface::Launcher);
    if (Armistice::startupTraceEnabled()) {
        connect(this, &ArmisticeLauncher::launched, this,
                []() {
                    Armistice::markStartupPhase(
                        QStringLiteral("payload_requested"));
                },
                Qt::DirectConnection);
    }
    m_animationObserver = Armistice::observeWidgetAnimationState(
        this, [this]() { syncMotionState(); });
    syncMotionState();
}

void ArmisticeLauncher::buildUi(const QString& title, const QString& subtitle,
                                 const QString& launchText) {
    using namespace Armistice;

    // -- Global stylesheet -- identity-derived button colors --
    auto or_c = m_orgBorder;
    auto oh_c = m_orgHover;

    // Global stylesheet -- only labels. Buttons are styled per-widget.
    setStyleSheet(QString(
        "QLabel {"
        "  font-family: 'JetBrains Mono', 'Consolas', monospace;"
        "  color: %1;"
        "}")
        .arg(toHex(Theme::TEXT))
    );

    m_centralWidget = new QWidget(this);
    setCentralWidget(m_centralWidget);

    auto* layout = new QVBoxLayout(m_centralWidget);
    layout->setContentsMargins(60, 40, 60, 40);  // EXACT Python values
    layout->setSpacing(15);

    layout->addStretch();

    // Title (gradient HTML) -- matches Python: 20px bold, 2px letter-spacing
    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName(QStringLiteral("launcherTitleLabel"));
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setTextFormat(Qt::RichText);
    m_titleLabel->setText(gradientHtml(title));
    m_titleLabel->setStyleSheet("background: transparent;");
    layout->addWidget(m_titleLabel);

    // Subtitle (the gradus identity line) -- DIM, 11px, 1px tracking, now BOLD
    // in Inter to give the identity below the title more presence.
    auto* sub = new QLabel(
        QString("<div style='color: %1; font-size: 11px; letter-spacing: 1px; "
                "font-weight: 700; font-family: Inter, \"Segoe UI\", sans-serif;'>%2</div>")
            .arg(toHex(Theme::DIM), subtitle),
        this);
    sub->setAlignment(Qt::AlignCenter);
    sub->setTextFormat(Qt::RichText);
    sub->setStyleSheet("background: transparent;");
    layout->addWidget(sub);

    // Divider -- matches Python: 1px height, BORDER background
    layout->addSpacing(5);
    auto* divider = new QFrame(this);
    divider->setFixedHeight(1);
    divider->setStyleSheet(QString("background-color: %1;").arg(toHex(Theme::BORDER)));
    layout->addWidget(divider);
    layout->addSpacing(10);

    // Status -- matches Python: two lines, 12px, centered
    auto* status = new QLabel(
        QString("SYSTEM STATUS: <span style='color:%1;'>ONLINE</span><br>"
                "DAEMON: <span style='color:%2;'>IDLE</span>")
            .arg(toHex(Palette::VENENUM), ensureContrast(m_c2, Theme::BG_VOID, 4.5)),
        this);
    status->setAlignment(Qt::AlignCenter);
    status->setTextFormat(Qt::RichText);
    status->setStyleSheet("font-size: 12px; line-height: 1.5; background: transparent;");
    layout->addWidget(status);
    layout->addSpacing(20);

    // Launch button -- canonical brushed metal, retaining compact launcher type.
    m_btnLoad = new QPushButton(launchText, this);
    m_btnLoad->setStyleSheet(buttonCss(m_c1) + QStringLiteral(
        "QPushButton {"
        "  padding: 12px 16px;"
        "  min-height: 0px;"
        "  font-family: 'Inter Demi', 'Inter', sans-serif;"
        "  font-size: 11px; font-weight: 700;"
        "  letter-spacing: 2px;"
        "  text-transform: uppercase;"
        "}"));
    connect(m_btnLoad, &QPushButton::clicked, this, &ArmisticeLauncher::launchAction);
    layout->addWidget(m_btnLoad);

    // Quit button -- small DIM text, no border at rest, RUBEDO stroke on hover
    m_btnQuit = new QPushButton("[Q] TERMINATE SESSION", this);
    m_btnQuit->setStyleSheet(QString(
        "QPushButton {"
        "  color: %1;"
        "  background-color: transparent;"
        "  border: 1px solid transparent;"
        "  border-left: 2px solid transparent;"
        "  border-radius: 3px;"
        "  padding: 6px 16px;"
        "  font-family: 'Inter Demi', 'Inter', sans-serif;"
        "  font-size: 9px; font-weight: 700;"
        "  letter-spacing: 2px;"
        "  text-transform: uppercase;"
        "}"
        "QPushButton:hover {"
        "  color: %2;"
        "  border: 1px solid rgba(255,17,6,60);"
        "  border-left: 2px solid rgba(255,17,6,90);"
        "}"
        "QPushButton:pressed {"
        "  border: 1px solid rgba(255,17,6,120);"
        "  border-top: 1px solid rgba(0,0,0,77);"
        "}")
        .arg(toHex(Theme::DIM), toHex(Theme::TEXT))
    );
    connect(m_btnQuit, &QPushButton::clicked, this, &QMainWindow::close);
    layout->addWidget(m_btnQuit);

    // No hand cursor during bloom -- set after fade completes

    layout->addStretch();

    // Footer -- matches Python: DIM, 10px
    auto* foot = new QLabel(
        QString("<span style='color:%1;'>PID %2 :: READY</span>")
            .arg(toHex(Theme::DIM))
            .arg(QApplication::applicationPid()),
        this);
    foot->setAlignment(Qt::AlignCenter);
    foot->setTextFormat(Qt::RichText);
    foot->setStyleSheet("font-size: 10px; background: transparent;");
    layout->addWidget(foot);
}

QString ArmisticeLauncher::gradientHtml(const QString& text) {
    using namespace Armistice;
    QVector<QColor> inks;
    inks.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i].isSpace()) continue;
        const double fraction = text.size() > 1 ? double(i) / (text.size() - 1) : 0.0;
        inks.append(blend(m_c1, m_c2, fraction));
    }
    const auto readable = [&inks](int key, double lift = 0.0) {
        return std::all_of(inks.cbegin(), inks.cend(), [key, lift](const QColor& ink) {
            const auto tint = blend(ink, Palette::ARGENT, lift);
            const auto displayed = blend(Theme::BG_VOID, tint, key / 256.0);
            return contrastRatio(displayed, Theme::BG_VOID) >= 4.5;
        });
    };
    // Lift the entire text gradient evenly so dark ends stay readable without
    // introducing a hard color break between letters or changing the bloom.
    if (!readable(256)) {
        int liftStep = 1;
        while (liftStep < 20 && !readable(166, liftStep / 20.0)) ++liftStep;
        for (QColor& ink : inks) ink = blend(ink, Palette::ARGENT, liftStep / 20.0);
    }
    // Keep as much of the original pulse as the title can support.
    for (m_minTitleAlphaKey = 166; m_minTitleAlphaKey < 256; ++m_minTitleAlphaKey) {
        if (readable(m_minTitleAlphaKey)) break;
    }

    QString html;
    qsizetype inkIndex = 0;
    for (QChar ch : text) {
        if (ch.isSpace()) {
            html += ch;
        } else {
            html += QString("<span style='color:%1;'>%2</span>")
                .arg(toHex(inks[inkIndex++]), QString(ch).toHtmlEscaped());
        }
    }
    // Title stays bold (700) in Inter (qrc-bundled via loadBundledFonts).
    return QString("<div style='font-size: 20px; font-weight: 700; letter-spacing: 2px; "
                   "font-family: Inter, \"Segoe UI\", sans-serif;'>%1</div>")
            .arg(html);
}

// ── Bloom Animation ────────────────────────────────────────────────────

void ArmisticeLauncher::finishEntrance() {
    const bool changed = m_animActive || m_fadeVal < 1.0 || m_titleAlphaKey != 256;
    m_animFrame = ANIM_MAX;
    m_animActive = false;
    m_fadeVal = 1.0;
    m_centralOpacity->setOpacity(1.0);
    // A finished entrance no longer needs an offscreen composition pass.
    m_centralOpacity->setEnabled(false);
    if (m_btnLoad) m_btnLoad->setCursor(Qt::PointingHandCursor);
    if (m_btnQuit) m_btnQuit->setCursor(Qt::PointingHandCursor);
    if (m_titleOpacity) {
        m_titleLabel->setGraphicsEffect(nullptr); // QLabel owns and deletes it.
        m_titleOpacity = nullptr;
        m_titleAlphaKey = 256;
    }
    if (changed) update();
}

void ArmisticeLauncher::syncMotionState() {
    if (!m_bloomTimer || !m_fadeTimer || !m_pulseTimer || !m_centralOpacity)
        return;
    if (Armistice::prefersReducedMotion()) {
        m_bloomTimer->stop();
        m_fadeTimer->stop();
        m_pulseTimer->stop();
        finishEntrance();
        return;
    }
    const bool allowed = Armistice::widgetAnimationAllowed(this);
    const auto run = [](QTimer* timer, bool active) {
        if (!active) timer->stop();
        else if (!timer->isActive()) timer->start();
    };
    run(m_bloomTimer, allowed && m_animActive);
    run(m_fadeTimer, allowed && !m_animActive && m_fadeVal < 1.0);
    run(m_pulseTimer, allowed && !m_animActive && m_fadeVal >= 1.0);
}

void ArmisticeLauncher::tickBloom() {
    if (!Armistice::widgetAnimationAllowed(this) || !m_animActive) {
        syncMotionState();
        return;
    }
    m_animFrame++;
    update();
    if (m_animFrame >= ANIM_MAX) {
        m_bloomTimer->stop();
        m_animActive = false;
        syncMotionState();
    }
}

void ArmisticeLauncher::tickFadeIn() {
    if (!Armistice::widgetAnimationAllowed(this) || m_animActive || m_fadeVal >= 1.0) {
        syncMotionState();
        return;
    }
    m_fadeVal = qMin(1.0, m_fadeVal + 0.05);
    m_centralOpacity->setOpacity(m_fadeVal);
    if (m_fadeVal >= 1.0) {
        finishEntrance();
        syncMotionState();
    }
    update();
}

void ArmisticeLauncher::tickPulse() {
    if (!Armistice::widgetAnimationAllowed(this) || m_animActive || m_fadeVal < 1.0) {
        syncMotionState();
        return;
    }
    m_pulsePhase += 0.08;
    const double alpha = 0.825 + 0.175 * std::sin(m_pulsePhase);
    // Only composite the title after the entrance effect on its parent
    // has finished. The rich text and its layout stay fixed.
    if (!m_titleLabel) return;
    const int key = qBound(m_minTitleAlphaKey, int(alpha * 256.0), 256);
    if (key == m_titleAlphaKey) return;
    if (!m_titleOpacity) {
        m_titleOpacity = new QGraphicsOpacityEffect(m_titleLabel);
        m_titleLabel->setGraphicsEffect(m_titleOpacity);
    }
    m_titleOpacity->setOpacity(key / 256.0);
    m_titleAlphaKey = key;
}

// ── Paint ──────────────────────────────────────────────────────────────

void ArmisticeLauncher::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    double w = width() - 1.0, h = height() - 1.0;
    QPainterPath path;
    path.addRoundedRect(0.0, 0.0, w, h, 3.0, 3.0);

    // Background
    painter.fillPath(path, Armistice::Theme::BG_VOID);

    // Top gradient border (after bloom)
    if (!m_animActive) {
        painter.save();
        painter.setClipPath(path);
        QLinearGradient grad(0, 0, width(), 0);
        grad.setColorAt(0.0, m_c1);
        grad.setColorAt(1.0, m_c2);
        painter.setOpacity(m_fadeVal);
        painter.fillRect(1, 1, width() - 2, 1, QBrush(grad));  // 1px -- matches Python
        painter.restore();
    }

    // Border
    painter.setPen(QPen(Armistice::Theme::BORDER, 1));
    painter.drawPath(path);

    // ── BLOOM ──
    if (m_animActive) {
        double cx = width() / 2.0;
        double cy = height() / 2.0;
        if (!m_bloom)
            m_bloom = std::make_unique<Armistice::Filament::Bloom>(Armistice::Filament::derive(bloomKey()));
        m_bloom->paint(painter, {cx, cy}, m_animFrame);

        // Typewriter caption -- light weight, tracked out
        if (m_animFrame > 20) {
            QString msg = QString(":: %1 ::").arg(bloomKey());
            int progress = qMax(0, qMin(msg.length(), (m_animFrame - 20) / 2));
            QString visible = msg.left(progress);

            QFont idFont;
            idFont.setFamily("Inter");
            idFont.setStyleName("Book SC Alt");
            idFont.setPointSize(10);
            idFont.setLetterSpacing(QFont::AbsoluteSpacing, 4.0);
            painter.setFont(idFont);
            painter.setPen(Armistice::Theme::DIM);

            QFontMetrics fm(idFont);
            int tw = fm.horizontalAdvance(msg);
            int tx = (width() - tw) / 2;
            int ty = height() - 40;
            painter.drawText(tx, ty, visible);
        }
    }
}

void ArmisticeLauncher::showEvent(QShowEvent* event) {
    if (!m_startupPlaced) {
        m_startupPlaced = true;
        armisticePlaceStartupWindow(this);
    }
    QMainWindow::showEvent(event);
}

// ── Input ──────────────────────────────────────────────────────────────

void ArmisticeLauncher::launchAction() {
    // Default: emit launched and close. Apps that need a file picker
    // (e.g. Vitreous) should subclass and override this method.
    emit launched(QString());
    close();
}

void ArmisticeLauncher::keyPressEvent(QKeyEvent* event) {
    int key = event->key();
    if (key == Qt::Key_1 || key == Qt::Key_Return || key == Qt::Key_Enter) {
        launchAction();
        return;
    }
    if (key == Qt::Key_Q || key == Qt::Key_X) {
        close();
        return;
    }
    if (key == Qt::Key_Escape) {
        m_escCount++;
        if (m_escCount >= 2) close();
        else QTimer::singleShot(500, this, [this]() { m_escCount = 0; });
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void ArmisticeLauncher::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragPos = event->globalPosition().toPoint() - frameGeometry().topLeft();
    }
}

void ArmisticeLauncher::mouseMoveEvent(QMouseEvent* event) {
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragPos);
    }
}

int Armistice::runApp(ArmisticeLauncher& launcher,
                      std::function<QMainWindow*(const QString&)> factory)
{
    QPointer<QMainWindow> studio;
    const auto connection = QObject::connect(&launcher, &ArmisticeLauncher::launched,
        &launcher, [&](const QString& path) {
            studio = factory(path);
            if (!studio) return;
            studio->setAttribute(Qt::WA_DeleteOnClose);
            studio->show();
        }, Qt::SingleShotConnection);
    launcher.show();
    const int result = QApplication::exec();
    QObject::disconnect(connection);
    // An explicit application quit can bypass the window's close event.
    delete studio.data();
    return result;
}
