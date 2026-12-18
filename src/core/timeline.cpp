#include "timeline.h"

#include <cmath>

Timeline::Timeline(QObject *parent) : QAbstractListModel(parent)
{
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        moveTo(m_start + m_clock.elapsed() / 1000.);
        if (position() >= duration()) pause();
    });
    connect(&m_audio, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) emit audioError();
    });
    // ffplay only reads its volume at launch, so a change during playback relaunches it
    // at the playhead. The delay keeps a drag from relaunching on every step.
    m_volumeTimer.setSingleShot(true);
    m_volumeTimer.setInterval(120);
    connect(&m_volumeTimer, &QTimer::timeout, this, [this] {
        // Nothing to do once the audio track has ended before the timeline.
        if (!playing() || m_audio.state() == QProcess::NotRunning) return;
        m_audio.kill();
        m_audio.waitForFinished(500);
        startAudio();
    });
}

Timeline::~Timeline()
{
    pause();
}

QHash<int, QByteArray> Timeline::roleNames() const
{
    return {{TrackId,"trackId"}, {Kind,"kind"}, {FileLabel,"fileLabel"}, {Local,"localIndex"},
            {Input,"inputIndex"}, {Included,"included"}, {Codec,"codec"}, {SourceCodec,"sourceCodec"},
            {ClipDuration,"clipDuration"}, {FrameTotal,"frameTotal"}, {Picture,"picture"}, {StreamType,"streamType"}};
}

int Timeline::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

const Media::Source &Timeline::source(int row) const
{
    return m_sources.at(m_tracks.at(row).value("input").toInt());
}

QVariant Timeline::data(const QModelIndex &index, int role) const
{
    const int row = index.row();
    if (row < 0 || row >= rowCount()) return {};
    const auto &track = m_tracks.at(row);
    switch (role) {
    case TrackId: return row;
    case Kind: {
        auto label = track.value("image").toBool() ? QString("image") : track.value("type").toString();
        if (!label.isEmpty()) label[0] = label[0].toUpper();
        return label;
    }
    case FileLabel: return track.value("fileName");
    case Local: return track.value("local");
    case Input: return track.value("input");
    case Included: return track.value("included");
    case Codec: return track.value("codec");
    case SourceCodec: return track.value("sourceCodec");
    case StreamType: return track.value("type");
    case ClipDuration: return track.value("seconds").toDouble();
    case FrameTotal: return track.value("frames");
    case Picture: return source(row).pictures.value(track.value("local").toInt());
    default: return {};
    }
}

int Timeline::inputCount() const
{
    return m_tracks.isEmpty() ? 0 : m_tracks.last().value("input").toInt() + 1;
}

void Timeline::importSources(QList<Media::Source> sources, int keep, const QVariantList &tracks)
{
    pause();
    if (!keep) {
        beginResetModel();
        m_tracks.clear();
        m_visual = -1;
        m_selected = -1;
        m_position = 0;
        endResetModel();
    }
    m_sources.resize(keep);
    m_sources.append(std::move(sources));
    sync(tracks);
}

int Timeline::first(const QString &type, bool includedOnly) const
{
    for (int i = 0; i < rowCount(); ++i) {
        const auto &t = m_tracks.at(i);
        if (t.value("type") == type && (!includedOnly || t.value("included").toBool()))
            return i;
    }
    return -1;
}

void Timeline::sync(const QVariantList &tracks)
{
    const int count = tracks.size();
    if (count && tracks.last().toMap().value("input").toInt() >= m_sources.size()) return;
    const bool resized = count != rowCount();
    if (resized) pause();
    if (count < rowCount()) {
        beginRemoveRows({}, count, rowCount() - 1);
        m_tracks.resize(count);
        if (m_visual >= count) m_visual = -1;
        endRemoveRows();
    }
    bool changed = resized;
    for (int i = 0; i < rowCount(); ++i) {
        const auto track = tracks[i].toMap();
        if (track == m_tracks[i]) continue;
        if (track.value("included") != m_tracks[i].value("included")) pause();
        m_tracks[i] = track;
        emit dataChanged(index(i), index(i), {Included, Codec});
        changed = true;
    }
    if (count > rowCount()) {
        beginInsertRows({}, rowCount(), count - 1);
        for (int i = rowCount(); i < count; ++i) m_tracks.append(tracks[i].toMap());
        endInsertRows();
    }
    if (!changed) return;
    const int enabled = first("video", true);
    if (m_visual < 0 || m_visual >= count || (!m_tracks[m_visual].value("included").toBool() && enabled >= 0))
        m_visual = enabled >= 0 ? enabled : first("video", false);
    // A selected picture stays the one in the viewport. Other selections survive while their row exists.
    if (m_selected < 0 || m_selected >= count
        || (m_tracks[m_selected].value("type") == "video" && m_selected != m_visual))
        m_selected = m_visual >= 0 ? m_visual : count ? 0 : -1;
    updateTiming();
    emit visualChanged();
    emit selectedChanged();
}

void Timeline::select(int row)
{
    if (row == m_selected || row < 0 || row >= rowCount())
        return;
    m_selected = row;
    if (m_tracks[row].value("type") == "video" && row != m_visual) {
        m_visual = row;
        updateTiming();
        emit visualChanged();
    }
    emit selectedChanged();
}

QVariantMap Timeline::selectedTrack() const
{
    QVariantMap track;
    if (m_selected < 0)
        return track;
    const auto names = roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
        if (it.key() != Picture)
            track.insert(QString::fromUtf8(it.value()), data(index(m_selected), it.key()));
    }
    return track;
}

void Timeline::updateTiming()
{
    m_duration = 0;
    m_rate = m_tracks.value(m_visual).value("rate").toDouble();
    for (const auto &track : m_tracks) {
        m_duration = qMax(m_duration, track.value("seconds").toDouble());
        if (!m_rate) m_rate = track.value("rate").toDouble();
    }
    m_position = qMin(m_position, m_duration);
    emit timingChanged();
    emit positionChanged();
}

QUrl Timeline::visualSource() const
{
    return m_visual < 0 ? QUrl{} : source(m_visual).url;
}

QImage Timeline::original() const
{
    return m_visual < 0 ? QImage{} : source(m_visual).pictures.value(visualStream());
}

qint64 Timeline::sourceBytes() const
{
    if (!rowCount()) return 0;
    return source(qMax(0, m_visual)).bytes;
}

QVariantList Timeline::channels() const
{
    return m_visual < 0 ? QVariantList{} : source(m_visual).histogram;
}

QImage Timeline::waveform() const
{
    const int active = first("audio", true);
    const int row = active >= 0 ? active : first("audio", false);
    return row < 0 ? QImage{} : source(row).pictures.value(m_tracks[row].value("local").toInt());
}

qint64 Timeline::frameCount() const
{
    return m_rate ? qMax<qint64>(1, qRound64(m_duration * m_rate)) : 0;
}

qint64 Timeline::frame() const
{
    return m_rate ? qMin(frameCount() - 1, qint64(std::floor(m_position * m_rate + 1e-6))) : 0;
}

bool Timeline::pastEnd() const
{
    const double end = m_tracks.value(m_visual).value("seconds").toDouble();
    return end > 0 && end < duration() && position() >= end;
}

double Timeline::visualTime() const
{
    const auto track = m_tracks.value(m_visual);
    const double fps = track.value("rate").toDouble();
    if (m_visual < 0 || track.value("image").toBool() || pastEnd()) return 0;
    if (fps <= 0) return position();
    const auto total = track.value("frames").toLongLong();
    const auto number = total > 0 ? qMin(frame(), total - 1) : frame();
    // Seek inside the preceding frame interval so rounding cannot skip the requested frame.
    return number ? (number - 0.25) / fps : 0;
}

void Timeline::moveTo(double seconds)
{
    const double next = qBound(0., seconds, duration());
    if (next == m_position) return;
    m_position = next;
    emit positionChanged();
}

void Timeline::seek(double seconds)
{
    pause();
    moveTo(seconds);
}

void Timeline::step(int frames)
{
    if (rate()) seek(qBound<qint64>(0, frame() + frames, frameCount() - 1) / rate());
    else seek(position() + frames * 0.01);
}

void Timeline::pause()
{
    if (!playing()) return;
    m_timer.stop();
    m_volumeTimer.stop();
    if (m_audio.state() != QProcess::NotRunning) m_audio.kill();
    emit playingChanged();
}

void Timeline::setVolume(int percent)
{
    const int next = qBound(0, percent, 100);
    if (next == m_volume) return;
    m_volume = next;
    emit volumeChanged();
    if (playing()) m_volumeTimer.start();
}

void Timeline::startAudio()
{
    const int audio = first("audio", true);
    if (audio < 0 || m_audio.state() != QProcess::NotRunning) return;
    m_audio.start("ffplay", {"-loglevel", "error", "-nodisp", "-autoexit", "-vn",
        "-volume", QString::number(m_volume),
        "-protocol_whitelist", "file,pipe", "-ss", QString::number(position(), 'f', 6),
        "-ast", m_tracks[audio].value("local").toString(), source(audio).url.toLocalFile()});
}

void Timeline::togglePlayback()
{
    if (playing() || !duration()) { pause(); return; }
    if (position() >= duration()) moveTo(0);
    startAudio();
    m_start = position();
    m_clock.start();
    m_timer.start();
    emit playingChanged();
}

QString Timeline::timecode(double seconds) const
{
    const qint64 ms = qRound64(seconds * 1000);
    const auto stamp = QString("%1:%2.%3").arg(ms / 60000 % 60, 2, 10, QChar('0'))
        .arg(ms / 1000 % 60, 2, 10, QChar('0')).arg(ms % 1000, 3, 10, QChar('0'));
    return ms >= 3600000 ? QString::number(ms / 3600000) + ":" + stamp : stamp;
}
