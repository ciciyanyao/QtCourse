QT += core gui widgets network
CONFIG += c++17
TEMPLATE = app
TARGET = ChatServer
DESTDIR = $$PWD/../bin
INCLUDEPATH += $$PWD

include(../common/common.pri)
include(chatserver.pri)

RESOURCES += $$PWD/../assets/assets.qrc
