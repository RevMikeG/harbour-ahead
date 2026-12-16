#ifndef RAILWAYJOURNEYCONTROLLER_H
#define RAILWAYJOURNEYCONTROLLER_H

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

#include "OpenTransitClient.h"
#include "RailwayJourneyCache.h"

class RailwayJourneyController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList results READ results NOTIFY searchChanged)
    Q_PROPERTY(bool searchBusy READ searchBusy NOTIFY searchChanged)
    Q_PROPERTY(QString searchError READ searchError NOTIFY searchChanged)
    Q_PROPERTY(bool searchCompleted READ searchCompleted NOTIFY searchChanged)
    Q_PROPERTY(bool truncated READ truncated NOTIFY searchChanged)

    Q_PROPERTY(QVariantMap journey READ journey NOTIFY journeyChanged)
    Q_PROPERTY(QVariantList mappedStations READ mappedStations NOTIFY journeyChanged)
    Q_PROPERTY(bool journeyBusy READ journeyBusy NOTIFY journeyChanged)
    Q_PROPERTY(bool cachedJourney READ cachedJourney NOTIFY journeyChanged)
    Q_PROPERTY(QVariantList recentJourneys READ recentJourneys NOTIFY cacheChanged)

    Q_PROPERTY(QString journeyError READ journeyError NOTIFY journeyChanged)

public:

    explicit RailwayJourneyController(
        QObject *parent = nullptr);

    ~RailwayJourneyController() override;

    void setPrivateTransitConfiguration(
        std::function<QUrl()> originProvider,
        OpenTransitClient::CredentialsProvider credentialsProvider);

    QVariantList results() const { return m_results; }
    bool searchBusy() const { return m_searchBusy; }
    QString searchError() const { return m_searchError; }
    bool searchCompleted() const { return m_searchCompleted; }
    bool truncated() const { return m_truncated; }

    QVariantMap journey() const { return m_journey; }
    QVariantList mappedStations() const;
    static QVariantList stationReferences(const QVariantMap &journey);
    bool journeyBusy() const { return m_journeyBusy; }
    QString journeyError() const { return m_journeyError; }

    Q_INVOKABLE void search(
        const QString &query,
        const QString &operatingDate);

    Q_INVOKABLE void clearSearch();

    Q_INVOKABLE void openJourney(
        const QString &trainId,
        const QString &operatingDate);


    bool cachedJourney() const { return m_cachedJourney; }

    QVariantList recentJourneys() const {
        return m_cache.recentJourneys();
    }

    Q_INVOKABLE void clearJourneyCache();

    Q_INVOKABLE void refreshJourney();
    Q_INVOKABLE void closeJourney();

signals:

    void searchChanged();
    void journeyChanged();
    void cacheChanged();

private:

    void cancelSearch();
    void cancelJourney();
    void requestJourney();

    OpenTransitClient m_client;
    RailwayJourneyCache m_cache;
    bool m_cachedJourney = false;

    std::function<QUrl()> m_originProvider;

    QPointer<QNetworkReply> m_searchReply;
    QPointer<QNetworkReply> m_journeyReply;

    quint64 m_searchGeneration = 0;
    quint64 m_journeyGeneration = 0;

    QVariantList m_results;
    QVariantMap m_journey;

    QString m_searchError;
    QString m_journeyError;

    QString m_trainId;
    QString m_operatingDate;

    bool m_searchBusy = false;
    bool m_searchCompleted = false;
    bool m_truncated = false;
    bool m_journeyBusy = false;
};

#endif
