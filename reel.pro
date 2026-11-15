QT += core gui network qml quick quickcontrols2 multimedia

CONFIG += c++17 release
TARGET = reel
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/config.h \
    src/plex.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/config.cpp \
    src/plex.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
