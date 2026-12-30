# Ahead navigation for Sailfish OS.

TARGET = harbour-ahead

CONFIG += sailfishapp c++14

# One standard build; traffic access is configured at runtime.
QT += network positioning multimedia concurrent

VERSION = 1.3.0

SOURCES += \
    src/OfflineMapController.cpp \
    src/TrafficTileManager.cpp \
    src/TrafficIncidents.cpp \
    src/main.cpp \
    src/AppSettings.cpp \
    src/HereClient.cpp \
    src/HereUrls.cpp \
    src/FlexiblePolyline.cpp \
    src/ItineraryParser.cpp \
    src/TransitBoardController.cpp \
    src/TransitousClient.cpp \
    src/TripPlanner.cpp \
    src/SearchController.cpp \
    src/RoutePoiController.cpp \
    src/ChargingStations.cpp \
    src/ChargingDetour.cpp \
    src/NavGeo.cpp \
    src/Navigator.cpp \
    src/NavigatorTransit.cpp \
    src/RoadAlerts.cpp \
    src/SignPacks.cpp \
    src/SpeedLimitStore.cpp \
    src/NavigationSpeech.cpp

HEADERS += \
    src/OfflineMapController.h \
    src/OfflineMapStatus.h \
    src/TrafficTileManager.h \
    src/TrafficIncidents.h \
    src/AppVersion.h \
    src/AppTools.h \
    src/LocalMapStyle.h \
    src/LocalMapPoi.h \
    src/LocalPoiGroups.h \
    src/AppSettings.h \
    src/HereClient.h \
    src/LocalRouteTransport.h \
    src/LocalHttpTransport.h \
    src/HereUrls.h \
    src/FlexiblePolyline.h \
    src/ItineraryParser.h \
    src/TransitBoardController.h \
    src/TransitousClient.h \
    src/TripPlanner.h \
    src/SearchController.h \
    src/RoutePoiController.h \
    src/RoutePoiSearch.h \
    src/LocalPlaceSearch.h \
    src/ChargingStations.h \
    src/ChargingDetour.h \
    src/NavGeo.h \
    src/RouteProgress.h \
    src/Navigator.h \
    src/RoadAlerts.h \
    src/SignPacks.h \
    src/SpeedLimitStore.h \
    src/NavigationSpeech.h

DISTFILES += \
    qml/harbour-ahead.qml \
    qml/AppRoot.qml \
    qml/map/SearchResultGroups.js \
    qml/theme/Icons.js \
    qml/theme/Fmt.js \
    rpm/harbour-ahead.spec \
    harbour-ahead.desktop

# PicoTTS is bundled from a pinned upstream revision and linked in-process.
# A checkout without the import remains buildable, without speech.
PICO_DIR = $$PWD/third_party/picotts/lib
exists($$PICO_DIR/picoapi.h) {
    DEFINES += AHEAD_BUNDLED_PICO
    INCLUDEPATH += $$PICO_DIR
    SOURCES += $$files($$PICO_DIR/*.c)
    HEADERS += $$files($$PICO_DIR/*.h)
    LIBS += -lm
}

assets.files = assets
assets.path = /usr/share/$${TARGET}
INSTALLS += assets

fixtures.files = fixtures
fixtures.path = /usr/share/$${TARGET}
INSTALLS += fixtures

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

CONFIG += sailfishapp_i18n
TRANSLATIONS += translations/harbour-ahead.ts \
    translations/harbour-ahead_de.ts \
    translations/harbour-ahead_fr.ts \
    translations/harbour-ahead_es.ts \
    translations/harbour-ahead_it.ts

# Ahead Open Transit integration
SOURCES += src/OpenTransitParser.cpp
HEADERS += src/OpenTransitParser.h

SOURCES += src/OpenTransitClient.cpp
HEADERS += src/OpenTransitClient.h


# Development-only railway replay
contains(CONFIG, ahead_transit_replay) {
    DEFINES += AHEAD_TRANSIT_REPLAY
}


SOURCES += src/RailwayJourneyController.cpp
HEADERS += src/RailwayJourneyController.h

SOURCES += src/RailwayJourneyCache.cpp
HEADERS += src/RailwayJourneyCache.h
