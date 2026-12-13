#include "ChargingDetour.h"
#include "AppSettings.h"
#include "HereClient.h"
#include "HereUrls.h"
#include "ItineraryParser.h"
#include <QGeoCoordinate>
#include <QDateTime>

namespace {
bool point(const QVariantMap &p, HereUrls::LatLng &out)
{
    bool latOk=false,lngOk=false;
    out.lat=p.value("navLat",p.value("lat")).toDouble(&latOk);
    out.lng=p.value("navLng",p.value("lng")).toDouble(&lngOk);
    return latOk && lngOk && QGeoCoordinate(out.lat,out.lng).isValid();
}
QVariantMap usable(const QJsonObject &json,bool tomtom,const QVariantList &stops)
{
    const auto routes=tomtom ? ItineraryParser::parseTomtom(json) :
        ItineraryParser::parseRoutes(json,QStringLiteral("car"));
    for(const auto &v:routes) {
        const auto r=v.toMap();
        if(r.value("length").toDouble()>0 && r.value("duration").toInt()>0 &&
           ItineraryParser::matchesVias(r,stops)) return r;
    }
    return {};
}
}

ChargingDetour::ChargingDetour(AppSettings *settings,HereClient *client,QObject *parent)
    : QObject(parent),m_settings(settings),m_client(client) {}

void ChargingDetour::clear()
{
    ++m_generation;
    auto reply=m_reply; m_reply.clear();
    if(reply) reply->abort();
    m_busy=false; m_error.clear(); m_result.clear(); emit changed();
}

void ChargingDetour::preview(const QVariantMap &from,const QVariantMap &destination,
    const QVariantList &stops,const QVariantMap &charger,const QString &provider,
    const QStringList &avoidSegments)
{
    clear();
    HereUrls::LatLng a,b,c;
    if(stops.size()>=5 || !point(from,a) || !point(destination,b) || !point(charger,c)
        || m_client->fixtureMode()) {
        m_error=tr("A live driving route with space for another stop is required.");
        emit changed(); return;
    }
    QVector<HereUrls::LatLng> vias;
    for(const auto &v:stops) {
        HereUrls::LatLng p;
        if(!point(v.toMap(),p)) { m_error=tr("Invalid intermediate stop."); emit changed(); return; }
        vias.append(p);
    }
    const bool tomtom=provider.compare(QLatin1String("tomtom"), Qt::CaseInsensitive)==0;
    const QString key=tomtom?m_settings->tomtomApiKey():m_settings->hereApiKey();
    if(key.trimmed().isEmpty()) { m_error=tr("Routing API key required."); emit changed(); return; }
    auto withCharger=vias; withCharger.append(c);
    auto proposed=stops; proposed.append(charger);
    const auto url=[&](const QVector<HereUrls::LatLng> &points) {
        return tomtom ? HereUrls::tomtomRoute(key,a,b,m_settings->lang(),0,-1,points) :
            HereUrls::route(key,QStringLiteral("car"),a,b,m_settings->lang(),m_settings->units(),0,-1,points);
    };
    const auto baselineUrl=url(vias), proposedUrl=url(withCharger);
    const QByteArray body=(!tomtom && !avoidSegments.isEmpty())?HereUrls::avoidSegmentsBody(avoidSegments):QByteArray();
    const int gen=m_generation;
    m_busy=true; emit changed();
    auto send=[this,body](const QUrl &u,HereClient::Callback cb) {
        return body.isEmpty()?m_client->get(u,QString(),cb):m_client->post(u,body,QString(),cb);
    };
    m_reply=send(baselineUrl,[this,gen,tomtom,stops,proposed,proposedUrl,send](bool ok,const QJsonObject &json,const QString &) {
        if(gen!=m_generation) return;
        const auto base=ok?usable(json,tomtom,stops):QVariantMap();
        if(base.isEmpty()) {
            m_busy=false; m_reply.clear(); m_error=tr("Could not calculate the comparison route."); emit changed(); return;
        }
        m_reply=send(proposedUrl,[this,gen,tomtom,base,proposed](bool ok,const QJsonObject &json,const QString &) {
            if(gen!=m_generation) return;
            m_busy=false; m_reply.clear();
            const auto route=ok?usable(json,tomtom,proposed):QVariantMap();
            if(route.isEmpty()) m_error=tr("Could not calculate a route through this charging station.");
            else {
                const int seconds=route.value("duration").toInt();
                m_result={{"extraMetres",route.value("length").toDouble()-base.value("length").toDouble()},
                    {"extraSeconds",seconds-base.value("duration").toInt()},
                    {"duration",seconds},{"length",route.value("length")},
                    {"arrivalTime",QDateTime::currentDateTime().addSecs(seconds).toString(Qt::ISODate)}};
            }
            emit changed();
        });
    });
}
