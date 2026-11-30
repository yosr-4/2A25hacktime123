#include "motdepasseoublie.h"
#include "notification.h"
#include "smtp.h"

#include <QApplication>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QStackedWidget>
#include <QVBoxLayout>

static const int VALIDITE_MINUTES = 10;
static const int ESSAIS_MAX = 3;

MotDePasseOublie::MotDePasseOublie(const QString &saisie, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Mot de passe oublié");
    setMinimumWidth(430);
    setStyleSheet(
        "QDialog { background: white; }"
        "QLabel { color: #0f1a38; }"
        "QLabel#titre { font-size: 15pt; font-weight: bold; }"
        "QLabel#aide { color: #5a6782; }"
        "QLabel#erreur { color: #d33a3a; font-weight: bold; }"
        "QLineEdit { border: 1px solid #d5dcea; border-radius: 8px; padding: 8px 10px; background: #f6f8fc; }"
        "QLineEdit:focus { border: 1px solid #1a5ae8; background: white; }"
        "QPushButton { border-radius: 8px; padding: 9px 16px; font-weight: bold; }"
        "QPushButton#principal { background: #1a5ae8; color: white; border: none; }"
        "QPushButton#principal:disabled { background: #9db6f2; }"
        "QPushButton#secondaire { background: white; color: #1a5ae8; border: 1px solid #1a5ae8; }");

    etapes = new QStackedWidget(this);
    QVBoxLayout *racine = new QVBoxLayout(this);
    racine->setContentsMargins(26, 22, 26, 22);
    racine->addWidget(etapes);

    // ---------------------------------------------------------------- Étape 1 : envoi du code
    QWidget *etape1 = new QWidget;
    QVBoxLayout *l1 = new QVBoxLayout(etape1);
    l1->setSpacing(10);
    QLabel *titre1 = new QLabel("🔑  Mot de passe oublié");
    titre1->setObjectName("titre");
    QLabel *aide1 = new QLabel("Saisissez votre login ou votre adresse e-mail : un code de vérification "
                               "vous sera envoyé par e-mail.");
    aide1->setObjectName("aide");
    aide1->setWordWrap(true);
    saisieCompte = new QLineEdit(saisie);
    saisieCompte->setPlaceholderText("Login ou e-mail");
    erreurEtape1 = new QLabel;
    erreurEtape1->setObjectName("erreur");
    erreurEtape1->setWordWrap(true);
    erreurEtape1->hide();
    boutonEnvoyer = new QPushButton("Envoyer le code");
    boutonEnvoyer->setObjectName("principal");
    boutonEnvoyer->setCursor(Qt::PointingHandCursor);
    QPushButton *annuler = new QPushButton("Annuler");
    annuler->setObjectName("secondaire");
    annuler->setCursor(Qt::PointingHandCursor);
    QHBoxLayout *boutons1 = new QHBoxLayout;
    boutons1->addWidget(annuler);
    boutons1->addWidget(boutonEnvoyer);
    l1->addWidget(titre1);
    l1->addWidget(aide1);
    l1->addWidget(saisieCompte);
    l1->addWidget(erreurEtape1);
    l1->addStretch();
    l1->addLayout(boutons1);

    // ---------------------------------------------------------------- Étape 2 : code + nouveau mot de passe
    QWidget *etape2 = new QWidget;
    QVBoxLayout *l2 = new QVBoxLayout(etape2);
    l2->setSpacing(10);
    QLabel *titre2 = new QLabel("📩  Vérification");
    titre2->setObjectName("titre");
    infoCode = new QLabel;
    infoCode->setObjectName("aide");
    infoCode->setWordWrap(true);
    saisieCode = new QLineEdit;
    saisieCode->setPlaceholderText("Code à 6 chiffres");
    saisieCode->setMaxLength(6);
    saisieCode->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,6}"), saisieCode));
    nouveauMdp = new QLineEdit;
    nouveauMdp->setPlaceholderText("Nouveau mot de passe (6 caractères, lettres et chiffres)");
    nouveauMdp->setEchoMode(QLineEdit::Password);
    nouveauMdp->setMaxLength(64);
    confirmationMdp = new QLineEdit;
    confirmationMdp->setPlaceholderText("Confirmer le nouveau mot de passe");
    confirmationMdp->setEchoMode(QLineEdit::Password);
    confirmationMdp->setMaxLength(64);
    erreurEtape2 = new QLabel;
    erreurEtape2->setObjectName("erreur");
    erreurEtape2->setWordWrap(true);
    erreurEtape2->hide();
    QPushButton *renvoyer = new QPushButton("Renvoyer un code");
    renvoyer->setObjectName("secondaire");
    renvoyer->setCursor(Qt::PointingHandCursor);
    QPushButton *valider = new QPushButton("Changer le mot de passe");
    valider->setObjectName("principal");
    valider->setCursor(Qt::PointingHandCursor);
    QHBoxLayout *boutons2 = new QHBoxLayout;
    boutons2->addWidget(renvoyer);
    boutons2->addWidget(valider);
    l2->addWidget(titre2);
    l2->addWidget(infoCode);
    l2->addWidget(saisieCode);
    l2->addWidget(nouveauMdp);
    l2->addWidget(confirmationMdp);
    l2->addWidget(erreurEtape2);
    l2->addStretch();
    l2->addLayout(boutons2);

    etapes->addWidget(etape1);
    etapes->addWidget(etape2);

    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
    connect(boutonEnvoyer, &QPushButton::clicked, this, &MotDePasseOublie::envoyerCode);
    connect(saisieCompte, &QLineEdit::returnPressed, this, &MotDePasseOublie::envoyerCode);
    connect(renvoyer, &QPushButton::clicked, this, &MotDePasseOublie::envoyerCode);
    connect(valider, &QPushButton::clicked, this, &MotDePasseOublie::changerMotDePasse);
    connect(confirmationMdp, &QLineEdit::returnPressed, this, &MotDePasseOublie::changerMotDePasse);
}

void MotDePasseOublie::afficherErreur(QLabel *label, const QString &texte)
{
    label->setText(texte);
    label->setVisible(!texte.isEmpty());
}

// a*****z@gmail.com : l'adresse est confirmée sans être affichée en entier
QString MotDePasseOublie::masquerEmail(const QString &email)
{
    const QString nom = email.section('@', 0, 0);
    const QString domaine = email.section('@', 1);
    if (nom.size() <= 2)
        return nom.left(1) + "***@" + domaine;
    return nom.left(1) + QString(nom.size() - 2, '*') + nom.right(1) + "@" + domaine;
}

void MotDePasseOublie::envoyerCode()
{
    afficherErreur(erreurEtape1, QString());
    afficherErreur(erreurEtape2, QString());
    const QString saisie = saisieCompte->text().trimmed();
    if (saisie.isEmpty()) {
        etapes->setCurrentIndex(0);
        afficherErreur(erreurEtape1, "Saisissez votre login ou votre adresse e-mail.");
        return;
    }
    if (!Employe::trouverParLoginOuEmail(saisie, &compte)) {
        etapes->setCurrentIndex(0);
        afficherErreur(erreurEtape1, "Aucun compte ne correspond à ce login ou à cet e-mail.");
        return;
    }

    // nouveau code à 6 chiffres, valable 10 minutes
    code = QString::number(QRandomGenerator::global()->bounded(100000, 1000000));
    expiration = QDateTime::currentDateTime().addSecs(VALIDITE_MINUTES * 60);
    essais = 0;

    const QString texte = QString("Bonjour %1,\n\n"
                                  "Vous avez demandé la réinitialisation de votre mot de passe HackTime "
                                  "(login : %2).\n\n"
                                  "Votre code de vérification : %3\n\n"
                                  "Ce code est valable %4 minutes. Si vous n'êtes pas à l'origine de cette "
                                  "demande, ignorez cet e-mail : votre mot de passe reste inchangé.\n\n"
                                  "L'équipe HackTime")
                              .arg(compte.getPrenom(), compte.getLogin(), code)
                              .arg(VALIDITE_MINUTES);

    // Version mise en forme : modèle HTML commun (emails/modele_code.html)
    const QString html = Smtp::htmlCode(
        "HackTime - code de réinitialisation", "🔑&nbsp; Réinitialisation du mot de passe", compte.getPrenom(),
        QString("Vous avez demandé à réinitialiser le mot de passe de votre compte HackTime "
                "(login&nbsp;: <strong style=\"color:#0f1a38;\">%1</strong>). Saisissez ce code dans "
                "l'application pour choisir un nouveau mot de passe&nbsp;:").arg(compte.getLogin().toHtmlEscaped()),
        code, VALIDITE_MINUTES,
        "<strong>Ce n'est pas vous&nbsp;?</strong> Ignorez simplement cet e-mail : votre mot de passe reste "
        "inchangé. Ne communiquez jamais ce code, même à l'équipe HackTime.");

    boutonEnvoyer->setEnabled(false);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    Smtp smtp;
    const bool envoye = smtp.envoyer(compte.getEmail(), "HackTime - code de réinitialisation", texte, html);
    QApplication::restoreOverrideCursor();
    boutonEnvoyer->setEnabled(true);

    if (!envoye) {
        code.clear();
        etapes->setCurrentIndex(0);
        afficherErreur(erreurEtape1, "Le code n'a pas pu être envoyé.\n" + smtp.derniereErreur());
        return;
    }
    infoCode->setText(QString("Un code à 6 chiffres a été envoyé à %1. Il est valable %2 minutes.")
                          .arg(masquerEmail(compte.getEmail()))
                          .arg(VALIDITE_MINUTES));
    saisieCode->clear();
    nouveauMdp->clear();
    confirmationMdp->clear();
    etapes->setCurrentIndex(1);
    saisieCode->setFocus();
}

void MotDePasseOublie::changerMotDePasse()
{
    afficherErreur(erreurEtape2, QString());
    if (code.isEmpty()) {
        afficherErreur(erreurEtape2, "Demandez un nouveau code.");
        return;
    }
    if (QDateTime::currentDateTime() > expiration) {
        code.clear();
        afficherErreur(erreurEtape2, "Ce code a expiré : demandez-en un nouveau.");
        return;
    }
    if (saisieCode->text() != code) {
        ++essais;
        if (essais >= ESSAIS_MAX) {
            code.clear();
            afficherErreur(erreurEtape2, "Code incorrect 3 fois : demandez un nouveau code.");
        } else {
            afficherErreur(erreurEtape2, QString("Code incorrect (%1 essai(s) restant(s)).").arg(ESSAIS_MAX - essais));
        }
        saisieCode->selectAll();
        saisieCode->setFocus();
        return;
    }

    const QString mdp = nouveauMdp->text();
    QString erreur;
    if (!Employe::motDePasseValide(mdp, &erreur)) {
        afficherErreur(erreurEtape2, erreur);
        nouveauMdp->setFocus();
        return;
    }
    if (confirmationMdp->text() != mdp) {
        afficherErreur(erreurEtape2, "Les deux mots de passe ne sont pas identiques.");
        confirmationMdp->clear();
        confirmationMdp->setFocus();
        return;
    }
    if (!Employe::changerMotDePasse(compte.getId(), mdp)) {
        afficherErreur(erreurEtape2, "Le mot de passe n'a pas pu être enregistré. Réessayez.");
        return;
    }

    code.clear();   // un code ne sert qu'une fois
    Notification n("MOT_DE_PASSE",
                   QString("Mot de passe réinitialisé par e-mail : %1 (%2)").arg(compte.nomComplet(), compte.getLogin()),
                   compte.getLogin());
    n.ajouter();
    accept();
}
