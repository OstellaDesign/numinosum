/*
 * NUMINOSUM
 *
 * ARMISTICE Protocol // NUMINOSUM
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
        QStringLiteral("ARMISTICE // %1").arg(ArchitectusStudio::IDENTITY_LAT),
        "EQUATIONS  /  LIVING SCULPTURES  /  FLIGHT",
        ArchitectusStudio::IDENTITY_LAT,
        "[1] OPEN NUMINOSUM"
    ) {
        setWindowTitle(ArchitectusStudio::IDENTITY_LAT);
    }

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
    fmt.setSamples(0);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    app.setApplicationName("Numinosum");
    app.setApplicationDisplayName(ArchitectusStudio::IDENTITY_LAT);
    app.setOrganizationName("Armistice");
    if (!Armistice::Runtime::initialize(QStringLiteral("numinosum"))) {
        qCritical().noquote() << Armistice::Runtime::error();
        return 2;
    }
    app.setStyleSheet(Armistice::mundaneCss());
    Armistice::Logger::init("NUMINOSUM");

#if ARMISTICE_QA_HOOKS
    if (app.arguments().size()==3 && app.arguments().at(1)=="--studio-check") {
        ArchitectusStudio studio;
        studio.setAttribute(Qt::WA_DeleteOnClose,false);
        studio.setAttribute(Qt::WA_DontShowOnScreen);
        studio.resize(1410,940);
        studio.show();
        return studio.exercise(app.arguments().at(2));
    }
#endif
    NuminosumLauncher launcher;
    return Armistice::runApp(launcher, [](const QString&) {
        return new ArchitectusStudio;
    });
}
