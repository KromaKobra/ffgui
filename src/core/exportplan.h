#pragma once

#include "packets.h"

#include <QStringList>
#include <QUrl>
#include <QVariantMap>

namespace Media {
// The FFmpeg runs that write one file. Names without a folder belong to a temporary one,
// which has to be the working directory.
struct ExportPlan {
    // Name and content of the files that say how to join the pieces.
    QList<QPair<QString, QString>> lists;
    // Runs that write the pieces. Empty when one run does everything.
    QList<QStringList> pieces;
    // The last run, without its destination. Empty when there is nothing to export.
    QStringList arguments;
};
// Packets are listed per input. A stream without them is re-encoded when it is cut.
ExportPlan exportPlan(const QList<QUrl> &inputs, const QString &filters, const QVariantMap &settings,
                      const QList<PacketIndex> &packets = {});
// The parts of a track that the export re-encodes with a loss, in source time.
Ranges encodedRanges(const QVariantMap &track, bool filtered, const Ranges &cuts, const Packets &packets);
}
