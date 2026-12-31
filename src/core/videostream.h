#pragma once

#include "cuts.h"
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
        // The parts of the clip to play, one after another, or empty for all of it.
        Ranges kept;
        // First frame to show, counted at that rate over what is kept.
        qint64 first = 0;
        // Whether frames of both requests look the same at the same time.
        bool matches(const Request &other) const {
            return path == other.path && stream == other.stream && scaleTo == other.scaleTo
                && filters == other.filters && output == other.output && rate == other.rate && kept == other.kept;
        }
    };
    struct Frame {
        QImage image;
        qint64 index = -1;
    };

    // Decodes until the limit of waiting frames is reached. Eight ride out a slow frame, and at
    // 1080p they take 66 MB.
    VideoStream(const Request &request, DecoderThreads &threads, int limit = 8);
    ~VideoStream();
    const Request &request() const { return m_request; }
    // Removes and returns the newest frame due at the index. Older ones are skipped.
    std::optional<Frame> take(qint64 due);
    // The first frame waiting, or -1.
    qint64 head() const;
    // The first frame that is not decoded yet.
    qint64 produced() const;
    // The first frame of a later range that this stream leaves to the next one, or -1.
    qint64 end() const { return m_end; }
    // Nothing more will be decoded. Frames may still wait.
    bool finished() const;
    bool failed() const;
    // Milliseconds from the start to the first frame, or so far when there is none.
    qint64 startup() const;
    static QStringList arguments(const Request &request);

private:
    class Queue;
    Request m_request;
    qint64 m_end = -1;
    std::shared_ptr<Queue> m_queue;
};
