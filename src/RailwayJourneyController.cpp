#include "RailwayJourneyController.h"
#include <cmath>
#include <QMetaType>
#include <QRegularExpression>

RailwayJourneyController::RailwayJourneyController(
    QObject *parent)
    : QObject(parent)
{
}

RailwayJourneyController::~RailwayJourneyController()
{
    cancelSearch();
    cancelJourney();
}

void RailwayJourneyController::setPrivateTransitConfiguration(
    std::function<QUrl()> originProvider,
    OpenTransitClient::CredentialsProvider credentialsProvider)
{
    clearSearch();
    closeJourney();

    m_originProvider = originProvider;

    m_client.setCredentialsProvider(
        credentialsProvider);
}

void RailwayJourneyController::cancelSearch()
{
    ++m_searchGeneration;

    QPointer<QNetworkReply> reply = m_searchReply;

    m_searchReply.clear();

    if (reply)
        reply->abort();
}

void RailwayJourneyController::cancelJourney()
{
    ++m_journeyGeneration;

    QPointer<QNetworkReply> reply = m_journeyReply;

    m_journeyReply.clear();

    if (reply)
        reply->abort();
}

void RailwayJourneyController::clearSearch()
{
    cancelSearch();

    m_results.clear();
    m_searchError.clear();

    m_searchBusy = false;
    m_searchCompleted = false;
    m_truncated = false;

    emit searchChanged();
}

void RailwayJourneyController::search(
    const QString &query,
    const QString &operatingDate)
{
    cancelSearch();

    m_results.clear();
    m_searchError.clear();

    m_searchCompleted = false;
    m_truncated = false;
    m_searchBusy = true;

    const quint64 generation = m_searchGeneration;

    emit searchChanged();

    if (generation != m_searchGeneration)
        return;

    const QUrl origin = m_originProvider
        ? m_originProvider()
        : QUrl();

    if (origin.isEmpty()) {

        m_searchBusy = false;
        m_searchError = tr(
            "Railway information is unavailable");

        emit searchChanged();
        return;
    }

    QPointer<RailwayJourneyController> guard(this);

    const auto reply = m_client.searchRailwayTrains(
        origin,
        query,
        operatingDate,

        [guard, generation](
            bool ok,
            const QVariantMap &result,
            const QString &error)
        {
            if (!guard
                || generation != guard->m_searchGeneration)
                return;

            guard->m_searchReply.clear();
            guard->m_searchBusy = false;

            if (ok) {

                guard->m_results =
                    result.value("results").toList();

                guard->m_truncated =
                    result.value("truncated").toBool();

                guard->m_searchCompleted = true;

            } else {

                guard->m_searchError = error.isEmpty()
                    ? tr("Unable to search for trains")
                    : error;
            }

            emit guard->searchChanged();
        });

    if (generation == m_searchGeneration
        && m_searchBusy) {

        m_searchReply = reply;
    }
}

void RailwayJourneyController::openJourney(
    const QString &trainId,
    const QString &operatingDate)
{
    cancelJourney();

    m_journey.clear();
    m_journeyError.clear();

    m_trainId = trainId.trimmed().toUpper();
    m_operatingDate = operatingDate;

    // Timetable-only records must never enter the live journey cache.
    if (m_trainId.size() != 6)
        m_journey = m_cache.load(m_trainId, m_operatingDate);

    m_cachedJourney = !m_journey.isEmpty();

    requestJourney();
}

void RailwayJourneyController::refreshJourney()
{
    if (m_trainId.isEmpty() || m_journeyBusy)
        return;

    cancelJourney();

    requestJourney();
}

void RailwayJourneyController::requestJourney()
{
    m_journeyError.clear();
    m_journeyBusy = true;

    const quint64 generation = m_journeyGeneration;

    emit journeyChanged();

    if (generation != m_journeyGeneration)
        return;

    const QUrl origin = m_originProvider
        ? m_originProvider()
        : QUrl();

    if (origin.isEmpty()) {

        m_journeyBusy = false;
        m_journeyError = tr(
            "Railway information is unavailable");

        emit journeyChanged();
        return;
    }

    QPointer<RailwayJourneyController> guard(this);

    const auto reply = m_client.fetchRailwayJourney(
        origin,
        m_trainId,
        m_operatingDate,

        [guard, generation](
            bool ok,
            const QVariantMap &result,
            const QString &error)
        {
            if (!guard
                || generation != guard->m_journeyGeneration)
                return;

            guard->m_journeyReply.clear();
            guard->m_journeyBusy = false;

            if (ok) {

                guard->m_journey = result;

                guard->m_cachedJourney = false;

                const bool saved =
                    result.value("status").toString() == "journey_candidate"
                    && guard->m_cache.store(result);

                if (saved)
                    emit guard->cacheChanged();


            } else {

                guard->m_journeyError = error.isEmpty()
                    ? tr("Unable to retrieve train journey")
                    : error;
            }

            emit guard->journeyChanged();
        });

    if (generation == m_journeyGeneration
        && m_journeyBusy) {

        m_journeyReply = reply;
    }
}

void RailwayJourneyController::closeJourney()
{
    cancelJourney();

    m_journey.clear();
    m_cachedJourney = false;
    m_journeyError.clear();

    m_trainId.clear();
    m_operatingDate.clear();

    m_journeyBusy = false;

    emit journeyChanged();
}


void RailwayJourneyController::clearJourneyCache()
{
    m_cache.clear();
    emit cacheChanged();
}

QVariantList RailwayJourneyController::mappedStations() const
{
    return stationReferences(m_journey);
}

QVariantList RailwayJourneyController::stationReferences(const QVariantMap &journey)
{
    QVariantList stations;
    const QVariantList points = journey.value("timing_points").toList();
    const QVariantMap last = journey.value("last_reported_location").toMap();
    bool indexOk = false;
    const int lastIndex = last.value("point_index").toInt(&indexOk);
    const static QRegularExpression crsPattern("^[A-Z]{3}$");

    for (int i = 0; i < points.size(); ++i) {
        const QVariantMap point = points.at(i).toMap();
        const QVariantMap location = point.value("location").toMap();
        const QVariantMap coords = location.value("coordinates").toMap();
        const QString tiploc = point.value("tiploc").toString();

        if (tiploc.isEmpty() || location.value("tiploc").toString() != tiploc
                || !crsPattern.match(location.value("crs").toString()).hasMatch()
                || coords.value("source").toString() != "naptan"
                || coords.value("kind").toString() != "station_reference")
            continue;

        const QVariant latitude = coords.value("latitude");
        const QVariant longitude = coords.value("longitude");
        // Reject strings, booleans, missing and null values.
        const auto numeric = [](const QVariant &v) {
            const int type = v.userType();
            return !v.isNull() && (type == QMetaType::Double
                || type == QMetaType::Float || type == QMetaType::Int
                || type == QMetaType::UInt || type == QMetaType::LongLong
                || type == QMetaType::ULongLong);
        };
        if (!numeric(latitude) || !numeric(longitude))
            continue;

        const double lat = latitude.toDouble();
        const double lon = longitude.toDouble();
        if (!std::isfinite(lat) || !std::isfinite(lon)
                || lat < -90 || lat > 90 || lon < -180 || lon > 180
                || (lat == 0 && lon == 0))
            continue;

        QVariantMap station;
        station["name"] = location.value("name");
        station["crs"] = location.value("crs");
        station["tiploc"] = tiploc;
        station["latitude"] = lat;
        station["longitude"] = lon;
        station["point_index"] = i;
        station["sequence"] = point.value("sequence");
        station["source"] = "naptan";
        station["kind"] = "station_reference";
        station["last_reported"] = indexOk && i == lastIndex
            && last.value("tiploc").toString() == tiploc
            && last.value("position_type").toString() == "reported_timing_point";
        stations.append(station);
    }

    return stations;
}
