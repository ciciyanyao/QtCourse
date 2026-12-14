# 服务器端非 main 部分：给 chatdemo 复用
SOURCES += \
    $$PWD/chatserver.cpp \
    $$PWD/clientsession.cpp \
    $$PWD/sessionmailbox.cpp \
    $$PWD/sessionregistry.cpp \
    $$PWD/serverwindow.cpp

HEADERS += \
    $$PWD/chatserver.h \
    $$PWD/clientsession.h \
    $$PWD/sessionmailbox.h \
    $$PWD/sessionregistry.h \
    $$PWD/serverwindow.h
