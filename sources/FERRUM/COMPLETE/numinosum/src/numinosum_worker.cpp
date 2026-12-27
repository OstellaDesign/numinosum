/*
 * numinosum_worker.cpp -- terminal, epoch-bound attractor computation.
 *
 * ARMISTICE Protocol // NUMINOSUM
 */

#include "numinosum_worker.h"

#include <utility>

void NuminosumWorker::configure(quint64 epoch, int presetIdx,
                                int nIter, int nWarmup,
                                double p0, double p1, double p2,
                                double vVisc,
                                numinosum::ColorMode colorMode, numinosum::Equation equation)
{
    Q_ASSERT(!isRunning());
    if (m_presetIdx != presetIdx || m_nIter != nIter || m_nWarmup != nWarmup
        || m_p0 != p0 || m_p1 != p1 || m_p2 != p2 || m_vVisc != vVisc
        || !(m_equation == equation))
        { m_cached.reset(); m_field.reset(); }
    m_equation = equation;
    m_epoch = epoch;
    m_presetIdx = presetIdx;
    m_nIter = nIter;
    m_nWarmup = nWarmup;
    m_p0 = p0;
    m_p1 = p1;
    m_p2 = p2;
    m_vVisc = vVisc;
    m_colorMode = colorMode;
}

void NuminosumWorker::run()
{
    const auto& catalog = numinosum::presets();
    if (m_presetIdx < 0
        || m_presetIdx >= static_cast<int>(catalog.size())) {
        emit resultReady(m_epoch, {}, {}, 0, true, false);
        return;
    }

    if (!m_cached) {
        const auto cancel = [this]() { return isInterruptionRequested(); };
        const auto& preset = catalog[m_presetIdx];
        numinosum::Trajectory trajectory;

        if (preset.isMap) {
            trajectory = numinosum::iterateLab(
                m_equation, m_nIter, m_nWarmup,
                m_p0, m_p1, m_p2, m_vVisc, cancel);
        } else {
            const int formulaId = m_presetIdx - 1;
            if (formulaId == 28) {
                trajectory = numinosum::integrateMackeyGlass(
                    m_nIter, m_nWarmup, preset.dt, preset.x0,
                    m_p0, m_p1, m_p2, cancel);
            } else {
                trajectory = numinosum::integrateRK4(
                    formulaId, m_nIter, m_nWarmup, preset.dt,
                    preset.x0, preset.y0, preset.z0,
                    m_p0, m_p1, m_p2, cancel);
            }
        }

        if (trajectory.cancelled || isInterruptionRequested()) {
            emit resultReady(m_epoch, {}, {}, 0,
                             trajectory.diverged, true);
            return;
        }
        if (trajectory.n < 1) {
            emit resultReady(m_epoch, {}, {}, 0,
                             trajectory.diverged, false);
            return;
        }

        m_cached = std::make_shared<const numinosum::Trajectory>(std::move(trajectory));
    }
    const auto &trajectory = *m_cached;
    if (!m_field)
        m_field = numinosum::reconstruct(trajectory.points, m_nIter < 100000 ? 80 : 144,
            [this]() { return isInterruptionRequested(); });
    auto colors = numinosum::computeColors(
        m_colorMode, trajectory.points, trajectory.vels, trajectory.n);
    if (isInterruptionRequested()) {
        emit resultReady(m_epoch, {}, {}, 0,
                         trajectory.diverged, true);
        return;
    }
    emit resultReady(m_epoch, numinosum::Buffer(m_cached, &trajectory.points),
                     std::make_shared<const std::vector<float>>(std::move(colors)), trajectory.n,
                     trajectory.diverged, false, m_field);
}
