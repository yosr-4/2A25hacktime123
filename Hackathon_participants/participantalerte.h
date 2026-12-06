#ifndef PARTICIPANTALERTE_H
#define PARTICIPANTALERTE_H

// Demi-scénario Arduino du module Participants : « Alerte sonore d'engagement » (OUTPUT).
// Qt -> Arduino uniquement : l'application lit Oracle, décide d'un niveau d'alerte, et le BUZZER
// joue le son correspondant. L'Arduino n'envoie rien à l'application.
// Programme de la carte : arduino/alerte_sonore/alerte_sonore.ino
//
//   N : nouveau participant ajouté         -> 1 bip court
//   V : participant passé « Validé »       -> mélodie montante (3 notes)
//   O : tous les participants sont engagés -> 2 notes douces
//   W : des participants « À surveiller »  -> 2 bips moyens
//   R : des participants « À risque »      -> alarme : 3 bips longs graves

#include <QObject>
#include <QByteArray>
#include <QString>
#include "arduino.h"
#include "participant.h"

enum class NiveauAlerte { Nouveau, Valide, Normal, Surveiller, Risque };

class AlerteSonore : public QObject
{
    Q_OBJECT

public:
    explicit AlerteSonore(QObject *parent = nullptr);

    bool connecter();                           // à rappeler tant que la carte n'est pas connectée
    bool estConnecte() const { return m_arduino.estConnecte(); }
    QString etat() const { return m_etat; }     // texte pour l'interface
    void jouer(NiveauAlerte a);                       // envoie le code de l'alerte au buzzer
    static NiveauAlerte niveauDuBilan(const BilanEngagement &b);
    static QString libelle(NiveauAlerte a);
    void envoyer(char code);                          // lettre libre (scénario « Sonnerie des compétitions »)
    QByteArray dernierEnvoi() const { return m_dernierEnvoi; }

private:
    Arduino m_arduino;
    QByteArray m_dernierEnvoi;
    QString m_etat = "Buzzer non connecté";
};

#endif // PARTICIPANTALERTE_H
