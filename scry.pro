QT += core gui qml quick quickcontrols2 dbus

CONFIG += c++17 release
TARGET = scry
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/discovery.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/discovery.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
