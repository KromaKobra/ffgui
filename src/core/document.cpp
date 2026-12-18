#include "document.h"
#include "media.h"

#include <filesystem>

#include <QCoreApplication>
#include <QDir>
#include <QImageReader>
#include <QLocale>
#include <QRegularExpression>

Document::Document(QObject *parent) : QObject(parent)
{
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_staging.reset();
            emit busyChanged();
            emit failed(tr("Unable to start %1. Check that it is on PATH.").arg(m_process.program()));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        QString error;
        if (status != QProcess::NormalExit || code || QFileInfo(m_encoded).size() <= 0) {
            error = QString::fromUtf8(m_process.readAllStandardError()).trimmed().left(600);
            if (error.isEmpty())
                error = tr("FFmpeg produced no output. Check the container and selected codecs.");
        } else if (!m_tagArgs.isEmpty()) {
            const auto args = m_tagArgs;
            m_tagArgs.clear();
            m_process.start("exiv2", args + QStringList{m_encoded});
            return;
        } else {
            // Stage beside the destination so even seekable muxers can publish atomically.
            std::error_code ec;
            std::filesystem::rename(QFile(m_encoded).filesystemFileName(),
                                    QFile(m_target).filesystemFileName(), ec);
            if (ec)
                error = QString::fromStdString(ec.message());
        }
        m_staging.reset();
        emit busyChanged();
        if (error.isEmpty())
            emit saved(m_target);
        else
            emit failed(error);
    });
}

Document::~Document()
{
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished();
    }
}

QUrl Document::sample() const
{
    return QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/portrait.png");
}

QString Document::fileSize() const
{
    return QLocale().formattedDataSize(QFileInfo(m_source.toLocalFile()).size(), 1);
}

bool Document::open(const QUrl &file)
{
    if (busy())
        return false;
    QImageReader reader(file.toLocalFile());
    reader.setAutoTransform(true);
    QImage image = reader.read();
    const auto defaults = Media::probe(file.toLocalFile(), image);
    if (image.isNull()) {
        emit failed(tr("Could not open %1. %2").arg(file.fileName(), reader.errorString()));
        return false;
    }
    m_image = image.convertToFormat(QImage::Format_ARGB32);
    m_source = file;
    m_defaults = defaults;
    int counts[4][256] = {};
    for (int y = 0; y < m_image.height(); ++y) {
        const auto line = reinterpret_cast<const QRgb *>(m_image.constScanLine(y));
        for (int x = 0; x < m_image.width(); ++x) {
            const QRgb p = line[x];
            ++counts[0][qGray(p)];
            ++counts[1][qRed(p)];
            ++counts[2][qGreen(p)];
            ++counts[3][qBlue(p)];
        }
    }
    m_channels.clear();
    for (const auto &channel : counts) {
        QVariantList bins;
        for (int n : channel)
            bins.append(n);
        m_channels.append(QVariant(bins));
    }
    emit loaded();
    return true;
}

QVariantList Document::containers() const
{
    return Media::containers();
}

QStringList Document::encoders(const QString &type) const
{
    return Media::encoders(type);
}

QVariantMap Document::outputFormat(const QString &container) const
{
    return Media::outputFormat(container);
}

QUrl Document::suggestedPath(const QString &name, const QString &format) const
{
    const auto dir = QFileInfo(m_source.toLocalFile()).dir();
    return QUrl::fromLocalFile(dir.filePath(name + "." + format));
}

static QStringList arguments(const QString &source, const QString &filters, const QVariantMap &settings)
{
    QStringList args{"-nostdin", "-v", "error", "-n", "-protocol_whitelist", "file,pipe", "-i", source};
    // Output stream numbers change whenever an earlier input stream is excluded.
    QMap<int, int> mapped;
    for (const auto &item : settings.value("streams").toList()) {
        const auto stream = item.toMap();
        if (!stream.value("included").toBool())
            continue;
        const int index = stream.value("index").toInt();
        const auto output = QString::number(mapped.size());
        mapped.insert(index, mapped.size());
        args << "-map" << "0:" + QString::number(index);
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

static QString quote(QString value)
{
    return "'" + value.replace("'", "'\\''") + "'";
}

static QString shellCommand(const QString &program, QStringList args)
{
    static const QRegularExpression special("[^a-zA-Z0-9_./:-]");
    for (auto &arg : args)
        if (arg.isEmpty() || arg.contains(special))
            arg = quote(arg);
    return program + " " + args.join(' ');
}

QString Document::command(const QString &filters, const QUrl &target, const QVariantMap &settings) const
{
    auto args = arguments(m_source.toLocalFile(), filters, settings);
    if (args.isEmpty())
        return {};
    args << target.toLocalFile();
    auto result = shellCommand("ffmpeg", args);
    auto tags = Media::imageTagArguments(settings);
    if (!tags.isEmpty()) {
        tags << target.toLocalFile();
        result += " && " + shellCommand("exiv2", tags);
    }
    return result;
}

void Document::save(const QString &filters, const QUrl &target, const QVariantMap &settings)
{
    if (busy())
        return;
    const QString path = target.toLocalFile();
    const auto format = settings.value("format").toString();
    const auto muxer = settings.value("muxer").toString();
    if (path.isEmpty() || !path.endsWith("." + format, Qt::CaseInsensitive)) {
        emit failed(tr("Choose a local file with the .%1 extension.").arg(format));
        return;
    }
    if (QFileInfo(path) == QFileInfo(m_source.toLocalFile())) {
        emit failed(tr("Choose a different file to preserve your original."));
        return;
    }
    const auto args = arguments(m_source.toLocalFile(), filters, settings);
    if (args.isEmpty()) {
        emit failed(tr("Include at least one stream."));
        return;
    }
    static const QStringList special{"dash", "hds", "hls", "segment", "stream_segment", "ssegment",
        "smoothstreaming", "tee", "webm_chunk", "rtp", "rtp_mpegts", "rtsp", "sap", "whip", "null"};
    if (muxer.isEmpty() || special.contains(muxer)) {
        emit failed(tr("This muxer needs a different destination. Export supports a single local file."));
        return;
    }
    auto staging = std::make_unique<QTemporaryDir>(QFileInfo(path).dir().filePath(".ffgui-XXXXXX"));
    if (!staging->isValid()) {
        emit failed(staging->errorString());
        return;
    }
    m_staging = std::move(staging);
    m_target = path;
    m_tagArgs = Media::imageTagArguments(settings);
    m_encoded = m_staging->filePath("output." + format);
    emit busyChanged();
    m_process.start("ffmpeg", args + QStringList{m_encoded});
}
