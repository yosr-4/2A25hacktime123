#include "smtp.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDnsLookup>
#include <QEventLoop>
#include <QTimer>
#include <QFile>
#include <QSettings>

// smtp.ini est cherché à côté de l'exécutable, puis dans le dossier du projet
static QString cheminConfiguration()
{
    const QStringList dossiers = QStringList() << QCoreApplication::applicationDirPath()
                                               << QCoreApplication::applicationDirPath() + "/.."
                                               << QString(DOSSIER_PROJET);
    for (int i = 0; i < dossiers.size(); ++i) {
        const QString chemin = QDir(dossiers.at(i)).filePath("smtp.ini");
        if (QFile::exists(chemin))
            return chemin;
    }
    return QString();
}

Smtp::Smtp()
    : serveur("smtp.gmail.com"), port(465), nomExpediteur("HackTime")
{
    const QString chemin = cheminConfiguration();
    if (chemin.isEmpty())
        return;
    QSettings config(chemin, QSettings::IniFormat);
    serveur = config.value("smtp/serveur", serveur).toString();
    port = config.value("smtp/port", port).toInt();
    adresse = config.value("smtp/adresse").toString().trimmed();
    motDePasse = config.value("smtp/mot_de_passe").toString().remove(' ');
    nomExpediteur = config.value("smtp/nom", nomExpediteur).toString();
}

bool Smtp::estConfigure() const
{
    return !adresse.isEmpty() && !motDePasse.isEmpty();
}

// Réponse du serveur : une ou plusieurs lignes « 250-... », la dernière est « 250 ... »
bool Smtp::lireReponse(int codeAttendu)
{
    QString derniere;
    while (true) {
        while (!socket.canReadLine()) {
            if (!socket.waitForReadyRead(10000)) {
                erreur = "Le serveur e-mail ne répond pas.";
                return false;
            }
        }
        derniere = QString::fromUtf8(socket.readLine()).trimmed();
        if (derniere.size() < 4 || derniere.at(3) != '-')
            break;
    }
    if (derniere.left(3).toInt() != codeAttendu) {
        erreur = "Réponse du serveur e-mail : " + derniere;
        return false;
    }
    return true;
}

bool Smtp::commande(const QString &ligne, int codeAttendu)
{
    socket.write(ligne.toUtf8() + "\r\n");
    return lireReponse(codeAttendu);
}

// Corps encodé en base64 (accents), découpé en lignes de 76 caractères
static QByteArray base64Decoupe(const QString &contenu)
{
    const QByteArray brut = contenu.toUtf8().toBase64();
    QByteArray resultat;
    for (int i = 0; i < brut.size(); i += 76)
        resultat += brut.mid(i, 76) + "\r\n";
    return resultat;
}

bool Smtp::envoyer(const QString &destinataire, const QString &sujet, const QString &texte, const QString &html)
{
    erreur.clear();
    if (!estConfigure()) {
        erreur = "Envoi d'e-mails non configuré : remplissez smtp.ini (adresse et mot de passe d'application).";
        return false;
    }

    socket.connectToHostEncrypted(serveur, quint16(port));
    if (!socket.waitForEncrypted(15000)) {
        erreur = "Connexion au serveur e-mail impossible : " + socket.errorString();
        return false;
    }

    QByteArray message =
        "From: =?UTF-8?B?" + nomExpediteur.toUtf8().toBase64() + "?= <" + adresse.toUtf8() + ">\r\n"
        "To: <" + destinataire.toUtf8() + ">\r\n"
        "Subject: =?UTF-8?B?" + sujet.toUtf8().toBase64() + "?=\r\n"
        "Date: " + QDateTime::currentDateTime().toString(Qt::RFC2822Date).toUtf8() + "\r\n"
        "MIME-Version: 1.0\r\n";
    if (html.isEmpty()) {
        message += "Content-Type: text/plain; charset=UTF-8\r\n"
                   "Content-Transfer-Encoding: base64\r\n"
                   "\r\n" + base64Decoupe(texte);
    } else {
        // deux versions du même message : le client e-mail affiche la plus riche qu'il sait lire
        const QByteArray separation = "HackTime-" + QByteArray::number(QDateTime::currentMSecsSinceEpoch());
        message += "Content-Type: multipart/alternative; boundary=\"" + separation + "\"\r\n"
                   "\r\n"
                   "--" + separation + "\r\n"
                   "Content-Type: text/plain; charset=UTF-8\r\n"
                   "Content-Transfer-Encoding: base64\r\n"
                   "\r\n" + base64Decoupe(texte) +
                   "--" + separation + "\r\n"
                   "Content-Type: text/html; charset=UTF-8\r\n"
                   "Content-Transfer-Encoding: base64\r\n"
                   "\r\n" + base64Decoupe(html) +
                   "--" + separation + "--\r\n";
    }

    const bool ok = lireReponse(220)
        && commande("EHLO hacktime", 250)
        && commande("AUTH LOGIN", 334)
        && commande(QString::fromLatin1(adresse.toUtf8().toBase64()), 334)
        && commande(QString::fromLatin1(motDePasse.toUtf8().toBase64()), 235)
        && commande("MAIL FROM:<" + adresse + ">", 250)
        && commande("RCPT TO:<" + destinataire + ">", 250)
        && commande("DATA", 354);
    bool envoye = false;
    if (ok) {
        socket.write(message);
        envoye = commande(".", 250);
    }
    if (!ok && erreur.contains("535"))
        erreur = "Gmail refuse l'identification : vérifiez l'adresse et le mot de passe d'application dans smtp.ini.";

    socket.write("QUIT\r\n");
    socket.waitForBytesWritten(2000);
    socket.disconnectFromHost();
    return envoye;
}

bool Smtp::domaineRecoitEmails(const QString &email, QString *erreur)
{
    const QString domaine = email.section('@', 1).trimmed().toLower();
    QDnsLookup dns(QDnsLookup::MX, domaine);
    QEventLoop boucle;
    QObject::connect(&dns, &QDnsLookup::finished, &boucle, &QEventLoop::quit);
    QTimer::singleShot(6000, &boucle, &QEventLoop::quit);
    dns.lookup();
    boucle.exec();

    QString message;
    if (!dns.isFinished()) {
        dns.abort();
        message = "le domaine « " + domaine + " » n'a pas pu être vérifié (pas de connexion Internet ?).";
    } else if (dns.error() != QDnsLookup::NoError || dns.mailExchangeRecords().isEmpty()) {
        message = "le domaine « " + domaine + " » ne reçoit pas d'e-mails.";
    }
    if (erreur)
        *erreur = message;
    return message.isEmpty();
}

QString Smtp::htmlCode(const QString &titre, const QString &badge, const QString &prenom, const QString &intro,
                       const QString &code, int validiteMinutes, const QString &avertissement)
{
    QFile modele(":/employes/emails/modele_code.html");
    if (!modele.open(QIODevice::ReadOnly))
        return QString();

    QString chiffres;   // une case par chiffre du code
    for (int i = 0; i < code.size(); ++i) {
        chiffres += QString("<td class=\"chiffre\" align=\"center\" style=\"width:44px;height:56px;"
                            "background:#ffffff;border:1px solid #c9d8ff;border-radius:10px;font-size:30px;"
                            "font-weight:800;color:#1a5ae8;\">%1</td>").arg(code.at(i));
        if (i < code.size() - 1)
            chiffres += "<td style=\"width:8px;\">&nbsp;</td>";
    }
    QString html = QString::fromUtf8(modele.readAll());
    html.replace("{{TITRE}}", titre.toHtmlEscaped())
        .replace("{{BADGE}}", badge)
        .replace("{{PRENOM}}", prenom.toHtmlEscaped())
        .replace("{{INTRO}}", intro)
        .replace("{{AVERTISSEMENT}}", avertissement)
        .replace("{{CODE}}", code)
        .replace("{{CHIFFRES}}", chiffres)
        .replace("{{VALIDITE}}", QString::number(validiteMinutes))
        .replace("{{DATE}}", QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm"))
        .replace("{{ANNEE}}", QString::number(QDate::currentDate().year()));
    return html;
}
