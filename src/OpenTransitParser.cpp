#include "OpenTransitParser.h"
#include <QTimeZone>
#include <QStringList>

#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QDateTime>
#include <QSet>

namespace {

bool validCrs(const QString &crs)
{
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Z]{3}$"));

    return pattern.match(crs).hasMatch();
}

bool validTimestamp(const QJsonValue &value)
{
    if (!value.isString())
        return false;

    const QString text = value.toString();

    static const QRegularExpression zone(
        QStringLiteral("(Z|[+-][0-9]{2}:[0-9]{2})$"));

    return zone.match(text).hasMatch()
        && QDateTime::fromString(
            text, Qt::ISODate).isValid();
}

bool optionalTimestamp(const QJsonValue &value)
{
    return value.isNull()
        || value.isUndefined()
        || validTimestamp(value);
}

}

QString OpenTransitParser::parseStationResolution(
    const QJsonObject &json)
{
    if (json.value("schema_version").toInt() != 1)
        return QString();

    if (!json.value("matched").toBool(false))
        return QString();

    const QString crs = json.value("crs").toString();

    return validCrs(crs) ? crs : QString();
}

QVariantMap OpenTransitParser::parseRailBoard(
    const QJsonObject &json,
    const QString &expectedCrs,
    bool arrivals,
    bool allowSynthetic)
{
    if (json.value("schema_version").toInt() != 1)
        return {};

    if (!validCrs(expectedCrs))
        return {};

    if (json.value("provider").toString() != "darwin")
        return {};

    if (!json.value("synthetic").isBool()
        || !json.value("stale").isBool())
        return {};

    if (json.value("synthetic").toBool()
        && !allowSynthetic)
        return {};

    if (json.value("stale").toBool())
        return {};

    const QString direction = arrivals
        ? QStringLiteral("arrivals")
        : QStringLiteral("departures");

    if (json.value("direction").toString() != direction)
        return {};

    const QJsonObject stop = json.value("stop").toObject();

    if (stop.value("crs").toString() != expectedCrs
        || stop.value("name").toString().isEmpty())
        return {};

    if (!validTimestamp(json.value("generated_at"))
        || !validTimestamp(json.value("fetched_at")))
        return {};

    if (json.value("attribution").toString().isEmpty())
        return {};

    if (!json.value("services").isArray())
        return {};

    const QJsonArray services =
        json.value("services").toArray();

    if (services.size() > 200)
        return {};

    const QSet<QString> statuses = {
        QStringLiteral("scheduled"),
        QStringLiteral("on_time"),
        QStringLiteral("delayed"),
        QStringLiteral("cancelled"),
        QStringLiteral("departed"),
        QStringLiteral("unknown")
    };

    QSet<QString> serviceIds;

    for (const QJsonValue &entry : services) {
        if (!entry.isObject())
            return {};

        const QJsonObject service = entry.toObject();

        const QString id =
            service.value("service_id").toString();

        if (id.isEmpty()
            || id.size() > 1024
            || serviceIds.contains(id))
            return {};

        serviceIds.insert(id);

        if (service.value("provider").toString()
                != "darwin"
            || service.value("mode").toString()
                != "rail")
            return {};

        if (!statuses.contains(
                service.value("status").toString()))
            return {};

        if (!service.value("realtime").isBool())
            return {};

        if (!optionalTimestamp(
                service.value("scheduled_time"))
            || !optionalTimestamp(
                service.value("expected_time"))
            || !optionalTimestamp(
                service.value("actual_time")))
            return {};
    }

    return json.toVariantMap();
}

namespace {

bool boundedText(
    const QJsonValue &value,
    int maximum,
    bool nullable = false)
{
    if (value.isNull())
        return nullable;

    return value.isString()
        && !value.toString().trimmed().isEmpty()
        && value.toString().size() <= maximum;
}

bool liveLocations(const QJsonValue &value)
{
    if (!value.isArray())
        return false;

    const auto locations = value.toArray();

    if (locations.size() > 32)
        return false;

    for (const auto &entry : locations) {
        if (!entry.isObject())
            return false;

        const auto location = entry.toObject();

        if (!validCrs(location.value("crs").toString())
            || !boundedText(location.value("name"), 512)
            || !boundedText(location.value("via"), 512, true)
            || !location.value("cancelled").isBool())
            return false;
    }

    return true;
}

bool liveTimes(const QJsonObject &object)
{
    for (const QString &key : {
            QStringLiteral("scheduled_time"),
            QStringLiteral("expected_time"),
            QStringLiteral("actual_time")}) {

        if (!object.contains(key)
            || !optionalTimestamp(object.value(key)))
            return false;
    }

    return true;
}

bool liveLength(const QJsonValue &value)
{
    if (value.isNull())
        return true;

    return value.isDouble()
        && value.toInt() >= 1
        && value.toInt() <= 100
        && value.toDouble() == value.toInt();
}

bool liveClockText(const QJsonValue &value)
{
    if (value.isNull())
        return true;

    static const QRegularExpression pattern(
        QStringLiteral("^(?:[01][0-9]|2[0-3]):[0-5][0-9]$"));

    return value.isString()
        && pattern.match(value.toString()).hasMatch();
}

bool liveCallingGroups(const QJsonValue &value)
{
    if (!value.isArray())
        return false;

    const auto groups = value.toArray();

    if (groups.size() > 32)
        return false;

    const QSet<QString> statuses = {
        "scheduled",
        "on_time",
        "delayed",
        "early",
        "actual",
        "cancelled",
        "unknown"
    };

    const QSet<QString> modes = {
        "train", "bus", "ferry", "unknown"
    };

    for (const auto &entry : groups) {

        if (!entry.isObject())
            return false;

        const auto group = entry.toObject();

        if (!modes.contains(
                group.value("service_type").toString())
            || !group.value("service_change_required").isBool()
            || !group.value("association_cancelled").isBool()
            || !group.value("calling_points").isArray())
            return false;

        const auto points =
            group.value("calling_points").toArray();

        if (points.size() > 500)
            return false;

        for (const auto &pointValue : points) {

            if (!pointValue.isObject())
                return false;

            const auto point = pointValue.toObject();
            const auto crs = point.value("crs");

            if (!crs.isNull()
                && !validCrs(crs.toString()))
                return false;

            if (!boundedText(point.value("name"), 512)
                || !liveClockText(point.value("scheduled_text"))
                || !boundedText(point.value("expected_text"), 128, true)
                || !boundedText(point.value("actual_text"), 128, true)
                || !statuses.contains(point.value("status").toString())
                || !point.value("cancelled").isBool()
                || !point.value("realtime").isBool()
                || !point.value("detach_front").isBool()
                || !point.value("affected_by_diversion").isBool()
                || !liveLength(point.value("train_length"))
                || !liveTimes(point))
                return false;

            const QString status =
                point.value("status").toString();

            if (point.value("cancelled").toBool()
                != (status == "cancelled"))
                return false;

            if (status == "actual"
                && !validTimestamp(point.value("actual_time")))
                return false;

            if ((status == "on_time"
                 || status == "delayed"
                 || status == "early")
                && !validTimestamp(point.value("expected_time")))
                return false;
        }
    }

    return true;
}

}

QVariantMap OpenTransitParser::parseLiveRailBoard(
    const QJsonObject &json,
    const QString &expectedCrs,
    bool arrivals)
{
    const QString direction = arrivals
        ? QStringLiteral("arrivals")
        : QStringLiteral("departures");

    if (!validCrs(expectedCrs)
        || json.value("schema_version").toDouble() != 1.0
        || json.value("provider").toString() != "darwin"
        || json.value("direction").toString() != direction
        || !json.value("synthetic").isBool()
        || json.value("synthetic").toBool()
        || !json.value("available").isBool()
        || !json.value("platform_available").isBool()
        || !json.value("station").isObject()
        || !json.value("services").isArray())
        return {};

    const auto station = json.value("station").toObject();

    if (station.value("crs").toString() != expectedCrs
        || !boundedText(station.value("name"), 512)
        || !validTimestamp(json.value("generated_at"))
        || !validTimestamp(json.value("fetched_at"))
        || !boundedText(json.value("attribution"), 256))
        return {};

    const auto services =
        json.value("services").toArray();

    if (services.size() > 150)
        return {};

    if (!json.value("available").toBool()
        && !services.isEmpty())
        return {};

    const QSet<QString> statuses = {
        "scheduled",
        "on_time",
        "delayed",
        "cancelled",
        "departed",
        "unknown"
    };

    QSet<QString> serviceIds;

    for (const auto &entry : services) {

        if (!entry.isObject())
            return {};

        const auto service = entry.toObject();

        const QString id =
            service.value("service_id").toString();

        const QString status =
            service.value("status").toString();

        if (!boundedText(service.value("service_id"), 256)
            || serviceIds.contains(id)
            || service.value("provider").toString() != "darwin"
            || service.value("mode").toString() != "rail"
            || service.value("station_crs").toString() != expectedCrs
            || service.value("direction").toString() != direction
            || !statuses.contains(status)
            || !service.value("realtime").isBool()
            || !service.value("cancelled").isBool()
            || !service.value("future_delay").isBool()
            || !service.value("future_cancellation").isBool()
            || !service.value("circular_route").isBool()
            || !liveClockText(service.value("scheduled_text"))
            || !boundedText(service.value("expected_text"), 128, true)
            || !boundedText(service.value("operator"), 512, true)
            || !boundedText(service.value("operator_code"), 16, true)
            || !boundedText(service.value("rsid"), 64, true)
            || !boundedText(service.value("platform"), 32, true)
            || !boundedText(service.value("delay_reason"), 2048, true)
            || !boundedText(service.value("cancellation_reason"), 2048, true)
            || !liveLength(service.value("train_length"))
            || !liveTimes(service))
            return {};

        serviceIds.insert(id);

        if (service.value("cancelled").toBool()
            != (status == "cancelled"))
            return {};

        if ((status == "delayed" || status == "on_time")
            && !validTimestamp(service.value("expected_time")))
            return {};

        if (status == "departed"
            && !validTimestamp(service.value("actual_time")))
            return {};

        if (!json.value("platform_available").toBool()
            && !service.value("platform").isNull())
            return {};

        for (const QString &key : {
                QStringLiteral("origins"),
                QStringLiteral("destinations"),
                QStringLiteral("current_origins"),
                QStringLiteral("current_destinations")}) {

            if (!liveLocations(service.value(key)))
                return {};
        }

        if (!liveCallingGroups(
                service.value("previous_calling_points"))
            || !liveCallingGroups(
                service.value("subsequent_calling_points")))
            return {};
    }

    return json.toVariantMap();
}

QVariantList OpenTransitParser::liveRailRows(
    const QVariantMap &board,
    const QString &stopId)
{
    QVariantList rows;

    if (!board.value("available").toBool())
        return rows;

    const bool arrivals =
        board.value("direction").toString() == "arrivals";

    const auto station =
        board.value("station").toMap();

    const auto services =
        board.value("services").toList();

    const QTimeZone uk("Europe/London");

    for (const auto &entry : services) {

        const auto service = entry.toMap();

        const QString status =
            service.value("status").toString();

        const auto scheduled = QDateTime::fromString(
            service.value("scheduled_time").toString(),
            Qt::ISODate);

        const auto expected = QDateTime::fromString(
            service.value("expected_time").toString(),
            Qt::ISODate);

        const auto actual = QDateTime::fromString(
            service.value("actual_time").toString(),
            Qt::ISODate);

        const bool cancelled =
            service.value("cancelled").toBool();

        auto locations = service.value(
            arrivals
                ? "current_origins"
                : "current_destinations").toList();

        if (locations.isEmpty()) {
            locations = service.value(
                arrivals
                    ? "origins"
                    : "destinations").toList();
        }

        QStringList names;

        for (const auto &location : locations) {
            const auto item = location.toMap();

            if (!item.value("cancelled").toBool())
                names.append(item.value("name").toString());
        }

        const auto shown =
            cancelled ? scheduled
            : actual.isValid() ? actual
            : expected.isValid() ? expected
            : scheduled;

        QVariantMap row;

        row["provider"] = "darwin";
        row["liveProvider"] = "darwin";
        row["darwinSynthetic"] = false;
        row["darwinStatus"] = status;
        row["darwinServiceId"] =
            service.value("service_id");

        // Darwin IDs must never enter the Transitous
        // trip-detail endpoint.
        row["tripId"] = QString();

        row["serviceId"] = service.value("service_id");
        row["stopId"] = stopId;
        row["stopName"] = station.value("name");
        row["transportMode"] = "train";
        row["headsign"] = names.join(" / ");
        row["agency"] = service.value("operator");

        row["scheduledMs"] = scheduled.isValid() ? scheduled.toMSecsSinceEpoch() : qint64(-1);
        row["scheduledText"] =
            service.value("scheduled_text");

        row["expectedText"] =
            !cancelled && actual.isValid()
            ? actual.toTimeZone(uk).toString("HH:mm")
            : expected.isValid() && !cancelled
                ? expected.toTimeZone(uk).toString("HH:mm")
                : QString();

        row["timeText"] =
            shown.isValid()
            ? shown.toTimeZone(uk).toString("HH:mm")
            : service.value("scheduled_text").toString();

        row["timeMs"] =
            shown.isValid()
            ? shown.toMSecsSinceEpoch() : 0;

        row["localDate"] =
            shown.isValid()
            ? shown.toTimeZone(uk).date().toString(Qt::ISODate)
            : QString();

        row["platform"] =
            board.value("platform_available").toBool()
            ? service.value("platform").toString()
            : QString();

        row["scheduledPlatform"] = QString();
        row["realTime"] = service.value("realtime");
        row["cancelled"] = cancelled;

        const auto running =
            actual.isValid() ? actual : expected;

        const bool delayKnown =
            !cancelled && scheduled.isValid()
            && running.isValid();

        const qint64 delay =
            delayKnown ? scheduled.secsTo(running) : 0;

        row["delayKnown"] = delayKnown;
        row["delaySeconds"] = delay;

        row["status"] =
            cancelled ? "cancelled"
            : status == "departed" ? "live"
            : delayKnown && delay >= 60 ? "delayed"
            : delayKnown && delay <= -60 ? "early"
            : status == "on_time" ? "onTime"
            : service.value("realtime").toBool() ? "live"
            : "scheduled";

        row["delayReason"] =
            service.value("delay_reason");

        row["cancellationReason"] =
            service.value("cancellation_reason");

        // Optional server-verified TRUST identity. Unknown or malformed
        // metadata must never invalidate an otherwise usable Darwin board.
        const auto tracking = service.value("railway_tracking").toMap();
        const QString trainId = tracking.value("train_id").toString();
        const QString dateText = tracking.value("operating_date").toString();
        const QDate date = QDate::fromString(dateText, Qt::ISODate);
        static const QRegularExpression trainIdPattern(
            QStringLiteral("^[A-Z0-9]{10}$"));
        if (!cancelled && !board.value("synthetic").toBool()
            && tracking.value("status").toString() == "matched"
            && tracking.value("method").toString() == "unique_schedule_activation"
            && tracking.value("darwin_service_id").toString() == service.value("service_id").toString()
            && tracking.value("station_crs").toString() == service.value("station_crs").toString()
            && tracking.value("direction").toString() == service.value("direction").toString()
            && tracking.value("scheduled_time").toString() == service.value("scheduled_time").toString()
            && scheduled.isValid() && date.isValid()
            && date.toString(Qt::ISODate) == dateText
            && date.daysTo(scheduled.toTimeZone(uk).date()) >= 0
            && date.daysTo(scheduled.toTimeZone(uk).date()) <= 1
            && trainIdPattern.match(trainId).hasMatch()) {
            row["railwayTrackingTrainId"] = trainId;
            row["railwayTrackingDate"] = dateText;
        }

        row["darwinDetailsOnDemand"] = board.value("details_on_demand").toBool();
        row["darwinDetails"] = service;

        row["darwinGeneratedAt"] =
            board.value("generated_at");

        row["darwinFetchedAt"] =
            board.value("fetched_at");

        rows.append(row);
    }

    return rows;
}

QVariantList OpenTransitParser::mergeLiveRailRows(
    const QVariantList &base, const QVariantList &live,
    bool available, bool platformsAvailable)
{
    QVariantList result = live;
    qint64 horizon = 0;
    for (const auto &entry : live)
        horizon = qMax(horizon, entry.toMap().value("scheduledMs").toLongLong());

    for (const auto &entry : base) {
        auto row = entry.toMap();
        const auto mode = row.value("transportMode").toString();
        const bool rail = row.value("tripId").toString().contains("_gb-national-rail_")
            && (mode == "train" || mode == "regionalTrain");
        if (rail) {
            if (!available)
                continue;
            const qint64 scheduled = row.value("scheduledMs").toLongLong();
            // Darwin is authoritative within its returned booked-time horizon.
            // Preserve later timetable rows without guessing cross-provider IDs.
            if (horizon > 0 && (scheduled <= 0 || scheduled <= horizon))
                continue;
            row["railwayTimetableOnly"] = true;
            row["realTime"] = false;
            row["cancelled"] = false;
            row["delayKnown"] = false;
            row["delaySeconds"] = 0;
            row["status"] = "scheduled";
            row["expectedText"] = QString();
            row["timeText"] = row.value("scheduledText");
            if (scheduled > 0) {
                row["timeMs"] = scheduled;
                row["localDate"] = QDateTime::fromMSecsSinceEpoch(scheduled)
                    .toTimeZone(QTimeZone("Europe/London")).date().toString(Qt::ISODate);
            }
            row["platform"] = platformsAvailable ? row.value("scheduledPlatform") : QVariant(QString());
            if (!platformsAvailable)
                row["scheduledPlatform"] = QString();
        }
        result.append(row);
    }
    return result;
}
