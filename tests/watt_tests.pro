QT += core gui quick quickcontrols2 testlib dbus concurrent
CONFIG += c++17 testcase
TARGET = watt_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/appusage.h ../src/backend.h ../src/battery.h ../src/chargelimit.h ../src/sysmonitor.h ../src/theme.h ../src/translator.h
SOURCES += watt_tests.cpp ../src/backend.cpp ../src/appusage.cpp ../src/battery.cpp ../src/chargelimit.cpp ../src/sysmonitor.cpp ../src/theme.cpp ../src/translator.cpp
RESOURCES += ../src/resources.qrc
