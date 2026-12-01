#include "AppSettings.h"
#include "NavGeo.h"

#include <QLocale>
#include <QGeoCoordinate>
#include <QStandardPaths>

#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
static const Qt::SplitBehaviorFlags SkipEmpty = Qt::SkipEmptyParts;
#else
static const QString::SplitBehavior SkipEmpty = QString::SkipEmptyParts;
#endif

// Stored under ~/.config/io.github.RevMikeG/Ahead/ which the Sailjail sandbox allows.
AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
    , m_s(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/settings.conf"),
          QSettings::IniFormat)
{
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

QString AppSettings::apiRequestCategory(const QUrl &url)
{
    const QString host = url.host().toLower();
    if (host == QLatin1String("api.tomtom.com")) {
        if (url.path().startsWith(QLatin1String("/routing/")))
            return QStringLiteral("tomtomRouting");
        return QStringLiteral("tomtomOther");
    }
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
QString AppSettings::drivingProvider() const
{
    return m_s.value(QStringLiteral("nav/drivingProvider")).toString() == QLatin1String("tomtom")
            ? QStringLiteral("tomtom") : QStringLiteral("here");
}
void AppSettings::setDrivingProvider(const QString &provider)
{
    if (provider != QLatin1String("here") && provider != QLatin1String("tomtom")) return;
    if (provider == drivingProvider()) return;
    m_s.setValue(QStringLiteral("nav/drivingProvider"), provider);
    m_s.sync();
    emit drivingProviderChanged();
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
    if (provider != QLatin1String("openfreemap") && provider != QLatin1String("here") && provider != QLatin1String("auto")) return;
    if (provider == mapProvider()) return;
    m_s.setValue(QStringLiteral("map/provider"), provider);
    m_s.sync();
    emit mapProviderChanged();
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

QString AppSettings::mapStyle() const { return m_s.value(QStringLiteral("map/style"), QStringLiteral("explore")).toString(); }
void AppSettings::setMapStyle(const QString &s)
{
    if (s == mapStyle()) return;
    m_s.setValue(QStringLiteral("map/style"), s);
    m_s.sync();
    emit mapStyleChanged();
}

bool AppSettings::traffic() const { return m_s.value(QStringLiteral("map/traffic"), true).toBool(); }
void AppSettings::setTraffic(bool on)
{
    if (on == traffic()) return;
    m_s.setValue(QStringLiteral("map/traffic"), on);
    m_s.sync();
    emit trafficChanged();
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

QString AppSettings::lang() const
{
    // HERE's tile API requires lang to match ^[a-z]{2}(-[A-Za-z]{1,4})?$ exactly.
    // QLocale::system().name() can return locales with a script subtag
    // (e.g. "zh_Hans_CN"), which has too many parts to match that pattern,
    // so only the language and the first following subtag are kept.
    QString l = QLocale::system().name();
    l.replace(QLatin1Char('_'), QLatin1Char('-'));
    const QStringList parts = l.split(QLatin1Char('-'), SkipEmpty);
    const QString language = parts.value(0).toLower();
    if (language.length() != 2)
        return QStringLiteral("en-GB");
    if (parts.size() > 1 && parts.at(1).length() >= 1 && parts.at(1).length() <= 4)
        return language + QLatin1Char('-') + parts.at(1);
    return language;
}
