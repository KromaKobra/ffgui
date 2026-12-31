#include "timeline.h"
#include "exportplan.h"

#include <QFutureWatcher>
#include <QtConcurrentRun>

#include <cmath>
#include <limits>

Timeline::Timeline(QObject *parent) : QAbstractListModel(parent)
{
    // The window advances playback on every refresh. This keeps time while it is hidden.
    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, &Timeline::advance);
    connect(&m_player, &Player::audioFailed, this, &Timeline::audioError);
    connect(&m_proxies, &Proxies::progressChanged, this, &Timeline::proxyProgressChanged);
    connect(&m_proxies, &Proxies::ready, this, [this] { m_player.setPicture(playerPicture()); });
}

Timeline::~Timeline()
{
    pause();
}

QHash<int, QByteArray> Timeline::roleNames() const
{
    return {{TrackId,"trackId"}, {Kind,"kind"}, {FileLabel,"fileLabel"}, {Local,"localIndex"},
            {Input,"inputIndex"}, {Included,"included"}, {Codec,"codec"}, {SourceCodec,"sourceCodec"},
            {ClipDuration,"clipDuration"}, {FrameTotal,"frameTotal"}, {Picture,"picture"}, {StreamType,"streamType"},
            {Encoded,"encoded"}};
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
    case Encoded: return Cuts::toVariant(m_encoded.value(row));
    default: return {};
    }
}

int Timeline::inputCount() const
{
    return m_tracks.isEmpty() ? 0 : m_tracks.last().value("input").toInt() + 1;
}

void Timeline::importSources(QList<Media::Source> sources, int keep, const QVariantList &tracks, const QVariantList &cuts)
{
    pause();
    m_player.release();
    if (!keep) {
        // A file opened again may have changed.
        m_packets.clear();
        m_waiting.clear();
        emit indexingChanged();
        clearMark();
        beginResetModel();
        m_tracks.clear();
        m_visual = -1;
        m_selected = -1;
        m_position = 0;
        endResetModel();
    }
    m_sources.resize(keep);
    m_sources.append(std::move(sources));
    sync(tracks, cuts);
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

void Timeline::sync(const QVariantList &tracks, const QVariantList &cuts, bool filtered)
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
    const auto ranges = Cuts::fromVariant(cuts);
    const bool cut = ranges != m_cuts;
    if (cut) {
        pause();
        m_player.release();
        m_cuts = ranges;
    }
    if (cut || changed) indexInputs();
    if (cut || changed || filtered != m_filtered) {
        m_filtered = filtered;
        updateEncoded();
    }
    if (cut && !changed) {
        m_player.setPicture(playerPicture());
        emit cutsChanged();
        // The cut under the playhead may be another one now.
        emit positionChanged();
    }
    if (!changed) return;
    QList<Proxies::Clip> clips;
    for (int i = 0; i < rowCount(); ++i) {
        if (!isMoving(i)) continue;
        const int local = m_tracks[i].value("local").toInt();
        clips.append({source(i).url.toLocalFile(), local, m_tracks[i].value("rate").toDouble(),
                      m_tracks[i].value("seconds").toDouble(), source(i).pictures.value(local).size()});
    }
    m_proxies.setClips(clips);
    const int enabled = first("video", true);
    if (m_visual < 0 || m_visual >= count || (!m_tracks[m_visual].value("included").toBool() && enabled >= 0))
        m_visual = enabled >= 0 ? enabled : first("video", false);
    // A selected picture stays the one in the viewport. Other selections survive while their row exists.
    if (m_selected < 0 || m_selected >= count
        || (m_tracks[m_selected].value("type") == "video" && m_selected != m_visual))
        m_selected = m_visual >= 0 ? m_visual : count ? 0 : -1;
    updateTiming();
    m_player.setPicture(playerPicture());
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
        m_player.setPicture(playerPicture());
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
    emit cutsChanged();
    emit positionChanged();
}

// Only a cut needs to know the packets, so files are read when the first one is made.
void Timeline::indexInputs()
{
    if (m_cuts.isEmpty()) return;
    for (const auto &item : std::as_const(m_sources)) {
        const auto path = item.url.toLocalFile();
        if (path.isEmpty() || m_packets.contains(path) || m_waiting.contains(path)) continue;
        auto *watcher = new QFutureWatcher<Media::PacketIndex>(this);
        m_waiting.insert(path, watcher);
        connect(watcher, &QFutureWatcher<Media::PacketIndex>::finished, this, [this, watcher, path] {
            watcher->deleteLater();
            // The project may have been replaced meanwhile, even by one with the same file.
            if (m_waiting.value(path) != watcher) return;
            m_waiting.remove(path);
            m_packets.insert(path, watcher->result());
            updateEncoded();
            emit indexingChanged();
        });
        watcher->setFuture(QtConcurrent::run(Media::indexPackets, path));
    }
    emit indexingChanged();
}

QList<Media::PacketIndex> Timeline::packets() const
{
    QList<Media::PacketIndex> list;
    for (const auto &item : m_sources) list.append(m_packets.value(item.url.toLocalFile()));
    return list;
}

void Timeline::updateEncoded()
{
    const auto known = packets();
    m_encoded.resize(rowCount());
    for (int row = 0; row < rowCount(); ++row) {
        const auto &track = m_tracks.at(row);
        const auto index = known.value(track.value("input").toInt()).value(track.value("local").toInt());
        const auto next = Media::encodedRanges(track, m_filtered, m_cuts, index);
        if (next == m_encoded[row]) continue;
        m_encoded[row] = next;
        emit dataChanged(this->index(row), this->index(row), {Encoded});
    }
    emit encodedChanged();
}

double Timeline::snap(double seconds) const
{
    const double rate = m_rate ? m_rate : 100;
    const double time = std::round(seconds * rate) / rate;
    // The duration that a file states can end inside its last frame.
    return time > m_duration - 0.5 / rate ? m_duration : qMax(0., time);
}

bool Timeline::leavesNothing(const Ranges &cuts) const
{
    return Cuts::length(Cuts::kept(cuts, m_duration)) < frameLength() / 2;
}

QVariantList Timeline::cutsWith(double from, double to) const
{
    const Range cut{snap(from), snap(to)};
    const auto next = Cuts::add(m_cuts, cut);
    return cut.length() <= 0 || leavesNothing(next) ? QVariantList{} : Cuts::toVariant(next);
}

QVariantList Timeline::cutsWithout(int cut) const
{
    auto next = m_cuts;
    if (cut >= 0 && cut < next.size()) next.removeAt(cut);
    return Cuts::toVariant(next);
}

QVariantList Timeline::cutsMoved(int cut, double from, double to) const
{
    if (cut < 0 || cut >= m_cuts.size()) return cuts();
    const auto old = m_cuts[cut];
    const double lower = cut ? m_cuts[cut - 1].to : 0;
    const double upper = cut + 1 < m_cuts.size() ? m_cuts[cut + 1].from : m_duration;
    const double step = frameLength();
    if (from != old.from) from = qBound(lower, snap(from), qMax(lower, snap(old.to - step)));
    if (to != old.to) to = qBound(qMin(upper, snap(old.from + step)), snap(to), upper);
    auto next = m_cuts;
    next[cut] = {from, to};
    return leavesNothing(next) ? cuts() : Cuts::toVariant(next);
}

int Timeline::cutAtPlayhead() const
{
    // Half of a frame hides rounding at the edges.
    const double time = m_position + frameLength() / 2;
    for (int i = 0; i < m_cuts.size(); ++i)
        if (time > m_cuts[i].from && time < m_cuts[i].to) return i;
    return -1;
}

void Timeline::markStart()
{
    const double at = frameStart();
    if (m_markTo >= 0 && m_markTo <= at) m_markTo = -1;
    m_markFrom = at;
    emit markChanged();
}

void Timeline::markEnd()
{
    const double at = frameEnd();
    if (m_markFrom >= at) m_markFrom = -1;
    m_markTo = at;
    emit markChanged();
}

void Timeline::clearMark()
{
    if (!marked()) return;
    m_markFrom = m_markTo = -1;
    emit markChanged();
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
    m_player.release();
}

void Timeline::step(int frames)
{
    if (!rate()) {
        seek(position() + frames * 0.01);
        return;
    }
    const auto number = qBound<qint64>(0, frame() + frames, frameCount() - 1);
    pause();
    // The picture comes first, so that the editor knows about it when the playhead moves.
    if (isMoving(m_visual)) m_player.stepTo(number, frames < 0 ? -1 : 1, frameCount());
    else m_player.release();
    moveTo(number / rate());
}

void Timeline::pause()
{
    if (!m_playing) return;
    m_playing = false;
    m_timer.stop();
    m_player.pause();
    emit playingChanged();
}

void Timeline::setVolume(int percent)
{
    const int next = qBound(0, percent, 100);
    if (next == m_volume) return;
    m_volume = next;
    m_player.setVolume(m_volume / 100.f);
    emit volumeChanged();
}

bool Timeline::isMoving(int row) const
{
    const auto track = m_tracks.value(row);
    return track.value("type") == "video" && !track.value("image").toBool();
}

Player::Picture Timeline::playerPicture() const
{
    if (!isMoving(m_visual)) return {};
    const auto &track = m_tracks.at(m_visual);
    double seconds = 0;
    const auto parts = playedParts(m_visual, seconds);
    if (!m_cuts.isEmpty() && parts.isEmpty()) return {};
    return {source(m_visual).url.toLocalFile(), visualStream(), track.value("rate").toDouble(), seconds,
            original().size(), visualProxy(), parts};
}

// What to play of a track, and for how long. Empty without cuts, which plays it as it is.
Ranges Timeline::playedParts(int row, double &seconds) const
{
    seconds = m_tracks.at(row).value("seconds").toDouble();
    if (m_cuts.isEmpty()) return {};
    auto parts = Cuts::kept(m_cuts, seconds);
    // The length of a track is an estimate. What is not cut at the end plays until it runs out.
    const bool open = !parts.isEmpty() && parts.last().to >= seconds;
    seconds = Cuts::length(parts);
    if (open) parts.last().to = std::numeric_limits<double>::infinity();
    return parts;
}

QString Timeline::visualProxy() const
{
    return isMoving(m_visual) ? Proxies::find(source(m_visual).url.toLocalFile(), visualStream()) : QString();
}

Player::Sound Timeline::playerSound() const
{
    const int row = first("audio", true);
    if (row < 0) return {};
    const auto &track = m_tracks.at(row);
    double seconds = 0;
    const auto parts = playedParts(row, seconds);
    if (!m_cuts.isEmpty() && parts.isEmpty()) return {};
    return {source(row).url.toLocalFile(), track.value("local").toInt(), seconds, parts};
}

void Timeline::togglePlayback()
{
    if (playing() || !duration()) { pause(); return; }
    // The player only knows what is kept. After a cut at the end, playback stops on the last
    // frame that stays, which counts as the end too.
    const auto parts = kept();
    if (parts.isEmpty()) return;
    const double end = Cuts::length(parts) - (parts.last().to < m_duration ? frameLength() : 0);
    double start = Cuts::toEdited(parts, position());
    if (start >= end - 1e-6) start = 0;
    moveTo(Cuts::toSource(parts, start));
    m_player.start(start, playerPicture(), playerSound());
    m_playing = true;
    m_timer.start();
    emit playingChanged();
}

void Timeline::advance()
{
    if (!m_playing) return;
    const auto parts = kept();
    const double edited = m_player.advance();
    moveTo(Cuts::toSource(parts, edited));
    if (edited < Cuts::length(parts)) return;
    pause();
    if (parts.last().to < m_duration) moveTo(parts.last().to - frameLength());
}

QString Timeline::timecode(double seconds) const
{
    const qint64 ms = qRound64(seconds * 1000);
    const auto stamp = QString("%1:%2.%3").arg(ms / 60000 % 60, 2, 10, QChar('0'))
        .arg(ms / 1000 % 60, 2, 10, QChar('0')).arg(ms % 1000, 3, 10, QChar('0'));
    return ms >= 3600000 ? QString::number(ms / 3600000) + ":" + stamp : stamp;
}
