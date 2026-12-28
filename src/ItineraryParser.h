#ifndef ITINERARYPARSER_H
#define ITINERARYPARSER_H

#include <QJsonObject>
#include <QVariantList>
#include <QVariantMap>

// Converts HERE JSON responses into provider-neutral maps that QML consumes directly.
//
// Itinerary: { mode, duration, baseDuration, trafficDelay, length, departureTime, arrivalTime,
//              departureText, arrivalText, transfers, walkDuration, coordinates, legs[],
//              attributions[] }
// Leg:       { type, transportMode, lineName, headsign, lineColor, lineTextColor, agency,
//              from{name,time,timeText,timeMs,expectedMs,delay,platform,lat,lng}, to{...}, duration, length,
//              coordinates, stops[], actions[] }
namespace ItineraryParser {

bool matchesVias(const QVariantMap &itinerary, const QVariantList &vias);
QVariantList parseTomtom(const QJsonObject &root);
QVariantList parseRoutes(const QJsonObject &root, const QString &mode);
// Valhalla (OpenStreetMap) /route response -> the same itinerary shape (one result).
QVariantList parseValhalla(const QJsonObject &root, const QString &mode);
// OSRM-format Valhalla driving routes, including explicitly recommended lanes.
QVariantList parseValhallaDriving(const QJsonObject &root);
QVariantList parseTransit(const QJsonObject &root);
QVariantList parseTransitous(const QJsonObject &root);
QVariantList parseTransitousStops(const QJsonObject &root);
QVariantMap parseTransitousTrip(const QJsonObject &root, const QString &tripId);
QVariantList parseTransitousBoard(const QJsonObject &root, bool arrivals = false);
QVariantList parseTransitousWalking(const QJsonObject &root);
bool transitousGuidanceEligible(const QVariantMap &itinerary);
QVariantList parsePlaces(const QJsonObject &root);   // autosuggest / discover / revgeocode
QString errorMessage(const QJsonObject &root);

QString timeText(const QString &iso);                // "09:47" in the place's own offset

}

#endif
