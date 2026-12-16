#include "OpenTransitClient.h"
#include "OpenTransitParser.h"

#include <QNetworkRequest>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QDateTime>
#include <QTimer>
#include <QSet>
#include <QSharedPointer>

namespace {

constexpr int MaxResponseBytes = 2 * 1024 * 1024;
constexpr int TimeoutMs = 8000;
constexpr int MaximumAgeSeconds = 180;
constexpr int MaximumClockSkewSeconds = 30;

struct ResponseState {
    QByteArray bytes;
    QString error;
};

bool validCrs(const QString &crs)
{
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Z]{3}$"));

    return pattern.match(crs).hasMatch();
}

}

OpenTransitClient::OpenTransitClient(QObject *parent)
    : QObject(parent)
{
}

QUrl OpenTransitClient::validatedOrigin(
    const QString &input,
    bool development)
{
    const QUrl url(input.trimmed(), QUrl::StrictMode);

    if (!url.isValid()
        || url.host().isEmpty()
        || !url.userInfo().isEmpty()
        || url.hasQuery()
        || url.hasFragment())
        return {};

    if (!url.path().isEmpty() && url.path() != "/")
        return {};

    if (url.scheme() == "https")
        return url;

    if (development
        && url.scheme() == "http"
        && (url.host() == "127.0.0.1"
            || url.host() == "::1"))
        return url;

    return {};
}

QUrl OpenTransitClient::stationUrl(
    const QUrl &origin,
    const QString &identifier,
    const QString &kind,
    bool development)
{
    QUrl url = validatedOrigin(
        origin.toString(), development);

    const QString id = identifier.trimmed();

    if (url.isEmpty()
        || id.isEmpty()
        || id.size() > 128)
        return {};

    static const QSet<QString> kinds = {
        QStringLiteral("crs"),
        QStringLiteral("atco"),
        QStringLiteral("tiploc"),
        QStringLiteral("area"),
        QStringLiteral("access"),
        QStringLiteral("transitous")
    };

    if (!kind.isEmpty() && !kinds.contains(kind))
        return {};

    url.setPath("/v1/stations/resolve");

    QUrlQuery query;
    query.addQueryItem("identifier", id);

    if (!kind.isEmpty())
        query.addQueryItem("kind", kind);

    url.setQuery(query);

    return url;
}

QUrl OpenTransitClient::boardUrl(
    const QUrl &origin,
    const QString &crs,
    bool arrivals,
    bool development)
{
    QUrl url = validatedOrigin(
        origin.toString(), development);

    if (url.isEmpty() || !validCrs(crs))
        return {};

    url.setPath("/v1/rail/board");

    QUrlQuery query;

    query.addQueryItem("crs", crs);
    query.addQueryItem(
        "direction",
        arrivals ? "arrivals" : "departures");

    url.setQuery(query);

    return url;
}

bool OpenTransitClient::freshBoard(
    const QJsonObject &json)
{
    const auto generated = QDateTime::fromString(
        json.value("generated_at").toString(),
        Qt::ISODate);

    const auto fetched = QDateTime::fromString(
        json.value("fetched_at").toString(),
        Qt::ISODate);

    if (!generated.isValid() || !fetched.isValid())
        return false;

    const auto now = QDateTime::currentDateTimeUtc();

    const qint64 generatedAge = generated.secsTo(now);
    const qint64 fetchedAge = fetched.secsTo(now);

    if (generatedAge < -MaximumClockSkewSeconds
        || fetchedAge < -MaximumClockSkewSeconds)
        return false;

    if (generatedAge > MaximumAgeSeconds
        || fetchedAge > MaximumAgeSeconds)
        return false;

    if (generated.secsTo(fetched)
            < -MaximumClockSkewSeconds)
        return false;

    return true;
}

QPointer<QNetworkReply> OpenTransitClient::request(
    const QUrl &url,
    JsonCallback callback,
    const QByteArray &body)
{
    if (url.isEmpty()) {
        QTimer::singleShot(0, this, [callback]() {
            callback(false, {}, "Invalid transit request");
        });
        return {};
    }

    QNetworkRequest request(url);

    request.setAttribute(
        QNetworkRequest::CookieLoadControlAttribute,
        QNetworkRequest::Manual);

    request.setAttribute(
        QNetworkRequest::CookieSaveControlAttribute,
        QNetworkRequest::Manual);

    if (m_credentialsProvider
        && trustedPrivateOrigin(url)) {

        const auto credentials =
            m_credentialsProvider();

        applyPrivateAuthentication(
            request,
            credentials.first,
            credentials.second);
    }


    request.setRawHeader(
        "Accept", "application/json");

    request.setRawHeader(
        "User-Agent", "Ahead-OpenTransit");

    request.setAttribute(
        QNetworkRequest::CacheLoadControlAttribute,
        QNetworkRequest::AlwaysNetwork);

#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::ManualRedirectPolicy);
#else
    request.setAttribute(
        QNetworkRequest::FollowRedirectsAttribute,
        false);
#endif

    QNetworkReply *reply = nullptr;

    if (body.isNull()) {
        reply = m_network.get(request);
    } else {
        request.setHeader(
            QNetworkRequest::ContentTypeHeader,
            QStringLiteral("application/json"));

        reply = m_network.post(request, body);
    }

    reply->setReadBufferSize(64 * 1024);

    const auto state =
        QSharedPointer<ResponseState>::create();

    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);

    connect(timer, &QTimer::timeout,
            reply, [reply, state]() {
        state->error = "Transit request timed out";
        reply->abort();
    });

    auto consume = [reply, state]() {
        if (!state->error.isEmpty())
            return;

        while (reply->bytesAvailable() > 0) {
            const qint64 remaining =
                MaxResponseBytes - state->bytes.size();

            const auto chunk = reply->read(
                qMin<qint64>(65536, remaining + 1));

            if (chunk.isEmpty())
                break;

            if (chunk.size() > remaining) {
                state->error =
                    "Transit response exceeds size limit";

                if (!reply->isFinished())
                    reply->abort();

                return;
            }

            state->bytes.append(chunk);
        }
    };

    connect(reply, &QNetworkReply::readyRead,
            this, consume);

    connect(reply, &QNetworkReply::finished,
            this, [reply, timer, state, consume,
                   callback]() {
        timer->stop();
        consume();

        const int status = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        QString error = state->error;
        QJsonObject result;

        if (error.isEmpty()) {
            if (reply->error()
                    != QNetworkReply::NoError) {
                error = "Transit network request failed";
            } else if (status != 200) {
                error = QString(
                    "Transit HTTP error %1").arg(status);
            } else {
                QJsonParseError parseError;

                const auto document =
                    QJsonDocument::fromJson(
                        state->bytes, &parseError);

                if (parseError.error
                        != QJsonParseError::NoError
                    || !document.isObject()) {
                    error = "Invalid transit JSON";
                } else {
                    result = document.object();
                }
            }
        }

        reply->deleteLater();

        callback(error.isEmpty(), result, error);
    });

    timer->start(TimeoutMs);

    return reply;
}

QPointer<QNetworkReply> OpenTransitClient::resolveStation(
    const QUrl &origin,
    const QString &identifier,
    const QString &kind,
    Callback callback,
    bool development)
{
    return request(
        stationUrl(
            origin, identifier, kind, development),
        [callback](bool ok,
                   const QJsonObject &json,
                   const QString &error) {
            if (!ok) {
                callback(false, {}, error);
                return;
            }

            const QString crs =
                OpenTransitParser::parseStationResolution(
                    json);

            if (crs.isEmpty()) {
                callback(false, {},
                         "No verified railway station");
                return;
            }

            QVariantMap result;
            result["crs"] = crs;

            callback(true, result, QString());
        });
}

QPointer<QNetworkReply> OpenTransitClient::fetchBoard(
    const QUrl &origin,
    const QString &crs,
    bool arrivals,
    Callback callback,
    bool development)
{
    const QUrl url = boardUrl(
        origin, crs, arrivals, development);

    const bool allowSynthetic =
        development && url.scheme() == "http";

    return request(
        url,
        [callback, crs, arrivals, allowSynthetic](
            bool ok,
            const QJsonObject &json,
            const QString &error) {
            if (!ok) {
                callback(false, {}, error);
                return;
            }

            const auto board =
                OpenTransitParser::parseRailBoard(
                    json, crs, arrivals, allowSynthetic);

            if (board.isEmpty()) {
                callback(false, {},
                         "Invalid railway board");
                return;
            }

            if (!json.value("synthetic").toBool()
                && !OpenTransitClient::freshBoard(json)) {
                callback(false, {},
                         "Railway information is stale");
                return;
            }

            callback(true, board, QString());
        });
}

QUrl OpenTransitClient::enrichmentUrl(
    const QUrl &origin,
    bool development)
{
    QUrl url = validatedOrigin(
        origin.toString(), development);

    if (url.isEmpty())
        return {};

    url.setPath("/v1/rail/enrich");

    return url;
}

QPointer<QNetworkReply> OpenTransitClient::enrichBoard(
    const QUrl &origin,
    const QString &stopId,
    bool arrivals,
    const QJsonArray &services,
    Callback callback,
    bool development)
{
    const QUrl url = enrichmentUrl(
        origin, development);

    const QString direction = arrivals
        ? QStringLiteral("arrivals")
        : QStringLiteral("departures");

    if (url.isEmpty()
        || stopId.size() > 128
        || !stopId.startsWith(
            QStringLiteral("gb-national-rail_"))
        || services.size() > 100) {

        QTimer::singleShot(0, this, [callback]() {
            callback(false, {},
                     "Invalid railway enrichment request");
        });

        return {};
    }

    QJsonObject payload{
        {"stop_id", stopId},
        {"direction", direction},
        {"services", services}
    };

    const QByteArray body =
        QJsonDocument(payload).toJson(
            QJsonDocument::Compact);

    if (body.size() > 512 * 1024) {
        QTimer::singleShot(0, this, [callback]() {
            callback(false, {},
                     "Railway enrichment request too large");
        });

        return {};
    }

    const bool allowSynthetic =
        development && url.scheme() == "http";

    return request(
        url,
        [callback, allowSynthetic, direction](
            bool ok,
            const QJsonObject &json,
            const QString &error) {

            if (!ok) {
                callback(false, {}, error);
                return;
            }

            auto reject = [&callback]() {
                callback(false, {},
                         "Invalid railway enrichment response");
            };

            if (json.value("schema_version").toInt() != 1
                || json.value("provider").toString() != "darwin"
                || !json.value("synthetic").isBool()
                || !json.value("updates").isArray()) {
                reject();
                return;
            }

            const bool synthetic =
                json.value("synthetic").toBool();

            if (synthetic && !allowSynthetic) {
                reject();
                return;
            }

            if (json.value("status").toString() != "ok") {
                callback(false, {},
                         "Railway enrichment unavailable");
                return;
            }

            const QString crs =
                json.value("station_crs").toString();

            if (!validCrs(crs)) {
                reject();
                return;
            }

            const auto updates =
                json.value("updates").toArray();

            if (updates.size() > 100) {
                reject();
                return;
            }

            QSet<QString> tripIds;
            QSet<QString> serviceIds;

            const QSet<QString> statuses = {
                QStringLiteral("on_time"),
                QStringLiteral("delayed"),
                QStringLiteral("cancelled"),
                QStringLiteral("departed")
            };

            auto validTimestamp = [](const QJsonValue &value) {
                static const QRegularExpression zone(
                    QStringLiteral("(Z|[+-][0-9]{2}:[0-9]{2})$"));

                return value.isString()
                    && zone.match(value.toString()).hasMatch()
                    && QDateTime::fromString(
                        value.toString(), Qt::ISODate).isValid();
            };

            for (const auto &entry : updates) {
                if (!entry.isObject()) {
                    reject();
                    return;
                }

                const auto update = entry.toObject();

                const QString tripId =
                    update.value("trip_id").toString();

                if (tripId.isEmpty()
                    || tripId.size() > 1024
                    || tripIds.contains(tripId)
                    || update.value("station_crs").toString() != crs
                    || update.value("direction").toString() != direction
                    || !validTimestamp(update.value("scheduled_time"))
                    || !update.value("enrichment").isObject()) {

                    reject();
                    return;
                }

                tripIds.insert(tripId);

                const auto live =
                    update.value("enrichment").toObject();

                const QString serviceId =
                    live.value("service_id").toString();

                const QString status =
                    live.value("status").toString();

                if (live.value("provider").toString() != "darwin"
                    || serviceId.isEmpty()
                    || serviceId.size() > 1024
                    || serviceIds.contains(serviceId)
                    || !statuses.contains(status)
                    || !live.value("realtime").toBool(false)
                    || !live.value("synthetic").isBool()
                    || live.value("synthetic").toBool() != synthetic
                    || live.value("match_method").toString()
                        != "verified_uid_exact_schedule"
                    || live.value("attribution").toString().trimmed().isEmpty()) {

                    reject();
                    return;
                }

                serviceIds.insert(serviceId);

                for (const QString &key : {
                        QStringLiteral("expected_time"),
                        QStringLiteral("actual_time")}) {

                    const auto value = live.value(key);

                    if (!value.isUndefined()
                        && !value.isNull()
                        && !validTimestamp(value)) {

                        reject();
                        return;
                    }
                }

                if ((status == "on_time" || status == "delayed")
                    && !validTimestamp(live.value("expected_time"))) {
                    reject();
                    return;
                }

                if (status == "departed"
                    && !validTimestamp(live.value("actual_time"))) {
                    reject();
                    return;
                }

                for (const QString &key : {
                        QStringLiteral("platform"),
                        QStringLiteral("delay_reason"),
                        QStringLiteral("cancellation_reason")}) {

                    const auto value = live.value(key);

                    if (!value.isUndefined()
                        && !value.isNull()
                        && !value.isString()) {

                        reject();
                        return;
                    }
                }

                if (!validTimestamp(live.value("generated_at"))
                    || !validTimestamp(live.value("fetched_at"))) {
                    reject();
                    return;
                }

                if (!synthetic
                    && !OpenTransitClient::freshBoard(live)) {
                    reject();
                    return;
                }
            }

            callback(true, json.toVariantMap(), QString());

        }, body);
}

QUrl OpenTransitClient::liveBoardUrl(
    const QUrl &origin,
    const QString &crs,
    bool arrivals,
    bool development)
{
    QUrl url = boardUrl(
        origin,
        crs,
        arrivals,
        development);

    if (url.isEmpty())
        return {};

    url.setPath("/v1/rail/live-board");

    return url;
}

QPointer<QNetworkReply> OpenTransitClient::fetchLiveBoard(
    const QUrl &origin,
    const QString &crs,
    bool arrivals,
    Callback callback,
    bool development)
{
    return request(
        liveBoardUrl(
            origin,
            crs,
            arrivals,
            development),
        [callback, crs, arrivals](
            bool ok,
            const QJsonObject &json,
            const QString &error) {

            if (!ok) {
                callback(false, {}, error);
                return;
            }

            const auto board =
                OpenTransitParser::parseLiveRailBoard(
                    json,
                    crs,
                    arrivals);

            if (board.isEmpty()) {
                callback(
                    false, {},
                    "Invalid live railway board");
                return;
            }

            if (!OpenTransitClient::freshBoard(json)) {
                callback(
                    false, {},
                    "Live railway information is stale");
                return;
            }

            callback(true, board, QString());
        });
}


void OpenTransitClient::setCredentialsProvider(
    CredentialsProvider provider)
{
    m_credentialsProvider = provider;
}


bool OpenTransitClient::trustedPrivateOrigin(
    const QUrl &url)
{
    return url.isValid()
        && url.scheme() == QStringLiteral("https")
        && url.host() == QStringLiteral("traffic.thegreens.uk")
        && url.port(443) == 443
        && url.userInfo().isEmpty()
        && !url.hasFragment();
}


bool OpenTransitClient::applyPrivateAuthentication(
    QNetworkRequest &request,
    const QString &clientId,
    const QString &clientSecret)
{
    if (!trustedPrivateOrigin(request.url())
        || clientId.isEmpty()
        || clientSecret.isEmpty()
        || clientId.size() > 1024
        || clientSecret.size() > 1024)
        return false;

    auto valid = [](const QString &value) {

        for (const auto character : value) {
            if (character.unicode() < 33
                || character.unicode() > 126)
                return false;
        }

        return true;
    };

    if (!valid(clientId) || !valid(clientSecret))
        return false;

    request.setRawHeader(
        "CF-Access-Client-Id",
        clientId.toUtf8());

    request.setRawHeader(
        "CF-Access-Client-Secret",
        clientSecret.toUtf8());

    return true;
}

// Experimental TRUST-based railway journey information.

#include <QDate>
#include <QRegularExpression>
#include <QUrlQuery>

namespace {

bool validRailwayDate(const QString &value)
{
    const QDate date = QDate::fromString(
        value, Qt::ISODate);

    return date.isValid()
        && date.toString(Qt::ISODate) == value;
}

bool validRailwayIdentity(
    const QString &value,
    bool fullIdentity)
{
    const QRegularExpression expression(
        fullIdentity
            ? QStringLiteral("^[A-Z0-9]{10}$")
            : QStringLiteral("^[A-Z0-9]{4,10}$"));

    return expression.match(value).hasMatch();
}

bool validRailwaySchema(const QJsonObject &json)
{
    return json.value(
        QStringLiteral("schema_version")).toDouble() == 1
        && json.value(
            QStringLiteral("experimental")).isBool()
        && json.value(
            QStringLiteral("experimental")).toBool();
}

}

QUrl OpenTransitClient::railwaySearchUrl(
    const QUrl &origin,
    const QString &query,
    const QString &operatingDate,
    bool development)
{
    QUrl url = validatedOrigin(
        origin.toString(), development);

    const QString normalised =
        query.trimmed().toUpper();

    if (url.isEmpty()
        || (!development && !trustedPrivateOrigin(url))
        || !validRailwayIdentity(normalised, false)
        || !validRailwayDate(operatingDate)) {
        return QUrl();
    }

    url.setPath(
        QStringLiteral("/v1/rail/search"));

    QUrlQuery parameters;

    parameters.addQueryItem(
        QStringLiteral("query"), normalised);

    parameters.addQueryItem(
        QStringLiteral("operating_date"),
        operatingDate);

    parameters.addQueryItem(
        QStringLiteral("limit"),
        QStringLiteral("25"));

    url.setQuery(parameters);

    return url;
}

QUrl OpenTransitClient::railwayJourneyUrl(
    const QUrl &origin,
    const QString &trainId,
    const QString &operatingDate,
    bool development)
{
    QUrl url = validatedOrigin(
        origin.toString(), development);

    const QString normalised =
        trainId.trimmed().toUpper();

    if (url.isEmpty()
        || (!development && !trustedPrivateOrigin(url))
        || !(validRailwayIdentity(normalised, true)
            || (normalised.size() == 6 && validRailwayIdentity(normalised, false)))
        || !validRailwayDate(operatingDate)) {
        return QUrl();
    }

    url.setPath(
        QStringLiteral("/v1/rail/journey/")
        + normalised);

    QUrlQuery parameters;
    if (normalised.size() == 6)
        parameters.addQueryItem("timetable_only", "true");

    parameters.addQueryItem(
        QStringLiteral("operating_date"),
        operatingDate);

    url.setQuery(parameters);

    return url;
}

QPointer<QNetworkReply>
OpenTransitClient::searchRailwayTrains(
    const QUrl &origin,
    const QString &query,
    const QString &operatingDate,
    Callback callback,
    bool development)
{
    const QString normalised =
        query.trimmed().toUpper();

    const QUrl url = railwaySearchUrl(
        origin, normalised,
        operatingDate, development);

    if (url.isEmpty()) {
        callback(false, QVariantMap(),
                 tr("Invalid railway search"));
        return QPointer<QNetworkReply>();
    }

    return request(
        url,
        [callback, normalised, operatingDate](
            bool ok,
            const QJsonObject &json,
            const QString &error)
        {
            if (!ok) {
                callback(false, QVariantMap(), error);
                return;
            }

            if (!validRailwaySchema(json)
                || json.value("query").toString()
                    != normalised
                || json.value("operating_date").toString()
                    != operatingDate
                || !json.value("results").isArray()) {

                callback(false, QVariantMap(),
                    tr("Invalid railway search response"));
                return;
            }

            const QJsonArray results =
                json.value("results").toArray();

            if (results.size() > 25) {
                callback(false, QVariantMap(),
                    tr("Too many railway search results"));
                return;
            }

            for (const QJsonValue &value : results) {

                const QJsonObject train =
                    value.toObject();

                if (!value.isObject()
                    || !validRailwayIdentity(
                        train.value("train_id").toString(),
                        true)
                    || train.value("operating_date").toString()
                        != operatingDate) {

                    callback(false, QVariantMap(),
                        tr("Invalid railway search result"));
                    return;
                }
            }

            callback(true, json.toVariantMap(), QString());
        });
}

QPointer<QNetworkReply>
OpenTransitClient::fetchRailwayJourney(
    const QUrl &origin,
    const QString &trainId,
    const QString &operatingDate,
    Callback callback,
    bool development)
{
    const QString normalised =
        trainId.trimmed().toUpper();

    const QUrl url = railwayJourneyUrl(
        origin, normalised,
        operatingDate, development);

    if (url.isEmpty()) {

        callback(false, QVariantMap(),
                 tr("Invalid railway journey"));

        return QPointer<QNetworkReply>();
    }

    return request(
        url,
        [callback, normalised, operatingDate](
            bool ok,
            const QJsonObject &json,
            const QString &error)
        {
            if (!ok) {
                callback(false, QVariantMap(), error);
                return;
            }

            if (!validRailwaySchema(json)
                || json.value("status").toString()
                    != (normalised.size() == 6 ? QStringLiteral("timetable_only")
                                              : QStringLiteral("journey_candidate"))
                || json.value(normalised.size() == 6 ? "train_uid" : "train_id").toString()
                    != normalised
                || (normalised.size() == 6 && !json.value("train_id").isUndefined()
                    && !json.value("train_id").isNull())
                || json.value("operating_date").toString()
                    != operatingDate
                || !json.value("timing_points").isArray()) {

                callback(false, QVariantMap(),
                    tr("Invalid railway journey response"));
                return;
            }

            const QJsonArray points =
                json.value("timing_points").toArray();

            if (points.isEmpty() || points.size() > 2000) {

                callback(false, QVariantMap(),
                    tr("Invalid railway timing points"));
                return;
            }

            for (const QJsonValue &value : points) {

                if (!value.isObject()
                    || value.toObject()
                        .value("tiploc").toString().isEmpty()) {

                    callback(false, QVariantMap(),
                        tr("Invalid railway timing point"));
                    return;
                }
            }

            callback(true, json.toVariantMap(), QString());
        });
}

QUrl OpenTransitClient::liveServiceUrl(const QUrl &origin, const QString &crs,
    bool arrivals, const QString &serviceId, const QString &scheduledTime,
    bool development)
{
    QUrl url = liveBoardUrl(origin, crs, arrivals, development);
    if (url.isEmpty() || serviceId.isEmpty() || serviceId.size() > 256
        || scheduledTime.size() > 64
        || !QDateTime::fromString(scheduledTime, Qt::ISODate).isValid())
        return {};
    // IDs are opaque data, not URL paths.
    QUrlQuery query(url);
    query.addQueryItem("service_id", QString::fromLatin1(QUrl::toPercentEncoding(serviceId)));
    query.addQueryItem("scheduled_time", QString::fromLatin1(QUrl::toPercentEncoding(scheduledTime)));
    url.setQuery(query);
    return url;
}

QPointer<QNetworkReply> OpenTransitClient::fetchLiveService(const QUrl &origin,
    const QString &crs, bool arrivals, const QString &serviceId,
    const QString &scheduledTime, Callback callback, bool development)
{
    const QUrl url = liveServiceUrl(origin, crs, arrivals, serviceId, scheduledTime, development);
    if (url.isEmpty()) {
        callback(false, {}, tr("Invalid railway service identity"));
        return {};
    }
    return request(url, [callback, crs, arrivals, serviceId, scheduledTime](
        bool ok, const QJsonObject &json, const QString &error) {
        if (!ok) {
            callback(false, {}, error);
            return;
        }
        const auto board = OpenTransitParser::parseLiveRailBoard(json, crs, arrivals);
        const auto services = board.value("services").toList();
        if (board.isEmpty() || !freshBoard(json) || services.size() != 1
            || services.first().toMap().value("service_id").toString() != serviceId
            || services.first().toMap().value("scheduled_time").toString() != scheduledTime) {
            callback(false, {}, tr("Invalid or expired railway service details"));
            return;
        }
        callback(true, board, QString());
    });
}
