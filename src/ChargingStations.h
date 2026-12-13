#pragma once
#include <QObject>
#include <QVariantList>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QNetworkReply>
#include <QUrl>
#include <QJsonArray>

class ChargingStations : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList stations READ stations NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit ChargingStations(QObject *parent=nullptr) : QObject(parent) {}
    QVariantList stations() const { return m_stations; }
    bool busy() const { return !m_reply.isNull(); }
    QString error() const { return m_error; }
    Q_INVOKABLE void search(const QString &key,double lat,double lng,double radiusKm,
                           const QVariantList &connectorIds,double minPowerKw,int operatorId=0);
    Q_INVOKABLE void clear();
    static QUrl requestUrl(double lat,double lng,double radiusKm,const QVariantList &connectorIds,int operatorId);
    static QVariantList parse(const QJsonArray &items,const QVariantList &connectorIds,double minPowerKw,int operatorId);
signals:
    void changed();
private:
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QVariantList m_stations;
    QString m_error;
    int m_generation=0;
};
