TARGET = tst_valhalla
TEMPLATE = app
CONFIG += console c++14 testcase
CONFIG -= app_bundle
QT += testlib network positioning
QT -= gui
INCLUDEPATH += ../../src
SOURCES += tst_valhalla.cpp \
    ../../src/HereUrls.cpp \
    ../../src/ItineraryParser.cpp \
    ../../src/FlexiblePolyline.cpp \
    ../../src/NavGeo.cpp
HEADERS += ../../src/HereUrls.h \
    ../../src/LocalRouteTransport.h \
    ../../src/LocalHttpTransport.h \
    ../../src/LocalMapStyle.h \
    ../../src/LocalPlaceSearch.h \
    ../../src/ItineraryParser.h \
    ../../src/FlexiblePolyline.h \
    ../../src/RouteProgress.h \
    ../../src/NavGeo.h
