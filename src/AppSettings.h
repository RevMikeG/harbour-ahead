#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QGeoCoordinate>
#include <QVariantMap>

class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString tomtomApiKey READ tomtomApiKey WRITE setTomtomApiKey NOTIFY tomtomApiKeyChanged)
    Q_PROPERTY(QString transitProvider READ transitProvider WRITE setTransitProvider NOTIFY transitProviderChanged)
    Q_PROPERTY(QString drivingProvider READ drivingProvider WRITE setDrivingProvider NOTIFY drivingProviderChanged)
    Q_PROPERTY(QStringList valhallaAvoidances READ valhallaAvoidances NOTIFY valhallaAvoidancesChanged)
    Q_PROPERTY(QString chargingApiKey READ chargingApiKey WRITE setChargingApiKey NOTIFY chargingChanged)
    Q_PROPERTY(bool transitStopLayer READ transitStopLayer WRITE setTransitStopLayer NOTIFY transitStopLayerChanged)
    Q_PROPERTY(bool chargingLayer READ chargingLayer WRITE setChargingLayer NOTIFY chargingChanged)
    Q_PROPERTY(int chargingConnector READ chargingConnector WRITE setChargingConnector NOTIFY chargingChanged)
    Q_PROPERTY(int chargingMinPower READ chargingMinPower WRITE setChargingMinPower NOTIFY chargingChanged)
    Q_PROPERTY(QString hereApiKey READ hereApiKey WRITE setHereApiKey NOTIFY hereApiKeyChanged)
    Q_PROPERTY(bool hasHereKey READ hasHereKey NOTIFY hereApiKeyChanged)
    Q_PROPERTY(QString mapProvider READ mapProvider WRITE setMapProvider NOTIFY mapProviderChanged)
    Q_PROPERTY(QString searchProvider READ searchProvider WRITE setSearchProvider NOTIFY searchProviderChanged)
    Q_PROPERTY(QString mapLabels READ mapLabels WRITE setMapLabels NOTIFY mapLabelsChanged)
    Q_PROPERTY(QStringList disabledMapPoiGroups READ disabledMapPoiGroups NOTIFY disabledMapPoiGroupsChanged)
    Q_PROPERTY(QString mapStyle READ mapStyle WRITE setMapStyle NOTIFY mapStyleChanged)
    Q_PROPERTY(QString localMapColours READ localMapColours WRITE setLocalMapColours NOTIFY localMapAppearanceChanged)
    Q_PROPERTY(bool localRoadEmphasis READ localRoadEmphasis WRITE setLocalRoadEmphasis NOTIFY localMapAppearanceChanged)
    Q_PROPERTY(bool localBuildings3d READ localBuildings3d WRITE setLocalBuildings3d NOTIFY localMapAppearanceChanged)
    Q_PROPERTY(bool privateTrafficEnabled READ privateTrafficEnabled WRITE setPrivateTrafficEnabled NOTIFY privateTrafficChanged)
    Q_PROPERTY(QString privateTrafficUrl READ privateTrafficUrl NOTIFY privateTrafficChanged)
    Q_PROPERTY(QString privateTrafficId READ privateTrafficId NOTIFY privateTrafficChanged)
    Q_PROPERTY(QString privateTrafficPassword READ privateTrafficPassword NOTIFY privateTrafficChanged)
    Q_PROPERTY(bool openIncidentsOnly READ openIncidentsOnly WRITE setOpenIncidentsOnly NOTIFY openIncidentsOnlyChanged)
    Q_PROPERTY(bool traffic READ traffic WRITE setTraffic NOTIFY trafficChanged)
    Q_PROPERTY(bool trafficIncidents READ trafficIncidents WRITE setTrafficIncidents NOTIFY trafficIncidentsChanged)
    Q_PROPERTY(bool vibration READ vibration WRITE setVibration NOTIFY vibrationChanged)
    Q_PROPERTY(bool speedLimitSign READ speedLimitSign WRITE setSpeedLimitSign NOTIFY speedLimitSignChanged)
    Q_PROPERTY(bool overspeedWarning READ overspeedWarning WRITE setOverspeedWarning NOTIFY overspeedWarningChanged)
    Q_PROPERTY(bool overspeedSound READ overspeedSound WRITE setOverspeedSound NOTIFY overspeedSoundChanged)
    Q_PROPERTY(bool speedCameras READ speedCameras WRITE setSpeedCameras NOTIFY speedCamerasChanged)
    Q_PROPERTY(bool daylight READ daylight NOTIFY daylightChanged)
    Q_PROPERTY(bool view3d READ view3d WRITE setView3d NOTIFY view3dChanged)
    Q_PROPERTY(bool currentRoadPanel READ currentRoadPanel WRITE setCurrentRoadPanel NOTIFY currentRoadPanelChanged)
    Q_PROPERTY(bool journeyBar READ journeyBar WRITE setJourneyBar NOTIFY journeyBarChanged)
    Q_PROPERTY(bool voiceGuidance READ voiceGuidance WRITE setVoiceGuidance NOTIFY voiceGuidanceChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString units READ units WRITE setUnits NOTIFY unitsChanged)
    Q_PROPERTY(QVariantMap home READ home WRITE setHome NOTIFY homeChanged)
    Q_PROPERTY(QVariantMap work READ work WRITE setWork NOTIFY workChanged)
    Q_PROPERTY(QVariantList recents READ recents NOTIFY recentsChanged)
    // Places the user saved with "Add place", newest last.
    Q_PROPERTY(QVariantList savedPlaces READ savedPlaces NOTIFY savedPlacesChanged)
    Q_PROPERTY(bool termsAccepted READ termsAccepted WRITE setTermsAccepted NOTIFY termsAcceptedChanged)
    Q_PROPERTY(QString lang READ lang CONSTANT)
    Q_PROPERTY(QString languagePreference READ languagePreference WRITE setLanguagePreference NOTIFY languagePreferenceChanged)
    Q_PROPERTY(QString trafficReroute READ trafficReroute WRITE setTrafficReroute NOTIFY trafficRerouteChanged)
    Q_PROPERTY(QVariantMap apiUsage READ apiUsage NOTIFY apiUsageChanged)
    Q_PROPERTY(QString apiUsageMonth READ apiUsageMonth NOTIFY apiUsageChanged)
    Q_PROPERTY(QVariantMap trafficBudget READ trafficBudget NOTIFY apiUsageChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);

    QString tomtomApiKey() const;
    void setTomtomApiKey(const QString &key);
    QStringList transitModes() const;
    void setTransitModes(const QStringList &modes);
    QString transitProvider() const;
    void setTransitProvider(const QString &provider);
    QString drivingProvider() const;
    void setDrivingProvider(const QString &provider);
    QStringList valhallaAvoidances() const;
    Q_INVOKABLE void setValhallaAvoidance(const QString &option, bool avoid);
    QString chargingApiKey() const;
    void setChargingApiKey(const QString &key);
    bool transitStopLayer() const;
    void setTransitStopLayer(bool on);
    bool chargingLayer() const;
    void setChargingLayer(bool on);
    int chargingConnector() const;
    void setChargingConnector(int id);
    int chargingMinPower() const;
    void setChargingMinPower(int kw);
    QString hereApiKey() const;
    void setHereApiKey(const QString &key);
    bool hasHereKey() const { return !hereApiKey().isEmpty(); }
    QString mapProvider() const;
    void setMapProvider(const QString &provider);
    QString searchProvider() const;
    void setSearchProvider(const QString &provider);
    QString mapLabels() const;
    void setMapLabels(const QString &density);
    QStringList disabledMapPoiGroups() const;
    Q_INVOKABLE void setMapPoiGroupEnabled(const QString &group, bool enabled);
    Q_INVOKABLE void setAllMapPoiGroupsEnabled(bool enabled);
    QString mapStyle() const;
    void setMapStyle(const QString &s);
    QString localMapColours() const;
    void setLocalMapColours(const QString &colours);
    bool localRoadEmphasis() const;
    void setLocalRoadEmphasis(bool enabled);
    bool localBuildings3d() const;
    void setLocalBuildings3d(bool enabled);
    bool privateTrafficEnabled() const;
    void setPrivateTrafficEnabled(bool on);
    QString privateTrafficUrl() const;
    QString privateTrafficId() const;
    QString privateTrafficPassword() const;
    Q_INVOKABLE bool savePrivateTraffic(const QString &url,const QString &id,const QString &password);
    bool privateTrafficConfigured() const;
    static QUrl privateTrafficOrigin(const QString &url);
    bool openIncidentsOnly() const;
    void setOpenIncidentsOnly(bool on);
    bool traffic() const;
    void setTraffic(bool on);
    bool trafficIncidents() const;
    void setTrafficIncidents(bool on);
    bool vibration() const;
    void setVibration(bool on);
    bool overspeedWarning() const;
    void setOverspeedWarning(bool on);
    bool overspeedSound() const;
    void setOverspeedSound(bool on);
    bool speedLimitSign() const;
    void setSpeedLimitSign(bool on);
    bool speedCameras() const;
    void setSpeedCameras(bool on);
    bool daylight() const { return m_daylight; }
    bool voiceGuidance() const;
    void setVoiceGuidance(bool on);
    bool currentRoadPanel() const;
    void setCurrentRoadPanel(bool on);
    bool journeyBar() const;
    void setJourneyBar(bool on);
    bool view3d() const;
    void setView3d(bool on);
    QString theme() const;
    void setTheme(const QString &t);
    QString units() const;
    void setUnits(const QString &u);
    QVariantMap home() const;
    void setHome(const QVariantMap &p);
    QVariantMap work() const;
    void setWork(const QVariantMap &p);
    QVariantList recents() const;
    QVariantList savedPlaces() const;
    bool termsAccepted() const;
    void setTermsAccepted(bool a);
    QString lang() const { return m_language; }
    QString languagePreference() const;
    void setLanguagePreference(const QString &value);
    static QString resolveLanguage(const QString &preference, const QString &systemLocale);
    QString trafficReroute() const;
    void setTrafficReroute(const QString &value);
    QVariantMap apiUsage() const;
    QString apiUsageMonth() const;
    QVariantMap trafficBudget() const;
    QString trafficOverlayProvider() const;
    bool reserveTrafficTile(const QString &provider);
    static bool trafficBudgetAvailable(qint64 used, qint64 limit);
    Q_PROPERTY(bool automaticTrafficSwitch READ automaticTrafficSwitch WRITE setAutomaticTrafficSwitch NOTIFY apiUsageChanged)
    bool automaticTrafficSwitch() const;
    void setAutomaticTrafficSwitch(bool enabled);
    Q_INVOKABLE bool saveTrafficBudget(const QString &provider, int limit, int reportedUsage);
    void countApiRequest(const QUrl &url);
    static QString apiRequestCategory(const QUrl &url);

    Q_INVOKABLE QVariantMap lastLocation() const;
    Q_INVOKABLE void rememberLocation(double lat, double lng);
    Q_INVOKABLE void addRecent(const QVariantMap &place);
    Q_INVOKABLE void clearRecents();
    Q_INVOKABLE void addSavedPlace(const QVariantMap &place);
    Q_INVOKABLE void removeSavedPlace(int index);

signals:
    void tomtomApiKeyChanged();
    void transitProviderChanged();
    void drivingProviderChanged();
    void valhallaAvoidancesChanged();
    void transitStopLayerChanged();
    void chargingChanged();
    void hereApiKeyChanged();
    void mapProviderChanged();
    void searchProviderChanged();
    void mapLabelsChanged();
    void disabledMapPoiGroupsChanged();
    void mapStyleChanged();
    void localMapAppearanceChanged();
    void privateTrafficChanged();
    void openIncidentsOnlyChanged();
    void trafficChanged();
    void trafficIncidentsChanged();
    void voiceGuidanceChanged();
    void currentRoadPanelChanged();
    void journeyBarChanged();
    void view3dChanged();
    void daylightChanged();
    void trafficRerouteChanged();
    void apiUsageChanged();
    void vibrationChanged();
    void speedCamerasChanged();
    void overspeedWarningChanged();
    void overspeedSoundChanged();
    void speedLimitSignChanged();
    void themeChanged();
    void unitsChanged();
    void homeChanged();
    void workChanged();
    void recentsChanged();
    void savedPlacesChanged();
    void termsAcceptedChanged();
    void languagePreferenceChanged();

private:
    void updateDaylight();
    QSettings m_s;
    QString m_language;
    QTimer m_daylightTimer;
    QGeoCoordinate m_daylightLocation;
    bool m_daylight = true;
    QString m_usageMonth;
};

#endif
