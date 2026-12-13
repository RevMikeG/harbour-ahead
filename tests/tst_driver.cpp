#include <QtTest>
#include <QGeoCoordinate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QUrlQuery>
#include <cmath>

#include "ChargingStations.h"
#include "ChargingDetour.h"
#include "FlexiblePolyline.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include "NavGeo.h"
#include "Navigator.h"
#include "TrafficIncidents.h"
#include "TripPlanner.h"
#include "AppSettings.h"
#include "HereClient.h"
#include "TransitousClient.h"
#include "RoadAlerts.h"
#include "SignPacks.h"
#include "SpeedLimitStore.h"
#include <QTemporaryDir>
#include <QDir>
#include <QStandardPaths>
#include <QSettings>

class TstDriver : public QObject
{
    Q_OBJECT

private slots:
    void charging_detourComparison();
    void charging_detourValidation();
    void charging_requestFilters();
    void charging_parseCompatibilityAndLicence();
    void charging_routeMatching();
    void charging_invalidSearch();
    void nhVmsParser();
    void nhRestrictionsParser();
    void nhRouteMatching();
    void nhJourneyDeduplication();
    void nhJourneyCacheProgress();
    void streetWorksParser();
    void streetWorksRouteMatching();
    void streetWorksClosureOverlap();
    // --- FlexiblePolyline --------------------------------------------
    void polyline_decodesKnownEncoding();
    void polyline_rejectsBadVersion();
    void polyline_emptyInputGivesEmptyOutput();

    // --- ItineraryParser -----------------------------------------------
    void parser_routeActionOffsetsAreFlattenedAcrossSections();
    void parser_legActionOffsetsStayLocal();
    void parser_tomtomRoute();
    void parser_tomtomMotorwayExits();
    void navigator_tomtomLanePreview();
    void parser_structuredJunctionGuidance();
    void parser_hereCombinedRoundaboutAngles();
    void parser_hereGroupedRoundabouts();
    void parser_timeTextExtractsHHMM();
    void parser_carTrafficDelayIsDurationMinusBase();

    // --- HereUrls --------------------------------------------------
    void urls_routeOmitsCourseByDefault();
    void urls_searchCountryScope();
    void urls_routeAddsCourseWhenGiven();
    void urls_pedestrianRouteSendsDepartureTimeAny();
    void urls_carRouteOmitsDepartureTime();
    void urls_bicycleShortestSetsRoutingMode();
    void urls_viasAreAskedToPassThrough();
    void urls_drivingVias();
    void parser_viaValidation();
    void parser_tomtomVias();
    void navigator_drivingVias();
    void navigator_passengerPermission();
    void navigator_journeyEditTransaction();
    void navigator_journeyEditInvalidatedByArrival();
    void urls_valhallaRequestCarriesViasAndNoKey();
    void parser_valhallaRouteBecomesAnItinerary();
    void navigator_stopIsReachedByWalkingUpToIt();
    void urls_transitReturnIncludesActions();
    void urls_redactHidesApiKeyValue();
    void urls_trafficFollowsDrivingProvider();
    void usage_classifiesRequests();
    void usage_trafficBudget();
    void usage_trafficThreshold();
    void incidents_requestAndParse();
    void incidents_directionalMatch();
    void incidents_overlapAndJourneyBar();
    void incidents_significantAhead();
    void incidents_here();
    void incidents_open();
    void incidents_ukRoad();
    void incidents_ntisSupplement();
    void traffic_savingThreshold();

    // --- NavGeo ------------------------------------------------------
    void navgeo_metersBetweenMatchesKnownDistance();
    void navgeo_daylight();
    void planner_requestsModesOnDemand();
    void navgeo_projectOntoSegmentFindsMidpoint();
    void navgeo_projectOntoSegmentClampsPastEndpoints();

    // --- Navigator -------------------------------------------------
    void navigator_tracksProgressAndRemainingTime();
    void navigator_firesArrivedNearFinalPoint();
    void navigator_thenPreviewOnlyWhenManeuversAreClose();
    void navigator_announcesEachTierExactlyOnce();
    void navigator_addStopIsWalkAndBikeOnly();
    void navigator_failedAddStopIsDropped();
    void navigator_stopIsReachedAndTripContinues();
    void navigator_offRouteWaitsBeforeRerouting();
    void navigator_missedRightTurn();
    void navigator_completedRightTurn();
    void navigator_offRouteCannotArrive();
    void navigator_rerouteRespectsCooldownAndPerTripLimit();
    void navigator_emptyRerouteRetries();
    void navigator_movingHereReplacement();
    void navigator_slightlyOffRouteWaitsLonger();
    void navigator_snapsFixesOntoTheRoute();

    // --- Navigator transit -------------------------------------------
    void parser_stopExpectedMsEqualsTime();
    void transitous_requestContracts();
    void transitous_boardContracts();
    void transitous_tripContracts();
    void transitous_parserContracts();
    void transit_walksWaitsRidesAlightsAndArrives();
    void transit_countsStopsByTimetableWithNoGpsFix();
    void transit_alightAnnouncementsFireExactlyOnce();
    void transit_missedConnectionSetsFlagWithoutRequest();
    void transit_replanTransitMakesExactlyOneRequest();
    void transit_delayRefreshUpdatesMatchingLegOnly();
    void transit_delayRefreshNoMatchKeepsOldPlan();
    void transit_hurryWhenWalkIsLongerThanTimeToDeparture();
    void transit_offRouteOnWalkLegReroutesPedestrianToLegEnd();

    // --- Sign packs and road alerts ------------------------------------------
    void navgeo_angleDiffWrapsAround();
    void navgeo_bearingDegreesCardinals();
    void signpacks_roundTripKeepsRecords();
    void signpacks_rejectsDamagedFiles();
    void signpacks_atomicPair();
    void speedlimit_rejectsMalformedFiles();
    void signpacks_nearAndCovers();
    void roadalerts_routeAlertFiresOnceAndClearsAfterPassing();
    void roadalerts_routeIgnoresOppositeDirectionAndSideStreets();
    void roadalerts_camerasOnlyWhenEnabled();
    void roadalerts_freeDriveUsesHeadingCone();
    void roadalerts_lookaheadGrowsWithSpeed();
    void roadalerts_inactiveStaysSilentAndNoDataIsReported();
    void roadalerts_fixtureAlongRouteCar();
    void tolls_parserListsCountriesAndAvoidSegments();
    void tolls_urlAndBody();
    void speedlimit_parserReadsHereSpans();
    void speedlimit_storeEncodeLoadLookup();
    void speedlimit_storeCrossesTileBorders();
    void speedlimit_rejectsAmbiguousParallelRoads();
    void roadalerts_rejectsWrongDirectionRouteLimit();
    void roadalerts_speedLimitFromRouteThenRoadData();
    void roadalerts_overspeedThresholds();
};

// Encoded with a from-scratch encoder that mirrors FlexiblePolyline::decode()
// (version=1, precision=5, no third dimension); verified in Python to decode
// back to these exact points before being pasted in here.
void TstDriver::planner_requestsModesOnDemand()
{
    AppSettings settings;
    HereClient client;
    client.setFixtureDir(QStringLiteral(FIXTURE_DIR));
    TripPlanner planner(&settings, &client);
    const QVariantMap from{{QStringLiteral("lat"), 52.5}, {QStringLiteral("lng"), 13.4}};
    const QVariantMap to{{QStringLiteral("lat"), 52.52}, {QStringLiteral("lng"), 13.38}};
    const QString car = QStringLiteral("car");
    const QString walk = QStringLiteral("pedestrian");
    const QString transit = QStringLiteral("transit");
    planner.setFrom(from);
    planner.setTo(to);
    planner.plan();
    QCOMPARE(planner.status().size(), 1);
    QCOMPARE(planner.status().value(car).toString(), QStringLiteral("loading"));
    QTRY_VERIFY(planner.status().value(car).toString() != QLatin1String("loading"));
    const QVariantMap first = planner.results();
    planner.setSelectedMode(walk);
    QCOMPARE(planner.status().size(), 2);
    QCOMPARE(planner.status().value(walk).toString(), QStringLiteral("loading"));
    QTRY_VERIFY(planner.status().value(walk).toString() != QLatin1String("loading"));
    planner.setSelectedMode(car);
    QCOMPARE(planner.results().value(car), first.value(car));
    QVERIFY(planner.status().value(car).toString() != QLatin1String("loading"));
    QVERIFY(!planner.status().contains(transit));
    planner.setTo(from);
    planner.plan();
    QCOMPARE(planner.status().size(), 1);
    QVERIFY(!planner.results().contains(walk));
    planner.clear();
    planner.setSelectedMode(transit);
    QVERIFY(planner.status().isEmpty());
    QTest::qWait(400);
    QVERIFY(planner.status().isEmpty());
}

void TstDriver::urls_trafficFollowsDrivingProvider()
{
    const QString here = QStringLiteral("here-test");
    const QString tomtom = QStringLiteral("tomtom-test");
    const QString provider = QStringLiteral("tomtom");
    const QString day = HereUrls::selectedTrafficTiles(provider, here, tomtom, false);
    const QString night = HereUrls::selectedTrafficTiles(provider, here, tomtom, true);
    QVERIFY(day.startsWith(QStringLiteral("https://api.tomtom.com/")));
    QVERIFY(day.contains(QStringLiteral("/relative0/{z}/{x}/{y}.png")));
    QVERIFY(night.contains(QStringLiteral("/relative0-dark/{z}/{x}/{y}.png")));
    QVERIFY(day.contains(QStringLiteral("key=tomtom-test")));
    QVERIFY(day.contains(QStringLiteral("tileSize=512")));
    QVERIFY(!day.contains(here));
    QVERIFY(HereUrls::selectedTrafficTiles(provider, here, QString(), false).isEmpty());
    const QString hereTile = HereUrls::selectedTrafficTiles(QStringLiteral("here"), here, tomtom, false);
    QVERIFY(hereTile.contains(QStringLiteral("traffic.maps.hereapi.com")));
    QVERIFY(!hereTile.contains(tomtom));
    QVERIFY(hereTile.contains(QStringLiteral("size=512")));
}

void TstDriver::usage_classifiesRequests()
{
    QCOMPARE(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://autosuggest.search.hereapi.com/v1/autosuggest"))), QStringLiteral("hereSearch"));
    QCOMPARE(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://router.hereapi.com/v8/routes"))), QStringLiteral("hereRouting"));
    QCOMPARE(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://transit.router.hereapi.com/v8/routes"))), QStringLiteral("hereTransit"));
    QCOMPARE(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://api.tomtom.com/routing/1/calculateRoute/test/json"))), QStringLiteral("tomtomRouting"));
    QCOMPARE(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://valhalla1.openstreetmap.de/route"))), QStringLiteral("valhallaRouting"));
    QVERIFY(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://example.org/"))).isEmpty());
    QVERIFY(AppSettings::apiRequestCategory(QUrl(QStringLiteral("https://router.hereapi.com.example.org/"))).isEmpty());
}

void TstDriver::usage_trafficThreshold()
{
    QVERIFY(AppSettings::trafficBudgetAvailable(189999, 200000));
    QVERIFY(!AppSettings::trafficBudgetAvailable(190000, 200000));
    QVERIFY(AppSettings::trafficBudgetAvailable(19999, 30000));
    QVERIFY(!AppSettings::trafficBudgetAvailable(20000, 30000));
    QVERIFY(!AppSettings::trafficBudgetAvailable(0, 10000));
    QVERIFY(!AppSettings::trafficBudgetAvailable(-1, 200000));
}

void TstDriver::usage_trafficBudget()
{
    // Isolate this test from the user's actual application settings.
    QStandardPaths::setTestModeEnabled(true);
    const QString originalName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(QStringLiteral("ahead-traffic-budget-test"));
    const QString file = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
                         + QStringLiteral("/settings.conf");
    {
        QSettings isolated(file, QSettings::IniFormat);
        isolated.clear();
        isolated.sync();
        AppSettings settings;
        QVERIFY(settings.traffic());
        QVERIFY(settings.trafficIncidents());
        QSignalSpy overlayChanged(&settings,&AppSettings::trafficChanged);
        QSignalSpy incidentsChanged(&settings,&AppSettings::trafficIncidentsChanged);
        settings.setTraffic(false);
        QVERIFY(!settings.traffic());
        QVERIFY(settings.trafficIncidents());
        QCOMPARE(overlayChanged.count(),1);
        QCOMPARE(incidentsChanged.count(),0);
        settings.setTrafficIncidents(false);
        QVERIFY(!settings.traffic());
        QVERIFY(!settings.trafficIncidents());
        settings.setTraffic(true);
        QVERIFY(settings.traffic());
        QVERIFY(!settings.trafficIncidents());
        QCOMPARE(incidentsChanged.count(),1);
        {
            AppSettings persisted;
            QVERIFY(persisted.traffic());
            QVERIFY(!persisted.trafficIncidents());
        }
        settings.setTrafficIncidents(true);
        const auto defaults = settings.trafficBudget();
        QCOMPARE(defaults.value(QStringLiteral("here")).toMap().value(QStringLiteral("limit")).toInt(), 30000);
        QCOMPARE(defaults.value(QStringLiteral("tomtom")).toMap().value(QStringLiteral("limit")).toInt(), 200000);
        QVERIFY(!defaults.value(QStringLiteral("tomtom")).toMap().value(QStringLiteral("reported")).toBool());
        QVERIFY(!settings.saveTrafficBudget(QStringLiteral("unknown"), 200000, 1));
        QVERIFY(!settings.saveTrafficBudget(QStringLiteral("tomtom"), 0, 1));
        QVERIFY(!settings.saveTrafficBudget(QStringLiteral("tomtom"), 200000, -1));
        QVERIFY(settings.saveTrafficBudget(QStringLiteral("tomtom"), 210000, 57946));
        const auto saved = settings.trafficBudget().value(QStringLiteral("tomtom")).toMap();
        QCOMPARE(saved.value(QStringLiteral("limit")).toInt(), 210000);
        QCOMPARE(saved.value(QStringLiteral("used")).toInt(), 57946);
        QVERIFY(saved.value(QStringLiteral("reported")).toBool());
        AppSettings reopened;
        QCOMPARE(reopened.trafficBudget().value(QStringLiteral("tomtom")).toMap(), saved);
        QVERIFY(settings.apiUsage().isEmpty());
    }
    {
        QSettings isolated(file, QSettings::IniFormat);
        isolated.clear();
        isolated.sync();
    }
    QCoreApplication::setApplicationName(originalName);
    QStandardPaths::setTestModeEnabled(false);
}

void TstDriver::incidents_requestAndParse()
{
    const auto url=TrafficIncidents::requestUrl(QStringLiteral("test"),{{53.0,-2.0},{53.3,-2.0}}, {0,33300},0);
    QVERIFY(!url.isEmpty());
    QCOMPARE(AppSettings::apiRequestCategory(url),QStringLiteral("tomtomIncidents"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("timeValidityFilter")),QStringLiteral("present"));
    const auto doc=QJsonDocument::fromJson(R"({"incidents":[{"geometry":{"type":"Point","coordinates":[-2,53]},"properties":{"id":"a","iconCategory":1,"timeValidity":"present"}},{"geometry":{"type":"Point","coordinates":[-2,53]},"properties":{"id":"a","iconCategory":1,"timeValidity":"present"}},{"geometry":{"type":"Point","coordinates":[999,53]},"properties":{"id":"b","iconCategory":9,"timeValidity":"present"}}]})");
    const auto list=TrafficIncidents::parse(doc.object());
    QCOMPARE(list.size(),1);
    QCOMPARE(list.first().toMap().value(QStringLiteral("type")).toString(),QStringLiteral("accident"));
}
void TstDriver::incidents_directionalMatch()
{
    const auto json=QJsonDocument::fromJson(R"({"incidents":[{"geometry":{"type":"LineString","coordinates":[[-2,53.001],[-2,53.002]]},"properties":{"id":"forward","iconCategory":9,"timeValidity":"present"}},{"geometry":{"type":"LineString","coordinates":[[-2,53.002],[-2,53.001]]},"properties":{"id":"reverse","iconCategory":9,"timeValidity":"present"}},{"geometry":{"type":"Point","coordinates":[-2,53.001]},"properties":{"id":"point","iconCategory":1,"timeValidity":"present"}}]})");
    const auto matched=TrafficIncidents::matchRoute(TrafficIncidents::parse(json.object()),{{53,-2},{53.01,-2}},{0,1112},0);
    QCOMPARE(matched.size(),2);
    QSet<QString> ids;
    for (const auto &v:matched) {
        const auto item=v.toMap();
        const auto id=item.value("id").toString();
        ids.insert(id);
        if (id==QLatin1String("tomtom:point")) {
            QVERIFY(item.value("approximate").toBool());
            QVERIFY(!item.value("directionVerified").toBool());
        } else QVERIFY(!item.value("approximate").toBool());
    }
    QVERIFY(ids.contains("tomtom:forward"));
    QVERIFY(ids.contains("tomtom:point"));
    QVERIFY(!ids.contains("tomtom:reverse"));
    auto point=matched.first().toMap();
    point.insert("geometry",QVariantMap{{"type","Point"},{"coordinates",QVariantList{-2.01,53.001}}});
    QVERIFY(TrafficIncidents::matchRoute({point},{{53,-2},{53.01,-2}},{0,1112},0).isEmpty());
    point.insert("geometry",QVariantMap{{"type","Point"},{"coordinates",QVariantList{-2.0,53.001}}});
    QVERIFY(TrafficIncidents::matchRoute({point},{{53,-2},{53.01,-2}},{0,1112},300).isEmpty());
}
void TstDriver::incidents_overlapAndJourneyBar()
{
    const TrafficIncidents::Coordinates route{{53.0,-2.0},{53.01,-2.0}};
    const QVector<qreal> distances{0,1112};
    const auto doc=QJsonDocument::fromJson(R"({"incidents":[{"geometry":{"type":"LineString","coordinates":[[-2,52.98],[-2,53.006]]},"properties":{"id":"overlap","iconCategory":9,"timeValidity":"present"}},{"geometry":{"type":"LineString","coordinates":[[-2,53.006],[-2,52.98]]},"properties":{"id":"reverse","iconCategory":9,"timeValidity":"present"}},{"geometry":{"type":"LineString","coordinates":[[-2.01,52.98],[-2.01,53.006]]},"properties":{"id":"parallel","iconCategory":9,"timeValidity":"present"}}]})");
    const auto matches=TrafficIncidents::matchRoute(TrafficIncidents::parse(doc.object()),route,distances,200);
    QCOMPARE(matches.size(),1);
    QCOMPARE(matches.first().toMap().value("id").toString(),QStringLiteral("tomtom:overlap"));
    QVERIFY(qAbs(matches.first().toMap().value("along").toDouble()-200.0)<1.0);
    Navigator nav(nullptr,nullptr);
    nav.m_mode=QStringLiteral("car");
    nav.m_state=QStringLiteral("guiding");
    nav.m_totalLength=10000;
    nav.m_remainingDistance=10000;
    nav.m_traveled=0;
    const QStringList types{"accident","closure","congestion","roadworks","hazard","lane_restriction","nh_speed","nh_vms","nh_signal","sm_roadworks","nh_closure"};
    const auto expiry=QDateTime::currentDateTimeUtc().addSecs(60).toString(Qt::ISODate);
    for(int i=0;i<types.size();++i) {
        nav.m_journeyReports.append(QVariantMap{{"id",QString::number(i)},{"type",types[i]},
            {"along",double(500+i*500)},{"endTime",expiry}});
    }
    const auto visible=nav.journeyBarIncidents();
    QCOMPARE(visible.size(),types.size());
    for(int i=0;i<types.size();++i) {
        const auto item=visible[i].toMap();
        QCOMPARE(item.value("type").toString(),types[i]);
        QVERIFY(qAbs(item.value("fraction").toDouble()-(500+i*500)/10000.0)<0.00001);
    }
    nav.m_traveled=1100;
    nav.m_remainingDistance=8900;
    QCOMPARE(nav.journeyBarIncidents().size(),types.size()-2);
}

void TstDriver::incidents_significantAhead()
{
    QVariantList items;
    items.append(QVariantMap{{QStringLiteral("type"),QStringLiteral("accident")},{QStringLiteral("distance"),500}});
    items.append(QVariantMap{{QStringLiteral("type"),QStringLiteral("closure")},{QStringLiteral("distance"),3000}});
    items.append(QVariantMap{{QStringLiteral("type"),QStringLiteral("roadworks")},{QStringLiteral("distance"),200}});
    QCOMPARE(TrafficIncidents::significantAhead(items,1000).size(),1);
}
void TstDriver::incidents_here()
{
    auto url=TrafficIncidents::hereRequestUrl(QStringLiteral("key"),{{53,-2},{53.01,-2}},{0,1112},0);
    QCOMPARE(AppSettings::apiRequestCategory(url),QStringLiteral("hereIncidents"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("locationReferencing")),QStringLiteral("shape"));
    QVERIFY(QUrlQuery(url).queryItemValue(QStringLiteral("in")).startsWith(QStringLiteral("bbox:")));
    auto doc=QJsonDocument::fromJson(R"({"results":[{"incidentDetails":{"id":"a","type":"construction","description":{"value":"Road works"}},"location":{"shape":{"links":[{"points":[{"lat":53.001,"lng":-2},{"lat":53.002,"lng":-2}]}]}}}]})");
    const auto items=TrafficIncidents::parseHere(doc.object());
    QCOMPARE(items.size(),1);
    QCOMPARE(items.first().toMap().value(QStringLiteral("type")).toString(),QStringLiteral("roadworks"));
    QCOMPARE(TrafficIncidents::matchRoute(items,{{53,-2},{53.01,-2}},{0,1112},0).size(),1);
    auto single=QJsonDocument::fromJson(R"({"results":[{"incidentDetails":{"id":"p","type":"accident"},"location":{"shape":{"links":[{"points":[{"lat":53.001,"lng":-2}]}]}}}]})");
    const auto points=TrafficIncidents::parseHere(single.object());
    QCOMPARE(points.size(),1);
    const auto matched=TrafficIncidents::matchRoute(points,{{53,-2},{53.01,-2}},{0,1112},0);
    QCOMPARE(matched.size(),1);
    QVERIFY(matched.first().toMap().value("approximate").toBool());
}
void TstDriver::incidents_ukRoad()
{
    QCOMPARE(TrafficIncidents::ukRoadNumber(QStringLiteral("A1(M) northbound")),QStringLiteral("A1(M)"));
    QVERIFY(TrafficIncidents::ukRoadNumber(QStringLiteral("M1 / M62")).isEmpty());
    const qint64 now=1796300000;
    QJsonObject doc{{QStringLiteral("schema_version"),1},{QStringLiteral("country"),QStringLiteral("GB")},
        {QStringLiteral("private"),true},{QStringLiteral("navigation_eligible"),false},
        {QStringLiteral("redistribution_allowed"),false},{QStringLiteral("attribution"),QStringLiteral("National Highways")},
        {QStringLiteral("generated_at"),double(now-1)},{QStringLiteral("expires_at"),double(now+30)}};
    auto sig=QJsonDocument::fromJson(R"({"road":"M1","coordinates":[-2,53],"navigation_eligible":false,"redistribution_allowed":false,"last_observed":{"state":"reported","mandatory_mph":40,"advisory_mph":30}})").object();
    sig.insert(QStringLiteral("publication"),double(now-5)); sig.insert(QStringLiteral("expires_at"),double(now+175));
    doc.insert(QStringLiteral("signals"),QJsonArray{sig});
    QDateTime expiry;
    QCOMPARE(TrafficIncidents::parseUkRoad(doc,QStringLiteral("M1"),true,now,expiry).size(),1);
    QVERIFY(TrafficIncidents::parseUkRoad(doc,QStringLiteral("M62"),true,now,expiry).isEmpty());
    QVERIFY(TrafficIncidents::parseUkRoad(doc,QStringLiteral("M1"),true,now+31,expiry).isEmpty());
    sig.insert("unit_id",QStringLiteral("test-unit"));
    sig.insert("index",QStringLiteral("1"));
    sig.insert("source_direction",QStringLiteral("northBound"));
    auto state=sig.value("last_observed").toObject();
    state.insert("lane_count",4);
    state.insert("closed_lanes",QJsonArray{3,4});
    sig.insert("last_observed",state);
    doc.insert("signals",QJsonArray{sig});
    const auto parsed=TrafficIncidents::parseUkRoad(doc,QStringLiteral("M1"),true,now,expiry);
    QCOMPARE(parsed.size(),1);
    const auto item=parsed.first().toMap();
    QCOMPARE(item.value("id").toString(),QStringLiteral("ntis:signal:test-unit:1"));
    QCOMPARE(item.value("type").toString(),QStringLiteral("nh_signal"));
    QCOMPARE(item.value("laneCount").toInt(),4);
    QCOMPARE(item.value("closedLanes").toList(),(QVariantList{3,4}));
    QCOMPARE(item.value("publication").toDouble(),double(now-5));
    QVERIFY(!item.value("navigation_eligible").toBool());
    QVERIFY(!item.value("redistribution_allowed").toBool());
    QVERIFY(expiry.isValid());
    state.insert("state",QStringLiteral("blank"));
    sig.insert("last_observed",state);
    doc.insert("signals",QJsonArray{sig});
    QVERIFY(TrafficIncidents::parseUkRoad(doc,QStringLiteral("M1"),true,now,expiry).isEmpty());
}
void TstDriver::incidents_open()
{
    const auto now=QDateTime::currentDateTimeUtc();
    QJsonObject doc{{QStringLiteral("schema_version"),1},{QStringLiteral("country"),QStringLiteral("FI")},
        {QStringLiteral("generated_at"),now.addSecs(-10).toString(Qt::ISODate)},
        {QStringLiteral("expires_at"),now.addSecs(300).toString(Qt::ISODate)},
        {QStringLiteral("incidents"),QJsonArray()}};
    QVariantList items; QDateTime expiry;
    QVERIFY(TrafficIncidents::parseOpen(doc,QStringLiteral("FI"),items,expiry));
    QVERIFY(!TrafficIncidents::parseOpen(doc,QStringLiteral("DE"),items,expiry));
    doc.insert(QStringLiteral("expires_at"),now.addSecs(-1).toString(Qt::ISODate));
    QVERIFY(!TrafficIncidents::parseOpen(doc,QStringLiteral("FI"),items,expiry));
    QVERIFY(TrafficIncidents::candidateCountries({{60,25},{60.01,25}},{0,1112},0).contains(QStringLiteral("FI")));
}
void TstDriver::traffic_savingThreshold()
{
    QVERIFY(Navigator::worthwhileTrafficSaving(3600, 3420));
    QVERIFY(!Navigator::worthwhileTrafficSaving(3600, 3421));
    QVERIFY(!Navigator::worthwhileTrafficSaving(7200, 6900));
    QVERIFY(Navigator::worthwhileTrafficSaving(7200, 6840));
    QVERIFY(!Navigator::worthwhileTrafficSaving(0, 0));
}

void TstDriver::polyline_decodesKnownEncoding()
{
    const auto pts = FlexiblePolyline::decode(QStringLiteral("BFoz5xJ67i1B1B7PzIha9L7Y"));
    QCOMPARE(pts.size(), 4);
    // Precision 5 means the encoder itself rounds each coordinate to 5 decimals
    // before encoding, so the decoded values are compared against that rounded
    // form, not the original unrounded input the string was generated from.
    QVERIFY(qAbs(pts[0].lat - 50.10228) < 1e-9);
    QVERIFY(qAbs(pts[0].lng - 8.69821) < 1e-9);
    QVERIFY(qAbs(pts[3].lat - 50.09872) < 1e-9);
    QVERIFY(qAbs(pts[3].lng - 8.68752) < 1e-9);
}

void TstDriver::polyline_rejectsBadVersion()
{
    // First varint (version) decodes to 2, which decode() must refuse.
    QVERIFY(FlexiblePolyline::decode(QStringLiteral("CFoz5xJ")).isEmpty());
}

void TstDriver::polyline_emptyInputGivesEmptyOutput()
{
    QVERIFY(FlexiblePolyline::decode(QString()).isEmpty());
}

namespace {

QJsonObject makeSection(const QString &type, double depLat, double depLng, double arrLat, double arrLng,
                        int duration, int length, const QJsonArray &actions = QJsonArray())
{
    QJsonObject dep, depPlace, depLoc;
    depLoc[QStringLiteral("lat")] = depLat;
    depLoc[QStringLiteral("lng")] = depLng;
    depPlace[QStringLiteral("location")] = depLoc;
    depPlace[QStringLiteral("name")] = QStringLiteral("A");
    dep[QStringLiteral("place")] = depPlace;
    dep[QStringLiteral("time")] = QStringLiteral("2026-01-01T10:00:00+01:00");

    QJsonObject arr, arrPlace, arrLoc;
    arrLoc[QStringLiteral("lat")] = arrLat;
    arrLoc[QStringLiteral("lng")] = arrLng;
    arrPlace[QStringLiteral("location")] = arrLoc;
    arrPlace[QStringLiteral("name")] = QStringLiteral("B");
    arr[QStringLiteral("place")] = arrPlace;
    arr[QStringLiteral("time")] = QStringLiteral("2026-01-01T10:10:00+01:00");

    QJsonObject sum;
    sum[QStringLiteral("duration")] = duration;
    sum[QStringLiteral("length")] = length;

    QJsonObject s;
    s[QStringLiteral("type")] = type;
    s[QStringLiteral("polyline")] = QString();
    s[QStringLiteral("departure")] = dep;
    s[QStringLiteral("arrival")] = arr;
    s[QStringLiteral("summary")] = sum;
    s[QStringLiteral("actions")] = actions;
    return s;
}

QJsonArray makeActions(const QVector<QPair<QString, int>> &actionOffsets)
{
    QJsonArray out;
    for (const auto &ao : actionOffsets) {
        QJsonObject a;
        a[QStringLiteral("action")] = ao.first;
        a[QStringLiteral("offset")] = ao.second;
        a[QStringLiteral("length")] = 0;
        a[QStringLiteral("duration")] = 0;
        out.append(a);
    }
    return out;
}

}

// Section 1 has 3 polyline points (so its actions' own offsets run 0..2);
// section 2's actions must come back shifted by 3 once flattened to route level.
void TstDriver::parser_routeActionOffsetsAreFlattenedAcrossSections()
{
    QJsonArray s1Actions = makeActions({{QStringLiteral("depart"), 0}, {QStringLiteral("turn"), 2}});
    QJsonArray s2Actions = makeActions({{QStringLiteral("arrive"), 0}});

    QJsonObject s1 = makeSection(QStringLiteral("vehicle"), 52.0, 13.0, 52.1, 13.1, 300, 1000, s1Actions);
    // Give section 1 a 3-point polyline so decodeCoords().size() == 3.
    s1[QStringLiteral("polyline")] = QStringLiteral("BFoz5xJ67i1B1B7PzIha");
    QJsonObject s2 = makeSection(QStringLiteral("vehicle"), 52.1, 13.1, 52.2, 13.2, 200, 500, s2Actions);

    QJsonObject route;
    route[QStringLiteral("sections")] = QJsonArray{s1, s2};
    QJsonObject root;
    root[QStringLiteral("routes")] = QJsonArray{route};

    const QVariantList items = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
    QCOMPARE(items.size(), 1);
    const QVariantList actions = items.first().toMap().value(QStringLiteral("actions")).toList();
    QCOMPARE(actions.size(), 3);
    QCOMPARE(actions[0].toMap().value(QStringLiteral("offset")).toInt(), 0);
    QCOMPARE(actions[1].toMap().value(QStringLiteral("offset")).toInt(), 2);
    // section 2's "arrive" had local offset 0; route-level it must land at 3
    // (section 1 contributed 3 coordinate points ahead of it).
    QCOMPARE(actions[2].toMap().value(QStringLiteral("offset")).toInt(), 3);

    const QVariantList legs = items.first().toMap().value(QStringLiteral("legs")).toList();
    QCOMPARE(legs.size(), 2);
    const QVariantList leg2Actions = legs[1].toMap().value(QStringLiteral("actions")).toList();
    // Per-leg actions stay leg-local: unlike the flattened list above, this must stay 0.
    QCOMPARE(leg2Actions[0].toMap().value(QStringLiteral("offset")).toInt(), 0);
}

void TstDriver::parser_structuredJunctionGuidance()
{
    const auto actions = makeActions({{QStringLiteral("depart"), 0}, {QStringLiteral("exit"), 1},
                                     {QStringLiteral("roundaboutEnter"), 2}, {QStringLiteral("roundaboutExit"), 3}});
    QJsonObject s = makeSection(QStringLiteral("vehicle"), 52, 13, 52.1, 13.1, 300, 1000, actions);
    s[QStringLiteral("turnByTurnActions")] = QJsonDocument::fromJson(R"json([
        {"action":"exit","offset":1,"direction":"left","currentRoad":{"type":"highway"},"exitSign":{"number":[{"value":"17"}]},
         "signpost":{"labels":[{"routeNumber":{"value":"A56"}},{"name":{"value":"Whitefield"}},{"name":{"value":"Prestwich"}}]}},
        {"action":"roundaboutEnter","offset":2},
        {"action":"roundaboutPass","offset":2},
        {"action":"roundaboutExit","offset":3,"exit":3,"roundaboutAngle":-244}
    ])json").array();
    QJsonObject route;
    route[QStringLiteral("sections")] = QJsonArray{s};
    QJsonObject root;
    root[QStringLiteral("routes")] = QJsonArray{route};
    const auto items = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
    QCOMPARE(items.size(), 1);
    const auto parsed = items.first().toMap().value(QStringLiteral("actions")).toList();
    QCOMPARE(parsed.size(), 4);
    QVERIFY(!parsed.at(0).toMap().contains(QStringLiteral("junctionGuidance")));
    const auto exit = parsed.at(1).toMap().value(QStringLiteral("junctionGuidance")).toMap();
    QCOMPARE(exit.value(QStringLiteral("exitNo")).toString(), QStringLiteral("17"));
    QCOMPARE(exit.value(QStringLiteral("ref")).toString(), QStringLiteral("A56"));
    QCOMPARE(exit.value(QStringLiteral("destinations")).toString(), QStringLiteral("Whitefield · Prestwich"));
    QVERIFY(exit.value(QStringLiteral("highway")).toBool());
    QCOMPARE(parsed.at(1).toMap().value(QStringLiteral("direction")).toString(), QStringLiteral("left"));
    const auto entry = parsed.at(2).toMap().value(QStringLiteral("junctionGuidance")).toMap();
    QCOMPARE(entry.value(QStringLiteral("roundaboutExit")).toInt(), 3);
    QCOMPARE(entry.value(QStringLiteral("roundaboutAngle")).toDouble(), -244.0);

    // Basic HERE response with no detailed actions: preserve explicit exit
    // number from the instruction rather than showing a misleading arrow.
    auto basic = actions;
    auto basicEntry = basic.at(2).toObject();
    basicEntry[QStringLiteral("instruction")] = QStringLiteral("Take the 1st exit from roundabout");
    basic[2] = basicEntry;
    s[QStringLiteral("actions")] = basic;
    s.remove(QStringLiteral("turnByTurnActions"));
    route[QStringLiteral("sections")] = QJsonArray{s};
    root[QStringLiteral("routes")] = QJsonArray{route};
    const auto fallback = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
    const auto fallbackEntry = fallback.first().toMap().value(QStringLiteral("actions")).toList().at(2).toMap().value(QStringLiteral("junctionGuidance")).toMap();
    QCOMPARE(fallbackEntry.value(QStringLiteral("roundaboutExit")).toInt(), 1);
    const auto fallbackExit = fallback.first().toMap().value(QStringLiteral("actions")).toList().at(3).toMap().value(QStringLiteral("junctionGuidance")).toMap();
    QCOMPARE(fallbackExit.value(QStringLiteral("roundaboutExit")).toInt(), 1);
    QVERIFY(!fallbackExit.contains(QStringLiteral("roundaboutExitBearing")));
}

void TstDriver::parser_hereCombinedRoundaboutAngles()
{
    // Synthetic action pairs exercising the angle values observed in a UK
    // route, plus a mirrored right-hand-traffic case. No provider geometry
    // is required for the schematic fallback.
    const QList<double> angles{-87, -214, -52, -236, -93, -180, -182, -144, 87, 214};
    const QList<double> bearings{-93, 34, -128, 56, -87, 0, 2, -36, 93, -34};
    for (int i = 0; i < angles.size(); ++i) {
        auto actions = makeActions({{QStringLiteral("depart"), 0},
                                    {QStringLiteral("roundaboutExit"), 1},
                                    {QStringLiteral("arrive"), 4}});
        auto basic = actions.at(1).toObject();
        basic[QStringLiteral("exit")] = 2;
        actions[1] = basic;
        auto s = makeSection(QStringLiteral("vehicle"), 52, 13, 52.1, 13.1, 300, 1000, actions);
        QJsonObject entry, exit;
        entry[QStringLiteral("action")] = QStringLiteral("roundaboutEnter");
        entry[QStringLiteral("offset")] = 1;
        exit[QStringLiteral("action")] = QStringLiteral("roundaboutExit");
        exit[QStringLiteral("offset")] = 2;
        exit[QStringLiteral("exit")] = 2;
        exit[QStringLiteral("roundaboutAngle")] = angles.at(i);
        s[QStringLiteral("turnByTurnActions")] = QJsonArray{entry, exit};
        QJsonObject route, root;
        route[QStringLiteral("sections")] = QJsonArray{s};
        root[QStringLiteral("routes")] = QJsonArray{route};
        const auto parsed = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
        QCOMPARE(parsed.size(), 1);
        const auto result = parsed.first().toMap().value(QStringLiteral("actions")).toList();
        QCOMPARE(result.size(), 3);
        const auto maneuver = result.at(1).toMap();
        QCOMPARE(maneuver.value(QStringLiteral("offset")).toInt(), 1);
        const auto g = maneuver.value(QStringLiteral("junctionGuidance")).toMap();
        QCOMPARE(g.value(QStringLiteral("roundaboutExit")).toInt(), 2);
        QVERIFY(g.contains(QStringLiteral("roundaboutClockwise")));
        QCOMPARE(g.value(QStringLiteral("roundaboutClockwise")).toBool(), angles.at(i) < 0);
        QVERIFY(g.contains(QStringLiteral("roundaboutExitBearing")));
        QCOMPARE(g.value(QStringLiteral("roundaboutExitBearing")).toDouble(), bearings.at(i));
    }
}

void TstDriver::parser_hereGroupedRoundabouts()
{
    auto basic=makeActions({{"depart",0},{"continue",1},{"arrive",11}});
    auto group=basic[1].toObject();
    group["instruction"]="Pass 3 roundabouts and continue on Hard Ings Road (A650)";
    group["duration"]=101;
    group["length"]=1001;
    basic[1]=group;
    auto section=makeSection("vehicle",53,-2,53.011,-2,101,1001,basic);
    section["polyline"]="BFgyvjK_zmMoGAoGAoGAoGAoGAoGAoGAoGAoGAoGAoGA";
    const auto detailed=QJsonDocument::fromJson(R"json([
        {"action":"roundaboutEnter","offset":2},
        {"action":"roundaboutPass","offset":2},
        {"action":"roundaboutExit","offset":3,"exit":2,"roundaboutAngle":-180},
        {"action":"roundaboutEnter","offset":5},
        {"action":"roundaboutExit","offset":5,"exit":1,"roundaboutAngle":-90},
        {"action":"roundaboutEnter","offset":8},
        {"action":"roundaboutExit","offset":9,"exit":3,"roundaboutAngle":-270}
    ])json").array();
    section["turnByTurnActions"]=detailed;
    auto parse=[&](const QJsonObject &s) {
        return ItineraryParser::parseRoutes(QJsonObject{{"routes",QJsonArray{
            QJsonObject{{"sections",QJsonArray{s}}}}}},"car");
    };
    const auto parsed=parse(section);
    QCOMPARE(parsed.size(),1);
    const auto itinerary=parsed.first().toMap();
    const auto steps=itinerary.value("actions").toList();
    QCOMPARE(steps.size(),6);
    int duration=0,length=0;
    const QVector<int> offsets{2,5,8}, exits{2,1,3};
    for(int i=0;i<steps.size();++i) {
        const auto m=steps[i].toMap();
        duration+=m.value("duration").toInt();
        length+=m.value("length").toInt();
        if(i>=2 && i<=4) {
            QCOMPARE(m.value("action").toString(),QStringLiteral("roundaboutExit"));
            QCOMPARE(m.value("offset").toInt(),offsets[i-2]);
            QCOMPARE(m.value("junctionGuidance").toMap().value("roundaboutExit").toInt(),exits[i-2]);
            QVERIFY(m.value("instruction").toString().contains(QString::number(exits[i-2])));
        }
    }
    QCOMPARE(duration,101);
    QCOMPARE(length,1001);
    QCOMPARE(itinerary.value("legs").toList().first().toMap().value("actions").toList(),steps);
    auto incomplete=detailed;
    incomplete.removeLast();
    section["turnByTurnActions"]=incomplete;
    QCOMPARE(parse(section).first().toMap().value("actions").toList().size(),3);
    incomplete.removeLast();
    section["turnByTurnActions"]=incomplete;
    QCOMPARE(parse(section).first().toMap().value("actions").toList().size(),3);
}

void TstDriver::parser_tomtomRoute()
{
    const auto root = QJsonDocument::fromJson(R"json({"routes":[{
      "summary":{"lengthInMeters":200,"travelTimeInSeconds":40,"trafficDelayInSeconds":10,"noTrafficTravelTimeInSeconds":25},
      "legs":[{"points":[{"latitude":53.8,"longitude":-1.55},{"latitude":53.801,"longitude":-1.55},{"latitude":53.802,"longitude":-1.55}]}],
      "sections":[{"sectionType":"SPEED_LIMIT","startPointIndex":0,"endPointIndex":1,"maxSpeedLimitInKmh":48},
        {"sectionType":"SPEED_LIMIT","startPointIndex":1,"endPointIndex":2,"maxSpeedLimitInKmh":80},
        {"sectionType":"SPEED_LIMIT","startPointIndex":0,"endPointIndex":9,"maxSpeedLimitInKmh":100},
        {"sectionType":"TRAFFIC","startPointIndex":0,"endPointIndex":1,"magnitudeOfDelay":3},
        {"sectionType":"LANES","startPointIndex":0,"endPointIndex":1,"lanes":[{"directions":["LEFT"],"follow":"LEFT"},{"directions":["STRAIGHT"]}]}],
      "guidance":{"instructions":[{"maneuver":"DEPART","pointIndex":0,"travelTimeInSeconds":0,"routeOffsetInMeters":0},
      {"maneuver":"ROUNDABOUT_LEFT","drivingSide":"LEFT","roundaboutExitNumber":1,"pointIndex":1,"travelTimeInSeconds":15,"routeOffsetInMeters":100,"message":"Take the first exit"},
      {"maneuver":"ARRIVE","pointIndex":2,"travelTimeInSeconds":40,"routeOffsetInMeters":200}]}
    }]})json").object();
    const auto routes = ItineraryParser::parseTomtom(root);
    QCOMPARE(routes.size(), 1);
    const auto it = routes.first().toMap();
    QCOMPARE(it.value(QStringLiteral("provider")).toString(), QStringLiteral("tomtom"));
    QCOMPARE(it.value(QStringLiteral("trafficDelay")).toInt(), 10);
    QCOMPARE(it.value(QStringLiteral("laneSections")).toList().size(), 1);
    const auto limits = it.value(QStringLiteral("speedLimits")).toList();
    QCOMPARE(limits.size(), 2);
    QCOMPARE(limits.first().toMap().value(QStringLiteral("kmh")).toInt(), 48);
    QCOMPARE(limits.last().toMap().value(QStringLiteral("kmh")).toInt(), 80);
    QCOMPARE(it.value(QStringLiteral("traffic")).toList().size(), 1);
    const auto actions = it.value(QStringLiteral("actions")).toList();
    QCOMPARE(actions.size(), 3);
    QCOMPARE(actions.at(1).toMap().value(QStringLiteral("duration")).toInt(), 25);
    QCOMPARE(actions.at(1).toMap().value(QStringLiteral("direction")).toString(), QStringLiteral("left"));
    const auto roundabout = actions.at(1).toMap().value(QStringLiteral("junctionGuidance")).toMap();
    QCOMPARE(roundabout.value(QStringLiteral("roundaboutExit")).toInt(), 1);
    QVERIFY(roundabout.value(QStringLiteral("roundaboutClockwise")).toBool());
    QCOMPARE(roundabout.value(QStringLiteral("roundaboutExitBearing")).toDouble(), -90.0);
}

void TstDriver::parser_tomtomMotorwayExits()
{
    const auto fixture = QJsonDocument::fromJson(R"json({"routes":[{
      "summary":{"lengthInMeters":200,"travelTimeInSeconds":40},
      "legs":[{"points":[{"latitude":53.8,"longitude":-1.55},{"latitude":53.801,"longitude":-1.55},{"latitude":53.802,"longitude":-1.55}]}],
      "guidance":{"instructions":[{"maneuver":"DEPART","pointIndex":0,"routeOffsetInMeters":0},
      {"maneuver":"MOTORWAY_EXIT_LEFT","pointIndex":1,"routeOffsetInMeters":100},
      {"maneuver":"ARRIVE","pointIndex":2,"routeOffsetInMeters":200}]}
    }]})json").object();
    const QStringList codes{QStringLiteral("MOTORWAY_EXIT_LEFT"), QStringLiteral("MOTORWAY_EXIT_RIGHT"),
                            QStringLiteral("TAKE_EXIT"), QStringLiteral("ENTER_MOTORWAY"),
                            QStringLiteral("BEAR_LEFT"), QStringLiteral("BEAR_RIGHT"),
                            QStringLiteral("SHARP_LEFT"), QStringLiteral("SHARP_RIGHT")};
    const QStringList expected{QStringLiteral("exit"), QStringLiteral("exit"), QStringLiteral("exit"), QStringLiteral("ramp"),
                               QStringLiteral("turn"), QStringLiteral("turn"), QStringLiteral("turn"), QStringLiteral("turn")};
    const QStringList directions{QStringLiteral("left"), QStringLiteral("right"), QString(), QString(),
                                 QStringLiteral("slightLeft"), QStringLiteral("slightRight"),
                                 QStringLiteral("sharpLeft"), QStringLiteral("sharpRight")};
    for (int i = 0; i < codes.size(); ++i) {
        QJsonObject root = fixture;
        auto routes = root.value(QStringLiteral("routes")).toArray();
        auto route = routes.at(0).toObject();
        auto guidance = route.value(QStringLiteral("guidance")).toObject();
        auto instructions = guidance.value(QStringLiteral("instructions")).toArray();
        auto exit = instructions.at(1).toObject();
        exit[QStringLiteral("maneuver")] = codes.at(i);
        exit[QStringLiteral("exitNumber")] = QStringLiteral("5");
        exit[QStringLiteral("signpostText")] = QStringLiteral("M180 · Scunthorpe");
        instructions[1] = exit;
        guidance[QStringLiteral("instructions")] = instructions;
        route[QStringLiteral("guidance")] = guidance;
        routes[0] = route;
        root[QStringLiteral("routes")] = routes;
        const auto parsed = ItineraryParser::parseTomtom(root);
        QCOMPARE(parsed.size(), 1);
        const auto actions = parsed.first().toMap().value(QStringLiteral("actions")).toList();
        QCOMPARE(actions.size(), 3);
        QCOMPARE(actions.at(1).toMap().value(QStringLiteral("action")).toString(), expected.at(i));
        QCOMPARE(actions.at(1).toMap().value(QStringLiteral("direction")).toString(), directions.at(i));
        const auto g = actions.at(1).toMap().value(QStringLiteral("junctionGuidance")).toMap();
        QCOMPARE(g.value(QStringLiteral("exitNo")).toString(), QStringLiteral("5"));
        QCOMPARE(g.value(QStringLiteral("destinations")).toString(), QStringLiteral("M180 · Scunthorpe"));
    }
}

void TstDriver::navigator_tomtomLanePreview()
{
    Navigator nav(nullptr, nullptr);
    nav.m_mode = QStringLiteral("car");
    nav.m_state = QStringLiteral("guiding");
    nav.m_snapped = true;
    nav.m_cumDist = {0, 100, 400, 900};
    Navigator::Maneuver first, second;
    first.action = QStringLiteral("roundaboutEnter");
    first.distanceAlong = 400;
    second.action = QStringLiteral("roundaboutEnter");
    second.distanceAlong = 900;
    nav.m_maneuvers = {first, second};
    nav.m_stepIndex = 1;
    const auto json = QJsonDocument::fromJson(R"json({"provider":"tomtom","laneSections":[
      {"startPointIndex":2,"endPointIndex":3,"lanes":[{"directions":["LEFT"],"follow":"LEFT"},{"directions":["STRAIGHT"]}]}
    ]})json").object();
    nav.m_itinerary = json.toVariantMap();
    nav.m_traveled = 100;
    QVERIFY(nav.upcomingLanes().isEmpty());
    nav.m_traveled = 149;
    QVERIFY(nav.upcomingLanes().isEmpty());
    nav.m_traveled = 150;
    QCOMPARE(nav.upcomingLanes().size(), 2);
    nav.m_traveled = 300;
    // The same section is within 750 m, but belongs to the second roundabout.
    nav.m_stepIndex = 0;
    QVERIFY(nav.upcomingLanes().isEmpty());
    // Even close consecutive maneuvers must not borrow each other's lanes.
    nav.m_maneuvers[0].distanceAlong = 880;
    QVERIFY(nav.upcomingLanes().isEmpty());
    nav.m_maneuvers[0].distanceAlong = 400;
    nav.m_stepIndex = 1;
    nav.m_traveled = 405;
    QCOMPARE(nav.upcomingLanes().size(), 2);
    nav.m_offRoute = true;
    QVERIFY(nav.upcomingLanes().isEmpty());
    nav.m_offRoute = false;
    nav.m_traveled = 901;
    QVERIFY(nav.upcomingLanes().isEmpty());
}

void TstDriver::parser_legActionOffsetsStayLocal()
{
    QJsonArray actions = makeActions({{QStringLiteral("depart"), 0}, {QStringLiteral("arrive"), 5}});
    QJsonObject s = makeSection(QStringLiteral("pedestrian"), 52.0, 13.0, 52.01, 13.01, 300, 400, actions);
    QJsonObject route;
    route[QStringLiteral("sections")] = QJsonArray{s};
    QJsonObject root;
    root[QStringLiteral("routes")] = QJsonArray{route};

    const QVariantList items = ItineraryParser::parseRoutes(root, QStringLiteral("pedestrian"));
    const QVariantList legActions = items.first().toMap().value(QStringLiteral("legs")).toList()
            .first().toMap().value(QStringLiteral("actions")).toList();
    QCOMPARE(legActions[1].toMap().value(QStringLiteral("offset")).toInt(), 5);
}

void TstDriver::parser_timeTextExtractsHHMM()
{
    QCOMPARE(ItineraryParser::timeText(QStringLiteral("2026-09-28T10:07:00+02:00")), QStringLiteral("10:07"));
    QCOMPARE(ItineraryParser::timeText(QStringLiteral("not-a-date")), QString());
}

void TstDriver::parser_carTrafficDelayIsDurationMinusBase()
{
    QJsonObject s = makeSection(QStringLiteral("vehicle"), 52.0, 13.0, 52.1, 13.1, 900, 4000);
    QJsonObject sum = s[QStringLiteral("summary")].toObject();
    sum[QStringLiteral("baseDuration")] = 600;
    s[QStringLiteral("summary")] = sum;
    QJsonObject route;
    route[QStringLiteral("sections")] = QJsonArray{s};
    QJsonObject root;
    root[QStringLiteral("routes")] = QJsonArray{route};

    const QVariantList items = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
    QCOMPARE(items.first().toMap().value(QStringLiteral("trafficDelay")).toInt(), 300);
}

void TstDriver::urls_searchCountryScope()
{
    const HereUrls::LatLng at{53.9, -2.0};
    const QString key = QStringLiteral("test");
    const QString query = QStringLiteral("Berlin");
    const QString lang = QStringLiteral("en");
    const QUrlQuery scoped(HereUrls::autosuggest(key, query, at, lang, 8, QStringLiteral("deu")));
    QCOMPARE(scoped.queryItemValue(QStringLiteral("in")), QStringLiteral("countryCode:DEU"));
    QCOMPARE(scoped.queryItemValue(QStringLiteral("q")), query);
    const QUrlQuery discover(HereUrls::discover(key, query, at, lang, 20, QStringLiteral("GBR")));
    QCOMPARE(discover.queryItemValue(QStringLiteral("in")), QStringLiteral("countryCode:GBR"));
    const QUrlQuery worldwide(HereUrls::autosuggest(key, query, at, lang));
    QVERIFY(!worldwide.hasQueryItem(QStringLiteral("in")));
    const QUrlQuery invalid(HereUrls::discover(key, query, at, lang, 20, QStringLiteral("DE")));
    QVERIFY(!invalid.hasQueryItem(QStringLiteral("in")));
}

void TstDriver::urls_routeOmitsCourseByDefault()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("car"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 2);
    QVERIFY(!url.toString().contains(QStringLiteral("course=")));
    QVERIFY(!QUrlQuery(url).queryItemValue(QStringLiteral("origin")).contains(QStringLiteral("minCourseDistance")));
}

void TstDriver::urls_routeAddsCourseWhenGiven()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("car"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 0, 270);
    QVERIFY(url.toEncoded().contains("origin=52.000000,13.000000;course=270;minCourseDistance=50&"));
    QVERIFY(!url.toEncoded().contains("course%3D"));
    QVERIFY(QUrlQuery(url).queryItemValue(QStringLiteral("origin")).endsWith(QStringLiteral(";course=270;minCourseDistance=50")));
}

void TstDriver::urls_pedestrianRouteSendsDepartureTimeAny()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("pedestrian"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 0);
    QVERIFY(url.toString().contains(QStringLiteral("departureTime")));
}

void TstDriver::urls_carRouteOmitsDepartureTime()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("car"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 0);
    QVERIFY(!url.toString().contains(QStringLiteral("departureTime")));
}

void TstDriver::urls_bicycleShortestSetsRoutingMode()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("bicycle"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 0, -1, {}, QStringLiteral("short"));
    QVERIFY(url.toString().contains(QStringLiteral("routingMode=short")));
    const QUrl plain = HereUrls::route(QStringLiteral("k"), QStringLiteral("bicycle"), {52.0, 13.0}, {52.1, 13.1},
                                       QStringLiteral("en-GB"), QStringLiteral("metric"), 0);
    QVERIFY(!plain.toString().contains(QStringLiteral("routingMode")));
}

void TstDriver::urls_viasAreAskedToPassThrough()
{
    const QUrl url = HereUrls::route(QStringLiteral("k"), QStringLiteral("pedestrian"), {52.0, 13.0}, {52.1, 13.1},
                                     QStringLiteral("en-GB"), QStringLiteral("metric"), 0, -1, {{52.05, 13.05}});
    const QString s = QUrl::fromPercentEncoding(url.toString().toUtf8());
    QVERIFY(s.contains(QStringLiteral("via=52.050000,13.050000!passThrough=true")));
}

void TstDriver::urls_valhallaRequestCarriesViasAndNoKey()
{
    const QUrl url = HereUrls::valhallaBicycle({52.0, 13.0}, {52.1, 13.1}, {{52.05, 13.05}},
                                               QStringLiteral("en-US"), QStringLiteral("metric"));
    QCOMPARE(url.host(), QStringLiteral("valhalla1.openstreetmap.de"));
    QVERIFY(!url.toString().contains(QStringLiteral("apiKey")));
    const QJsonObject req = QJsonDocument::fromJson(QUrlQuery(url).queryItemValue(QStringLiteral("json"), QUrl::FullyDecoded).toUtf8()).object();
    const QJsonArray locs = req.value(QStringLiteral("locations")).toArray();
    QCOMPARE(locs.size(), 3);
    QCOMPARE(locs.at(1).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("through"));
    QCOMPARE(req.value(QStringLiteral("costing")).toString(), QStringLiteral("bicycle"));
}

void TstDriver::parser_valhallaRouteBecomesAnItinerary()
{
    // Shape: 5 points encoded with 6-decimal precision (52.5208,13.4094 ... 52.5163,13.3777).
    const QString json = QStringLiteral(
        "{\"trip\":{\"status\":0,\"summary\":{\"time\":1020,\"length\":4.6},\"legs\":[{"
        "\"shape\":\"_urdcBofmqXnoBnmMv|AntLn}@ntLnKvbS\",\"maneuvers\":["
        "{\"type\":1,\"instruction\":\"Bike west.\",\"time\":300,\"length\":1.3,\"begin_shape_index\":0},"
        "{\"type\":10,\"instruction\":\"Turn right.\",\"time\":420,\"length\":1.9,\"begin_shape_index\":2},"
        "{\"type\":4,\"instruction\":\"Arrived.\",\"time\":0,\"length\":0.0,\"begin_shape_index\":4}]}]}}");
    const QVariantList items = ItineraryParser::parseValhalla(QJsonDocument::fromJson(json.toUtf8()).object(), QStringLiteral("bicycle"));
    QCOMPARE(items.size(), 1);
    const QVariantMap it = items.first().toMap();
    QCOMPARE(it.value(QStringLiteral("length")).toInt(), 4600);
    QCOMPARE(it.value(QStringLiteral("duration")).toInt(), 1020);
    const QVariantList coords = it.value(QStringLiteral("coordinates")).toList();
    QCOMPARE(coords.size(), 5);
    QVERIFY(qAbs(coords.first().value<QGeoCoordinate>().latitude() - 52.5208) < 1e-4);
    QVERIFY(qAbs(coords.last().value<QGeoCoordinate>().longitude() - 13.3777) < 1e-4);
    const QVariantList actions = it.value(QStringLiteral("actions")).toList();
    QCOMPARE(actions.size(), 3);
    QCOMPARE(actions.at(0).toMap().value(QStringLiteral("action")).toString(), QStringLiteral("depart"));
    QCOMPARE(actions.at(1).toMap().value(QStringLiteral("action")).toString(), QStringLiteral("turn"));
    QCOMPARE(actions.at(1).toMap().value(QStringLiteral("direction")).toString(), QStringLiteral("right"));
    QCOMPARE(actions.at(1).toMap().value(QStringLiteral("offset")).toInt(), 2);
    QCOMPARE(actions.at(2).toMap().value(QStringLiteral("action")).toString(), QStringLiteral("arrive"));
    // A failed Valhalla reply (no "trip") yields no routes.
    QVERIFY(ItineraryParser::parseValhalla(QJsonObject(), QStringLiteral("bicycle")).isEmpty());
}

void TstDriver::urls_transitReturnIncludesActions()
{
    const QUrl url = HereUrls::transit(QStringLiteral("k"), {52.0, 13.0}, {52.1, 13.1},
                                       QStringLiteral("en-GB"), QStringLiteral("metric"), 3);
    QVERIFY(url.toString().contains(QStringLiteral("actions")));
}

void TstDriver::urls_redactHidesApiKeyValue()
{
    const QString redacted = HereUrls::redact(QStringLiteral("https://x/?apiKey=SECRET123&lang=en"));
    QVERIFY(!redacted.contains(QStringLiteral("SECRET123")));
    QVERIFY(redacted.contains(QStringLiteral("lang=en")));
}

void TstDriver::navgeo_daylight()
{
    auto utc = [](int month, int day, int hour, int minute = 0) {
        return QDateTime(QDate(2026, month, day), QTime(hour, minute), Qt::UTC);
    };
    // Northern England: winter evening is dark, summer evening is light.
    QVERIFY(NavGeo::isDaylight(54.0, -2.0, utc(11, 28, 12)));
    QVERIFY(!NavGeo::isDaylight(54.0, -2.0, utc(11, 28, 17)));
    QVERIFY(NavGeo::isDaylight(54.0, -2.0, utc(6, 21, 20)));
    QVERIFY(!NavGeo::isDaylight(54.0, -2.0, utc(6, 21, 23)));
    // Same instant in different timezones must give the same result.
    QCOMPARE(NavGeo::isDaylight(54.0, -2.0, utc(6, 21, 20)),
             NavGeo::isDaylight(54.0, -2.0, utc(6, 21, 20).toOffsetFromUtc(3600)));
    // Polar day/night and longitude dependence.
    QVERIFY(NavGeo::isDaylight(80, 0, utc(6, 21, 0)));
    QVERIFY(!NavGeo::isDaylight(80, 0, utc(12, 21, 12)));
    QVERIFY(NavGeo::isDaylight(0, 180, utc(3, 20, 0)));
    QVERIFY(!NavGeo::isDaylight(0, 0, utc(3, 20, 0)));
}

void TstDriver::navgeo_metersBetweenMatchesKnownDistance()
{
    // One degree of longitude at the equator is ~111.19 km with NavGeo's own
    // Earth radius (6371 km); this checks the helper against that, not GPS
    // ground truth, since the flat-earth approximation is deliberately
    // simplified for city-scale use, not geodesic precision.
    const double d = NavGeo::metersBetween(0.0, 13.0, 0.0, 14.0);
    QVERIFY(qAbs(d - 111194.9) < 1.0);
}

void TstDriver::navgeo_projectOntoSegmentFindsMidpoint()
{
    // A point north of the segment's own midpoint longitude (13.005, halfway
    // between 13.0 and 13.01) should project onto the midpoint (t=0.5).
    const auto proj = NavGeo::projectOntoSegment(0.001, 13.005, 0.0, 13.0, 0.0, 13.01);
    QVERIFY(qAbs(proj.t - 0.5) < 0.01);
    QVERIFY(qAbs(proj.perpDistance - NavGeo::metersBetween(0.0, 13.005, 0.001, 13.005)) < 1.0);
}

void TstDriver::navgeo_projectOntoSegmentClampsPastEndpoints()
{
    // A point far beyond B must still project onto B itself (t clamped to 1),
    // never extrapolated past the segment.
    const auto proj = NavGeo::projectOntoSegment(0.0, 20.0, 0.0, 13.0, 0.0, 13.01);
    QCOMPARE(proj.t, 1.0);
}

namespace {

// A straight line running east along the equator, so every point on it is
// exactly `metersFromStart` metres from (0, 13.0) with no latitude component
// to complicate the maths. Kept separate from real routes/cities on purpose:
// these tests are about Navigator's own progress/timing logic, not geodesy.
QGeoCoordinate onTestRoute(double metersFromStart)
{
    constexpr double kEarthRadius = 6371000.0;
    constexpr double kDegPerMeterAtEquator = 180.0 / (M_PI * kEarthRadius);
    return QGeoCoordinate(0.0, 13.0 + metersFromStart * kDegPerMeterAtEquator);
}

// A point `metersNorth` north of the same route's start, for off-route tests.
QGeoCoordinate northOfRouteStart(double metersNorth)
{
    constexpr double kEarthRadius = 6371000.0;
    constexpr double kDegPerMeterAtEquator = 180.0 / (M_PI * kEarthRadius);
    return QGeoCoordinate(metersNorth * kDegPerMeterAtEquator, 13.0);
}

QVariantMap makeAction(const QString &action, const QString &direction, const QString &instruction,
                       int duration, int offset)
{
    QVariantMap m;
    m[QStringLiteral("action")] = action;
    m[QStringLiteral("direction")] = direction;
    m[QStringLiteral("instruction")] = instruction;
    m[QStringLiteral("duration")] = duration;
    m[QStringLiteral("offset")] = offset;
    return m;
}

QVariantMap makeItinerary(const QString &mode, const QVector<QGeoCoordinate> &points,
                          const QVector<QVariantMap> &actions)
{
    QVariantList coords;
    for (const auto &p : points)
        coords.append(QVariant::fromValue(p));
    QVariantList acts;
    for (const auto &a : actions)
        acts.append(a);
    QVariantMap it;
    it[QStringLiteral("mode")] = mode;
    it[QStringLiteral("coordinates")] = coords;
    it[QStringLiteral("actions")] = acts;
    return it;
}

QVariantMap destOf(const QGeoCoordinate &c)
{
    QVariantMap m;
    m[QStringLiteral("lat")] = c.latitude();
    m[QStringLiteral("lng")] = c.longitude();
    return m;
}

}

void TstDriver::urls_drivingVias()
{
    const QVector<HereUrls::LatLng> vias{{52.01,13.01},{52.02,13.02}};
    const auto here=HereUrls::route("k","car",{52,13},{52.03,13.03},"en-GB","metric",0,-1,vias);
    QCOMPARE(QUrlQuery(here).allQueryItemValues("via"), (QStringList{"52.010000,13.010000","52.020000,13.020000"}));
    const auto tomtom=HereUrls::tomtomRoute("k",{52,13},{52.03,13.03},"en-GB",0,-1,vias);
    QVERIFY(tomtom.path().contains("52.000000,13.000000:52.010000,13.010000:52.020000,13.020000:52.030000,13.030000"));
}

void TstDriver::parser_viaValidation()
{
    QVariantMap it;
    it["coordinates"]=QVariantList{QVariant::fromValue(QGeoCoordinate(52,13)),QVariant::fromValue(QGeoCoordinate(52.01,13)),QVariant::fromValue(QGeoCoordinate(52.02,13)),QVariant::fromValue(QGeoCoordinate(52.03,13))};
    it["stopOffsets"]=QVariantList{1,2};
    const QVariantMap a{{"lat",52.01},{"lng",13.0}}, b{{"lat",52.02},{"lng",13.0}};
    QVERIFY(ItineraryParser::matchesVias(it,QVariantList{a,b}));
    QVERIFY(!ItineraryParser::matchesVias(it,QVariantList{b,a}));
    QVERIFY(!ItineraryParser::matchesVias(it,QVariantList{a}));
    it["stopOffsets"]=QVariantList{2,1};
    QVERIFY(!ItineraryParser::matchesVias(it,QVariantList{a,b}));
    it["stopOffsets"]=QVariantList{1,9};
    QVERIFY(!ItineraryParser::matchesVias(it,QVariantList{a,b}));
}

void TstDriver::parser_tomtomVias()
{
    const auto root=QJsonDocument::fromJson(R"json({"routes":[{
    "summary":{"lengthInMeters":200,"travelTimeInSeconds":40},
    "legs":[{"points":[{"latitude":52,"longitude":13},{"latitude":52.001,"longitude":13}]},
    {"points":[{"latitude":52.001,"longitude":13},{"latitude":52.002,"longitude":13}]}],
    "guidance":{"instructions":[{"maneuver":"DEPART","pointIndex":0},{"maneuver":"WAYPOINT_REACHED","pointIndex":1},{"maneuver":"ARRIVE","pointIndex":3}]}
    }]})json").object();
    const auto routes=ItineraryParser::parseTomtom(root);
    QCOMPARE(routes.size(),1);
    const auto it=routes.first().toMap();
    QCOMPARE(it.value("stopOffsets").toList(),QVariantList{1});
    QVERIFY(ItineraryParser::matchesVias(it,QVariantList{QVariantMap{{"lat",52.001},{"lng",13.0}}}));
}

void TstDriver::navigator_passengerPermission()
{
    const auto route=makeItinerary("car",{onTestRoute(0),onTestRoute(1000)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",0,1)});
    Navigator nav(nullptr,nullptr);
    nav.start(route,destOf(onTestRoute(1000)));
    QVERIFY(!nav.canEditJourney());
    const auto p=onTestRoute(10);
    nav.updatePosition(p.latitude(),p.longitude(),5,0,90,1000);
    QVERIFY(nav.canEditJourney());
    nav.updatePosition(p.latitude(),p.longitude(),5,10,90,2000);
    QVERIFY(nav.journeyEditAvailable());
    QVERIFY(!nav.canEditJourney());
    QVERIFY(!nav.appendDrivingStop(destOf(onTestRoute(400))));
    QVERIFY(nav.confirmJourneyPassenger());
    QVERIFY(nav.canEditJourney());
    nav.clearJourneyPassenger();
    QVERIFY(!nav.canEditJourney());
    QVERIFY(nav.confirmJourneyPassenger());
    nav.updatePosition(p.latitude(),p.longitude(),50,10,90,3000);
    QVERIFY(!nav.canEditJourney());
    nav.updatePosition(p.latitude(),p.longitude(),5,10,90,4000);
    QVERIFY(!nav.canEditJourney());
    QVERIFY(nav.confirmJourneyPassenger());
    nav.positionLost();
    QVERIFY(!nav.canEditJourney());
    nav.updatePosition(p.latitude(),p.longitude(),5,10,90,5000);
    QVERIFY(!nav.canEditJourney());
    QVERIFY(nav.confirmJourneyPassenger());
    nav.stop();
    QVERIFY(!nav.canEditJourney());
}

void TstDriver::navigator_journeyEditInvalidatedByArrival()
{
    auto route=makeItinerary("car",{onTestRoute(0),onTestRoute(400),onTestRoute(1000)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",60,1),makeAction("arrive","","",0,2)});
    const auto stop=destOf(onTestRoute(400));
    const auto dest=destOf(onTestRoute(1000));
    route["vias"]=QVariantList{stop};
    route["stopOffsets"]=QVariantList{1};
    Navigator nav(nullptr,nullptr);
    nav.start(route,dest);
    const auto p=onTestRoute(10);
    nav.updatePosition(p.latitude(),p.longitude(),5,10,90,1000);
    QVERIFY(nav.confirmJourneyPassenger());
    nav.m_proposedStops.append(stop);
    nav.m_proposedDestination=dest;
    nav.m_editingJourney=true;
    nav.m_rerouting=true;
    const auto generation=nav.m_rerouteGeneration;
    // Isolate the arrival handling from GPS matching and network I/O.
    QVERIFY(!nav.m_stopDistances.isEmpty());
    nav.m_traveled=nav.m_stopDistances.first();
    const auto reached=onTestRoute(400);
    nav.checkStopsReached(reached.latitude(),reached.longitude());
    QCOMPARE(nav.stopCount(),0);
    QVERIFY(!nav.m_editingJourney);
    QVERIFY(!nav.rerouting());
    QVERIFY(nav.m_proposedStops.isEmpty());
    QVERIFY(nav.m_rerouteGeneration>generation);
    QCOMPARE(nav.destination(),dest);
}

void TstDriver::navigator_journeyEditTransaction()
{
    auto route=makeItinerary("car",{onTestRoute(0),onTestRoute(400),onTestRoute(1000)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",60,1),makeAction("arrive","","",0,2)});
    const auto stop=destOf(onTestRoute(400));
    const auto dest=destOf(onTestRoute(1000));
    route["vias"]=QVariantList{stop};
    route["stopOffsets"]=QVariantList{1};
    Navigator nav(nullptr,nullptr);
    nav.start(route,dest);
    const auto p=onTestRoute(10);
    nav.updatePosition(p.latitude(),p.longitude(),5,0,90,1000);
    // Stage the same snapshot that a live provider request holds.
    auto stage=[&]() {
        nav.m_proposedStops.clear();
        nav.m_proposedDestination=dest;
        nav.m_editingJourney=true;
        nav.m_rerouting=true;
    };
    stage();
    nav.applyRerouteResult(false,{});
    QCOMPARE(nav.stops(),QVariantList{stop});
    QCOMPARE(nav.destination(),dest);
    QVERIFY(!nav.m_editingJourney);
    stage();
    nav.applyRerouteResult(true,QVariantList{route});
    QCOMPARE(nav.stops(),QVariantList{stop});
    QVERIFY(!nav.m_editingJourney);
    stage();
    auto replacement=makeItinerary("car",{onTestRoute(0),onTestRoute(1000)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",0,1)});
    nav.applyRerouteResult(true,QVariantList{replacement});
    QCOMPARE(nav.stopCount(),0);
    QCOMPARE(nav.destination(),dest);
    QVERIFY(!nav.m_editingJourney);
}

void TstDriver::navigator_drivingVias()
{
    auto it=makeItinerary("car",{onTestRoute(0),onTestRoute(200),onTestRoute(400)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",60,1),makeAction("arrive","","",0,2)});
    it["vias"]=QVariantList{destOf(onTestRoute(200))};
    it["stopOffsets"]=QVariantList{1};
    Navigator nav(nullptr,nullptr);
    nav.start(it,destOf(onTestRoute(400)));
    QCOMPARE(nav.stopCount(),1);
    QSignalSpy arrived(&nav,&Navigator::arrived);
    const auto p=onTestRoute(200);
    nav.updatePosition(p.latitude(),p.longitude(),5,5,90,1000);
    QCOMPARE(nav.stopCount(),0);
    QCOMPARE(arrived.count(),0);
    const auto end=onTestRoute(390);
    nav.updatePosition(end.latitude(),end.longitude(),5,5,90,2000);
    QCOMPARE(arrived.count(),1);

    nav.start(it,destOf(onTestRoute(400)));
    nav.applyRerouteResult(true,QVariantList{makeItinerary("car",{onTestRoute(0),onTestRoute(400)},
        {makeAction("depart","","",60,0),makeAction("arrive","","",0,1)})});
    QCOMPARE(nav.stopCount(),1);
    nav.updatePosition(end.latitude(),end.longitude(),5,5,90,3000);
    QCOMPARE(nav.stopCount(),1);
    QCOMPARE(arrived.count(),1);
}

void TstDriver::navigator_tracksProgressAndRemainingTime()
{
    // depart(0m) --60s--> turn(200m) --40s--> arrive(400m)
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(200), onTestRoute(400)},
            {makeAction(QStringLiteral("depart"), QString(), QStringLiteral("Head east"), 60, 0),
             makeAction(QStringLiteral("turn"), QStringLiteral("left"), QStringLiteral("Turn left"), 40, 1),
             makeAction(QStringLiteral("arrive"), QString(), QStringLiteral("Arrive"), 0, 2)});

    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(400)));
    QCOMPARE(nav.state(), QStringLiteral("waitingForGps"));

    const auto p = onTestRoute(100);
    nav.updatePosition(p.latitude(), p.longitude(), 5.0, 10.0, 90.0, 1000);

    QCOMPARE(nav.state(), QStringLiteral("guiding"));
    QVERIFY(qAbs(nav.distanceToManeuver() - 100.0) < 2.0);
    QVERIFY(qAbs(nav.remainingDistance() - 300.0) < 2.0);
    // Half of the 60s "depart" leg still to run (30s) + the full 40s "turn" leg.
    QVERIFY(qAbs(nav.remainingSeconds() - 70) <= 1);
}

void TstDriver::navigator_firesArrivedNearFinalPoint()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(400)},
            {makeAction(QStringLiteral("depart"), QString(), QStringLiteral("Head east"), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QStringLiteral("Arrive"), 0, 1)});

    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(400)));
    QSignalSpy spy(&nav, &Navigator::arrived);

    const auto p = onTestRoute(390);
    nav.updatePosition(p.latitude(), p.longitude(), 5.0, 5.0, 90.0, 1000);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(nav.state(), QStringLiteral("arrived"));
}

void TstDriver::navigator_thenPreviewOnlyWhenManeuversAreClose()
{
    // Two maneuvers 80m apart (< 150m threshold): "then" should show.
    auto closeItinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(100), onTestRoute(180), onTestRoute(260)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 20, 0),
             makeAction(QStringLiteral("turn"), QStringLiteral("left"), QStringLiteral("Turn left"), 10, 1),
             makeAction(QStringLiteral("turn"), QStringLiteral("right"), QStringLiteral("Turn right"), 20, 2),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 3)});
    Navigator close(nullptr, nullptr);
    close.start(closeItinerary, destOf(onTestRoute(260)));
    auto p0 = onTestRoute(0);
    close.updatePosition(p0.latitude(), p0.longitude(), 5.0, 5.0, 90.0, 1000);
    QVERIFY(close.hasThen());
    QCOMPARE(close.thenAction(), QStringLiteral("turn"));
    QCOMPARE(close.thenDirection(), QStringLiteral("right"));

    // Same shape but 220m apart (>= 150m threshold): "then" should not show.
    auto farItinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(100), onTestRoute(320), onTestRoute(400)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 20, 0),
             makeAction(QStringLiteral("turn"), QStringLiteral("left"), QStringLiteral("Turn left"), 10, 1),
             makeAction(QStringLiteral("turn"), QStringLiteral("right"), QStringLiteral("Turn right"), 20, 2),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 3)});
    Navigator far(nullptr, nullptr);
    far.start(farItinerary, destOf(onTestRoute(400)));
    far.updatePosition(p0.latitude(), p0.longitude(), 5.0, 5.0, 90.0, 1000);
    QVERIFY(!far.hasThen());
}

void TstDriver::navigator_announcesEachTierExactlyOnce()
{
    // Pedestrian thresholds are far=60m, near=12m, now=5m.
    const auto itinerary = makeItinerary(QStringLiteral("pedestrian"),
            {onTestRoute(0), onTestRoute(100), onTestRoute(140)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("turn"), QStringLiteral("right"), QStringLiteral("Turn right"), 20, 1),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 2)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(140)));
    QSignalSpy spy(&nav, &Navigator::announce);

    auto feedAt = [&](double metersFromStart, qint64 ts) {
        const auto p = onTestRoute(metersFromStart);
        nav.updatePosition(p.latitude(), p.longitude(), 5.0, 1.5, 90.0, ts);
    };

    feedAt(30, 1000);   // 70m to go: above the 60m "far" threshold, nothing yet.
    QCOMPARE(spy.count(), 0);
    feedAt(45, 2000);   // 55m to go: crosses "far".
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.last().at(1).toString(), QStringLiteral("far"));
    feedAt(85, 3000);   // 15m to go: not yet "near" (12m).
    QCOMPARE(spy.count(), 1);
    feedAt(89, 4000);   // 11m to go: crosses "near".
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.last().at(1).toString(), QStringLiteral("near"));
    feedAt(96, 5000);   // 4m to go: crosses "now".
    QCOMPARE(spy.count(), 3);
    QCOMPARE(spy.last().at(1).toString(), QStringLiteral("now"));
    feedAt(96, 6000);   // Same position again: no repeat announcements.
    QCOMPARE(spy.count(), 3);
}

void TstDriver::navigator_addStopIsWalkAndBikeOnly()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(400)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    int requests = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++requests; });
    nav.start(itinerary, destOf(onTestRoute(400)));
    const auto p = onTestRoute(10);
    nav.updatePosition(p.latitude(), p.longitude(), 5.0, 10.0, 0.0, 1000);
    QVariantMap place;
    place[QStringLiteral("title")] = QStringLiteral("Cafe");
    nav.addStop(place);
    QCOMPARE(nav.stopCount(), 0);
    QCOMPARE(requests, 0);
}

void TstDriver::navigator_failedAddStopIsDropped()
{
    const auto itinerary = makeItinerary(QStringLiteral("pedestrian"),
            {onTestRoute(0), onTestRoute(400)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 300, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    int requests = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++requests; });
    nav.start(itinerary, destOf(onTestRoute(400)));
    const auto p = onTestRoute(10);
    nav.updatePosition(p.latitude(), p.longitude(), 5.0, 1.4, 0.0, 1000);
    QSignalSpy announces(&nav, &Navigator::announce);

    QVariantMap place;
    place[QStringLiteral("title")] = QStringLiteral("Cafe");
    nav.addStop(place);

    // One routing attempt was made; with no way to carry it out the stop is dropped.
    QCOMPARE(requests, 1);
    QCOMPARE(nav.stopCount(), 0);
    bool sawFailure = false;
    for (const auto &a : announces)
        sawFailure = sawFailure || a.at(1).toString() == QStringLiteral("stopFailed");
    QVERIFY(sawFailure);
}

void TstDriver::navigator_stopIsReachedAndTripContinues()
{
    const auto firstRoute = makeItinerary(QStringLiteral("pedestrian"),
            {onTestRoute(0), onTestRoute(300)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 220, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    // The same walk re-planned through a stop at 150 m: HERE ends the first
    // section with an "arrive" and starts the second with a "depart".
    const auto viaRoute = makeItinerary(QStringLiteral("pedestrian"),
            {onTestRoute(0), onTestRoute(150), onTestRoute(300)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 110, 0),
             makeAction(QStringLiteral("arrive"), QString(), QStringLiteral("Arrive"), 0, 1),
             makeAction(QStringLiteral("depart"), QString(), QString(), 110, 1),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 2)});

    Navigator nav(nullptr, nullptr);
    nav.start(firstRoute, destOf(onTestRoute(300)));
    const auto p0 = onTestRoute(10);
    nav.updatePosition(p0.latitude(), p0.longitude(), 5.0, 1.4, 0.0, 1000);

    QVariantMap cafe;
    cafe[QStringLiteral("title")] = QStringLiteral("Cafe");
    nav.m_stops.append(cafe);
    nav.m_addingStop = true;
    nav.m_rerouting = true;
    nav.applyRerouteResult(true, QVariantList{viaRoute});

    QCOMPARE(nav.stopCount(), 1);
    QCOMPARE(nav.instruction(), QStringLiteral("Stop: Cafe"));

    QSignalSpy announces(&nav, &Navigator::announce);
    QSignalSpy arrivedSpy(&nav, &Navigator::arrived);
    auto feedAt = [&](double m, qint64 ts) {
        const auto p = onTestRoute(m);
        nav.updatePosition(p.latitude(), p.longitude(), 5.0, 1.4, 0.0, ts);
    };

    feedAt(100, 2000);
    QCOMPARE(nav.stopCount(), 1);
    feedAt(160, 3000);                       // past the stop
    QCOMPARE(nav.stopCount(), 0);
    QCOMPARE(nav.state(), QStringLiteral("guiding"));
    QCOMPARE(arrivedSpy.count(), 0);
    bool sawReached = false;
    for (const auto &a : announces)
        sawReached = sawReached || a.at(1).toString() == QStringLiteral("stopReached");
    QVERIFY(sawReached);

    feedAt(298, 4000);                       // the real destination
    QCOMPARE(nav.state(), QStringLiteral("arrived"));
    QCOMPARE(arrivedSpy.count(), 1);
}

void TstDriver::navigator_stopIsReachedByWalkingUpToIt()
{
    // Pass-through stops have no "arrive" maneuver: walking up to the stop is what counts.
    const auto route = makeItinerary(QStringLiteral("pedestrian"),
            {onTestRoute(0), onTestRoute(300)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 220, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    nav.start(route, destOf(onTestRoute(300)));
    QVariantMap cafe;
    cafe[QStringLiteral("title")] = QStringLiteral("Cafe");
    cafe[QStringLiteral("lat")] = onTestRoute(150).latitude();
    cafe[QStringLiteral("lng")] = onTestRoute(150).longitude();
    nav.m_stops.append(cafe);

    auto feedAt = [&](double m, qint64 ts) {
        const auto p = onTestRoute(m);
        nav.updatePosition(p.latitude(), p.longitude(), 5.0, 1.4, 0.0, ts);
    };
    feedAt(60, 1000);
    QCOMPARE(nav.stopCount(), 1);
    feedAt(100, 2000);                       // 50 m short: not yet
    QCOMPARE(nav.stopCount(), 1);
    feedAt(130, 3000);                       // 20 m short: reached
    QCOMPARE(nav.stopCount(), 0);
    QCOMPARE(nav.state(), QStringLiteral("guiding"));
}


void TstDriver::navigator_missedRightTurn()
{
    const auto junction = onTestRoute(100);
    const auto roundabout = QGeoCoordinate(northOfRouteStart(-100).latitude(), junction.longitude());
    const auto destination = QGeoCoordinate(northOfRouteStart(-200).latitude(), junction.longitude());
    const auto itinerary = makeItinerary(QStringLiteral("car"),
        {onTestRoute(0), junction, roundabout, destination},
        {makeAction("depart", "", "Head east", 10, 0),
         makeAction("turn", "right", "Turn right", 10, 1),
         makeAction("roundaboutEnter", "", "Roundabout", 10, 2),
         makeAction("arrive", "", "Arrive", 0, 3)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(destination));
    int calls = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++calls; });
    auto feed = [&](double m, qint64 ts) {
        const auto p = onTestRoute(m);
        nav.updatePosition(p.latitude(), p.longitude(), 5, 10, 90, ts);
    };
    feed(90, 1000);
    feed(100, 2000);
    QCOMPARE(nav.instruction(), QStringLiteral("Turn right"));
    feed(115, 3000);
    QVERIFY(nav.offRoute());
    QCOMPARE(nav.instruction(), QStringLiteral("Turn right"));
    QCOMPARE(calls, 0);
    feed(140, 5000);
    QCOMPARE(calls, 1);
    QCOMPARE(nav.instruction(), QStringLiteral("Turn right"));
    QVERIFY(!nav.snapped());
}

void TstDriver::navigator_completedRightTurn()
{
    const auto junction = onTestRoute(100);
    const auto next = QGeoCoordinate(northOfRouteStart(-100).latitude(), junction.longitude());
    const auto dest = QGeoCoordinate(northOfRouteStart(-200).latitude(), junction.longitude());
    const auto itinerary = makeItinerary(QStringLiteral("car"), {onTestRoute(0), junction, next, dest},
        {makeAction("depart", "", "Head east", 10, 0),
         makeAction("turn", "right", "Turn right", 10, 1),
         makeAction("roundaboutEnter", "", "Roundabout", 10, 2),
         makeAction("arrive", "", "Arrive", 0, 3)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(dest));
    nav.updatePosition(junction.latitude(), junction.longitude(), 5, 10, 90, 1000);
    QCOMPARE(nav.instruction(), QStringLiteral("Turn right"));
    nav.updatePosition(northOfRouteStart(-15).latitude(), junction.longitude(), 5, 10, 180, 2000);
    QVERIFY(!nav.offRoute());
    QCOMPARE(nav.instruction(), QStringLiteral("Roundabout"));
}

void TstDriver::navigator_offRouteCannotArrive()
{
    const auto dest = onTestRoute(400);
    Navigator nav(nullptr, nullptr);
    nav.start(makeItinerary(QStringLiteral("car"), {onTestRoute(0), dest},
        {makeAction("depart", "", "", 60, 0), makeAction("arrive", "", "", 0, 1)}), destOf(dest));
    const auto p = onTestRoute(390);
    nav.updatePosition(p.latitude(), p.longitude(), 5, 10, 90, 1000);
    // Start a fresh trip and approach a point beside the destination.
    nav.start(makeItinerary(QStringLiteral("car"), {onTestRoute(0), dest},
        {makeAction("depart", "", "", 60, 0), makeAction("arrive", "", "", 0, 1)}), destOf(dest));
    nav.updatePosition(northOfRouteStart(80).latitude(), dest.longitude(), 5, 10, 90, 2000);
    QVERIFY(nav.offRoute());
    QCOMPARE(nav.state(), QStringLiteral("guiding"));
}

void TstDriver::navigator_offRouteWaitsBeforeRerouting()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(1000)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(1000)));

    int rerouteCalls = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++rerouteCalls; });

    // 100m off the route (car's off-route threshold is 25m, so this is far
    // off): off-route immediately, but one stray fix must not reroute; the
    // next one, half a second or more later, does.
    const auto off = northOfRouteStart(100);
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 0);
    QVERIFY(nav.offRoute());
    QCOMPARE(rerouteCalls, 0);

    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 300);
    QCOMPARE(rerouteCalls, 0);

    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 1000);
    QCOMPARE(rerouteCalls, 1);
    QCOMPARE(nav.rerouteCount(), 1);
}

void TstDriver::navigator_slightlyOffRouteWaitsLonger()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(100000)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(100000)));
    int rerouteCalls = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++rerouteCalls; });

    // 40m off: beyond the 25m threshold but not "far", so 1.5s are needed.
    const auto off = northOfRouteStart(40);
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 0);
    QVERIFY(nav.offRoute());
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 1000);
    QCOMPARE(rerouteCalls, 0);
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 1600);
    QCOMPARE(rerouteCalls, 1);
}

void TstDriver::navigator_snapsFixesOntoTheRoute()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(100000)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(100000)));
    QVERIFY(!nav.snapped());

    // 10m beside the road: drawn on it, heading along it.
    const auto beside = northOfRouteStart(10);
    nav.updatePosition(beside.latitude(), beside.longitude(), 5.0, 14.0, 80.0, 0);
    QVERIFY(nav.snapped());
    QVERIFY(qAbs(nav.snappedLat()) < 1e-7);
    QVERIFY(qAbs(nav.snappedHeading() - 90.0) < 0.5);

    // Really off the road: shown where it is.
    const auto off = northOfRouteStart(60);
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 14.0, 80.0, 1000);
    QVERIFY(!nav.snapped());
}

void TstDriver::navigator_emptyRerouteRetries()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(1000)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    qint64 fakeNow = 1000;
    nav.setClockForTesting([&]() { return fakeNow; });
    nav.start(itinerary, destOf(onTestRoute(1000)));
    nav.m_rerouting = true;
    nav.m_rerouteCount = 1;
    nav.applyRerouteResult(true, QVariantList());
    QVERIFY(!nav.rerouting());
    QVERIFY(nav.routeRetryPending());
    QCOMPARE(nav.rerouteCount(), 0);
    QCOMPARE(nav.m_retryAfterMs, qint64(11000));

    nav.m_rerouting = true;
    nav.m_rerouteCount = 1;
    fakeNow = 11000;
    nav.applyRerouteResult(false, QVariantList());
    QVERIFY(nav.routeRetryPending());
    QCOMPARE(nav.rerouteCount(), 0);
    QCOMPARE(nav.m_retryAfterMs, qint64(31000));

    nav.m_rerouting = true;
    nav.applyRerouteResult(true, QVariantList{itinerary});
    QVERIFY(!nav.rerouting());
    QVERIFY(!nav.routeRetryPending());
    QCOMPARE(nav.m_failedReroutes, 0);
}

void TstDriver::navigator_movingHereReplacement()
{
    const auto route = makeItinerary(QStringLiteral("car"),
        {onTestRoute(0), onTestRoute(100), onTestRoute(1000)},
        {makeAction(QStringLiteral("depart"), QString(), QString(), 10, 0),
         makeAction(QStringLiteral("turn"), QStringLiteral("right"), QStringLiteral("Turn right"), 90, 1),
         makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 2)});
    qint64 clock = 1000;
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return clock; });
    nav.start(route, destOf(onTestRoute(1000)));
    const auto start=onTestRoute(0);
    nav.updatePosition(start.latitude(),start.longitude(),5.0,20.0,90.0,clock);
    nav.m_lastRerouteMs=clock;
    nav.m_rerouting=true;
    clock=11000;
    const auto advanced=onTestRoute(200);
    nav.updatePosition(advanced.latitude(),advanced.longitude(),5.0,20.0,90.0,clock);
    nav.applyRerouteResult(true,QVariantList{route});
    QVERIFY(nav.snapped());
    QVERIFY(!nav.offRoute());
    QVERIFY(!nav.routeRetryPending());
    QVERIFY(nav.m_traveled>190);
    QCOMPARE(nav.m_stepIndex,2);
    QVERIFY(nav.m_distanceToManeuver>790 && nav.m_distanceToManeuver<810);

    // The car passes the origin of an obsolete replacement and is no
    // longer near its geometry when the response arrives.
    nav.m_rerouting=true;
    nav.m_lastRerouteMs=clock;
    clock+=1000;
    const auto off=northOfRouteStart(100);
    nav.updatePosition(off.latitude(),off.longitude(),5.0,20.0,0.0,clock);
    nav.applyRerouteResult(true,QVariantList{route});
    QVERIFY(!nav.snapped());
    QVERIFY(nav.offRoute());
    QVERIFY(nav.routeRetryPending());
    QCOMPARE(nav.m_retryAfterMs,clock+3000);

    // The original stationary retry safeguard still applies.
    nav.m_rerouting=true;
    clock+=1000;
    nav.updatePosition(off.latitude(),off.longitude(),5.0,0.0,-1.0,clock);
    nav.applyRerouteResult(true,QVariantList{route});
    QVERIFY(nav.routeRetryPending());
    QCOMPARE(nav.m_retryAfterMs,clock+30000);

    // A failed heading-constrained HERE request changes the actual next
    // request argument, not just the stationary retry schedule.
    int requestedCourse=-2;
    nav.setRerouteRequesterForTesting([&](double,double,int course) {
        requestedCourse=course;
    });
    nav.start(route,destOf(onTestRoute(1000)));
    clock+=1000;
    nav.updatePosition(start.latitude(),start.longitude(),5.0,20.0,90.0,clock);
    nav.retryReroute();
    QCOMPARE(requestedCourse,90);
    nav.m_rerouting=true;
    nav.applyRerouteResult(false,QVariantList());
    clock+=10000;
    nav.updatePosition(advanced.latitude(),advanced.longitude(),5.0,20.0,90.0,clock);
    // Matching the old route resets retry state; simulate another failure
    // while clearly off the old route before issuing the fallback.
    nav.m_rerouting=true;
    clock+=1000;
    nav.updatePosition(off.latitude(),off.longitude(),5.0,20.0,0.0,clock);
    nav.applyRerouteResult(false,QVariantList());
    nav.retryReroute();
    QCOMPARE(requestedCourse,-1);
}

void TstDriver::navigator_rerouteRespectsCooldownAndPerTripLimit()
{
    const auto itinerary = makeItinerary(QStringLiteral("car"),
            {onTestRoute(0), onTestRoute(100000)},
            {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
             makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    Navigator nav(nullptr, nullptr);
    nav.start(itinerary, destOf(onTestRoute(100000)));

    int rerouteCalls = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++rerouteCalls; });
    const auto off = northOfRouteStart(100);

    // First reroute fires once 0.5s far off-route have passed.
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 0);
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 1000);
    QCOMPARE(rerouteCalls, 1);

    // Still off-route 1s later: the 3s cooldown blocks a second attempt.
    nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, 2000);
    QCOMPARE(rerouteCalls, 1);

    // 30 attempts total is the per-trip cap; keep going every 4s past that
    // and confirm it stops incrementing at 30.
    qint64 ts = 1000;
    for (int i = 0; i < 40; ++i) {
        ts += 4000;
        nav.updatePosition(off.latitude(), off.longitude(), 5.0, 5.0, 90.0, ts);
    }
    QCOMPARE(rerouteCalls, 30);
    QCOMPARE(nav.rerouteCount(), 30);
}

// =======================================================================
// Navigator transit tests
// =======================================================================

void TstDriver::parser_stopExpectedMsEqualsTime()
{
    QJsonObject depPlace, depLoc;
    depLoc[QStringLiteral("lat")] = 52.0;
    depLoc[QStringLiteral("lng")] = 13.0;
    depPlace[QStringLiteral("location")] = depLoc;
    depPlace[QStringLiteral("name")] = QStringLiteral("Stop A");
    QJsonObject dep;
    dep[QStringLiteral("place")] = depPlace;
    dep[QStringLiteral("time")] = QStringLiteral("2026-09-28T10:07:00+02:00");
    dep[QStringLiteral("delay")] = 90;

    QJsonObject arr = dep;
    arr[QStringLiteral("time")] = QStringLiteral("2026-09-28T10:16:00+02:00");

    QJsonObject section;
    section[QStringLiteral("type")] = QStringLiteral("transit");
    section[QStringLiteral("transport")] = QJsonObject{{QStringLiteral("mode"), QStringLiteral("subway")}, {QStringLiteral("name"), QStringLiteral("U2")}};
    section[QStringLiteral("departure")] = dep;
    section[QStringLiteral("arrival")] = arr;
    section[QStringLiteral("travelSummary")] = QJsonObject{{QStringLiteral("duration"), 540}, {QStringLiteral("length"), 2600}};
    section[QStringLiteral("polyline")] = QString();

    QJsonObject route;
    route[QStringLiteral("sections")] = QJsonArray{section};
    QJsonObject root;
    root[QStringLiteral("routes")] = QJsonArray{route};

    const QVariantList items = ItineraryParser::parseTransit(root);
    const QVariantMap from = items.first().toMap().value(QStringLiteral("legs")).toList()
            .first().toMap().value(QStringLiteral("from")).toMap();
    const qint64 expectedMs = QDateTime::fromString(QStringLiteral("2026-09-28T10:07:00+02:00"), Qt::ISODate).toMSecsSinceEpoch();
    QCOMPARE(from.value(QStringLiteral("timeMs")).toLongLong(), expectedMs);
    // expectedMs == timeMs by design (HERE's `time` is already the real/expected
    // time; `delay` is only reported alongside it) — see ItineraryParser.cpp.
    QCOMPARE(from.value(QStringLiteral("expectedMs")).toLongLong(), expectedMs);
    QCOMPARE(from.value(QStringLiteral("delay")).toInt(), 90);
}

namespace {

// A straight east-running line at `baseLat`, so every point is exactly
// `metersFromStart` from (baseLat, 13.0) with no latitude component —
// mirrors onTestRoute() above but parameterized so transit legs at
// different "places" don't overlap each other's geometry.
QGeoCoordinate transitPointAt(double baseLat, double metersFromStart)
{
    constexpr double kEarthRadius = 6371000.0;
    constexpr double kDegPerMeterAtEquator = 180.0 / (M_PI * kEarthRadius);
    return QGeoCoordinate(baseLat, 13.0 + metersFromStart * kDegPerMeterAtEquator);
}

QVariantMap makeStop(const QString &name, const QGeoCoordinate &c, qint64 expectedMs, int delay = -1)
{
    QVariantMap m;
    m[QStringLiteral("name")] = name;
    m[QStringLiteral("lat")] = c.latitude();
    m[QStringLiteral("lng")] = c.longitude();
    m[QStringLiteral("expectedMs")] = expectedMs;
    m[QStringLiteral("delay")] = delay;
    m[QStringLiteral("platform")] = QStringLiteral("1");
    return m;
}

QVariantMap makeWalkLeg(const QVariantMap &from, const QVariantMap &to, const QVector<QGeoCoordinate> &points,
                        int durationSecs = 0)
{
    QVariantList coords;
    for (const auto &p : points)
        coords.append(QVariant::fromValue(p));
    QVariantMap leg;
    leg[QStringLiteral("type")] = QStringLiteral("pedestrian");
    leg[QStringLiteral("from")] = from;
    leg[QStringLiteral("to")] = to;
    leg[QStringLiteral("coordinates")] = coords;
    if (durationSecs > 0) {
        // An explicit "depart" maneuver carrying the leg's whole duration,
        // so remainingSeconds (used by the hurry check) isn't always zero
        // the way the synthesized no-actions "arrive" maneuver would be.
        QVariantMap depart;
        depart[QStringLiteral("action")] = QStringLiteral("depart");
        depart[QStringLiteral("instruction")] = QStringLiteral("Walk");
        depart[QStringLiteral("duration")] = durationSecs;
        depart[QStringLiteral("offset")] = 0;
        QVariantMap arrive;
        arrive[QStringLiteral("action")] = QStringLiteral("arrive");
        arrive[QStringLiteral("duration")] = 0;
        arrive[QStringLiteral("offset")] = qMax(0, points.size() - 1);
        leg[QStringLiteral("actions")] = QVariantList{depart, arrive};
    } else {
        leg[QStringLiteral("actions")] = QVariantList();   // exercises the synthesized "arrive" maneuver
    }
    leg[QStringLiteral("duration")] = durationSecs > 0 ? durationSecs : 60;
    return leg;
}

QVariantMap makeTransitLeg(const QVariantMap &from, const QVariantMap &to, const QVector<QGeoCoordinate> &points,
                           const QVariantList &stops, const QString &lineName)
{
    QVariantList coords;
    for (const auto &p : points)
        coords.append(QVariant::fromValue(p));
    QVariantMap leg;
    leg[QStringLiteral("type")] = QStringLiteral("transit");
    leg[QStringLiteral("transportMode")] = QStringLiteral("subway");
    leg[QStringLiteral("lineName")] = lineName;
    leg[QStringLiteral("headsign")] = QStringLiteral("Somewhere");
    leg[QStringLiteral("lineColor")] = QStringLiteral("e4592e");
    leg[QStringLiteral("lineTextColor")] = QStringLiteral("ffffff");
    leg[QStringLiteral("from")] = from;
    leg[QStringLiteral("to")] = to;
    leg[QStringLiteral("coordinates")] = coords;
    leg[QStringLiteral("stops")] = stops;
    leg[QStringLiteral("actions")] = QVariantList();
    return leg;
}

QVariantMap makeTransitItinerary(const QVariantList &legs)
{
    QVariantMap it;
    it[QStringLiteral("mode")] = QStringLiteral("transit");
    it[QStringLiteral("legs")] = legs;
    it[QStringLiteral("actions")] = QVariantList();
    return it;
}

}

// walk(0->40m, base 0.0) -> transit(U2, base 0.001, 0->600m, 1 intermediate
// stop at 300m) -> walk(base 0.002, 0->40m) -> arrived. Driven purely by
// simulated GPS fixes at the fake clock's timestamps, mirroring a real trip.
void TstDriver::transit_walksWaitsRidesAlightsAndArrives()
{
    const qint64 t0 = 1000000;
    // Walk legs are well longer than kStopRadius (40m) so the first fix, at
    // the leg's own start, isn't already within arrival distance of its end.
    const auto a0 = transitPointAt(0.0, 0), a1 = transitPointAt(0.0, 200);
    const auto b0 = transitPointAt(0.001, 0), bMid = transitPointAt(0.001, 300), b1 = transitPointAt(0.001, 600);
    const auto c0 = transitPointAt(0.002, 0), c1 = transitPointAt(0.002, 200);

    const QVariantMap stopA = makeStop(QStringLiteral("Stop A"), a1, t0);
    const QVariantMap stopB = makeStop(QStringLiteral("Stop B"), b0, t0 + 60000);
    const QVariantMap stopC = makeStop(QStringLiteral("Stop C"), b1, t0 + 360000);
    const QVariantMap stopD = makeStop(QStringLiteral("Stop D"), c1, t0 + 420000);

    const QVariantList midStops = {makeStop(QStringLiteral("Mid"), bMid, t0 + 210000)};

    const QVariantList legs = {
        makeWalkLeg(stopA, stopB, {a0, a1}),
        makeTransitLeg(stopB, stopC, {b0, bMid, b1}, midStops, QStringLiteral("U2")),
        makeWalkLeg(stopC, stopD, {c0, c1})
    };
    const QVariantMap itinerary = makeTransitItinerary(legs);

    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });   // overridden per-call below via timestampMs
    nav.start(itinerary, QVariantMap{{QStringLiteral("lat"), c1.latitude()}, {QStringLiteral("lng"), c1.longitude()}});
    QCOMPARE(nav.transitPhase(), QStringLiteral("walk"));

    // Walk leg 1: reach stop B.
    nav.updatePosition(a0.latitude(), a0.longitude(), 5, 1.4, 90, t0);
    QCOMPARE(nav.transitPhase(), QStringLiteral("walk"));
    nav.updatePosition(a1.latitude(), a1.longitude(), 5, 1.4, 90, t0 + 30000);
    QCOMPARE(nav.transitPhase(), QStringLiteral("wait"));
    QCOMPARE(nav.boardStopName(), QStringLiteral("Stop B"));
    QCOMPARE(nav.lineName(), QStringLiteral("U2"));

    // Tick past the fake "now" to drive boarding (tick uses now(), not the
    // updatePosition timestamp, so point the fake clock at departure time).
    nav.setClockForTesting([&]() { return t0 + 60000; });
    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 0, 90, t0 + 60000);
    // updateTransitTick only runs off the internal QTimer in production; call
    // the same transition path it would reach by feeding a position at/after
    // departure, which the ride-phase matching below also exercises.
    QVERIFY(nav.transitPhase() == QStringLiteral("wait") || nav.transitPhase() == QStringLiteral("ride"));

    // Ride: pass the intermediate stop, then approach the alighting stop.
    nav.setClockForTesting([&]() { return t0 + 60000; });
    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 10, 90, t0 + 60000);
    nav.updatePosition(bMid.latitude(), bMid.longitude(), 5, 10, 90, t0 + 210000);
    QCOMPARE(nav.stopsRemaining(), 1);
    // 50m short of the alighting stop: within kAlightRadius (300m) so
    // "alight" has begun, but outside kStopPassedSlack (30m) so the leg
    // hasn't completed yet — that needs its own, later fix.
    const auto bNearEnd = transitPointAt(0.001, 550);
    nav.updatePosition(bNearEnd.latitude(), bNearEnd.longitude(), 5, 2, 90, t0 + 355000);
    QCOMPARE(nav.transitPhase(), QStringLiteral("alight"));
    nav.updatePosition(b1.latitude(), b1.longitude(), 5, 0, 90, t0 + 360000);
    QCOMPARE(nav.transitPhase(), QStringLiteral("walk"));
    QCOMPARE(nav.legIndex(), 2);

    // Final walk leg to the destination.
    nav.updatePosition(c0.latitude(), c0.longitude(), 5, 1.4, 90, t0 + 361000);
    QSignalSpy arrivedSpy(&nav, &Navigator::arrived);
    nav.updatePosition(c1.latitude(), c1.longitude(), 5, 1.4, 90, t0 + 390000);
    QCOMPARE(arrivedSpy.count(), 1);
    QCOMPARE(nav.state(), QStringLiteral("arrived"));
}

// With no GPS fix at all during the ride, stops still advance from the
// timetable alone once their (delay-adjusted) time has passed.
void TstDriver::transit_countsStopsByTimetableWithNoGpsFix()
{
    const qint64 t0 = 2000000;
    const auto b0 = transitPointAt(0.01, 0), bMid = transitPointAt(0.01, 300), b1 = transitPointAt(0.01, 600);
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 300000);
    const QVariantList midStops = {makeStop(QStringLiteral("Mid"), bMid, t0 + 150000)};
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, bMid, b1}, midStops, QStringLiteral("Bus"))};
    Navigator nav(nullptr, nullptr);
    qint64 fakeNow = t0;
    nav.setClockForTesting([&]() { return fakeNow; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});
    QCOMPARE(nav.transitPhase(), QStringLiteral("wait"));

    // One GPS fix at the very start establishes "guiding", then nothing
    // else arrives (as if underground) — only the clock advances.
    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 0, 90, t0);

    fakeNow = t0 + 10000;   // past departure: board.
    nav.updateTransitTick(fakeNow);
    QVERIFY(nav.transitPhase() != QStringLiteral("wait"));

    fakeNow = t0 + 150000;   // past the intermediate stop's time.
    nav.updateTransitTick(fakeNow);
    QCOMPARE(nav.stopsRemaining(), 1);

    fakeNow = t0 + 300000;   // past arrival: the leg (and trip) ends.
    nav.updateTransitTick(fakeNow);
    QCOMPARE(nav.state(), QStringLiteral("arrived"));
}

void TstDriver::transit_alightAnnouncementsFireExactlyOnce()
{
    const qint64 t0 = 3000000;
    const auto b0 = transitPointAt(0.02, 0), b1 = transitPointAt(0.02, 400);
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 200000);
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("Tram"))};
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});
    QSignalSpy spy(&nav, &Navigator::announce);

    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 0, 90, t0);
    nav.updateTransitTick(t0);   // past departure (fromExpectedMs == t0): board, phase -> "ride".
    QCOMPARE(nav.transitPhase(), QStringLiteral("ride"));
    // Only one stop total (the alighting one): "alight" fires as soon as the
    // ride begins (stopsRemaining starts at 1), repeated fixes must not repeat it.
    nav.updatePosition(transitPointAt(0.02, 100).latitude(), transitPointAt(0.02, 100).longitude(), 5, 10, 90, t0 + 10000);
    nav.updatePosition(transitPointAt(0.02, 101).latitude(), transitPointAt(0.02, 101).longitude(), 5, 10, 90, t0 + 11000);
    int alightCount = 0, alightNowCount = 0;
    for (int i = 0; i < spy.count(); ++i) {
        const QString kind = spy.at(i).at(1).toString();
        if (kind == QStringLiteral("alight")) ++alightCount;
        if (kind == QStringLiteral("alightNow")) ++alightNowCount;
    }
    QCOMPARE(alightCount, 1);

    nav.updatePosition(b1.latitude(), b1.longitude(), 5, 0, 90, t0 + 20000);
    nav.updatePosition(b1.latitude(), b1.longitude(), 5, 0, 90, t0 + 21000);
    alightNowCount = 0;
    for (int i = 0; i < spy.count(); ++i)
        if (spy.at(i).at(1).toString() == QStringLiteral("alightNow"))
            ++alightNowCount;
    QCOMPARE(alightNowCount, 1);
}

void TstDriver::transit_missedConnectionSetsFlagWithoutRequest()
{
    const qint64 t0 = 4000000;
    const auto b0 = transitPointAt(0.03, 0), b1 = transitPointAt(0.03, 400);
    // Departure 5s after t0, so the first fix (at t0) is still "wait", not
    // already past departure (which would promote straight to "ride").
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0 + 5000, /*delay=*/0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 200000);
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))};
    Navigator nav(nullptr, nullptr);
    qint64 fakeNow = t0;
    nav.setClockForTesting([&]() { return fakeNow; });
    int requests = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++requests; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});
    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 0, 90, t0);
    QVERIFY(!nav.missedConnection());

    // 90s grace period after departure, still parked at the stop.
    fakeNow = t0 + 5000 + 95000;
    nav.updateTransitTick(fakeNow);
    QVERIFY(nav.missedConnection());
    QCOMPARE(requests, 0);   // detecting a miss never spends a HERE call by itself.
}

void TstDriver::transit_replanTransitMakesExactlyOneRequest()
{
    const qint64 t0 = 5000000;
    const auto b0 = transitPointAt(0.04, 0), b1 = transitPointAt(0.04, 400);
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0, 0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 200000);
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))};
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    int requests = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++requests; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});
    nav.updatePosition(b0.latitude(), b0.longitude(), 5, 0, 90, t0);

    nav.replanTransit();
    QCOMPARE(requests, 1);
    // No real HereClient/AppSettings were given to this Navigator, so the
    // request stops right there (same "test-only" early-out maybeReroute()
    // uses) — rerouteCount still reflects exactly one attempt being made.
    QCOMPARE(nav.rerouteCount(), 1);
}

void TstDriver::transit_delayRefreshUpdatesMatchingLegOnly()
{
    // This exercises applyDelayRefresh()'s matching logic directly (same
    // shape HereClient's callback would hand it), since driving the real
    // network path needs a live HereClient/AppSettings pair that the other
    // Navigator unit tests also avoid constructing.
    const qint64 t0 = 6000000;
    const auto b0 = transitPointAt(0.05, 0), b1 = transitPointAt(0.05, 400);
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0, 0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 200000);
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))};
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});

    const QVariantMap updatedStopB = makeStop(QStringLiteral("Board"), b0, t0 + 180000, 180);
    const QVariantMap updatedStopC = makeStop(QStringLiteral("Alight"), b1, t0 + 380000, 180);
    const QVariantList refreshedLegs = {makeTransitLeg(updatedStopB, updatedStopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))};
    const QVariantList refreshedItems = {makeTransitItinerary(refreshedLegs)};
    nav.applyDelayRefresh(true, refreshedItems);
    QCOMPARE(nav.departureDelay(), 180);
}

void TstDriver::transit_delayRefreshNoMatchKeepsOldPlan()
{
    const qint64 t0 = 7000000;
    const auto b0 = transitPointAt(0.06, 0), b1 = transitPointAt(0.06, 400);
    const QVariantMap stopB = makeStop(QStringLiteral("Board"), b0, t0, 0);
    const QVariantMap stopC = makeStop(QStringLiteral("Alight"), b1, t0 + 200000);
    const QVariantList legs = {makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))};
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});

    // A refresh whose line name doesn't match ("M48" vs "U2") must not
    // touch the existing plan.
    const QVariantMap otherStopB = makeStop(QStringLiteral("Board"), b0, t0 + 999000, 999);
    const QVariantList otherLegs = {makeTransitLeg(otherStopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("M48"))};
    const QVariantList refreshedItems = {makeTransitItinerary(otherLegs)};
    nav.applyDelayRefresh(true, refreshedItems);
    QCOMPARE(nav.departureDelay(), 0);
}

void TstDriver::transit_hurryWhenWalkIsLongerThanTimeToDeparture()
{
    const qint64 t0 = 8000000;
    const auto a0 = transitPointAt(0.07, 0), a1 = transitPointAt(0.07, 400);   // long walk: 400m at 1.4m/s ~ 286s
    const auto b0 = transitPointAt(0.071, 0), b1 = transitPointAt(0.071, 400);
    const QVariantMap stopA = makeStop(QStringLiteral("A"), a1, t0);
    // Departure only 30s after the walk starts: can't possibly make it on time.
    const QVariantMap stopB = makeStop(QStringLiteral("B"), b0, t0 + 30000);
    const QVariantMap stopC = makeStop(QStringLiteral("C"), b1, t0 + 230000);
    const QVariantList legs = {
        // An explicit 286s duration: the synthesized no-actions "arrive"
        // maneuver (what makeWalkLeg gives with no durationSecs) always
        // carries duration 0, which would make remainingSeconds 0 too and
        // never exceed secondsToDeparture.
        makeWalkLeg(stopA, stopB, {a0, a1}, 286),
        makeTransitLeg(stopB, stopC, {b0, b1}, QVariantList(), QStringLiteral("U2"))
    };
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), b1.latitude()}, {QStringLiteral("lng"), b1.longitude()}});
    nav.updatePosition(a0.latitude(), a0.longitude(), 5, 1.4, 90, t0);

    nav.updateTransitTick(t0);
    QVERIFY(nav.hurry());
}

void TstDriver::transit_offRouteOnWalkLegReroutesPedestrianToLegEnd()
{
    const qint64 t0 = 9000000;
    const auto a0 = transitPointAt(0.08, 0), a1 = transitPointAt(0.08, 1000);
    const QVariantMap stopA = makeStop(QStringLiteral("A"), a1, t0);
    const QVariantMap stopB = makeStop(QStringLiteral("B"), transitPointAt(0.081, 0), t0 + 100000);
    const QVariantList legs = {makeWalkLeg(stopA, stopB, {a0, a1})};
    Navigator nav(nullptr, nullptr);
    nav.setClockForTesting([&]() { return t0; });
    int requests = 0;
    nav.setRerouteRequesterForTesting([&](double, double, int) { ++requests; });
    nav.start(makeTransitItinerary(legs), QVariantMap{{QStringLiteral("lat"), stopB.value(QStringLiteral("lat")).toDouble()}});

    // 60m off a pedestrian leg (threshold 25m): off-route immediately, then
    // a reroute after 8 continuous seconds, exactly like car/bike off-route.
    constexpr double kEarthRadius = 6371000.0;
    constexpr double kDegPerMeterAtEquator = 180.0 / (M_PI * kEarthRadius);
    const QGeoCoordinate off(0.08 + 60 * kDegPerMeterAtEquator, 13.0);
    nav.updatePosition(off.latitude(), off.longitude(), 5, 1.4, 90, t0);
    QVERIFY(nav.offRoute());
    QCOMPARE(requests, 0);
    nav.updatePosition(off.latitude(), off.longitude(), 5, 1.4, 90, t0 + 9000);
    QCOMPARE(requests, 1);
}


namespace {

Sign mkSign(const QGeoCoordinate &c, int kind, int bearing, int maxspeed = 0)
{
    Sign s;
    s.latE7 = qint32(std::lround(c.latitude() * 1e7));
    s.lngE7 = qint32(std::lround(c.longitude() * 1e7));
    s.kind = quint8(kind);
    s.bearing = qint16(bearing);
    s.maxspeed = quint8(maxspeed);
    return s;
}

// Straight eastbound route along the equator (see onTestRoute), a point every 100 m.
QVariantList eastRoute(double lengthM)
{
    QVariantList l;
    for (double m = 0; m <= lengthM; m += 100)
        l.append(QVariant::fromValue(onTestRoute(m)));
    return l;
}

SignPacks *packsWith(const QVector<Sign> &signs)
{
    SignPacks *p = new SignPacks();
    if (!p->install(QStringLiteral("t"), SignPacks::buildPack(signs, 20250101))) {
        delete p;
        return nullptr;
    }
    return p;
}

// Drives east from `fromM` to `toM` in 10 m steps at 14 m/s, returning the
// "alertStarted" kinds in order.
QStringList driveEast(RoadAlerts &ra, double fromM, double toM, double headingDeg, qint64 t0 = 1000000)
{
    QStringList kinds;
    const QMetaObject::Connection conn =
        QObject::connect(&ra, &RoadAlerts::alertStarted, [&kinds](const QString &k) { kinds.append(k); });
    qint64 t = t0;
    for (double m = fromM; m <= toM; m += 10, t += 714) {
        const QGeoCoordinate c = onTestRoute(m);
        ra.updatePosition(c.latitude(), c.longitude(), 14.0, headingDeg, t);
    }
    QObject::disconnect(conn);
    return kinds;
}

}

void TstDriver::navgeo_angleDiffWrapsAround()
{
    QCOMPARE(NavGeo::angleDiff(350, 10), 20.0);
    QCOMPARE(NavGeo::angleDiff(10, 350), 20.0);
    QCOMPARE(NavGeo::angleDiff(90, 270), 180.0);
    QCOMPARE(NavGeo::angleDiff(45, 45), 0.0);
}

void TstDriver::navgeo_bearingDegreesCardinals()
{
    QVERIFY(qAbs(NavGeo::bearingDegrees(52, 13, 52.01, 13) - 0.0) < 0.5);
    QVERIFY(qAbs(NavGeo::bearingDegrees(52, 13, 52, 13.01) - 90.0) < 0.5);
    QVERIFY(qAbs(NavGeo::bearingDegrees(52, 13, 51.99, 13) - 180.0) < 0.5);
    QVERIFY(qAbs(NavGeo::bearingDegrees(52, 13, 52, 12.99) - 270.0) < 0.5);
}

void TstDriver::signpacks_roundTripKeepsRecords()
{
    QVector<Sign> in;
    in << mkSign(QGeoCoordinate(52.5, 13.4), Sign::Stop, 256)
       << mkSign(QGeoCoordinate(52.6, 13.5), Sign::Camera, -1, 50)
       << mkSign(QGeoCoordinate(-33.9, -70.7), Sign::GiveWay, 90);
    const QByteArray bytes = SignPacks::buildPack(in, 20250315);
    QCOMPARE(bytes.size(), 32 + 3 * 12);

    SignPacks::Header h;
    QVector<Sign> out;
    QVERIFY(SignPacks::parsePack(bytes, &h, &out));
    QCOMPARE(h.count, 3u);
    QCOMPARE(h.date, 20250315u);
    QCOMPARE(h.minLat, in[2].latE7);   // southern hemisphere handled
    QCOMPARE(h.maxLng, in[1].lngE7);
    QCOMPARE(out.size(), 3);
    QCOMPARE(out[0].latE7, in[0].latE7);
    QCOMPARE(out[0].bearing, qint16(256));
    QCOMPARE(out[0].kind, quint8(Sign::Stop));
    QCOMPARE(out[1].bearing, qint16(-1));
    QCOMPARE(out[1].maxspeed, quint8(50));
    QCOMPARE(out[2].lngE7, in[2].lngE7);   // negative longitude survives
    QCOMPARE(out[2].bearing, qint16(90));
}

void TstDriver::signpacks_rejectsDamagedFiles()
{
    QVector<Sign> in;
    in << mkSign(QGeoCoordinate(52.5, 13.4), Sign::Stop, 90);
    QByteArray good = SignPacks::buildPack(in, 20250101);
    QVERIFY(SignPacks::parsePack(good, nullptr, nullptr));
    QVERIFY(!SignPacks::parsePack(good.left(good.size() - 1), nullptr, nullptr));   // truncated
    QByteArray badMagic = good;
    badMagic[0] = 'X';
    QVERIFY(!SignPacks::parsePack(badMagic, nullptr, nullptr));
    QVERIFY(!SignPacks::parsePack(QByteArray("DRSP"), nullptr, nullptr));
    QVERIFY(!SignPacks::parsePack(QByteArray(), nullptr, nullptr));
}

void TstDriver::signpacks_atomicPair()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString id=QStringLiteral("gb"), generation=QStringLiteral("12345678-1234-1234-1234-123456789abc");
    SignPacks packs(temp.path());
    QVector<Sign> signs;
    signs << mkSign(QGeoCoordinate(52.5,13.4),Sign::Camera,90);
    QVERIFY(packs.install(id,SignPacks::buildPack(signs,20250101)));
    const QString stage=temp.path()+QStringLiteral("/generations/gb/")+generation;
    QVERIFY(QDir().mkpath(stage));
    auto write=[](const QString &path,const QByteArray &bytes) {
        QFile f(path); return f.open(QIODevice::WriteOnly) && f.write(bytes)==bytes.size();
    };
    QVERIFY(write(stage+QStringLiteral("/gb.drsp"),SignPacks::buildPack(signs,20250201)));
    QVERIFY(write(stage+QStringLiteral("/gb.drsl"),QByteArray("DRSL")));
    QVERIFY(!packs.activatePair(id,generation,20250201,true));
    QCOMPARE(packs.installedCount(),1);
    QVERIFY(!QFile::exists(temp.path()+QStringLiteral("/gb.active")));
    SpeedLimitStore::LimitWay w;
    w.limit=50; w.lat<<52.5<<52.5; w.lng<<13.401<<13.410;
    QVERIFY(write(stage+QStringLiteral("/gb.drsl"),SpeedLimitStore::encode({w},20250101)));
    QVERIFY(!packs.activatePair(id,generation,20250201,true));
    QVERIFY(write(stage+QStringLiteral("/gb.drsl"),SpeedLimitStore::encode({w},20250201)));
    QVERIFY(packs.activatePair(id,generation,20250201,true));
    QCOMPARE(packs.speedLimitAt(52.5,13.405,90),50);
    SignPacks reopened(temp.path());
    QCOMPARE(reopened.installedCount(),1);
    QCOMPARE(reopened.speedLimitAt(52.5,13.405,90),50);
    reopened.remove(id);
    SignPacks removed(temp.path());
    QCOMPARE(removed.installedCount(),0);
}

void TstDriver::speedlimit_rejectsMalformedFiles()
{
    SpeedLimitStore::LimitWay w;
    w.limit=50; w.lat<<52.5<<52.5; w.lng<<13.401<<13.410;
    const QByteArray good=SpeedLimitStore::encode({w},20250101);
    auto valid=[](const QByteArray &b) {return SpeedLimitStore::validate(reinterpret_cast<const uchar*>(b.constData()),b.size());};
    QVERIFY(valid(good));
    QVERIFY(!valid(good.left(good.size()-1)));
    QVERIFY(!valid(good+QByteArray("x")));
    QByteArray bad=good; bad[40]=0; QVERIFY(!valid(bad));
    bad=good; bad[49]=3; QVERIFY(!valid(bad));
    bad=good; bad[50]=char(0xff); QVERIFY(!valid(bad));
}

void TstDriver::signpacks_nearAndCovers()
{
    QVector<Sign> in;
    in << mkSign(QGeoCoordinate(52.5000, 13.4000), Sign::Stop, 90)
       << mkSign(QGeoCoordinate(52.5030, 13.4000), Sign::GiveWay, 90)   // ~334 m north
       << mkSign(QGeoCoordinate(52.9000, 13.4000), Sign::Stop, 90);     // far away
    QScopedPointer<SignPacks> packs(packsWith(in));
    QVERIFY(!packs.isNull());
    QCOMPARE(packs->installedCount(), 1);
    QCOMPARE(packs->near(52.5, 13.4, 100).size(), 1);
    QCOMPARE(packs->near(52.5, 13.4, 400).size(), 2);
    QCOMPARE(packs->near(52.5, 13.4, 50000).size(), 3);
    QCOMPARE(packs->near(10.0, 10.0, 1000).size(), 0);
    QVERIFY(packs->covers(52.6, 13.4));
    QVERIFY(!packs->covers(40.0, -3.7));

    packs->remove(QStringLiteral("t"));
    QCOMPARE(packs->installedCount(), 0);
    QCOMPARE(packs->near(52.5, 13.4, 400).size(), 0);
}

void TstDriver::roadalerts_routeAlertFiresOnceAndClearsAfterPassing()
{
    QVector<Sign> in;
    in << mkSign(onTestRoute(1000), Sign::Camera, 90);
    QScopedPointer<SignPacks> packs(packsWith(in));
    RoadAlerts ra(nullptr, packs.data());
    ra.setKinds(false, true);
    ra.setActive(true);
    ra.setRoute(eastRoute(2000));

    QStringList started;
    QObject::connect(&ra, &RoadAlerts::alertStarted, [&started](const QString &k) { started.append(k); });
    qint64 t = 1000000;
    int lastDistance = -1;
    bool sawAlert = false;
    for (double m = 0; m <= 1300; m += 10, t += 714) {
        const QGeoCoordinate c = onTestRoute(m);
        ra.updatePosition(c.latitude(), c.longitude(), 14.0, 90.0, t);
        if (m < 700)
            QVERIFY2(ra.kind().isEmpty(), "must stay silent outside the lookahead");
        if (!ra.kind().isEmpty()) {
            sawAlert = true;
            QCOMPARE(ra.kind(), QStringLiteral("camera"));
            QVERIFY(lastDistance < 0 || ra.distance() <= lastDistance);   // counts down
            lastDistance = ra.distance();
        }
        if (m > 1020)
            QVERIFY2(ra.kind().isEmpty(), "must clear once the sign is passed");
    }
    QVERIFY(sawAlert);
    QCOMPARE(started, QStringList() << QStringLiteral("camera"));   // once, not per fix
}

void TstDriver::roadalerts_routeIgnoresOppositeDirectionAndSideStreets()
{
    constexpr double kDegPerM = 180.0 / (M_PI * 6371000.0);
    QVector<Sign> in;
    in << mkSign(onTestRoute(500), Sign::Stop, 270)                                  // other direction of travel
       << mkSign(QGeoCoordinate(25 * kDegPerM, onTestRoute(900).longitude()), Sign::Stop, 90)   // 25 m off the route
       << mkSign(onTestRoute(1300), Sign::GiveWay, 0)                                // cross street
       << mkSign(onTestRoute(1700), Sign::Camera, 90);                              // the real one
    QScopedPointer<SignPacks> packs(packsWith(in));
    RoadAlerts ra(nullptr, packs.data());
    ra.setKinds(true, true);
    ra.setActive(true);
    ra.setRoute(eastRoute(2000));
    const QStringList kinds = driveEast(ra, 0, 1900, 90);
    QCOMPARE(kinds, QStringList() << QStringLiteral("camera"));
}

void TstDriver::roadalerts_camerasOnlyWhenEnabled()
{
    QVector<Sign> in;
    in << mkSign(onTestRoute(800), Sign::Camera, -1, 50);
    QScopedPointer<SignPacks> packs(packsWith(in));
    RoadAlerts ra(nullptr, packs.data());
    ra.setActive(true);
    ra.setRoute(eastRoute(2000));

    ra.setKinds(true, false);
    QVERIFY(driveEast(ra, 0, 1000, 90).isEmpty());

    ra.setRoute(eastRoute(2000));
    ra.setKinds(true, true);
    QStringList kinds = driveEast(ra, 0, 1000, 90, 9000000);
    QCOMPARE(kinds, QStringList() << QStringLiteral("camera"));
    ra.setKinds(true, true);

    // The camera's speed limit is reported.
    ra.setRoute(eastRoute(2000));
    const QGeoCoordinate near = onTestRoute(600);
    ra.updatePosition(near.latitude(), near.longitude(), 14.0, 90.0, 20000000);
    QCOMPARE(ra.kind(), QStringLiteral("camera"));
    QCOMPARE(ra.maxspeed(), 50);
    ra.setKinds(true, false);   // switching it off drops the alert at once
    QVERIFY(ra.kind().isEmpty());
}

void TstDriver::roadalerts_freeDriveUsesHeadingCone()
{
    constexpr double kDegPerM = 180.0 / (M_PI * 6371000.0);
    QVector<Sign> in;
    in << mkSign(onTestRoute(600), Sign::Stop, 90)                                         // ahead, on the line
       << mkSign(QGeoCoordinate(40 * kDegPerM, onTestRoute(900).longitude()), Sign::Stop, 90)   // 40 m to the side
       << mkSign(onTestRoute(-300), Sign::GiveWay, 90)                                       // behind
       << mkSign(onTestRoute(1200), Sign::GiveWay, 270);                                     // ahead but for the other direction
    QScopedPointer<SignPacks> packs(packsWith(in));
    RoadAlerts ra(nullptr, packs.data());
    ra.setKinds(true, false);
    ra.setActive(true);   // no route set: heading cone
    // Heading unknown (-1): derived from the movement itself.
    const QStringList kinds = driveEast(ra, -250, 1400, -1);
    QVERIFY(kinds.isEmpty());
}

void TstDriver::roadalerts_lookaheadGrowsWithSpeed()
{
    QVERIFY(RoadAlerts::lookahead(false, 5) == 120.0);       // floor
    QVERIFY(RoadAlerts::lookahead(false, 20) == 240.0);
    QVERIFY(RoadAlerts::lookahead(false, 50) == 300.0);      // cap
    QVERIFY(RoadAlerts::lookahead(true, 5) == 250.0);
    QVERIFY(RoadAlerts::lookahead(true, 30) == 450.0);
    QVERIFY(RoadAlerts::lookahead(true, 80) == 800.0);
    QVERIFY(RoadAlerts::lookahead(true, 30) > RoadAlerts::lookahead(false, 30));
}

void TstDriver::roadalerts_inactiveStaysSilentAndNoDataIsReported()
{
    QVector<Sign> in;
    in << mkSign(onTestRoute(500), Sign::Stop, 90);
    QScopedPointer<SignPacks> packs(packsWith(in));
    RoadAlerts ra(nullptr, packs.data());
    ra.setKinds(false, true);
    ra.setRoute(eastRoute(2000));
    QVERIFY(driveEast(ra, 0, 800, 90).isEmpty());   // not active

    ra.setActive(true);
    QSignalSpy noData(&ra, &RoadAlerts::noDataChanged);
    ra.updatePosition(40.0, -3.7, 14.0, 90.0, 5000);   // Madrid, no pack installed there
    QVERIFY(ra.noData());
    QCOMPARE(noData.count(), 1);
    ra.setActive(false);
    QVERIFY(!ra.noData());
}

void TstDriver::roadalerts_fixtureAlongRouteCar()
{
    QFile f(QStringLiteral(FIXTURE_DIR "/route_car.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QVariantList routes = ItineraryParser::parseRoutes(root, QStringLiteral("car"));
    QVERIFY(!routes.isEmpty());
    const QVariantList coords = routes.first().toMap().value(QStringLiteral("coordinates")).toList();
    QVERIFY(coords.size() >= 2);

    // Samples every 10 m along the polyline.
    QVector<QGeoCoordinate> track;
    for (int i = 0; i + 1 < coords.size(); ++i) {
        const QGeoCoordinate a = coords[i].value<QGeoCoordinate>(), b = coords[i + 1].value<QGeoCoordinate>();
        const double len = a.distanceTo(b);
        for (double d = 0; d < len; d += 10)
            track.append(a.atDistanceAndAzimuth(d, a.azimuthTo(b)));
    }
    QVERIFY(track.size() > 200);

    SignPacks packs;
    packs.setFixtureDir(QStringLiteral(FIXTURE_DIR));
    QCOMPARE(packs.installedCount(), 1);

    for (int withRoute = 0; withRoute < 2; ++withRoute) {
        for (int cameras = 0; cameras < 2; ++cameras) {
            RoadAlerts ra(nullptr, &packs);
            ra.setKinds(true, cameras == 1);
            ra.setActive(true);
            if (withRoute)
                ra.setRoute(coords);
            QStringList kinds;
            QObject::connect(&ra, &RoadAlerts::alertStarted, [&kinds](const QString &k) { kinds.append(k); });
            qint64 t = 1000000;
            for (const QGeoCoordinate &c : track) {
                ra.updatePosition(c.latitude(), c.longitude(), 14.0, withRoute ? 256.0 : -1.0, t);
                t += 714;
            }
            QStringList expected;
            if (cameras)
                expected << QStringLiteral("camera");
            QVERIFY2(kinds == expected, qPrintable(QStringLiteral("route=%1 cameras=%2 got %3")
                                                       .arg(withRoute).arg(cameras).arg(kinds.join(','))));
        }
    }
}


void TstDriver::tolls_parserListsCountriesAndAvoidSegments()
{
    QFile f(QStringLiteral(FIXTURE_DIR "/route_car.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QVariantList routes = ItineraryParser::parseRoutes(QJsonDocument::fromJson(f.readAll()).object(), QStringLiteral("car"));
    const QVariantMap first = routes.first().toMap();
    QCOMPARE(first.value(QStringLiteral("tollCountries")).toStringList(),
             QStringList() << QStringLiteral("DEU") << QStringLiteral("POL"));
    const QVariantMap segs = first.value(QStringLiteral("tollSegments")).toMap();
    // The direction travelled is kept, the range is dropped, and a stretch
    // without a toll system (segment 1003) is not listed.
    QCOMPARE(segs.value(QStringLiteral("DEU")).toStringList(),
             QStringList() << QStringLiteral("here:cm:segment:1001#+") << QStringLiteral("here:cm:segment:1002#+"));
    QCOMPARE(segs.value(QStringLiteral("POL")).toStringList(), QStringList() << QStringLiteral("here:cm:segment:2001#-"));

    // The avoided variant has none.
    QFile g(QStringLiteral(FIXTURE_DIR "/route_car_avoid.json"));
    QVERIFY(g.open(QIODevice::ReadOnly));
    const QVariantList avoided = ItineraryParser::parseRoutes(QJsonDocument::fromJson(g.readAll()).object(), QStringLiteral("car"));
    QVERIFY(avoided.first().toMap().value(QStringLiteral("tollCountries")).toStringList().isEmpty());
}

void TstDriver::tolls_urlAndBody()
{
    const HereUrls::LatLng a{52.5, 13.4}, b{48.1, 11.5};
    const QUrl plain = HereUrls::route(QStringLiteral("K"), QStringLiteral("car"), a, b, QStringLiteral("en"),
                                       QStringLiteral("metric"), 2);
    QVERIFY(!plain.toString().contains(QStringLiteral("tolls")));
    QVERIFY(!plain.toString().contains(QStringLiteral("segmentRef")));
    const QUrl tolls = HereUrls::route(QStringLiteral("K"), QStringLiteral("car"), a, b, QStringLiteral("en"),
                                       QStringLiteral("metric"), 2, -1, {}, QString(), true);
    const QUrlQuery q(tolls);
    QVERIFY(q.queryItemValue(QStringLiteral("return")).endsWith(QStringLiteral(",tolls")));
    QVERIFY(q.queryItemValue(QStringLiteral("spans")).contains(QStringLiteral("tollSystems")));
    // Not for walking.
    const QUrl walk = HereUrls::route(QStringLiteral("K"), QStringLiteral("pedestrian"), a, b, QStringLiteral("en"),
                                      QStringLiteral("metric"), 0, -1, {}, QString(), true);
    QVERIFY(!walk.toString().contains(QStringLiteral("tolls")));

    const QJsonObject body = QJsonDocument::fromJson(
        HereUrls::avoidSegmentsBody(QStringList() << QStringLiteral("here:cm:segment:1#+") << QStringLiteral("here:cm:segment:2#-"))).object();
    QCOMPARE(body.value(QStringLiteral("avoid")).toObject().value(QStringLiteral("segments")).toArray().size(), 2);
}

void TstDriver::speedlimit_parserReadsHereSpans()
{
    QFile f(QStringLiteral(FIXTURE_DIR "/route_car.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QVariantList routes = ItineraryParser::parseRoutes(QJsonDocument::fromJson(f.readAll()).object(), QStringLiteral("car"));
    const QVariantList limits = routes.first().toMap().value(QStringLiteral("speedLimits")).toList();
    QCOMPARE(limits.size(), 2);   // 50 km/h then 30 km/h
    QCOMPARE(limits[0].toMap().value(QStringLiteral("kmh")).toInt(), 50);
    QCOMPARE(limits[0].toMap().value(QStringLiteral("start")).toInt(), 0);
    QCOMPARE(limits[1].toMap().value(QStringLiteral("kmh")).toInt(), 30);
    QCOMPARE(limits[0].toMap().value(QStringLiteral("end")).toInt(), limits[1].toMap().value(QStringLiteral("start")).toInt());
}

void TstDriver::speedlimit_storeEncodeLoadLookup()
{
    SpeedLimitStore::LimitWay a, oneway;
    a.limit = 50;
    a.lat << 52.5000 << 52.5000;
    a.lng << 13.4010 << 13.4100;   // eastbound road
    oneway.limit = 30;
    oneway.flags = 1;               // forward travel only
    oneway.lat << 52.5100 << 52.5100;
    oneway.lng << 13.4010 << 13.4100;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile out(dir.path() + QStringLiteral("/t.drsl"));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(SpeedLimitStore::encode(QVector<SpeedLimitStore::LimitWay>() << a << oneway, 20250101));
    out.close();

    SpeedLimitStore store;
    store.load(dir.path());
    QVERIFY(!store.isEmpty());
    QCOMPARE(store.lookup(52.5000, 13.4050, 90), 50);
    QCOMPARE(store.lookup(52.5000, 13.4050, 270), 50);    // either way along a two-way road
    QCOMPARE(store.lookup(52.5000, 13.4050, -1), 50);     // heading unknown
    QCOMPARE(store.lookup(52.5000, 13.4050, 0), 0);       // across the road
    QCOMPARE(store.lookup(52.50040, 13.4050, 90), 0);     // ~45 m off the road
    QCOMPARE(store.lookup(52.5100, 13.4050, 90), 30);
    QCOMPARE(store.lookup(52.5100, 13.4050, 270), 0);     // against a one-way road
    QCOMPARE(store.lookup(48.0, 2.0, 90), 0);             // no data there
}

void TstDriver::speedlimit_storeCrossesTileBorders()
{
    // Filed under the tile of its first point (13.3 - 13.4 degrees) but also
    // passing through the next one.
    SpeedLimitStore::LimitWay w;
    w.limit = 70;
    w.lat << 52.5000 << 52.5000;
    w.lng << 13.3990 << 13.4100;
    QTemporaryDir dir;
    QFile out(dir.path() + QStringLiteral("/t.drsl"));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(SpeedLimitStore::encode(QVector<SpeedLimitStore::LimitWay>() << w, 20250101));
    out.close();
    SpeedLimitStore store;
    store.load(dir.path());
    QCOMPARE(store.lookup(52.5000, 13.3995, 90), 70);   // in the first tile
    QCOMPARE(store.lookup(52.5000, 13.4005, 90), 70);   // just past the border
}

void TstDriver::roadalerts_overspeedThresholds()
{
    auto mph = [](double speed) { return speed * 1.609344 / 3.6; };
    QVERIFY(!RoadAlerts::overspeedState(false, 48, mph(32.9), true));
    QVERIFY(RoadAlerts::overspeedState(false, 48, mph(33.1), true));
    QVERIFY(RoadAlerts::overspeedState(true, 48, mph(32), true));
    QVERIFY(!RoadAlerts::overspeedState(true, 48, mph(30.9), true));
    QVERIFY(!RoadAlerts::overspeedState(true, 0, mph(60), true));
    QVERIFY(!RoadAlerts::overspeedState(false, 50, 54.9 / 3.6, false));
    QVERIFY(RoadAlerts::overspeedState(false, 50, 55.1 / 3.6, false));
}

void TstDriver::roadalerts_speedLimitFromRouteThenRoadData()
{
    QScopedPointer<SignPacks> packs(packsWith(QVector<Sign>() << mkSign(onTestRoute(5000), Sign::Stop, 90)));
    QVERIFY(packs->limitStore()->loadJson(QByteArray(
        R"({"ways":[{"limit":80,"flags":0,"points":[[0.0, 13.0],[0.0, 13.05]]}]})")));

    RoadAlerts ra(nullptr, packs.data());
    ra.setKinds(false, false);   // limits don't depend on the warning settings
    ra.setActive(true);
    QSignalSpy changed(&ra, &RoadAlerts::speedLimitChanged);

    // On a route: HERE's limits, in point ranges (every 100 m here).
    ra.setRoute(eastRoute(2000));
    ra.setRouteLimits(QVariantList() << QVariantMap{{"start", 0}, {"end", 10}, {"kmh", 50}}
                                     << QVariantMap{{"start", 10}, {"end", 20}, {"kmh", 30}});
    qint64 t = 1000000;
    auto at = [&](double m) {
        const QGeoCoordinate c = onTestRoute(m);
        ra.updatePosition(c.latitude(), c.longitude(), 14.0, 90.0, t);
        t += 1000;
    };
    at(300);
    QCOMPARE(ra.speedLimit(), 50);
    at(800);
    at(1300);
    at(1500);
    QCOMPARE(ra.speedLimit(), 30);

    // Off the route (free drive): downloaded road data; hide immediately if unknown.
    ra.clearRoute();
    at(1600);
    QCOMPARE(ra.speedLimit(), 80);
    const QGeoCoordinate far = onTestRoute(9000000);   // nowhere near the way
    ra.updatePosition(far.latitude(), far.longitude(), 14.0, 90.0, t + 2000);
    QCOMPARE(ra.speedLimit(), 0);
    ra.updatePosition(far.latitude(), far.longitude(), 14.0, 90.0, t + 12000);
    QCOMPARE(ra.speedLimit(), 0);
    ra.setActive(false);
    QVERIFY(changed.count() >= 3);
}

void TstDriver::speedlimit_rejectsAmbiguousParallelRoads()
{
    SpeedLimitStore store;
    QVERIFY(store.loadJson(QByteArray(R"({"ways":[
        {"limit":48,"flags":0,"points":[[0.0,13.0],[0.0,13.01]]},
        {"limit":97,"flags":0,"points":[[0.00010,13.0],[0.00010,13.01]]}
    ]})")));
    QCOMPARE(store.lookup(0.00005, 13.005, 90), 0);
    QCOMPARE(store.lookup(0.0, 13.005, 90), 48);
    QCOMPARE(store.lookup(0.00010, 13.005, 90), 97);
}

void TstDriver::roadalerts_rejectsWrongDirectionRouteLimit()
{
    RoadAlerts ra(nullptr, nullptr);
    ra.setActive(true);
    ra.setRoute(eastRoute(2000));
    ra.setRouteLimits(QVariantList() << QVariantMap{{"start", 0}, {"end", 20}, {"kmh", 97}});
    const auto c = onTestRoute(300);
    ra.updatePosition(c.latitude(), c.longitude(), 14.0, 90.0, 1000000);
    QCOMPARE(ra.speedLimit(), 97);
    ra.updatePosition(c.latitude(), c.longitude(), 14.0, 0.0, 1001000);
    QCOMPARE(ra.speedLimit(), 0);
    ra.updatePosition(c.latitude(), c.longitude(), 14.0, 270.0, 1002000);
    QCOMPARE(ra.speedLimit(), 0);
}


void TstDriver::nhVmsParser()
{
    const qint64 now = 1800000000;

    const auto fixture = QJsonDocument::fromJson(R"JSON(
    {
        "schema_version": 1,
        "private": true,
        "navigation_eligible": false,
        "redistribution_allowed": false,
        "complete": true,
        "mode": "compact-authoritative-development",
        "attribution": "National Highways",
        "datasets": {
            "dvms": {
                "status": "fresh",
                "publication": 1799999970,
                "last_success": 1799999980,
                "max_age_seconds": 180,
                "records": 1,
                "items": [
                    {
                        "id": "test-sign:1",
                        "coordinates": [-1.8, 53.7],
                        "direction": "eastBound",
                        "roads": ["M62"],
                        "messages": [
                            {
                                "pages": [["TEST MESSAGE"]]
                            }
                        ],
                        "vms_type": "test"
                    }
                ]
            }
        }
    }
    )JSON").object();

    QVariantList items;
    QDateTime expiry;

    // Valid snapshot.
    QVERIFY(TrafficIncidents::parseNhVms(
        fixture, now, items, expiry));

    QCOMPARE(items.size(), 1);
    QVERIFY(expiry.isValid());
    QCOMPARE(expiry.toMSecsSinceEpoch() / 1000, now + 150);

    const auto item = items.first().toMap();

    QCOMPARE(item.value("id").toString(),
             QStringLiteral("nh:dvms:test-sign:1"));

    QCOMPARE(item.value("direction").toString(),
             QStringLiteral("eastBound"));

    QVERIFY(item.value("approximate").toBool());
    QVERIFY(!item.value("directionVerified").toBool());
    QVERIFY(!item.value("navigation_eligible").toBool());
    QVERIFY(!item.value("redistribution_allowed").toBool());

    // Expired snapshot.
    QVERIFY(!TrafficIncidents::parseNhVms(
        fixture, now + 181, items, expiry));

    QVERIFY(items.isEmpty());
    QVERIFY(!expiry.isValid());

    // Missing or unsafe envelope flags.
    for (const auto &key : {
        QStringLiteral("private"),
        QStringLiteral("navigation_eligible"),
        QStringLiteral("redistribution_allowed"),
        QStringLiteral("complete")
    }) {
        auto bad = fixture;
        bad.remove(key);

        QVERIFY(!TrafficIncidents::parseNhVms(
            bad, now, items, expiry));
    }

    auto bad = fixture;
    bad.insert("navigation_eligible", true);

    QVERIFY(!TrafficIncidents::parseNhVms(
        bad, now, items, expiry));

    // Helpers for modifying dataset fixtures.
    auto modified = [&](const QJsonObject &dataset) {
        auto doc = fixture;
        auto datasets = doc.value("datasets").toObject();
        datasets.insert("dvms", dataset);
        doc.insert("datasets", datasets);
        return doc;
    };

    const auto original = fixture.value("datasets")
        .toObject().value("dvms").toObject();

    // Stale dataset.
    auto dataset = original;
    dataset.insert("status", "stale");

    QVERIFY(!TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));

    // Incorrect record count.
    dataset = original;
    dataset.insert("records", 99);

    QVERIFY(!TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));

    // Fresh empty snapshot is valid.
    dataset = original;
    dataset.insert("records", 0);
    dataset.insert("items", QJsonArray());

    QVERIFY(TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));

    QVERIFY(items.isEmpty());
    QVERIFY(expiry.isValid());

    // Invalid geographical coordinates.
    dataset = original;
    auto sign = original.value("items").toArray()
        .first().toObject();

    sign.insert("coordinates", QJsonArray{90.0, 120.0});
    dataset.insert("items", QJsonArray{sign});

    QVERIFY(TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));

    QVERIFY(items.isEmpty());

    // Duplicate sign identifiers.
    dataset = original;
    sign = original.value("items").toArray()
        .first().toObject();

    dataset.insert("records", 2);
    dataset.insert("items", QJsonArray{sign, sign});

    QVERIFY(TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));

    QCOMPARE(items.size(), 1);

    // Future publication timestamp.
    dataset = original;
    dataset.insert("publication", double(now + 300));

    QVERIFY(!TrafficIncidents::parseNhVms(
        modified(dataset), now, items, expiry));
}



void TstDriver::nhRestrictionsParser()
{
    const qint64 now = 1800000000;

    for (bool speeds : {true, false}) {
        const QString prefix = speeds
            ? QStringLiteral("speed")
            : QStringLiteral("closures");

        const auto fixture = QJsonDocument::fromJson(R"JSON(
        {
            "schema_version": 1,
            "private": true,
            "navigation_eligible": false,
            "redistribution_allowed": false,
            "complete": true,
            "mode": "compact-authoritative-development",
            "attribution": "National Highways",
            "datasets": {}
        }
        )JSON").object();

        QJsonObject record{
            {"id", "test-restriction"},
            {"status", "active"},
            {"start", double(now - 300)},
            {"end", double(now + 600)},
            {"speed_mph", 50},
            {"compliance", "mandatory"},
            {"management_type", "roadClosed"},
            {"locations", QJsonArray{
                QJsonObject{
                    {"geometry", QJsonObject{
                        {"type", "LineString"},
                        {"coordinates", QJsonArray{
                            QJsonArray{-1.8, 53.7},
                            QJsonArray{-1.7, 53.7}
                        }}
                    }},
                    {"references", QJsonArray{
                        QJsonObject{
                            {"road", "M62"},
                            {"direction", "eastBound"}
                        }
                    }}
                }
            }}
        };

        QJsonObject unplanned{
            {"status", "fresh"},
            {"publication", double(now - 20)},
            {"last_success", double(now - 10)},
            {"max_age_seconds", speeds ? 180 : 300},
            {"records", 1},
            {"items", QJsonArray{record}}
        };

        QJsonObject planned{
            {"status", "fresh"},
            {"publication", double(now - 20)},
            {"last_success", double(now - 10)},
            {"max_age_seconds", 1200},
            {"records", 0},
            {"items", QJsonArray()}
        };

        auto makeDocument = [&]() {
            auto d = fixture;
            d.insert("datasets", QJsonObject{
                {prefix + "-planned", planned},
                {prefix + "-unplanned", unplanned}
            });
            return d;
        };

        QVariantList items;
        QDateTime expiry;

        // Valid active restriction.
        QVERIFY(TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));

        QCOMPARE(items.size(), 1);
        QVERIFY(expiry.isValid());

        auto item = items.first().toMap();

        QVERIFY(!item.value("planned").toBool());
        QVERIFY(item.value("approximate").toBool());
        QVERIFY(!item.value("directionVerified").toBool());
        QVERIFY(!item.value("navigation_eligible").toBool());
        QVERIFY(!item.value("redistribution_allowed").toBool());

        if (speeds)
            QCOMPARE(item.value("speed_mph").toInt(), 50);

        // Missing privacy flag.
        auto bad = makeDocument();
        bad.remove("private");

        QVERIFY(!TrafficIncidents::parseNhRestrictions(
            bad, speeds, now, items, expiry));

        // Expired snapshot.
        QVERIFY(!TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now + 400, items, expiry));

        // Expired restriction.
        auto expired = record;
        expired.insert("end", double(now - 1));
        unplanned.insert("items", QJsonArray{expired});

        QVERIFY(TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));

        QVERIFY(items.isEmpty());

        // Planned restriction.
        auto future = record;
        future.insert("status", "planned");
        future.insert("start", double(now + 3600));
        future.insert("end", double(now + 7200));

        unplanned.insert("records", 0);
        unplanned.insert("items", QJsonArray());

        planned.insert("records", 1);
        planned.insert("items", QJsonArray{future});

        QVERIFY(TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));

        QCOMPARE(items.size(), 1);
        QVERIFY(items.first().toMap().value("planned").toBool());

        // Future restriction outside the 24-hour window.
        future.insert("start", double(now + 90000));
        future.insert("end", double(now + 93600));

        planned.insert("items", QJsonArray{future});

        QVERIFY(TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));

        QVERIFY(items.isEmpty());

        // Malformed geometry.
        auto malformed = record;
        malformed.insert("locations", QJsonArray());

        planned.insert("records", 0);
        planned.insert("items", QJsonArray());

        unplanned.insert("records", 1);
        unplanned.insert("items", QJsonArray{malformed});

        QVERIFY(TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));

        QVERIFY(items.isEmpty());

        // Incomplete dataset.
        unplanned.insert("status", "stale");

        QVERIFY(!TrafficIncidents::parseNhRestrictions(
            makeDocument(), speeds, now, items, expiry));
    }
}



void TstDriver::nhRouteMatching()
{
    const TrafficIncidents::Coordinates coords{
        {53.0, -2.0},
        {53.01, -2.0},
        {53.02, -2.0}
    };

    const QVector<qreal> distances{0, 1112, 2224};

    auto sign = [](QString id, double lat,
                   double lon, QString direction) {

        QVariantMap item;
        item.insert("id", id);
        item.insert("direction", direction);
        item.insert("geometry", QVariantMap{
            {"type", "Point"},
            {"coordinates", QVariantList{lon, lat}}
        });

        return QVariant(item);
    };

    QVariantList items{
        sign("northbound", 53.005, -2.0, "northBound"),
        sign("southbound", 53.005, -2.0, "southBound"),
        sign("distant", 53.005, -2.1, "northBound"),
        sign("unknown", 53.015, -2.0, "unknown")
    };

    const auto matched = TrafficIncidents::matchNhRoute(
        items, coords, distances, 0);

    QCOMPARE(matched.size(), 2);

    QCOMPARE(matched.first().toMap().value("id").toString(),
             QStringLiteral("northbound"));

    QVERIFY(matched.first().toMap()
            .value("directionCompatible").toBool());

    QVERIFY(!matched.first().toMap()
            .value("directionVerified").toBool());

    QVERIFY(!matched.first().toMap()
            .value("navigation_eligible").toBool());

    QCOMPARE(matched.last().toMap().value("id").toString(),
             QStringLiteral("unknown"));

    QVERIFY(!matched.last().toMap()
            .value("directionCompatible").toBool());

    // The first sign is now behind the vehicle.
    const auto later = TrafficIncidents::matchNhRoute(
        items, coords, distances, 1200);

    QCOMPARE(later.size(), 1);

    QCOMPARE(later.first().toMap().value("id").toString(),
             QStringLiteral("unknown"));

    // A restriction with source direction.
    QVariantMap restriction{
        {"id", "restriction"},
        {"geometry", QVariantMap{
            {"type", "LineString"},
            {"coordinates", QVariantList{
                QVariant(QVariantList{-2.0, 53.003}),
                QVariant(QVariantList{-2.0, 53.009})
            }}
        }},
        {"references", QVariantList{
            QVariant(QVariantMap{
                {"road", "M1"},
                {"direction", "northBound"}
            })
        }}
    };

    QCOMPARE(TrafficIncidents::matchNhRoute(
        QVariantList{restriction},
        coords, distances, 0).size(), 1);

    restriction.insert("references", QVariantList{
        QVariant(QVariantMap{
            {"road", "M1"},
            {"direction", "southBound"}
        })
    });

    QVERIFY(TrafficIncidents::matchNhRoute(
        QVariantList{restriction},
        coords, distances, 0).isEmpty());

    // NTIS signals require an explicit compatible direction and a
    // tighter point proximity than ordinary REST message signs.
    QVariantList ntis;
    for (const auto &v:items) {
        auto item=v.toMap();
        item.insert("type",QStringLiteral("nh_signal"));
        ntis.append(item);
    }
    auto near=sign("parallel",53.005,-2.0007,"northBound").toMap();
    near.insert("type",QStringLiteral("nh_signal"));
    ntis.append(near);
    const auto ntisMatched=TrafficIncidents::matchNhRoute(ntis,coords,distances,0);
    QCOMPARE(ntisMatched.size(),1);
    QCOMPARE(ntisMatched.first().toMap().value("id").toString(),QStringLiteral("northbound"));
    QVERIFY(!ntisMatched.first().toMap().value("navigation_eligible").toBool());

    // Malformed route.
    QVERIFY(TrafficIncidents::matchNhRoute(
        items, coords, QVector<qreal>(), 0).isEmpty());
}

QTEST_GUILESS_MAIN(TstDriver)
#include "tst_driver.moc"

void TstDriver::incidents_ntisSupplement()
{
    const QVariantMap a{{QStringLiteral("id"),QStringLiteral("tomtom:a")}};
    const QVariantMap b{{QStringLiteral("id"),QStringLiteral("open:b")},{QStringLiteral("approximate"),true}};
    const auto merged=TrafficIncidents::mergeIncidents(QVariantList{a},QVariantList{b,b});
    QCOMPARE(merged.size(),2);
    QVERIFY(merged.last().toMap().value(QStringLiteral("approximate")).toBool());
}

void TstDriver::nhJourneyDeduplication()
{
    const auto now = QDateTime::currentDateTimeUtc();
    const QVariantList line{QVariant(QVariantList{-2.0, 53.003}),
                            QVariant(QVariantList{-2.0, 53.009})};
    const QVariantMap primary{
        {"id", "here:one"}, {"source", "here"}, {"type", "closure"},
        {"along", 350.0}, {"startTime", now.addSecs(-600).toString(Qt::ISODate)},
        {"endTime", now.addSecs(3600).toString(Qt::ISODate)},
        {"geometry", QVariantMap{{"type", "LineString"}, {"coordinates", line}}}
    };
    QVariantMap nh = primary;
    nh.insert("id", "nh:one");
    nh.insert("source", "national-highways-rest");
    nh.insert("type", "nh_closure");
    nh.insert("approximate", true);
    nh.insert("navigation_eligible", false);
    nh.insert("along", 390.0);
    const auto merged = TrafficIncidents::deduplicateJourneyReports(QVariantList{primary, nh, nh});
    QCOMPARE(merged.size(), 1);
    const auto result = merged.first().toMap();
    QCOMPARE(result.value("id").toString(), QStringLiteral("here:one"));
    const auto related = result.value("relatedReports").toList();
    QCOMPARE(related.size(), 1);
    QVERIFY(!related.first().toMap().value("navigation_eligible").toBool());
    auto separate = [&](QVariantMap other) {
        return TrafficIncidents::deduplicateJourneyReports(QVariantList{primary, other}).size();
    };
    QVariantMap variant = nh;
    variant.insert("planned", true);
    QCOMPARE(separate(variant), 2);
    variant = nh;
    variant.insert("geometry", QVariantMap{{"type", "LineString"},
        {"coordinates", QVariantList{line.last(), line.first()}}});
    QCOMPARE(separate(variant), 2);
    variant = nh;
    variant.insert("startTime", now.addSecs(-4000).toString(Qt::ISODate));
    QCOMPARE(separate(variant), 2);
    variant = nh;
    variant.insert("endTime", now.addSecs(-1).toString(Qt::ISODate));
    QCOMPARE(separate(variant), 2);
    variant = nh;
    variant.insert("along", 500.0);
    QCOMPARE(separate(variant), 2);
    variant = nh;
    variant.insert("type", "nh_speed");
    QCOMPARE(separate(variant), 2);

    const QVariantMap signal{
        {"id","ntis:signal:test:1"},{"type","nh_signal"},{"source","ntis"},
        {"road","M1"},{"direction","northBound"},{"directionCompatible",true},
        {"mandatory_mph",50},{"along",350.0},
        {"publication",double(now.addSecs(-10).toMSecsSinceEpoch())/1000},
        {"endTime",now.addSecs(60).toString(Qt::ISODate)},
        {"geometry",QVariantMap{{"type","Point"},{"coordinates",QVariantList{-2.0,53.004}}}}
    };
    QVariantMap restriction=nh;
    restriction.insert("type",QStringLiteral("nh_speed"));
    restriction.insert("along",350.0);
    restriction.insert("speed_mph",50);
    restriction.insert("compliance",QStringLiteral("mandatory"));
    restriction.insert("directionCompatible",true);
    restriction.insert("references",QVariantList{QVariant(QVariantMap{
        {"road","M1"},{"direction","northBound"}})});
    auto correlated=[&](const QVariantMap &other) {
        const auto result=TrafficIncidents::deduplicateJourneyReports(QVariantList{other,signal});
        return result.last().toMap().value("corroboratingRestrictions").toList().size();
    };
    QCOMPARE(TrafficIncidents::deduplicateJourneyReports(QVariantList{restriction,signal}).size(),2);
    QCOMPARE(correlated(restriction),1);
    variant=restriction;
    variant.insert("speed_mph",40);
    QCOMPARE(correlated(variant),0);
    variant=restriction;
    variant.insert("compliance",QStringLiteral("advisory"));
    QCOMPARE(correlated(variant),0);
    variant=restriction;
    variant.insert("planned",true);
    QCOMPARE(correlated(variant),0);
    variant=restriction;
    variant.insert("endTime",now.addSecs(-1).toString(Qt::ISODate));
    QCOMPARE(correlated(variant),0);
    variant=restriction;
    variant.insert("references",QVariantList{QVariant(QVariantMap{
        {"road","M1"},{"direction","southBound"}})});
    QCOMPARE(correlated(variant),0);
}

void TstDriver::nhJourneyCacheProgress()
{
    Navigator nav(nullptr, nullptr);
    nav.m_mode = QStringLiteral("car");
    nav.m_state = QStringLiteral("guiding");
    nav.m_totalLength = 10000;
    nav.m_remainingDistance = 9900;
    nav.m_traveled = 100;
    const QVariantMap report{{"id", "nh:one"}, {"type", "nh_speed"},
        {"along", 500.0}, {"approximate", true}, {"navigation_eligible", false}};
    nav.m_journeyReports = QVariantList{report};
    auto visible = nav.journeyBarIncidents();
    QCOMPARE(visible.size(), 1);
    QCOMPARE(visible.first().toMap().value("distance").toDouble(), 400.0);
    QVERIFY(visible.first().toMap().value("approximate").toBool());
    QVERIFY(!visible.first().toMap().value("navigation_eligible").toBool());
    nav.m_traveled = 200;
    nav.m_remainingDistance = 9800;
    QCOMPARE(nav.journeyBarIncidents().first().toMap().value("distance").toDouble(), 300.0);
    QCOMPARE(nav.m_journeyReports.first().toMap(), report);
    nav.m_offRoute = true;
    QVERIFY(nav.journeyBarIncidents().isEmpty());
    nav.m_offRoute = false;
    nav.m_rerouting = true;
    QVERIFY(nav.journeyBarIncidents().isEmpty());
    nav.m_rerouting = false;
    nav.m_traveled = 501;
    QVERIFY(nav.journeyBarIncidents().isEmpty());
    const auto itinerary = makeItinerary(QStringLiteral("car"),
        {onTestRoute(0), onTestRoute(1000)},
        {makeAction(QStringLiteral("depart"), QString(), QString(), 60, 0),
         makeAction(QStringLiteral("arrive"), QString(), QString(), 0, 1)});
    nav.m_rerouting = true;
    nav.applyRerouteResult(true, QVariantList{itinerary});
    QVERIFY(nav.m_journeyReports.isEmpty());
    QVERIFY(nav.journeyBarIncidents().isEmpty());
}


void TstDriver::streetWorksParser()
{
    const auto now=QDateTime::currentDateTimeUtc();
    const auto stamp=now.toString(Qt::ISODate);
    const auto makeFeature=[](const QString &id,const QString &state,const QString &kind,const QJsonValue &xy) {
        return QJsonObject{
            {"type","Feature"},{"id",id},
            {"geometry",QJsonObject{{"type",kind},{"coordinates",xy}}},
            {"properties",QJsonObject{{"source","street_manager"},{"navigation_eligible",false},
                {"restriction_status",state},{"priority",3},{"carriageway_affected",true},
                {"traffic_management","road_closure"},{"street_name","Test Road"},
                {"dates",QJsonObject{{"end_date","2026-12-31T00:00:00Z"}}}}}
        };
    };
    const auto active=makeFeature("PERMIT:1","reported_in_progress","LineString",
        QJsonArray{QJsonArray{-2.0,53.003},QJsonArray{-2.0,53.009}});
    const auto planned=makeFeature("PERMIT:2","planned_today","Point",QJsonArray{-2.0,53.005});
    const auto area=makeFeature("ACTIVITY:1","scheduled_today","Polygon",
        QJsonArray{QJsonArray{QJsonArray{-2.0,53.0},QJsonArray{-2.001,53.0},
            QJsonArray{-2.001,53.001},QJsonArray{-2.0,53.0}}});
    const auto invalid=makeFeature("PERMIT:3","reported_in_progress","Point",QJsonArray{180,99});
    const QJsonArray features{active,planned,area,invalid,active};
    QJsonObject doc{{"type","FeatureCollection"},{"source","street_manager"},
        {"country","GB"},{"coverage","England"},{"navigation_eligible",false},
        {"truncated",false},{"generated_at",stamp},{"count",features.size()},
        {"freshness",QJsonObject{{"mode","live_receiving"},{"last_processed_notification",stamp}}},
        {"features",features}};
    QVariantList items;
    QDateTime expiry;
    auto parse=[&](){return TrafficIncidents::parseStreetWorks(doc,(now.toMSecsSinceEpoch()/1000),items,expiry);};
    QVERIFY(parse());
    QCOMPARE(items.size(),3);
    QCOMPARE(items[0].toMap().value("type").toString(),QStringLiteral("sm_roadworks"));
    QVERIFY(!items[0].toMap().value("planned").toBool());
    QVERIFY(items[1].toMap().value("planned").toBool());
    QCOMPARE(items[2].toMap().value("geometry").toMap().value("type").toString(),QStringLiteral("Polygon"));
    QCOMPARE((expiry.toMSecsSinceEpoch()/1000),(now.toMSecsSinceEpoch()/1000)+120);
    for(const auto &v:items) {
        QVERIFY(v.toMap().value("approximate").toBool());
        QVERIFY(!v.toMap().value("navigation_eligible").toBool());
        QVERIFY(!v.toMap().value("directionVerified").toBool());
    }
    doc.insert("truncated",true);
    QVERIFY(!parse()); QVERIFY(items.isEmpty()); QVERIFY(!expiry.isValid());
    doc.insert("truncated",false);
    doc.insert("generated_at",now.addSecs(-121).toString(Qt::ISODate));
    QVERIFY(!parse());
    doc.insert("generated_at",stamp);
    doc.insert("freshness",QJsonObject{{"mode","live_receiving"},{"last_processed_notification",now.addSecs(-1801).toString(Qt::ISODate)}});
    QVERIFY(!parse());
    doc.insert("freshness",QJsonObject{{"mode","live_receiving"},{"last_processed_notification",stamp}});
    doc.insert("count",999);
    QVERIFY(!parse());
}

void TstDriver::streetWorksRouteMatching()
{
    const TrafficIncidents::Coordinates route{{53.0,-2.0},{53.01,-2.0},{53.02,-2.0}};
    const QVector<qreal> distances{0,1112,2224};
    const auto now=QDateTime::currentDateTimeUtc();
    QVariantMap item{{"id","streetmanager:test"},{"source","street_manager"},{"type","sm_roadworks"},
        {"carriageway_affected",true},{"endTime",now.addSecs(60).toString(Qt::ISODate)}};
    auto line=[](double x1,double y1,double x2,double y2){
        return QVariantMap{{"type","LineString"},{"coordinates",QVariantList{
            QVariant(QVariantList{x1,y1}),QVariant(QVariantList{x2,y2})}}};
    };
    item.insert("geometry",line(-2,53.003,-2,53.009));
    auto match=[&](const QVariantMap &m,qreal progress=0){
        return TrafficIncidents::matchStreetWorks(QVariantList{m},route,distances,progress);
    };
    const auto matched=match(item);
    QCOMPARE(matched.size(),1);
    QVERIFY(matched.first().toMap().value("along").toDouble()>330);
    QVERIFY(matched.first().toMap().value("along").toDouble()<340);
    QVERIFY(!matched.first().toMap().value("navigation_eligible").toBool());
    QVERIFY(match(item,1200).isEmpty());
    auto other=item;
    other.insert("geometry",line(-2.001,53.005,-1.999,53.005));
    QVERIFY(match(other).isEmpty());
    other.insert("geometry",line(-2.0005,53.003,-2.0005,53.009));
    QVERIFY(match(other).isEmpty());
    other=item; other.insert("carriageway_affected",false);
    QVERIFY(match(other).isEmpty());
    other=item; other.insert("status_conflict",true);
    QVERIFY(match(other).isEmpty());
    other=item; other.insert("endTime",now.addSecs(-1).toString(Qt::ISODate));
    QVERIFY(match(other).isEmpty());
    other=item; other.insert("geometry",QVariantMap{{"type","Point"},{"coordinates",QVariantList{-2,53.005}}});
    QVERIFY(match(other).isEmpty());
    other=item; other.insert("geometry",line(-2,53.009,-2,53.003));
    QCOMPARE(match(other).size(),1);
    QVERIFY(!TrafficIncidents::streetWorksBbox(route,distances,0).isEmpty());
    QVERIFY(TrafficIncidents::streetWorksBbox({{0,0},{0,1}},QVector<qreal>{0,1000},0).isEmpty());
}


void TstDriver::streetWorksClosureOverlap()
{
    const auto now=QDateTime::currentDateTimeUtc();
    const QVariantList line{QVariant(QVariantList{-2.0,53.003}),
                            QVariant(QVariantList{-2.0,53.009})};
    const QVariantMap work{
        {"id","streetmanager:PERMIT:1"},{"type","sm_roadworks"},{"source","street_manager"},
        {"restriction_status","reported_in_progress"},{"carriageway_affected",true},
        {"traffic_management","road_closure"},{"traffic_management_basis","reported_current"},
        {"planned",false},{"approximate",true},{"navigation_eligible",false},
        {"along",350.0},{"endTime",now.addSecs(90).toString(Qt::ISODate)},
        {"dates",QVariantMap{{"actual_start",now.addSecs(-600).toString(Qt::ISODate)}}},
        {"geometry",QVariantMap{{"type","LineString"},{"coordinates",line}}}
    };
    const QVariantMap nh{
        {"id","nh:closure:1"},{"source","national-highways-rest"},{"type","nh_closure"},
        {"planned",false},{"along",355.0},{"startTime",now.addSecs(-900).toString(Qt::ISODate)},
        {"endTime",now.addSecs(120).toString(Qt::ISODate)},
        {"geometry",QVariantMap{{"type","LineString"},{"coordinates",line}}}
    };
    auto check=[&](const QVariantMap &w,const QVariantMap &n,int expected) {
        const auto result=TrafficIncidents::deduplicateJourneyReports(QVariantList{w,n});
        QCOMPARE(result.size(),2);
        QCOMPARE(result.first().toMap().value("id").toString(),w.value("id").toString());
        QCOMPARE(result.first().toMap().value("possibleClosureOverlaps").toList().size(),expected);
        QVERIFY(!result.first().toMap().value("navigation_eligible").toBool());
        QCOMPARE(result.last().toMap(),n);
    };
    check(work,nh,1);
    auto w=work; w.insert("planned",true); check(w,nh,0);
    w=work;w.insert("traffic_management_basis","planned");check(w,nh,0);
    w=work;w.insert("status_conflict",true);check(w,nh,0);
    w=work;w.insert("traffic_management","lane_closure");check(w,nh,0);
    w=work;w.remove("dates");check(w,nh,0);
    auto n=nh;n.insert("planned",true);check(work,n,0);
    n=nh;n.insert("startTime",now.addSecs(-5000).toString(Qt::ISODate));check(work,n,0);
    n=nh;n.insert("endTime",now.addSecs(-1).toString(Qt::ISODate));check(work,n,0);
    n=nh;n.insert("along",500.0);check(work,n,0);
    n=nh;n.insert("geometry",QVariantMap{{"type","LineString"},{"coordinates",QVariantList{line.last(),line.first()}}});check(work,n,1);
    n=nh;n.insert("geometry",QVariantMap{{"type","LineString"},{"coordinates",QVariantList{
        QVariant(QVariantList{-2.001,53.003}),QVariant(QVariantList{-2.001,53.009})}}});check(work,n,0);
    n=nh;n.insert("source","open");n.insert("type","closure");n.insert("country","GB");
    n.insert("redistribution_allowed",false);check(work,n,1);
    n.insert("country","FR");check(work,n,0);
}

void TstDriver::charging_requestFilters()
{
    const QUrl url=ChargingStations::requestUrl(53.9,-2.0,150,QVariantList{25},42);
    QCOMPARE(url.scheme(),QStringLiteral("https"));
    const QUrlQuery q(url);
    QCOMPARE(q.queryItemValue("opendata"),QStringLiteral("true"));
    QCOMPARE(q.queryItemValue("connectiontypeid"),QStringLiteral("25,1036"));
    QCOMPARE(q.queryItemValue("operatorid"),QStringLiteral("42"));
    QCOMPARE(q.queryItemValue("distance").toDouble(),100.0);
    QVERIFY(!q.hasQueryItem("key"));
    QVERIFY(ChargingStations::requestUrl(100,-2,25,{},0).isEmpty());
}

void TstDriver::charging_parseCompatibilityAndLicence()
{
    const QJsonObject provider{{"Title","Test data contributor"},{"License","CC BY 4.0"},{"IsOpenDataLicensed",true}};
    const QJsonObject address{{"Title","Test charger"},{"Latitude",53.9},{"Longitude",-2.0}};
    const QJsonArray connections{
        QJsonObject{{"ConnectionTypeID",2},{"PowerKW",50}},
        QJsonObject{{"ConnectionTypeID",1036},{"PowerKW",22}},
        QJsonObject{{"ConnectionTypeID",33},{"PowerKW",150}}
    };
    const QJsonObject valid{{"ID",1},{"OperatorID",42},{"DataProvider",provider},{"AddressInfo",address},{"Connections",connections}};
    auto restricted=valid;
    restricted["ID"]=2;
    restricted["DataProvider"]=QJsonObject{{"Title","Restricted"},{"License","Restricted"},{"IsOpenDataLicensed",false}};
    auto missing=valid; missing["ID"]=3; missing.remove("AddressInfo");
    const QJsonArray items{valid,valid,restricted,missing};
    auto results=ChargingStations::parse(items,QVariantList{25},20,42);
    QCOMPARE(results.size(),1);
    QCOMPARE(results.first().toMap().value("maxPowerKw").toDouble(),22.0);
    QCOMPARE(results.first().toMap().value("operatorId").toInt(),42);
    QVERIFY(ChargingStations::parse(items,QVariantList{25},50,0).isEmpty());
    QVERIFY(ChargingStations::parse(items,QVariantList{2},100,0).isEmpty());
    QVERIFY(ChargingStations::parse(items,{},0,99).isEmpty());
    QCOMPARE(ChargingStations::parse(items,QVariantList{33},100,0).size(),1);
}

void TstDriver::charging_routeMatching()
{
    const QVariantList route{QVariant::fromValue(QGeoCoordinate(53.9,-2.0)),
        QVariant::fromValue(QGeoCoordinate(53.9,-1.9)),
        QVariant::fromValue(QGeoCoordinate(54.0,-1.9))};
    const QVariantMap early{{"ocmId",1},{"lat",53.901},{"lng",-1.98}};
    const QVariantMap late{{"ocmId",2},{"lat",53.98},{"lng",-1.899}};
    const QVariantMap off{{"ocmId",3},{"lat",54.1},{"lng",-2.0}};
    const QVariantMap missing{{"ocmId",4}};
    const auto matches=ChargingStations::matchRoute(QVariantList{late,early,off,early,missing},route,1.0);
    QCOMPARE(matches.size(),2);
    QCOMPARE(matches.first().toMap().value("ocmId").toInt(),1);
    QCOMPARE(matches.last().toMap().value("ocmId").toInt(),2);
    QVERIFY(matches.first().toMap().value("distanceFromRoute").toDouble()<200);
    QVERIFY(matches.last().toMap().value("distanceAlongRoute").toDouble()>matches.first().toMap().value("distanceAlongRoute").toDouble());
    QVERIFY(ChargingStations::matchRoute(QVariantList{early},{},1.0).isEmpty());
}

void TstDriver::charging_invalidSearch()
{
    ChargingStations stations;
    stations.search(QString(),53.9,-2,25,{},0,0);
    QVERIFY(!stations.busy());
    QVERIFY(!stations.error().isEmpty());
    QVERIFY(stations.stations().isEmpty());
    stations.clear();
    QVERIFY(stations.error().isEmpty());
    stations.searchRoute(QStringLiteral("test"),{},5,{},0);
    QVERIFY(!stations.busy());
    QVERIFY(!stations.error().isEmpty());
}

void TstDriver::charging_detourComparison()
{
    const QDateTime departure=QDateTime::fromString("2026-12-13T12:00:00Z",Qt::ISODate);
    const QVariantMap base{{"length",10000},{"duration",600}};
    const QVariantMap longer{{"length",12400},{"duration",960}};
    const auto result=ChargingDetour::compareRoutes(base,longer,departure);
    QCOMPARE(result.value("extraMetres").toDouble(),2400.0);
    QCOMPARE(result.value("extraSeconds").toInt(),360);
    QCOMPARE(QDateTime::fromString(result.value("arrivalTime").toString(),Qt::ISODate),departure.addSecs(960));
    QCOMPARE(ChargingDetour::compareRoutes(longer,base,departure).value("extraSeconds").toInt(),-360);
    QVERIFY(ChargingDetour::compareRoutes({},longer,departure).isEmpty());
}

void TstDriver::charging_detourValidation()
{
    AppSettings settings;
    HereClient client;
    client.setFixtureDir(QStringLiteral(FIXTURE_DIR));
    ChargingDetour detour(&settings,&client);
    const QVariantMap a{{"lat",53.9},{"lng",-2.0}}, b{{"lat",54.0},{"lng",-2.0}};
    detour.preview(a,b,{},a,"HERE",{});
    QVERIFY(!detour.busy());
    QVERIFY(!detour.error().isEmpty());
    QVERIFY(detour.result().isEmpty());
    detour.clear();
    QVERIFY(detour.error().isEmpty());
}

// Synthetic MOTIS-shaped fixtures: no live API calls or credentials.
void TstDriver::transitous_tripContracts()
{
    const QString id = "20261213_19:37_gb-national-rail_Y46514_20261213_20270509";
    const QJsonObject from{{"name","Skipton"},{"stopId","gb-national-rail_9100SKPT1"},
        {"lat",53.958687},{"lon",-2.025872},{"tz","Europe/London"},
        {"departure","2026-12-13T19:37:00Z"},{"scheduledDeparture","2026-12-13T19:37:00Z"},
        {"track","1"},{"pickupType","NORMAL"},{"dropoffType","NOT_ALLOWED"},{"departureTimestampReason","NO_RT_DATA"}};
    QJsonObject intermediate{{"name","Cononley"},{"stopId","gb-national-rail_9100CONONLY1"},
        {"parentId","gb-national-rail_910GCONONLY"},{"lat",53.917572},{"lon",-2.0120676},{"tz","Europe/London"},
        {"arrival","2026-12-13T19:42:00Z"},{"departure","2026-12-13T19:42:00Z"},
        {"scheduledArrival","2026-12-13T19:42:00Z"},{"scheduledDeparture","2026-12-13T19:42:00Z"},
        {"track","1"},{"pickupType","NORMAL"},{"dropoffType","NORMAL"},
        {"arrivalTimestampReason","NO_RT_DATA"},{"departureTimestampReason","NO_RT_DATA"}};
    const QJsonObject to{{"name","Bradford Forster Square"},{"stopId","gb-national-rail_9100BRADFS1"},
        {"lat",53.796925},{"lon",-1.752961},{"tz","Europe/London"},
        {"arrival","2026-12-13T20:15:00Z"},{"scheduledArrival","2026-12-13T20:15:00Z"},
        {"track","1"},{"pickupType","NOT_ALLOWED"},{"dropoffType","NORMAL"},{"arrivalTimestampReason","NO_RT_DATA"}};
    // Reduced live-response fixture; geometry is synthetic, encoded at precision 6.
    QJsonObject leg{{"tripId",id},{"mode","REGIONAL_RAIL"},{"agencyName","Northern"},
        {"from",from},{"to",to},{"intermediateStops",QJsonArray{intermediate}},
        {"realTime",false},{"routeColor","0f0d78"},
        {"legGeometry",QJsonObject{{"points","}`k|eB~wszBthoAw}YlsjFeayN"},{"precision",6}}}};
    auto parse = [&leg,&id]() {
        return ItineraryParser::parseTransitousTrip(QJsonObject{{"legs",QJsonArray{leg}}},id);
    };
    auto result = parse();
    QCOMPARE(result.value("wheelchairAccess").toString(),QStringLiteral("unknown"));
    QCOMPARE(result.value("bicycleCarriage").toString(),QStringLiteral("unknown"));
    QCOMPARE(result.value("reservationStatus").toString(),QStringLiteral("unknown"));
    leg["wheelchairAccessible"]="NOT_ACCESSIBLE";
    leg["bikesAllowed"]=false;
    leg["reservation"]="NONE";
    result=parse();
    QCOMPARE(result.value("wheelchairAccess").toString(),QStringLiteral("notAccessible"));
    QCOMPARE(result.value("bicycleCarriage").toString(),QStringLiteral("notAllowed"));
    QCOMPARE(result.value("reservationStatus").toString(),QStringLiteral("none"));
    leg["wheelchairAccessible"]="ACCESSIBLE";
    leg["bikesAllowed"]=true;
    leg["reservation"]="REQUIRED";
    result=parse();
    QCOMPARE(result.value("wheelchairAccess").toString(),QStringLiteral("accessible"));
    QCOMPARE(result.value("bicycleCarriage").toString(),QStringLiteral("allowed"));
    QCOMPARE(result.value("reservationStatus").toString(),QStringLiteral("required"));
    QCOMPARE(result.value("origin").toString(),QStringLiteral("Skipton"));
    QCOMPARE(result.value("destination").toString(),QStringLiteral("Bradford Forster Square"));
    auto stops = result.value("stops").toList();
    QCOMPARE(stops.size(),3);
    QVERIFY(stops.first().toMap().value("arrivalText").toString().isEmpty());
    QVERIFY(!stops.first().toMap().value("dropoffAllowed").toBool());
    auto middle = stops.at(1).toMap();
    QCOMPARE(middle.value("departureScheduled").toString(),QStringLiteral("19:42"));
    QVERIFY(!middle.value("departureLive").toBool());
    QVERIFY(middle.value("departureExpected").toString().isEmpty());
    QCOMPARE(middle.value("platform").toString(),QStringLiteral("1"));
    QVERIFY(qAbs(middle.value("lat").toDouble()-53.917572)<0.000001);
    QVERIFY(stops.last().toMap().value("departureText").toString().isEmpty());
    QVERIFY(!stops.last().toMap().value("pickupAllowed").toBool());
    auto segments = result.value("segments").toList();
    QCOMPARE(segments.size(),1);
    auto coords = segments.first().toMap().value("coordinates").toList();
    QCOMPARE(coords.size(),3);
    QVERIFY(qAbs(coords.at(1).value<QGeoCoordinate>().latitude()-53.917572)<0.000001);
    leg["realTime"]=true;
    intermediate["departure"]="2026-12-13T19:46:00Z";
    intermediate["departureTimestampReason"]="REALTIME";
    leg["intermediateStops"]=QJsonArray{intermediate};
    middle=parse().value("stops").toList().at(1).toMap();
    QVERIFY(middle.value("departureLive").toBool());
    QCOMPARE(middle.value("departureExpected").toString(),QStringLiteral("19:46"));
    intermediate["cancelled"]=true;
    leg["intermediateStops"]=QJsonArray{intermediate};
    QVERIFY(parse().value("stops").toList().at(1).toMap().value("cancelled").toBool());
    QVERIFY(ItineraryParser::parseTransitousTrip(QJsonObject{{"legs",QJsonArray{leg}}},"wrong-trip").isEmpty());
    const auto url=TransitousClient::tripUrl(id);
    QCOMPARE(url.path(),QStringLiteral("/api/v6/trip"));
    QCOMPARE(QUrlQuery(url).queryItemValue("tripId"),id);
    QVERIFY(TransitousClient::tripUrl("").isEmpty());
}

void TstDriver::transitous_boardContracts()
{
    QJsonObject place{{"name","Cononley"},{"stopId","platform-2"},{"parentId","station"},
        {"tz","Europe/London"},{"arrival","2026-12-13T18:50:00Z"},
        {"departure","2026-12-13T18:51:00Z"},{"scheduledArrival","2026-12-13T18:50:00Z"},
        {"scheduledDeparture","2026-12-13T18:51:00Z"},{"track","2"},{"scheduledTrack","2"},
        {"arrivalTimestampReason","NO_RT_DATA"},{"departureTimestampReason","NO_RT_DATA"},
        {"pickupType","NORMAL"},{"dropoffType","NORMAL"}};
    QJsonObject event{{"place",place},{"mode","REGIONAL_RAIL"},{"realTime",false},
        {"headsign","Skipton"},{"tripFrom",QJsonObject{{"name","Leeds"}}},
        {"agencyName","Northern"},{"displayName","NT595800"},{"tripId","trip"}};
    auto parse = [&event](bool arrivals) {
        return ItineraryParser::parseTransitousBoard(QJsonObject{{"stopTimes",QJsonArray{event}}},arrivals);
    };
    auto rows = parse(false);
    QCOMPARE(rows.size(),1);
    auto row = rows.first().toMap();
    QCOMPARE(row.value("status").toString(),QStringLiteral("scheduled"));
    QCOMPARE(row.value("scheduledText").toString(),QStringLiteral("18:51"));
    QCOMPARE(row.value("platform").toString(),QStringLiteral("2"));
    QCOMPARE(row.value("headsign").toString(),QStringLiteral("Skipton"));
    QVERIFY(row.value("lineName").toString().isEmpty());
    QCOMPARE(parse(true).first().toMap().value("headsign").toString(),QStringLiteral("Leeds"));
    event["realTime"]=true;
    QCOMPARE(parse(false).first().toMap().value("status").toString(),QStringLiteral("scheduled"));
    place["departureTimestampReason"]="REALTIME";
    place["departure"]="2026-12-13T18:55:00Z";
    event["place"]=place;
    QCOMPARE(parse(false).first().toMap().value("status").toString(),QStringLiteral("delayed"));
    QCOMPARE(parse(false).first().toMap().value("delaySeconds").toLongLong(),qint64(240));
    event["cancelled"]=true;
    QCOMPARE(parse(false).first().toMap().value("status").toString(),QStringLiteral("cancelled"));
    event["cancelled"]=false;
    event["pickupDropoffType"]="NOT_ALLOWED";
    QVERIFY(parse(false).isEmpty());
    const auto stops = ItineraryParser::parseTransitousStops(QJsonObject{{"stops",QJsonArray{
        QJsonObject{{"type","STOP"},{"id","station"},{"name","Cononley"},{"lat",53.917572},{"lon",-2.0120676},{"modes",QJsonArray{"REGIONAL_RAIL"}}},
        QJsonObject{{"stopId","bus-stop"},{"name","Victoria Terrace"},{"lat",53.9319496},{"lon",-1.9974199},{"modes",QJsonArray{"BUS"}}}
    }}});
    QCOMPARE(stops.size(),2);
    QCOMPARE(stops.first().toMap().value("stopId").toString(),QStringLiteral("station"));
    QCOMPARE(stops.last().toMap().value("stopId").toString(),QStringLiteral("bus-stop"));
    QCOMPARE(QUrlQuery(TransitousClient::boardUrl("station",true)).queryItemValue("arriveBy"),QStringLiteral("true"));
    QVERIFY(TransitousClient::stopsUrl(QGeoCoordinate(0,0),QGeoCoordinate(1,1)).isEmpty());
    QVERIFY(TransitousClient::stopSearchUrl("a").isEmpty());
}

void TstDriver::transitous_requestContracts()
{
    const QGeoCoordinate a(53.9, -2.0), b(53.91, -2.01);
    const QUrlQuery plan(TransitousClient::planUrl(a,b));
    QCOMPARE(plan.allQueryItemValues("detailedLegs").size(),1);
    QCOMPARE(plan.allQueryItemValues("detailedTransfers").size(),1);
    QCOMPARE(plan.queryItemValue("joinInterlinedLegs"),QStringLiteral("false"));
    QCOMPARE(plan.queryItemValue("useRoutedTransfers"),QStringLiteral("true"));
    QVERIFY(!plan.hasQueryItem("transitModes"));
    const auto future=QDateTime::fromString("2026-12-14T09:00:00+01:00",Qt::ISODate);
    const QUrlQuery filtered(TransitousClient::planUrl(a,b,future,true,QStringList{"RAIL","BUS","RAIL"}));
    QCOMPARE(filtered.queryItemValue("transitModes"),QStringLiteral("RAIL,BUS"));
    QCOMPARE(filtered.queryItemValue("time"),QStringLiteral("2026-12-14T08:00:00Z"));
    QCOMPARE(filtered.queryItemValue("arriveBy"),QStringLiteral("true"));
    QVERIFY(TransitousClient::planUrl(a,b,QDateTime(),true).isEmpty());
    QVERIFY(TransitousClient::planUrl(a,b,future,false,QStringList{"INVALID"}).isEmpty());
    const QString cursor="opaque-cursor-123";
    const QUrlQuery page(TransitousClient::boardUrl("station",false,5,cursor));
    QCOMPARE(page.queryItemValue("pageCursor"),cursor);
    QCOMPARE(page.queryItemValue("n"),QStringLiteral("5"));
    QVERIFY(!page.hasQueryItem("direction"));
    QCOMPARE(QUrlQuery(TransitousClient::boardUrl("station")).queryItemValue("direction"),QStringLiteral("LATER"));
    QVERIFY(TransitousClient::boardUrl("station",false,20,QString(8193,'x')).isEmpty());
    const QUrlQuery journeyPage(TransitousClient::planUrl(a,b,future,true,QStringList{"RAIL","SUBURBAN"},cursor));
    QCOMPARE(journeyPage.queryItemValue("pageCursor"),cursor);
    QCOMPARE(journeyPage.queryItemValue("transitModes"),QStringLiteral("RAIL,SUBURBAN"));
    QCOMPARE(journeyPage.queryItemValue("arriveBy"),QStringLiteral("true"));
    QVERIFY(TransitousClient::planUrl(a,b,future,false,QStringList(),QString(8193,'x')).isEmpty());
    const QUrlQuery walk(TransitousClient::walkUrl(a,b));
    QCOMPARE(walk.queryItemValue("directModes"),QStringLiteral("WALK"));
    const QUrl refresh = TransitousClient::refreshUrl("id-123");
    QCOMPARE(refresh.path(),QStringLiteral("/api/v6/refresh-itinerary"));
    QCOMPARE(QUrlQuery(refresh).queryItemValue("itineraryId"),QStringLiteral("id-123"));
    QCOMPARE(QUrlQuery(refresh).queryItemValue("joinInterlinedLegs"),QStringLiteral("false"));
    QVERIFY(TransitousClient::refreshUrl(QString()).isEmpty());
}

void TstDriver::transitous_parserContracts()
{
    const QJsonObject from{{"name","A"},{"lat",0.0},{"lon",0.0},{"stopId","a"}};
    const QJsonObject to{{"name","B"},{"lat",0.001},{"lon",0.0},{"stopId","b"}};
    // Polyline6: (0,0) then (0.001,0).
    const QJsonObject geometry{{"points","??o}@?"},{"precision",6}};
    QJsonObject leg{{"mode","WALK"},{"from",from},{"to",to},
        {"startTime","2026-12-13T12:00:00Z"},{"endTime","2026-12-13T12:02:00Z"},
        {"legGeometry",geometry},{"distance",111},
        {"steps",QJsonArray{QJsonObject{{"relativeDirection","DEPART"},{"distance",111},{"polyline",geometry}}}}};
    QJsonObject journey{{"id","example"},{"legs",QJsonArray{leg}}};
    QJsonObject response{{"direct",QJsonArray{journey}},{"itineraries",QJsonArray{journey}}};
    QVERIFY(ItineraryParser::parseTransitous(response).isEmpty());
    const auto direct = ItineraryParser::parseTransitousWalking(response);
    QCOMPARE(direct.size(),1);
    const auto walking = direct.first().toMap();
    QCOMPARE(walking.value("mode").toString(),QStringLiteral("pedestrian"));
    QVERIFY(walking.value("geometryComplete").toBool());
    QVERIFY(walking.value("walkingInstructionsComplete").toBool());
    QCOMPARE(walking.value("actions").toList().size(),2);
    // Live MOTIS walks may start with CONTINUE rather than DEPART.
    leg["steps"] = QJsonArray{QJsonObject{{"relativeDirection","CONTINUE"},{"distance",111},{"polyline",geometry}}};
    journey["legs"] = QJsonArray{leg};
    response["direct"] = QJsonArray{journey};
    const auto continued = ItineraryParser::parseTransitousWalking(response);
    QCOMPARE(continued.size(),1);
    QVERIFY(continued.first().toMap().value("walkingInstructionsComplete").toBool());
    QCOMPARE(continued.first().toMap().value("actions").toList().first().toMap().value("action").toString(),QStringLiteral("depart"));

    leg["mode"]="BUS";
    leg["tripId"]="trip-1";
    journey["legs"]=QJsonArray{leg};
    response["itineraries"]=QJsonArray{journey};
    const auto transit=ItineraryParser::parseTransitous(response);
    QCOMPARE(transit.size(),1);
    QCOMPARE(transit.first().toMap().value("itineraryId").toString(),QStringLiteral("example"));
    QVERIFY(ItineraryParser::transitousGuidanceEligible(transit.first().toMap()));
    auto incomplete = transit.first().toMap();
    incomplete.remove("itineraryId");
    QVERIFY(!ItineraryParser::transitousGuidanceEligible(incomplete));
    incomplete = transit.first().toMap();
    incomplete["geometryComplete"] = false;
    QVERIFY(!ItineraryParser::transitousGuidanceEligible(incomplete));
    leg["cancelled"]=true;
    journey["legs"]=QJsonArray{leg};
    response["itineraries"]=QJsonArray{journey};
    QVERIFY(ItineraryParser::parseTransitous(response).isEmpty());
}
