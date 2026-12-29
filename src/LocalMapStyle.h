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

inline QString normalize(const QByteArray &body, bool night, const QString &density,
                         const QStringList &disabled = QStringList())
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
