/*
 * numinosum_engine.cpp -- Attractor kernels + RK4 integrator + colors.
 *
 * ARMISTICE Protocol // NUMINOSUM
 */

#include "numinosum_engine.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace numinosum {

static const std::vector<AttractorPreset> s_presets = {
    { "Cosmopoiesis 3D", "alpha", "mu",   "eps",  1.1065,  1.1065, 0.012, 1.0,      0.1,   0.1,   0.1,   6.0,  true,  true  },
    { "Lorenz",          "sigma", "rho",  "beta", 10.0,    28.0,   2.6667, 0.005,   1.0,   1.0,   1.0,   60.0, false, false },
    { "Rossler",         "a",     "b",    "c",    0.2,     0.2,    5.7,    0.01,    1.0,   1.0,   0.0,   40.0, false, false },
    { "Chen",            "a",     "b",    "c",    35.0,    3.0,    28.0,   0.002,  -10.0,  0.0,  37.0,   60.0, false, false },
    { "Halvorsen",       "a",     "_",    "__",   1.89,    0.0,    0.0,    0.005,  -1.48, -1.51, 2.04,   20.0, false, false },
    { "Thomas",          "b",     "_",    "__",   0.208186,0.0,    0.0,    0.03,    1.1,   1.1,  -0.01,   8.0, false, false },
    { "Aizawa",          "a",     "b",    "c",    0.95,    0.7,    0.6,    0.01,    0.1,   0.0,   0.0,    5.0, false, false },
    { "Rabinovich-Fab",  "alpha", "gamma","_",    0.14,    0.10,   0.0,    0.005,  -1.0,   0.0,   0.5,    8.0, false, false },
    { "Nose-Hoover",     "a",     "_",    "__",   1.5,     0.0,    0.0,    0.02,    0.0,   5.0,   0.0,   15.0, false, false },
    { "Burke-Shaw",      "S",     "V",    "_",    10.0,    4.272,  0.0,    0.002,   0.6,   0.0,   0.0,    8.0, false, false },
    { "Dadras",          "a",     "b",    "c",    3.0,     2.7,    1.7,    0.005,   1.0,   1.0,   1.0,   30.0, false, false },
    { "Arneodo",         "a",     "b",    "c",   -5.5,     3.5,   -1.0,    0.01,    0.2,   0.2,  -0.75,  15.0, false, false },
    { "Sprott-B",        "a",     "b",    "_",    0.4,     1.2,    0.0,    0.02,    0.1,   0.5,   0.0,    6.0, false, false },
    { "Three-Scroll",    "a",     "b",    "c",    32.48,   45.84,  1.18,   0.0005, -0.29, -0.25, -0.59,  80.0, false, false },
    { "Lu-Chen",         "a",     "b",    "c",    36.0,    3.0,    20.0,   0.002,   0.1,   0.3,  -0.6,   80.0, false, false },
    { "Chua",            "alpha", "beta", "m0",   15.6,    28.58, -1.143,  0.005,   0.7,   0.0,   0.0,   10.0, false, false },
    /* ========== SPROTT catalog (1994) -- 19 minimal 3D chaotic flows. */
    /* Sprott-A: conservative, single parameter on the z-derivative. */
    { "Sprott-A",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    0.0,   0.5,   0.0,    8.0, false, false },
    { "Sprott-C",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    1.0,   1.0,   0.0,    6.0, false, false },
    { "Sprott-D",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    0.0,   0.5,   0.0,    8.0, false, false },
    { "Sprott-E",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    0.0,   1.0,   0.0,    6.0, false, false },
    { "Sprott-K",        "a",     "_",    "_",    0.3,     0.0,    0.0,    0.02,    0.3,   0.3,   0.2,    6.0, false, false },
    { "Sprott-L",        "a",     "b",    "_",    3.9,     0.9,    0.0,    0.02,    0.0,   0.1,   0.0,   10.0, false, false },
    { "Sprott-M",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    0.0,   0.0,   0.0,   10.0, false, false },
    { "Sprott-N",        "_",     "_",    "_",    0.0,     0.0,    0.0,    0.02,    0.5,   0.0,   0.0,    8.0, false, false },
    { "Sprott-Q",        "a",     "b",    "_",    3.1,     0.5,    0.0,    0.02,    0.0,   0.1,   0.0,   10.0, false, false },
    /* Biological + driven systems. */
    { "Hindmarsh-Rose",  "I",     "r",    "s",    3.25,    0.006,  4.0,    0.05,   -1.3,  -9.0,   0.5,   18.0, false, false },
    { "VdP Driven",      "mu",    "A",    "w",    2.0,     1.2,    0.63,   0.02,    0.0,   0.5,   0.0,   10.0, false, false },
    /* 4D hyperchaos projected into 3D -- Rossler's hyperchaotic system.
       State (x, y, z, w); we render (x, y, z) and let w drive internally. */
    { "Rossler (3D approximation)",      "a",     "b",    "d",    0.25,    3.0,    0.05,   0.04,   -10.0, -6.0,   0.0,   30.0, false, false },
    /* Hyperchaotic Chen (Li 2005): (x, y, z, w) -> render (x, y, z). */
    { "Hyper Chen (3D approximation)",      "a",     "b",    "c",    35.0,    3.0,    12.0,   0.002,  -10.0,  0.0,  37.0,   60.0, false, false },
    /* Mackey-Glass DDE (3D phase-space embedding via lag reconstruction). */
    { "Mackey-Glass",    "beta",  "gamma","tau",  2.0,     1.0,    2.0,    0.01,    1.2,   0.0,   0.0,    3.0, false, false },
};

const std::vector<AttractorPreset>& presets() { return s_presets; }

ParamRange paramRange(const std::string &label) {
    static const std::unordered_map<std::string, ParamRange> ranges = {
        {"sigma", {-5.0,  50.0}}, {"rho",   { 0.0, 100.0}}, {"beta",  { 0.0,  20.0}},
        {"a",     {-10.0, 50.0}}, {"b",     {-5.0,  50.0}}, {"c",     {-10.0, 50.0}},
        {"alpha", {-6.0,  30.0}}, {"mu",    {-5.0, 150.0}}, {"eps",   {-1.0,  15.0}},
        {"gamma", {-2.0,   2.0}},
        {"S",     { 0.0,  30.0}}, {"V",     { 0.0,  15.0}},
        {"m0",    {-3.0,   0.0}},
        {"_",     {-1.0,   1.0}}, {"__",    {-1.0,   1.0}},
    };
    auto it = ranges.find(label);
    if (it != ranges.end()) return it->second;
    return { -10.0, 10.0 };
}

/* =========================================================================
 * Cosmopoiesis 3D discrete map
 * ========================================================================= */
State advance(const Equation& eq, const State& p, double alpha, double mu,
              double epsilon, double viscosity)
{
    State next{};
    const int dim = eq.dimensions == 4 ? 4 : 3;
    for (int i = 0; i < dim; ++i) {
        const int mask = eq.row[i];
        const double x = p[i], y = p[(i+1) % dim];
        const double a = alpha + (i == 0 ? eq.spin : i == 1 ? -eq.spin : 0.);
        const double b = (mask & 2 ? -mu : mu) + eq.anchor;
        const double phase = viscosity*x*y;
        next[i] = (mask & 1 ? -1. : 1.) * std::sin(a*y) + b*std::cos(a*x)
                + (mask & 4 ? -epsilon : epsilon) *
                  (mask & 8 ? std::cos(phase) : std::sin(phase));
    }
    return next;
}

Trajectory iterateLab(const Equation& eq, int samples, int warmup, double alpha,
                      double mu, double epsilon, double viscosity, const CancelFn& cancel)
{
    Trajectory t;
    if(samples<1 || warmup<0 || eq.dimensions<2 || eq.dimensions>8) return t;
    if(eq.model!=Ring || eq.word!="A" || eq.transform || eq.turn || eq.angles!=std::array<double,5>{})
        return explore(eq,samples,warmup,alpha,mu,epsilon,viscosity,cancel);
    if(eq.dimensions!=3 && eq.dimensions!=4) return t;
    t.points.reserve(size_t(samples)*3);
    t.vels.reserve(samples);
    State p = eq.seed;
    const double angle = eq.dimensions == 4 ? eq.projection * std::acos(-1.)/180. : 0.;
    const double c = std::cos(angle), s = std::sin(angle);
    for (int i = -warmup; i < samples; ++i) {
        if ((i & 255) == 0 && cancel && cancel()) {
            Trajectory stopped;
            stopped.cancelled = true;
            return stopped;
        }
        const State q = advance(eq,p,alpha,mu,epsilon,viscosity);
        double speed2 = 0;
        for (int j = 0; j < eq.dimensions; ++j) {
            if (!std::isfinite(q[j]) || std::abs(q[j]) > 1e8) {
                t.diverged = true;
                return t;
            }
            speed2 += (q[j]-p[j])*(q[j]-p[j]);
        }
        if (i >= 0) {
            t.points.push_back(float(c*q[0]+s*q[3]));
            t.points.push_back(float(q[1]));
            t.points.push_back(float(q[2]));
            t.vels.push_back(float(std::sqrt(speed2)));
        }
        p = q;
    }
    t.n = samples;
    return t;
}

Trajectory iterateCosmo3D(int nIter, int nWarmup, double x0, double y0, double z0,
                          double alpha, double mu, double eps, double vVisc,
                          const CancelFn& cancel)
{
    Equation eq;
    eq.seed = {x0,y0,z0,0.};
    return iterateLab(eq,nIter,nWarmup,alpha,mu,eps,vVisc,cancel);
}

/* =========================================================================
 * 15 ODE systems -- indexed 0..14 (matches Python formula_id).
 * ========================================================================= */
static inline void attractorDeriv(int fid, double x, double y, double z,
                                  double p0, double p1, double p2,
                                  double &dx, double &dy, double &dz)
{
    dx = dy = dz = 0.0;
    switch (fid) {
    case 0:   /* Lorenz */
        dx = p0 * (y - x);
        dy = x * (p1 - z) - y;
        dz = x * y - p2 * z;
        break;
    case 1:   /* Rossler */
        dx = -y - z;
        dy = x + p0 * y;
        dz = p1 + z * (x - p2);
        break;
    case 2:   /* Chen */
        dx = p0 * (y - x);
        dy = (p2 - p0) * x - x * z + p2 * y;
        dz = x * y - p1 * z;
        break;
    case 3:   /* Halvorsen */
        dx = -p0 * x - 4.0 * y - 4.0 * z - y * y;
        dy = -p0 * y - 4.0 * z - 4.0 * x - z * z;
        dz = -p0 * z - 4.0 * x - 4.0 * y - x * x;
        break;
    case 4:   /* Thomas */
        dx = std::sin(y) - p0 * x;
        dy = std::sin(z) - p0 * y;
        dz = std::sin(x) - p0 * z;
        break;
    case 5: { /* Aizawa */
        const double d = 3.5, e = 0.25, f = 0.1;
        dx = (z - p1) * x - d * y;
        dy = d * x + (z - p1) * y;
        dz = p2 + p0 * z - z * z * z / 3.0 - (x * x + y * y) * (1.0 + e * z) + f * z * x * x * x;
    } break;
    case 6:   /* Rabinovich-Fabrikant */
        dx = y * (z - 1.0 + x * x) + p0 * x;
        dy = x * (3.0 * z + 1.0 - x * x) + p0 * y;
        dz = -2.0 * z * (p1 + x * y);
        break;
    case 7:   /* Nose-Hoover */
        dx = y;
        dy = -x + y * z;
        dz = p0 - y * y;
        break;
    case 8:   /* Burke-Shaw */
        dx = -p0 * (x + y);
        dy = -y - p0 * x * z;
        dz = p0 * x * y + p1;
        break;
    case 9: { /* Dadras */
        const double d = 2.0, e = 9.0;
        dx = y - p0 * x + p1 * y * z;
        dy = p2 * y - x * z + z;
        dz = d * x * y - e * z;
    } break;
    case 10:  /* Arneodo */
        dx = y;
        dy = z;
        dz = -p0 * x - p1 * y - z + p2 * x * x * x;
        break;
    case 11:  /* Sprott-B */
        dx = p0 * y * z;
        dy = x - p1 * y;
        dz = 1.0 - x * y;
        break;
    case 12:  /* Three-Scroll */
        dx = p0 * (y - x) + p2 * x * z;
        dy = p1 * x - x * z + y;
        dz = p2 * z + x * y - 0.5 * x * x;
        break;
    case 13: { /* Lu-Chen */
        const double ab = (std::fabs(p0 + p1) > 1e-10) ? -(p0 * p1) / (p0 + p1) : 0.0;
        dx = ab * x - y * z + p2;
        dy = p0 * y + x * z;
        dz = p1 * z + x * y;
    } break;
    case 14: { /* Chua */
        const double m1 = -0.7143;
        const double hx = p2 * x + 0.5 * (m1 - p2) * (std::fabs(x + 1.0) - std::fabs(x - 1.0));
        dx = p0 * (y - x - hx);
        dy = x - y + z;
        dz = -p1 * y;
    } break;

    /* ===== Sprott 1994 catalog ===== */
    case 15:  /* Sprott-A */
        dx = y;
        dy = -x + y * z;
        dz = 1.0 - y * y;
        break;
    case 16:  /* Sprott-C */
        dx = y * z;
        dy = x - y;
        dz = 1.0 - x * x;
        break;
    case 17:  /* Sprott-D */
        dx = -y;
        dy = x + z;
        dz = x * z + 3.0 * y * y;
        break;
    case 18:  /* Sprott-E */
        dx = y * z;
        dy = x * x - y;
        dz = 1.0 - 4.0 * x;
        break;
    case 19:  /* Sprott-K */
        dx = x * y - z;
        dy = x - y;
        dz = x + p0 * z;
        break;
    case 20:  /* Sprott-L */
        dx = y + 3.9 * z;
        dy = p0 * x * x - y;
        dz = 1.0 - x;
        break;
    case 21:  /* Sprott-M */
        dx = -z;
        dy = -x * x - y;
        dz = 1.7 * (1.0 + x) + y;
        break;
    case 22:  /* Sprott-N */
        dx = -2.0 * y;
        dy = x + z * z;
        dz = 1.0 + y - 2.0 * z;
        break;
    case 23:  /* Sprott-Q */
        dx = -z;
        dy = x - y;
        dz = p0 * x + y * y + p1 * z;
        break;

    /* ===== Hindmarsh-Rose neuron (3D spiking) ===== */
    case 24: {
        const double a_hr = 1.0, b_hr = 3.0, c_hr = 1.0, d_hr = 5.0;
        const double x0_hr = -1.6;
        dx = y - a_hr * x * x * x + b_hr * x * x - z + p0;   /* p0 = I */
        dy = c_hr - d_hr * x * x - y;
        dz = p1 * (p2 * (x - x0_hr) - z);                    /* p1=r, p2=s */
    } break;

    /* ===== Van der Pol driven (2D + time phase) =====
       z carries the forcing phase; grows linearly, sin(z) drives the
       oscillator. Treating phase as 3rd dimension renders as helical
       rings through parameter space. */
    case 25: {
        dx = y;
        dy = p0 * (1.0 - x * x) * y - x + p1 * std::cos(z);
        dz = p2;
    } break;

    /* ===== Rossler 4D hyperchaos (3D projection) =====
       True 4D: dx=-y-z, dy=x+ay+w, dz=b+xz, dw=-cz+dw.
       3D projection feeds the w-contribution back via z modulation. */
    case 26: {
        dx = -y - z;
        dy = x + p0 * y;
        dz = p1 + x * z - p2 * z;   /* p2 emulates w->z coupling */
    } break;

    /* ===== Hyper Chen (3D projection) =====
       Hyperchaotic Chen system (Li 2005) with w folded into z decay. */
    case 27: {
        dx = p0 * (y - x);
        dy = (p2 - p0) * x - x * z + p2 * y;
        dz = x * y - p1 * z - 0.5 * z;
    } break;

    /* Mackey-Glass (case 28) is handled outside attractorDeriv -- it's a
       delay differential equation, not an ODE. See integrateMackeyGlass. */

    default: break;
    }
}

/* =========================================================================
 * Mackey-Glass delay differential equation.
 *
 *   dx/dt = beta * x(t - tau) / (1 + x(t - tau)^n) - gamma * x(t)
 *
 * Rendered in 3D via delay embedding: at each emitted sample we output
 *   (x(t), x(t - tau), x(t - 2*tau))
 * which reconstructs the attractor in a 3-space coordinate chart. Uses
 * a circular history buffer sized to hold 2 * tau / dt + slack samples.
 * ========================================================================= */
Trajectory integrateMackeyGlass(int nIter, int nWarmup, double dt,
                                double x0, double beta, double gamma_,
                                double tau, const CancelFn& cancel)
{
    Trajectory t;
    if (nIter < 1) return t;
    const double n_hill = 9.65;     /* canonical Hill exponent */
    tau = std::max(0.1, tau);
    const int lag  = std::max(1, static_cast<int>(std::round(tau / dt)));
    const int lag2 = std::max(1, static_cast<int>(std::round(2.0 * tau / dt)));
    const int bufN = std::max(lag2 + 8, 64);
    std::vector<double> hist(bufN, x0);
    int head = 0;

    auto readLag = [&](int l) {
        int idx = head - l;
        while (idx < 0) idx += bufN;
        return hist[idx];
    };
    auto pushHead = [&](double v) {
        head = (head + 1) % bufN;
        hist[head] = v;
    };

    double x = x0;
    auto step = [&]() {
        const double xl = readLag(lag);
        double pw = 1.0;
        for (int i = 0; i < 10; ++i) pw *= xl;   /* xl^9 (close to 9.65) */
        double denom = 1.0 + pw;
        const double dx = beta * xl / denom - gamma_ * x;
        x += dt * dx;
        pushHead(x);
    };

    for (int i = 0; i < nWarmup; ++i) {
        if ((i & 0xff) == 0 && cancel && cancel()) {
            t.cancelled = true;
            return t;
        }
        step();
    }

    t.points.reserve(static_cast<size_t>(nIter) * 3);
    t.vels.reserve(static_cast<size_t>(nIter));
    double prev = x;
    for (int i = 0; i < nIter; ++i) {
        if ((i & 0xff) == 0 && cancel && cancel()) {
            t.cancelled = true;
            t.points.clear();
            t.vels.clear();
            t.n = 0;
            return t;
        }
        step();
        if (!std::isfinite(x)) { t.diverged = true; continue; }
        const double x1 = readLag(lag);
        const double x2 = readLag(lag2);
        t.points.push_back(static_cast<float>(x));
        t.points.push_back(static_cast<float>(x1));
        t.points.push_back(static_cast<float>(x2));
        t.vels.push_back(static_cast<float>(std::fabs(x - prev) / dt));
        prev = x;
    }
    t.n = static_cast<int>(t.vels.size());
    return t;
}

Trajectory integrateRK4(int fid, int nIter, int nWarmup, double dt,
                        double x0, double y0, double z0,
                        double p0, double p1, double p2,
                        const CancelFn& cancel)
{
    Trajectory t;
    if (nIter < 1) return t;
    double x = x0, y = y0, z = z0;
    auto step = [&](double &xx, double &yy, double &zz) {
        double k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
        attractorDeriv(fid, xx, yy, zz, p0, p1, p2, k1x, k1y, k1z);
        attractorDeriv(fid, xx + 0.5 * dt * k1x, yy + 0.5 * dt * k1y, zz + 0.5 * dt * k1z,
                       p0, p1, p2, k2x, k2y, k2z);
        attractorDeriv(fid, xx + 0.5 * dt * k2x, yy + 0.5 * dt * k2y, zz + 0.5 * dt * k2z,
                       p0, p1, p2, k3x, k3y, k3z);
        attractorDeriv(fid, xx + dt * k3x, yy + dt * k3y, zz + dt * k3z,
                       p0, p1, p2, k4x, k4y, k4z);
        xx += dt * (k1x + 2.0 * k2x + 2.0 * k3x + k4x) / 6.0;
        yy += dt * (k1y + 2.0 * k2y + 2.0 * k3y + k4y) / 6.0;
        zz += dt * (k1z + 2.0 * k2z + 2.0 * k3z + k4z) / 6.0;
        return std::sqrt(k1x * k1x + k1y * k1y + k1z * k1z);
    };
    for (int i = 0; i < nWarmup; ++i) {
        if ((i & 0xff) == 0 && cancel && cancel()) {
            t.cancelled = true;
            return t;
        }
        step(x, y, z);
        if (x * x + y * y + z * z > 1e8) { x = x0; y = y0; z = z0; t.diverged = true; }
    }
    t.points.reserve(static_cast<size_t>(nIter) * 3);
    t.vels.reserve(static_cast<size_t>(nIter));
    for (int i = 0; i < nIter; ++i) {
        if ((i & 0xff) == 0 && cancel && cancel()) {
            t.cancelled = true;
            t.points.clear();
            t.vels.clear();
            t.n = 0;
            return t;
        }
        const double v = step(x, y, z);
        if (x * x + y * y + z * z > 1e8) { x = x0; y = y0; z = z0; t.diverged = true; }
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) { t.diverged = true; continue; }
        t.points.push_back(static_cast<float>(x));
        t.points.push_back(static_cast<float>(y));
        t.points.push_back(static_cast<float>(z));
        t.vels.push_back(static_cast<float>(v));
    }
    t.n = static_cast<int>(t.vels.size());
    return t;
}

/* =========================================================================
 * Color helpers
 * ========================================================================= */
static std::vector<float> colorsByVelocity(const std::vector<float> &vel, int n) {
    std::vector<float> out(static_cast<size_t>(n) * 3);
    if (n < 1) return out;
    float vmin = vel[0], vmax = vel[0];
    for (int i = 0; i < n; ++i) {
        vmin = std::min(vmin, vel[i]);
        vmax = std::max(vmax, vel[i]);
    }
    float vrange = vmax - vmin;
    if (vrange < 1e-10f) vrange = 1.0f;
    for (int i = 0; i < n; ++i) {
        const float t = (vel[i] - vmin) / vrange;
        float r, g, b;
        if (t < 0.2f) {
            const float s = t / 0.2f;
            r = 0.02f + s * 0.18f; g = 0.02f + s * 0.08f; b = 0.15f + s * 0.65f;
        } else if (t < 0.4f) {
            const float s = (t - 0.2f) / 0.2f;
            r = 0.2f + s * 0.45f;  g = 0.1f;               b = 0.8f - s * 0.1f;
        } else if (t < 0.6f) {
            const float s = (t - 0.4f) / 0.2f;
            r = 0.65f + s * 0.25f; g = 0.1f + s * 0.15f;   b = 0.7f - s * 0.4f;
        } else if (t < 0.8f) {
            const float s = (t - 0.6f) / 0.2f;
            r = 0.9f + s * 0.1f;   g = 0.25f + s * 0.55f;  b = 0.3f - s * 0.2f;
        } else {
            const float s = (t - 0.8f) / 0.2f;
            r = 1.0f;              g = 0.8f + s * 0.2f;    b = 0.1f + s * 0.9f;
        }
        out[i * 3 + 0] = r;
        out[i * 3 + 1] = g;
        out[i * 3 + 2] = b;
    }
    return out;
}

static std::vector<float> colorsByTime(int n) {
    std::vector<float> out(static_cast<size_t>(n) * 3);
    for (int i = 0; i < n; ++i) {
        const float t = (n > 1) ? (i / static_cast<float>(n - 1)) : 0.0f;
        const float h = t * 0.85f;
        const float s = 0.8f;
        const float v = 0.5f + 0.5f * t;
        const float c = v * s;
        const float xv = c * (1.0f - std::fabs(std::fmod(h * 6.0f, 2.0f) - 1.0f));
        const float m = v - c;
        const int hi = static_cast<int>(h * 6.0f) % 6;
        float r, g, bl;
        switch (hi) {
        case 0: r = c + m;  g = xv + m; bl = m;       break;
        case 1: r = xv + m; g = c + m;  bl = m;       break;
        case 2: r = m;      g = c + m;  bl = xv + m;  break;
        case 3: r = m;      g = xv + m; bl = c + m;   break;
        case 4: r = xv + m; g = m;      bl = c + m;   break;
        default: r = c + m; g = m;      bl = xv + m;  break;
        }
        out[i * 3 + 0] = r;
        out[i * 3 + 1] = g;
        out[i * 3 + 2] = bl;
    }
    return out;
}

static std::vector<float> colorsByCoord(const std::vector<float> &pts, int n) {
    std::vector<float> out(static_cast<size_t>(n) * 3);
    if (n < 1) return out;
    float xmin = pts[0], xmax = pts[0];
    float ymin = pts[1], ymax = pts[1];
    float zmin = pts[2], zmax = pts[2];
    for (int i = 0; i < n; ++i) {
        const float px = pts[i * 3 + 0];
        const float py = pts[i * 3 + 1];
        const float pz = pts[i * 3 + 2];
        xmin = std::min(xmin, px); xmax = std::max(xmax, px);
        ymin = std::min(ymin, py); ymax = std::max(ymax, py);
        zmin = std::min(zmin, pz); zmax = std::max(zmax, pz);
    }
    const float xr = (xmax - xmin > 1e-10f) ? (xmax - xmin) : 1.0f;
    const float yr = (ymax - ymin > 1e-10f) ? (ymax - ymin) : 1.0f;
    const float zr = (zmax - zmin > 1e-10f) ? (zmax - zmin) : 1.0f;
    for (int i = 0; i < n; ++i) {
        out[i * 3 + 0] = 0.1f + 0.9f * (pts[i * 3 + 0] - xmin) / xr;
        out[i * 3 + 1] = 0.1f + 0.9f * (pts[i * 3 + 1] - ymin) / yr;
        out[i * 3 + 2] = 0.1f + 0.9f * (pts[i * 3 + 2] - zmin) / zr;
    }
    return out;
}

std::vector<float> computeColors(ColorMode mode,
                                 const std::vector<float> &points,
                                 const std::vector<float> &vels,
                                 int n)
{
    switch (mode) {
    case COLOR_VELOCITY: return colorsByVelocity(vels, n);
    case COLOR_TIME:     return colorsByTime(n);
    case COLOR_COORD:    return colorsByCoord(points, n);
    }
    return colorsByVelocity(vels, n);
}

} /* namespace numinosum */
