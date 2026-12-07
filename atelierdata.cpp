#include "atelierdata.h"
#include "competition.h"

#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace AtelierIA {

// ---------------------------------------------------------------- conversions
// Oracle DATE -> QDateTime (le pilote peut aussi renvoyer une date seule ou du texte)
static QDateTime enDateHeure(const QVariant &v)
{
    if (v.userType() == QMetaType::QDateTime) return v.toDateTime();
    if (v.userType() == QMetaType::QDate) return QDateTime(v.toDate(), QTime(0, 0));
    const QString s = v.toString().trimmed();
    for (const char *format : {"yyyy-MM-dd HH:mm:ss", "dd/MM/yyyy HH:mm", "dd/MM/yyyy"}) {
        const QDateTime d = QDateTime::fromString(s, format);
        if (d.isValid()) return d;
    }
    return QDateTime::fromString(s, Qt::ISODate);
}

// DUREE : nombre de minutes (NUMBER). Tolère un texte du genre « 90 min ».
static int enMinutes(const QVariant &v)
{
    bool ok = false;
    const double d = v.toDouble(&ok);
    if (ok) return qRound(d);
    static const QRegularExpression chiffres("(\\d+)");
    const QRegularExpressionMatch m = chiffres.match(v.toString());
    return m.hasMatch() ? m.captured(1).toInt() : 60;
}

static QString cleSalle(const QString &s) { return s.simplified().toLower(); }

QString InfoAtelier::statut(const QDateTime &maintenant) const
{
    if (!debut.isValid() || maintenant < debut) return "À venir";
    if (maintenant <= fin()) return "En cours";
    return "Terminé";
}

// ---------------------------------------------------------------- lecture
QList<InfoAtelier> chargerAteliers(QString *erreur)
{
    QList<InfoAtelier> out;
    QSqlQuery q;
    q.prepare("SELECT A.ID_ATELIER, A.TITRE, A.DESCRIPTION, A.DATE_ATELIER, A.DUREE, A.SALLE, "
              "A.CAPACITE, A.ID_COMPETITION, C.NOM "
              "FROM ATELIER A LEFT JOIN COMPETITION C ON C.ID_COMPETITION = A.ID_COMPETITION "
              "ORDER BY A.DATE_ATELIER, A.ID_ATELIER");
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return out;
    }
    while (q.next()) {
        InfoAtelier a;
        a.id = q.value(0).toInt();
        a.titre = q.value(1).toString().trimmed();
        a.description = q.value(2).toString().trimmed();
        a.debut = enDateHeure(q.value(3));
        a.dureeMin = enMinutes(q.value(4));
        a.salle = q.value(5).toString().trimmed();
        a.capacite = q.value(6).toInt();
        a.idCompetition = q.value(7).toInt();
        a.nomCompetition = q.value(8).toString().trimmed();
        out.append(a);
    }
    return out;
}

QList<InfoCompetition> chargerCompetitions()
{
    QList<InfoCompetition> out;
    const QVector<Competition> liste = Competition::lister();   // module Compétitions
    for (const Competition &c : liste) {
        InfoCompetition i;
        i.id = c.getId();
        i.nom = c.getNom();
        i.theme = c.getTheme();
        i.statut = c.getStatut();
        i.mode = c.getMode();
        i.debut = c.getDateDebut();
        i.fin = c.getDateFin();
        out.append(i);
    }
    return out;
}

// ---------------------------------------------------------------- conflits de salle
QList<InfoAtelier> ateliersEnConflit(const QList<InfoAtelier> &liste, const QString &salle,
                                     const QDateTime &debut, int dureeMin, int ignoreId)
{
    QList<InfoAtelier> out;
    const QDateTime fin = debut.addSecs(qint64(dureeMin) * 60);
    const QString cle = cleSalle(salle);
    if (cle.isEmpty() || !debut.isValid()) return out;
    for (const InfoAtelier &o : liste) {
        if (o.id == ignoreId || !o.debut.isValid()) continue;
        if (cleSalle(o.salle) != cle) continue;
        if (debut < o.fin() && o.debut < fin) out.append(o);
    }
    return out;
}

QList<Conflit> detecterConflits(const QList<InfoAtelier> &liste)
{
    QList<Conflit> out;
    for (int i = 0; i < liste.size(); ++i) {
        for (int j = i + 1; j < liste.size(); ++j) {
            const InfoAtelier &a = liste.at(i);
            const InfoAtelier &b = liste.at(j);
            if (!a.debut.isValid() || !b.debut.isValid()) continue;
            if (cleSalle(a.salle).isEmpty() || cleSalle(a.salle) != cleSalle(b.salle)) continue;
            if (a.debut < b.fin() && b.debut < a.fin()) {
                Conflit c;
                c.a = a;
                c.b = b;
                out.append(c);
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------- écriture
QString verifierSaisie(const InfoAtelier &a)
{
    if (a.titre.trimmed().isEmpty()) return "Le titre est obligatoire.";
    if (a.titre.size() > 100) return "Le titre ne doit pas dépasser 100 caractères.";
    if (a.idCompetition <= 0) return "La compétition est obligatoire.";
    if (!a.debut.isValid()) return "La date et l'heure sont invalides.";
    if (a.dureeMin < 15 || a.dureeMin > 1440) return "La durée doit être comprise entre 15 et 1440 minutes.";
    if (a.salle.trimmed().isEmpty()) return "La salle est obligatoire.";
    if (a.salle.size() > 50) return "Le nom de la salle ne doit pas dépasser 50 caractères.";
    if (a.description.size() > 500) return "La description ne doit pas dépasser 500 caractères.";
    if (a.capacite < 1 || a.capacite > 9999) return "La capacité doit être comprise entre 1 et 9999.";
    return QString();
}

bool ajouterAtelier(InfoAtelier &a, QString *erreur)
{
    // nouvel ID = plus grand ID + 1 (on ne dépend pas de la séquence, comme Competition::ajouter)
    QSqlQuery max("SELECT NVL(MAX(ID_ATELIER), 0) + 1 FROM ATELIER");
    if (!max.next()) {
        if (erreur) *erreur = max.lastError().text();
        return false;
    }
    a.id = max.value(0).toInt();

    QSqlQuery q;
    q.prepare("INSERT INTO ATELIER (ID_ATELIER, TITRE, DESCRIPTION, DATE_ATELIER, DUREE, SALLE, "
              "CAPACITE, ID_COMPETITION) "
              "VALUES (:id, :titre, :descr, :date, :duree, :salle, :cap, :comp)");
    q.bindValue(":id", a.id);
    q.bindValue(":titre", a.titre.simplified().left(100));
    q.bindValue(":descr", a.description.simplified().left(500));   // DESCRIPTION VARCHAR2(500)
    q.bindValue(":date", a.debut);
    q.bindValue(":duree", a.dureeMin);
    q.bindValue(":salle", a.salle.simplified().left(50));
    q.bindValue(":cap", a.capacite);
    q.bindValue(":comp", a.idCompetition);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

bool modifierAtelier(const InfoAtelier &a, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE ATELIER SET TITRE = :titre, DESCRIPTION = :descr, DATE_ATELIER = :date, "
              "DUREE = :duree, SALLE = :salle, CAPACITE = :cap, ID_COMPETITION = :comp "
              "WHERE ID_ATELIER = :id");
    q.bindValue(":titre", a.titre.simplified().left(100));
    q.bindValue(":descr", a.description.simplified().left(500));
    q.bindValue(":date", a.debut);
    q.bindValue(":duree", a.dureeMin);
    q.bindValue(":salle", a.salle.simplified().left(50));
    q.bindValue(":cap", a.capacite);
    q.bindValue(":comp", a.idCompetition);
    q.bindValue(":id", a.id);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = "Cet atelier n'existe plus (il a peut-être été supprimé par un autre utilisateur).";
        return false;
    }
    return true;
}

bool supprimerAtelier(int id, QString *erreur)
{
    QSqlQuery q;
    q.prepare("DELETE FROM ATELIER WHERE ID_ATELIER = :id");
    q.bindValue(":id", id);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}

}   // namespace AtelierIA
