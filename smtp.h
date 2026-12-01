#ifndef SMTP_H
#define SMTP_H

#include <QSslSocket>
#include <QString>

// Envoi d'e-mails par SMTP (Gmail : smtp.gmail.com, port 465, connexion SSL).
// L'adresse et le mot de passe d'application sont lus dans smtp.ini
// (fichier local, non publié sur GitHub ; modèle : smtp.example.ini).
class Smtp
{
public:
    Smtp();

    bool estConfigure() const;
    // texte : version simple ; html (facultatif) : version mise en forme (multipart/alternative)
    bool envoyer(const QString &destinataire, const QString &sujet, const QString &texte,
                 const QString &html = QString());
    QString derniereErreur() const { return erreur; }

    // le domaine de l'adresse possède-t-il un serveur de messagerie (enregistrement DNS MX) ?
    static bool domaineRecoitEmails(const QString &email, QString *erreur = nullptr);
    // e-mail HTML « code à 6 chiffres » (modèle emails/modele_code.html, dans employes.qrc)
    static QString htmlCode(const QString &titre, const QString &badge, const QString &prenom,
                            const QString &intro, const QString &code, int validiteMinutes,
                            const QString &avertissement);

private:
    bool lireReponse(int codeAttendu);
    bool commande(const QString &ligne, int codeAttendu);

    QString serveur;
    int port;
    QString adresse;        // compte Gmail expéditeur
    QString motDePasse;     // mot de passe d'application Gmail
    QString nomExpediteur;
    QSslSocket socket;
    QString erreur;
};

#endif // SMTP_H
