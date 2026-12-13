#include "ChargingStations.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QGeoCoordinate>
#include <QUrlQuery>
#include <QNetworkRequest>
#include <QTimer>
#include <QSet>
#include <QtMath>

QUrl ChargingStations::requestUrl(double lat,double lng,double radiusKm,const QVariantList &connectorIds,int operatorId)
{
    if (!QGeoCoordinate(lat,lng).isValid() || !qIsFinite(radiusKm) || radiusKm<=0) return {};
    QUrl url(QStringLiteral("https://api.openchargemap.io/v3/poi/"));
    QUrlQuery q;
    q.addQueryItem("output","json");
    q.addQueryItem("latitude",QString::number(lat,'f',6));
    q.addQueryItem("longitude",QString::number(lng,'f',6));
    q.addQueryItem("distance",QString::number(qMin(radiusKm,100.0),'f',2));
    q.addQueryItem("distanceunit","km");
    q.addQueryItem("maxresults","100");
    q.addQueryItem("compact","false");
    q.addQueryItem("verbose","true");
    q.addQueryItem("includecomments","false");
    QStringList ids;
    for (const auto &v:connectorIds) if(v.toInt()>0) ids.append(QString::number(v.toInt()));
    if (!ids.isEmpty()) q.addQueryItem("connectiontypeid",ids.join(","));
    if (operatorId>0) q.addQueryItem("operatorid",QString::number(operatorId));
    url.setQuery(q);
    return url;
}

QVariantList ChargingStations::parse(const QJsonArray &items,const QVariantList &connectorIds,double minPowerKw,int operatorId)
{
    QVariantList out;
    QSet<int> seen, wanted;
    for (const auto &v:connectorIds) if(v.toInt()>0) wanted.insert(v.toInt());
    for(const auto &v:items) {
        const auto o=v.toObject();
        const int id=o.value("ID").toInt();
        if(id<=0 || seen.contains(id) || (operatorId>0 && o.value("OperatorID").toInt()!=operatorId)) continue;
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
    m_error.clear();
    emit changed();
}

void ChargingStations::search(const QString &key,double lat,double lng,double radiusKm,
                              const QVariantList &connectorIds,double minPowerKw,int operatorId)
{
    clear();
    const auto url=requestUrl(lat,lng,radiusKm,connectorIds,operatorId);
    if(key.trimmed().isEmpty() || !url.isValid() || url.isEmpty() || !qIsFinite(minPowerKw) || minPowerKw<0) {
        m_error=tr("Enter an Open Charge Map API key and a valid search location.");
        emit changed();
        return;
    }
    QNetworkRequest request(url);
    request.setRawHeader("X-API-Key",key.trimmed().toUtf8());
    request.setRawHeader("Accept","application/json");
    request.setRawHeader("User-Agent","Ahead/1.1 (Sailfish OS)");
    auto *reply=m_network.get(request);
    m_reply=reply;
    const int gen=m_generation;
    QTimer::singleShot(15000,reply,[reply]() { if(reply->isRunning()) reply->abort(); });
    connect(reply,&QNetworkReply::downloadProgress,this,[reply](qint64 received,qint64 total) {
        if(received>4*1024*1024 || total>4*1024*1024) reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,reply,gen,connectorIds,minPowerKw,operatorId]() {
        reply->deleteLater();
        if(gen!=m_generation) return;
        m_reply.clear();
        QJsonParseError parseError;
        const auto doc=QJsonDocument::fromJson(reply->readAll(),&parseError);
        if(reply->error()!=QNetworkReply::NoError || parseError.error!=QJsonParseError::NoError || !doc.isArray())
            m_error=tr("Charging stations could not be retrieved.");
        else m_stations=parse(doc.array(),connectorIds,minPowerKw,operatorId);
        emit changed();
    });
    emit changed();
}
