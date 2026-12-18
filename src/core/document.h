#pragma once

#include <QImage>
#include <QProcess>
#include <QQmlEngine>
#include <QSaveFile>
#include <QUrl>

class Document : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source NOTIFY loaded)
    Q_PROPERTY(QImage originalImage READ originalImage NOTIFY loaded)
    Q_PROPERTY(QSize pixels READ pixels NOTIFY loaded)
    Q_PROPERTY(QString fileName READ fileName NOTIFY loaded)
    Q_PROPERTY(QString fileSize READ fileSize NOTIFY loaded)
    Q_PROPERTY(QVariantList channels READ channels NOTIFY loaded)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit Document(QObject *parent = nullptr);
    ~Document() override;
    QUrl source() const { return m_source; }
    QImage originalImage() const { return m_image; }
    QSize pixels() const { return m_image.size(); }
    QString fileName() const { return m_source.fileName(); }
    QString fileSize() const;
    QVariantList channels() const { return m_channels; }
    bool busy() const { return m_output.isOpen(); }

    Q_INVOKABLE QUrl sample() const;
    Q_INVOKABLE bool open(const QUrl &file);
    Q_INVOKABLE QString sampleColor(int x, int y) const;
    Q_INVOKABLE QUrl suggestedPath(const QString &name, const QString &format) const;
    Q_INVOKABLE QString command(const QString &filters, const QUrl &target, bool compact) const;
    Q_INVOKABLE void save(const QString &filters, const QUrl &target, const QString &format);

signals:
    void loaded();
    void busyChanged();
    void failed(const QString &reason);
    void saved(const QString &path);

private:
    QImage m_image;
    QUrl m_source;
    QVariantList m_channels;
    QProcess m_process;
    QSaveFile m_output;
};
