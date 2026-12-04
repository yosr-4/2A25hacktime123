#ifndef MOTDEPASSEOUBLIE_H
#define MOTDEPASSEOUBLIE_H

#include "employe.h"

#include <QDateTime>
#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;

// Module Employés : « Mot de passe oublié ? » de la page de connexion.
//  1. l'employé saisit son login ou son e-mail -> un code à 6 chiffres lui est envoyé par SMTP ;
//  2. il saisit le code reçu et deux fois le nouveau mot de passe -> mise à jour dans EMPLOYE.
// Le code est valable 10 minutes, avec 3 essais au maximum.
class MotDePasseOublie : public QDialog
{
    Q_OBJECT

public:
    explicit MotDePasseOublie(const QString &saisie, QWidget *parent = nullptr);
    QString loginReinitialise() const { return compte.getLogin(); }

private slots:
    void envoyerCode();
    void changerMotDePasse();

private:
    void afficherErreur(QLabel *label, const QString &texte);
    static QString masquerEmail(const QString &email);

    QStackedWidget *etapes;
    QLineEdit *saisieCompte;
    QLabel *erreurEtape1;
    QPushButton *boutonEnvoyer;
    QLabel *infoCode;
    QLineEdit *saisieCode;
    QLineEdit *nouveauMdp;
    QLineEdit *confirmationMdp;
    QLabel *erreurEtape2;

    Employe compte;          // compte à réinitialiser
    QString code;            // code envoyé par e-mail
    QDateTime expiration;
    int essais = 0;
};

#endif // MOTDEPASSEOUBLIE_H
