QT += testlib network core

HEADERS += ../../../src/Cloud/OAuthPKCE.h

SOURCES += testOAuthState.cpp \
           ../../../src/Cloud/OAuthPKCE.cpp

include(../../unittests.pri)

INCLUDEPATH += $$GC_SRC_DIR/Cloud/
