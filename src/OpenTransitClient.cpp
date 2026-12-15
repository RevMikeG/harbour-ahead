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
    JsonCallback callback)
{
    if (url.isEmpty()) {
        QTimer::singleShot(0, this, [callback]() {
            callback(false, {}, "Invalid transit request");
        });
        return {};
    }

    QNetworkRequest request(url);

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

    auto *reply = m_network.get(request);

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
