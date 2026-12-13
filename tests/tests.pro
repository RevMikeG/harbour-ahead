# Plain Qt unit test project (no sailfishapp dependency), run via `%check` in the
# RPM spec and locally with `qmake tests/tests.pro && make check`.
TARGET = tst_driver
TEMPLATE = app
CONFIG += console c++14 testcase

CONFIG -= app_bundle
QT += testlib network positioning
QT -= gui

INCLUDEPATH += ../src
DEFINES += FIXTURE_DIR=\\\":/fixtures\\\"
RESOURCES += fixtures.qrc

SOURCES += \
    ../src/ChargingDetour.cpp \
    ../src/ChargingStations.cpp \
    ../src/TrafficIncidents.cpp \
    tst_driver.cpp \
    ../src/FlexiblePolyline.cpp \
    ../src/HereUrls.cpp \
    ../src/ItineraryParser.cpp \
    ../src/NavGeo.cpp \
    ../src/Navigator.cpp \
    ../src/NavigatorTransit.cpp \
    ../src/AppSettings.cpp \
    ../src/HereClient.cpp \
    ../src/TransitousClient.cpp \
    ../src/TripPlanner.cpp \
    ../src/RoadAlerts.cpp \
    ../src/SignPacks.cpp \
    ../src/SpeedLimitStore.cpp

HEADERS += \
    ../src/ChargingDetour.h \
    ../src/ChargingStations.h \
    ../src/TrafficIncidents.h \
    ../src/FlexiblePolyline.h \
    ../src/HereUrls.h \
    ../src/ItineraryParser.h \
    ../src/NavGeo.h \
    ../src/Navigator.h \
    ../src/AppSettings.h \
    ../src/HereClient.h \
    ../src/TransitousClient.h \
    ../src/TripPlanner.h \
    ../src/RoadAlerts.h \
    ../src/SignPacks.h \
    ../src/SpeedLimitStore.h
