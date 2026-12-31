#include "audioplayer.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

static constexpr int scratchFrames = 2048;

static qint64 nowNs()
{
    return std::chrono::steady_clock::now().time_since_epoch().count();
}

// Interleaved stereo. FFmpeg mixes every source down to it.
class AudioPlayer::Samples : public DecodeBuffer
{
public:
    explicit Samples(int rate) : ring(size_t(rate)), m_block(size_t(rate) / 5) {}

    bool take(QIODevice &output) override
    {
        const size_t room = std::min(ring.writable() / 2 * 2, m_block.size() / 2 * 2);
        if (!room) return false;
        auto *bytes = reinterpret_cast<char *>(m_block.data());
        const qint64 got = output.read(bytes + m_kept, qint64(room * sizeof(float)) - m_kept);
        if (got <= 0) return true;
        // A read can end inside a sample frame. Keep the rest for the next one.
        const qint64 total = m_kept + got;
        const qint64 whole = total - total % qint64(2 * sizeof(float));
        ring.write(m_block.data(), size_t(whole) / sizeof(float));
        m_kept = total - whole;
        std::copy_n(bytes + whole, m_kept, bytes);
        return true;
    }

    RingBuffer ring;

private:
    std::vector<float> m_block;
    qint64 m_kept = 0;
};

static AudioPlayer::Output defaultOutput()
{
    return qEnvironmentVariable("FFGUI_AUDIO") == "null" ? AudioPlayer::Null : AudioPlayer::Device;
}

AudioPlayer::AudioPlayer(QObject *parent) : AudioPlayer(defaultOutput(), parent) {}

AudioPlayer::AudioPlayer(Output output, QObject *parent)
    : QObject(parent), m_wanted(output), m_scratch(scratchFrames * 2)
{
    // Let the fade reach the speakers before the device sleeps.
    m_suspend.setSingleShot(true);
    m_suspend.setInterval(150);
    connect(&m_suspend, &QTimer::timeout, this, [this] { if (m_sink) m_sink->suspend(); });
}

AudioPlayer::~AudioPlayer()
{
    close();
}

void AudioPlayer::open(const QString &path, int stream, double seconds, const Ranges &kept)
{
    close();
    m_rate = 48000;
    m_channels = 2;
    if (m_wanted == Device) {
        const auto device = QMediaDevices::defaultAudioOutput();
        QAudioFormat format;
        format.setSampleRate(m_rate);
        format.setChannelCount(m_channels);
        format.setSampleFormat(QAudioFormat::Float);
        if (!device.isNull() && !device.isFormatSupported(format)) {
            format = device.preferredFormat();
            format.setSampleFormat(QAudioFormat::Float);
        }
        if (!device.isNull() && device.isFormatSupported(format)) {
            m_rate = format.sampleRate();
            m_channels = format.channelCount();
            m_sink = std::make_unique<QAudioSink>(device, format);
            // Short enough that volume and pause feel immediate.
            m_sink->setBufferFrameCount(m_rate / 25);
        }
    }
    m_start = seconds;
    m_consumed = 0;
    m_quantum = 0;
    m_calledAt = 0;
    m_underruns = 0;
    m_gain = 0;
    m_latency = 0;
    m_samples = std::make_shared<Samples>(m_rate);
    QStringList args{"-nostdin", "-v", "error"};
    const auto source = [&](double from) {
        if (from > 0) args << "-ss" << QString::number(from, 'f', 6);
        args << "-protocol_whitelist" << "file,pipe" << "-i" << path;
    };
    if (kept.isEmpty()) {
        source(seconds);
        args << "-map" << "0:" + QString::number(stream);
    } else {
        const auto ranges = Cuts::after(kept, seconds);
        QString inputs;
        for (int i = 0; i < ranges.size(); ++i) {
            if (!std::isinf(ranges[i].to)) args << "-t" << QString::number(ranges[i].length(), 'f', 6);
            source(ranges[i].from);
            inputs += QString("[%1:%2]").arg(i).arg(stream);
        }
        args << "-filter_complex" << inputs + (ranges.size() > 1 ? QString("concat=n=%1:v=0:a=1[out]").arg(ranges.size()) : "anull[out]")
             << "-map" << "[out]";
    }
    args << "-ac" << "2"
         << "-ar" << QString::number(m_rate) << "-c:a" << "pcm_f32le" << "-f" << "f32le" << "pipe:1";
    m_decoders.start(args, m_samples);
    // Devices take a while to wake up. Doing it now, in silence, lets play() start at once.
    startOutput();
}

void AudioPlayer::startOutput()
{
    if (m_sink) {
        m_sink->start([this](QSpan<float> out) { render(out.data(), out.size()); });
        if (m_sink->error() == QtAudio::NoError) {
            m_latency = double(m_sink->bufferFrameCount()) / m_rate;
            return;
        }
        m_sink.reset();
        m_channels = 2;
    }
    if (m_wanted == Manual) return;
    if (m_wanted == Device) emit failed();
    m_stopNull = false;
    m_null.reset(QThread::create([this] {
        const int frames = m_rate / 100;
        std::vector<float> block(size_t(frames) * m_channels);
        auto next = std::chrono::steady_clock::now();
        while (!m_stopNull) {
            render(block.data(), qsizetype(block.size()));
            next += std::chrono::milliseconds(10);
            std::this_thread::sleep_until(next);
        }
    }));
    m_null->start();
}

void AudioPlayer::stopOutput()
{
    if (m_sink) {
        m_sink->stop();
        m_sink.reset();
    }
    if (m_null) {
        m_stopNull = true;
        m_null->wait();
        m_null.reset();
    }
}

void AudioPlayer::play()
{
    if (!m_samples) return;
    m_suspend.stop();
    m_calledAt = nowNs();
    m_playing = true;
    if (m_sink && m_sink->state() == QtAudio::SuspendedState) m_sink->resume();
}

void AudioPlayer::pause()
{
    if (!m_playing) return;
    m_playing = false;
    if (m_sink) m_suspend.start();
}

void AudioPlayer::close()
{
    m_playing = false;
    m_suspend.stop();
    // The callback reads the samples, so the output has to go first.
    stopOutput();
    if (m_samples) m_samples->cancel();
    m_samples.reset();
}

bool AudioPlayer::ready() const
{
    return m_samples && (m_samples->done || m_samples->ring.readable() >= size_t(m_rate) / 5);
}

bool AudioPlayer::stalled() const
{
    return nowNs() - m_calledAt > 500'000'000;
}

double AudioPlayer::position() const
{
    // Callbacks arrive in blocks. Move evenly through the last one.
    const double since = std::clamp(double(nowNs() - m_calledAt) / 1e9, 0., double(m_quantum) / m_rate);
    const double heard = double(m_consumed - m_quantum) / m_rate + since - m_latency;
    return m_start + std::max(0., heard);
}

// The audio thread: no locks and no allocation.
void AudioPlayer::render(float *out, qsizetype count)
{
    const bool playing = m_playing;
    const qsizetype frames = count / m_channels;
    if (!m_samples || (!playing && m_gain <= 0)) {
        std::fill_n(out, count, 0.f);
        return;
    }
    const float target = playing ? m_volume.load() : 0.f;
    // Ten milliseconds from silence to full, which hides clicks.
    const float step = 100.f / m_rate;
    // Read before the ring: once it is set, nothing more can arrive.
    const bool done = m_samples->done;
    qsizetype played = 0;
    while (played < frames) {
        const auto want = std::min<qsizetype>(frames - played, scratchFrames);
        const auto got = qsizetype(m_samples->ring.read(m_scratch.data(), size_t(want) * 2) / 2);
        float *to = out + played * m_channels;
        for (qsizetype i = 0; i < got; ++i, to += m_channels) {
            m_gain += std::clamp(target - m_gain, -step, step);
            const float left = m_scratch[size_t(i) * 2] * m_gain, right = m_scratch[size_t(i) * 2 + 1] * m_gain;
            if (m_channels == 1) {
                to[0] = (left + right) / 2;
                continue;
            }
            to[0] = left;
            to[1] = right;
            std::fill(to + 2, to + m_channels, 0.f);
        }
        played += got;
        if (got < want) break;
    }
    std::fill(out + played * m_channels, out + count, 0.f);
    // Silence after the end still passes time. A late decoder holds the clock instead.
    if (!done && played < frames && playing) ++m_underruns;
    const auto counted = done ? frames : played;
    m_consumed += counted;
    m_quantum = int(counted);
    m_calledAt = nowNs();
}
