QT += testlib core

TARGET = testScriptQueue
CONFIG += console
CONFIG -= app_bundle

TEMPLATE = app

include(../../unittests.pri)

INCLUDEPATH += ../../../src/Charts
SOURCES += testScriptQueue.cpp ../../../src/Charts/ScriptQueue.cpp
HEADERS += ../../../src/Charts/ScriptQueue.h
