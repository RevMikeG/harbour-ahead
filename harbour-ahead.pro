# Ahead navigation for Sailfish OS.

TARGET = harbour-ahead

CONFIG += sailfishapp c++14

# Private traffic integration is explicitly opt-in at build time.
contains(CONFIG, ahead_public) {
    CONFIG -= ahead_personal
    DEFINES -= AHEAD_PERSONAL_BUILD
}

contains(CONFIG, ahead_personal) {
    DEFINES += AHEAD_PERSONAL_BUILD
    message("Ahead build profile: PERSONAL")
} else {
    message("Ahead build profile: PUBLIC")
}
QT += network positioning multimedia concurrent

VERSION = 0.9.5

SOURCES += \
    src/TrafficTileManager.cpp \
    src/TrafficIncidents.cpp \
    src/main.cpp \
    src/AppTools.cpp \
    src/AppSettings.cpp \
    src/HereClient.cpp \
    src/HereUrls.cpp \
    src/FlexiblePolyline.cpp \
    src/ItineraryParser.cpp \
    src/TripPlanner.cpp \
    src/SearchController.cpp \
    src/NavGeo.cpp \
    src/Navigator.cpp \
    src/NavigatorTransit.cpp \
    src/RoadAlerts.cpp \
    src/SignPacks.cpp \
    src/SpeedLimitStore.cpp \
    src/VoiceClips.cpp \
    src/NavigationSpeech.cpp

HEADERS += \
    src/TrafficTileManager.h \
    src/TrafficIncidents.h \
    src/AppVersion.h \
    src/AppTools.h \
    src/AppSettings.h \
    src/HereClient.h \
    src/HereUrls.h \
    src/FlexiblePolyline.h \
    src/ItineraryParser.h \
    src/TripPlanner.h \
    src/SearchController.h \
    src/NavGeo.h \
    src/Navigator.h \
    src/RoadAlerts.h \
    src/SignPacks.h \
    src/SpeedLimitStore.h \
    src/VoiceClips.h \
    src/NavigationSpeech.h

DISTFILES += \
    qml/harbour-ahead.qml \
    qml/AppRoot.qml \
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
