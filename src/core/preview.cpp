#include "preview.h"

Preview::Preview(QObject *parent) : QObject(parent)
{
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finish(code == 0 && status == QProcess::NormalExit);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(false);
    });
}

Preview::~Preview()
{
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished();
    }
}

void Preview::setRendering(bool active)
{
    if (m_rendering == active)
        return;
    m_rendering = active;
    emit renderingChanged();
}

// Give Apply immediate feedback while FFmpeg renders the definitive frame.
void Preview::crop(const QImage &original, const QRect &selection)
{
    const auto &image = hasFrame() ? m_frame : original;
    if (m_rendering || !m_error.isEmpty() || image.size() != m_wanted.size
        || !image.rect().contains(selection))
        return;
    m_frame = image.copy(selection);
    emit frameChanged();
}

void Preview::request(const QUrl &source, const QString &filters, const QSize &size,
                      const QString &phase, int stream, double seconds)
{
    const Request next{source, filters, size, phase, stream, seconds};
    if (next == m_wanted && m_error.isEmpty())
        return;
    const bool render = !source.isEmpty() && (seconds > 0 || !filters.isEmpty());
    const bool reset = source != m_wanted.source || stream != m_wanted.stream || !render;
    m_wanted = next;
    if (!m_error.isEmpty()) {
        m_error.clear();
        emit errorChanged();
    }
    if (reset) {
        m_frame = {};
        emit frameChanged();
    }
    setRendering(render);
    if (m_process.state() == QProcess::NotRunning && m_rendering)
        start();
}

void Preview::start()
{
    m_running = m_wanted;
    // Apply the export graph at its real resolution before limiting the display buffer.
    QString graph = m_running.filters.isEmpty() ? "null" : m_running.filters;
    m_bufferSize = m_running.size;
    const auto size = m_running.size;
    if (size.width() > 3072 || size.height() > 3072) {
        m_bufferSize = size.scaled(3072, 3072, Qt::KeepAspectRatio).expandedTo({1, 1});
        graph += QString(",scale=%1:%2").arg(m_bufferSize.width()).arg(m_bufferSize.height());
    }
    QStringList args{"-nostdin", "-v", "error", "-filter_threads", "2", "-protocol_whitelist", "file,pipe"};
    if (m_running.seconds > 0)
        args << "-ss" << QString::number(m_running.seconds, 'f', 6);
    args << "-i" << m_running.source.toLocalFile() << "-map" << "0:" + QString::number(m_running.stream)
         << "-vf" << graph << "-frames:v" << "1" << "-c:v" << "rawvideo" << "-pix_fmt" << "rgba"
         << "-f" << "rawvideo" << "pipe:1";
    m_process.start("ffmpeg", args);
}

void Preview::finish(bool ok)
{
    const auto data = m_process.readAllStandardOutput();
    const auto error = m_process.readAllStandardError();
    const bool latest = m_running == m_wanted;
    // Keep a slider responsive even when edits arrive faster than FFmpeg.
    // Never publish an intermediate frame from another editing phase or document.
    const bool intermediate = m_rendering && m_running.phase == m_wanted.phase
                              && m_running.source == m_wanted.source && m_running.size == m_wanted.size
                              && m_running.stream == m_wanted.stream;
    if (ok && (latest || intermediate)
        && data.size() == 4LL * m_bufferSize.width() * m_bufferSize.height()) {
        const auto *pixels = reinterpret_cast<const uchar *>(data.constData());
        m_frame = QImage(pixels, m_bufferSize.width(), m_bufferSize.height(), QImage::Format_RGBA8888).copy();
        emit frameChanged();
    } else if (latest) {
        m_error = error.isEmpty() ? tr("Cannot render preview. Check FFmpeg.") :
                                   QString::fromUtf8(error).trimmed().left(300);
        emit errorChanged();
    }
    if (latest)
        setRendering(false);
    else if (m_rendering)
        start();
}
