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
    pages/dashboardpage.cpp \
    pages/placeholderpage.cpp

HEADERS += \
    mainwindow.h \
    hal/sysinfo.h \
    pages/dashboardpage.h \
    pages/placeholderpage.h
