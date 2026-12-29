#include <sailfishapp.h>

#include <QCoreApplication>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QColor>
#include <QLocale>
#include <QTranslator>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickView>
#include <QScreen>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>

#include "AppSettings.h"
#include "AppTools.h"
#include "OfflineMapController.h"
#include "HereClient.h"
#include "HereUrls.h"
#include "Navigator.h"
#include "TrafficIncidents.h"
#include "RoadAlerts.h"
#include "SearchController.h"
#include "RoutePoiController.h"
#include "ChargingStations.h"
#include "ChargingDetour.h"
#include "SignPacks.h"
#include "TripPlanner.h"
#include "TransitBoardController.h"
#include "RailwayJourneyController.h"
#include "NavigationSpeech.h"


int main(int argc, char *argv[])
{
    QGuiApplication *app = SailfishApp::application(argc, argv);
    // Must match the [X-Sailjail] OrganizationName/ApplicationName in harbour-ahead.desktop:
    // Sailjail binds its persistent, writable per-app data directory based on those names, and
    // QSettings resolves its config path from these same names, so a mismatch here silently
    // sends every settings write into a throwaway sandbox view that never survives a restart.
    app->setApplicationName(QStringLiteral("Ahead"));
    app->setOrganizationName(QStringLiteral("io.github.revmikeg"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));

    bool fixtures = false;
    QString devScreen;
    QString devGrab;
    bool devDark = false;
    bool devLight = false;
    for (int i = 1; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == QLatin1String("--fixtures"))
            fixtures = true;
        else if (a.startsWith(QLatin1String("--dev-screen=")))
            devScreen = a.mid(13);
        else if (a.startsWith(QLatin1String("--dev-grab=")))
            devGrab = a.mid(11);
        else if (a == QLatin1String("--dev-dark"))
            devDark = true;
        else if (a == QLatin1String("--dev-light"))
            devLight = true;
    }

    // Register Fira Sans for navigation signage only; never set it globally.
    QFontDatabase::addApplicationFont(SailfishApp::pathTo(QStringLiteral("assets/fonts/FiraSans-Regular.ttf")).toLocalFile());
    QFontDatabase::addApplicationFont(SailfishApp::pathTo(QStringLiteral("assets/fonts/FiraSans-Medium.ttf")).toLocalFile());
    QFontDatabase::addApplicationFont(SailfishApp::pathTo(QStringLiteral("assets/fonts/FiraSans-SemiBold.ttf")).toLocalFile());
    // Keep specialist navigation icons; use the Sailfish system font for other text.
    QFontDatabase::addApplicationFont(SailfishApp::pathTo(QStringLiteral("assets/fonts/MaterialIconsRound-Regular.otf")).toLocalFile());

    AppSettings settings;
    QTranslator translator;
    const QString language = settings.lang().left(2);
    const QString translationDir = SailfishApp::pathTo(QStringLiteral("translations")).toLocalFile();
    if (language != QStringLiteral("en")) {
        if (translator.load(QStringLiteral("harbour-ahead_") + language, translationDir))
            app->installTranslator(&translator);
        else
            qWarning("Ahead: translation catalogue could not be loaded for %s", qPrintable(language));
    }
    QQuickView *view = SailfishApp::createView();
    HereClient client;
    client.setUsageSettings(&settings);
    if (fixtures)
        client.setFixtureDir(SailfishApp::pathTo(QStringLiteral("fixtures")).toLocalFile());
    TripPlanner planner(&settings, &client);
    TransitBoardController transitBoard;
    RailwayJourneyController railwayJourney;

    transitBoard.setPrivateTransitConfiguration(

        [&settings]() -> QUrl {

            if (!settings.privateTrafficConfigured()
                || settings.privateTrafficId().isEmpty()
                || settings.privateTrafficPassword().isEmpty())
                return {};

            const QUrl configured(
                settings.privateTrafficUrl());

            if (!OpenTransitClient::trustedPrivateOrigin(
                    configured))
                return {};

            return configured;
        },

        [&settings]() -> QPair<QString, QString> {

            const QUrl configured(
                settings.privateTrafficUrl());

            if (!settings.privateTrafficConfigured()
                || !OpenTransitClient::trustedPrivateOrigin(
                    configured))
                return {};

            return qMakePair(
                settings.privateTrafficId(),
                settings.privateTrafficPassword());
        });

    railwayJourney.setPrivateTransitConfiguration(

        [&settings]() -> QUrl {

            if (!settings.privateTrafficConfigured()
                || settings.privateTrafficId().isEmpty()
                || settings.privateTrafficPassword().isEmpty())
                return {};

            const QUrl configured(
                settings.privateTrafficUrl());

            if (!OpenTransitClient::trustedPrivateOrigin(
                    configured))
                return {};

            return configured;
        },

        [&settings]() -> QPair<QString, QString> {

            const QUrl configured(
                settings.privateTrafficUrl());

            if (!settings.privateTrafficConfigured()
                || !OpenTransitClient::trustedPrivateOrigin(
                    configured))
                return {};

            return qMakePair(
                settings.privateTrafficId(),
                settings.privateTrafficPassword());
        });

    SearchController search(&settings, &client);
    RoutePoiController routePois;
    ChargingStations charging;
    ChargingStations chargingMap;
    ChargingDetour chargingDetour(&settings, &client);
    TrafficIncidents incidents(&settings, &client);
    Navigator navigator(&settings, &client);
    navigator.setTrafficIncidents(&incidents);
    // Navigator owns incident cache invalidation and refresh on route replacement.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    SignPacks signPacks(dataDir + QStringLiteral("/signpacks"));
    if (fixtures)
        signPacks.setFixtureDir(SailfishApp::pathTo(QStringLiteral("fixtures")).toLocalFile());
    RoadAlerts roadAlerts(&settings, &signPacks);

    const qreal shortSide = qMin(view->screen()->size().width(), view->screen()->size().height());
    const qreal dp = shortSide / 360.0;
    AppTools tools(&settings, fixtures, devScreen, devDark, devLight, dp);

    OfflineMapController offlineMaps;
    NavigationSpeech speech;
    QQmlContext *ctx = view->rootContext();
    ctx->setContextProperty(QStringLiteral("NavigationSpeech"), &speech);
    ctx->setContextProperty(QStringLiteral("AppSettings"), &settings);
    ctx->setContextProperty(QStringLiteral("TripPlanner"), &planner);
    ctx->setContextProperty(QStringLiteral("TransitBoard"), &transitBoard);
    ctx->setContextProperty(QStringLiteral("RailwayJourney"), &railwayJourney);
    ctx->setContextProperty(QStringLiteral("SearchController"), &search);
    ctx->setContextProperty(QStringLiteral("RoutePois"), &routePois);
    ctx->setContextProperty(QStringLiteral("ChargingStations"), &charging);
    ctx->setContextProperty(QStringLiteral("ChargingMap"), &chargingMap);
    ctx->setContextProperty(QStringLiteral("ChargingDetour"), &chargingDetour);
    ctx->setContextProperty(QStringLiteral("Navigator"), &navigator);
    ctx->setContextProperty(QStringLiteral("TrafficIncidents"), &incidents);
    ctx->setContextProperty(QStringLiteral("AppTools"), &tools);
    ctx->setContextProperty(QStringLiteral("OfflineMaps"), &offlineMaps);
    ctx->setContextProperty(QStringLiteral("SignPacks"), &signPacks);
    ctx->setContextProperty(QStringLiteral("RoadAlerts"), &roadAlerts);
    ctx->setContextProperty(QStringLiteral("devGrabPath"), devGrab);

    view->engine()->addImportPath(SailfishApp::pathTo(QStringLiteral("qml")).toLocalFile());
    QObject::connect(view->engine(), &QQmlEngine::warnings, [](const QList<QQmlError> &warnings) {
        for (const QQmlError &e : warnings)
            qWarning("QML: %s", qPrintable(e.toString()));
    });
    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-ahead.qml")));
    if (view->status() == QQuickView::Error) {
        for (const QQmlError &e : view->errors())
            qWarning("QML load error: %s", qPrintable(e.toString()));
    }
    view->setTitle(QStringLiteral("Ahead"));
    view->show();

    if (!devGrab.isEmpty())
        tools.grabAndQuit(view, devGrab);

    return app->exec();
}

