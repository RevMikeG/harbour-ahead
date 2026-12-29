#pragma once

#include "LocalPlaceSearch.h"
#include "NavGeo.h"
#include <QGeoCoordinate>
#include <QVariantList>
#include <QVariantMap>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QVector>
#include <cmath>

// A bounded search of a 48 km section of the selected route. Distances
// are geometric proximity, not driving detour distances.
namespace RoutePoiSearch {
constexpr double SectionMetres = 48000;
constexpr int ResultLimit = 60;
constexpr double CorridorMetres = 1500;
constexpr int MaxRoutePoints = 100000;

struct Point {
    QGeoCoordinate coordinate;
    double along;
};

struct Section {
    QVector<Point> points;
    double start = 0, end = 0, length = 0;
};

inline QGeoCoordinate interpolate(const Point &a, const Point &b, double along)
{
    if (along <= a.along) return a.coordinate;
    if (along >= b.along) return b.coordinate;
    return a.coordinate.atDistanceAndAzimuth(along - a.along, a.coordinate.azimuthTo(b.coordinate));
}

inline Section makeSection(const QVariantList &coordinates, double requestedStart)
{
    Section section;
    if (coordinates.size() < 2 || coordinates.size() > MaxRoutePoints ||
            !std::isfinite(requestedStart) || requestedStart < 0) return section;
    QVector<Point> route;
    route.reserve(coordinates.size());
    double length = 0;
    for (const auto &value : coordinates) {
        const auto point = value.value<QGeoCoordinate>();
        if (!point.isValid()) return {};
        if (!route.isEmpty()) {
            const double distance = route.last().coordinate.distanceTo(point);
            if (distance < 0.01) continue;
            length += distance;
        }
        route.append(Point{point, length});
    }
    if (route.size() < 2 || !std::isfinite(length) || requestedStart >= length) return {};
    section.length = length;
    section.start = requestedStart;
    section.end = qMin(length, requestedStart + SectionMetres);
    for (int i = 1; i < route.size(); ++i) {
        const auto &a = route[i-1], &b = route[i];
        if (b.along <= section.start || a.along >= section.end) continue;
        const double lo = qMax(a.along, section.start), hi = qMin(b.along, section.end);
        if (section.points.isEmpty()) section.points.append(Point{interpolate(a,b,lo),lo});
        section.points.append(Point{interpolate(a,b,hi),hi});
    }
    if (section.points.size() < 2) return {};
    return section;
}

inline double relativeLongitude(double lon, double origin)
{
    double delta = lon - origin;
    if (delta > 180) delta -= 360;
    if (delta < -180) delta += 360;
    return delta;
}

inline QVariantMap nearRoute(const QVariantMap &place, const Section &section)
{
    bool latOk = false, lngOk = false;
    const QGeoCoordinate pos(place.value("lat").toDouble(&latOk), place.value("lng").toDouble(&lngOk));
    if (!latOk || !lngOk || !pos.isValid()) return {};
    double best = CorridorMetres + 1, along = 0;
    for (int i = 1; i < section.points.size(); ++i) {
        const auto &a = section.points[i-1], &b = section.points[i];
        const double alat = a.coordinate.latitude(), blat = b.coordinate.latitude();
        // Geometric prefilter for nearby segments; long segments are still checked.
        if (pos.latitude() < qMin(alat,blat) - 0.02 || pos.latitude() > qMax(alat,blat) + 0.02)
            continue;
        const double origin = a.coordinate.longitude();
        const auto p = NavGeo::projectOntoSegment(pos.latitude(), relativeLongitude(pos.longitude(),origin),
                                                alat, 0, blat, relativeLongitude(b.coordinate.longitude(),origin));
        // Confirm the distance geodesically, including at high latitudes.
        const auto projected = interpolate(a,b,a.along + (b.along-a.along)*p.t);
        const double distance = pos.distanceTo(projected);
        if (distance < best) {
            best = distance;
            along = a.along + (b.along-a.along)*p.t;
        }
    }
    if (best > CorridorMetres) return {};
    auto result = place;
    result["routeDistance"] = along;
    result["offRouteDistance"] = best;
    return result;
}

inline QUrl url(const QString &category)
{
    if (!LocalPlaceSearch::supportedCategory(category)) return {};
    QUrl result(QStringLiteral("http://127.0.0.1:8553/v1/guide"));
    QUrlQuery query;
    query.addQueryItem("radius", QString::number(CorridorMetres, 'f', 0));
    query.addQueryItem("limit", QString::number(ResultLimit));
    query.addQueryItem("poitype", category);
    result.setQuery(query);
    return result;
}

inline QByteArray body(const Section &section)
{
    if (section.points.size() < 2) return {};
    QJsonArray lat, lng;
    for (const auto &point : section.points) {
        lat.append(point.coordinate.latitude());
        lng.append(point.coordinate.longitude());
    }
    // Scout Server's route guide accepts the route only in POST JSON.
    return QJsonDocument(QJsonObject{{"route_lat",lat},{"route_lng",lng}})
        .toJson(QJsonDocument::Compact);
}
}
