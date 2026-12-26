#ifndef PORTEACCUEIL_H
#define PORTEACCUEIL_H

// Scénario Arduino du module « Gestion des équipes » : PORTE D'ACCUEIL PAR CODE
//
//   ENTRÉE (Arduino -> Qt) : le participant tape son code personnel (6 chiffres) sur le clavier 4x4
//                            puis '#'  ->  K|123456
//   SORTIE (Qt -> Arduino) : Qt vérifie le code dans Oracle, le journalise, puis commande le moteur
//                            R|OK|PRENOM NOM   porte ouverte 5 secondes
//                            R|KO              porte fermée
//
// Programme de la carte (clavier + moteur) : arduino/porte_moteur/porte_moteur.ino
// Le code est la colonne PARTICIPANT.CODE_ACCES ; tables JOURNAL_PORTE et ACCUEIL_EQUIPE (voir PORTE_CODES_ACCES.sql).
// Les tables EQUIPE et COMPETITION ne sont pas modifiées.

#include <QByteArray>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include "arduino.h"

class PorteAccueil : public QObject
{
    Q_OBJECT

public:
    struct Resultat {
        bool autorise = false;        // la porte doit s'ouvrir
        bool moteurEnvoye = false;    // la commande est partie vers l'Arduino
        int idParticipant = 0;
        QString code;
        QString participant;
        QString equipe;
        QString message;
    };

    explicit PorteAccueil(QObject *parent = nullptr);

    bool connecter();                              // à rappeler tant que la carte n'est pas connectée
    void deconnecter();                            // libère le port série
    bool estConnecte() const { return m_arduino.estConnecte(); }
    QString etat() const;

    // Vérifie un code dans Oracle, l'écrit dans JOURNAL_PORTE, puis envoie R|OK|... ou R|KO au moteur.
    // Appelée automatiquement quand le clavier envoie K|code, ou à la main (champ de test).
    Resultat traiterCode(const QString &code);

    // Crée la colonne PARTICIPANT.CODE_ACCES et les tables nécessaires si elles n'existent pas encore.
    static void assurerTables();
    // Donne un code unique à 6 chiffres à chaque participant qui n'en a pas. Retourne le nombre créé.
    static int genererCodesManquants();
    // [heure, participant, équipe, résultat] : les dernières entrées de la porte.
    static QList<QStringList> dernieresEntrees(int max = 15);
    // [participant, équipe, code] : les codes de tous les participants.
    static QList<QStringList> listerCodes();

signals:
    void codeTraite(const PorteAccueil::Resultat &resultat);
    void saisieClavier(const QString &chiffres); // chiffres tapés en ce moment sur le clavier
    void ligneRecue(const QString &ligne);      // toute ligne reçue de la carte (diagnostic)

private slots:
    void lireSerie();

private:
    bool envoyer(const QString &ligne);
    Arduino m_arduino;
    QByteArray m_tampon;
    QElapsedTimer m_depuisConnexion;   // l'Uno redémarre quand le port s'ouvre (~2 s)
    bool m_ecoute = false;
};

#endif // PORTEACCUEIL_H
