#include "RoutePoiController.h"
#include "LocalHttpTransport.h"
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QSharedPointer>
#include <algorithm>

namespace {
constexpr int MaxBytes = 2 * 1024 * 1024;
}

RoutePoiController::RoutePoiController(QObject *parent) : QObject(parent)
{
    LocalHttpTransport::configure(m_network);
}

void RoutePoiController::cancel()
{
    ++m_generation;
    if (m_reply) m_reply->abort();
    m_reply.clear();
    m_busy = false;
    m_results.clear();
    m_section = {};
    m_message.clear();
    emit changed();
}

void RoutePoiController::search(const QVariantList &coordinates, const QString &category, double start)
{
    cancel();
    m_section = RoutePoiSearch::makeSection(coordinates, start);
    const auto body = RoutePoiSearch::body(m_section);
    const auto url = RoutePoiSearch::url(category);
    if (body.isEmpty() || body.size() > MaxBytes || url.isEmpty()) {
        m_message = tr("No usable route section to search.");
        emit changed();
        return;
    }
    const int generation = m_generation;
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    request.setRawHeader("Accept", "application/json");
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    LocalHttpTransport::configure(m_network);
    QNetworkReply *reply = m_network.post(request, body);
    m_reply = reply;
    m_busy = true;
    reply->setReadBufferSize(65536);
    const auto response = QSharedPointer<QByteArray>::create();
    auto consume = [reply, response]() {
        while (reply->bytesAvailable() && response->size() <= MaxBytes) {
            const auto chunk = reply->read(qMin<qint64>(65536, MaxBytes - response->size() + 1));
            if (chunk.isEmpty()) break;
            response->append(chunk);
        }
        if (response->size() > MaxBytes && reply->isRunning()) reply->abort();
    };
    connect(reply, &QNetworkReply::readyRead, reply, consume);
    QTimer::singleShot(30000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, response, consume]() {
        reply->deleteLater();
        if (generation != m_generation) return;
        consume();
        m_reply.clear();
        m_busy = false;
        bool valid = false, limited = false;
        if (reply->error() == QNetworkReply::NoError && response->size() <= MaxBytes &&
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            QJsonParseError error;
            const auto json = QJsonDocument::fromJson(*response, &error);
            if (error.error == QJsonParseError::NoError && json.isObject()) {
                const auto rows = LocalPlaceSearch::parse(json.object(), true, QGeoCoordinate(),
                                                         &valid, RoutePoiSearch::ResultLimit);
                limited = json.object().value("results").toArray().size() >= RoutePoiSearch::ResultLimit;
                QVector<QVariantMap> sorted;
                for (const auto &row : rows) {
                    const auto place = RoutePoiSearch::nearRoute(row.toMap(), m_section);
                    if (!place.isEmpty()) sorted.append(place);
                }
                std::sort(sorted.begin(), sorted.end(), [](const QVariantMap &a, const QVariantMap &b) {
                    const double aa = a.value("routeDistance").toDouble(), bb = b.value("routeDistance").toDouble();
                    if (aa != bb) return aa < bb;
                    return a.value("offRouteDistance").toDouble() < b.value("offRouteDistance").toDouble();
                });
                for (const auto &place : sorted) m_results.append(place);
            }
        }
        if (!valid)
            m_message = tr("Local POI search unavailable. Check Scout Server and downloaded search data.");
        else if (limited)
            m_message = tr("Result limit reached. Some places in this section may not be listed.");
        else if (m_results.isEmpty())
            m_message = tr("No matching places found in this section.");
        emit changed();
    });
    emit changed();
}
