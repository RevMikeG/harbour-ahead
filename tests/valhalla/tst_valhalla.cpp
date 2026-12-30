#include <QtTest>
#include <QGeoCoordinate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrlQuery>
#include "HereUrls.h"
#include "NavGeo.h"
#include "RouteProgress.h"
#include "ItineraryParser.h"
#include "LocalMapStyle.h"
#include "LocalMapPoi.h"
#include "LocalPlaceSearch.h"
#include "RoutePoiSearch.h"
#include "OfflineMapStatus.h"
#include "LocalRouteTransport.h"
#include "LocalHttpTransport.h"

namespace {
const QJsonArray a{-2.0, 53.0};
const QJsonArray b{-2.0, 53.001};
const QJsonArray c{-1.999, 53.001};
const QJsonArray d{-1.998, 53.001};

QJsonObject step(const QString &type, const QJsonArray &from, const QJsonArray &to)
{
    return {{"maneuver", QJsonObject{{"type", type}, {"modifier", "right"},
            {"location", from}, {"instruction", "Test instruction"}}},
            {"driving_side", "left"}, {"distance", type == "arrive" ? 0 : 100},
            {"duration", type == "arrive" ? 0 : 10},
            {"geometry", QJsonObject{{"type", "LineString"},
                                    {"coordinates", QJsonArray{from, to}}}}};
}

QJsonObject turn(bool active = true, bool anchored = true, bool consistent = true)
{
    auto s = step("turn", b, c);
    const QJsonArray lanes{
        QJsonObject{{"valid", false}, {"active", false}, {"indications", QJsonArray{"straight"}}},
        QJsonObject{{"valid", true}, {"active", active}, {"indications", QJsonArray{"straight", "right"}},
                    {"valid_indication", consistent ? "right" : "left"}}
    };
    s["intersections"] = QJsonArray{QJsonObject{{"location", anchored ? b : a}, {"lanes", lanes}}};
    return s;
}

QJsonObject leg(const QJsonArray &steps)
{
    return {{"steps", steps}};
}

QJsonObject response(const QJsonArray &legs)
{
    return {{"code", "Ok"}, {"routes", QJsonArray{
        QJsonObject{{"distance", 300}, {"duration", 30}, {"legs", legs}}}}};
}

QVariantMap parsed(const QJsonObject &turnStep)
{
    const auto result = ItineraryParser::parseValhallaDriving(
        response(QJsonArray{leg(QJsonArray{step("depart", a, b), turnStep, step("arrive", c, c)})}));
    return result.isEmpty() ? QVariantMap() : result.first().toMap();
}
}

namespace {
QByteArray pv(quint64 n)
{
    QByteArray out;
    while (n >= 128) { out.append(char((n & 127) | 128)); n >>= 7; }
    out.append(char(n));
    return out;
}
QByteArray pb(unsigned field, const QByteArray &value)
{
    return pv((field << 3) | 2) + pv(value.size()) + value;
}
QByteArray pi(unsigned field, quint64 n)
{
    return pv(field << 3) + pv(n);
}
QByteArray poiTile(const QByteArray &layerName, int rank, int type = 1)
{
    const QByteArray tags = pv(0)+pv(0)+pv(1)+pv(1)+pv(2)+pv(2);
    // MoveTo(1), delta 2048,2048 (zigzag encoded).
    const QByteArray geometry = pv(9)+pv(4096)+pv(4096);
    const QByteArray feature = pb(2,tags)+pi(3,type)+pb(4,geometry);
    const QByteArray layer = pb(1,layerName)+pb(2,feature)+pb(3,"name")+
        pb(3,"class")+pb(3,"rank")+pb(4,pb(1,"Test Cafe"))+
        pb(4,pb(1,"cafe"))+pb(4,pi(5,rank))+pi(5,4096)+pi(15,2);
    return pb(3,layer);
}
}

class ValhallaTests : public QObject {
    Q_OBJECT
private slots:
    void routeProgressSearch()
    {
        // Compare inclusive binary windows with the previous linear scan,
        // including shared endpoints, duplicate distances and route end.
        const QVector<qreal> shortRoute{0, 0, 10, 10, 20, 80, 80};
        const auto verify = [](const QVector<qreal> &route, double lo, double hi) {
            int low = 0, high = route.size()-2, point = 0;
            for (int i = 0; i < route.size()-1; ++i) {
                low = i;
                if (route[i+1] >= lo) break;
            }
            for (int i = route.size()-2; i >= 0; --i) {
                high = i;
                if (route[i] <= hi) break;
            }
            while (point+1 < route.size() && route[point+1] <= lo) ++point;
            const auto window = RouteProgress::segmentWindow(route, lo, hi);
            QCOMPARE(window.first, low);
            QCOMPARE(window.second, qMax(low, high));
            QCOMPARE(RouteProgress::pointAtProgress(route, lo), point);
        };
        for (double lo : {-1., 0., 0.5, 10., 19., 20., 80., 81.})
            for (double hi : {0., 10., 20., 80., 81.})
                if (hi >= lo) verify(shortRoute, lo, hi);
        verify(QVector<qreal>{0, 0}, 0, 600);
        QVector<qreal> longRoute;
        for (int i = 0; i < 100000; ++i)
            longRoute.append((i / 2) * 10.0);
        for (double at : {0., 100., 250000., 499900., 499990., 500000.})
            verify(longRoute, at, at+600);
        const auto empty = RouteProgress::segmentWindow(QVector<qreal>{}, 0, 600);
        QCOMPARE(empty.second, -1);
        QCOMPARE(RouteProgress::pointAtProgress(QVector<qreal>{}, 0), -1);
    }

    void offlineMapConnection()
    {
        QCOMPARE(OfflineMapStatus::activationUrl(), QUrl("http://127.0.0.1:8553/v1/activate"));
        QVERIFY(OfflineMapStatus::active(R"({"status":"active"})"));
        QVERIFY(!OfflineMapStatus::active(R"({"status":"inactive"})"));
        QVERIFY(!OfflineMapStatus::active("{}"));
        QVERIFY(!OfflineMapStatus::active("[]"));
        QVERIFY(!OfflineMapStatus::active("not json"));
        QVERIFY(!OfflineMapStatus::active(QByteArray(OfflineMapStatus::MaxBytes + 1, ' ')));
    }

    void localRoutingTransport()
    {
        const auto url = HereUrls::valhallaDriving({53.0, -2.0}, {53.1, -2.1}, {}, "en-GB");
        QVERIFY(LocalRouteTransport::trustedUrl(url));
        for (const auto &bad : {
                "https://127.0.0.1:8553/v2/route",
                "http://localhost:8553/v2/route",
                "http://127.0.0.1:8554/v2/route",
                "http://127.0.0.1:8553/v1/route",
                "http://127.0.0.1:8553/v2/route#fragment",
                "http://user:password@127.0.0.1:8553/v2/route",
                "https://example.invalid/v2/route"}) {
            QVERIFY(!LocalRouteTransport::trustedUrl(QUrl(QString::fromLatin1(bad))));
        }
        const auto req = LocalRouteTransport::request(url);
        QCOMPARE(req.url(), url);
        QCOMPARE(req.attribute(QNetworkRequest::CacheLoadControlAttribute).toInt(),
                 int(QNetworkRequest::AlwaysNetwork));
        QVERIFY(!req.attribute(QNetworkRequest::CacheSaveControlAttribute).toBool());
        QCOMPARE(req.attribute(QNetworkRequest::CookieLoadControlAttribute).toInt(),
                 int(QNetworkRequest::Manual));
        QCOMPARE(req.attribute(QNetworkRequest::CookieSaveControlAttribute).toInt(),
                 int(QNetworkRequest::Manual));
        QCOMPARE(req.attribute(QNetworkRequest::AuthenticationReuseAttribute).toInt(),
                 int(QNetworkRequest::Manual));
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
        QCOMPARE(req.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                 int(QNetworkRequest::ManualRedirectPolicy));
#else
        QCOMPARE(req.attribute(QNetworkRequest::FollowRedirectsAttribute), QVariant(false));
#endif
        QVERIFY(!req.hasRawHeader("Authorization"));
        QVERIFY(!req.hasRawHeader("Cookie"));

        QNetworkAccessManager manager;
        LocalHttpTransport::configure(manager);
        QCOMPARE(manager.proxy().type(), QNetworkProxy::NoProxy);

        QJsonObject result;
        QVERIFY(LocalRouteTransport::parseResponse(200, R"({"code":"Ok"})", result));
        QCOMPARE(result.value("code").toString(), QString("Ok"));
        for (int status : {0, 301, 302, 307, 401, 500}) {
            QVERIFY(!LocalRouteTransport::parseResponse(status, R"({"code":"Ok"})", result));
            QVERIFY(result.isEmpty());
        }
        QVERIFY(!LocalRouteTransport::parseResponse(200, "[]", result));
        QVERIFY(!LocalRouteTransport::parseResponse(200, "not JSON", result));
        QVERIFY(!LocalRouteTransport::parseResponse(200, QByteArray(), result));
        QVERIFY(!LocalRouteTransport::parseResponse(200,
            QByteArray(LocalRouteTransport::MaxResponseBytes + 1, ' '), result));
    }

    void routePoiSections()
    {
        const QGeoCoordinate start(53, -2);
        const auto middle = start.atDistanceAndAzimuth(30000, 0);
        const auto end = start.atDistanceAndAzimuth(80000, 0);
        const QVariantList route{QVariant::fromValue(start), QVariant::fromValue(middle),
                                 QVariant::fromValue(end)};
        const auto first = RoutePoiSearch::makeSection(route, 0);
        QVERIFY(qAbs(first.length-80000) < 2);
        QCOMPARE(first.start, 0.0);
        QCOMPARE(first.end, 48000.0);
        QVERIFY(qAbs(start.distanceTo(first.points.last().coordinate)-48000) < 2);
        const auto later = RoutePoiSearch::makeSection(route, first.end);
        QCOMPARE(later.start, first.end);
        QCOMPARE(later.end, later.length);
        QVERIFY(later.points.first().coordinate.distanceTo(first.points.last().coordinate) < 1);
        QVERIFY(RoutePoiSearch::makeSection(route, 90000).points.isEmpty());
        QVERIFY(RoutePoiSearch::makeSection(QVariantList{}, 0).points.isEmpty());
        QVERIFY(RoutePoiSearch::makeSection(QVariantList{QVariant::fromValue(start), QVariant()}, 0).points.isEmpty());

        const auto url = RoutePoiSearch::url("amenity_fuel");
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(url.port(), 8553);
        QCOMPARE(url.path(), QString("/v1/guide"));
        QCOMPARE(QUrlQuery(url).queryItemValue("radius"), QString("1500"));
        QCOMPARE(QUrlQuery(url).queryItemValue("limit"), QString("60"));
        QVERIFY(!QUrlQuery(url).hasQueryItem("lat"));
        QVERIFY(RoutePoiSearch::url("invalid").isEmpty());
        const auto body = QJsonDocument::fromJson(RoutePoiSearch::body(first)).object();
        QCOMPARE(body.value("route_lat").toArray().size(), first.points.size());
        QCOMPARE(body.value("route_lng").toArray().size(), first.points.size());
        QCOMPARE(body.value("route_lat").toArray().first().toDouble(), 53.0);

        auto place = [](const QGeoCoordinate &p) { return QVariantMap{{"lat",p.latitude()},{"lng",p.longitude()}}; };
        const auto near = middle.atDistanceAndAzimuth(500,90);
        const auto match = RoutePoiSearch::nearRoute(place(near), first);
        QVERIFY(!match.isEmpty());
        QVERIFY(qAbs(match.value("routeDistance").toDouble()-30000) < 10);
        QVERIFY(qAbs(match.value("offRouteDistance").toDouble()-500) < 10);
        QVERIFY(RoutePoiSearch::nearRoute(place(middle.atDistanceAndAzimuth(2000,90)),first).isEmpty());
        QVERIFY(RoutePoiSearch::nearRoute(place(near),later).isEmpty());
        QVERIFY(RoutePoiSearch::nearRoute(place(end),first).isEmpty());
    }

    void routePoiResponseLimit()
    {
        QJsonArray rows;
        for (int i=0; i<65; ++i)
            rows.append(QJsonObject{{"title", QString("Fuel %1").arg(i)},
                                   {"lat",53.0 + i*0.0001},{"lng",-2.0}});
        const QJsonObject input{{"results",rows}};
        bool valid = false;
        QCOMPARE(LocalPlaceSearch::parse(input,true,QGeoCoordinate(),&valid).size(), 20);
        QVERIFY(valid);
        QCOMPARE(LocalPlaceSearch::parse(input,true,QGeoCoordinate(),&valid,60).size(), 60);
        QVERIFY(valid);
    }

    void localAppearance()
    {
        const QByteArray input = R"({"version":8,"sources":{"osmscout":{"type":"vector"}},"layers":[
            {"id":"building","type":"fill","source":"osmscout","source-layer":"building","paint":{"fill-color":"#aaaaaa"}},
            {"id":"road","type":"line","source":"osmscout","source-layer":"transportation","paint":{"line-width":{"stops":[[10,2],[18,8]]},"line-color":"#ffffff"}},
            {"id":"rail","type":"line","source":"osmscout","source-layer":"transportation","paint":{"line-width":2}},
            {"id":"road-label","type":"symbol","source":"osmscout","source-layer":"transportation_name","layout":{"text-size":12}}
        ]})";
        auto layers = [&](bool roads, bool buildings) {
            return QJsonDocument::fromJson(LocalMapStyle::normalize(input,false,"normal",{},roads,buildings).toUtf8())
                .object().value("layers").toArray();
        };
        const auto original = layers(false,false);
        QCOMPARE(original.size(), 4);
        const auto changed = layers(true,true);
        QCOMPARE(changed.size(), 5);
        const auto extrusion = changed.at(1).toObject();
        QCOMPARE(extrusion.value("type").toString(), QString("fill-extrusion"));
        QCOMPARE(extrusion.value("source-layer").toString(), QString("building"));
        QCOMPARE(extrusion.value("minzoom").toInt(), 15);
        QCOMPARE(extrusion.value("paint").toObject().value("fill-extrusion-height").toArray(), (QJsonArray{"get","render_height"}));
        const auto road = changed.at(2).toObject().value("paint").toObject();
        QVERIFY(qAbs(road.value("line-width").toObject().value("stops").toArray().first().toArray().at(1).toDouble()-2.7) < 0.01);
        QCOMPARE(road.value("line-color").toString(), QString("#ffffff"));
        QCOMPARE(changed.at(3), original.at(2)); // railway unchanged
        QVERIFY(changed.at(4).toObject().value("layout").toObject().value("text-size").toDouble() > 12);
        QCOMPARE(layers(true,false).size(), 4);
    }

    void downloadedStyle()
    {
        const QByteArray input = "{"
            "\"version\":8,"
            "\"sprite\":\"https://example.invalid/sprite\","
            "\"glyphs\":\"https://example.invalid/fonts\","
            "\"imports\":[{\"url\":\"https://example.invalid/style\"}],"
            "\"sources\":{\"osmscout\":{\"type\":\"vector\",\"url\":\"https://example.invalid/tiles\"}},"
            "\"layers\":["
            "{\"id\":\"background\",\"type\":\"background\"},"
            "{\"id\":\"road\",\"type\":\"symbol\",\"source\":\"osmscout\",\"source-layer\":\"transportation_name\"},"
            "{\"id\":\"poi\",\"type\":\"symbol\",\"source\":\"osmscout\",\"source-layer\":\"poi\"}"
            "]"
            "}";
        const auto url = LocalMapStyle::styleUrl(false);
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(url.port(), 8553);
        QCOMPARE(QUrlQuery(url).queryItemValue("style"), QString("osmbright"));
        QCOMPARE(QUrlQuery(LocalMapStyle::styleUrl(true)).queryItemValue("style"), QString("mc"));
        const auto day = LocalMapStyle::normalize(input, false, "minimal");
        QVERIFY(!day.isEmpty());
        QVERIFY(!day.contains("example.invalid"));
        const auto style = QJsonDocument::fromJson(day.toUtf8()).object();
        QCOMPARE(style.value("sprite").toString(), QString("http://127.0.0.1:8553/v1/mbgl/sprite"));
        QCOMPARE(style.value("glyphs").toString(), QString("http://127.0.0.1:8553/v1/mbgl/glyphs?stack={fontstack}&range={range}"));
        const auto tiles = style.value("sources").toObject().value("osmscout").toObject().value("tiles").toArray();
        QCOMPARE(tiles.first().toString(), QString("http://127.0.0.1:8553/v1/mbgl/tile?z={z}&x={x}&y={y}"));
        const auto layers = style.value("layers").toArray();
        QCOMPARE(layers.at(2).toObject().value("layout").toObject().value("visibility").toString(), QString("none"));
        const auto detail = QJsonDocument::fromJson(LocalMapStyle::normalize(input, true, "detailed").toUtf8()).object();
        QVERIFY(detail.value("sprite").toString().endsWith("sprite_mc"));
        QVERIFY(!detail.value("layers").toArray().at(2).toObject().value("layout").toObject().contains("visibility"));
        const auto poiLayout = detail.value("layers").toArray().at(2).toObject().value("layout").toObject();
        const auto iconStops = poiLayout.value("icon-size").toObject().value("stops").toArray();
        const auto textStops = poiLayout.value("text-size").toObject().value("stops").toArray();
        QCOMPARE(iconStops.size(), 5);
        QCOMPARE(textStops.size(), 5);
        QVERIFY(iconStops.first().toArray().at(1).toDouble() > 1.0);
        QVERIFY(textStops.first().toArray().at(1).toDouble() > 12.0);
        QVERIFY(iconStops.last().toArray().at(1).toDouble() > iconStops.first().toArray().at(1).toDouble());
        QVERIFY(textStops.last().toArray().at(1).toDouble() > textStops.first().toArray().at(1).toDouble());
        QVERIFY(!poiLayout.value("icon-allow-overlap").toBool());
        QVERIFY(!poiLayout.value("text-allow-overlap").toBool());
        QVERIFY(LocalMapStyle::normalize("{}", false, "normal").isEmpty());
        QVERIFY(LocalMapStyle::normalize("invalid", false, "normal").isEmpty());
        QByteArray bad = input;
        bad.replace("\"source\":\"osmscout\"", "\"source\":\"unknown\"");
        QVERIFY(LocalMapStyle::normalize(bad, false, "normal").isEmpty());
        bad = input;
        bad.replace("\"type\":\"symbol\"", "\"type\":\"raster\"");
        QVERIFY(LocalMapStyle::normalize(bad, false, "normal").isEmpty());
        QVERIFY(LocalMapStyle::normalize(QByteArray(2*1024*1024+1, 'x'), false, "normal").isEmpty());
        const auto blank = QJsonDocument::fromJson(LocalMapStyle::blank(false).toUtf8()).object();
        QVERIFY(blank.value("sources").toObject().isEmpty());
        QVERIFY(!blank.contains("glyphs"));
        QVERIFY(!blank.contains("sprite"));
    }

    void localPoiCategoryFilters()
    {
        using namespace LocalPoiGroups;
        QCOMPARE(group("fuel", "charging_station"), QString("charging"));
        QCOMPARE(group("fuel", ""), QString("fuel"));
        QCOMPARE(group("shop", "pharmacy"), QString("health"));
        QCOMPARE(group("shop", "convenience"), QString("groceries"));
        QCOMPARE(group("grocery", "supermarket"), QString("groceries"));
        QCOMPARE(group("cafe", ""), QString("food"));
        QCOMPARE(group("bus", "bus_stop"), QString("transport"));
        QCOMPARE(group("place_of_worship", "christian"), QString("worship"));
        QCOMPARE(group("unknown", ""), QString("other"));
        QCOMPARE(group("", ""), QString("other"));
        QCOMPARE(canonical(QStringList{"other", "fuel", "fuel", "invalid"}),
                 (QStringList{"fuel", "other"}));
        QVERIFY(filter(QStringList{"invalid"}).isEmpty());

        // Both real OSM Scout palettes have a low-zoom POI layer without
        // a filter and a high-zoom layer with a rank expression.
        const QJsonArray rank{"any", QJsonArray{">", QJsonArray{"zoom"}, 18},
            QJsonArray{"<=", QJsonArray{"number", QJsonArray{"get", "rank"}, 100},
                       QJsonArray{"^", 4, QJsonArray{"-", QJsonArray{"zoom"}, 14}}}};
        const QJsonObject low{{"id", "poi-low-zoom"}, {"type", "symbol"},
            {"source", "osmscout"}, {"source-layer", "poi"}};
        QJsonObject high = low;
        high["id"] = "poi";
        high["filter"] = rank;
        const QJsonObject road{{"id", "road"}, {"type", "line"},
            {"source", "osmscout"}, {"source-layer", "transportation"}};
        const QByteArray input = QJsonDocument(QJsonObject{{"version", 8},
            {"sources", QJsonObject{{"osmscout", QJsonObject{{"type", "vector"}}}}},
            {"layers", QJsonArray{low, high, road}}}).toJson();
        for (bool night : {false, true}) {
            auto layers = [&](const QString &density, const QStringList &disabled) {
                return QJsonDocument::fromJson(
                    LocalMapStyle::normalize(input, night, density, disabled).toUtf8())
                    .object().value("layers").toArray();
            };
            const auto all = layers("normal", {});
            QCOMPARE(all.size(), 3);
            QVERIFY(!all.at(0).toObject().contains("filter"));
            QVERIFY(all.at(1).toObject().value("filter").toArray() == rank);
            const auto hidden = layers("normal", {"food", "fuel"});
            QCOMPARE(hidden.size(), 3);
            const auto category = filter(QStringList{"food", "fuel"});
            QVERIFY(hidden.at(0).toObject().value("filter").toArray() == category);
            QVERIFY(hidden.at(1).toObject().value("filter").toArray() ==
                    (QJsonArray{"all", rank, category}));
            QVERIFY(hidden.at(2).toObject() == road);
            const auto hideAll = layers("normal", ids());
            const auto minimal = layers("minimal", {"food"});
            for (int i = 0; i < 2; ++i) {
                QCOMPARE(hideAll.at(i).toObject().value("layout").toObject()
                         .value("visibility").toString(), QString("none"));
                QCOMPARE(minimal.at(i).toObject().value("layout").toObject()
                         .value("visibility").toString(), QString("none"));
            }
        }
    }

    void localSearchUrls()
    {
        const QString query = QString::fromUtf8("Café + car & park %2B");
        const auto url = LocalPlaceSearch::textUrl(query, 25, QGeoCoordinate(53.9, -2.0));
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(url.port(), 8553);
        QCOMPARE(url.path(), QString("/v2/search"));
        const QUrlQuery params(url);
        QCOMPARE(params.queryItemValue("search", QUrl::FullyDecoded), query);
        QCOMPARE(params.queryItemValue("limit"), QString("20"));
        QVERIFY(url.toEncoded().contains("%2B"));
        QVERIFY(params.hasQueryItem("lat"));
        const QUrlQuery noBias(LocalPlaceSearch::textUrl("Skipton", 8, QGeoCoordinate()));
        QVERIFY(!noBias.hasQueryItem("lat"));
        QVERIFY(!noBias.hasQueryItem("lng"));
        QVERIFY(LocalPlaceSearch::textUrl(QString(257, 'x'), 8, QGeoCoordinate()).isEmpty());
        const auto guide = LocalPlaceSearch::nearbyUrl("amenity_fuel", QGeoCoordinate(53.9, -2.0));
        QCOMPARE(guide.path(), QString("/v1/guide"));
        QCOMPARE(QUrlQuery(guide).queryItemValue("radius"), QString("10000"));
        QVERIFY(LocalPlaceSearch::nearbyUrl("amenity_fuel", QGeoCoordinate()).isEmpty());
        QVERIFY(LocalPlaceSearch::nearbyUrl("https://example.invalid", QGeoCoordinate(53.9,-2)).isEmpty());
        const QStringList moreCategories = {"shop_convenience", "amenity_pub", "tourism_hotel",
            "amenity_toilets", "amenity_atm", "amenity_hospital", "railway_station",
            "highway_bus_stop", "amenity_place_of_worship", "tourism_attraction"};
        for (const QString &category : moreCategories) {
            const auto nearby = LocalPlaceSearch::nearbyUrl(category, QGeoCoordinate(53.9,-2));
            QVERIFY(!nearby.isEmpty());
            QCOMPARE(QUrlQuery(nearby).queryItemValue("poitype"), category);
        }
    }

    void townPoiSearchUrls()
    {
        using LocalPlaceSearch::townPoiUrl;
        const auto url = townPoiUrl("Karstadt Restaurants in Hamburg", 20);
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(url.port(), 8553);
        QCOMPARE(url.path(), QString("/v1/guide"));
        const QUrlQuery q(url);
        QCOMPARE(q.queryItemValue("name", QUrl::FullyDecoded), QString("Karstadt"));
        QCOMPARE(q.queryItemValue("poitype"), QString("amenity_restaurant"));
        QCOMPARE(q.queryItemValue("search", QUrl::FullyDecoded), QString("Hamburg"));
        QCOMPARE(q.queryItemValue("radius"), QString("20000"));
        QCOMPARE(q.queryItemValue("limit"), QString("20"));
        QVERIFY(!q.hasQueryItem("lat"));
        QVERIFY(!q.hasQueryItem("lng"));

        const QUrlQuery category(townPoiUrl("Restaurants IN Hamburg, Germany", 8));
        QCOMPARE(category.queryItemValue("poitype"), QString("amenity_restaurant"));
        QCOMPARE(category.queryItemValue("search", QUrl::FullyDecoded), QString("Hamburg, Germany"));
        QVERIFY(!category.hasQueryItem("name"));
        QCOMPARE(category.queryItemValue("limit"), QString("8"));

        const QString business = QString::fromUtf8("Café + & Co");
        const QUrl special = townPoiUrl(business + " in Hamburg, Germany", 50);
        QCOMPARE(QUrlQuery(special).queryItemValue("name", QUrl::FullyDecoded), business);
        QVERIFY(special.toEncoded().contains("%2B"));
        QVERIFY(!QUrlQuery(special).hasQueryItem("poitype"));
        QCOMPARE(QUrlQuery(special).queryItemValue("limit"), QString("20"));
        const QUrlQuery hotel(townPoiUrl("Holiday Inn in Hamburg", 20));
        QCOMPARE(hotel.queryItemValue("name"), QString("Holiday Inn"));
        QVERIFY(!hotel.hasQueryItem("poitype"));

        for (const QString &ordinary : {QString("Hamburg"), QString("Karstadt, Hamburg"),
                QString("restaurants in "), QString("in Hamburg"), QString(257, 'x')})
            QVERIFY(townPoiUrl(ordinary, 20).isEmpty());
    }

    void townPoiSearchResults()
    {
        QJsonObject near{{"title", "Example restaurant"}, {"lat", 53.55}, {"lng", 10.00},
                         {"admin_region", "Hamburg, Germany"}, {"type", "Restaurant"}};
        QJsonObject distant = near;
        distant["lat"] = 52.52;
        distant["lng"] = 13.405;
        QJsonObject root{{"origin", QJsonObject{{"lat", 53.55}, {"lng", 10.00}}},
                         {"results", QJsonArray{near, distant}}};
        bool valid = false;
        const auto result = LocalPlaceSearch::parseTownPois(root, QGeoCoordinate(53.9,-2), &valid);
        QVERIFY(valid);
        QCOMPARE(result.size(), 1);
        QCOMPARE(result.first().toMap().value("title").toString(), QString("Example restaurant"));
        // The current device can be hundreds of kilometres from the target.
        QVERIFY(result.first().toMap().value("distance").toDouble() > 200000);
        root.remove("origin");
        QVERIFY(LocalPlaceSearch::parseTownPois(root, QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(!valid);
        QVERIFY(LocalPlaceSearch::parseTownPois(QJsonObject{{"results", QJsonArray{}}},
                    QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(valid);
    }

    void localSearchResults()
    {
        const QJsonObject place{{"title", "Station"}, {"admin_region", "Station, Skipton"},
            {"postal_code", "BD23"}, {"lat", 53.96}, {"lng", -2.02}, {"type", "amenity_station"}};
        QJsonObject invalid = place;
        invalid["lat"] = 91;
        QJsonObject missing = place;
        missing.remove("lng");
        bool valid = false;
        const auto result = LocalPlaceSearch::parse(
            QJsonObject{{"result", QJsonArray{place, invalid, missing, place}}},
            false, QGeoCoordinate(53.9,-2), &valid);
        QVERIFY(valid);
        QCOMPARE(result.size(), 1);
        const QVariantMap item = result.first().toMap();
        QCOMPARE(item.value("provider").toString(), QString("osmscout"));
        QCOMPARE(item.value("address").toString(), QString("Skipton, BD23"));
        QCOMPARE(item.value("postalCode").toString(), QString("BD23"));
        QVERIFY(item.value("website").toString().isEmpty());
        QVERIFY(item.value("phone").toString().isEmpty());
        QCOMPARE(item.value("lat"), item.value("navLat"));
        QCOMPARE(item.value("lng"), item.value("navLng"));
        QVERIFY(item.value("distance").toDouble() > 0);
        const auto guide = LocalPlaceSearch::parse(
            QJsonObject{{"results", QJsonArray{place}}}, true, QGeoCoordinate(), &valid);
        QVERIFY(valid);
        QCOMPARE(guide.first().toMap().value("distance").toDouble(), -1.0);
        QJsonObject unnamed = place;
        unnamed.remove("title");
        const auto unnamedGuide = LocalPlaceSearch::parse(
            QJsonObject{{"results", QJsonArray{unnamed}}}, true, QGeoCoordinate(), &valid);
        QVERIFY(valid);
        QCOMPARE(unnamedGuide.size(), 1);
        QVERIFY(!unnamedGuide.first().toMap().value("title").toString().isEmpty());
        QVERIFY(LocalPlaceSearch::parse(QJsonObject{{"result", QJsonArray{unnamed}}}, false,
                                        QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(LocalPlaceSearch::parse(QJsonObject{{"result", QJsonArray{}}}, false,
                                        QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(valid);
        QVERIFY(LocalPlaceSearch::parse(QJsonObject{{"result", QJsonArray{invalid, missing}}}, false,
                                        QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(!valid);
        QVERIFY(LocalPlaceSearch::parse(QJsonObject{}, false, QGeoCoordinate(), &valid).isEmpty());
        QVERIFY(!valid);
    }

    void localPoiContactDetails()
    {
        QJsonObject place{{"title", "Example Cafe"}, {"type", "Cafe"},
            {"lat", 53.9}, {"lng", -2.0}, {"phone", "+44 1234 567890"},
            {"website", "https://example.invalid/menu"}};
        bool valid = false;
        const auto results = LocalPlaceSearch::parse(
            QJsonObject{{"results", QJsonArray{place}}}, true, QGeoCoordinate(53.9,-2), &valid);
        QVERIFY(valid);
        QCOMPARE(results.size(), 1);
        const auto result = results.first().toMap();
        QCOMPARE(result.value("category").toString(), QString("Cafe"));
        QCOMPARE(result.value("phone").toString(), QString("+44 1234 567890"));
        QCOMPARE(result.value("website").toString(), QString("https://example.invalid/menu"));
        const QStringList invalidLinks = {"file:///tmp/test", "javascript:alert(1)",
            "https://user:pass@example.invalid/", "https://", "tel:123", "https://example.invalid/a b"};
        for (const QString &link : invalidLinks) {
            place["website"] = link;
            const auto parsed = LocalPlaceSearch::parse(
                QJsonObject{{"result", QJsonArray{place}}}, false, QGeoCoordinate(), &valid);
            QVERIFY(valid);
            QCOMPARE(parsed.size(), 1);
            QVERIFY(parsed.first().toMap().value("website").toString().isEmpty());
        }
    }

    void localMapPoiTilePicking()
    {
        const LocalMapPoi::Tile tile{8190, 5400};
        const auto center = LocalMapPoi::coordinate(tile, 4096, 2048, 2048);
        QVERIFY(center.isValid());
        const auto tiles = LocalMapPoi::tiles(center, 30);
        QCOMPARE(tiles.size(), 1);
        QCOMPARE(tiles.first().x, tile.x);
        QCOMPARE(tiles.first().y, tile.y);
        QCOMPARE(tiles.first().url().host(), QString("127.0.0.1"));
        const auto boundary = LocalMapPoi::coordinate(tile, 4096, 4096, 4096);
        QVERIFY(LocalMapPoi::tiles(boundary, 30).size() >= 2);
        const auto dateline = LocalMapPoi::tiles(QGeoCoordinate(0, 180), 30);
        bool west = false, east = false;
        for (const auto &t : dateline) {
            west |= t.x == 0;
            east |= t.x == LocalMapPoi::TileCount - 1;
        }
        QVERIFY(west && east);
        bool decoded = false;
        const auto hits = LocalMapPoi::parse(poiTile("poi", 1), tile, center, 10, 16, &decoded);
        QVERIFY(decoded);
        QCOMPARE(hits.size(), 1);
        const auto place = hits.first().toMap();
        QCOMPARE(place.value("title").toString(), QString("Test Cafe"));
        QCOMPARE(place.value("category").toString(), QString("cafe"));
        QVERIFY(place.value("mapPoi").toBool());
        QVERIFY(place.value("tapDistance").toDouble() < 0.01);
        QCOMPARE(LocalMapPoi::candidates(hits + hits).size(), 1);
        QVERIFY(LocalMapPoi::parse(poiTile("poi", 1), tile, center, 10, 16,
                                   &decoded, QStringList{"food"}).isEmpty());
        QVERIFY(decoded);
        QCOMPARE(LocalMapPoi::parse(poiTile("poi", 1), tile, center, 10, 16,
                                    &decoded, QStringList{"fuel"}).size(), 1);
        QVERIFY(LocalMapPoi::parse(poiTile("poi", 1), tile, center, 10, 16,
                                   &decoded, LocalPoiGroups::ids()).isEmpty());
        QVERIFY(LocalMapPoi::parse(poiTile("roads", 1), tile, center, 10, 16).isEmpty());
        QVERIFY(LocalMapPoi::parse(poiTile("poi", 100), tile, center, 10, 16).isEmpty());
        QCOMPARE(LocalMapPoi::parse(poiTile("poi", 100), tile, center, 10, 19).size(), 1);
        QVERIFY(LocalMapPoi::parse(poiTile("poi", 1, 2), tile, center, 10, 16).isEmpty());
        QVERIFY(LocalMapPoi::parse(poiTile("poi", 1), tile,
                                  QGeoCoordinate(center.latitude()+0.001, center.longitude()), 10, 16).isEmpty());
        QByteArray malformed = poiTile("poi", 1);
        malformed.chop(1);
        QVERIFY(LocalMapPoi::parse(malformed, tile, center, 10, 16, &decoded).isEmpty());
        QVERIFY(!decoded);
        QVERIFY(LocalMapPoi::parse(QByteArray(LocalMapPoi::MaxTileBytes+1, 'x'),
                                   tile, center, 10, 16).isEmpty());
    }

    void localMapPoiConservativeDetails()
    {
        const QVariantMap poi{{"mapPoi", true}, {"mapPoiName", "Test Cafe"},
            {"lat", 53.9}, {"lng", -2.0}};
        const auto url = LocalPlaceSearch::mapPoiDetailsUrl(poi);
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(QUrlQuery(url).queryItemValue("name"), QString("Test Cafe"));
        const QVariantMap matching{{"title", "Test Cafe"}, {"lat", 53.90001},
            {"lng", -2.0}, {"phone", "012345"}, {"website", "https://example.invalid/"}};
        const auto details = LocalPlaceSearch::mapPoiDetails(poi, QVariantList{matching});
        QCOMPARE(details.value("phone").toString(), QString("012345"));
        QVERIFY(!details.contains("lat"));
        QVERIFY(LocalPlaceSearch::mapPoiDetails(poi, QVariantList{matching, matching}).isEmpty());
        QVariantMap different = matching;
        different["title"] = "Different Cafe";
        QVERIFY(LocalPlaceSearch::mapPoiDetails(poi, QVariantList{different}).isEmpty());
        different = matching;
        different["lat"] = 54.0;
        QVERIFY(LocalPlaceSearch::mapPoiDetails(poi, QVariantList{different}).isEmpty());
    }

    void localRequest()
    {
        const auto url = HereUrls::valhallaDriving({53,-2}, {54,-1}, {{53.5,-1.5}}, "en-GB", 2, 90);
        QCOMPARE(url.host(), QString("127.0.0.1"));
        QCOMPARE(url.port(), 8553);
        QCOMPARE(url.path(), QString("/v2/route"));
        const auto request = QJsonDocument::fromJson(
            QUrlQuery(url).queryItemValue("json", QUrl::FullyDecoded).toUtf8()).object();
        QCOMPARE(request.value("costing").toString(), QString("auto"));
        QCOMPARE(request.value("format").toString(), QString("osrm"));
        QCOMPARE(request.value("shape_format").toString(), QString("geojson"));
        QCOMPARE(request.value("alternates").toInt(-1), 0);
        const auto locations = request.value("locations").toArray();
        QCOMPARE(locations.size(), 3);
        QCOMPARE(locations.first().toObject().value("heading").toInt(-1), 90);
        QCOMPARE(locations.at(1).toObject().value("type").toString(), QString("break"));
        QVERIFY(!request.contains("api_key"));
    }
    void routePreferences()
    {
        const QStringList choices{"tolls","ferries","unpaved","highways","tolls","unknown"};
        QCOMPARE(HereUrls::normalizedValhallaAvoidances(choices),
                 (QStringList{"highways","tolls","ferries","unpaved"}));
        auto json = [](const QUrl &url) {
            return QJsonDocument::fromJson(QUrlQuery(url).queryItemValue("json", QUrl::FullyDecoded).toUtf8()).object();
        };
        const auto defaults = json(HereUrls::valhallaDriving({53,-2},{54,-1},{},"en-GB",2));
        QVERIFY(!defaults.contains("costing_options"));
        QCOMPARE(defaults.value("alternates").toInt(), 2);
        const auto planned = json(HereUrls::valhallaDriving({53,-2},{54,-1},{},"en-GB",2,-1,choices));
        const auto autoOptions = planned.value("costing_options").toObject().value("auto").toObject();
        QCOMPARE(autoOptions.size(), 4);
        QCOMPARE(autoOptions.value("use_highways").toDouble(-1), 0.0);
        QCOMPARE(autoOptions.value("use_tolls").toDouble(-1), 0.0);
        QCOMPARE(autoOptions.value("use_ferry").toDouble(-1), 0.0);
        QVERIFY(autoOptions.value("exclude_unpaved").toBool());
        const auto reroute = json(HereUrls::valhallaDriving({53,-2},{54,-1},{{53.5,-1.5}},"en-GB",0,90,choices));
        QCOMPARE(reroute.value("costing_options"), planned.value("costing_options"));
        QCOMPARE(reroute.value("alternates").toInt(-1), 0);
        QCOMPARE(reroute.value("locations").toArray().size(), 3);
        QCOMPARE(reroute.value("locations").toArray().first().toObject().value("heading").toInt(), 90);
    }
    void alternativeRoutes()
    {
        auto root = response(QJsonArray{leg(QJsonArray{step("depart", a, b), turn(), step("arrive", c, c)})});
        auto routes = root.value("routes").toArray();
        auto alternative = response(QJsonArray{leg(QJsonArray{step("depart", a, d),
                    step("turn", d, c), step("arrive", c, c)})}).value("routes").toArray().first().toObject();
        alternative["duration"] = 45;
        routes.append(alternative);
        routes.append(QJsonObject()); // malformed alternative does not hide good routes
        root["routes"] = routes;
        const auto result = ItineraryParser::parseValhallaDriving(root);
        QCOMPARE(result.size(), 2);
        QCOMPARE(result.at(1).toMap().value("duration").toInt(), 45);
        QVERIFY(result.at(0).toMap().value("coordinates") != result.at(1).toMap().value("coordinates"));
    }
    void progressWindowAndCourse()
    {
        const double length = NavGeo::metersBetween(53,-2,53.02,-2);
        // A long edge must not let a nearby but far-ahead fix jump the window.
        auto p = NavGeo::projectOntoWindow(53.015,-2,53,-2,53.02,-2,0,length,0,600);
        QVERIFY(qAbs(p.distanceFromStart-600) < 0.01);
        QVERIFY(p.perpDistance > 1000);
        // Once progress advances along that same edge, the next fix can match.
        p = NavGeo::projectOntoWindow(53.015,-2,53,-2,53.02,-2,0,length,1200,1850);
        QVERIFY(p.perpDistance < 0.1);
        QVERIFY(p.distanceFromStart > 1600);
        const double forward = NavGeo::routeMatchScore(7,100,100,0,true);
        const double reverse = NavGeo::routeMatchScore(4,100,100,180,true);
        QVERIFY(forward < reverse);
        QVERIFY(NavGeo::routeMatchScore(4,100,100,180,false) < forward);
        QVERIFY(NavGeo::routeMatchScore(5,120,100,0,false) <
                NavGeo::routeMatchScore(5,500,100,0,false));
    }
    void lanes()
    {
        const auto route = parsed(turn());
        QCOMPARE(route.value("provider").toString(), QString("valhalla"));
        QCOMPARE(route.value("length").toInt(), 300);
        QCOMPARE(route.value("coordinates").toList().size(), 3);
        const auto sections = route.value("laneSections").toList();
        QCOMPARE(sections.size(), 1);
        const auto section = sections.first().toMap();
        QCOMPARE(section.value("endPointIndex").toInt(), 1);
        const auto lanes = section.value("lanes").toList();
        QCOMPARE(lanes.size(), 2);
        QVERIFY(lanes.first().toMap().value("follow").toString().isEmpty());
        QCOMPARE(lanes.last().toMap().value("follow").toString(), QString("RIGHT"));
    }
    void compatibleLanes()
    {
        auto s = turn();
        auto intersection = s.value("intersections").toArray().first().toObject();
        auto lanes = intersection.value("lanes").toArray();
        lanes.prepend(QJsonObject{{"valid", true}, {"active", false},
            {"indications", QJsonArray{"right"}}, {"valid_indication", "right"}});
        lanes.append(QJsonObject{{"valid", true}, {"active", false},
            {"indications", QJsonArray{"left"}}, {"valid_indication", "right"}});
        intersection["lanes"] = lanes;
        s["intersections"] = QJsonArray{intersection};
        const auto sections = parsed(s).value("laneSections").toList();
        QCOMPARE(sections.size(), 1);
        const auto result = sections.first().toMap().value("lanes").toList();
        QCOMPARE(result.size(), 4);
        QCOMPARE(result.at(0).toMap().value("validDirection").toString(), QString("RIGHT"));
        QVERIFY(result.at(0).toMap().value("follow").toString().isEmpty());
        QVERIFY(!result.at(1).toMap().contains("validDirection"));
        QCOMPARE(result.at(2).toMap().value("follow").toString(), QString("RIGHT"));
        QVERIFY(!result.at(2).toMap().contains("validDirection"));
        QVERIFY(!result.at(3).toMap().contains("validDirection"));
    }

    void explicitJunctionGuidance()
    {
        auto s = step("off ramp", b, c);
        s["ref"] = "M62";
        s["exits"] = "26";
        s["destinations"] = "Bradford";
        s["junction_name"] = "Chain Bar";
        s["intersections"] = QJsonArray{
            QJsonObject{{"location", b}, {"classes", QJsonArray{"motorway"}}}};
        auto route = parsed(s);
        QVERIFY(!route.isEmpty());
        auto action = route.value("actions").toList().at(1).toMap();
        QCOMPARE(action.value("action").toString(), QString("exit"));
        auto guidance = action.value("junctionGuidance").toMap();
        QVERIFY(guidance.value("highway").toBool());
        QCOMPARE(guidance.value("exitNo").toString(), QString("26"));
        QCOMPARE(guidance.value("junctionName").toString(), QString("Chain Bar"));
        QCOMPARE(guidance.value("destinations").toString(), QString("Bradford"));
        QVERIFY(guidance.value("explicitSignDestinations").toBool());

        // An unrelated later intersection must not label this junction motorway.
        s["intersections"] = QJsonArray{QJsonObject{{"location", b}},
            QJsonObject{{"location", c}, {"classes", QJsonArray{"motorway"}}}};
        guidance = parsed(s).value("actions").toList().at(1).toMap()
            .value("junctionGuidance").toMap();
        QVERIFY(!guidance.contains("highway"));
    }

    void uncertainLaneData()
    {
        for (const auto &s : {turn(false), turn(true, false), turn(true, true, false)}) {
            const auto route = parsed(s);
            QVERIFY(!route.isEmpty());
            QVERIFY(route.value("laneSections").toList().isEmpty());
        }
    }
    void intermediateStop()
    {
        const auto result = ItineraryParser::parseValhallaDriving(response(QJsonArray{
            leg(QJsonArray{step("depart", a, b), step("arrive", b, b)}),
            leg(QJsonArray{step("depart", b, c), step("turn", c, d), step("arrive", d, d)})
        }));
        QCOMPARE(result.size(), 1);
        const auto route = result.first().toMap();
        QCOMPARE(route.value("coordinates").toList().size(), 4);
        QCOMPARE(route.value("stopOffsets").toList(), QVariantList{1});
        QVERIFY(ItineraryParser::matchesVias(route, QVariantList{QVariantMap{{"lat",53.001},{"lng",-2.0}}}));
    }
    void invalidRoutes()
    {
        QVERIFY(ItineraryParser::parseValhallaDriving(QJsonObject{{"code","NoRoute"}}).isEmpty());
        QVERIFY(parsed(step("turn", c, d)).isEmpty()); // disconnected geometry
        auto s = turn();
        s["maneuver"] = QJsonObject{{"type","turn"}, {"location",b}};
        QVERIFY(parsed(s).isEmpty()); // no provider instruction
    }
};

QTEST_GUILESS_MAIN(ValhallaTests)
#include "tst_valhalla.moc"
