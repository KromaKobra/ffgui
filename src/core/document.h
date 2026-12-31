#pragma once

#include "timeline.h"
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
    Q_PROPERTY(Timeline *timeline READ timeline CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QImage originalImage READ originalImage NOTIFY pictureChanged)
    Q_PROPERTY(QSize pixels READ pixels NOTIFY pictureChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY loaded)
    Q_PROPERTY(QString selectedFileName READ selectedFileName NOTIFY pictureChanged)
    Q_PROPERTY(QString fileSize READ fileSize NOTIFY pictureChanged)
    Q_PROPERTY(QVariantList channels READ channels NOTIFY pictureChanged)
    Q_PROPERTY(QVariantList containers READ containers NOTIFY loaded)
    Q_PROPERTY(QVariantMap exportDefaults READ exportDefaults NOTIFY loaded)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit Document(QObject *parent = nullptr);
    ~Document() override;
    QUrl source() const { return m_source; }
    Timeline *timeline() { return &m_timeline; }
    bool loading() const { return m_loading; }
    QImage originalImage() const { return m_timeline.original(); }
    QSize pixels() const { return originalImage().size(); }
    QString fileName() const { return m_source.fileName(); }
    QString selectedFileName() const {
        return m_timeline.visual() < 0 ? fileName() : m_timeline.visualSource().fileName();
    }
    QString fileSize() const;
    QVariantList channels() const { return m_timeline.channels(); }
    bool busy() const { return bool(m_staging); }
    QVariantMap exportDefaults() const { return m_defaults; }
    QVariantList containers() const;
    Q_INVOKABLE QStringList encoders(const QString &type) const;

    Q_INVOKABLE void open(const QUrl &file);
    Q_INVOKABLE void importFiles(const QList<QUrl> &files, const QVariantMap &previous);
    Q_INVOKABLE void chooseFormat(const QVariantMap &settings, const QString &container);
    Q_INVOKABLE QUrl suggestedPath(const QString &name, const QString &format) const;
    Q_INVOKABLE QString command(const QString &filters, const QUrl &target, const QVariantMap &settings) const;
    Q_INVOKABLE void save(const QString &filters, const QUrl &target, const QVariantMap &settings);

signals:
    void loaded();
    void imported(bool appended, const QVariantMap &snapshot);
    void formatReady(const QVariantMap &settings);
    void loadingChanged();
    void pictureChanged();
    void busyChanged();
    void failed(const QString &reason);
    void saved(const QString &path);

private:
    struct Step {
        QString program;
        QStringList arguments;
    };
    void runNextStep();
    Timeline m_timeline;
    bool m_loading = false;
    QList<QUrl> m_inputs;
    QUrl m_source;
    QProcess m_process;
    QVariantMap m_defaults;
    std::unique_ptr<QTemporaryDir> m_staging;
    QString m_target;
    QString m_encoded;
    // What is left to do for the current export, in the staging folder.
    QList<Step> m_steps;
};
