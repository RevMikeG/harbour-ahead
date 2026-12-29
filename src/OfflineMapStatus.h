#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace OfflineMapStatus {
constexpr int MaxBytes = 16384;

inline QUrl activationUrl()
{
    return QUrl(QStringLiteral("http://127.0.0.1:8553/v1/activate"));
}

inline bool active(const QByteArray &bytes)
{
    if (bytes.isEmpty() || bytes.size() > MaxBytes) return false;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(bytes, &error);
    return error.error == QJsonParseError::NoError && document.isObject() &&
           document.object().value("status").toString() == QLatin1String("active");
}
}
