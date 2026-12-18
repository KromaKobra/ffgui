#include "proxies.h"
#include "decoder.h"
#include "player.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QStorageInfo>

#include <cmath>

static constexpr int longSide = 1280;
// Generous: real proxies of this size and quality take 35 to 50 KB per frame.
static constexpr qint64 frameBytes = 60 * 1024;

Proxies::Proxies(QObject *parent) : QObject(parent)
{
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, [this] {
        m_tooSlow = true;
        m_process.kill();
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit && code == 0);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finish(false);
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        for (const auto &line : m_process.readAllStandardOutput().split('\n')) {
            if (m_task != Build || !line.startsWith("out_time_us=") || m_current.seconds <= 0) continue;
            setProgress(qBound(0, int(line.mid(12).toDouble() / 1e4 / m_current.seconds), 99));
        }
        if (m_task == Build && QFileInfo(m_part).size() > m_limit) m_process.kill();
    });
    // A crash can leave a partial file. Another window may still be writing a recent one.
    for (const auto &file : QDir(directory()).entryInfoList({"*.part"}, QDir::Files))
        if (file.lastModified().secsTo(QDateTime::currentDateTime()) > 600) QFile::remove(file.filePath());
}

Proxies::~Proxies()
{
    m_process.disconnect(this);
    abort();
}

QString Proxies::directory()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/proxies";
}

// Any change to the file gives it a new name, so a stale proxy is never found.
QString Proxies::location(const QString &path, int stream)
{
    const QFileInfo info(path);
    const auto identity = QString("1|%1|%2|%3|%4").arg(info.canonicalFilePath()).arg(info.size())
        .arg(info.lastModified().toMSecsSinceEpoch()).arg(stream);
    const auto name = QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha1).toHex();
    return directory() + "/" + QString::fromLatin1(name) + ".mkv";
}

QString Proxies::find(const QString &path, int stream)
{
    const auto file = location(path, stream);
    return QFileInfo::exists(file) ? file : QString();
}

void Proxies::setClips(const QList<Clip> &clips)
{
    m_clips = clips;
    for (const auto &clip : clips) {
        QFile file(find(clip.path, clip.stream));
        // The modification time records the last use, which trim() sorts by.
        if (!file.fileName().isEmpty() && file.open(QIODevice::Append))
            file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    }
    const bool wanted = std::any_of(clips.cbegin(), clips.cend(), [this](const Clip &clip) {
        return clip.path == m_current.path && clip.stream == m_current.stream;
    });
    if (m_task != Idle && !wanted) abort();
    if (m_task == Idle) next();
}

void Proxies::abort()
{
    const bool running = m_task != Idle;
    // Judge the clip again if it comes back.
    if (running) m_judged.remove(location(m_current.path, m_current.stream));
    m_task = Idle;
    m_deadline.stop();
    if (running && m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished();
    }
    if (!m_part.isEmpty()) QFile::remove(m_part);
    m_part.clear();
    setProgress(-1);
}

void Proxies::setProgress(int percent)
{
    if (m_progress == percent) return;
    m_progress = percent;
    emit progressChanged();
}

void Proxies::next()
{
    for (const auto &clip : std::as_const(m_clips)) {
        const auto file = location(clip.path, clip.stream);
        if (clip.pixels.width() * clip.pixels.height() <= 1280 * 720 || m_judged.contains(file)
            || QFileInfo::exists(file)) continue;
        m_judged.insert(file);
        m_current = clip;
        if (m_assumeSlow) {
            build();
            return;
        }
        m_task = Probe;
        m_tooSlow = false;
        // Decode two seconds of the clip. A clip that misses the deadline is too slow.
        const double length = clip.seconds > 0 ? qMin(2., clip.seconds) : 2;
        m_process.setChildProcessModifier({});
        m_process.start("ffmpeg", {"-nostdin", "-v", "error", "-protocol_whitelist", "file,pipe",
            "-t", QString::number(length), "-i", clip.path, "-map", "0:" + QString::number(clip.stream),
            "-f", "null", "-"});
        m_deadline.start(int(300 + 1000 * length / m_minimumSpeed));
        return;
    }
}

void Proxies::build()
{
    const double rate = Player::displayRate(m_current.rate);
    const qint64 expected = qint64(m_current.seconds * rate) * frameBytes;
    QDir().mkpath(directory());
    if (expected > m_limit || QStorageInfo(directory()).bytesAvailable() < expected + (1LL << 30)) {
        m_task = Idle;
        next();
        return;
    }
    trim(expected);
    // MPEG-4 stores the rate as a fraction with parts below 65536. Find the closest one.
    int top = qRound(rate), bottom = 1;
    for (int i = 1; i * rate < 65535; ++i)
        if (std::abs(double(qRound(i * rate)) / i - rate) < std::abs(double(top) / bottom - rate) - 1e-9) {
            top = qRound(i * rate);
            bottom = i;
        }
    const auto size = m_current.pixels.scaled(longSide, longSide, Qt::KeepAspectRatio);
    m_task = Build;
    m_part = location(m_current.path, m_current.stream) + "." + QString::number(QCoreApplication::applicationPid()) + ".part";
    setProgress(0);
    DecoderThreads::tune(m_process, true);
    // Close keyframes make every seek quick.
    m_process.start("ffmpeg", {"-nostdin", "-y", "-v", "error", "-progress", "pipe:1",
        "-protocol_whitelist", "file,pipe", "-i", m_current.path, "-map", "0:" + QString::number(m_current.stream),
        "-vf", QString("fps=%1/%2:start_time=0,scale=%3:%4:flags=bilinear,format=yuv420p").arg(top).arg(bottom)
            .arg(qMax(2, size.width() / 2 * 2)).arg(qMax(2, size.height() / 2 * 2)),
        "-map_metadata", "-1", "-c:v", "mpeg4", "-g", "10", "-bf", "0", "-q:v", "4", "-f", "matroska", m_part});
}

void Proxies::finish(bool ok)
{
    m_deadline.stop();
    const auto task = m_task;
    m_task = Idle;
    if (task == Probe && m_tooSlow) {
        build();
        return;
    }
    if (task == Build) {
        const auto file = location(m_current.path, m_current.stream);
        // The name changes when the source does, so a file edited during the build is discarded.
        const bool kept = ok && m_part.startsWith(file) && QFile::rename(m_part, file);
        if (!kept) QFile::remove(m_part);
        m_part.clear();
        setProgress(-1);
        if (kept) {
            trim();
            emit ready(m_current.path, m_current.stream);
        }
    }
    if (m_task == Idle) next();
}

void Proxies::trim(qint64 incoming)
{
    QSet<QString> open;
    for (const auto &clip : std::as_const(m_clips)) open.insert(location(clip.path, clip.stream));
    const auto files = QDir(directory()).entryInfoList({"*.mkv"}, QDir::Files, QDir::Time | QDir::Reversed);
    qint64 total = incoming;
    for (const auto &file : files) total += file.size();
    for (const auto &file : files) {
        if (total <= m_limit) return;
        if (open.contains(file.filePath())) continue;
        if (QFile::remove(file.filePath())) total -= file.size();
    }
}
