# SPDX-License-Identifier: GPL-2.0-or-later
#
# A prototype of the Overview, to try ways of placing tiles and how they look. It is apart
# from GoldenCheetah, and not part of the unit test build. Build it anywhere:
#
#    qmake <repository>/unittests/Charts/layout/layout.pro && make
#
# See main.cpp for what it can do.

QT += widgets svg gui-private widgets-private testlib
CONFIG += c++20 release sdk_no_version_check
CONFIG -= app_bundle
TARGET = overview-prototype

ENGINE = $$PWD/../../../src/ChartEngine
include($$PWD/../../../src/gcconfig.pri) # for the GSL
INCLUDEPATH += $${GSL_INCLUDES}
LIBS += $${GSL_LIBS}
INCLUDEPATH += $$ENGINE $$PWD/../engine $$PWD/../../../src/Gui
DEFINES += SHIPPED=\\\"$$PWD/../../../src/Resources/charts/\\\"
HEADERS += $$files($$ENGINE/*.h) $$files($$ENGINE/rhi/*.h) $$PWD/../../../src/Gui/TileGrid.h placing.h contents.h page.h checks.h
SOURCES += $$files($$ENGINE/*.cpp) $$files($$ENGINE/rhi/*.cpp) $$PWD/../../../src/Gui/TileGrid.cpp main.cpp
RESOURCES += $$ENGINE/rhi/shaders.qrc
