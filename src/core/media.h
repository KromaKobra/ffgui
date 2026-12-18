#pragma once

#include <QImage>
#include <QVariantMap>

namespace Media {
QVariantList containers();
QStringList encoders(const QString &type);
QVariantMap outputFormat(const QString &container);
QStringList imageTagArguments(const QVariantMap &settings);
QVariantMap probe(const QString &path, QImage &frame);
}
