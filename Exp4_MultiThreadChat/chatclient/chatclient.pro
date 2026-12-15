QT += core gui widgets network
CONFIG += c++17
TEMPLATE = app
TARGET = ChatClient
DESTDIR = $$PWD/../bin
INCLUDEPATH += $$PWD

include(../common/common.pri)
include(chatclient.pri)

RESOURCES += $$PWD/../assets/assets.qrc
