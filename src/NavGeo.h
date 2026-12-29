#ifndef NAVGEO_H
#define NAVGEO_H

// Small, pure geometry helpers used by Navigator, split out so they can be
// unit tested without constructing a full Navigator (which needs AppSettings
// and HereClient). Flat-earth (equirectangular) approximation throughout:
// accurate to well under 1% at city scale, which is all navigation needs.
#include <QDateTime>

namespace NavGeo {

// Approximate apparent sunrise/sunset (solar centre at -0.833 degrees).
bool isDaylight(double lat, double lng, const QDateTime &time);

// Distance in metres between two WGS84 points.
double metersBetween(double lat1, double lng1, double lat2, double lng2);

// Bearing in degrees [0,360) from point 1 to point 2, 0 = north.
double bearingDegrees(double lat1, double lng1, double lat2, double lng2);

// Smallest absolute difference between two bearings, in degrees [0,180].
double angleDiff(double a, double b);

struct Projection {
    double lat = 0;
    double lng = 0;
    double t = 0;                  // 0..1 fraction along the segment A->B
    double distanceFromStart = 0;  // metres from A to the projected point
    double perpDistance = 0;       // metres from (lat,lng) to the projected point
};

// Projects (lat,lng) onto the segment A->B, clamping t to [0,1] (i.e. this
// never extrapolates past either endpoint).
Projection projectOntoSegment(double lat, double lng,
                              double aLat, double aLng, double bLat, double bLng);

// Restrict projection to the part of a segment within a route-progress window.
Projection projectOntoWindow(double lat, double lng,
                             double aLat, double aLng, double bLat, double bLng,
                             double start, double end, double lo, double hi);
// Ranking among nearby, geometrically plausible candidates. Never expands
// the caller's snap corridor; course is advisory and only used when reliable.
double routeMatchScore(double perpendicular, double along, double progress,
                       double courseDifference, bool reliableCourse);

}

#endif
