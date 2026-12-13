QT += core gui widgets network charts

CONFIG += c++11
CONFIG -= app_bundle

TARGET = alpha_terminal
TEMPLATE = app

INCLUDEPATH += . hal pages

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    hal/sysinfo.cpp \
    hal/led.cpp \
    hal/backlight.cpp \
    hal/rtc.cpp \
    hal/keywatcher.cpp \
    hal/ap3216c.cpp \
    hal/icm20608.cpp \
    hal/sensorhub.cpp \
    hal/audioplayer.cpp \
    hal/sdcard.cpp \
    hal/usbaudio.cpp \
    hal/wifimanager.cpp \
    hal/statusserver.cpp \
    hal/hidkeyboard.cpp \
    pages/dashboardpage.cpp \
    pages/peripheralpage.cpp \
    pages/sensorpage.cpp \
    pages/mediapage.cpp \
    pages/networkpage.cpp \
    pages/keyboardpage.cpp \
    pages/weatherpage.cpp

HEADERS += \
    mainwindow.h \
    hal/sysinfo.h \
    hal/led.h \
    hal/backlight.h \
    hal/rtc.h \
    hal/keywatcher.h \
    hal/ap3216c.h \
    hal/icm20608.h \
    hal/sensorhub.h \
    hal/audioplayer.h \
    hal/sdcard.h \
    hal/usbaudio.h \
    hal/wifimanager.h \
    hal/statusserver.h \
    hal/hidkeyboard.h \
    pages/dashboardpage.h \
    pages/peripheralpage.h \
    pages/sensorpage.h \
    pages/mediapage.h \
    pages/networkpage.h \
    pages/keyboardpage.h \
    pages/weatherpage.h
