QT += core network positioning testlib
QT -= gui

CONFIG += console testcase c++14
CONFIG -= app_bundle

TEMPLATE = app
TARGET = tst_transitcontroller

INCLUDEPATH += ../../src

SOURCES += \
    tst_transitcontroller.cpp \
    ../../src/TransitBoardController.cpp \
    ../../src/TransitousClient.cpp \
    ../../src/ItineraryParser.cpp \
    ../../src/OpenTransitClient.cpp \
    ../../src/OpenTransitParser.cpp \
    ../../src/FlexiblePolyline.cpp

HEADERS += \
    ../../src/TransitBoardController.h \
    ../../src/TransitousClient.h \
    ../../src/ItineraryParser.h \
    ../../src/OpenTransitClient.h \
    ../../src/OpenTransitParser.h \
    ../../src/FlexiblePolyline.h

SOURCES += ../../src/NavGeo.cpp
HEADERS += ../../src/NavGeo.h
