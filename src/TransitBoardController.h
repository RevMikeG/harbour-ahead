#ifndef TRANSITBOARDCONTROLLER_H
#define TRANSITBOARDCONTROLLER_H
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QVariantList>
#include "TransitousClient.h"
#include "OpenTransitClient.h"
#include <QJsonArray>

class TransitBoardController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList nearbyStops READ nearbyStops NOTIFY nearbyChanged)
    Q_PROPERTY(bool nearbyBusy READ nearbyBusy NOTIFY nearbyChanged)
    Q_PROPERTY(QString nearbyError READ nearbyError NOTIFY nearbyChanged)
    Q_PROPERTY(bool hasEarlier READ hasEarlier NOTIFY boardChanged)
    Q_PROPERTY(bool hasLater READ hasLater NOTIFY boardChanged)
    Q_PROPERTY(bool currentPage READ currentPage NOTIFY boardChanged)
    Q_PROPERTY(QVariantList favouriteStops READ favouriteStops NOTIFY favouritesChanged)
    Q_PROPERTY(bool selectedFavourite READ selectedFavourite NOTIFY favouritesChanged)
    Q_PROPERTY(QVariantMap service READ service NOTIFY serviceChanged)
    Q_PROPERTY(QVariantMap serviceDetails READ serviceDetails NOTIFY serviceChanged)
    Q_PROPERTY(bool serviceBusy READ serviceBusy NOTIFY serviceChanged)
    Q_PROPERTY(QString serviceError READ serviceError NOTIFY serviceChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
    Q_PROPERTY(bool searchBusy READ searchBusy NOTIFY searchChanged)
    Q_PROPERTY(QString searchError READ searchError NOTIFY searchChanged)
    Q_PROPERTY(QVariantList stops READ stops NOTIFY stopsChanged)
    Q_PROPERTY(QVariantMap selectedStop READ selectedStop NOTIFY boardChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY boardChanged)
    Q_PROPERTY(bool arrivals READ arrivals NOTIFY boardChanged)
    Q_PROPERTY(bool stopsBusy READ stopsBusy NOTIFY stopsChanged)
    Q_PROPERTY(bool boardBusy READ boardBusy NOTIFY boardChanged)
    Q_PROPERTY(QString stopsError READ stopsError NOTIFY stopsChanged)
    Q_PROPERTY(QString boardError READ boardError NOTIFY boardChanged)
    Q_PROPERTY(QString updatedText READ updatedText NOTIFY boardChanged)
    Q_PROPERTY(QString boardAttribution READ boardAttribution NOTIFY boardChanged)
    Q_PROPERTY(bool railwayEnriched READ railwayEnriched NOTIFY boardChanged)
public:
    explicit TransitBoardController(QObject *parent = nullptr);

    void setPrivateTransitConfiguration(
        std::function<QUrl()> originProvider,
        OpenTransitClient::CredentialsProvider credentialsProvider);

    QVariantList nearbyStops() const { return m_nearbyStops; }
    bool nearbyBusy() const { return m_nearbyBusy; }
    QString nearbyError() const { return m_nearbyError; }
    Q_INVOKABLE void findNearby(double lat, double lng);
    Q_INVOKABLE void clearNearby();
    QVariantList favouriteStops() const { return m_favourites; }
    bool selectedFavourite() const;
    Q_INVOKABLE bool isFavourite(const QString &stopId) const;
    Q_INVOKABLE void toggleFavourite(const QVariantMap &stop);
    QVariantMap service() const { return m_service; }
    QVariantMap serviceDetails() const { return m_serviceDetails; }
    bool serviceBusy() const { return m_serviceBusy; }
    QString serviceError() const { return m_serviceError; }
    Q_INVOKABLE void openService(const QVariantMap &service);
    Q_INVOKABLE void refreshService();
    Q_INVOKABLE void closeService();
    QVariantList searchResults() const { return m_searchResults; }
    bool searchBusy() const { return m_searchBusy; }
    QString searchError() const { return m_searchError; }
    Q_INVOKABLE void searchStops(const QString &text);
    QVariantList stops() const { return m_stops; }
    QVariantMap selectedStop() const { return m_stop; }
    QVariantList rows() const { return m_rows; }
    bool arrivals() const { return m_arrivals; }
    bool stopsBusy() const { return m_stopsBusy; }
    bool boardBusy() const { return m_boardBusy; }
    QString stopsError() const { return m_stopsError; }
    QString boardError() const { return m_boardError; }
    QString updatedText() const { return m_updatedText; }
    QString boardAttribution() const { return m_boardAttribution; }
    bool railwayEnriched() const { return m_railwayEnriched; }
    Q_INVOKABLE void loadStops(double south, double west, double north, double east);
    Q_INVOKABLE void clearStops();
    Q_INVOKABLE void openBoard(const QVariantMap &stop, bool arrivals = false);
    Q_INVOKABLE void refreshBoard();
    Q_INVOKABLE void earlierBoard();
    Q_INVOKABLE void laterBoard();
    Q_INVOKABLE void currentBoard();
    bool hasEarlier() const { return !m_previousCursor.isEmpty(); }
    bool hasLater() const { return !m_nextCursor.isEmpty(); }
    bool currentPage() const { return m_pageCursor.isEmpty(); }
    Q_INVOKABLE void setBoardForeground(bool foreground);
    Q_INVOKABLE void refreshBoardIfStale();
    Q_INVOKABLE void closeBoard();
signals:
    void nearbyChanged();
    void favouritesChanged();
    void serviceChanged();
    void searchChanged();
    void stopsChanged();
    void boardChanged();
private:
    friend class TransitControllerTests;
    TransitousClient m_nearbyClient;
    QVariantList m_nearbyStops;
    bool m_nearbyBusy = false;
    QString m_nearbyError;
    quint64 m_nearbyGeneration = 0;
    QPointer<QNetworkReply> m_nearbyReply;
    QVariantList m_favourites;
    TransitousClient m_serviceClient;
    QTimer m_serviceRetry;
    QPointer<QNetworkReply> m_serviceReply;
    void fetchService();
    void refreshDarwinService();
    bool useFreshDarwinService(const QVariantMap &row);
    void expireDarwinService();
    QTimer m_darwinServiceRefresh;
    QTimer m_darwinServiceExpiry;
    QVariantMap m_service, m_serviceDetails;
    QVariantMap m_serviceBase;
    bool m_serviceBusy = false;
    QString m_serviceError;
    quint64 m_serviceGeneration = 0;
    TransitousClient m_searchClient;
    QVariantList m_searchResults;
    bool m_searchBusy = false;
    QString m_searchError;
    TransitousClient m_mapClient;
    TransitousClient m_boardClient;

    std::function<QUrl()> m_transitOriginProvider;

    QUrl liveTransitOrigin() const;

    bool liveTransitEnabled() const;

    OpenTransitClient m_openTransitClient;
    QPointer<QNetworkReply> m_enrichmentReply;
    QTimer m_enrichmentExpiry;

    QVariantList m_baseRows;

    quint64 m_enrichmentGeneration = 0;

    QString m_boardAttribution = QStringLiteral("Transitous");
    bool m_railwayEnriched = false;

#ifdef AHEAD_TRANSIT_REPLAY
    bool replayRailwayBoard();
#endif

    bool requestLiveRailwayBoard(
        quint64 boardGeneration,
        bool arrivals);

    void applyLiveRailwayBoard(
        const QVariantMap &board);

    bool m_darwinLiveBoard = false;

    bool tryIndependentDarwinBoard();

    QVariantList guardedTransitousRows() const;

    qint64 m_darwinSuppressedUntilMs = 0;
    qint64 m_darwinPlatformsUntilMs = 0;


    void resetRailwayEnrichment();
    void syncSelectedService();
    void requestRailwayEnrichment(
        const QJsonObject &board,
        quint64 boardGeneration,
        bool arrivals);

    void applyRailwayEnrichment(
        const QVariantMap &response,
        const QJsonArray &events,
        bool arrivals);
    QTimer m_boardRetry;
    QPointer<QNetworkReply> m_boardReply;
    bool m_boardForeground = false;
    qint64 m_boardUpdatedMs = 0;
    void fetchBoard();
    void requestPage(const QString &cursor);
    QString m_pageCursor, m_requestedCursor, m_previousCursor, m_nextCursor;
    QVariantList m_stops, m_rows;
    QVariantMap m_stop;
    QString m_stopsError, m_boardError, m_updatedText;
    bool m_arrivals = false, m_stopsBusy = false, m_boardBusy = false;
    quint64 m_stopGeneration = 0, m_boardGeneration = 0;
};
#endif
