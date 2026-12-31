#pragma once

#include "cuts.h"
#include "decoder.h"
#include "ringbuffer.h"

#include <QObject>
#include <QTimer>

#include <atomic>
#include <memory>
#include <vector>

class QAudioSink;

// Plays one audio stream. FFmpeg decodes into a lock-free ring and the output's
// real-time callback pulls from it, so a volume change never touches the decoder.
// The samples handed to the output are also the clock that video follows.
class AudioPlayer : public QObject
{
    Q_OBJECT

public:
    // Null discards samples in real time: for tests, and when there is no device.
    // Manual leaves calling render() to the owner.
    enum Output { Device, Null, Manual };
    explicit AudioPlayer(QObject *parent = nullptr);
    AudioPlayer(Output output, QObject *parent = nullptr);
    ~AudioPlayer() override;

    // Starts at a time counted over the kept ranges, or over all of the sound if there are none.
    void open(const QString &path, int stream, double seconds, const Ranges &kept = {});
    void play();
    void pause();
    void close();
    bool isOpen() const { return bool(m_samples); }
    // Enough is decoded to start without a gap.
    bool ready() const;
    void setVolume(float volume) { m_volume = volume; }
    // The time being heard.
    double position() const;
    // The output stopped asking for samples, so position() no longer moves.
    bool stalled() const;
    int underruns() const { return m_underruns; }
    void render(float *out, qsizetype samples);

signals:
    void failed();

private:
    class Samples;
    void startOutput();
    void stopOutput();

    const Output m_wanted;
    int m_rate = 48000;
    int m_channels = 2;
    std::shared_ptr<Samples> m_samples;
    std::unique_ptr<QAudioSink> m_sink;
    std::unique_ptr<QThread> m_null;
    std::atomic_bool m_stopNull{false};
    QTimer m_suspend;
    double m_start = 0;
    double m_latency = 0;
    std::atomic_bool m_playing{false};
    std::atomic<float> m_volume{1};
    std::atomic<qint64> m_consumed{0};
    std::atomic<qint64> m_calledAt{0};
    std::atomic<int> m_quantum{0};
    std::atomic<int> m_underruns{0};
    // Used by the audio thread only while an output runs.
    float m_gain = 0;
    std::vector<float> m_scratch;
    DecoderThreads m_decoders;
};
