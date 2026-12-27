#ifndef POINTAGE_H
#define POINTAGE_H

#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>

// Module Employés : pointage par badge RFID (scénario Arduino).
//  EMPLOYE.BADGE : UID du badge associé à l'employé (un badge = un employé)
//  POINTAGE (ID_POINTAGE, #ID_EMPLOYE, DEBUT, FIN) : une ligne par service ;
//  FIN vide = l'employé est en service.
//  1er passage du badge : début du service ; 2e passage : fin du service.
class Pointage
{
public:
    int id = 0;
    int idEmploye = 0;
    QString employe;        // « Prénom Nom »
    QString badge;
    QDateTime debut;
    QDateTime fin;          // invalide tant que le service n'est pas terminé

    bool enCours() const { return !fin.isValid(); }
    qint64 secondes() const;          // durée (jusqu'à maintenant si en cours)
    QString duree() const;            // « 2 h 05 min »

    // résultat d'un passage de badge
    struct Resultat {
        bool ok = false;
        bool debutService = false;    // true : début ; false : fin
        int idEmploye = 0;
        QString employe;
        QDateTime debut, fin;
        QString erreur;
    };
    static Resultat scanner(const QString &badge);

    // Crée la colonne EMPLOYE.BADGE et la table POINTAGE si elles manquent (comme
    // Participant::assurerSchema) : un badge associé est toujours enregistré dans Oracle
    // et reste valable au prochain lancement, même sans avoir exécuté tout_relier_oracle.sql.
    static bool assurerSchema(QString *erreur = nullptr);
    static int nombreBadges();                                // badges enregistrés dans la base

    static QString normaliser(const QString &badge);          // « 0a 1b » -> « 0A:1B »
    static int employeDuBadge(const QString &badge);          // 0 = badge inconnu
    static QString badgeDe(int idEmploye);
    static QMap<int, QString> badges();                       // ID_EMPLOYE -> badge
    // associe le badge à l'employé (le badge est retiré à l'employé qui l'avait) ;
    // validé par COMMIT puis relu dans Oracle : true = le badge est bien enregistré
    static bool associer(int idEmploye, const QString &badge, QString *erreur = nullptr);
    static bool retirerBadge(int idEmploye, QString *erreur = nullptr);
    // termine le service en cours de l'employé (badge retiré : il ne pourrait plus pointer)
    static int terminerService(int idEmploye);

    static QList<Pointage> derniers(int nombre = 50);        // services en cours d'abord
    static QMap<int, QDateTime> enService();                  // ID_EMPLOYE -> début du service en cours
    static qint64 secondesAujourdhui(int idEmploye);          // temps de service du jour
};

#endif // POINTAGE_H
