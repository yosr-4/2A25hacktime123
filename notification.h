#ifndef NOTIFICATION_H
#define NOTIFICATION_H

#include <QDateTime>
#include <QList>
#include <QSqlQueryModel>
#include <QString>

// Module Employés : journal des modifications, affiché comme notifications.
// Table NOTIFICATION (ID_NOTIFICATION, DATE_NOTIF, MODULE, ACTION, MESSAGE, AUTEUR, LU)
// ACTION : AJOUT, MODIFICATION, SUPPRESSION, AFFECTATION, MOT_DE_PASSE
class Notification
{
    int id;
    QDateTime date;
    QString module, action, message, auteur;
    bool lu;

public:
    Notification();
    Notification(QString action, QString message, QString auteur);

    // Getters
    int getId() const { return id; }
    QDateTime getDate() const { return date; }
    QString getModule() const { return module; }
    QString getAction() const { return action; }
    QString getMessage() const { return message; }
    QString getAuteur() const { return auteur; }
    bool estLue() const { return lu; }

    QString icone() const;          // pictogramme selon l'action
    QString quand() const;          // « à l'instant », « il y a 5 min », « 12/11 14:30 »

    // Fonctionnalités de base
    bool ajouter();
    QSqlQueryModel *afficher();
    static QList<Notification> dernieres(int nombre);
    static int nombreNonLues();
    static bool marquerToutLu();
    static int dernierId();          // pour repérer les nouvelles notifications
    // historique d'un employé : ses actions (AUTEUR) et celles qui le citent (MESSAGE)
    static QList<Notification> historiqueDe(const QString &login, const QString &nomComplet, int nombre);
};

#endif // NOTIFICATION_H
