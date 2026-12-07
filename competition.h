// =====================================================================
//  Classe Competition : l'entité gérée par le module « Gestion des compétitions ».
//  Elle correspond à la table COMPETITION de la base Oracle :
//    Competition (id_competition, nom, theme, date_debut, date_fin,
//                 nb_max_membres, statut, mode)
//    Gerer       (#id_employe, #id_competition)   <- association n,n
//    Planning    (id_planning, #id_competition, jour, heure_debut, heure_fin,
//                 activite, salle)                 <- scénario Arduino (borne)
//  « mode » est un mot réservé d'Oracle : la colonne s'appelle MODE_COMP.
// =====================================================================
#ifndef COMPETITION_H
#define COMPETITION_H

#include <QDate>
#include <QSqlQueryModel>
#include <QString>
#include <QStringList>
#include <QList>
#include <QPair>
#include <QVector>

// le planning d'un jour de la compétition (une ligne de la table PLANNING)
struct EtapePlanning
{
    int jour = 1;              // 1 = premier jour de la compétition
    QString heureDebut;        // "09:00"
    QString heureFin;          // "17:00"
    QString activite;          // "CODING", "PITCH"...
    QString salle;             // "B1", "AMPHI 3"...
};

class Competition
{
public:
    Competition();
    Competition(const QString &nom, const QString &theme, const QDate &dateDebut,
                const QDate &dateFin, int nbMaxMembres, const QString &statut,
                const QString &mode);

    // ----- getters
    int getId() const { return id; }
    QString getNom() const { return nom; }
    QString getTheme() const { return theme; }
    QDate getDateDebut() const { return dateDebut; }
    QDate getDateFin() const { return dateFin; }
    int getNbMaxMembres() const { return nbMaxMembres; }
    QString getStatut() const { return statut; }   // « Planifiée », « En cours », « Terminée »
    QString getMode() const { return mode; }       // « Présentiel », « En ligne », « Hybride »
    int getIdJury() const { return idJury; }       // ID_JURY (employé de rôle JURY), 0 = aucun
    QString getNomJury() const { return nomJury; } // « Prénom Nom » du jury (lu avec lister())

    // ----- setters
    void setId(int v) { id = v; }
    void setNom(const QString &v) { nom = v; }
    void setTheme(const QString &v) { theme = v; }
    void setDateDebut(const QDate &v) { dateDebut = v; }
    void setDateFin(const QDate &v) { dateFin = v; }
    void setNbMaxMembres(int v) { nbMaxMembres = v; }
    void setStatut(const QString &v) { statut = v; }
    void setMode(const QString &v) { mode = v; }
    void setIdJury(int v) { idJury = v; }
    void setNomJury(const QString &v) { nomJury = v; }

    // ----- contrôle de saisie : message d'erreur, ou chaîne vide si tout est valide
    QString verifier() const;

    // ----- CRUD
    bool ajouter();                          // INSERT (COMPETITION + GERER)
    QSqlQueryModel *afficher();              // SELECT, pour un QTableView
    bool modifier();                         // UPDATE selon l'ID
    static bool supprimer(int id);           // DELETE
    static bool changerStatut(int id, const QString &statut);   // UPDATE du statut (scénario Arduino)
    static bool nomExiste(const QString &nom, int idExclu = 0);   // nom déjà utilisé ?
    static QVector<Competition> lister();    // SELECT, pour remplir le tableau de l'interface
    static QList<QPair<int, QString>> listerJurys();
    // Planning (scénario Arduino) : SELECT du planning de chaque jour, trié par jour
    static QVector<EtapePlanning> planning(int idCompetition);
    // planning type créé pour une nouvelle compétition (un jour = une activité, une salle, des horaires)
    static void creerPlanningParDefaut(int idCompetition, const QDate &debut, const QDate &fin);   // employés JURY : {ID_EMPLOYE, « Prénom Nom »}
    static QString derniereErreur();
    // connexion : gestion autorisée pour LOGIN + MDP (table EMPLOYE), sinon vide
    // TOUT, COMPETITIONS, EQUIPES, PARTICIPANTS, ATELIERS ou EMPLOYES
    static QString accesConnexion(const QString &login, const QString &mdp);         // message Oracle de la dernière erreur

private:
    int id = 0;
    int idJury = 0;          // colonne ID_JURY (clé étrangère vers EMPLOYE)
    QString nomJury;
    QString nom, theme;
    QDate dateDebut, dateFin;
    int nbMaxMembres = 5;
    QString statut, mode;
};

#endif // COMPETITION_H
