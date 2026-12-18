#pragma once

#include <QImage>
#include <QProcess>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <memory>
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
    Q_PROPERTY(QVariantList containers READ containers CONSTANT)
    Q_PROPERTY(QVariantMap exportDefaults READ exportDefaults NOTIFY loaded)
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
    bool busy() const { return bool(m_staging); }
    QVariantMap exportDefaults() const { return m_defaults; }
    QVariantList containers() const;
    Q_INVOKABLE QStringList encoders(const QString &type) const;
    Q_INVOKABLE QVariantMap outputFormat(const QString &container) const;

    Q_INVOKABLE QUrl sample() const;
    Q_INVOKABLE bool open(const QUrl &file);
    Q_INVOKABLE QUrl suggestedPath(const QString &name, const QString &format) const;
    Q_INVOKABLE QString command(const QString &filters, const QUrl &target, const QVariantMap &settings) const;
    Q_INVOKABLE void save(const QString &filters, const QUrl &target, const QVariantMap &settings);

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
    QVariantMap m_defaults;
    std::unique_ptr<QTemporaryDir> m_staging;
    QString m_target;
    QString m_encoded;
    QStringList m_tagArgs;
};
