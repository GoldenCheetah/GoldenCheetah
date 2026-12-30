QT += testlib widgets xml sql network concurrent multimedia multimediawidgets svg bluetooth core5compat webenginecore webenginewidgets qml quick

TARGET = testPDModel
CONFIG += console
CONFIG -= app_bundle

SOURCES = testPDModel.cpp
GC_OBJS = PDModel \
          moc_PDModel \
          LTMTrend \
          lmcurve \
          lmmin

include(../../unittests.pri)
INCLUDEPATH += $$GC_SRC_DIR/Core $$GC_SRC_DIR/Metrics $$GC_SRC_DIR/FileIO $$GC_SRC_DIR/Gui $$GC_SRC_DIR/Charts $$GC_SRC_DIR/Train
