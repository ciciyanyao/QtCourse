QT += core gui widgets network
CONFIG += c++17
TEMPLATE = app
TARGET = ChatDemo
DESTDIR = $$PWD/../bin
INCLUDEPATH += $$PWD $$PWD/../chatserver $$PWD/../chatclient

include(../common/common.pri)
include(../chatserver/serverwindow.pri)
include(../chatclient/chatwindow.pri)
SOURCES += $$PWD/main.cpp $$PWD/demo.cpp
HEADERS += $$PWD/demo.h

RESOURCES += $$PWD/../assets/assets.qrc
