QT += core gui widgets sql printsupport network

# Module Employés : export Excel .xlsx (fichiers XML compressés avec QZipWriter)
QT += core-private

# Module Employés : smtp.ini (envoi du code « mot de passe oublié ») est cherché dans ce dossier
DEFINES += DOSSIER_PROJET=\\\"$$PWD\\\"

# Borne Arduino : nécessite le module Qt Serial Port.
# S'il n'est pas installé, l'application compile quand même (sans la borne).
qtHaveModule(serialport) {
    QT += serialport
} else {
    DEFINES += SANS_SERIALPORT
    message("Module Qt Serial Port absent : borne Arduino desactivee")
}

CONFIG += c++17

TARGET = HackTime
TEMPLATE = app

# fichiers sources en UTF-8 (accents, emojis)
msvc: QMAKE_CXXFLAGS += /utf-8

SOURCES += \
    arduino.cpp \
    assistantia.cpp \
    atelierassistant.cpp \
    atelierdata.cpp \
    atelierui.cpp \
    competition.cpp \
    connection.cpp \
    employe.cpp \
    equipes.cpp \
    hacktime.cpp \
    main.cpp \
    motdepasseoublie.cpp \
    notification.cpp \
    participant.cpp \
    participantalerte.cpp \
    participantfx.cpp \
    participantmail.cpp \
    participantqr.cpp \
    smtpclient.cpp \
    sonneriecompetitions.cpp \
    participantui.cpp \
    pointage.cpp \
    porteaccueil.cpp \
    rapportemploye.cpp \
    smtp.cpp \
    statsemploye.cpp \
    verificationemail.cpp

HEADERS += \
    arduino.h \
    assistantia.h \
    atelierapercu.h \
    atelierassistant.h \
    atelierdata.h \
    atelierui.h \
    atelierxlsx.h \
    competition.h \
    connection.h \
    employe.h \
    equipes.h \
    hacktime.h \
    motdepasseoublie.h \
    notification.h \
    participant.h \
    participantalerte.h \
    participantfx.h \
    participantmail.h \
    participantqr.h \
    smtpclient.h \
    sonneriecompetitions.h \
    participantui.h \
    pointage.h \
    porteaccueil.h \
    rapportemploye.h \
    smtp.h \
    statsemploye.h \
    verificationemail.h

FORMS += \
    hacktime.ui

RESOURCES += \
    employes.qrc \
    ressources.qrc
