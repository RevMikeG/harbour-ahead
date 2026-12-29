#include "Navigator.h"
#include "TrafficIncidents.h"

#include "AppSettings.h"
#include "HereClient.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include "NavGeo.h"

#include <QDateTime>
#include <QGeoCoordinate>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrlQuery>
#include <QtGlobal>
#include <algorithm>

namespace {
// Staying more than this far from the route for this long triggers a reroute.
constexpr qint64 kOffRouteDelayMs = 1500;
// Clearly far from the route (well beyond GPS noise): react on the next fix.
constexpr qint64 kFarOffRouteDelayMs = 500;
constexpr qreal kFarOffRouteFactor = 2.0;
// Reroute attempts are throttled so a noisy GPS fix can't burn through the
// HERE routing quota: at most once every 3s, at most 30 times per trip.
constexpr qint64 kRerouteCooldownMs = 3000;
constexpr int kRerouteMaxCount = 30;
// Within this radius of the final maneuver, the trip counts as arrived.
constexpr qreal kArrivalRadius = 30.0;
// Within this radius of a user-added stop, the stop counts as reached.
constexpr qreal kStopReachedRadius = 30.0;
// Two maneuvers closer together than this both show on screen at once
// ("then turn right"), so you don't miss a quick turn right after another.
constexpr qreal kThenPreviewGap = 150.0;
}

Navigator::Navigator(AppSettings *settings, HereClient *client, QObject *parent)
    : QObject(parent), m_settings(settings), m_client(client)
{
    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, [this]() {
        if (m_mode == QStringLiteral("transit") && m_state == QStringLiteral("guiding"))
            updateTransitTick(now());
    });
}

void Navigator::setClockForTesting(std::function<qint64()> clock) { m_clock = std::move(clock); }
void Navigator::setRerouteRequesterForTesting(std::function<void(double, double, int)> fn) { m_requester = std::move(fn); }

void Navigator::setSimulationClock(bool on, qreal speedFactor)
{
    m_simClockOn = on;
    m_simSpeedFactor = speedFactor > 0 ? speedFactor : 1.0;
    m_simWallStartMs = QDateTime::currentMSecsSinceEpoch();
    m_simBaseMs = !m_legs.isEmpty() && m_legs.first().fromExpectedMs > 0
            ? m_legs.first().fromExpectedMs : m_simWallStartMs;
}

qint64 Navigator::now() const
{
    if (m_clock)
        return m_clock();
    if (m_simClockOn) {
        const qint64 wallElapsed = QDateTime::currentMSecsSinceEpoch() - m_simWallStartMs;
        return m_simBaseMs + qint64(wallElapsed * m_simSpeedFactor);
    }
    return QDateTime::currentMSecsSinceEpoch();
}

QString Navigator::maneuverAction() const
{
    return (m_stepIndex >= 0 && m_stepIndex < m_maneuvers.size()) ? m_maneuvers[m_stepIndex].action : QString();
}

QString Navigator::maneuverDirection() const
{
    return (m_stepIndex >= 0 && m_stepIndex < m_maneuvers.size()) ? m_maneuvers[m_stepIndex].direction : QString();
}

QString Navigator::instruction() const
{
    return (m_stepIndex >= 0 && m_stepIndex < m_maneuvers.size()) ? m_maneuvers[m_stepIndex].instruction : QString();
}

QVariantMap Navigator::junctionGuidance() const
{
    return (m_mode == QLatin1String("car") && m_stepIndex >= 0 && m_stepIndex < m_maneuvers.size())
            ? m_maneuvers[m_stepIndex].junctionGuidance : QVariantMap();
}

QString Navigator::routingProvider() const
{
    if (transitousJourney()) return QStringLiteral("Transitous");
    const QString provider = m_itinerary.value(QStringLiteral("provider")).toString();
    if (provider == QLatin1String("valhalla")) return QStringLiteral("Valhalla");
    return provider == QLatin1String("tomtom") ? QStringLiteral("TomTom") : QStringLiteral("HERE");
}

QVariantList Navigator::upcomingLanes() const
{
    if (m_mode != QLatin1String("car") ||
        (routingProvider() != QLatin1String("TomTom") && routingProvider() != QLatin1String("Valhalla"))
        || m_state != QLatin1String("guiding") || !m_snapped || m_offRoute || m_rerouting)
        return {};
    // A nearby lane section may belong to a later junction. Only show
    // guidance ending at the current maneuver (with a small allowance for
    // differing provider geometry anchors). Never preview across a junction.
    if (m_stepIndex < 0 || m_stepIndex >= m_maneuvers.size())
        return {};
    const auto &maneuver = m_maneuvers.at(m_stepIndex);
    if (maneuver.action == QLatin1String("arrive") || maneuver.action == QLatin1String("depart"))
        return {};
    const qreal junction = maneuver.distanceAlong;
    constexpr qreal anchorTolerance = 30;
    QVariantList best;
    constexpr qreal lanePreviewMeters = 750;
    qreal closest = lanePreviewMeters + 1;
    for (const auto &v : m_itinerary.value(QStringLiteral("laneSections")).toList()) {
        const auto s = v.toMap();
        const int start = s.value(QStringLiteral("startPointIndex"), -1).toInt();
        const int end = s.value(QStringLiteral("endPointIndex"), -1).toInt();
        if (start < 0 || end < start || end >= m_cumDist.size()) continue;
        const qreal laneEnd = m_cumDist.at(end);
        if (qAbs(laneEnd - junction) > anchorTolerance) continue;
        // If two junctions are close together, reject a section whose end
        // matches the following (or preceding) maneuver more closely.
        bool otherJunction = false;
        for (int i : {m_stepIndex - 1, m_stepIndex + 1}) {
            if (i < 0 || i >= m_maneuvers.size()) continue;
            const qreal other = m_maneuvers.at(i).distanceAlong;
            if (other != junction && qAbs(laneEnd - other) <= qAbs(laneEnd - junction))
                otherJunction = true;
        }
        if (otherJunction) continue;
        const qreal distance = laneEnd - m_traveled;
        if (distance < 0 || distance > lanePreviewMeters || distance >= closest) continue;
        const auto lanes = s.value(QStringLiteral("lanes")).toList();
        bool recommended = false, valid = !lanes.isEmpty() && lanes.size() <= 8;
        for (const auto &lv : lanes) {
            const auto lane = lv.toMap();
            const auto directions = lane.value(QStringLiteral("directions")).toList();
            const auto follow = lane.value(QStringLiteral("follow")).toString();
            bool found = false;
            if (directions.isEmpty()) valid = false;
            for (const auto &d : directions) {
                const QString direction = d.toString();
                if (direction == follow) found = true;
                if (direction != QLatin1String("LEFT") && direction != QLatin1String("RIGHT")
                    && direction != QLatin1String("STRAIGHT") && direction != QLatin1String("SLIGHT_LEFT")
                    && direction != QLatin1String("SLIGHT_RIGHT") && direction != QLatin1String("SHARP_LEFT")
                    && direction != QLatin1String("SHARP_RIGHT") && direction != QLatin1String("UTURN_LEFT")
                    && direction != QLatin1String("UTURN_RIGHT")) valid = false;
            }
            if (!follow.isEmpty() && !found) valid = false;
            recommended |= found && !follow.isEmpty();
        }
        if (!valid || !recommended) continue;
        best = lanes;
        closest = distance;
    }
    return best;
}

QString Navigator::thenAction() const
{
    const int i = m_stepIndex + 1;
    return (m_hasThen && i < m_maneuvers.size()) ? m_maneuvers[i].action : QString();
}

QString Navigator::thenDirection() const
{
    const int i = m_stepIndex + 1;
    return (m_hasThen && i < m_maneuvers.size()) ? m_maneuvers[i].direction : QString();
}

QString Navigator::arrivalText() const
{
    if (m_mode == QStringLiteral("transit")) {
        if (m_legs.isEmpty() || m_legs.last().toExpectedMs <= 0)
            return QString();
        return QDateTime::fromMSecsSinceEpoch(m_legs.last().toExpectedMs).toString(QStringLiteral("HH:mm"));
    }
    return QDateTime::currentDateTime().addSecs(m_remainingSeconds).toString(QStringLiteral("HH:mm"));
}

void Navigator::rebuildFromItinerary(const QVariantMap &itinerary)
{
    m_itinerary = itinerary;
    // Toll roads the user chose to avoid; kept for every reroute of this trip.
    m_avoidSegments = itinerary.value(QStringLiteral("avoidSegments")).toStringList();
    m_mode = itinerary.value(QStringLiteral("mode")).toString();
    m_variant = itinerary.value(QStringLiteral("variant")).toString();

    m_coords.clear();
    m_cumDist.clear();
    m_maneuvers.clear();
    m_matchedIncidents.clear();
    m_journeyReports.clear();

    const QVariantList coordList = itinerary.value(QStringLiteral("coordinates")).toList();
    m_coords.reserve(coordList.size());
    for (const QVariant &v : coordList) {
        const QGeoCoordinate c = v.value<QGeoCoordinate>();
        m_coords.append(qMakePair(c.latitude(), c.longitude()));
    }

    m_cumDist.resize(m_coords.size());
    qreal acc = 0;
    for (int i = 0; i < m_coords.size(); ++i) {
        if (i > 0)
            acc += NavGeo::metersBetween(m_coords[i - 1].first, m_coords[i - 1].second,
                                         m_coords[i].first, m_coords[i].second);
        m_cumDist[i] = acc;
    }
    m_totalLength = m_cumDist.isEmpty() ? 0 : m_cumDist.last();

    const QVariantList actionList = itinerary.value(QStringLiteral("actions")).toList();
    m_maneuvers.reserve(actionList.size());
    for (const QVariant &v : actionList) {
        const QVariantMap a = v.toMap();
        Maneuver m;
        m.action = a.value(QStringLiteral("action")).toString();
        m.direction = a.value(QStringLiteral("direction")).toString();
        m.instruction = a.value(QStringLiteral("instruction")).toString();
        m.junctionGuidance = a.value(QStringLiteral("junctionGuidance")).toMap();
        m.duration = a.value(QStringLiteral("duration")).toInt();
        int offset = a.value(QStringLiteral("offset")).toInt();
        if (!m_cumDist.isEmpty()) {
            offset = qBound(0, offset, m_cumDist.size() - 1);
            m.distanceAlong = m_cumDist[offset];
        }
        m_maneuvers.append(m);
    }

    // A route through user stops has one "arrive" per stop before the final
    // one; remember where, and name them after the stop instead of HERE's
    // generic "arrive" text.
    m_stopManeuvers.clear();
    m_stopDistances.clear();
    if (m_mode == QLatin1String("car")) {
        for (const auto &v : itinerary.value(QStringLiteral("stopOffsets")).toList()) {
            const int offset=v.toInt();
            if (offset>=0 && offset<m_cumDist.size()) m_stopDistances.append(m_cumDist[offset]);
        }
    }
    for (int i = 0; i + 1 < m_maneuvers.size() && m_stopManeuvers.size() < m_stops.size(); ++i) {
        if (m_maneuvers[i].action == QStringLiteral("arrive")) {
            const QString title = m_stops.at(m_stopManeuvers.size()).value(QStringLiteral("title")).toString();
            if (!title.isEmpty())
                m_maneuvers[i].instruction = tr("Stop: %1").arg(title);
            m_stopManeuvers.append(i);
        }
    }

    resetProgressState();
    m_journeyTraffic.clear();
    for (const QVariant &v : itinerary.value(QStringLiteral("traffic")).toList()) {
        const QVariantMap t = v.toMap();
        const int start = t.value(QStringLiteral("start"), -1).toInt();
        const int end = t.value(QStringLiteral("end"), -1).toInt();
        if (start < 0 || end <= start || end >= m_cumDist.size()) continue;
        m_journeyTraffic.append(QVariantMap{{QStringLiteral("from"), m_cumDist[start]},
                                          {QStringLiteral("to"), m_cumDist[end]},
                                          {QStringLiteral("level"), t.value(QStringLiteral("level"))}});
    }
}

void Navigator::resetProgressState()
{
    m_stepIndex = m_maneuvers.size() > 1 ? 1 : qMax(0, m_maneuvers.size() - 1);
    m_lastMatchPoint = 0;
    m_traveled = 0;
    m_snapped = false;
    m_snappedHeading = 0;
    m_distanceToManeuver = 0;
    m_hasThen = false;
    m_remainingDistance = m_totalLength;
    m_remainingSeconds = 0;
    m_rawRemainingSeconds = 0;
    m_currentTrafficDelay = qMax(0, plannedTrafficDelay());
    m_trafficTimeScale = 1;
    m_trafficOriginRawSeconds = 0;
    m_offRoute = false;
    m_offRouteSinceMs = -1;
    m_rerouting = false;
    m_announcedFar.fill(false, m_maneuvers.size());
    m_announcedNear.fill(false, m_maneuvers.size());
    m_announcedNow.fill(false, m_maneuvers.size());
}

void Navigator::start(const QVariantMap &itinerary, const QVariantMap &destination)
{
    if (itinerary.value("previewOnly").toBool() ||
        (itinerary.value("provider").toString() == QLatin1String("transitous") &&
         !ItineraryParser::transitousGuidanceEligible(itinerary)))
        return; // Never start guidance with an incomplete Transitous itinerary.

    if (m_incidents) m_incidents->clear();
    invalidateTraffic();
    m_lastTrafficCheck = -1;
    m_lastTrafficFix = -1;
    m_journeyPassenger = false;
    m_editingJourney = false;
    m_proposedStops.clear();
    m_proposedDestination.clear();
    m_destination = destination;
    m_stops.clear();
    for (const auto &v : itinerary.value(QStringLiteral("vias")).toList()) m_stops.append(v.toMap());
    emit stopsChanged();
    m_stopManeuvers.clear();
    m_addingStop = false;
    ++m_rerouteGeneration;
    ++m_transitRefreshGeneration;
    m_rerouteCount = 0;
    m_failedReroutes = 0;
    m_retryAfterMs = -1;
    m_routeRetryPending = false;
    m_lastRerouteMs = -1;
    m_mode = itinerary.value(QStringLiteral("mode")).toString();

    if (m_mode == QStringLiteral("transit")) {
        rebuildTransitFromItinerary(itinerary);
        m_state = m_legs.isEmpty() ? QStringLiteral("error") : QStringLiteral("waitingForGps");
        emit stateChanged();
        emit maneuverChanged();
        emit transitChanged();
        m_tickTimer.start();
        return;
    }

    rebuildFromItinerary(itinerary);
    m_state = (m_maneuvers.isEmpty() || m_coords.size() < 2 ||
            (m_mode == QLatin1String("car") && !m_stops.isEmpty() && !ItineraryParser::matchesVias(itinerary,stops())))
            ? QStringLiteral("error") : QStringLiteral("waitingForGps");
    emit stateChanged();
    emit maneuverChanged();
    // Fetch incidents for the calculated route even before GPS snaps to it.
    if (m_incidents && m_mode == QLatin1String("car") && m_state != QLatin1String("error"))
        m_incidents->update(m_coords, m_cumDist, m_traveled);
}

void Navigator::stop()
{
    if (m_incidents) m_incidents->clear();
    invalidateTraffic();
    ++m_rerouteGeneration;
    ++m_transitRefreshGeneration;
    m_journeyPassenger = false;
    m_editingJourney = false;
    m_proposedStops.clear();
    m_proposedDestination.clear();
    m_state = QStringLiteral("idle");
    m_rerouting = false;
    m_tickTimer.stop();
    emit stateChanged();
}

void Navigator::advanceStepPointer()
{
    while (m_stepIndex < m_maneuvers.size() - 1 && m_traveled >= m_maneuvers[m_stepIndex].distanceAlong)
        ++m_stepIndex;
}

QVariantList Navigator::remainingRouteCoordinates() const
{
    QVariantList result;
    if (m_mode != QLatin1String("car") || m_state != QLatin1String("guiding") ||
        !m_snapped || m_offRoute || m_rerouting || m_coords.size()<2 ||
        m_cumDist.size()!=m_coords.size()) return result;
    int i=0;
    while(i+1<m_cumDist.size() && m_cumDist[i+1]<=m_traveled) ++i;
    if(i+1>=m_coords.size()) return result;
    const QGeoCoordinate a(m_coords[i].first,m_coords[i].second);
    const QGeoCoordinate b(m_coords[i+1].first,m_coords[i+1].second);
    const double fraction=qBound(0.0,double(m_traveled-m_cumDist[i])/qMax(0.001,double(m_cumDist[i+1]-m_cumDist[i])),1.0);
    result.append(QVariant::fromValue(a.atDistanceAndAzimuth(a.distanceTo(b)*fraction,a.azimuthTo(b))));
    for(++i;i<m_coords.size();++i)
        result.append(QVariant::fromValue(QGeoCoordinate(m_coords[i].first,m_coords[i].second)));
    return result;
}

void Navigator::checkStopsReached(double lat, double lng)
{
    if (m_mode == QLatin1String("car")) {
        if (m_stops.isEmpty() || m_stopDistances.isEmpty() || m_lastAccuracy < 0 || m_lastAccuracy > 30) return;
        const auto stop=m_stops.first();
        const double slat=stop.value("navLat",stop.value("lat")).toDouble();
        const double slng=stop.value("navLng",stop.value("lng")).toDouble();
        if (qAbs(m_traveled-m_stopDistances.first()) <= 100 &&
            NavGeo::metersBetween(lat,lng,slat,slng) <= 75) {
            const QString title=stop.value("title").toString();
            // A stop reached while an edit is pending invalidates its snapshot.
            if (m_editingJourney) {
                ++m_rerouteGeneration;
                m_rerouting = false;
                m_rerouteCount = qMax(0, m_rerouteCount - 1);
                cancelJourneyEdit();
                emit stateChanged();
            }
            m_stops.removeFirst();
            m_stopDistances.removeFirst();
            if (!m_stopManeuvers.isEmpty()) m_stopManeuvers.removeFirst();
            emit announce(title.isEmpty()?tr("Stop reached"):tr("Stop reached: %1").arg(title),QStringLiteral("stopReached"));
            emit stopsChanged();
        }
        return;
    }
    // A stop is reached by passing its arrival maneuver, or just by walking
    // up to it (routes through "pass-through" stops have no such maneuver).
    while (!m_stops.isEmpty()
           && (m_stopManeuvers.isEmpty() || m_stepIndex <= m_stopManeuvers.first())
           && m_stops.first().contains(QStringLiteral("lat"))
           && NavGeo::metersBetween(lat, lng, m_stops.first().value(QStringLiteral("lat")).toDouble(),
                                    m_stops.first().value(QStringLiteral("lng")).toDouble()) <= kStopReachedRadius) {
        const QString title = m_stops.first().value(QStringLiteral("title")).toString();
        if (!m_stopManeuvers.isEmpty())
            m_stopManeuvers.removeFirst();
        m_stops.removeFirst();
        emit announce(title.isEmpty() ? tr("Stop reached") : tr("Stop reached: %1").arg(title),
                      QStringLiteral("stopReached"));
        emit stopsChanged();
    }
    bool changed = false;
    while (!m_stopManeuvers.isEmpty() && m_stepIndex > m_stopManeuvers.first()) {
        const QString title = m_stops.isEmpty() ? QString() : m_stops.first().value(QStringLiteral("title")).toString();
        m_stopManeuvers.removeFirst();
        if (!m_stops.isEmpty())
            m_stops.removeFirst();
        emit announce(title.isEmpty() ? tr("Stop reached") : tr("Stop reached: %1").arg(title),
                      QStringLiteral("stopReached"));
        changed = true;
    }
    if (changed)
        emit stopsChanged();
}

QVariantList Navigator::stops() const
{
    QVariantList out;
    for (const QVariantMap &m : m_stops)
        out.append(m);
    return out;
}

bool Navigator::journeyEditAvailable() const
{
    return m_mode == QLatin1String("car") && m_state == QLatin1String("guiding")
            && !m_rerouting && m_lastAccuracy >= 0 && m_lastAccuracy <= 35
            && m_lastSpeed >= 0;
}

bool Navigator::canEditJourney() const
{
    return journeyEditAvailable() && (m_lastSpeed < 1.0 || m_journeyPassenger);
}

bool Navigator::confirmJourneyPassenger()
{
    if (!journeyEditAvailable()) return false;
    m_journeyPassenger = true;
    emit maneuverChanged();
    return true;
}

void Navigator::clearJourneyPassenger()
{
    if (!m_journeyPassenger) return;
    m_journeyPassenger = false;
    emit maneuverChanged();
}

static bool validJourneyPlace(const QVariantMap &p)
{
    bool a=false,b=false;
    const double lat=p.value("navLat",p.value("lat")).toDouble(&a);
    const double lng=p.value("navLng",p.value("lng")).toDouble(&b);
    return a && b && QGeoCoordinate(lat,lng).isValid() &&
            p.value("locationSource").toString()!=QLatin1String("pending");
}

bool Navigator::editDrivingJourney(const QVector<QVariantMap> &stops, const QVariantMap &destination)
{
    if (!canEditJourney() || !validJourneyPlace(destination) || stops.size()>5) return false;
    for (const auto &p:stops) if (!validJourneyPlace(p)) return false;
    m_proposedStops=stops;
    m_proposedDestination=destination;
    m_editingJourney=true;
    maybeReroute(m_lastLat,m_lastLng,m_lastHeading,now(),true);
    return true;
}

bool Navigator::appendDrivingStop(const QVariantMap &place)
{
    auto proposed=m_stops;
    proposed.append(place);
    return editDrivingJourney(proposed,m_destination);
}

bool Navigator::removeDrivingStop(int index)
{
    if(index<0 || index>=m_stops.size()) return false;
    auto proposed=m_stops;
    proposed.removeAt(index);
    return editDrivingJourney(proposed,m_destination);
}

bool Navigator::moveDrivingStop(int from,int to)
{
    if(from<0 || to<0 || from>=m_stops.size() || to>=m_stops.size() || from==to) return false;
    auto proposed=m_stops;
    const auto place=proposed.takeAt(from);
    proposed.insert(to,place);
    return editDrivingJourney(proposed,m_destination);
}

bool Navigator::changeDrivingDestination(const QVariantMap &place)
{
    return editDrivingJourney(m_stops,place);
}

void Navigator::cancelJourneyEdit()
{
    if(!m_editingJourney) return;
    m_editingJourney=false;
    m_proposedStops.clear();
    m_proposedDestination.clear();
    emit announce(tr("Couldn't update journey. Keeping your current route."),QStringLiteral("stopFailed"));
}

void Navigator::addStop(const QVariantMap &place)
{
    if ((m_mode != QStringLiteral("pedestrian") && m_mode != QStringLiteral("bicycle"))
            || m_state != QStringLiteral("guiding") || m_rerouting)
        return;
    // Insert where it adds the least walking (straight-line estimate) to the
    // trip: current position -> stops -> destination.
    auto pt = [](const QVariantMap &m) {
        return qMakePair(m.value(QStringLiteral("navLat"), m.value(QStringLiteral("lat"))).toDouble(),
                         m.value(QStringLiteral("navLng"), m.value(QStringLiteral("lng"))).toDouble());
    };
    int bestIndex = 0;
    qreal bestLen = -1;
    for (int at = 0; at <= m_stops.size(); ++at) {
        QVector<QPair<double, double>> path{qMakePair(m_lastLat, m_lastLng)};
        for (int i = 0; i <= m_stops.size(); ++i) {
            if (i == at)
                path.append(pt(place));
            if (i < m_stops.size())
                path.append(pt(m_stops.at(i)));
        }
        path.append(pt(m_destination));
        qreal len = 0;
        for (int i = 1; i < path.size(); ++i)
            len += NavGeo::metersBetween(path[i - 1].first, path[i - 1].second, path[i].first, path[i].second);
        if (bestLen < 0 || len < bestLen) {
            bestLen = len;
            bestIndex = at;
        }
    }
    m_addedStopIndex = bestIndex;
    m_stops.insert(bestIndex, place);
    m_addingStop = true;
    emit stopsChanged();
    maybeReroute(m_lastLat, m_lastLng, m_lastHeading, now(), /*manual=*/true);
}

QVariantList Navigator::journeyTraffic() const
{
    QVariantList out;
    if (m_totalLength <= 0) return out;
    for (const QVariant &v : m_journeyTraffic) {
        const QVariantMap t = v.toMap();
        const qreal from = t.value(QStringLiteral("from")).toDouble();
        const qreal to = t.value(QStringLiteral("to")).toDouble();
        if (to <= m_traveled || to <= from) continue;
        out.append(QVariantMap{{QStringLiteral("start"), qBound(qreal(0), qMax(from, m_traveled) / m_totalLength, qreal(1))},
                               {QStringLiteral("end"), qBound(qreal(0), to / m_totalLength, qreal(1))},
                               {QStringLiteral("level"), t.value(QStringLiteral("level"))}});
    }
    return out;
}

// The journey bar follows a rolling 50-mile window, then the remaining
// route, and finally a fixed one-mile arrival scale. Distances are metres.
qreal Navigator::journeyBarLookAhead() const
{
    return qBound(qreal(0), m_remainingDistance, qreal(80467.2));
}

qreal Navigator::journeyBarProgress() const
{
    return qBound(qreal(0), qreal(1) - m_remainingDistance / qreal(1609.344), qreal(1));
}

QVariantList Navigator::journeyBarTraffic() const
{
    QVariantList out;
    if (m_totalLength <= 0 || m_remainingDistance <= 0) return out;
    const qreal remaining = qBound(qreal(0), m_remainingDistance, m_totalLength);
    const qreal traveled = m_totalLength - remaining;
    const qreal span = qBound(qreal(1609.344), remaining, qreal(80467.2));
    const qreal origin = remaining <= qreal(1609.344)
            ? m_totalLength - span : traveled;
    const qreal end = qMin(m_totalLength, origin + span);
    for (const QVariant &v : m_journeyTraffic) {
        const QVariantMap t = v.toMap();
        const qreal from = qMax(traveled, qreal(t.value(QStringLiteral("from")).toDouble()));
        const qreal to = qMin(end, qreal(t.value(QStringLiteral("to")).toDouble()));
        if (to <= from) continue;
        out.append(QVariantMap{
            {QStringLiteral("start"), qBound(qreal(0), (from - origin) / span, qreal(1))},
            {QStringLiteral("end"), qBound(qreal(0), (to - origin) / span, qreal(1))},
            {QStringLiteral("level"), t.value(QStringLiteral("level"))}});
    }
    return out;
}

qreal Navigator::nextCongestionDistance() const
{
    qreal best = -1;
    for (const QVariant &v : m_journeyTraffic) {
        const QVariantMap t = v.toMap();
        if (t.value(QStringLiteral("to")).toDouble() <= m_traveled) continue;
        const qreal distance = qMax(qreal(0), qreal(t.value(QStringLiteral("from")).toDouble() - m_traveled));
        if (best < 0 || distance < best) best = distance;
    }
    return best;
}

void Navigator::updateDerivedProperties()
{
    if (m_maneuvers.isEmpty())
        return;

    const qreal curDist = m_maneuvers[m_stepIndex].distanceAlong;
    m_distanceToManeuver = qMax(qreal(0), curDist - m_traveled);

    m_hasThen = m_stepIndex + 1 < m_maneuvers.size()
            && (m_maneuvers[m_stepIndex + 1].distanceAlong - curDist) < kThenPreviewGap;

    const qreal prevDist = m_stepIndex > 0 ? m_maneuvers[m_stepIndex - 1].distanceAlong : 0.0;
    const qreal segLen = curDist - prevDist;
    const qreal fraction = segLen > 1e-6 ? qBound(qreal(0), (m_traveled - prevDist) / segLen, qreal(1)) : 1.0;
    const int prevDuration = m_stepIndex > 0 ? m_maneuvers[m_stepIndex - 1].duration : 0;
    qreal remaining = prevDuration * (1.0 - fraction);
    for (int k = m_stepIndex; k < m_maneuvers.size() - 1; ++k)
        remaining += m_maneuvers[k].duration;
    m_rawRemainingSeconds = remaining;
    m_remainingSeconds = int(qMax(qreal(0), remaining * m_trafficTimeScale) + 0.5);
    m_remainingDistance = qMax(qreal(0), m_totalLength - m_traveled);

    emit maneuverChanged();
}

void Navigator::checkAnnouncements(qint64 /*tsMs*/)
{
    // The final maneuver ("arrive") is announced through arrived() instead.
    if (m_stepIndex < 0 || m_stepIndex >= m_maneuvers.size() - 1)
        return;

    qreal farM, nearM, nowM;
    if (m_mode == QStringLiteral("car")) {
        if (m_lastSpeed * 3.6 > 80.0) {
            farM = 1500; nearM = 400; nowM = qMax(qreal(30), qreal(5) * qreal(m_lastSpeed));
        } else {
            farM = 300; nearM = 100; nowM = 30;
        }
    } else {
        farM = 60; nearM = 12; nowM = 5;
    }

    const QString text = m_maneuvers[m_stepIndex].instruction;
    if (!m_announcedNow[m_stepIndex] && m_distanceToManeuver <= nowM) {
        m_announcedFar[m_stepIndex] = m_announcedNear[m_stepIndex] = m_announcedNow[m_stepIndex] = true;
        emit announce(text, QStringLiteral("now"));
    } else if (!m_announcedNear[m_stepIndex] && m_distanceToManeuver <= nearM) {
        m_announcedFar[m_stepIndex] = m_announcedNear[m_stepIndex] = true;
        emit announce(text, QStringLiteral("near"));
    } else if (!m_announcedFar[m_stepIndex] && m_distanceToManeuver <= farM) {
        m_announcedFar[m_stepIndex] = true;
        emit announce(text, QStringLiteral("far"));
    }
}

qreal Navigator::offRouteThreshold(qreal accuracyM) const
{
    return qMax(qreal(25.0), qreal(1.5) * accuracyM);
}

void Navigator::checkOffRoute(qreal perpDistance, qint64 tsMs)
{
    const bool was = m_offRoute;
    m_offRoute = perpDistance > offRouteThreshold(m_lastAccuracy);
    if (m_offRoute) {
        if (m_offRouteSinceMs < 0)
            m_offRouteSinceMs = tsMs;
    } else {
        m_offRouteSinceMs = -1;
    }
    if (was != m_offRoute)
        emit stateChanged();
}

// Projects (lat,lng) onto the current m_coords/m_cumDist polyline, updating
// m_lastMatchPoint and m_traveled, and returns the perpendicular distance to
// the matched segment. Shared by plain car/walk/bike guidance and by a
// transit walking leg (which loads its own coords into these same members
// for the duration of that leg — see loadWalkLegIntoRouteState).
qreal Navigator::matchPositionToRoute(double lat, double lng)
{
    // Windowed search: only project against segments within 50 m behind and
    // 600 m ahead of the last match, so a long route stays cheap to match
    // against and a stale match can't jump to a far-away, coincidentally
    // close bit of the route (e.g. a road the route crosses twice).
    const bool local = m_mode == QLatin1String("car") && routingProvider() == QLatin1String("Valhalla");
    const qreal lastDist = local ? m_traveled : m_cumDist.isEmpty() ? 0 : m_cumDist[qBound(0, m_lastMatchPoint, m_cumDist.size() - 1)];
    const bool courseReliable = local && m_lastSpeed >= 4.0 && m_lastAccuracy >= 0
        && m_lastAccuracy <= 20 && m_lastHeading >= 0 && m_lastHeading < 360;
    const qreal threshold = offRouteThreshold(m_lastAccuracy);
    const qreal winLo = qMax(qreal(0), lastDist - 50);
    const qreal winHi = lastDist + 600.0;

    int loIdx = 0, hiIdx = m_coords.size() - 2;
    for (int i = 0; i < m_coords.size() - 1; ++i) {
        loIdx = i;
        if (m_cumDist[i + 1] >= winLo)
            break;
    }
    for (int i = m_coords.size() - 2; i >= 0; --i) {
        hiIdx = i;
        if (m_cumDist[i] <= winHi)
            break;
    }
    if (hiIdx < loIdx)
        hiIdx = loIdx;

    qreal bestPerp = -1, bestDistAlong = m_traveled;
    double bestScore = -1;
    double bestLat = lat, bestLng = lng;
    int bestSeg = m_lastMatchPoint;
    for (int i = loIdx; i <= hiIdx && i < m_coords.size() - 1; ++i) {
        const auto &a = m_coords[i], &b = m_coords[i+1];
        const auto proj = local
            ? NavGeo::projectOntoWindow(lat, lng, a.first, a.second, b.first, b.second,
                                        m_cumDist[i], m_cumDist[i+1], winLo, winHi)
            : NavGeo::projectOntoSegment(lat, lng, a.first, a.second, b.first, b.second);
        const qreal distAlong = m_cumDist[i] + proj.distanceFromStart;
        const bool hasBearing = m_cumDist[i+1] - m_cumDist[i] > 0.5;
        const double angle = courseReliable && hasBearing
            ? NavGeo::angleDiff(m_lastHeading, NavGeo::bearingDegrees(a.first, a.second,b.first,b.second)) : 0.0;
        const double score = local && proj.perpDistance <= threshold
            ? NavGeo::routeMatchScore(proj.perpDistance, distAlong, m_traveled, angle, courseReliable && hasBearing)
            : proj.perpDistance;
        // A preference must never select a point outside the corridor instead
        // of an eligible point inside it.
        const bool inside = proj.perpDistance <= threshold;
        const bool bestInside = bestPerp >= 0 && bestPerp <= threshold;
        if (bestPerp < 0 || (local && inside != bestInside ? inside : score < bestScore)) {
            bestScore = score;
            bestPerp = proj.perpDistance;
            bestDistAlong = distAlong;
            bestLat = proj.lat;
            bestLng = proj.lng;
            bestSeg = i;
        }
    }
    m_lastMatchPoint = bestSeg;
    m_snappedLat = bestLat;
    m_snappedLng = bestLng;
    // Zero-length segments (a duplicated last point) have no direction.
    if (bestSeg >= 0 && bestSeg + 1 < m_coords.size() && m_cumDist[bestSeg + 1] - m_cumDist[bestSeg] > 0.5)
        m_snappedHeading = NavGeo::bearingDegrees(m_coords[bestSeg].first, m_coords[bestSeg].second,
                                                  m_coords[bestSeg + 1].first, m_coords[bestSeg + 1].second);
    // Progress never runs backwards: GPS jitter can project slightly behind
    // the last match, but the trip itself only moves forward.
    m_traveled = qMin(m_totalLength, qMax(m_traveled, bestDistAlong));
    return bestPerp;
}

void Navigator::positionLost()
{
    if (m_state != QLatin1String("guiding") || m_mode == QLatin1String("transit"))
        return;
    invalidateTraffic();
    ++m_rerouteGeneration;
    if (m_rerouting) dropFailedStop();
    cancelJourneyEdit();
    m_journeyPassenger = false;
    m_rerouting = false;
    m_snapped = false;
    m_offRoute = false;
    m_offRouteSinceMs = -1;
    m_lastSpeed = -1;
    m_state = QStringLiteral("waitingForGps");
    emit snappedChanged();
    emit maneuverChanged();
    emit stateChanged();
}

void Navigator::updatePosition(double lat, double lng, double accuracyM,
                               double speedMps, double headingDeg, qint64 timestampMs)
{
    if (m_state == QStringLiteral("idle") || m_state == QStringLiteral("arrived")
            || m_state == QStringLiteral("error"))
        return;

    const qint64 ts = timestampMs >= 0 ? timestampMs : now();
    m_lastLat = lat; m_lastLng = lng; m_lastHeading = headingDeg;
    m_lastSpeed = speedMps; m_lastAccuracy = accuracyM;
    if (accuracyM < 0 || accuracyM > 35 || speedMps < 0) clearJourneyPassenger();

    if (m_mode == QStringLiteral("transit")) {
        updateTransitPosition(lat, lng, accuracyM, speedMps, ts);
        return;
    }
    if (m_coords.size() < 2)
        return;

    const qreal previousProgress = m_traveled;
    const int previousMatch = m_lastMatchPoint;
    const qreal bestPerp = matchPositionToRoute(lat, lng);
    const qreal threshold = offRouteThreshold(m_lastAccuracy);
    // Trust course only for a moving car with a reasonably accurate fix.
    // At a missed turn, projection can clamp to the junction and falsely
    // report that the maneuver has been completed.
    const bool reliableCourse = m_mode == QLatin1String("car")
            && speedMps >= 4.0 && accuracyM >= 0 && accuracyM <= 20
            && headingDeg >= 0 && headingDeg < 360;
    bool wrongCourse = false;
    if (reliableCourse && bestPerp >= 0 && bestPerp <= threshold) {
        const qreal angle = NavGeo::angleDiff(headingDeg, m_snappedHeading);
        wrongCourse = angle > 120 && bestPerp > 5;
        if (m_stepIndex < m_maneuvers.size() - 1 && bestPerp > qMax(qreal(12), qreal(1.5) * qreal(accuracyM))) {
            const qreal junction = m_maneuvers[m_stepIndex].distanceAlong;
            if (qAbs(m_traveled - junction) < 5) {
                for (int i = m_lastMatchPoint; i + 1 < m_coords.size(); ++i) {
                    if (m_cumDist[i] + 0.5 < junction || m_cumDist[i + 1] - m_cumDist[i] < 0.5)
                        continue;
                    const double outgoing = NavGeo::bearingDegrees(m_coords[i].first, m_coords[i].second,
                                                                      m_coords[i + 1].first, m_coords[i + 1].second);
                    if (NavGeo::angleDiff(headingDeg, outgoing) > 70)
                        wrongCourse = true;
                    break;
                }
            }
        }
    }
    m_snapped = bestPerp >= 0 && bestPerp <= threshold && !wrongCourse;
    if (!m_snapped) {
        // A rejected fix must not advance progress or the matching window.
        m_traveled = previousProgress;
        m_lastMatchPoint = previousMatch;
    }
    const bool wasOffRoute = m_offRoute;
    checkOffRoute(wrongCourse ? threshold + 1 : bestPerp, ts);
    const bool pendingMissedStop = m_mode == QLatin1String("car") && !m_stops.isEmpty()
            && !m_stopDistances.isEmpty() && m_traveled > m_stopDistances.first()+100;
    if (!m_offRoute && !pendingMissedStop && m_routeRetryPending) {
        m_routeRetryPending = false;
        m_failedReroutes = 0;
        m_retryAfterMs = -1;
        emit stateChanged();
    }
    if (wasOffRoute != m_offRoute)
        qInfo("Navigation: off route %d, deviation %.1f m, accuracy %.1f m, course mismatch %d",
              int(m_offRoute), double(bestPerp), accuracyM, int(wrongCourse));
    emit snappedChanged();
    if (m_snapped && !m_rerouting) {
        if (m_mode == QLatin1String("car")) {
            // Require a little progress beyond a maneuver, not merely
            // projection onto its junction point.
            while (m_stepIndex < m_maneuvers.size() - 1
                   && m_traveled > m_maneuvers[m_stepIndex].distanceAlong + 5.0)
                ++m_stepIndex;
        } else {
            advanceStepPointer();
        }
        checkStopsReached(lat, lng);
    }
    updateDerivedProperties();

    if (m_state == QStringLiteral("waitingForGps")) {
        m_state = QStringLiteral("guiding");
        emit stateChanged();
    }

    if (m_snapped && !m_offRoute && !m_rerouting && (m_mode != QLatin1String("car") || m_stops.isEmpty()) && m_stepIndex == m_maneuvers.size() - 1
            && m_distanceToManeuver <= kArrivalRadius
            && NavGeo::metersBetween(lat, lng, m_coords.last().first, m_coords.last().second) <= kArrivalRadius) {
        invalidateTraffic();
        if (m_incidents) m_incidents->clear();
        m_state = QStringLiteral("arrived");
        m_rerouting = false;
        emit stateChanged();
        emit announce(tr("You have arrived"), QStringLiteral("arrived"));
        emit arrived();
        return;
    }

    if (m_snapped && !m_rerouting)
        checkAnnouncements(ts);
    const qint64 delay = bestPerp > kFarOffRouteFactor * offRouteThreshold(m_lastAccuracy)
            ? kFarOffRouteDelayMs : kOffRouteDelayMs;
    const bool missedStop = m_mode == QLatin1String("car") && m_snapped && !m_stops.isEmpty()
            && !m_stopDistances.isEmpty() && m_traveled > m_stopDistances.first()+100
            && m_lastAccuracy >= 0 && m_lastAccuracy <= 20;
    if (!m_rerouting && (missedStop || (m_offRoute && m_offRouteSinceMs >= 0 && ts - m_offRouteSinceMs >= delay)))
        maybeReroute(lat, lng, headingDeg, ts);
    m_lastTrafficFix = ts;
    if (m_fasterSaving && !trafficOfferValid(ts)) dismissFasterRoute();
    if (m_offRoute && m_trafficPending) invalidateTraffic();
    maybeCheckTraffic(ts);
    if (m_incidents) emit incidentsChanged();
    if (m_incidents && m_mode == QLatin1String("car") && !m_rerouting)
        m_incidents->update(m_coords, m_cumDist, m_traveled);
}

void Navigator::maybeReroute(double lat, double lng, double headingDeg, qint64 tsMs, bool manual)
{
    if (m_rerouting || m_state != QLatin1String("guiding")) return;
    if (!manual) {
        // A stationary car marginally outside the road geometry should not
        // consume the entire reroute allowance without moving.
        if (m_mode == QLatin1String("car") && m_rerouteCount > 0
                && m_lastSpeed >= 0 && m_lastSpeed < 1.0 && !m_routeRetryPending) return;
        if (m_retryAfterMs >= 0 && tsMs < m_retryAfterMs) return;
        if (m_rerouteCount >= kRerouteMaxCount)
            return;
        if (m_lastRerouteMs >= 0 && tsMs - m_lastRerouteMs < kRerouteCooldownMs)
            return;
    }
    invalidateTraffic();
    m_lastTrafficCheck = tsMs;
    m_lastRerouteMs = tsMs;
    ++m_rerouteCount;
    qInfo("Navigation: requesting reroute, attempt %d", m_rerouteCount);
    m_rerouting = true;
    m_routeRetryPending = false;
    emit stateChanged();
    emit announce(tr("Recalculating route…"), QStringLiteral("rerouting"));

    const int courseArg = (m_mode == QStringLiteral("car") && m_lastSpeed >= 4.0
                           && m_lastAccuracy >= 0 && m_lastAccuracy <= 20
                           && headingDeg >= 0 && headingDeg < 360) ? int(headingDeg) : -1;
    const bool tomtom = m_mode == QLatin1String("car") && m_itinerary.value(QStringLiteral("provider")).toString() == QLatin1String("tomtom");
    const bool valhalla = m_mode == QLatin1String("car") && routingProvider() == QLatin1String("Valhalla");
    // Alternate an unconstrained retry with the preferred heading-aware
    // request following failures; never change TomTom's course argument.
    const int hereCourse = (m_failedReroutes % 2 == 1) ? -1 : courseArg;
    if (m_requester)
        m_requester(lat, lng, tomtom ? courseArg : hereCourse);

    if (!m_client || !m_settings) {
        // Test-only Navigators built without real collaborators: the spy
        // above already observed the attempt, nothing else to do.
        m_rerouting = false;
        dropFailedStop();
        cancelJourneyEdit();
        emit stateChanged();
        return;
    }
    if (!m_client->fixtureMode() && !valhalla && (tomtom ? m_settings->tomtomApiKey().isEmpty() : !m_settings->hasHereKey())) {
        m_rerouting = false;
        dropFailedStop();
        cancelJourneyEdit();
        emit stateChanged();
        return;
    }

    const int gen = ++m_rerouteGeneration;
    const HereUrls::LatLng from{lat, lng};
    const auto &target=m_editingJourney ? m_proposedDestination : m_destination;
    const HereUrls::LatLng to{
        target.value(QStringLiteral("navLat"), target.value(QStringLiteral("lat"))).toDouble(),
        target.value(QStringLiteral("navLng"), target.value(QStringLiteral("lng"))).toDouble()
    };
    const QString mode = m_mode;
    QVector<HereUrls::LatLng> vias;
    for (const QVariantMap &stop : (m_editingJourney ? m_proposedStops : m_stops)) {
        vias.append({stop.value(QStringLiteral("navLat"), stop.value(QStringLiteral("lat"))).toDouble(),
                     stop.value(QStringLiteral("navLng"), stop.value(QStringLiteral("lng"))).toDouble()});
    }
    const QString variant = mode == QStringLiteral("bicycle") && m_variant == QStringLiteral("green")
            ? QStringLiteral("fast") : m_variant;
    qInfo("Navigation: %s reroute, moving=%d, heading constraint=%d, failures=%d",
          qPrintable(routingProvider()), int(m_lastSpeed >= 4.0),
          int((tomtom ? courseArg : hereCourse) >= 0), m_failedReroutes);
    // Keep the preferences of the route being driven, not new settings.
    const auto avoidances = m_itinerary.value("valhallaAvoidances").toStringList();
    const QUrl url = valhalla ? HereUrls::valhallaDriving(from, to, vias, m_settings->lang(), 0, hereCourse, avoidances)
            : tomtom ? HereUrls::tomtomRoute(m_settings->tomtomApiKey(), from, to, m_settings->lang(), 0, courseArg, vias)
            : HereUrls::route(m_settings->hereApiKey(), mode, from, to, m_settings->lang(), m_settings->units(),
                              0, hereCourse, vias,
                              mode == QStringLiteral("bicycle") && variant == QStringLiteral("short")
                                      ? QStringLiteral("short") : QString());
    const bool avoiding = !valhalla && !tomtom && mode == QStringLiteral("car") && !m_avoidSegments.isEmpty();
    const QString fixture = mode == QStringLiteral("bicycle") && !variant.isEmpty() && variant != QStringLiteral("fast")
            ? QStringLiteral("route_bicycle_") + variant
            : avoiding ? QStringLiteral("route_car_avoid") : QStringLiteral("route_") + mode;
    auto reroutedCb = [this, gen, mode, variant, tomtom, valhalla, avoidances, to, lat, lng, tsMs](bool ok, const QJsonObject &json, const QString &) {
        if (gen != m_rerouteGeneration)
            return;
        QVariantList items = !ok ? QVariantList()
                : valhalla ? ItineraryParser::parseValhallaDriving(json)
                : tomtom ? ItineraryParser::parseTomtom(json) : ItineraryParser::parseRoutes(json, mode);
        if (valhalla) {
            // A reroute must retain all pending stops in order.
            const auto pending = m_editingJourney ? m_proposedStops : m_stops;
            QVariantList requested;
            for (const auto &stop : pending) requested.append(stop);
            if (!items.isEmpty()) {
                const auto route = items.first().toMap();
                const auto coords = route.value("coordinates").toList();
                const auto end = coords.isEmpty() ? QGeoCoordinate() : coords.last().value<QGeoCoordinate>();
                const QGeoCoordinate destination(to.lat, to.lng);
                if (!ItineraryParser::matchesVias(route, requested) || !end.isValid()
                        || !destination.isValid() || destination.distanceTo(end) > 150)
                    items.clear();
            }
        }
        if (!items.isEmpty()) {
            QVariantMap first = items.first().toMap();
            first[QStringLiteral("variant")] = variant;
            first[QStringLiteral("avoidSegments")] = m_avoidSegments;
            if (valhalla) first["valhallaAvoidances"] = avoidances;
            items[0] = first;
        }
        const bool usable = ok && !items.isEmpty()
                && items.first().toMap().value(QStringLiteral("coordinates")).toList().size() >= 2;
        if (!usable)
            qWarning("Navigation: %s reroute returned %s",
                     qPrintable(routingProvider()), ok ? "no usable route" : "request failure");
        qInfo("Navigation: reroute response usable=%d, elapsed=%lld ms, vehicle movement=%.1f m",
              int(usable), static_cast<long long>(qMax(qint64(0), now()-tsMs)),
              double(NavGeo::metersBetween(lat,lng,m_lastLat,m_lastLng)));
        applyRerouteResult(usable, items);
    };
    if (avoiding)
        m_client->post(url, HereUrls::avoidSegmentsBody(m_avoidSegments), fixture, reroutedCb);
    else
        m_client->get(url, fixture, reroutedCb);
}

bool Navigator::worthwhileTrafficSaving(int baseline, int alternative)
{
    return baseline > 0 && alternative > 0 && baseline - alternative >= 180
            && qint64(baseline - alternative) * 100 >= qint64(baseline) * 5;
}

void Navigator::dismissFasterRoute()
{
    m_fasterRoute.clear();
    if (m_fasterSaving) {
        m_fasterSaving = 0;
        emit fasterRouteChanged();
    }
}

void Navigator::invalidateTraffic()
{
    ++m_trafficGeneration;
    m_trafficPending = false;
    dismissFasterRoute();
}

bool Navigator::trafficOfferValid(qint64 ts) const
{
    return m_settings && m_settings->trafficReroute() != QLatin1String("off")
            && m_state == QLatin1String("guiding") && !m_offRoute && !m_rerouting
            && m_snapped && m_trafficOriginTime >= 0 && ts >= m_trafficOriginTime
            && ts - m_trafficOriginTime <= 30000 && m_lastTrafficFix >= 0
            && ts - m_lastTrafficFix <= 5000
            && m_traveled - m_trafficOriginProgress < 500;
}

void Navigator::acceptFasterRoute()
{
    if (!m_fasterSaving || !trafficOfferValid(now())) {
        dismissFasterRoute();
        return;
    }
    const QVariantMap route = m_fasterRoute;
    invalidateTraffic();
    applyRerouteResult(true, QVariantList{route});
}

void Navigator::maybeCheckTraffic(qint64 ts)
{
    if (!m_settings || !m_client || m_client->fixtureMode() || m_simClockOn
            || m_settings->trafficReroute() == QLatin1String("off")
            || m_mode != QLatin1String("car") || m_state != QLatin1String("guiding") || !m_stops.isEmpty())
        return;
    // Valhalla has no comparable live traffic feed in this configuration.
    if (routingProvider() == QLatin1String("Valhalla")) return;
    const bool tomtom = routingProvider() == QLatin1String("TomTom");
    if (tomtom ? m_settings->tomtomApiKey().isEmpty() : !m_settings->hasHereKey()) return;
    if (m_lastTrafficCheck < 0) { m_lastTrafficCheck = ts; return; }
    if (ts - m_lastTrafficCheck < 300000 || m_trafficPending || m_fasterSaving
            || !m_snapped || m_offRoute || m_rerouting || m_remainingSeconds < 180
            || m_lastAccuracy < 0 || m_lastAccuracy > 20 || m_distanceToManeuver < 150)
        return;
    if (m_lastMatchPoint < 0 || m_lastMatchPoint + 1 >= m_coords.size()) return;
    if (!tomtom) { checkHereTraffic(ts); return; }
    // Reconstruct the untravelled geometry, beginning at the snapped fix.
    QJsonArray points;
    auto append = [&points](double lat, double lng) {
        points.append(QJsonObject{{QStringLiteral("latitude"), lat}, {QStringLiteral("longitude"), lng}});
    };
    append(m_snappedLat, m_snappedLng);
    for (int i = m_lastMatchPoint + 1; i < m_coords.size(); ++i)
        append(m_coords[i].first, m_coords[i].second);
    if (points.size() < 2) return;
    QUrl url = HereUrls::tomtomRoute(m_settings->tomtomApiKey(),
            {m_snappedLat, m_snappedLng}, {m_coords.last().first, m_coords.last().second},
            m_settings->lang(), 1);
    QUrlQuery query(url);
    query.addQueryItem(QStringLiteral("alternativeType"), QStringLiteral("betterRoute"));
    query.addQueryItem(QStringLiteral("minDeviationDistance"), QStringLiteral("1000"));
    url.setQuery(query);
    const QByteArray body = QJsonDocument(QJsonObject{{QStringLiteral("supportingPoints"), points}}).toJson(QJsonDocument::Compact);
    m_lastTrafficCheck = ts;
    m_trafficOriginTime = ts;
    m_trafficOriginProgress = m_traveled;
    m_trafficOriginRawSeconds = m_rawRemainingSeconds;
    m_trafficPending = true;
    const int gen = ++m_trafficGeneration;
    m_client->post(url, body, QStringLiteral("traffic_recheck"), [this, gen](bool ok, const QJsonObject &json, const QString &) {
        if (gen != m_trafficGeneration) return;
        m_trafficPending = false;
        if (!ok || !trafficOfferValid(now())) return;
        // TomTom explicitly returns the reconstructed reference first.
        // Parse separately so a malformed reference cannot shift an alternative into slot zero.
        const QJsonArray routes = json.value(QStringLiteral("routes")).toArray();
        if (routes.isEmpty()) return;
        const int baseline = routes.at(0).toObject().value(QStringLiteral("summary")).toObject()
                .value(QStringLiteral("travelTimeInSeconds")).toInt();
        if (baseline <= 0 || m_trafficOriginRawSeconds <= 0) return;
        // Use the reconstructed reference route, never an unaccepted alternative.
        // Scale the original remaining maneuver durations so subsequent fixes
        // consume the updated estimate instead of restoring the original ETA.
        m_trafficTimeScale = qreal(baseline) / m_trafficOriginRawSeconds;
        const QJsonValue delay = routes.at(0).toObject().value(QStringLiteral("summary")).toObject()
                .value(QStringLiteral("trafficDelayInSeconds"));
        if (delay.isDouble() && delay.toInt(-1) >= 0)
            m_currentTrafficDelay = delay.toInt();
        // The reference is reconstructed from the untravelled route. Map
        // its congestion ranges onto the original remaining route by distance.
        const QVariantList reference = ItineraryParser::parseTomtom(QJsonObject{
                {QStringLiteral("routes"), QJsonArray{routes.at(0)}}});
        if (!reference.isEmpty()) {
            refreshJourneyTraffic(reference.first().toMap());
        }
        updateDerivedProperties();
        if (routes.size() < 2) return;
        const QVariantList alternatives = ItineraryParser::parseTomtom(QJsonObject{
                {QStringLiteral("routes"), QJsonArray{routes.at(1)}}});
        if (alternatives.isEmpty()) return;
        const QVariantMap alternative = alternatives.first().toMap();
        const int duration = alternative.value(QStringLiteral("duration")).toInt();
        if (!worthwhileTrafficSaving(baseline, duration)) return;
        m_fasterRoute = alternative;
        m_fasterSaving = baseline - duration;
        emit fasterRouteChanged();
        if (m_settings->trafficReroute() == QLatin1String("auto")) acceptFasterRoute();
    });
}

bool Navigator::refreshJourneyTraffic(const QVariantMap &ref)
{
    const QVariantList coords = ref.value(QStringLiteral("coordinates")).toList();
    QVector<qreal> distances;
    qreal total = 0;
    for (int i = 0; i < coords.size(); ++i) {
        if (i > 0) total += coords[i-1].value<QGeoCoordinate>().distanceTo(coords[i].value<QGeoCoordinate>());
        distances.append(total);
    }
    const qreal remaining = m_totalLength - m_trafficOriginProgress;
    if (total <= 0 || remaining <= 0 || qAbs(total - remaining) > qMax(qreal(200), remaining * qreal(0.05)))
        return false;
    QVariantList refreshed;
    for (const QVariant &v : ref.value(QStringLiteral("traffic")).toList()) {
        const QVariantMap t = v.toMap();
        const int start = t.value(QStringLiteral("start"), -1).toInt();
        const int end = t.value(QStringLiteral("end"), -1).toInt();
        if (start < 0 || end <= start || end >= distances.size()) continue;
        refreshed.append(QVariantMap{
            {QStringLiteral("from"), m_trafficOriginProgress + remaining * distances[start] / total},
            {QStringLiteral("to"), m_trafficOriginProgress + remaining * distances[end] / total},
            {QStringLiteral("level"), t.value(QStringLiteral("level"))}});
    }
    m_journeyTraffic = refreshed;
    return true;
}

void Navigator::checkHereTraffic(qint64 ts)
{
    // Refresh the actual route by handle; never use a newly calculated route
    // as the baseline. An expired/missing handle leaves existing guidance alone.
    m_lastTrafficCheck = ts;
    const QString handle = m_itinerary.value(QStringLiteral("routeHandle")).toString();
    if (handle.isEmpty()) return;
    m_trafficOriginTime = ts;
    m_trafficOriginProgress = m_traveled;
    m_trafficOriginRawSeconds = m_rawRemainingSeconds;
    m_trafficPending = true;
    const int gen = ++m_trafficGeneration;
    const HereUrls::LatLng from{m_snappedLat, m_snappedLng};
    const HereUrls::LatLng to{m_coords.last().first, m_coords.last().second};
    QVector<HereUrls::LatLng> vias;
    for (const QVariantMap &stop : m_stops) {
        vias.append({stop.value(QStringLiteral("navLat"), stop.value(QStringLiteral("lat"))).toDouble(),
                     stop.value(QStringLiteral("navLng"), stop.value(QStringLiteral("lng"))).toDouble()});
    }
    const int course = m_lastHeading >= 0 ? int(m_lastHeading) % 360 : -1;
    const QUrl alternativeUrl = HereUrls::route(m_settings->hereApiKey(), QStringLiteral("car"),
            from, to, m_settings->lang(), m_settings->units(), 0, course, vias,
            QString(), !m_avoidSegments.isEmpty());
    QUrl refreshUrl = alternativeUrl;
    refreshUrl.setPath(QStringLiteral("/v8/routes/") + handle);
    QUrlQuery query(refreshUrl);
    query.removeAllQueryItems(QStringLiteral("destination"));
    query.removeAllQueryItems(QStringLiteral("via"));
    query.removeAllQueryItems(QStringLiteral("origin"));
    query.addQueryItem(QStringLiteral("origin"), QString::number(from.lat, 'f', 6) + QLatin1Char(',')
                       + QString::number(from.lng, 'f', 6) + QStringLiteral(";radius=20"));
    refreshUrl.setQuery(query);
    m_client->get(refreshUrl, QStringLiteral("traffic_here_reference"),
        [this, gen, alternativeUrl](bool ok, const QJsonObject &json, const QString &) {
        if (gen != m_trafficGeneration) return;
        if (!ok || !trafficOfferValid(now())) { m_trafficPending = false; return; }
        const QVariantList refs = ItineraryParser::parseRoutes(json, QStringLiteral("car"));
        if (refs.isEmpty()) { m_trafficPending = false; return; }
        const QVariantMap ref = refs.first().toMap();
        const int baseline = ref.value(QStringLiteral("duration")).toInt();
        if (baseline <= 0 || m_trafficOriginRawSeconds <= 0 || !refreshJourneyTraffic(ref)) {
            m_trafficPending = false;
            return;
        }
        m_trafficTimeScale = qreal(baseline) / m_trafficOriginRawSeconds;
        m_currentTrafficDelay = qMax(0, ref.value(QStringLiteral("trafficDelay")).toInt());
        const QString newHandle = ref.value(QStringLiteral("routeHandle")).toString();
        if (!newHandle.isEmpty()) m_itinerary[QStringLiteral("routeHandle")] = newHandle;
        updateDerivedProperties();
        auto compare = [this, gen, baseline](bool success, const QJsonObject &response, const QString &) {
            if (gen != m_trafficGeneration) return;
            m_trafficPending = false;
            if (!success || !trafficOfferValid(now())) return;
            const QVariantList routes = ItineraryParser::parseRoutes(response, QStringLiteral("car"));
            if (routes.isEmpty()) return;
            QVariantMap alternative = routes.first().toMap();
            if (alternative.value(QStringLiteral("coordinates")).toList().size() < 2 ||
                alternative.value(QStringLiteral("actions")).toList().size() < 2) return;
            const int duration = alternative.value(QStringLiteral("duration")).toInt();
            if (!worthwhileTrafficSaving(baseline, duration)) return;
            alternative[QStringLiteral("variant")] = m_variant;
            alternative[QStringLiteral("avoidSegments")] = m_avoidSegments;
            m_fasterRoute = alternative;
            m_fasterSaving = baseline - duration;
            emit fasterRouteChanged();
            if (m_settings->trafficReroute() == QLatin1String("auto")) acceptFasterRoute();
        };
        if (!m_avoidSegments.isEmpty())
            m_client->post(alternativeUrl, HereUrls::avoidSegmentsBody(m_avoidSegments),
                           QStringLiteral("traffic_here_alternative"), compare);
        else
            m_client->get(alternativeUrl, QStringLiteral("traffic_here_alternative"), compare);
    });
}

void Navigator::retryReroute()
{
    if (m_state == QStringLiteral("idle") || m_state == QStringLiteral("error"))
        return;
    maybeReroute(m_lastLat, m_lastLng, m_lastHeading, now(), /*manual=*/true);
}

void Navigator::dropFailedStop()
{
    if (!m_addingStop)
        return;
    m_addingStop = false;
    if (m_addedStopIndex >= 0 && m_addedStopIndex < m_stops.size())
        m_stops.removeAt(m_addedStopIndex);
    emit stopsChanged();
    emit announce(tr("Couldn't add the stop"), QStringLiteral("stopFailed"));
}

void Navigator::applyRerouteResult(bool ok, const QVariantList &items)
{
    ok = ok && !items.isEmpty()
            && items.first().toMap().value(QStringLiteral("coordinates")).toList().size() >= 2;
    if (ok && m_mode == QLatin1String("car") && (m_editingJourney || !m_stops.isEmpty())) {
        QVariantList expected;
        for (const auto &p : (m_editingJourney ? m_proposedStops : m_stops)) expected.append(p);
        ok = ItineraryParser::matchesVias(items.first().toMap(),expected);
        if (ok && m_editingJourney) {
            const auto coords=items.first().toMap().value("coordinates").toList();
            const QGeoCoordinate dest(m_proposedDestination.value("navLat",m_proposedDestination.value("lat")).toDouble(),
                                      m_proposedDestination.value("navLng",m_proposedDestination.value("lng")).toDouble());
            const auto end=coords.last().value<QGeoCoordinate>();
            ok=end.isValid() && dest.distanceTo(end)<=75;
        }
        if (!ok) qWarning("Navigation: replacement route omitted requested stops");
    }
    if (!ok && m_editingJourney) {
        m_rerouteCount=qMax(0,m_rerouteCount-1);
        cancelJourneyEdit();
        m_rerouting=false;
        emit stateChanged();
        return;
    }
    if (!ok && m_rerouting && !m_addingStop) {
        // Both transport failures and empty/unusable successful responses
        // must back off rather than exhaust the successful-reroute quota.
        m_rerouteCount = qMax(0, m_rerouteCount - 1);
        m_failedReroutes = qMin(5, m_failedReroutes + 1);
        m_retryAfterMs = now() + qMin(120000, 5000 * (1 << m_failedReroutes));
        m_routeRetryPending = true;
    }
    m_rerouting = false;
    qInfo("Navigation: reroute %s", ok ? "succeeded" : "failed");
    if (!ok)
        dropFailedStop();
    if (ok) {
        m_failedReroutes = 0;
        m_retryAfterMs = -1;
        m_routeRetryPending = false;
        const bool editedJourney=m_editingJourney;
        if (editedJourney) {
            m_stops=m_proposedStops;
            m_destination=m_proposedDestination;
            m_editingJourney=false;
            m_proposedStops.clear();
            m_proposedDestination.clear();
        }
        QVariantMap newItinerary = items.first().toMap();
        if (m_mode == QLatin1String("car")) newItinerary[QStringLiteral("vias")]=stops();
        const bool addedStop = m_addingStop;
        m_addingStop = false;
        if (m_incidents) m_incidents->clear();
        rebuildFromItinerary(newItinerary);
        if (editedJourney) emit stopsChanged();
        // If a successful reroute still leaves the car outside the same
        // matching corridor, avoid repeatedly buying equivalent routes.
        // Do not change the snap threshold or mark the vehicle on-route.
        bool replacementMatches = true;
        if (m_mode == QLatin1String("car") && m_lastRerouteMs >= 0
                && m_coords.size() >= 2) {
            const qreal deviation = matchPositionToRoute(m_lastLat, m_lastLng);
            const bool rematch = routingProvider() != QLatin1String("TomTom");
            replacementMatches = deviation >= 0 && deviation <= offRouteThreshold(m_lastAccuracy);
            if (rematch && replacementMatches && m_lastSpeed >= 4.0 &&
                    m_lastAccuracy >= 0 && m_lastAccuracy <= 20 &&
                    m_lastHeading >= 0 && m_lastHeading < 360 &&
                    deviation > 5 && NavGeo::angleDiff(m_lastHeading,m_snappedHeading)>120)
                replacementMatches = false;
            if (!replacementMatches) {
                // A moving vehicle may have passed the new route's first
                // junction while the request was in flight. Retry promptly
                // from its next fresh fix, not the obsolete request origin.
                const qint64 delay = rematch && m_lastSpeed >= 1.0 ? 3000 : 30000;
                m_retryAfterMs = now() + delay;
                m_routeRetryPending = true;
                if (rematch) {
                    m_offRoute = true;
                    m_offRouteSinceMs = now();
                }
                qInfo("Navigation: replacement route outside matching corridor, deviation %.1f m; retry delay %lld ms",
                      double(deviation), static_cast<long long>(delay));
            }
            if (rematch && replacementMatches) {
                // Keep the matched progress at response time, not the
                // request's origin. Never repeat a maneuver already passed.
                m_snapped = true;
                while (m_stepIndex < m_maneuvers.size()-1 &&
                       m_traveled > m_maneuvers[m_stepIndex].distanceAlong + 5.0)
                    ++m_stepIndex;
                updateDerivedProperties();
            } else {
                m_traveled = 0;
                m_lastMatchPoint = 0;
            }
            if (rematch) emit snappedChanged();
            else replacementMatches = true; // retain the existing TomTom announcement behavior
        }
        m_state = QStringLiteral("guiding");
        if (replacementMatches)
            emit announce(addedStop ? tr("Stop added") : tr("Route updated"),
                          addedStop ? QStringLiteral("stopAdded") : QStringLiteral("rerouted"));
        emit rerouted(newItinerary);
        emit maneuverChanged();
        if (m_incidents && m_mode == QLatin1String("car"))
            m_incidents->update(m_coords, m_cumDist, m_traveled);
    }
    emit stateChanged();
}

void Navigator::setTrafficIncidents(TrafficIncidents *incidents)
{
    if (m_incidents) disconnect(m_incidents,nullptr,this,nullptr);
    m_incidents=incidents;
    if (incidents) connect(incidents,&TrafficIncidents::changed,this,&Navigator::refreshIncidentMatches);
    if (incidents) {
        connect(incidents, &TrafficIncidents::nhVmsChanged, this, &Navigator::refreshJourneyReports);
        connect(incidents, &TrafficIncidents::nhRestrictionsChanged, this, &Navigator::refreshJourneyReports);
        connect(incidents, &TrafficIncidents::ukTrafficChanged, this, &Navigator::refreshJourneyReports);
        connect(incidents, &TrafficIncidents::streetWorksChanged, this, &Navigator::refreshJourneyReports);
    }
    refreshIncidentMatches();
}
void Navigator::refreshIncidentMatches()
{
    m_matchedIncidents=m_incidents ? TrafficIncidents::matchRoute(m_incidents->incidents(),m_coords,m_cumDist,m_traveled) : QVariantList();
    qInfo("Traffic incidents: route matching received=%d matched=%d",
          m_incidents ? m_incidents->incidents().size() : 0, m_matchedIncidents.size());
    refreshJourneyReports();
}
void Navigator::refreshJourneyReports()
{
    QVariantList candidates = m_matchedIncidents;
    if (m_mode == QLatin1String("car") && m_incidents) {
        candidates.append(TrafficIncidents::matchStreetWorks(m_incidents->streetWorks(),m_coords,m_cumDist,m_traveled));
        // Feed results are already matched to the request's route. Route
        // replacement cancels those requests and clears their results.
        auto appendNh = [&](const QVariantList &items, const QString &kind) {
            for (const auto &v : items) {
                auto item = v.toMap();
                if (!item.value(QStringLiteral("directionCompatible")).toBool()) continue;
                item.insert(QStringLiteral("type"), kind);
                item.insert(QStringLiteral("approximate"), true);
                item.insert(QStringLiteral("navigation_eligible"), false);
                item.insert(QStringLiteral("description"), item.value(QStringLiteral("locationDescription")).toString());
                candidates.append(item);
            }
        };
        appendNh(m_incidents->nhClosureItems(), QStringLiteral("nh_closure"));
        appendNh(m_incidents->nhSpeedItems(), QStringLiteral("nh_speed"));
        appendNh(m_incidents->nhVmsItems(), QStringLiteral("nh_vms"));
        // Road-wide NTIS observations are not lane guidance. Only fresh,
        // identified, direction-compatible points near the route qualify.
        QVariantList signalReports;
        const auto now=QDateTime::currentDateTimeUtc();
        for (const auto &v : m_incidents->ukSignals()) {
            const auto item=v.toMap();
            const auto expiry=QDateTime::fromString(item.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
            if (item.value(QStringLiteral("id")).toString().isEmpty() ||
                item.value(QStringLiteral("type")).toString()!=QLatin1String("nh_signal") ||
                !expiry.isValid() || expiry<=now) continue;
            signalReports.append(item);
        }
        appendNh(TrafficIncidents::matchNhRoute(signalReports,m_coords,m_cumDist,m_traveled),
                 QStringLiteral("nh_signal"));
    }
    m_journeyReports = TrafficIncidents::deduplicateJourneyReports(candidates);
    qInfo("Journey bar: general=%d streetworks=%d NH closures=%d NH speeds=%d NH signs=%d UK signals=%d candidates=%d deduplicated=%d",
          m_matchedIncidents.size(), m_incidents ? m_incidents->streetWorks().size() : 0,
          m_incidents ? m_incidents->nhClosureItems().size() : 0,
          m_incidents ? m_incidents->nhSpeedItems().size() : 0,
          m_incidents ? m_incidents->nhVmsItems().size() : 0,
          m_incidents ? m_incidents->ukSignals().size() : 0,
          candidates.size(), m_journeyReports.size());
    std::sort(m_journeyReports.begin(), m_journeyReports.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("along")).toDouble()
             < b.toMap().value(QStringLiteral("along")).toDouble();
    });
    emit incidentsChanged();
}
QVariantList Navigator::journeyBarIncidents() const
{
    QVariantList out;
    if (m_state!=QLatin1String("guiding") || m_offRoute || m_rerouting || m_remainingDistance<=0) return out;
    const qreal span=qBound(qreal(1609.344),m_remainingDistance,qreal(80467.2));
    const qreal origin=m_remainingDistance<=qreal(1609.344)?m_totalLength-span:m_traveled;
    for (const QVariant &v:m_journeyReports) {
        auto item=v.toMap();
        bool validAlong=false;
        double along=item.value(QStringLiteral("along")).toDouble(&validAlong);
        if (!validAlong || !qIsFinite(along) || along<m_traveled || along>origin+span) continue;
        const auto expiry=QDateTime::fromString(item.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
        if (expiry.isValid() && expiry<=QDateTime::currentDateTimeUtc()) continue;
        if ((item.value(QStringLiteral("type")).toString()==QLatin1String("nh_signal") ||
             item.value(QStringLiteral("type")).toString()==QLatin1String("sm_roadworks")) && !expiry.isValid()) continue;
        if (item.contains(QStringLiteral("possibleClosureOverlaps"))) {
            QVariantList fresh;
            const auto now=QDateTime::currentDateTimeUtc();
            for(const auto &v:item.value("possibleClosureOverlaps").toList()) {
                const auto report=v.toMap();
                const auto end=QDateTime::fromString(report.value("endTime").toString(),Qt::ISODate);
                if(end.isValid()&&end>now) fresh.append(report);
            }
            item.insert("possibleClosureOverlaps",fresh);
        }
        if (item.contains(QStringLiteral("corroboratingRestrictions"))) {
            QVariantList fresh;
            const auto now=QDateTime::currentDateTimeUtc();
            for (const auto &v:item.value(QStringLiteral("corroboratingRestrictions")).toList()) {
                const auto report=v.toMap();
                const auto end=QDateTime::fromString(report.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
                if (end.isValid() && end>now) fresh.append(report);
            }
            item.insert(QStringLiteral("corroboratingRestrictions"),fresh);
        }
        item.insert(QStringLiteral("fraction"),(along-origin)/span);
        item.insert(QStringLiteral("distance"),along-m_traveled);
        out.append(item);
    }
    return out;
}
