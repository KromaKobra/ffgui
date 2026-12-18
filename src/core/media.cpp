#include "media.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>

namespace {
QByteArray run(const QString &program, const QStringList &args)
{
    QProcess process;
    process.start(program, args);
    if (!process.waitForFinished(10000)) {
        process.kill();
        process.waitForFinished();
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode())
        return {};
    return process.readAllStandardOutput();
}

QStringList extensions(const QString &muxer)
{
    const QString help = QString::fromUtf8(run("ffmpeg", {"-hide_banner", "-h", "muxer=" + muxer}));
    static const QRegularExpression pattern(R"(Common extensions:\s*([a-zA-Z0-9_,]+))");
    return pattern.match(help).captured(1).toLower().split(',', Qt::SkipEmptyParts);
}

// FFmpeg exposes individual still formats as extensions of the image2 muxer.
struct Catalog {
    QVariantList options;
    QMap<QString, QString> muxers;
    QMap<QString, QStringList> codecs;
    QMap<QString, QStringList> videoEncoders;

    Catalog()
    {
        const QRegularExpression output(R"(^\s*E\s+(\S+)\s+(.+)$)");
        for (const auto &line : run("ffmpeg", {"-hide_banner", "-muxers"}).split('\n')) {
            const auto match = output.match(QString::fromUtf8(line));
            if (!match.hasMatch() || match.captured(1) == "=")
                continue;
            for (const auto &id : match.captured(1).split(','))
                muxers[id] = id;
        }
        if (muxers.contains("image2")) {
            for (const auto &ext : extensions("image2"))
                if (!muxers.contains(ext))
                    muxers[ext] = "image2";
        }
        const QRegularExpression encoder(R"(^\s*([VAS])\S{5}\s+(\S+))");
        const QRegularExpression codecName(R"(\(codec ([\w-]+)\))");
        for (const auto &line : run("ffmpeg", {"-hide_banner", "-encoders"}).split('\n')) {
            const auto match = encoder.match(QString::fromUtf8(line));
            if (!match.hasMatch() || match.captured(2) == "=")
                continue;
            const auto type = match.captured(1);
            const auto name = match.captured(2);
            codecs[type == "V" ? "video" : type == "A" ? "audio" : "subtitle"] << name;
            if (type == "V") {
                auto codec = codecName.match(QString::fromUtf8(line)).captured(1);
                videoEncoders[codec.isEmpty() ? name : codec] << name;
            }
        }
        for (auto it = muxers.cbegin(); it != muxers.cend(); ++it) {
            const auto &id = it.key();
            const QString label = id == "matroska" ? "Matroska (MKV)" : id.toUpper();
            options.append(QVariantMap{{"text", label}, {"value", id}});
        }
    }
};

const Catalog &catalog()
{
    static const Catalog instance;
    return instance;
}

QString sourceContainer(const QString &suffix, const QString &formats)
{
    const auto &muxers = catalog().muxers;
    if (suffix == "m4v" && formats.contains("mp4"))
        return "mp4";
    if (muxers.contains(suffix))
        return suffix;
    if (suffix == "m4a" || suffix == "m4b")
        return "ipod";
    for (const auto &name : formats.split(',')) {
        if (muxers.contains(name))
            return name;
        if (name.endsWith("_pipe") && muxers.contains(name.chopped(5)))
            return name.chopped(5);
    }
    return "png";
}

bool supportsImageTags(const QString &ext)
{
    static const QStringList formats{"jpg", "jpeg", "png", "webp", "tif", "tiff"};
    return formats.contains(ext);
}

// FFmpeg's still encoders ignore -metadata. Store textual tags as XMP without
// decoding and recompressing the encoded image. Never replay structural EXIF
// fields such as offsets or orientation on the transformed pixels.
const QMap<QString, QString> imageKeys{
    {"title", "Xmp.dc.title"}, {"description", "Xmp.dc.description"},
    {"copyright", "Xmp.dc.rights"}, {"artist", "Xmp.dc.creator"},
    {"Exif.Image.Artist", "Exif.Image.Artist"}, {"Exif.Image.Copyright", "Exif.Image.Copyright"},
    {"Exif.Image.ImageDescription", "Exif.Image.ImageDescription"},
    {"Exif.Photo.DateTimeOriginal", "Exif.Photo.DateTimeOriginal"}
};

QJsonObject imageTags(const QString &path, const QImage &frame)
{
    QJsonObject tags;
    for (const auto &key : frame.textKeys())
        if (!key.startsWith("XML:") && !key.isEmpty())
            tags.insert(key, frame.text(key));
    static const QRegularExpression fields(R"(^(\S+)\s+(?:Ascii|XmpText|XmpSeq|LangAlt)\s+(?:lang="x-default" )?(.+)$)");
    for (const auto &line : run("exiv2", {"-Pkyv", path}).split('\n')) {
        const auto match = fields.match(QString::fromUtf8(line));
        const auto name = match.captured(1);
        const auto key = name.startsWith("Xmp.ffgui.k")
            ? QString::fromUtf8(QByteArray::fromHex(name.mid(11).toLatin1())) : imageKeys.key(name);
        if (!key.isEmpty())
            tags.insert(key, match.captured(2));
    }
    return tags;
}

void appendTags(QVariantList &tags, const QJsonObject &object, int stream)
{
    for (auto i = object.begin(); i != object.end(); ++i)
        tags.append(QVariantMap{{"key", i.key()}, {"value", i.value().toString()}, {"stream", stream}});
}
}

QVariantList Media::containers()
{
    return catalog().options;
}

QStringList Media::encoders(const QString &type)
{
    return catalog().codecs.value(type);
}

QVariantMap Media::outputFormat(const QString &container)
{
    static QMap<QString, QVariantMap> cache;
    if (cache.contains(container))
        return cache.value(container);

    const QString muxer = catalog().muxers.value(container);
    QString ext = container;
    if (container == "image2")
        ext = "jpg";
    else if (!muxer.isEmpty() && container == muxer) {
        const auto list = extensions(muxer);
        if (!list.isEmpty() && !list.contains(container))
            ext = list.first();
    }
    static const QMap<QString, QString> imageCodecs{
        {"jpg","mjpeg"}, {"jpeg","mjpeg"}, {"tif","tiff"}, {"tga","targa"},
        {"jp2","jpeg2000"}, {"j2k","jpeg2000"}, {"j2c","jpeg2000"}, {"jls","jpegls"},
        {"jxl","jpegxl"}, {"pix","alias_pix"}, {"avif","av1"}, {"webp","webp"},
        {"ljpg","ljpeg"}, {"jxs","jpegxs"}, {"ras","sunrast"}, {"sun","sunrast"}
    };
    QString codec = imageCodecs.value(ext);
    if (muxer == "image2" && codec.isEmpty())
        codec = ext;
    // image2 will happily put arbitrary packets into a .png file. Offer
    // only encoders for the corresponding codec on fixed-format images.
    const auto choices = catalog().videoEncoders.value(codec);
    QString preferred = codec == "webp" ? "libwebp" : codec == "jpegxl" ? "libjxl" : codec;
    if (!choices.contains(preferred))
        preferred.clear();
    return cache[container] = {{"container", container}, {"muxer", muxer}, {"format", ext},
                               {"imageCodec", preferred}, {"imageEncoders", choices},
                               {"fixedImage", muxer == "image2" || !codec.isEmpty()}};
}

QStringList Media::imageTagArguments(const QVariantMap &settings)
{
    QStringList args;
    if (!supportsImageTags(settings.value("format").toString()))
        return args;
    for (const auto &item : settings.value("metadata").toList()) {
        const auto tag = item.toMap();
        if (tag.value("stream", -1).toInt() >= 0 || tag.value("value").toString().isEmpty())
            continue;
        const auto key = tag.value("key").toString().trimmed();
        auto name = imageKeys.value(key);
        if (name.isEmpty()) {
            if (!args.contains("-Mreg ffgui urn:ffgui:metadata:1.0/"))
                args << "-Mreg ffgui urn:ffgui:metadata:1.0/";
            name = "Xmp.ffgui.k" + QString::fromLatin1(key.toUtf8().toHex());
        }
        args << "-Mset " + name + " " + tag.value("value").toString();
    }
    return args;
}

QVariantMap Media::probe(const QString &path, QImage &frame)
{
    const auto json = run("ffprobe", {"-v", "error", "-protocol_whitelist", "file,pipe",
        "-show_entries", "format=format_name:stream=index,codec_type,codec_name:format_tags:stream_tags",
        "-of", "json", "-i", path});
    const auto info = QJsonDocument::fromJson(json).object();
    auto streams = info["streams"].toArray();
    const auto format = info["format"].toObject();
    const auto suffix = QFileInfo(path).suffix().toLower();
    const auto container = sourceContainer(suffix, format["format_name"].toString());

    if (frame.isNull() && !streams.isEmpty()) {
        const auto png = run("ffmpeg", {"-nostdin", "-v", "error", "-protocol_whitelist", "file,pipe",
            "-i", path, "-map", "0:v:0", "-frames:v", "1", "-c:v", "png", "-f", "image2pipe", "pipe:1"});
        frame.loadFromData(png, "PNG");
    }
    if (frame.isNull())
        return {};
    // Keep Qt-readable stills usable even on systems without ffprobe.
    if (streams.isEmpty())
        streams.append(QJsonObject{{"index", 0}, {"codec_type", "video"}, {"codec_name", suffix}});

    auto result = outputFormat(container);
    if ((container == "ipod" && (suffix == "m4a" || suffix == "m4b"))
        || (container == "mp4" && suffix == "m4v"))
        result["format"] = suffix;
    const bool still = result["fixedImage"].toBool() || container == "ico" || container == "gif"
                       || container == "apng";
    QVariantList tracks, tags;
    appendTags(tags, format["tags"].toObject(), -1);
    if (still && supportsImageTags(suffix))
        appendTags(tags, imageTags(path, frame), -1);
    for (const auto &entry : streams) {
        const auto stream = entry.toObject();
        const int index = stream["index"].toInt();
        const QString type = stream["codec_type"].toString("unknown");
        appendTags(tags, stream["tags"].toObject(), index);
        tracks.append(QVariantMap{{"index", index}, {"type", type}, {"included", true},
            {"sourceCodec", stream["codec_name"].toString()}, {"image", still && type == "video"}});
    }
    result["streams"] = tracks;
    result["metadata"] = tags;
    result["name"] = QFileInfo(path).completeBaseName() + "-edited";
    return result;
}
