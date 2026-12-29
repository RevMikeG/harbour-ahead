#include "AppSettings.h"
#include "HereUrls.h"
#include "NavGeo.h"
#include "LocalPoiGroups.h"

#include <QLocale>
#include <QFile>
#include <QGeoCoordinate>
#include <QStandardPaths>

#include <QStringList>

// Stored under ~/.config/io.github.RevMikeG/Ahead/ which the Sailjail sandbox allows.
AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
    , m_s(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/settings.conf"),
          QSettings::IniFormat)
{
    m_language = resolveLanguage(languagePreference(), QLocale::system().name());
    const QVariantMap saved = lastLocation();
    if (!saved.isEmpty())
        m_daylightLocation = QGeoCoordinate(saved.value(QStringLiteral("lat")).toDouble(),
                                           saved.value(QStringLiteral("lng")).toDouble());
    updateDaylight();
    connect(&m_daylightTimer, &QTimer::timeout, this, &AppSettings::updateDaylight);
    m_daylightTimer.start(30000);
    m_usageMonth = apiUsageMonth();
    connect(&m_daylightTimer, &QTimer::timeout, this, [this]() {
        const QString month = apiUsageMonth();
        if (month != m_usageMonth) {
            m_usageMonth = month;
            emit apiUsageChanged();
        }
    });
}

QString AppSettings::apiUsageMonth() const
{
    return QDateTime::currentDateTimeUtc().date().toString(QStringLiteral("yyyy-MM"));
}

QVariantMap AppSettings::apiUsage() const
{
    return m_s.value(QStringLiteral("usage/") + apiUsageMonth()).toMap();
}

QVariantMap AppSettings::trafficBudget() const
{
    QVariantMap budgets;
    for (const QString &provider : {QStringLiteral("here"), QStringLiteral("tomtom")}) {
        const QString prefix = QStringLiteral("trafficBudget/") + provider + QLatin1Char('/');
        const int defaultLimit = provider == QLatin1String("here") ? 30000 : 200000;
        const QString usageKey = prefix + apiUsageMonth();
        const bool reported = m_s.contains(usageKey);
        const qint64 attempted = m_s.value(usageKey + QStringLiteral("/attempted"), 0).toLongLong();
        budgets[provider] = QVariantMap{
            {QStringLiteral("limit"), m_s.value(prefix + QStringLiteral("limit"), defaultLimit).toInt()},
            {QStringLiteral("reported"), reported},
            {QStringLiteral("used"), (reported ? m_s.value(usageKey).toLongLong() : 0) + attempted},
            {QStringLiteral("attempted"), attempted}
        };
    }
    return budgets;
}

bool AppSettings::saveTrafficBudget(const QString &provider, int limit, int reportedUsage)
{
    if (provider != QLatin1String("here") && provider != QLatin1String("tomtom"))
        return false;
    if (limit < 1 || reportedUsage < 0)
        return false;
    const QString prefix = QStringLiteral("trafficBudget/") + provider + QLatin1Char('/');
    m_s.setValue(prefix + QStringLiteral("limit"), limit);
    const QString usageKey = prefix + apiUsageMonth();
    // Never lower the conservative estimate when importing a delayed dashboard total.
    const qint64 previous = trafficBudget().value(provider).toMap().value(QStringLiteral("used")).toLongLong();
    m_s.setValue(usageKey, qMax(previous, qint64(reportedUsage)));
    m_s.setValue(usageKey + QStringLiteral("/attempted"), 0);
    m_s.sync();
    emit apiUsageChanged();
    return true;
}

bool AppSettings::automaticTrafficSwitch() const
{
    return m_s.value(QStringLiteral("trafficBudget/automatic"), true).toBool();
}

void AppSettings::setAutomaticTrafficSwitch(bool enabled)
{
    if (enabled == automaticTrafficSwitch()) return;
    m_s.setValue(QStringLiteral("trafficBudget/automatic"), enabled);
    m_s.sync();
    emit apiUsageChanged();
}

bool AppSettings::trafficBudgetAvailable(qint64 used, qint64 limit)
{
    return used >= 0 && limit > 10000 && used < limit - 10000;
}

QString AppSettings::trafficOverlayProvider() const
{
    const auto budgets = trafficBudget();
    const auto available = [&](const QString &provider) {
        const auto b = budgets.value(provider).toMap();
        const bool key = provider == QLatin1String("tomtom") ? !tomtomApiKey().isEmpty() : hasHereKey();
        return key && trafficBudgetAvailable(b.value(QStringLiteral("used")).toLongLong(),
                                            b.value(QStringLiteral("limit")).toLongLong());
    };
    const QString preferred = automaticTrafficSwitch() ? QStringLiteral("tomtom")
        : drivingProvider() == QLatin1String("valhalla") ? QStringLiteral("here") : drivingProvider();
    if (available(preferred)) return preferred;
    if (!automaticTrafficSwitch()) return {};
    const QString fallback = preferred == QLatin1String("tomtom") ? QStringLiteral("here") : QStringLiteral("tomtom");
    return available(fallback) ? fallback : QString();
}

bool AppSettings::reserveTrafficTile(const QString &provider)
{
    if (provider.isEmpty() || provider != trafficOverlayProvider()) return false;
    const QString key = QStringLiteral("trafficBudget/") + provider + QLatin1Char('/')
                        + apiUsageMonth() + QStringLiteral("/attempted");
    m_s.setValue(key, m_s.value(key, 0).toLongLong() + 1);
    m_s.sync();
    emit apiUsageChanged();
    // Fail closed if persistent accounting fails.
    return m_s.status() == QSettings::NoError;
}

QString AppSettings::apiRequestCategory(const QUrl &url)
{
    const QString host = url.host().toLower();
    if (host == QLatin1String("api.tomtom.com")) {
        if (url.path().startsWith(QLatin1String("/routing/")))
            return QStringLiteral("tomtomRouting");
        if (url.path() == QLatin1String("/traffic/services/5/incidentDetails"))
            return QStringLiteral("tomtomIncidents");
        return QStringLiteral("tomtomOther");
    }
    if (host == QLatin1String("data.traffic.hereapi.com") && url.path() == QLatin1String("/v7/incidents"))
        return QStringLiteral("hereIncidents");
    if (host == QLatin1String("transit.router.hereapi.com"))
        return QStringLiteral("hereTransit");
    if (host == QLatin1String("router.hereapi.com"))
        return QStringLiteral("hereRouting");
    if (host.endsWith(QLatin1String(".search.hereapi.com")))
        return QStringLiteral("hereSearch");
    if (host.endsWith(QLatin1String(".hereapi.com")))
        return QStringLiteral("hereOther");
    if (host == QLatin1String("valhalla1.openstreetmap.de"))
        return QStringLiteral("valhallaRouting");
    return QString();
}

void AppSettings::countApiRequest(const QUrl &url)
{
    const QString category = apiRequestCategory(url);
    if (category.isEmpty()) return;
    const QString month = apiUsageMonth();
    const QString key = QStringLiteral("usage/") + month;
    QVariantMap counts = m_s.value(key).toMap();
    counts[category] = counts.value(category).toLongLong() + 1;
    m_s.setValue(key, counts);
    m_s.sync();
    m_usageMonth = month;
    emit apiUsageChanged();
}

QString AppSettings::trafficReroute() const
{
    return m_s.value(QStringLiteral("nav/trafficReroute"), QStringLiteral("offer")).toString();
}
void AppSettings::setTrafficReroute(const QString &value)
{
    if (value != QLatin1String("off") && value != QLatin1String("offer") && value != QLatin1String("auto")) return;
    if (value == trafficReroute()) return;
    m_s.setValue(QStringLiteral("nav/trafficReroute"), value);
    m_s.sync();
    emit trafficRerouteChanged();
}

void AppSettings::updateDaylight()
{
    const QDateTime now = QDateTime::currentDateTime();
    // First launch with no saved location: use local clock until GPS is ready.
    const bool day = m_daylightLocation.isValid()
            ? NavGeo::isDaylight(m_daylightLocation.latitude(), m_daylightLocation.longitude(), now)
            : now.time().hour() >= 7 && now.time().hour() < 19;
    if (day != m_daylight) {
        m_daylight = day;
        emit daylightChanged();
    }
}

QVariantMap AppSettings::lastLocation() const
{
    const QVariantMap p = m_s.value(QStringLiteral("map/lastLocation")).toMap();
    if (!p.contains(QStringLiteral("lat")) || !p.contains(QStringLiteral("lng")))
        return QVariantMap();
    bool latOk = false, lngOk = false;
    const double lat = p.value(QStringLiteral("lat")).toDouble(&latOk);
    const double lng = p.value(QStringLiteral("lng")).toDouble(&lngOk);
    return latOk && lngOk && QGeoCoordinate(lat, lng).isValid() ? p : QVariantMap();
}

void AppSettings::rememberLocation(double lat, double lng)
{
    if (!QGeoCoordinate(lat, lng).isValid())
        return;
    m_daylightLocation = QGeoCoordinate(lat, lng);
    updateDaylight();
    const QVariantMap previous = lastLocation();
    if (!previous.isEmpty() &&
            QGeoCoordinate(previous.value(QStringLiteral("lat")).toDouble(),
                           previous.value(QStringLiteral("lng")).toDouble())
                    .distanceTo(QGeoCoordinate(lat, lng)) < 10.0)
        return;
    QVariantMap p;
    p.insert(QStringLiteral("lat"), lat);
    p.insert(QStringLiteral("lng"), lng);
    m_s.setValue(QStringLiteral("map/lastLocation"), p);
    m_s.sync();
}

QString AppSettings::tomtomApiKey() const { return m_s.value(QStringLiteral("tomtom/apiKey")).toString().trimmed(); }
void AppSettings::setTomtomApiKey(const QString &key)
{
    if (key.trimmed() == tomtomApiKey()) return;
    m_s.setValue(QStringLiteral("tomtom/apiKey"), key.trimmed());
    m_s.sync();
    emit tomtomApiKeyChanged();
}
QStringList AppSettings::transitModes() const
{
    return m_s.value(QStringLiteral("nav/transitModes")).toStringList();
}

void AppSettings::setTransitModes(const QStringList &modes)
{
    if (modes.isEmpty()) m_s.remove(QStringLiteral("nav/transitModes"));
    else m_s.setValue(QStringLiteral("nav/transitModes"),modes);
    m_s.sync();
}

QString AppSettings::transitProvider() const
{
    return m_s.value(QStringLiteral("nav/transitProvider")).toString() == QLatin1String("here")
            ? QStringLiteral("here") : QStringLiteral("transitous");
}
void AppSettings::setTransitProvider(const QString &provider)
{
    if (provider != QLatin1String("here") && provider != QLatin1String("transitous")) return;
    if (provider == transitProvider()) return;
    m_s.setValue(QStringLiteral("nav/transitProvider"), provider);
    m_s.sync();
    emit transitProviderChanged();
}

QString AppSettings::drivingProvider() const
{
    const QString provider = m_s.value(QStringLiteral("nav/drivingProvider")).toString();
    return provider == QLatin1String("tomtom") || provider == QLatin1String("valhalla")
            ? provider : QStringLiteral("here");
}
void AppSettings::setDrivingProvider(const QString &provider)
{
    if (provider != QLatin1String("here") && provider != QLatin1String("tomtom")
            && provider != QLatin1String("valhalla")) return;
    if (provider == drivingProvider()) return;
    m_s.setValue(QStringLiteral("nav/drivingProvider"), provider);
    m_s.sync();
    emit drivingProviderChanged();
}

QStringList AppSettings::valhallaAvoidances() const
{
    return HereUrls::normalizedValhallaAvoidances(
        m_s.value(QStringLiteral("nav/valhallaAvoidances")).toStringList());
}

void AppSettings::setValhallaAvoidance(const QString &option, bool avoid)
{
    const auto previous = valhallaAvoidances();
    auto next = previous;
    next.removeAll(option);
    if (avoid) next.append(option);
    next = HereUrls::normalizedValhallaAvoidances(next);
    if (next == previous) return;
    m_s.setValue(QStringLiteral("nav/valhallaAvoidances"), next);
    m_s.sync();
    emit valhallaAvoidancesChanged();
}

QString AppSettings::chargingApiKey() const { return m_s.value("charging/apiKey").toString().trimmed(); }
void AppSettings::setChargingApiKey(const QString &key) {
    if (chargingApiKey()==key.trimmed()) return;
    m_s.setValue("charging/apiKey",key.trimmed()); m_s.sync(); emit chargingChanged();
}
bool AppSettings::transitStopLayer() const { return m_s.value("transit/stopLayer",false).toBool(); }
void AppSettings::setTransitStopLayer(bool on) {
    if (transitStopLayer()==on) return;
    m_s.setValue("transit/stopLayer",on); m_s.sync(); emit transitStopLayerChanged();
}
bool AppSettings::chargingLayer() const { return m_s.value("charging/layer",false).toBool(); }
void AppSettings::setChargingLayer(bool on) {
    if(chargingLayer()==on) return;
    m_s.setValue("charging/layer",on); m_s.sync(); emit chargingChanged();
}
int AppSettings::chargingConnector() const { return m_s.value("charging/connector",0).toInt(); }
void AppSettings::setChargingConnector(int id) {
    if(id<0 || id>1000 || chargingConnector()==id) return;
    m_s.setValue("charging/connector",id); m_s.sync(); emit chargingChanged();
}
int AppSettings::chargingMinPower() const { return m_s.value("charging/minPower",0).toInt(); }
void AppSettings::setChargingMinPower(int kw) {
    if(kw<0 || kw>1000 || chargingMinPower()==kw) return;
    m_s.setValue("charging/minPower",kw); m_s.sync(); emit chargingChanged();
}

QString AppSettings::hereApiKey() const { return m_s.value(QStringLiteral("here/apiKey")).toString().trimmed(); }
void AppSettings::setHereApiKey(const QString &key)
{
    if (key.trimmed() == hereApiKey()) return;
    m_s.setValue(QStringLiteral("here/apiKey"), key.trimmed());
    m_s.sync();
    emit hereApiKeyChanged();
}

QString AppSettings::mapProvider() const
{
    return m_s.value(QStringLiteral("map/provider"), QStringLiteral("openfreemap")).toString();
}
void AppSettings::setMapProvider(const QString &provider)
{
    if (provider != QLatin1String("openfreemap") && provider != QLatin1String("here") && provider != QLatin1String("auto")
            && provider != QLatin1String("local")) return;
    if (provider == mapProvider()) return;
    m_s.setValue(QStringLiteral("map/provider"), provider);
    m_s.sync();
    emit mapProviderChanged();
}
QString AppSettings::searchProvider() const
{
    return m_s.value(QStringLiteral("search/provider"), QStringLiteral("auto")).toString();
}
void AppSettings::setSearchProvider(const QString &provider)
{
    if (provider != "auto" && provider != "local" && provider != "here") return;
    if (provider == searchProvider()) return;
    m_s.setValue(QStringLiteral("search/provider"), provider);
    m_s.sync();
    emit searchProviderChanged();
}
QString AppSettings::mapLabels() const
{
    return m_s.value(QStringLiteral("map/labels"), QStringLiteral("minimal")).toString();
}
void AppSettings::setMapLabels(const QString &density)
{
    if (density != QLatin1String("minimal") && density != QLatin1String("normal") && density != QLatin1String("detailed")) return;
    if (density == mapLabels()) return;
    m_s.setValue(QStringLiteral("map/labels"), density);
    m_s.sync();
    emit mapLabelsChanged();
}

QStringList AppSettings::disabledMapPoiGroups() const
{
    return LocalPoiGroups::canonical(m_s.value(QStringLiteral("map/disabledPoiGroups")).toStringList());
}

void AppSettings::setMapPoiGroupEnabled(const QString &group, bool enabled)
{
    if (!LocalPoiGroups::ids().contains(group)) return;
    auto disabled = disabledMapPoiGroups();
    if (enabled == !disabled.contains(group)) return;
    if (enabled) disabled.removeAll(group);
    else disabled.append(group);
    m_s.setValue(QStringLiteral("map/disabledPoiGroups"), LocalPoiGroups::canonical(disabled));
    m_s.sync();
    emit disabledMapPoiGroupsChanged();
}

void AppSettings::setAllMapPoiGroupsEnabled(bool enabled)
{
    const QStringList disabled = enabled ? QStringList() : LocalPoiGroups::ids();
    if (disabled == disabledMapPoiGroups()) return;
    m_s.setValue(QStringLiteral("map/disabledPoiGroups"), disabled);
    m_s.sync();
    emit disabledMapPoiGroupsChanged();
}

QString AppSettings::mapStyle() const { return m_s.value(QStringLiteral("map/style"), QStringLiteral("explore")).toString(); }
void AppSettings::setMapStyle(const QString &s)
{
    if (s == mapStyle()) return;
    m_s.setValue(QStringLiteral("map/style"), s);
    m_s.sync();
    emit mapStyleChanged();
}

QString AppSettings::localMapColours() const
{
    const QString value = m_s.value("map/localColours", "auto").toString();
    return value == "day" || value == "night" ? value : QStringLiteral("auto");
}

void AppSettings::setLocalMapColours(const QString &colours)
{
    if ((colours != "auto" && colours != "day" && colours != "night") || colours == localMapColours()) return;
    m_s.setValue("map/localColours", colours);
    m_s.sync();
    emit localMapAppearanceChanged();
}

bool AppSettings::localRoadEmphasis() const
{
    return m_s.value("map/localRoadEmphasis", false).toBool();
}

void AppSettings::setLocalRoadEmphasis(bool enabled)
{
    if (enabled == localRoadEmphasis()) return;
    m_s.setValue("map/localRoadEmphasis", enabled);
    m_s.sync();
    emit localMapAppearanceChanged();
}

bool AppSettings::localBuildings3d() const
{
    return m_s.value("map/localBuildings3d", false).toBool();
}

void AppSettings::setLocalBuildings3d(bool enabled)
{
    if (enabled == localBuildings3d()) return;
    m_s.setValue("map/localBuildings3d", enabled);
    m_s.sync();
    emit localMapAppearanceChanged();
}

bool AppSettings::traffic() const { return m_s.value(QStringLiteral("map/traffic"), true).toBool(); }
void AppSettings::setTraffic(bool on)
{
    if (on == traffic()) return;
    m_s.setValue(QStringLiteral("map/traffic"), on);
    m_s.sync();
    emit trafficChanged();
}

bool AppSettings::trafficIncidents() const { return m_s.value(QStringLiteral("nav/trafficIncidents"), true).toBool(); }
void AppSettings::setTrafficIncidents(bool on)
{
    if (on == trafficIncidents()) return;
    m_s.setValue(QStringLiteral("nav/trafficIncidents"), on);
    m_s.sync();
    emit trafficIncidentsChanged();
}

bool AppSettings::vibration() const { return m_s.value(QStringLiteral("nav/vibration"), false).toBool(); }
void AppSettings::setVibration(bool on)
{
    if (on == vibration()) return;
    m_s.setValue(QStringLiteral("nav/vibration"), on);
    m_s.sync();
    emit vibrationChanged();
}

// Speed camera alerts are off by default.

bool AppSettings::overspeedWarning() const { return m_s.value(QStringLiteral("nav/overspeedWarning"), true).toBool(); }
void AppSettings::setOverspeedWarning(bool on)
{
    if (on == overspeedWarning()) return;
    m_s.setValue(QStringLiteral("nav/overspeedWarning"), on);
    m_s.sync();
    emit overspeedWarningChanged();
}
bool AppSettings::overspeedSound() const { return m_s.value(QStringLiteral("nav/overspeedSound"), true).toBool(); }
void AppSettings::setOverspeedSound(bool on)
{
    if (on == overspeedSound()) return;
    m_s.setValue(QStringLiteral("nav/overspeedSound"), on);
    m_s.sync();
    emit overspeedSoundChanged();
}

bool AppSettings::speedLimitSign() const { return m_s.value(QStringLiteral("nav/speedLimitSign"), true).toBool(); }
void AppSettings::setSpeedLimitSign(bool on)
{
    if (on == speedLimitSign()) return;
    m_s.setValue(QStringLiteral("nav/speedLimitSign"), on);
    m_s.sync();
    emit speedLimitSignChanged();
}

bool AppSettings::speedCameras() const { return m_s.value(QStringLiteral("nav/speedCameras"), false).toBool(); }
void AppSettings::setSpeedCameras(bool on)
{
    if (on == speedCameras()) return;
    m_s.setValue(QStringLiteral("nav/speedCameras"), on);
    m_s.sync();
    emit speedCamerasChanged();
}

bool AppSettings::voiceGuidance() const { return m_s.value(QStringLiteral("nav/voiceGuidance"), true).toBool(); }
void AppSettings::setVoiceGuidance(bool on)
{
    if (on == voiceGuidance()) return;
    m_s.setValue(QStringLiteral("nav/voiceGuidance"), on);
    m_s.sync();
    emit voiceGuidanceChanged();
}

bool AppSettings::currentRoadPanel() const { return m_s.value(QStringLiteral("nav/currentRoadPanel"), true).toBool(); }
void AppSettings::setCurrentRoadPanel(bool on)
{
    if (on == currentRoadPanel()) return;
    m_s.setValue(QStringLiteral("nav/currentRoadPanel"), on);
    m_s.sync();
    emit currentRoadPanelChanged();
}

bool AppSettings::journeyBar() const { return m_s.value(QStringLiteral("nav/journeyBar"), true).toBool(); }
void AppSettings::setJourneyBar(bool on)
{
    if (on == journeyBar()) return;
    m_s.setValue(QStringLiteral("nav/journeyBar"), on);
    m_s.sync();
    emit journeyBarChanged();
}

bool AppSettings::view3d() const { return m_s.value(QStringLiteral("map/view3d"), true).toBool(); }
void AppSettings::setView3d(bool on)
{
    if (on == view3d()) return;
    m_s.setValue(QStringLiteral("map/view3d"), on);
    m_s.sync();
    emit view3dChanged();
}

QString AppSettings::theme() const { return m_s.value(QStringLiteral("ui/theme"), QStringLiteral("auto")).toString(); }
void AppSettings::setTheme(const QString &t)
{
    if (t == theme()) return;
    m_s.setValue(QStringLiteral("ui/theme"), t);
    m_s.sync();
    emit themeChanged();
}

QString AppSettings::units() const
{
    const QString def = QLocale::system().measurementSystem() == QLocale::MetricSystem
            ? QStringLiteral("metric") : QStringLiteral("imperial");
    return m_s.value(QStringLiteral("ui/units"), def).toString();
}
void AppSettings::setUnits(const QString &u)
{
    if (u == units()) return;
    m_s.setValue(QStringLiteral("ui/units"), u);
    m_s.sync();
    emit unitsChanged();
}

QVariantMap AppSettings::home() const { return m_s.value(QStringLiteral("places/home")).toMap(); }
void AppSettings::setHome(const QVariantMap &p) { m_s.setValue(QStringLiteral("places/home"), p); m_s.sync(); emit homeChanged(); }
QVariantMap AppSettings::work() const { return m_s.value(QStringLiteral("places/work")).toMap(); }
void AppSettings::setWork(const QVariantMap &p) { m_s.setValue(QStringLiteral("places/work"), p); m_s.sync(); emit workChanged(); }

QVariantList AppSettings::recents() const { return m_s.value(QStringLiteral("places/recents")).toList(); }

void AppSettings::addRecent(const QVariantMap &place)
{
    QVariantList list = recents();
    const QString title = place.value(QStringLiteral("title")).toString();
    for (int i = list.size() - 1; i >= 0; --i)
        if (list.at(i).toMap().value(QStringLiteral("title")).toString() == title)
            list.removeAt(i);
    list.prepend(place);
    while (list.size() > 10)
        list.removeLast();
    m_s.setValue(QStringLiteral("places/recents"), list);
    m_s.sync();
    emit recentsChanged();
}

QVariantList AppSettings::savedPlaces() const { return m_s.value(QStringLiteral("places/saved")).toList(); }

void AppSettings::addSavedPlace(const QVariantMap &place)
{
    QVariantList list = savedPlaces();
    const QString title = place.value(QStringLiteral("title")).toString();
    for (const QVariant &v : list)
        if (v.toMap().value(QStringLiteral("title")).toString() == title)
            return;
    list.append(place);
    m_s.setValue(QStringLiteral("places/saved"), list);
    m_s.sync();
    emit savedPlacesChanged();
}

void AppSettings::removeSavedPlace(int index)
{
    QVariantList list = savedPlaces();
    if (index < 0 || index >= list.size())
        return;
    list.removeAt(index);
    m_s.setValue(QStringLiteral("places/saved"), list);
    m_s.sync();
    emit savedPlacesChanged();
}

void AppSettings::clearRecents()
{
    m_s.remove(QStringLiteral("places/recents"));
    m_s.sync();
    emit recentsChanged();
}

bool AppSettings::termsAccepted() const { return m_s.value(QStringLiteral("here/termsAccepted"), false).toBool(); }
void AppSettings::setTermsAccepted(bool a)
{
    m_s.setValue(QStringLiteral("here/termsAccepted"), a);
    m_s.sync();
    emit termsAcceptedChanged();
}

QString AppSettings::resolveLanguage(const QString &preference, const QString &systemLocale)
{
    const QString raw = preference == QStringLiteral("system") ? systemLocale : preference;
    const QString locale = QString(raw).replace(QLatin1Char('_'), QLatin1Char('-')).toLower();
    const QString base = locale.section(QLatin1Char('-'), 0, 0);
    if (locale == QStringLiteral("en-us")) return QStringLiteral("en-US");
    if (base == QStringLiteral("de")) return QStringLiteral("de-DE");
    if (base == QStringLiteral("fr")) return QStringLiteral("fr-FR");
    if (base == QStringLiteral("es")) return QStringLiteral("es-ES");
    if (base == QStringLiteral("it")) return QStringLiteral("it-IT");
    return QStringLiteral("en-GB");
}

QString AppSettings::languagePreference() const
{
    const QString value = m_s.value(QStringLiteral("ui/language"), QStringLiteral("system")).toString();
    const QStringList allowed = { QStringLiteral("system"), QStringLiteral("en-GB"), QStringLiteral("en-US"),
        QStringLiteral("de-DE"), QStringLiteral("fr-FR"), QStringLiteral("es-ES"), QStringLiteral("it-IT") };
    return allowed.contains(value) ? value : QStringLiteral("system");
}

void AppSettings::setLanguagePreference(const QString &value)
{
    const QStringList allowed = { QStringLiteral("system"), QStringLiteral("en-GB"), QStringLiteral("en-US"),
        QStringLiteral("de-DE"), QStringLiteral("fr-FR"), QStringLiteral("es-ES"), QStringLiteral("it-IT") };
    if (!allowed.contains(value) || value == languagePreference()) return;
    m_s.setValue(QStringLiteral("ui/language"), value);
    m_s.sync();
    emit languagePreferenceChanged();
}

bool AppSettings::openIncidentsOnly() const { return privateTrafficEnabled() && privateTrafficConfigured() && m_s.value(QStringLiteral("nav/openIncidentsOnly"),false).toBool(); }
void AppSettings::setOpenIncidentsOnly(bool on)
{
    if (on && !privateTrafficEnabled()) return;
    if (on==openIncidentsOnly()) return;
    m_s.setValue(QStringLiteral("nav/openIncidentsOnly"),on);
    m_s.sync();
    emit openIncidentsOnlyChanged();
}

QUrl AppSettings::privateTrafficOrigin(const QString &input)
{
    QUrl u(input.trimmed(),QUrl::StrictMode);
    if (!u.isValid() || u.scheme()!=QLatin1String("https") || u.host().isEmpty() ||
        !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment() ||
        (!u.path().isEmpty() && u.path()!=QLatin1String("/"))) return {};
    u.setPath(QString());
    return u;
}
bool AppSettings::privateTrafficEnabled() const { return m_s.value(QStringLiteral("privateTraffic/enabled"),false).toBool(); }
QString AppSettings::privateTrafficUrl() const { return m_s.value(QStringLiteral("privateTraffic/url")).toString(); }
QString AppSettings::privateTrafficId() const { return m_s.value(QStringLiteral("privateTraffic/id")).toString(); }
QString AppSettings::privateTrafficPassword() const { return m_s.value(QStringLiteral("privateTraffic/password")).toString(); }
bool AppSettings::privateTrafficConfigured() const {
    return !privateTrafficOrigin(privateTrafficUrl()).isEmpty() && (privateTrafficId().isEmpty() == privateTrafficPassword().isEmpty());
}
void AppSettings::setPrivateTrafficEnabled(bool on) {
    if (on && !privateTrafficConfigured()) return;
    if (on==privateTrafficEnabled()) return;
    m_s.setValue(QStringLiteral("privateTraffic/enabled"),on);
    m_s.sync(); emit privateTrafficChanged(); emit openIncidentsOnlyChanged();
}
bool AppSettings::savePrivateTraffic(const QString &url,const QString &id,const QString &password) {
    const QUrl origin=privateTrafficOrigin(url);
    auto safe=[](const QString &s) {
        if (s.isEmpty() || s.size()>4096) return false;
        for (QChar c:s) if (c.unicode()<33 || c.unicode()>126) return false;
        return true;
    };
    if (url.trimmed().isEmpty() && id.isEmpty() && password.isEmpty()) {
        m_s.remove(QStringLiteral("privateTraffic")); m_s.remove(QStringLiteral("nav/openIncidentsOnly"));
        m_s.sync(); emit privateTrafficChanged(); emit openIncidentsOnlyChanged(); return true;
    }
    if (origin.isEmpty() || (id.trimmed().isEmpty() != password.trimmed().isEmpty()) ||
        (!id.trimmed().isEmpty() && (!safe(id.trimmed()) || !safe(password.trimmed())))) return false;
    // Never reuse an enabled configuration after changing its origin.
    if (origin.toString()!=privateTrafficUrl()) m_s.setValue(QStringLiteral("privateTraffic/enabled"),false);
    m_s.setValue(QStringLiteral("privateTraffic/url"),origin.toString());
    m_s.setValue(QStringLiteral("privateTraffic/id"),id.trimmed());
    m_s.setValue(QStringLiteral("privateTraffic/password"),password.trimmed());
    m_s.sync();
    const bool restricted=QFile::setPermissions(m_s.fileName(),QFileDevice::ReadOwner|QFileDevice::WriteOwner);
    if (!restricted || m_s.status()!=QSettings::NoError) {
        m_s.remove(QStringLiteral("privateTraffic")); m_s.sync(); emit privateTrafficChanged(); return false;
    }
    emit privateTrafficChanged(); return true;
}

