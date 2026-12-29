#include "TripPlanner.h"
#include "AppSettings.h"
#include "HereClient.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include <QGeoCoordinate>
#include <QTimer>
#include <algorithm>

namespace {

HereUrls::LatLng navPoint(const QVariantMap &p)
{
    const double lat = p.value(QStringLiteral("navLat"), p.value(QStringLiteral("lat"))).toDouble();
    const double lng = p.value(QStringLiteral("navLng"), p.value(QStringLiteral("lng"))).toDouble();
    return HereUrls::LatLng{lat, lng};
}

QVector<HereUrls::LatLng> navVias(const QVariantList &places)
{
    QVector<HereUrls::LatLng> out;
    for (const auto &place : places) out.append(navPoint(place.toMap()));
    return out;
}

const QStringList kTransitModes{"RAIL","BUS","COACH","TRAM","SUBWAY","SUBURBAN","FERRY","AIRPLANE","FUNICULAR","CABLE_CAR","AERIAL_LIFT","OTHER"};

QStringList normalizeTransitModes(const QStringList &modes)
{
    QStringList normalized;
    for (const auto &mode : kTransitModes)
        if (modes.contains(mode)) normalized.append(mode);
    return normalized;
}

const QStringList kModes = {QStringLiteral("car"), QStringLiteral("transit"),
                            QStringLiteral("pedestrian"), QStringLiteral("bicycle")};

}

TripPlanner::TripPlanner(AppSettings *settings, HereClient *client, QObject *parent)
    : QObject(parent), m_settings(settings), m_client(client)
{
    m_transitModes = normalizeTransitModes(m_settings->transitModes());
    connect(m_settings, &AppSettings::transitProviderChanged, this, [this]() {
        // Discard in-flight and cached planner results; never send the old provider's
        // reply to the newly selected provider. Replan only on an explicit action.
        clear();
    });
    connect(m_settings, &AppSettings::drivingProviderChanged, this, [this]() { clear(); });
    connect(m_settings, &AppSettings::valhallaAvoidancesChanged, this, [this]() {
        if (m_settings->drivingProvider() != QLatin1String("valhalla")) return;
        if (m_planning) plan();
        else clear();
    });
}

bool TripPlanner::setTransitTime(const QDateTime &time, bool arriveBy)
{
    if (!time.isValid() || time < QDateTime::currentDateTime().addSecs(-60)) return false;
    if (time == m_transitTime && arriveBy == m_transitArriveBy) return true;
    m_transitTime = time;
    m_transitArriveBy = arriveBy;
    emit transitTimeChanged();
    if (m_planning && m_mode == QLatin1String("transit") &&
        m_settings->transitProvider() == QLatin1String("transitous")) plan();
    else {
        m_results.remove("transit");
        m_status.remove("transit");
        m_errors.remove("transit");
        emit resultsChanged();
    }
    return true;
}

void TripPlanner::resetTransitTime()
{
    if (!m_transitTime.isValid() && !m_transitArriveBy) return;
    m_transitTime = QDateTime();
    m_transitArriveBy = false;
    emit transitTimeChanged();
    if (m_planning && m_mode == QLatin1String("transit") &&
        m_settings->transitProvider() == QLatin1String("transitous")) plan();
    else {
        m_results.remove("transit");
        m_status.remove("transit");
        m_errors.remove("transit");
        emit resultsChanged();
    }
}

void TripPlanner::setTransitModes(const QStringList &modes)
{
    const QStringList normalized = normalizeTransitModes(modes);
    if (!modes.isEmpty() && normalized.isEmpty()) return;
    if (normalized == m_transitModes) return;
    m_transitModes = normalized;
    m_settings->setTransitModes(normalized);
    emit transitModesChanged();
    if (m_planning && m_mode == QLatin1String("transit") &&
        m_settings->transitProvider() == QLatin1String("transitous")) plan();
    else {
        m_results.remove("transit");
        m_status.remove("transit");
        m_errors.remove("transit");
        emit resultsChanged();
    }
}

void TripPlanner::setSelectedMode(const QString &m)
{
    if (!kModes.contains(m)) return;
    if (m == m_mode) return;
    m_mode = m;
    m_index = 0;
    if (m_planning) requestIfNeeded(m);
    emit selectionChanged();
}

void TripPlanner::setSelectedIndex(int i)
{
    if (i == m_index) return;
    m_index = i;
    emit selectionChanged();
}

QVariantMap TripPlanner::selected() const
{
    const QVariantList list = m_results.value(m_mode).toList();
    return (m_index >= 0 && m_index < list.size()) ? list.at(m_index).toMap() : QVariantMap();
}

void TripPlanner::clear()
{
    m_earlierCursor.clear(); m_laterCursor.clear(); m_currentCursor.clear(); m_requestedCursor.clear();
    m_planning = false;
    ++m_generation;
    for (auto &r : m_pending)
        if (r) r->abort();
    m_pending.clear();
    m_results.clear();
    m_status.clear();
    m_errors.clear();
    m_index = 0;
    emit resultsChanged();
    emit selectionChanged();
}

bool TripPlanner::addVia(const QVariantMap &place)
{
    if (m_vias.size() >= 5 || !place.contains("lat") || !place.contains("lng")
            || place.value("locationSource").toString() == QLatin1String("pending")) return false;
    bool latOk=false, lngOk=false;
    const double lat=place.value("navLat",place.value("lat")).toDouble(&latOk);
    const double lng=place.value("navLng",place.value("lng")).toDouble(&lngOk);
    if (!latOk || !lngOk || !QGeoCoordinate(lat,lng).isValid()) return false;
    m_vias.append(place);
    resetTolls();
    emit viasChanged();
    plan();
    return true;
}

void TripPlanner::removeVia(int index)
{
    if (index < 0 || index >= m_vias.size()) return;
    m_vias.removeAt(index);
    resetTolls();
    emit viasChanged();
    plan();
}

void TripPlanner::moveVia(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_vias.size() || to >= m_vias.size() || from == to) return;
    m_vias.move(from,to);
    resetTolls();
    emit viasChanged();
    plan();
}

void TripPlanner::clearVias()
{
    if (m_vias.isEmpty()) return;
    clear();
    m_vias.clear();
    resetTolls();
    emit viasChanged();
}

void TripPlanner::swap()
{
    std::swap(m_from, m_to);
    std::reverse(m_vias.begin(),m_vias.end());
    emit viasChanged();
    resetTolls();
    emit fromChanged();
    emit toChanged();
    plan();
}

void TripPlanner::plan()
{
    clear();
    if (m_from.isEmpty() || m_to.isEmpty())
        return;
    m_planning = true;
    requestIfNeeded(m_mode);
}

void TripPlanner::retrySelected()
{
    if (!m_planning || (m_status.value(m_mode).toString() != QLatin1String("error")
            && m_status.value(m_mode).toString() != QLatin1String("empty")))
        return;
    m_status.remove(m_mode);
    m_errors.remove(m_mode);
    m_results.remove(m_mode);
    m_index = 0;
    requestIfNeeded(m_mode);
}

void TripPlanner::requestIfNeeded(const QString &mode)
{
    if (!m_planning || m_status.contains(mode))
        return;
    if (m_from.value(QStringLiteral("locationSource")).toString() == QLatin1String("pending")
            || m_to.value(QStringLiteral("locationSource")).toString() == QLatin1String("pending")) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = tr("Waiting for GPS. You can also choose a starting point manually.");
        emit resultsChanged();
        return;
    }
    if (!m_vias.isEmpty() && mode != QLatin1String("car")) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = tr("Planned intermediate stops are currently available for driving only.");
        emit resultsChanged();
        return;
    }
    if (!m_vias.isEmpty() && m_client->fixtureMode()) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = tr("Intermediate stops require live route calculation.");
        emit resultsChanged();
        return;
    }
    const bool transitous = mode == QLatin1String("transit")
            && m_settings->transitProvider() == QLatin1String("transitous") && !m_client->fixtureMode();
    const bool tomtom = mode == QLatin1String("car")
            && m_settings->drivingProvider() == QLatin1String("tomtom") && !m_client->fixtureMode();
    const bool valhalla = mode == QLatin1String("car")
            && m_settings->drivingProvider() == QLatin1String("valhalla") && !m_client->fixtureMode();
    if (tomtom && m_settings->tomtomApiKey().isEmpty()) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = tr("Add your TomTom API key in Settings to plan driving routes.");
    } else if (!tomtom && !valhalla && !transitous && !m_client->fixtureMode() && !m_settings->hasHereKey()) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = tr("Add your HERE API key in Settings to plan routes.");
    } else {
        m_status[mode] = QStringLiteral("loading");
        emit resultsChanged();
        request(mode);
        return;
    }
    emit resultsChanged();
}

void TripPlanner::resetTolls()
{
    if (m_tollOrder.isEmpty() && m_avoidTolls.isEmpty() && m_tollSegments.isEmpty())
        return;
    m_tollOrder.clear();
    m_avoidTolls.clear();
    m_tollSegments.clear();
    emit tollsChanged();
}

QVariantList TripPlanner::tollCountries() const
{
    QVariantList out;
    for (const QString &c : m_tollOrder) {
        QVariantMap m;
        m[QStringLiteral("code")] = c;
        m[QStringLiteral("avoid")] = m_avoidTolls.contains(c);
        out.append(m);
    }
    return out;
}

// Remembers which countries charge tolls and the road segments to avoid them.
void TripPlanner::noteTolls(const QVariantList &items)
{
    for (const QVariant &v : items) {
        const QVariantMap it = v.toMap();
        for (const QString &c : it.value(QStringLiteral("tollCountries")).toStringList()) {
            if (!m_tollOrder.contains(c))
                m_tollOrder.append(c);
        }
        const QVariantMap segs = it.value(QStringLiteral("tollSegments")).toMap();
        for (auto s = segs.constBegin(); s != segs.constEnd(); ++s) {
            QStringList &have = m_tollSegments[s.key()];
            for (const QString &ref : s.value().toStringList()) {
                if (!have.contains(ref))
                    have.append(ref);
            }
        }
    }
}

void TripPlanner::setAvoidToll(const QString &country, bool avoid)
{
    if (m_settings->drivingProvider() == QLatin1String("valhalla")) return;
    if (avoid == m_avoidTolls.contains(country))
        return;
    if (avoid)
        m_avoidTolls.append(country);
    else
        m_avoidTolls.removeAll(country);
    emit tollsChanged();
    if (!m_planning || m_from.isEmpty() || m_to.isEmpty())
        return;
    // Only the car route is planned again.
    ++m_carGen;
    m_status[QStringLiteral("car")] = QStringLiteral("loading");
    m_errors.remove(QStringLiteral("car"));
    emit resultsChanged();
    requestCar(m_generation, m_carGen, 0);
}

// HERE can't limit "avoid toll roads" to one country, so the toll road
// segments of the chosen countries (seen on the first plan) are avoided one
// by one. That can push the route onto other toll roads of the same country,
// so it is repeated with those too, a few times at most (see below).
void TripPlanner::requestCar(int gen, int carGen, int round)
{
    const QString key = m_settings->hereApiKey();
    const auto from = navPoint(m_from), to = navPoint(m_to);
    QStringList avoidSegs;
    for (const QString &c : m_avoidTolls) {
        for (const QString &ref : m_tollSegments.value(c)) {
            if (!avoidSegs.contains(ref))
                avoidSegs.append(ref);
        }
    }
    const QUrl url = HereUrls::route(key, QStringLiteral("car"), from, to, m_settings->lang(), m_settings->units(),
                                     2, -1, navVias(m_vias), QString(), /*withTolls=*/true);
    auto done = [this, gen, carGen, round, avoidSegs](bool ok, const QJsonObject &json, const QString &err) {
        if (gen != m_generation || carGen != m_carGen)
            return;
        QVariantList items = ok ? ItineraryParser::parseRoutes(json, QStringLiteral("car")) : QVariantList();
        if (ok && !items.isEmpty()) {
            noteTolls(items);
            QVariantMap first = items.first().toMap();
            // Tolls of an avoided country still on the best route: more segments to avoid?
            QStringList failed;
            bool more = false;
            const QVariantMap segs = first.value(QStringLiteral("tollSegments")).toMap();
            for (const QString &c : m_avoidTolls) {
                if (!first.value(QStringLiteral("tollCountries")).toStringList().contains(c))
                    continue;
                failed.append(c);
                for (const QString &ref : segs.value(c).toStringList()) {
                    if (!avoidSegs.contains(ref))
                        more = true;
                }
            }
            // Avoiding one stretch sends the route over the next toll road, so
            // this takes several rounds (France to Italy took four). HERE
            // accepts at most 1000 segments.
            if (more && round < 5 && avoidSegs.size() < 900) {
                requestCar(gen, carGen, round + 1);
                return;
            }
            for (int i = 0; i < items.size(); ++i) {
                QVariantMap it = items[i].toMap();
                it[QStringLiteral("avoidSegments")] = avoidSegs;
                if (i == 0 && !failed.isEmpty())
                    it[QStringLiteral("tollsNotAvoided")] = failed;
                items[i] = it;
            }
        }
        finish(QStringLiteral("car"), ok, items, err);
        emit tollsChanged();
    };
    if (avoidSegs.isEmpty())
        m_pending.append(m_client->get(url, QStringLiteral("route_car"), done));
    else
        m_pending.append(m_client->post(url, HereUrls::avoidSegmentsBody(avoidSegs), QStringLiteral("route_car_avoid"), done));
}

void TripPlanner::earlierJourneys()
{
    if (earlierJourneysAvailable()) requestJourneyPage(m_earlierCursor);
}
void TripPlanner::laterJourneys()
{
    if (laterJourneysAvailable()) requestJourneyPage(m_laterCursor);
}
void TripPlanner::originalJourneys()
{
    requestJourneyPage(QString());
}
void TripPlanner::requestJourneyPage(const QString &cursor)
{
    if (!m_planning || m_mode != QLatin1String("transit") ||
        m_settings->transitProvider() != QLatin1String("transitous") ||
        m_status.value("transit").toString() == QLatin1String("loading")) return;
    m_requestedCursor=cursor;
    m_status["transit"]=QStringLiteral("loading");
    m_errors.remove("transit");
    emit resultsChanged();
    request(QStringLiteral("transit"));
}

void TripPlanner::request(const QString &mode)
{
    if (mode == QLatin1String("transit") && !m_client->fixtureMode()
            && m_settings->transitProvider() == QLatin1String("transitous")) {
        const int gen = m_generation;
        const int wait = m_transitous.requestWaitMs();
        if (wait > 0) {
            if (wait > 5000) {
                finish(mode,false,{},tr("Public transport updates temporarily limited. Please try again later."));
                return;
            }
            QTimer::singleShot(wait+50,this,[this,gen,mode]() {
                if (gen==m_generation && m_planning) request(mode);
            });
            return;
        }
        auto coordinate = [](const QVariantMap &place) {
            bool latOk = false, lngOk = false;
            const double lat = place.value("navLat", place.value("lat")).toDouble(&latOk);
            const double lng = place.value("navLng", place.value("lng")).toDouble(&lngOk);
            return latOk && lngOk ? QGeoCoordinate(lat, lng) : QGeoCoordinate();
        };
        if (m_requestedCursor.isEmpty() && m_transitTime.isValid() && m_transitTime < QDateTime::currentDateTime().addSecs(-60)) {
            finish(mode, false, {}, tr("The selected journey time has passed. Choose a new time or leave now."));
            return;
        }
        const auto url = TransitousClient::planUrl(coordinate(m_from), coordinate(m_to), m_transitTime, m_transitArriveBy, m_transitModes, m_requestedCursor);
        const QString cursor=m_requestedCursor;
        m_pending.append(m_transitous.plan(url, [this, gen, mode, cursor](bool ok, const QJsonObject &json, const QString &err) {
            if (gen != m_generation) return;
            auto items = ok ? ItineraryParser::parseTransitous(json) : QVariantList();
            for (int i = 0; i < items.size(); ++i) {
                auto item = items.at(i).toMap();
                item["previewOnly"] = !ItineraryParser::transitousGuidanceEligible(item);
                items[i] = item;
            }
            if (ok) {
                m_currentCursor=cursor;
                m_earlierCursor=json.value("previousPageCursor").toString();
                m_laterCursor=json.value("nextPageCursor").toString();
                if (m_mode==mode) m_index=0;
            }
            finish(mode, ok, items, err);
        }));
        return;
    }
    if (mode == QLatin1String("bicycle")) {
        requestBicycle();
        return;
    }
    if (mode == QLatin1String("car") && m_settings->drivingProvider() == QLatin1String("valhalla") && !m_client->fixtureMode()) {
        const int gen = m_generation;
        resetTolls();
        const auto avoidances = m_settings->valhallaAvoidances();
        const auto url = HereUrls::valhallaDriving(navPoint(m_from), navPoint(m_to),
                        navVias(m_vias), m_settings->lang(), 2, -1, avoidances);
        m_pending.append(m_client->get(url, QStringLiteral("route_valhalla"),
                [this, gen, mode, avoidances](bool ok, const QJsonObject &json, const QString &err) {
            if (gen != m_generation) return;
            auto items = ok ? ItineraryParser::parseValhallaDriving(json) : QVariantList();
            for (auto &item : items) {
                auto route = item.toMap();
                route["valhallaAvoidances"] = avoidances;
                item = route;
            }
            finish(mode, ok && !items.isEmpty(), items,
                   ok && items.isEmpty() ? tr("Valhalla returned no usable driving route.") : err);
        }));
        return;
    }
    if (mode == QLatin1String("car") && m_settings->drivingProvider() == QLatin1String("tomtom") && !m_client->fixtureMode()) {
        const int gen = m_generation;
        if (!m_tollOrder.isEmpty() || !m_avoidTolls.isEmpty()) resetTolls();
        const auto url = HereUrls::tomtomRoute(m_settings->tomtomApiKey(), navPoint(m_from), navPoint(m_to), m_settings->lang(), 2, -1, navVias(m_vias));
        m_pending.append(m_client->get(url, QStringLiteral("route_tomtom"), [this, gen, mode](bool ok, const QJsonObject &json, const QString &err) {
            if (gen != m_generation) return;
            const QVariantList items = ok ? ItineraryParser::parseTomtom(json) : QVariantList();
            if (ok) qInfo("TomTom parsed %d usable routes", items.size());
            finish(mode, ok && !items.isEmpty(), items,
                   ok && items.isEmpty() ? tr("TomTom returned no usable driving route.") : err);
        }));
        return;
    }
    if (mode == QLatin1String("car")) {
        requestCar(m_generation, m_carGen, 0);
        return;
    }
    const int gen = m_generation;
    const QString key = m_settings->hereApiKey();
    const QString lang = m_settings->lang();
    const QString units = m_settings->units();
    const auto from = navPoint(m_from), to = navPoint(m_to);

    QUrl url;
    QString fixture;
    if (mode == QLatin1String("transit")) {
        url = HereUrls::transit(key, from, to, lang, units, 3);
        fixture = QStringLiteral("transit");
    } else {
        url = HereUrls::route(key, mode, from, to, lang, units, mode == QLatin1String("car") ? 2 : 0);
        fixture = QStringLiteral("route_") + mode;
    }
    m_pending.append(m_client->get(url, fixture, [this, gen, mode](bool ok, const QJsonObject &json, const QString &err) {
        if (gen != m_generation)
            return;
        const QVariantList items = !ok ? QVariantList()
                : mode == QLatin1String("transit") ? ItineraryParser::parseTransit(json)
                                                   : ItineraryParser::parseRoutes(json, mode);
        finish(mode, ok, items, err);
    }));
}

// Cycling offers fastest and shortest routes from HERE.
// They arrive independently and the list fills in as they do.
void TripPlanner::requestBicycle()
{
    const int gen = m_generation;
    const QString key = m_settings->hereApiKey();
    const QString lang = m_settings->lang();
    const QString units = m_settings->units();
    const auto from = navPoint(m_from), to = navPoint(m_to);
    m_bikeParts.clear();
    m_bikeError.clear();
    m_bikeOutstanding = 2;

    struct Variant { const char *name; QUrl url; const char *fixture; };
    const QVector<Variant> variants = {
        {"fast", HereUrls::route(key, QStringLiteral("bicycle"), from, to, lang, units, 0, -1, {}, QStringLiteral("fast")),
         "route_bicycle"},
        {"short", HereUrls::route(key, QStringLiteral("bicycle"), from, to, lang, units, 0, -1, {}, QStringLiteral("short")),
         "route_bicycle_short"},
    };
    for (const Variant &v : variants) {
        const QString name = QString::fromLatin1(v.name);
        m_pending.append(m_client->get(v.url, QString::fromLatin1(v.fixture),
                [this, gen, name](bool ok, const QJsonObject &json, const QString &err) {
            if (gen != m_generation)
                return;
            QVariantList items;
            if (ok) {
                items = ItineraryParser::parseRoutes(json, QStringLiteral("bicycle"));
            }
            bicyclePartDone(gen, name, ok, items, err);
        }));
    }
}

void TripPlanner::bicyclePartDone(int gen, const QString &variant, bool ok, const QVariantList &items, const QString &error)
{
    if (gen != m_generation)
        return;
    --m_bikeOutstanding;
    if (ok && !items.isEmpty()) {
        QVariantMap it = items.first().toMap();
        it[QStringLiteral("variant")] = variant;
        m_bikeParts[variant] = it;
    } else if (m_bikeError.isEmpty()) {
        m_bikeError = error;
    }

    // Fixed order: fastest first (the mode tab shows its time), then shortest.
    QVariantList list;
    for (const QString &v : {QStringLiteral("fast"), QStringLiteral("short")}) {
        if (!m_bikeParts.contains(v))
            continue;
        const QVariantMap it = m_bikeParts.value(v);
        // Skip a route identical to one already listed.
        bool duplicate = false;
        for (const QVariant &e : list) {
            const QVariantMap o = e.toMap();
            duplicate = duplicate || (o.value(QStringLiteral("length")) == it.value(QStringLiteral("length"))
                                      && o.value(QStringLiteral("duration")) == it.value(QStringLiteral("duration")));
        }
        if (!duplicate)
            list.append(it);
    }

    if (!list.isEmpty())
        finish(QStringLiteral("bicycle"), true, list, QString());
    else if (m_bikeOutstanding == 0)
        finish(QStringLiteral("bicycle"), false, QVariantList(), m_bikeError);
}

void TripPlanner::finish(const QString &mode, bool ok, const QVariantList &items, const QString &error)
{
    QVariantList accepted;
    for (const auto &v : items) {
        auto it=v.toMap();
        if (mode == QLatin1String("car") && !m_vias.isEmpty()) {
            if (!ItineraryParser::matchesVias(it,m_vias)) continue;
            it["vias"]=m_vias;
        }
        accepted.append(it);
    }
    m_results[mode] = accepted;
    if (!ok) {
        m_status[mode] = QStringLiteral("error");
        m_errors[mode] = error;
    } else {
        m_status[mode] = accepted.isEmpty() ? QStringLiteral("empty") : QStringLiteral("ok");
    }
    emit resultsChanged();
    if (mode == m_mode)
        emit selectionChanged();
}
