#include "cuts.h"
#include "packets.h"

#include <QtTest>

#include <cmath>

// Range arithmetic and the choice of what to copy, on hand-written packet lists.
class CutsTest : public QObject
{
    Q_OBJECT

    static constexpr double fps = 30;

    // Packets in decode order, given as frame numbers. The listed frames are keyframes.
    static Media::Packets video(const QList<int> &order, const QList<int> &keys)
    {
        QList<Media::Packet> packets;
        for (int frame : order) packets.append({frame / fps, 1 / fps, keys.contains(frame)});
        return Media::arrange(packets);
    }

    // Groups of I P B B, as an encoder with two B-frames writes them: 0 3 1 2 | 4 7 5 6 | ...
    static Media::Packets grouped(int frames, const QList<int> &keys)
    {
        QList<int> order;
        for (int i = 0; i < frames; i += 4) order << i << i + 3 << i + 1 << i + 2;
        return video(order, keys);
    }

    static QString text(const QList<Media::Piece> &pieces)
    {
        QStringList out;
        for (const auto &p : pieces)
            out << QString("%1 %2+%3").arg(p.copy ? "copy" : "encode").arg(qRound(p.from * fps)).arg(p.frames);
        return out.join(", ");
    }

private slots:
    void mergesCuts()
    {
        Ranges cuts = Cuts::add({}, {5, 7});
        cuts = Cuts::add(cuts, {1, 2});
        QCOMPARE(cuts, (Ranges{{1, 2}, {5, 7}}));
        QCOMPARE(Cuts::add(cuts, {2, 3}), (Ranges{{1, 3}, {5, 7}}));
        QCOMPARE(Cuts::add(cuts, {1.5, 6}), (Ranges{{1, 7}}));
        QCOMPARE(Cuts::add(cuts, {4, 4}), cuts);
        QCOMPARE(Cuts::fromVariant(Cuts::toVariant(cuts)), cuts);
    }

    void keepsTheRest()
    {
        const auto kept = Cuts::kept({{0, 3}, {9, 14}}, 24);
        QCOMPARE(kept, (Ranges{{3, 9}, {14, 24}}));
        QCOMPARE(Cuts::length(kept), 16.);
        QCOMPARE(Cuts::kept({}, 24), (Ranges{{0, 24}}));
        QCOMPARE(Cuts::kept({{20, 30}}, 24), (Ranges{{0, 20}}));
        QCOMPARE(Cuts::kept({{0, 3}, {9, 14}}, 8), (Ranges{{3, 8}}));
        QVERIFY(Cuts::kept({{0, 24}}, 24).isEmpty());
    }

    void mapsTimes()
    {
        const Ranges kept{{3, 9}, {14, 24}};
        QCOMPARE(Cuts::toEdited(kept, 1), 0.);
        QCOMPARE(Cuts::toEdited(kept, 4), 1.);
        QCOMPARE(Cuts::toEdited(kept, 9), 6.);
        QCOMPARE(Cuts::toEdited(kept, 12), 6.);
        QCOMPARE(Cuts::toEdited(kept, 15), 7.);
        QCOMPARE(Cuts::toEdited(kept, 30), 16.);
        QCOMPARE(Cuts::toSource(kept, 0), 3.);
        QCOMPARE(Cuts::toSource(kept, 5), 8.);
        // A join belongs to what follows it, so playback jumps over the cut.
        QCOMPARE(Cuts::toSource(kept, 6), 14.);
        QCOMPARE(Cuts::toSource(kept, 16), 24.);
        QCOMPARE(Cuts::after(kept, 0), kept);
        QCOMPARE(Cuts::after(kept, 2), (Ranges{{5, 9}, {14, 24}}));
        QCOMPARE(Cuts::after(kept, 6), (Ranges{{14, 24}}));
        QVERIFY(Cuts::after(kept, 16).isEmpty());
    }

    void copiesBetweenKeyframes()
    {
        const auto packets = grouped(40, {0, 12, 24});
        QCOMPARE(packets.keys, (QList<int>{0, 12, 24}));
        // Nothing before the cut changes. After it, only frames up to the next keyframe do.
        QCOMPARE(text(Media::pieces(packets, {{0, 8 / fps}, {14 / fps, 40 / fps}})), "copy 0+8, encode 14+10, copy 24+16");
        // Frame 9 is stored after frame 11, which is cut.
        QCOMPARE(text(Media::pieces(packets, {{0, 10 / fps}})), "copy 0+9, encode 9+1");
        QCOMPARE(text(Media::pieces(packets, {{12 / fps, 40 / fps}})), "copy 12+28");
    }

    void encodesRangesWithoutKeyframe()
    {
        const auto packets = grouped(40, {0, 12, 24});
        QCOMPARE(text(Media::pieces(packets, {{13 / fps, 20 / fps}})), "encode 13+7");
        QCOMPARE(text(Media::pieces(packets, {{23 / fps, 25 / fps}})), "encode 23+1, copy 24+1");
        QVERIFY(Media::pieces({}, {{0, 1}}).isEmpty());
    }

    // Frames 6 and 7 follow keyframe 8 in the file and need the group before it.
    void skipsOpenKeyframes()
    {
        const auto packets = video({0, 1, 2, 3, 4, 5, 8, 6, 7, 9, 10, 11, 12, 13}, {0, 8, 12});
        QCOMPARE(packets.keys, (QList<int>{0, 12}));
        QCOMPARE(text(Media::pieces(packets, {{5 / fps, 14 / fps}})), "encode 5+7, copy 12+2");
    }

    // Millisecond timestamps, as Matroska stores them, and a rate that is not a whole number.
    void toleratesRounding()
    {
        const double rate = 30000 / 1001.;
        QList<Media::Packet> list;
        for (int i = 0; i < 300; ++i) list.append({std::round(i / rate * 1000) / 1000, 0.033, i % 50 == 0});
        const auto packets = Media::arrange(list);
        for (int cut : {50, 51, 99, 101, 149}) {
            const auto pieces = Media::pieces(packets, {{cut / rate, 200 / rate}});
            int frames = 0;
            for (const auto &p : pieces) frames += p.frames;
            QCOMPARE(frames, 200 - cut);
            QCOMPARE(pieces.first().frames, cut % 50 ? 50 - cut % 50 : 200 - cut);
        }
    }

    void splicesStayInSync()
    {
        const double packet = 1024 / 48000.;
        QList<Media::Packet> list;
        // Encoders put one packet before zero.
        for (int i = -1; i < 20000; ++i) list.append({i * packet, packet, true});
        const auto packets = Media::arrange(list);
        QVERIFY(packets.intra);
        QCOMPARE(Media::splices(packets, {{0, 5}}).first().shift, 0.);

        Ranges kept;
        for (int i = 0; i < 40; ++i) kept.append({i * 10 + 1.2345 + i * 0.0371, i * 10 + 6.789});
        const auto splices = Media::splices(packets, kept);
        QCOMPARE(splices.size(), kept.size());
        double cursor = 0;
        double ideal = 0;
        for (int i = 0; i < kept.size(); ++i) {
            QList<double> times;
            for (const auto &p : std::as_const(list))
                if (p.time >= splices[i].from && p.time < splices[i].to) times.append(p.time - splices[i].shift);
            // The first packet follows the last one of the previous range, without a gap.
            QVERIFY2(qAbs(times.first() - cursor) < 1e-6, qPrintable(QString::number(times.first() - cursor)));
            // Sound is never further from its picture than half a packet.
            const double heard = ideal + (times.first() + splices[i].shift - kept[i].from);
            QVERIFY2(qAbs(times.first() - heard) <= packet / 2 + 1e-6, qPrintable(QString::number(times.first() - heard)));
            cursor = times.last() + packet;
            ideal += kept[i].length();
        }
        QVERIFY(qAbs(cursor - ideal) <= packet / 2 + 1e-6);
    }

    // Sound that starts half a second into the file keeps its silence.
    void splicesKeepLateStart()
    {
        QList<Media::Packet> list;
        for (int i = 0; i < 100; ++i) list.append({0.5 + i * 0.02, 0.02, true});
        const auto packets = Media::arrange(list);
        QCOMPARE(Media::splices(packets, {{0, 1}, {2, 3}}).first().shift, 0.);
        QCOMPARE(Media::splices(packets, {{0.2, 1}}).first().shift, 0.2);
    }
};

QTEST_GUILESS_MAIN(CutsTest)
#include "tst_cuts.moc"
