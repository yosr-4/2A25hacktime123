// =====================================================================
//  HackTime : fenêtre principale du projet intégré (une seule classe
//  d'interface, un seul fichier hacktime.ui).
//  stackedHackTime (stackedWidget principal) :
//    0 pageLogin         : connexion
//    1 pageCompetitions  : Gestion des compétitions
//    2 pageEquipes       : Gestion des équipes
//    3 pageParticipants  : Gestion des participants
//    4 pageAteliers      : Gestion des ateliers
//    5 pageEmployes      : Gestion des employés
//  Chaque étudiant écrit UNIQUEMENT dans la zone de son module.
// =====================================================================
#ifndef HACKTIME_H
#define HACKTIME_H

#include <QMainWindow>
#include <QDialog>
#include <QPointer>
#include <QMap>
#include <QPixmap>
#include <QStringList>
#include <QVector>
#include "competition.h"
#include "arduino.h"
#include "employe.h"

#include <QList>
#include <QMap>

class QLabel;
class QMenu;
class QTimer;
class QSystemTrayIcon;
class QPushButton;
class QTableWidget;
class QComboBox;
class QTimeEdit;
class QLineEdit;
class QVBoxLayout;
class StatsWidget;

// Module Employés : compétition proche (rappel « aujourd'hui / demain / dans 2 jours »)
struct RappelCompetitionEmp
{
    CompetitionGeree competition;
    int jours;       // 0, 1 ou 2 jours avant le début
    QString role;    // « responsable », « jury » ou « administration »
};

class QPainter;
class QPropertyAnimation;

QT_BEGIN_NAMESPACE
namespace Ui { class HackTime; }
QT_END_NAMESPACE

class HackTime : public QMainWindow
{
    Q_OBJECT

public:
    HackTime(QWidget *parent = nullptr);
    ~HackTime();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private slots:

    // =================================================================
    // === SLOTS GÉNÉRAUX (NAVIGATION ENTRE PAGES) =====================
    // =================================================================
    void allerLogin();
    void allerCompetitions();
    void allerEquipes();
    void allerParticipants();
    void allerAteliers();
    void allerEmployes();

    // =================================================================
    // === MODULE COMPETITION ==========================================
    // =================================================================

    // 💡 Étudiant responsable du module Compétition travaille ici uniquement

    void on_BLoginCompet_clicked();               // « Se connecter »
    void on_btnSaveComp_clicked();                    // Ajouter / Modifier
    void on_btnClearComp_clicked();                   // vider le formulaire
    void on_btnDetailsComp_clicked();                 // détails de la compétition sélectionnée

    // =================================================================
    // === MODULE EQUIPE ===============================================
    // =================================================================

    // 💡 Étudiant responsable du module Équipe écrit ici

    // =================================================================
    // === MODULE PARTICIPANT ==========================================
    // =================================================================

    // 💡 Étudiant responsable du module Participant écrit ici

    // =================================================================
    // === MODULE ATELIER ==============================================
    // =================================================================

    // 💡 Étudiant responsable du module Atelier écrit ici

    // =================================================================
    // === MODULE EMPLOYE ==============================================
    // =================================================================

    // 💡 Étudiant responsable du module Employé écrit ici

    // Employés (CRUD)
    void enregistrerEmploye();
    void effacerFormulaireEmp();
    void modifierEmploye(int id);
    void supprimerEmploye(int id);
    void selectionnerEmploye(int id);

    // Liste
    void rafraichirListeEmp();
    void changerPageEmp(int decalage);
    void trierParColonneEmp(int colonne);
    void exporterPdfEmp();
    void exporterExcelEmp();

    // Charge et répartition des compétitions
    void corrigerAlertesEmp();
    void toutRepartirEmp();
    void changerResponsableEmp(int idCompetition, int idEmploye);

    void ajouterEmployesDemo();

    // Mot de passe oublié (page de connexion) et notifications
    void motDePasseOublieEmp();
    void verifierNotificationsEmp();
    void afficherHistoriqueEmp();

private:
    // ----- accès : chaque compte n'ouvre que sa gestion (colonne ACCES de EMPLOYE)
    void limiterAcces(const QString &module);
    bool accesAutorise(const QString &module);
    QString accesModule = "TOUT";

    // ----- initialisation de chaque module (une méthode par module)
    void initCompetition();
    void initEquipe();
    void initParticipant();
    void initAtelier();
    void initEmploye();

    Ui::HackTime *ui;
    QObject *moduleParticipants = nullptr;   // module Participants (participantui.h)

    // =================================================================
    // === MODULE COMPETITION (méthodes et données) ====================
    // =================================================================
    bool filtreEvenementsComp(QObject *obj, QEvent *ev);
    // login
    void preparerLoginComp();
    void afficherLoginComp();
    void seConnecterComp();
    void deconnexionComp();
    bool peutModifierComp() const;
    bool peutSupprimerComp() const;
    // CRUD
    void afficherComp();
    void remplirTableauComp();
    void chargerFormulaireComp(int id);
    void supprimerComp(int id);
    Competition lireFormulaireComp() const;
    // métiers : recherche, filtres, tri, calendrier, export PDF, export Excel
    void appliquerFiltresComp();
    void remplirAnneesComp();
    void reinitialiserFiltresComp();
    void ouvrirCalendrierComp();
    void exporterPdfComp();
    void exporterExcelComp();
    void afficherFichierComp(const QString &titre, const QString &chemin);
    void dessinerAfficheComp(QPainter &p, const Competition &c);   // affiche A4 d'une compétition
    void ouvrirStatistiquesComp();                      // onglet « Statistiques »
    void remplirOngletStatsComp();
    // affichage
    void preparerFenetreComp();
    void afficherDetailsComp();
    void mettreAJourStatistiquesComp();
    void dessinerCourbesComp(QWidget *zone);
    void construirePagesComp(int nbPages);
    QWidget *creerBadgeComp(const QString &statut);
    QWidget *creerActionsComp(int id);
    int indexDeComp(int id) const;
    void chargerInfosComp();
    void enregistrerInfosComp();

    QString roleComp;
    QVector<Competition> listeComp, filtreeComp;
    QMap<int, QStringList> infosComp;        // ID -> {salle, jury, description, sponsors}
    int idSelectionneComp = 0;
    int idEnModificationComp = 0;
    int pageComp = 0;
    QStringList moisComp;
    QVector<double> equipesParMoisComp, participantsParMoisComp;
    QPixmap fondLogin, fondLoginAjuste;
    QPropertyAnimation *clignotementLoginComp = nullptr;
    // scénario Arduino (borne : nom de la compétition en cours + planning de chaque jour, toutes les 5 s)
    void remplirJurysComp(const QVariant &choisi);   // liste déroulante des jurys (employés Jury)
    void initArduinoComp();
    void envoyerArduinoComp();                 // (re)démarre l'affichage de la borne
    void ecranSuivantArduinoComp();            // jour suivant (appelé toutes les 5 secondes)
    void ecrireLcdComp(const QString &ligne1, const QString &ligne2);
    Arduino arduinoComp;
    bool m_reprendreBorne = false;   // port prêté à la porte d'accueil (module Équipes)
    QTimer *minuterieArduinoComp = nullptr;    // change l'écran toutes les 5 secondes
    int indexArduinoComp = 0;                  // compétition affichée (parmi celles en cours)
    int jourArduinoComp = 0;                   // étape du planning affichée sur la borne
    QPointer<QWidget> zoneCourbesStatsComp;  // zone du graphique dans l'onglet Statistiques

    // MÉTIER : onglet « Planning » : programme de chaque jour de chaque compétition (table PLANNING)
    //   activité 2 h, pause café, activité 2 h, déjeuner, activité 2 h, pause café, activité 3 h
    void preparerPlanningComp();
    void remplirChoixPlanningComp();            // liste des compétitions
    void remplirJoursPlanningComp();            // liste des jours de la compétition choisie
    void afficherPlanningComp();                // frise du jour (lue dans Oracle) + formulaire
    void remplirFormulaireJourComp(const QVector<EtapePlanning> &etapes);
    QVector<EtapePlanning> journeeFormulaireComp() const;   // les 7 étapes calculées du formulaire
    void majHeuresJourComp();                   // recalcule les heures affichées
    void enregistrerJourneeComp();              // enregistre le jour (remplace ses étapes)
    void effacerJourneeComp();                  // supprime le planning du jour
    void exporterPlanningPdfComp();             // affiche PDF du planning : tous les jours, une page par jour
    int idPlanningComp() const;
    int nbJoursPlanningComp() const;
    QWidget *ongletPlanningComp = nullptr;
    QComboBox *planCompetitionComp = nullptr, *planJourComp = nullptr;
    QTimeEdit *planDebutJourComp = nullptr, *planFinSaisieComp = nullptr;   // début et fin de la journée
    QComboBox *planActComp[4] = {};                                   // les 4 activités du jour
    QLabel *planSalleInfoComp = nullptr;      // salle de la compétition (choisie dans la liste)
    QString sallePlanningComp() const;        // salle de la compétition choisie dans l'onglet
    QComboBox *planDureePauseComp[3] = {};                            // durée des 3 pauses
    QLabel *planHeureActComp[4] = {}, *planHeurePauseComp[3] = {};
    QLabel *planFinJourComp = nullptr, *planResumeComp = nullptr;
    QVBoxLayout *planListeComp = nullptr;
    QPushButton *planEnregistrerComp = nullptr, *planEffacerComp = nullptr;
    QVector<EtapePlanning> planEtapesComp;      // étapes du jour affiché

    // ----- MODULE EMPLOYE
    void preparerBarreHauteEmp();
    void preparerOngletListeEmp();
    void preparerOngletStatistiquesEmp();
    void preparerOngletChargeEmp();
    void preparerOngletAffectationEmp();
    void preparerCarteDetailsEmp();
    void preparerCarteFormulaireEmp();
    void rafraichirToutEmp();
    void rafraichirIndicateursEmp();
    void rafraichirStatistiquesEmp();
    void rafraichirChargeEmp();
    void rafraichirAffectationEmp();
    void rafraichirDetailsEmp();
    void remplirFormulaireEmp(const Employe *e);
    void messageEmp(const QString &texte, bool erreur = false);
    void signalerNouvellesAlertesEmp(const QList<int> &avant);
    void afficherRapportEmp(const QList<LigneRapport> &rapport);
    QList<Employe> listeFiltreeEmp() const;
    QMap<int, int> chargeParEmploye() const;
    QList<int> idsEnAlerte() const;
    QString categorieCharge(const Employe &e) const;
    const Employe *employeParId(int id) const;
    void notifierEmp(const QString &action, const QString &message);   // enregistre dans NOTIFICATION
    QString auteurEmp() const;                                        // login du compte connecté
    QWidget *panneauNotificationsEmp(const QList<Alerte> &alertes, int nonLues);   // contenu de la cloche
    QString descriptionFiltresEmp() const;                            // filtres rappelés dans les exports
    void preparerNotificationsWindowsEmp();                           // icône dans la barre des tâches
    void notificationWindowsEmp(const QString &titre, const QString &message, bool alerte = false);
    void afficherFenetreEmp();                                        // ramène HackTime au premier plan
    // compétitions qui commencent dans 0, 1 ou 2 jours et qui concernent le compte connecté
    QList<RappelCompetitionEmp> competitionsProchesEmp() const;
    void verifierRappelsEmp();                                        // rappels Windows (une fois par jour)
    void affecterNouvellesCompetitionsEmp();                          // compétitions créées dans le module Compétitions
    // scénario Arduino : pointeuse à badge RFID (RC522), onglet « Charge de travail »
    void preparerPointageEmp();
    void connecterPointeuseEmp(bool silencieux);
    void lirePointeuseEmp();                                          // lignes reçues de l'Arduino
    void traiterBadgeEmp(const QString &badge);                       // début / fin de service
    void armerAssociationBadgeEmp();                                  // le prochain badge ira à l'employé choisi
    void retirerBadgeEmp();                                           // l'employé choisi n'a plus de badge
    void rafraichirPointageEmp();

    Employe Etmp;                              // objet utilisé pour appeler supprimer()
    QList<Employe> m_employes;                  // employés lus dans la base
    QList<CompetitionGeree> m_competitionsEmp;  // compétitions et leurs responsables (GERER)
    QList<LigneRapport> m_rapportEmp;           // compte rendu de la dernière répartition
    bool m_rapportVisibleEmp = false;
    int m_selectionEmp = 0;                     // employé affiché dans « Détails »
    int m_editionEmp = 0;                       // employé en cours de modification (0 = ajout)
    int m_pageEmp = 0;
    Employe::Tri m_triEmp = Employe::ParId;
    bool m_croissantEmp = true;
    bool m_statsParChargeEmp = false;
    QString m_utilisateurEmp = "Administrateur";
    QString m_loginSuggereEmp;                  // login proposé à partir de l'e-mail
    QMenu *m_menuAlertesEmp = nullptr;          // alertes de la cloche
    QLabel *m_toastEmp = nullptr;               // message temporaire en bas de la page
    QTimer *m_toastTimerEmp = nullptr;
    StatsWidget *m_statsEmp = nullptr;          // graphique de l'onglet Statistiques
    QTimer *m_timerNotifEmp = nullptr;          // vérifie les nouvelles notifications
    int m_dernierIdNotifEmp = 0;                // dernière notification déjà signalée
    QSystemTrayIcon *m_trayEmp = nullptr;       // notifications Windows (zone de notification)
    bool m_notifsWindowsEmp = true;             // réglage « Notifications Windows » (QSettings)
    int m_dernierIdCompEmp = 0;                 // plus grand ID_COMPETITION déjà réparti
    QByteArray m_tamponPointeuseEmp;            // octets reçus, découpés en lignes
    bool m_etatLecteurDemandeEmp = false;       // « ? » déjà envoyé sur cette connexion
    int m_associationEmp = 0;                   // employé qui recevra le prochain badge (0 = pointage normal)
    QTimer *m_timerPointeuseEmp = nullptr;      // reconnexion de la carte + durées mises à jour
    QLabel *m_etatPointeuseEmp = nullptr;
    QLabel *m_dernierPassageEmp = nullptr;
    QPushButton *m_boutonPointeuseEmp = nullptr;
    QPushButton *m_boutonAssocierEmp = nullptr;
    QPushButton *m_boutonRetirerBadgeEmp = nullptr;
    QComboBox *m_choixBadgeEmp = nullptr;       // employé qui recevra le prochain badge
    QTableWidget *m_tablePointageEmp = nullptr;
};

#endif // HACKTIME_H
