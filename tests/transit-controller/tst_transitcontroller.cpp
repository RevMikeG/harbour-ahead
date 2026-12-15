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

private slots:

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
