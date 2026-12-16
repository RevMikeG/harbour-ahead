#include <QStringList>
#include "TransitBoardController.h"
#include "ItineraryParser.h"
#include "OpenTransitParser.h"
#include <QDateTime>
#include <QSettings>
#include <QtMath>
#include <algorithm>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimeZone>
#include <QSet>
#include <QHash>
#include <QUrl>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>


TransitBoardController::TransitBoardController(QObject *parent) : QObject(parent)
{
    m_darwinServiceRefresh.setSingleShot(true);
    m_darwinServiceExpiry.setSingleShot(true);

    connect(&m_darwinServiceRefresh, &QTimer::timeout,
            this, &TransitBoardController::refreshService);

    connect(&m_darwinServiceExpiry, &QTimer::timeout,
            this, &TransitBoardController::expireDarwinService);

    m_serviceRetry.setSingleShot(true);
    connect(&m_serviceRetry,&QTimer::timeout,this,&TransitBoardController::fetchService);
    m_enrichmentExpiry.setSingleShot(true);

    connect(&m_enrichmentExpiry, &QTimer::timeout,
            this, [this]() {
        resetRailwayEnrichment();
        emit boardChanged();
    });

    m_boardRetry.setSingleShot(true);
    connect(&m_boardRetry,&QTimer::timeout,this,&TransitBoardController::fetchBoard);
    const auto saved = QSettings().value("transit/favouriteStops").toList();
    for (const auto &entry : saved) {
        const auto stop = entry.toMap();
        const QString id = stop.value("stopId").toString();
        if (id.isEmpty() || id.size()>1024 || stop.value("name").toString().isEmpty() || isFavourite(id)) continue;
        if (m_favourites.size() >= 100) break;
        m_favourites.append(stop);
    }
}

bool TransitBoardController::isFavourite(const QString &stopId) const
{
    if (stopId.isEmpty()) return false;
    for (const auto &entry : m_favourites)
        if (entry.toMap().value("stopId").toString() == stopId) return true;
    return false;
}

bool TransitBoardController::selectedFavourite() const
{
    return isFavourite(m_stop.value("stopId").toString());
}

void TransitBoardController::toggleFavourite(const QVariantMap &stop)
{
    const QString id = stop.value("stopId").toString();
    const QString name = stop.value("name").toString().trimmed();
    if (id.trimmed().isEmpty() || id.size()>1024 || name.isEmpty()) return;
    for (int i=0; i<m_favourites.size(); ++i) {
        if (m_favourites.at(i).toMap().value("stopId").toString() == id) {
            m_favourites.removeAt(i);
            QSettings().setValue("transit/favouriteStops",m_favourites);
            emit favouritesChanged();
            return;
        }
    }
    if (m_favourites.size()>=100) return;
    QVariantMap saved;
    for (const QString &key : {QString("stopId"),QString("name"),QString("modes"),QString("lat"),QString("lng"),QString("locality"),QString("provider"),QString("category")})
        if (stop.contains(key)) saved[key]=stop.value(key);
    m_favourites.append(saved);
    QSettings().setValue("transit/favouriteStops",m_favourites);
    emit favouritesChanged();
}

void TransitBoardController::openService(const QVariantMap &service)
{
    closeService();
    m_service = service;
    m_serviceBase.clear();

    syncSelectedService();

    refreshService();
}

void TransitBoardController::refreshService()
{
    if (m_serviceBusy || m_service.isEmpty()) return;
    m_serviceBusy = true;
    m_serviceError.clear();
    emit serviceChanged();
    fetchService();
}

void TransitBoardController::fetchService()
{
    if (m_service.isEmpty()) return;

    if (m_service.value("provider").toString() == "darwin") {
        refreshDarwinService();
        return;
    }

    const QString id = m_service.value("tripId").toString();
    const auto url = TransitousClient::tripUrl(id);
    if (url.isEmpty()) {
        m_serviceBusy = false;
        m_serviceError = tr("Service details are unavailable.");
        emit serviceChanged();
        return;
    }
    const int wait = m_serviceClient.requestWaitMs();
    if (wait > 0) {
        if (wait <= 5000) m_serviceRetry.start(wait+50);
        else {
            m_serviceBusy = false;
            m_serviceError = tr("Service updates temporarily limited. Please try again later.");
            emit serviceChanged();
        }
        return;
    }
    const auto generation = ++m_serviceGeneration;
    m_serviceReply = m_serviceClient.plan(url, [this,generation,id](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_serviceGeneration) return;
        m_serviceBusy = false;
        const auto details = ok ? ItineraryParser::parseTransitousTrip(json,id) : QVariantMap();
        if (!details.isEmpty()) m_serviceDetails = details;
        m_serviceError = !ok ? error : details.isEmpty() ? tr("No calling points available for this service.") : QString();
        emit serviceChanged();
    });
}

void TransitBoardController::closeService()
{
    m_darwinServiceRefresh.stop();
    m_darwinServiceExpiry.stop();

    ++m_serviceGeneration;
    m_serviceRetry.stop();
    if (m_serviceReply) m_serviceReply->abort();
    m_serviceReply.clear();
    m_serviceBusy = false;
    m_service.clear();
    m_serviceBase.clear();
    m_serviceDetails.clear();
    m_serviceError.clear();
    emit serviceChanged();
}

void TransitBoardController::clearNearby()
{
    ++m_nearbyGeneration;
    if (m_nearbyReply) m_nearbyReply->abort();
    m_nearbyReply.clear();
    m_nearbyBusy=false;
    m_nearbyStops.clear();
    m_nearbyError.clear();
    emit nearbyChanged();
}

void TransitBoardController::findNearby(double lat, double lng)
{
    if (m_nearbyBusy) return;
    const QGeoCoordinate center(lat,lng);
    constexpr double radius=2000.0;
    if (!center.isValid()) return;
    const auto north=center.atDistanceAndAzimuth(radius,0);
    const auto south=center.atDistanceAndAzimuth(radius,180);
    const auto east=center.atDistanceAndAzimuth(radius,90);
    const auto west=center.atDistanceAndAzimuth(radius,270);
    const auto url=TransitousClient::stopsUrl(QGeoCoordinate(south.latitude(),west.longitude()),
                                              QGeoCoordinate(north.latitude(),east.longitude()));
    if (url.isEmpty()) {
        m_nearbyError=tr("Nearby search is unavailable at this location.");
        emit nearbyChanged();
        return;
    }
    const auto generation=++m_nearbyGeneration;
    m_nearbyBusy=true;
    m_nearbyError.clear();
    m_nearbyStops.clear();
    emit nearbyChanged();
    m_nearbyReply=m_nearbyClient.plan(url,[this,center,generation](bool ok,const QJsonObject &json,const QString &error) {
        if (generation!=m_nearbyGeneration) return;
        m_nearbyBusy=false;
        if (ok) {
            const auto stops=ItineraryParser::parseTransitousStops(json);
            for (const auto &entry : stops) {
                auto stop=entry.toMap();
                const auto distance=center.distanceTo(QGeoCoordinate(stop.value("lat").toDouble(),stop.value("lng").toDouble()));
                if (distance>2000.0) continue;
                stop["distanceMeters"]=qRound(distance);
                m_nearbyStops.append(stop);
            }
            std::stable_sort(m_nearbyStops.begin(),m_nearbyStops.end(),[](const QVariant &a,const QVariant &b) {
                return a.toMap().value("distanceMeters").toInt()<b.toMap().value("distanceMeters").toInt();
            });
        } else m_nearbyError=error;
        emit nearbyChanged();
    });
}

void TransitBoardController::searchStops(const QString &text)
{
    if (m_searchBusy) return;
    const auto url = TransitousClient::stopSearchUrl(text);
    m_searchResults.clear();
    if (url.isEmpty()) {
        m_searchError = tr("Enter at least two characters (maximum 120).");
        emit searchChanged();
        return;
    }
    m_searchBusy = true;
    m_searchError.clear();
    emit searchChanged();
    m_searchClient.plan(url, [this](bool ok, const QJsonObject &json, const QString &error) {
        m_searchBusy = false;
        m_searchResults = ok ? ItineraryParser::parseTransitousStops(json) : QVariantList();
        m_searchError = ok ? QString() : error;
        emit searchChanged();
    });
}

void TransitBoardController::loadStops(double south, double west, double north, double east)
{
    if (m_stopsBusy) return;
    const auto url = TransitousClient::stopsUrl(QGeoCoordinate(south,west), QGeoCoordinate(north,east));
    if (url.isEmpty()) {
        clearStops();
        m_stopsError = tr("Zoom in to see public transport stops.");
        emit stopsChanged();
        return;
    }
    const auto generation = ++m_stopGeneration;
    m_stopsBusy = true;
    m_stopsError.clear();
    emit stopsChanged();
    m_mapClient.plan(url, [this,generation](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_stopGeneration) return;
        m_stopsBusy = false;
        m_stops = ok ? ItineraryParser::parseTransitousStops(json) : QVariantList();
        m_stopsError = ok ? QString() : error;
        emit stopsChanged();
    });
}

void TransitBoardController::clearStops()
{
    ++m_stopGeneration;
    m_stopsBusy = false;
    m_stops.clear();
    m_stopsError.clear();
    emit stopsChanged();
}

void TransitBoardController::openBoard(const QVariantMap &stop, bool arrivals)
{
    if (m_boardBusy) return;
    if (TransitousClient::boardUrl(stop.value("stopId").toString(), arrivals).isEmpty()) return;
    resetRailwayEnrichment();
    m_baseRows.clear();

    if (m_stop.value("stopId") != stop.value("stopId")) {
        m_darwinSuppressedUntilMs = 0;
        m_darwinPlatformsUntilMs = 0;
    }

    m_stop = stop;
    emit favouritesChanged();
    m_arrivals = arrivals;
    m_rows.clear();
    m_updatedText.clear();
    m_boardUpdatedMs = 0;
    m_pageCursor.clear(); m_requestedCursor.clear();
    m_previousCursor.clear(); m_nextCursor.clear();
    refreshBoard();
}

void TransitBoardController::refreshBoard()
{
    requestPage(m_pageCursor);
}

void TransitBoardController::earlierBoard()
{
    if (!m_previousCursor.isEmpty()) requestPage(m_previousCursor);
}

void TransitBoardController::laterBoard()
{
    if (!m_nextCursor.isEmpty()) requestPage(m_nextCursor);
}

void TransitBoardController::currentBoard()
{
    requestPage(QString());
}

void TransitBoardController::requestPage(const QString &cursor)
{
    if (m_boardBusy || m_stop.isEmpty()) return;
    resetRailwayEnrichment();

    m_requestedCursor = cursor;
    m_boardBusy = true;
    m_boardError.clear();
    emit boardChanged();
    fetchBoard();
}

void TransitBoardController::setBoardForeground(bool foreground)
{
    m_boardForeground = foreground;
    if (!foreground && m_boardRetry.isActive()) {
        m_boardRetry.stop();
        m_boardBusy = false;
        emit boardChanged();
    }
}

void TransitBoardController::refreshBoardIfStale()
{
    if (m_boardForeground && currentPage() && !m_boardBusy && !m_stop.isEmpty() &&
        (m_boardUpdatedMs == 0 || QDateTime::currentMSecsSinceEpoch()-m_boardUpdatedMs >= 60000))
        refreshBoard();
}

void TransitBoardController::fetchBoard()
{
    if (m_stop.isEmpty()) return;

#ifdef AHEAD_TRANSIT_REPLAY
    if (replayRailwayBoard())
        return;
#endif

    const auto url = TransitousClient::boardUrl(m_stop.value("stopId").toString(), m_arrivals,20,m_requestedCursor);
    if (url.isEmpty()) { m_boardBusy = false; emit boardChanged(); return; }
    const int wait = m_boardClient.requestWaitMs();
    if (wait > 0) {
        if (wait > 5000) {
            m_boardBusy = false;
            m_boardError = tr("Timetable updates temporarily limited. Please try again later.");

            if (tryIndependentDarwinBoard())
                return;

            emit boardChanged();
        } else {
            m_boardRetry.start(wait+50);
        }
        return;
    }
    const auto generation = ++m_boardGeneration;
    const bool arrivals = m_arrivals;
    const QString cursor = m_requestedCursor;
    m_boardReply = m_boardClient.plan(url, [this,generation,arrivals,cursor](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_boardGeneration) return;
        m_boardBusy = false;
        if (ok) {
            m_baseRows = ItineraryParser::parseTransitousBoard(json, arrivals);
            m_rows = guardedTransitousRows();
            syncSelectedService();
            m_pageCursor = cursor;
            m_previousCursor = json.value("previousPageCursor").toString();
            m_nextCursor = json.value("nextPageCursor").toString();
            m_updatedText = QDateTime::currentDateTime().toString("HH:mm");
            m_boardUpdatedMs = QDateTime::currentMSecsSinceEpoch();
        }
        m_boardError = ok ? QString() : error;

        if (!ok && cursor.isEmpty()) {
            if (tryIndependentDarwinBoard())
                return;
        }

        emit boardChanged();

        if (ok
            && generation == m_boardGeneration
            && cursor.isEmpty()
            && m_requestedCursor == cursor
            && !m_boardBusy
            && !m_stop.isEmpty()) {

            if (!requestLiveRailwayBoard(
                    generation, arrivals)) {

                requestRailwayEnrichment(
                    json, generation, arrivals);
            }
        }
    });
}

void TransitBoardController::closeBoard()
{
    resetRailwayEnrichment();
    m_baseRows.clear();

    closeService();
    ++m_boardGeneration;
    m_boardRetry.stop();
    if (m_boardReply) m_boardReply->abort();
    m_boardReply.clear();
    m_boardForeground = false;
    m_boardUpdatedMs = 0;
    m_boardBusy = false;
    m_stop.clear();

    m_darwinSuppressedUntilMs = 0;
    m_darwinPlatformsUntilMs = 0;

    m_pageCursor.clear(); m_requestedCursor.clear();
    m_previousCursor.clear(); m_nextCursor.clear();
    emit favouritesChanged();
    m_rows.clear();
    m_boardError.clear();
    m_updatedText.clear();
    emit boardChanged();
}


void TransitBoardController::resetRailwayEnrichment()
{
    ++m_enrichmentGeneration;

    m_enrichmentExpiry.stop();

    if (m_enrichmentReply)
        m_enrichmentReply->abort();

    m_enrichmentReply.clear();

    if (m_darwinLiveBoard) {

        // Expired live railway records must not
        // continue to appear as current information.
        QVariantList remaining;

        for (const auto &entry : m_rows) {
            if (entry.toMap().value("provider")
                    .toString() != "darwin")
                remaining.append(entry);
        }

        m_rows = remaining;

    } else if (m_railwayEnriched) {
        m_rows = guardedTransitousRows();
    }

    m_darwinLiveBoard = false;
    m_railwayEnriched = false;
    m_boardAttribution = QStringLiteral("Transitous");

    syncSelectedService();
}


void TransitBoardController::requestRailwayEnrichment(
    const QJsonObject &board,
    quint64 boardGeneration,
    bool arrivals)
{
    const QString stopId =
        m_stop.value("stopId").toString();

    if (!stopId.startsWith(
            QStringLiteral("gb-national-rail_")))
        return;

    const QString originText =
        QString::fromUtf8(
            qgetenv("AHEAD_OPEN_TRANSIT_ORIGIN"));

    if (originText.isEmpty())
        return;

    const bool development =
        qgetenv("AHEAD_OPEN_TRANSIT_DEVELOPMENT") == "1";

    const QUrl origin(originText);

    if (OpenTransitClient::enrichmentUrl(
            origin, development).isEmpty())
        return;

    const QSet<QString> railModes = {
        QStringLiteral("RAIL"),
        QStringLiteral("REGIONAL_RAIL"),
        QStringLiteral("REGIONAL_FAST_RAIL"),
        QStringLiteral("LONG_DISTANCE"),
        QStringLiteral("HIGHSPEED_RAIL"),
        QStringLiteral("NIGHT_RAIL"),
        QStringLiteral("SUBURBAN")
    };

    QJsonArray events;

    const auto stopTimes =
        board.value("stopTimes").toArray();

    for (const auto &entry : stopTimes) {

        const auto event = entry.toObject();

        if (!railModes.contains(
                event.value("mode").toString()))
            continue;

        if (!event.value("tripId").toString().contains(
                QStringLiteral("_gb-national-rail_")))
            continue;

        // Send only identity information required
        // by the enrichment endpoint.

        QJsonObject compact;

        for (const QString &key : {
                QStringLiteral("tripId"),
                QStringLiteral("mode"),
                QStringLiteral("agencyName"),
                QStringLiteral("displayName"),
                QStringLiteral("cancelled"),
                QStringLiteral("tripCancelled")}) {

            if (event.contains(key))
                compact.insert(key, event.value(key));
        }

        for (const QString &key : {
                QStringLiteral("place"),
                QStringLiteral("tripFrom"),
                QStringLiteral("tripTo")}) {

            QJsonObject place;
            const auto source =
                event.value(key).toObject();

            for (const QString &field : {
                    QStringLiteral("stopId"),
                    QStringLiteral("parentId"),
                    QStringLiteral("stopCode"),
                    QStringLiteral("scheduledArrival"),
                    QStringLiteral("scheduledDeparture"),
                    QStringLiteral("scheduledTrack"),
                    QStringLiteral("cancelled"),
                    QStringLiteral("tz")}) {

                if (source.contains(field))
                    place.insert(field, source.value(field));
            }

            compact.insert(key, place);
        }

        events.append(compact);

        if (events.size() >= 100)
            break;
    }

    if (events.isEmpty())
        return;

    const auto generation =
        ++m_enrichmentGeneration;

    const QPointer<TransitBoardController> guard(this);

    m_enrichmentReply =
        m_openTransitClient.enrichBoard(
            origin,
            stopId,
            arrivals,
            events,

            [guard, generation, boardGeneration,
             stopId, arrivals, events](
                bool ok,
                const QVariantMap &response,
                const QString &) {

                if (!guard)
                    return;

                auto *self = guard.data();

                if (generation
                        != self->m_enrichmentGeneration
                    || boardGeneration
                        != self->m_boardGeneration
                    || self->m_stop.value("stopId")
                           .toString() != stopId
                    || self->m_arrivals != arrivals
                    || self->m_boardBusy
                    || !self->currentPage()) {

                    return;
                }

                self->m_enrichmentReply.clear();

                if (!ok)
                    return;

                self->applyRailwayEnrichment(
                    response, events, arrivals);
            },

            development);
}


void TransitBoardController::applyRailwayEnrichment(
    const QVariantMap &response,
    const QJsonArray &events,
    bool arrivals)
{
    const QString direction = arrivals
        ? QStringLiteral("arrivals")
        : QStringLiteral("departures");

    const QString scheduledKey = arrivals
        ? QStringLiteral("scheduledArrival")
        : QStringLiteral("scheduledDeparture");

    const QString station =
        response.value("station_crs").toString();

    const bool synthetic =
        response.value("synthetic").toBool();

    const auto updates =
        response.value("updates").toList();

    QHash<QString, QJsonObject> originalEvents;
    QHash<QString, int> eventCounts;
    QHash<QString, int> rowCounts;

    for (const auto &value : events) {
        const auto event = value.toObject();
        const QString id = event.value("tripId").toString();

        if (id.isEmpty())
            continue;

        originalEvents.insert(id, event);
        ++eventCounts[id];
    }

    for (const auto &entry : m_baseRows) {
        const QString id =
            entry.toMap().value("tripId").toString();

        ++rowCounts[id];
    }

    QVariantList enriched = m_baseRows;

    int applied = 0;
    qint64 expiryMs = 60000;

    for (const auto &value : updates) {

        const auto update = value.toMap();

        const QString id =
            update.value("trip_id").toString();

        if (eventCounts.value(id) != 1
            || rowCounts.value(id) != 1)
            continue;

        const auto event = originalEvents.value(id);
        const auto place = event.value("place").toObject();

        if (update.value("station_crs").toString() != station
            || place.value("stopCode").toString() != station
            || update.value("direction").toString() != direction)
            continue;

        const auto scheduled =
            QDateTime::fromString(
                place.value(scheduledKey).toString(),
                Qt::ISODate);

        const auto returnedScheduled =
            QDateTime::fromString(
                update.value("scheduled_time").toString(),
                Qt::ISODate);

        if (!scheduled.isValid()
            || !returnedScheduled.isValid()
            || scheduled != returnedScheduled)
            continue;

        const auto live =
            update.value("enrichment").toMap();

        const QString status =
            live.value("status").toString();

        if (live.value("provider").toString() != "darwin"
            || live.value("synthetic").toBool() != synthetic
            || !live.value("realtime").toBool())
            continue;

        if (status != "on_time"
            && status != "delayed"
            && status != "cancelled"
            && status != "departed")
            continue;

        const auto expected =
            QDateTime::fromString(
                live.value("expected_time").toString(),
                Qt::ISODate);

        const auto actual =
            QDateTime::fromString(
                live.value("actual_time").toString(),
                Qt::ISODate);

        if ((status == "on_time" || status == "delayed")
            && !expected.isValid())
            continue;

        if (status == "departed" && !actual.isValid())
            continue;

        qint64 remainingMs = 60000;

        if (!synthetic) {
            const auto generated =
                QDateTime::fromString(
                    live.value("generated_at").toString(),
                    Qt::ISODate);

            const auto fetched =
                QDateTime::fromString(
                    live.value("fetched_at").toString(),
                    Qt::ISODate);

            if (!generated.isValid() || !fetched.isValid())
                continue;

            const qint64 now =
                QDateTime::currentMSecsSinceEpoch();

            const qint64 oldest = qMin(
                generated.toMSecsSinceEpoch(),
                fetched.toMSecsSinceEpoch());

            remainingMs = oldest + 180000 - now;

            if (remainingMs <= 0)
                continue;
        }

        for (int i = 0; i < enriched.size(); ++i) {

            auto row = enriched.at(i).toMap();

            if (row.value("tripId").toString() != id)
                continue;

            const QString mode =
                row.value("transportMode").toString();

            if (mode != "train" && mode != "regionalTrain")
                break;

            if (row.value("cancelled").toBool()
                && status != "cancelled")
                break;

            const QTimeZone zone(
                place.value("tz").toString().toUtf8());

            auto localTime = [&zone](const QDateTime &time) {
                return zone.isValid()
                    ? time.toTimeZone(zone)
                    : time.toLocalTime();
            };

            row["liveProvider"] = QStringLiteral("darwin");
            row["darwinSynthetic"] = synthetic;
            row["darwinStatus"] = status;
            row["darwinServiceId"] = live.value("service_id");
            row["realTime"] = true;
            row["cancelled"] = status == "cancelled";

            row["delayReason"] = live.value("delay_reason");
            row["cancellationReason"] =
                live.value("cancellation_reason");

            const QString platform =
                live.value("platform").toString().trimmed();

            if (!platform.isEmpty()
                && status != "cancelled")
                row["platform"] = platform;

            row["delayKnown"] = false;
            row["delaySeconds"] = 0;
            row["expectedText"] = QString();

            if (status == "cancelled") {

                row["status"] = QStringLiteral("cancelled");
                row["timeText"] =
                    localTime(scheduled).toString("HH:mm");

                row["timeMs"] =
                    scheduled.toMSecsSinceEpoch();

                row["localDate"] =
                    localTime(scheduled).date().toString(Qt::ISODate);

            } else {

                const auto shown =
                    status == "departed" ? actual : expected;

                const auto local = localTime(shown);
                const qint64 delay = scheduled.secsTo(shown);

                row["expectedText"] = local.toString("HH:mm");
                row["timeText"] = local.toString("HH:mm");
                row["timeMs"] = shown.toMSecsSinceEpoch();
                row["localDate"] =
                    local.date().toString(Qt::ISODate);

                row["delayKnown"] = true;
                row["delaySeconds"] = delay;

                if (status == "departed")
                    row["status"] = QStringLiteral("live");
                else if (status == "delayed")
                    row["status"] = QStringLiteral("delayed");
                else
                    row["status"] = QStringLiteral("onTime");
            }

            enriched[i] = row;

            expiryMs = qMin(expiryMs, remainingMs);

            ++applied;
            break;
        }
    }

    if (applied == 0)
        return;

    m_rows = enriched;
    m_railwayEnriched = true;

    syncSelectedService();

    m_boardAttribution = synthetic
        ? QStringLiteral("Transitous + Darwin (synthetic test)")
        : QStringLiteral("Transitous + National Rail Darwin");

    m_enrichmentExpiry.start(
        static_cast<int>(qMax(qint64(1), expiryMs)));

    emit boardChanged();
}


void TransitBoardController::syncSelectedService()
{
    if (m_service.isEmpty())
        return;

    const QString tripId =
        m_service.value("tripId").toString();

    const QString stopId =
        m_service.value("stopId").toString();

    if (tripId.isEmpty() || stopId.isEmpty())
        return;

    QVariantMap base;
    int baseCount = 0;

    for (const auto &entry : m_baseRows) {
        const auto row = entry.toMap();

        if (row.value("tripId").toString() == tripId
            && row.value("stopId").toString() == stopId) {
            base = row;
            ++baseCount;
        }
    }

    if (baseCount == 1)
        m_serviceBase = base;

    QVariantMap matched;
    int count = 0;

    for (const auto &entry : m_rows) {
        const auto row = entry.toMap();

        if (row.value("tripId").toString() == tripId
            && row.value("stopId").toString() == stopId) {

            matched = row;
            ++count;
        }
    }

    if (count != 1) {
        if (m_service.value("liveProvider").toString()
                != "darwin")
            return;

        if (!m_serviceBase.isEmpty()) {
            matched = m_serviceBase;
        } else {
            // No trustworthy original live record remains.
            // Preserve journey identity but discard live values.
            matched = m_service;

            for (const QString &key : {
                    QStringLiteral("liveProvider"),
                    QStringLiteral("darwinSynthetic"),
                    QStringLiteral("darwinStatus"),
                    QStringLiteral("darwinServiceId"),
                    QStringLiteral("delayReason"),
                    QStringLiteral("cancellationReason"),
                    QStringLiteral("expectedText"),
                    QStringLiteral("timeMs"),
                    QStringLiteral("localDate")}) {
                matched.remove(key);
            }

            matched["realTime"] = false;
            matched["delayKnown"] = false;
            matched["delaySeconds"] = 0;
            matched["cancelled"] = false;
            matched["status"] = QStringLiteral("scheduled");
            matched["timeText"] = matched.value("scheduledText");
            matched["platform"] = matched.value("scheduledPlatform");
        }
    }

    if (matched == m_service)
        return;

    m_service = matched;
    emit serviceChanged();
}


#ifdef AHEAD_TRANSIT_REPLAY

bool TransitBoardController::replayRailwayBoard()
{
    if (qgetenv("AHEAD_OPEN_TRANSIT_DEVELOPMENT") != "1")
        return false;

    const QString path = QString::fromUtf8(
        qgetenv("AHEAD_OPEN_TRANSIT_REPLAY"));

    if (path.isEmpty())
        return false;

    const QString stopId =
        m_stop.value("stopId").toString();

    if (stopId != "gb-national-rail_910GCONONLY"
        || m_arrivals
        || !m_requestedCursor.isEmpty())
        return false;

    auto fail = [this]() {
        m_boardBusy = false;
        m_baseRows.clear();
        m_rows.clear();
        m_boardError = tr(
            "Development railway replay unavailable.");
        emit boardChanged();
        return true;
    };

    QFile file(path);

    if (!file.open(QIODevice::ReadOnly))
        return fail();

    if (file.size() <= 0 || file.size() > 2 * 1024 * 1024)
        return fail();

    QJsonParseError error;

    const auto document = QJsonDocument::fromJson(
        file.read(2 * 1024 * 1024 + 1), &error);

    if (error.error != QJsonParseError::NoError
        || !document.isObject())
        return fail();

    const auto board = document.object();

    const auto metadata =
        board.value("ahead_test_metadata").toObject();

    if (metadata.value("synthetic_replay").toBool() != true
        || metadata.value("station_crs").toString() != "CEY"
        || metadata.value("not_current_travel_information")
                   .toBool() != true
        || !board.value("stopTimes").isArray())
        return fail();

    const auto generation = ++m_boardGeneration;

    m_baseRows = ItineraryParser::parseTransitousBoard(
        board, false);

    if (m_baseRows.isEmpty())
        return fail();

    for (int i = 0; i < m_baseRows.size(); ++i) {
        auto row = m_baseRows.at(i).toMap();

        row["developmentReplay"] = true;

        m_baseRows[i] = row;
    }

    m_rows = m_baseRows;

    m_pageCursor.clear();
    m_previousCursor.clear();
    m_nextCursor.clear();

    m_boardBusy = false;
    m_boardError.clear();

    m_updatedText = QDateTime::currentDateTime()
        .toString("HH:mm");

    m_boardUpdatedMs =
        QDateTime::currentMSecsSinceEpoch();

    emit boardChanged();

    if (generation == m_boardGeneration
        && m_stop.value("stopId").toString() == stopId
        && !m_arrivals
        && !m_boardBusy
        && currentPage()) {

        requestRailwayEnrichment(
            board, generation, false);
    }

    return true;
}

#endif

bool TransitBoardController::requestLiveRailwayBoard(
    quint64 boardGeneration,
    bool arrivals)
{
    if (!liveTransitEnabled())
        return false;

    const QString stopId =
        m_stop.value("stopId").toString();

    if (!stopId.startsWith("gb-national-rail_"))
        return false;

    if (!currentPage() || m_stop.isEmpty())
        return false;

    const bool development =
        qgetenv("AHEAD_OPEN_TRANSIT_DEVELOPMENT") == "1";

    const auto origin = liveTransitOrigin();

    if (origin.isEmpty())
        return false;

    const auto generation = ++m_enrichmentGeneration;

    const QPointer<TransitBoardController> guard(this);

    auto current = [
        guard, generation, boardGeneration,
        stopId, arrivals
    ]() -> bool {

        return guard
            && guard->m_enrichmentGeneration == generation
            && guard->m_boardGeneration == boardGeneration
            && guard->m_stop.value("stopId").toString() == stopId
            && guard->m_arrivals == arrivals
            && !guard->m_boardBusy
            && guard->currentPage();
    };

    m_enrichmentReply =
        m_openTransitClient.resolveStation(
            origin,
            stopId,
            QStringLiteral("transitous"),

            [guard, current, origin, arrivals, development](
                bool ok,
                const QVariantMap &station,
                const QString &) {

                if (!current())
                    return;

                auto *self = guard.data();

                self->m_enrichmentReply.clear();

                if (!ok)
                    return;

                const QString crs =
                    station.value("crs").toString();

                self->m_enrichmentReply =
                    self->m_openTransitClient.fetchLiveBoard(
                        origin,
                        crs,
                        arrivals,

                        [guard, current](
                            bool success,
                            const QVariantMap &board,
                            const QString &) {

                            if (!current())
                                return;

                            auto *controller = guard.data();

                            controller->m_enrichmentReply.clear();

                            if (!success)
                                return;

                            controller->applyLiveRailwayBoard(
                                board);
                        },

                        development);
            },

            development);

    return true;
}


void TransitBoardController::applyLiveRailwayBoard(
    const QVariantMap &board)
{
    const auto stopId =
        m_stop.value("stopId").toString();

    if (stopId.isEmpty() || !currentPage())
        return;

    const QString direction =
        m_arrivals ? "arrivals" : "departures";

    if (board.value("provider").toString() != "darwin"
        || board.value("synthetic").toBool()
        || board.value("direction").toString() != direction)
        return;

    if (!OpenTransitClient::freshBoard(
            QJsonObject::fromVariantMap(board)))
        return;

    QVariantList combined;

    // Preserve other providers and other transport modes.
    // Replace only National Rail train records.
    for (const auto &entry : m_baseRows) {

        const auto row = entry.toMap();

        const QString tripId =
            row.value("tripId").toString();

        const QString mode =
            row.value("transportMode").toString();

        const bool nationalRail =
            tripId.contains("_gb-national-rail_")
            && (mode == "train"
                || mode == "regionalTrain");

        if (!nationalRail)
            combined.append(entry);
    }

    const auto liveRows =
        OpenTransitParser::liveRailRows(
            board, stopId);

    for (const auto &entry : liveRows)
        combined.append(entry);

    std::stable_sort(
        combined.begin(),
        combined.end(),
        [](const QVariant &a, const QVariant &b) {

            const qint64 first =
                a.toMap().value("timeMs").toLongLong();

            const qint64 second =
                b.toMap().value("timeMs").toLongLong();

            if (first <= 0)
                return false;

            if (second <= 0)
                return true;

            return first < second;
        });

    const bool mixed =
        combined.size() > liveRows.size();

    m_rows = combined;

    m_darwinLiveBoard = true;
    m_railwayEnriched = true;

    m_boardAttribution = mixed
        ? QStringLiteral("Transitous + National Rail Darwin")
        : QStringLiteral("National Rail Darwin");

    m_boardError.clear();

    if (!board.value("available").toBool()) {

        m_boardError = tr(
            "National Rail station information "
            "is currently unavailable.");
    }

    const auto generated = QDateTime::fromString(
        board.value("generated_at").toString(),
        Qt::ISODate);

    const auto fetched = QDateTime::fromString(
        board.value("fetched_at").toString(),
        Qt::ISODate);

    const auto oldest = qMin(
        generated.toMSecsSinceEpoch(),
        fetched.toMSecsSinceEpoch());

    const qint64 remaining =
        oldest + 180000
        - QDateTime::currentMSecsSinceEpoch();

    m_darwinSuppressedUntilMs =
        board.value("available").toBool()
        ? 0 : oldest + 180000;

    m_darwinPlatformsUntilMs =
        board.value("platform_available").toBool()
        ? 0 : oldest + 180000;

    m_enrichmentExpiry.start(
        static_cast<int>(
            qBound(qint64(1), remaining, qint64(180000))));

    m_updatedText =
        generated.toTimeZone(QTimeZone("Europe/London"))
            .toString("HH:mm");

    m_boardUpdatedMs =
        QDateTime::currentMSecsSinceEpoch();

    syncSelectedService();

    emit boardChanged();
}

void TransitBoardController::expireDarwinService()
{
    if (m_service.value("provider").toString() != "darwin")
        return;

    m_darwinServiceExpiry.stop();

    m_serviceDetails.clear();

    m_service["realTime"] = false;
    m_service["expectedText"] = QString();
    m_service["platform"] = QString();
    m_service["delayKnown"] = false;
    m_service["delaySeconds"] = 0;
    m_service["darwinStatus"] = QStringLiteral("unknown");
    m_service["status"] = QStringLiteral("unknown");
    m_service["timeText"] = m_service.value("scheduledText");
    m_service["cancelled"] = false;

    m_service.remove("delayReason");
    m_service.remove("cancellationReason");
    m_service.remove("darwinGeneratedAt");
    m_service.remove("darwinFetchedAt");
    m_service.remove("railwayTrackingTrainId");
    m_service.remove("railwayTrackingDate");

    m_serviceError = tr(
        "Current live railway information is unavailable.");

    emit serviceChanged();
}


void TransitBoardController::refreshDarwinService()
{
    m_darwinServiceRefresh.stop();

    if (m_service.value("provider").toString() != "darwin")
        return;

    const auto details =
        m_service.value("darwinDetails").toMap();

    const QString serviceId =
        m_service.value("darwinServiceId").toString();

    const QString stopId =
        m_service.value("stopId").toString();

    const QString crs =
        details.value("station_crs").toString();

    const QString direction =
        details.value("direction").toString();

    const auto scheduled =
        QDateTime::fromString(
            details.value("scheduled_time").toString(),
            Qt::ISODate);

    const bool arrivals = direction == "arrivals";

    const bool development =
        qgetenv("AHEAD_OPEN_TRANSIT_DEVELOPMENT") == "1";

    const auto origin = liveTransitOrigin();

    if (serviceId.isEmpty()
        || stopId.isEmpty()
        || origin.isEmpty()
        || !scheduled.isValid()
        || (direction != "arrivals"
            && direction != "departures")) {

        m_serviceBusy = false;

        expireDarwinService();
        return;
    }

    const auto generation = ++m_serviceGeneration;

    if (m_serviceReply)
        m_serviceReply->abort();

    m_serviceReply.clear();

    const QPointer<TransitBoardController> guard(this);

    m_serviceReply =
        m_openTransitClient.fetchLiveBoard(
            origin,
            crs,
            arrivals,

            [guard, generation, serviceId,
             stopId, scheduled](
                bool ok,
                const QVariantMap &board,
                const QString &) {

                if (!guard)
                    return;

                auto *self = guard.data();

                if (generation != self->m_serviceGeneration
                    || self->m_service.value("darwinServiceId")
                           .toString() != serviceId
                    || self->m_service.value("stopId")
                           .toString() != stopId)
                    return;

                self->m_serviceReply.clear();
                self->m_serviceBusy = false;

                QVariantMap matched;
                int matches = 0;

                if (ok && board.value("available").toBool()) {

                    const auto rows =
                        OpenTransitParser::liveRailRows(
                            board, stopId);

                    for (const auto &entry : rows) {

                        const auto row = entry.toMap();

                        const auto service =
                            row.value("darwinDetails").toMap();

                        const auto returnedScheduled =
                            QDateTime::fromString(
                                service.value("scheduled_time")
                                       .toString(),
                                Qt::ISODate);

                        if (row.value("darwinServiceId")
                                   .toString() == serviceId
                            && returnedScheduled.isValid()
                            && returnedScheduled == scheduled) {

                            matched = row;
                            ++matches;
                        }
                    }
                }

                if (matches != 1) {

                    self->expireDarwinService();

                    self->m_darwinServiceRefresh.start(60000);

                    return;
                }

                self->m_service = matched;

                const auto details =
                    matched.value("darwinDetails").toMap();

                self->m_serviceDetails = details;

                QStringList origins;
                QStringList destinations;

                for (const auto &entry :
                        details.value("origins").toList()) {

                    const auto location = entry.toMap();

                    if (!location.value("cancelled").toBool())
                        origins.append(
                            location.value("name").toString());
                }

                for (const auto &entry :
                        details.value("destinations").toList()) {

                    const auto location = entry.toMap();

                    if (!location.value("cancelled").toBool())
                        destinations.append(
                            location.value("name").toString());
                }

                self->m_serviceDetails["origin"] =
                    origins.join(" / ");

                self->m_serviceDetails["destination"] =
                    destinations.join(" / ");

                self->m_serviceDetails["agency"] =
                    details.value("operator");

                self->m_serviceError.clear();

                const auto generated =
                    QDateTime::fromString(
                        board.value("generated_at").toString(),
                        Qt::ISODate);

                const auto fetched =
                    QDateTime::fromString(
                        board.value("fetched_at").toString(),
                        Qt::ISODate);

                const auto oldest = qMin(
                    generated.toMSecsSinceEpoch(),
                    fetched.toMSecsSinceEpoch());

                const qint64 remaining =
                    oldest + 180000
                    - QDateTime::currentMSecsSinceEpoch();

                if (remaining <= 0) {

                    self->expireDarwinService();

                } else {

                    self->m_darwinServiceExpiry.start(
                        static_cast<int>(
                            qMin(remaining, qint64(180000))));
                }

                self->m_darwinServiceRefresh.start(60000);

                emit self->serviceChanged();
            },

            development);
}

bool TransitBoardController::tryIndependentDarwinBoard()
{
    if (!liveTransitEnabled()
        || !m_requestedCursor.isEmpty()
        || !m_stop.value("stopId").toString()
               .startsWith("gb-national-rail_"))
        return false;

    const auto origin = liveTransitOrigin();

    if (origin.isEmpty())
        return false;

    // Do not combine a fresh Darwin board with an
    // expired or previously selected Transitous page.
    m_baseRows.clear();
    m_rows.clear();

    m_pageCursor.clear();
    m_previousCursor.clear();
    m_nextCursor.clear();

    m_boardBusy = false;

    m_updatedText.clear();
    m_boardUpdatedMs = 0;

    const auto generation = ++m_boardGeneration;

    const bool requested =
        requestLiveRailwayBoard(
            generation,
            m_arrivals);

    emit boardChanged();

    return requested;
}

QVariantList TransitBoardController::guardedTransitousRows() const
{
    const qint64 now =
        QDateTime::currentMSecsSinceEpoch();

    const bool suppressRailway =
        m_darwinSuppressedUntilMs > now;

    const bool suppressPlatforms =
        m_darwinPlatformsUntilMs > now;

    if (!suppressRailway && !suppressPlatforms)
        return m_baseRows;

    QVariantList result;

    for (const auto &entry : m_baseRows) {

        auto row = entry.toMap();

        const QString tripId =
            row.value("tripId").toString();

        const QString mode =
            row.value("transportMode").toString();

        const bool nationalRail =
            tripId.contains("_gb-national-rail_")
            && (mode == "train"
                || mode == "regionalTrain");

        if (nationalRail && suppressRailway)
            continue;

        if (nationalRail && suppressPlatforms) {
            row["platform"] = QString();
            row["scheduledPlatform"] = QString();
        }

        result.append(row);
    }

    return result;
}


void TransitBoardController::setPrivateTransitConfiguration(
    std::function<QUrl()> originProvider,
    OpenTransitClient::CredentialsProvider credentialsProvider)
{
    m_transitOriginProvider = originProvider;

    m_openTransitClient.setCredentialsProvider(
        credentialsProvider);
}


QUrl TransitBoardController::liveTransitOrigin() const
{
    const bool development =
        qgetenv("AHEAD_OPEN_TRANSIT_DEVELOPMENT") == "1";

    const QString overrideOrigin = QString::fromUtf8(
        qgetenv("AHEAD_OPEN_TRANSIT_ORIGIN"));

    if (!overrideOrigin.isEmpty()) {
        return OpenTransitClient::validatedOrigin(
            overrideOrigin, development);
    }

    if (m_transitOriginProvider) {

        const auto origin =
            m_transitOriginProvider();

        if (OpenTransitClient::trustedPrivateOrigin(origin)) {
            return OpenTransitClient::validatedOrigin(
                origin.toString());
        }
    }

    return {};
}


bool TransitBoardController::liveTransitEnabled() const
{
    const QByteArray override =
        qgetenv("AHEAD_DARWIN_LIVE");

    if (!override.isEmpty())
        return override == "1";

    return !liveTransitOrigin().isEmpty();
}
