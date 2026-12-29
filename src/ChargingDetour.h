#pragma once
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QPointer>
#include <QNetworkReply>
#include <QStringList>
#include <QDateTime>
class AppSettings;
class HereClient;
class ChargingDetour : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantMap result READ result NOTIFY changed)
public:
    ChargingDetour(AppSettings *settings,HereClient *client,QObject *parent=nullptr);
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QVariantMap result() const { return m_result; }
    ~ChargingDetour() override;
    static QVariantMap compareRoutes(const QVariantMap &baseline,const QVariantMap &proposed,const QDateTime &departure);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void preview(const QVariantMap &from,const QVariantMap &destination,
        const QVariantList &stops,const QVariantMap &charger,const QString &provider,
        const QStringList &avoidSegments, const QStringList &valhallaAvoidances = QStringList());
signals:
    void changed();
private:
    AppSettings *m_settings;
    HereClient *m_client;
    QPointer<QNetworkReply> m_reply;
    int m_generation=0;
    bool m_busy=false;
    QString m_error;
    QVariantMap m_result;
};
