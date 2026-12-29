#include "atelierassistant.h"
#include "ui_hacktime.h"

#include <QBoxLayout>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QDateTimeEdit>
#include <QFrame>
#include <QGridLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <utility>

using namespace AtelierIA;

// ---------------------------------------------------------------- aides
static QString echapper(const QString &s) { return s.toHtmlEscaped().replace("\n", "<br>"); }

// Markdown (réponse de l'IA) -> HTML pour la bulle
static QString markdownVersHtml(const QString &md)
{
    QTextDocument d;
    d.setMarkdown(md);
    const QString h = d.toHtml();
    static const QRegularExpression corps("<body[^>]*>(.*)</body>", QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = corps.match(h);
    if (!m.hasMatch()) return echapper(md);
    QString r = m.captured(1);
    r.replace("margin-top:12px; margin-bottom:12px;", "margin-top:2px; margin-bottom:4px;");
    return r;
}

static const char *STYLE_DIALOGUE =
    "QDialog { background:#F3F6FB; }"
    "QWidget { font-family:'Segoe UI','Inter','Noto Sans',sans-serif; font-size:13px; color:#1B2A4A; }"
    "QFrame#entete { background:#0B1630; }"
    "QLabel#titre { color:white; font-size:17px; font-weight:800; }"
    "QLabel#etat { font-size:11px; font-weight:700; }"
    "QPushButton#enteteBtn { color:#C9D4EE; background:transparent; border:1px solid #2A3C6B; border-radius:8px; padding:6px 10px; font-weight:600; }"
    "QPushButton#enteteBtn:hover { background:#16254A; color:white; }"
    "QTextBrowser { background:white; border:1px solid #E6ECF5; border-radius:12px; padding:6px; }"
    "QPushButton#puce { background:white; border:1px solid #D9E1EE; border-radius:14px; padding:7px 12px; font-weight:600; }"
    "QPushButton#puce:hover { border-color:#1665E8; color:#1665E8; background:#F3F8FF; }"
    "QPushButton#puce:disabled { color:#A9B4CC; }"
    "QLineEdit { background:white; border:1px solid #D9E1EE; border-radius:10px; padding:9px 12px; }"
    "QLineEdit:focus { border:1px solid #1665E8; }"
    "QPushButton#envoyer { background:#1665E8; color:white; border:none; border-radius:10px; padding:9px 18px; font-weight:700; }"
    "QPushButton#envoyer:hover { background:#0F52C2; }"
    "QPushButton#envoyer:disabled { background:#A9C4F5; }"
    "QFrame#carteProp { background:white; border:1px solid #BFD6FB; border-radius:12px; }"
    "QPushButton#carteBtn { background:white; border:1px solid #D9E1EE; border-radius:9px; padding:8px 12px; font-weight:600; }"
    "QPushButton#carteBtn:hover { border-color:#1665E8; color:#1665E8; }"
    "QPushButton#carteBtn:disabled { color:#A9B4CC; background:#F7F9FC; }"
    "QPushButton#carteOk { background:#16A34A; color:white; border:none; border-radius:9px; padding:8px 12px; font-weight:700; }"
    "QPushButton#carteOk:hover { background:#128A3E; }"
    "QPushButton#carteOk:disabled { background:#B7DFC6; }";

// ====================================================================
//  DialogAssistantAtelier
// ====================================================================
DialogAssistantAtelier::DialogAssistantAtelier(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("Assistant IA - Ateliers");
    setMinimumSize(480, 580);
    resize(580, 760);
    setStyleSheet(QString::fromUtf8(STYLE_DIALOGUE));

    m_engine = new AssistantEngine(this);
    connect(m_engine, &AssistantEngine::reponse, this, &DialogAssistantAtelier::surReponse);
    connect(m_engine, &AssistantEngine::erreur, this, &DialogAssistantAtelier::surErreur);
    connect(m_engine, &AssistantEngine::proposition, this, &DialogAssistantAtelier::surProposition);
    connect(m_engine, &AssistantEngine::statut, this, &DialogAssistantAtelier::surStatut);

    construireInterface();
    majEtat();
    bienvenue();
}

void DialogAssistantAtelier::construireInterface()
{
    auto *racine = new QVBoxLayout(this);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ----- en-tête
    auto *entete = new QFrame;
    entete->setObjectName("entete");
    auto *hl = new QHBoxLayout(entete);
    hl->setContentsMargins(18, 14, 18, 14);
    hl->setSpacing(10);
    auto *colonne = new QVBoxLayout;
    colonne->setSpacing(2);
    auto *titre = new QLabel("🤖  Assistant Ateliers");
    titre->setObjectName("titre");
    m_etat = new QLabel;
    m_etat->setObjectName("etat");
    colonne->addWidget(titre);
    colonne->addWidget(m_etat);
    hl->addLayout(colonne);
    hl->addStretch();
    m_btnCle = new QPushButton("⚙️  Réglages IA");
    m_btnCle->setObjectName("enteteBtn");
    m_btnCle->setCursor(Qt::PointingHandCursor);
    m_btnCle->setToolTip("Choisir le service d'IA : gratuit (Pollinations, Ollama), clé gratuite, Anthropic ou hors-ligne");
    m_btnNouvelle = new QPushButton("🗑  Nouvelle discussion");
    m_btnNouvelle->setObjectName("enteteBtn");
    m_btnNouvelle->setCursor(Qt::PointingHandCursor);
    hl->addWidget(m_btnCle);
    hl->addWidget(m_btnNouvelle);
    racine->addWidget(entete);

    // ----- corps
    auto *corps = new QVBoxLayout;
    corps->setContentsMargins(14, 14, 14, 14);
    corps->setSpacing(10);

    m_chat = new QTextBrowser;
    m_chat->setOpenLinks(false);
    corps->addWidget(m_chat, 1);

    // carte de proposition (cachée tant que l'IA n'a rien proposé)
    m_carte = new QFrame;
    m_carte->setObjectName("carteProp");
    auto *cl = new QVBoxLayout(m_carte);
    cl->setContentsMargins(14, 12, 14, 12);
    cl->setSpacing(10);
    m_carteTexte = new QLabel;
    m_carteTexte->setTextFormat(Qt::RichText);
    m_carteTexte->setWordWrap(true);
    cl->addWidget(m_carteTexte);
    auto *bl = new QHBoxLayout;
    bl->setSpacing(8);
    m_btnPre = new QPushButton("✏️  Pré-remplir le formulaire");
    m_btnPre->setObjectName("carteBtn");
    m_btnAjouter = new QPushButton("✅  Ajouter à la base");
    m_btnAjouter->setObjectName("carteOk");
    m_btnIgnorer = new QPushButton("Ignorer");
    m_btnIgnorer->setObjectName("carteBtn");
    for (QPushButton *b : {m_btnPre, m_btnAjouter, m_btnIgnorer}) {
        b->setCursor(Qt::PointingHandCursor);
        bl->addWidget(b);
    }
    cl->addLayout(bl);
    m_carte->hide();
    corps->addWidget(m_carte);

    // questions rapides
    auto *grille = new QGridLayout;
    grille->setSpacing(8);
    const QList<QPair<QString, QString>> puces = {
        {"📅  Prochain atelier", "Quel est le prochain atelier ?"},
        {"⚠️  Conflits de salle", "Y a-t-il des conflits de salle ?"},
        {"💡  Proposer un atelier", "Propose-moi un nouvel atelier pertinent pour la prochaine compétition, sans conflit de salle."},
        {"📊  Résumé du planning", "Fais-moi un résumé du planning des ateliers."}};
    for (int i = 0; i < puces.size(); ++i) {
        auto *b = new QPushButton(puces.at(i).first);
        b->setObjectName("puce");
        b->setCursor(Qt::PointingHandCursor);
        const QString question = puces.at(i).second;
        connect(b, &QPushButton::clicked, this, [this, question] {
            m_saisie->setText(question);
            envoyer();
        });
        grille->addWidget(b, i / 2, i % 2);
        m_puces << b;
    }
    corps->addLayout(grille);

    // saisie
    auto *sl = new QHBoxLayout;
    sl->setSpacing(8);
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Posez une question sur les ateliers…");
    m_btnEnvoyer = new QPushButton("Envoyer  ➤");
    m_btnEnvoyer->setObjectName("envoyer");
    m_btnEnvoyer->setCursor(Qt::PointingHandCursor);
    sl->addWidget(m_saisie, 1);
    sl->addWidget(m_btnEnvoyer);
    corps->addLayout(sl);
    racine->addLayout(corps, 1);

    // Entrée dans la zone de saisie = envoyer (aucun bouton ne doit réagir à Entrée à sa place)
    for (QPushButton *b : findChildren<QPushButton *>()) b->setAutoDefault(false);
    connect(m_saisie, &QLineEdit::returnPressed, this, &DialogAssistantAtelier::envoyer);
    connect(m_btnEnvoyer, &QPushButton::clicked, this, &DialogAssistantAtelier::envoyer);
    connect(m_btnCle, &QPushButton::clicked, this, &DialogAssistantAtelier::reglagesIA);
    connect(m_btnNouvelle, &QPushButton::clicked, this, &DialogAssistantAtelier::nouvelleConversation);
    connect(m_btnAjouter, &QPushButton::clicked, this, &DialogAssistantAtelier::ajouterALaBase);
    connect(m_btnPre, &QPushButton::clicked, this, &DialogAssistantAtelier::preRemplir);
    connect(m_btnIgnorer, &QPushButton::clicked, this, &DialogAssistantAtelier::ignorerProposition);
}

void DialogAssistantAtelier::majEtat()
{
    m_etat->setText("● " + AssistantEngine::libelleMode());
    m_etat->setStyleSheet(AssistantEngine::iaActive() ? "color:#4ADE80;" : "color:#FBBF24;");
}

void DialogAssistantAtelier::bienvenue()
{
    QString t = "Bonjour 👋 Je suis l'assistant du module **Ateliers**. Je peux répondre à vos questions sur le "
                "planning, repérer les **conflits de salle** et vous **proposer de nouveaux ateliers** "
                "(vous validez toujours avant tout enregistrement).";
    const QString f = AssistantEngine::fournisseurActif();
    switch (AssistantEngine::mode()) {
    case AssistantEngine::Mode::HorsLigne:
        t += "\n\nℹ️ L'IA n'est pas activée : je réponds pour l'instant aux questions simples (hors-ligne). "
             "Cliquez sur **⚙️ Réglages IA** pour l'activer (gratuit : Pollinations ou Ollama).";
        break;
    case AssistantEngine::Mode::Compatible:
        if (f == "pollinations")
            t += "\n\n🌐 **IA gratuite en ligne** (Pollinations, sans compte ni clé). Le service accepte **une question "
                 "toutes les ~45 secondes** : j'attends tout seul entre deux questions. Vos questions et la liste des ateliers "
                 "et des compétitions sont envoyées à ce service (jamais les participants, les employés ni les mots de passe). "
                 "Pour une IA sans limite qui reste sur votre PC : **⚙️ Réglages IA → Ollama**.";
        else if (f == "ollama")
            t += "\n\n💻 **IA locale (Ollama)** : gratuite et illimitée, tout reste sur votre ordinateur.";
        else
            t += "\n\n🌐 **IA en ligne** : vos questions et la liste des ateliers et des compétitions sont envoyées au service choisi.";
        break;
    case AssistantEngine::Mode::Anthropic:
        break;
    }
    ajouterMessage(Assistant, markdownVersHtml(t));
}

// ---------------------------------------------------------------- affichage du chat
void DialogAssistantAtelier::ajouterMessage(Type type, const QString &corpsHtml)
{
    m_messages.append({type, corpsHtml});
    rafraichirChat();
}

void DialogAssistantAtelier::rafraichirChat()
{
    auto bulle = [](const QString &fond, const QString &texte, const QString &corps, bool adroite) {
        const QString cote = "<td width='14%'></td>";
        return QString("<table width='100%' cellspacing='0' cellpadding='0'><tr>%1<td>"
                       "<table width='100%' cellspacing='0' cellpadding='10'><tr><td bgcolor='%2'>"
                       "<span style='color:%3;'>%4</span></td></tr></table></td>%5</tr></table>"
                       "<div style='font-size:5px;'>&nbsp;</div>")
            .arg(adroite ? cote : QString(), fond, texte, corps, adroite ? QString() : cote);
    };

    QString h = "<html><body style='font-size:13px;'>";
    for (const auto &m : std::as_const(m_messages)) {
        switch (m.first) {
        case Utilisateur: h += bulle("#1665E8", "#FFFFFF", m.second, true); break;
        case Assistant:   h += bulle("#F1F4FA", "#1B2A4A", m.second, false); break;
        case Erreur:      h += bulle("#FDECEA", "#B42318", m.second, false); break;
        case Info:        h += bulle("#EAF3FF", "#1769D2", m.second, false); break;
        }
    }
    if (m_attente)
        h += bulle("#F1F4FA", "#6B7A99",
                   m_texteAttente.isEmpty() ? QString("⏳ <i>L'assistant réfléchit…</i>")
                                            : "⏳ <i>" + echapper(m_texteAttente) + "</i>",
                   false);
    h += "</body></html>";

    m_chat->setHtml(h);
    m_chat->verticalScrollBar()->setValue(m_chat->verticalScrollBar()->maximum());
}

void DialogAssistantAtelier::attente(bool actif)
{
    m_attente = actif;
    m_saisie->setEnabled(!actif);
    m_btnEnvoyer->setEnabled(!actif);
    for (QPushButton *b : std::as_const(m_puces)) b->setEnabled(!actif);
    if (!actif) m_texteAttente.clear();
    rafraichirChat();
    if (!actif) m_saisie->setFocus();
}

// ---------------------------------------------------------------- conversation
void DialogAssistantAtelier::envoyer()
{
    const QString texte = m_saisie->text().trimmed();
    if (texte.isEmpty() || m_attente) return;
    m_saisie->clear();
    ajouterMessage(Utilisateur, echapper(texte));
    attente(true);
    m_engine->poser(texte);
}

void DialogAssistantAtelier::surReponse(const QString &texte, bool horsLigne)
{
    attente(false);
    QString html = markdownVersHtml(texte);
    if (horsLigne) html += "<br><span style='color:#94A3B8;font-size:11px;'>mode hors-ligne</span>";
    ajouterMessage(Assistant, html);
}

void DialogAssistantAtelier::surErreur(const QString &message)
{
    attente(false);
    ajouterMessage(Erreur, "⚠️ " + echapper(message));
}

void DialogAssistantAtelier::nouvelleConversation()
{
    m_engine->nouvelleConversation();
    m_messages.clear();
    m_aProp = false;
    m_carte->hide();
    attente(false);
    bienvenue();
}

void DialogAssistantAtelier::surStatut(const QString &texte)
{
    m_texteAttente = texte;
    if (m_attente) rafraichirChat();
}

// choix du service d'IA : gratuit sans compte (Pollinations), gratuit sur le PC (Ollama), service à clé gratuite, Anthropic, hors-ligne
void DialogAssistantAtelier::reglagesIA()
{
    const Reglages r = AssistantEngine::reglages();

    QDialog d(this);
    d.setWindowTitle("Réglages de l'IA");
    d.setMinimumWidth(600);
    d.setStyleSheet("QDialog { background:#FFFFFF; }"
                    "QWidget { font-family:'Segoe UI','Inter','Noto Sans',sans-serif; font-size:13px; color:#1B2A4A; }"
                    "QComboBox, QLineEdit { background:white; border:1px solid #D9E1EE; border-radius:8px; padding:7px 10px; }"
                    "QComboBox:focus, QLineEdit:focus { border:1px solid #1665E8; }"
                    "QPushButton { background:#1665E8; color:white; border:none; border-radius:8px; padding:8px 18px; font-weight:700; }"
                    "QPushButton:hover { background:#0F52C2; }"
                    "QPushButton#annuler { background:#F1F4FA; color:#334155; }");
    auto *lay = new QVBoxLayout(&d);
    lay->setSpacing(12);

    auto *choix = new QComboBox;
    choix->addItem("🌐  Gratuit en ligne : Pollinations (sans compte, sans clé)", "pollinations");
    choix->addItem("💻  Gratuit sur mon PC : Ollama (sans compte, sans limite)", "ollama");
    choix->addItem("🔓  Service en ligne compatible OpenAI (Groq, OpenRouter… clé gratuite)", "compatible");
    choix->addItem("🤖  Anthropic (clé API payante)", "anthropic");
    choix->addItem("📴  Hors-ligne (sans IA)", "horsligne");
    const int courant = choix->findData(AssistantEngine::fournisseurActif());
    choix->setCurrentIndex(courant >= 0 ? courant : 0);

    auto *aide = new QLabel;
    aide->setWordWrap(true);
    aide->setTextFormat(Qt::RichText);
    aide->setStyleSheet("background:#F3F6FB; border-radius:8px; padding:10px; color:#334155;");

    auto *form = new QFormLayout;
    auto *url = new QLineEdit;
    auto *modele = new QLineEdit;
    auto *cle = new QLineEdit;
    cle->setEchoMode(QLineEdit::Password);
    form->addRow("Adresse (URL) :", url);
    form->addRow("Modèle :", modele);
    form->addRow("Clé API :", cle);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    boutons->button(QDialogButtonBox::Cancel)->setText("Annuler");
    boutons->button(QDialogButtonBox::Cancel)->setObjectName("annuler");

    lay->addWidget(new QLabel("Choisissez le service d'IA de l'assistant :"));
    lay->addWidget(choix);
    lay->addWidget(aide);
    lay->addLayout(form);
    lay->addWidget(boutons);

    auto majChamps = [&]() {
        const QString p = choix->currentData().toString();
        const bool avecUrl = (p == "ollama" || p == "compatible");
        form->setRowVisible(url, avecUrl);
        form->setRowVisible(modele, avecUrl || p == "anthropic");
        form->setRowVisible(cle, p == "compatible" || p == "anthropic");
        url->setPlaceholderText(QString());
        modele->setPlaceholderText(QString());
        cle->setPlaceholderText(QString());

        if (p == "pollinations") {
            aide->setText("<b>Gratuit, sans compte ni clé.</b> Limite du service : <b>une question toutes les ~45 secondes</b> "
                          "(l'assistant attend tout seul), partagée par tous les ordinateurs d'un même réseau. Service « best effort » : "
                          "aucune garantie de disponibilité. Vos questions et la liste des ateliers et des compétitions sont envoyées à ce "
                          "service (jamais les participants, les employés ni les mots de passe).");
        } else if (p == "ollama") {
            url->setText(r.urlOllama);
            modele->setText(r.modeleOllama);
            cle->clear();
            aide->setText("<b>Gratuit, sur votre PC, sans compte ni limite.</b> Rien ne quitte votre ordinateur.<br>"
                          "1) Installez Ollama (ollama.com).<br>"
                          "2) Dans un terminal : <code>ollama pull qwen2.5:7b</code> (ou <code>qwen2.5:3b</code> si le PC est modeste).<br>"
                          "3) Laissez Ollama lancé, puis enregistrez.");
        } else if (p == "compatible") {
            url->setText(r.urlCompatible);
            modele->setText(r.modeleCompatible);
            cle->setText(r.cleCompatible);
            url->setPlaceholderText("https://api.groq.com/openai/v1/chat/completions");
            modele->setPlaceholderText("nom du modèle (voir le site du service)");
            aide->setText("Tout service qui accepte le format OpenAI <code>/v1/chat/completions</code> : Groq, OpenRouter (modèles gratuits)… "
                          "Créez un compte et une clé gratuite sur leur site (en général sans carte bancaire), puis collez l'adresse complète, "
                          "le nom du modèle et la clé. Exemples : <code>https://api.groq.com/openai/v1/chat/completions</code> · "
                          "<code>https://openrouter.ai/api/v1/chat/completions</code>");
        } else if (p == "anthropic") {
            modele->setText(r.modeleAnthropic);
            cle->clear();
            cle->setPlaceholderText(r.cleAnthropicPresente ? "(clé déjà enregistrée : laisser vide pour la garder)"
                                                           : "Collez votre clé API Anthropic");
            aide->setText("API <b>payante</b> d'Anthropic (clé créée dans la console Anthropic). La clé est enregistrée sur cet ordinateur "
                          "uniquement : ne la mettez jamais dans le code ni dans Git. La variable d'environnement ANTHROPIC_API_KEY, "
                          "si elle existe, est prioritaire.");
        } else {
            aide->setText("<b>Aucun envoi sur Internet.</b> L'assistant répond seulement aux questions simples : prochain atelier, "
                          "conflits de salle, ateliers du jour, salles libres, résumé du planning.");
        }
        d.adjustSize();
    };
    connect(choix, &QComboBox::currentIndexChanged, &d, [majChamps](int) { majChamps(); });
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(boutons, &QDialogButtonBox::accepted, &d, [&]() {
        const QString p = choix->currentData().toString();
        if ((p == "ollama" || p == "compatible") && (url->text().trimmed().isEmpty() || modele->text().trimmed().isEmpty())) {
            QMessageBox::warning(&d, "Réglages de l'IA", "Renseignez l'adresse (URL) et le modèle.");
            return;
        }
        if (p == "anthropic" && cle->text().trimmed().isEmpty() && !r.cleAnthropicPresente) {
            QMessageBox::warning(&d, "Réglages de l'IA", "Collez votre clé API Anthropic.");
            return;
        }
        d.accept();
    });
    majChamps();
    if (d.exec() != QDialog::Accepted) return;

    Reglages n = r;
    n.fournisseur = choix->currentData().toString();
    if (n.fournisseur == "ollama") {
        n.urlOllama = url->text().trimmed();
        n.modeleOllama = modele->text().trimmed();
    } else if (n.fournisseur == "compatible") {
        n.urlCompatible = url->text().trimmed();
        n.modeleCompatible = modele->text().trimmed();
        n.cleCompatible = cle->text().trimmed();
    } else if (n.fournisseur == "anthropic") {
        n.modeleAnthropic = modele->text().trimmed();
    }
    AssistantEngine::enregistrerReglages(n, n.fournisseur == "anthropic" ? cle->text() : QString());
    m_engine->appliquerReglages();
    majEtat();
    ajouterMessage(Info, echapper("Réglages enregistrés : " + AssistantEngine::libelleMode() + "."));
}

// ---------------------------------------------------------------- proposition d'atelier
void DialogAssistantAtelier::surProposition(const Proposition &p)
{
    attente(false);
    afficherCarte(p);
}

void DialogAssistantAtelier::afficherCarte(const Proposition &p)
{
    m_prop = p;
    m_aProp = true;

    const QLocale fr(QLocale::French);
    QString h = "<div style='font-size:14px;'><b>💡 Proposition d'atelier</b></div>"
                "<div style='font-size:15px;color:#0B1630;'><b>" + echapper(p.titre) + "</b></div>"
                "<div>🏆 " + echapper(p.nomCompetition.isEmpty() ? QString("(compétition inconnue)") : p.nomCompetition) + "</div>"
                "<div>📅 " + (p.debut.isValid()
                                 ? echapper(fr.toString(p.debut, "dddd dd/MM/yyyy 'à' HH:mm") + " → " + p.fin().toString("HH:mm"))
                                 : QString("date invalide"))
                + " (" + QString::number(p.dureeMin) + " min)</div>"
                "<div>🏫 " + echapper(p.salle) + " &nbsp;·&nbsp; 👥 " + QString::number(p.capacite) + " places</div>"
                "<div style='color:#6B7A99;'>📝 " + echapper(p.description) + "</div>";
    for (const QString &e : p.erreurs)
        h += "<div style='color:#B42318;'><b>⛔ " + echapper(e) + "</b></div>";
    for (const QString &a : p.avertissements)
        h += "<div style='color:#B54708;'>⚠️ " + echapper(a) + "</div>";
    if (!p.erreurs.isEmpty())
        h += "<div style='color:#6B7A99;'><i>Demandez-moi un autre créneau ou une autre salle, ou pré-remplissez le formulaire pour l'ajuster.</i></div>";

    m_carteTexte->setText(h);
    m_btnAjouter->setEnabled(p.erreurs.isEmpty());
    m_carte->show();
}

void DialogAssistantAtelier::ignorerProposition()
{
    m_aProp = false;
    m_carte->hide();
}

void DialogAssistantAtelier::preRemplir()
{
    if (!m_aProp) return;
    emit preRemplirDemande(m_prop);
    ajouterMessage(Info, "✏️ Formulaire pré-rempli dans la page Ateliers : vérifiez les champs puis cliquez sur « Enregistrer ».");
}

void DialogAssistantAtelier::ajouterALaBase()
{
    if (!m_aProp) return;

    // la base a pu changer depuis la proposition : on revérifie
    Proposition p = m_prop;
    AssistantEngine::validerProposition(p);
    if (!p.erreurs.isEmpty()) {
        afficherCarte(p);
        return;
    }
    if (!p.avertissements.isEmpty()) {
        const QString liste = "- " + p.avertissements.join("\n- ");
        if (QMessageBox::question(this, "Ajouter quand même ?", liste + "\n\nAjouter cet atelier malgré tout ?")
            != QMessageBox::Yes)
            return;
    }

    InfoAtelier a = p.versAtelier();
    QString err;
    if (!ajouterAtelier(a, &err)) {
        ajouterMessage(Erreur, "⚠️ Ajout impossible : " + echapper(err));
        return;
    }
    m_aProp = false;
    m_carte->hide();
    ajouterMessage(Info, "✅ Atelier « " + echapper(a.titre) + " » ajouté à la base (" + a.code() + ").");
    emit ateliersModifies();
}

// ====================================================================
//  ModuleAtelierIA : accroche l'assistant à la page Ateliers
// ====================================================================
ModuleAtelierIA::ModuleAtelierIA(Ui::HackTime *ihm, QWidget *fenetre)
    : QObject(fenetre), ui(ihm), m_fenetre(fenetre)
{
    auto *bouton = new QPushButton("🤖  Assistant IA", ui->cardHeaderAtelier);
    bouton->setObjectName("btnAssistantIA");
    bouton->setCursor(Qt::PointingHandCursor);
    bouton->setToolTip("Poser une question, détecter les conflits de salle ou faire proposer un atelier par l'IA");
    bouton->setStyleSheet(
        "QPushButton#btnAssistantIA { color:white; border:none; border-radius:9px; padding:9px 16px; font-weight:700;"
        " background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #1665E8, stop:1 #7C3AED); }"
        "QPushButton#btnAssistantIA:hover { background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #0F52C2, stop:1 #6D28D9); color:white; }");

    // le bouton est placé juste avant « Exporter PDF » dans l'en-tête
    if (auto *lay = qobject_cast<QBoxLayout *>(ui->cardHeaderAtelier->layout())) {
        const int idx = lay->indexOf(ui->btnExportPdfAtelier);
        lay->insertWidget(idx >= 0 ? idx : lay->count(), bouton);
    }
    connect(bouton, &QPushButton::clicked, this, &ModuleAtelierIA::ouvrir);
}

void ModuleAtelierIA::ouvrir()
{
    if (!m_dialog) {
        m_dialog = new DialogAssistantAtelier(m_fenetre);
        connect(m_dialog, &DialogAssistantAtelier::preRemplirDemande, this, &ModuleAtelierIA::preRemplirFormulaire);
        connect(m_dialog, &DialogAssistantAtelier::ateliersModifies, this, &ModuleAtelierIA::ateliersModifies);
    }
    m_dialog->show();
    m_dialog->raise();
    m_dialog->activateWindow();
}

// copie la proposition dans le formulaire « Ajouter un atelier » (sans rien enregistrer)
void ModuleAtelierIA::preRemplirFormulaire(const Proposition &p)
{
    // la liste des compétitions du formulaire est remplie par le module Atelier ; sinon on la remplit ici
    if (ui->aComp->count() == 0) {
        for (const InfoCompetition &c : chargerCompetitions())
            ui->aComp->addItem(c.nom, c.id);
    }
    int i = ui->aComp->findData(p.idCompetition);
    if (i < 0) i = ui->aComp->findText(p.nomCompetition);
    if (i >= 0) ui->aComp->setCurrentIndex(i);

    ui->aTitre->setText(p.titre);
    ui->aDate->setDateTime(p.debut);
    ui->aDuree->setValue(p.dureeMin);
    ui->aCap->setValue(p.capacite);
    ui->aSalleAtelier->setText(p.salle);
    ui->aDesc->setPlainText(p.description);
    ui->aErrAtelier->clear();
    ui->aConflictAtelier->clear();

    ui->rightScrollAtelier->ensureWidgetVisible(ui->cardAddAtelier);
    emit formulairePreRempli();
}
