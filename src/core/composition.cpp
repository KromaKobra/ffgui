#include "media.h"

#include <algorithm>

static QString defaultCodec(const QVariantMap &stream, const QVariantMap &output)
{
    const auto type = stream.value("type").toString();
    if (type == "video") {
        const auto codec = output.value("imageCodec").toString();
        if (!codec.isEmpty()) return codec;
        if (stream.value("image").toBool())
            return output.value("muxer") == "matroska" ? "ffv1" : "auto";
    }
    if ((type == "video" || type == "audio") && output.value("muxer") == "matroska")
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
