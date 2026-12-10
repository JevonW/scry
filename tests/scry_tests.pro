QT += core gui qml quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = scry_tests
TEMPLATE = app

INCLUDEPATH += ../src
DEFINES += SCRY_SOURCE_DIR=\\\"$$PWD/..\\\"

HEADERS += ../src/backend.h ../src/discovery.h ../src/theme.h ../src/translator.h
SOURCES += scry_tests.cpp ../src/backend.cpp ../src/discovery.cpp ../src/theme.cpp ../src/translator.cpp
RESOURCES += ../src/resources.qrc
