/*
 * NUMINOSUM C++ EDITION -- Entry Point
 * 3D strange-attractor explorer: 16 systems, RK4 integrator, OpenGL
 * point-cloud renderer with orbit camera.
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 * AUTHOR: Star Seeker
 */

#include <QApplication>
#include <QDebug>
#include "armistice/armistice_runtime.h"
#include <QSurfaceFormat>

#ifdef QT_STATICPLUGIN
#include <QtPlugin>
Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)
Q_IMPORT_PLUGIN(QModernWindowsStylePlugin)
Q_IMPORT_PLUGIN(QICOPlugin)
#endif

#include "architectus_studio.h"
#include "armistice/armistice_launcher.h"
#include "armistice/armistice_logging.h"
#include "armistice/armistice_theme.h"

class NuminosumLauncher : public ArmisticeLauncher {
public:
    NuminosumLauncher() : ArmisticeLauncher(
        "ARMISTICE // NUMINOSUM",
        "3D STRANGE ATTRACTOR EXPLORER v1.0",
        "ARCHITECTUS",
        "[1] INITIALIZE SEQUENCE"
    ) {}

    void launchAction() override {
        emit launched(QString());
        close();
    }
};

int main(int argc, char *argv[]) {
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication::setAttribute(Qt::AA_UseDesktopOpenGL);

    /* Request core-profile 3.3 so our #version 330 shaders compile. */
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setDepthBufferSize(24);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    app.setApplicationName("Numinosum");
    app.setOrganizationName("Armistice");
    if (!Armistice::Runtime::initialize(QStringLiteral("numinosum"))) {
        qCritical().noquote() << Armistice::Runtime::error();
        return 2;
    }
    app.setStyleSheet(Armistice::mundaneCss());
    Armistice::Logger::init("NUMINOSUM");

    auto *launcher = new NuminosumLauncher;
    /* QA-swarm fix: the launcher self-deletes when launchAction() close()s it
       (it emits launched -- which builds the studio synchronously -- then
       close()s and is never referenced again), so the parentless launcher is
       no longer leaked. The studio uses WA_DeleteOnClose to free itself. */
    launcher->setAttribute(Qt::WA_DeleteOnClose, true);
    QObject::connect(launcher, &ArmisticeLauncher::launched,
                     [](const QString &) {
        auto *studio = new ArchitectusStudio;
        studio->show();
    });
    launcher->show();
    return app.exec();
}
