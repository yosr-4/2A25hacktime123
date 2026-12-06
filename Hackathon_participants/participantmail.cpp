#include "participantmail.h"
#include "participant.h"
#include "smtpclient.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QComboBox>
#include <QListWidget>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QMessageBox>
#include <QGuiApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QUrl>
#include <QRegularExpression>
#include <QSet>
#include <QMap>
#include <QFrame>
#include <QTabWidget>
#include <QTextEdit>
#include <QProgressDialog>
#include <QApplication>
#include <QPixmap>
#include <QPainter>
#include <QIcon>
#include <QFormLayout>
#include <QSpinBox>

namespace {

struct Modele {
    QString cle;
    QString titre;     // libellé dans la liste
    QString sujet;
    QString corps;
    QString aide;      // à qui l'envoyer
    bool relance = false;
};

QList<Modele> modeles()
{
    QList<Modele> m;
    m.append({"bienvenue", "Bienvenue : confirmation d'inscription",
        "HackTime - Confirmation de votre inscription",
        "Bonjour {prenom},\n\n"
        "Votre inscription au hackathon HackTime est bien enregistrée.\n"
        "Compétence principale : {competence} (niveau {niveau})\n"
        "Compétition : {competition}\n\n"
        "Vous serez prochainement affecté(e) à une équipe de 4 à 6 participants ayant la même compétence que vous.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : nouveaux inscrits.", false});
    m.append({"affectation", "Affectation à une équipe",
        "HackTime - Vous avez rejoint {equipe}",
        "Bonjour {prenom},\n\n"
        "Bonne nouvelle : vous faites partie de {equipe} (compétence : {competence}).\n\n"
        "Membres de l'équipe :\n{membres}\n\n"
        "Prenez contact avec vos coéquipiers dès maintenant pour préparer le hackathon.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants « Affecté ». Un brouillon individuel donne la liste des membres.", false});
    m.append({"incomplete", "Équipe incomplète : il manque des membres",
        "HackTime - Votre équipe n'est pas encore complète",
        "Bonjour {prenom},\n\n"
        "{equipe} compte actuellement moins de 4 membres. Une équipe doit avoir au minimum 4 et au maximum 6 participants.\n"
        "Invitez des personnes de votre domaine ({competence}) ou répondez-nous pour que nous complétions l'équipe.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : membres d'équipes de moins de 4 personnes.", false});
    m.append({"profil", "Compléter le profil (compétence et niveau)",
        "HackTime - Merci de compléter votre profil",
        "Bonjour {prenom},\n\n"
        "Votre profil est incomplet : nous avons besoin de votre compétence principale et de votre niveau "
        "pour vous placer dans la bonne équipe.\n"
        "Merci de répondre à ce message avec ces informations.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants sans équipe.", false});
    m.append({"valide", "Félicitations : participation validée",
        "HackTime - Votre participation est validée",
        "Bonjour {prenom},\n\n"
        "Félicitations ! Votre participation au hackathon HackTime est validée.\n"
        "Équipe : {equipe} - Compétence : {competence}\n\n"
        "Les prochaines informations (horaires, lieu, matériel) vous seront communiquées très bientôt.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants « Validé ».", false});
    m.append({"preparation", "Préparation du hackathon (rappel pratique)",
        "HackTime - Rappel : préparez votre hackathon",
        "Bonjour {prenom},\n\n"
        "Le hackathon approche. Quelques rappels :\n"
        "- Apportez votre ordinateur, votre chargeur et votre carte d'étudiant.\n"
        "- Installez à l'avance vos outils de travail ({competence}).\n"
        "- Retrouvez votre équipe ({equipe}) avant le début de l'événement.\n\n"
        "À très bientôt,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants validés.", false});
    m.append({"certificat", "Certificat de participation disponible",
        "HackTime - Votre certificat de participation",
        "Bonjour {prenom},\n\n"
        "Merci d'avoir participé au hackathon HackTime avec {equipe} dans la compétition « {competition} ».\n"
        "Votre certificat de participation est prêt : il est joint à ce message (pensez à joindre le PDF "
        "généré avec « Certificat » avant d'envoyer).\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants « Validé ». Générez d'abord le certificat PDF, puis joignez-le au brouillon.", false});
    m.append({"relance", "Relance : finaliser l'inscription",
        "HackTime - Rappel : finalisez votre participation au hackathon",
        "Bonjour {prenom},\n\n"
        "Nous avons remarqué que votre inscription au hackathon n'est pas finalisée "
        "(équipe non attribuée, profil incomplet ou statut en attente).\n"
        "Merci de nous répondre ou de compléter votre profil dans les plus brefs délais afin de conserver votre place.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants à surveiller / à risque. Le compteur de relances peut être incrémenté.", true});
    m.append({"inactif", "Avertissement avant désactivation",
        "HackTime - Dernier rappel avant désactivation de votre inscription",
        "Bonjour {prenom},\n\n"
        "Malgré nos relances, nous n'avons pas de réponse de votre part. Sans retour de votre côté, "
        "votre inscription sera marquée « Inactif » et votre place pourra être attribuée à un autre participant.\n\n"
        "Répondez à ce message pour la conserver.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : participants ayant déjà reçu 2 relances.", true});
    m.append({"remerciement", "Remerciement et questionnaire de satisfaction",
        "HackTime - Merci pour votre participation",
        "Bonjour {prenom},\n\n"
        "Merci d'avoir participé au hackathon HackTime ({competition}).\n"
        "Votre avis nous intéresse : répondez à ce message avec une note de 1 à 5 et vos suggestions pour améliorer les prochaines éditions.\n\n"
        "Cordialement,\nL'équipe d'organisation HackTime",
        "Destinataires conseillés : tous les participants, après l'événement.", false});
    m.append({"libre", "Message libre",
        "HackTime - Information",
        "Bonjour {prenom},\n\n\n\nCordialement,\nL'équipe d'organisation HackTime",
        "Écrivez votre propre message.", false});
    return m;
}

bool emailOk(const QString &e)
{
    static const QRegularExpression re("^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$");
    return re.match(e.trimmed()).hasMatch();
}

QString competenceAffiche(const InfoParticipant &p)
{
    return p.competence.isEmpty() ? QString("non renseignée") : Metier::libelleCompetence(p.competence);
}

// Remplace les {mots} ; p == nullptr : texte générique (plusieurs destinataires dans un seul message)
QString rendre(QString texte, const InfoParticipant *p, const QList<InfoParticipant> &tous)
{
    QString equipe = "votre équipe", membres = "(liste fournie dans les brouillons individuels)";
    QString prenom, comp = "votre domaine", competition = "votre compétition", niveau = "";
    if (p) {
        prenom = p->prenom;
        comp = competenceAffiche(*p);
        competition = p->competition.isEmpty() ? comp : p->competition;
        niveau = Metier::libelleNiveau(p->niveau).toLower();
        if (p->aEquipe()) {
            equipe = QString("l'équipe n° %1").arg(p->idEquipe);
            QStringList l;
            for (const InfoParticipant &m : tous)
                if (m.idEquipe == p->idEquipe)
                    l << QString("- %1 (%2)").arg(m.nomComplet(), competenceAffiche(m));
            membres = l.join("\n");
        } else {
            equipe = "votre future équipe";
            membres = "(aucune équipe pour l'instant)";
        }
    }
    texte.replace("{prenom}", prenom);
    texte.replace("{equipe}", equipe);
    texte.replace("{membres}", membres);
    texte.replace("{competence}", comp);
    texte.replace("{competition}", competition);
    texte.replace("{niveau}", niveau.isEmpty() ? QString("choisi") : niveau);
    texte.replace("Bonjour ,", "Bonjour,");
    texte.replace("Bonjour  ,", "Bonjour,");
    return texte;
}

QString urlMailto(const QStringList &destinataires, const QString &sujet, const QString &corps)
{
    QString url = "mailto:?subject=" + QString::fromUtf8(QUrl::toPercentEncoding(sujet));
    if (!destinataires.isEmpty())
        url += "&bcc=" + QString::fromUtf8(QUrl::toPercentEncoding(destinataires.join(","), "@,"));
    url += "&body=" + QString::fromUtf8(QUrl::toPercentEncoding(corps));
    return url;
}

const char *kStyle =
    "QDialog { background-color: #eef2f7; }"
    "QFrame#carte { background-color: #ffffff; border: 1px solid #dbe3ee; border-radius: 12px; }"
    "QLabel#titreCarte { font-size: 14px; font-weight: bold; color: #0d1b2a; }"
    "QLabel { color: #1e293b; }"
    "QListWidget, QTextEdit, QPlainTextEdit, QLineEdit, QComboBox, QSpinBox { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 8px; padding: 6px; color: #0f172a; selection-background-color: #dbeafe; selection-color: #0f172a; }"
    "QComboBox:hover, QLineEdit:focus, QPlainTextEdit:focus, QListWidget:focus { border: 1px solid #2563eb; }"
    "QListWidget::item { padding: 6px 4px; border-bottom: 1px solid #f1f5f9; }"
    "QListWidget::item:hover { background: #f1f5f9; }"
    "QTabWidget::pane { border: 1px solid #cbd5e1; border-radius: 8px; background: #ffffff; top: -1px; }"
    "QTabBar::tab { background: #e2e8f0; color: #475569; padding: 7px 16px; border-top-left-radius: 8px; border-top-right-radius: 8px; margin-right: 3px; font-weight: 600; }"
    "QTabBar::tab:selected { background: #2563eb; color: #ffffff; }"
    "QPushButton { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 8px; padding: 8px 16px; font-weight: 600; color: #0f172a; }"
    "QPushButton:hover { background: #f1f5f9; border-color: #94a3b8; }"
    "QPushButton#envoyer { background: #16a34a; color: #ffffff; border: none; font-size: 13px; padding: 10px 22px; }"
    "QPushButton#envoyer:hover { background: #15803d; }"
    "QPushButton#secondaire { background: #eff6ff; color: #1d4ed8; border: 1px solid #bfdbfe; }"
    "QPushButton#secondaire:hover { background: #dbeafe; }"
    "QCheckBox { color: #334155; }";

QIcon pastille(const QString &couleur)
{
    QPixmap pm(14, 14);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(couleur));
    p.setPen(Qt::NoPen);
    p.drawEllipse(1, 1, 12, 12);
    return QIcon(pm);
}

QString couleurStatut(const QString &statut)
{
    if (statut == "VALIDE")  return "#16a34a";
    if (statut == "AFFECTE") return "#2563eb";
    if (statut == "INACTIF") return "#dc2626";
    return "#94a3b8";
}

QFrame *nouvelleCarte(QVBoxLayout *&contenu, const QString &titre)
{
    QFrame *f = new QFrame();
    f->setObjectName("carte");
    contenu = new QVBoxLayout(f);
    contenu->setContentsMargins(16, 14, 16, 14);
    contenu->setSpacing(8);
    QLabel *t = new QLabel(titre);
    t->setObjectName("titreCarte");
    contenu->addWidget(t);
    return f;
}

// Fenêtre des paramètres d'envoi (compte expéditeur)
void parametresEnvoi(QWidget *parent)
{
    QDialog dlg(parent);
    dlg.setWindowTitle("Paramètres d'envoi des e-mails");
    dlg.setStyleSheet(kStyle);
    dlg.setMinimumWidth(520);
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(20, 18, 20, 18);
    l->setSpacing(10);

    QLabel *intro = new QLabel("<b>Compte qui envoie les e-mails</b><br>"
        "Pour Gmail : activez la <i>validation en 2 étapes</i>, puis créez un <b>mot de passe d'application</b> "
        "(Compte Google → Sécurité → Mots de passe d'application) et collez-le ci-dessous "
        "(pas votre mot de passe habituel).");
    intro->setWordWrap(true);
    intro->setStyleSheet("color: #334155; background: #eff6ff; border: 1px solid #bfdbfe; border-radius: 8px; padding: 10px;");
    l->addWidget(intro);

    const ConfigSmtp c = ConfigSmtp::charger();
    QComboBox *preset = new QComboBox();
    preset->addItem("Gmail (smtp.gmail.com : 465, SSL)");
    preset->addItem("Outlook / Office 365 (smtp.office365.com : 587, STARTTLS)");
    preset->addItem("Personnalisé");
    QLineEdit *serveur = new QLineEdit(c.serveur);
    QSpinBox *port = new QSpinBox(); port->setRange(1, 65535); port->setValue(c.port);
    QComboBox *securite = new QComboBox();
    securite->addItem("SSL", "SSL");
    securite->addItem("STARTTLS", "STARTTLS");
    securite->addItem("Aucune (tests)", "AUCUNE");
    securite->setCurrentIndex(std::max(0, securite->findData(c.securite)));
    QLineEdit *utilisateur = new QLineEdit(c.utilisateur);
    utilisateur->setPlaceholderText("votre.adresse@gmail.com");
    QLineEdit *mdp = new QLineEdit(c.motDePasse);
    mdp->setEchoMode(QLineEdit::Password);
    mdp->setPlaceholderText("mot de passe d'application");
    QLineEdit *nom = new QLineEdit(c.nomExpediteur);

    QFormLayout *form = new QFormLayout();
    form->setSpacing(8);
    form->addRow("Modèle :", preset);
    form->addRow("Serveur SMTP :", serveur);
    form->addRow("Port :", port);
    form->addRow("Sécurité :", securite);
    form->addRow("Adresse e-mail :", utilisateur);
    form->addRow("Mot de passe :", mdp);
    form->addRow("Nom affiché :", nom);
    l->addLayout(form);

    QObject::connect(preset, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [=](int i) {
        if (i == 0) { serveur->setText("smtp.gmail.com"); port->setValue(465); securite->setCurrentIndex(0); }
        else if (i == 1) { serveur->setText("smtp.office365.com"); port->setValue(587); securite->setCurrentIndex(1); }
    });

    QLabel *etat = new QLabel();
    etat->setWordWrap(true);
    l->addWidget(etat);

    QHBoxLayout *b = new QHBoxLayout();
    QPushButton *tester = new QPushButton("Tester la connexion");
    tester->setObjectName("secondaire");
    QPushButton *ok = new QPushButton("Enregistrer");
    ok->setObjectName("envoyer");
    QPushButton *annuler = new QPushButton("Annuler");
    b->addWidget(tester);
    b->addStretch();
    b->addWidget(annuler);
    b->addWidget(ok);
    l->addLayout(b);

    auto lire = [=]() {
        ConfigSmtp n;
        n.serveur = serveur->text().trimmed();
        n.port = port->value();
        n.securite = securite->currentData().toString();
        n.utilisateur = utilisateur->text().trimmed();
        n.motDePasse = mdp->text().remove(QRegularExpression("\\s"));     // le mot de passe d'application Google s'affiche avec des espaces : on les retire
        n.nomExpediteur = nom->text().trimmed();
        return n;
    };
    QObject::connect(tester, &QPushButton::clicked, &dlg, [=]() {
        const ConfigSmtp n = lire();
        if (!n.valide()) { etat->setText("<span style='color:#b91c1c'>Remplissez le serveur, l'adresse et le mot de passe.</span>"); return; }
        if (n.serveur.contains("gmail", Qt::CaseInsensitive) && n.motDePasse.size() != 16) {
            etat->setText(QString("<span style='color:#b91c1c'><b>Ce n'est pas un mot de passe d'application.</b> Il en faut un de 16 lettres "
                                  "(le vôtre fait %1 caractères) : Compte Google → Sécurité → Validation en 2 étapes → Mots de passe d'application.</span>")
                              .arg(n.motDePasse.size()));
            return;
        }
        QApplication::setOverrideCursor(Qt::WaitCursor);
        SmtpClient cl(n);
        QString err;
        const bool okc = cl.ouvrir(&err);
        cl.fermer();
        QApplication::restoreOverrideCursor();
        etat->setText(okc ? "<span style='color:#15803d'><b>Connexion réussie.</b> Vous pouvez enregistrer.</span>"
                          : "<span style='color:#b91c1c'><b>Échec :</b> " + err.toHtmlEscaped() + "</span>");
    });
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&, lire]() {
        const ConfigSmtp n = lire();
        if (!n.valide()) {
            QMessageBox::warning(&dlg, "Paramètres", "Remplissez le serveur, l'adresse e-mail et le mot de passe.");
            return;
        }
        n.enregistrer();
        dlg.accept();
    });
    QObject::connect(annuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.exec();
}

} // namespace

bool envoyerEmailsParticipants(QWidget *parent, const QStringList &idsPreselection, const QString &modeleInitial)
{
    const QList<InfoParticipant> tous = Participant::lister();
    if (tous.isEmpty()) {
        QMessageBox::information(parent, "E-mails", "Aucun participant dans la base.");
        return false;
    }
    const QList<Modele> liste = modeles();
    bool modifie = false;

    QDialog dlg(parent);
    dlg.setWindowTitle("E-mails aux participants");
    dlg.resize(1040, 700);
    dlg.setStyleSheet(kStyle);
    QVBoxLayout *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ---------------- bandeau ----------------
    QFrame *bandeau = new QFrame();
    bandeau->setStyleSheet("QFrame { background-color: #0d1b2a; }");
    QVBoxLayout *bl = new QVBoxLayout(bandeau);
    bl->setContentsMargins(24, 16, 24, 14);
    bl->setSpacing(2);
    QLabel *titre = new QLabel("✉  E-mails aux participants");
    titre->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: bold; background: transparent;");
    QLabel *sous = new QLabel("Choisissez les destinataires et un modèle de message, puis envoyez directement depuis HackTime.");
    sous->setStyleSheet("color: #cbd5e1; font-size: 12px; background: transparent;");
    bl->addWidget(titre);
    bl->addWidget(sous);
    racine->addWidget(bandeau);
    QFrame *filet = new QFrame();
    filet->setFixedHeight(3);
    filet->setStyleSheet("background-color: #f97316;");
    racine->addWidget(filet);

    QHBoxLayout *corpsLayout = new QHBoxLayout();
    corpsLayout->setContentsMargins(16, 14, 16, 8);
    corpsLayout->setSpacing(14);
    racine->addLayout(corpsLayout, 1);

    // ---------------- carte gauche : destinataires ----------------
    QVBoxLayout *gauche = nullptr;
    QFrame *carteG = nouvelleCarte(gauche, "①  Destinataires");
    corpsLayout->addWidget(carteG, 4);
    QComboBox *filtre = new QComboBox();
    filtre->addItem("Tous les participants", "tous");
    filtre->addItem("Sans équipe", "sans");
    filtre->addItem("Inscrits (non affectés)", "INSCRIT");
    filtre->addItem("Affectés", "AFFECTE");
    filtre->addItem("Validés", "VALIDE");
    filtre->addItem("Inactifs", "INACTIF");
    filtre->addItem("Équipes incomplètes (< 4 membres)", "incomplete");
    filtre->addItem("À surveiller / à risque (engagement)", "risque");
    QSet<QString> vues;
    for (const InfoParticipant &p : tous)
        if (!p.competence.isEmpty() && !vues.contains(p.competence)) {
            vues.insert(p.competence);
            filtre->addItem("Compétence : " + Metier::libelleCompetence(p.competence), "comp:" + p.competence);
        }
    gauche->addWidget(filtre);
    QLineEdit *recherche = new QLineEdit();
    recherche->setPlaceholderText("🔍  Rechercher : nom, prénom, e-mail, téléphone, compétence...");
    recherche->setClearButtonEnabled(true);
    gauche->addWidget(recherche);

    QListWidget *destinataires = new QListWidget();
    destinataires->setIconSize(QSize(14, 14));
    gauche->addWidget(destinataires, 1);

    QHBoxLayout *ligneCoche = new QHBoxLayout();
    QPushButton *btnTout = new QPushButton("Tout cocher");
    QPushButton *btnRien = new QPushButton("Tout décocher");
    ligneCoche->addWidget(btnTout);
    ligneCoche->addWidget(btnRien);
    gauche->addLayout(ligneCoche);
    QLabel *compteur = new QLabel();
    compteur->setStyleSheet("color: #1d4ed8; background: #eff6ff; border-radius: 8px; padding: 6px 10px; font-weight: 600;");
    gauche->addWidget(compteur);

    // ---------------- carte droite : message ----------------
    QVBoxLayout *droite = nullptr;
    QFrame *carteD = nouvelleCarte(droite, "②  Message");
    corpsLayout->addWidget(carteD, 6);
    QComboBox *choixModele = new QComboBox();
    for (const Modele &m : liste) choixModele->addItem(m.titre, m.cle);
    droite->addWidget(choixModele);
    QLabel *aide = new QLabel();
    aide->setWordWrap(true);
    aide->setStyleSheet("color: #92400e; background: #fffbeb; border: 1px solid #fde68a; border-radius: 8px; padding: 6px 10px; font-size: 11px;");
    droite->addWidget(aide);
    QLineEdit *sujet = new QLineEdit();
    sujet->setPlaceholderText("Sujet");
    droite->addWidget(sujet);

    QTabWidget *onglets = new QTabWidget();
    QPlainTextEdit *corps = new QPlainTextEdit();
    QTextEdit *apercu = new QTextEdit();
    apercu->setReadOnly(true);
    QWidget *pageApercu = new QWidget();
    QVBoxLayout *pa = new QVBoxLayout(pageApercu);
    pa->setContentsMargins(8, 8, 8, 8);
    QLabel *apercuPour = new QLabel();
    apercuPour->setStyleSheet("color: #64748b; font-size: 11px;");
    pa->addWidget(apercuPour);
    pa->addWidget(apercu, 1);
    onglets->addTab(corps, "✏  Modifier");
    onglets->addTab(pageApercu, "👁  Aperçu");
    droite->addWidget(onglets, 1);
    QLabel *note = new QLabel("Les mots entre accolades ({prenom}, {equipe}, {competence}, {competition}, {membres}) "
                              "sont remplacés automatiquement pour chaque participant : chacun reçoit son propre e-mail.");
    note->setWordWrap(true);
    note->setStyleSheet("color: #64748b; font-size: 11px;");
    droite->addWidget(note);

    // ---------------- pied ----------------
    QHBoxLayout *pied = new QHBoxLayout();
    pied->setContentsMargins(16, 4, 16, 14);
    QPushButton *btnParam = new QPushButton("⚙  Paramètres d'envoi");
    QPushButton *btnBrouillon = new QPushButton("Ouvrir dans ma messagerie");
    btnBrouillon->setObjectName("secondaire");
    QPushButton *btnCopier = new QPushButton("Copier le texte");
    QPushButton *btnEnvoyer = new QPushButton("✉  Envoyer maintenant");
    btnEnvoyer->setObjectName("envoyer");
    QPushButton *btnFermer = new QPushButton("Fermer");
    pied->addWidget(btnParam);
    pied->addWidget(btnBrouillon);
    pied->addWidget(btnCopier);
    pied->addStretch();
    pied->addWidget(btnFermer);
    pied->addWidget(btnEnvoyer);
    racine->addLayout(pied);

    // ---------------- logique ----------------
    auto cochesIds = [&]() {
        QSet<QString> ids;
        for (int i = 0; i < destinataires->count(); ++i)
            if (destinataires->item(i)->checkState() == Qt::Checked)
                ids.insert(destinataires->item(i)->data(Qt::UserRole).toString());
        return ids;
    };
    auto selection = [&]() {
        QList<InfoParticipant> sel;
        const QSet<QString> ids = cochesIds();
        for (const InfoParticipant &p : tous) if (ids.contains(p.id)) sel.append(p);
        return sel;
    };
    auto majApercu = [&]() {
        const QList<InfoParticipant> sel = selection();
        const InfoParticipant *p = sel.isEmpty() ? nullptr : &sel.first();
        apercuPour->setText(p ? QString("Aperçu pour : <b>%1</b> (%2)").arg(p->nomComplet().toHtmlEscaped(), p->email.toHtmlEscaped())
                              : QString("Cochez un destinataire pour voir le message tel qu'il sera reçu."));
        apercu->setPlainText("Objet : " + rendre(sujet->text(), p, tous) + "\n\n" + rendre(corps->toPlainText(), p, tous));
    };
    auto majCompteur = [&]() {
        compteur->setText(QString("%1 destinataire(s) coché(s)  ·  %2 affiché(s)").arg(cochesIds().size()).arg(destinataires->count()));
        majApercu();
    };

    QSet<QString> memoire;                       // sélection conservée quand on change de filtre
    for (const QString &id : idsPreselection) memoire.insert(id);

    auto remplir = [&]() {
        for (int i = 0; i < destinataires->count(); ++i) {
            const QString id = destinataires->item(i)->data(Qt::UserRole).toString();
            if (destinataires->item(i)->checkState() == Qt::Checked) memoire.insert(id); else memoire.remove(id);
        }
        destinataires->clear();
        const QString f = filtre->currentData().toString();
        const QString terme = recherche->text().trimmed().toLower();
        QMap<int, int> effectif;
        for (const InfoParticipant &p : tous) if (p.aEquipe()) effectif[p.idEquipe]++;
        for (const InfoParticipant &p : tous) {
            bool garde = true;
            if (f == "sans") garde = !p.aEquipe();
            else if (f == "INSCRIT" || f == "AFFECTE" || f == "VALIDE" || f == "INACTIF") garde = (p.statut == f);
            else if (f == "incomplete") garde = p.aEquipe() && effectif.value(p.idEquipe) < kMinEquipe;
            else if (f == "risque") {
                const QString c = Metier::calculerEngagement(p).categorie;
                garde = (c == "À surveiller" || c == "À risque");
            } else if (f.startsWith("comp:")) garde = (p.competence == f.mid(5));
            if (!garde) continue;
            if (!terme.isEmpty()) {     // recherche multi-champs : tous les mots saisis doivent être trouvés
                const QString foin = (p.nom + " " + p.prenom + " " + p.prenom + " " + p.nom + " " + p.email + " " + p.telephone + " "
                                      + competenceAffiche(p) + " " + p.competence + " " + Metier::libelleStatut(p.statut) + " " + p.id).toLower();
                bool tous_ = true;
                for (const QString &mot : terme.split(' ', Qt::SkipEmptyParts)) if (!foin.contains(mot)) { tous_ = false; break; }
                if (!tous_) continue;
            }
            const bool ok = emailOk(p.email);
            QListWidgetItem *it = new QListWidgetItem(QString("%1\n%2  ·  %3  ·  %4%5")
                .arg(p.nomComplet(), p.email, Metier::libelleStatut(p.statut), competenceAffiche(p), ok ? "" : "  (e-mail invalide)"));
            it->setIcon(pastille(couleurStatut(p.statut)));
            it->setData(Qt::UserRole, p.id);
            it->setFlags(ok ? (it->flags() | Qt::ItemIsUserCheckable) : (it->flags() & ~Qt::ItemIsUserCheckable));
            it->setCheckState(ok && memoire.contains(p.id) ? Qt::Checked : Qt::Unchecked);
            destinataires->addItem(it);
        }
        majCompteur();
    };

    auto chargerModele = [&]() {
        const int i = choixModele->currentIndex();
        if (i < 0) return;
        sujet->setText(liste[i].sujet);
        corps->setPlainText(liste[i].corps);
        aide->setText("💡  " + liste[i].aide);
        majApercu();
    };

    QObject::connect(filtre, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { remplir(); });
    QObject::connect(recherche, &QLineEdit::textChanged, &dlg, [&](const QString &) { remplir(); });
    QObject::connect(destinataires, &QListWidget::itemChanged, &dlg, [&](QListWidgetItem *) { majCompteur(); });
    QObject::connect(choixModele, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { chargerModele(); });
    QObject::connect(onglets, &QTabWidget::currentChanged, &dlg, [&](int) { majApercu(); });
    QObject::connect(btnTout, &QPushButton::clicked, &dlg, [&]() {
        for (int i = 0; i < destinataires->count(); ++i)
            if (destinataires->item(i)->flags() & Qt::ItemIsUserCheckable) destinataires->item(i)->setCheckState(Qt::Checked);
    });
    QObject::connect(btnRien, &QPushButton::clicked, &dlg, [&]() {
        for (int i = 0; i < destinataires->count(); ++i) destinataires->item(i)->setCheckState(Qt::Unchecked);
    });
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(btnParam, &QPushButton::clicked, &dlg, [&]() { parametresEnvoi(&dlg); });

    QObject::connect(btnCopier, &QPushButton::clicked, &dlg, [&]() {
        const QList<InfoParticipant> sel = selection();
        const InfoParticipant *un = sel.isEmpty() ? nullptr : &sel.first();
        QGuiApplication::clipboard()->setText(rendre(sujet->text(), un, tous) + "\n\n" + rendre(corps->toPlainText(), un, tous));
        QMessageBox::information(&dlg, "E-mails", "Texte copié : collez-le dans votre messagerie.");
    });

    // (secours) ouvre un brouillon dans le logiciel de messagerie de l'ordinateur
    QObject::connect(btnBrouillon, &QPushButton::clicked, &dlg, [&]() {
        const QList<InfoParticipant> sel = selection();
        if (sel.isEmpty()) { QMessageBox::information(&dlg, "E-mails", "Cochez au moins un destinataire."); return; }
        const InfoParticipant *un = (sel.size() == 1) ? &sel.first() : nullptr;
        QStringList mails;
        for (const InfoParticipant &p : sel) mails << p.email;
        QDesktopServices::openUrl(QUrl(urlMailto(mails, rendre(sujet->text(), un, tous), rendre(corps->toPlainText(), un, tous))));
    });

    // envoi direct : un e-mail personnalisé par participant (SMTP)
    QObject::connect(btnEnvoyer, &QPushButton::clicked, &dlg, [&]() {
        const QList<InfoParticipant> sel = selection();
        if (sel.isEmpty()) { QMessageBox::information(&dlg, "E-mails", "Cochez au moins un destinataire."); return; }
        if (sujet->text().trimmed().isEmpty() || corps->toPlainText().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "E-mails", "Le sujet et le message ne doivent pas être vides.");
            return;
        }
        if (!ConfigSmtp::charger().valide()) {
            QMessageBox::information(&dlg, "Paramètres d'envoi",
                "Avant le premier envoi, indiquez le compte e-mail qui enverra les messages (une seule fois).");
            parametresEnvoi(&dlg);
            if (!ConfigSmtp::charger().valide()) return;
        }
        if (QMessageBox::question(&dlg, "Envoyer", QString("Envoyer cet e-mail à %1 participant(s) ?").arg(sel.size())) != QMessageBox::Yes)
            return;

        const int i = choixModele->currentIndex();
        const Modele &m = liste[i];
        QProgressDialog prog("Connexion au serveur d'e-mails...", "Annuler", 0, int(sel.size()), &dlg);
        prog.setWindowModality(Qt::WindowModal);
        prog.setMinimumDuration(0);
        prog.setValue(0);
        QApplication::processEvents();

        SmtpClient client(ConfigSmtp::charger());
        QString err;
        if (!client.ouvrir(&err)) {
            prog.close();
            QMessageBox::critical(&dlg, "Envoi impossible", err + "\n\nVérifiez les paramètres d'envoi (bouton ⚙).");
            return;
        }
        QList<InfoParticipant> reussis;
        QStringList echecs;
        for (int k = 0; k < sel.size(); ++k) {
            if (prog.wasCanceled()) break;
            const InfoParticipant &p = sel[k];
            prog.setLabelText(QString("Envoi à %1 (%2 / %3)...").arg(p.nomComplet()).arg(k + 1).arg(sel.size()));
            prog.setValue(k);
            QApplication::processEvents();
            QString e;
            if (client.envoyer(p.email, rendre(sujet->text(), &p, tous), rendre(corps->toPlainText(), &p, tous), &e)) reussis.append(p);
            else echecs << QString("%1 : %2").arg(p.nomComplet(), e.left(120));
        }
        client.fermer();
        prog.setValue(int(sel.size()));

        for (const InfoParticipant &p : reussis) Participant::journaliser(p.id, "EMAIL", m.titre);
        if (!reussis.isEmpty()) modifie = true;
        QString bilan = QString("%1 e-mail(s) envoyé(s)").arg(reussis.size());
        if (!echecs.isEmpty()) bilan += QString(", %1 échec(s) :\n- ").arg(echecs.size()) + echecs.join("\n- ");
        if (echecs.isEmpty()) QMessageBox::information(&dlg, "Envoi terminé", bilan);
        else QMessageBox::warning(&dlg, "Envoi terminé", bilan);

        if (m.relance && !reussis.isEmpty() &&
            QMessageBox::question(&dlg, "Relances", "Ajouter +1 au compteur de relances des participants qui ont reçu l'e-mail ?") == QMessageBox::Yes)
            for (const InfoParticipant &p : reussis) Participant::enregistrerRelance(p.id);
    });

    if (!modeleInitial.isEmpty()) {
        const int im = choixModele->findData(modeleInitial);
        if (im >= 0) choixModele->setCurrentIndex(im);
    }
    chargerModele();
    remplir();
    dlg.exec();
    return modifie;
}
