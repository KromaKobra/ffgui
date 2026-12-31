#include "exportplan.h"
#include "media.h"

#include <QSet>

#include <limits>

using namespace Media;

namespace {
enum class Method {
    Whole,  // No cuts: copy or encode from start to end.
    Filter, // Encode what is kept.
    Splice, // Copy whole packets and drop those that are cut.
    Smart   // Copy, but encode the frames around cuts.
};

// Encodes in place of copying where frames have to change: the same codec, close to the source.
struct StandIn {
    QString encoder;
    QStringList options;
    // Whether decoders accept its frames in the middle of a copied stream.
    bool joins = false;
};

StandIn standIn(const QString &codec)
{
    static const QMap<QString, StandIn> known{
        {"h264", {"libx264", {"-crf", "16"}, true}},
        {"vp9", {"libvpx-vp9", {"-crf", "18", "-b", "0", "-deadline", "good", "-cpu-used", "4", "-row-mt", "1"}, true}},
        {"av1", {"libsvtav1", {"-crf", "18", "-preset", "6"}, true}},
        {"hevc", {"libx265", {"-crf", "18"}}},
    };
    const auto choice = known.value(codec);
    return encoders("video").contains(choice.encoder) ? choice : StandIn{};
}

// Encoding these again changes nothing, and it can cut between packets.
bool isLossless(const QString &codec)
{
    return codec == "ffv1" ? encoders("video").contains(codec)
        : (codec == "flac" || codec == "alac" || codec.startsWith("pcm_")) && encoders("audio").contains(codec);
}

// Editing codecs, whose frames never build on others. A file that marks every frame as a key is
// not enough: GIF does so too.
bool standsAlone(const QString &codec)
{
    static const QSet<QString> codecs{"mjpeg", "prores", "dnxhd", "cfhd", "jpeg2000", "dvvideo", "ffv1", "huffyuv",
                                      "ffvhuff", "utvideo", "rawvideo", "v210"};
    return codecs.contains(codec);
}

bool isPicture(const QVariantMap &track) { return track.value("type") == "video"; }
bool isStill(const QVariantMap &track) { return track.value("image").toBool(); }

Method methodFor(const QVariantMap &track, bool filtered, const Ranges &cuts, const Packets &packets)
{
    const auto type = track.value("type").toString();
    if (cuts.isEmpty() || isStill(track)) return Method::Whole;
    if (type != "video" && type != "audio") return Method::Splice;
    if (track.value("codec") != "copy" || packets.isEmpty() || (filtered && isPicture(track))) return Method::Filter;
    const auto codec = track.value("sourceCodec").toString();
    if (type == "audio") return isLossless(codec) ? Method::Filter : Method::Splice;
    if (packets.intra && standsAlone(codec)) return Method::Splice;
    return standIn(codec).joins ? Method::Smart : Method::Filter;
}

QStringList codecArguments(const QVariantMap &track, bool encode, const QString &output)
{
    const auto codec = track.value("codec").toString();
    if (codec.isEmpty() || codec == "auto") return {};
    if (codec != "copy" || !encode) return {"-c:" + output, codec};
    const auto source = track.value("sourceCodec").toString();
    if (isLossless(source)) return {"-c:" + output, source};
    const auto choice = standIn(source);
    if (choice.encoder.isEmpty()) return {};
    QStringList args{"-c:" + output, choice.encoder};
    for (int i = 0; i + 1 < choice.options.size(); i += 2)
        args << choice.options[i] + ":" + output << choice.options[i + 1];
    return args;
}

QString number(double seconds) { return QString::number(seconds, 'f', 6); }

// FFmpeg expressions: whether a time lies in one of the stretches, and how far it moves back.
// FFmpeg may count from the first stream in use, which differs between runs. With -copyts, times
// are always those in the file, so the start of the file is added here.
struct Expressions {
    QString inside;
    QString shift;
};
Expressions expressions(const QList<Splice> &stretches, double start, const QString &time)
{
    QStringList inside, shift;
    double moved = 0;
    for (auto part : stretches) {
        part = {part.from + start, part.to + start, part.shift + start};
        inside << (std::isinf(part.to) ? QString("gte(%1,%2)").arg(time, number(part.from))
                                       : QString("gte(%1,%2)*lt(%1,%3)").arg(time, number(part.from), number(part.to)));
        if (part.shift != moved)
            shift << QString("gte(%1,%2)*(%3)").arg(time, number(part.from), number(part.shift - moved));
        moved = part.shift;
    }
    return {inside.isEmpty() ? "0" : inside.join('+'), shift.isEmpty() ? "0" : shift.join('+')};
}

// The kept ranges with their distance from the edited time. Limits move early by the slack.
QList<Splice> stretches(const Ranges &kept, double slack)
{
    QList<Splice> result;
    double edited = 0;
    for (const auto &range : kept) {
        // Nothing before the start is cut, such as the packets that prime a sound decoder.
        const double from = range.from <= 0 ? -1e6 : range.from - slack;
        result.append({from, range.to - slack, range.from - edited});
        edited += range.length();
    }
    return result;
}

// A quarter of a frame keeps rounded timestamps on their side of a cut.
double slackOf(const QVariantMap &track)
{
    const double rate = track.value("rate").toDouble();
    return rate > 0 ? 0.25 / rate : 0;
}

QString cutFilter(const QVariantMap &track, const Ranges &kept, double start)
{
    const bool picture = isPicture(track);
    const auto parts = stretches(kept, picture ? slackOf(track) : 0);
    const QString prefix = picture ? "" : "a";
    // Sound is chosen in blocks. Shorter ones follow the cut to the millisecond.
    return (picture ? "" : "asetnsamples=n=48:p=0,")
        + QString("%1select='%2',%1setpts='PTS-(%3)/TB'")
              .arg(prefix, expressions(parts, start, "t").inside, expressions(parts, start, "T").shift);
}

QString cutPackets(const QList<Splice> &parts, double start)
{
    return QString("noise=drop='not(%1)',setts=ts='TS-(%2)/TB'")
        .arg(expressions(parts, start, "pts*tb").inside, expressions(parts, start, "TS*TB").shift);
}

// A decoder may drop the frames that it holds back when these change in the middle of a stream,
// so encoded frames keep to what the copied ones around them promise.
QStringList matchingArguments(const Packets &packets)
{
    static const QMap<int, QString> profiles{{66, "baseline"}, {77, "main"}, {100, "high"}};
    const auto &header = packets.header;
    QStringList args;
    if (const auto profile = profiles.value(header.value("profile_idc")); !profile.isEmpty()) args << "-profile:v" << profile;
    const int held = header.value("max_dec_frame_buffering", header.value("max_num_ref_frames"));
    if (held > 0) args << "-refs" << QString::number(held);
    // How many frames can wait for one that is shown earlier. By default x264 lets two wait.
    const int waiting = header.value("max_num_reorder_frames", packets.clean.size() > packets.times.size() ? 0 : 2);
    if (waiting == 0) args << "-bf" << "0";
    if (waiting == 1) args << "-b-pyramid" << "none";
    return args;
}

const QStringList localFiles{"-protocol_whitelist", "file,pipe"};

QStringList pieceArguments(const Piece &piece, const Packets &packets, const QString &input, const QVariantMap &track, const QString &file)
{
    const double slack = 0.25 * (piece.to - piece.from) / piece.frames;
    // Some files can only be searched roughly. Start early and drop what comes before the piece.
    const double seek = qMax(0., (piece.copy ? piece.from : piece.key) - 1);
    QStringList source;
    if (seek > 0) source << "-ss" << number(seek);
    source << "-t" << number(piece.to - seek + 1) << localFiles << "-i" << input
           << "-map" << "0:" + track.value("local").toString();
    const auto first = number(piece.from - slack + packets.start), end = number(piece.to - slack + packets.start);
    QStringList args{"-nostdin", "-v", "error", "-n", "-copyts"};
    if (piece.copy) {
        args << source << "-c" << "copy" << "-bsf" << QString("noise=drop='not(gte(pts*tb,%1)*lt(pts*tb,%2))'").arg(first, end)
             << "-avoid_negative_ts" << "make_zero";
    } else {
        // The stored picture has to match the copied ones, so leave turning it to the player.
        args << "-noautorotate" << source << "-vf" << QString("select='gte(t,%1)',setpts=PTS-STARTPTS").arg(first)
             << "-frames:v" << QString::number(piece.frames) << "-fps_mode" << "passthrough"
             << codecArguments(track, true, "v");
        if (track.value("sourceCodec") == "h264") args << matchingArguments(packets);
    }
    // Joining does not convert times, so all pieces count in the same unit.
    return args << "-video_track_timescale" << "90000" << file;
}
}

ExportPlan Media::exportPlan(const QList<QUrl> &inputs, const QString &filters, const QVariantMap &settings,
                             const QList<PacketIndex> &packets)
{
    ExportPlan plan;
    const auto tracks = settings.value("streams").toList();
    const auto cuts = Cuts::fromVariant(settings.value("cuts").toList());
    double duration = 0, length = 0;
    QSet<int> stills;
    int count = 0;
    for (const auto &item : tracks) {
        const auto track = item.toMap();
        const int input = track.value("input").toInt();
        const double seconds = track.value("seconds").toDouble();
        count = qMax(count, input + 1);
        duration = qMax(duration, seconds);
        if (!track.value("included").toBool()) continue;
        if (isStill(track) && isPicture(track) && track.value("standalone").toBool()) stills.insert(input);
        length = qMax(length, seconds);
    }
    if (count > inputs.size()) return {};
    length = Cuts::length(Cuts::kept(cuts, length));
    auto kept = Cuts::kept(cuts, duration);
    if (!cuts.isEmpty() && kept.isEmpty()) return {};
    // Durations are estimates. What runs to the end keeps its last frame.
    if (!kept.isEmpty() && kept.last().to >= duration) kept.last().to = std::numeric_limits<double>::infinity();

    QStringList sources;
    for (int i = 0; i < count; ++i) {
        sources << localFiles;
        if (stills.contains(i) && length > 0 && !settings.value("fixedImage").toBool())
            sources << "-stream_loop" << "-1" << "-t" << number(length);
        sources << "-i" << inputs[i].toLocalFile();
    }
    // Output stream numbers change whenever an earlier input stream is excluded.
    QStringList streams;
    QMap<int, int> mapped;
    for (const auto &item : tracks) {
        const auto track = item.toMap();
        if (!track.value("included").toBool()) continue;
        const int index = track.value("index").toInt();
        const int input = track.value("input").toInt(), local = track.value("local").toInt();
        const auto output = QString::number(mapped.size());
        mapped.insert(index, mapped.size());
        const auto known = packets.value(input).value(local);
        const bool filtered = !filters.isEmpty() && isPicture(track);
        const auto method = methodFor(track, filtered, cuts, known);
        if (method == Method::Smart) {
            const auto name = "v" + output;
            const auto parts = Media::pieces(known, kept);
            if (parts.isEmpty()) return {};
            QString list = "ffconcat version 1.0\n";
            for (int i = 0; i < parts.size(); ++i) {
                const auto file = QString("%1-%2.mp4").arg(name).arg(i);
                plan.pieces.append(pieceArguments(parts[i], known, inputs[input].toLocalFile(), track, file));
                list += "file " + file + "\n";
                // Every piece starts at its exact time, so rounding never adds up.
                if (i + 1 < parts.size())
                    list += "duration " + number(Cuts::toEdited(kept, parts[i + 1].from) - Cuts::toEdited(kept, parts[i].from)) + "\n";
            }
            plan.lists.append({name + ".ffconcat", list});
            const double start = Cuts::toEdited(kept, parts.first().from);
            if (start > 0.001) sources << "-itsoffset" << number(start);
            sources << localFiles << "-f" << "concat" << "-i" << name + ".ffconcat";
            streams << "-map" << QString::number(count + plan.lists.size() - 1) + ":0" << "-c:" + output << "copy";
            continue;
        }
        streams << "-map" << QString("%1:%2").arg(input).arg(local)
                << codecArguments(track, method == Method::Filter || filtered, output);
        QStringList chain;
        if (method == Method::Filter) chain << cutFilter(track, kept, known.start);
        if (filtered) chain << filters;
        if (!chain.isEmpty()) streams << "-filter:" + output << chain.join(',');
        if (method != Method::Splice) continue;
        // Subtitles have gaps between packets, so they move by exactly what is cut.
        const auto parts = track.value("type") == "audio" ? splices(known, kept) : stretches(kept, slackOf(track));
        streams << "-bsf:" + output << cutPackets(parts, known.start);
    }
    if (mapped.isEmpty()) return {};

    auto &args = plan.arguments;
    args << "-nostdin" << "-v" << "error" << "-n";
    if (!cuts.isEmpty()) args << "-copyts";
    args << sources << streams;
    args << "-map_metadata" << "-1" << "-map_metadata:s" << "-1" << "-map_chapters" << "-1";
    for (const auto &item : settings.value("metadata").toList()) {
        const auto tag = item.toMap();
        const int stream = tag.value("stream", -1).toInt();
        if (stream >= 0 && !mapped.contains(stream))
            continue;
        const auto key = tag.value("key").toString().trimmed();
        if (key.isEmpty() || key.contains('='))
            continue;
        args << (stream < 0 ? "-metadata" : "-metadata:s:" + QString::number(mapped.value(stream)))
             << key + "=" + tag.value("value").toString();
    }
    const auto muxer = settings.value("muxer").toString();
    if (muxer == "image2")
        args << "-frames:v" << "1" << "-update" << "1";
    if (muxer == "mp4" || muxer == "mov")
        args << "-movflags" << "use_metadata_tags";
    args << "-f" << muxer;
    return plan;
}

Ranges Media::encodedRanges(const QVariantMap &track, bool filtered, const Ranges &cuts, const Packets &packets)
{
    const auto type = track.value("type").toString();
    if (isStill(track) || (type != "video" && type != "audio")) return {};
    filtered = filtered && isPicture(track);
    const auto kept = Cuts::kept(cuts, track.value("seconds").toDouble());
    const bool copied = track.value("codec") == "copy" && !filtered;
    switch (methodFor(track, filtered, cuts, packets)) {
    case Method::Whole:
        return copied ? Ranges{} : kept;
    case Method::Filter:
        return copied && isLossless(track.value("sourceCodec").toString()) ? Ranges{} : kept;
    case Method::Splice:
        return {};
    case Method::Smart:
        break;
    }
    Ranges result;
    for (const auto &piece : pieces(packets, kept))
        if (!piece.copy) result.append({piece.from, piece.to});
    return result;
}
