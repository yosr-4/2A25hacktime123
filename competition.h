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

// une étape du planning détaillé d'une compétition (une ligne de la table PLANNING)
// ex. jour 1, 09:00-09:30, OUVERTURE, AMPHI 1, type CEREMONIE, animée par ...
struct EtapePlanning
{
    int id = 0;                // ID_PLANNING (0 = pas encore enregistrée)
    int jour = 1;              // 1 = premier jour de la compétition
    QString heureDebut;        // "09:00"
    QString heureFin;          // "09:30"
    QString activite;          // "OUVERTURE", "WORK", "PAUSE CAFE"...
    QString salle;             // "B1", "AMPHI 3"...
    QString type = "TRAVAIL";  // TRAVAIL, ATELIER, FORMATION, PAUSE, REPAS, CEREMONIE
    QString animateur;         // facultatif : qui anime (formation, workshop...)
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
    QString getSalle() const { return salle; }     // salle de la compétition (colonne SALLE)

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
    void setSalle(const QString &v) { salle = v; }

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
    static bool preparerTableCompetition();  // ajoute la colonne SALLE si elle manque (une fois)
    // Planning détaillé (onglet « Planning » + borne Arduino) : CRUD de la table PLANNING
    static QVector<EtapePlanning> planning(int idCompetition);          // SELECT trié par jour et heure
    static QString verifierEtape(int idCompetition, const EtapePlanning &e, int nbJours);
    static bool ajouterEtape(int idCompetition, const EtapePlanning &e); // INSERT
    static bool modifierEtape(const EtapePlanning &e);                   // UPDATE
    static bool supprimerEtape(int idEtape);                             // DELETE
    // journée en 7 étapes entre l'heure de début et l'heure de fin choisies :
    // activité 1, pause café, activité 2, déjeuner, activité 3, pause café, activité 4.
    // Le temps restant après les pauses est partagé entre les 4 activités (2-2-2-3).
    static QVector<EtapePlanning> construireJournee(int jour, const QString &debut, const QString &fin,
                                                    const QStringList &activites, const QStringList &salles,
                                                    const QList<int> &dureesPauses);
    static bool preparerTablePlanning();   // ajoute les colonnes manquantes de PLANNING (une fois)
    static QVector<EtapePlanning> modeleJournee(int jour, int nbJours, const QString &salle);
    static QString typeSelonActivite(const QString &activite);          // WORKSHOP -> ATELIER...
    static QStringList typesEtape();                                     // les 6 types d'activité
    // planning type créé pour une nouvelle compétition (un jour = une activité, une salle, des horaires)
    static void creerPlanningParDefaut(int idCompetition, const QDate &debut, const QDate &fin,
                                       const QString &salle);
    static bool changerSallePlanning(int idCompetition, const QString &salle);   // UPDATE des activités
    static QString derniereErreur();
    // connexion : gestion autorisée pour LOGIN + MDP (table EMPLOYE), sinon vide
    // TOUT, COMPETITIONS, EQUIPES, PARTICIPANTS, ATELIERS ou EMPLOYES
    static QString accesConnexion(const QString &login, const QString &mdp);         // message Oracle de la dernière erreur

private:
    QString salle;           // salle où se déroule la compétition (vide si en ligne)
    int id = 0;
    int idJury = 0;          // colonne ID_JURY (clé étrangère vers EMPLOYE)
    QString nomJury;
    QString nom, theme;
    QDate dateDebut, dateFin;
    int nbMaxMembres = 5;
    QString statut, mode;
};

#endif // COMPETITION_H
