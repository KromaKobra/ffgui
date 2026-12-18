#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QSize>
#include <QTimer>

// Small copies of clips that decode too slowly to play in real time. They live in the
// user's cache and only ever feed the viewport. Exports always read the original.
class Proxies : public QObject
{
    Q_OBJECT

public:
    struct Clip {
        QString path;
        int stream = 0;
        double rate = 0;
        double seconds = 0;
        QSize pixels;
    };

    explicit Proxies(QObject *parent = nullptr);
    ~Proxies() override;
    static QString directory();
    // The finished proxy for a stream, or an empty string.
    static QString find(const QString &path, int stream);
    // The clips in the project. Large ones are timed, then slow ones get a proxy, one by one.
    void setClips(const QList<Clip> &clips);
    // Percent of the proxy being built, or -1.
    int progress() const { return m_progress; }
    // Clips that decode at less than this multiple of real time need a proxy.
    void setMinimumSpeed(double speed) { m_minimumSpeed = speed; }
    // Skips the timing and treats every large clip as slow.
    void setAssumeSlow(bool slow) { m_assumeSlow = slow; }
    void setLimit(qint64 bytes) { m_limit = bytes; }
    // Removes the least recently used proxies, except those of the open clips.
    void trim(qint64 incoming = 0);

signals:
    void ready(const QString &path, int stream);
    void progressChanged();

private:
    enum Task { Idle, Probe, Build };
    static QString location(const QString &path, int stream);
    void next();
    void build();
    void finish(bool ok);
    void abort();
    void setProgress(int percent);

    QProcess m_process;
    QTimer m_deadline;
    Task m_task = Idle;
    bool m_tooSlow = false;
    Clip m_current;
    QString m_part;
    QList<Clip> m_clips;
    // Clips already judged in this session, by proxy location.
    QSet<QString> m_judged;
    int m_progress = -1;
    double m_minimumSpeed = 1.5;
    bool m_assumeSlow = false;
    qint64 m_limit = 5LL << 30;
};
