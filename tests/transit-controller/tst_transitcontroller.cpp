#include <QtTest>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

#include "TransitBoardController.h"


class TransitControllerTests : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir settingsDirectory;

    QString tripId() const
    {
        return QStringLiteral(
            "20261215_08:10_gb-national-rail_"
            "Y42115_20261214_20270515");
    }

    QVariantMap railRow() const
    {
        return {
            {"tripId", tripId()},
            {"stopId", "gb-national-rail_9100CONONLY1"},
            {"stopName", "Cononley"},
            {"transportMode", "train"},
            {"scheduledText", "08:15"},
            {"expectedText", ""},
            {"timeText", "08:15"},
            {"platform", "1"},
            {"scheduledPlatform", "1"},
            {"status", "scheduled"},
            {"cancelled", false},
            {"realTime", false}
        };
    }

    QVariantMap busRow() const
    {
        return {
            {"tripId", "BUS-001"},
            {"transportMode", "bus"},
            {"status", "scheduled"}
        };
    }

    QJsonArray events() const
    {
        return QJsonArray{
            QJsonObject{
                {"tripId", tripId()},
                {"mode", "REGIONAL_RAIL"},
                {"place", QJsonObject{
                    {"stopCode", "CEY"},
                    {"stopId", "gb-national-rail_9100CONONLY1"},
                    {"scheduledDeparture", "2026-12-15T08:15:00Z"},
                    {"scheduledArrival", "2026-12-15T08:14:00Z"},
                    {"tz", "Europe/London"}
                }}
            }
        };
    }

    QVariantMap response(
        const QString &status = "delayed",
        bool arrivals = false) const
    {
        QVariantMap live{
            {"provider", "darwin"},
            {"service_id", "SYNTHETIC-TEST-001"},
            {"status", status},
            {"synthetic", true},
            {"realtime", true},
            {"expected_time", "2026-12-15T08:22:00Z"},
            {"actual_time", "2026-12-15T08:23:00Z"},
            {"platform", "2"},
            {"delay_reason", "Synthetic delay"},
            {"cancellation_reason", "Synthetic cancellation"}
        };

        QVariantMap update{
            {"trip_id", tripId()},
            {"station_crs", "CEY"},
            {"direction", arrivals ? "arrivals" : "departures"},
            {"scheduled_time", arrivals
                ? "2026-12-15T08:14:00Z"
                : "2026-12-15T08:15:00Z"},
            {"enrichment", live}
        };

        return {
            {"station_crs", "CEY"},
            {"synthetic", true},
            {"updates", QVariantList{update}}
        };
    }

    void prepare(TransitBoardController &controller)
    {
        controller.m_baseRows = {
            railRow(), busRow()
        };

        controller.m_rows = controller.m_baseRows;
    }


private:

    QVariantMap liveTestBoard(bool available = true)
    {
        const QString now =
            QDateTime::currentDateTimeUtc()
                .toString(Qt::ISODate);

        QVariantMap service;
        service["provider"] = "darwin";
        service["service_id"] = "TEST-DARWIN-001";
        service["status"] = "on_time";
        service["scheduled_time"] = now;
        service["expected_time"] = now;
        service["scheduled_text"] = "15:30";
        service["realtime"] = true;
        service["platform"] = "2";

        QVariantMap destination;
        destination["crs"] = "SKI";
        destination["name"] = "Skipton";

        service["destinations"] =
            QVariantList{destination};

        QVariantMap station;
        station["crs"] = "CEY";
        station["name"] = "Cononley";

        QVariantMap board;
        board["provider"] = "darwin";
        board["synthetic"] = false;
        board["available"] = available;
        board["platform_available"] = true;
        board["direction"] = "departures";
        board["generated_at"] = now;
        board["fetched_at"] = now;
        board["station"] = station;

        board["services"] = available
            ? QVariantList{service}
            : QVariantList();

        return board;
    }

    void prepareLiveController(
        TransitBoardController &controller)
    {
        controller.m_stop["stopId"] =
            "gb-national-rail_910GCONONLY";

        QVariantMap railway;
        railway["tripId"] =
            "TEST_gb-national-rail_Y12345";
        railway["transportMode"] = "regionalTrain";

        QVariantMap bus;
        bus["tripId"] = "TEST_gb-dft-bods_123";
        bus["transportMode"] = "bus";

        controller.m_baseRows =
            QVariantList{railway, bus};

        controller.m_rows = controller.m_baseRows;
    }

private slots:


    void darwinServiceExpiryClearsLiveInformation()
    {
        TransitBoardController controller;

        controller.m_service["provider"] = "darwin";
        controller.m_service["darwinServiceId"] = "TEST-001";
        controller.m_service["scheduledText"] = "15:30";
        controller.m_service["expectedText"] = "15:35";
        controller.m_service["platform"] = "2";
        controller.m_service["realTime"] = true;
        controller.m_service["delayKnown"] = true;
        controller.m_service["delayReason"] = "Test delay";

        controller.m_serviceDetails["agency"] = "Northern";

        controller.expireDarwinService();

        QVERIFY(controller.serviceDetails().isEmpty());
        QVERIFY(!controller.service().value("realTime").toBool());

        QVERIFY(controller.service().value("platform")
                    .toString().isEmpty());

        QVERIFY(controller.service().value("expectedText")
                    .toString().isEmpty());

        QVERIFY(!controller.serviceError().isEmpty());

        QCOMPARE(
            controller.service().value("darwinServiceId")
                .toString(),
            QString("TEST-001"));
    }

    void darwinServiceExpiryPreservesScheduledTime()
    {
        TransitBoardController controller;

        controller.m_service["provider"] = "darwin";
        controller.m_service["scheduledText"] = "15:30";
        controller.m_service["expectedText"] = "15:35";
        controller.m_service["timeText"] = "15:35";

        controller.expireDarwinService();

        QCOMPARE(
            controller.service().value("timeText").toString(),
            QString("15:30"));
    }

    void darwinExpiryDoesNotAffectTransitous()
    {
        TransitBoardController controller;

        controller.m_service["provider"] = "transitous";
        controller.m_service["tripId"] = "TEST-002";
        controller.m_service["platform"] = "3";

        const auto original = controller.service();

        controller.expireDarwinService();

        QCOMPARE(controller.service(), original);
    }

    void darwinServiceCloseStopsTimers()
    {
        TransitBoardController controller;

        controller.m_darwinServiceRefresh.start(60000);
        controller.m_darwinServiceExpiry.start(180000);

        controller.closeService();

        QVERIFY(!controller.m_darwinServiceRefresh.isActive());
        QVERIFY(!controller.m_darwinServiceExpiry.isActive());
        QVERIFY(controller.service().isEmpty());
        QVERIFY(controller.serviceDetails().isEmpty());
    }


    void darwinSuppressionProtectsFallbackRows()
    {
        TransitBoardController controller;
        prepareLiveController(controller);

        controller.applyLiveRailwayBoard(
            liveTestBoard(false));

        const auto rows =
            controller.guardedTransitousRows();

        QCOMPARE(rows.size(), 1);

        QCOMPARE(
            rows.first().toMap()
                .value("transportMode").toString(),
            QString("bus"));
    }

    void darwinExpiredSuppressionAllowsFallback()
    {
        TransitBoardController controller;
        prepareLiveController(controller);

        controller.m_darwinSuppressedUntilMs =
            QDateTime::currentMSecsSinceEpoch() - 1000;

        QCOMPARE(
            controller.guardedTransitousRows(),
            controller.m_baseRows);
    }

    void darwinPlatformSuppressionProtectsFallback()
    {
        TransitBoardController controller;
        prepareLiveController(controller);

        auto railway =
            controller.m_baseRows.first().toMap();

        railway["platform"] = "2";
        railway["scheduledPlatform"] = "1";

        controller.m_baseRows[0] = railway;

        auto board = liveTestBoard();
        board["platform_available"] = false;

        controller.applyLiveRailwayBoard(board);

        const auto rows =
            controller.guardedTransitousRows();

        QCOMPARE(rows.size(), 2);

        const auto row = rows.first().toMap();

        QVERIFY(row.value("platform")
                    .toString().isEmpty());

        QVERIFY(row.value("scheduledPlatform")
                    .toString().isEmpty());
    }

    void darwinSuppressionClearedOnClose()
    {
        TransitBoardController controller;
        prepareLiveController(controller);

        controller.m_darwinSuppressedUntilMs =
            QDateTime::currentMSecsSinceEpoch() + 60000;

        controller.m_darwinPlatformsUntilMs =
            QDateTime::currentMSecsSinceEpoch() + 60000;

        controller.closeBoard();

        QCOMPARE(
            controller.m_darwinSuppressedUntilMs,
            qint64(0));

        QCOMPARE(
            controller.m_darwinPlatformsUntilMs,
            qint64(0));
    }

    void liveDarwinReplacesRailwayRows()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        controller.applyLiveRailwayBoard(
            liveTestBoard());

        QCOMPARE(controller.rows().size(), 2);

        int darwin = 0;
        int bus = 0;

        for (const auto &entry : controller.rows()) {

            const auto row = entry.toMap();

            if (row.value("provider").toString()
                    == "darwin") {
                ++darwin;
                QVERIFY(row.value("tripId")
                            .toString().isEmpty());
            }

            if (row.value("transportMode").toString()
                    == "bus")
                ++bus;

            QVERIFY(
                !row.value("tripId").toString()
                    .contains("_gb-national-rail_"));
        }

        QCOMPARE(darwin, 1);
        QCOMPARE(bus, 1);
    }

    void liveDarwinPreservesMixedAttribution()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        controller.applyLiveRailwayBoard(
            liveTestBoard());

        QVERIFY(controller.railwayEnriched());

        QCOMPARE(
            controller.boardAttribution(),
            QString("Transitous + National Rail Darwin"));
    }

    void liveDarwinSuppressionPreservesBus()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        controller.applyLiveRailwayBoard(
            liveTestBoard(false));

        QCOMPARE(controller.rows().size(), 1);

        QCOMPARE(
            controller.rows().first().toMap()
                .value("transportMode").toString(),
            QString("bus"));

        QVERIFY(!controller.boardError().isEmpty());
    }

    void liveDarwinExpiryRemovesLiveRows()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        controller.applyLiveRailwayBoard(
            liveTestBoard());

        controller.resetRailwayEnrichment();

        QCOMPARE(controller.rows().size(), 1);

        QVERIFY(!controller.m_darwinLiveBoard);
        QVERIFY(!controller.railwayEnriched());
    }

    void liveDarwinWrongDirectionIgnored()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        auto board = liveTestBoard();
        board["direction"] = "arrivals";

        controller.applyLiveRailwayBoard(board);

        QCOMPARE(
            controller.rows(),
            controller.m_baseRows);

        QVERIFY(!controller.m_darwinLiveBoard);
    }

    void liveDarwinSyntheticIgnored()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        auto board = liveTestBoard();
        board["synthetic"] = true;

        controller.applyLiveRailwayBoard(board);

        QVERIFY(!controller.m_darwinLiveBoard);
    }

    void liveDarwinStaleBoardIgnored()
    {
        TransitBoardController controller;

        prepareLiveController(controller);

        auto board = liveTestBoard();

        board["generated_at"] =
            QDateTime::currentDateTimeUtc()
                .addSecs(-600)
                .toString(Qt::ISODate);

        controller.applyLiveRailwayBoard(board);

        QVERIFY(!controller.m_darwinLiveBoard);
    }



    void initTestCase()
    {
        QVERIFY(settingsDirectory.isValid());

        QSettings::setDefaultFormat(QSettings::IniFormat);

        QSettings::setPath(
            QSettings::IniFormat,
            QSettings::UserScope,
            settingsDirectory.path());

        QCoreApplication::setOrganizationName(
            "AheadControllerTests");
    }

    void delayApplied()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        const auto row = controller.rows().first().toMap();

        QCOMPARE(row.value("status").toString(),
                 QString("delayed"));

        QCOMPARE(row.value("expectedText").toString(),
                 QString("08:22"));

        QCOMPARE(row.value("delaySeconds").toLongLong(),
                 qint64(420));

        QVERIFY(controller.railwayEnriched());
    }

    void platformChanged()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        const auto row = controller.rows().first().toMap();

        QCOMPARE(row.value("platform").toString(),
                 QString("2"));

        QCOMPARE(row.value("scheduledPlatform").toString(),
                 QString("1"));
    }

    void originalTripPreserved()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QCOMPARE(
            controller.rows().first().toMap()
                .value("tripId").toString(),
            tripId());
    }

    void busUnchanged()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QCOMPARE(controller.rows().last().toMap(),
                 busRow());
    }

    void cancellationApplied()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response("cancelled"), events(), false);

        const auto row = controller.rows().first().toMap();

        QVERIFY(row.value("cancelled").toBool());

        QCOMPARE(row.value("status").toString(),
                 QString("cancelled"));

        QCOMPARE(row.value("expectedText").toString(),
                 QString());

        QCOMPARE(row.value("cancellationReason").toString(),
                 QString("Synthetic cancellation"));
    }

    void actualDepartureApplied()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response("departed"), events(), false);

        const auto row = controller.rows().first().toMap();

        QCOMPARE(row.value("expectedText").toString(),
                 QString("08:23"));

        QCOMPARE(row.value("darwinStatus").toString(),
                 QString("departed"));
    }

    void arrivalApplied()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response("delayed", true), events(), true);

        QCOMPARE(
            controller.rows().first().toMap()
                .value("delaySeconds").toLongLong(),
            qint64(480));
    }

    void wrongDirectionRejected()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response("delayed", true), events(), false);

        QVERIFY(!controller.railwayEnriched());
        QCOMPARE(controller.rows(), controller.m_baseRows);
    }

    void duplicateEventsRejected()
    {
        TransitBoardController controller;
        prepare(controller);

        auto duplicate = events();
        duplicate.append(duplicate.first());

        controller.applyRailwayEnrichment(
            response(), duplicate, false);

        QVERIFY(!controller.railwayEnriched());
    }

    void wrongStationRejected()
    {
        TransitBoardController controller;
        prepare(controller);

        auto data = response();
        data["station_crs"] = "SKI";

        controller.applyRailwayEnrichment(
            data, events(), false);

        QVERIFY(!controller.railwayEnriched());
    }

    void cancelledServiceNotReinstated()
    {
        TransitBoardController controller;

        auto row = railRow();
        row["cancelled"] = true;
        row["status"] = "cancelled";

        controller.m_baseRows = {row};
        controller.m_rows = controller.m_baseRows;

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(!controller.railwayEnriched());

        QVERIFY(controller.rows().first().toMap()
            .value("cancelled").toBool());
    }

    void resetRestoresOriginalTimetable()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(controller.railwayEnriched());

        controller.resetRailwayEnrichment();

        QCOMPARE(controller.rows(), controller.m_baseRows);
        QVERIFY(!controller.railwayEnriched());

        QCOMPARE(controller.boardAttribution(),
                 QString("Transitous"));
    }

    void selectedServiceSynchronised()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.m_service = railRow();

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QCOMPARE(controller.service()
            .value("liveProvider").toString(),
            QString("darwin"));

        controller.resetRailwayEnrichment();

        QVERIFY(!controller.service().contains(
            "liveProvider"));

        QCOMPARE(controller.service()
            .value("platform").toString(),
            QString("1"));
    }

    void syntheticAttribution()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(controller.boardAttribution()
            .contains("synthetic"));

        QVERIFY(controller.rows().first().toMap()
            .value("darwinSynthetic").toBool());
    }

    void enrichmentExpiry()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(controller.m_enrichmentExpiry.isActive());

        controller.m_enrichmentExpiry.start(20);

        QTRY_VERIFY_WITH_TIMEOUT(
            !controller.railwayEnriched(), 1000);

        QCOMPARE(controller.rows(), controller.m_baseRows);
    }

    void closeBoardClearsEnrichment()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.applyRailwayEnrichment(
            response(), events(), false);

        controller.closeBoard();

        QVERIFY(controller.rows().isEmpty());
        QVERIFY(controller.m_baseRows.isEmpty());
        QVERIFY(!controller.railwayEnriched());
        QVERIFY(!controller.m_enrichmentExpiry.isActive());
    }

    void selectedServiceDisappears()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.m_service = railRow();

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(controller.service().contains(
            "liveProvider"));

        controller.m_baseRows.clear();
        controller.m_rows.clear();

        controller.resetRailwayEnrichment();

        QVERIFY(!controller.service().contains(
            "liveProvider"));

        QCOMPARE(controller.service()
            .value("platform").toString(),
            QString("1"));

        QCOMPARE(controller.service()
            .value("tripId").toString(),
            tripId());
    }

    void selectedServiceBecomesAmbiguous()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.m_service = railRow();

        controller.applyRailwayEnrichment(
            response(), events(), false);

        controller.m_baseRows = {
            railRow(), railRow()
        };

        controller.resetRailwayEnrichment();

        QVERIFY(!controller.service().contains(
            "liveProvider"));

        QCOMPARE(controller.service()
            .value("status").toString(),
            QString("scheduled"));
    }

    void closeServiceClearsOriginalSnapshot()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.m_service = railRow();

        controller.applyRailwayEnrichment(
            response(), events(), false);

        QVERIFY(!controller.m_serviceBase.isEmpty());

        controller.closeService();

        QVERIFY(controller.service().isEmpty());
        QVERIFY(controller.m_serviceBase.isEmpty());
    }

    void originalSnapshotMissing()
    {
        TransitBoardController controller;
        prepare(controller);

        controller.m_service = railRow();

        controller.applyRailwayEnrichment(
            response(), events(), false);

        controller.m_serviceBase.clear();
        controller.m_baseRows.clear();
        controller.m_rows.clear();

        controller.resetRailwayEnrichment();

        const auto service = controller.service();

        QVERIFY(!service.contains("liveProvider"));
        QVERIFY(!service.contains("darwinServiceId"));
        QVERIFY(!service.value("realTime").toBool());

        QCOMPARE(service.value("platform").toString(),
                 QString("1"));

        QCOMPARE(service.value("status").toString(),
                 QString("scheduled"));
    }

};

QTEST_GUILESS_MAIN(TransitControllerTests)

#include "tst_transitcontroller.moc"
