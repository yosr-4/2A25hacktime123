#include "competition.h"

#include <QDebug>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QVariant>

static QString lastError;

// exécute la requête ; en cas d'échec, garde le message d'Oracle
static bool executer(QSqlQuery &query, const char *action)
{
    if (query.exec()) return true;
    lastError = query.lastError().text();
    qDebug() << action << "impossible :" << lastError;
    return false;
}

// libellé affiché <-> code enregistré dans la base (contraintes CHECK sans accents)
static QString modeVersCode(const QString &m)
{
    if (m == "En ligne") return "EN_LIGNE";
    if (m == "Hybride") return "HYBRIDE";
    return "PRESENTIEL";
}
static QString codeVersMode(const QString &c)
{
    if (c == "EN_LIGNE") return "En ligne";
    if (c == "HYBRIDE") return "Hybride";
    return "Présentiel";
}
static QString statutVersCode(const QString &s)
{
    if (s == "En cours") return "EN_COURS";
    if (s == "Terminée") return "TERMINEE";
    return "PLANIFIEE";
}
static QString codeVersStatut(const QString &c)
{
    if (c == "EN_COURS") return "En cours";
    if (c == "TERMINEE") return "Terminée";
    return "Planifiée";
}

// ID_JURY : NULL dans Oracle quand aucun jury n'est choisi
static QVariant valeurJury(int idJury)
{
    return idJury > 0 ? QVariant(idJury) : QVariant(QMetaType::fromType<int>());
}

QString Competition::derniereErreur() { return lastError; }

// ------------------------------------------------------------- constructeurs
Competition::Competition() {}

Competition::Competition(const QString &nom, const QString &theme, const QDate &dateDebut,
                         const QDate &dateFin, int nbMaxMembres, const QString &statut,
                         const QString &mode)
    : nom(nom), theme(theme), dateDebut(dateDebut), dateFin(dateFin),
      nbMaxMembres(nbMaxMembres), statut(statut), mode(mode)
{
}

// ------------------------------------------------------------- contrôle de saisie
QString Competition::verifier() const
{
    if (nom.trimmed().isEmpty()) return "Le nom de la compétition est obligatoire.";
    if (nom.length() > 100) return "Le nom ne doit pas dépasser 100 caractères.";
    // lettres seulement (accents acceptés), avec espaces, tirets et apostrophes entre les mots
    static const QRegularExpression lettres("^[\\p{L}]+([ '\\-][\\p{L}]+)*$");
    if (!lettres.match(nom.simplified()).hasMatch())
        return "Le nom doit contenir uniquement des lettres (pas de chiffres ni de symboles).";
    if (nomExiste(nom, id)) return "Une compétition porte déjà ce nom. Choisissez un autre nom.";
    if (theme.trimmed().isEmpty()) return "Le thème est obligatoire.";
    if (!dateDebut.isValid() || !dateFin.isValid()) return "Les dates sont obligatoires.";
    if (dateFin < dateDebut) return "La date de fin doit être après la date de début.";
    if (nbMaxMembres < 1 || nbMaxMembres > 50) return "Le nombre maximum doit être entre 1 et 50.";
    return QString();
}

// ------------------------------------------------------------- CRUD
bool Competition::ajouter()
{
    // Nouvel ID = plus grand ID + 1, calculé ici.
    // (On ne dépend pas de la séquence : si elle est en retard sur les données,
    //  Oracle donnerait un ID déjà utilisé -> erreur ORA-00001.)
    QSqlQuery max("SELECT NVL(MAX(ID_COMPETITION), 0) + 1 FROM COMPETITION");
    if (!max.next()) {
        lastError = max.lastError().text();
        return false;
    }
    id = max.value(0).toInt();

    QSqlQuery query;
    query.prepare("INSERT INTO COMPETITION (ID_COMPETITION, NOM, THEME, DATE_DEBUT, DATE_FIN, "
                  "NB_MAX_MEMBRES, STATUT, MODE_COMP, ID_JURY, SALLE) "
                  "VALUES (:id, :nom, :theme, :debut, :fin, :max, :statut, :mode, :jury, :salle)");
    query.bindValue(":jury", valeurJury(idJury));
    query.bindValue(":salle", salle.simplified().toUpper());
    query.bindValue(":id", id);
    query.bindValue(":nom", nom.simplified());
    query.bindValue(":theme", theme);
    query.bindValue(":debut", dateDebut);
    query.bindValue(":fin", dateFin);
    query.bindValue(":max", nbMaxMembres);
    query.bindValue(":statut", statutVersCode(statut));
    query.bindValue(":mode", modeVersCode(mode));
    if (!executer(query, "Ajout")) return false;

    // association « gerer » : la compétition est gérée par l'administrateur (premier employé)
    // (rien n'est ajouté si la table EMPLOYE est vide)
    QSqlQuery gerer;
    gerer.prepare("INSERT INTO GERER (ID_EMPLOYE, ID_COMPETITION) "
                  "SELECT MIN(ID_EMPLOYE), :id FROM EMPLOYE HAVING MIN(ID_EMPLOYE) IS NOT NULL");
    gerer.bindValue(":id", id);
    const bool ok = executer(gerer, "Ajout dans GERER");

    // scénario Arduino : la nouvelle compétition reçoit un planning type dans la table PLANNING
    creerPlanningParDefaut(id, dateDebut, dateFin, salle.simplified().toUpper());
    return ok;
}

QSqlQueryModel *Competition::afficher()
{
    auto *model = new QSqlQueryModel();
    model->setQuery("SELECT ID_COMPETITION, NOM, THEME, DATE_DEBUT, DATE_FIN, NB_MAX_MEMBRES, "
                    "STATUT, MODE_COMP FROM COMPETITION ORDER BY ID_COMPETITION");
    const QStringList titres = {"ID", "Nom", "Thème", "Début", "Fin", "Membres max", "Statut", "Mode"};
    for (int i = 0; i < titres.size(); ++i)
        model->setHeaderData(i, Qt::Horizontal, titres.at(i));
    return model;
}

bool Competition::modifier()
{
    QSqlQuery query;
    query.prepare("UPDATE COMPETITION SET NOM = :nom, THEME = :theme, DATE_DEBUT = :debut, "
                  "DATE_FIN = :fin, NB_MAX_MEMBRES = :max, STATUT = :statut, MODE_COMP = :mode, "
                  "ID_JURY = :jury, SALLE = :salle WHERE ID_COMPETITION = :id");
    query.bindValue(":jury", valeurJury(idJury));
    query.bindValue(":salle", salle.simplified().toUpper());
    query.bindValue(":nom", nom.trimmed());
    query.bindValue(":theme", theme);
    query.bindValue(":debut", dateDebut);
    query.bindValue(":fin", dateFin);
    query.bindValue(":max", nbMaxMembres);
    query.bindValue(":statut", statutVersCode(statut));
    query.bindValue(":mode", modeVersCode(mode));
    query.bindValue(":id", id);
    return executer(query, "Modification");
}

// les lignes liées de GERER, ATELIER et EQUIPE sont supprimées par ON DELETE CASCADE
bool Competition::supprimer(int id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM COMPETITION WHERE ID_COMPETITION = :id");
    query.bindValue(":id", id);
    return executer(query, "Suppression");
}

// nom unique : même nom sans tenir compte des majuscules ni des espaces en trop.
// idExclu = la compétition en cours de modification (elle peut garder son nom).
bool Competition::nomExiste(const QString &nom, int idExclu)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM COMPETITION "
                  "WHERE UPPER(TRIM(NOM)) = UPPER(:nom) AND ID_COMPETITION <> :id");
    query.bindValue(":nom", nom.simplified());
    query.bindValue(":id", idExclu);
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

QVector<Competition> Competition::lister()
{
    QVector<Competition> out;
    static bool tablePrete = false;   // une fois : colonne SALLE dans COMPETITION
    if (!tablePrete) tablePrete = preparerTableCompetition();
    QSqlQuery query;
    // LEFT JOIN : le nom du jury vient de la table EMPLOYE (une compétition peut ne pas avoir de jury)
    query.prepare("SELECT C.ID_COMPETITION, C.NOM, C.THEME, C.DATE_DEBUT, C.DATE_FIN, C.NB_MAX_MEMBRES, "
                  "C.STATUT, C.MODE_COMP, C.ID_JURY, E.PRENOM || ' ' || E.NOM, C.SALLE "
                  "FROM COMPETITION C LEFT JOIN EMPLOYE E ON E.ID_EMPLOYE = C.ID_JURY "
                  "ORDER BY C.ID_COMPETITION");
    if (!executer(query, "Lecture")) return out;
    while (query.next()) {
        Competition c;
        c.id = query.value(0).toInt();
        c.nom = query.value(1).toString();
        c.theme = query.value(2).toString();
        c.dateDebut = query.value(3).toDate();
        c.dateFin = query.value(4).toDate();
        c.nbMaxMembres = query.value(5).toInt();
        c.statut = codeVersStatut(query.value(6).toString());
        c.mode = codeVersMode(query.value(7).toString());
        c.idJury = query.value(8).toInt();                  // NULL -> 0
        c.nomJury = query.value(9).toString().trimmed();
        c.salle = query.value(10).toString().trimmed();
        out.append(c);
    }
    return out;
}

// la salle de la compétition est une colonne de COMPETITION (le planning l'utilise pour chaque jour)
bool Competition::preparerTableCompetition()
{
    QSqlQuery q;
    if (!q.exec("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'COMPETITION' AND COLUMN_NAME = 'SALLE'")
        || !q.next())
        return false;
    if (q.value(0).toInt() > 0) return true;
    if (q.exec("ALTER TABLE COMPETITION ADD (SALLE VARCHAR2(30))")) return true;
    lastError = q.lastError().text();
    qDebug() << "Ajout de la colonne SALLE impossible :" << lastError;
    return false;
}

// Jurys = employés dont le rôle est JURY dans la table EMPLOYE (module Employés)
QList<QPair<int, QString>> Competition::listerJurys()
{
    QList<QPair<int, QString>> jurys;
    QSqlQuery query;
    // employés du module Employés dont le rôle est Jury (majuscules/espaces tolérés)
    query.prepare("SELECT ID_EMPLOYE, PRENOM, NOM FROM EMPLOYE "
                  "WHERE UPPER(TRIM(ROLE)) = 'JURY' ORDER BY NOM, PRENOM");
    if (!executer(query, "Lecture des jurys")) return jurys;
    while (query.next())
        jurys.append({query.value(0).toInt(),
                      query.value(1).toString().trimmed() + " " + query.value(2).toString().trimmed()});
    return jurys;
}

// Connexion à l'application : on cherche l'employé dans la table EMPLOYE (LOGIN + MDP).
// La colonne ACCES dit quelle gestion il peut ouvrir. Si elle est vide :
// ADMINISTRATEUR -> TOUT, autre rôle -> EMPLOYES. Renvoie une chaîne vide si le compte est inconnu.
QString Competition::accesConnexion(const QString &login, const QString &mdp)
{
    QSqlQuery query;
    query.prepare("SELECT NVL(ACCES, CASE ROLE WHEN 'ADMINISTRATEUR' THEN 'TOUT' ELSE 'EMPLOYES' END) "
                  "FROM EMPLOYE WHERE LOGIN = :login AND MDP = :mdp");
    query.bindValue(":login", login);
    query.bindValue(":mdp", mdp);
    if (!query.exec()) {
        // colonne ACCES pas encore créée (script comptes_connexion.sql non exécuté) : accès selon le rôle
        query.prepare("SELECT CASE ROLE WHEN 'ADMINISTRATEUR' THEN 'TOUT' ELSE 'EMPLOYES' END "
                      "FROM EMPLOYE WHERE LOGIN = :login AND MDP = :mdp");
        query.bindValue(":login", login);
        query.bindValue(":mdp", mdp);
        if (!executer(query, "Connexion")) return QString();
    }
    if (!query.next()) return QString();
    return query.value(0).toString().trimmed().toUpper();
}

// Scénario Arduino : le bouton STATUT de la borne fait avancer le statut dans Oracle
bool Competition::changerStatut(int id, const QString &statut)
{
    QSqlQuery query;
    query.prepare("UPDATE COMPETITION SET STATUT = :statut WHERE ID_COMPETITION = :id");
    query.bindValue(":statut", statutVersCode(statut));
    query.bindValue(":id", id);
    return executer(query, "Changement de statut");
}

// ---------------------------------------------------------------------
// PLANNING (scénario Arduino : borne qui affiche le planning de chaque compétition)
// ---------------------------------------------------------------------

// ---------------------------------------------------------------------
// PLANNING DÉTAILLÉ (onglet « Planning » de la page Compétitions + borne Arduino)
// Table PLANNING : ID_PLANNING, ID_COMPETITION, JOUR, HEURE_DEBUT, HEURE_FIN,
//                  ACTIVITE, SALLE, TYPE_ACTIVITE, ANIMATEUR (script planning_detaille.sql)
// ---------------------------------------------------------------------
QStringList Competition::typesEtape()
{
    return {"TRAVAIL", "ATELIER", "FORMATION", "PAUSE", "REPAS", "CEREMONIE"};
}

// SELECT : toutes les étapes, triées par jour puis par heure de début
QVector<EtapePlanning> Competition::planning(int idCompetition)
{
    QVector<EtapePlanning> etapes;
    QSqlQuery query;
    query.prepare("SELECT ID_PLANNING, JOUR, HEURE_DEBUT, HEURE_FIN, ACTIVITE, SALLE, "
                  "NVL(TYPE_ACTIVITE, 'TRAVAIL'), ANIMATEUR FROM PLANNING "
                  "WHERE ID_COMPETITION = :id ORDER BY JOUR, HEURE_DEBUT");
    query.bindValue(":id", idCompetition);
    bool detaille = query.exec();
    if (!detaille) {
        // script planning_detaille.sql pas encore exécuté : colonnes TYPE / ANIMATEUR absentes
        query.prepare("SELECT ID_PLANNING, JOUR, HEURE_DEBUT, HEURE_FIN, ACTIVITE, SALLE FROM PLANNING "
                      "WHERE ID_COMPETITION = :id ORDER BY JOUR, HEURE_DEBUT");
        query.bindValue(":id", idCompetition);
        if (!executer(query, "Lecture du planning")) return etapes;   // table absente : liste vide
    }
    while (query.next()) {
        EtapePlanning e;
        e.id = query.value(0).toInt();
        e.jour = query.value(1).toInt();
        e.heureDebut = query.value(2).toString().trimmed();
        e.heureFin = query.value(3).toString().trimmed();
        e.activite = query.value(4).toString().trimmed();
        e.salle = query.value(5).toString().trimmed();
        if (detaille) {
            e.type = query.value(6).toString().trimmed();
            e.animateur = query.value(7).toString().trimmed();
        }
        etapes.append(e);
    }
    return etapes;
}

// contrôles de saisie d'une étape ; renvoie le message d'erreur ou une chaîne vide
QString Competition::verifierEtape(int idCompetition, const EtapePlanning &e, int nbJours)
{
    const QTime debut = QTime::fromString(e.heureDebut, "HH:mm");
    const QTime fin = QTime::fromString(e.heureFin, "HH:mm");
    if (e.activite.trimmed().isEmpty()) return "L'activité est obligatoire.";
    if (e.activite.trimmed().size() > 30) return "L'activité ne doit pas dépasser 30 caractères.";
    if (e.salle.trimmed().isEmpty()) return "La salle est obligatoire.";
    if (e.salle.trimmed().size() > 20) return "La salle ne doit pas dépasser 20 caractères.";
    if (e.animateur.trimmed().size() > 60) return "L'animateur ne doit pas dépasser 60 caractères.";
    if (!debut.isValid() || !fin.isValid()) return "Les heures doivent être au format HH:MM.";
    if (fin <= debut) return "L'heure de fin doit être après l'heure de début.";
    if (e.jour < 1 || e.jour > nbJours)
        return QString("Le jour doit être entre 1 et %1 (durée de la compétition).").arg(nbJours);
    if (!typesEtape().contains(e.type)) return "Type d'activité inconnu.";

    // pas de chevauchement avec une autre étape du même jour
    for (const EtapePlanning &x : planning(idCompetition)) {
        if (x.id == e.id || x.jour != e.jour) continue;
        if (e.heureDebut < x.heureFin && x.heureDebut < e.heureFin)
            return QString("Ce créneau chevauche « %1 » (%2 - %3).").arg(x.activite, x.heureDebut, x.heureFin);
    }
    return QString();
}

// INSERT (ID = plus grand ID + 1, comme pour les compétitions)
bool Competition::ajouterEtape(int idCompetition, const EtapePlanning &e)
{
    QSqlQuery query;
    query.prepare("INSERT INTO PLANNING (ID_PLANNING, ID_COMPETITION, JOUR, HEURE_DEBUT, HEURE_FIN, "
                  "ACTIVITE, SALLE, TYPE_ACTIVITE, ANIMATEUR) "
                  "SELECT NVL(MAX(ID_PLANNING), 0) + 1, :comp, :jour, :hd, :hf, :act, :salle, :type, :anim "
                  "FROM PLANNING");
    query.bindValue(":comp", idCompetition);
    query.bindValue(":jour", e.jour);
    query.bindValue(":hd", e.heureDebut);
    query.bindValue(":hf", e.heureFin);
    query.bindValue(":act", e.activite.trimmed().toUpper());
    query.bindValue(":salle", e.salle.trimmed().toUpper());
    query.bindValue(":type", e.type);
    query.bindValue(":anim", e.animateur.trimmed());
    return executer(query, "Ajout d'une étape du planning");
}

// UPDATE
bool Competition::modifierEtape(const EtapePlanning &e)
{
    QSqlQuery query;
    query.prepare("UPDATE PLANNING SET JOUR = :jour, HEURE_DEBUT = :hd, HEURE_FIN = :hf, ACTIVITE = :act, "
                  "SALLE = :salle, TYPE_ACTIVITE = :type, ANIMATEUR = :anim WHERE ID_PLANNING = :id");
    query.bindValue(":jour", e.jour);
    query.bindValue(":hd", e.heureDebut);
    query.bindValue(":hf", e.heureFin);
    query.bindValue(":act", e.activite.trimmed().toUpper());
    query.bindValue(":salle", e.salle.trimmed().toUpper());
    query.bindValue(":type", e.type);
    query.bindValue(":anim", e.animateur.trimmed());
    query.bindValue(":id", e.id);
    return executer(query, "Modification d'une étape du planning");
}

// DELETE
bool Competition::supprimerEtape(int idEtape)
{
    QSqlQuery query;
    query.prepare("DELETE FROM PLANNING WHERE ID_PLANNING = :id");
    query.bindValue(":id", idEtape);
    return executer(query, "Suppression d'une étape du planning");
}

// type d'une activité d'après son nom (couleurs de la frise, affiche PDF)
QString Competition::typeSelonActivite(const QString &activite)
{
    const QString s = activite.trimmed().toUpper();
    if (s.startsWith("PAUSE")) return "PAUSE";
    if (s == "DEJEUNER" || s == "DINER" || s == "REPAS") return "REPAS";
    if (s == "WORKSHOP" || s == "ICEBREAKER" || s == "MENTORAT" || s.startsWith("ATELIER")) return "ATELIER";
    if (s.startsWith("FORMATION")) return "FORMATION";
    if (s == "OUVERTURE" || s == "LANCEMENT" || s == "ACCUEIL" || s == "PITCH" || s == "DELIBERATION"
        || s.startsWith("REMISE")) return "CEREMONIE";
    return "TRAVAIL";
}

// construit une journée de 7 étapes entre l'heure de début et l'heure de fin :
//   activité 1 -> pause café -> activité 2 -> déjeuner -> activité 3 -> pause café -> activité 4
// Le temps qui reste après les pauses est partagé entre les activités (2/9, 2/9, 2/9, 3/9),
// arrondi à 5 minutes ; la dernière activité se termine exactement à l'heure de fin.
QVector<EtapePlanning> Competition::construireJournee(int jour, const QString &debut, const QString &fin,
                                                     const QStringList &activites, const QStringList &salles,
                                                     const QList<int> &dureesPauses)
{
    static const int poids[4] = {2, 2, 2, 3};
    static const char *nomsPauses[3] = {"PAUSE CAFE", "DEJEUNER", "PAUSE CAFE"};
    QTime t = QTime::fromString(debut, "HH:mm");
    QTime tFin = QTime::fromString(fin, "HH:mm");
    if (!t.isValid()) t = QTime(9, 0);
    if (!tFin.isValid()) tFin = QTime(19, 30);
    int pauses = 0;
    for (int i = 0; i < 3; ++i) pauses += dureesPauses.value(i, i == 1 ? 60 : 15);
    const int libre = qMax(4 * 5, int(t.secsTo(tFin) / 60) - pauses);   // minutes pour les activités

    QVector<EtapePlanning> etapes;
    auto ajouter = [&](const QString &act, const QString &salle, int minutes, const QString &type) {
        EtapePlanning e;
        e.jour = jour;
        e.heureDebut = t.toString("HH:mm");
        t = t.addSecs(minutes * 60);
        e.heureFin = t.toString("HH:mm");
        e.activite = act.trimmed().toUpper();
        e.salle = salle.trimmed().toUpper();
        e.type = type;
        etapes.append(e);
    };
    int utilise = 0;
    for (int i = 0; i < 4; ++i) {
        const int minutes = i < 3 ? qMax(5, (libre * poids[i] / 9) / 5 * 5) : qMax(5, libre - utilise);
        utilise += minutes;
        const QString act = activites.value(i);
        ajouter(act, salles.value(i), minutes, typeSelonActivite(act));
        if (i < 3)   // les pauses n'ont pas de salle à indiquer
            ajouter(nomsPauses[i], "-", dureesPauses.value(i, i == 1 ? 60 : 15), i == 1 ? "REPAS" : "PAUSE");
    }
    return etapes;
}

// met la table PLANNING au format du planning détaillé si le script n'a pas été lancé :
// plusieurs étapes par jour, colonnes TYPE_ACTIVITE et ANIMATEUR, salle sur 20 caractères
bool Competition::preparerTablePlanning()
{
    QSqlQuery q;
    auto compte = [&q](const QString &sql) {
        if (!q.exec(sql) || !q.next()) return -1;
        return q.value(0).toInt();
    };
    if (compte("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'PLANNING'") <= 0) {
        if (!q.exec("CREATE TABLE PLANNING ("
                    " ID_PLANNING NUMBER CONSTRAINT PK_PLANNING PRIMARY KEY,"
                    " ID_COMPETITION NUMBER NOT NULL CONSTRAINT FK_PLANNING_COMPETITION"
                    "   REFERENCES COMPETITION (ID_COMPETITION) ON DELETE CASCADE,"
                    " JOUR NUMBER(2) DEFAULT 1 NOT NULL,"
                    " HEURE_DEBUT VARCHAR2(5) NOT NULL, HEURE_FIN VARCHAR2(5) NOT NULL,"
                    " ACTIVITE VARCHAR2(30) NOT NULL, SALLE VARCHAR2(20) NOT NULL,"
                    " TYPE_ACTIVITE VARCHAR2(20) DEFAULT 'TRAVAIL' NOT NULL, ANIMATEUR VARCHAR2(60))")) {
            lastError = q.lastError().text();
            qDebug() << "Création de PLANNING impossible :" << lastError;
            return false;
        }
        return true;
    }
    if (compte("SELECT COUNT(*) FROM USER_CONSTRAINTS WHERE CONSTRAINT_NAME = 'UQ_PLANNING_JOUR'") > 0)
        q.exec("ALTER TABLE PLANNING DROP CONSTRAINT UQ_PLANNING_JOUR");
    if (compte("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'PLANNING'"
               " AND COLUMN_NAME = 'TYPE_ACTIVITE'") == 0)
        q.exec("ALTER TABLE PLANNING ADD (TYPE_ACTIVITE VARCHAR2(20) DEFAULT 'TRAVAIL' NOT NULL)");
    if (compte("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'PLANNING'"
               " AND COLUMN_NAME = 'ANIMATEUR'") == 0)
        q.exec("ALTER TABLE PLANNING ADD (ANIMATEUR VARCHAR2(60))");
    if (compte("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'PLANNING'"
               " AND COLUMN_NAME = 'SALLE' AND DATA_LENGTH < 20") > 0)
        q.exec("ALTER TABLE PLANNING MODIFY (SALLE VARCHAR2(20))");
    return true;
}

// journée proposée selon le jour, dans la salle de la compétition : ouverture le 1er jour, pitch et prix le dernier
QVector<EtapePlanning> Competition::modeleJournee(int jour, int nbJours, const QString &salle)
{
    const QString s = salle.isEmpty() ? QString("EN LIGNE") : salle;   // la salle de la compétition
    QStringList activites;
    if (jour == 1 && nbJours == 1) activites = {"OUVERTURE", "WORK", "PITCH", "REMISE DES PRIX"};
    else if (jour == 1)            activites = {"OUVERTURE", "WORKSHOP", "WORK", "WORK"};
    else if (jour == nbJours)      activites = {"WORK", "PITCH", "DELIBERATION", "REMISE DES PRIX"};
    else                           activites = {"WORK", "FORMATION", "MENTORAT", "WORK"};
    return construireJournee(jour, "09:00", "19:30", activites, {s, s, s, s}, {15, 60, 15});
}

// la salle de la compétition a changé : les activités de son planning suivent (pas les pauses)
bool Competition::changerSallePlanning(int idCompetition, const QString &salle)
{
    QSqlQuery query;
    query.prepare("UPDATE PLANNING SET SALLE = :salle WHERE ID_COMPETITION = :id "
                  "AND NVL(TYPE_ACTIVITE, 'TRAVAIL') NOT IN ('PAUSE', 'REPAS')");
    query.bindValue(":salle", salle.isEmpty() ? QString("EN LIGNE") : salle.simplified().toUpper());
    query.bindValue(":id", idCompetition);
    return executer(query, "Salle du planning");
}

// planning créé pour une nouvelle compétition : la journée type pour chaque jour
void Competition::creerPlanningParDefaut(int idCompetition, const QDate &debut, const QDate &fin,
                                         const QString &salleCompetition)
{
    const int nbJours = qMax(1, int(debut.daysTo(fin)) + 1);
    const QString salle = salleCompetition.isEmpty() ? QString("EN LIGNE") : salleCompetition;
    for (int j = 1; j <= nbJours; ++j)
        for (const EtapePlanning &e : modeleJournee(j, nbJours, salle))
            if (!ajouterEtape(idCompetition, e)) return;   // table PLANNING absente : on s'arrête
}
