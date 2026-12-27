#include "pointage.h"

#include <QDebug>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

// même structure que la partie 9 de tout_relier_oracle.sql
bool Pointage::assurerSchema(QString *erreur)
{
    QSqlQuery q;
    if (!q.exec("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'EMPLOYE' AND COLUMN_NAME = 'BADGE'")
        || !q.next()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (q.value(0).toInt() == 0) {
        QSqlQuery a;
        if (!a.exec("ALTER TABLE EMPLOYE ADD (BADGE VARCHAR2(30) CONSTRAINT UQ_EMPLOYE_BADGE UNIQUE)")) {
            if (erreur) *erreur = "colonne EMPLOYE.BADGE : " + a.lastError().text();
            return false;
        }
        qDebug() << "Pointage : colonne EMPLOYE.BADGE ajoutée";
    }

    if (!q.exec("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'POINTAGE'") || !q.next()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (q.value(0).toInt() == 0) {
        QSqlQuery a;
        if (!a.exec("CREATE TABLE POINTAGE ("
                    " ID_POINTAGE NUMBER CONSTRAINT PK_POINTAGE PRIMARY KEY,"
                    " ID_EMPLOYE  NUMBER NOT NULL"
                    "   CONSTRAINT FK_POINTAGE_EMPLOYE REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE CASCADE,"
                    " DEBUT       DATE   NOT NULL,"
                    " FIN         DATE,"
                    " CONSTRAINT CK_POINTAGE_FIN CHECK (FIN IS NULL OR FIN >= DEBUT))")) {
            if (erreur) *erreur = "table POINTAGE : " + a.lastError().text();
            return false;
        }
        qDebug() << "Pointage : table POINTAGE créée";
    }
    return true;
}

int Pointage::nombreBadges()
{
    QSqlQuery q("SELECT COUNT(*) FROM EMPLOYE WHERE BADGE IS NOT NULL");
    return q.next() ? q.value(0).toInt() : 0;
}

qint64 Pointage::secondes() const
{
    const QDateTime finCalcul = enCours() ? QDateTime::currentDateTime() : fin;
    return qMax<qint64>(0, debut.secsTo(finCalcul));
}

QString Pointage::duree() const
{
    const qint64 s = secondes();
    const qint64 h = s / 3600;
    const qint64 m = (s % 3600) / 60;
    if (h == 0)
        return QString("%1 min").arg(m);
    return QString("%1 h %2 min").arg(h).arg(m, 2, 10, QChar('0'));
}

// UID envoyé par l'Arduino : « 0A 1B 2C 3D » ou « 0a1b2c3d » -> « 0A:1B:2C:3D »
QString Pointage::normaliser(const QString &badge)
{
    QString hex = badge.toUpper();
    hex.remove(QRegularExpression("[^0-9A-F]"));
    QStringList octets;
    for (int i = 0; i + 1 < hex.size(); i += 2)
        octets << hex.mid(i, 2);
    return octets.join(':');
}

int Pointage::employeDuBadge(const QString &badge)
{
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE FROM EMPLOYE WHERE BADGE = :badge");
    q.bindValue(":badge", normaliser(badge));
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

QString Pointage::badgeDe(int idEmploye)
{
    QSqlQuery q;
    q.prepare("SELECT BADGE FROM EMPLOYE WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idEmploye);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return QString();
}

QMap<int, QString> Pointage::badges()
{
    QMap<int, QString> resultat;
    QSqlQuery q("SELECT ID_EMPLOYE, BADGE FROM EMPLOYE WHERE BADGE IS NOT NULL");
    while (q.next())
        resultat[q.value(0).toInt()] = q.value(1).toString();
    return resultat;
}

bool Pointage::associer(int idEmploye, const QString &badge, QString *erreur)
{
    const QString uid = normaliser(badge);
    if (uid.isEmpty()) {
        if (erreur) *erreur = "badge illisible";
        return false;
    }
    // tout est validé ensemble par un COMMIT explicite : le badge est écrit dans Oracle
    // tout de suite, et non seulement gardé par l'application
    QSqlDatabase db = QSqlDatabase::database();
    const bool tx = db.transaction();
    auto echec = [&](const QString &message) {
        if (tx) db.rollback();
        if (erreur) *erreur = message;
        return false;
    };

    // un seul employé par badge (contrainte UQ_EMPLOYE_BADGE) : l'ancien porteur
    // perd le badge, son service en cours est donc terminé maintenant
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE FROM EMPLOYE WHERE BADGE = :badge AND ID_EMPLOYE <> :id");
    q.bindValue(":badge", uid);
    q.bindValue(":id", idEmploye);
    if (q.exec()) {
        while (q.next())
            terminerService(q.value(0).toInt());
    }
    q.prepare("UPDATE EMPLOYE SET BADGE = NULL WHERE BADGE = :badge AND ID_EMPLOYE <> :id");
    q.bindValue(":badge", uid);
    q.bindValue(":id", idEmploye);
    if (!q.exec())
        return echec(q.lastError().text());
    q.prepare("UPDATE EMPLOYE SET BADGE = :badge WHERE ID_EMPLOYE = :id");
    q.bindValue(":badge", uid);
    q.bindValue(":id", idEmploye);
    if (!q.exec())
        return echec(q.lastError().text());
    if (q.numRowsAffected() == 0)
        return echec("employé introuvable dans la table EMPLOYE");
    if (tx && !db.commit())
        return echec("COMMIT refusé : " + db.lastError().text());

    // vérification : le badge est relu dans Oracle
    if (badgeDe(idEmploye) != uid) {
        if (erreur) *erreur = "le badge n'a pas été enregistré dans la base (colonne EMPLOYE.BADGE)";
        return false;
    }
    return true;
}

int Pointage::terminerService(int idEmploye)
{
    QSqlQuery q;
    q.prepare("UPDATE POINTAGE SET FIN = :fin WHERE ID_EMPLOYE = :id AND FIN IS NULL");
    q.bindValue(":fin", QDateTime::currentDateTime());
    q.bindValue(":id", idEmploye);
    return q.exec() ? q.numRowsAffected() : 0;
}

bool Pointage::retirerBadge(int idEmploye, QString *erreur)
{
    QSqlDatabase db = QSqlDatabase::database();
    const bool tx = db.transaction();
    terminerService(idEmploye);
    QSqlQuery q;
    q.prepare("UPDATE EMPLOYE SET BADGE = NULL WHERE ID_EMPLOYE = :id");
    q.bindValue(":id", idEmploye);
    if (!q.exec()) {
        if (tx) db.rollback();
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    if (tx && !db.commit()) {
        if (erreur) *erreur = "COMMIT refusé : " + db.lastError().text();
        return false;
    }
    return true;
}

// Passage du badge : ouvre le service de l'employé, ou le ferme s'il est déjà en service.
Pointage::Resultat Pointage::scanner(const QString &badge)
{
    Resultat r;
    const QString uid = normaliser(badge);
    QSqlQuery q;
    q.prepare("SELECT ID_EMPLOYE, PRENOM || ' ' || NOM FROM EMPLOYE WHERE BADGE = :badge");
    q.bindValue(":badge", uid);
    if (!q.exec() || !q.next()) {
        r.erreur = QString("badge %1 non associé à un employé").arg(uid);
        return r;
    }
    r.idEmploye = q.value(0).toInt();
    r.employe = q.value(1).toString();
    const QDateTime maintenant = QDateTime::currentDateTime();

    QSqlQuery ouvert;
    ouvert.prepare("SELECT ID_POINTAGE, DEBUT FROM POINTAGE WHERE ID_EMPLOYE = :id AND FIN IS NULL "
                   "ORDER BY DEBUT DESC");
    ouvert.bindValue(":id", r.idEmploye);
    if (!ouvert.exec()) {
        r.erreur = ouvert.lastError().text();
        return r;
    }

    if (ouvert.next()) {                       // en service : fin du service
        const int idPointage = ouvert.value(0).toInt();
        r.debut = ouvert.value(1).toDateTime();
        QSqlQuery fin;
        fin.prepare("UPDATE POINTAGE SET FIN = :fin WHERE ID_POINTAGE = :id");
        fin.bindValue(":fin", maintenant);
        fin.bindValue(":id", idPointage);
        if (!fin.exec()) {
            r.erreur = fin.lastError().text();
            return r;
        }
        r.fin = maintenant;
        r.debutService = false;
    } else {                                   // hors service : début du service
        QSqlQuery ajout;
        ajout.prepare("INSERT INTO POINTAGE (ID_POINTAGE, ID_EMPLOYE, DEBUT) "
                      "SELECT NVL(MAX(ID_POINTAGE), 0) + 1, :id, :debut FROM POINTAGE");
        ajout.bindValue(":id", r.idEmploye);
        ajout.bindValue(":debut", maintenant);
        if (!ajout.exec()) {
            r.erreur = ajout.lastError().text();
            return r;
        }
        r.debut = maintenant;
        r.debutService = true;
    }
    r.ok = true;
    return r;
}

QList<Pointage> Pointage::derniers(int nombre)
{
    QList<Pointage> liste;
    QSqlQuery q;
    q.prepare("SELECT * FROM (SELECT P.ID_POINTAGE, P.ID_EMPLOYE, E.PRENOM || ' ' || E.NOM, E.BADGE, "
              "P.DEBUT, P.FIN FROM POINTAGE P JOIN EMPLOYE E ON E.ID_EMPLOYE = P.ID_EMPLOYE "
              "ORDER BY CASE WHEN P.FIN IS NULL THEN 0 ELSE 1 END, P.DEBUT DESC) WHERE ROWNUM <= :n");
    q.bindValue(":n", nombre);
    if (!q.exec())
        return liste;
    while (q.next()) {
        Pointage p;
        p.id = q.value(0).toInt();
        p.idEmploye = q.value(1).toInt();
        p.employe = q.value(2).toString();
        p.badge = q.value(3).toString();
        p.debut = q.value(4).toDateTime();
        if (!q.value(5).isNull())
            p.fin = q.value(5).toDateTime();
        liste << p;
    }
    return liste;
}

QMap<int, QDateTime> Pointage::enService()
{
    QMap<int, QDateTime> resultat;
    QSqlQuery q("SELECT ID_EMPLOYE, MIN(DEBUT) FROM POINTAGE WHERE FIN IS NULL GROUP BY ID_EMPLOYE");
    while (q.next())
        resultat[q.value(0).toInt()] = q.value(1).toDateTime();
    return resultat;
}

// temps de service du jour (services commencés aujourd'hui, en cours compris)
qint64 Pointage::secondesAujourdhui(int idEmploye)
{
    qint64 total = 0;
    QSqlQuery q;
    q.prepare("SELECT DEBUT, FIN FROM POINTAGE WHERE ID_EMPLOYE = :id AND DEBUT >= TRUNC(SYSDATE)");
    q.bindValue(":id", idEmploye);
    if (!q.exec())
        return 0;
    while (q.next()) {
        Pointage p;
        p.debut = q.value(0).toDateTime();
        if (!q.value(1).isNull())
            p.fin = q.value(1).toDateTime();
        total += p.secondes();
    }
    return total;
}
