#include "TrafficIncidents.h"
#include "AppSettings.h"
#include "HereClient.h"
#include "NavGeo.h"
#include <algorithm>
#include <QUrlQuery>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QNetworkRequest>
#include <QSet>
#include <QDateTime>
#include <QtMath>
#include <cmath>
namespace {
constexpr int intervalMs = 300000;
constexpr int monthlyCap = 2400;
constexpr double aheadMetres = 80467.2;
QString category(int c) {
    switch(c) {
    case 1: return QStringLiteral("accident");
    case 2: case 3: case 4: case 5: case 10: case 11: return QStringLiteral("hazard");
    case 6: return QStringLiteral("congestion");
    case 7: return QStringLiteral("lane_restriction");
    case 8: return QStringLiteral("closure");
    case 9: return QStringLiteral("roadworks");
    default: return QString();
    }
}
bool validPoint(const QJsonValue &v) {
    auto a = v.toArray();
    return a.size() >= 2 && a.at(0).isDouble() && a.at(1).isDouble()
        && qAbs(a.at(0).toDouble()) <= 180 && qAbs(a.at(1).toDouble()) <= 90;
}
}
TrafficIncidents::TrafficIncidents(AppSettings *settings, HereClient *client, QObject *parent)
    : QObject(parent), m_settings(settings), m_client(client) {


    for (auto *feed : {&m_nhSpeeds, &m_nhClosures}) {
        feed->expiry.setSingleShot(true);

        connect(&feed->expiry, &QTimer::timeout,
                this, [this, feed] {
            feed->items.clear();
            feed->status = QStringLiteral("expired");
            emit nhRestrictionsChanged();
        });
    }

    m_streetWorks.expiry.setSingleShot(true);
    connect(&m_streetWorks.expiry,&QTimer::timeout,this,[this] {
        m_streetWorks.items.clear();
        m_streetWorks.status=QStringLiteral("expired");
        emit streetWorksChanged();
    });
    m_nhVmsExpiry.setSingleShot(true);

    connect(&m_nhVmsExpiry, &QTimer::timeout, this, [this] {
        m_nhVmsItems.clear();
        m_nhVmsStatus = QStringLiteral("expired");
        emit nhVmsChanged();
    });

    m_ukExpiry.setSingleShot(true);
    connect(&m_ukExpiry,&QTimer::timeout,this,[this] {
        m_ukSignals.clear(); m_ukFused.clear(); m_ukStatus=QStringLiteral("expired"); emit ukTrafficChanged();
    });
    m_ntisExpiry.setSingleShot(true);
    connect(&m_ntisExpiry,&QTimer::timeout,this,[this] {
        m_ntisItems.clear(); emit changed();
    });
    m_expiry.setSingleShot(true);
    connect(&m_expiry, &QTimer::timeout, this, [this] {
        const auto now=QDateTime::currentDateTimeUtc();
        QVariantList fresh;
        qint64 next=600000;
        for (const auto &v:m_items) {
            const auto end=QDateTime::fromString(v.toMap().value("endTime").toString(),Qt::ISODate);
            if (!end.isValid() || end<=now) continue;
            fresh.append(v); next=qMin(next,now.msecsTo(end));
        }
        m_items=fresh; m_freeItems.clear();
        if (fresh.isEmpty()) m_status=QStringLiteral("expired");
        else m_expiry.start(int(qMax(qint64(1),next)));
        emit changed(); emit freeDriveChanged();
    });
    connect(settings, &AppSettings::privateTrafficChanged, this, [this] {
        if (m_testReply) m_testReply->abort();
        clear(); m_lastRequest.invalidate(); m_ntisRequest.invalidate();
    });
    connect(settings, &AppSettings::trafficIncidentsChanged, this, [this] { if (!m_settings->trafficIncidents()) clear(); else { m_lastRequest.invalidate(); m_ntisRequest.invalidate(); } });
    connect(settings, &AppSettings::tomtomApiKeyChanged, this, [this] { m_tomtomRetry=QDateTime(); clear(); });
    connect(settings, &AppSettings::hereApiKeyChanged, this, [this] { m_hereRetry=QDateTime(); clear(); });
    connect(settings, &AppSettings::openIncidentsOnlyChanged, this, [this] { clear(); m_lastRequest.invalidate(); });
}
void TrafficIncidents::clear() {
    clearStreetWorks();
    clearUkRoad();
    clearNtis();
    clearNhVms();
    clearNhRestriction(m_nhSpeeds);
    clearNhRestriction(m_nhClosures);

    ++m_generation;
    m_pending = false;
    if (m_reply) m_reply->abort();
    m_reply.clear();
    m_expiry.stop();
    m_items.clear();
    m_freeItems.clear();
    m_freeDriving=false;
    emit freeDriveChanged();
    m_status = QStringLiteral("idle");
    // Keep request cooldown across route changes and trips.
    emit changed();
}
QUrl TrafficIncidents::requestUrl(const QString &key, const Coordinates &coords,
                                 const QVector<qreal> &distances, qreal progress) {
    if (key.isEmpty() || coords.size() < 2 || coords.size() != distances.size()) return {};
    int i = 0;
    while (i+1 < distances.size() && distances[i+1] <= progress) ++i;
    double south=90, north=-90, west=180, east=-180;
    auto add = [&](double lat, double lon) {
        south=qMin(south,lat); north=qMax(north,lat);
        west=qMin(west,lon); east=qMax(east,lon);
    };
    for (; i < coords.size(); ++i) {
        double lat=coords[i].first, lon=coords[i].second;
        if (!qIsFinite(lat) || !qIsFinite(lon) || qAbs(lat)>85 || qAbs(lon)>180) return {};
        if (i+1 < coords.size() && distances[i] < progress && distances[i+1]>progress) {
            double t=(progress-distances[i])/(distances[i+1]-distances[i]);
            lat += t*(coords[i+1].first-lat); lon += t*(coords[i+1].second-lon);
        }
        if (distances[i] > progress+aheadMetres && i>0) {
            double t=(progress+aheadMetres-distances[i-1])/(distances[i]-distances[i-1]);
            add(coords[i-1].first+t*(lat-coords[i-1].first),coords[i-1].second+t*(lon-coords[i-1].second));
            break;
        }
        add(lat,lon);
    }
    if (east-west>180) return {};
    const double latPad=0.018;
    const double lonPad=latPad/qCos(qDegreesToRadians((south+north)/2));
    south-=latPad; north+=latPad; west-=lonPad; east+=lonPad;
    if (west < -180 || east > 180 || (north-south)*(east-west)*111.32*111.32 > 9500) return {};
    QUrl url(QStringLiteral("https://api.tomtom.com/traffic/services/5/incidentDetails"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("key"),key);
    query.addQueryItem(QStringLiteral("bbox"),QStringLiteral("%1,%2,%3,%4").arg(west,0,'f',6).arg(south,0,'f',6).arg(east,0,'f',6).arg(north,0,'f',6));
    query.addQueryItem(QStringLiteral("fields"),QStringLiteral("{incidents{type,geometry{type,coordinates},properties{id,iconCategory,magnitudeOfDelay,events{description},startTime,endTime,from,to,length,delay,roadNumbers,timeValidity}}}"));
    query.addQueryItem(QStringLiteral("timeValidityFilter"),QStringLiteral("present"));
    query.addQueryItem(QStringLiteral("language"),QStringLiteral("en-GB"));
    url.setQuery(query);
    return url;
}
QVariantList TrafficIncidents::parse(const QJsonObject &json) {
    QVariantList result; QSet<QString> seen;
    const auto now=QDateTime::currentDateTimeUtc();
    for (const auto &v : json.value(QStringLiteral("incidents")).toArray()) {
        const auto item=v.toObject(), p=item.value(QStringLiteral("properties")).toObject(), g=item.value(QStringLiteral("geometry")).toObject();
        const auto id=p.value(QStringLiteral("id")).toString();
        const auto kind=category(p.value(QStringLiteral("iconCategory")).toInt(-1));
        if (id.isEmpty() || seen.contains(id) || kind.isEmpty()) continue;
        if (p.value(QStringLiteral("timeValidity")).toString() != QStringLiteral("present")) continue;
        const auto end=QDateTime::fromString(p.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
        const auto start=QDateTime::fromString(p.value(QStringLiteral("startTime")).toString(),Qt::ISODate);
        if ((end.isValid() && end<=now) || (start.isValid() && start>now)) continue;
        const auto type=g.value(QStringLiteral("type")).toString();
        const auto coordinates=g.value(QStringLiteral("coordinates"));
        bool valid=false;
        if (type==QStringLiteral("Point")) valid=validPoint(coordinates);
        else if (type==QStringLiteral("LineString")) {
            const auto line=coordinates.toArray(); valid=line.size()>=2;
            for (const auto &point:line) if (!validPoint(point)) valid=false;
        }
        if (!valid) continue;
        QVariantMap m;
        m.insert(QStringLiteral("id"),QStringLiteral("tomtom:")+id);
        m.insert(QStringLiteral("source"),QStringLiteral("tomtom"));
        m.insert(QStringLiteral("type"),kind);
        m.insert(QStringLiteral("geometry"),g.toVariantMap());
        for (const auto &k : {QStringLiteral("startTime"),QStringLiteral("endTime"),QStringLiteral("roadNumbers"),QStringLiteral("delay"),QStringLiteral("length"),QStringLiteral("from"),QStringLiteral("to"),QStringLiteral("magnitudeOfDelay")})
            m.insert(k,p.value(k).toVariant());
        QStringList descriptions;
        for (const auto &event:p.value(QStringLiteral("events")).toArray()) {
            auto s=event.toObject().value(QStringLiteral("description")).toString();
            if (!s.isEmpty()) descriptions.append(s);
        }
        m.insert(QStringLiteral("description"),descriptions.join(QStringLiteral("; ")));
        m.insert(QStringLiteral("attribution"),QStringLiteral("TomTom"));
        seen.insert(id); result.append(m);
    }
    return result;
}
QUrl TrafficIncidents::hereRequestUrl(const QString &key, const Coordinates &coords,
                                           const QVector<qreal> &distances, qreal progress)
{
    if (key.isEmpty()) return {};
    // Reuse the bounded route window, not the TomTom credential.
    const auto bounded=requestUrl(QStringLiteral("unused"),coords,distances,progress);
    if (bounded.isEmpty()) return {};
    const QString bbox=QUrlQuery(bounded).queryItemValue(QStringLiteral("bbox"));
    QUrl url(QStringLiteral("https://data.traffic.hereapi.com/v7/incidents"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("apiKey"),key);
    q.addQueryItem(QStringLiteral("in"),QStringLiteral("bbox:")+bbox);
    q.addQueryItem(QStringLiteral("locationReferencing"),QStringLiteral("shape"));
    q.addQueryItem(QStringLiteral("lang"),QStringLiteral("en-US"));
    url.setQuery(q);
    return url;
}

QVariantList TrafficIncidents::parseHere(const QJsonObject &json)
{
    QVariantList out;
    QSet<QString> seen;
    const auto now=QDateTime::currentDateTimeUtc();
    for (const auto &v:json.value(QStringLiteral("results")).toArray()) {
        const auto entry=v.toObject();
        const auto details=entry.value(QStringLiteral("incidentDetails")).toObject();
        const auto id=details.value(QStringLiteral("id")).toString();
        if (id.isEmpty() || seen.contains(id)) continue;
        const auto start=QDateTime::fromString(details.value(QStringLiteral("startTime")).toString(),Qt::ISODate);
        const auto end=QDateTime::fromString(details.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
        if ((start.isValid() && start>now) || (end.isValid() && end<=now)) continue;
        const auto type=details.value(QStringLiteral("type")).toString();
        QString kind;
        if (details.value(QStringLiteral("roadClosed")).toBool() || type==QLatin1String("roadClosure"))
            kind=QStringLiteral("closure");
        else if (type==QLatin1String("accident")) kind=QStringLiteral("accident");
        else if (type==QLatin1String("construction")) kind=QStringLiteral("roadworks");
        else if (type==QLatin1String("congestion")) kind=QStringLiteral("congestion");
        else if (type==QLatin1String("laneRestriction")) kind=QStringLiteral("lane_restriction");
        else if (type==QLatin1String("hazard") || type==QLatin1String("weather") ||
                 type==QLatin1String("disabledVehicle") || type==QLatin1String("massTransit"))
            kind=QStringLiteral("hazard");
        if (kind.isEmpty()) continue;
        // Keep each link separate: joining discontinuous links could create
        // an imaginary incident on an unrelated road.
        const auto location=entry.value(QStringLiteral("location")).toObject();
        const auto links=location.value(QStringLiteral("shape")).toObject().value(QStringLiteral("links")).toArray();
        int part=0;
        for (const auto &link:links) {
            QJsonArray line;
            bool valid=true;
            for (const auto &p:link.toObject().value(QStringLiteral("points")).toArray()) {
                const auto point=p.toObject();
                const QJsonArray pair{point.value(QStringLiteral("lng")),point.value(QStringLiteral("lat"))};
                if (!validPoint(pair)) { valid=false; break; }
                line.append(pair);
            }
            if (!valid || line.isEmpty()) continue;
            QVariantMap m;
            m.insert(QStringLiteral("id"),QStringLiteral("here:")+id+QStringLiteral(":")+QString::number(part++));
            m.insert(QStringLiteral("source"),QStringLiteral("here"));
            m.insert(QStringLiteral("type"),kind);
            m.insert(QStringLiteral("geometry"), line.size()==1
                ? QVariantMap{{QStringLiteral("type"),QStringLiteral("Point")},{QStringLiteral("coordinates"),line.at(0).toArray().toVariantList()}}
                : QVariantMap{{QStringLiteral("type"),QStringLiteral("LineString")},{QStringLiteral("coordinates"),line.toVariantList()}});
            m.insert(QStringLiteral("description"),details.value(QStringLiteral("description")).toObject().value(QStringLiteral("value")).toString());
            m.insert(QStringLiteral("startTime"),details.value(QStringLiteral("startTime")).toVariant());
            m.insert(QStringLiteral("endTime"),details.value(QStringLiteral("endTime")).toVariant());
            m.insert(QStringLiteral("severity"),details.value(QStringLiteral("criticality")).toVariant());
            m.insert(QStringLiteral("attribution"),QStringLiteral("HERE"));
            out.append(m);
        }
        seen.insert(id);
    }
    return out;
}

bool TrafficIncidents::providerAvailable(bool here) const
{
    const auto retry=here?m_hereRetry:m_tomtomRetry;
    const auto key=here?m_settings->hereApiKey():m_settings->tomtomApiKey();
    const auto category=here?QStringLiteral("hereIncidents"):QStringLiteral("tomtomIncidents");
    return !m_settings->openIncidentsOnly() && !key.isEmpty() && (!retry.isValid() || retry<=QDateTime::currentDateTimeUtc()) &&
        m_settings->apiUsage().value(category).toLongLong()<monthlyCap;
}

void TrafficIncidents::requestProvider(const QUrl &url,const QUrl &fallback,bool here)
{
    m_pending=true;
    m_status=QStringLiteral("loading");
    emit changed();
    const auto generation=++m_generation;
    QPointer<TrafficIncidents> self(this);
    m_reply=m_client->get(url,QString(),[self,generation,here,fallback](bool ok,const QJsonObject &json,const QString &) {
        if (!self || self->m_generation!=generation) return;
        const int status=self->m_reply?self->m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt():0;
        self->m_pending=false;
        self->m_reply.clear();
        const auto field=here?QStringLiteral("results"):QStringLiteral("incidents");
        if (ok && json.value(field).isArray()) {
            self->m_items=here?parseHere(json):parse(json);
            const auto until=QDateTime::currentDateTimeUtc().addSecs(600);
            for (auto &v:self->m_items) {
                auto item=v.toMap();
                const auto end=QDateTime::fromString(item.value("endTime").toString(),Qt::ISODate);
                item.insert("endTime",(end.isValid()&&end<until?end:until).toString(Qt::ISODate));
                v=item;
            }
            qInfo("Traffic incidents: %s HTTP %d, raw=%d parsed=%d", here?"HERE":"TomTom", status, json.value(field).toArray().size(), self->m_items.size());
            self->m_status=QStringLiteral("ready");
            self->m_expiry.start(600000);
            if (!self->m_openCountries.isEmpty()) {
                self->requestOpen(self->m_openCountries,self->m_items,QDateTime::currentDateTimeUtc().addSecs(600));
                return;
            }
        } else {
            qInfo("Traffic incidents: %s request failed HTTP %d, valid array=%d", here?"HERE":"TomTom", status, int(json.value(field).isArray()));
            // A rejected credential or rate limit should not cause a request
            // every five minutes. Recheck after a bounded cooldown.
            int seconds=(status==401 || status==403)?86400:(status==429?3600:900);
            (here?self->m_hereRetry:self->m_tomtomRetry)=QDateTime::currentDateTimeUtc().addSecs(seconds);
            if (!here && !fallback.isEmpty() && self->providerAvailable(true)) {
                self->requestProvider(fallback,QUrl(),true);
                return;
            }
            if (!self->m_openCountries.isEmpty()) { self->requestOpen(self->m_openCountries); return; }
            self->m_status=QStringLiteral("unavailable");
        }
        qInfo("Traffic incidents: %s %s, %d records",here?"HERE":"TomTom",qPrintable(self->m_status),self->m_items.size());
        emit self->changed();
    });
}

void TrafficIncidents::update(const Coordinates &coords,const QVector<qreal> &distances,qreal progress)
{
    if (!m_settings->trafficIncidents() || m_client->fixtureMode()) {
        const QString reason=m_client->fixtureMode()?QStringLiteral("fixture mode"):QStringLiteral("traffic incidents disabled");
        if (m_status!=reason) {
            clear();
            m_status=reason;
            qInfo("Traffic incidents: skipped: %s",qPrintable(reason));
            emit changed();
        }
        return;
    }
    const bool privateEnabled=m_settings->privateTrafficEnabled() && m_settings->privateTrafficConfigured();
    const auto countries=privateEnabled?candidateCountries(coords,distances,progress):QStringList();
    refreshStreetWorks(privateEnabled,coords,distances,progress);
    refreshNtis(countries.contains(QStringLiteral("GB")));
    refreshNhVms(countries.contains(QStringLiteral("GB")),
                 coords, distances, progress);
    refreshNhRestriction(true,
                         countries.contains(QStringLiteral("GB")),
                         coords, distances, progress);

    refreshNhRestriction(false,
                         countries.contains(QStringLiteral("GB")),
                         coords, distances, progress);


    if (m_pending) return;
    // Refresh a cleared route cache without bypassing the monthly budget.
    const int cooldown=(m_status==QLatin1String("idle") || m_status==QLatin1String("traffic incidents disabled") || m_status==QLatin1String("fixture mode")) ? 30000 : intervalMs;
    if (m_lastRequest.isValid() && m_lastRequest.elapsed()<cooldown) return;
    qInfo("Traffic incidents: configuration traffic=%d fixture=%d private enabled=%d configured=%d route points=%d distances=%d countries=%s HERE key present=%d TomTom key present=%d",
          int(m_settings->trafficIncidents()),int(m_client->fixtureMode()),int(m_settings->privateTrafficEnabled()),int(m_settings->privateTrafficConfigured()),coords.size(),distances.size(),qPrintable(countries.join(",")),int(!m_settings->hereApiKey().isEmpty()),int(!m_settings->tomtomApiKey().isEmpty()));
    m_openCountries=countries;
    m_openCountries.removeAll(QStringLiteral("GB"));
    const auto tomtom=providerAvailable(false)?requestUrl(m_settings->tomtomApiKey(),coords,distances,progress):QUrl();
    const auto here=providerAvailable(true)?hereRequestUrl(m_settings->hereApiKey(),coords,distances,progress):QUrl();
    m_lastRequest.start();
    qInfo("Traffic incidents: request eligibility TomTom=%d HERE=%d, bounded URLs TomTom=%d HERE=%d, NTIS=%d, open-only=%d",
          int(providerAvailable(false)), int(providerAvailable(true)), int(!tomtom.isEmpty()),
          int(!here.isEmpty()), int(countries.contains(QStringLiteral("GB"))), int(m_settings->openIncidentsOnly()));
    if (!tomtom.isEmpty()) requestProvider(tomtom,here,false);
    else if (!here.isEmpty()) requestProvider(here,QUrl(),true);
    else if (!m_openCountries.isEmpty()) requestOpen(m_openCountries);
    else { m_status=countries.contains(QStringLiteral("GB"))?QStringLiteral("ready"):QStringLiteral("unavailable"); emit changed(); }
}

QString TrafficIncidents::streetWorksBbox(const Coordinates &coords,const QVector<qreal> &distances,qreal progress)
{
    // A short rolling corridor keeps dense urban queries bounded. Snap the
    // envelope outward to a grid so successive GPS fixes reuse the query.
    if (coords.size()<2 || coords.size()!=distances.size() || !qIsFinite(progress)) return {};
    double w=180,s=90,e=-180,n=-90;
    auto add=[&](double lat,double lon) {
        if (!qIsFinite(lat)||!qIsFinite(lon)||lat<49.8||lat>56.0||lon< -6.0||lon>2.0) return;
        w=qMin(w,lon);e=qMax(e,lon);s=qMin(s,lat);n=qMax(n,lat);
    };
    const double finish=progress+20000;
    for(int i=0;i+1<coords.size();++i) {
        const double a=distances[i],b=distances[i+1];
        if (!qIsFinite(a)||!qIsFinite(b)||b<=a||b<progress||a>finish) continue;
        for(double d:{qMax(a,double(progress)),qMin(b,finish)}) {
            const double t=qBound(0.0,(d-a)/(b-a),1.0);
            add(coords[i].first+t*(coords[i+1].first-coords[i].first),
                coords[i].second+t*(coords[i+1].second-coords[i].second));
        }
    }
    if(w>e||s>n) return {};
    w=std::floor((w-0.015)*50)/50; e=std::ceil((e+0.015)*50)/50;
    s=std::floor((s-0.01)*50)/50; n=std::ceil((n+0.01)*50)/50;
    if(e-w>2||n-s>2) return {};
    return QStringLiteral("%1,%2,%3,%4").arg(w,0,'f',5).arg(s,0,'f',5).arg(e,0,'f',5).arg(n,0,'f',5);
}

bool TrafficIncidents::parseStreetWorks(const QJsonObject &json,qint64 now,QVariantList &items,QDateTime &expiry)
{
    items.clear(); expiry=QDateTime();
    const auto generated=QDateTime::fromString(json.value("generated_at").toString(),Qt::ISODate);
    const auto current=QDateTime::fromMSecsSinceEpoch(now*1000,Qt::UTC);
    const auto fresh=json.value("freshness").toObject();
    const auto last=QDateTime::fromString(fresh.value("last_processed_notification").toString(),Qt::ISODate);
    if(json.value("type").toString()!=QLatin1String("FeatureCollection") ||
       json.value("source").toString()!=QLatin1String("street_manager") ||
       json.value("country").toString()!=QLatin1String("GB") ||
       json.value("coverage").toString()!=QLatin1String("England") ||
       json.value("navigation_eligible")!=QJsonValue(false) ||
       json.value("truncated")!=QJsonValue(false) ||
       fresh.value("mode").toString()!=QLatin1String("live_receiving") ||
       !generated.isValid()||generated>current||generated.secsTo(current)>120 ||
       !last.isValid()||last>current||last.secsTo(current)>=1800 ||
       !json.value("features").isArray()) return false;
    const auto features=json.value("features").toArray();
    if(features.size()>2000||json.value("count").toInt(-1)!=features.size()) return false;
    const auto until=qMin(generated.addSecs(120),last.addSecs(1800));
    if(until<=current) return false;
    QSet<QString> seen;
    auto point=[](const QJsonValue &v) {
        if(!validPoint(v)||v.toArray().size()!=2) return false;
        const auto p=v.toArray();
        return p[0].toDouble()>=-6 && p[0].toDouble()<=2 &&
               p[1].toDouble()>=49.8 && p[1].toDouble()<=56;
    };
    auto line=[&](const QJsonArray &a,int minimum) {
        if(a.size()<minimum||a.size()>4096) return false;
        for(const auto &v:a) if(!point(v)) return false;
        return true;
    };
    for(const auto &v:features) {
        const auto f=v.toObject(), p=f.value("properties").toObject(), g=f.value("geometry").toObject();
        const auto id=f.value("id").toString(), status=p.value("restriction_status").toString();
        if(f.value("type").toString()!=QLatin1String("Feature")||id.isEmpty()||id.size()>256||seen.contains(id)||
           p.value("source").toString()!=QLatin1String("street_manager")||
           p.value("navigation_eligible")!=QJsonValue(false)||
           (status!=QLatin1String("reported_in_progress")&&status!=QLatin1String("planned_today")&&status!=QLatin1String("scheduled_today"))) continue;
        const int priority=p.value("priority").toInt(-1);
        if(priority<1||priority>3) continue;
        const auto kind=g.value("type").toString();
        const auto xy=g.value("coordinates");
        bool valid=false;
        if(kind==QLatin1String("Point")) valid=point(xy);
        else if(kind==QLatin1String("LineString")) valid=line(xy.toArray(),2);
        else if(kind==QLatin1String("Polygon")) {
            const auto rings=xy.toArray();
            valid=!rings.isEmpty()&&rings.size()<=32;
            for(const auto &ring:rings) {
                const auto a=ring.toArray();
                if(!line(a,4)||a.first()!=a.last()) {valid=false;break;}
            }
        }
        if(!valid) continue;
        QVariantMap item;
        for(const auto &key:{QStringLiteral("street_name"),QStringLiteral("town"),QStringLiteral("highway_authority"),
                            QStringLiteral("traffic_management"),QStringLiteral("traffic_management_basis"),
                            QStringLiteral("road_impact"),QStringLiteral("work_reference"),QStringLiteral("object_type")})
            item.insert(key,p.value(key).toString().left(256));
        for(const auto &key:{QStringLiteral("carriageway_affected"),QStringLiteral("pedestrian_affected"),
                            QStringLiteral("cycleway_affected"),QStringLiteral("footway_closure"),QStringLiteral("status_conflict")})
            item.insert(key,p.value(key)==QJsonValue(true));
        item.insert("dates",p.value("dates").toObject().toVariantMap());
        item.insert("id",QStringLiteral("streetmanager:")+id);
        item.insert("source",QStringLiteral("street_manager"));
        item.insert("type",QStringLiteral("sm_roadworks"));
        item.insert("attribution",QStringLiteral("Department for Transport — Street Manager"));
        item.insert("restriction_status",status);
        item.insert("planned",status!=QLatin1String("reported_in_progress"));
        item.insert("priority",priority);
        item.insert("geometry",g.toVariantMap());
        item.insert("endTime",until.toString(Qt::ISODate));
        item.insert("approximate",true);
        item.insert("directionVerified",false);
        item.insert("navigation_eligible",false);
        item.insert("coverage_complete",false);
        // Private evaluation gateway; do not export or share its payloads.
        item.insert("redistribution_allowed",false);
        seen.insert(id); items.append(item);
    }
    expiry=until;
    return true;
}

QVariantList TrafficIncidents::matchStreetWorks(const QVariantList &items,const Coordinates &coords,const QVector<qreal> &distances,qreal progress)
{
    QVariantList out;
    if(coords.size()<2||coords.size()!=distances.size()||!qIsFinite(progress)) return out;
    const double limit=progress+20000;
    const auto now=QDateTime::currentDateTimeUtc();
    // Index only the rolling corridor, not the entire itinerary. Cap work
    // for exceptionally dense input and fail closed for unfinished reports.
    struct Segment { int i; double south,north,west,east,bearing; };
    QVector<Segment> route;
    for(int i=0;i+1<coords.size();++i) {
        if(distances[i+1]<progress||distances[i]>limit||distances[i+1]-distances[i]<15) continue;
        const auto a=coords[i],b=coords[i+1];
        route.append(Segment{i,qMin(a.first,b.first),qMax(a.first,b.first),
            qMin(a.second,b.second),qMax(a.second,b.second),
            NavGeo::bearingDegrees(a.first,a.second,b.first,b.second)});
    }
    int budget=1000000;
    if(route.isEmpty()) return out;
    // Require a sustained, approximately parallel match over a reported
    // carriageway line. Crossing a road at one point is not a route match.
    // Neither direction nor street identity can be inferred from proximity.
    for(const auto &v:items) {
        auto item=v.toMap();
        const auto expiry=QDateTime::fromString(item.value("endTime").toString(),Qt::ISODate);
        if(item.value("source").toString()!=QLatin1String("street_manager")||
           !item.value("carriageway_affected").toBool()||item.value("status_conflict").toBool()||
           !expiry.isValid()||expiry<=now) continue;
        const auto geometry=item.value("geometry").toMap();
        if(geometry.value("type").toString()!=QLatin1String("LineString")) continue;
        const auto line=geometry.value("coordinates").toList();
        if(line.size()<2) continue;
        double first=-1;
        for(int j=0;j+1<line.size();++j) {
            const auto p=line[j].toList(),q=line[j+1].toList();
            if(p.size()!=2||q.size()!=2) continue;
            const double aLat=p[1].toDouble(),aLon=p[0].toDouble(),bLat=q[1].toDouble(),bLon=q[0].toDouble();
            const double len=NavGeo::metersBetween(aLat,aLon,bLat,bLon);
            if(!qIsFinite(len)||len<15) continue;
            const double bearing=NavGeo::bearingDegrees(aLat,aLon,bLat,bLon);
            for(const auto &seg:route) {
                if(--budget<0) return out;
                const int i=seg.i;
                if(seg.north<qMin(aLat,bLat)-0.0003||
                   seg.south>qMax(aLat,bLat)+0.0003||
                   seg.east<qMin(aLon,bLon)-0.0005||
                   seg.west>qMax(aLon,bLon)+0.0005) continue;
                const auto a=coords[i],b=coords[i+1];
                const double angle=NavGeo::angleDiff(bearing,seg.bearing);
                if(qMin(angle,180-angle)>25) continue;
                const auto x=NavGeo::projectOntoSegment(aLat,aLon,a.first,a.second,b.first,b.second);
                const auto y=NavGeo::projectOntoSegment(bLat,bLon,a.first,a.second,b.first,b.second);
                // Both ends of a portion must be close to the actual route.
                // Also handle a long works segment containing a shorter route segment.
                double lo=-1,hi=-1;
                if(x.perpDistance<=12&&y.perpDistance<=12) {
                    lo=distances[i]+qMin(x.t,y.t)*(distances[i+1]-distances[i]);
                    hi=distances[i]+qMax(x.t,y.t)*(distances[i+1]-distances[i]);
                } else {
                    const auto u=NavGeo::projectOntoSegment(a.first,a.second,aLat,aLon,bLat,bLon);
                    const auto w=NavGeo::projectOntoSegment(b.first,b.second,aLat,aLon,bLat,bLon);
                    if(u.perpDistance<=12&&w.perpDistance<=12) {lo=distances[i];hi=distances[i+1];}
                }
                if(lo<0||hi-lo<15||hi<progress||lo>limit) continue;
                lo=qMax(lo,double(progress));
                if(first<0||lo<first) first=lo;
            }
        }
        if(first<0) continue;
        item.insert("along",first);
        item.insert("distance",first-progress);
        item.insert("approximate",true);
        item.insert("directionVerified",false);
        item.insert("navigation_eligible",false);
        out.append(item);
    }
    return out;
}

void TrafficIncidents::clearStreetWorks()
{
    auto &f=m_streetWorks;
    if(!f.reply&&f.items.isEmpty()&&f.bbox.isEmpty()&&!f.request.isValid()&&f.status==QLatin1String("idle")) return;
    ++f.generation;
    if(f.reply) f.reply->abort();
    f.reply.clear(); f.items.clear(); f.expiry.stop(); f.request.invalidate();
    f.bbox.clear();f.status=QStringLiteral("idle");
    emit streetWorksChanged();
}

void TrafficIncidents::refreshStreetWorks(bool wanted,const Coordinates &coords,const QVector<qreal> &distances,qreal progress)
{
    auto &f=m_streetWorks;
    const auto box=wanted?streetWorksBbox(coords,distances,progress):QString();
    if(box.isEmpty()) {clearStreetWorks();return;}
    if(f.reply||(f.request.isValid()&&f.request.elapsed()<60000)) return;
    if(f.bbox!=box) {f.items.clear();f.expiry.stop();}
    f.bbox=box;f.request.start();f.status=QStringLiteral("loading");
    emit streetWorksChanged();
    const auto generation=++f.generation;
    f.reply=privateGetEndpoint(QStringLiteral("GB.streetmanager"),box,[this,generation,box](bool ok,const QJsonObject &json,int status) {
        auto &feed=m_streetWorks;
        if(generation!=feed.generation) return;
        feed.reply.clear();
        QVariantList parsed;QDateTime expiry;
        const auto now=QDateTime::currentDateTimeUtc();
        const auto actual=json.value("bbox").toArray();
        const auto expected=box.split(QLatin1Char(','));
        bool same=actual.size()==4&&expected.size()==4;
        for(int i=0;same&&i<4;++i)
            same=actual[i].isDouble()&&qAbs(actual[i].toDouble()-expected[i].toDouble())<0.000001;
        const bool accepted=ok&&same&&parseStreetWorks(json,(now.toMSecsSinceEpoch()/1000),parsed,expiry);
        feed.items=accepted?parsed:QVariantList();
        feed.status=accepted?QStringLiteral("ready"):QStringLiteral("unavailable");
        feed.expiry.stop();
        if(accepted) feed.expiry.start(int(qBound(qint64(1),now.msecsTo(expiry),qint64(120000))));
        qInfo("Street Manager: HTTP %d, accepted=%d, records=%d",status,int(accepted),feed.items.size());
        emit streetWorksChanged();
    });
}

void TrafficIncidents::clearNtis()
{
    ++m_ntisGeneration;
    if(m_ntisReply) m_ntisReply->abort();
    m_ntisReply.clear(); m_ntisExpiry.stop(); m_ntisItems.clear();
}
void TrafficIncidents::refreshNtis(bool wanted)
{
    if(!wanted) {
        const bool changedItems=!m_ntisItems.isEmpty();
        if(m_ntisReply || changedItems) clearNtis();
        if(changedItems) emit changed();
        return;
    }
    if(m_ntisReply || (m_ntisRequest.isValid() && m_ntisRequest.elapsed()<(m_ntisItems.isEmpty()?30000:90000))) return;
    m_ntisRequest.start();
    const auto generation=++m_ntisGeneration;
    m_ntisReply=privateGet(QStringLiteral("GB"),[this,generation](bool ok,const QJsonObject &json,int status) {
        if(generation!=m_ntisGeneration) return;
        m_ntisReply.clear();
        QVariantList parsed; QDateTime expiry;
        const bool accepted=ok && parseOpen(json,QStringLiteral("GB"),parsed,expiry);
        qInfo("Traffic incidents: NTIS HTTP %d response accepted=%d, %d records", status,int(accepted), parsed.size());
        if(accepted) {
            m_ntisItems=parsed;
            m_ntisExpiry.start(int(qBound(qint64(1),QDateTime::currentDateTimeUtc().msecsTo(expiry),qint64(120000))));
        } else { m_ntisItems.clear(); m_ntisExpiry.stop(); }
        emit changed();
    });
}

QVariantList TrafficIncidents::mergeIncidents(const QVariantList &primary,const QVariantList &ntis)
{
    QVariantList out=primary;
    QSet<QString> ids;
    for(const auto &v:primary) ids.insert(v.toMap().value(QStringLiteral("id")).toString());
    for(const auto &v:ntis) {
        const auto id=v.toMap().value(QStringLiteral("id")).toString();
        if(!id.isEmpty() && !ids.contains(id)) { out.append(v); ids.insert(id); }
    }
    return out;
}

// Coalesce only closely matching active closure reports from distinct sources.
 // Preserve the original reports for inspection; never promote private data
 // to navigation eligibility, or merge a future closure into a live one.
QVariantList TrafficIncidents::deduplicateJourneyReports(const QVariantList &items)
{
    QVariantList out;
    QSet<QString> ids;
    const auto now = QDateTime::currentDateTimeUtc();
    auto date = [](const QVariantMap &m, const QString &iso, const QString &epoch) {
        const auto t = QDateTime::fromString(m.value(iso).toString(), Qt::ISODate);
        if (t.isValid()) return t;
        const double seconds = m.value(epoch).toDouble();
        if (qIsFinite(seconds) && seconds > 0 && seconds < 4102444800.0)
            return QDateTime::fromMSecsSinceEpoch(qint64(seconds * 1000), Qt::UTC);
        return QDateTime();
    };
    auto sameClosure = [&](const QVariantMap &a, const QVariantMap &b) {
        const auto closure = [](const QVariantMap &m) {
            const auto kind = m.value(QStringLiteral("type")).toString();
            return kind == QLatin1String("closure") || kind == QLatin1String("nh_closure");
        };
        if (!closure(a) || !closure(b) || a.value(QStringLiteral("planned")).toBool()
                || b.value(QStringLiteral("planned")).toBool()) return false;
        const auto as = a.value(QStringLiteral("source")).toString();
        const auto bs = b.value(QStringLiteral("source")).toString();
        if (as.isEmpty() || bs.isEmpty() || as == bs) return false;
        if (qAbs(a.value(QStringLiteral("along")).toDouble() -
                 b.value(QStringLiteral("along")).toDouble()) > 100) return false;
        const auto ast = date(a, QStringLiteral("startTime"), QStringLiteral("start"));
        const auto bst = date(b, QStringLiteral("startTime"), QStringLiteral("start"));
        const auto aet = date(a, QStringLiteral("endTime"), QStringLiteral("end"));
        const auto bet = date(b, QStringLiteral("endTime"), QStringLiteral("end"));
        if (!ast.isValid() || !bst.isValid() || !aet.isValid() || !bet.isValid()
                || ast > now || bst > now || aet <= now || bet <= now
                || qAbs(ast.secsTo(bst)) > 900) return false;
        const auto ag = a.value(QStringLiteral("geometry")).toMap();
        const auto bg = b.value(QStringLiteral("geometry")).toMap();
        if (ag.value(QStringLiteral("type")).toString() != QLatin1String("LineString")
                || bg.value(QStringLiteral("type")).toString() != QLatin1String("LineString")) return false;
        const auto al = ag.value(QStringLiteral("coordinates")).toList();
        const auto bl = bg.value(QStringLiteral("coordinates")).toList();
        if (al.size() < 2 || bl.size() < 2) return false;
        auto near = [](const QVariant &x, const QVariant &y) {
            const auto p = x.toList(), q = y.toList();
            return p.size() == 2 && q.size() == 2
                && NavGeo::metersBetween(p[1].toDouble(), p[0].toDouble(),
                                         q[1].toDouble(), q[0].toDouble()) <= 12;
        };
        // Ordered endpoints exclude the reverse carriageway. Require the
        // same interior geometry as well, rather than just nearby markers.
        if (al.size() != bl.size()) return false;
        for (int i = 0; i < al.size(); ++i)
            if (!near(al[i], bl[i])) return false;
        return true;
    };
    // A point observation and a legal/administrative restriction are not
    // equivalent events. Associate corroborating reports without suppressing
    // either one or copying its expiry, speed or lane state to the other.
    auto corroboratesSpeed = [&](const QVariantMap &signal, const QVariantMap &restriction) {
        if (signal.value("type").toString()!=QLatin1String("nh_signal") ||
            restriction.value("type").toString()!=QLatin1String("nh_speed") ||
            signal.value("source").toString()!=QLatin1String("ntis") ||
            restriction.value("source").toString()!=QLatin1String("national-highways-rest") ||
            restriction.value("planned").toBool() ||
            !signal.value("directionCompatible").toBool() ||
            !restriction.value("directionCompatible").toBool()) return false;
        const auto compliance=restriction.value("compliance").toString();
        if (compliance!=QLatin1String("mandatory") && compliance!=QLatin1String("advisory")) return false;
        const double speed=restriction.value("speed_mph").toDouble();
        const double observed=signal.value(compliance==QLatin1String("mandatory") ?
                                          "mandatory_mph" : "advisory_mph").toDouble();
        if (!qIsFinite(speed) || speed<=0 || speed!=observed) return false;
        const auto start=date(restriction,"startTime","start");
        const auto end=date(restriction,"endTime","end");
        const auto seen=date(signal,"publicationTime","publication");
        const auto expires=date(signal,"endTime","end");
        if (!start.isValid() || !end.isValid() || !seen.isValid() || !expires.isValid() ||
            start>seen || seen>now || seen.secsTo(now)>180 || end<=now || expires<=now) return false;
        const auto road=signal.value("road").toString();
        const auto direction=signal.value("direction").toString();
        if (road.isEmpty() || direction.isEmpty()) return false;
        const auto refs=restriction.value("references").toList();
        if (refs.isEmpty()) return false;
        // Do not associate multi-road or contradictory direction references.
        for (const auto &v:refs) {
            const auto ref=v.toMap();
            if (ref.value("road").toString().compare(road,Qt::CaseInsensitive)!=0 ||
                ref.value("direction").toString().compare(direction,Qt::CaseInsensitive)!=0) return false;
        }
        const auto sg=signal.value("geometry").toMap(), rg=restriction.value("geometry").toMap();
        if (sg.value("type").toString()!=QLatin1String("Point") ||
            rg.value("type").toString()!=QLatin1String("LineString")) return false;
        const auto p=sg.value("coordinates").toList(), line=rg.value("coordinates").toList();
        if (p.size()!=2 || line.size()<2 || !signal.contains("along") || !restriction.contains("along") ||
            qAbs(signal.value("along").toDouble()-restriction.value("along").toDouble())>25) return false;
        // Require an actual nearby point on the restriction geometry, not just
        // two matches to a similar position on a possibly parallel road.
        for (int i=0;i+1<line.size();++i) {
            const auto x=line[i].toList(), y=line[i+1].toList();
            if (x.size()!=2 || y.size()!=2) continue;
            const auto projection=NavGeo::projectOntoSegment(p[1].toDouble(),p[0].toDouble(),
                x[1].toDouble(),x[0].toDouble(),y[1].toDouble(),y[0].toDouble());
            if (projection.perpDistance<=12) return true;
        }
        return false;
    };
    for (const auto &v : items) {
        const auto item = v.toMap();
        const auto id = item.value(QStringLiteral("id")).toString();
        if (!id.isEmpty() && ids.contains(id)) continue;
        if (!id.isEmpty()) ids.insert(id);
        bool merged = false;
        for (int i = 0; i < out.size(); ++i) {
            auto primary = out.at(i).toMap();
            if (!sameClosure(primary, item)) continue;
            auto related = primary.value(QStringLiteral("relatedReports")).toList();
            related.append(item);
            primary.insert(QStringLiteral("relatedReports"), related);
            out[i] = primary;
            merged = true;
            break;
        }
        if (!merged) out.append(item);
    }
    // Street Manager permits and NH reports have no common verified road
    // identity or event ID. Show a possible overlap only; never merge them.
    auto overlapsStreetClosure = [&](const QVariantMap &work,const QVariantMap &other) {
        if(work.value("type").toString()!=QLatin1String("sm_roadworks") ||
           work.value("source").toString()!=QLatin1String("street_manager") ||
           work.value("restriction_status").toString()!=QLatin1String("reported_in_progress") ||
           work.value("planned").toBool() || work.value("status_conflict").toBool() ||
           !work.value("carriageway_affected").toBool() ||
           work.value("traffic_management").toString()!=QLatin1String("road_closure") ||
           work.value("traffic_management_basis").toString()!=QLatin1String("reported_current")) return false;
        const auto source=other.value("source").toString(), type=other.value("type").toString();
        const bool rest=source==QLatin1String("national-highways-rest") && type==QLatin1String("nh_closure");
        const bool ntis=source==QLatin1String("open") && type==QLatin1String("closure") &&
            other.value("country").toString()==QLatin1String("GB") &&
            other.value("redistribution_allowed")==QVariant(false);
        if((!rest&&!ntis)||other.value("planned").toBool()||
           !work.contains("along")||!other.contains("along")||
           qAbs(work.value("along").toDouble()-other.value("along").toDouble())>100) return false;
        const auto actual=QDateTime::fromString(work.value("dates").toMap().value("actual_start").toString(),Qt::ISODate);
        const auto start=date(other,"startTime","start"), end=date(other,"endTime","end");
        const auto expires=date(work,"endTime","end");
        if(!actual.isValid()||!start.isValid()||!end.isValid()||!expires.isValid()||
           actual>now||start>now||end<=now||expires<=now||qAbs(actual.secsTo(start))>3600) return false;
        const auto ag=work.value("geometry").toMap(), bg=other.value("geometry").toMap();
        if(ag.value("type").toString()!=QLatin1String("LineString")||
           bg.value("type").toString()!=QLatin1String("LineString")) return false;
        const auto al=ag.value("coordinates").toList(), bl=bg.value("coordinates").toList();
        if(al.size()<2||al.size()!=bl.size()) return false;
        bool forward=true,reverse=true;
        auto near=[](const QVariant &a,const QVariant &b) {
            const auto p=a.toList(),q=b.toList();
            return p.size()==2&&q.size()==2&&
                NavGeo::metersBetween(p[1].toDouble(),p[0].toDouble(),q[1].toDouble(),q[0].toDouble())<=12;
        };
        for(int i=0;i<al.size();++i) {
            forward=forward&&near(al[i],bl[i]);
            reverse=reverse&&near(al[i],bl[bl.size()-1-i]);
        }
        return forward||reverse;
    };
    for(int i=0;i<out.size();++i) {
        auto work=out[i].toMap();
        if(work.value("type").toString()!=QLatin1String("sm_roadworks")) continue;
        QVariantList overlaps;
        for(const auto &v:items) {
            const auto other=v.toMap();
            if(overlapsStreetClosure(work,other))
                overlaps.append(QVariantMap{{"id",other.value("id")},{"attribution",other.value("attribution")},
                    {"endTime",date(other,"endTime","end").toString(Qt::ISODate)}});
            if(overlaps.size()>=5) break;
        }
        if(!overlaps.isEmpty()) {
            work.insert("possibleClosureOverlaps",overlaps);
            out[i]=work;
        }
    }
    for (int i=0;i<out.size();++i) {
        auto signal=out[i].toMap();
        if (signal.value("type").toString()!=QLatin1String("nh_signal")) continue;
        QVariantList corroboration;
        for (const auto &v:out) {
            const auto restriction=v.toMap();
            if (corroboratesSpeed(signal,restriction))
                corroboration.append(QVariantMap{{"id",restriction.value("id")},
                    {"attribution",restriction.value("attribution")},
                    {"endTime",restriction.value("endTime")}});
        }
        if (!corroboration.isEmpty()) {
            signal.insert("corroboratingRestrictions",corroboration);
            out[i]=signal;
        }
    }
    return out;
}

QVariantList TrafficIncidents::matchRoute(const QVariantList &items, const Coordinates &coords,
                                        const QVector<qreal> &distances, qreal progress) {
    QVariantList out;
    if (coords.size()<2 || coords.size()!=distances.size()) return out;
    const auto now=QDateTime::currentDateTimeUtc();
    for (const QVariant &v:items) {
        QVariantMap item=v.toMap();
        const auto expiry=QDateTime::fromString(item.value(QStringLiteral("endTime")).toString(),Qt::ISODate);
        if (expiry.isValid() && expiry<=now) continue;
        const auto geometry=item.value(QStringLiteral("geometry")).toMap();
        if (item.value(QStringLiteral("source")).toString()==QLatin1String("open") ||
            geometry.value(QStringLiteral("type")).toString()==QLatin1String("Point")) {
            // Approximate visual-only proximity. Never present this as a
            // carriageway-confirmed incident or use it for speech.
            QVariantList points;
            const auto kind=geometry.value(QStringLiteral("type")).toString();
            if (kind==QLatin1String("Point")) points.append(QVariant(geometry.value(QStringLiteral("coordinates"))));
            else if (kind==QLatin1String("LineString")) points=geometry.value(QStringLiteral("coordinates")).toList();
            double nearest=geometry.value(QStringLiteral("type")).toString()==QLatin1String("Point") ? 18 : 25, along=-1;
            for (const auto &point:points) {
                auto p=point.toList(); if (p.size()<2) continue;
                bool lonOk=false,latOk=false;
                const double lon=p[0].toDouble(&lonOk),lat=p[1].toDouble(&latOk);
                if (!lonOk || !latOk || !qIsFinite(lat) || !qIsFinite(lon) || qAbs(lat)>90 || qAbs(lon)>180) continue;
                for (int i=0;i+1<coords.size();++i) {
                    if (distances[i+1]<progress || distances[i]>progress+aheadMetres) continue;
                    auto projection=NavGeo::projectOntoSegment(p[1].toDouble(),p[0].toDouble(),coords[i].first,coords[i].second,coords[i+1].first,coords[i+1].second);
                    double d=distances[i]+projection.t*(distances[i+1]-distances[i]);
                    if (d<progress || d>progress+aheadMetres || projection.perpDistance>=nearest) continue;
                    nearest=projection.perpDistance; along=d;
                }
            }
            if (along>=0) {
                item.insert(QStringLiteral("along"),along);
                item.insert(QStringLiteral("distance"),along-progress);
                item.insert(QStringLiteral("approximate"),true);
                item.insert(QStringLiteral("directionVerified"),false);
                out.append(item);
            }
            continue;
        }
        // Directional line matching remains strict. Point-only reports above
        // are explicitly approximate and excluded from spoken warnings.
        if (geometry.value(QStringLiteral("type")).toString()!=QLatin1String("LineString")) continue;
        const auto line=geometry.value(QStringLiteral("coordinates")).toList();
        if (line.size()<2) continue;
        double bestAlong=-1;
        for (int j=0;j+1<line.size();++j) {
            auto a=line[j].toList(), b=line[j+1].toList();
            if (a.size()<2 || b.size()<2) continue;
            double alat=a[1].toDouble(), alon=a[0].toDouble(), blat=b[1].toDouble(), blon=b[0].toDouble();
            double length=NavGeo::metersBetween(alat,alon,blat,blon);
            if (length<8) continue;
            double heading=NavGeo::bearingDegrees(alat,alon,blat,blon);
            // Match the overlapping portion rather than just the incident
            // midpoint (which can be behind the vehicle or beyond a turn).
            double along=-1;
            for (int i=0;i+1<coords.size();++i) {
                if (distances[i+1]<progress || distances[i]>progress+aheadMetres) continue;
                const auto &x=coords[i], &y=coords[i+1];
                const double routeLength=distances[i+1]-distances[i];
                if (routeLength<1) continue;
                if (NavGeo::angleDiff(heading,NavGeo::bearingDegrees(x.first,x.second,y.first,y.second))>35) continue;
                const auto aOnRoute=NavGeo::projectOntoSegment(alat,alon,x.first,x.second,y.first,y.second);
                const auto bOnRoute=NavGeo::projectOntoSegment(blat,blon,x.first,x.second,y.first,y.second);
                const double lo=qMax(qMax(0.0,(progress-distances[i])/routeLength),aOnRoute.t);
                const double hi=qMin(qMin(1.0,(progress+aheadMetres-distances[i])/routeLength),bOnRoute.t);
                if ((hi-lo)*routeLength<qMin(8.0,routeLength*0.8)) continue;
                // Both ends of the shared interval must be near the incident
                // line, excluding crossings and divergent nearby roads.
                auto near=[&](double t) {
                    return NavGeo::projectOntoSegment(x.first+t*(y.first-x.first),
                        x.second+t*(y.second-x.second),alat,alon,blat,blon).perpDistance<18;
                };
                if (!near(lo)||!near(hi)) continue;
                const double d=distances[i]+lo*routeLength;
                if (along<0||d<along) along=d;
            }
            if (along>=0 && (bestAlong<0 || along<bestAlong)) bestAlong=along;
        }
        if (bestAlong<0) continue;
        item.insert(QStringLiteral("along"),bestAlong);
        item.insert(QStringLiteral("distance"),bestAlong-progress);
        out.append(item);
    }
    std::sort(out.begin(),out.end(),[](const QVariant &a,const QVariant &b) {
        return a.toMap().value(QStringLiteral("along")).toDouble()<b.toMap().value(QStringLiteral("along")).toDouble();
    });
    return out;
}

QVariantList TrafficIncidents::significantAhead(const QVariantList &items, double limit)
{
    QVariantList out;
    for (const QVariant &v:items) {
        auto item=v.toMap();
        const auto type=item.value(QStringLiteral("type")).toString();
        const double distance=item.value(QStringLiteral("distance"),-1).toDouble();
        if (distance<0 || distance>limit) continue;
        if (type==QLatin1String("accident") || type==QLatin1String("closure") ||
            type==QLatin1String("hazard") || type==QLatin1String("lane_restriction") ||
            (type==QLatin1String("congestion") && item.value(QStringLiteral("delay")).toInt()>=180))
            out.append(item);
    }
    return out;
}
void TrafficIncidents::updateFreeDrive(double lat,double lon,double heading,double accuracy,double speed)
{
    if (!m_settings->trafficIncidents() || m_client->fixtureMode() ||
        !qIsFinite(lat) || !qIsFinite(lon) || !qIsFinite(heading) ||
        !qIsFinite(accuracy) || !qIsFinite(speed) || qAbs(lat)>85 ||
        qAbs(lon)>180 || heading<0 || heading>=360 || accuracy<0 || accuracy>20 || speed<4) {
        if (!m_freeItems.isEmpty()) { m_freeItems.clear(); emit freeDriveChanged(); }

        if (m_freeDriving) {
            clearStreetWorks();
            clearNhVms();
            clearNhRestriction(m_nhSpeeds);
            clearNhRestriction(m_nhClosures);
        }

        return;
    }
    if (!m_freeDriving) { clear(); m_freeDriving=true; }
    // This is a heading corridor, not a predicted route. It only supplies
    // approximate visual context on straight roads, never spoken alerts.
    const double d=2000, angle=qDegreesToRadians(heading);
    const double endLat=lat+d*qCos(angle)/111195.0;
    const double endLon=lon+d*qSin(angle)/(111195.0*qCos(qDegreesToRadians(lat)));
    const Coordinates coords{{lat,lon},{endLat,endLon}};
    const QVector<qreal> distances{0,qreal(d)};
    update(coords,distances,0);
    auto items=significantAhead(matchRoute(incidents(),coords,distances,0),d);
    if (items!=m_freeItems) { m_freeItems=items; emit freeDriveChanged(); }
}
void TrafficIncidents::stopFreeDrive()
{
    if (m_freeDriving) clear();
}

QStringList TrafficIncidents::candidateCountries(const Coordinates &coords,const QVector<qreal> &distances,qreal progress)
{
    // Broad bounding boxes are only download hints, not country boundaries.
    // Near borders it is safe to download more than one snapshot.
    QStringList out;
    if (coords.size()!=distances.size()) return out;
    for (int i=0;i<coords.size();++i) {
        if (distances[i]<progress-5000 || distances[i]>progress+aheadMetres+5000) continue;
        const double lat=coords[i].first, lon=coords[i].second;
        if (lat>=59.5 && lat<=70.2 && lon>=19 && lon<=32 && !out.contains(QStringLiteral("FI"))) out.append(QStringLiteral("FI"));
        if (lat>=49.8 && lat<=61 && lon>=-9 && lon<=2 && !out.contains(QStringLiteral("GB"))) out.append(QStringLiteral("GB"));
        if (lat>=50.6 && lat<=53.7 && lon>=3.2 && lon<=7.4 && !out.contains(QStringLiteral("NL"))) out.append(QStringLiteral("NL"));
        if (lat>=41.2 && lat<=51.3 && lon>=-5.5 && lon<=9.8 && !out.contains(QStringLiteral("FR"))) out.append(QStringLiteral("FR"));
    }
    return out;
}

bool TrafficIncidents::parseOpen(const QJsonObject &json,const QString &country,QVariantList &items,QDateTime &expiry)
{
    const auto now=QDateTime::currentDateTimeUtc();
    expiry=QDateTime::fromString(json.value(QStringLiteral("expires_at")).toString(),Qt::ISODate);
    const auto generated=QDateTime::fromString(json.value(QStringLiteral("generated_at")).toString(),Qt::ISODate);
    if (json.value(QStringLiteral("schema_version")).toInt()!=1 || json.value(QStringLiteral("country")).toString()!=country ||
        !generated.isValid() || generated>now.addSecs(60) || !expiry.isValid() || expiry<=now || expiry<=generated ||
        !json.value(QStringLiteral("incidents")).isArray()) return false;
    QSet<QString> seen;
    for (const auto &v:json.value(QStringLiteral("incidents")).toArray()) {
        auto r=v.toObject();
        const auto id=r.value(QStringLiteral("id")).toString();
        const auto kind=r.value(QStringLiteral("type")).toString();
        if (id.isEmpty() || seen.contains(id) || r.value(QStringLiteral("country")).toString()!=country ||
            (r.value(QStringLiteral("redistribution_allowed"))==QJsonValue(false) && !(country==QLatin1String("GB") && json.value(QStringLiteral("private")).toBool() && r.value(QStringLiteral("navigation_eligible"))==QJsonValue(false))) ||
            r.value(QStringLiteral("attribution")).toString().isEmpty()) continue;
        if (!QStringList{QStringLiteral("accident"),QStringLiteral("closure"),QStringLiteral("hazard"),QStringLiteral("roadworks"),QStringLiteral("congestion"),QStringLiteral("lane_restriction"),QStringLiteral("incident")}.contains(kind)) continue;
        const auto start=QDateTime::fromString(r.value(QStringLiteral("start")).toString(),Qt::ISODate);
        const auto end=QDateTime::fromString(r.value(QStringLiteral("end")).toString(),Qt::ISODate);
        if (!start.isValid() || start>now || (end.isValid() && end<=now)) continue;
        const auto g=r.value(QStringLiteral("geometry")).toObject();
        const auto type=g.value(QStringLiteral("type")).toString();
        const auto coordinates=g.value(QStringLiteral("coordinates"));
        bool valid=false;
        if (type==QLatin1String("Point")) valid=validPoint(coordinates);
        else if (type==QLatin1String("LineString")) {
            auto line=coordinates.toArray(); valid=line.size()>=2;
            for (const auto &point:line) if (!validPoint(point)) valid=false;
        }
        if (!valid) continue;
        auto m=r.toVariantMap();
        if(country==QLatin1String("GB")) {
            if(json.value(QStringLiteral("private"))!=QJsonValue(true) || r.value(QStringLiteral("redistribution_allowed"))!=QJsonValue(false) || r.value(QStringLiteral("navigation_eligible"))!=QJsonValue(false)) continue;
            QStringList roads, directions;
            for(const auto &value:r.value(QStringLiteral("network_references")).toArray()) {
                const auto ref=value.toObject();
                if(ref.value(QStringLiteral("source_direction_confirmed"))!=QJsonValue(true)) continue;
                const auto road=ukRoadNumber(ref.value(QStringLiteral("road")).toString());
                const auto dir=ref.value(QStringLiteral("source_direction")).toString();
                if(!road.isEmpty() && !roads.contains(road)) roads.append(road);
                if(QStringList{QStringLiteral("northBound"),QStringLiteral("southBound"),QStringLiteral("eastBound"),QStringLiteral("westBound"),QStringLiteral("clockwise"),QStringLiteral("anticlockwise")}.contains(dir) && !directions.contains(dir)) directions.append(dir);
            }
            m.insert(QStringLiteral("roadNumbers"),roads);
            m.insert(QStringLiteral("sourceDirections"),directions);
            m.insert(QStringLiteral("approximate"),true);
        }
        m.insert(QStringLiteral("id"),QStringLiteral("open:")+id);
        m.insert(QStringLiteral("source"),QStringLiteral("open"));
        m.insert(QStringLiteral("startTime"),start.toString(Qt::ISODate));
        m.insert(QStringLiteral("endTime"),(end.isValid() && end<expiry?end:expiry).toString(Qt::ISODate));
        // Open-feed geometry does not yet establish a trusted travel direction.
        m.insert(QStringLiteral("directionVerified"),false);
        seen.insert(id); items.append(m);
    }
    return true;
}

void TrafficIncidents::requestOpen(const QStringList &countries,const QVariantList &items,const QDateTime &expiry)
{
    if (countries.isEmpty()) {
        m_pending=false;
        m_items=items;
        m_status=expiry.isValid()?QStringLiteral("ready"):QStringLiteral("unavailable");
        if (expiry.isValid()) m_expiry.start(int(qBound(qint64(1),QDateTime::currentDateTimeUtc().msecsTo(expiry),qint64(600000))));
        else m_expiry.stop();
        emit changed();
        return;
    }
    const auto country=countries.first();
    auto remaining=countries; remaining.removeFirst();
    m_pending=true; m_status=QStringLiteral("loading"); emit changed();
    const auto generation=++m_generation;
    QPointer<TrafficIncidents> self(this);
    m_reply=privateGet(country,[self,generation,country,remaining,items,expiry](bool ok,const QJsonObject &json,int) {
        if (!self || self->m_generation!=generation) return;
        self->m_reply.clear();
        QVariantList combined=items, parsed;
        QDateTime fresh, earliest=expiry;
        const bool accepted=ok && parseOpen(json,country,parsed,fresh);
        qInfo("Traffic incidents: open %s accepted=%d parsed=%d",qPrintable(country),int(accepted),parsed.size());
        if (accepted) {
            combined.append(parsed);
            if (!earliest.isValid() || fresh<earliest) earliest=fresh;
        }
        self->requestOpen(remaining,combined,earliest);
    });
}

QPointer<QNetworkReply> TrafficIncidents::privateGet(const QString &country,std::function<void(bool,const QJsonObject&,int)> cb)
{
    return privateGetEndpoint(country,QString(),cb);
}
QPointer<QNetworkReply> TrafficIncidents::privateGetEndpoint(const QString &country,const QString &road,std::function<void(bool,const QJsonObject&,int)> cb)
{
    QUrl url=AppSettings::privateTrafficOrigin(m_settings->privateTrafficUrl());
    const bool auxiliary=country==QLatin1String("GB.signals") || country==QLatin1String("GB.fused");
    const bool mobile=QStringList{
        QStringLiteral("GB.mobile.vms"),
        QStringLiteral("GB.mobile.speeds"),
        QStringLiteral("GB.mobile.closures"),
        QStringLiteral("GB.mobile.infrastructure"),
        QStringLiteral("GB.streetmanager")
    }.contains(country);

    bool validBbox=false;
    if (mobile) {
        const auto parts=road.split(QLatin1Char(','));
        if (parts.size()==4) {
            bool ok[4]={false,false,false,false};
            double b[4];
            for (int i=0;i<4;++i)
                b[i]=parts[i].toDouble(&ok[i]);

            validBbox=ok[0] && ok[1] && ok[2] && ok[3]
                && qIsFinite(b[0]) && qIsFinite(b[1])
                && qIsFinite(b[2]) && qIsFinite(b[3])
                && b[0]>=-180 && b[2]<=180
                && b[1]>=-90 && b[3]<=90
                && b[0]<b[2] && b[1]<b[3]
                && b[2]-b[0]<=(country==QLatin1String("GB.streetmanager")?2:4)
                && b[3]-b[1]<=(country==QLatin1String("GB.streetmanager")?2:4);
        }
    }
    if (url.isEmpty() || !m_settings->privateTrafficConfigured() ||
        (mobile ? !validBbox :
         auxiliary ? (road.isEmpty() || ukRoadNumber(road)!=road) :
        !QStringList{QStringLiteral("FI"),QStringLiteral("FR"),QStringLiteral("GB"),QStringLiteral("NL")}.contains(country))) {
        QTimer::singleShot(0,this,[cb]{cb(false,QJsonObject(),0);}); return {};
    }
    url.setPath(QStringLiteral("/v1/countries/")+country+QStringLiteral(".json"));
    if (auxiliary) { QUrlQuery query; query.addQueryItem(QStringLiteral("road"),road); url.setQuery(query); }
    if (mobile) {
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("bbox"),road);
        url.setQuery(query);
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute,false);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    if (!m_settings->privateTrafficId().isEmpty()) {
        request.setRawHeader("CF-Access-Client-Id",m_settings->privateTrafficId().toUtf8());
        request.setRawHeader("CF-Access-Client-Secret",m_settings->privateTrafficPassword().toUtf8());
    }
    request.setRawHeader("Accept","application/json");
    qInfo("Traffic incidents: private request %s",qPrintable(country));
    auto reply=m_privateNetwork.get(request);
    auto timer=new QTimer(reply); timer->setSingleShot(true);
    connect(timer,&QTimer::timeout,reply,&QNetworkReply::abort); timer->start(20000);
    // Bound downloaded data, including decoded content; no redirect or TLS bypass.
    connect(reply,&QNetworkReply::readyRead,reply,[reply]{if(reply->bytesAvailable()>8*1024*1024) reply->abort();});
    connect(reply,&QNetworkReply::finished,this,[reply,cb,country]{
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QJsonObject json;
        const bool ok=reply->error()==QNetworkReply::NoError && status==200 && reply->bytesAvailable()<=8*1024*1024;
        if(ok) json=QJsonDocument::fromJson(reply->readAll()).object();
        qInfo("Traffic incidents: private response %s HTTP %d network error=%d JSON=%d",qPrintable(country),status,int(reply->error()),int(!json.isEmpty()));
        reply->deleteLater(); cb(ok && !json.isEmpty(),json,status);
    });
    return reply;
}
void TrafficIncidents::testPrivateConnection()
{
    if (m_testReply || m_client->fixtureMode()) return;
    if (!m_settings->privateTrafficConfigured()) {
        emit privateConnectionTested(false,tr("Save a valid HTTPS server and, if required, both authentication fields first.")); return;
    }
    m_testReply=privateGet(QStringLiteral("FI"),[this](bool ok,const QJsonObject &json,int status){
        m_testReply.clear();
        QVariantList items; QDateTime expiry;
        const bool valid=ok && parseOpen(json,QStringLiteral("FI"),items,expiry);
        emit privateConnectionTested(valid,valid?tr("Connection successful"):tr("Connection unavailable (HTTP %1)").arg(status));
    });
}

QString TrafficIncidents::ukRoadNumber(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("(?<![A-Za-z0-9])[AM][0-9]{1,5}(?:\\(M\\))?(?![A-Za-z0-9])"));
    auto matches=re.globalMatch(text.toUpper());
    QString road;
    while(matches.hasNext()) {
        const auto candidate=matches.next().captured();
        if (!road.isEmpty() && road!=candidate) return {};
        road=candidate;
    }
    return road;
}
QVariantList TrafficIncidents::parseUkRoad(const QJsonObject &json,const QString &road,bool isSignalFeed,qint64 now,QDateTime &expiry)
{
    QVariantList out; expiry=QDateTime();
    auto timestamp=[](const QJsonValue &v)->double {
        if (v.isDouble()) return v.toDouble();
        if (v.isString()) {
            const auto dt=QDateTime::fromString(v.toString(),Qt::ISODate);
            if(dt.isValid()) return dt.toMSecsSinceEpoch()/1000.0;
        }
        return -1;
    };
    const double generated=timestamp(json.value(QStringLiteral("generated_at")));
    const double expires=timestamp(json.value(QStringLiteral("expires_at")));
    if (json.value(QStringLiteral("schema_version")).toInt()!=1 || json.value(QStringLiteral("country")).toString()!=QLatin1String("GB")
        || json.value(QStringLiteral("private"))!=QJsonValue(true) || json.value(QStringLiteral("navigation_eligible"))!=QJsonValue(false)
        || json.value(QStringLiteral("redistribution_allowed"))!=QJsonValue(false) || json.value(QStringLiteral("attribution")).toString().isEmpty()
        || !qIsFinite(generated) || !qIsFinite(expires) || generated<0 || generated>now || expires<=now || expires<=generated || expires>now+180) return out;
    const auto arr=json.value(isSignalFeed?QStringLiteral("signals"):QStringLiteral("links"));
    if(!arr.isArray()) return out;
    double until=expires;
    for(const auto &v:arr.toArray()) {
        if(!v.isObject()) continue;
        const auto o=v.toObject();
        if(o.value(QStringLiteral("navigation_eligible"))!=QJsonValue(false) || o.value(QStringLiteral("redistribution_allowed"))!=QJsonValue(false)) continue;
        QVariantMap item;
        if(isSignalFeed) {
            if(o.value(QStringLiteral("road")).toString()!=road || !validPoint(o.value(QStringLiteral("coordinates")))) continue;
            const double pub=timestamp(o.value(QStringLiteral("publication"))), end=timestamp(o.value(QStringLiteral("expires_at")));
            if(!qIsFinite(pub)||!qIsFinite(end)||pub>now||pub<now-180||end<=now||end>pub+180) continue;
            const auto state=o.value(QStringLiteral("last_observed")).toObject();
            if(state.value(QStringLiteral("state")).toString()!=QLatin1String("reported")) continue;
            for(const auto &key:{QStringLiteral("mandatory_mph"),QStringLiteral("advisory_mph")}) {
                const auto s=state.value(key); const int n=s.toInt(-1);
                if(s.isDouble() && n>=5 && n<=70 && n%5==0) item.insert(key,n);
            }
            if(state.value(QStringLiteral("lane_closed_reported")).toBool()) item.insert(QStringLiteral("laneClosed"),true);
            const auto lanes=state.value(QStringLiteral("closed_lanes")).toArray();
            const int laneCount=state.value(QStringLiteral("lane_count")).toInt();
            QVariantList closed;
            for(const auto &l:lanes) if(l.isDouble() && l.toInt()>0 && l.toInt()<=laneCount && laneCount<=8) closed.append(l.toInt());
            if(!closed.isEmpty()) {
                item.insert(QStringLiteral("closedLanes"),closed);
                item.insert(QStringLiteral("laneCount"),laneCount);
            }
            if(item.isEmpty()) continue;
            item.insert(QStringLiteral("direction"),o.value(QStringLiteral("source_direction")).toString());
            item.insert(QStringLiteral("road"),road);
            const auto unit=o.value(QStringLiteral("unit_id")).toString();
            const auto index=o.value(QStringLiteral("index")).toString();
            if(!unit.isEmpty() && unit.size()<=128 && !index.isEmpty() && index.size()<=32) {
                item.insert(QStringLiteral("id"),QStringLiteral("ntis:signal:")+unit+QLatin1Char(':')+index);
                item.insert(QStringLiteral("geometry"),QVariantMap{
                    {QStringLiteral("type"),QStringLiteral("Point")},
                    {QStringLiteral("coordinates"),o.value(QStringLiteral("coordinates")).toArray().toVariantList()}});
                item.insert(QStringLiteral("type"),QStringLiteral("nh_signal"));
                item.insert(QStringLiteral("publication"),pub);
                item.insert(QStringLiteral("source"),QStringLiteral("ntis"));
                item.insert(QStringLiteral("attribution"),json.value(QStringLiteral("attribution")).toString());
                item.insert(QStringLiteral("endTime"),QDateTime::fromMSecsSinceEpoch(
                    qint64(qMin(end,expires)*1000),Qt::UTC).toString(Qt::ISODate));
                item.insert(QStringLiteral("navigation_eligible"),false);
                item.insert(QStringLiteral("redistribution_allowed"),false);
                item.insert(QStringLiteral("approximate"),true);
            }
            until=qMin(until,end);
        } else {
            const auto ref=o.value(QStringLiteral("reference")).toObject();
            if(ref.value(QStringLiteral("road")).toString()!=road || ref.value(QStringLiteral("status")).toString()!=QLatin1String("source_direction_confirmed")) continue;
            const auto actual=o.value(QStringLiteral("speed_kph")).toObject();
            const auto baseline=o.value(QStringLiteral("profile_speed_kph")).toObject();
            auto valid=[&](const QJsonObject &m,double max) {
                const double t=timestamp(m.value(QStringLiteral("measured")));
                const auto r=m.value(QStringLiteral("value"));
                return qIsFinite(t) && t<=now && t>=now-180 && r.isDouble() && r.toDouble()>=0 && r.toDouble()<=max;
            };
            if(!valid(actual,250)) continue;
            item.insert(QStringLiteral("speedKph"),actual.value(QStringLiteral("value")).toDouble());
            until=qMin(until,timestamp(actual.value(QStringLiteral("measured")))+180);
            if(valid(baseline,250) && baseline.value(QStringLiteral("value")).toDouble()>0 &&
                qAbs(timestamp(actual.value(QStringLiteral("measured")))-timestamp(baseline.value(QStringLiteral("measured"))))<=60) {
                item.insert(QStringLiteral("profileKph"),baseline.value(QStringLiteral("value")).toDouble());
                until=qMin(until,timestamp(baseline.value(QStringLiteral("measured")))+180);
            }
            const auto travel=o.value(QStringLiteral("travel_time_seconds")).toObject();
            const auto normal=o.value(QStringLiteral("profile_travel_time_seconds")).toObject();
            if(valid(travel,86400) && valid(normal,86400) && normal.value(QStringLiteral("value")).toDouble()>0 &&
               qAbs(timestamp(travel.value(QStringLiteral("measured")))-timestamp(normal.value(QStringLiteral("measured"))))<=60) {
                item.insert(QStringLiteral("linkDelaySeconds"),qMax(0.0,travel.value(QStringLiteral("value")).toDouble()-normal.value(QStringLiteral("value")).toDouble()));
                until=qMin(until,qMin(timestamp(travel.value(QStringLiteral("measured"))),timestamp(normal.value(QStringLiteral("measured"))))+180);
            }
            item.insert(QStringLiteral("direction"),ref.value(QStringLiteral("direction")).toString());
        }
        out.append(item);
    }
    if(until<=now) return {};
    expiry=QDateTime::fromMSecsSinceEpoch(qint64(until*1000),Qt::UTC);
    return out;
}
void TrafficIncidents::clearUkRoad()
{
    ++m_ukGeneration;
    if(m_ukSignalReply) m_ukSignalReply->abort();
    if(m_ukFusedReply) m_ukFusedReply->abort();
    m_ukSignalReply.clear(); m_ukFusedReply.clear();
    m_ukExpiry.stop(); m_ukRequest.invalidate(); m_ukSignals.clear(); m_ukFused.clear();
    m_ukRoad.clear(); m_ukStatus.clear();
    emit ukTrafficChanged();
}
void TrafficIncidents::updateUkRoad(const QString &text)
{
    const auto road=ukRoadNumber(text);
    if(road.isEmpty() || !m_settings->trafficIncidents() || !m_settings->privateTrafficEnabled() || !m_settings->privateTrafficConfigured() || m_client->fixtureMode()) {
        if(!m_ukRoad.isEmpty()) clearUkRoad();
        return;
    }
    if(road!=m_ukRoad) { clearUkRoad(); m_ukRoad=road; emit ukTrafficChanged(); }
    if(m_ukSignalReply || m_ukFusedReply || (m_ukRequest.isValid() && m_ukRequest.elapsed()<30000)) return;
    m_ukRequest.start(); m_ukStatus=QStringLiteral("loading"); emit ukTrafficChanged();
    const auto generation=++m_ukGeneration;
    auto finish=[this,generation,road](bool isSignalFeed,bool ok,const QJsonObject &json,int) {
        if(generation!=m_ukGeneration) return;
        if(isSignalFeed) m_ukSignalReply.clear(); else m_ukFusedReply.clear();
        QDateTime expiry;
        const auto now=QDateTime::currentDateTimeUtc();
        auto values=ok?parseUkRoad(json,road,isSignalFeed,now.toMSecsSinceEpoch()/1000,expiry):QVariantList();
        if(isSignalFeed) m_ukSignals=values; else m_ukFused=values;
        if(expiry.isValid() && !values.isEmpty()) {
            const int ms=int(qBound(qint64(1),now.msecsTo(expiry),qint64(180000)));
            if(!m_ukExpiry.isActive() || m_ukExpiry.remainingTime()>ms) m_ukExpiry.start(ms);
        }
        m_ukStatus=(!m_ukSignals.isEmpty() || !m_ukFused.isEmpty())?QStringLiteral("ready"):
            ((m_ukSignalReply || m_ukFusedReply)?QStringLiteral("loading"):QStringLiteral("unavailable"));
        emit ukTrafficChanged();
    };
    m_ukSignalReply=privateGetEndpoint(QStringLiteral("GB.signals"),road,[finish](bool ok,const QJsonObject &j,int status){finish(true,ok,j,status);});
    m_ukFusedReply=privateGetEndpoint(QStringLiteral("GB.fused"),road,[finish](bool ok,const QJsonObject &j,int status){finish(false,ok,j,status);});
}


bool TrafficIncidents::parseNhVms(
    const QJsonObject &json,
    qint64 now,
    QVariantList &items,
    QDateTime &expiry)
{
    items.clear();
    expiry = QDateTime();

    const auto attr =
        json.value(QStringLiteral("attribution")).toString();

    if (json.value(QStringLiteral("schema_version")).toInt() != 1 ||
        json.value(QStringLiteral("private")) != QJsonValue(true) ||
        json.value(QStringLiteral("navigation_eligible")) != QJsonValue(false) ||
        json.value(QStringLiteral("redistribution_allowed")) != QJsonValue(false) ||
        json.value(QStringLiteral("complete")) != QJsonValue(true) ||
        json.value(QStringLiteral("mode")).toString() !=
            QLatin1String("compact-authoritative-development") ||
        attr.isEmpty())
        return false;

    const auto dataset = json.value(QStringLiteral("datasets"))
        .toObject().value(QStringLiteral("dvms")).toObject();

    if (dataset.value(QStringLiteral("status")).toString() !=
            QLatin1String("fresh"))
        return false;

    const auto publication =
        dataset.value(QStringLiteral("publication"));
    const auto finished =
        dataset.value(QStringLiteral("last_success"));
    const auto ttl =
        dataset.value(QStringLiteral("max_age_seconds"));

    if (!publication.isDouble() ||
        !finished.isDouble() ||
        !ttl.isDouble())
        return false;

    const double pub = publication.toDouble();
    const double receipt = finished.toDouble();
    const double ageLimit = ttl.toDouble();

    if (!qIsFinite(pub) || !qIsFinite(receipt) ||
        !qIsFinite(ageLimit) ||
        pub <= 0 || receipt <= 0 ||
        pub > now + 120 || receipt > now + 120 ||
        ageLimit <= 0 || ageLimit > 180)
        return false;

    const double until =
        qMin(double(now) + ageLimit,
             qMin(pub, receipt) + ageLimit);

    if (until <= now)
        return false;

    const auto values = dataset.value(QStringLiteral("items"));

    if (!values.isArray())
        return false;

    const auto array = values.toArray();

    if (dataset.value(QStringLiteral("records")).toInt(-1)
            != array.size())
        return false;

    QSet<QString> seen;
    QVariantList parsed;

    for (const auto &value : array) {
        if (!value.isObject())
            continue;

        const auto o = value.toObject();
        const auto id = o.value(QStringLiteral("id")).toString();
        const auto coordinates =
            o.value(QStringLiteral("coordinates"));

        if (id.isEmpty() || seen.contains(id) ||
            !validPoint(coordinates) ||
            coordinates.toArray().size() != 2)
            continue;

        const auto xy = coordinates.toArray();

        if (xy.at(0).toDouble() < -7 ||
            xy.at(0).toDouble() > 2.5 ||
            xy.at(1).toDouble() < 49 ||
            xy.at(1).toDouble() > 56.5)
            continue;

        const auto messages =
            o.value(QStringLiteral("messages"));

        if (!messages.isArray() ||
            messages.toArray().isEmpty())
            continue;

        QVariantMap item = o.toVariantMap();

        item.insert(QStringLiteral("id"),
                    QStringLiteral("nh:dvms:") + id);
        item.insert(QStringLiteral("source"),
                    QStringLiteral("national-highways-dvms"));
        item.insert(QStringLiteral("attribution"), attr);
        item.insert(QStringLiteral("approximate"), true);
        item.insert(QStringLiteral("directionVerified"), false);
        item.insert(QStringLiteral("navigation_eligible"), false);
        item.insert(QStringLiteral("redistribution_allowed"), false);

        item.insert(
            QStringLiteral("geometry"),
            QVariantMap{
                {QStringLiteral("type"), QStringLiteral("Point")},
                {QStringLiteral("coordinates"), coordinates.toVariant()}
            });

        seen.insert(id);
        parsed.append(item);
    }

    expiry = QDateTime::fromMSecsSinceEpoch(
        qint64(until * 1000), Qt::UTC);

    items = parsed;
    return true;
}


void TrafficIncidents::clearNhVms()
{
    if (!m_nhVmsReply && m_nhVmsItems.isEmpty() &&
        m_nhVmsBbox.isEmpty() && !m_nhVmsRequest.isValid() &&
        !m_nhVmsExpiry.isActive() &&
        m_nhVmsStatus == QLatin1String("idle"))
        return;

    ++m_nhVmsGeneration;

    if (m_nhVmsReply)
        m_nhVmsReply->abort();

    m_nhVmsReply.clear();
    m_nhVmsExpiry.stop();
    m_nhVmsRequest.invalidate();

    m_nhVmsItems.clear();
    m_nhVmsBbox.clear();
    m_nhVmsStatus = QStringLiteral("idle");

    emit nhVmsChanged();
}

void TrafficIncidents::refreshNhVms(
    bool wanted,
    const Coordinates &coords,
    const QVector<qreal> &distances,
    qreal progress)
{
    if (!wanted ||
        !m_settings->trafficIncidents() ||
        !m_settings->privateTrafficEnabled() ||
        !m_settings->privateTrafficConfigured() ||
        m_client->fixtureMode()) {

        if (m_nhVmsReply || !m_nhVmsItems.isEmpty() ||
            !m_nhVmsBbox.isEmpty())
            clearNhVms();

        return;
    }

    const auto bounded =
        requestUrl(QStringLiteral("unused"),
                   coords, distances, progress);

    if (bounded.isEmpty()) {
        if (m_nhVmsReply || !m_nhVmsBbox.isEmpty())
            clearNhVms();
        return;
    }

    const auto box =
        QUrlQuery(bounded).queryItemValue(
            QStringLiteral("bbox"));

    if (box.isEmpty())
        return;

    if (m_nhVmsReply ||
        (m_nhVmsRequest.isValid() &&
         m_nhVmsRequest.elapsed() < 60000))
        return;

    m_nhVmsRequest.start();

    if (box != m_nhVmsBbox) {
        m_nhVmsItems.clear();
        m_nhVmsExpiry.stop();
    }

    m_nhVmsBbox = box;
    m_nhVmsStatus = QStringLiteral("loading");

    emit nhVmsChanged();

    const auto generation = ++m_nhVmsGeneration;

    m_nhVmsReply = privateGetEndpoint(
        QStringLiteral("GB.mobile.vms"),
        box,
        [this, generation, coords, distances, progress](bool ok,
                           const QJsonObject &json,
                           int status) {

        if (generation != m_nhVmsGeneration)
            return;

        m_nhVmsReply.clear();

        QVariantList items;
        QDateTime expiry;

        const auto now = QDateTime::currentDateTimeUtc();

        const bool accepted =
            ok && parseNhVms(
                json,
                now.toMSecsSinceEpoch() / 1000,
                items,
                expiry);

        if (accepted) {
            m_nhVmsItems = matchNhRoute(
                items, coords, distances, progress);
            m_nhVmsStatus = QStringLiteral("ready");

            m_nhVmsExpiry.start(int(qBound(
                qint64(1),
                now.msecsTo(expiry),
                qint64(180000))));
        } else {
            m_nhVmsItems.clear();
            m_nhVmsExpiry.stop();
            m_nhVmsStatus = QStringLiteral("unavailable");
        }

        qInfo("National Highways DVMS: HTTP %d, accepted=%d, records=%d",
              status, int(accepted), m_nhVmsItems.size());

        emit nhVmsChanged();
    });
}


bool TrafficIncidents::parseNhRestrictions(
    const QJsonObject &json,
    bool speeds,
    qint64 now,
    QVariantList &items,
    QDateTime &expiry)
{
    items.clear();
    expiry = QDateTime();

    const auto attribution =
        json.value(QStringLiteral("attribution")).toString();

    if (json.value(QStringLiteral("schema_version")).toInt() != 1 ||
        json.value(QStringLiteral("private")) != QJsonValue(true) ||
        json.value(QStringLiteral("navigation_eligible")) != QJsonValue(false) ||
        json.value(QStringLiteral("redistribution_allowed")) != QJsonValue(false) ||
        json.value(QStringLiteral("complete")) != QJsonValue(true) ||
        json.value(QStringLiteral("mode")).toString() !=
            QLatin1String("compact-authoritative-development") ||
        attribution.isEmpty())
        return false;

    const QString prefix = speeds
        ? QStringLiteral("speed")
        : QStringLiteral("closures");

    const auto datasets =
        json.value(QStringLiteral("datasets")).toObject();

    QVariantList parsed;
    QSet<QString> seen;
    double earliest = double(now) + 1200;

    for (bool planned : {false, true}) {
        const QString name = prefix + (
            planned ? QStringLiteral("-planned")
                    : QStringLiteral("-unplanned"));

        const auto dataset = datasets.value(name).toObject();

        if (dataset.value(QStringLiteral("status")).toString()
                != QLatin1String("fresh"))
            return false;

        const auto publication =
            dataset.value(QStringLiteral("publication"));
        const auto finished =
            dataset.value(QStringLiteral("last_success"));
        const auto ttl =
            dataset.value(QStringLiteral("max_age_seconds"));

        if (!publication.isDouble() ||
            !finished.isDouble() ||
            !ttl.isDouble())
            return false;

        const double pub = publication.toDouble();
        const double receipt = finished.toDouble();
        const double ageLimit = ttl.toDouble();

        const double maxTtl = planned
            ? 1200.0 : (speeds ? 180.0 : 300.0);

        if (!qIsFinite(pub) || !qIsFinite(receipt) ||
            !qIsFinite(ageLimit) ||
            pub <= 0 || receipt <= 0 ||
            pub > now + 120 || receipt > now + 120 ||
            ageLimit <= 0 || ageLimit > maxTtl)
            return false;

        const double until = qMin(
            double(now) + ageLimit,
            qMin(pub, receipt) + ageLimit);

        if (until <= now)
            return false;

        earliest = qMin(earliest, until);

        const auto values =
            dataset.value(QStringLiteral("items"));

        if (!values.isArray())
            return false;

        const auto array = values.toArray();

        if (dataset.value(QStringLiteral("records")).toInt(-1)
                != array.size())
            return false;

        for (const auto &value : array) {
            const auto o = value.toObject();

            const QString id =
                o.value(QStringLiteral("id")).toString();

            const QString status =
                o.value(QStringLiteral("status")).toString();

            if (id.isEmpty() ||
                (status != QLatin1String("active") &&
                 status != QLatin1String("planned")))
                continue;

            const auto startValue =
                o.value(QStringLiteral("start"));
            const auto endValue =
                o.value(QStringLiteral("end"));

            if (!startValue.isDouble())
                continue;

            const double start = startValue.toDouble();

            if (!qIsFinite(start) || start <= 0)
                continue;

            if (!endValue.isNull() &&
                !endValue.isUndefined() &&
                !endValue.isDouble())
                continue;

            const double end = endValue.isDouble()
                ? endValue.toDouble() : 0;

            if (endValue.isDouble() &&
                (!qIsFinite(end) ||
                 end <= now || end <= start))
                continue;

            const bool future =
                status == QLatin1String("planned");

            if (!future && start > now)
                continue;

            if (future && start > now + 86400)
                continue;

            if (speeds) {
                const auto speedValue =
                    o.value(QStringLiteral("speed_mph"));

                const double mph = speedValue.toDouble();

                const QString compliance =
                    o.value(QStringLiteral("compliance")).toString();

                if (!speedValue.isDouble() ||
                    !qIsFinite(mph) ||
                    mph <= 0 || mph > 70 ||
                    (compliance != QLatin1String("mandatory") &&
                     compliance != QLatin1String("advisory")))
                    continue;
            }

            int part = 0;

            for (const auto &locValue :
                 o.value(QStringLiteral("locations")).toArray()) {

                const int index = part++;
                const auto loc = locValue.toObject();
                const auto geometry =
                    loc.value(QStringLiteral("geometry")).toObject();

                if (geometry.value(QStringLiteral("type")).toString()
                        != QLatin1String("LineString"))
                    continue;

                const auto line =
                    geometry.value(QStringLiteral("coordinates")).toArray();

                if (line.size() < 2)
                    continue;

                bool valid = true;

                for (const auto &point : line) {
                    if (!validPoint(point) ||
                        point.toArray().size() != 2) {
                        valid = false;
                        break;
                    }

                    const auto xy = point.toArray();

                    if (xy.at(0).toDouble() < -7 ||
                        xy.at(0).toDouble() > 2.5 ||
                        xy.at(1).toDouble() < 49 ||
                        xy.at(1).toDouble() > 56.5) {
                        valid = false;
                        break;
                    }
                }

                if (!valid)
                    continue;

                const QString key =
                    QStringLiteral("nh:") + name +
                    QStringLiteral(":") + id +
                    QStringLiteral(":") + QString::number(index);

                if (seen.contains(key))
                    continue;

                QVariantMap item = o.toVariantMap();
                item.remove(QStringLiteral("locations"));

                item.insert(QStringLiteral("id"), key);
                item.insert(QStringLiteral("source"),
                            QStringLiteral("national-highways-rest"));

                item.insert(QStringLiteral("dataset"), name);
                item.insert(QStringLiteral("geometry"),
                            geometry.toVariantMap());

                item.insert(QStringLiteral("references"),
                            loc.value(QStringLiteral("references")).toVariant());

                item.insert(QStringLiteral("carriageways"),
                            loc.value(QStringLiteral("carriageways")).toVariant());

                item.insert(QStringLiteral("locationDescription"),
                            loc.value(QStringLiteral("description")).toVariant());

                item.insert(QStringLiteral("planned"), future);
                item.insert(QStringLiteral("attribution"), attribution);
                item.insert(QStringLiteral("approximate"), true);
                item.insert(QStringLiteral("directionVerified"), false);
                item.insert(QStringLiteral("navigation_eligible"), false);
                item.insert(QStringLiteral("redistribution_allowed"), false);

                const double itemExpiry = end > 0
                    ? qMin(end, until) : until;

                item.insert(
                    QStringLiteral("endTime"),
                    QDateTime::fromMSecsSinceEpoch(
                        qint64(itemExpiry * 1000), Qt::UTC)
                        .toString(Qt::ISODate));

                seen.insert(key);
                parsed.append(item);

                earliest = qMin(earliest, itemExpiry);
            }
        }
    }

    if (earliest <= now)
        return false;

    expiry = QDateTime::fromMSecsSinceEpoch(
        qint64(earliest * 1000), Qt::UTC);

    items = parsed;
    return true;
}


void TrafficIncidents::clearNhRestriction(
    NhRestrictionFeed &feed)
{
    if (!feed.reply && feed.items.isEmpty() &&
        feed.bbox.isEmpty() && !feed.request.isValid() &&
        !feed.expiry.isActive() &&
        feed.status == QLatin1String("idle"))
        return;

    ++feed.generation;

    if (feed.reply)
        feed.reply->abort();

    feed.reply.clear();
    feed.expiry.stop();
    feed.request.invalidate();
    feed.items.clear();
    feed.bbox.clear();
    feed.status = QStringLiteral("idle");

    emit nhRestrictionsChanged();
}

void TrafficIncidents::refreshNhRestriction(
    bool speeds,
    bool wanted,
    const Coordinates &coords,
    const QVector<qreal> &distances,
    qreal progress)
{
    auto *feed = speeds ? &m_nhSpeeds : &m_nhClosures;

    if (!wanted ||
        !m_settings->trafficIncidents() ||
        !m_settings->privateTrafficEnabled() ||
        !m_settings->privateTrafficConfigured() ||
        m_client->fixtureMode()) {

        if (feed->reply || !feed->bbox.isEmpty())
            clearNhRestriction(*feed);

        return;
    }

    const auto bounded = requestUrl(
        QStringLiteral("unused"),
        coords, distances, progress);

    if (bounded.isEmpty()) {
        if (feed->reply || !feed->bbox.isEmpty())
            clearNhRestriction(*feed);

        return;
    }

    const auto box = QUrlQuery(bounded)
        .queryItemValue(QStringLiteral("bbox"));

    if (box.isEmpty())
        return;

    const int interval = speeds ? 60000 : 90000;

    if (feed->reply ||
        (feed->request.isValid() &&
         feed->request.elapsed() < interval))
        return;

    feed->request.start();

    if (feed->bbox != box) {
        feed->items.clear();
        feed->expiry.stop();
    }

    feed->bbox = box;
    feed->status = QStringLiteral("loading");

    emit nhRestrictionsChanged();

    const auto generation = ++feed->generation;

    const auto endpoint = speeds
        ? QStringLiteral("GB.mobile.speeds")
        : QStringLiteral("GB.mobile.closures");

    feed->reply = privateGetEndpoint(
        endpoint, box,
        [this, feed, generation, speeds, coords, distances, progress](
            bool ok, const QJsonObject &json, int status) {

        if (generation != feed->generation)
            return;

        feed->reply.clear();

        QVariantList parsed;
        QDateTime expiry;

        const auto now = QDateTime::currentDateTimeUtc();

        const bool accepted = ok &&
            parseNhRestrictions(
                json, speeds,
                now.toMSecsSinceEpoch() / 1000,
                parsed, expiry);

        if (accepted) {
            feed->items = matchNhRoute(
                parsed, coords, distances, progress);
            feed->status = QStringLiteral("ready");

            feed->expiry.start(int(qBound(
                qint64(1),
                now.msecsTo(expiry),
                qint64(speeds ? 180000 : 300000))));

        } else {
            feed->items.clear();
            feed->expiry.stop();
            feed->status = QStringLiteral("unavailable");
        }

        qInfo("National Highways %s: HTTP %d, accepted=%d, records=%d",
              speeds ? "speeds" : "closures",
              status, int(accepted), feed->items.size());

        emit nhRestrictionsChanged();
    });
}


QVariantList TrafficIncidents::matchNhRoute(
    const QVariantList &items,
    const Coordinates &coords,
    const QVector<qreal> &distances,
    qreal progress)
{
    QVariantList out;

    if (coords.size() < 2 ||
        coords.size() != distances.size() ||
        !qIsFinite(progress))
        return out;

    const double limit = progress + 80467.2;

    auto directionBearing = [](QString direction) -> double {
        direction = direction.toLower();

        if (direction == QLatin1String("northbound")) return 0;
        if (direction == QLatin1String("northeastbound")) return 45;
        if (direction == QLatin1String("eastbound")) return 90;
        if (direction == QLatin1String("southeastbound")) return 135;
        if (direction == QLatin1String("southbound")) return 180;
        if (direction == QLatin1String("southwestbound")) return 225;
        if (direction == QLatin1String("westbound")) return 270;
        if (direction == QLatin1String("northwestbound")) return 315;

        return -1;
    };

    for (const auto &value : items) {
        auto item = value.toMap();

        const auto geometry =
            item.value(QStringLiteral("geometry")).toMap();

        const auto kind =
            geometry.value(QStringLiteral("type")).toString();

        const bool point = kind == QLatin1String("Point");

        QVariantList points;

        if (point) {
            points.append(QVariant(
                geometry.value(QStringLiteral("coordinates"))));
        } else if (kind == QLatin1String("LineString")) {
            points = geometry.value(
                QStringLiteral("coordinates")).toList();
        } else {
            continue;
        }

        QVector<double> directions;

        const double signDirection = directionBearing(
            item.value(QStringLiteral("direction")).toString());

        if (signDirection >= 0)
            directions.append(signDirection);

        for (const auto &ref :
             item.value(QStringLiteral("references")).toList()) {

            const auto reference = ref.toMap();

            const double bearing = directionBearing(
                reference.value(QStringLiteral("direction")).toString());

            if (bearing >= 0 && !directions.contains(bearing))
                directions.append(bearing);
        }

        const bool signal = item.value(QStringLiteral("type")).toString()==QLatin1String("nh_signal");
        const double tolerance = signal ? 25.0 : (point ? 100.0 : 30.0);
        if (signal && (!point || directions.isEmpty())) continue;

        double bestAlong = -1;
        double bestDistance = tolerance;
        bool directionCompatible = false;

        auto examine = [&](double lat, double lon) {
            if (!qIsFinite(lat) || !qIsFinite(lon))
                return;

            for (int i = 0; i + 1 < coords.size(); ++i) {
                if (distances[i+1] < progress)
                    continue;

                if (distances[i] > limit)
                    break;

                if (distances[i+1] - distances[i] < 1)
                    continue;

                const auto &a = coords[i];
                const auto &b = coords[i+1];

                // Cheap bounding-box rejection before projection.
                if (lat < qMin(a.first,b.first) - 0.0015 ||
                    lat > qMax(a.first,b.first) + 0.0015 ||
                    lon < qMin(a.second,b.second) - 0.0025 ||
                    lon > qMax(a.second,b.second) + 0.0025)
                    continue;

                const double heading = NavGeo::bearingDegrees(
                    a.first, a.second, b.first, b.second);

                bool compatible = directions.isEmpty();

                for (double bearing : directions) {
                    if (NavGeo::angleDiff(heading, bearing) <= 45) {
                        compatible = true;
                        break;
                    }
                }

                if (!compatible)
                    continue;

                const auto projection = NavGeo::projectOntoSegment(
                    lat, lon,
                    a.first, a.second,
                    b.first, b.second);

                const double along = distances[i] +
                    projection.t * (distances[i+1] - distances[i]);

                if (along < progress || along > limit ||
                    projection.perpDistance > tolerance)
                    continue;

                if (bestAlong < 0 ||
                    along < bestAlong ||
                    (along == bestAlong &&
                     projection.perpDistance < bestDistance)) {

                    bestAlong = along;
                    bestDistance = projection.perpDistance;
                    directionCompatible = !directions.isEmpty();
                }
            }
        };

        for (int j = 0; j < points.size(); ++j) {
            const auto xy = points[j].toList();

            if (xy.size() != 2)
                continue;

            const double lat = xy[1].toDouble();
            const double lon = xy[0].toDouble();

            examine(lat, lon);

            if (point || j + 1 >= points.size())
                continue;

            const auto next = points[j+1].toList();

            if (next.size() != 2)
                continue;

            const double nextLat = next[1].toDouble();
            const double nextLon = next[0].toDouble();

            const double length = NavGeo::metersBetween(
                lat, lon, nextLat, nextLon);

            if (!qIsFinite(length))
                continue;

            // Sample long sections as well as their vertices.
            const int steps = qBound(
                1, int(qMin(256.0, length / 25.0)) + 1, 256);

            for (int k = 1; k < steps; ++k) {
                const double t = double(k) / steps;

                examine(lat + (nextLat-lat)*t,
                        lon + (nextLon-lon)*t);
            }
        }

        if (bestAlong < 0)
            continue;

        item.insert(QStringLiteral("along"), bestAlong);
        item.insert(QStringLiteral("distance"), bestAlong-progress);
        item.insert(QStringLiteral("routeOffset"), bestDistance);

        item.insert(
            QStringLiteral("directionCompatible"),
            directionCompatible);

        // Never promote geographic relevance to verified navigation data.
        item.insert(QStringLiteral("approximate"), true);
        item.insert(QStringLiteral("directionVerified"), false);
        item.insert(QStringLiteral("navigation_eligible"), false);
        item.insert(QStringLiteral("redistribution_allowed"), false);

        out.append(item);
    }

    std::sort(out.begin(), out.end(),
              [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("distance")).toDouble()
             < b.toMap().value(QStringLiteral("distance")).toDouble();
    });

    return out;
}
