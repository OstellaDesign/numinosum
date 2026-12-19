/*
 * ARCHITECTUS STUDIO -- Main application window for Numinosum.
 *
 * 3D strange-attractor explorer. 16 systems (Cosmopoiesis 3D + 15 ODEs).
 * Sidebar lets user pick system, tune 3 params (+ V-Tax for Cosmopoiesis),
 * pick color mode, adjust point size / iteration count. Renders into
 * NuminosumCanvas (OpenGL point cloud with orbit camera).
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#pragma once

#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QSlider>
#include <QTimer>

#include "armistice/armistice_chrome.h"
#include "armistice/armistice_widgets.h"
#include "numinosum_canvas.h"
#include "numinosum_engine.h"
#include "numinosum_worker.h"

class ArchitectusStudio : public QMainWindow {
    Q_OBJECT
public:
    explicit ArchitectusStudio(QWidget *parent = nullptr);
    ~ArchitectusStudio() override;

    void keyPressEvent(QKeyEvent *event) override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onSystemChanged(int idx);
    void onParamChanged();
    void onViscositySliderChanged(int val);
    void onColorModeChanged(int mode);
    void onPointSizeChanged(int val);
    void onIterChanged(int val);
    void onWorkerFinished(quint64 epoch, std::vector<float> pts,
                          std::vector<float> cols, int n,
                          bool diverged, bool cancelled);
    void recompute();
    void screenshot();
    void toggleAutoRotate();

private:
    static constexpr const char *IDENTITY_LAT = "ARCHITECTUS";

    void buildSidebar(QVBoxLayout *lay, const QColor &c1);
    void applyPresetDefaults(int idx);
    void updateSliderLabels();
    void updateParamVisibility();
    void updateMeta();
    void scheduleRecompute(int delayMs = 180);

    ArmisticeTitleBar *m_titleBar = nullptr;
    ArmisticeSidebar  *m_sidebar  = nullptr;
    NuminosumCanvas   *m_canvas   = nullptr;

    /* Sidebar widgets */
    Armistice::ArmisticeDropdown *m_systemCombo = nullptr;
    QSlider *m_p0Slider = nullptr;
    QSlider *m_p1Slider = nullptr;
    QSlider *m_p2Slider = nullptr;
    QSlider *m_vSlider  = nullptr;
    QSlider *m_pointSlider = nullptr;
    QSlider *m_iterSlider  = nullptr;

    QLabel *m_p0Key = nullptr;   QLabel *m_p0Val = nullptr;
    QLabel *m_p1Key = nullptr;   QLabel *m_p1Val = nullptr;
    QLabel *m_p2Key = nullptr;   QLabel *m_p2Val = nullptr;
    QLabel *m_vKey  = nullptr;   QLabel *m_vVal  = nullptr;
    QLabel *m_pointVal = nullptr;
    QLabel *m_iterVal = nullptr;
    QWidget *m_p0Row = nullptr;
    QWidget *m_p1Row = nullptr;
    QWidget *m_p2Row = nullptr;
    QWidget *m_vRow  = nullptr;   /* hidden for non-Cosmopoiesis */

    QPushButton *m_colorVel  = nullptr;
    QPushButton *m_colorTime = nullptr;
    QPushButton *m_colorCrd  = nullptr;
    QPushButton *m_btnRotate = nullptr;
    QPushButton *m_btnReset  = nullptr;
    QPushButton *m_btnShot   = nullptr;

    QLabel *m_metaLabel  = nullptr;
    QLabel *m_phaseLabel = nullptr;

    /* State */
    int    m_presetIdx = 0;
    double m_p0 = 0, m_p1 = 0, m_p2 = 0;
    double m_vVisc = numinosum::V_VISC_LEGACY;
    int    m_nIter = 200000;
    int    m_nWarmup = 500;
    numinosum::ColorMode m_colorMode = numinosum::COLOR_VELOCITY;

    QTimer m_debounce;
    NuminosumWorker *m_worker = nullptr;
    quint64 m_requestEpoch = 0;

    int    m_escCount = 0;
    qint64 m_lastEscTime = 0;
};
