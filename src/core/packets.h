#pragma once

#include "cuts.h"

#include <QMap>
#include <QString>

// What a stream's packets allow: where copying can start and stop, and what a cut has to re-encode.
namespace Media {
struct Packet {
    double time = 0;
    double length = 0;
    bool key = false;
};

// One stream. Frames are numbered in the order they are shown.
struct Packets {
    // What the file calls the time at which it starts. All times here count from there.
    double start = 0;
    QList<double> times;
    QList<double> lengths;
    // Clean points: the first n packets in the file are exactly the first n frames.
    QList<int> clean;
    // Clean points that start with a keyframe. Copying can begin at these.
    QList<int> keys;
    // Every frame stands alone, as in sound and editing codecs.
    bool intra = false;
    // What an H.264 stream tells decoders about its frames, by the names in the standard.
    QMap<QString, int> header;
    bool isEmpty() const { return times.isEmpty(); }
};
using PacketIndex = QMap<int, Packets>;

Packets arrange(const QList<Packet> &decodeOrder);
// Lists the packets of a local file by stream. Reads the whole file, so call it from a worker.
// A stream without usable times has a start but no packets.
PacketIndex indexPackets(const QString &path);

// Consecutive frames that are either copied or encoded, in source time.
struct Piece {
    bool copy = false;
    double from = 0;
    double to = 0;
    int frames = 0;
    // The keyframe to start at when decoding these frames.
    double key = 0;
};
QList<Piece> pieces(const Packets &packets, const Ranges &kept);

// Packets from one stretch of the source move back by shift. All others are dropped.
struct Splice {
    double from = 0;
    double to = 0;
    double shift = 0;
};
// Follows whole packets without gaps, never more than half a packet from the ideal time.
QList<Splice> splices(const Packets &packets, const Ranges &kept);
}
