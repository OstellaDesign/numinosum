#pragma once
/*
 * numinosum_engine.h -- 16 chaotic systems + RK4 integrator + color helpers.
 *
 * Ports numinosum.py's attractor_deriv / integrate_rk4 / cosmo_3d_map /
 * compute_colors_{velocity,time,coord} verbatim. Trajectory output is
 * interleaved float32 (x0, y0, z0, x1, y1, z1, ...) ready for OpenGL VBO
 * upload. Color output is interleaved float32 (r, g, b, ...).
 *
 * ARMISTICE Protocol // ARCHITECTUS // NUMINOSUM
 */

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <memory>
namespace numinosum {
using Buffer = std::shared_ptr<const std::vector<float>>;

constexpr double V_VISC = 0.3036887665730936;   /* Cosmopoiesis 3D coupling; ln(F^3), canonized 2026-05-22 (was 0.3) */
constexpr double V_VISC_LEGACY = 0.3;           /* Pre-canon Numinosum / Ananke dialect. */

/* Preset catalog entry -- matches Python ATTRACTORS list. */
struct AttractorPreset {
    const char *name;
    const char *p0Label;
    const char *p1Label;
    const char *p2Label;
    double      p0Default;
    double      p1Default;
    double      p2Default;
    double      dt;
    double      x0, y0, z0;
    double      camDist;
    bool        isMap;          /* Cosmopoiesis 3D discrete map */
    bool        hasVSlider;     /* V-Tax slider (only Cosmopoiesis 3D) */
};

const std::vector<AttractorPreset>& presets();

/* Parameter soft ranges (min, max) per label -- used by sidebar sliders. */
struct ParamRange { double lo, hi; };
ParamRange paramRange(const std::string &label);

/* Result of an integration. Interleaved layouts for direct VBO upload.
   points: 3 * n floats. velocities: n floats. */
struct Trajectory {
    std::vector<float> points;
    std::vector<float> vels;
    int                n = 0;   /* count after divergence filtering */
    bool               diverged = false;
    bool               cancelled = false;
};

using CancelFn = std::function<bool()>;

/* Cosmopoiesis 3D discrete map (preset index 0). */
Trajectory iterateCosmo3D(int nIter, int nWarmup,
                          double x0, double y0, double z0,
                          double alpha, double mu, double eps,
                          double vVisc, const CancelFn& cancel = {});

/* RK4 integrator for preset indices 1..15 (formulaId = presetIdx - 1). */
Trajectory integrateRK4(int formulaId, int nIter, int nWarmup, double dt,
                        double x0, double y0, double z0,
                        double p0, double p1, double p2,
                        const CancelFn& cancel = {});

/* Mackey-Glass delay differential equation, rendered in 3D via delay
   embedding (x(t), x(t-tau), x(t-2*tau)). Special-cased because it's
   not an ODE -- needs a history ring buffer. */
Trajectory integrateMackeyGlass(int nIter, int nWarmup, double dt,
                                double x0, double beta, double gamma_,
                                double tau, const CancelFn& cancel = {});

/* Color modes: 0=velocity, 1=time, 2=coord. Returns interleaved RGB (3*n). */
enum ColorMode { COLOR_VELOCITY = 0, COLOR_TIME = 1, COLOR_COORD = 2 };
std::vector<float> computeColors(ColorMode mode,
                                 const std::vector<float> &points,
                                 const std::vector<float> &vels,
                                 int n);

} /* namespace numinosum */
