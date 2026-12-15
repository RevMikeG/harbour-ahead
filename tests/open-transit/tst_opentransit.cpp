#include <QtTest>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "OpenTransitParser.h"
#include "OpenTransitClient.h"
#include <QUrlQuery>
#include <QDateTime>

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

    void secureOrigin()
    {
        QVERIFY(!OpenTransitClient::validatedOrigin(
            "https://transit.example.org").isEmpty());
    }

    void insecureRemoteOrigin()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "http://transit.example.org").isEmpty());

        QVERIFY(OpenTransitClient::validatedOrigin(
            "http://transit.example.org", true).isEmpty());
    }

    void loopbackDevelopmentOnly()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "http://127.0.0.1:8780").isEmpty());

        QVERIFY(!OpenTransitClient::validatedOrigin(
            "http://127.0.0.1:8780", true).isEmpty());
    }

    void credentialsInOriginRejected()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "https://user:password@transit.example.org"
        ).isEmpty());
    }

    void originPathRejected()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "https://transit.example.org/private"
        ).isEmpty());
    }

    void originQueryRejected()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "https://transit.example.org?key=secret"
        ).isEmpty());
    }

    void originFragmentRejected()
    {
        QVERIFY(OpenTransitClient::validatedOrigin(
            "https://transit.example.org#fragment"
        ).isEmpty());
    }

    void stationRequestUrl()
    {
        const auto url = OpenTransitClient::stationUrl(
            QUrl("https://transit.example.org"),
            "9100CONONLY", "atco");

        QCOMPARE(url.path(),
                 QString("/v1/stations/resolve"));

        const QUrlQuery query(url);

        QCOMPARE(query.queryItemValue("identifier"),
                 QString("9100CONONLY"));

        QCOMPARE(query.queryItemValue("kind"),
                 QString("atco"));
    }

    void invalidIdentifierKind()
    {
        QVERIFY(OpenTransitClient::stationUrl(
            QUrl("https://transit.example.org"),
            "CEY", "invalid").isEmpty());
    }

    void emptyStationIdentifier()
    {
        QVERIFY(OpenTransitClient::stationUrl(
            QUrl("https://transit.example.org"),
            "").isEmpty());
    }

    void oversizedStationIdentifier()
    {
        QVERIFY(OpenTransitClient::stationUrl(
            QUrl("https://transit.example.org"),
            QString(129, 'A')).isEmpty());
    }

    void departureRequestUrl()
    {
        const auto url = OpenTransitClient::boardUrl(
            QUrl("https://transit.example.org"),
            "CEY", false);

        QCOMPARE(url.path(), QString("/v1/rail/board"));

        const QUrlQuery query(url);

        QCOMPARE(query.queryItemValue("crs"),
                 QString("CEY"));

        QCOMPARE(query.queryItemValue("direction"),
                 QString("departures"));
    }

    void arrivalRequestUrl()
    {
        const auto url = OpenTransitClient::boardUrl(
            QUrl("https://transit.example.org"),
            "CEY", true);

        QCOMPARE(
            QUrlQuery(url).queryItemValue("direction"),
            QString("arrivals"));
    }

    void invalidBoardCrs()
    {
        QVERIFY(OpenTransitClient::boardUrl(
            QUrl("https://transit.example.org"),
            "INVALID").isEmpty());
    }

    void freshLiveBoard()
    {
        const auto now = QDateTime::currentDateTimeUtc();

        QJsonObject json{
            {"generated_at",
             now.addSecs(-20).toString(Qt::ISODate)},
            {"fetched_at",
             now.addSecs(-10).toString(Qt::ISODate)}
        };

        QVERIFY(OpenTransitClient::freshBoard(json));
    }

    void staleGeneratedBoard()
    {
        const auto now = QDateTime::currentDateTimeUtc();

        QJsonObject json{
            {"generated_at",
             now.addSecs(-300).toString(Qt::ISODate)},
            {"fetched_at", now.toString(Qt::ISODate)}
        };

        QVERIFY(!OpenTransitClient::freshBoard(json));
    }

    void staleFetchedBoard()
    {
        const auto now = QDateTime::currentDateTimeUtc();

        QJsonObject json{
            {"generated_at",
             now.addSecs(-400).toString(Qt::ISODate)},
            {"fetched_at",
             now.addSecs(-300).toString(Qt::ISODate)}
        };

        QVERIFY(!OpenTransitClient::freshBoard(json));
    }

    void futureBoardRejected()
    {
        const auto future =
            QDateTime::currentDateTimeUtc()
                .addSecs(120).toString(Qt::ISODate);

        QJsonObject json{
            {"generated_at", future},
            {"fetched_at", future}
        };

        QVERIFY(!OpenTransitClient::freshBoard(json));
    }

    void invalidFreshnessTimestamps()
    {
        QJsonObject json{
            {"generated_at", "invalid"},
            {"fetched_at", "invalid"}
        };

        QVERIFY(!OpenTransitClient::freshBoard(json));
    }

    void reversedTimestampsRejected()
    {
        const auto now = QDateTime::currentDateTimeUtc();

        QJsonObject json{
            {"generated_at", now.toString(Qt::ISODate)},
            {"fetched_at",
             now.addSecs(-90).toString(Qt::ISODate)}
        };

        QVERIFY(!OpenTransitClient::freshBoard(json));
    }

    void httpStationResolution()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_HTTP_TEST"))
            QSKIP("HTTP integration server not enabled");

        bool finished = false;
        bool success = false;
        QVariantMap result;
        QString error;

        OpenTransitClient client;

        client.resolveStation(
            QUrl("http://127.0.0.1:8780"),
            "9100CONONLY", "atco",
            [&](bool ok, const QVariantMap &data,
                const QString &message) {
                success = ok;
                result = data;
                error = message;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);
        QVERIFY2(success, qPrintable(error));
        QCOMPARE(result.value("crs").toString(),
                 QString("CEY"));
    }

    void httpUnknownStation()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_HTTP_TEST"))
            QSKIP("HTTP integration server not enabled");

        bool finished = false;
        bool success = true;

        OpenTransitClient client;

        client.resolveStation(
            QUrl("http://127.0.0.1:8780"),
            "UNKNOWN-STOP", "",
            [&](bool ok, const QVariantMap &,
                const QString &) {
                success = ok;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);
        QVERIFY(!success);
    }

    void httpRailwayDepartures()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_HTTP_TEST"))
            QSKIP("HTTP integration server not enabled");

        bool finished = false;
        bool success = false;
        QVariantMap result;
        QString error;

        const bool enabled =
            qgetenv("AHEAD_TRANSIT_HTTP_TEST") == "enabled";

        OpenTransitClient client;

        client.fetchBoard(
            QUrl("http://127.0.0.1:8780"),
            "CEY", false,
            [&](bool ok, const QVariantMap &data,
                const QString &message) {
                success = ok;
                result = data;
                error = message;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);

        if (enabled) {
            QVERIFY2(success, qPrintable(error));
            QVERIFY(result.value("synthetic").toBool());
            QCOMPARE(result.value("services").toList().size(),
                     4);
            QCOMPARE(result.value("direction").toString(),
                     QString("departures"));
        } else {
            QVERIFY(!success);
            QVERIFY(result.isEmpty());
        }
    }

    void httpRailwayArrivals()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_HTTP_TEST"))
            QSKIP("HTTP integration server not enabled");

        bool finished = false;
        bool success = false;
        QVariantMap result;
        QString error;

        const bool enabled =
            qgetenv("AHEAD_TRANSIT_HTTP_TEST") == "enabled";

        OpenTransitClient client;

        client.fetchBoard(
            QUrl("http://127.0.0.1:8780"),
            "CEY", true,
            [&](bool ok, const QVariantMap &data,
                const QString &message) {
                success = ok;
                result = data;
                error = message;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);

        if (enabled) {
            QVERIFY2(success, qPrintable(error));
            QVERIFY(result.value("synthetic").toBool());
            QCOMPARE(result.value("direction").toString(),
                     QString("arrivals"));
            QCOMPARE(result.value("services").toList().size(),
                     4);
        } else {
            QVERIFY(!success);
            QVERIFY(result.isEmpty());
        }
    }

    void productionLoopbackRejected()
    {
        bool finished = false;
        bool success = true;

        OpenTransitClient client;

        client.fetchBoard(
            QUrl("http://127.0.0.1:8780"),
            "CEY", false,
            [&](bool ok, const QVariantMap &,
                const QString &) {
                success = ok;
                finished = true;
            });

        QTRY_VERIFY_WITH_TIMEOUT(finished, 1000);
        QVERIFY(!success);
    }


    void transitousStationRequestUrl()
    {
        const auto url = OpenTransitClient::stationUrl(
            QUrl("https://transit.example.org"),
            "gb-national-rail_910GCONONLY",
            "transitous");

        QVERIFY(!url.isEmpty());

        const QUrlQuery query(url);

        QCOMPARE(query.queryItemValue("identifier"),
                 QString("gb-national-rail_910GCONONLY"));

        QCOMPARE(query.queryItemValue("kind"),
                 QString("transitous"));
    }


    void enrichmentEndpointUrl()
    {
        const auto url = OpenTransitClient::enrichmentUrl(
            QUrl("https://transit.example.org"));

        QCOMPARE(url.path(),
                 QString("/v1/rail/enrich"));
    }

    void insecureEnrichmentEndpoint()
    {
        QVERIFY(OpenTransitClient::enrichmentUrl(
            QUrl("http://transit.example.org"),
            true).isEmpty());
    }

    void productionEnrichmentLoopbackRejected()
    {
        QVERIFY(OpenTransitClient::enrichmentUrl(
            QUrl("http://127.0.0.1:8780")).isEmpty());
    }

    void developmentEnrichmentLoopbackAllowed()
    {
        QVERIFY(!OpenTransitClient::enrichmentUrl(
            QUrl("http://127.0.0.1:8780"),
            true).isEmpty());
    }

    void invalidEnrichmentStation()
    {
        bool finished = false;
        bool success = true;

        OpenTransitClient client;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8780"),
            "gb-dft-bods_3200YNF10060",
            false, QJsonArray(),
            [&](bool ok, const QVariantMap &,
                const QString &) {
                success = ok;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 1000);
        QVERIFY(!success);
    }

    void excessiveEnrichmentServiceCount()
    {
        QJsonArray services;

        for (int i = 0; i < 101; ++i)
            services.append(QJsonObject());

        bool finished = false;
        bool success = true;

        OpenTransitClient client;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8780"),
            "gb-national-rail_910GCONONLY",
            false, services,
            [&](bool ok, const QVariantMap &,
                const QString &) {
                success = ok;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 1000);
        QVERIFY(!success);
    }

    void excessiveEnrichmentRequestSize()
    {
        QJsonArray services;

        services.append(QJsonObject{
            {"oversized", QString(530000, 'X')}
        });

        bool finished = false;
        bool success = true;

        OpenTransitClient client;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8780"),
            "gb-national-rail_910GCONONLY",
            false, services,
            [&](bool ok, const QVariantMap &,
                const QString &) {
                success = ok;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 1000);
        QVERIFY(!success);
    }

    void httpRailwayEnrichment()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_HTTP_TEST"))
            QSKIP("HTTP integration server not enabled");

        QJsonObject event{
            {"tripId",
             "20261215_08:10_gb-national-rail_Y42115_20261214_20270515"},
            {"mode", "REGIONAL_RAIL"},
            {"agencyName", "Northern"},
            {"tripFrom", QJsonObject{
                {"stopCode", "SKI"},
                {"parentId", "gb-national-rail_910GSKPT"}
            }},
            {"tripTo", QJsonObject{
                {"stopCode", "LDS"},
                {"parentId", "gb-national-rail_910GLEEDS"}
            }},
            {"place", QJsonObject{
                {"stopCode", "CEY"},
                {"parentId", "gb-national-rail_910GCONONLY"},
                {"scheduledDeparture",
                 "2026-12-15T08:15:00Z"}
            }}
        };

        QJsonArray services;
        services.append(event);

        bool finished = false;
        bool success = false;
        QVariantMap result;
        QString error;

        const bool enabled =
            qgetenv("AHEAD_TRANSIT_HTTP_TEST") == "enabled";

        OpenTransitClient client;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8780"),
            "gb-national-rail_910GCONONLY",
            false, services,
            [&](bool ok, const QVariantMap &data,
                const QString &message) {
                success = ok;
                result = data;
                error = message;
                finished = true;
            }, true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 10000);

        if (enabled) {
            QVERIFY2(success, qPrintable(error));

            QVERIFY(result.value("synthetic").toBool());

            const auto updates =
                result.value("updates").toList();

            QCOMPARE(updates.size(), 1);

            const auto update =
                updates.first().toMap();

            QCOMPARE(update.value("trip_id").toString(),
                     event.value("tripId").toString());

            const auto live =
                update.value("enrichment").toMap();

            QCOMPARE(live.value("status").toString(),
                     QString("delayed"));

            QCOMPARE(live.value("platform").toString(),
                     QString("2"));

        } else {
            QVERIFY(!success);
            QVERIFY(result.isEmpty());
        }
    }


    void enrichmentNetworkFailures_data()
    {
        QTest::addColumn<int>("port");

        QTest::newRow("HTTP 503") << 8781;
        QTest::newRow("Malformed JSON") << 8782;
        QTest::newRow("Oversized response") << 8783;
        QTest::newRow("HTTP redirect") << 8784;
        QTest::newRow("Request timeout") << 8785;
        QTest::newRow("Unsupported schema") << 8786;
    }

    void enrichmentNetworkFailures()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_FAILURE_TEST"))
            QSKIP("Failure simulator not enabled");

        QFETCH(int, port);

        OpenTransitClient client;

        bool finished = false;
        bool success = true;
        int callbacks = 0;

        QVariantMap result;

        client.enrichBoard(
            QUrl(QString("http://127.0.0.1:%1").arg(port)),
            "gb-national-rail_910GCONONLY",
            false,
            QJsonArray(),
            [&](bool ok, const QVariantMap &data,
                const QString &) {
                ++callbacks;
                success = ok;
                result = data;
                finished = true;
            },
            true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 12000);

        QVERIFY(!success);
        QVERIFY(result.isEmpty());

        QTest::qWait(100);

        QCOMPARE(callbacks, 1);
    }

    void emptyEnrichmentResponseAccepted()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_FAILURE_TEST"))
            QSKIP("Failure simulator not enabled");

        OpenTransitClient client;

        bool finished = false;
        bool success = false;

        QVariantMap result;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8787"),
            "gb-national-rail_910GCONONLY",
            false,
            QJsonArray(),
            [&](bool ok, const QVariantMap &data,
                const QString &) {
                success = ok;
                result = data;
                finished = true;
            },
            true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 3000);

        QVERIFY(success);
        QVERIFY(result.value("synthetic").toBool());
        QVERIFY(result.value("updates").toList().isEmpty());
    }

    void unreachableEnrichmentBackend()
    {
        if (!qEnvironmentVariableIsSet(
                "AHEAD_TRANSIT_FAILURE_TEST"))
            QSKIP("Failure simulator not enabled");

        OpenTransitClient client;

        bool finished = false;
        bool success = true;

        client.enrichBoard(
            QUrl("http://127.0.0.1:8789"),
            "gb-national-rail_910GCONONLY",
            false,
            QJsonArray(),
            [&](bool ok, const QVariantMap &data,
                const QString &) {
                success = ok;
                QVERIFY(data.isEmpty());
                finished = true;
            },
            true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 12000);
        QVERIFY(!success);
    }

};

QTEST_GUILESS_MAIN(OpenTransitTests)
#include "tst_opentransit.moc"
