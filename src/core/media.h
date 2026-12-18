#pragma once

#include <QImage>
#include <QUrl>
#include <QVariantMap>

namespace Media {
struct Source {
    QUrl url;
    QVariantMap defaults;
    QImage image;
    QVariantList histogram;
    QMap<int, QImage> pictures;
    qint64 bytes = 0;
    QString error;
};

QVariantList containers();
QStringList encoders(const QString &type);
QVariantMap outputFormat(const QString &container);
QStringList imageTagArguments(const QVariantMap &settings);
Source read(const QUrl &url);
QVariantMap append(QVariantMap settings, const Source &source, int input);
QVariantMap changeFormat(const QVariantMap &settings, const QString &container);
QStringList arguments(const QList<QUrl> &inputs, const QString &filters, const QVariantMap &settings);
}
