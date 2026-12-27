/*
 * numinosum_worker.h -- terminal, epoch-bound attractor computation.
 *
 * ARMISTICE Protocol // NUMINOSUM
 */

#pragma once

#include "sculpture.h"

#include <QThread>
#include <QtGlobal>
#include <vector>

class NuminosumWorker final : public QThread {
    Q_OBJECT
public:
    explicit NuminosumWorker(QObject* parent = nullptr) : QThread(parent) {}

    void configure(quint64 epoch, int presetIdx, int nIter, int nWarmup,
                   double p0, double p1, double p2, double vVisc,
                   numinosum::ColorMode colorMode, numinosum::Equation equation = {});


signals:
    void resultReady(quint64 epoch,
                     numinosum::Buffer points,
                     numinosum::Buffer colors,
                     int n, bool diverged, bool cancelled, numinosum::Volume field = {});

protected:
    void run() override;

private:
    std::shared_ptr<const numinosum::Trajectory> m_cached;
    numinosum::Equation m_equation;
    numinosum::Volume m_field;
    quint64 m_epoch = 0;
    int m_presetIdx = 0;
    int m_nIter = 200000;
    int m_nWarmup = 500;
    double m_p0 = 0.0;
    double m_p1 = 0.0;
    double m_p2 = 0.0;
    double m_vVisc = numinosum::V_VISC;
    numinosum::ColorMode m_colorMode = numinosum::COLOR_VELOCITY;
};
