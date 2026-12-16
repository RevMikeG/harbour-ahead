#ifndef OPENTRANSITPARSER_H
#define OPENTRANSITPARSER_H

#include <QJsonObject>
#include <QVariantMap>
#include <QVariantList>
#include <QString>

class OpenTransitParser
{
public:
    static QString parseStationResolution(
        const QJsonObject &json);

    static QVariantList mergeLiveRailRows(const QVariantList &base,
        const QVariantList &live, bool available, bool platformsAvailable);

    static QVariantList liveRailRows(
        const QVariantMap &board,
        const QString &stopId);

    static QVariantMap parseLiveRailBoard(
        const QJsonObject &json,
        const QString &expectedCrs,
        bool arrivals);

    static QVariantMap parseRailBoard(
        const QJsonObject &json,
        const QString &expectedCrs,
        bool arrivals,
        bool allowSynthetic = false);
};

#endif
