#include "videostream.h"

#include <QIODevice>
#include <QMutex>
#include <QWaitCondition>

#include <deque>

// Enough to ride out a slow frame. At 1080p eight of them take 66 MB.
static constexpr size_t queueLimit = 8;

class VideoStream::Queue : public DecodeBuffer
{
public:
    Queue(QSize size, qint64 first) : next(first), m_size(size) { clock.start(); }

    bool take(QIODevice &output) override
    {
        while (output.bytesAvailable()) {
            if (m_frame.isNull()) {
                {
                    QMutexLocker lock(&mutex);
                    if (frames.size() >= queueLimit) return false;
                }
                m_frame = QImage(m_size, QImage::Format_ARGB32);
                m_filled = 0;
            }
            const qint64 got = output.read(reinterpret_cast<char *>(m_frame.bits()) + m_filled,
                                           m_frame.sizeInBytes() - m_filled);
            if (got <= 0) break;
            m_filled += got;
            if (m_filled < m_frame.sizeInBytes()) continue;
            // The format the scene graph uploads without converting on its own thread.
            m_frame.convertTo(QImage::Format_ARGB32_Premultiplied);
            QMutexLocker lock(&mutex);
            if (startup < 0) startup = clock.elapsed();
            frames.push_back({std::move(m_frame), next++});
            m_frame = {};
        }
        return true;
    }

    void waitForRoom() override
    {
        QMutexLocker lock(&mutex);
        if (!stop && frames.size() >= queueLimit) room.wait(&mutex, 200);
    }

    void cancel() override
    {
        QMutexLocker lock(&mutex);
        stop = true;
        room.wakeAll();
    }

    QMutex mutex;
    QWaitCondition room;
    std::deque<Frame> frames;
    QElapsedTimer clock;
    qint64 startup = -1;
    qint64 next;

private:
    const QSize m_size;
    QImage m_frame;
    qint64 m_filled = 0;
};

QStringList VideoStream::arguments(const Request &request)
{
    const auto scale = [](QSize size, const char *flags) {
        return QString("scale=%1:%2:flags=%3").arg(size.width()).arg(size.height()).arg(flags);
    };
    // A constant rate lets a frame's position in the pipe stand for its time.
    QStringList graph{"fps=" + QString::number(request.rate, 'f', 6) + ":start_time=0"};
    if (!request.filters.isEmpty()) {
        if (!request.scaleTo.isEmpty()) graph << scale(request.scaleTo, "fast_bilinear");
        graph << request.filters;
    }
    graph << scale(request.output, "bilinear");
    QStringList args{"-nostdin", "-v", "error", "-protocol_whitelist", "file,pipe"};
    // Seek inside the preceding frame interval so rounding cannot skip the requested frame.
    if (request.first > 0)
        args << "-ss" << QString::number((request.first - 0.25) / request.rate, 'f', 6);
    return args << "-i" << request.path << "-map" << "0:" + QString::number(request.stream)
                << "-vf" << graph.join(',') << "-fps_mode" << "passthrough" << "-c:v" << "rawvideo"
                << "-pix_fmt" << "bgra" << "-f" << "rawvideo" << "pipe:1";
}

VideoStream::VideoStream(const Request &request, DecoderThreads &threads)
    : m_request(request), m_queue(std::make_shared<Queue>(request.output, request.first))
{
    threads.start(arguments(request), m_queue);
}

VideoStream::~VideoStream()
{
    m_queue->cancel();
}

std::optional<VideoStream::Frame> VideoStream::take(qint64 due)
{
    QMutexLocker lock(&m_queue->mutex);
    auto &frames = m_queue->frames;
    std::optional<Frame> newest;
    while (!frames.empty() && frames.front().index <= due) {
        newest = std::move(frames.front());
        frames.pop_front();
    }
    if (newest) m_queue->room.wakeAll();
    return newest;
}

qint64 VideoStream::head() const
{
    QMutexLocker lock(&m_queue->mutex);
    return m_queue->frames.empty() ? -1 : m_queue->frames.front().index;
}

qint64 VideoStream::produced() const
{
    QMutexLocker lock(&m_queue->mutex);
    return m_queue->next;
}

bool VideoStream::finished() const { return m_queue->done; }
bool VideoStream::failed() const { return m_queue->failed; }

qint64 VideoStream::startup() const
{
    QMutexLocker lock(&m_queue->mutex);
    return m_queue->startup < 0 ? m_queue->clock.elapsed() : m_queue->startup;
}
