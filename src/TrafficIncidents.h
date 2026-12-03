#pragma once
#include <QObject>
#include <QVariantList>
#include <QPair>
#include <QVector>
#include <QUrl>
#include <QPointer>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <functional>
#include <QElapsedTimer>
#include <QTimer>
#include <QSet>
#include <QDateTime>
#include <QStringList>
#include <QJsonObject>
class AppSettings;
class HereClient;
class TrafficIncidents : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList incidents READ incidents NOTIFY changed)
    Q_PROPERTY(QVariantList freeDriveIncidents READ freeDriveIncidents NOTIFY freeDriveChanged)
    Q_PROPERTY(QVariantList ukSignals READ ukSignals NOTIFY ukTrafficChanged)
    Q_PROPERTY(QVariantList ukFused READ ukFused NOTIFY ukTrafficChanged)
    Q_PROPERTY(QString ukRoad READ ukRoad NOTIFY ukTrafficChanged)
    Q_PROPERTY(QString ukStatus READ ukStatus NOTIFY ukTrafficChanged)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    using Coordinates = QVector<QPair<double,double>>;
    TrafficIncidents(AppSettings *settings, HereClient *client, QObject *parent = nullptr);
    QVariantList incidents() const { return mergeIncidents(m_items,m_ntisItems); }
    QString status() const { return m_status; }
    void update(const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    void clear();
    QVariantList freeDriveIncidents() const { return m_freeItems; }
    Q_INVOKABLE void updateFreeDrive(double lat, double lon, double heading, double accuracy, double speed);
    Q_INVOKABLE void stopFreeDrive();
    Q_INVOKABLE void testPrivateConnection();
    Q_INVOKABLE void updateUkRoad(const QString &roadText);
    Q_INVOKABLE void clearUkRoad();
    QVariantList ukSignals() const { return m_ukSignals; }
    QVariantList ukFused() const { return m_ukFused; }
    QString ukRoad() const { return m_ukRoad; }
    QString ukStatus() const { return m_ukStatus; }
    static QString ukRoadNumber(const QString &text);
    static QVariantList parseUkRoad(const QJsonObject &json,const QString &road,bool isSignalFeed,qint64 now,QDateTime &expiry);
    Q_INVOKABLE bool alreadyWarned(const QString &id) const { return m_warned.contains(id); }
    Q_INVOKABLE void markWarned(const QString &id) { if (!id.isEmpty()) m_warned.insert(id); }
    Q_INVOKABLE void resetWarnings() { m_warned.clear(); }
    static QVariantList significantAhead(const QVariantList &items, double limit);
    static QVariantList matchRoute(const QVariantList &items, const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    static QUrl requestUrl(const QString &key, const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    static QVariantList parse(const QJsonObject &json);
    static QUrl hereRequestUrl(const QString &key, const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    static QVariantList parseHere(const QJsonObject &json);
    static bool parseOpen(const QJsonObject &json, const QString &country, QVariantList &items, QDateTime &expiry);
    static QVariantList mergeIncidents(const QVariantList &primary,const QVariantList &ntis);
    static QStringList candidateCountries(const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
signals:
    void changed();
    void freeDriveChanged();
    void ukTrafficChanged();
    void privateConnectionTested(bool ok, const QString &message);
private:
    void refreshNtis(bool wanted);
    void clearNtis();
    QPointer<QNetworkReply> m_ntisReply;
    QVariantList m_ntisItems;
    QTimer m_ntisExpiry;
    QElapsedTimer m_ntisRequest;
    quint64 m_ntisGeneration=0;
    void requestProvider(const QUrl &url, const QUrl &fallback, bool here);
    bool providerAvailable(bool here) const;
    void requestOpen(const QStringList &countries, const QVariantList &items = {}, const QDateTime &expiry = QDateTime());
    QPointer<QNetworkReply> privateGet(const QString &country, std::function<void(bool,const QJsonObject&,int)> cb);
    QPointer<QNetworkReply> privateGetEndpoint(const QString &endpoint,const QString &road,std::function<void(bool,const QJsonObject&,int)> cb);
    QNetworkAccessManager m_privateNetwork;
    QPointer<QNetworkReply> m_ukSignalReply,m_ukFusedReply;
    QVariantList m_ukSignals,m_ukFused;
    QString m_ukRoad,m_ukStatus;
    QTimer m_ukExpiry;
    QElapsedTimer m_ukRequest;
    quint64 m_ukGeneration=0;
    QPointer<QNetworkReply> m_testReply;
    QStringList m_openCountries;
    QDateTime m_openExpiry;
    QDateTime m_tomtomRetry, m_hereRetry;
    AppSettings *m_settings;
    HereClient *m_client;
    QVariantList m_items, m_freeItems;
    QSet<QString> m_warned;
    bool m_freeDriving = false;
    QString m_status;
    QElapsedTimer m_lastRequest;
    QTimer m_expiry;
    QPointer<QNetworkReply> m_reply;
    bool m_pending = false;
    quint64 m_generation = 0;
};
