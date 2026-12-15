#include "OpenTransitParser.h"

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
