QT += core gui widgets multimedia sql network

# Arduino : le module Qt Serial Port est facultatif (sans lui la borne reste « non connectée »)
qtHaveModule(serialport) {
    QT += serialport
} else {
    DEFINES += SANS_SERIALPORT
    message("Qt Serial Port absent : borne Arduino desactivee")
}

# fichiers sources en UTF-8 (accents, emojis)
msvc: QMAKE_CXXFLAGS += /utf-8

CONFIG += c++17
CONFIG += console
TARGET = Hackathon

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    participant.cpp \
    participantalerte.cpp \
    sonneriecompetitions.cpp \
    participantfx.cpp \
    participantqr.cpp \
    participantmail.cpp \
    smtpclient.cpp \
    arduino.cpp \
    client.cpp \
    connection.cpp

HEADERS += \
    mainwindow.h \
    participant.h \
    participantalerte.h \
    sonneriecompetitions.h \
    participantfx.h \
    participantqr.h \
    participantmail.h \
    smtpclient.h \
    arduino.h \
    client.h \
    connection.h

FORMS += \
    mainwindow.ui

RESOURCES += \
    resources.qrc

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
