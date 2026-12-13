#include "TransitousClient.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace {
constexpr int kMaxBytes = 8 * 1024 * 1024;
constexpr qint64 kCacheMs = 60000;
constexpr qint64 kMinIntervalMs = 5000;
}

TransitousClient::TransitousClient(QObject *parent) : QObject(parent)
{
    m_clock.start();
}

QUrl TransitousClient::planUrl(const QGeoCoordinate &from, const QGeoCoordinate &to,
                              const QDateTime &time, bool arriveBy, const QStringList &transitModes, const QString &pageCursor)
{
    if (!from.isValid() || !to.isValid() || (arriveBy && !time.isValid())) return QUrl();
    QUrl url(QStringLiteral("https://api.transitous.org/api/v6/plan"));
    QUrlQuery q;
    auto point = [](const QGeoCoordinate &p) {
        return QString::number(p.latitude(), 'f', 6) + QLatin1Char(',') +
               QString::number(p.longitude(), 'f', 6);
    };
    q.addQueryItem("fromPlace", point(from));
    q.addQueryItem("toPlace", point(to));
    q.addQueryItem("detailedLegs", "true");
    q.addQueryItem("detailedTransfers", "true");
    q.addQueryItem("useRoutedTransfers", "true");
    q.addQueryItem("joinInterlinedLegs", "false");
    const QStringList allowed{"RAIL","BUS","COACH","TRAM","SUBWAY","SUBURBAN","FERRY","AIRPLANE","FUNICULAR","CABLE_CAR","AERIAL_LIFT","OTHER"};
    QStringList modes;
    for (const auto &mode : transitModes) {
        if (!allowed.contains(mode)) return {};
        if (!modes.contains(mode)) modes.append(mode);
    }
    if (!modes.isEmpty()) q.addQueryItem("transitModes",modes.join(','));
    if (time.isValid()) {
        q.addQueryItem("time", time.toUTC().toString(Qt::ISODate));
        q.addQueryItem("arriveBy", arriveBy ? "true" : "false");
    }
    if (pageCursor.size() > 8192) return {};
    if (!pageCursor.isEmpty()) q.addQueryItem("pageCursor",pageCursor);
    url.setQuery(q);
    return url;
}

QUrl TransitousClient::walkUrl(const QGeoCoordinate &from, const QGeoCoordinate &to)
{
    if (!from.isValid() || !to.isValid()) return {};
    auto url = planUrl(from, to);
    QUrlQuery query(url);
    query.addQueryItem("transitModes", QStringLiteral(""));
    query.addQueryItem("directModes", "WALK");
    url.setQuery(query);
    return url;
}

QUrl TransitousClient::stopSearchUrl(const QString &text)
{
    const QString term = text.trimmed();
    if (term.size() < 2 || term.size() > 120) return {};
    QUrl url("https://api.transitous.org/api/v1/geocode");
    QUrlQuery query;
    query.addQueryItem("text", term);
    query.addQueryItem("type", "STOP");
    url.setQuery(query);
    return url;
}

QUrl TransitousClient::stopsUrl(const QGeoCoordinate &minimum, const QGeoCoordinate &maximum)
{
    if (!minimum.isValid() || !maximum.isValid() ||
        maximum.latitude() <= minimum.latitude() ||
        maximum.longitude() <= minimum.longitude() ||
        maximum.latitude() - minimum.latitude() > 0.15 ||
        maximum.longitude() - minimum.longitude() > 0.25 ||
        minimum.distanceTo(maximum) > 15000) return {};
    auto point = [](const QGeoCoordinate &p) {
        return QString::number(p.latitude(), 'f', 6) + "," +
               QString::number(p.longitude(), 'f', 6);
    };
    QUrl url("https://api.transitous.org/api/v6/map/stops");
    QUrlQuery query;
    query.addQueryItem("min", point(minimum));
    query.addQueryItem("max", point(maximum));
    query.addQueryItem("grouped", "true");
    url.setQuery(query);
    return url;
}

QUrl TransitousClient::tripUrl(const QString &tripId)
{
    if (tripId.trimmed().isEmpty() || tripId.size() > 4096) return {};
    QUrl url("https://api.transitous.org/api/v6/trip");
    QUrlQuery query;
    query.addQueryItem("tripId", tripId);
    query.addQueryItem("detailedLegs", "true");
    query.addQueryItem("joinInterlinedLegs", "false");
    url.setQuery(query);
    return url;
}

QUrl TransitousClient::boardUrl(const QString &stopId, bool arrivals, int count, const QString &pageCursor)
{
    if (stopId.trimmed().isEmpty() || stopId.size() > 1024) return {};
    QUrl url("https://api.transitous.org/api/v6/stoptimes");
    QUrlQuery query;
    query.addQueryItem("stopId", stopId);
    query.addQueryItem("arriveBy", arrivals ? "true" : "false");
    // Explicit future-facing direction is required for arrival boards.
    if (pageCursor.size()>8192) return {};
    if (pageCursor.isEmpty()) query.addQueryItem("direction", "LATER");
    else query.addQueryItem("pageCursor",pageCursor);
    query.addQueryItem("n", QString::number(qBound(1, count, 40)));
    url.setQuery(query);
    return url;
}

QUrl TransitousClient::refreshUrl(const QString &itineraryId)
{
    if (itineraryId.trimmed().isEmpty() || itineraryId.size() > 8192) return {};
    QUrl url("https://api.transitous.org/api/v6/refresh-itinerary");
    QUrlQuery query;
    query.addQueryItem("itineraryId", itineraryId);
    query.addQueryItem("detailedLegs", "true");
    query.addQueryItem("detailedTransfers", "true");
    query.addQueryItem("joinInterlinedLegs", "false");
    url.setQuery(query);
    return url;
}

int TransitousClient::requestWaitMs() const
{
    const qint64 now = m_clock.elapsed();
    return int(qMax(qint64(0),qMax(m_blockUntil-now,m_lastRequest+kMinIntervalMs-now)));
}

QPointer<QNetworkReply> TransitousClient::plan(const QUrl &url, Callback callback)
{
    auto fail = [this, callback](const QString &message) {
        QTimer::singleShot(0, this, [callback, message]() { callback(false, QJsonObject(), message); });
        return QPointer<QNetworkReply>();
    };
    if (!url.isValid() || url.scheme() != QLatin1String("https") ||
        url.host() != QLatin1String("api.transitous.org") ||
        (url.path() != QLatin1String("/api/v6/plan") &&
         url.path() != QLatin1String("/api/v6/refresh-itinerary") &&
         url.path() != QLatin1String("/api/v6/stoptimes") &&
         url.path() != QLatin1String("/api/v6/map/stops") &&
         url.path() != QLatin1String("/api/v1/geocode") &&
         url.path() != QLatin1String("/api/v6/trip")) ||
        !url.userInfo().isEmpty() || url.port(-1) != -1)
        return fail(tr("Invalid public transport request."));

    const qint64 now = m_clock.elapsed();
    for (auto it = m_cache.begin(); it != m_cache.end();) {
        if (now - it.value().stamp >= kCacheMs) it = m_cache.erase(it);
        else ++it;
    }
    const bool stops = url.path() == QLatin1String("/api/v6/map/stops") ||
                       url.path() == QLatin1String("/api/v1/geocode");
    const bool trip = url.path() == QLatin1String("/api/v6/trip");
    const bool board = url.path() == QLatin1String("/api/v6/stoptimes");
    const bool refresh = url.path() == QLatin1String("/api/v6/refresh-itinerary");
    const auto cached = m_cache.constFind(url);
    if (!refresh && !board && !trip && cached != m_cache.constEnd()) {
        const auto json = cached.value().result;
        QTimer::singleShot(0, this, [callback, json]() { callback(true, json, QString()); });
        return {};
    }
    if (m_active || now < m_blockUntil || now - m_lastRequest < kMinIntervalMs)
        return fail(tr("Please wait before searching for another public transport journey."));

    m_lastRequest = now;
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", QByteArray("Ahead/") +
        QCoreApplication::applicationVersion().toUtf8() +
        " (Sailfish OS; https://github.com/RevMikeG/harbour-ahead)");
    req.setRawHeader("Accept", "application/json");
    QNetworkReply *reply = m_network.get(req);
    m_active = reply;
    auto *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(20000);
    connect(reply, &QNetworkReply::readyRead, this, [reply]() {
        if (reply->bytesAvailable() > kMaxBytes) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, callback, refresh, board, stops, trip]() {
        m_active.clear();
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 429 || status == 503) {
            bool ok = false;
            const int seconds = reply->rawHeader("Retry-After").toInt(&ok);
            m_blockUntil = m_clock.elapsed() + 1000LL * (ok ? qBound(60, seconds, 86400) : 60);
        }
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            callback(false, {}, tr("Transitous request failed. Please try again later."));
            return;
        }
        if (reply->bytesAvailable() > kMaxBytes) {
            callback(false, {}, tr("Public transport response is too large."));
            return;
        }
        QJsonParseError error;
        const auto doc = QJsonDocument::fromJson(reply->readAll(), &error);
        if (error.error != QJsonParseError::NoError || (!doc.isObject() && !(stops && doc.isArray())) ||
            (stops ? !doc.isArray() && !doc.object().value("stops").isArray() :
            board ? !doc.object().value("stopTimes").isArray() :
            (refresh || trip) ? !doc.object().value("legs").isArray() :
            !doc.object().value("itineraries").isArray() && !doc.object().value("direct").isArray())) {
            callback(false, {}, tr("Invalid public transport response."));
            return;
        }
        QJsonObject json = stops && doc.isArray() ? QJsonObject{{"stops", doc.array()}} : doc.object();
        if (refresh) json = QJsonObject{{"itineraries", QJsonArray{json}}};
        else if (!board && !trip) {
            if (m_cache.size() >= 8) m_cache.clear();
            m_cache.insert(url, Cached{m_clock.elapsed(), json});
        }
        callback(true, json, QString());
    });
    return reply;
}
