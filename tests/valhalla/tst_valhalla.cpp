#include <QtTest>
#include <QGeoCoordinate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrlQuery>
#include "HereUrls.h"
#include "ItineraryParser.h"
#include "LocalMapStyle.h"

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

class ValhallaTests : public QObject {
    Q_OBJECT
private slots:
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
