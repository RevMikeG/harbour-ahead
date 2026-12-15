#ifndef OPENTRANSITPARSER_H
#define OPENTRANSITPARSER_H

#include <QJsonObject>
#include <QVariantMap>
#include <QString>

class OpenTransitParser
{
public:
    static QString parseStationResolution(
        const QJsonObject &json);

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
