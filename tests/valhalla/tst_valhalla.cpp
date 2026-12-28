#include <QtTest>
#include <QGeoCoordinate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrlQuery>
#include "HereUrls.h"
#include "ItineraryParser.h"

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
