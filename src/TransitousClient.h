#ifndef TRANSITOUSCLIENT_H
#define TRANSITOUSCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QJsonObject>
#include <QUrl>
#include <QGeoCoordinate>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QStringList>
#include <functional>

// User-initiated journey and service requests; foreground board refresh only.
class TransitousClient : public QObject
{
    Q_OBJECT
public:
    using Callback = std::function<void(bool, const QJsonObject &, const QString &)>;
    explicit TransitousClient(QObject *parent = nullptr);
    static QUrl planUrl(const QGeoCoordinate &from, const QGeoCoordinate &to,
                        const QDateTime &time = QDateTime(), bool arriveBy = false,
                        const QStringList &transitModes = QStringList(),
                        const QString &pageCursor = QString());
    static QUrl walkUrl(const QGeoCoordinate &from, const QGeoCoordinate &to);
    static QUrl stopSearchUrl(const QString &text);
    static QUrl stopsUrl(const QGeoCoordinate &minimum, const QGeoCoordinate &maximum);
    static QUrl tripUrl(const QString &tripId);
    static QUrl boardUrl(const QString &stopId, bool arrivals = false, int count = 20,
                         const QString &pageCursor = QString());
    static QUrl refreshUrl(const QString &itineraryId);
    int requestWaitMs() const;
    QPointer<QNetworkReply> plan(const QUrl &url, Callback callback);

private:
    struct Cached { qint64 stamp; QJsonObject result; };
    QNetworkAccessManager m_network;
    QElapsedTimer m_clock;
    QHash<QUrl, Cached> m_cache;
    qint64 m_lastRequest = -10000;
    qint64 m_blockUntil = 0;
    QPointer<QNetworkReply> m_active;
};

#endif
