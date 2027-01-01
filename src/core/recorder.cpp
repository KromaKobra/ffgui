#include "recorder.h"

#include <QAudioDevice>
#include <QDir>
#include <QFileInfo>
#include <QMediaDevices>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/prctl.h>
#endif

static constexpr int rate = 48000;
// One report of the level. Twenty in a second look smooth on a meter.
static constexpr double block = 0.05;

// Tests record a tone or silence in place of a device.
static bool isTest()
{
    return qEnvironmentVariable("FFGUI_AUDIO") == "null";
}

static QStringList inputFor(const QString &output)
{
    if (isTest())
        return {"-re", "-f", "lavfi", "-i", (output == "silence" ? "anullsrc=r=" : "sine=f=440:r=") + QString::number(rate)
                                                + (output == "pause" ? ",volume=0:enable='gte(t,1)'" : "")};
    // What a device plays can be read from its monitor. The name shows up in the system's mixer.
    return {"-name", "FFgui", "-c:a", "pcm_f32le", "-f", "pulse", "-i", output + ".monitor"};
}

// Qt names devices as PulseAudio and PipeWire do, which is what FFmpeg expects.
static QList<Recorder::Output> currentOutputs()
{
    QList<Recorder::Output> outputs;
    for (const auto &device : QMediaDevices::audioOutputs())
        outputs.append({QString::fromUtf8(device.id()), device.description(), device.isDefault()});
    return outputs;
}

Recorder::Recorder(QObject *parent)
    : QObject(parent), m_process(this),
      m_folder(QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation)).filePath("FFgui"))
{
#ifdef Q_OS_LINUX
    // Without this, FFmpeg would go on recording after a crash. It finishes the file when told to end.
    m_process.setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
#endif
    // PipeWire would move the recording to another device when its own is gone. This ends it instead.
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("PULSE_PROP", environment.value("PULSE_PROP") + " node.dont-reconnect=true node.dont-fallback=true");
    m_process.setProcessEnvironment(environment);
    m_deadline.setSingleShot(true);
    m_deadline.setInterval(5000);
    connect(&m_deadline, &QTimer::timeout, &m_process, &QProcess::kill);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &Recorder::readProgress);
    connect(&m_process, &QProcess::finished, this, &Recorder::complete);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_reason = tr("Unable to start ffmpeg. Check that it is on PATH.");
        complete();
    });
    if (isTest()) {
        setOutputs({{"tone", tr("Test tone"), true}, {"silence", tr("Silence")}, {"pause", tr("Tone, then silence")}});
        return;
    }
    auto *media = new QMediaDevices(this);
    connect(media, &QMediaDevices::audioOutputsChanged, this, [this] { setOutputs(currentOutputs()); });
    setOutputs(currentOutputs());
}

Recorder::~Recorder()
{
    m_process.disconnect(this);
    if (m_process.state() == QProcess::NotRunning) return;
    if (!m_stopping) m_process.write("q");
    if (m_process.waitForFinished(5000)) return;
    m_process.kill();
    m_process.waitForFinished();
}

const Recorder::Output *Recorder::find(const QString &id) const
{
    const auto found = std::find_if(m_outputs.cbegin(), m_outputs.cend(), [&](const Output &output) {
        return id.isEmpty() ? output.isDefault : output.id == id;
    });
    return found == m_outputs.cend() ? nullptr : &*found;
}

void Recorder::setOutputs(const QList<Output> &outputs)
{
    m_outputs = outputs;
    if (const auto *chosen = find(m_device)) m_deviceName = chosen->name;
    emit devicesChanged();
    // Usually FFmpeg has noticed already.
    if (!m_recording || m_stopping || find(m_output.id)) return;
    m_reason = tr("%1 is no longer available.").arg(m_output.name);
    stop();
}

QVariantList Recorder::devices() const
{
    QVariantList result;
    if (m_outputs.isEmpty()) return result;
    const auto *standard = find({});
    result.append(QVariantMap{{"text", standard ? tr("System default (%1)").arg(standard->name) : tr("System default")},
                              {"value", ""}});
    for (const auto &output : m_outputs)
        result.append(QVariantMap{{"text", output.name}, {"value", output.id}});
    if (!m_device.isEmpty() && !find(m_device))
        result.append(QVariantMap{{"text", tr("%1 (not available)").arg(m_deviceName)}, {"value", m_device}});
    return result;
}

void Recorder::setDevice(const QString &id)
{
    if (m_device == id) return;
    m_device = id;
    const auto *chosen = find(id);
    m_deviceName = chosen ? chosen->name : id;
    emit deviceChanged();
    // Another choice drops an unplugged device from the list.
    emit devicesChanged();
}

void Recorder::setFolder(const QString &folder)
{
    if (m_folder == folder) return;
    m_folder = folder;
    emit folderChanged();
}

QStringList Recorder::arguments(const QStringList &input, const QString &file)
{
    // Prints the peak of every block. Standard input stays open, because "q" ends FFmpeg.
    static const QString levels = QString("asetnsamples=n=%1:p=0,"
        "astats=metadata=1:reset=1:measure_perchannel=none:measure_overall=Peak_level,"
        "ametadata=mode=print:key=lavfi.astats.Overall.Peak_level:file=-:direct=1").arg(qRound(rate * block));
    // Flushing keeps everything up to the end if FFmpeg is killed.
    return QStringList{"-v", "error", "-y"} + input
        + QStringList{"-af", levels, "-c:a", "flac", "-sample_fmt", "s32", "-flush_packets", "1", file};
}

QString Recorder::explain(const QString &log, const QString &device)
{
    if (log.contains("No space left on device")) return tr("The disk is full.");
    if (log.contains("Error during demuxing")) return tr("%1 is no longer available.").arg(device);
    // The first message is the cause. It starts with the part of FFmpeg that it comes from.
    static const QRegularExpression origin(R"(^(\[[^\]]*\]\s*)+)");
    const auto first = log.trimmed().section('\n', 0, 0).remove(origin);
    return first.isEmpty() ? tr("The recording ended unexpectedly.") : tr("FFmpeg reported: %1").arg(first);
}

QString Recorder::pathFor(const QString &folder, const QDateTime &time)
{
    const auto name = "Recording " + time.toString("yyyy-MM-dd HH.mm.ss");
    auto path = QDir(folder).filePath(name + ".flac");
    for (int i = 2; QFileInfo::exists(path); ++i)
        path = QDir(folder).filePath(QString("%1 (%2).flac").arg(name).arg(i));
    return path;
}

void Recorder::start()
{
    if (m_recording) return;
    const auto *output = find(m_device);
    if (!output) {
        emit failed(m_outputs.isEmpty() ? tr("No output device found.") : tr("%1 is not available.").arg(m_deviceName));
        return;
    }
    // Creating the file reserves its name, in case another window records too.
    QDir().mkpath(m_folder);
    const auto now = QDateTime::currentDateTime();
    QFile file;
    do file.setFileName(pathFor(m_folder, now));
    while (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.exists());
    if (!file.isOpen()) {
        emit failed(tr("Recordings cannot be saved in %1.").arg(m_folder));
        return;
    }
    file.close();
    m_output = *output;
    m_path = file.fileName();
    m_reason.clear();
    m_seconds = m_lastSound = 0;
    m_level = silence;
    m_heard = false;
    m_recording = true;
    emit progressed();
    emit recordingChanged();
    m_process.start("ffmpeg", arguments(inputFor(m_output.id), m_path));
}

void Recorder::stop()
{
    if (!m_recording || m_stopping) return;
    m_stopping = true;
    m_process.write("q");
    m_deadline.start();
    emit recordingChanged();
}

void Recorder::readProgress()
{
    static const QByteArray time("pts_time:"), peak("lavfi.astats.Overall.Peak_level=");
    bool changed = false;
    while (m_process.canReadLine()) {
        const auto line = m_process.readLine().trimmed();
        if (const auto at = line.indexOf(time); at >= 0) {
            m_block = line.mid(at + time.size()).toDouble() + block;
        } else if (line.startsWith(peak)) {
            const double level = line.mid(peak.size()).toDouble();
            // Also catches silence, which is minus infinity.
            m_level = level > silence ? level : silence;
            m_seconds = m_block;
            if (m_level > silence) {
                m_heard = true;
                m_lastSound = m_seconds;
            }
            changed = true;
        }
    }
    if (changed) emit progressed();
}

void Recorder::complete()
{
    m_deadline.stop();
    readProgress();
    auto reason = m_reason;
    if (reason.isEmpty() && !m_stopping)
        reason = explain(QString::fromUtf8(m_process.readAllStandardError()), m_output.name);
    const bool usable = m_seconds > 0 && QFileInfo(m_path).size() > 0;
    if (!usable) {
        QFile::remove(m_path);
        if (reason.isEmpty()) reason = tr("Nothing was recorded.");
    } else if (!reason.isEmpty()) {
        reason += " " + tr("Everything recorded up to then was kept.");
    }
    m_recording = m_stopping = false;
    m_level = silence;
    emit progressed();
    emit recordingChanged();
    if (usable) {
        m_file = QUrl::fromLocalFile(m_path);
        emit fileChanged();
        emit finished(m_file);
    }
    if (!reason.isEmpty()) emit failed(reason);
}
