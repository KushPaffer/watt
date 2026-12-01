QT += core gui qml quick quickcontrols2 dbus concurrent

CONFIG += c++17 release
TARGET = watt
TEMPLATE = app

HEADERS += \
    src/appusage.h \
    src/backend.h \
    src/battery.h \
    src/chargelimit.h \
    src/cli.h \
    src/sysmonitor.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/appusage.cpp \
    src/backend.cpp \
    src/battery.cpp \
    src/chargelimit.cpp \
    src/cli.cpp \
    src/sysmonitor.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
