#include "ChargingStations.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QGeoCoordinate>
#include <QUrlQuery>
#include <QNetworkRequest>
#include <QTimer>
#include <QSet>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <QVariantMap>
#include <QStringList>
#include "NavGeo.h"

QUrl ChargingStations::requestUrl(double lat,double lng,double radiusKm,const QVariantList &connectorIds,int operatorId)
{
    if (!QGeoCoordinate(lat,lng).isValid() || !qIsFinite(radiusKm) || radiusKm<=0) return {};
    QUrl url(QStringLiteral("https://api.openchargemap.io/v3/poi/"));
    QUrlQuery q;
    q.addQueryItem("output","json");
    q.addQueryItem("opendata","true");
    q.addQueryItem("latitude",QString::number(lat,'f',6));
    q.addQueryItem("longitude",QString::number(lng,'f',6));
    q.addQueryItem("distance",QString::number(qMin(radiusKm,100.0),'f',2));
    q.addQueryItem("distanceunit","km");
    q.addQueryItem("maxresults","100");
    q.addQueryItem("compact","false");
    q.addQueryItem("verbose","true");
    q.addQueryItem("includecomments","false");
    QStringList ids;
    for (const auto &v:connectorIds) if(v.toInt()>0) {
        ids.append(QString::number(v.toInt()));
        if(v.toInt()==25) ids.append(QStringLiteral("1036"));
    }
    ids.removeDuplicates();
    if (!ids.isEmpty()) q.addQueryItem("connectiontypeid",ids.join(","));
    if (operatorId>0) q.addQueryItem("operatorid",QString::number(operatorId));
    url.setQuery(q);
    return url;
}

QVariantList ChargingStations::parse(const QJsonArray &items,const QVariantList &connectorIds,double minPowerKw,int operatorId)
{
    QVariantList out;
    QSet<int> seen, wanted;
    for (const auto &v:connectorIds) if(v.toInt()>0) {
        wanted.insert(v.toInt());
        if(v.toInt()==25) wanted.insert(1036);
    }
    for(const auto &v:items) {
        const auto o=v.toObject();
        const int id=o.value("ID").toInt();
        if(id<=0 || seen.contains(id) || (operatorId>0 && o.value("OperatorID").toInt()!=operatorId)) continue;
        const auto provider=o.value("DataProvider").toObject();
        if(!provider.value("IsOpenDataLicensed").toBool() ||
           provider.value("Title").toString().isEmpty() || provider.value("License").toString().isEmpty()) continue;
        const auto address=o.value("AddressInfo").toObject();
        if(!address.value("Latitude").isDouble() || !address.value("Longitude").isDouble()) continue;
        const double lat=address.value("Latitude").toDouble(), lng=address.value("Longitude").toDouble();
        if(!QGeoCoordinate(lat,lng).isValid()) continue;
        QVariantList connections;
        double maxPower=0;
        bool matches=false;
        for(const auto &c:o.value("Connections").toArray()) {
            const auto conn=c.toObject();
            const int type=conn.value("ConnectionTypeID").toInt();
            const double power=conn.value("PowerKW").toDouble();
            const bool compatible=(wanted.isEmpty() || wanted.contains(type)) && (minPowerKw<=0 || power>=minPowerKw);
            if(compatible) { matches=true; maxPower=qMax(maxPower,power); }
            connections.append(QVariantMap{{"typeId",type},{"type",conn.value("ConnectionType").toObject().value("Title").toString()},
                {"powerKw",power},{"quantity",conn.value("Quantity").toInt()},{"compatible",compatible},
                {"status",conn.value("StatusType").toObject().value("Title").toString()}});
        }
        if(!matches && (!wanted.isEmpty() || minPowerKw>0)) continue;
        QStringList lines;
        for(const auto &k:{"AddressLine1","Town","Postcode"}) {
            const auto line=address.value(k).toString().trimmed();
            if(!line.isEmpty()) lines.append(line);
        }
        auto title=address.value("Title").toString();
        if(title.isEmpty()) title=QObject::tr("Charging station");
        seen.insert(id);
        out.append(QVariantMap{{"ocmId",id},{"title",title},{"address",lines.join(", ")},{"lat",lat},{"lng",lng},
            {"navLat",lat},{"navLng",lng},{"connections",connections},{"maxPowerKw",maxPower},
            {"operatorId",o.value("OperatorID").toInt()},{"operator",o.value("OperatorInfo").toObject().value("Title").toString()},
            {"status",o.value("StatusType").toObject().value("Title").toString()},
            {"usage",o.value("UsageType").toObject().value("Title").toString()},
            {"cost",o.value("UsageCost").toString()},
            {"dataProvider",o.value("DataProvider").toObject().value("Title").toString()},
            {"dataLicense",o.value("DataProvider").toObject().value("License").toString()},
            {"lastVerified",o.value("DateLastVerified").toString()}});
    }
    return out;
}

void ChargingStations::clear()
{
    ++m_generation;
    auto old=m_reply;
    m_reply.clear();
    if(old) old->abort();
    m_stations.clear();
    m_pendingUrls.clear(); m_route.clear(); m_accumulated.clear(); m_connectors.clear();
    m_key.clear(); m_corridorKm=0; m_failures=0; m_routeLimited=false;
    m_error.clear();
    emit changed();
}

QVariantList ChargingStations::matchRoute(const QVariantList &stations,const QVariantList &coordinates,double corridorKm)
{
    QVariantList result;
    if(coordinates.size()<2 || !qIsFinite(corridorKm) || corridorKm<=0) return result;
    QVector<QGeoCoordinate> route;
    QVector<double> cumulative;
    double total=0;
    for(const auto &v:coordinates) {
        const auto c=v.value<QGeoCoordinate>();
        if(!c.isValid()) return {};
        if(!route.isEmpty()) total+=route.last().distanceTo(c);
        route.append(c); cumulative.append(total);
    }
    QSet<int> seen;
    for(const auto &v:stations) {
        auto p=v.toMap();
        const int id=p.value("ocmId").toInt();
        if(id<=0 || seen.contains(id) || !p.contains("lat") || !p.contains("lng")) continue;
        const QGeoCoordinate c(p.value("lat").toDouble(),p.value("lng").toDouble());
        if(!c.isValid()) continue;
        double best=1e30, along=0;
        for(int i=0;i+1<route.size();++i) {
            const auto &a=route[i], &b=route[i+1];
            // Route segments normally are short. Wrap longitudes around
            // the segment origin to avoid false dateline matches.
            auto wrap=[&](double lng) { return a.longitude()+std::remainder(lng-a.longitude(),360.0); };
            const auto proj=NavGeo::projectOntoSegment(c.latitude(),wrap(c.longitude()),
                    a.latitude(),a.longitude(),b.latitude(),wrap(b.longitude()));
            if(proj.perpDistance<best) {
                best=proj.perpDistance;
                along=cumulative[i]+proj.t*(cumulative[i+1]-cumulative[i]);
            }
        }
        if(best>corridorKm*1000) continue;
        seen.insert(id);
        p["distanceFromRoute"]=best;
        p["distanceAlongRoute"]=along;
        result.append(p);
    }
    std::stable_sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b) {
        return a.toMap().value("distanceAlongRoute").toDouble()<b.toMap().value("distanceAlongRoute").toDouble();
    });
    return result;
}

void ChargingStations::search(const QString &key,double lat,double lng,double radiusKm,
                              const QVariantList &connectorIds,double minPowerKw,int operatorId)
{
    clear();
    const auto url=requestUrl(lat,lng,radiusKm,connectorIds,operatorId);
    if(key.trimmed().isEmpty() || !url.isValid() || url.isEmpty() || !qIsFinite(minPowerKw) || minPowerKw<0) {
        m_error=tr("Enter an Open Charge Map API key and a valid search location.");
        emit changed(); return;
    }
    m_key=key.trimmed().toUtf8(); m_connectors=connectorIds;
    m_minPower=minPowerKw; m_operatorId=operatorId;
    m_pendingUrls.append(url);
    requestNext();
}

void ChargingStations::searchRoute(const QString &key,const QVariantList &coordinates,
                                   double corridorKm,const QVariantList &connectorIds,double minPowerKw)
{
    clear();
    if(key.trimmed().isEmpty() || coordinates.size()<2 || !qIsFinite(corridorKm) ||
        corridorKm<=0 || corridorKm>25 || !qIsFinite(minPowerKw) || minPowerKw<0) {
        m_error=tr("A valid driving route and charging API key are required."); emit changed(); return;
    }
    for(const auto &v:coordinates) if(!v.value<QGeoCoordinate>().isValid()) {
        m_error=tr("A valid driving route is required."); emit changed(); return;
    }
    m_key=key.trimmed().toUtf8(); m_connectors=connectorIds; m_minPower=minPowerKw;
    m_operatorId=0; m_corridorKm=corridorKm; m_route=coordinates;
    // Cover the first 300 km at 30 km intervals, using circles large
    // enough to cover the requested corridor between sample points.
    constexpr double step=30000.0, limit=300000.0;
    double next=0, total=0;
    for(int i=0;i+1<coordinates.size();++i) {
        const auto a=coordinates[i].value<QGeoCoordinate>(), b=coordinates[i+1].value<QGeoCoordinate>();
        const double length=a.distanceTo(b);
        while(next<=total+length && next<=limit) {
            const auto c=a.atDistanceAndAzimuth(qMax(0.0,next-total),a.azimuthTo(b));
            m_pendingUrls.append(requestUrl(c.latitude(),c.longitude(),30+corridorKm,connectorIds,0));
            next+=step;
        }
        total+=length;
        if(total>limit) { m_routeLimited=true; break; }
    }
    requestNext();
}

void ChargingStations::requestNext()
{
    if(m_pendingUrls.isEmpty()) {
        m_reply.clear();
        m_stations=m_route.isEmpty()?m_accumulated:matchRoute(m_accumulated,m_route,m_corridorKm);
        if(m_routeLimited) {
            QVariantList limited;
            for(const auto &p:m_stations) if(p.toMap().value("distanceAlongRoute").toDouble()<=300000) limited.append(p);
            m_stations=limited;
        }
        if(m_failures && m_accumulated.isEmpty()) m_error=tr("Charging stations could not be retrieved.");
        else if(m_failures || m_routeLimited) m_error=tr("Partial results: search limits reached or some areas unavailable (up to 300 km along route).");
        m_key.clear(); m_accumulated.clear(); emit changed(); return;
    }
    QNetworkRequest request(m_pendingUrls.takeFirst());
    request.setRawHeader("X-API-Key",m_key);
    request.setRawHeader("Accept","application/json");
    request.setRawHeader("User-Agent","Ahead/1.1 (Sailfish OS)");
    auto *reply=m_network.get(request);
    m_reply=reply;
    const int gen=m_generation;
    QTimer::singleShot(15000,reply,[reply]() { if(reply->isRunning()) reply->abort(); });
    connect(reply,&QNetworkReply::downloadProgress,this,[reply](qint64 received,qint64 total) {
        if(received>4*1024*1024 || total>4*1024*1024) reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,reply,gen]() {
        reply->deleteLater();
        if(gen!=m_generation) return;
        QJsonParseError parseError;
        const auto doc=QJsonDocument::fromJson(reply->readAll(),&parseError);
        if(reply->error()!=QNetworkReply::NoError || parseError.error!=QJsonParseError::NoError || !doc.isArray()) ++m_failures;
        else {
            if(doc.array().size()>=100) {
                if(!m_route.isEmpty()) m_routeLimited=true;
                else m_error=tr("Search limit reached. Try a smaller search radius.");
            }
            m_accumulated.append(parse(doc.array(),m_connectors,m_minPower,m_operatorId));
        }
        requestNext();
    });
    emit changed();
}
