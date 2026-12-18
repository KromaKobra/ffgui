#pragma once

#include <QImage>
#include <QProcess>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

// One running FFmpeg job and at most one pending frame for the current document.
class Preview : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage frame READ frame NOTIFY frameChanged)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY frameChanged)
    Q_PROPERTY(bool rendering READ rendering NOTIFY renderingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit Preview(QObject *parent = nullptr);
    ~Preview() override;
    QImage frame() const { return m_frame; }
    bool hasFrame() const { return !m_frame.isNull(); }
    bool rendering() const { return m_rendering; }
    QString error() const { return m_error; }
    Q_INVOKABLE void request(const QUrl &source, const QString &filters, const QSize &size,
                             const QString &phase, int stream, double seconds);
    Q_INVOKABLE void crop(const QImage &original, const QRect &selection);

signals:
    void frameChanged();
    void renderingChanged();
    void errorChanged();

private:
    struct Request {
        QUrl source;
        QString filters;
        QSize size;
        QString phase;
        int stream = 0;
        double seconds = 0;
        bool operator==(const Request &other) const {
            return source == other.source && filters == other.filters && size == other.size
                && stream == other.stream && seconds == other.seconds;
        }
    };
    void start();
    void finish(bool ok);
    void setRendering(bool active);

    QProcess m_process;
    Request m_wanted;
    Request m_running;
    QSize m_bufferSize;
    QImage m_frame;
    QString m_error;
    bool m_rendering = false;
};
