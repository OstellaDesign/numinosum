/*
 * NUMINOSUM C++ EDITION -- Entry Point
 * 3D strange-attractor explorer: 16 systems, RK4 integrator, raster
 * point-cloud renderer with orbit camera.
 *
 * ARMISTICE Protocol // NUMINOSUM
 * AUTHOR: Star Seeker
 */

#include <QApplication>
#include <QDebug>
#include "armistice/armistice_runtime.h"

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
        ArchitectusStudio::IDENTITY_LAT,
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
    QApplication app(argc, argv);
    app.setApplicationName("Numinosum");
    app.setOrganizationName("Armistice");
    if (!Armistice::Runtime::initialize(QStringLiteral("numinosum"))) {
        qCritical().noquote() << Armistice::Runtime::error();
        return 2;
    }
    app.setStyleSheet(Armistice::mundaneCss());
    Armistice::Logger::init("NUMINOSUM");

    NuminosumLauncher launcher;
    return Armistice::runApp(launcher, [](const QString&) {
        return new ArchitectusStudio;
    });
}
