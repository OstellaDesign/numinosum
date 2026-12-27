// Filament shares the normalized Sigillum Vivus paths with the in-app badge.
#include "armistice/armistice_filament.h"
#include "armistice/armistice_theme.h"
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace Armistice::Filament {
namespace {
constexpr double Pi = 3.14159265358979323846;
constexpr double Tau = 2 * Pi;
constexpr int AngleSteps = 120;
const QColor Gold(0xf8, 0xc4, 0x76), Blue(0x8e, 0xa9, 0xf8), Ember(0xe3, 0x21, 0x19);
const QColor Quad[] = {QColor(0xd5,0x7e,0x6a), QColor(0xb9,0x7e,0x93),
                       QColor(0x8c,0x7e,0xb8), QColor(0x6a,0x7d,0xd3)};

double unit(double x) { return std::clamp(x, 0.0, 1.0); }
double smooth(double x) { x = unit(x); return x*x*(3-2*x); }
double signedPower(double x, double p) { return std::copysign(std::pow(std::abs(x), p), x); }
QPointF polar(double t) { return {std::cos(t), std::sin(t)}; }
double length(QPointF p) { return std::hypot(p.x(), p.y()); }
QPointF rotate(QPointF p, double a) {
    const auto q = polar(a);
    return {p.x()*q.x()-p.y()*q.y(), p.x()*q.y()+p.y()*q.x()};
}

// Parameter by length on open or irregular paths. Ring samples retain their
// original angular index, including the deliberately unclosed glitch seam.
struct Arc {
    const Curve& points;
    QVector<double> distances{0.0};
    explicit Arc(const Curve& path) : points(path) {
        for (int i=1; i<path.size(); ++i)
            distances.append(distances.last()+length(path[i]-path[i-1]));
    }
    QPointF at(double t) const {
        double d = t * distances.last();
        auto i = std::upper_bound(distances.cbegin(), distances.cend(), d) - distances.cbegin();
        if (i >= points.size()) return points.last();
        double q = (d-distances[i-1]) / (distances[i]-distances[i-1]);
        return points[i-1] + (points[i]-points[i-1])*q;
    }
};

QPointF gate(double t) {
    const double a = (227-274*t)*Pi/180;
    return {signedPower(std::cos(a), .5), -signedPower(std::sin(a), .5)};
}
// The three open branches in CODEX/GLYPHS/ARIADNE/ariadne.ps.
// Rotate the astroid and flip the PostScript y-axis for Qt.
QPointF ariadneArch(double t) {
    const double angle = Pi * (1 - 1.5*t);
    const double x = std::cos(angle), y = std::sin(angle);
    return .625 * QPointF(x*x*x - y*y*y, -x*x*x - y*y*y);
}

Geometry folded(Profile style) {
    Geometry g;
    const bool diagonal = style == Profile::Diagonal;
    g.folds = diagonal ? 4 : 5;
    constexpr int steps = 360;
    Curve arch;
    for (int j=0; j<=steps; ++j) arch.append(gate(j/double(steps)));
    const Arc sweep(arch);
    g.rings.resize(RingCount);
    for (int j=0; j<=steps; ++j) {
        const double s = j/double(steps), t = Tau*s, f = 5*Tau*(s-.5);
        const QPointF z = polar(t), a = sweep.at(s);
        if (diagonal)
            g.star.append(.95*QPointF(z.x()*z.x()*z.x(), z.y()*z.y()*z.y()));
        else
            g.star.append(ariadneArch(s));
        for (int i=0; i<RingCount; ++i) {
            const double u = (i+1)/double(RingCount), h = std::sin(Pi*u);
            if (diagonal) {
                const double r = .83*u-(.29*h+.083*u)*std::cos(4*t)+.035*u*std::cos(8*t);
                g.rings[i].append(std::max(.005,r)*polar(t+.225*std::sin(4*t)*std::sin(Tau*u)));
            } else {
                const double r = .80*u+(.197*h+.065*u)*std::cos(f);
                g.rings[i].append(r*rotate(a,.105*std::sin(f)*std::sin(Tau*u))+QPointF(0,.095*u));
            }
        }
    }
    return g;
}
} // namespace

QString signature(const QString& appName, const QString& identityLat) {
    const auto name = appName.toUpper();
    return profile(name) == Profile::Flower ? identityLat.toUpper() : name;
}

Profile profile(const QString& key) {
    if (key == "EGREGORE") return Profile::Eye;
    if (key == "ASTERION") return Profile::Diagonal;
    if (key == "ARIADNE") return Profile::Arch;
    return Profile::Flower;
}

Parameters derive(const QString& name, const Tuning& tuning) {
    Parameters p;
    p.name = name.trimmed().toUpper();
    p.style = profile(p.name);
    p.seed = p.style == Profile::Arch ? QStringLiteral("PRAEFECTUS") : p.name;
    for (QChar ch : p.seed) p.asciiSum += ch.unicode();
    const int s = p.asciiSum;
    p.petals = 3+s%7;
    p.alpha = tuning.ferrite*(1+(s%11)/100.0);
    p.mu = tuning.decay*((p.seed.size()+s%13)/10.0);
    p.eps = tuning.delta*p.petals;
    p.hum = tuning.omega*(1+(s%5)/50.0);
    const auto colors = studioColors(p.name, p.seed);
    p.c1 = colors.first;
    p.c2 = colors.second;
    return p;
}

// Brighten a color toward ARGENT until it clears `minRatio` against `bg`.
// Idempotent; returns the original if it already passes.
static QColor liftAgainstBg(const QColor& c, const QColor& bg, double minRatio = 3.0) {
    if (contrastRatio(c, bg) >= minRatio) return c;
    QColor lifted = c;
    for (double t = 0.15; t <= 0.85; t += 0.15) {
        lifted = blend(c, Palette::ARGENT, t);
        if (contrastRatio(lifted, bg) >= minRatio) return lifted;
    }
    return lifted;
}

// Resolve the ring color: identity C1 (or override), lifted against
// the void bg if it's too dim to read. Shadow identities with very dark
// C1 get nudged toward Argent until they clear 3:1 on Stygian.
QColor resolveRingColor(const QString& identityLat, const QColor& override) {
    QColor base = override;
    if (!base.isValid()) {
        auto [c1, _] = identityColors(identityLat);
        base = c1.isValid() ? c1 : Palette::OPHANIM;
    }
    return liftAgainstBg(base, Palette::STYGIAN, 3.0);
}

// Resolve the star polygon color. Strategy:
//   1. Start from canonical C2 (the GRADUS_ALCHYMIAE gradient partner).
//   2. If C2 is too close to C1 in luminance (ratio < 1.6 — same hue
//      family, no separation), fall back to RUBEDO as a universal
//      complement.
//   3. Lift the result against the void bg if it's still too dim.
//
// This keeps the good pairings (OPHANIM↔RUBEDO, ARCANUM↔FULMEN,
// VENENUM↔FORNAX) intact while rescuing the failure cases (any
// shadow-shadow or same-hue pairing).
QColor resolveStarColor(const QString& identityLat, const QColor& ringColor) {
    auto [c1, c2] = identityColors(identityLat);
    QColor candidate = c2.isValid() ? c2 : Palette::RUBEDO;

    /* Hue/luminance separation guard: rings vs star must read distinct. */
    if (contrastRatio(candidate, ringColor) < 1.6) {
        candidate = Palette::RUBEDO;
    }
    /* Bg-contrast guard: lift toward Argent if too dim against Stygian. */
    return liftAgainstBg(candidate, Palette::STYGIAN, 3.0);
}

Geometry geometry(const QString& key) {
    const auto style = profile(key);
    if (style == Profile::Diagonal || style == Profile::Arch) return folded(style);
    auto coords = hashDiviner(key);
    /* Parameter wrap: clamp into a renderable range. Hash Diviner's raw
       (α, μ, ε) span is too wide for direct use. */
    double a = std::fmod(coords.alpha, 10.0) - 5.0;
    double m = std::fabs(std::fmod(coords.mu, 5.0)) + 0.1;
    double e = std::fabs(std::fmod(coords.eps, 3.0));

    /* Sides + jump: clamp(int(|μ| × φ), 3, 7) for vertex count;
       (int(|α|) % 3) + 1 for skip step. gcd=1 enforced so the star
       polygon is non-degenerate. Same coordinates → same star, always. */
    int sides = std::clamp(
        int(std::fabs(coords.mu) * Sacred::PHI_GOLDEN), 3, 7);
    int jump = (int(std::fabs(coords.alpha)) % 3) + 1;
    while (std::gcd(sides, jump) != 1) {
        if (++jump >= sides) { jump = 1; break; }
    }

    Geometry sigil;
    sigil.folds = sides;
    sigil.step = sides > 4 ? jump : 1;
    int glitch_period = std::max(2, int(m * 10 + 2));

    for (int i = 1; i <= RingCount; ++i) {
        QVector<QPointF> ring;
        ring.reserve(AngleSteps + 1);
        double progress = double(i) / RingCount;
        double base_r = progress;  // unit disk
        double twist_amp = std::sin(progress * Pi) * (e * 0.15);
        double glitch_amp = std::exp(-progress * m) * (a * 0.1);

        for (int ang = 0; ang <= AngleSteps; ++ang) {
            double theta = ang * 2.0 * Pi / AngleSteps;
            double twist = std::sin(theta * sides) * twist_amp;
            double ripple = std::cos(theta * sides * jump) * (a * 0.015) * progress;
            double glitch = (ang % glitch_period == 0) ? glitch_amp : 0.0;
            double final_r = std::max(0.01, base_r + twist + ripple + glitch);
            ring.append(QPointF(std::cos(theta) * final_r,
                                std::sin(theta) * final_r));
        }
        sigil.rings.append(ring);
    }

    /* Star polygon: sides+jump trace at radius 0.65, rotated by alpha. */
    double poly_r = 0.65;
    int step = (sides > 4) ? jump : 1;
    for (int i = 0; i <= sides; ++i) {
        int idx = (i == sides) ? 0 : (i * step) % sides;
        double theta = idx * (2.0 * Pi / sides) + (a * 0.5);
        sigil.star.append(QPointF(std::cos(theta) * poly_r,
                                  std::sin(theta) * poly_r));
    }

    return sigil;
}

namespace {
QColor ink(QColor color, double opacity) {
    color.setAlpha(qRound(255*unit(opacity)));
    return color;
}

QBrush gradient(QPointF axis, std::initializer_list<QColor> colors, double opacity) {
    QLinearGradient grad(-axis, axis);
    int i=0;
    for (const auto& color : colors)
        grad.setColorAt(i++/double(colors.size()-1), ink(color,opacity));
    return QBrush(grad);
}

QPointF draw(QPainter& p, const Curve& curve, const QBrush& brush, double width,
             double scale = 1, double fraction = 1, bool reverse = false, double opening = 1) {
    const int last = int(curve.size())-1;
    const int end = std::clamp(int(fraction*last), 1, last);
    auto point = [&](int i) {
        auto pt = curve[reverse ? last-i : i]*scale;
        pt.ry() *= opening;
        return pt;
    };
    QPainterPath path(point(0));
    for (int i=1; i<=end; ++i) path.lineTo(point(i));
    p.setPen(QPen(brush,width,Qt::SolidLine,Qt::RoundCap,Qt::BevelJoin));
    p.drawPath(path);
    return point(end);
}

void dot(QPainter& p, QPointF pos, double r, QColor color, double opacity) {
    p.setPen(Qt::NoPen);
    p.setBrush(ink(color,opacity));
    p.drawEllipse(pos,r,r);
    p.setBrush(Qt::NoBrush);
}

double lid(double x) { return std::sqrt(1.3*1.3+1-x*x)-1.3; }
void paintOpening(QPainter& p, Profile style, int frame) {
    const double fade = smooth(frame/15.0), o = smooth(frame/50.0);
    constexpr int steps = 320;
    if (style == Profile::Eye) {
        const double w = .32+.68*smooth(frame/35.0);
        const QColor edge(0xe3,0x45,0x24), copper(0xf2,0x87,0x35);
        Curve eye;
        for (int i=0; i<=steps; ++i) {
            const double x = 2.0*i/steps-1;
            eye.append(QPointF(149*x,lid(x)));
        }
        for (int side : {1,-1}) {
            for (int j=0; j<8; ++j)
                draw(p,eye,gradient({146,0},{edge,copper,Gold,copper,edge},fade*(j?.63:.99)),
                     j?.75:1.15,w,1,false,side*(144+7*j)*o);
            dot(p,{side*149*w,0},1.65,Gold,fade);
        }
    } else if (style == Profile::Diagonal) {
        const double power = 2/(4+(2.0/3-4)*o);
        Curve squircle;
        for (int i=0; i<=steps; ++i) {
            auto pt = polar(Tau*i/steps);
            squircle.append(QPointF(signedPower(pt.x(),power),signedPower(pt.y(),power)));
        }
        draw(p,squircle,signatureBrush(style,112,false,fade*.88),1.1,57+55*o);
    } else if (style == Profile::Arch) {
        Curve arch;
        for (int i=0; i<=steps; ++i) arch.append(gate(double(i)/steps)+QPointF(0,.095));
        for (double d : {.105,.17,.25,.35,.48,.62,.79,1.0}) {
            double opacity = fade*smooth((frame/50.0-.19*d)/.65)*.32*(1-.58*o);
            draw(p,arch,gradient(QPointF(.65,.22)*112,{Gold,Palette::ARGENT,Blue},opacity),.84,(66+50*o)*d);
        }
        // Trace both jambs before the open arch appears.
        const double reveal = smooth((frame-15)/36.0), release = 1-smooth((frame-60)/12.0);
        if (reveal*release > 0) {
            const auto brush = gradient(QPointF(.65,.22)*109,{Gold,Palette::ARGENT,Blue},release*.86);
            draw(p,arch.first(161),brush,1.42,66+43*o,reveal,true);
            draw(p,arch.last(161),brush,1.42,66+43*o,reveal);
        }
    }
}

QColor quadColor(double t) {
    double f = unit(t)*3;
    int i = std::min(2,int(f));
    f -= i;
    auto a = Quad[i], b = Quad[i+1];
    return QColor(int(a.red()+(b.red()-a.red())*f), int(a.green()+(b.green()-a.green())*f),
                  int(a.blue()+(b.blue()-a.blue())*f));
}
} // namespace

QBrush signatureBrush(Profile style, double radius, bool star, double opacity) {
    if (style == Profile::Diagonal) {
        const QPointF axis = QPointF(.57,-.57)*radius;
        if (star)
            return gradient(axis,{QColor(0xf9,0xa7,0x8a),Palette::ARGENT,
                                  QColor(0x86,0x9f,0xfc)},opacity);
        return gradient(axis,{Quad[0],Quad[1],Quad[2],Quad[3]},opacity);
    }
    const QPointF axis = QPointF(.65,.22)*radius;
    if (star) return gradient(QPointF(.60,.55)*radius,{Gold,Palette::ARGENT,Blue},opacity);
    return gradient(axis,{Gold,Palette::ARGENT,Blue},opacity);
}

QColor centerColor(Profile style) {
    if (style == Profile::Diagonal) return Ember;
    if (style == Profile::Arch) return Palette::RUBEDO;
    return Palette::FULMEN;
}

Bloom::Bloom(const Parameters& params)
    : m_params(params), m_glyph(geometry(params.name)),
      m_ring(resolveRingColor(params.seed,params.c1)),
      m_star(resolveStarColor(params.seed,m_ring)) {
    const Arc star(m_glyph.star);
    m_particles.reserve(ParticleCount);
    for (int i=1; i<=ParticleCount; ++i) {
        const double theta = Sacred::GOLDEN_ANGLE*i;
        const double r = 5*std::sqrt(double(i))*(1+Sacred::DELTA_ENT*std::log10(i+1.0))
                       * (1+.35*std::sin(params.petals*theta));
        const QPointF base = r*polar(theta);
        const double x = base.x(), y = base.y(), a = params.alpha, m = params.mu, e = params.eps;
        const QPointF warp = a*QPointF(std::sin(a*y)+m*std::cos(a*x)+e*std::sin(x*y),
                                        std::sin(a*x)-m*std::cos(a*y)+e*std::cos(x*y));
        const QPointF start = base+warp;
        const double t = std::fmod(theta/Tau,1.0);
        // Independent irrational steps choose the angle and one of the 24
        // visible badge rings. Every sixth point follows the star by length.
        const int k = int(24*std::sqrt(std::fmod(i*std::sqrt(3.0),1.0)));
        const auto& ring = m_glyph.rings[2*k];
        const double index = t*(ring.size()-1);
        const int j = int(index);
        const bool eye = params.style == Profile::Eye;
        QPointF dest = (eye?92:114)*(i%6 == 0 ? star.at(t)
                          : ring[j]+(ring[j+1]-ring[j])*(index-j));
        if (eye && i%5 == 1)
            dest = QPointF(2*t-1,(i%2?1:-1)*lid(2*t-1))*145*(1+.04*std::sin(double(i)));
        m_particles.append(Particle{start/(1+length(start)/242),dest+.85*warp,
                                    (1+std::sin(i*params.hum))*.5});
    }
}

void Bloom::paintParticles(QPainter& p, int frame) const {
    const double u = frame/double(FrameCount-1);
    const int count = std::min(ParticleCount,int(.8*std::pow(frame*1.12,1.8)));
    const int offset = int(m_params.eps*100);
    QFont font("JetBrains Mono");
    font.setPixelSize(7);
    p.setFont(font);
    const double w = QFontMetricsF(font).horizontalAdvance(QLatin1Char('M'));
    for (int i=1; i<=count; ++i) {
        const auto& particle = m_particles[i-1];
        const double mix = particle.mix, t = smooth((u-.04-.27*i/ParticleCount)/.56);
        QPointF pos = particle.start*(1-t)+particle.end*t;
        const bool star = i%6 == 0;
        QColor c;
        switch (m_params.style) {
        case Profile::Diagonal:
            c = quadColor((pos.x()-pos.y())/215+.5);
            if (star) c = blend(c,Palette::LUMEN,.46);
            break;
        case Profile::Arch:
            pos *= .46+.54*smooth(frame/54.0);
            c = star ? Gold : blend(Gold,Blue,unit(.5+pos.x()/183));
            break;
        case Profile::Eye:
            pos.ry() *= .08+.92*smooth(frame/42.0);
            if (i%5 == 1) c = blend(Ember,Gold,mix*mix*mix);
            else c = star ? QColor(0xff,0x47,0x35) : blend(m_ring,QColor(0xb1,0xc8,0xff),.49*mix);
            break;
        default:
            c = star ? m_star : blend(m_params.c1,m_params.c2,.34*mix);
        }
        const double opacity = (.38+.52*mix)*(1-.37*smooth((u-.46)/.39));
        if ((i-1)%3) dot(p,pos,.42+.43*mix,c,opacity*1.45);
        else {
            p.setPen(ink(c,opacity));
            p.drawText(pos+QPointF(-w*.5,2.6),QString(QLatin1Char(".,*oO8#"[(i+offset)%7])));
        }
    }
}

void Bloom::paintTraces(QPainter& p, int frame) const {
    const auto style = m_params.style;
    const bool custom = style == Profile::Arch || style == Profile::Diagonal;
    const double u = frame/double(FrameCount-1), radius = style == Profile::Eye ? 92 : 114;
    const double opening = style == Profile::Eye ? .04+.96*smooth(frame/48.0) : 1;
    for (int j=1; j<24; j+=2) {
        const double q = (j+1)/24.0, t = smooth((u-.04-.38*q)/.41);
        if (t<=0) continue;
        const bool reverse = j%4 == 3;
        const double opacity = (reverse ? .68+.29*q : .98)*unit(t*7);
        auto brush = custom ? signatureBrush(style,radius,false,opacity)
                     : QBrush(ink(blend(m_ring,Palette::ARGENT,.10+.17*std::sin(Pi*q)),opacity));
        auto tip = draw(p,m_glyph.rings[2*j],brush,reverse?.88:1.24,radius,t,reverse,opening);
        if (t>.01 && t<1) dot(p,tip,1.35,Palette::LUMEN,std::sqrt(std::sin(t*Pi)));
    }
    const double t = smooth((u-.28)/.36);
    if (t>0) {
        draw(p,m_glyph.star,ink(Palette::STYGIAN,t*.82),3.65,radius,t);
        auto brush = custom ? signatureBrush(style,radius,true,unit(t*8)) : QBrush(ink(m_star,t*8));
        auto tip = draw(p,m_glyph.star,brush,1.65,radius,t);
        if (t>.01 && t<1) dot(p,tip,1.7,Palette::LUMEN,std::sqrt(std::sin(t*Pi)));
    }
    dot(p,{},3.1,centerColor(style),smooth(frame/20.0));
}

void Bloom::paint(QPainter& painter, QPointF center, int frame, double size) const {
    if (frame <= 0 || size <= 0) return;
    frame = std::min(frame,FrameCount-1);
    const int pixels = std::clamp(qRound(size*painter.device()->devicePixelRatioF()),640,4096);
    QImage field(pixels,pixels,QImage::Format_RGB32);
    field.fill(Palette::STYGIAN);
    QPainter p(&field);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    p.translate(pixels*.5,pixels*.5);
    p.scale(pixels/320.0,pixels/320.0);
    paintOpening(p,m_params.style,frame);
    paintParticles(p,frame);
    paintTraces(p,frame);
    p.end();
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(center.x()-size*.5,center.y()-size*.5,size,size),field);
    painter.restore();
}

} // namespace Armistice::Filament
