#pragma once

#include "media.h"
#include "player.h"
#include "proxies.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class Timeline : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by Document")
    Q_PROPERTY(double duration READ duration NOTIFY timingChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double rate READ rate NOTIFY timingChanged)
    Q_PROPERTY(qint64 frame READ frame NOTIFY positionChanged)
    Q_PROPERTY(qint64 frameCount READ frameCount NOTIFY timingChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(Player *player READ player CONSTANT)
    // Percent of the preview copy being built for a slow clip, or -1.
    Q_PROPERTY(int proxyProgress READ proxyProgress NOTIFY proxyProgressChanged)
    // Preview loudness in percent. Monitoring only: never part of an edit or export.
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    // Whether playback has an included audio track to play.
    Q_PROPERTY(bool audible READ audible NOTIFY timingChanged)
    // The track shown in the inspector. Any stream type can be selected.
    Q_PROPERTY(int selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(QVariantMap selectedTrack READ selectedTrack NOTIFY selectedChanged)
    // The picture track shown in the viewport. Follows the selection when it is a picture.
    Q_PROPERTY(int visual READ visual NOTIFY visualChanged)
    Q_PROPERTY(int visualStream READ visualStream NOTIFY visualChanged)
    Q_PROPERTY(QUrl visualSource READ visualSource NOTIFY visualChanged)
    Q_PROPERTY(double visualTime READ visualTime NOTIFY positionChanged)
    Q_PROPERTY(bool pastEnd READ pastEnd NOTIFY positionChanged)
    Q_PROPERTY(QImage waveform READ waveform NOTIFY timingChanged)

public:
    explicit Timeline(QObject *parent = nullptr);
    ~Timeline() override;
    enum Role { TrackId = Qt::UserRole + 1, Kind, FileLabel, Local, Input, Included,
                Codec, SourceCodec, ClipDuration, FrameTotal, Picture, StreamType };
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void importSources(QList<Media::Source> sources, int keep, const QVariantList &tracks);
    Q_INVOKABLE void sync(const QVariantList &tracks);
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void step(int frames);
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void pause();
    // Moves the playhead to the current time. Call it once per screen refresh during playback.
    Q_INVOKABLE void advance();
    // Whether the player supplies the viewport picture, so no still has to be rendered.
    Q_INVOKABLE bool streaming() const { return m_playing && isMoving(m_visual); }
    Q_INVOKABLE QString timecode(double seconds) const;
    double duration() const { return m_duration; }
    double position() const { return m_position; }
    double rate() const { return m_rate; }
    qint64 frame() const;
    qint64 frameCount() const;
    bool playing() const { return m_playing; }
    Player *player() { return &m_player; }
    Proxies *proxies() { return &m_proxies; }
    int proxyProgress() const { return m_proxies.progress(); }
    // A faster copy of the viewport's clip, or empty. For the viewport only.
    Q_INVOKABLE QString visualProxy() const;
    int volume() const { return m_volume; }
    void setVolume(int percent);
    bool audible() const { return first("audio", true) >= 0; }
    int selected() const { return m_selected; }
    QVariantMap selectedTrack() const;
    int visual() const { return m_visual; }
    int visualStream() const { return m_tracks.value(m_visual).value("local").toInt(); }
    QUrl visualSource() const;
    double visualTime() const;
    bool pastEnd() const;
    QImage waveform() const;
    QImage original() const;
    QVariantList channels() const;
    qint64 sourceBytes() const;
    Q_INVOKABLE int inputCount() const;
signals:
    void timingChanged();
    void positionChanged();
    void visualChanged();
    void selectedChanged();
    void playingChanged();
    void volumeChanged();
    void audioError();
    void proxyProgressChanged();

private:
    void updateTiming();
    void moveTo(double seconds);
    bool isMoving(int row) const;
    Player::Picture playerPicture() const;
    Player::Sound playerSound() const;
    int first(const QString &type, bool includedOnly) const;
    const Media::Source &source(int row) const;
    QList<Media::Source> m_sources;
    QList<QVariantMap> m_tracks;
    int m_visual = -1;
    int m_selected = -1;
    double m_duration = 0;
    double m_position = 0;
    double m_rate = 0;
    Player m_player;
    Proxies m_proxies;
    bool m_playing = false;
    QTimer m_timer;
    int m_volume = 100;
};
