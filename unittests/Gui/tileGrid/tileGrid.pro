QT += testlib core

TARGET = testTileGrid
CONFIG += console
CONFIG -= app_bundle

TEMPLATE = app

include(../../unittests.pri)

INCLUDEPATH += ../../../src/Gui
SOURCES += testTileGrid.cpp ../../../src/Gui/TileGrid.cpp
HEADERS += ../../../src/Gui/TileGrid.h
