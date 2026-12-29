#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include "LocalPoiGroups.h"

// OSM Scout Server supplies OpenMapTiles-compatible styles and data.
// Keep the resource addresses fixed to loopback, regardless of the server's
// configured hostname. Do not import remote sources or external styles.
namespace LocalMapStyle {

inline QUrl styleUrl(bool night)
{
    return QUrl(night ? QStringLiteral("http://127.0.0.1:8553/v1/mbgl/style?style=mc")
                      : QStringLiteral("http://127.0.0.1:8553/v1/mbgl/style?style=osmbright"));
}

// Scale numeric values and legacy zoom-stop functions, without rewriting
// class colours, road casing relationships, filters or arbitrary expressions.
inline QJsonValue scaled(const QJsonValue &value, double factor)
{
    if (value.isDouble()) return qBound(0.0, value.toDouble()*factor, 128.0);
    if (!value.isObject()) return value;
    auto function = value.toObject();
    auto stops = function.value("stops").toArray();
    if (stops.isEmpty()) return value;
    for (int i=0; i<stops.size(); ++i) {
        auto stop = stops.at(i).toArray();
        if (stop.size()!=2 || !stop.at(1).isDouble()) return value;
        stop[1] = qBound(0.0, stop.at(1).toDouble()*factor, 128.0);
        stops[i] = stop;
    }
    function["stops"] = stops;
    return function;
}

inline QString normalize(const QByteArray &body, bool night, const QString &density,
                         const QStringList &disabled = QStringList(),
                         bool emphasizeRoads = false, bool buildings3d = false)
{
    if (body.size() > 2 * 1024 * 1024)
        return {};
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    const QJsonObject input = doc.object();
    const QJsonObject sources = input.value("sources").toObject();
    if (input.value("version").toInt() != 8 || sources.size() != 1 ||
            sources.value("osmscout").toObject().value("type").toString() != QLatin1String("vector"))
        return {};
    QJsonArray layers = input.value("layers").toArray();
    if (layers.isEmpty() || layers.size() > 512)
        return {};
    const auto categoryFilter = LocalPoiGroups::filter(disabled);
    int buildingIndex = -1;
    bool reservedId = false;
    const bool hideAllPois = LocalPoiGroups::canonical(disabled) == LocalPoiGroups::ids();
    for (int i = 0; i < layers.size(); ++i) {
        if (!layers.at(i).isObject())
            return {};
        QJsonObject layer = layers.at(i).toObject();
        const QString type = layer.value("type").toString();
        // Both published styles use only these types; no external resources.
        if (type != "background" && type != "fill" && type != "line" && type != "symbol")
            return {};
        if (layer.value("id").toString().isEmpty() ||
                (type != "background" && layer.value("source").toString() != "osmscout"))
            return {};
        const QString sourceLayer = layer.value("source-layer").toString();
        QJsonObject layout = layer.value("layout").toObject();
        const QString id = layer.value("id").toString();
        if (id == "ahead-local-buildings-3d") reservedId = true;
        if (type == "fill" && sourceLayer == "building" && layout.value("visibility").toString() != "none")
            buildingIndex = i;
        if (emphasizeRoads && type == "line" && sourceLayer == "transportation") {
            const QString lower = id.toLower();
            if (!lower.contains("rail") && !lower.contains("ferry") && !lower.contains("aerial")) {
                auto paint = layer.value("paint").toObject();
                for (const auto &property : QStringList{"line-width", "line-gap-width"}) {
                    if (paint.contains(property)) paint[property] = scaled(paint.value(property), 1.35);
                }
                if (!paint.isEmpty()) layer["paint"] = paint;
            }
        }
        if (emphasizeRoads && type == "symbol" && sourceLayer == "transportation_name" && layout.contains("text-size"))
            layout["text-size"] = scaled(layout.value("text-size"), 1.15);
        if (type == "symbol" && density == "minimal" &&
                (sourceLayer == "poi" || sourceLayer == "housenumber"))
            layout["visibility"] = QStringLiteral("none");
        if (type == "symbol" && sourceLayer == "poi") {
            if (hideAllPois)
                layout["visibility"] = QStringLiteral("none");
            else if (!categoryFilter.isEmpty()) {
                const auto existing = layer.value("filter").toArray();
                layer["filter"] = existing.isEmpty() ? categoryFilter
                    : QJsonArray{"all", existing, categoryFilter};
            }
            // OSM Scout's sprites are normally only 11 px, and its labels
            // are fixed at 12 px. Scale both with camera zoom. Keep symbol
            // collision detection so a busy town does not become a wall of text.
            layout["icon-size"] = QJsonObject{{"base", 1}, {"stops", QJsonArray{
                QJsonArray{10, 1.4}, QJsonArray{13, 1.8}, QJsonArray{15, 2.2},
                QJsonArray{18, 2.8}, QJsonArray{20, 3.2}}}};
            layout["text-size"] = QJsonObject{{"base", 1}, {"stops", QJsonArray{
                QJsonArray{10, 15}, QJsonArray{13, 18}, QJsonArray{15, 21},
                QJsonArray{18, 26}, QJsonArray{20, 28}}}};
            layout["text-offset"] = QJsonArray{0, 0.95};
            layout["icon-padding"] = 3;
            layout["text-padding"] = 3;
            layout["text-optional"] = true;
            layout["icon-allow-overlap"] = false;
            layout["text-allow-overlap"] = false;
            QJsonObject paint = layer.value("paint").toObject();
            paint["text-halo-width"] = 1.5;
            layer["paint"] = paint;
        }
        if (type == "symbol" && sourceLayer == "transportation_name" && density != "detailed") {
            layout["symbol-spacing"] = density == "minimal" ? 1200 : 650;
            layout["text-allow-overlap"] = false;
            layout["icon-allow-overlap"] = false;
            layout["text-ignore-placement"] = false;
            layout["icon-ignore-placement"] = false;
        }
        if (!layout.isEmpty())
            layer["layout"] = layout;
        layers[i] = layer;
    }
    if (buildings3d && buildingIndex >= 0 && !reservedId) {
        // Extrude only buildings with the OpenMapTiles height attribute.
        // Retain existing footprints and never assign a fictitious height.
        // Insert immediately above the last original building fill, leaving
        // road/label draw order intact.
        const QJsonObject building{
            {"id","ahead-local-buildings-3d"},{"type","fill-extrusion"},
            {"source","osmscout"},{"source-layer","building"},{"minzoom",15},
            {"filter",QJsonArray{"all", QJsonArray{"has","render_height"},
                QJsonArray{">","render_height",0},QJsonArray{"!=","hide_3d",true}}},
            {"paint",QJsonObject{
                {"fill-extrusion-color", night ? "#50616d" : "#c7bba9"},
                {"fill-extrusion-height",QJsonArray{"get","render_height"}},
                {"fill-extrusion-base",QJsonArray{"coalesce",QJsonArray{"get","render_min_height"},0}},
                {"fill-extrusion-opacity",0.88}
            }}
        };
        layers.insert(buildingIndex+1, building);
    }
    const QString base = QStringLiteral("http://127.0.0.1:8553/v1/mbgl/");
    const QJsonObject source{
        {"type", "vector"}, {"tiles", QJsonArray{base + "tile?z={z}&x={x}&y={y}"}},
        {"minzoom", 0}, {"maxzoom", 14}, {"attribution", "© OpenStreetMap contributors"}
    };
    // Rebuild the top-level style: no remote TileJSON, imports, map camera,
    // or glyph/sprite URLs supplied by the response are carried over.
    const QJsonObject result{
        {"version", 8}, {"sources", QJsonObject{{"osmscout", source}}},
        {"sprite", base + (night ? "sprite_mc" : "sprite")},
        {"glyphs", base + "glyphs?stack={fontstack}&range={range}"},
        {"layers", layers}
    };
    return QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
}

inline QString blank(bool night)
{
    const QJsonObject result{
        {"version", 8}, {"sources", QJsonObject{}},
        {"layers", QJsonArray{QJsonObject{{"id", "background"}, {"type", "background"},
            {"paint", QJsonObject{{"background-color", night ? "#18232D" : "#F8F4F0"}}}}}}
    };
    return QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
}
}
