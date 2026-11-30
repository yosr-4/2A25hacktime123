#ifndef VERIFICATIONEMAIL_H
#define VERIFICATIONEMAIL_H

#include <QDateTime>
#include <QDialog>

class QLabel;
class QLineEdit;

// Module Employés : vérification de l'adresse e-mail d'un nouvel employé.
// Un code à 6 chiffres est envoyé à l'adresse saisie (SMTP) ; l'employé n'est
// enregistré que si ce code est retapé correctement (valable 10 min, 3 essais).
class VerificationEmail : public QDialog
{
    Q_OBJECT

public:
    VerificationEmail(const QString &email, const QString &prenom, QWidget *parent = nullptr);

    // envoie (ou renvoie) le code ; faux si l'adresse ne peut pas recevoir d'e-mail
    bool envoyerCode(QString *erreur = nullptr);

private slots:
    void verifier();
    void renvoyer();

private:
    void afficherErreur(const QString &texte);

    QString email;
    QString prenom;
    QString code;
    QDateTime expiration;
    int essais = 0;

    QLabel *info;
    QLineEdit *saisieCode;
    QLabel *erreur;
};

#endif // VERIFICATIONEMAIL_H
