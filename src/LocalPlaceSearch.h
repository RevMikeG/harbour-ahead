#pragma once

#include <QGeoCoordinate>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QUrl>
#include <QVariantList>

// OSM Scout Server v2/search and v1/guide. No external endpoint or API key.
// Use explicit percent encoding (including '+', '&' and Unicode).
namespace LocalPlaceSearch {

inline QUrl textUrl(const QString &query, int limit, const QGeoCoordinate &center)
{
    if (query.trimmed().isEmpty() || query.size() > 256)
        return {};
    QByteArray url("http://127.0.0.1:8553/v2/search?limit=");
    url += QByteArray::number(qBound(1, limit, 20));
    url += "&search=" + QUrl::toPercentEncoding(query.trimmed());
    if (center.isValid()) {
        url += "&lat=" + QByteArray::number(center.latitude(), 'f', 6);
        url += "&lng=" + QByteArray::number(center.longitude(), 'f', 6);
    }
    return QUrl::fromEncoded(url);
}

inline bool supportedCategory(const QString &type)
{
    return type == "amenity_fuel" || type == "amenity_parking" ||
           type == "amenity_cafe" || type == "amenity_restaurant" ||
           type == "shop_supermarket" || type == "amenity_pharmacy" ||
           type == "amenity_charging_station" || type == "shop_convenience" ||
           type == "amenity_pub" || type == "tourism_hotel" ||
           type == "amenity_toilets" || type == "amenity_atm" ||
           type == "amenity_hospital" || type == "railway_station" ||
           type == "highway_bus_stop" || type == "amenity_place_of_worship" ||
           type == "tourism_attraction";
}

inline QUrl nearbyUrl(const QString &type, const QGeoCoordinate &center)
{
    if (!center.isValid() || !supportedCategory(type))
        return {};
    QByteArray url("http://127.0.0.1:8553/v1/guide?radius=10000&limit=20&poitype=");
    url += QUrl::toPercentEncoding(type);
    url += "&lat=" + QByteArray::number(center.latitude(), 'f', 6);
    url += "&lng=" + QByteArray::number(center.longitude(), 'f', 6);
    return QUrl::fromEncoded(url);
}

// The geocoder exposes contact fields in both search and guide responses.
// Permit only explicitly supplied HTTP(S) websites, never arbitrary URL schemes.
inline QString website(const QJsonValue &value)
{
    const QString raw = value.toString().trimmed();
    if (raw.isEmpty() || raw.size() > 2048)
        return {};
    for (const QChar ch : raw)
        if (ch.isSpace() || ch.unicode() < 32 || ch.unicode() == 127)
            return {};
    const QUrl url(raw, QUrl::StrictMode);
    if (!url.isValid() || (url.scheme() != "http" && url.scheme() != "https") ||
            url.host().isEmpty() || !url.userInfo().isEmpty())
        return {};
    return QString::fromUtf8(url.toEncoded());
}

inline QUrl mapPoiDetailsUrl(const QVariantMap &place)
{
    const QString name = place.value("mapPoiName").toString().trimmed();
    const QGeoCoordinate center(place.value("lat").toDouble(), place.value("lng").toDouble());
    if (!place.value("mapPoi").toBool() || !place.contains("lat") ||
            !place.contains("lng") || !center.isValid() || name.isEmpty() || name.size() > 256)
        return {};
    QByteArray url("http://127.0.0.1:8553/v1/guide?radius=30&limit=10&name=");
    url += QUrl::toPercentEncoding(name);
    url += "&lat=" + QByteArray::number(center.latitude(), 'f', 6);
    url += "&lng=" + QByteArray::number(center.longitude(), 'f', 6);
    return QUrl::fromEncoded(url);
}

// Enrich only an unambiguous exact name match within 20 metres. Never
// replace the vector-tile position/title with a nearby geocoder result.
inline QVariantMap mapPoiDetails(const QVariantMap &place, const QVariantList &results)
{
    if (mapPoiDetailsUrl(place).isEmpty()) return {};
    const auto name = place.value("mapPoiName").toString().trimmed();
    const QGeoCoordinate center(place.value("lat").toDouble(), place.value("lng").toDouble());
    QVariantMap match;
    for (const QVariant &row : results) {
        const QVariantMap candidate = row.toMap();
        if (candidate.value("title").toString().trimmed().compare(name, Qt::CaseInsensitive) != 0)
            continue;
        const QGeoCoordinate pos(candidate.value("lat").toDouble(), candidate.value("lng").toDouble());
        if (!pos.isValid() || center.distanceTo(pos) > 20) continue;
        if (!match.isEmpty()) return {};
        match = candidate;
    }
    if (match.isEmpty()) return {};
    QVariantMap out;
    for (const QString &key : {QString("address"), QString("postalCode"), QString("phone"), QString("website")})
        out.insert(key, match.value(key));
    return out;
}

inline QVariantList parse(const QJsonObject &root, bool nearby,
                          const QGeoCoordinate &center, bool *valid, int limit = 20)
{
    *valid = false;
    const QJsonValue value = root.value(nearby ? "results" : "result");
    if (!value.isArray())
        return {};
    const QJsonArray rows = value.toArray();
    QVariantList out;
    QSet<QString> seen;
    for (const QJsonValue &v : rows) {
        if (!v.isObject()) continue;
        const auto item = v.toObject();
        const auto lat = item.value("lat"), lng = item.value("lng");
        if (!lat.isDouble() || !lng.isDouble()) continue;
        const QGeoCoordinate pos(lat.toDouble(), lng.toDouble());
        if (!pos.isValid()) continue;
        QString title = item.value("title").toString().trimmed();
        // A parking area or charging point may have no name in OSM.
        if (title.isEmpty() && nearby)
            title = QCoreApplication::translate("LocalPlaceSearch", "Unnamed point of interest");
        if (title.isEmpty() || title.size() > 512) continue;
        QString address = item.value("admin_region").toString().trimmed().left(1024);
        if (address.startsWith(title + ", "))
            address = address.mid(title.size() + 2);
        const QString postcode = item.value("postal_code").toString().trimmed().left(32);
        if (!postcode.isEmpty() && !address.contains(postcode, Qt::CaseInsensitive))
            address += (address.isEmpty() ? QString() : QStringLiteral(", ")) + postcode;
        const QString type = item.value("type").toString().left(128);
        const QString lower = type.toLower();
        const QString kind = lower == "address" || lower == "building"
                ? QStringLiteral("houseNumber")
                : lower == "road" || lower.startsWith("highway_")
                    ? QStringLiteral("street") : QStringLiteral("place");
        const QString id = QStringLiteral("osmscout:%1:%2:%3").arg(pos.latitude(), 0, 'f', 6)
                .arg(pos.longitude(), 0, 'f', 6).arg(title);
        if (seen.contains(id)) continue;
        seen.insert(id);
        // OSM Scout does not supply a routable entrance coordinate here.
        // Use the reported map point; let the routing engine snap it.
        const double distance = center.isValid() ? center.distanceTo(pos) : -1;
        out.append(QVariantMap{{"id", id}, {"provider", "osmscout"}, {"title", title},
            {"address", address}, {"resultType", kind}, {"category", type},
            {"postalCode", postcode},
            {"phone", item.value("phone").toString().trimmed().left(128)},
            {"website", website(item.value("website"))},
            {"lat", pos.latitude()}, {"lng", pos.longitude()},
            {"navLat", pos.latitude()}, {"navLng", pos.longitude()}, {"distance", distance}});
        if (out.size() >= qBound(1, limit, 60)) break;
    }
    *valid = rows.isEmpty() || !out.isEmpty();
    return out;
}
}
