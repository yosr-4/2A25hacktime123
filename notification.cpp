#include "notification.h"

#include <QObject>
#include <QSqlQuery>
#include <QVariant>

Notification::Notification()
    : id(0), module("EMPLOYES"), lu(false)
{
}

Notification::Notification(QString action, QString message, QString auteur)
    : id(0), module("EMPLOYES"), action(action), message(message), auteur(auteur), lu(false)
{
}

QString Notification::icone() const
{
    if (action == "AJOUT")
        return "➕";
    if (action == "MODIFICATION")
        return "✏️";
    if (action == "SUPPRESSION")
        return "🗑️";
    if (action == "AFFECTATION")
        return "🎯";
    if (action == "MOT_DE_PASSE")
        return "🔑";
    if (action == "POINTAGE")
        return "💳";
    return "🔔";
}

QString Notification::quand() const
{
    const qint64 secondes = date.secsTo(QDateTime::currentDateTime());
    if (secondes < 60)
        return "à l'instant";
    if (secondes < 3600)
        return QString("il y a %1 min").arg(secondes / 60);
    if (secondes < 86400)
        return QString("il y a %1 h").arg(secondes / 3600);
    return date.toString("dd/MM HH:mm");
}

// L'identifiant et la date sont donnés par Oracle (séquence + DEFAULT SYSDATE)
bool Notification::ajouter()
{
    QSqlQuery query;
    query.prepare("INSERT INTO NOTIFICATION (MODULE, ACTION, MESSAGE, AUTEUR) "
                  "VALUES (:module, :action, :message, :auteur)");
    query.bindValue(":module", module);
    query.bindValue(":action", action);
    query.bindValue(":message", message.left(300));
    query.bindValue(":auteur", auteur.left(30));
    return query.exec();
}

QSqlQueryModel *Notification::afficher()
{
    QSqlQueryModel *model = new QSqlQueryModel();
    model->setQuery("SELECT TO_CHAR(DATE_NOTIF, 'DD/MM/YYYY HH24:MI'), ACTION, MESSAGE, AUTEUR, "
                    "CASE LU WHEN 1 THEN 'Lue' ELSE 'Non lue' END "
                    "FROM NOTIFICATION ORDER BY DATE_NOTIF DESC, ID_NOTIFICATION DESC");
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("Date"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Action"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Message"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Auteur"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("État"));
    return model;
}

QList<Notification> Notification::dernieres(int nombre)
{
    QList<Notification> liste;
    QSqlQuery query;
    query.prepare("SELECT * FROM (SELECT ID_NOTIFICATION, TO_CHAR(DATE_NOTIF, 'YYYY-MM-DD HH24:MI:SS'), "
                  "MODULE, ACTION, MESSAGE, AUTEUR, LU FROM NOTIFICATION "
                  "ORDER BY DATE_NOTIF DESC, ID_NOTIFICATION DESC) WHERE ROWNUM <= :nombre");
    query.bindValue(":nombre", nombre);
    if (!query.exec())
        return liste;
    while (query.next()) {
        Notification n;
        n.id = query.value(0).toInt();
        n.date = QDateTime::fromString(query.value(1).toString(), "yyyy-MM-dd HH:mm:ss");
        n.module = query.value(2).toString();
        n.action = query.value(3).toString();
        n.message = query.value(4).toString();
        n.auteur = query.value(5).toString();
        n.lu = query.value(6).toInt() == 1;
        liste << n;
    }
    return liste;
}

int Notification::nombreNonLues()
{
    QSqlQuery query("SELECT COUNT(*) FROM NOTIFICATION WHERE LU = 0");
    if (query.next())
        return query.value(0).toInt();
    return 0;
}

bool Notification::marquerToutLu()
{
    QSqlQuery query;
    return query.exec("UPDATE NOTIFICATION SET LU = 1 WHERE LU = 0");
}

int Notification::dernierId()
{
    QSqlQuery query("SELECT NVL(MAX(ID_NOTIFICATION), 0) FROM NOTIFICATION");
    if (query.next())
        return query.value(0).toInt();
    return 0;
}

QList<Notification> Notification::historiqueDe(const QString &login, const QString &nomComplet, int nombre)
{
    QList<Notification> liste;
    QSqlQuery query;
    query.prepare("SELECT * FROM (SELECT ID_NOTIFICATION, TO_CHAR(DATE_NOTIF, 'YYYY-MM-DD HH24:MI:SS'), "
                  "MODULE, ACTION, MESSAGE, AUTEUR, LU FROM NOTIFICATION "
                  "WHERE LOWER(AUTEUR) = LOWER(:login) OR INSTR(MESSAGE, :nom) > 0 "
                  "ORDER BY DATE_NOTIF DESC, ID_NOTIFICATION DESC) WHERE ROWNUM <= :nombre");
    query.bindValue(":login", login);
    query.bindValue(":nom", nomComplet);
    query.bindValue(":nombre", nombre);
    if (!query.exec())
        return liste;
    while (query.next()) {
        Notification n;
        n.id = query.value(0).toInt();
        n.date = QDateTime::fromString(query.value(1).toString(), "yyyy-MM-dd HH:mm:ss");
        n.module = query.value(2).toString();
        n.action = query.value(3).toString();
        n.message = query.value(4).toString();
        n.auteur = query.value(5).toString();
        n.lu = query.value(6).toInt() == 1;
        liste << n;
    }
    return liste;
}
