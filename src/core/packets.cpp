#include "packets.h"

#include <QProcess>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <numeric>

using namespace Media;

// The first number from 0 to count for which the test passes. It must keep passing after that.
template <typename Test>
static int firstWhere(int count, Test test)
{
    int low = 0;
    while (count > 0) {
        const int half = count / 2;
        if (test(low + half)) {
            count = half;
        } else {
            low += half + 1;
            count -= half + 1;
        }
    }
    return low;
}

Packets Media::arrange(const QList<Packet> &decodeOrder)
{
    const int count = decodeOrder.size();
    QList<int> shown(count);
    std::iota(shown.begin(), shown.end(), 0);
    std::stable_sort(shown.begin(), shown.end(), [&](int a, int b) { return decodeOrder[a].time < decodeOrder[b].time; });
    Packets result;
    QList<int> rank(count);
    for (int i = 0; i < count; ++i) {
        const auto &packet = decodeOrder[shown[i]];
        rank[shown[i]] = i;
        result.times.append(packet.time);
        result.lengths.append(packet.length);
    }
    for (int i = 0; i < count; ++i) {
        // Some files leave out the length of a packet. It lasts until the next one.
        if (result.lengths[i] > 0) continue;
        result.lengths[i] = i + 1 < count ? result.times[i + 1] - result.times[i] : i ? result.lengths[i - 1] : 0;
    }
    result.intra = count > 0;
    int newest = -1;
    for (int i = 0; i <= count; ++i) {
        if (newest == i - 1) {
            result.clean.append(i);
            if (i < count && decodeOrder[i].key && rank[i] == i) result.keys.append(i);
        }
        if (i == count) break;
        newest = qMax(newest, rank[i]);
        result.intra = result.intra && decodeOrder[i].key && rank[i] == i;
    }
    return result;
}

// Runs a program and hands over its output by line. A large file has too many packets to hold as text.
template <typename Read>
static bool readLines(const QString &program, const QStringList &args, Read read)
{
    QProcess process;
    process.start(program, args);
    const auto drain = [&] { while (process.canReadLine()) read(process.readLine().trimmed()); };
    while (process.state() != QProcess::NotRunning && process.waitForReadyRead(-1)) drain();
    process.waitForFinished();
    drain();
    return process.exitStatus() == QProcess::NormalExit && !process.exitCode();
}

// H.264 also marks frames as keys that a decoder can only start at when nothing came before.
// Copying after an encoded frame needs a full reset, which only an IDR frame gives.
static QList<double> resets(const QString &path, int stream)
{
    QList<double> times;
    double tick = 0;
    readLines("ffmpeg", {"-nostdin", "-v", "error", "-copyts", "-protocol_whitelist", "file,pipe",
                         "-i", path, "-map", "0:" + QString::number(stream), "-c", "copy",
                         "-bsf:v", "filter_units=pass_types=5", "-f", "framecrc", "pipe:1"},
              [&](const QByteArray &line) {
        if (line.startsWith("#tb 0: ")) {
            const auto parts = line.mid(7).split('/');
            tick = parts.first().toDouble() / qMax(1., parts.value(1).toDouble());
        } else if (!line.startsWith('#')) {
            times.append(line.split(',').value(2).trimmed().toDouble() * tick);
        }
    });
    std::sort(times.begin(), times.end());
    return times;
}

static QMap<QString, int> headerOf(const QString &path, int stream)
{
    QProcess process;
    process.start("ffmpeg", {"-nostdin", "-v", "verbose", "-protocol_whitelist", "file,pipe", "-i", path,
                             "-map", "0:" + QString::number(stream), "-c", "copy", "-frames:v", "1",
                             "-bsf:v", "trace_headers", "-f", "null", "-"});
    process.waitForFinished(-1);
    static const QRegularExpression field(
        " (profile_idc|max_num_ref_frames|max_num_reorder_frames|max_dec_frame_buffering) .*= (\\d+)");
    QMap<QString, int> header;
    for (auto match = field.globalMatch(QString::fromUtf8(process.readAllStandardError())); match.hasNext();) {
        const auto found = match.next();
        header.insert(found.captured(1), found.captured(2).toInt());
    }
    return header;
}

PacketIndex Media::indexPackets(const QString &path)
{
    QMap<int, QList<Packet>> streams;
    QSet<int> broken, h264;
    double start = 0;
    const bool complete = readLines("ffprobe", {"-v", "error", "-protocol_whitelist", "file,pipe", "-show_entries",
        "packet=stream_index,pts_time,duration_time,flags:stream=index,codec_name:format=start_time", "-of", "csv", path},
                                    [&](const QByteArray &line) {
        const auto fields = line.split(',');
        bool ok = false;
        if (fields.first() == "format") {
            const double seconds = fields.value(1).toDouble(&ok);
            if (ok) start = seconds;
        } else if (fields.first() == "stream" && fields.value(2) == "h264") {
            h264.insert(fields[1].toInt());
        } else if (fields.first() == "packet" && fields.size() >= 5) {
            const int stream = fields[1].toInt();
            const double time = fields[2].toDouble(&ok);
            // Without times there is no telling which frames a packet run holds.
            if (!ok) broken.insert(stream);
            streams[stream].append({time, fields[3].toDouble(), fields[4].startsWith('K')});
        }
    });
    if (!complete) return {};
    PacketIndex index;
    for (auto it = streams.begin(); it != streams.end(); ++it) {
        index[it.key()].start = start;
        if (broken.contains(it.key())) continue;
        if (h264.contains(it.key())) {
            const auto times = resets(path, it.key());
            for (auto &packet : it.value()) {
                if (!packet.key) continue;
                const auto near = std::lower_bound(times.cbegin(), times.cend(), packet.time - 0.0005);
                packet.key = near != times.cend() && *near < packet.time + 0.0005;
            }
        }
        // The rest of the app, like FFmpeg, counts from the start of the file.
        for (auto &packet : it.value()) packet.time -= start;
        index[it.key()] = arrange(it.value());
        index[it.key()].start = start;
        if (h264.contains(it.key())) index[it.key()].header = headerOf(path, it.key());
    }
    return index;
}

QList<Piece> Media::pieces(const Packets &packets, const Ranges &kept)
{
    QList<Piece> result;
    const int count = packets.times.size();
    if (!count) return result;
    // A frame belongs to a range even if its time was rounded down a little.
    const double slack = 0.25 * (packets.times.last() + packets.lengths.last() - packets.times.first()) / count;
    const auto frameAt = [&](double time) {
        return firstWhere(count, [&](int i) { return packets.times[i] >= time - slack; });
    };
    const double end = packets.times.last() + packets.lengths.last();
    for (const auto &range : kept) {
        const int first = frameAt(range.from), last = frameAt(range.to);
        const auto add = [&](bool copy, int from, int to) {
            if (from >= to) return;
            const auto next = std::upper_bound(packets.keys.cbegin(), packets.keys.cend(), from);
            result.append({copy, packets.times[from], to < last ? packets.times[to] : qMin(range.to, end), to - from,
                           next == packets.keys.cbegin() ? packets.times.first() : packets.times[*std::prev(next)]});
        };
        const auto key = std::lower_bound(packets.keys.cbegin(), packets.keys.cend(), first);
        const int copyFrom = key == packets.keys.cend() || *key >= last ? last : *key;
        const int copyTo = copyFrom == last ? last
            : *std::prev(std::upper_bound(packets.clean.cbegin(), packets.clean.cend(), last));
        add(false, first, copyFrom);
        add(true, copyFrom, copyTo);
        add(false, copyTo, last);
    }
    return result;
}

QList<Splice> Media::splices(const Packets &packets, const Ranges &kept)
{
    QList<Splice> result;
    const int count = packets.times.size();
    const auto packetAt = [&](double time) {
        return firstWhere(count, [&](int i) { return packets.times[i] + packets.lengths[i] / 2 > time; });
    };
    double ideal = 0;
    double cursor = 0;
    for (const auto &range : kept) {
        // A range may start late because the last one ran over, or early because it fell short.
        const int first = packetAt(range.from <= 0 ? packets.times.value(0) : range.from + cursor - ideal);
        const double idealEnd = ideal + range.length();
        if (first < count) {
            const double start = packets.times[first], length = packets.lengths[first];
            const double wanted = ideal + start - range.from;
            // Sound that is missing in the source stays missing.
            if (range.from <= 0 || wanted - cursor > length) cursor = wanted;
            const int last = packetAt(start + idealEnd - cursor);
            if (last > first) {
                const bool toEnd = last == count;
                result.append({start - length / 4, toEnd ? packets.times.last() + length : packets.times[last] - length / 4,
                               start - cursor});
                cursor += (toEnd ? packets.times.last() + packets.lengths.last() : packets.times[last]) - start;
            }
        }
        ideal = idealEnd;
    }
    return result;
}
