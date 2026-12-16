
#include "RailwayJourneyCache.h"
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include "RailwayJourneyController.h"
#include <QtTest>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDateTime>
#include <QUrlQuery>

#include "OpenTransitParser.h"
#include "OpenTransitClient.h"

class DarwinLiveTests : public QObject
{
    Q_OBJECT

private:
    QJsonObject fixture;

    QVariantMap parse(const QJsonObject &object)
    {
        return OpenTransitParser::parseLiveRailBoard(
            object, "CEY", false);
    }

    void modifyFirst(
        QJsonObject &board,
        const QString &key,
        const QJsonValue &value)
    {
        auto services = board.value("services").toArray();
        auto service = services.at(0).toObject();

        service.insert(key, value);
        services.replace(0, service);

        board.insert("services", services);
    }

private:


    QVariantMap cacheFixture(
        const QString &identity = "092H19MA16",
        const QString &date = "2026-12-16")
    {
        QVariantMap point;
        point["tiploc"] = "CONONLY";
        point["departure"] = "0734";

        QVariantList points;
        points.append(point);

        QVariantMap journey;
        journey["schema_version"] = 1;
        journey["experimental"] = true;
        journey["status"] = "journey_candidate";
        journey["train_id"] = identity;
        journey["train_uid"] = "Y43357";
        journey["operating_date"] = date;
        journey["reporting_id"] = "2H19M";
        journey["timing_points"] = points;

        return journey;
    }

private slots:


    void railwayCacheExpiredJourney()
    {
        const QString directory =
            QString::fromLocal8Bit(
                qgetenv("AHEAD_RAILWAY_EXPIRY_FIXTURE"));

        if (directory.isEmpty())
            QSKIP("Expiry fixture not configured");

        RailwayJourneyCache cache(directory);

        QVERIFY(cache.load(
            "092H19MA16", "2026-12-16").isEmpty());

        QVERIFY(cache.recentJourneys().isEmpty());

        cache.prune();

        QVERIFY(!QFile::exists(
            directory
            + "/2026-12-16_092H19MA16.json"));
    }

    void railwayCacheRoundTrip()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        RailwayJourneyCache cache(directory.path());

        QVERIFY(cache.store(cacheFixture()));

        auto result = cache.load(
            "092H19MA16", "2026-12-16");

        QCOMPARE(
            result.value("train_uid").toString(),
            QString("Y43357"));

        QCOMPARE(
            result.value("timing_points").toList().size(),
            1);
    }

    void railwayCachePersistence()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        {
            RailwayJourneyCache cache(directory.path());
            QVERIFY(cache.store(cacheFixture()));
        }

        RailwayJourneyCache reopened(directory.path());

        QVERIFY(!reopened.load(
            "092H19MA16", "2026-12-16").isEmpty());
    }

    void railwayCacheDateIsolation()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QVERIFY(cache.store(cacheFixture()));

        QVERIFY(cache.load(
            "092H19MA16", "2026-12-15").isEmpty());

        QVERIFY(cache.store(cacheFixture(
            "092H19MA16", "2026-12-15")));

        QCOMPARE(cache.recentJourneys().size(), 2);
    }

    void railwayCacheIdentityIsolation()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QVERIFY(cache.store(cacheFixture()));

        QVERIFY(cache.load(
            "092H20MA16", "2026-12-16").isEmpty());
    }

    void railwayCacheInvalidIdentity()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QVERIFY(!cache.store(cacheFixture(
            "../INVALID")));

        QVERIFY(cache.recentJourneys().isEmpty());
    }

    void railwayCacheInvalidDate()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QVERIFY(!cache.store(cacheFixture(
            "092H19MA16", "invalid")));
    }

    void railwayCacheInvalidSchema()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        auto journey = cacheFixture();
        journey["schema_version"] = 99;

        QVERIFY(!cache.store(journey));
    }

    void railwayCacheCorruptFile()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QFile file(directory.path()
            + "/2026-12-16_092H19MA16.json");

        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{invalid json");
        file.close();

        QVERIFY(cache.load(
            "092H19MA16", "2026-12-16").isEmpty());

        QVERIFY(cache.recentJourneys().isEmpty());

        cache.prune();

        QVERIFY(!file.exists());
    }

    void railwayCacheReplacement()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        auto journey = cacheFixture();
        QVERIFY(cache.store(journey));

        journey["generated_ms"] = 123456;
        QVERIFY(cache.store(journey));

        QCOMPARE(cache.load(
            "092H19MA16", "2026-12-16")
            .value("generated_ms").toInt(), 123456);

        QCOMPARE(cache.recentJourneys().size(), 1);
    }

    void railwayCacheClear()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        QVERIFY(cache.store(cacheFixture()));

        cache.clear();

        QVERIFY(cache.recentJourneys().isEmpty());

        QVERIFY(cache.load(
            "092H19MA16", "2026-12-16").isEmpty());
    }

    void railwayCacheCapacity()
    {
        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());

        for (int i = 0; i < 55; ++i) {

            const QString identity =
                QString("%1").arg(
                    i, 10, 10, QChar('0'));

            QVERIFY(cache.store(
                cacheFixture(identity)));
        }

        QCOMPARE(cache.recentJourneys().size(), 50);

        QCOMPARE(
            QDir(directory.path()).entryList(
                QStringList() << "*.json",
                QDir::Files).size(),
            50);
    }



    void railwayStationReferences()
    {
        QVariantMap coords;
        coords["latitude"] = 53.9;
        coords["longitude"] = -2.0;
        coords["source"] = "naptan";
        coords["kind"] = "station_reference";
        QVariantMap location;
        location["name"] = "Test station";
        location["crs"] = "AAA";
        location["tiploc"] = "TEST";
        location["coordinates"] = coords;
        QVariantMap point;
        point["tiploc"] = "TEST";
        point["location"] = location;
        QVariantMap last;
        last["point_index"] = 0;
        last["tiploc"] = "TEST";
        last["position_type"] = "reported_timing_point";
        QVariantMap journey;
        journey["last_reported_location"] = last;
        journey["timing_points"] = QVariantList() << point;
        auto stations = RailwayJourneyController::stationReferences(journey);
        QCOMPARE(stations.size(), 1);
        QCOMPARE(stations.first().toMap().value("latitude").toDouble(), 53.9);
        QVERIFY(stations.first().toMap().value("last_reported").toBool());

        QTemporaryDir directory;
        RailwayJourneyCache cache(directory.path());
        auto cached = cacheFixture();
        cached["timing_points"] = journey["timing_points"];
        QVERIFY(cache.store(cached));
        QCOMPARE(RailwayJourneyController::stationReferences(
            cache.load("092H19MA16", "2026-12-16")).size(), 1);

        coords["latitude"] = "53.9";
        location["coordinates"] = coords;
        point["location"] = location;
        journey["timing_points"] = QVariantList() << point;
        QVERIFY(RailwayJourneyController::stationReferences(journey).isEmpty());

        coords["latitude"] = 91.0;
        location["coordinates"] = coords;
        point["location"] = location;
        journey["timing_points"] = QVariantList() << point;
        QVERIFY(RailwayJourneyController::stationReferences(journey).isEmpty());

        location.remove("coordinates");
        point["location"] = location;
        journey["timing_points"] = QVariantList() << point;
        QVERIFY(RailwayJourneyController::stationReferences(journey).isEmpty());
    }

    void railwayControllerInitialState()
    {
        RailwayJourneyController controller;

        QVERIFY(controller.results().isEmpty());
        QVERIFY(controller.journey().isEmpty());
        QVERIFY(!controller.searchBusy());
        QVERIFY(!controller.journeyBusy());
        QVERIFY(!controller.searchCompleted());
        QVERIFY(controller.searchError().isEmpty());
        QVERIFY(controller.journeyError().isEmpty());
    }

    void railwayControllerUnavailableSearch()
    {
        RailwayJourneyController controller;

        controller.search(
            "2H19", "2026-12-16");

        QVERIFY(!controller.searchBusy());
        QVERIFY(!controller.searchCompleted());
        QVERIFY(!controller.searchError().isEmpty());
        QVERIFY(controller.results().isEmpty());
    }

    void railwayControllerUnavailableJourney()
    {
        RailwayJourneyController controller;

        controller.openJourney(
            "092H19MA16", "2026-12-16");

        QVERIFY(!controller.journeyBusy());
        QVERIFY(!controller.journeyError().isEmpty());
        QVERIFY(controller.journey().isEmpty());
    }

    void railwayControllerClearSearch()
    {
        RailwayJourneyController controller;

        controller.search(
            "2H19", "2026-12-16");

        controller.clearSearch();

        QVERIFY(controller.results().isEmpty());
        QVERIFY(controller.searchError().isEmpty());
        QVERIFY(!controller.searchBusy());
        QVERIFY(!controller.searchCompleted());
        QVERIFY(!controller.truncated());
    }

    void railwayControllerCloseJourney()
    {
        RailwayJourneyController controller;

        controller.openJourney(
            "092H19MA16", "2026-12-16");

        controller.closeJourney();

        QVERIFY(controller.journey().isEmpty());
        QVERIFY(controller.journeyError().isEmpty());
        QVERIFY(!controller.journeyBusy());
    }

    void railwayControllerRefreshWithoutJourney()
    {
        RailwayJourneyController controller;

        controller.refreshJourney();

        QVERIFY(!controller.journeyBusy());
        QVERIFY(controller.journeyError().isEmpty());
    }

    void railwayControllerIndependentStates()
    {
        RailwayJourneyController controller;

        controller.search(
            "2H19", "2026-12-16");

        controller.openJourney(
            "092H19MA16", "2026-12-16");

        QVERIFY(!controller.searchError().isEmpty());
        QVERIFY(!controller.journeyError().isEmpty());

        controller.clearSearch();

        QVERIFY(controller.searchError().isEmpty());
        QVERIFY(!controller.journeyError().isEmpty());

        controller.closeJourney();

        QVERIFY(controller.journeyError().isEmpty());
    }

    void railwayControllerInvalidSearch()
    {
        RailwayJourneyController controller;

        controller.setPrivateTransitConfiguration(
            []() {
                return QUrl(
                    "https://traffic.thegreens.uk");
            },
            OpenTransitClient::CredentialsProvider());

        controller.search(
            "../invalid", "2026-12-16");

        QVERIFY(!controller.searchBusy());
        QVERIFY(!controller.searchError().isEmpty());
    }

    void railwayControllerInvalidJourney()
    {
        RailwayJourneyController controller;

        controller.setPrivateTransitConfiguration(
            []() {
                return QUrl(
                    "https://traffic.thegreens.uk");
            },
            OpenTransitClient::CredentialsProvider());

        controller.openJourney(
            "INVALID", "2026-12-16");

        QVERIFY(!controller.journeyBusy());
        QVERIFY(!controller.journeyError().isEmpty());
    }

    void railwayControllerConfigurationReset()
    {
        RailwayJourneyController controller;

        controller.search(
            "2H19", "2026-12-16");

        controller.openJourney(
            "092H19MA16", "2026-12-16");

        controller.setPrivateTransitConfiguration(
            std::function<QUrl()>(),
            OpenTransitClient::CredentialsProvider());

        QVERIFY(controller.searchError().isEmpty());
        QVERIFY(controller.journeyError().isEmpty());
        QVERIFY(!controller.searchBusy());
        QVERIFY(!controller.journeyBusy());
    }



    void railwaySearchUrl()
    {
        const QUrl url =
            OpenTransitClient::railwaySearchUrl(
                QUrl("https://traffic.thegreens.uk"),
                "2h19",
                "2026-12-16");

        QVERIFY(url.isValid());

        QCOMPARE(
            url.path(),
            QString("/v1/rail/search"));

        QVERIFY(url.query().contains("query=2H19"));
        QVERIFY(url.query().contains(
            "operating_date=2026-12-16"));
    }

    void railwayJourneyUrl()
    {
        const QUrl url =
            OpenTransitClient::railwayJourneyUrl(
                QUrl("https://traffic.thegreens.uk"),
                "092H19MA16",
                "2026-12-16");

        QVERIFY(url.isValid());

        QCOMPARE(
            url.path(),
            QString("/v1/rail/journey/092H19MA16"));
    }

    void railwayInvalidQueryRejected()
    {
        QVERIFY(
            OpenTransitClient::railwaySearchUrl(
                QUrl("https://traffic.thegreens.uk"),
                "../invalid",
                "2026-12-16").isEmpty());
    }

    void railwayInvalidDateRejected()
    {
        QVERIFY(
            OpenTransitClient::railwaySearchUrl(
                QUrl("https://traffic.thegreens.uk"),
                "2H19",
                "2026-02-30").isEmpty());
    }

    void railwayInvalidIdentityRejected()
    {
        QVERIFY(
            OpenTransitClient::railwayJourneyUrl(
                QUrl("https://traffic.thegreens.uk"),
                "2H19",
                "2026-12-16").isEmpty());
    }

    void railwayUntrustedOriginRejected()
    {
        QVERIFY(
            OpenTransitClient::railwaySearchUrl(
                QUrl("https://example.com"),
                "2H19",
                "2026-12-16").isEmpty());
    }

    void railwayInsecureOriginRejected()
    {
        QVERIFY(
            OpenTransitClient::railwaySearchUrl(
                QUrl("http://traffic.thegreens.uk"),
                "2H19",
                "2026-12-16").isEmpty());
    }

    void railwayProductionLoopbackRejected()
    {
        QVERIFY(
            OpenTransitClient::railwaySearchUrl(
                QUrl("http://127.0.0.1:8781"),
                "2H19",
                "2026-12-16").isEmpty());
    }

    void railwayDevelopmentLoopbackAllowed()
    {
        const QUrl url =
            OpenTransitClient::railwaySearchUrl(
                QUrl("http://127.0.0.1:8781"),
                "2H19",
                "2026-12-16",
                true);

        QVERIFY(url.isValid());

        QCOMPARE(
            url.path(),
            QString("/v1/rail/search"));
    }



    void initTestCase()
    {
        const QString path = QString::fromLocal8Bit(qgetenv("AHEAD_DARWIN_CONTRACT"));

        QVERIFY2(
            !path.isEmpty(),
            "AHEAD_DARWIN_CONTRACT must specify the local fixture");

        QFile file(path);

        QVERIFY(file.open(QIODevice::ReadOnly));

        QJsonParseError error;

        const auto document =
            QJsonDocument::fromJson(
                file.readAll(), &error);

        QCOMPARE(error.error, QJsonParseError::NoError);

        QVERIFY(document.isObject());

        fixture = document.object();

        QVERIFY(!fixture.value("services").toArray().isEmpty());
    }

    void capturedBoardAccepted()
    {
        const auto board = parse(fixture);

        QVERIFY(!board.isEmpty());

        QCOMPARE(
            board.value("provider").toString(),
            QString("darwin"));
    }

    void allServicesPreserved()
    {
        const auto board = parse(fixture);

        QCOMPARE(
            board.value("services").toList().size(),
            fixture.value("services").toArray().size());
    }

    void callingGroupsPreserved()
    {
        const auto board = parse(fixture);

        const auto services =
            board.value("services").toList();

        QVERIFY(!services.isEmpty());

        const auto service = services.first().toMap();

        QVERIFY(
            !service.value("subsequent_calling_points")
                .toList().isEmpty());
    }

    void wrongStationRejected()
    {
        QVERIFY(
            OpenTransitParser::parseLiveRailBoard(
                fixture, "LDS", false).isEmpty());
    }

    void wrongDirectionRejected()
    {
        QVERIFY(
            OpenTransitParser::parseLiveRailBoard(
                fixture, "CEY", true).isEmpty());
    }

    void syntheticRejected()
    {
        auto board = fixture;
        board["synthetic"] = true;

        QVERIFY(parse(board).isEmpty());
    }

    void missingSyntheticFlagRejected()
    {
        auto board = fixture;
        board.remove("synthetic");

        QVERIFY(parse(board).isEmpty());
    }

    void unsupportedSchemaRejected()
    {
        auto board = fixture;
        board["schema_version"] = 2;

        QVERIFY(parse(board).isEmpty());
    }

    void wrongProviderRejected()
    {
        auto board = fixture;
        board["provider"] = "transitous";

        QVERIFY(parse(board).isEmpty());
    }

    void invalidTimestampRejected()
    {
        auto board = fixture;
        board["generated_at"] = "not-a-date";

        QVERIFY(parse(board).isEmpty());
    }

    void timezoneRequired()
    {
        auto board = fixture;
        board["generated_at"] = "2026-12-15T15:42:00";

        QVERIFY(parse(board).isEmpty());
    }

    void duplicateServicesRejected()
    {
        auto board = fixture;
        auto services = board.value("services").toArray();

        services.append(services.at(0));
        board["services"] = services;

        QVERIFY(parse(board).isEmpty());
    }

    void emptyServiceIdRejected()
    {
        auto board = fixture;

        modifyFirst(board, "service_id", "");

        QVERIFY(parse(board).isEmpty());
    }

    void wrongServiceStationRejected()
    {
        auto board = fixture;

        modifyFirst(board, "station_crs", "LDS");

        QVERIFY(parse(board).isEmpty());
    }

    void wrongServiceDirectionRejected()
    {
        auto board = fixture;

        modifyFirst(board, "direction", "arrivals");

        QVERIFY(parse(board).isEmpty());
    }

    void invalidServiceStatusRejected()
    {
        auto board = fixture;

        modifyFirst(board, "status", "invented");

        QVERIFY(parse(board).isEmpty());
    }

    void malformedCallingGroupsRejected()
    {
        auto board = fixture;

        modifyFirst(
            board,
            "subsequent_calling_points",
            QString("invalid"));

        QVERIFY(parse(board).isEmpty());
    }

    void suppressedPlatformsRejected()
    {
        auto board = fixture;

        board["platform_available"] = false;

        modifyFirst(board, "platform", "2");

        QVERIFY(parse(board).isEmpty());
    }

    void suppressedServicesAccepted()
    {
        auto board = fixture;

        board["available"] = false;
        board["services"] = QJsonArray();

        const auto parsed = parse(board);

        QVERIFY(!parsed.isEmpty());

        QVERIFY(!parsed.value("available").toBool());

        QVERIFY(parsed.value("services").toList().isEmpty());
    }

    void suppressedServicesWithRowsRejected()
    {
        auto board = fixture;
        board["available"] = false;

        QVERIFY(parse(board).isEmpty());
    }

    void emptyAvailableBoardAccepted()
    {
        auto board = fixture;

        board["available"] = true;
        board["services"] = QJsonArray();

        QVERIFY(!parse(board).isEmpty());
    }

    void httpsUrl()
    {
        const auto url =
            OpenTransitClient::liveBoardUrl(
                QUrl("https://example.com"),
                "CEY");

        QCOMPARE(
            url.path(),
            QString("/v1/rail/live-board"));

        const QUrlQuery query(url);

        QCOMPARE(
            query.queryItemValue("crs"),
            QString("CEY"));

        QCOMPARE(
            query.queryItemValue("direction"),
            QString("departures"));
    }

    void arrivalsUrl()
    {
        const auto url =
            OpenTransitClient::liveBoardUrl(
                QUrl("https://example.com"),
                "CEY", true);

        QCOMPARE(
            QUrlQuery(url).queryItemValue("direction"),
            QString("arrivals"));
    }

    void insecureRemoteOriginRejected()
    {
        QVERIFY(
            OpenTransitClient::liveBoardUrl(
                QUrl("http://example.com"),
                "CEY", false, true).isEmpty());
    }

    void loopbackDevelopmentOrigin()
    {
        QVERIFY(
            !OpenTransitClient::liveBoardUrl(
                QUrl("http://127.0.0.1:8781"),
                "CEY", false, true).isEmpty());
    }

    void loopbackProductionRejected()
    {
        QVERIFY(
            OpenTransitClient::liveBoardUrl(
                QUrl("http://127.0.0.1:8781"),
                "CEY").isEmpty());
    }

    void invalidCrsRejected()
    {
        QVERIFY(
            OpenTransitClient::liveBoardUrl(
                QUrl("https://example.com"),
                "../CEY").isEmpty());
    }

    void freshBoardAccepted()
    {
        auto board = fixture;

        const QString now =
            QDateTime::currentDateTimeUtc()
                .toString(Qt::ISODate);

        board["generated_at"] = now;
        board["fetched_at"] = now;

        QVERIFY(OpenTransitClient::freshBoard(board));
    }

    void expiredBoardRejected()
    {
        auto board = fixture;

        const QString old =
            QDateTime::currentDateTimeUtc()
                .addSecs(-600)
                .toString(Qt::ISODate);

        board["generated_at"] = old;
        board["fetched_at"] = old;

        QVERIFY(!OpenTransitClient::freshBoard(board));
    }


    void nativeRowsPreserved()
    {
        const auto board = parse(fixture);

        QVERIFY(!board.isEmpty());

        const auto rows =
            OpenTransitParser::liveRailRows(
                board, "gb-national-rail_910GCONONLY");

        QCOMPARE(
            rows.size(),
            fixture.value("services").toArray().size());
    }

    void nativeRowProvider()
    {
        const auto rows =
            OpenTransitParser::liveRailRows(
                parse(fixture), "TEST");

        QVERIFY(!rows.isEmpty());

        const auto row = rows.first().toMap();

        QCOMPARE(
            row.value("provider").toString(),
            QString("darwin"));

        QCOMPARE(
            row.value("transportMode").toString(),
            QString("train"));
    }

    void nativeRowTripIdIsolation()
    {
        const auto rows =
            OpenTransitParser::liveRailRows(
                parse(fixture), "TEST");

        QVERIFY(!rows.isEmpty());

        for (const auto &entry : rows) {

            const auto row = entry.toMap();

            QVERIFY(
                row.value("tripId").toString().isEmpty());

            QVERIFY(
                !row.value("darwinServiceId")
                    .toString().isEmpty());
        }
    }

    void uidTimetableUrl()
    {
        const auto url = OpenTransitClient::railwayJourneyUrl(
            QUrl("https://traffic.thegreens.uk"), "W39254", "2026-12-16");
        QCOMPARE(url.path(), QString("/v1/rail/journey/W39254"));
        QCOMPARE(QUrlQuery(url).queryItemValue("timetable_only"), QString("true"));
        const auto live = OpenTransitClient::railwayJourneyUrl(
            QUrl("https://traffic.thegreens.uk"), "301B36MS16", "2026-12-16");
        QVERIFY(!QUrlQuery(live).hasQueryItem("timetable_only"));
    }

    void selectedDarwinServiceUrl()
    {
        const auto url = OpenTransitClient::liveServiceUrl(
            QUrl("https://traffic.thegreens.uk"), "LDS", false,
            "TEST+ID/=", "2026-12-16T18:20:00+00:00");
        QVERIFY(url.isValid());
        QCOMPARE(url.path(), QString("/v1/rail/live-board"));
        QUrlQuery query(url);
        QCOMPARE(query.queryItemValue("service_id", QUrl::FullyDecoded), QString("TEST+ID/="));
        QCOMPARE(query.queryItemValue("scheduled_time", QUrl::FullyDecoded), QString("2026-12-16T18:20:00+00:00"));
        QVERIFY(OpenTransitClient::liveServiceUrl(QUrl("https://example.com"),
            "LDS", false, "TEST", "2026-12-16T18:20:00+00:00").isEmpty());
    }

    void widerRailwayBoard()
    {
        QVariantMap first, later, bus, live;
        first["tripId"] = "1_gb-national-rail_A";
        first["transportMode"] = "train";
        first["scheduledMs"] = 1000;
        later = first;
        later["tripId"] = "1_gb-national-rail_B";
        later["scheduledMs"] = 3000;
        later["realTime"] = true;
        bus["transportMode"] = "bus";
        live["scheduledMs"] = 2000;
        live["provider"] = "darwin";
        const QVariantList base = QVariantList() << first << later << bus;
        auto rows = OpenTransitParser::mergeLiveRailRows(base, QVariantList() << live, true, true);
        QCOMPARE(rows.size(), 3);
        QVERIFY(rows.at(1).toMap().value("railwayTimetableOnly").toBool());
        QVERIFY(!rows.at(1).toMap().value("realTime").toBool());
        QCOMPARE(OpenTransitParser::mergeLiveRailRows(base, {}, false, false).size(), 1);
        QCOMPARE(OpenTransitParser::mergeLiveRailRows(base, {}, true, true).size(), 3);
    }

    void railwayTrackingOptionalIdentity()
    {
        auto board = parse(fixture);
        QVERIFY(!board.isEmpty());
        auto services = board.value("services").toList();
        QVERIFY(!services.isEmpty());
        auto service = services.first().toMap();
        service["cancelled"] = false;
        service["status"] = "scheduled";
        service["scheduled_time"] = "2026-12-16T15:20:00+00:00";
        QVariantMap tracking;
        tracking["status"] = "matched";
        tracking["method"] = "unique_schedule_activation";
        tracking["darwin_service_id"] = service.value("service_id");
        tracking["station_crs"] = service.value("station_crs");
        tracking["direction"] = service.value("direction");
        tracking["scheduled_time"] = service.value("scheduled_time");
        tracking["train_id"] = "092H19MA16";
        tracking["operating_date"] = "2026-12-16";
        service["railway_tracking"] = tracking;
        services[0] = service;
        board["services"] = services;
        auto row = OpenTransitParser::liveRailRows(board, "TEST").first().toMap();
        QCOMPARE(row.value("railwayTrackingTrainId").toString(), QString("092H19MA16"));
        QCOMPARE(row.value("railwayTrackingDate").toString(), QString("2026-12-16"));

        const auto validTracking = tracking;
        for (int i = 0; i < 5; ++i) {
            tracking = validTracking;
            service["cancelled"] = false;
            if (i == 0) tracking["status"] = "ambiguous";
            if (i == 1) tracking["train_id"] = "../INVALID";
            if (i == 2) tracking["darwin_service_id"] = "OTHER";
            if (i == 3) tracking["operating_date"] = "2026-12-14";
            if (i == 4) service["cancelled"] = true;
            service["railway_tracking"] = tracking;
            services[0] = service;
            board["services"] = services;
            const auto rows = OpenTransitParser::liveRailRows(board, "TEST");
            QCOMPARE(rows.size(), services.size());
            QVERIFY(!rows.first().toMap().contains("railwayTrackingTrainId"));
        }
        service.remove("railway_tracking");
        service["cancelled"] = false;
        services[0] = service;
        board["services"] = services;
        QVERIFY(!OpenTransitParser::liveRailRows(board, "TEST").first().toMap()
            .contains("railwayTrackingTrainId"));
    }

    void nativeRowDetailsPreserved()
    {
        const auto rows =
            OpenTransitParser::liveRailRows(
                parse(fixture), "TEST");

        QVERIFY(!rows.isEmpty());

        const auto details =
            rows.first().toMap()
                .value("darwinDetails").toMap();

        QVERIFY(!details.isEmpty());

        QVERIFY(details.contains(
            "previous_calling_points"));

        QVERIFY(details.contains(
            "subsequent_calling_points"));
    }

    void nativeRowPlatformSuppression()
    {
        auto board = parse(fixture);

        board["platform_available"] = false;

        const auto rows =
            OpenTransitParser::liveRailRows(
                board, "TEST");

        QVERIFY(!rows.isEmpty());

        for (const auto &entry : rows)
            QVERIFY(entry.toMap().value("platform")
                        .toString().isEmpty());
    }

    void nativeUnavailableStation()
    {
        auto board = parse(fixture);

        board["available"] = false;

        QVERIFY(
            OpenTransitParser::liveRailRows(
                board, "TEST").isEmpty());
    }

    void nativeRowStationIdentity()
    {
        const auto rows =
            OpenTransitParser::liveRailRows(
                parse(fixture),
                "gb-national-rail_910GCONONLY");

        QVERIFY(!rows.isEmpty());

        QCOMPARE(
            rows.first().toMap()
                .value("stopId").toString(),
            QString("gb-national-rail_910GCONONLY"));
    }


    void cloudflareAuthentication()
    {
        QNetworkRequest request(
            QUrl("https://traffic.thegreens.uk/v1/rail/live-board"));

        QVERIFY(OpenTransitClient::applyPrivateAuthentication(
            request, "TEST-CLIENT", "TEST-SECRET"));

        QCOMPARE(
            request.rawHeader("CF-Access-Client-Id"),
            QByteArray("TEST-CLIENT"));

        QCOMPARE(
            request.rawHeader("CF-Access-Client-Secret"),
            QByteArray("TEST-SECRET"));
    }

    void cloudflareUntrustedOrigins_data()
    {
        QTest::addColumn<QString>("url");

        QTest::newRow("external")
            << QString("https://example.com");

        QTest::newRow("insecure")
            << QString("http://traffic.thegreens.uk");

        QTest::newRow("alternate-port")
            << QString("https://traffic.thegreens.uk:8443");

        QTest::newRow("lookalike")
            << QString("https://traffic.thegreens.uk.example.com");

        QTest::newRow("loopback")
            << QString("http://127.0.0.1:8781");

        QTest::newRow("userinfo")
            << QString("https://user@traffic.thegreens.uk");

        QTest::newRow("fragment")
            << QString("https://traffic.thegreens.uk/#test");
    }

    void cloudflareUntrustedOrigins()
    {
        QFETCH(QString, url);

        QNetworkRequest request{QUrl(url)};

        QVERIFY(!OpenTransitClient::applyPrivateAuthentication(
            request, "TEST-CLIENT", "TEST-SECRET"));

        QVERIFY(!request.hasRawHeader(
            "CF-Access-Client-Id"));

        QVERIFY(!request.hasRawHeader(
            "CF-Access-Client-Secret"));
    }

    void cloudflareMissingCredentials()
    {
        QNetworkRequest request(
            QUrl("https://traffic.thegreens.uk"));

        QVERIFY(!OpenTransitClient::applyPrivateAuthentication(
            request, "TEST-CLIENT", QString()));

        QVERIFY(!request.hasRawHeader(
            "CF-Access-Client-Id"));
    }

    void cloudflareHeaderInjectionRejected()
    {
        QNetworkRequest request(
            QUrl("https://traffic.thegreens.uk"));

        QVERIFY(!OpenTransitClient::applyPrivateAuthentication(
            request, "TEST-CLIENT", "BAD\r\nHEADER"));

        QVERIFY(!request.hasRawHeader(
            "CF-Access-Client-Secret"));
    }

    void cloudflareExplicitHttpsPort()
    {
        QNetworkRequest request(
            QUrl("https://traffic.thegreens.uk:443"));

        QVERIFY(OpenTransitClient::applyPrivateAuthentication(
            request, "TEST-CLIENT", "TEST-SECRET"));
    }

    void liveNetworkRequest()
    {
        if (qgetenv("AHEAD_DARWIN_LIVE_TEST") != "1")
            QSKIP("Live backend test not enabled");

        OpenTransitClient client;

        bool finished = false;
        bool success = false;

        QVariantMap result;
        QString error;

        client.fetchLiveBoard(
            QUrl("http://127.0.0.1:8781"),
            "CEY",
            false,
            [&](bool ok,
                const QVariantMap &board,
                const QString &message) {

                success = ok;
                result = board;
                error = message;
                finished = true;
            },
            true);

        QTRY_VERIFY_WITH_TIMEOUT(finished, 12000);

        QVERIFY2(success, qPrintable(error));

        QCOMPARE(
            result.value("provider").toString(),
            QString("darwin"));

        QVERIFY(!result.value("synthetic").toBool());

        QCOMPARE(
            result.value("station").toMap()
                .value("crs").toString(),
            QString("CEY"));
    }
};

QTEST_GUILESS_MAIN(DarwinLiveTests)

#include "tst_darwinlive.moc"
