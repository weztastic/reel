QT += core gui network quick quickcontrols2 testlib
CONFIG += c++17 testcase
TARGET = reel_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/config.h ../src/plex.h ../src/theme.h ../src/translator.h
SOURCES += reel_tests.cpp ../src/backend.cpp ../src/config.cpp ../src/plex.cpp ../src/theme.cpp ../src/translator.cpp
