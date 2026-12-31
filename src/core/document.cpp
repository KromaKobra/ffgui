#include "document.h"
#include "exportplan.h"
#include "media.h"

#include <filesystem>

#include <QDir>
#include <QtConcurrentRun>
#include <QFutureWatcher>
#include <QLocale>
#include <QRegularExpression>

Document::Document(QObject *parent) : QObject(parent), m_timeline(this)
{
    connect(&m_timeline, &Timeline::visualChanged, this, &Document::pictureChanged);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_steps.clear();
            m_staging.reset();
            emit busyChanged();
            emit failed(tr("Unable to start %1. Check that it is on PATH.").arg(m_process.program()));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        QString error;
        // The file is there once FFmpeg has run for the last time. Exiv2 only adds tags to it.
        const bool written = m_steps.isEmpty() || m_steps.first().program != "ffmpeg";
        if (status != QProcess::NormalExit || code || (written && QFileInfo(m_encoded).size() <= 0)) {
            error = QString::fromUtf8(m_process.readAllStandardError()).trimmed().left(600);
            if (error.isEmpty())
                error = tr("FFmpeg produced no output. Check the container and selected codecs.");
        } else if (!m_steps.isEmpty()) {
            runNextStep();
            return;
        } else {
            // Stage beside the destination so even seekable muxers can publish atomically.
            std::error_code ec;
            std::filesystem::rename(QFile(m_encoded).filesystemFileName(),
                                    QFile(m_target).filesystemFileName(), ec);
            if (ec)
                error = QString::fromStdString(ec.message());
        }
        m_steps.clear();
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

QString Document::fileSize() const
{
    return QLocale().formattedDataSize(m_timeline.sourceBytes(), 1);
}

void Document::open(const QUrl &file)
{
    importFiles({file}, {});
}

void Document::importFiles(const QList<QUrl> &files, const QVariantMap &previous)
{
    if (files.isEmpty() || busy() || loading()) return;
    m_timeline.pause();
    m_loading = true;
    emit loadingChanged();
    const int keep = previous.isEmpty() ? 0 : m_timeline.inputCount();
    struct Batch {
        QList<Media::Source> sources;
        QVariantMap settings;
        QString error;
    };
    auto *watcher = new QFutureWatcher<Batch>(this);
    connect(watcher, &QFutureWatcher<Batch>::finished, this, [this, watcher, keep] {
        const auto batch = watcher->result();
        watcher->deleteLater();
        if (batch.error.isEmpty()) {
            m_inputs.resize(keep);
            for (const auto &source : batch.sources)
                m_inputs.append(source.url);
            m_source = m_inputs.first();
            m_defaults = batch.settings;
            m_timeline.importSources(batch.sources, keep, m_defaults.value("streams").toList(),
                                     m_defaults.value("cuts").toList());
            emit loaded();
            emit imported(keep > 0, batch.settings);
        } else {
            emit failed(batch.error);
        }
        m_loading = false;
        emit loadingChanged();
    });
    // A failed item leaves the entire existing project intact. The worker owns
    // its inputs and never accesses the document or any of its models.
    watcher->setFuture(QtConcurrent::run([files, previous, keep] {
        Batch batch;
        batch.settings = previous;
        for (const auto &file : files) {
            auto source = Media::read(file);
            if (!source.error.isEmpty()) {
                batch.error = source.error;
                break;
            }
            batch.settings = Media::append(batch.settings, source, keep + batch.sources.size());
            batch.sources.append(std::move(source));
        }
        return batch;
    }));
}

void Document::chooseFormat(const QVariantMap &settings, const QString &container)
{
    if (loading() || busy()) return;
    m_loading = true;
    emit loadingChanged();
    auto *watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher] {
        emit formatReady(watcher->result());
        watcher->deleteLater();
        m_loading = false;
        emit loadingChanged();
    });
    watcher->setFuture(QtConcurrent::run([settings, container] {
        return Media::changeFormat(settings, container);
    }));
}

QVariantList Document::containers() const
{
    return m_inputs.isEmpty() ? QVariantList{} : Media::containers();
}

QStringList Document::encoders(const QString &type) const
{
    return Media::encoders(type);
}

QUrl Document::suggestedPath(const QString &name, const QString &format) const
{
    const auto dir = QFileInfo(m_source.toLocalFile()).dir();
    return QUrl::fromLocalFile(dir.filePath(name + "." + format));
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
    const auto plan = Media::exportPlan(m_inputs, filters, settings, m_timeline.packets());
    if (plan.arguments.isEmpty())
        return {};
    QStringList steps;
    for (const auto &list : plan.lists)
        steps << "printf '%s' " + quote(list.second) + " > " + list.first;
    for (const auto &piece : plan.pieces)
        steps << shellCommand("ffmpeg", piece);
    steps << shellCommand("ffmpeg", plan.arguments + QStringList{target.toLocalFile()});
    auto result = steps.join(" &&\n");
    if (!plan.pieces.isEmpty()) {
        // Pieces can be large, so they go beside the destination, as in save().
        const auto folder = QFileInfo(target.toLocalFile()).dir().filePath(".ffgui-XXXXXX");
        result = "dir=$(mktemp -d " + quote(folder) + ") &&\n(cd \"$dir\" &&\n" + result + "); rm -r \"$dir\"";
    }
    auto tags = Media::imageTagArguments(settings);
    if (!tags.isEmpty()) {
        tags << target.toLocalFile();
        result += " && " + shellCommand("exiv2", tags);
    }
    return result;
}

void Document::save(const QString &filters, const QUrl &target, const QVariantMap &settings)
{
    if (busy() || loading())
        return;
    const QString path = target.toLocalFile();
    const auto format = settings.value("format").toString();
    const auto muxer = settings.value("muxer").toString();
    if (path.isEmpty() || !path.endsWith("." + format, Qt::CaseInsensitive)) {
        emit failed(tr("Choose a local file with the .%1 extension.").arg(format));
        return;
    }
    for (const auto &url : m_inputs) {
        if (QFileInfo(path) != QFileInfo(url.toLocalFile())) continue;
        emit failed(tr("Choose a different file to preserve your original."));
        return;
    }
    const auto plan = Media::exportPlan(m_inputs, filters, settings, m_timeline.packets());
    if (plan.arguments.isEmpty()) {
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
    for (const auto &[name, content] : plan.lists) {
        QFile file(staging->filePath(name));
        if (file.open(QIODevice::WriteOnly) && file.write(content.toUtf8()) >= 0 && file.flush()) continue;
        emit failed(file.errorString());
        return;
    }
    m_staging = std::move(staging);
    m_target = path;
    m_encoded = m_staging->filePath("output." + format);
    m_steps.clear();
    for (const auto &piece : plan.pieces) m_steps.append({"ffmpeg", piece});
    m_steps.append({"ffmpeg", plan.arguments + QStringList{m_encoded}});
    const auto tags = Media::imageTagArguments(settings);
    if (!tags.isEmpty()) m_steps.append({"exiv2", tags + QStringList{m_encoded}});
    m_process.setWorkingDirectory(m_staging->path());
    emit busyChanged();
    runNextStep();
}

void Document::runNextStep()
{
    const auto step = m_steps.takeFirst();
    m_process.start(step.program, step.arguments);
}
