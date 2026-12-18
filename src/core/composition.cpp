#include "media.h"

#include <algorithm>

static QString defaultCodec(const QVariantMap &stream, const QVariantMap &output)
{
    const auto type = stream.value("type").toString();
    if (type == "video") {
        const auto codec = output.value("imageCodec").toString();
        if (!codec.isEmpty()) return codec;
        if (output.value("muxer") == "matroska" && stream.value("image").toBool())
            return "ffv1";
        return "auto";
    }
    if (type == "audio" && output.value("muxer") == "matroska")
        return "copy";
    if (output.value("container") == stream.value("container"))
        return "copy";
    return Media::encoders(type).isEmpty() ? "copy" : "auto";
}

QVariantMap Media::changeFormat(const QVariantMap &settings, const QString &container)
{
    auto output = outputFormat(container);
    QVariantList tracks;
    for (const auto &value : settings.value("streams").toList()) {
        auto stream = value.toMap();
        stream["codec"] = defaultCodec(stream, output);
        tracks.append(stream);
    }
    output["streams"] = tracks;
    return output;
}

QVariantMap Media::append(QVariantMap settings, const Source &source, int input)
{
    const auto &defaults = source.defaults;
    auto tracks = settings.value("streams").toList();
    auto tags = settings.value("metadata").toList();
    if (tracks.isEmpty())
        settings = defaults;

    QMap<int, int> indices;
    const bool wasAudio = std::none_of(tracks.cbegin(), tracks.cend(), [](const auto &item) {
        return item.toMap().value("type") == "video";
    });
    for (const auto &value : defaults.value("streams").toList()) {
        auto stream = value.toMap();
        // Editor IDs are unique across the project. FFmpeg indices restart for every input.
        indices.insert(stream.value("local").toInt(), tracks.size());
        stream["input"] = input;
        stream["index"] = tracks.size();
        stream["codec"] = defaultCodec(stream, settings);
        tracks.append(stream);
    }
    for (const auto &value : defaults.value("metadata").toList()) {
        auto tag = value.toMap();
        const int local = tag.value("stream").toInt();
        if (local >= 0)
            tag["stream"] = indices.value(local);
        else if (input > 0)
            continue; // The first input owns file-level metadata.
        tags.append(tag);
    }
    settings["streams"] = tracks;
    settings["metadata"] = tags;
    // A still-image or audio container cannot hold the new combination.
    if (input > 0 && (settings.value("fixedImage").toBool() || wasAudio
                      || settings.value("muxer") == "gif" || settings.value("muxer") == "apng"))
        settings.insert(changeFormat(settings, "matroska"));
    return settings;
}

QStringList Media::arguments(const QList<QUrl> &inputs, const QString &filters, const QVariantMap &settings)
{
    QStringList args{"-nostdin", "-v", "error", "-n"};
    double length = 0;
    QSet<int> stills;
    int count = 0;
    for (const auto &item : settings.value("streams").toList()) {
        const auto stream = item.toMap();
        const int input = stream.value("input").toInt();
        count = qMax(count, input + 1);
        if (!stream.value("included").toBool()) continue;
        if (stream.value("image").toBool() && stream.value("type") == "video"
            && stream.value("standalone").toBool())
            stills.insert(input);
        length = qMax(length, stream.value("seconds").toDouble());
    }
    if (count > inputs.size()) return {};
    for (int i = 0; i < count; ++i) {
        args << "-protocol_whitelist" << "file,pipe";
        if (stills.contains(i) && length > 0 && !settings.value("fixedImage").toBool())
            args << "-stream_loop" << "-1" << "-t" << QString::number(length, 'f', 6);
        args << "-i" << inputs[i].toLocalFile();
    }
    // Output stream numbers change whenever an earlier input stream is excluded.
    QMap<int, int> mapped;
    for (const auto &item : settings.value("streams").toList()) {
        const auto stream = item.toMap();
        if (!stream.value("included").toBool())
            continue;
        const int index = stream.value("index").toInt();
        const auto output = QString::number(mapped.size());
        mapped.insert(index, mapped.size());
        args << "-map" << QString("%1:%2").arg(stream.value("input").toInt()).arg(stream.value("local").toInt());
        const auto codec = stream.value("codec").toString();
        if (!codec.isEmpty() && codec != "auto")
            args << "-c:" + output << codec;
        if (!filters.isEmpty() && stream.value("type") == "video")
            args << "-filter:" + output << filters;
    }
    if (mapped.isEmpty())
        return {};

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
    return args;
}
