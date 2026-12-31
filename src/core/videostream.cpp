#include "videostream.h"

#include <QIODevice>
#include <QMutex>
#include <QWaitCondition>

#include <cmath>
#include <deque>

// Every range has its own decoder, which opens ahead of time and makes the joins seamless.
static constexpr int rangeLimit = 4;

class VideoStream::Queue : public DecodeBuffer
{
public:
    Queue(QSize size, qint64 first, int limit) : next(first), m_size(size), m_limit(size_t(limit)) { clock.start(); }

    bool take(QIODevice &output) override
    {
        while (output.bytesAvailable()) {
            if (m_frame.isNull()) {
                {
                    QMutexLocker lock(&mutex);
                    if (frames.size() >= m_limit) return false;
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
        if (!stop && frames.size() >= m_limit) room.wait(&mutex, 200);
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
    const size_t m_limit;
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
    const QStringList source{"-protocol_whitelist", "file,pipe", "-i", request.path};
    // Seek inside the preceding frame interval so rounding cannot skip the requested frame.
    const auto seek = [&](double seconds) {
        const double early = seconds - 0.25 / request.rate;
        return early > 0 ? QStringList{"-ss", QString::number(early, 'f', 6)} : QStringList{};
    };
    QStringList args{"-nostdin", "-v", "error"};
    if (request.kept.isEmpty()) {
        args << seek(request.first / request.rate) << source << "-map" << "0:" + QString::number(request.stream)
             << "-vf" << graph.join(',');
    } else {
        const auto ranges = Cuts::after(request.kept, request.first / request.rate);
        const int count = qMin<int>(rangeLimit, ranges.size());
        QString chains, joined;
        for (int i = 0; i < count; ++i) {
            args << seek(ranges[i].from);
            if (!std::isinf(ranges[i].to)) args << "-t" << QString::number(ranges[i].length(), 'f', 6);
            args << source;
            chains += QString("[%1:%2]setpts=PTS-STARTPTS[r%1];").arg(i).arg(request.stream);
            joined += QString("[r%1]").arg(i);
        }
        if (count > 1) joined += QString("concat=n=%1:v=1:a=0,").arg(count);
        args << "-filter_complex" << chains + joined + graph.join(',') + "[out]" << "-map" << "[out]";
    }
    return args << "-fps_mode" << "passthrough" << "-c:v" << "rawvideo"
                << "-pix_fmt" << "bgra" << "-f" << "rawvideo" << "pipe:1";
}

VideoStream::VideoStream(const Request &request, DecoderThreads &threads, int limit)
    : m_request(request), m_queue(std::make_shared<Queue>(request.output, request.first, limit))
{
    const auto ranges = Cuts::after(request.kept, request.first / request.rate);
    if (ranges.size() > rangeLimit)
        m_end = request.first + qRound64(Cuts::length(ranges.first(rangeLimit)) * request.rate);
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
