QT += core testlib
QT -= gui

CONFIG += console testcase c++11
CONFIG -= app_bundle

TEMPLATE = app
TARGET = tst_opentransit

INCLUDEPATH += ../../src

SOURCES += tst_opentransit.cpp \
           ../../src/OpenTransitParser.cpp

HEADERS += ../../src/OpenTransitParser.h

QT += network

SOURCES += ../../src/OpenTransitClient.cpp
HEADERS += ../../src/OpenTransitClient.h
