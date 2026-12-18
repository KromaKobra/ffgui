#include "document.h"

#include <QCoreApplication>
#include <QDir>
#include <QImageReader>
#include <QLocale>

Document::Document(QObject *parent) : QObject(parent)
{
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        const auto data = m_process.readAllStandardOutput();
        if (m_output.write(data) != data.size())
            m_process.kill();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_output.cancelWriting();
            m_output.commit();
            emit busyChanged();
            emit failed(tr("Unable to start FFmpeg. Check that ffmpeg is on PATH."));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const bool ok = status == QProcess::NormalExit && code == 0 && m_output.pos() > 0;
        if (!ok)
            m_output.cancelWriting();
        const bool written = m_output.commit();
        emit busyChanged();
        if (ok && written)
            emit saved(m_output.fileName());
        else {
            const QString error = QString::fromUtf8(m_process.readAllStandardError()).trimmed();
            emit failed(error.isEmpty() ? m_output.errorString() : error.left(600));
        }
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
    const QImage image = reader.read();
    if (image.isNull()) {
        emit failed(tr("Could not open %1. %2").arg(file.fileName(), reader.errorString()));
        return false;
    }
    m_image = image.convertToFormat(QImage::Format_ARGB32);
    m_source = file;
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

QString Document::sampleColor(int x, int y) const
{
    return m_image.valid(x, y) ? m_image.pixelColor(x, y).name().toUpper() : QString();
}

QUrl Document::suggestedPath(const QString &name, const QString &format) const
{
    const QString base = QFileInfo(name).completeBaseName();
    const auto input = QFileInfo(m_source.toLocalFile());
    const QString suffix = base == input.completeBaseName() ? "-edited" : "";
    return QUrl::fromLocalFile(input.dir().filePath(base + suffix + "." + format));
}

static QString quote(QString path)
{
    return "'" + path.replace("'", "'\\''") + "'";
}

QString Document::command(const QString &filters, const QUrl &target, bool compact) const
{
    auto path = [compact](const QUrl &file) {
        return quote(compact ? file.fileName() : file.toLocalFile());
    };
    const QString vf = filters.isEmpty() ? "" : " -vf " + quote(filters);
    return "ffmpeg -n -i " + path(m_source) + vf + " -frames:v 1 " + path(target);
}

void Document::save(const QString &filters, const QUrl &target, const QString &format)
{
    if (busy())
        return;
    const QString path = target.toLocalFile();
    const QString codec = format == "jpg" ? "mjpeg" : format == "webp" ? "libwebp" : "png";
    if (path.isEmpty() || !path.endsWith("." + format, Qt::CaseInsensitive)) {
        emit failed(tr("Choose a local file with the .%1 extension.").arg(format));
        return;
    }
    if (QFileInfo(path) == QFileInfo(m_source.toLocalFile())) {
        emit failed(tr("Choose a different file to preserve your original."));
        return;
    }
    m_output.setFileName(path);
    if (!m_output.open(QIODevice::WriteOnly)) {
        emit failed(m_output.errorString());
        return;
    }
    emit busyChanged();
    // Stream a single encoded frame to an atomic file. No shell interprets paths or filters.
    QStringList args{"-nostdin", "-v", "error", "-i", m_source.toLocalFile()};
    if (!filters.isEmpty())
        args << "-vf" << filters;
    args << "-frames:v" << "1" << "-c:v" << codec << "-f" << "image2pipe" << "pipe:1";
    m_process.start("ffmpeg", args);
}
