#include "media.h"
#include "packets.h"

#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>

#include <optional>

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
    static thread_local QMap<QString, QVariantMap> cache;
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

static double frameRate(const QJsonObject &stream)
{
    for (const auto &key : {"avg_frame_rate", "r_frame_rate"}) {
        const auto values = stream[key].toString().split('/');
        const auto divisor = values.value(1).toDouble();
        const double rate = divisor > 0 ? values.first().toDouble() / divisor : 0;
        if (rate > 0 && rate <= 1000)
            return rate;
    }
    return 0;
}

static double durationOf(const QJsonObject &stream, double fallback)
{
    double seconds = stream["duration"].toString().toDouble();
    // Matroska often stores the individual track end time in a tag.
    if (seconds <= 0) {
        const auto parts = stream["tags"].toObject()["DURATION"].toString().split(':');
        if (parts.size() == 3)
            seconds = parts[0].toDouble() * 3600 + parts[1].toDouble() * 60 + parts[2].toDouble();
    }
    return seconds > 0 ? seconds : fallback;
}

static QImage picture(const QString &path, int index, bool audio)
{
    QStringList args{"-nostdin", "-v", "error", "-protocol_whitelist", "file,pipe", "-i", path};
    const auto spec = "0:" + QString::number(index);
    if (audio)
        args << "-filter_complex" << "[" + spec + "]aformat=channel_layouts=mono,aresample=8000,"
                "showwavespic=s=1200x96:colors=0x72ddca:scale=sqrt:draw=full[out]" << "-map" << "[out]";
    else
        args << "-map" << spec;
    args << "-frames:v" << "1" << "-c:v" << "png" << "-f" << "image2pipe" << "pipe:1";
    return QImage::fromData(run("ffmpeg", args), "PNG");
}

Media::Source Media::read(const QUrl &url)
{
    Source source;
    source.url = url;
    const auto path = url.toLocalFile();
    source.bytes = QFileInfo(path).size();
    QImageReader reader(path);
    reader.setAutoTransform(true);
    auto &frame = source.image;
    frame = reader.read();
    const auto json = run("ffprobe", {"-v", "error", "-protocol_whitelist", "file,pipe",
        "-show_entries", "format=format_name,duration:stream=index,codec_type,codec_name,duration,"
        "avg_frame_rate,r_frame_rate,nb_frames:stream_disposition=attached_pic:format_tags:stream_tags",
        "-of", "json", "-i", path});
    const auto info = QJsonDocument::fromJson(json).object();
    auto streams = info["streams"].toArray();
    const auto format = info["format"].toObject();
    const auto suffix = QFileInfo(path).suffix().toLower();
    const auto container = sourceContainer(suffix, format["format_name"].toString());

    if (streams.isEmpty() && !frame.isNull())
        streams.append(QJsonObject{{"index", 0}, {"codec_type", "video"}, {"codec_name", suffix}});

    auto result = outputFormat(container);
    if ((container == "ipod" && (suffix == "m4a" || suffix == "m4b"))
        || (container == "mp4" && suffix == "m4v"))
        result["format"] = suffix;
    const double duration = format["duration"].toString().toDouble();
    const bool still = streams.size() == 1 && (result["muxer"] == "image2"
        || (result["fixedImage"].toBool() && reader.imageCount() <= 1 && duration <= 0.05)
        || (container == "gif" && reader.imageCount() == 1));
    QVariantList tracks, tags;
    appendTags(tags, format["tags"].toObject(), -1);
    if (still && supportsImageTags(suffix))
        appendTags(tags, imageTags(path, frame), -1);
    bool playable = false;
    bool firstVideo = true;
    std::optional<PacketIndex> packets;
    for (const auto &entry : streams) {
        const auto stream = entry.toObject();
        const int index = stream["index"].toInt();
        const QString type = stream["codec_type"].toString("unknown");
        const bool video = type == "video";
        const bool image = video && (still || stream["disposition"].toObject()["attached_pic"].toInt());
        double rate = video && !image ? frameRate(stream) : 0;
        double seconds = image ? 0 : durationOf(stream, duration);
        qint64 frames = stream["nb_frames"].toString().toLongLong();
        if (seconds <= 0 && rate > 0) seconds = frames / rate;
        if (seconds <= 0 && !image && (video || type == "audio")) {
            // Recording stopped before the length was written. Only the packets tell it.
            if (!packets) packets = indexPackets(path);
            const auto known = packets->value(index);
            if (!known.isEmpty()) seconds = known.times.last() + known.lengths.last();
        }
        if (!frames && rate > 0) frames = qRound64(seconds * rate);
        if (video) {
            if (!firstVideo || frame.isNull())
                source.pictures[index] = picture(path, index, false);
            else
                source.pictures[index] = frame;
            if (firstVideo)
                frame = source.pictures[index];
            firstVideo = false;
            playable |= !source.pictures[index].isNull();
        } else if (type == "audio") {
            playable = true;
            source.pictures[index] = picture(path, index, true);
        }
        appendTags(tags, stream["tags"].toObject(), index);
        tracks.append(QVariantMap{{"local", index}, {"type", type}, {"included", true},
            {"sourceCodec", stream["codec_name"].toString()}, {"image", image}, {"standalone", still},
            {"seconds", seconds}, {"frames", image ? 1 : frames}, {"rate", rate},
            {"fileName", url.fileName()}, {"container", container}});
    }
    if (!playable) {
        source.error = QObject::tr("Could not open %1. No readable video, image or audio stream.").arg(url.fileName());
        return source;
    }
    result["streams"] = tracks;
    result["metadata"] = tags;
    result["name"] = QFileInfo(path).completeBaseName() + "-edited";
    source.defaults = result;
    if (!frame.isNull()) {
        frame = frame.convertToFormat(QImage::Format_ARGB32);
        for (const auto &item : tracks) {
            const auto track = item.toMap();
            if (track["type"] == "video") {
                source.pictures[track["local"].toInt()] = frame;
                break;
            }
        }
        int counts[4][256] = {};
        for (int y = 0; y < frame.height(); ++y) {
            const auto line = reinterpret_cast<const QRgb *>(frame.constScanLine(y));
            for (int x = 0; x < frame.width(); ++x) {
                const QRgb p = line[x];
                ++counts[0][qGray(p)];
                ++counts[1][qRed(p)];
                ++counts[2][qGreen(p)];
                ++counts[3][qBlue(p)];
            }
        }
        for (const auto &channel : counts) {
            QVariantList bins;
            for (int n : channel)
                bins.append(n);
            source.histogram.append(QVariant(bins));
        }
    }
    return source;
}
