#include "framecache.h"

// How far to look ahead, and how many frames to keep on either side. At the size that Player
// asks for, all of them together take less than 80 MB.
static constexpr int reach = 12;

QImage FrameCache::find(const VideoStream::Request &view, qint64 number)
{
    if (!view.matches(m_view)) {
        clear();
        m_view = view;
    }
    collect(number);
    return m_frames.value(number);
}

void FrameCache::collect(qint64 number)
{
    // A run forwards goes on for as long as frames are taken from it, so leave the rest there.
    while (m_run && m_run->head() >= 0 && m_run->head() <= number + reach) {
        auto frame = m_run->take(m_run->head());
        if (!frame) break;
        m_next = frame->index + 1;
        m_frames.insert(frame->index, std::move(frame->image));
    }
    for (auto it = m_frames.begin(); it != m_frames.end();)
        it = qAbs(it.key() - number) > reach ? m_frames.erase(it) : std::next(it);
}

void FrameCache::prepare(qint64 number, int direction, qint64 count, DecoderThreads &threads)
{
    // The nearest frame in this direction that is missing.
    qint64 missing = number;
    while (m_frames.contains(missing)) missing += direction;
    if (missing < 0 || missing >= count) return;
    if (direction > 0) {
        if (m_run && m_direction > 0 && m_next == missing) return;
        decode(missing, direction, threads);
        return;
    }
    // Frames only decode forwards, so going back takes one run after another. Each has to be
    // complete before it is of use, and starts while there are still frames left to show.
    const qint64 first = qMax<qint64>(0, missing - reach + 1);
    const bool busy = m_run && m_direction < 0 && m_next <= missing && !m_run->finished();
    if (!busy && number - missing <= reach / 2) decode(first, direction, threads);
}

void FrameCache::decode(qint64 first, int direction, DecoderThreads &threads)
{
    auto request = m_view;
    request.first = first;
    m_direction = direction;
    m_next = first;
    m_run = std::make_unique<VideoStream>(request, threads, reach);
}

void FrameCache::clear()
{
    m_run.reset();
    m_frames.clear();
}
