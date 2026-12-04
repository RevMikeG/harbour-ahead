#include "SignPacks.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDate>
#include <QRegularExpression>
#include <QUuid>
#include <QSet>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QTimer>
#include <algorithm>
#include <cmath>

#include "NavGeo.h"

namespace {
const char kBaseUrl[] = "https://github.com/RevMikeG/harbour-ahead/releases/download/signpacks/";
const char kMagic[] = "DRSP";
const int kHeaderSize = 32;
const int kRecordSize = 12;
// A pack covers its sign bounding box plus this margin (degrees), so roads at
// the edge of a country still count as covered.
const double kCoverMargin = 0.05;
bool safeId(const QString &id) { return QRegularExpression(QStringLiteral("^[a-zA-Z0-9_-]{1,64}$")).match(id).hasMatch(); }
bool validHash(const QString &sha) { return QRegularExpression(QStringLiteral("^[a-fA-F0-9]{64}$")).match(sha).hasMatch(); }
bool validDate(quint32 d) { return QDate(int(d/10000),int(d/100%100),int(d%100)).isValid(); }
QString generationPath(const QString &root,const QString &id,const QString &generation) { return QDir(root).filePath(QStringLiteral("generations/")+id+QLatin1Char('/')+generation); }
bool validGeneration(const QString &g) { return QRegularExpression(QStringLiteral("^[a-f0-9-]{36}$")).match(g).hasMatch(); }

void put32(QByteArray *b, qint32 v)
{
    const quint32 u = quint32(v);
    b->append(char(u & 0xff));
    b->append(char((u >> 8) & 0xff));
    b->append(char((u >> 16) & 0xff));
    b->append(char((u >> 24) & 0xff));
}

qint32 get32(const char *p)
{
    const unsigned char *u = reinterpret_cast<const unsigned char *>(p);
    return qint32(quint32(u[0]) | (quint32(u[1]) << 8) | (quint32(u[2]) << 16) | (quint32(u[3]) << 24));
}

quint8 kindFromString(const QString &s)
{
    if (s == QLatin1String("stop")) return Sign::Stop;
    if (s == QLatin1String("giveWay")) return Sign::GiveWay;
    if (s == QLatin1String("camera")) return Sign::Camera;
    return 0;
}

void fillBounds(const QVector<Sign> &signs, SignPacks::Header *h)
{
    h->count = quint32(signs.size());
    if (signs.isEmpty())
        return;
    h->minLat = h->maxLat = signs.first().latE7;
    h->minLng = h->maxLng = signs.first().lngE7;
    for (const Sign &s : signs) {
        h->minLat = qMin(h->minLat, s.latE7);
        h->maxLat = qMax(h->maxLat, s.latE7);
        h->minLng = qMin(h->minLng, s.lngE7);
        h->maxLng = qMax(h->maxLng, s.lngE7);
    }
}
}

SignPacks::SignPacks(const QString &dir, QObject *parent)
    : QObject(parent), m_dir(dir)
{
    loadInstalled();
}

bool SignPacks::parsePack(const QByteArray &data, Header *header, QVector<Sign> *signs)
{
    if (data.size() < kHeaderSize || !data.startsWith(kMagic))
        return false;
    const char *p = data.constData();
    if (get32(p + 4) != 1)
        return false;
    Header h;
    h.count = quint32(get32(p + 8));
    h.date = quint32(get32(p + 12));
    h.minLat = get32(p + 16);
    h.minLng = get32(p + 20);
    h.maxLat = get32(p + 24);
    h.maxLng = get32(p + 28);
    if (qint64(data.size()) != qint64(kHeaderSize) + qint64(h.count) * kRecordSize)
        return false;
    if (!validDate(h.date) || h.minLat < -900000000 || h.maxLat > 900000000 || h.minLng < -1800000000 || h.maxLng > 1800000000 || h.minLat > h.maxLat || h.minLng > h.maxLng) return false;
    QVector<Sign> parsed;
    {
        if (signs) parsed.reserve(int(h.count));
        const char *r = p + kHeaderSize;
        for (quint32 i = 0; i < h.count; ++i, r += kRecordSize) {
            Sign s;
            s.latE7 = get32(r);
            s.lngE7 = get32(r + 4);
            s.kind = quint8(r[8]);
            const quint8 b = quint8(r[9]);
            s.bearing = b == 255 ? qint16(-1) : qint16(b * 2);
            s.maxspeed = quint8(r[10]);
            if (s.kind < Sign::Stop || s.kind > Sign::Camera || (b > 179 && b != 255) || quint8(r[11]) != 0 || s.latE7 < h.minLat || s.latE7 > h.maxLat || s.lngE7 < h.minLng || s.lngE7 > h.maxLng) return false;
            if (signs) parsed.append(s);
        }
    }
    if (signs) *signs = parsed;
    if (header)
        *header = h;
    return true;
}

QByteArray SignPacks::buildPack(const QVector<Sign> &signs, quint32 date)
{
    Header h;
    fillBounds(signs, &h);
    QByteArray out;
    out.reserve(kHeaderSize + signs.size() * kRecordSize);
    out.append(kMagic, 4);
    put32(&out, 1);
    put32(&out, qint32(h.count));
    put32(&out, qint32(date));
    put32(&out, h.minLat);
    put32(&out, h.minLng);
    put32(&out, h.maxLat);
    put32(&out, h.maxLng);
    for (const Sign &s : signs) {
        put32(&out, s.latE7);
        put32(&out, s.lngE7);
        out.append(char(s.kind));
        out.append(char(s.bearing < 0 ? 255 : (s.bearing % 360) / 2));
        out.append(char(s.maxspeed));
        out.append(char(0));
    }
    return out;
}

bool SignPacks::parseJsonPack(const QByteArray &json, Header *header, QVector<Sign> *signs)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject() || !doc.object().value(QStringLiteral("signs")).isArray())
        return false;
    QVector<Sign> out;
    const QJsonArray arr = doc.object().value(QStringLiteral("signs")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Sign s;
        s.kind = kindFromString(o.value(QStringLiteral("kind")).toString());
        if (!s.kind)
            continue;
        s.latE7 = qint32(std::lround(o.value(QStringLiteral("lat")).toDouble() * 1e7));
        s.lngE7 = qint32(std::lround(o.value(QStringLiteral("lng")).toDouble() * 1e7));
        s.bearing = o.contains(QStringLiteral("bearing"))
                        ? qint16(((o.value(QStringLiteral("bearing")).toInt() % 360) + 360) % 360)
                        : qint16(-1);
        s.maxspeed = quint8(o.value(QStringLiteral("maxspeed")).toInt());
        out.append(s);
    }
    if (header) {
        fillBounds(out, header);
        header->date = 20000101;
    }
    if (signs)
        *signs = out;
    return true;
}

void SignPacks::setFixtureDir(const QString &dir)
{
    m_fixtureDir = dir;
    if (dir.isEmpty())
        return;
    // Fixture mode never touches the real pack folder.
    m_dir.clear();
    m_installed.clear();
    QFile f(dir + QStringLiteral("/signpack_test.json"));
    if (f.open(QIODevice::ReadOnly)) {
        Installed inst;
        if (parseJsonPack(f.readAll(), &inst.header, &inst.signs))
            m_installed.insert(QStringLiteral("test"), inst);
    }
    QFile lim(dir + QStringLiteral("/speedlimits_test.json"));
    if (lim.open(QIODevice::ReadOnly))
        m_limits.loadJson(lim.readAll());
    rebuildGrid();
    emit changed();
    emit dataChanged();
}

QString SignPacks::activeDirectory(const QString &id) const
{
    QFile f(QDir(m_dir).filePath(id+QStringLiteral(".active")));
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QString generation=QString::fromLatin1(f.read(80)).trimmed();
    return validGeneration(generation) ? generationPath(m_dir,id,generation) : QString();
}

bool SignPacks::hasLimits(const QString &id) const
{
    return m_limitPaths.contains(id);
}

void SignPacks::loadInstalled()
{
    if (m_dir.isEmpty()) return;
    m_installed.clear();
    m_limitPaths.clear();
    const QDir root(m_dir);
    QSet<QString> ids;
    for (const QString &name : root.entryList(QStringList()<<QStringLiteral("*.drsp"),QDir::Files))
        ids.insert(name.left(name.size()-5));
    for (const QString &name : root.entryList(QStringList()<<QStringLiteral("*.active"),QDir::Files))
        ids.insert(name.left(name.size()-7));
    for (const QString &id : ids) {
        if (!safeId(id)) continue;
        const bool hasPointer=root.exists(id+QStringLiteral(".active"));
        const QString active=activeDirectory(id);
        // Never silently fall back to an older legacy pair when a pointer exists.
        if (hasPointer && active.isEmpty()) continue;
        const QDir dir(active.isEmpty()?m_dir:active);
        QFile f(dir.filePath(id+QStringLiteral(".drsp")));
        Installed inst;
        if (!f.open(QIODevice::ReadOnly) || !parsePack(f.readAll(),&inst.header,&inst.signs)) continue;
        const QString limits=dir.filePath(id+QStringLiteral(".drsl"));
        quint32 date=0;
        if (QFile::exists(limits) && SpeedLimitStore::validateFile(limits,&date) && date==inst.header.date)
            m_limitPaths.insert(id,limits);
        else if (hasPointer && QFile::exists(limits))
            continue;
        m_installed.insert(id,inst);
    }
    rebuildGrid();
    m_limits.loadFiles(m_limitPaths.values());
}

bool SignPacks::activatePair(const QString &id,const QString &generation,quint32 date,bool wantsLimits)
{
    if (m_dir.isEmpty() || !safeId(id) || !validGeneration(generation)) return false;
    const QDir dir(generationPath(m_dir,id,generation));
    QFile camera(dir.filePath(id+QStringLiteral(".drsp")));
    Installed inst;
    if (!camera.open(QIODevice::ReadOnly) || !parsePack(camera.readAll(),&inst.header,&inst.signs) || inst.header.date!=date)
        return false;
    const QString limits=dir.filePath(id+QStringLiteral(".drsl"));
    quint32 limitDate=0;
    if (wantsLimits ? (!SpeedLimitStore::validateFile(limits,&limitDate) || limitDate!=date) : QFile::exists(limits))
        return false;
    const QString old=activeDirectory(id);
    QSaveFile pointer(QDir(m_dir).filePath(id+QStringLiteral(".active")));
    const QByteArray bytes=generation.toLatin1();
    if (!pointer.open(QIODevice::WriteOnly) || pointer.write(bytes)!=bytes.size() || !pointer.commit()) return false;
    m_installed.insert(id,inst);
    if (wantsLimits) m_limitPaths.insert(id,limits); else m_limitPaths.remove(id);
    rebuildGrid();
    m_limits.loadFiles(m_limitPaths.values());
    // Old mapped files have now been released. Leave legacy files for rollback.
    if (!old.isEmpty() && old!=dir.path()) QDir(old).removeRecursively();
    emit dataChanged();
    return true;
}

qint64 SignPacks::cellKey(double lat, double lng)
{
    const qint64 ila = qint64(std::floor(lat * 100.0)) + 9000;
    const qint64 iln = qint64(std::floor(lng * 100.0)) + 18000;
    return ila * 40000 + iln;
}

void SignPacks::rebuildGrid()
{
    m_all.clear();
    m_grid.clear();
    for (auto it = m_installed.constBegin(); it != m_installed.constEnd(); ++it)
        m_all += it.value().signs;
    for (int i = 0; i < m_all.size(); ++i)
        m_grid[cellKey(m_all[i].lat(), m_all[i].lng())].append(i);
}

bool SignPacks::covers(double lat, double lng) const
{
    for (auto it = m_installed.constBegin(); it != m_installed.constEnd(); ++it) {
        const Header &h = it.value().header;
        if (lat >= h.minLat / 1e7 - kCoverMargin && lat <= h.maxLat / 1e7 + kCoverMargin
            && lng >= h.minLng / 1e7 - kCoverMargin && lng <= h.maxLng / 1e7 + kCoverMargin)
            return true;
    }
    return false;
}

QVector<Sign> SignPacks::near(double lat, double lng, double radiusM) const
{
    QVector<Sign> out;
    if (m_all.isEmpty())
        return out;
    const double dLat = radiusM / 111320.0;
    const double dLng = radiusM / (111320.0 * std::max(0.2, std::cos(lat * M_PI / 180.0)));
    const qint64 la0 = qint64(std::floor((lat - dLat) * 100.0)), la1 = qint64(std::floor((lat + dLat) * 100.0));
    const qint64 ln0 = qint64(std::floor((lng - dLng) * 100.0)), ln1 = qint64(std::floor((lng + dLng) * 100.0));
    for (qint64 la = la0; la <= la1; ++la) {
        for (qint64 ln = ln0; ln <= ln1; ++ln) {
            const auto it = m_grid.constFind((la + 9000) * 40000 + (ln + 18000));
            if (it == m_grid.constEnd())
                continue;
            for (int idx : it.value()) {
                const Sign &s = m_all.at(idx);
                if (NavGeo::metersBetween(lat, lng, s.lat(), s.lng()) <= radiusM)
                    out.append(s);
            }
        }
    }
    return out;
}

bool SignPacks::install(const QString &id, const QByteArray &data, bool json)
{
    if (!safeId(id)) return false;
    Installed inst;
    const bool ok = json ? parseJsonPack(data, &inst.header, &inst.signs)
                         : parsePack(data, &inst.header, &inst.signs);
    if (!ok)
        return false;
    if (!m_dir.isEmpty() && !json) {
        QDir().mkpath(m_dir);
        QSaveFile f(m_dir + QLatin1Char('/') + id + QStringLiteral(".drsp"));
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
            return false;
    }
    m_installed.insert(id, inst);
    rebuildGrid();
    emit changed();
    emit dataChanged();
    return true;
}

void SignPacks::remove(const QString &id)
{
    if (!safeId(id) || m_progress.contains(id) || !m_installed.contains(id)) return;
    if (!m_dir.isEmpty()) {
        const QDir root(m_dir);
        // Remove legacy files first so deleting the pointer cannot resurrect them.
        for (const QString &suffix : {QStringLiteral(".drsp"),QStringLiteral(".drsl")}) {
            const QString path=root.filePath(id+suffix);
            if (QFile::exists(path) && !QFile::remove(path)) { emit error(tr("Couldn't remove road data.")); return; }
        }
        const QString pointer=root.filePath(id+QStringLiteral(".active"));
        if (QFile::exists(pointer) && !QFile::remove(pointer)) { emit error(tr("Couldn't remove road data.")); return; }
    }
    m_installed.remove(id);
    m_limitPaths.remove(id);
    m_limits.loadFiles(m_limitPaths.values());
    if (!m_dir.isEmpty()) QDir(QDir(m_dir).filePath(QStringLiteral("generations/")+id)).removeRecursively();
    rebuildGrid();
    emit changed();
    emit dataChanged();
}

QVariantList SignPacks::packs() const
{
    QHash<QString, QVariantMap> byId;
    for (const IndexEntry &e : m_index) {
        QVariantMap m;
        m[QStringLiteral("id")] = e.id;
        m[QStringLiteral("name")] = e.name;
        m[QStringLiteral("continent")] = e.continent;
        m[QStringLiteral("bytes")] = e.bytes + e.limitsBytes;
        m[QStringLiteral("count")] = e.count;
        m[QStringLiteral("date")] = e.date;
        byId.insert(e.id, m);
    }
    for (auto it = m_installed.constBegin(); it != m_installed.constEnd(); ++it) {
        QVariantMap m = byId.value(it.key());
        if (m.isEmpty()) {
            m[QStringLiteral("id")] = it.key();
            m[QStringLiteral("name")] = it.key();
            m[QStringLiteral("bytes")] = qint64(kHeaderSize) + qint64(it.value().header.count) * kRecordSize;
            m[QStringLiteral("count")] = it.value().header.count;
            m[QStringLiteral("date")] = it.value().header.date;
        }
        m[QStringLiteral("installed")] = true;
        bool wantsLimits = false;
        for (const IndexEntry &e : m_index) {
            if (e.id == it.key())
                wantsLimits = e.limitsBytes > 0;
        }
        m[QStringLiteral("updateAvailable")] = m.value(QStringLiteral("date")).toUInt() > it.value().header.date
                                               || (wantsLimits && !hasLimits(it.key()));
        byId.insert(it.key(), m);
    }
    QVariantList out;
    for (auto it = byId.constBegin(); it != byId.constEnd(); ++it) {
        QVariantMap m = it.value();
        if (!m.contains(QStringLiteral("installed"))) {
            m[QStringLiteral("installed")] = false;
            m[QStringLiteral("updateAvailable")] = false;
        }
        m[QStringLiteral("progress")] = m_progress.value(it.key(), -1.0);
        out.append(m);
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("name")).toString().localeAwareCompare(
                   b.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    return out;
}

void SignPacks::setStatus(const QString &s)
{
    m_status = s;
    emit changed();
}

QNetworkRequest SignPacks::request(const QString &file) const
{
    QNetworkRequest req(QUrl(QString::fromLatin1(kBaseUrl) + file));
    req.setRawHeader("User-Agent", QByteArrayLiteral("harbour-driver sign packs"));
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
#else
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
#endif
    return req;
}

void SignPacks::refreshIndex()
{
    if (m_refreshing)
        return;
    auto apply = [this](const QByteArray &body) {
        m_index.clear();
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        const QJsonArray arr = doc.object().value(QStringLiteral("packs")).toArray();
        for (const QJsonValue &v : arr) {
            const QJsonObject o = v.toObject();
            IndexEntry e;
            e.id = o.value(QStringLiteral("id")).toString();
            if (!safeId(e.id))
                continue;
            e.name = o.value(QStringLiteral("name")).toString(e.id);
            e.continent = o.value(QStringLiteral("continent")).toString();
            e.bytes = qint64(o.value(QStringLiteral("bytes")).toDouble());
            e.count = quint32(o.value(QStringLiteral("count")).toDouble());
            e.date = quint32(o.value(QStringLiteral("date")).toDouble());
            e.sha256 = o.value(QStringLiteral("sha256")).toString();
            e.limitsBytes = qint64(o.value(QStringLiteral("limitsBytes")).toDouble());
            e.limitsSha256 = o.value(QStringLiteral("limitsSha256")).toString();
            if (!fixtureMode() && (e.bytes<kHeaderSize || e.bytes>2147483647LL || !validHash(e.sha256) || !validDate(e.date) || e.bytes!=kHeaderSize+qint64(e.count)*kRecordSize || e.limitsBytes<0 || e.limitsBytes>4294967295LL || (e.limitsBytes>0 && (e.limitsBytes<32 || !validHash(e.limitsSha256))))) continue;
            m_index.append(e);
        }
        m_status = m_index.isEmpty() ? tr("No sign data has been published yet") : QString();
    };

    if (fixtureMode()) {
        QFile f(m_fixtureDir + QStringLiteral("/signpacks_index.json"));
        if (f.open(QIODevice::ReadOnly))
            apply(f.readAll());
        emit changed();
        return;
    }

    m_refreshing = true;
    setStatus(QString());
    QNetworkReply *reply = m_nam.get(request(QStringLiteral("index.json")));
    QTimer::singleShot(20000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply, apply]() {
        reply->deleteLater();
        m_refreshing = false;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && code >= 200 && code < 300) {
            apply(reply->readAll());
            emit changed();
        } else if (code == 404) {
            m_index.clear();
            setStatus(tr("No sign data has been published yet"));
        } else {
            setStatus(tr("Couldn't load the country list. Check your connection."));
        }
    });
}

void SignPacks::download(const QString &id)
{
    if (m_replies.value(id) || m_progress.contains(id))
        return;
    const IndexEntry *entry = nullptr;
    for (const IndexEntry &e : m_index) {
        if (e.id == id)
            entry = &e;
    }
    if (!entry)
        return;

    if (fixtureMode()) {
        // No network in fixture mode: animate a short progress run, then mark
        // the pack installed (empty, in memory only).
        m_progress[id] = 0.0;
        emit changed();
        QTimer *t = new QTimer(this);
        t->setInterval(200);
        connect(t, &QTimer::timeout, this, [this, id, t]() {
            const double p = m_progress.value(id) + 0.25;
            if (p < 1.0) {
                m_progress[id] = p;
                emit changed();
                return;
            }
            t->deleteLater();
            m_progress.remove(id);
            install(id, buildPack(QVector<Sign>(), 20250101));
        });
        t->start();
        return;
    }

    if (m_dir.isEmpty())
        return;
    Download d;
    d.entry=*entry;
    d.generation=QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}'));
    m_downloads.insert(id,d);
    m_progress[id] = 0.0;
    emit changed();
    startFile(id, QStringLiteral(".drsp"));
}

void SignPacks::failDownload(const QString &id,const QString &message)
{
    const auto d=m_downloads.take(id);
    if (!d.generation.isEmpty()) QDir(generationPath(m_dir,id,d.generation)).removeRecursively();
    m_replies.remove(id);
    m_progress.remove(id);
    m_status=message;
    emit changed();
    emit error(message);
}

void SignPacks::startFile(const QString &id,const QString &suffix)
{
    auto &d=m_downloads[id];
    const QString stage=generationPath(m_dir,id,d.generation);
    if (!QDir().mkpath(stage)) { failDownload(id,tr("Couldn't save the file.")); return; }
    auto *file=new QSaveFile(QDir(stage).filePath(id+suffix),this);
    file->setDirectWriteFallback(false);
    if (!file->open(QIODevice::WriteOnly)) { file->deleteLater(); failDownload(id,tr("Couldn't save the file.")); return; }
    const bool second=suffix==QLatin1String(".drsl"), twoParts=d.entry.limitsBytes>0;
    const qint64 expected=second?d.entry.limitsBytes:d.entry.bytes;
    d.written=0; d.writeFailed=false;
    auto *reply=m_nam.get(request(id+suffix));
    m_replies[id]=reply;
    auto *idle=new QTimer(reply);
    idle->setSingleShot(true); idle->setInterval(30000);
    connect(idle,&QTimer::timeout,reply,&QNetworkReply::abort);
    idle->start();
    auto drain=[this,id,file,reply,expected]() {
        auto &d=m_downloads[id];
        const QByteArray chunk=reply->readAll();
        if (d.writeFailed || chunk.size()>expected-d.written || file->write(chunk)!=chunk.size()) {
            d.writeFailed=true;
            return false;
        }
        d.written+=chunk.size();
        return true;
    };
    connect(reply,&QNetworkReply::readyRead,this,[drain,reply,idle]() {
        if (!drain()) { reply->abort(); return; }
        idle->start();
    });
    connect(reply,&QNetworkReply::downloadProgress,this,[this,id,idle,second,twoParts,expected](qint64 got,qint64) {
        idle->start();
        double p=qBound(0.0,double(got)/double(expected),1.0);
        if (twoParts) p=second?0.5+p/2:p/2;
        if (p-m_progress.value(id)>=0.01) { m_progress[id]=p; emit changed(); }
    });
    connect(reply,&QNetworkReply::finished,this,[this,id,suffix,reply,file,drain]() {
        drain();
        finishDownload(id,suffix,reply,file);
    });
}

void SignPacks::finishDownload(const QString &id,const QString &suffix,QNetworkReply *reply,QSaveFile *file)
{
    reply->deleteLater();
    m_replies.remove(id);
    const auto d=m_downloads.value(id);
    const bool limits=suffix==QLatin1String(".drsl");
    const qint64 expected=limits?d.entry.limitsBytes:d.entry.bytes;
    const QString sha=limits?d.entry.limitsSha256:d.entry.sha256;
    const int code=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error()!=QNetworkReply::NoError || code!=200 || d.writeFailed || d.written!=expected) {
        file->cancelWriting(); file->deleteLater();
        failDownload(id,tr("Download incomplete or could not be saved. Existing data kept.")); return;
    }
    const QString path=file->fileName();
    const bool committed=file->commit();
    file->deleteLater();
    QFile input(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    bool ok=committed && input.open(QIODevice::ReadOnly) && input.size()==expected && hash.addData(&input) && hash.result().toHex()==sha.toLatin1().toLower();
    input.close();
    if (ok && limits) {
        quint32 date=0;
        ok=SpeedLimitStore::validateFile(path,&date) && date==d.entry.date;
    } else if (ok) {
        Header h;
        ok=input.open(QIODevice::ReadOnly) && parsePack(input.readAll(),&h,nullptr) && h.date==d.entry.date && h.count==d.entry.count;
        input.close();
    }
    if (!ok) { failDownload(id,tr("Road data failed validation. Existing data kept.")); return; }
    if (!limits && d.entry.limitsBytes>0) { startFile(id,QStringLiteral(".drsl")); return; }
    if (!activatePair(id,d.generation,d.entry.date,d.entry.limitsBytes>0)) {
        failDownload(id,tr("Couldn't activate road data. Existing data kept.")); return;
    }
    m_downloads.remove(id);
    m_progress.remove(id);
    m_status.clear();
    emit changed();
}
