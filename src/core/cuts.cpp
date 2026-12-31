#include "cuts.h"

#include <QVariantMap>

// Shorter than any frame. Hides rounding in times that came from frame numbers.
static constexpr double nothing = 1e-6;

Ranges Cuts::fromVariant(const QVariantList &list)
{
    Ranges ranges;
    for (const auto &item : list) {
        const auto range = item.toMap();
        ranges.append({range.value("from").toDouble(), range.value("to").toDouble()});
    }
    return ranges;
}

QVariantList Cuts::toVariant(const Ranges &ranges)
{
    QVariantList list;
    for (const auto &range : ranges) list.append(QVariantMap{{"from", range.from}, {"to", range.to}});
    return list;
}

Ranges Cuts::add(const Ranges &cuts, Range cut)
{
    if (cut.length() <= nothing) return cuts;
    Ranges result;
    for (const auto &other : cuts) {
        if (other.to < cut.from - nothing) {
            result.append(other);
        } else if (other.from <= cut.to + nothing) {
            cut = {qMin(cut.from, other.from), qMax(cut.to, other.to)};
        } else {
            result.append(cut);
            cut = other;
        }
    }
    result.append(cut);
    return result;
}

Ranges Cuts::kept(const Ranges &cuts, double duration)
{
    Ranges result;
    double from = 0;
    const auto keep = [&](double to) {
        if (to - from > nothing) result.append({from, to});
    };
    for (const auto &cut : cuts) {
        if (cut.from >= duration) break;
        keep(cut.from);
        from = qMax(from, cut.to);
    }
    keep(duration);
    return result;
}

double Cuts::length(const Ranges &ranges)
{
    double total = 0;
    for (const auto &range : ranges) total += range.length();
    return total;
}

double Cuts::toEdited(const Ranges &kept, double source)
{
    double edited = 0;
    for (const auto &range : kept) {
        if (source < range.to) return edited + qMax(0., source - range.from);
        edited += range.length();
    }
    return edited;
}

double Cuts::toSource(const Ranges &kept, double edited)
{
    for (const auto &range : kept) {
        if (edited < range.length() - nothing) return range.from + qMax(0., edited);
        edited -= range.length();
    }
    return kept.isEmpty() ? 0 : kept.last().to;
}

Ranges Cuts::after(const Ranges &kept, double edited)
{
    Ranges result;
    for (const auto &range : kept) {
        if (edited < range.length() - nothing) result.append({range.from + qMax(0., edited), range.to});
        edited -= range.length();
    }
    return result;
}
