#pragma once

#include "audioplayer.h"
#include "framecache.h"
#include "videostream.h"

#include <QElapsedTimer>
#include <QObject>
#include <QtQml/qqmlregistration.h>

// Plays one picture and one audio stream together. Sound is the master clock: each
// call to advance() shows the newest picture that is due and skips late ones.
class Player : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by Timeline")
    // The playing picture with edits applied. Empty until one is decoded.
    Q_PROPERTY(QImage frame READ frame NOTIFY frameChanged)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY frameChanged)
    // While stepping, the picture runs ahead of the exact still and stays until that is ready.
    Q_PROPERTY(bool holding READ holding NOTIFY frameChanged)
    // Waiting for the first picture or sound after Play.
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)

public:
    struct Picture {
        QString path;
        int stream = 0;
        double rate = 0;
        double seconds = 0;
        QSize pixels;
        // A smaller copy that decodes faster, or empty.
        QString proxy;
        // The parts to play, or empty for all of it. Seconds and all positions count only these.
        Ranges kept;
        bool operator==(const Picture &other) const {
            return path == other.path && stream == other.stream && rate == other.rate && seconds == other.seconds
                && pixels == other.pixels && proxy == other.proxy && kept == other.kept;
        }
    };
    struct Sound {
        QString path;
        int stream = 0;
        double seconds = 0;
        Ranges kept;
        bool operator==(const Sound &other) const {
            return path == other.path && stream == other.stream && kept == other.kept;
        }
    };
    struct Stats {
        int shown = 0;      // Distinct frames on screen.
        int dropped = 0;    // Frames skipped to keep up.
        int late = 0;       // Frames shown more than one frame after their time.
        int restarts = 0;   // Video decoders started while playing.
        double worstLag = 0;
    };

    explicit Player(QObject *parent = nullptr);
    QImage frame() const { return m_frame; }
    bool hasFrame() const { return !m_frame.isNull(); }
    bool holding() const { return m_holding; }
    bool buffering() const { return m_buffering; }
    qint64 frameIndex() const { return m_shown; }
    const Stats &stats() const { return m_stats; }
    AudioPlayer &audio() { return m_audio; }

    // The edits to show and their result size. Takes effect while playing.
    Q_INVOKABLE void setView(const QString &filters, const QSize &size);
    // Size of the picture on screen in device pixels. Frames are decoded no larger.
    Q_INVOKABLE void setDisplaySize(const QSizeF &size);
    Q_INVOKABLE void clearFrame();

    // Takes effect while playing. A different source clears the frame on screen.
    void setPicture(const Picture &picture);
    void start(double position, const Picture &picture, const Sound &sound);
    // Keeps the decoders blocked for a while so that playback resumes at once.
    void pause();
    // Drops the decoders, for example after a seek.
    void release();
    // Shows a frame of the paused clip, counted over all of it, and decodes on in that direction.
    void stepTo(qint64 number, int direction, qint64 count);
    void setVolume(float volume) { m_audio.setVolume(volume); }
    // Moves playback on and returns the current time.
    double advance();
    static double displayRate(double rate);

signals:
    void frameChanged();
    void bufferingChanged();
    void audioFailed();

private:
    VideoStream::Request request(double seconds) const;
    bool hasPicture(double seconds) const;
    void setBuffering(bool buffering);
    double clock();
    void show(double now);
    void closeStreams();
    bool showStep();

    AudioPlayer m_audio;
    DecoderThreads m_decoders;
    std::unique_ptr<VideoStream> m_video;
    // Replaces m_video once its first frame is due, for an edit during playback.
    std::unique_ptr<VideoStream> m_next;
    std::optional<VideoStream::Request> m_rejected;
    Picture m_picture;
    Sound m_sound;
    QString m_filters;
    QSize m_size;
    QSize m_display{1920, 1920};
    QImage m_frame;
    qint64 m_shown = -1;
    bool m_open = false;
    bool m_running = false;
    bool m_buffering = false;
    double m_position = 0;
    double m_anchor = 0;
    QElapsedTimer m_clock;
    QTimer m_idle;
    FrameCache m_cache;
    // Looks for a step's frame that was not decoded in time.
    QTimer m_poll;
    qint64 m_step = 0;
    bool m_holding = false;
    Stats m_stats;
};
