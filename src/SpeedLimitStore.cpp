#include "SpeedLimitStore.h"

#include <QDir>
#include <QDate>
#include <QSet>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

#include "NavGeo.h"

namespace {
const int kHeaderSize = 32;
const int kDirEntry = 16;
// A road counts as "the one we are on" within this distance (GPS error plus
// the simplification of the stored geometry).
const double kMaxPerp = 18.0;
const double kAlignTolerance = 35.0;
const double kAmbiguousDistance = 5.0;
const double kOnewayTolerance = 45.0;
const int kMaxCachedTiles = 24;

qint32 rd32(const uchar *p)
{
    return qint32(quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16) | (quint32(p[3]) << 24));
}

bool readVarint(const uchar *&p, const uchar *end, quint32 &v)
{
    v = 0;
    for (int shift = 0; shift <= 28 && p < end; shift += 7) {
        const uchar b = *p++;
        if (shift == 28 && (b & 0xf0)) return false;
        v |= quint32(b & 0x7f) << shift;
        if (!(b & 0x80)) return true;
    }
    return false;
}

qint32 unzigzag(quint32 v) { return qint32(v >> 1) ^ -qint32(v & 1); }

void putVarint(QByteArray *b, quint32 v)
{
    while (v >= 0x80) {
        b->append(char((v & 0x7f) | 0x80));
        v >>= 7;
    }
    b->append(char(v));
}

void put32(QByteArray *b, qint32 v)
{
    const quint32 u = quint32(v);
    for (int i = 0; i < 4; ++i)
        b->append(char((u >> (8 * i)) & 0xff));
}

qint32 e7(double deg) { return qint32(std::lround(deg * 1e7)); }
}

SpeedLimitStore::SpeedLimitStore() {}

SpeedLimitStore::~SpeedLimitStore() { clear(); }

void SpeedLimitStore::clear()
{
    for (File &f : m_files) {
        if (f.file) {
            if (f.data)
                f.file->unmap(const_cast<uchar *>(f.data));
            delete f.file;
        }
    }
    m_files.clear();
    m_cache.clear();
    m_loose = Tile();
}

bool SpeedLimitStore::validate(const uchar *data, qint64 size, quint32 *date)
{
    if (!data || size < kHeaderSize || memcmp(data, "DRSL", 4) || rd32(data + 4) != 1)
        return false;
    const quint32 tiles = quint32(rd32(data + 8)), day = quint32(rd32(data + 12));
    if (!QDate(int(day/10000), int(day/100%100), int(day%100)).isValid()) return false;
    const qint32 minLat=rd32(data+16), minLng=rd32(data+20), maxLat=rd32(data+24), maxLng=rd32(data+28);
    if (minLat < -900000000 || maxLat > 900000000 || minLng < -1800000000 ||
        maxLng > 1800000000 || minLat > maxLat || minLng > maxLng) return false;
    qint64 next = kHeaderSize + qint64(tiles) * kDirEntry;
    if (next > size) return false;
    QSet<qint64> seen;
    for (quint32 i=0; i<tiles; ++i) {
        const uchar *e=data+kHeaderSize+qint64(i)*kDirEntry;
        const int lat=rd32(e), lng=rd32(e+4);
        const quint32 off=quint32(rd32(e+8)), len=quint32(rd32(e+12));
        if (lat < -900 || lat > 900 || lng < -1800 || lng > 1800 ||
            seen.contains(tileKey(lat,lng)) || off != next || !len || qint64(off)+len > size) return false;
        seen.insert(tileKey(lat,lng));
        next=qint64(off)+len;
        const uchar *q=data+off, *end=data+next;
        while (q<end) {
            if (end-q<3) return false;
            const int limit=*q++, flags=*q++;
            quint32 n;
            if (limit<1 || limit>250 || flags>2 || !readVarint(q,end,n) || n<2 ||
                end-q<8 || qint64(n-1)*2>end-q-8) return false;
            qint64 la=rd32(q), lo=rd32(q+4); q+=8;
            if (la<minLat || la>maxLat || lo<minLng || lo>maxLng) return false;
            for (quint32 j=1; j<n; ++j) {
                quint32 a,b;
                if (!readVarint(q,end,a) || !readVarint(q,end,b)) return false;
                la+=unzigzag(a); lo+=unzigzag(b);
                if (la<minLat || la>maxLat || lo<minLng || lo>maxLng) return false;
            }
        }
    }
    if (next!=size) return false;
    if (date) *date=day;
    return true;
}

bool SpeedLimitStore::validateFile(const QString &path, quint32 *date)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size()<kHeaderSize) return false;
    const uchar *data=f.map(0,f.size());
    return validate(data,f.size(),date);
}

void SpeedLimitStore::load(const QString &dir)
{
    QStringList paths;
    if (!dir.isEmpty())
        for (const QString &name : QDir(dir).entryList(QStringList() << QStringLiteral("*.drsl"), QDir::Files))
            paths.append(QDir(dir).filePath(name));
    loadFiles(paths);
}

void SpeedLimitStore::loadFiles(const QStringList &paths)
{
    clear();
    for (const QString &path : paths) {
        File f;
        f.file = new QFile(path);
        if (!f.file->open(QIODevice::ReadOnly) || f.file->size()<kHeaderSize) {
            delete f.file;
            continue;
        }
        f.size=f.file->size();
        f.data=f.file->map(0,f.size);
        if (!validate(f.data,f.size)) {
            if (f.data) f.file->unmap(const_cast<uchar *>(f.data));
            delete f.file;
            continue;
        }
        const quint32 tiles=quint32(rd32(f.data+8));
        for (quint32 i=0;i<tiles;++i) {
            const uchar *e=f.data+kHeaderSize+qint64(i)*kDirEntry;
            f.dir.insert(tileKey(rd32(e),rd32(e+4)),qMakePair(quint32(rd32(e+8)),quint32(rd32(e+12))));
        }
        m_files.append(f);
    }
}

bool SpeedLimitStore::loadJson(const QByteArray &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject() || !doc.object().value(QStringLiteral("ways")).isArray())
        return false;
    clear();
    for (const QJsonValue &v : doc.object().value(QStringLiteral("ways")).toArray()) {
        const QJsonObject o = v.toObject();
        QVector<double> lat, lng;
        for (const QJsonValue &p : o.value(QStringLiteral("points")).toArray()) {
            lat.append(p.toArray().at(0).toDouble());
            lng.append(p.toArray().at(1).toDouble());
        }
        addWay(&m_loose, o.value(QStringLiteral("limit")).toInt(), o.value(QStringLiteral("flags")).toInt(), lat, lng);
    }
    return true;
}

void SpeedLimitStore::addWay(Tile *t, int limit, int flags, const QVector<double> &lat, const QVector<double> &lng)
{
    if (lat.size() < 2 || limit <= 0 || limit > 250)
        return;
    Way w;
    w.limit = quint8(limit);
    w.flags = quint8(flags);
    w.first = t->pts.size() / 2;
    w.count = lat.size();
    w.minLat = w.maxLat = float(lat[0]);
    w.minLng = w.maxLng = float(lng[0]);
    for (int i = 0; i < lat.size(); ++i) {
        t->pts.append(e7(lat[i]));
        t->pts.append(e7(lng[i]));
        w.minLat = qMin(w.minLat, float(lat[i]));
        w.maxLat = qMax(w.maxLat, float(lat[i]));
        w.minLng = qMin(w.minLng, float(lng[i]));
        w.maxLng = qMax(w.maxLng, float(lng[i]));
    }
    t->ways.append(w);
}

void SpeedLimitStore::decodeTile(const uchar *p, quint32 length, Tile *out)
{
    const uchar *end = p + length;
    while (p + 3 <= end) {
        const int limit = *p++;
        const int flags = *p++;
        quint32 n;
        if (!readVarint(p, end, n) || n < 2 || end - p < 8)
            break;
        QVector<double> lat, lng;
        qint32 la = rd32(p), lo = rd32(p + 4);
        p += 8;
        lat.append(la / 1e7);
        lng.append(lo / 1e7);
        for (quint32 i = 1; i < n && p < end; ++i) {
            quint32 a, b;
            if (!readVarint(p, end, a) || !readVarint(p, end, b)) return;
            la = qint32(qint64(la) + unzigzag(a));
            lo = qint32(qint64(lo) + unzigzag(b));
            lat.append(la / 1e7);
            lng.append(lo / 1e7);
        }
        addWay(out, limit, flags, lat, lng);
    }
}

const SpeedLimitStore::Tile *SpeedLimitStore::tile(int tileLat, int tileLng)
{
    const qint64 key = tileKey(tileLat, tileLng);
    const auto it = m_cache.constFind(key);
    if (it != m_cache.constEnd())
        return &it.value();
    Tile t;
    bool found = false;
    for (const File &f : m_files) {
        const auto d = f.dir.constFind(key);
        if (d == f.dir.constEnd())
            continue;
        decodeTile(f.data + d.value().first, d.value().second, &t);
        found = true;
    }
    if (!found)
        return nullptr;
    if (m_cache.size() >= kMaxCachedTiles)
        m_cache.clear();
    return &m_cache.insert(key, t).value();
}

void SpeedLimitStore::search(const Tile &t, double lat, double lng, double headingDeg, double *distances) const
{
    const double pad = 0.0003;   // ~30 m
    for (const Way &w : t.ways) {
        if (lat < w.minLat - pad || lat > w.maxLat + pad || lng < w.minLng - pad || lng > w.maxLng + pad)
            continue;
        for (int i = 0; i + 1 < w.count; ++i) {
            const qint32 *a = &t.pts[(w.first + i) * 2];
            const qint32 *b = &t.pts[(w.first + i + 1) * 2];
            const double aLat = a[0] / 1e7, aLng = a[1] / 1e7, bLat = b[0] / 1e7, bLng = b[1] / 1e7;
            const NavGeo::Projection p = NavGeo::projectOntoSegment(lat, lng, aLat, aLng, bLat, bLng);
            if (p.perpDistance > kMaxPerp || p.perpDistance >= distances[w.limit])
                continue;
            if (headingDeg >= 0) {
                const double seg = NavGeo::bearingDegrees(aLat, aLng, bLat, bLng);
                const double fwd = NavGeo::angleDiff(headingDeg, seg);
                const double bwd = 180.0 - fwd;
                if (w.flags == 1 ? fwd > kOnewayTolerance
                    : w.flags == 2 ? bwd > kOnewayTolerance
                    : (fwd > kAlignTolerance && bwd > kAlignTolerance))
                    continue;
            }
            distances[w.limit] = p.perpDistance;
        }
    }
}

int SpeedLimitStore::lookup(double lat, double lng, double headingDeg)
{
    double distances[251];
    for (double &d : distances) d = 1e9;
    search(m_loose, lat, lng, headingDeg, distances);
    const int tLat = int(std::floor(lat * 10.0)), tLng = int(std::floor(lng * 10.0));
    // Ways are filed under the tile of their first point, so a road starting
    // in the next tile can still pass through this one: look at neighbours
    // when close to a border.
    const double fLat = lat * 10.0 - tLat, fLng = lng * 10.0 - tLng;
    for (int dLat = -1; dLat <= 1; ++dLat) {
        for (int dLng = -1; dLng <= 1; ++dLng) {
            if ((dLat < 0 && fLat > 0.02) || (dLat > 0 && fLat < 0.98)
                || (dLng < 0 && fLng > 0.02) || (dLng > 0 && fLng < 0.98))
                continue;
            if (const Tile *t = tile(tLat + dLat, tLng + dLng)) {
                search(*t, lat, lng, headingDeg, distances);
            }
        }
    }
    int limit = 0;
    double best = 1e9;
    for (int i = 1; i <= 250; ++i) {
        if (distances[i] < best) { best = distances[i]; limit = i; }
    }
    if (!limit) return 0;
    // Different limits on equally plausible nearby roads: do not guess.
    for (int i = 1; i <= 250; ++i)
        if (i != limit && distances[i] <= best + kAmbiguousDistance)
            return 0;
    return limit;
}

QByteArray SpeedLimitStore::encode(const QVector<LimitWay> &ways, quint32 date)
{
    QHash<qint64, QByteArray> tiles;
    QVector<qint64> order;
    qint32 minLat = 0, minLng = 0, maxLat = 0, maxLng = 0;
    bool first = true;
    for (const LimitWay &w : ways) {
        if (w.lat.size() < 2)
            continue;
        const qint64 key = tileKey(int(std::floor(w.lat[0] * 10.0)), int(std::floor(w.lng[0] * 10.0)));
        if (!tiles.contains(key))
            order.append(key);
        QByteArray &b = tiles[key];
        b.append(char(w.limit));
        b.append(char(w.flags));
        putVarint(&b, quint32(w.lat.size()));
        qint32 la = e7(w.lat[0]), lo = e7(w.lng[0]);
        put32(&b, la);
        put32(&b, lo);
        for (int i = 1; i < w.lat.size(); ++i) {
            const qint32 nla = e7(w.lat[i]), nlo = e7(w.lng[i]);
            const qint32 dla = nla - la, dlo = nlo - lo;
            putVarint(&b, quint32((dla << 1) ^ (dla >> 31)));
            putVarint(&b, quint32((dlo << 1) ^ (dlo >> 31)));
            la = nla;
            lo = nlo;
        }
        for (int i = 0; i < w.lat.size(); ++i) {
            const qint32 a = e7(w.lat[i]), b2 = e7(w.lng[i]);
            if (first) { minLat = maxLat = a; minLng = maxLng = b2; first = false; }
            minLat = qMin(minLat, a); maxLat = qMax(maxLat, a);
            minLng = qMin(minLng, b2); maxLng = qMax(maxLng, b2);
        }
    }
    QByteArray out("DRSL", 4);
    put32(&out, 1);
    put32(&out, qint32(order.size()));
    put32(&out, qint32(date));
    put32(&out, minLat);
    put32(&out, minLng);
    put32(&out, maxLat);
    put32(&out, maxLng);
    quint32 offset = quint32(kHeaderSize + order.size() * kDirEntry);
    for (qint64 key : order) {
        put32(&out, qint32(key / 4000 - 900));
        put32(&out, qint32(key % 4000 - 1800));
        put32(&out, qint32(offset));
        put32(&out, qint32(tiles[key].size()));
        offset += quint32(tiles[key].size());
    }
    for (qint64 key : order)
        out.append(tiles[key]);
    return out;
}
