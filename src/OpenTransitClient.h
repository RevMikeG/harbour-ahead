#ifndef OPENTRANSITCLIENT_H
#define OPENTRANSITCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QPair>
#include <QNetworkReply>
#include <QPointer>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QVariantMap>
#include <functional>

class OpenTransitClient : public QObject
{
    Q_OBJECT

public:
    using Callback = std::function<void(
        bool, const QVariantMap &, const QString &)>;

    explicit OpenTransitClient(QObject *parent = nullptr);

    using CredentialsProvider =
        std::function<QPair<QString, QString>()>;

    void setCredentialsProvider(
        CredentialsProvider provider);

    static bool trustedPrivateOrigin(const QUrl &url);

    static bool applyPrivateAuthentication(
        QNetworkRequest &request,
        const QString &clientId,
        const QString &clientSecret);


    static QUrl validatedOrigin(
        const QString &input,
        bool development = false);

    static QUrl stationUrl(
        const QUrl &origin,
        const QString &identifier,
        const QString &kind = QString(),
        bool development = false);

    static QUrl boardUrl(
        const QUrl &origin,
        const QString &crs,
        bool arrivals = false,
        bool development = false);

    static QUrl liveBoardUrl(
        const QUrl &origin,
        const QString &crs,
        bool arrivals = false,
        bool development = false);

    QPointer<QNetworkReply> fetchLiveBoard(
        const QUrl &origin,
        const QString &crs,
        bool arrivals,
        Callback callback,
        bool development = false);


    static QUrl liveServiceUrl(const QUrl &origin, const QString &crs,
        bool arrivals, const QString &serviceId, const QString &scheduledTime,
        bool development = false);

    QPointer<QNetworkReply> fetchLiveService(const QUrl &origin, const QString &crs,
        bool arrivals, const QString &serviceId, const QString &scheduledTime,
        Callback callback, bool development = false);

    static QUrl railwaySearchUrl(
        const QUrl &origin,
        const QString &query,
        const QString &operatingDate,
        bool development = false);

    static QUrl railwayJourneyUrl(
        const QUrl &origin,
        const QString &trainId,
        const QString &operatingDate,
        bool development = false);

    QPointer<QNetworkReply> searchRailwayTrains(
        const QUrl &origin,
        const QString &query,
        const QString &operatingDate,
        Callback callback,
        bool development = false);

    QPointer<QNetworkReply> fetchRailwayJourney(
        const QUrl &origin,
        const QString &trainId,
        const QString &operatingDate,
        Callback callback,
        bool development = false);

    static bool freshBoard(const QJsonObject &json);

    QPointer<QNetworkReply> resolveStation(
        const QUrl &origin,
        const QString &identifier,
        const QString &kind,
        Callback callback,
        bool development = false);

    QPointer<QNetworkReply> fetchBoard(
        const QUrl &origin,
        const QString &crs,
        bool arrivals,
        Callback callback,
        bool development = false);

    static QUrl enrichmentUrl(
        const QUrl &origin,
        bool development = false);

    QPointer<QNetworkReply> enrichBoard(
        const QUrl &origin,
        const QString &stopId,
        bool arrivals,
        const QJsonArray &services,
        Callback callback,
        bool development = false);

private:
    using JsonCallback = std::function<void(
        bool, const QJsonObject &, const QString &)>;

    QPointer<QNetworkReply> request(
        const QUrl &url,
        JsonCallback callback,
        const QByteArray &body = QByteArray());

    CredentialsProvider m_credentialsProvider;

    QNetworkAccessManager m_network;
};

#endif
