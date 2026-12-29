// =====================================================================
//  Accès aux données du module Atelier pour l'assistant IA.
//  Tables Oracle utilisées : ATELIER (CRUD) et COMPETITION (lecture,
//  via Competition::lister() du module Compétitions : rien n'est dupliqué).
//    ATELIER (ID_ATELIER NUMBER PK, TITRE VARCHAR2(100) NOT NULL, DESCRIPTION VARCHAR2(500),
//             DATE_ATELIER DATE NOT NULL, DUREE NUMBER(4) > 0, SALLE VARCHAR2(50),
//             CAPACITE NUMBER(4) > 0, #ID_COMPETITION NOT NULL  ON DELETE CASCADE,
//             STATUT VARCHAR2(20) (A_VENIR / EN_COURS / TERMINE, NULL = automatique),
//             DEPENSES NUMBER(10,2) >= 0, RECETTES NUMBER(10,2) >= 0)      <- atelier_finances_statut.sql
//    DUREE = minutes ; DEPENSES / RECETTES en DT
//  Ce fichier ne dépend d'aucun autre module (sauf competition.h).
// =====================================================================
#ifndef ATELIERDATA_H
#define ATELIERDATA_H

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>

namespace AtelierIA {

struct InfoAtelier
{
    int id = 0;
    QString titre, description, salle, nomCompetition;
    QDateTime debut;
    int dureeMin = 60;
    int capacite = 0;
    int idCompetition = 0;
    QString statutManuel;           // « A_VENIR » / « EN_COURS » / « TERMINE » ; vide = automatique (date + durée)
    double depenses = 0;            // argent dépensé pour l'atelier (DT)
    double recettes = 0;            // argent gagné grâce à l'atelier (DT)

    QDateTime fin() const { return debut.addSecs(qint64(dureeMin) * 60); }
    QString code() const { return QString("A-%1").arg(id, 3, 10, QChar('0')); }
    // « À venir », « En cours » ou « Terminé » (calculé avec la date et la durée)
    // Le statut choisi à la main (statutManuel) l'emporte ; sinon il est calculé avec la date et la durée.
    QString statut(const QDateTime &maintenant = QDateTime::currentDateTime()) const;
    double benefice() const { return recettes - depenses; }
    // « Rentable », « Équilibré » ou « Déficitaire » (selon le signe du bénéfice)
    QString verdict() const;
};

// code stocké en base <-> libellé affiché (« A_VENIR » <-> « À venir »). Inconnu -> chaîne vide.
QString libelleStatut(const QString &code);
QString codeStatut(const QString &libelle);

struct InfoCompetition
{
    int id = 0;
    QString nom, theme, statut, mode;
    QDate debut, fin;
};

// deux ateliers dans la même salle sur des créneaux qui se chevauchent
struct Conflit
{
    InfoAtelier a, b;
};

QList<InfoAtelier> chargerAteliers(QString *erreur = nullptr);
QList<InfoCompetition> chargerCompetitions();
QList<Conflit> detecterConflits(const QList<InfoAtelier> &liste);
// ateliers de la même salle qui chevauchent [debut, debut + dureeMin[ (ignoreId : atelier à ignorer)
QList<InfoAtelier> ateliersEnConflit(const QList<InfoAtelier> &liste, const QString &salle,
                                     const QDateTime &debut, int dureeMin, int ignoreId = 0);
// contrôle de saisie : message d'erreur, ou chaîne vide si tout est valide
QString verifierSaisie(const InfoAtelier &a);
// INSERT dans ATELIER (nouvel ID = plus grand ID + 1, comme dans le module Compétitions)
bool ajouterAtelier(InfoAtelier &a, QString *erreur = nullptr);
// UPDATE de l'atelier a.id
bool modifierAtelier(const InfoAtelier &a, QString *erreur = nullptr);
// DELETE
bool supprimerAtelier(int id, QString *erreur = nullptr);

}   // namespace AtelierIA

#endif // ATELIERDATA_H
