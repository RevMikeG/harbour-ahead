#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QGeoCoordinate>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QVector>
#include <QtMath>
#include <QtEndian>
#include <cstring>
#include <algorithm>
#include <cmath>
#include "LocalPoiGroups.h"

// Minimal, bounded reader for point features in the OpenMapTiles "poi" layer.
// No external lookup, no interpretation of unrelated layers or polygon geometry.
namespace LocalMapPoi {

constexpr int TileZoom = 14;
constexpr int TileCount = 1 << TileZoom;
constexpr int MaxTileBytes = 2 * 1024 * 1024;
constexpr double Pi = 3.14159265358979323846;

struct Tile {
    int x, y;
    QUrl url() const {
        return QUrl(QStringLiteral("http://127.0.0.1:8553/v1/mbgl/tile?z=%1&x=%2&y=%3")
                    .arg(TileZoom).arg(x).arg(y));
    }
};

inline double worldX(double lon) { return (lon + 180.0) / 360.0 * TileCount; }
inline double worldY(double lat) {
    const double a = qBound(-85.05112878, lat, 85.05112878) * Pi / 180.0;
    return (1.0 - std::asinh(std::tan(a)) / Pi) * 0.5 * TileCount;
}
inline QGeoCoordinate coordinate(const Tile &tile, int extent, qint64 x, qint64 y) {
    const double tx = tile.x + double(x) / extent;
    const double ty = tile.y + double(y) / extent;
    double lon = tx * 360.0 / TileCount - 180.0;
    if (lon > 180) lon -= 360;
    if (lon < -180) lon += 360;
    return QGeoCoordinate(std::atan(std::sinh(Pi * (1.0 - 2.0 * ty / TileCount))) * 180.0 / Pi, lon);
}

inline QVector<Tile> tiles(const QGeoCoordinate &center, double radius) {
    QVector<Tile> out;
    if (!center.isValid() || std::abs(center.latitude()) >= 85 || !std::isfinite(radius) ||
            radius <= 0 || radius > 70) return out;
    const double dlat = radius / 110000.0;
    const double dlon = dlat / std::cos(center.latitude() * Pi / 180.0);
    const int x1 = int(std::floor(worldX(center.longitude() - dlon)));
    const int x2 = int(std::floor(worldX(center.longitude() + dlon)));
    const int y1 = qBound(0, int(std::floor(worldY(center.latitude() + dlat))), TileCount - 1);
    const int y2 = qBound(0, int(std::floor(worldY(center.latitude() - dlat))), TileCount - 1);
    if ((x2 - x1 + 1) * (y2 - y1 + 1) > 9) return out;
    for (int y = y1; y <= y2; ++y)
        for (int x = x1; x <= x2; ++x)
            out.append(Tile{(x + TileCount) % TileCount, y});
    return out;
}

struct Field {
    unsigned number = 0;
    unsigned wire = 0;
    quint64 integer = 0;
    QByteArray bytes;
};

class Reader {
public:
    explicit Reader(const QByteArray &data) : m_data(data) {}
    bool done() const { return m_pos == m_data.size(); }
    bool varint(quint64 &value) {
        value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (m_pos >= m_data.size()) return false;
            const unsigned b = static_cast<unsigned char>(m_data.at(m_pos++));
            if (shift == 63 && b > 1) return false;
            value |= quint64(b & 127) << shift;
            if (!(b & 128)) return true;
        }
        return false;
    }
    bool field(Field &f) {
        quint64 key = 0;
        if (!varint(key) || key < 8 || key > 0xffffffffULL) return false;
        f = Field();
        f.number = unsigned(key >> 3);
        f.wire = unsigned(key & 7);
        if (f.wire == 0) return varint(f.integer);
        if (f.wire == 2) {
            quint64 size = 0;
            if (!varint(size) || size > quint64(m_data.size() - m_pos)) return false;
            f.bytes = m_data.mid(m_pos, int(size));
            m_pos += int(size);
            return true;
        }
        const int skip = f.wire == 1 ? 8 : f.wire == 5 ? 4 : 0;
        if (!skip || m_data.size() - m_pos < skip) return false;
        f.bytes = m_data.mid(m_pos, skip);
        m_pos += skip;
        return true;
    }
private:
    QByteArray m_data;
    int m_pos = 0;
};

inline QVariant value(const QByteArray &bytes) {
    Reader r(bytes);
    Field f;
    while (!r.done()) {
        if (!r.field(f)) return {};
        if (f.number == 1 && f.wire == 2)
            return QString::fromUtf8(f.bytes).left(512);
        if ((f.number == 4 || f.number == 5) && f.wire == 0 && f.integer <= 0x7fffffff)
            return int(f.integer);
        if (f.number == 6 && f.wire == 0 && f.integer <= 0xffffffffULL)
            return int(qint64(f.integer >> 1) ^ -qint64(f.integer & 1));
        if (f.number == 2 && f.wire == 5) {
            const quint32 bits = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(f.bytes.constData()));
            float n;
            std::memcpy(&n, &bits, sizeof(n));
            if (std::isfinite(n)) return double(n);
        }
        if (f.number == 3 && f.wire == 1) {
            const quint64 bits = qFromLittleEndian<quint64>(reinterpret_cast<const uchar *>(f.bytes.constData()));
            double n;
            std::memcpy(&n, &bits, sizeof(n));
            if (std::isfinite(n)) return n;
        }
    }
    return {};
}

struct Point { qint64 x, y; };
inline qint64 zigzag(quint64 n) {
    return qint64(n >> 1) ^ -qint64(n & 1);
}
inline QVector<Point> points(const QByteArray &bytes, int extent) {
    Reader r(bytes);
    QVector<Point> out;
    qint64 x = 0, y = 0;
    while (!r.done()) {
        quint64 command = 0;
        if (!r.varint(command) || (command & 7) != 1 || (command >> 3) == 0 ||
                (command >> 3) > 128) return {};
        for (quint64 i = 0; i < (command >> 3); ++i) {
            quint64 dx = 0, dy = 0;
            if (!r.varint(dx) || !r.varint(dy) || dx > 0xffffffffULL || dy > 0xffffffffULL) return {};
            x += zigzag(dx); y += zigzag(dy);
            if (x < -extent || y < -extent || x > 2*extent || y > 2*extent) return {};
            out.append(Point{x, y});
            if (out.size() > 128) return {};
        }
    }
    return out;
}

inline QVariantList layer(const QByteArray &bytes, const Tile &tile,
                          const QGeoCoordinate &center, double radius, double zoom,
                          const QStringList &disabled) {
    Reader r(bytes);
    Field f;
    QByteArray name;
    QVector<QByteArray> features;
    QStringList keys;
    QVector<QVariant> values;
    int extent = 4096;
    while (!r.done()) {
        if (!r.field(f)) return {};
        if (f.number == 1 && f.wire == 2) name = f.bytes;
        else if (f.number == 2 && f.wire == 2) features.append(f.bytes);
        else if (f.number == 3 && f.wire == 2) keys.append(QString::fromUtf8(f.bytes).left(128));
        else if (f.number == 4 && f.wire == 2) values.append(value(f.bytes));
        else if (f.number == 5 && f.wire == 0) {
            if (f.integer < 256 || f.integer > 65536) return {};
            extent = int(f.integer);
        }
        if (features.size() > 40000 || keys.size() > 4096 || values.size() > 40000) return {};
    }
    if (name != "poi") return {};
    QVariantList out;
    for (const QByteArray &feature : features) {
        Reader fr(feature);
        QByteArray tags, geometry;
        quint64 type = 0;
        bool valid = true;
        while (!fr.done()) {
            if (!fr.field(f)) { valid = false; break; }
            if (f.number == 2 && f.wire == 2) tags.append(f.bytes);
            else if (f.number == 3 && f.wire == 0) type = f.integer;
            else if (f.number == 4 && f.wire == 2) geometry.append(f.bytes);
        }
        if (!valid || type != 1 || tags.size() > 4096 || geometry.size() > 4096) continue;
        QVariantMap properties;
        Reader tr(tags);
        while (!tr.done()) {
            quint64 k, v;
            if (!tr.varint(k) || !tr.varint(v) || k >= quint64(keys.size()) ||
                    v >= quint64(values.size())) { valid = false; break; }
            properties.insert(keys.at(int(k)), values.at(int(v)));
        }
        if (!valid) continue;
        if (!disabled.isEmpty() && disabled.contains(LocalPoiGroups::group(properties.value("class").toString(),
                                                    properties.value("subclass").toString()))) continue;
        // Match the normalized local styles' POI rank filter at zoom >= 14.
        bool numeric = false;
        const double rank = properties.value("rank").toDouble(&numeric);
        if (zoom <= 18.0 && (numeric ? rank : 100.0) > std::pow(4.0, zoom - 14.0)) continue;
        QString title = properties.value("name").toString().trimmed();
        QString category = properties.value("subclass").toString().trimmed();
        if (category.isEmpty()) category = properties.value("class").toString().trimmed();
        if (title.isEmpty() && category.isEmpty()) continue;
        const QString nameForLookup = title;
        if (title.isEmpty()) title = QCoreApplication::translate("LocalMapPoi", "Unnamed point of interest");
        category.replace('_', ' ');
        for (const Point &point : points(geometry, extent)) {
            const auto pos = coordinate(tile, extent, point.x, point.y);
            if (!pos.isValid()) continue;
            const double distance = center.distanceTo(pos);
            if (distance > radius) continue;
            const QString id = QStringLiteral("osmscout-map:%1:%2:%3:%4")
                .arg(pos.latitude(), 0, 'f', 5).arg(pos.longitude(), 0, 'f', 5).arg(title, category);
            out.append(QVariantMap{{"id", id}, {"provider", "osmscout"}, {"mapPoi", true},
                {"title", title}, {"mapPoiName", nameForLookup}, {"address", QString()}, {"category", category}, {"resultType", "place"},
                {"lat", pos.latitude()}, {"lng", pos.longitude()}, {"navLat", pos.latitude()},
                {"navLng", pos.longitude()}, {"tapDistance", distance}});
            if (out.size() >= 128) return out;
        }
    }
    return out;
}

inline QVariantList parse(const QByteArray &bytes, const Tile &tile, const QGeoCoordinate &center,
                          double radius, double zoom, bool *decoded = nullptr,
                          const QStringList &disabled = QStringList()) {
    if (decoded) *decoded = false;
    if (bytes.isEmpty() || bytes.size() > MaxTileBytes || !center.isValid()) return {};
    Reader r(bytes);
    Field f;
    QVariantList result;
    while (!r.done()) {
        if (!r.field(f)) return {};
        if (f.number == 3 && f.wire == 2) result.append(layer(f.bytes, tile, center, radius, zoom, disabled));
        if (result.size() > 256) return {};
    }
    if (decoded) *decoded = true;
    return result;
}

inline QVariantList candidates(QVariantList rows) {
    std::sort(rows.begin(), rows.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("tapDistance").toDouble() < b.toMap().value("tapDistance").toDouble();
    });
    QVariantList out;
    QSet<QString> seen;
    for (const QVariant &row : rows) {
        const QString id = row.toMap().value("id").toString();
        if (seen.contains(id)) continue;
        seen.insert(id);
        out.append(row);
        if (out.size() >= 12) break;
    }
    return out;
}
}
