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
    pages/dashboardpage.cpp \
    pages/peripheralpage.cpp \
    pages/placeholderpage.cpp

HEADERS += \
    mainwindow.h \
    hal/sysinfo.h \
    hal/led.h \
    hal/backlight.h \
    hal/rtc.h \
    hal/keywatcher.h \
    pages/dashboardpage.h \
    pages/peripheralpage.h \
    pages/placeholderpage.h
