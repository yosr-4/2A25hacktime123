#include "verificationemail.h"
#include "smtp.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

static const int VALIDITE_MINUTES = 10;
static const int ESSAIS_MAX = 3;

VerificationEmail::VerificationEmail(const QString &email, const QString &prenom, QWidget *parent)
    : QDialog(parent), email(email), prenom(prenom)
{
    setWindowTitle("Vérification de l'adresse e-mail");
    setMinimumWidth(440);
    setStyleSheet(
        "QDialog { background: white; }"
        "QLabel { color: #0f1a38; }"
        "QLabel#titre { font-size: 15pt; font-weight: bold; }"
        "QLabel#aide { color: #5a6782; }"
        "QLabel#erreur { color: #d33a3a; font-weight: bold; }"
        "QLineEdit { border: 1px solid #d5dcea; border-radius: 8px; padding: 10px 12px; background: #f6f8fc;"
        "            font-size: 16pt; letter-spacing: 6px; }"
        "QLineEdit:focus { border: 1px solid #1a5ae8; background: white; }"
        "QPushButton { border-radius: 8px; padding: 9px 16px; font-weight: bold; }"
        "QPushButton#principal { background: #1a5ae8; color: white; border: none; }"
        "QPushButton#secondaire { background: white; color: #1a5ae8; border: 1px solid #1a5ae8; }");

    QVBoxLayout *l = new QVBoxLayout(this);
    l->setContentsMargins(26, 22, 26, 22);
    l->setSpacing(10);

    QLabel *titre = new QLabel("📩  Vérification de l'e-mail");
    titre->setObjectName("titre");
    info = new QLabel;
    info->setObjectName("aide");
    info->setWordWrap(true);
    saisieCode = new QLineEdit;
    saisieCode->setPlaceholderText("Code à 6 chiffres");
    saisieCode->setMaxLength(6);
    saisieCode->setAlignment(Qt::AlignCenter);
    saisieCode->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,6}"), saisieCode));
    erreur = new QLabel;
    erreur->setObjectName("erreur");
    erreur->setWordWrap(true);
    erreur->hide();

    QPushButton *annuler = new QPushButton("Annuler");
    annuler->setObjectName("secondaire");
    QPushButton *renvoi = new QPushButton("Renvoyer le code");
    renvoi->setObjectName("secondaire");
    QPushButton *valider = new QPushButton("Vérifier et enregistrer");
    valider->setObjectName("principal");
    valider->setDefault(true);
    for (QPushButton *b : {annuler, renvoi, valider})
        b->setCursor(Qt::PointingHandCursor);
    QHBoxLayout *boutons = new QHBoxLayout;
    boutons->addWidget(annuler);
    boutons->addWidget(renvoi);
    boutons->addStretch();
    boutons->addWidget(valider);

    l->addWidget(titre);
    l->addWidget(info);
    l->addWidget(saisieCode);
    l->addWidget(erreur);
    l->addStretch();
    l->addLayout(boutons);

    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
    connect(renvoi, &QPushButton::clicked, this, &VerificationEmail::renvoyer);
    connect(valider, &QPushButton::clicked, this, &VerificationEmail::verifier);
    connect(saisieCode, &QLineEdit::returnPressed, this, &VerificationEmail::verifier);
}

void VerificationEmail::afficherErreur(const QString &texte)
{
    erreur->setText(texte);
    erreur->setVisible(!texte.isEmpty());
}

bool VerificationEmail::envoyerCode(QString *messageErreur)
{
    code = QString::number(QRandomGenerator::global()->bounded(100000, 1000000));
    expiration = QDateTime::currentDateTime().addSecs(VALIDITE_MINUTES * 60);
    essais = 0;

    const QString texte = QString("Bonjour %1,\n\nUn compte HackTime est en cours de création avec cette adresse "
                                  "e-mail.\n\nCode de vérification : %2\n\nCe code est valable %3 minutes. "
                                  "Si vous n'êtes pas concerné(e), ignorez cet e-mail.\n\nL'équipe HackTime")
                              .arg(prenom, code).arg(VALIDITE_MINUTES);
    const QString html = Smtp::htmlCode(
        "HackTime - vérification de votre adresse e-mail", "✅&nbsp; Vérification de l'adresse e-mail", prenom,
        QString("Un compte HackTime est en cours de création pour vous avec l'adresse "
                "<strong style=\"color:#0f1a38;\">%1</strong>. Communiquez ce code à la personne qui crée votre "
                "compte pour confirmer que cette adresse vous appartient&nbsp;:").arg(email.toHtmlEscaped()),
        code, VALIDITE_MINUTES,
        "<strong>Vous n'êtes pas concerné(e)&nbsp;?</strong> Ignorez simplement cet e-mail : aucun compte "
        "ne sera créé sans ce code.");

    QApplication::setOverrideCursor(Qt::WaitCursor);
    Smtp smtp;
    const bool envoye = smtp.envoyer(email, "HackTime - vérification de votre adresse e-mail", texte, html);
    QApplication::restoreOverrideCursor();
    if (!envoye) {
        code.clear();
        if (messageErreur)
            *messageErreur = smtp.derniereErreur();
        return false;
    }
    info->setText(QString("Un code à 6 chiffres vient d'être envoyé à <b>%1</b>. Demandez-le à %2 et saisissez-le "
                          "ci-dessous pour confirmer l'adresse (valable %3 minutes).")
                      .arg(email.toHtmlEscaped(), prenom.toHtmlEscaped())
                      .arg(VALIDITE_MINUTES));
    saisieCode->clear();
    saisieCode->setFocus();
    afficherErreur(QString());
    return true;
}

void VerificationEmail::renvoyer()
{
    QString message;
    if (!envoyerCode(&message))
        afficherErreur("Adresse e-mail incorrecte : le code n'a pas pu être envoyé.\n" + message);
}

void VerificationEmail::verifier()
{
    if (code.isEmpty()) {
        afficherErreur("Demandez un nouveau code avec « Renvoyer le code ».");
        return;
    }
    if (QDateTime::currentDateTime() > expiration) {
        code.clear();
        afficherErreur("Ce code a expiré : cliquez sur « Renvoyer le code ».");
        return;
    }
    if (saisieCode->text() != code) {
        ++essais;
        if (essais >= ESSAIS_MAX) {
            code.clear();
            afficherErreur("Code incorrect 3 fois : cliquez sur « Renvoyer le code ».");
        } else {
            afficherErreur(QString("Code incorrect (%1 essai(s) restant(s)).").arg(ESSAIS_MAX - essais));
        }
        saisieCode->selectAll();
        return;
    }
    code.clear();   // un code ne sert qu'une fois
    accept();
}
