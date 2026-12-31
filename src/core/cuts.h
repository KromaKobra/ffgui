#pragma once

#include <QList>
#include <QVariantList>

// A stretch of time in seconds. It includes from and ends just before to.
struct Range {
    double from = 0;
    double to = 0;
    double length() const { return to - from; }
    bool operator==(const Range &other) const { return from == other.from && to == other.to; }
};
using Ranges = QList<Range>;

// Cuts are sorted ranges of source time that never overlap. What they leave is "kept".
// Source time counts the original file. Edited time counts only what is kept.
namespace Cuts {
Ranges fromVariant(const QVariantList &list);
QVariantList toVariant(const Ranges &ranges);
// Adds a cut and joins it with those it overlaps or touches.
Ranges add(const Ranges &cuts, Range cut);
Ranges kept(const Ranges &cuts, double duration);
double length(const Ranges &ranges);
// A time inside a cut maps to the join that replaces it.
double toEdited(const Ranges &kept, double source);
// A join maps to the start of what follows it.
double toSource(const Ranges &kept, double edited);
// What is left of the kept ranges from an edited time on.
Ranges after(const Ranges &kept, double edited);
}
