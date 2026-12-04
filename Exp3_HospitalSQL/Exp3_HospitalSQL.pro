QT += core gui widgets sql
CONFIG += c++17 console
TEMPLATE = app
TARGET = Exp3_HospitalSQL
DESTDIR = $$PWD/bin
INCLUDEPATH += $$PWD

SOURCES += \
  main.cpp \
  dbhelper.cpp \
  userdao.cpp \
  delegates.cpp \
  loginpage.cpp \
  patientpage.cpp \
  mainwindow.cpp \
  shots.cpp

HEADERS += \
  constants.h \
  dbhelper.h \
  userdao.h \
  delegates.h \
  loginpage.h \
  patientpage.h \
  mainwindow.h \
  shots.h
