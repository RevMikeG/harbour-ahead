#include "NavGeo.h"

#include <cmath>
#include <algorithm>

namespace {
constexpr double kEarthRadius = 6371000.0;
constexpr double kDegToRad = M_PI / 180.0;

// Local flat (x=east, y=north) metres of `p` relative to origin `o`, valid
// only for p close to o (city-scale distances), which is always true here
// since callers only ever project against nearby route segments.
void toLocalXY(double oLat, double oLng, double lat, double lng, double *x, double *y)
{
    const double latRad = oLat * kDegToRad;
    *x = (lng - oLng) * kDegToRad * std::cos(latRad) * kEarthRadius;
    *y = (lat - oLat) * kDegToRad * kEarthRadius;
}

void fromLocalXY(double oLat, double oLng, double x, double y, double *lat, double *lng)
{
    const double latRad = oLat * kDegToRad;
    *lat = oLat + (y / kEarthRadius) / kDegToRad;
    *lng = oLng + (x / (kEarthRadius * std::cos(latRad))) / kDegToRad;
}

}

double NavGeo::metersBetween(double lat1, double lng1, double lat2, double lng2)
{
    double x, y;
    toLocalXY(lat1, lng1, lat2, lng2, &x, &y);
    return std::sqrt(x * x + y * y);
}

double NavGeo::bearingDegrees(double lat1, double lng1, double lat2, double lng2)
{
    double x, y;
    toLocalXY(lat1, lng1, lat2, lng2, &x, &y);
    if (x == 0.0 && y == 0.0)
        return 0.0;
    double deg = std::atan2(x, y) / kDegToRad;
    if (deg < 0) deg += 360.0;
    return deg;
}

double NavGeo::angleDiff(double a, double b)
{
    double d = std::fmod(std::fabs(a - b), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}

NavGeo::Projection NavGeo::projectOntoSegment(double lat, double lng,
                                              double aLat, double aLng, double bLat, double bLng)
{
    double px, py, bx, by;
    toLocalXY(aLat, aLng, lat, lng, &px, &py);
    toLocalXY(aLat, aLng, bLat, bLng, &bx, &by);

    const double segLenSq = bx * bx + by * by;
    double t = segLenSq > 1e-9 ? (px * bx + py * by) / segLenSq : 0.0;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    const double cx = bx * t;
    const double cy = by * t;

    Projection result;
    fromLocalXY(aLat, aLng, cx, cy, &result.lat, &result.lng);
    result.t = t;
    result.distanceFromStart = std::sqrt(cx * cx + cy * cy);
    const double dx = px - cx, dy = py - cy;
    result.perpDistance = std::sqrt(dx * dx + dy * dy);
    return result;
}

NavGeo::Projection NavGeo::projectOntoWindow(double lat, double lng,
        double aLat, double aLng, double bLat, double bLng,
        double start, double end, double lo, double hi)
{
    const double length = end - start;
    if (length <= 0.0)
        return projectOntoSegment(lat, lng, aLat, aLng, bLat, bLng);
    const auto fraction = [&](double distance) {
        return std::max(0.0, std::min(1.0, (distance - start) / length));
    };
    const double first = fraction(lo), last = fraction(hi);
    auto p = projectOntoSegment(lat, lng,
        aLat + (bLat - aLat) * first, aLng + (bLng - aLng) * first,
        aLat + (bLat - aLat) * last, aLng + (bLng - aLng) * last);
    p.t = first + (last - first) * p.t;
    p.distanceFromStart = length * p.t;
    return p;
}

double NavGeo::routeMatchScore(double perpendicular, double along, double progress,
                              double courseDifference, bool reliableCourse)
{
    const double continuity = std::min(6.0, std::max(0.0, std::abs(along - progress) - 30.0) * 0.02);
    const double course = reliableCourse
        ? std::min(12.0, std::max(0.0, courseDifference - 45.0) * 0.16) : 0.0;
    return perpendicular + continuity + course;
}

bool NavGeo::isDaylight(double lat, double lng, const QDateTime &time)
{
    // NOAA fractional-year approximation: use UTC so timezone and DST do
    // not influence solar elevation. No inverse sunrise calculation, so
    // polar day/night and dates near the international date line work too.
    const QDateTime utc = time.toUTC();
    const double minutes = utc.time().msecsSinceStartOfDay() / 60000.0;
    const double year = utc.date().daysInYear();
    const double gamma = 2.0 * M_PI / year
            * (utc.date().dayOfYear() - 1 + (minutes / 60.0 - 12.0) / 24.0);
    const double equation = 229.18 * (0.000075 + 0.001868 * std::cos(gamma)
            - 0.032077 * std::sin(gamma) - 0.014615 * std::cos(2 * gamma)
            - 0.040849 * std::sin(2 * gamma));
    const double decl = 0.006918 - 0.399912 * std::cos(gamma)
            + 0.070257 * std::sin(gamma) - 0.006758 * std::cos(2 * gamma)
            + 0.000907 * std::sin(2 * gamma) - 0.002697 * std::cos(3 * gamma)
            + 0.00148 * std::sin(3 * gamma);
    const double hourAngle = (std::fmod(minutes + equation + 4.0 * lng + 1440.0, 1440.0)
            / 4.0 - 180.0) * kDegToRad;
    const double latitude = lat * kDegToRad;
    const double sineElevation = std::sin(latitude) * std::sin(decl)
            + std::cos(latitude) * std::cos(decl) * std::cos(hourAngle);
    return sineElevation >= std::sin(-0.833 * kDegToRad);
}
