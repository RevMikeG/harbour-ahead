QT += core network testlib
QT -= gui

CONFIG += console testcase c++14
CONFIG -= app_bundle

TARGET = tst_darwinlive

INCLUDEPATH += ../../src

SOURCES += \
    tst_darwinlive.cpp \
    ../../src/OpenTransitParser.cpp \
    ../../src/OpenTransitClient.cpp

HEADERS += \
    ../../src/OpenTransitParser.h \
    ../../src/OpenTransitClient.h


SOURCES += ../../src/RailwayJourneyController.cpp
HEADERS += ../../src/RailwayJourneyController.h

SOURCES += ../../src/RailwayJourneyCache.cpp
HEADERS += ../../src/RailwayJourneyCache.h
