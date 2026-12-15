#include <QtTest>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "OpenTransitParser.h"

class OpenTransitTests : public QObject
{
    Q_OBJECT

private:
    QJsonObject board(bool arrivals = false)
    {
        const QString path = QFINDTESTDATA(
            arrivals
                ? "fixtures/arrivals.json"
                : "fixtures/departures.json");

        QFile file(path);

        if (!file.open(QIODevice::ReadOnly))
            qFatal("Cannot open railway test fixture");

        return QJsonDocument::fromJson(
            file.readAll()).object();
    }

private slots:

    void validStationResolution()
    {
        QJsonObject json{
            {"schema_version", 1},
            {"matched", true},
            {"crs", "CEY"}
        };

        QCOMPARE(
            OpenTransitParser::parseStationResolution(json),
            QString("CEY"));
    }

    void unmatchedStation()
    {
        QJsonObject json{
            {"schema_version", 1},
            {"matched", false}
        };

        QVERIFY(
            OpenTransitParser::parseStationResolution(json)
                .isEmpty());
    }

    void invalidCrs()
    {
        QJsonObject json{
            {"schema_version", 1},
            {"matched", true},
            {"crs", "INVALID"}
        };

        QVERIFY(
            OpenTransitParser::parseStationResolution(json)
                .isEmpty());
    }

    void unsupportedStationSchema()
    {
        QJsonObject json{
            {"schema_version", 2},
            {"matched", true},
            {"crs", "CEY"}
        };

        QVERIFY(
            OpenTransitParser::parseStationResolution(json)
                .isEmpty());
    }

    void validDepartures()
    {
        QVERIFY(!OpenTransitParser::parseRailBoard(
            board(), "CEY", false, true).isEmpty());
    }

    void validArrivals()
    {
        QVERIFY(!OpenTransitParser::parseRailBoard(
            board(true), "CEY", true, true).isEmpty());
    }

    void syntheticRejectedByDefault()
    {
        QVERIFY(OpenTransitParser::parseRailBoard(
            board(), "CEY", false).isEmpty());
    }

    void wrongStation()
    {
        QVERIFY(OpenTransitParser::parseRailBoard(
            board(), "SKI", false, true).isEmpty());
    }

    void wrongDirection()
    {
        QVERIFY(OpenTransitParser::parseRailBoard(
            board(), "CEY", true, true).isEmpty());
    }

    void unsupportedBoardSchema()
    {
        auto json = board();
        json["schema_version"] = 2;

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void staleBoard()
    {
        auto json = board();
        json["stale"] = true;

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void missingSyntheticMarker()
    {
        auto json = board();
        json.remove("synthetic");

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void invalidGeneratedTimestamp()
    {
        auto json = board();
        json["generated_at"] = "invalid";

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void timezoneRequired()
    {
        auto json = board();
        json["generated_at"] =
            "2026-12-15T08:00:00";

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void duplicateServices()
    {
        auto json = board();
        auto services = json["services"].toArray();

        services.append(services.at(0));
        json["services"] = services;

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void invalidServiceStatus()
    {
        auto json = board();
        auto services = json["services"].toArray();
        auto service = services.at(0).toObject();

        service["status"] = "invented";
        services.replace(0, service);
        json["services"] = services;

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void invalidServiceTimestamp()
    {
        auto json = board();
        auto services = json["services"].toArray();
        auto service = services.at(0).toObject();

        service["expected_time"] = "invalid";
        services.replace(0, service);
        json["services"] = services;

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void wrongProvider()
    {
        auto json = board();
        json["provider"] = "unknown";

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void missingAttribution()
    {
        auto json = board();
        json.remove("attribution");

        QVERIFY(OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void emptyValidBoard()
    {
        auto json = board();
        json["services"] = QJsonArray();

        QVERIFY(!OpenTransitParser::parseRailBoard(
            json, "CEY", false, true).isEmpty());
    }

    void cancelledServiceRetained()
    {
        const auto result =
            OpenTransitParser::parseRailBoard(
                board(), "CEY", false, true);

        QVERIFY(!result.isEmpty());

        int cancelled = 0;

        for (const QVariant &entry :
                result.value("services").toList()) {
            if (entry.toMap().value("status").toString()
                    == "cancelled")
                ++cancelled;
        }

        QCOMPARE(cancelled, 1);
    }

    void scheduledNotRealtime()
    {
        const auto result =
            OpenTransitParser::parseRailBoard(
                board(), "CEY", false, true);

        QVERIFY(!result.isEmpty());

        int scheduled = 0;

        for (const QVariant &entry :
                result.value("services").toList()) {
            const auto service = entry.toMap();

            if (service.value("status").toString()
                    == "scheduled") {
                QVERIFY(!service.value("realtime").toBool());
                ++scheduled;
            }
        }

        QCOMPARE(scheduled, 1);
    }
};

QTEST_GUILESS_MAIN(OpenTransitTests)
#include "tst_opentransit.moc"
