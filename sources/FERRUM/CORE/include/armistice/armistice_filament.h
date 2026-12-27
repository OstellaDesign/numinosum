#pragma once

#include "armistice_bootstrap.h"
#include <QBrush>
#include <QPointF>
#include <QVector>

class QPainter;

namespace Armistice::Filament {

inline constexpr int FrameCount = 80;
inline constexpr int FrameMs = 35;
inline constexpr int ParticleCount = 980;
inline constexpr int RingCount = 48;

enum class Profile { Flower, Eye, Diagonal, Arch };

// Only the artwork changes. App roles, typography and GRADUS remain independent.
QString signature(const QString& appName, const QString& identityLat);
Profile profile(const QString& key);

struct Tuning {
    double ferrite = Sacred::F_FERRITE;
    double decay = Sacred::H_DECAY;
    double delta = Sacred::DELTA_ENT;
    double omega = Sacred::OMEGA_HUM;
};

struct Parameters {
    QString name, seed;
    Profile style = Profile::Flower;
    int asciiSum = 0, petals = 0;
    double alpha = 0, mu = 0, eps = 0, hum = 0;
    QColor c1, c2;
};
Parameters derive(const QString& name, const Tuning& tuning = {});

using Curve = QVector<QPointF>;
struct Geometry {
    QVector<Curve> rings;
    Curve star;
    int folds = 0, step = 0;
};
Geometry geometry(const QString& key);
QColor resolveRingColor(const QString& key, const QColor& overrideColor);
QColor resolveStarColor(const QString& key, const QColor& ringColor);
QBrush signatureBrush(Profile style, double radius, bool star, double opacity = 1.0);
QColor centerColor(Profile style);

// Immutable paths and projected particle positions can be reused across seeks.
class Bloom {
public:
    explicit Bloom(const Parameters& parameters);
    const Geometry& glyph() const { return m_glyph; }
    void paint(QPainter& painter, QPointF center, int frame, double size = 320) const;
private:
    struct Particle {
        QPointF start, end;
        double mix;
    };
    Parameters m_params;
    Geometry m_glyph;
    QColor m_ring, m_star;
    QVector<Particle> m_particles;
    void paintParticles(QPainter& painter, int frame) const;
    void paintTraces(QPainter& painter, int frame) const;
};

} // namespace Armistice::Filament
