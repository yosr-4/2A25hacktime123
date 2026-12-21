#include "smtpclient.h"

#include <QSettings>
#include <QDateTime>
#include <QLocale>
#include <QHostInfo>

ConfigSmtp ConfigSmtp::charger()
{
    QSettings s("HackTime", "Participants");
    ConfigSmtp c;
    c.serveur       = s.value("smtp/serveur", c.serveur).toString();
    c.port          = s.value("smtp/port", c.port).toInt();
    c.securite      = s.value("smtp/securite", c.securite).toString();
    c.utilisateur   = s.value("smtp/utilisateur").toString();
    c.motDePasse    = s.value("smtp/motdepasse").toString();
    c.nomExpediteur = s.value("smtp/nom", c.nomExpediteur).toString();
    return c;
}

void ConfigSmtp::enregistrer() const
{
    QSettings s("HackTime", "Participants");
    s.setValue("smtp/serveur", serveur);
    s.setValue("smtp/port", port);
    s.setValue("smtp/securite", securite);
    s.setValue("smtp/utilisateur", utilisateur);
    s.setValue("smtp/motdepasse", motDePasse);
    s.setValue("smtp/nom", nomExpediteur);
}

// Lit une réponse SMTP (éventuellement sur plusieurs lignes « 250-... ») ; retourne le code, ou -1 si erreur
int SmtpClient::lireReponse(QString *texte)
{
    int code = -1;
    QString tout;
    while (true) {
        while (!m_socket.canReadLine()) {
            if (!m_socket.waitForReadyRead(20000)) {
                if (texte) *texte = "Délai dépassé : le serveur ne répond pas.";
                return -1;
            }
        }
        const QString ligne = QString::fromUtf8(m_socket.readLine()).trimmed();
        tout += ligne + "\n";
        if (ligne.size() >= 3) code = ligne.left(3).toInt();
        if (ligne.size() < 4 || ligne.at(3) != '-') break;
    }
    if (texte) *texte = tout.trimmed();
    return code;
}

bool SmtpClient::commande(const QString &ligne, int attendu, QString *erreur)
{
    m_socket.write(ligne.toUtf8() + "\r\n");
    if (!m_socket.waitForBytesWritten(15000)) {
        if (erreur) *erreur = "Envoi impossible vers le serveur.";
        return false;
    }
    QString rep;
    const int code = lireReponse(&rep);
    if (code != attendu) {
        if (erreur) *erreur = rep.isEmpty() ? QString("Réponse inattendue du serveur.") : rep;
        return false;
    }
    return true;
}

bool SmtpClient::ouvrir(QString *erreur)
{
    QString rep;
    if (m_cfg.securite == "SSL") {
        m_socket.connectToHostEncrypted(m_cfg.serveur, quint16(m_cfg.port));
        if (!m_socket.waitForEncrypted(20000)) {
            if (erreur) *erreur = "Connexion sécurisée impossible à " + m_cfg.serveur + " : " + m_socket.errorString();
            return false;
        }
    } else {
        m_socket.connectToHost(m_cfg.serveur, quint16(m_cfg.port));
        if (!m_socket.waitForConnected(20000)) {
            if (erreur) *erreur = "Connexion impossible à " + m_cfg.serveur + " : " + m_socket.errorString();
            return false;
        }
    }
    if (lireReponse(&rep) != 220) {
        if (erreur) *erreur = "Le serveur a refusé la connexion : " + rep;
        return false;
    }
    if (!commande("EHLO hacktime.local", 250, erreur)) return false;

    if (m_cfg.securite == "STARTTLS") {
        if (!commande("STARTTLS", 220, erreur)) return false;
        m_socket.startClientEncryption();
        if (!m_socket.waitForEncrypted(20000)) {
            if (erreur) *erreur = "Chiffrement STARTTLS impossible : " + m_socket.errorString();
            return false;
        }
        if (!commande("EHLO hacktime.local", 250, erreur)) return false;
    }

    if (!commande("AUTH LOGIN", 334, erreur)) return false;
    if (!commande(QString::fromLatin1(m_cfg.utilisateur.toUtf8().toBase64()), 334, erreur)) return false;
    QString e2;
    if (!commande(QString::fromLatin1(m_cfg.motDePasse.toUtf8().toBase64()), 235, &e2)) {
        if (erreur) {
            QString msg = "Identifiants refusés par le serveur.";
            if (m_cfg.serveur.contains("gmail", Qt::CaseInsensitive))
                msg += " Gmail n'accepte PAS le mot de passe habituel du compte : il faut un « mot de passe d'application » "
                       "de 16 lettres (Compte Google → Sécurité → Validation en 2 étapes → Mots de passe d'application).";
            else
                msg += " Vérifiez l'adresse e-mail et le mot de passe.";
            *erreur = msg + "\n\nRéponse du serveur : " + e2.simplified();
        }
        return false;
    }
    return true;
}

static QString sujetEncode(const QString &sujet)
{
    // « encoded-words » de 10 caractères maximum, séparés par un repli de ligne
    QStringList mots;
    for (int i = 0; i < sujet.size(); i += 10)
        mots << "=?UTF-8?B?" + QString::fromLatin1(sujet.mid(i, 10).toUtf8().toBase64()) + "?=";
    return mots.join("\r\n ");
}

bool SmtpClient::envoyer(const QString &destinataire, const QString &sujet, const QString &corps, QString *erreur)
{
    if (!commande("MAIL FROM:<" + m_cfg.utilisateur + ">", 250, erreur)) return false;
    if (!commande("RCPT TO:<" + destinataire + ">", 250, erreur)) return false;
    if (!commande("DATA", 354, erreur)) return false;

    const QString nom = m_cfg.nomExpediteur.isEmpty() ? QString("HackTime") : m_cfg.nomExpediteur;
    QByteArray msg;
    msg += "From: " + sujetEncode(nom).toUtf8() + " <" + m_cfg.utilisateur.toUtf8() + ">\r\n";
    msg += "To: <" + destinataire.toUtf8() + ">\r\n";
    msg += "Subject: " + sujetEncode(sujet).toUtf8() + "\r\n";
    msg += "Date: " + QLocale::c().toString(QDateTime::currentDateTimeUtc(), "ddd, dd MMM yyyy HH:mm:ss").toUtf8() + " +0000\r\n";
    msg += "MIME-Version: 1.0\r\n";
    msg += "Content-Type: text/plain; charset=UTF-8\r\n";
    msg += "Content-Transfer-Encoding: base64\r\n\r\n";
    const QByteArray b64 = corps.toUtf8().toBase64();
    for (int i = 0; i < b64.size(); i += 76) msg += b64.mid(i, 76) + "\r\n";
    msg += ".\r\n";

    m_socket.write(msg);
    if (!m_socket.waitForBytesWritten(30000)) {
        if (erreur) *erreur = "Envoi du message impossible.";
        return false;
    }
    QString rep;
    if (lireReponse(&rep) != 250) {
        if (erreur) *erreur = "Message refusé : " + rep;
        return false;
    }
    return true;
}

void SmtpClient::fermer()
{
    if (m_socket.state() == QAbstractSocket::ConnectedState) {
        m_socket.write("QUIT\r\n");
        m_socket.waitForBytesWritten(2000);
        m_socket.disconnectFromHost();
        if (m_socket.state() != QAbstractSocket::UnconnectedState) m_socket.waitForDisconnected(2000);
    }
}
