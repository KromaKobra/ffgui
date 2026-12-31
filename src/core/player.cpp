#include "player.h"

#include <QLoggingCategory>

#include <cmath>

// Larger pictures cost more bandwidth than a preview gains.
static constexpr int maxDisplay = 1920;
// Stepping keeps many pictures, each only until the exact one is there.
static constexpr int maxStep = 960;

Player::Player(QObject *parent) : QObject(parent)
{
    connect(&m_audio, &AudioPlayer::failed, this, &Player::audioFailed);
    m_idle.setSingleShot(true);
    m_idle.setInterval(30000);
    connect(&m_idle, &QTimer::timeout, this, &Player::release);
    m_poll.setInterval(8);
    connect(&m_poll, &QTimer::timeout, this, &Player::showStep);
}

double Player::displayRate(double rate)
{
    if (rate <= 0) return 30;
    // A 120 fps clip plays every second frame.
    return rate / std::ceil(rate / 60 - 0.01);
}

void Player::setView(const QString &filters, const QSize &size)
{
    if (filters == m_filters && size == m_size) return;
    m_filters = filters;
    m_size = size;
    if (!m_running) release();
}

void Player::setDisplaySize(const QSizeF &size)
{
    // Coarse steps, so that resizing a panel does not restart the decoder for each pixel.
    const auto step = [](double length) { return qBound(320, int(std::ceil(length / 320)) * 320, maxDisplay); };
    m_display = {step(size.width()), step(size.height())};
}

void Player::setPicture(const Picture &picture)
{
    if (picture == m_picture) return;
    const bool moved = picture.path != m_picture.path || picture.stream != m_picture.stream;
    m_picture = picture;
    if (!m_running) release();
    if (!moved) return;
    m_video.reset();
    m_next.reset();
    clearFrame();
}

void Player::clearFrame()
{
    m_shown = -1;
    m_holding = false;
    m_poll.stop();
    if (m_frame.isNull()) return;
    m_frame = {};
    emit frameChanged();
}

VideoStream::Request Player::request(double seconds) const
{
    VideoStream::Request next;
    const bool proxy = !m_picture.proxy.isEmpty();
    next.path = proxy ? m_picture.proxy : m_picture.path;
    next.stream = proxy ? 0 : m_picture.stream;
    if (proxy) next.scaleTo = m_picture.pixels;
    next.filters = m_filters;
    next.kept = m_picture.kept;
    const auto size = m_size.isEmpty() ? m_picture.pixels : m_size;
    next.output = size.scaled(m_display, Qt::KeepAspectRatio).boundedTo(size).expandedTo({1, 1});
    next.rate = displayRate(m_picture.rate);
    next.first = qMax<qint64>(0, std::floor(seconds * next.rate + 1e-6));
    return next;
}

bool Player::hasPicture(double seconds) const
{
    return !m_picture.path.isEmpty() && !m_picture.pixels.isEmpty()
        && (m_picture.seconds <= 0 || seconds < m_picture.seconds);
}

void Player::start(double position, const Picture &picture, const Sound &sound)
{
    if (m_running) return;
    // Mapping a position around cuts and back can change its last digits.
    const bool resume = m_open && qAbs(position - m_position) < 1e-6 && picture == m_picture && sound == m_sound
        && (!m_video || m_video->request().matches(request(position)));
    m_poll.stop();
    m_holding = false;
    if (!resume) {
        release();
        m_picture = picture;
        m_sound = sound;
        m_position = position;
        if (hasPicture(position)) m_video = std::make_unique<VideoStream>(request(position), m_decoders);
        if (!sound.path.isEmpty() && (sound.seconds <= 0 || position < sound.seconds))
            m_audio.open(sound.path, sound.stream, position, sound.kept);
        m_open = true;
    }
    m_idle.stop();
    m_rejected.reset();
    m_stats = {};
    m_running = true;
    setBuffering(true);
}

void Player::pause()
{
    if (!m_running) return;
    m_running = false;
    m_audio.pause();
    m_next.reset();
    setBuffering(false);
    m_idle.start();
    if (qEnvironmentVariableIsSet("FFGUI_PLAYBACK_STATS"))
        qInfo("playback: %d shown, %d dropped, %d late, worst lag %.0f ms, %d restarts, %d underruns, start %lld ms%s",
              m_stats.shown, m_stats.dropped, m_stats.late, m_stats.worstLag * 1000, m_stats.restarts,
              m_audio.underruns(), m_video ? m_video->startup() : 0, m_picture.proxy.isEmpty() ? "" : ", proxy");
}

void Player::release()
{
    closeStreams();
    m_cache.clear();
    m_poll.stop();
    m_holding = false;
}

void Player::closeStreams()
{
    m_idle.stop();
    m_open = false;
    m_audio.close();
    m_video.reset();
    m_next.reset();
}

void Player::stepTo(qint64 number, int direction, qint64 count)
{
    if (m_running || m_picture.path.isEmpty() || m_picture.pixels.isEmpty() || m_picture.rate <= 0) return;
    closeStreams();
    m_step = number;
    // Whatever was played or stepped to last is closer than an older still.
    m_holding = hasFrame();
    if (!showStep()) m_poll.start();
    m_cache.prepare(number, direction, count, m_decoders);
    m_idle.start();
}

bool Player::showStep()
{
    auto view = request(0);
    view.rate = m_picture.rate;
    view.kept.clear();
    view.output = view.output.scaled(maxStep, maxStep, Qt::KeepAspectRatio).boundedTo(view.output).expandedTo({1, 1});
    auto image = m_cache.find(view, m_step);
    if (image.isNull()) return false;
    m_poll.stop();
    m_frame = std::move(image);
    m_shown = m_step;
    m_holding = true;
    emit frameChanged();
    return true;
}

void Player::setBuffering(bool buffering)
{
    if (m_buffering == buffering) return;
    m_buffering = buffering;
    emit bufferingChanged();
}

double Player::clock()
{
    double now = m_anchor + m_clock.nsecsElapsed() / 1e9;
    if (m_audio.isOpen() && !m_audio.stalled()) {
        // Follow the sound, smoothing the steps in which the device reports progress.
        const double error = m_audio.position() - now;
        const double shift = std::abs(error) > 0.1 ? error : error * 0.1;
        m_anchor += shift;
        now += shift;
    } else if (!m_audio.isOpen() && m_video && !m_video->finished()) {
        // Without sound, nothing is lost by waiting for a slow decoder.
        const double limit = (m_video->produced() + 1) / m_video->request().rate;
        if (now > limit) {
            m_anchor -= now - limit;
            now = limit;
        }
    }
    return qMax(now, m_position);
}

double Player::advance()
{
    if (!m_running) return m_position;
    if (m_buffering) {
        if (m_video && m_video->head() < 0 && !m_video->finished()) return m_position;
        if (m_audio.isOpen() && !m_audio.ready()) return m_position;
        m_anchor = m_position;
        m_clock.start();
        m_audio.play();
        setBuffering(false);
    }
    m_position = clock();
    show(m_position);
    return m_position;
}

void Player::show(double now)
{
    if (m_next) {
        const auto due = qint64(std::floor(now * m_next->request().rate + 1e-6));
        const auto head = m_next->head();
        if (head >= 0 && head <= due) {
            m_video = std::move(m_next);
        } else if (head < 0 && m_next->finished()) {
            // Nothing to show, such as a filter that FFmpeg rejects. Keep what plays.
            m_rejected = m_next->request();
            m_next.reset();
        }
    }
    if (m_video) {
        const double rate = m_video->request().rate;
        const auto due = qint64(std::floor(now * rate + 1e-6));
        if (auto next = m_video->take(due)) {
            const double lag = now - next->index / rate;
            ++m_stats.shown;
            if (m_shown >= 0 && next->index > m_shown + 1) m_stats.dropped += int(next->index - m_shown - 1);
            if (next->index < due) ++m_stats.late;
            m_stats.worstLag = qMax(m_stats.worstLag, lag);
            m_shown = next->index;
            m_frame = std::move(next->image);
            emit frameChanged();
        }
    }
    if (m_next || !hasPicture(now)) return;
    // An edit, a finished proxy, a decoder that fell behind or one that has played its share
    // of ranges gets a new stream. The old one stays on screen until the new one reaches the playhead.
    const auto wanted = request(now);
    const bool changed = !m_video || !m_video->request().matches(wanted);
    const bool behind = m_video && !m_video->finished() && m_video->produced() / m_video->request().rate < now - 1;
    if (m_rejected && m_rejected->matches(wanted)) return;
    if (!changed && !behind) {
        const double end = m_video->end() / m_video->request().rate;
        if (end >= 0 && now > end - 1 && hasPicture(end))
            m_next = std::make_unique<VideoStream>(request(end), m_decoders);
        return;
    }
    const double lead = m_video ? qBound(0.1, m_video->startup() * 0.0012, 10.) : 0.1;
    if (!hasPicture(now + lead)) return;
    m_next = std::make_unique<VideoStream>(request(now + lead), m_decoders);
    ++m_stats.restarts;
}
