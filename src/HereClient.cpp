#include "HereClient.h"
#include "AppSettings.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include "LocalRouteTransport.h"
#include "LocalHttpTransport.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QSharedPointer>
#include <QTimer>

HereClient::HereClient(QObject *parent)
    : QObject(parent)
{
}

QPointer<QNetworkReply> HereClient::get(const QUrl &url, const QString &fixture, Callback cb)
{
    return send(url, QByteArray(), false, fixture, cb);
}

QPointer<QNetworkReply> HereClient::post(const QUrl &url, const QByteArray &json, const QString &fixture, Callback cb)
{
    return send(url, json, true, fixture, cb);
}

QPointer<QNetworkReply> HereClient::send(const QUrl &url, const QByteArray &body, bool post,
                                         const QString &fixture, Callback cb)
{
    if (fixtureMode()) {
        const QString path = m_fixtureDir + QLatin1Char('/') + fixture + QStringLiteral(".json");
        QTimer::singleShot(350, this, [path, cb]() {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) {
                cb(false, QJsonObject(), QStringLiteral("Missing fixture %1").arg(path));
                return;
            }
            cb(true, QJsonDocument::fromJson(f.readAll()).object(), QString());
        });
        return QPointer<QNetworkReply>();
    }

    if (url.host() == QLatin1String("127.0.0.1")) {
        if (post || !LocalRouteTransport::trustedUrl(url)) {
            QTimer::singleShot(0, this, [cb]() {
                cb(false, {}, QCoreApplication::translate("HereClient", "Invalid local routing request"));
            });
            return {};
        }
        return sendLocalRoute(url, cb);
    }

    // Third-party routing URLs carry the trip's coordinates: log the host only.
    if (url.host().endsWith(QLatin1String("hereapi.com")) && url.host()!=QLatin1String("data.traffic.hereapi.com"))
        qInfo("HERE %s %s", post ? "POST" : "GET", qPrintable(HereUrls::redact(url.toString())));
    else
        qInfo("GET %s", qPrintable(url.host()));
    if (m_usageSettings) m_usageSettings->countApiRequest(url);
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", QByteArray("harbour-ahead/") + QCoreApplication::applicationVersion().toUtf8()
                     + " (Sailfish OS)");
    if (post)
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = post ? m_nam.post(req, body) : m_nam.get(req);

    QTimer *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(20000);

    connect(reply, &QNetworkReply::finished, this, [reply, cb, url]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        if (url.host() == QLatin1String("api.tomtom.com"))
            qInfo("TomTom response: HTTP %d, network error %d", status, int(reply->error()));
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            cb(false, json, QCoreApplication::translate("HereClient", "Request timed out"));
            return;
        }
        if (status == 0 && reply->error() != QNetworkReply::NoError) {
            cb(false, json, QCoreApplication::translate("HereClient", "No connection"));
            return;
        }
        if (url.host() == QLatin1String("api.tomtom.com") && (reply->error() != QNetworkReply::NoError || status >= 400)) {
            cb(false, json, QCoreApplication::translate("HereClient", "TomTom request failed (HTTP %1). Check your key and service access.").arg(status));
            return;
        }
        if (status == 401 || status == 403) {
            cb(false, json, QCoreApplication::translate("HereClient",
                "HERE rejected the API key. Check it in Settings and that it has access to this service."));
            return;
        }
        if (status == 429) {
            cb(false, json, QCoreApplication::translate("HereClient", "HERE rate limit reached. Try again shortly."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status >= 400) {
            QString msg = ItineraryParser::errorMessage(json);
            if (msg.isEmpty())
                msg = status == 0 ? QCoreApplication::translate("HereClient", "No connection")
                                  : HereUrls::redact(reply->errorString());
            qWarning("HERE error %d: %s", status, qPrintable(HereUrls::redact(msg)));
            cb(false, json, msg);
            return;
        }
        cb(true, json, QString());
    });
    return reply;
}


// Keep local route calculations independent from online network availability,
// proxy settings, credentials and HTTP redirects. Never fall back online.
QPointer<QNetworkReply> HereClient::sendLocalRoute(const QUrl &url, Callback cb)
{
    LocalHttpTransport::configure(m_localRouting);
    auto req = LocalRouteTransport::request(url);
    req.setRawHeader("User-Agent", QByteArray("harbour-ahead/") +
        QCoreApplication::applicationVersion().toUtf8() + " (Sailfish OS)");
    auto *reply = m_localRouting.get(req);
    reply->setReadBufferSize(64 * 1024);
    struct State {
        QByteArray bytes;
        bool tooLarge = false;
        bool timedOut = false;
    };
    auto state = QSharedPointer<State>::create();
    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, [reply, state]() {
        state->timedOut = true;
        reply->abort();
    });
    const auto consume = [reply, state]() {
        while (!state->tooLarge && reply->bytesAvailable() > 0) {
            const qint64 remaining = LocalRouteTransport::MaxResponseBytes - state->bytes.size();
            const auto chunk = reply->read(qMin<qint64>(65536, remaining + 1));
            if (chunk.isEmpty()) break;
            if (chunk.size() > remaining) {
                state->tooLarge = true;
                if (!reply->isFinished()) reply->abort();
                return;
            }
            state->bytes.append(chunk);
        }
    };
    connect(reply, &QNetworkReply::readyRead, this, consume);
    connect(reply, &QNetworkReply::finished, this, [reply, state, timer, consume, cb]() {
        timer->stop();
        consume();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QJsonObject result;
        QString error;
        if (state->tooLarge)
            error = QCoreApplication::translate("HereClient", "Local route response is too large.");
        else if (state->timedOut)
            error = QCoreApplication::translate("HereClient", "Local route calculation timed out. Try again.");
        else if (reply->error() == QNetworkReply::OperationCanceledError)
            error = QCoreApplication::translate("HereClient", "Request cancelled");
        else if (status == 0 || reply->error() != QNetworkReply::NoError || status != 200)
            error = QCoreApplication::translate("HereClient", "Local Valhalla request failed. Check OSM Scout Server and downloaded routing data.");
        else if (!LocalRouteTransport::parseResponse(status, state->bytes, result))
            error = QCoreApplication::translate("HereClient", "Invalid local routing response.");
        reply->deleteLater();
        cb(error.isEmpty(), result, error);
    });
    timer->start(LocalRouteTransport::TimeoutMs);
    return reply;
}
