#include "SearchController.h"
#include "AppSettings.h"
#include "HereClient.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include "LocalPlaceSearch.h"
#include "LocalMapPoi.h"
#include "LocalHttpTransport.h"
#include <QSharedPointer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QJsonObject>
#include <QRegularExpression>
#include <QCryptographicHash>

SearchController::SearchController(AppSettings *settings, HereClient *client, QObject *parent)
    : QObject(parent), m_settings(settings), m_client(client)
{
    m_searchCacheClock.start();
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(300);
    connect(&m_debounce, &QTimer::timeout, this, [this]() { run(false); });
    m_localNetwork.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    connect(m_settings, &AppSettings::searchProviderChanged, this, &SearchController::searchProviderChanged);
    connect(m_settings, &AppSettings::disabledMapPoiGroupsChanged, this, &SearchController::cancelMapPois);
    connect(m_settings, &AppSettings::mapProviderChanged, this, [this]() {
        cancelMapPois();
        if (m_settings->searchProvider() == "auto") searchProviderChanged();
    });
}

bool SearchController::localSearch() const
{
    return !m_client->fixtureMode() && (m_settings->searchProvider() == "local" ||
            (m_settings->searchProvider() == "auto" && m_settings->mapProvider() == "local"));
}

void SearchController::setCenter(double lat, double lng)
{
    const QGeoCoordinate center(lat, lng);
    if (!center.isValid()) return;
    m_lat = lat;
    m_lng = lng;
    m_localCenter = center;
}

void SearchController::searchProviderChanged()
{
    m_debounce.stop();
    invalidateSearch();
    m_nearbyType.clear();
    m_results.clear();
    m_error.clear();
    clearCurrentRoad();
    // Do not replay an offline query against an online provider on a
    // settings change. The next explicit search starts a fresh request.
    if (!m_query.isEmpty()) {
        m_query.clear();
        emit queryChanged();
    }
    emit resultsChanged();
    emit localSearchChanged();
}

void SearchController::invalidateSearch()
{
    ++m_generation; // abort may synchronously deliver finished
    if (m_reply) m_reply->abort();
    m_reply.clear();
    setBusy(false);
}

void SearchController::setCountryScope(const QString &value)
{
    const QString code = value == QLatin1String("auto") || value == QLatin1String("all")
            ? value : value.trimmed().toUpper();
    if (code != QLatin1String("auto") && code != QLatin1String("all")
            && !QRegularExpression(QStringLiteral("^[A-Z]{3}$")).match(code).hasMatch()) return;
    if (code == m_countryScope) return;
    m_countryScope = code;
    if (localSearch()) {
        emit countryScopeChanged();
        return;
    }
    invalidateSearch();
    m_results.clear();
    m_error.clear();
    emit countryScopeChanged();
    emit resultsChanged();
    if (!localSearch() && m_query.trimmed().size() >= 3) m_debounce.start(300);
}

void SearchController::refreshSearchCountry()
{
    if (m_client->fixtureMode()) return;
    const auto saved = m_settings->lastLocation();
    if (!saved.contains(QStringLiteral("lat")) || !saved.contains(QStringLiteral("lng"))) return;
    const QGeoCoordinate pos(saved.value(QStringLiteral("lat")).toDouble(),
                             saved.value(QStringLiteral("lng")).toDouble());
    if (!pos.isValid()) return;
    setCenter(pos.latitude(), pos.longitude());
    if (localSearch() || !m_settings->hasHereKey()) return;
    if (m_countryPending) return;
    if (m_countryTimer.isValid() && m_countryTimer.elapsed() < 30000) return;
    if (m_countryRequested.isValid() && m_countryRequested.distanceTo(pos) < 1000
            && !m_detectedCountry.isEmpty() && m_countryTimer.elapsed() < 600000) return;
    m_countryRequested = pos;
    m_countryTimer.start();
    m_countryPending = true;
    const auto url = HereUrls::revgeocode(m_settings->hereApiKey(),
                                         {pos.latitude(), pos.longitude()}, m_settings->lang());
    m_client->get(url, QStringLiteral("revgeocode"), [this](bool ok, const QJsonObject &json, const QString &) {
        m_countryPending = false;
        if (!ok || localSearch()) return;
        const auto items = json.value(QStringLiteral("items")).toArray();
        if (items.isEmpty()) return;
        const QString code = items.first().toObject().value(QStringLiteral("address")).toObject()
                .value(QStringLiteral("countryCode")).toString().toUpper();
        if (!QRegularExpression(QStringLiteral("^[A-Z]{3}$")).match(code).hasMatch()
                || code == m_detectedCountry) return;
        m_detectedCountry = code;
        emit countryScopeChanged();
        if (m_countryScope != QLatin1String("auto")) return;
        invalidateSearch();
        m_results.clear();
        m_error.clear();
        emit resultsChanged();
        if (m_query.trimmed().size() >= 3) m_debounce.start(300);
    });
}

void SearchController::setQuery(const QString &q)
{
    if (q == m_query) return;
    m_query = q;
    m_nearbyType.clear();
    emit queryChanged();
    invalidateSearch();
    m_results.clear();
    m_error.clear();
    emit resultsChanged();
    if (m_query.trimmed().size() < 3) {
        m_debounce.stop();
        return;
    }
    m_debounce.start(localSearch() ? 650 : 300);
}

void SearchController::submit()
{
    m_debounce.stop();
    invalidateSearch();
    if (m_query.trimmed().isEmpty())
        return;
    run(true);
}

void SearchController::run(bool discover)
{
    if (localSearch()) {
        runLocal(discover);
        return;
    }
    if (!m_client->fixtureMode() && !m_settings->hasHereKey()) {
        m_results.clear();
        m_error = tr("Add your HERE API key in Settings to search.");
        emit resultsChanged();
        return;
    }
    const int gen = m_generation;
    const QString country = m_countryScope == QLatin1String("auto")
            ? m_detectedCountry : m_countryScope == QLatin1String("all") ? QString() : m_countryScope;
    const HereUrls::LatLng at{m_lat, m_lng};
    const QUrl url = discover
            ? HereUrls::discover(m_settings->hereApiKey(), m_query, at, m_settings->lang(), 20, country)
            : HereUrls::autosuggest(m_settings->hereApiKey(), m_query, at, m_settings->lang(), 8, country);
    const QString fixture = discover ? QStringLiteral("discover") : QStringLiteral("autosuggest");
    // Only exact requests are reusable, including country, location, language,
    // endpoint and key. Keep no plaintext key or query in the cache index.
    const QByteArray cacheKey = QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256);
    const qint64 now = m_searchCacheClock.elapsed();
    for (auto it = m_searchCache.begin(); it != m_searchCache.end();) {
        if (now - it.value().savedMs >= 60000) it = m_searchCache.erase(it);
        else ++it;
    }
    if (!m_client->fixtureMode() && m_searchCache.contains(cacheKey)) {
        m_results = m_searchCache.value(cacheKey).results;
        m_error.clear();
        setBusy(false);
        emit resultsChanged();
        return;
    }

    setBusy(true);
    m_reply = m_client->get(url, fixture, [this, gen, cacheKey](bool ok, const QJsonObject &json, const QString &err) {
        if (gen != m_generation)
            return;
        setBusy(false);
        if (!ok) {
            m_results.clear();
            m_error = err;
        } else {
            m_results = ItineraryParser::parsePlaces(json);
            m_error.clear();
            if (!m_client->fixtureMode() && !m_results.isEmpty()) {
                if (m_searchCache.size() >= 24) {
                    auto oldest = m_searchCache.begin();
                    for (auto it = m_searchCache.begin(); it != m_searchCache.end(); ++it)
                        if (it.value().savedMs < oldest.value().savedMs) oldest = it;
                    m_searchCache.erase(oldest);
                }
                m_searchCache.insert(cacheKey, SearchCacheEntry{m_results, m_searchCacheClock.elapsed()});
            }
        }
        emit resultsChanged();
    });
}

void SearchController::searchNearby(const QString &type, const QString &label, double lat, double lng)
{
    if (!localSearch() || !LocalPlaceSearch::supportedCategory(type)) return;
    m_debounce.stop();
    invalidateSearch();
    // Set the category before notifying the bound text field.
    m_nearbyType = type;
    refreshSearchCountry();
    const QGeoCoordinate mapCenter(lat, lng);
    m_nearbyCenter = mapCenter.isValid() ? mapCenter : m_localCenter;
    m_query = label;
    emit queryChanged();
    m_results.clear();
    m_error.clear();
    emit resultsChanged();
    runLocal(true);
}

void SearchController::runLocal(bool discover)
{
    const int generation = m_generation;
    const bool nearby = !m_nearbyType.isEmpty();
    const QGeoCoordinate center = nearby ? m_nearbyCenter : m_localCenter;
    const int limit = discover ? 20 : 8;
    const QUrl townUrl = nearby ? QUrl() : LocalPlaceSearch::townPoiUrl(m_query, limit);
    const bool townSearch = !townUrl.isEmpty();
    const QUrl url = nearby ? LocalPlaceSearch::nearbyUrl(m_nearbyType, center)
                            : townSearch ? townUrl : LocalPlaceSearch::textUrl(m_query, limit, center);
    if (url.isEmpty()) {
        m_results.clear();
        m_error = nearby ? tr("Move the map to the area you want to search, or obtain a GPS fix.")
                         : tr("Enter a search term of up to 256 characters.");
        emit resultsChanged();
        return;
    }
    QNetworkRequest request(url);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setRawHeader("Accept", "application/json");
    LocalHttpTransport::configure(m_localNetwork);
    QNetworkReply *reply = m_localNetwork.get(request);
    m_reply = reply;
    setBusy(true);
    QTimer::singleShot(15000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 total) {
        if (received > 2*1024*1024 || total > 2*1024*1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, center, nearby, townSearch]() {
        reply->deleteLater();
        if (generation != m_generation || !localSearch()) return;
        m_reply.clear();
        setBusy(false);
        m_results.clear();
        m_error.clear();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            m_error = tr("Local search unavailable. Start OSM Scout Server and check downloaded search data.");
        } else {
            const QByteArray body = reply->readAll();
            QJsonParseError error;
            const auto json = body.size() <= 2*1024*1024 ? QJsonDocument::fromJson(body, &error) : QJsonDocument();
            bool valid = false;
            if (json.isObject() && error.error == QJsonParseError::NoError)
                m_results = townSearch ? LocalPlaceSearch::parseTownPois(json.object(), center, &valid)
                                      : LocalPlaceSearch::parse(json.object(), nearby, center, &valid);
            if (!valid) m_error = tr("Invalid response from local search.");
            else if (m_results.isEmpty())
                m_error = townSearch ? tr("No matching POIs around that town. Check the name, country and downloaded search data.")
                                     : tr("No matches in downloaded search data.");
        }
        emit resultsChanged();
    });
}

void SearchController::cancelMapPois()
{
    ++m_mapPoiGeneration;
    const auto replies = m_mapPoiReplies;
    m_mapPoiReplies.clear();
    for (const auto &reply : replies)
        if (reply && reply->isRunning()) reply->abort();
}

void SearchController::requestMapPois(double lat, double lng, double zoom,
                                      double metresPerPixel, int requestId)
{
    cancelMapPois();
    const QGeoCoordinate center(lat, lng);
    if (m_client->fixtureMode() || m_settings->mapProvider() != "local" ||
            !center.isValid() || !std::isfinite(zoom) || zoom < 15 || zoom > 22 ||
            m_settings->mapLabels() == "minimal") return;
    const QStringList disabled = m_settings->disabledMapPoiGroups();
    if (disabled == LocalPoiGroups::ids()) return;
    // Use the renderer's Qt-pixel scale. A bounded hit radius avoids
    // searching an arbitrary large area on a zoomed-out map.
    const double fallback = 40075016.686 * std::cos(lat * LocalMapPoi::Pi / 180.0)
            / (512.0 * std::pow(2.0, zoom));
    const double scale = std::isfinite(metresPerPixel) && metresPerPixel > 0
            ? metresPerPixel : fallback;
    const double radius = qBound(2.0, 26.0 * scale, 70.0);
    const auto tiles = LocalMapPoi::tiles(center, radius);
    if (tiles.isEmpty()) return;
    struct Batch { int pending = 0; bool failed = false; QVariantList places; };
    const auto batch = QSharedPointer<Batch>::create();
    batch->pending = tiles.size();
    const int generation = m_mapPoiGeneration;
    for (const auto &tile : tiles) {
        QNetworkRequest request(tile.url());
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
        request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
        // Default Qt HTTP handling decompresses Content-Encoding: gzip.
        LocalHttpTransport::configure(m_localNetwork);
        QNetworkReply *reply = m_localNetwork.get(request);
        m_mapPoiReplies.append(reply);
        const auto body = QSharedPointer<QByteArray>::create();
        reply->setReadBufferSize(65536);
        auto consume = [reply, body]() {
            if (body->size() > LocalMapPoi::MaxTileBytes) return;
            while (reply->bytesAvailable()) {
                const QByteArray chunk = reply->read(qMin<qint64>(65536,
                    LocalMapPoi::MaxTileBytes - body->size() + 1));
                if (chunk.isEmpty()) break;
                body->append(chunk);
                if (body->size() > LocalMapPoi::MaxTileBytes) {
                    if (reply->isRunning()) reply->abort();
                    return;
                }
            }
        };
        connect(reply, &QNetworkReply::readyRead, reply, consume);
        QTimer::singleShot(4000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, body, consume, batch, tile, center, radius, zoom, requestId, generation, disabled]() {
            reply->deleteLater();
            if (generation != m_mapPoiGeneration) return;
            m_mapPoiReplies.removeAll(QPointer<QNetworkReply>(reply));
            consume();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() == QNetworkReply::NoError && status == 200 &&
                    body->size() <= LocalMapPoi::MaxTileBytes) {
                bool decoded = false;
                batch->places.append(LocalMapPoi::parse(*body, tile, center, radius, zoom, &decoded, disabled));
                if (!decoded) batch->failed = true;
            } else {
                batch->failed = true;
            }
            // Never auto-select based on a partially loaded neighbourhood.
            if (--batch->pending == 0 && m_settings->mapProvider() == "local" &&
                    m_settings->mapLabels() != "minimal")
                emit mapPoisFinished(batch->failed ? QVariantList() :
                                     LocalMapPoi::candidates(batch->places), requestId);
        });
    }
}

void SearchController::requestMapPoiDetails(const QVariantMap &place)
{
    const QUrl url = LocalPlaceSearch::mapPoiDetailsUrl(place);
    if (m_client->fixtureMode() || m_settings->mapProvider() != "local" || url.isEmpty()) return;
    if (m_mapPoiDetailsReply) m_mapPoiDetailsReply->abort();
    QNetworkRequest request(url);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    request.setRawHeader("Accept", "application/json");
    LocalHttpTransport::configure(m_localNetwork);
    QNetworkReply *reply = m_localNetwork.get(request);
    m_mapPoiDetailsReply = reply;
    QTimer::singleShot(5000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 total) {
        if (received > 256*1024 || total > 256*1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, place]() {
        reply->deleteLater();
        if (m_mapPoiDetailsReply != reply) return;
        m_mapPoiDetailsReply.clear();
        if (reply->error() != QNetworkReply::NoError || m_settings->mapProvider() != "local" ||
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) return;
        const auto body = reply->readAll();
        if (body.size() > 256*1024) return;
        const auto document = QJsonDocument::fromJson(body);
        if (!document.isObject()) return;
        bool valid = false;
        const auto results = LocalPlaceSearch::parse(document.object(), true, QGeoCoordinate(), &valid);
        if (!valid) return;
        const auto details = LocalPlaceSearch::mapPoiDetails(place, results);
        if (!details.isEmpty()) emit mapPoiDetailsFinished(place.value("id").toString(), details);
    });
}

void SearchController::reverse(double lat, double lng)
{
    if (localSearch()) {
        const QGeoCoordinate pos(lat, lng);
        if (!pos.isValid()) {
            emit reverseFinished(QVariantMap(), tr("Invalid map position."));
            return;
        }
        // OSM Scout's search API is not reverse geocoding. Do not call HERE
        // using a user's coordinates when local search is selected.
        emit reverseFinished(QVariantMap{{"title", tr("Dropped pin")}, {"address", QString()},
            {"lat", lat}, {"lng", lng}, {"navLat", lat}, {"navLng", lng}}, QString());
        return;
    }
    if (!m_client->fixtureMode() && !m_settings->hasHereKey()) {
        emit reverseFinished(QVariantMap(), tr("Add your HERE API key in Settings to look up places."));
        return;
    }
    const HereUrls::LatLng at{lat, lng};
    const QUrl url = HereUrls::revgeocode(m_settings->hereApiKey(), at, m_settings->lang());
    m_client->get(url, QStringLiteral("revgeocode"), [this, lat, lng](bool ok, const QJsonObject &json, const QString &err) {
        if (localSearch()) return;
        if (!ok) {
            emit reverseFinished(QVariantMap(), err);
            return;
        }
        const QVariantList places = ItineraryParser::parsePlaces(json);
        QVariantMap pinned = places.isEmpty() ? QVariantMap() : places.first().toMap();
        if (pinned.isEmpty()) {
            pinned.insert(QStringLiteral("title"), tr("Dropped pin"));
        }
        pinned.insert(QStringLiteral("lat"), lat);
        pinned.insert(QStringLiteral("lng"), lng);
        pinned.insert(QStringLiteral("navLat"), lat);
        pinned.insert(QStringLiteral("navLng"), lng);
        emit reverseFinished(pinned, QString());
    });
}

void SearchController::reverseForSelection(double lat, double lng, int requestId)
{
    if (localSearch()) {
        emit selectionReverseFinished(QVariantMap(), requestId);
        return;
    }
    if (!m_client->fixtureMode() && !m_settings->hasHereKey()) {
        emit selectionReverseFinished(QVariantMap(), requestId);
        return;
    }
    const QUrl url = HereUrls::revgeocode(m_settings->hereApiKey(), {lat,lng}, m_settings->lang());
    m_client->get(url, QStringLiteral("revgeocode"), [this,requestId](bool ok, const QJsonObject &json, const QString &) {
        const QVariantList places = ok && !localSearch() ? ItineraryParser::parsePlaces(json) : QVariantList();
        emit selectionReverseFinished(places.isEmpty() ? QVariantMap() : places.first().toMap(),requestId);
    });
}

void SearchController::testKey()
{
    if (m_settings->hereApiKey().isEmpty()) {
        emit keyTested(false, tr("Enter a key first."));
        return;
    }
    const HereUrls::LatLng at{m_lat, m_lng};
    const QUrl url = HereUrls::revgeocode(m_settings->hereApiKey(), at, m_settings->lang());
    m_client->get(url, QStringLiteral("revgeocode"), [this](bool ok, const QJsonObject &, const QString &err) {
        emit keyTested(ok, ok ? tr("Key works.") : err);
    });
}

void SearchController::setCurrentRoad(const QString &road)
{
    if (m_currentRoad == road) return;
    m_currentRoad = road;
    emit currentRoadChanged();
}

void SearchController::clearCurrentRoad()
{
    ++m_roadGeneration;
    m_roadPending = false;
    m_roadPosition = QGeoCoordinate();
    m_roadRequested = QGeoCoordinate();
    setCurrentRoad(QString());
}

void SearchController::updateCurrentRoad(double lat, double lng)
{
    const QGeoCoordinate pos(lat, lng);
    if (localSearch() || !pos.isValid() || (!m_client->fixtureMode() && !m_settings->hasHereKey())) {
        clearCurrentRoad();
        return;
    }
    m_roadPosition = pos;
    const qreal moved = m_roadRequested.isValid() ? m_roadRequested.distanceTo(pos) : 10000;
    if (moved > 250) setCurrentRoad(QString());
    if (m_roadPending) return;
    // Route-supplied road names take precedence in AppRoot. For the
    // remaining reverse-geocode fallback, bound requests even at motorway
    // speeds and never poll a stationary position just to refresh its name.
    if (m_roadTimer.isValid() && m_roadTimer.elapsed() < 30000) return;
    if (m_roadRequested.isValid() && moved < 250
            && (!m_currentRoad.isEmpty() || m_roadTimer.elapsed() < 120000)) return;
    m_roadTimer.restart();
    m_roadRequested = pos;
    m_roadPending = true;
    const int gen = ++m_roadGeneration;
    const QUrl url = HereUrls::revgeocode(m_settings->hereApiKey(), {lat, lng}, m_settings->lang());
    m_client->get(url, QStringLiteral("revgeocode"), [this, gen, pos](bool ok, const QJsonObject &json, const QString &) {
        if (gen != m_roadGeneration) return;
        m_roadPending = false;
        QString road;
        if (ok && m_roadPosition.isValid() && pos.distanceTo(m_roadPosition) <= 150) {
            const auto items = json.value(QStringLiteral("items")).toArray();
            for (const auto &v : items) {
                const auto item = v.toObject();
                const QString type = item.value(QStringLiteral("resultType")).toString();
                if (type != QLatin1String("street") && type != QLatin1String("houseNumber")) continue;
                if (!item.value(QStringLiteral("distance")).isDouble()
                        || item.value(QStringLiteral("distance")).toDouble() > 50) continue;
                road = item.value(QStringLiteral("address")).toObject().value(QStringLiteral("street")).toString().trimmed();
                if (!road.isEmpty()) break;
            }
        }
        setCurrentRoad(road);
    });
}
