#ifndef SEARCHCONTROLLER_H
#define SEARCHCONTROLLER_H

#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QHash>
#include <QList>
#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QGeoCoordinate>
#include <QVariantList>

class AppSettings;
class HereClient;

class SearchController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool localSearch READ localSearch NOTIFY localSearchChanged)
    Q_PROPERTY(QString countryScope READ countryScope WRITE setCountryScope NOTIFY countryScopeChanged)
    Q_PROPERTY(QString detectedCountry READ detectedCountry NOTIFY countryScopeChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString currentRoad READ currentRoad NOTIFY currentRoadChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultsChanged)

public:
    SearchController(AppSettings *settings, HereClient *client, QObject *parent = nullptr);

    QString countryScope() const { return m_countryScope; }
    QString detectedCountry() const { return m_detectedCountry; }
    void setCountryScope(const QString &country);
    Q_INVOKABLE void refreshSearchCountry();
    QString query() const { return m_query; }
    void setQuery(const QString &q);
    QVariantList results() const { return m_results; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    bool localSearch() const;
    Q_INVOKABLE void setCenter(double lat, double lng);
    Q_INVOKABLE void searchNearby(const QString &type, const QString &label, double lat, double lng);
    Q_INVOKABLE void submit();
    Q_INVOKABLE void requestMapPois(double lat, double lng, double zoom, double metresPerPixel, int requestId);
    Q_INVOKABLE void cancelMapPois();
    Q_INVOKABLE void requestMapPoiDetails(const QVariantMap &place);
    Q_INVOKABLE void reverse(double lat, double lng);
    Q_INVOKABLE void reverseForSelection(double lat, double lng, int requestId);
    Q_INVOKABLE void testKey();
    QString currentRoad() const { return m_currentRoad; }
    Q_INVOKABLE void updateCurrentRoad(double lat, double lng);
    Q_INVOKABLE void clearCurrentRoad();

signals:
    void localSearchChanged();
    void countryScopeChanged();
    void currentRoadChanged();
    void queryChanged();
    void resultsChanged();
    void busyChanged();
    void reverseFinished(const QVariantMap &place, const QString &error);
    void selectionReverseFinished(const QVariantMap &place, int requestId);
    void keyTested(bool ok, const QString &message);
    void mapPoisFinished(const QVariantList &places, int requestId);
    void mapPoiDetailsFinished(const QString &placeId, const QVariantMap &details);

private:
    void run(bool discover);
    void runLocal(bool discover);
    void searchProviderChanged();
    void invalidateSearch();
    struct SearchCacheEntry {
        QVariantList results;
        qint64 savedMs;
    };
    QHash<QByteArray, SearchCacheEntry> m_searchCache;
    QElapsedTimer m_searchCacheClock;
    QString m_countryScope = QStringLiteral("auto");
    QString m_detectedCountry;
    QGeoCoordinate m_countryRequested;
    QElapsedTimer m_countryTimer;
    bool m_countryPending = false;
    void setBusy(bool b) { if (b != m_busy) { m_busy = b; emit busyChanged(); } }

    AppSettings *m_settings;
    HereClient *m_client;
    QString m_query, m_error;
    QVariantList m_results;
    bool m_busy = false;
    double m_lat = 52.52, m_lng = 13.405;
    QGeoCoordinate m_localCenter, m_nearbyCenter;
    QString m_nearbyType;
    QNetworkAccessManager m_localNetwork;
    QTimer m_debounce;
    QPointer<QNetworkReply> m_reply;
    int m_generation = 0;
    int m_mapPoiGeneration = 0;
    QList<QPointer<QNetworkReply>> m_mapPoiReplies;
    QPointer<QNetworkReply> m_mapPoiDetailsReply;
    QString m_currentRoad;
    QGeoCoordinate m_roadPosition, m_roadRequested;
    QElapsedTimer m_roadTimer;
    int m_roadGeneration = 0;
    bool m_roadPending = false;
    void setCurrentRoad(const QString &road);
};

#endif
