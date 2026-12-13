#ifndef TRIPPLANNER_H
#define TRIPPLANNER_H

#include <QNetworkReply>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include "TransitousClient.h"

class AppSettings;
class HereClient;

// Plans the selected transport mode on demand, caching results for one A→B trip.
class TripPlanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool earlierJourneysAvailable READ earlierJourneysAvailable NOTIFY resultsChanged)
    Q_PROPERTY(bool laterJourneysAvailable READ laterJourneysAvailable NOTIFY resultsChanged)
    Q_PROPERTY(bool browsingJourneys READ browsingJourneys NOTIFY resultsChanged)
    Q_PROPERTY(bool transitTimeSet READ transitTimeSet NOTIFY transitTimeChanged)
    Q_PROPERTY(QDateTime transitTime READ transitTime NOTIFY transitTimeChanged)
    Q_PROPERTY(bool transitArriveBy READ transitArriveBy NOTIFY transitTimeChanged)
    Q_PROPERTY(QStringList transitModes READ transitModes NOTIFY transitModesChanged)
    Q_PROPERTY(QVariantMap from READ from WRITE setFrom NOTIFY fromChanged)
    Q_PROPERTY(QVariantMap to READ to WRITE setTo NOTIFY toChanged)
    Q_PROPERTY(QVariantList vias READ vias NOTIFY viasChanged)
    Q_PROPERTY(QVariantMap results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap status READ status NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap errors READ errors NOTIFY resultsChanged)
    Q_PROPERTY(QString selectedMode READ selectedMode WRITE setSelectedMode NOTIFY selectionChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    // Countries with toll roads on the planned car route, with whether the
    // user chose to avoid their tolls: [{code, avoid}].
    Q_PROPERTY(QVariantList tollCountries READ tollCountries NOTIFY tollsChanged)

public:
    TripPlanner(AppSettings *settings, HereClient *client, QObject *parent = nullptr);

    bool earlierJourneysAvailable() const { return !m_earlierCursor.isEmpty(); }
    bool laterJourneysAvailable() const { return !m_laterCursor.isEmpty(); }
    bool browsingJourneys() const { return !m_currentCursor.isEmpty(); }
    Q_INVOKABLE void earlierJourneys();
    Q_INVOKABLE void laterJourneys();
    Q_INVOKABLE void originalJourneys();
    bool transitTimeSet() const { return m_transitTime.isValid(); }
    QDateTime transitTime() const { return m_transitTime; }
    bool transitArriveBy() const { return m_transitArriveBy; }
    Q_INVOKABLE bool setTransitTime(const QDateTime &time, bool arriveBy);
    Q_INVOKABLE void resetTransitTime();
    QStringList transitModes() const { return m_transitModes; }
    Q_INVOKABLE void setTransitModes(const QStringList &modes);
    QVariantMap from() const { return m_from; }
    void setFrom(const QVariantMap &p) { m_from = p; resetTolls(); emit fromChanged(); }
    QVariantMap to() const { return m_to; }
    void setTo(const QVariantMap &p) { m_to = p; resetTolls(); emit toChanged(); }
    QVariantList vias() const { return m_vias; }
    Q_INVOKABLE bool addVia(const QVariantMap &place);
    Q_INVOKABLE void removeVia(int index);
    Q_INVOKABLE void moveVia(int from, int to);
    Q_INVOKABLE void clearVias();
    QVariantMap results() const { return m_results; }
    QVariantMap status() const { return m_status; }
    QVariantMap errors() const { return m_errors; }
    QString selectedMode() const { return m_mode; }
    void setSelectedMode(const QString &m);
    int selectedIndex() const { return m_index; }
    void setSelectedIndex(int i);
    QVariantMap selected() const;

    QVariantList tollCountries() const;
    // Plan the car route again, avoiding (or no longer avoiding) the toll
    // roads of one country (ISO 3166 alpha-3 code, as HERE reports it).
    Q_INVOKABLE void setAvoidToll(const QString &country, bool avoid);
    Q_INVOKABLE void plan();
    Q_INVOKABLE void retrySelected();
    Q_INVOKABLE void swap();
    Q_INVOKABLE void clear();

signals:
    void transitTimeChanged();
    void transitModesChanged();
    void viasChanged();
    void fromChanged();
    void toChanged();
    void resultsChanged();
    void selectionChanged();
    void tollsChanged();

private:
    void requestIfNeeded(const QString &mode);
    void request(const QString &mode);
    void requestCar(int gen, int carGen, int round);
    void resetTolls();
    void noteTolls(const QVariantList &items);
    void requestBicycle();
    void bicyclePartDone(int gen, const QString &variant, bool ok, const QVariantList &items, const QString &error);
    void finish(const QString &mode, bool ok, const QVariantList &items, const QString &error);

    void requestJourneyPage(const QString &cursor);
    QString m_earlierCursor, m_laterCursor, m_currentCursor, m_requestedCursor;
    QDateTime m_transitTime;
    bool m_transitArriveBy = false;
    QStringList m_transitModes;
    TransitousClient m_transitous;
    AppSettings *m_settings;
    HereClient *m_client;
    QVariantMap m_from, m_to, m_results, m_status, m_errors;
    QVariantList m_vias;
    QString m_mode = QStringLiteral("car");
    int m_index = 0;
    bool m_planning = false;
    int m_generation = 0;
    int m_carGen = 0;
    QStringList m_tollOrder;                 // countries with tolls on the first plan
    QStringList m_avoidTolls;                // countries whose tolls to avoid
    QHash<QString, QStringList> m_tollSegments;   // country -> segments to avoid
    QList<QPointer<QNetworkReply>> m_pending;
    QHash<QString, QVariantMap> m_bikeParts;   // variant -> itinerary, as each arrives
    int m_bikeOutstanding = 0;
    QString m_bikeError;
};

#endif
