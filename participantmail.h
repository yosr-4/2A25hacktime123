#ifndef PARTICIPANTMAIL_H
#define PARTICIPANTMAIL_H

#include <QString>
#include <QStringList>
class QWidget;

// Fenêtre « E-mails aux participants » : choix des destinataires (filtres par statut, compétence, engagement),
// choix d'un modèle de message (inscription, équipe, validation, certificat, rappel...) puis envoi direct (SMTP) ou
// ouverture du brouillon dans le logiciel de messagerie. Retourne true si l'historique / les relances ont été mis à jour.
bool envoyerEmailsParticipants(QWidget *parent, const QStringList &idsPreselection = QStringList(),
                               const QString &modeleInitial = QString());

#endif
