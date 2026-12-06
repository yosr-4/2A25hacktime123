#ifndef SMTPCLIENT_H
#define SMTPCLIENT_H

#include <QString>
#include <QSslSocket>

// Paramètres d'envoi (enregistrés sur l'ordinateur, par QSettings)
struct ConfigSmtp {
    QString serveur = "smtp.gmail.com";
    int     port = 465;
    QString securite = "SSL";              // "SSL" (port 465), "STARTTLS" (port 587) ou "AUCUNE" (tests)
    QString utilisateur;                   // adresse e-mail de l'expéditeur
    QString motDePasse;                    // pour Gmail : « mot de passe d'application »
    QString nomExpediteur = "HackTime";

    bool valide() const { return !serveur.isEmpty() && port > 0 && !utilisateur.isEmpty() && !motDePasse.isEmpty(); }
    static ConfigSmtp charger();
    void enregistrer() const;
};

// Client SMTP minimal (bloquant) : une connexion, plusieurs messages texte UTF-8.
class SmtpClient {
public:
    explicit SmtpClient(const ConfigSmtp &config) : m_cfg(config) {}
    bool ouvrir(QString *erreur);
    bool envoyer(const QString &destinataire, const QString &sujet, const QString &corps, QString *erreur);
    void fermer();

private:
    int  lireReponse(QString *texte);
    bool commande(const QString &ligne, int attendu, QString *erreur);

    ConfigSmtp m_cfg;
    QSslSocket m_socket;
};

#endif
