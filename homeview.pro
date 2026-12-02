QT += core gui network qml quick quickcontrols2 websockets

CONFIG += c++17 release
TARGET = homeview
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/cli.h \
    src/client.h \
    src/config.h \
    src/entity.h \
    src/homes.h \
    src/layout.h \
    src/registry.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/cli.cpp \
    src/client.cpp \
    src/config.cpp \
    src/entity.cpp \
    src/homes.cpp \
    src/layout.cpp \
    src/registry.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
