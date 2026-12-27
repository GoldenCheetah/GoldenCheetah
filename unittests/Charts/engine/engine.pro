# SPDX-License-Identifier: GPL-2.0-or-later
#
# The chart engine on its own, without GoldenCheetah: a window to try it in, its
# tests and its timings. Not part of the unit test build. Build it anywhere:
#
#    qmake <repository>/unittests/Charts/engine/engine.pro && make
#
# See main.cpp for what it can do.

QT += widgets gui-private widgets-private svg testlib webenginewidgets multimedia multimediawidgets
CONFIG += c++20 release sdk_no_version_check
CONFIG -= app_bundle
TARGET = chart-engine

ENGINE = $$PWD/../../../src/ChartEngine
include($$PWD/../../../src/gcconfig.pri) # for the GSL
INCLUDEPATH += $${GSL_INCLUDES}
LIBS += $${GSL_LIBS}
INCLUDEPATH += $$ENGINE
HEADERS += $$files($$ENGINE/*.h) $$files($$ENGINE/rhi/*.h) offscreen.h ride.h specs.h tests.h times.h window.h
SOURCES += $$files($$ENGINE/*.cpp) $$files($$ENGINE/rhi/*.cpp) main.cpp
RESOURCES += $$ENGINE/rhi/shaders.qrc
