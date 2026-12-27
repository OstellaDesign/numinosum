#pragma once
#include <QHash>
#include <QList>
#include <QString>
#include <cmath>

namespace Armistice {

// In catalogue priority order compare with every retained form. A chain
// of near matches must not erase a form distinct from the first one.
class EntityVariants {
    struct Form { double alpha, mu, eps; QString source; };
    QHash<QString, QList<Form>> forms;
public:
    void clear() { forms.clear(); }
    QString add(const QString& name, const QString& pillar, double alpha, double mu, double eps) {
        const auto source = pillar.section(':', -1).toUpper();
        auto& group = forms[name];
        int sequence = 1;
        for (const auto& form : group) {
            if (std::abs(alpha - form.alpha) < .002 && std::abs(mu - form.mu) < .002 &&
                std::abs(eps - form.eps) < .002) return {};
            if (form.source == source) ++sequence;
        }
        group.append(Form{alpha, mu, eps, source});
        if (group.size() == 1) return name;
        QString label = name + QStringLiteral(" · ") + source;
        if (sequence > 1) label += " " + QString::number(sequence);
        return label;
    }
};

} // namespace Armistice
