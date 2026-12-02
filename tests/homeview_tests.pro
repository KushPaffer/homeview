QT += core gui network websockets testlib
CONFIG += c++17 testcase
TARGET = homeview_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/config.h ../src/entity.h ../src/homes.h ../src/layout.h ../src/registry.h ../src/translator.h
SOURCES += homeview_tests.cpp ../src/config.cpp ../src/entity.cpp ../src/homes.cpp ../src/layout.cpp ../src/registry.cpp ../src/translator.cpp
