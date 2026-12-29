#ifndef APPTOOLS_H
#define APPTOOLS_H

#include <QColor>
#include <QCryptographicHash>
#include <QFile>
#include <QUrl>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QPointer>
#include <QSharedPointer>
#include <QObject>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>

#include "AppSettings.h"
#include "HereUrls.h"
#include "TrafficTileManager.h"

#include "AppVersion.h"
#include "LocalMapStyle.h"
#include "LocalHttpTransport.h"

// ---- 3D (vector) driving style helpers -------------------------------
// Flips the lightness of one CSS-style colour string (hsl/hsla/rgb/rgba/#hex)
// so a light map style becomes a dark one; any other string is returned as is.
static inline QString invertColorString(const QString &in)
{
    static const QRegularExpression fn(QStringLiteral("^\\s*(hsla?|rgba?)\\(([^)]*)\\)\\s*$"));
    QColor c;
    qreal alpha = 1.0;
    const QRegularExpressionMatch m = fn.match(in);
    if (m.hasMatch()) {
        QStringList parts = m.captured(2).split(QLatin1Char(','));
        for (QString &part : parts)
            part = part.trimmed().remove(QLatin1Char('%'));
        if (parts.size() < 3)
            return in;
        if (parts.size() > 3)
            alpha = parts.at(3).toDouble();
        if (m.captured(1).startsWith(QLatin1String("hsl"))) {
            c = QColor::fromHslF(qBound(0.0, parts.at(0).toDouble() / 360.0, 0.9999),
                                 qBound(0.0, parts.at(1).toDouble() / 100.0, 1.0),
                                 qBound(0.0, parts.at(2).toDouble() / 100.0, 1.0));
        } else {
            c = QColor(qBound(0, int(parts.at(0).toDouble()), 255), qBound(0, int(parts.at(1).toDouble()), 255),
                       qBound(0, int(parts.at(2).toDouble()), 255));
        }
    } else if (in.startsWith(QLatin1Char('#')) && QColor::isValidColor(in)) {
        c = QColor(in);
    } else {
        return in;
    }
    const qreal l = qBound(0.04, 1.0 - c.lightnessF(), 0.96);
    const qreal h = c.hslHueF() < 0 ? 0.0 : c.hslHueF();
    return QStringLiteral("hsla(%1,%2%,%3%,%4)")
            .arg(int(h * 360)).arg(int(c.hslSaturationF() * 100)).arg(int(l * 100)).arg(alpha);
}

static inline QJsonValue invertColors(const QJsonValue &v)
{
    if (v.isString())
        return invertColorString(v.toString());
    if (v.isArray()) {
        QJsonArray out;
        const QJsonArray in = v.toArray();
        for (const QJsonValue &e : in)
            out.append(invertColors(e));
        return out;
    }
    if (v.isObject()) {
        QJsonObject out;
        const QJsonObject in = v.toObject();
        for (auto it = in.begin(); it != in.end(); ++it)
            out[it.key()] = invertColors(it.value());
        return out;
    }
    return v;
}

class AppTools : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString trafficOverlayProvider READ trafficOverlayProvider NOTIFY trafficOverlayProviderChanged)
    Q_PROPERTY(bool fixtures READ fixtures CONSTANT)
    Q_PROPERTY(QString devScreen READ devScreen CONSTANT)
    Q_PROPERTY(bool devDark READ devDark CONSTANT)
    Q_PROPERTY(bool devLight READ devLight CONSTANT)
    Q_PROPERTY(qreal dp READ dp CONSTANT)
    Q_PROPERTY(qreal cm READ cm CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

public:
    explicit AppTools(AppSettings *settings, bool fixtures, const QString &devScreen, bool devDark, bool devLight, qreal dp, QObject *parent = nullptr)
        : QObject(parent), m_settings(settings), m_fixtures(fixtures), m_devScreen(devScreen), m_devDark(devDark), m_devLight(devLight), m_dp(dp), m_trafficTiles(settings, !fixtures)
    {
        connect(&m_trafficTiles, &TrafficTileManager::providerChanged, this, &AppTools::trafficOverlayProviderChanged);
        m_localMapNetwork.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    }

    QString trafficOverlayProvider() const { return m_trafficTiles.provider(); }

    bool fixtures() const { return m_fixtures; }
    QString devScreen() const { return m_devScreen; }
    bool devDark() const { return m_devDark; }
    bool devLight() const { return m_devLight; }
    qreal dp() const { return m_dp; }
    // Pixels in one physical centimetre.
    qreal cm() const { return QGuiApplication::primaryScreen()->physicalDotsPerInch() / 2.54; }
    QString appVersion() const { return QStringLiteral(APP_VERSION); }

    Q_INVOKABLE QString cacheDir() const
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        QDir().mkpath(dir);
        return dir;
    }

    // Writes a style document into the cache dir and returns its file:// URL
    // (MapLibre's QtLocation plugin only loads styles by URL). Named by content
    // so a changed style never hits a stale copy; older copies are removed.
    Q_INVOKABLE QString writeStyleFile(const QString &json) const
    {
        const QString dir = cacheDir();
        const QString name = QStringLiteral("style-%1.json")
                .arg(QString::fromLatin1(QCryptographicHash::hash(json.toUtf8(), QCryptographicHash::Md5).toHex()));
        const QStringList old = QDir(dir).entryList({QStringLiteral("style-*.json")}, QDir::Files);
        for (const QString &f : old) {
            if (f != name)
                QFile::remove(dir + QLatin1Char('/') + f);
        }
        QFile f(dir + QLatin1Char('/') + name);
        if (!f.exists() && f.open(QIODevice::WriteOnly)) {
            f.write(json.toUtf8());
            f.close();
        }
        return QUrl::fromLocalFile(f.fileName()).toString();
    }

    // Builds a raster MapLibre/Mapbox-GL style (as JSON text) from HERE's v3 tile API.
    // style: "explore" | "satellite". Returns an empty string when no key is set,
    // so QML can fall back to the key-free OpenFreeMap style instead.
    // Diagnostic only: same source/layer/background shape as hereStyleJson,
    // but pointed at a public, keyless tile source, to test whether our
    // setStyleJson() mechanism itself works independent of HERE specifics.
    Q_INVOKABLE QString debugOsmStyleJson() const
    {
        QJsonObject src;
        src[QStringLiteral("type")] = QStringLiteral("raster");
        src[QStringLiteral("tiles")] = QJsonArray{QStringLiteral("https://tile.openstreetmap.org/{z}/{x}/{y}.png")};
        src[QStringLiteral("tileSize")] = 256;

        QJsonObject layer;
        layer[QStringLiteral("id")] = QStringLiteral("osm");
        layer[QStringLiteral("type")] = QStringLiteral("raster");
        layer[QStringLiteral("source")] = QStringLiteral("osm");

        QJsonObject bgPaint;
        bgPaint[QStringLiteral("background-color")] = QStringLiteral("#f2f2f2");
        QJsonObject bgLayer;
        bgLayer[QStringLiteral("id")] = QStringLiteral("background");
        bgLayer[QStringLiteral("type")] = QStringLiteral("background");
        bgLayer[QStringLiteral("paint")] = bgPaint;

        QJsonObject sources;
        sources[QStringLiteral("osm")] = src;

        QJsonObject root;
        root[QStringLiteral("version")] = 8;
        root[QStringLiteral("sources")] = sources;
        root[QStringLiteral("layers")] = QJsonArray{bgLayer, layer};
        return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    Q_INVOKABLE QString hereStyleJson(const QString &style, bool traffic, bool night) const
    {
        const QString key = m_settings->hereApiKey();
        if (key.isEmpty())
            return QString();

        const bool satellite = style == QLatin1String("satellite");
        const QString styleId = satellite
                ? QStringLiteral("satellite.day")
                : night ? QStringLiteral("explore.night") : QStringLiteral("explore.day");

        QJsonObject baseSource;
        baseSource[QStringLiteral("type")] = QStringLiteral("raster");
        baseSource[QStringLiteral("tiles")] = QJsonArray{HereUrls::baseTiles(key, styleId, m_settings->lang())};
        baseSource[QStringLiteral("tileSize")] = 256;

        QJsonObject baseLayer;
        baseLayer[QStringLiteral("id")] = QStringLiteral("here-base");
        baseLayer[QStringLiteral("type")] = QStringLiteral("raster");
        baseLayer[QStringLiteral("source")] = QStringLiteral("here-base");

        QJsonObject backgroundPaint;
        backgroundPaint[QStringLiteral("background-color")] = night ? QStringLiteral("#1a1a1a") : QStringLiteral("#f2f2f2");
        QJsonObject backgroundLayer;
        backgroundLayer[QStringLiteral("id")] = QStringLiteral("background");
        backgroundLayer[QStringLiteral("type")] = QStringLiteral("background");
        backgroundLayer[QStringLiteral("paint")] = backgroundPaint;

        QJsonObject sources;
        sources[QStringLiteral("here-base")] = baseSource;
        QJsonArray layers{backgroundLayer, baseLayer};

        const QString trafficUrl = trafficTileUrl(night);
        if (traffic && !satellite && !trafficUrl.isEmpty()) {
            QJsonObject trafficSource;
            trafficSource[QStringLiteral("type")] = QStringLiteral("raster");
            trafficSource[QStringLiteral("tiles")] = QJsonArray{trafficUrl};
            trafficSource[QStringLiteral("tileSize")] = 512;
            trafficSource[QStringLiteral("minzoom")] = 8;
            trafficSource[QStringLiteral("maxzoom")] = 14;
            sources[QStringLiteral("provider-traffic")] = trafficSource;

            QJsonObject trafficLayer;
            trafficLayer[QStringLiteral("id")] = QStringLiteral("provider-traffic");
            trafficLayer[QStringLiteral("type")] = QStringLiteral("raster");
            trafficLayer[QStringLiteral("source")] = QStringLiteral("provider-traffic");
            layers.append(trafficLayer);
        }

        QJsonObject root;
        root[QStringLiteral("version")] = 8;
        root[QStringLiteral("glyphs")] = QStringLiteral("http://fonts.openmaptiles.org/{fontstack}/{range}.pbf");
        root[QStringLiteral("sources")] = sources;
        root[QStringLiteral("layers")] = layers;
        return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    // Driving-view style: OpenFreeMap's "liberty" vector style (it has
    // extruded 3D buildings), darkened for night, with traffic from the
    // selected driving provider. Result arrives via style3dReady;
    // an empty string means it could not be built (caller falls back).
    Q_INVOKABLE void request3dStyle(bool traffic, bool night, bool extrude)
    {
        const int generation = ++m_styleGeneration;
        if (!m_ofmStyle.isEmpty()) {
            emit style3dReady(build3dStyle(traffic, night, extrude));
            return;
        }
        QNetworkRequest req(QUrl(QStringLiteral("https://tiles.openfreemap.org/styles/liberty")));
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
#else
        req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
#endif
        QNetworkReply *reply = m_nam.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, traffic, night, extrude, generation]() {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError) {
                const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
                if (doc.isObject())
                    m_ofmStyle = doc.object();
            }
            if (generation == m_styleGeneration)
                emit style3dReady(m_ofmStyle.isEmpty() ? QString() : build3dStyle(traffic, night, extrude));
        });
    }

    Q_INVOKABLE QString blankLocalMapStyle(bool night) const
    {
        return LocalMapStyle::blank(night);
    }

    Q_INVOKABLE void cancelLocalMapStyle()
    {
        ++m_localMapGeneration;
        // Abort stale requests as well as ignoring their results. Clear first
        // because abort() can deliver finished synchronously.
        const auto previous = m_localMapReply;
        m_localMapReply.clear();
        if (previous) previous->abort();
    }

    Q_INVOKABLE void requestLocalMapStyle(bool night, bool buildings3d = false)
    {
        ++m_styleGeneration; // invalidate any in-flight online style response
        cancelLocalMapStyle();
        const int generation = m_localMapGeneration;
        const QString density = m_settings->mapLabels();
        const QStringList disabled = m_settings->disabledMapPoiGroups();
        const bool emphasizeRoads = m_settings->localRoadEmphasis();
        QNetworkRequest request(LocalMapStyle::styleUrl(night));
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
        request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        LocalHttpTransport::configure(m_localMapNetwork);
        QNetworkReply *reply = m_localMapNetwork.get(request);
        m_localMapReply = reply;
        // Bound memory even when a response omits Content-Length.
        reply->setReadBufferSize(65536);
        const auto response = QSharedPointer<QByteArray>::create();
        auto consume = [reply, response]() {
            constexpr int maxBytes = 2 * 1024 * 1024;
            while (reply->bytesAvailable() > 0 && response->size() <= maxBytes) {
                const auto chunk = reply->read(qMin<qint64>(65536, maxBytes - response->size() + 1));
                if (chunk.isEmpty()) break;
                response->append(chunk);
            }
            if (response->size() > maxBytes && reply->isRunning())
                reply->abort();
        };
        connect(reply, &QNetworkReply::readyRead, reply, consume);
        QTimer::singleShot(8000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, generation, night, density, disabled, emphasizeRoads, buildings3d, response, consume]() {
            reply->deleteLater();
            if (generation != m_localMapGeneration)
                return;
            m_localMapReply.clear();
            if (m_settings->mapProvider() != "local")
                return;
            consume();
            const bool ok = reply->error() == QNetworkReply::NoError &&
                    response->size() <= 2 * 1024 * 1024 &&
                    reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
            emit localMapStyleReady(ok ? LocalMapStyle::normalize(*response, night, density, disabled, emphasizeRoads, buildings3d) : QString());
        });
    }

    // Called by MapView once the map is idle, when --dev-grab=<path> was passed.
    Q_INVOKABLE void grabAndQuit(QQuickWindow *window, const QString &path)
    {
        if (!window || path.isEmpty())
            return;
        QTimer::singleShot(11000, window, [window, path]() {
            const QImage img = window->grabWindow();
            img.save(path);
            qApp->quit();
        });
    }

signals:
    void style3dReady(const QString &json);
    void localMapStyleReady(const QString &json);
    void trafficOverlayProviderChanged();

private:
    QString trafficTileUrl(bool night) const
    {
        return m_trafficTiles.tileUrl(night);
    }

    QString build3dStyle(bool traffic, bool night, bool extrude) const
    {
        QJsonObject style = m_ofmStyle;
        QJsonArray layers = style.value(QStringLiteral("layers")).toArray();
        const QString density = m_settings->mapLabels();
        int firstExtrusion = layers.size();
        for (int i = 0; i < layers.size(); ++i) {
            QJsonObject layer = layers.at(i).toObject();
            if (layer.value(QStringLiteral("type")).toString() == QLatin1String("fill-extrusion")
                    && firstExtrusion == layers.size())
                firstExtrusion = i;
            const QString type = layer.value(QStringLiteral("type")).toString();
            const QString sourceLayer = layer.value(QStringLiteral("source-layer")).toString();
            QJsonObject layout = layer.value(QStringLiteral("layout")).toObject();
            if (type == QLatin1String("fill-extrusion") && !extrude)
                layout[QStringLiteral("visibility")] = QStringLiteral("none");
            if (type == QLatin1String("symbol") && sourceLayer == QLatin1String("transportation_name")
                    && density != QLatin1String("detailed")) {
                layout[QStringLiteral("symbol-spacing")] = density == QLatin1String("minimal") ? 1200 : 650;
                layout[QStringLiteral("text-allow-overlap")] = false;
                layout[QStringLiteral("icon-allow-overlap")] = false;
                layout[QStringLiteral("text-ignore-placement")] = false;
                layout[QStringLiteral("icon-ignore-placement")] = false;
                // A second source of repeated labels is the shield layer.
                // In minimal mode keep the road-name layer only.
                if (density == QLatin1String("minimal") && layout.contains(QStringLiteral("icon-image")))
                    layout[QStringLiteral("visibility")] = QStringLiteral("none");
            }
            if (density == QLatin1String("minimal") && type == QLatin1String("symbol")
                    && (sourceLayer == QLatin1String("poi") || sourceLayer == QLatin1String("housenumber")))
                layout[QStringLiteral("visibility")] = QStringLiteral("none");
            if (!layout.isEmpty()) layer[QStringLiteral("layout")] = layout;
            layers[i] = layer;
            // Texture patterns (pedestrian areas, wetlands) read as visual
            // noise on a moving map: use a plain tint instead.
            QJsonObject plain = layer.value(QStringLiteral("paint")).toObject();
            if (plain.contains(QStringLiteral("fill-pattern"))) {
                plain.remove(QStringLiteral("fill-pattern"));
                plain[QStringLiteral("fill-color")] = layer.value(QStringLiteral("id")).toString().contains(QLatin1String("wetland"))
                        ? QStringLiteral("hsl(130,25%,82%)") : QStringLiteral("hsl(40,6%,84%)");
                plain[QStringLiteral("fill-opacity")] = 0.6;
                layer[QStringLiteral("paint")] = plain;
                layers[i] = layer;
            }
            // Match the Pure Maps HERE Hybrid v1.3 palettes, translated
            // from HERE layer names to OpenMapTiles/Liberty layer classes.
            QJsonObject paint = layer.value(QStringLiteral("paint")).toObject();
            if (night) {
                for (auto it = paint.begin(); it != paint.end(); ++it)
                    if (it.key().endsWith(QLatin1String("color")))
                        it.value() = invertColors(it.value());
            }
            const QString id = layer.value(QStringLiteral("id")).toString().toLower();
            const QString name = id + QLatin1Char(' ') + sourceLayer;
            auto has = [&name](const char *word) { return name.contains(QLatin1String(word)); };
            auto colour = [&paint, night](const char *prop, const char *day, const char *dark) {
                paint[QLatin1String(prop)] = QString::fromLatin1(night ? dark : day);
            };
            if (type == QLatin1String("background")) {
                colour("background-color", "#F4F8FA", "#18232D");
            } else if (type == QLatin1String("fill") || type == QLatin1String("fill-extrusion")) {
                const char *prop = type == QLatin1String("fill-extrusion") ? "fill-extrusion-color" : "fill-color";
                if (sourceLayer == QLatin1String("building") || has("building")) {
                    colour(prop, "#ECF1F7", "#293741");
                } else if (sourceLayer == QLatin1String("water") || has("water") || has("ocean")) {
                    colour(prop, "#C7E2F4", "#183E5A");
                } else if (has("wood") || has("forest")) {
                    colour(prop, "#B9E6D8", "#28493E");
                } else if (has("park") || has("grass") || has("garden") || has("pitch") || has("green") || has("nature")) {
                    colour(prop, "#C8EEE4", "#28493E");
                } else if (has("hospital")) {
                    colour(prop, "#ECF1F7", "#503B4B");
                } else if (has("industrial")) {
                    colour(prop, "#ECF1F7", "#374049");
                } else if (has("cemetery")) {
                    colour(prop, "#C8EEE4", "#35483E");
                } else if (has("sand") || has("beach")) {
                    colour(prop, "#F4F8FA", "#535044");
                } else if (has("urban") || has("residential") || has("commercial") || has("aerodrome")) {
                    colour(prop, "#ECF1F7", "#293741");
                } else if (sourceLayer == QLatin1String("landcover") || sourceLayer == QLatin1String("landuse") || has("land")) {
                    colour(prop, "#F4F8FA", "#293741");
                }
            } else if (type == QLatin1String("line")) {
                if (sourceLayer == QLatin1String("waterway")) {
                    colour("line-color", "#C7E2F4", "#183E5A");
                } else if (sourceLayer == QLatin1String("transportation")
                           && !has("rail") && !has("ferry") && !has("path") && !has("track")
                           && !has("bridge_area") && !has("aeroway")) {
                    const bool casing = has("casing") || has("outline");
                    if (has("motorway"))
                        colour("line-color", casing ? "#879DBA" : "#9BAFCB", casing ? "#294D6A" : (has("link") ? "#4B99D3" : "#4D9CE3"));
                    else if (has("trunk"))
                        colour("line-color", casing ? "#97ADC8" : "#A9BDD4", casing ? "#53616C" : "#A8B2BC");
                    else if (has("primary"))
                        colour("line-color", casing ? "#ADBFDA" : "#C1D2E8", casing ? "#53616C" : "#A8B2BC");
                    else if (has("secondary") || has("tertiary"))
                        colour("line-color", casing ? "#C0D1E7" : "#D2E0F0", casing ? "#46535D" : (has("tertiary") ? "#A8A798" : "#89969F"));
                    else
                        colour("line-color", casing ? "#CAD9EA" : "#DCE7F3", casing ? "#46535D" : "#89969F");
                }
            } else if (night && type == QLatin1String("symbol") && layout.contains(QStringLiteral("text-field"))) {
                paint[QStringLiteral("text-color")] = QStringLiteral("#F2F2E9");
                paint[QStringLiteral("text-halo-color")] = QStringLiteral("#17222C");
                paint[QStringLiteral("text-halo-width")] = 1.4;
            }
            if (!paint.isEmpty()) layer[QStringLiteral("paint")] = paint;
            layers[i] = layer;
        }
        const QString trafficUrl = trafficTileUrl(night);
        if (traffic && !trafficUrl.isEmpty()) {
            QJsonObject src;
            src[QStringLiteral("type")] = QStringLiteral("raster");
            src[QStringLiteral("tiles")] = QJsonArray{trafficUrl};
            src[QStringLiteral("tileSize")] = 512;
            src[QStringLiteral("minzoom")] = 8;
            src[QStringLiteral("maxzoom")] = 14;
            QJsonObject sources = style.value(QStringLiteral("sources")).toObject();
            sources[QStringLiteral("provider-traffic")] = src;
            style[QStringLiteral("sources")] = sources;

            QJsonObject tl;
            tl[QStringLiteral("id")] = QStringLiteral("provider-traffic");
            tl[QStringLiteral("type")] = QStringLiteral("raster");
            tl[QStringLiteral("source")] = QStringLiteral("provider-traffic");
            QJsonArray out;
            for (int i = 0; i < layers.size(); ++i) {
                if (i == firstExtrusion)
                    out.append(tl);
                out.append(layers.at(i));
            }
            if (firstExtrusion == layers.size())
                out.append(tl);
            layers = out;
        }
        style[QStringLiteral("layers")] = layers;
        return QString::fromUtf8(QJsonDocument(style).toJson(QJsonDocument::Compact));
    }

    QNetworkAccessManager m_nam;
    QNetworkAccessManager m_localMapNetwork;
    QPointer<QNetworkReply> m_localMapReply;
    int m_localMapGeneration = 0;
    QJsonObject m_ofmStyle;
    int m_styleGeneration = 0;
    AppSettings *m_settings;
    bool m_fixtures;
    QString m_devScreen;
    bool m_devDark;
    bool m_devLight;
    qreal m_dp;
    TrafficTileManager m_trafficTiles;
};

#endif // APPTOOLS_H
