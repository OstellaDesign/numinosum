#pragma once

#include "armistice_chrome.h"
#include "armistice_theme.h"

namespace Armistice {

// Opt in per studio. Retain the sidebar's own edge, dimensions and layout.
inline void setStudioGlow(ArmisticeSidebar *rail, const QColor &accent, const QColor &second,
                          double strength = .12) {
    rail->setGlow(accent, second, strength);
}

inline QString studioCommandCss(const QColor &accent, bool primary = false) {
    if (prefersHighContrast()) return {};
    return segmentedButtonCss(accent, ensureContrast(accent, Palette::SERAPH, 4.5),
                              primary, SegmentStyle::Tinted)
        + QStringLiteral("QPushButton:disabled {background:transparent;color:#89848e;"
                         "border-color:#28242c;}");
}

inline QString studioDangerCss() {
    return studioCommandCss(Palette::VISCERA);
}

inline QString studioQuietCss(const QColor& accent, bool primary = false) {
    if (Armistice::prefersHighContrast()) return QString();
    return QStringLiteral(
        "QPushButton {font:600 12px 'Inter'; padding:7px 8px; min-height:18px;"
        " background:%1; color:#e1d9e6; border:1px solid transparent; border-radius:3px;}"
        "QPushButton:hover { background:%2; }"
        "QPushButton:pressed { background:%3; }"
        "QPushButton:focus { border-color:%4; }"
        "QPushButton:disabled {color:#8a818e;background:transparent;}")
        .arg(primary ? Armistice::toHex(Armistice::blend(QColor("#100d13"),accent,.18)) : QStringLiteral("transparent"),
             Armistice::toHex(Armistice::blend(QColor("#100d13"),accent,.26)),
             Armistice::toHex(Armistice::blend(QColor("#100d13"),accent,.34)),Armistice::toHex(accent));
}

} // namespace Armistice
