#pragma once

#include "videostream.h"

#include <QMap>

// Frames around the playhead of a paused clip, decoded in runs before they are needed.
// Stepping shows them at once, while an exact still takes one process each.
class FrameCache
{
public:
    // The frame with this number, or a null image while it is not decoded.
    QImage find(const VideoStream::Request &view, qint64 number);
    // Decodes on in the direction of travel, which is 1 or -1.
    void prepare(qint64 number, int direction, qint64 count, DecoderThreads &threads);
    void clear();

private:
    void collect(qint64 number);
    void decode(qint64 first, int direction, DecoderThreads &threads);
    VideoStream::Request m_view;
    std::unique_ptr<VideoStream> m_run;
    int m_direction = 1;
    // The next frame that the run delivers.
    qint64 m_next = 0;
    QMap<qint64, QImage> m_frames;
};
