#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>

namespace LocalRouteTransport {
constexpr int MaxResponseBytes = 32 * 1024 * 1024;
constexpr int TimeoutMs = 30000;

inline bool trustedUrl(const QUrl &url)
{
    return url.isValid() && url.scheme() == QLatin1String("http") &&
        url.host() == QLatin1String("127.0.0.1") && url.port() == 8553 &&
        url.path() == QLatin1String("/v2/route") && url.userInfo().isEmpty() &&
        !url.hasFragment();
}

inline QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/json");
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    return req;
}

inline bool parseResponse(int status, const QByteArray &bytes, QJsonObject &result)
{
    result = QJsonObject();
    if (status != 200 || bytes.isEmpty() || bytes.size() > MaxResponseBytes)
        return false;
    QJsonParseError error;
    const auto json = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !json.isObject())
        return false;
    result = json.object();
    return true;
}
}
