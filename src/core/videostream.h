#pragma once

#include "decoder.h"

#include <QElapsedTimer>
#include <QImage>
#include <QSize>

#include <optional>

// A continuous run of decoded pictures. One FFmpeg process seeks once, applies the
// same filters as the export and streams frames at a constant rate into a short queue.
class VideoStream
{
public:
    struct Request {
        QString path;
        int stream = 0;
        // Non-empty when path is a smaller proxy: edits are in source pixels.
        QSize scaleTo;
        QString filters;
        QSize output;
        double rate = 30;
        // First frame to show, counted at that rate.
        qint64 first = 0;
        // Whether frames of both requests look the same at the same time.
        bool matches(const Request &other) const {
            return path == other.path && stream == other.stream && scaleTo == other.scaleTo
                && filters == other.filters && output == other.output && rate == other.rate;
        }
    };
    struct Frame {
        QImage image;
        qint64 index = -1;
    };

    VideoStream(const Request &request, DecoderThreads &threads);
    ~VideoStream();
    const Request &request() const { return m_request; }
    // Removes and returns the newest frame due at the index. Older ones are skipped.
    std::optional<Frame> take(qint64 due);
    // The first frame waiting, or -1.
    qint64 head() const;
    // The first frame that is not decoded yet.
    qint64 produced() const;
    // Nothing more will be decoded. Frames may still wait.
    bool finished() const;
    bool failed() const;
    // Milliseconds from the start to the first frame, or so far when there is none.
    qint64 startup() const;
    static QStringList arguments(const Request &request);

private:
    class Queue;
    Request m_request;
    std::shared_ptr<Queue> m_queue;
};
