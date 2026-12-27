#include "equipes.h"
#include "hacktime.h"
#include "ui_hacktime.h"
#include "competition.h"
#include "employe.h"
#include "statsemploye.h"
#include "pointage.h"
#include "notification.h"
#include "rapportemploye.h"
#include "smtp.h"
#include "verificationemail.h"
#include "motdepasseoublie.h"
#include <QApplication>
#include <QFontMetrics>
#include <QTableView>
#include <QWidgetAction>
#include <QSettings>
#include <QSystemTrayIcon>
#include "arduino.h"
#include "participantui.h"
#include "atelierassistant.h"
#include "atelierui.h"

#include <QAction>
#include <QDate>
#include <QDebug>
#include <QStandardItemModel>
#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
// module Employés
#include <QActionGroup>
#include <QAbstractItemView>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QMenu>
#include <QPageLayout>
#include <QPageSize>
#include <QPrinter>
#include <QProgressBar>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <QCalendarWidget>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFont>
#include <QImage>
#include <QListWidget>
#include <QPdfWriter>
#include <QStandardPaths>
#include <QTextCharFormat>
#include <QUrl>
#include <QColor>
#include <QCoreApplication>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QPainterPath>
#include <QPolygonF>
#include <QLineF>
#include <QPropertyAnimation>
#include <QTableWidgetItem>
#include <QVariantAnimation>
#include <cmath>
#include <functional>
#include <QLinearGradient>
#include <QPointer>
#include <QScrollArea>
#include <QTime>
#include <QGridLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QTimeEdit>

// =====================================================================
// === CONSTRUCTEUR & DESTRUCTEUR ======================================
// =====================================================================

HackTime::HackTime(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::HackTime)
{
    ui->setupUi(this);

    // la fenêtre ne dépasse pas l'écran
    QSize taille(1536, 960);
    if (QScreen *ecran = QGuiApplication::primaryScreen())
        taille = taille.boundedTo(ecran->availableGeometry().size() - QSize(20, 50));
    resize(taille);

    // les pages (Compétitions, Ateliers...) ne doivent pas imposer leur largeur minimale à la fenêtre :
    // sinon la fenêtre dépasse l'écran et la droite des pages est coupée (écran 1536 px, zoom 125 %)
    for (int i = 0; i < ui->stackedHackTime->count(); ++i)
        ui->stackedHackTime->widget(i)->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    // ----- navigation : boutons des barres latérales de tous les modules
    // Compétitions
    connect(ui->btnCompetitionsComp, &QPushButton::clicked, this, &HackTime::allerCompetitions);
    connect(ui->btnEquipesComp, &QPushButton::clicked, this, &HackTime::allerEquipes);
    connect(ui->btnParticipantsComp, &QPushButton::clicked, this, &HackTime::allerParticipants);
    connect(ui->btnAtelierComp, &QPushButton::clicked, this, &HackTime::allerAteliers);
    connect(ui->btnEmployesComp, &QPushButton::clicked, this, &HackTime::allerEmployes);
    // Équipes
    connect(ui->pushButton_2, &QPushButton::clicked, this, &HackTime::allerCompetitions);
    connect(ui->pushButton_9, &QPushButton::clicked, this, &HackTime::allerEquipes);
    connect(ui->pushButton_8, &QPushButton::clicked, this, &HackTime::allerParticipants);
    connect(ui->pushButton_7, &QPushButton::clicked, this, &HackTime::allerAteliers);
    connect(ui->pushButton_6, &QPushButton::clicked, this, &HackTime::allerEmployes);
    // Participants
    connect(ui->btnCompetitionsPart, &QPushButton::clicked, this, &HackTime::allerCompetitions);
    connect(ui->btnEquipesPart, &QPushButton::clicked, this, &HackTime::allerEquipes);
    connect(ui->btnParticipantsPart, &QPushButton::clicked, this, &HackTime::allerParticipants);
    connect(ui->btnAtelierPart, &QPushButton::clicked, this, &HackTime::allerAteliers);
    connect(ui->btnEmployesPart, &QPushButton::clicked, this, &HackTime::allerEmployes);
    // Ateliers
    connect(ui->btnCompetitionsAtelier, &QPushButton::clicked, this, &HackTime::allerCompetitions);
    connect(ui->btnEquipesAtelier, &QPushButton::clicked, this, &HackTime::allerEquipes);
    connect(ui->btnParticipantsAtelier, &QPushButton::clicked, this, &HackTime::allerParticipants);
    connect(ui->btnAtelierAtelier, &QPushButton::clicked, this, &HackTime::allerAteliers);
    connect(ui->btnEmployesAtelier, &QPushButton::clicked, this, &HackTime::allerEmployes);
    // Employés
    connect(ui->boutonCompetitions, &QPushButton::clicked, this, &HackTime::allerCompetitions);
    connect(ui->boutonEquipes, &QPushButton::clicked, this, &HackTime::allerEquipes);
    connect(ui->boutonParticipants, &QPushButton::clicked, this, &HackTime::allerParticipants);
    connect(ui->boutonAtelier, &QPushButton::clicked, this, &HackTime::allerAteliers);
    connect(ui->boutonEmployes, &QPushButton::clicked, this, &HackTime::allerEmployes);

    initCompetition();
    initEquipe();
    initParticipant();
    initAtelier();
    initEmploye();

    // déconnexion depuis la page Employés (menu du bouton utilisateur en haut à droite)
    if (QMenu *menu = ui->boutonUtilisateur->menu()) {
        menu->addSeparator();
        connect(menu->addAction("🚪  Se déconnecter"), &QAction::triggered, this, &HackTime::deconnexionComp);
    }
    // bouton « Se déconnecter » en bas du menu de chaque gestion
    for (QBoxLayout *menu : {static_cast<QBoxLayout *>(ui->sidebarLayoutComp), static_cast<QBoxLayout *>(ui->verticalLayout),
                             static_cast<QBoxLayout *>(ui->sidebarLayoutPart), static_cast<QBoxLayout *>(ui->sidebarLayoutAtelier),
                             static_cast<QBoxLayout *>(ui->dispositionSidebar)}) {
        QPushButton *sortir = new QPushButton("🚪  Se déconnecter");
        sortir->setCursor(Qt::PointingHandCursor);
        sortir->setStyleSheet("QPushButton { color:#EF4444; font-weight:bold; text-align:left; padding:10px 14px;"
                              " background:transparent; border:0; } QPushButton:hover { background:rgba(239,68,68,0.12);"
                              " border-radius:8px; }");
        connect(sortir, &QPushButton::clicked, this, &HackTime::deconnexionComp);
        menu->addWidget(sortir);
    }

    allerLogin();
}

HackTime::~HackTime()
{
    delete ui;
    ui = nullptr;
}

// =====================================================================
// === SLOTS GÉNÉRAUX (NAVIGATION ENTRE PAGES) =========================
// =====================================================================

void HackTime::allerLogin()
{
    limiterAcces("TOUT");               // à la déconnexion, plus aucune limite
    ui->stackedHackTime->setCurrentWidget(ui->pageLogin);
    setWindowTitle("HackTime - Connexion");
}

// Accès : chaque compte n'ouvre que SA gestion (colonne ACCES de la table EMPLOYE).
// "TOUT" = administrateur. Les boutons des autres gestions sont grisés dans tous les menus.
void HackTime::limiterAcces(const QString &module)
{
    accesModule = module.isEmpty() ? QString("TOUT") : module;
    const QList<QPair<QPushButton *, QString>> boutons = {
        // menu de la page Compétitions
        {ui->btnCompetitionsComp, "COMPETITIONS"}, {ui->btnEquipesComp, "EQUIPES"},
        {ui->btnParticipantsComp, "PARTICIPANTS"}, {ui->btnAtelierComp, "ATELIERS"},
        {ui->btnEmployesComp, "EMPLOYES"},
        // menu de la page Équipes
        {ui->pushButton_2, "COMPETITIONS"}, {ui->pushButton_9, "EQUIPES"},
        {ui->pushButton_8, "PARTICIPANTS"}, {ui->pushButton_7, "ATELIERS"}, {ui->pushButton_6, "EMPLOYES"},
        // menu de la page Participants
        {ui->btnCompetitionsPart, "COMPETITIONS"}, {ui->btnEquipesPart, "EQUIPES"},
        {ui->btnParticipantsPart, "PARTICIPANTS"}, {ui->btnAtelierPart, "ATELIERS"},
        {ui->btnEmployesPart, "EMPLOYES"},
        // menu de la page Ateliers
        {ui->btnCompetitionsAtelier, "COMPETITIONS"}, {ui->btnEquipesAtelier, "EQUIPES"},
        {ui->btnParticipantsAtelier, "PARTICIPANTS"}, {ui->btnAtelierAtelier, "ATELIERS"},
        {ui->btnEmployesAtelier, "EMPLOYES"},
        // menu de la page Employés
        {ui->boutonCompetitions, "COMPETITIONS"}, {ui->boutonEquipes, "EQUIPES"},
        {ui->boutonParticipants, "PARTICIPANTS"}, {ui->boutonAtelier, "ATELIERS"},
        {ui->boutonEmployes, "EMPLOYES"}};
    for (const auto &b : boutons) {
        const bool permis = accesModule == "TOUT" || accesModule == b.second;
        b.first->setEnabled(permis);
        b.first->setToolTip(permis ? QString() : QString("Accès refusé : ce compte n'a pas accès à cette gestion"));
    }
}

// vrai si la gestion peut être ouverte ; sinon message d'accès refusé
bool HackTime::accesAutorise(const QString &module)
{
    if (accesModule == "TOUT" || accesModule == module) return true;
    QMessageBox::warning(this, "Accès refusé", "Ce compte n'a pas accès à cette gestion.");
    return false;
}

void HackTime::allerCompetitions()
{
    if (!accesAutorise("COMPETITIONS")) return;
    ui->stackedHackTime->setCurrentWidget(ui->pageCompetitions);
    setWindowTitle("HackTime - Compétitions");
}

void HackTime::allerEquipes()
{
    if (!accesAutorise("EQUIPES")) return;
    ui->stackedHackTime->setCurrentWidget(ui->pageEquipes);
    setWindowTitle("HackTime - Équipes");
}

void HackTime::allerParticipants()
{
    if (!accesAutorise("PARTICIPANTS")) return;
    ui->stackedHackTime->setCurrentWidget(ui->pageParticipants);
    setWindowTitle("HackTime - Participants");
}

void HackTime::allerAteliers()
{
    if (!accesAutorise("ATELIERS")) return;
    ui->stackedHackTime->setCurrentWidget(ui->pageAteliers);
    setWindowTitle("HackTime - Ateliers");
}

void HackTime::allerEmployes()
{
    if (!accesAutorise("EMPLOYES")) return;
    ui->stackedHackTime->setCurrentWidget(ui->pageEmployes);
    setWindowTitle("HackTime - Employés");
}

// Événements communs : chaque module ajoute ses cas dans sa zone ci-dessous.
bool HackTime::eventFilter(QObject *obj, QEvent *ev)
{
    if (!ui) return false;   // fenêtre en cours de fermeture

    // MODULE COMPETITION
    if (filtreEvenementsComp(obj, ev)) return true;

    return QMainWindow::eventFilter(obj, ev);
}

// =====================================================================
// === MODULE COMPETITION ==============================================
// =====================================================================

// 💡 Étudiant responsable du module Compétition travaille ici uniquement

void HackTime::initCompetition()
{
    initArduinoComp();   // scénario Arduino : borne de suivi
    fondLogin = QPixmap(":/images/login_bg.jpg");
    preparerLoginComp();
    preparerFenetreComp();
    afficherLoginComp();
}

// bouton « Se connecter » (page de connexion)
void HackTime::on_BLoginCompet_clicked()
{
    seConnecterComp();
}

// ----- données fixes et petites fonctions du module (espace de noms CompUI)
namespace CompUI {

static const int PAR_PAGE = 8;

static const QStringList THEMES = {"Environnement", "Santé", "Éducation", "Ville intelligente",
                                   "Agriculture", "Intelligence artificielle", "Développement",
                                   "Finance", "Autre"};
static const QStringList MODES = {"Présentiel", "En ligne", "Hybride"};
static const QStringList STATUTS = {"Planifiée", "En cours", "Terminée"};
static const QStringList SALLES = {"Amphi 1", "Amphi 2", "Salle A", "Salle B",
                                   "Lab Innovation", "Espace Coworking"};


static QString themeIcon(const QString &t)
{
    if (t == "Environnement") return "🍃";
    if (t == "Santé" || t == "Sante") return "❤️";
    if (t == "Éducation") return "🎓";
    if (t == "Ville intelligente") return "🏙️";
    if (t == "Agriculture") return "🌱";
    if (t == "Intelligence artificielle") return "🤖";
    if (t == "Développement") return "</>";
    if (t == "Finance") return "🪙";
    return "⭐";
}
static QString modeIcon(const QString &m)
{
    if (m == "En ligne") return "💻";
    if (m == "Hybride") return "🔀";
    return "🏢";
}
static QString statutBg(const QString &s)
{
    if (s == "En cours") return "#DDF3E4";
    if (s == "Terminée") return "#E5E9F0";
    return "#DCE9FF";
}
static QString statutFg(const QString &s)
{
    if (s == "En cours") return "#2E9E5B";
    if (s == "Terminée") return "#64748B";
    return "#2563EB";
}
static const QStringList VIDE = {"", "", "", ""};   // salle, jury, description, sponsors
static QString ouTiret(const QString &s) { return s.isEmpty() ? QString("-") : s; }

// le logo clignote doucement, en boucle
static QPropertyAnimation *clignoter(QWidget *w, QObject *parent)
{
    auto *effet = new QGraphicsOpacityEffect(w);
    w->setGraphicsEffect(effet);
    auto *anim = new QPropertyAnimation(effet, "opacity", parent);
    anim->setDuration(1400);
    anim->setKeyValueAt(0.0, 1.0);
    anim->setKeyValueAt(0.5, 0.25);
    anim->setKeyValueAt(1.0, 1.0);
    anim->setEasingCurve(QEasingCurve::InOutSine);
    anim->setLoopCount(-1);
    return anim;
}

// agrandit / réduit un widget avec une petite animation
static void animerTaille(QWidget *w, const QSize &cible)
{
    auto *anim = new QVariantAnimation(w);
    anim->setDuration(180);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->setStartValue(w->size());
    anim->setEndValue(cible);
    QObject::connect(anim, &QVariantAnimation::valueChanged, w,
                     [w](const QVariant &v) { w->setFixedSize(v.toSize()); });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}
} // namespace CompUI
using namespace CompUI;

// ----- LOGIN (page 0)
void HackTime::preparerLoginComp()
{
    // texte d'aide en bleu clair, lisible sur le fond sombre
    for (QLineEdit *e : {ui->EditLoginCompet, ui->EditPWDCompet}) {
        QPalette pal = e->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(170, 192, 235));
        e->setPalette(pal);
    }

    // œil dans le mot de passe : afficher / masquer
    QAction *oeil = ui->EditPWDCompet->addAction(QIcon(":/images/eye_off.png"), QLineEdit::TrailingPosition);
    oeil->setToolTip("Afficher le mot de passe");
    connect(oeil, &QAction::triggered, this, [this, oeil]() {
        const bool cache = ui->EditPWDCompet->echoMode() == QLineEdit::Password;
        ui->EditPWDCompet->setEchoMode(cache ? QLineEdit::Normal : QLineEdit::Password);
        oeil->setIcon(QIcon(cache ? ":/images/eye.png" : ":/images/eye_off.png"));
        oeil->setToolTip(cache ? "Masquer le mot de passe" : "Afficher le mot de passe");
    });

    // champs et bouton qui s'agrandissent au survol (voir eventFilter)
    ui->loginFormLayout->setColumnMinimumWidth(1, 400);
    ui->loginFormLayout->setRowMinimumHeight(0, 52);
    ui->loginFormLayout->setRowMinimumHeight(1, 52);
    ui->loginFormLayout->setRowMinimumHeight(4, 58);
    ui->EditLoginCompet->setFixedSize(360, 46);
    ui->EditPWDCompet->setFixedSize(360, 46);
    ui->BLoginCompet->setFixedSize(170, 52);
    for (QWidget *w : {(QWidget *)ui->EditLoginCompet, (QWidget *)ui->EditPWDCompet,
                       (QWidget *)ui->BLoginCompet})
        w->installEventFilter(this);

    // image de fond dessinée dans eventFilter
    ui->pageLogin->installEventFilter(this);
    clignotementLoginComp = clignoter(ui->logoLoginCompet, this);

    // Entrée : du nom d'utilisateur au mot de passe, puis connexion
    connect(ui->EditLoginCompet, &QLineEdit::returnPressed, this, [this]() { ui->EditPWDCompet->setFocus(); });
    connect(ui->EditPWDCompet, &QLineEdit::returnPressed, ui->BLoginCompet, &QPushButton::click);
}

void HackTime::afficherLoginComp()
{
    ui->EditLoginCompet->clear();
    ui->EditPWDCompet->clear();
    ui->EditPWDCompet->setEchoMode(QLineEdit::Password);
    ui->lblErrLoginCompet->hide();
    allerLogin();
    clignotementLoginComp->start();
    ui->EditLoginCompet->setFocus();
}

// Connexion : le compte est vérifié dans la table EMPLOYE (LOGIN, MDP) ; le ROLE donne les accès
//   colonne ACCES : TOUT (administrateur) ou une seule gestion (COMPETITIONS, EQUIPES, PARTICIPANTS, ATELIERS, EMPLOYES)
void HackTime::seConnecterComp()
{
    const QString utilisateur = ui->EditLoginCompet->text().trimmed();
    const QString mdp = ui->EditPWDCompet->text();
    if (utilisateur.isEmpty() || mdp.isEmpty()) {
        ui->lblErrLoginCompet->setText("Saisissez le nom d'utilisateur et le mot de passe.");
        ui->lblErrLoginCompet->show();
        return;
    }
    // le compte est cherché dans la table EMPLOYE d'Oracle (LOGIN, MDP) ; ACCES donne la gestion permise
    const QString acces = Competition::accesConnexion(utilisateur, mdp);
    if (acces.isEmpty()) {          // compte inconnu (ou base non connectée)
        ui->lblErrLoginCompet->setText("Nom d'utilisateur ou mot de passe incorrect.");
        ui->lblErrLoginCompet->show();
        ui->EditPWDCompet->clear();
        ui->EditPWDCompet->setFocus();
        return;
    }
    limiterAcces(acces);
    clignotementLoginComp->stop();
    static_cast<QGraphicsOpacityEffect *>(clignotementLoginComp->targetObject())->setOpacity(1.0);

    // compte d'une autre gestion : on ouvre directement sa page
    if (acces != "TOUT" && acces != "COMPETITIONS") {
        ui->lblErrLoginCompet->hide();
        roleComp.clear();                    // aucun droit sur les compétitions
        if (acces == "EQUIPES") allerEquipes();
        else if (acces == "PARTICIPANTS") allerParticipants();
        else if (acces == "ATELIERS") allerAteliers();
        else allerEmployes();
        return;
    }
    ui->lblErrLoginCompet->hide();
    roleComp = "Administrateur";
    clignotementLoginComp->stop();
    static_cast<QGraphicsOpacityEffect *>(clignotementLoginComp->targetObject())->setOpacity(1.0);

    ui->adminComp->setText(QString("👤  <b>%1</b>  ▾").arg(acces == "TOUT" ? roleComp : QString("Resp. compétitions")));
    ui->adminComp->setToolTip("Cliquer pour se déconnecter");
    ui->cardAddComp->setVisible(true);
    on_btnClearComp_clicked();

    allerCompetitions();
    afficherComp();
    indexArduinoComp = 0;
    envoyerArduinoComp();   // la borne affiche la compétition en cours et son planning
}

void HackTime::deconnexionComp()
{
    if (QMessageBox::question(this, "Déconnexion", "Se déconnecter de HackTime ?") != QMessageBox::Yes)
        return;
    roleComp.clear();
    afficherLoginComp();
}

bool HackTime::peutModifierComp() const { return roleComp == "Administrateur" || roleComp == "Organisateur"; }
bool HackTime::peutSupprimerComp() const { return roleComp == "Administrateur"; }

// ----- Événements : fond du login, survol, courbes, clic sur le nom, molette
bool HackTime::filtreEvenementsComp(QObject *obj, QEvent *ev)
{
    if (!ui) return false;   // fenêtre en cours de fermeture

    // fond « circuits » de la page de connexion, sans déformation
    if (obj == ui->pageLogin && ev->type() == QEvent::Paint) {
        QWidget *p = ui->pageLogin;
        const QSize voulue = fondLogin.size().scaled(p->size(), Qt::KeepAspectRatioByExpanding);
        if (fondLoginAjuste.size() != voulue)
            fondLoginAjuste = fondLogin.scaled(p->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        QPainter painter(p);
        painter.drawPixmap((p->width() - fondLoginAjuste.width()) / 2,
                           (p->height() - fondLoginAjuste.height()) / 2, fondLoginAjuste);
        return true;
    }

    // champs et bouton du login : plus grands au survol (et pendant la saisie)
    if (obj == ui->EditLoginCompet || obj == ui->EditPWDCompet || obj == ui->BLoginCompet) {
        QWidget *w = static_cast<QWidget *>(obj);
        const bool estBouton = (obj == ui->BLoginCompet);
        if (ev->type() == QEvent::Enter) w->setProperty("survol", true);
        if (ev->type() == QEvent::Leave) w->setProperty("survol", false);
        if (ev->type() == QEvent::Enter || ev->type() == QEvent::Leave
            || ev->type() == QEvent::FocusIn || ev->type() == QEvent::FocusOut) {
            const bool grand = w->property("survol").toBool() || (!estBouton && w->hasFocus());
            const QSize cible = estBouton ? (grand ? QSize(190, 58) : QSize(170, 52))
                                          : (grand ? QSize(400, 52) : QSize(360, 46));
            if (w->size() != cible) animerTaille(w, cible);
        }
        return false;
    }

    // courbes des statistiques, dessinées dans le QLabel « statsChart »
    if (obj == ui->statsChartComp && ev->type() == QEvent::Paint) {
        dessinerCourbesComp(ui->statsChartComp);
        return true;
    }
    // même graphique, en grand, dans la fenêtre des statistiques
    if (zoneCourbesStatsComp && obj == zoneCourbesStatsComp && ev->type() == QEvent::Paint) {
        dessinerCourbesComp(zoneCourbesStatsComp);
        return true;
    }

    // clic sur le nom en haut à droite -> déconnexion
    if (obj == ui->adminComp) {
        if (ev->type() == QEvent::MouseButtonPress) {
            deconnexionComp();
            return true;
        }
        return false;
    }

    // molette sur un champ du formulaire : fait défiler la colonne au lieu de changer la valeur
    if (ev->type() == QEvent::Wheel && obj->property("bloquerMoletteComp").toBool()) {
        ev->ignore();
        return true;
    }
    return false;
}

// ----- Mise en place de la page Compétitions (page 1)
// ----- liste déroulante des jurys : les employés « Jury » du module Employés (table EMPLOYE)
void HackTime::remplirJurysComp(const QVariant &choisi)
{
    QSignalBlocker bloque(ui->aJury);
    ui->aJury->clear();
    const auto jurys = Competition::listerJurys();
    for (const auto &j : jurys)
        ui->aJury->addItem(j.second, j.first);              // texte = nom, donnée = ID_EMPLOYE
    if (jurys.isEmpty()) {
        // aucun employé Jury : on l'indique dans la liste (ligne non sélectionnable)
        ui->aJury->addItem("Aucun jury : ajoutez un employé « Jury » dans Employés", 0);
        if (auto *m = qobject_cast<QStandardItemModel *>(ui->aJury->model()))
            m->item(0)->setEnabled(false);
    }
    ui->aJury->setCurrentIndex(ui->aJury->findData(choisi));
    if (ui->aJury->currentData().toInt() <= 0) ui->aJury->setCurrentIndex(-1);   // « Choisir un jury »
}

void HackTime::preparerFenetreComp()
{
    // champ Description en blanc, comme les autres champs du formulaire
    ui->aDescription->setStyleSheet(
        "QPlainTextEdit { background:#FFFFFF; color:#1F2937; border:1px solid #D6DEEB;"
        " border-radius:8px; padding:6px; }"
        "QPlainTextEdit:focus { border:1px solid #2563EB; }");
    QPalette palDescription = ui->aDescription->palette();
    palDescription.setColor(QPalette::Base, Qt::white);
    palDescription.setColor(QPalette::Text, QColor("#1F2937"));
    palDescription.setColor(QPalette::PlaceholderText, QColor("#9CA3AF"));
    ui->aDescription->setPalette(palDescription);

    ui->SWCompet->setCurrentIndex(0);
    ui->adminComp->setCursor(Qt::PointingHandCursor);
    ui->adminComp->installEventFilter(this);
    ui->rightScrollComp->viewport()->setAutoFillBackground(false);
    ui->rightColComp->setAutoFillBackground(false);
    clignoter(ui->logoComp, this)->start();
    ui->statsChartComp->setMinimumHeight(180);
    ui->statsChartComp->installEventFilter(this);

    // tableau
    QTableWidget *t = ui->tableComp;
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    // Nom et Thème se partagent toute la place restante : tout reste visible, sans barre de défilement
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setTextElideMode(Qt::ElideNone);   // jamais de « ... » : un texte trop long passe à la ligne
    t->setWordWrap(true);
    const int largeurs[] = {70, 0, 0, 90, 90, 115, 100, 105, 120};
    for (int i = 0; i < t->columnCount() && i < 9; ++i)
        if (largeurs[i]) t->setColumnWidth(i, largeurs[i]);
    t->setColumnHidden(0, true);   // l'ID reste dans le tableau (pour les actions) mais n'est pas affiché
    ui->aIdLabelComp->hide();
    ui->aIdComp->hide();
    ui->dIdComp->hide();
    connect(t, &QTableWidget::itemSelectionChanged, this, [this]() {
        const auto lignes = ui->tableComp->selectionModel()->selectedRows();
        if (lignes.isEmpty()) return;
        idSelectionneComp = ui->tableComp->item(lignes.first().row(), 0)->text().toInt();
        afficherDetailsComp();
    });

    // MÉTIER : recherche, filtres et tri
    ui->fStatutComp->addItem("Tous");  ui->fStatutComp->addItems(STATUTS);
    ui->fTheme->addItem("Tous");   ui->fTheme->addItems(THEMES);
    ui->fDateComp->addItem("Toutes");
    ui->fSortComp->addItems({"Date début ↑", "Date début ↓", "Date fin ↑", "Date fin ↓", "Nom (A → Z)"});

    // recherche par nom : texte d'aide en gris
    for (QLineEdit *e : {ui->searchComp, ui->topSearchComp}) {
        e->setPlaceholderText("Rechercher un nom de compétition");
        QPalette pal = e->palette();
        pal.setColor(QPalette::PlaceholderText, QColor("#94A3B8"));
        e->setPalette(pal);
        e->setClearButtonEnabled(true);
    }
    // la recherche du haut et celle de la liste écrivent dans le même champ
    connect(ui->topSearchComp, &QLineEdit::textChanged, ui->searchComp, &QLineEdit::setText);
    connect(ui->searchComp, &QLineEdit::textChanged, this, [this]() { pageComp = 0; appliquerFiltresComp(); });
    for (QComboBox *c : {ui->fStatutComp, ui->fTheme, ui->fDateComp, ui->fSortComp})
        connect(c, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) { pageComp = 0; appliquerFiltresComp(); });

    // formulaire d'ajout / de modification
    ui->aTheme->addItems(THEMES);
    ui->aMode->addItems(MODES);
    ui->aStatut->addItems(STATUTS);
    ui->aSalleComp->addItems(SALLES);
    ui->aConflictComp->hide();
    for (QWidget *f : {(QWidget *)ui->aTheme, (QWidget *)ui->aDebut, (QWidget *)ui->aFin,
                       (QWidget *)ui->aMode, (QWidget *)ui->aMax, (QWidget *)ui->aSalleComp,
                       (QWidget *)ui->aStatut}) {
        f->setFocusPolicy(Qt::StrongFocus);
        f->setProperty("bloquerMoletteComp", true);
        f->installEventFilter(this);
    }
    connect(ui->aNom, &QLineEdit::returnPressed, this, &HackTime::on_btnSaveComp_clicked);
    // nom : lettres seulement (accents, espaces, tirets et apostrophes acceptés) ; les chiffres ne s'écrivent pas
    ui->aNom->setValidator(new QRegularExpressionValidator(QRegularExpression("[\\p{L} '\\-]{0,100}"), ui->aNom));
    connect(ui->aMode, &QComboBox::currentTextChanged, this,
            [this](const QString &m) { ui->aSalleComp->setEnabled(m != "En ligne"); });

    // MÉTIERS : calendrier, export PDF, export Excel
    connect(ui->btnCalendar, &QPushButton::clicked, this, &HackTime::ouvrirCalendrierComp);
    // « Voir les statistiques » : ouvre l'onglet Statistiques
    ui->btnReports->setText("📊  Voir les statistiques");
    ui->btnExportPdfComp->setText("🖼️  Affiches PDF");
    ui->btnExportPdfComp->setToolTip("Affiches PDF des compétitions affichées (une page par compétition)");
    ui->ongletsComp->setCurrentWidget(ui->ongletListeComp);
    ui->cardStatutComp->hide();   // les statistiques sont maintenant dans l'onglet « Statistiques »
    ui->ongletsComp->setStyleSheet(
        "QTabWidget::pane { border:none; border-top:1px solid #e1e7f2; }"
        "QTabBar { qproperty-drawBase:0; }"
        "QTabBar::tab { background:transparent; color:#65708b; padding:10px 16px; font-weight:bold;"
        "  border:none; border-bottom:3px solid transparent; }"
        "QTabBar::tab:hover { color:#0f1a38; }"
        "QTabBar::tab:selected { color:#1a5ae8; border-bottom:3px solid #1a5ae8; }"
        "QScrollArea, QWidget#contenuStatsComp { background:transparent; }"
        "QFrame#carteStat { background:#FFFFFF; border:1px solid #DCE5F0; border-radius:12px; }"
        "QProgressBar { background:#EDF2F9; border:0; border-radius:5px; }");
    preparerPlanningComp();   // MÉTIER : onglet « Planning » (planning détaillé de chaque compétition)
    connect(ui->btnReports, &QPushButton::clicked, this, &HackTime::ouvrirStatistiquesComp);
    connect(ui->btnExportPdfComp, &QPushButton::clicked, this, &HackTime::exporterPdfComp);
    connect(ui->btnExportExcelComp, &QPushButton::clicked, this, &HackTime::exporterExcelComp);

    // en revenant sur la page Compétitions, la liste des jurys est relue
    // (des employés JURY ont pu être ajoutés dans le module Employés)
    connect(ui->stackedHackTime, &QStackedWidget::currentChanged, this, [this]() {
        if (ui->stackedHackTime->currentWidget() != ui->pageCompetitions || roleComp.isEmpty()) return;
        const QVariant choisi = ui->aJury->currentData();
        remplirJurysComp(choisi);
    });

    on_btnClearComp_clicked();
}

// ----- AFFICHER (lecture dans la base)
void HackTime::afficherComp()
{
    // liste déroulante « Jury » : les employés de rôle JURY (table EMPLOYE)
    {
        const QVariant choisi = ui->aJury->currentData();
        remplirJurysComp(choisi);
    }

    listeComp = Competition::lister();
    chargerInfosComp();
    if (indexDeComp(idSelectionneComp) < 0)
        idSelectionneComp = listeComp.isEmpty() ? 0 : listeComp.first().getId();
    remplirAnneesComp();
    appliquerFiltresComp();
    mettreAJourStatistiquesComp();
    afficherDetailsComp();
}

// ----- MÉTIER : recherche, filtres et tri
// garde dans « filtree » les compétitions qui correspondent à la recherche
// et aux filtres, triées selon « Trier par », puis remplit le tableau
void HackTime::appliquerFiltresComp()
{
    const QString recherche = ui->searchComp->text().trimmed().toLower();
    const QString statut = ui->fStatutComp->currentText();
    const QString theme = ui->fTheme->currentText();
    const QString annee = ui->fDateComp->currentText();

    filtreeComp.clear();
    for (const Competition &c : listeComp) {
        // recherche : uniquement dans le nom de la compétition
        if (!recherche.isEmpty() && !c.getNom().toLower().contains(recherche)) continue;
        if (statut != "Tous" && c.getStatut() != statut) continue;
        if (theme != "Tous" && c.getTheme() != theme) continue;
        if (annee != "Toutes" && QString::number(c.getDateDebut().year()) != annee) continue;
        filtreeComp.append(c);
    }

    const int tri = ui->fSortComp->currentIndex();
    std::stable_sort(filtreeComp.begin(), filtreeComp.end(), [tri](const Competition &a, const Competition &b) {
        switch (tri) {
        case 0: return a.getDateDebut() < b.getDateDebut();   // Date début ↑
        case 1: return a.getDateDebut() > b.getDateDebut();   // Date début ↓
        case 2: return a.getDateFin() < b.getDateFin();       // Date fin ↑
        case 3: return a.getDateFin() > b.getDateFin();       // Date fin ↓
        default: return a.getNom().localeAwareCompare(b.getNom()) < 0;   // Nom (A → Z)
        }
    });

    const int nbPages = std::max(1, (int(filtreeComp.size()) + PAR_PAGE - 1) / PAR_PAGE);
    pageComp = std::max(0, std::min(pageComp, nbPages - 1));

    // la carte « Détails » suit le résultat : rien si aucun nom ne correspond
    bool visible = false;
    for (const Competition &c : filtreeComp)
        if (c.getId() == idSelectionneComp) visible = true;
    if (!visible) idSelectionneComp = filtreeComp.isEmpty() ? 0 : filtreeComp.first().getId();
    remplirTableauComp();
    afficherDetailsComp();
}

// filtre « Année » : les années de début présentes dans la base
void HackTime::remplirAnneesComp()
{
    const QString actuelle = ui->fDateComp->currentText();
    QStringList annees;
    for (const Competition &c : listeComp) {
        const QString a = QString::number(c.getDateDebut().year());
        if (!annees.contains(a)) annees << a;
    }
    annees.sort();
    QSignalBlocker bloque(ui->fDateComp);
    ui->fDateComp->clear();
    ui->fDateComp->addItem("Toutes");
    ui->fDateComp->addItems(annees);
    const int i = ui->fDateComp->findText(actuelle);
    ui->fDateComp->setCurrentIndex(i >= 0 ? i : 0);
}

// remet la recherche et les filtres à zéro (après un ajout)
void HackTime::reinitialiserFiltresComp()
{
    QSignalBlocker b1(ui->searchComp), b2(ui->topSearchComp), b3(ui->fStatutComp), b4(ui->fTheme), b5(ui->fDateComp);
    ui->searchComp->clear();
    ui->topSearchComp->clear();
    ui->fStatutComp->setCurrentIndex(0);
    ui->fTheme->setCurrentIndex(0);
    ui->fDateComp->setCurrentIndex(0);
}

void HackTime::remplirTableauComp()
{
    const int nbPages = std::max(1, (int(filtreeComp.size()) + PAR_PAGE - 1) / PAR_PAGE);
    const int debut = pageComp * PAR_PAGE;
    const int nb = std::max(0, std::min(PAR_PAGE, int(filtreeComp.size()) - debut));

    QTableWidget *t = ui->tableComp;
    {
        QSignalBlocker bloque(t);
        t->clearContents();
        t->setRowCount(nb);
        for (int r = 0; r < nb; ++r) {
            const Competition &c = filtreeComp.at(debut + r);
            auto cellule = [](const QString &texte, bool centre = false) {
                QTableWidgetItem *it = new QTableWidgetItem(texte);
                if (centre) it->setTextAlignment(Qt::AlignCenter);
                return it;
            };
            QTableWidgetItem *idItem = cellule(QString::number(c.getId()));
            idItem->setForeground(QColor("#1665E8"));
            t->setItem(r, 0, idItem);
            QTableWidgetItem *nomItem = cellule(c.getNom());
            nomItem->setToolTip(c.getNom());
            QFont gras = nomItem->font();
            gras.setBold(true);
            nomItem->setFont(gras);
            t->setItem(r, 1, nomItem);
            t->setItem(r, 2, cellule(themeIcon(c.getTheme()) + "  " + c.getTheme()));
            t->setItem(r, 3, cellule(c.getDateDebut().toString("dd/MM/yyyy")));
            t->setItem(r, 4, cellule(c.getDateFin().toString("dd/MM/yyyy")));
            t->setItem(r, 5, cellule(modeIcon(c.getMode()) + "  " + c.getMode()));
            t->setItem(r, 6, cellule(QString::number(c.getNbMaxMembres()), true));
            t->setCellWidget(r, 7, creerBadgeComp(c.getStatut()));
            t->setCellWidget(r, 8, creerActionsComp(c.getId()));
            if (c.getId() == idSelectionneComp) t->selectRow(r);
        }
    }
    // hauteur des lignes : s'adapte si un nom ou un thème passe sur 2 lignes
    {
        t->resizeRowsToContents();
        for (int r = 0; r < nb; ++r)
            t->setRowHeight(r, std::max(t->rowHeight(r), 50));   // garde la place des pastilles
    }
    const int total = int(filtreeComp.size());
    ui->footerComp->setText(QString("Affichage de %1 à %2 sur %3 compétitions")
                            .arg(total ? debut + 1 : 0).arg(debut + nb).arg(total));
    construirePagesComp(nbPages);
}

// boutons ‹ 1 2 3 › sous le tableau
void HackTime::construirePagesComp(int nbPages)
{
    while (QLayoutItem *it = ui->pagerLayoutComp->takeAt(0)) {
        if (QWidget *w = it->widget()) { w->hide(); w->deleteLater(); }
        delete it;
    }
    auto aller = [this](int p) { pageComp = p; remplirTableauComp(); };
    QPushButton *prec = new QPushButton("‹");
    prec->setObjectName("page");
    prec->setEnabled(pageComp > 0);
    connect(prec, &QPushButton::clicked, this, [this, aller]() { aller(pageComp - 1); });
    ui->pagerLayoutComp->addWidget(prec);
    for (int p = 0; p < nbPages; ++p) {
        QPushButton *b = new QPushButton(QString::number(p + 1));
        b->setObjectName(p == pageComp ? "pageOn" : "page");
        connect(b, &QPushButton::clicked, this, [aller, p]() { aller(p); });
        ui->pagerLayoutComp->addWidget(b);
    }
    QPushButton *suiv = new QPushButton("›");
    suiv->setObjectName("page");
    suiv->setEnabled(pageComp < nbPages - 1);
    connect(suiv, &QPushButton::clicked, this, [this, aller]() { aller(pageComp + 1); });
    ui->pagerLayoutComp->addWidget(suiv);
}

QWidget *HackTime::creerBadgeComp(const QString &statut)
{
    QLabel *lab = new QLabel(statut);
    lab->setAlignment(Qt::AlignCenter);
    lab->setStyleSheet(QString("background:%1;color:%2;border-radius:11px;padding:3px 12px;"
                               "font-size:12px;").arg(statutBg(statut), statutFg(statut)));
    QWidget *w = new QWidget;
    QHBoxLayout *l = new QHBoxLayout(w);
    l->setContentsMargins(4, 0, 4, 0);
    l->addWidget(lab);
    return w;
}

// 👁 voir   ✏️ modifier   🗑️ supprimer
QWidget *HackTime::creerActionsComp(int id)
{
    QWidget *w = new QWidget;
    QHBoxLayout *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(2);
    QPushButton *voir = new QPushButton("👁"), *modif = new QPushButton("✏️"), *suppr = new QPushButton("🗑️");
    voir->setToolTip("Voir les détails");
    modif->setToolTip("Modifier");
    suppr->setToolTip("Supprimer");
    for (QPushButton *b : {voir, modif, suppr}) {
        b->setObjectName("act");
        b->setCursor(Qt::PointingHandCursor);
        l->addWidget(b);
    }
    modif->setVisible(peutModifierComp());    // le jury ne modifie pas
    suppr->setVisible(peutSupprimerComp());   // seul l'administrateur supprime
    connect(voir, &QPushButton::clicked, this, [this, id]() {
        idSelectionneComp = id;
        afficherDetailsComp();   // la carte « Détails » à côté de la liste se remplit
        ui->rightScrollComp->ensureWidgetVisible(ui->cardDetailsComp);
    });
    connect(modif, &QPushButton::clicked, this, [this, id]() { chargerFormulaireComp(id); });
    connect(suppr, &QPushButton::clicked, this, [this, id]() { supprimerComp(id); });
    return w;
}

int HackTime::indexDeComp(int id) const
{
    for (int i = 0; i < listeComp.size(); ++i)
        if (listeComp.at(i).getId() == id) return i;
    return -1;
}

// ----- AJOUTER / MODIFIER (formulaire de la colonne droite)
Competition HackTime::lireFormulaireComp() const
{
    Competition c(ui->aNom->text(), ui->aTheme->currentText(), ui->aDebut->date(),
                  ui->aFin->date(), ui->aMax->value(), ui->aStatut->currentText(),
                  ui->aMode->currentText());
    c.setId(idEnModificationComp);
    c.setIdJury(ui->aJury->currentData().toInt());   // colonne ID_JURY dans Oracle
    // colonne SALLE dans Oracle (pas de salle pour une compétition en ligne)
    c.setSalle(ui->aMode->currentText() == "En ligne" ? QString() : ui->aSalleComp->currentText().simplified());
    if (c.getIdJury() > 0) c.setNomJury(ui->aJury->currentText());   // pour l'affiche
    return c;
}

void HackTime::on_btnSaveComp_clicked()
{
    if (!peutModifierComp()) return;
    Competition c = lireFormulaireComp();
    const QString erreur = c.verifier();
    if (!erreur.isEmpty()) {
        ui->aErrComp->setText(erreur);
        ui->aErrComp->show();
        return;
    }
    ui->aErrComp->hide();

    const bool ajout = (idEnModificationComp == 0);
    const bool ok = ajout ? c.ajouter() : c.modifier();   // CRUD dans la base Oracle
    if (!ok) {
        QMessageBox::critical(this, ajout ? "Ajout" : "Modification",
                              (ajout ? "La compétition n'a pas été ajoutée :\n"
                                     : "La compétition n'a pas été modifiée :\n")
                                  + Competition::derniereErreur());
        return;
    }

    if (!ajout) Competition::changerSallePlanning(c.getId(), c.getSalle());   // le planning suit la salle

    // informations de l'interface (pas dans la table COMPETITION)
    QStringList noms;
    for (const QString &s : ui->aSponsors->text().split(',', Qt::SkipEmptyParts))
        if (!s.simplified().isEmpty()) noms << s.simplified();
    infosComp[c.getId()] = {c.getMode() == "En ligne" ? QString() : ui->aSalleComp->currentText().simplified(),
                        QString(),   // le jury est enregistré dans Oracle (ID_JURY)
                        ui->aDescription->toPlainText().trimmed(), noms.join(", ")};
    enregistrerInfosComp();

    QMessageBox::information(this, ajout ? "Ajout" : "Modification",
                             QString("Compétition « %1 » %2.").arg(c.getNom(), ajout ? "ajoutée" : "modifiée"));
    idSelectionneComp = c.getId();
    on_btnClearComp_clicked();
    if (ajout) reinitialiserFiltresComp();   // la nouvelle compétition doit être visible
    afficherComp();
    if (ajout) {   // aller à la page du nouvel élément
        for (int i = 0; i < filtreeComp.size(); ++i)
            if (filtreeComp.at(i).getId() == idSelectionneComp) pageComp = i / PAR_PAGE;
        remplirTableauComp();
    }
}

void HackTime::on_btnClearComp_clicked()
{
    idEnModificationComp = 0;
    ui->lblAddComp->setText("Ajouter une compétition");
    ui->btnSaveComp->setText("Enregistrer");
    ui->aIdComp->setText("Auto");
    ui->aNom->clear();
    ui->aTheme->setCurrentIndex(0);
    ui->aDebut->setDate(QDate::currentDate());
    ui->aFin->setDate(QDate::currentDate().addDays(2));
    ui->aMode->setCurrentIndex(0);
    ui->aMax->setValue(5);
    ui->aStatut->setCurrentIndex(0);
    ui->aSalleComp->setCurrentIndex(-1);
    ui->aJury->setCurrentIndex(-1);
    ui->aDescription->clear();
    ui->aSponsors->clear();
    ui->aErrComp->hide();
}

void HackTime::chargerFormulaireComp(int id)
{
    const int i = indexDeComp(id);
    if (i < 0 || !peutModifierComp()) return;
    const Competition &c = listeComp.at(i);
    const QStringList x = infosComp.value(id, VIDE);

    idEnModificationComp = id;
    idSelectionneComp = id;
    ui->lblAddComp->setText("Modifier la compétition");
    ui->btnSaveComp->setText("Modifier");
    ui->aIdComp->setText(QString::number(id));
    ui->aNom->setText(c.getNom());
    ui->aTheme->setCurrentText(c.getTheme());
    ui->aDebut->setDate(c.getDateDebut());
    ui->aFin->setDate(c.getDateFin());
    ui->aMode->setCurrentText(c.getMode());
    ui->aMax->setValue(c.getNbMaxMembres());
    ui->aStatut->setCurrentText(c.getStatut());
    ui->aSalleComp->setCurrentText(c.getSalle().isEmpty() ? x.value(0) : c.getSalle());
    // jury : l'employé ID_JURY lu dans Oracle
    ui->aJury->setCurrentIndex(ui->aJury->findData(c.getIdJury()));
    ui->aDescription->setPlainText(x.value(2));
    ui->aSponsors->setText(x.value(3));
    ui->aErrComp->hide();
    afficherDetailsComp();
    ui->rightScrollComp->ensureWidgetVisible(ui->cardAddComp);
    ui->aNom->setFocus();
}

// ----- SUPPRIMER
void HackTime::supprimerComp(int id)
{
    const int i = indexDeComp(id);
    if (i < 0 || !peutSupprimerComp()) return;
    const auto rep = QMessageBox::question(this, "Supprimer",
                                           QString("Supprimer la compétition « %1 » ?").arg(listeComp.at(i).getNom()));
    if (rep != QMessageBox::Yes) return;
    if (!Competition::supprimer(id)) {   // CRUD dans la base Oracle
        QMessageBox::critical(this, "Supprimer", "La compétition n'a pas été supprimée :\n"
                                                     + Competition::derniereErreur());
        return;
    }
    infosComp.remove(id);
    enregistrerInfosComp();
    if (idEnModificationComp == id) on_btnClearComp_clicked();
    afficherComp();
}

// ----- Informations de l'interface (salle, jury, description, sponsors)
static QString cheminInfos()
{
    return QCoreApplication::applicationDirPath() + "/competitions_extra.json";
}

void HackTime::chargerInfosComp()
{
    infosComp.clear();
    QFile f(cheminInfos());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject tout = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = tout.begin(); it != tout.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        infosComp[it.key().toInt()] = {o.value("salle").toString(), o.value("jury").toString(),
                                   o.value("description").toString(), o.value("sponsors").toString()};
    }
}

void HackTime::enregistrerInfosComp()
{
    QJsonObject tout;
    for (auto it = infosComp.cbegin(); it != infosComp.cend(); ++it) {
        QJsonObject o;
        o["salle"] = it.value().value(0);
        o["jury"] = it.value().value(1);
        o["description"] = it.value().value(2);
        o["sponsors"] = it.value().value(3);
        tout[QString::number(it.key())] = o;
    }
    QFile f(cheminInfos());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(tout).toJson());
}

// ----- Affichage seulement : détails, chiffres, statistiques
void HackTime::afficherDetailsComp()
{
    const int i = indexDeComp(idSelectionneComp);
    if (i < 0) {
        ui->dIcoComp->setText("🏆");
        ui->dNomComp->setText("Aucune sélection");
        ui->dIdComp->clear();
        ui->dBadgeComp->clear();
        ui->dBadgeComp->setStyleSheet("");
        for (QLabel *v : {ui->dTheme, ui->dDebut, ui->dFin, ui->dMode, ui->dMax, ui->dSalleComp,
                          ui->dJury, ui->dDescription, ui->dSponsors})
            v->setText("-");
        return;
    }
    const Competition &c = listeComp.at(i);
    const QStringList x = infosComp.value(c.getId(), VIDE);
    QLocale fr(QLocale::French);
    ui->dIcoComp->setText(themeIcon(c.getTheme()));
    ui->dNomComp->setText(c.getNom());
    ui->dIdComp->setText("ID : " + QString::number(c.getId()));
    ui->dBadgeComp->setText(c.getStatut());
    ui->dBadgeComp->setStyleSheet(QString("background:%1;color:%2;border-radius:10px;padding:2px 10px;"
                                      "font-size:11px;").arg(statutBg(c.getStatut()), statutFg(c.getStatut())));
    ui->dTheme->setText(c.getTheme());
    ui->dDebut->setText(fr.toString(c.getDateDebut(), "d MMMM yyyy"));
    ui->dFin->setText(fr.toString(c.getDateFin(), "d MMMM yyyy"));
    ui->dMode->setText(modeIcon(c.getMode()) + "  " + c.getMode());
    ui->dMax->setText(QString::number(c.getNbMaxMembres()));
    ui->dSalleComp->setText(c.getMode() == "En ligne" ? QString("En ligne (pas de salle)")
                                                      : ouTiret(c.getSalle().isEmpty() ? x.value(0) : c.getSalle()));
    ui->dJury->setText(ouTiret(c.getNomJury()));
    ui->dDescription->setText(ouTiret(x.value(2)));
    ui->dSponsors->setText(ouTiret(x.value(3)));

}

void HackTime::on_btnDetailsComp_clicked()
{
    const int i = indexDeComp(idSelectionneComp);
    if (i < 0) return;
    if (planCompetitionComp) {   // ouvre l'onglet « Planning » sur cette compétition
        const int k = planCompetitionComp->findData(idSelectionneComp);
        if (k >= 0) planCompetitionComp->setCurrentIndex(k);
        ui->ongletsComp->setCurrentWidget(ongletPlanningComp);
        return;
    }
    const Competition &c = listeComp.at(i);
    const QStringList x = infosComp.value(c.getId(), VIDE);
    QMessageBox::information(this, c.getNom(),
        QString("Thème : %1\nDébut : %2\nFin : %3\nMode : %4\nMembres max : %5\nStatut : %6")
                .arg(c.getTheme(), c.getDateDebut().toString("dd/MM/yyyy"),
                     c.getDateFin().toString("dd/MM/yyyy"), c.getMode())
                .arg(c.getNbMaxMembres()).arg(c.getStatut())
            + QString("\nSalle : %1\nJury : %2\nSponsors : %3\n\n%4")
                  .arg(ouTiret(c.getSalle().isEmpty() ? x.value(0) : c.getSalle()), ouTiret(c.getNomJury()),
                       ouTiret(x.value(3)), x.value(2)));
}

void HackTime::mettreAJourStatistiquesComp()
{
    const int total = int(listeComp.size());
    int equipes = 0;
    QMap<QString, int> parStatut, parTheme;
    QDate premier, dernier;
    for (const Competition &c : listeComp) {
        equipes += c.getNbMaxMembres();
        parStatut[c.getStatut()]++;
        parTheme[c.getTheme()]++;
        const QDate d = c.getDateDebut();
        if (!d.isValid()) continue;
        if (!premier.isValid() || d < premier) premier = d;
        if (!dernier.isValid() || d > dernier) dernier = d;
    }
    ui->kpiTotalComp->setText(QString::number(total));
    ui->kpiEquipes->setText(QString::number(equipes));
    // participants : nombre réel (gestion Participants) ; sinon estimation de 4 membres par équipe
    int nbParticipants = equipes * 4;
    QSqlQuery qPart("SELECT COUNT(*) FROM participant");
    if (qPart.next() && qPart.value(0).toInt() > 0) nbParticipants = qPart.value(0).toInt();
    ui->kpiPart->setText(QString::number(nbParticipants));
    ui->kpiCours->setText(QString::number(parStatut.value("En cours")));

    // courbes : une valeur par mois de début
    moisComp.clear();
    equipesParMoisComp.clear();
    participantsParMoisComp.clear();
    if (premier.isValid()) {
        QLocale fr(QLocale::French);
        for (QDate m(premier.year(), premier.month(), 1); m <= dernier; m = m.addMonths(1)) {
            int n = 0;
            for (const Competition &c : listeComp)
                if (c.getDateDebut().year() == m.year() && c.getDateDebut().month() == m.month())
                    n += c.getNbMaxMembres();
            moisComp << fr.toString(m, "MMM yy");
            equipesParMoisComp << n;
            participantsParMoisComp << n * 4;
        }
    }
    ui->statsChartComp->setText(QString());
    ui->statsChartComp->update();
    remplirOngletStatsComp();   // l'onglet « Statistiques » suit les données
    remplirChoixPlanningComp(); // l'onglet « Planning » suit aussi (compétitions ajoutées / supprimées)
    envoyerArduinoComp();       // la borne Arduino suit aussi

    const int faites = parStatut.value("En cours") + parStatut.value("Terminée");
    ui->lblTaux->setText(QString("<b>Taux de participation : %1 %</b>  (compétitions en cours ou terminées)")
                             .arg(total ? qRound(100.0 * faites / total) : 0));
    ui->legCoursComp->setText(QString::number(parStatut.value("En cours")));
    ui->legPlanifiee->setText(QString::number(parStatut.value("Planifiée")));
    ui->legTerminee->setText(QString::number(parStatut.value("Terminée")));

    // une barre par thème, du plus fréquent au moins fréquent
    QList<QPair<int, QString>> themes;
    for (auto it = parTheme.cbegin(); it != parTheme.cend(); ++it) themes.append({it.value(), it.key()});
    std::sort(themes.begin(), themes.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    while (QLayoutItem *it = ui->themesLayout->takeAt(0)) {
        if (QWidget *w = it->widget()) { w->hide(); w->deleteLater(); }
        delete it;
    }
    for (const auto &t : themes) {
        QWidget *ligne = new QWidget;
        QHBoxLayout *l = new QHBoxLayout(ligne);
        l->setContentsMargins(0, 0, 0, 0);
        QLabel *nom = new QLabel(themeIcon(t.second) + "  " + t.second);
        nom->setMinimumWidth(150);
        QProgressBar *barre = new QProgressBar;
        barre->setObjectName("themeBar");
        barre->setRange(0, qMax(1, total));
        barre->setValue(t.first);
        barre->setTextVisible(false);
        barre->setFixedHeight(8);
        QLabel *nb = new QLabel(QString::number(t.first));
        nb->setMinimumWidth(20);
        nb->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        l->addWidget(nom);
        l->addWidget(barre, 1);
        l->addWidget(nb);
        ui->themesLayout->addWidget(ligne);
    }
}

// deux courbes (équipes, participants estimés), un point par mois
void HackTime::dessinerCourbesComp(QWidget *zone)
{
    QPainter p(zone);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor grille("#E5EAF3"), axe("#94A3B8"), gris("#64748B");
    const QStringList noms = {"Équipes", "Participants (estimés)"};
    const QList<QColor> couleurs = {QColor("#2563EB"), QColor("#FF6B00")};
    const QVector<QVector<double>> series = {equipesParMoisComp, participantsParMoisComp};

    // légende
    QFont petit = zone->font();
    petit.setPixelSize(11);
    p.setFont(petit);
    qreal lx = 4;
    for (int s = 0; s < 2; ++s) {
        p.setPen(QPen(couleurs[s], 2.4));
        p.drawLine(QPointF(lx, 9), QPointF(lx + 14, 9));
        p.setPen(gris);
        const qreal w = p.fontMetrics().horizontalAdvance(noms[s]);
        p.drawText(QRectF(lx + 18, 0, w + 2, 18), Qt::AlignLeft | Qt::AlignVCenter, noms[s]);
        lx += 18 + w + 14;
    }

    const QRectF zoneCourbe(34, 30, zone->width() - 44, zone->height() - 52);
    if (moisComp.isEmpty()) {
        p.setPen(gris);
        p.drawText(zoneCourbe, Qt::AlignCenter, "Aucune donnée");
        return;
    }

    // échelle « ronde » : 1, 2, 5, 10, 20, 50…
    double maxi = 1;
    for (const auto &s : series)
        for (double v : s) maxi = std::max(maxi, v);
    const int graduations = 4;
    const double brut = std::max(1.0, maxi / graduations);
    const double puissance = std::pow(10.0, std::floor(std::log10(brut)));
    const double n = brut / puissance;
    const double pas = (n <= 1 ? 1 : n <= 2 ? 2 : n <= 5 ? 5 : 10) * puissance;
    const double yMax = pas * graduations;
    const int nb = int(moisComp.size());
    auto Y = [&](double v) { return zoneCourbe.bottom() - zoneCourbe.height() * v / yMax; };
    auto X = [&](int i) {
        return nb <= 1 ? zoneCourbe.center().x() : zoneCourbe.left() + zoneCourbe.width() * i / (nb - 1);
    };

    for (int t = 0; t <= graduations; ++t) {
        const double v = pas * t;
        p.setPen(QPen(t == 0 ? axe : grille, t == 0 ? 1.0 : 0.8));
        p.drawLine(QPointF(zoneCourbe.left(), Y(v)), QPointF(zoneCourbe.right(), Y(v)));
        p.setPen(gris);
        p.drawText(QRectF(0, Y(v) - 8, 28, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(v));
    }
    const int chaque = std::max(1, (nb + 4) / 5);
    for (int i = 0; i < nb; ++i) {
        if (i % chaque != 0 && i != nb - 1) continue;
        p.drawText(QRectF(X(i) - 32, zoneCourbe.bottom() + 4, 64, 16), Qt::AlignCenter, moisComp[i]);
    }

    for (int s = 0; s < 2; ++s) {
        QPainterPath chemin;
        for (int i = 0; i < nb; ++i) {
            const QPointF pt(X(i), Y(series[s].value(i)));
            if (i == 0) chemin.moveTo(pt); else chemin.lineTo(pt);
        }
        p.setPen(QPen(couleurs[s], 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(chemin);
        for (int i = 0; i < nb; ++i) {
            const QPointF pt(X(i), Y(series[s].value(i)));
            p.setPen(QPen(Qt::white, 1.5));
            p.setBrush(couleurs[s]);
            p.drawEllipse(pt, 3.6, 3.6);
            if (nb <= 8) {
                p.setPen(couleurs[s]);
                p.drawText(QRectF(pt.x() - 20, pt.y() - 19, 40, 14), Qt::AlignCenter,
                           QString::number(series[s].value(i)));
            }
        }
    }
}

// ----- MÉTIER : export PDF = les AFFICHES des compétitions affichées (une page par compétition)
void HackTime::exporterPdfComp()
{
    if (filtreeComp.isEmpty()) {
        QMessageBox::information(this, "Affiches PDF", "Aucune compétition à afficher.");
        return;
    }
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/HackTime";
    QDir().mkpath(dossier);
    QString chemin = QFileDialog::getSaveFileName(this, "Enregistrer les affiches",
                                                  dossier + "/Affiches_Competitions.pdf",
                                                  "Document PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive)) chemin += ".pdf";

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Portrait);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    pdf.setResolution(300);
    pdf.setTitle("HackTime : affiches des compétitions");
    pdf.setCreator("HackTime");

    QPainter p;
    if (!p.begin(&pdf)) {
        QMessageBox::warning(this, "Affiches PDF",
                             "Impossible de créer le fichier. Il est peut-être ouvert : fermez-le et réessayez.");
        return;
    }
    for (int i = 0; i < filtreeComp.size(); ++i) {
        if (i > 0) pdf.newPage();
        dessinerAfficheComp(p, filtreeComp.at(i));
    }
    p.end();
    afficherFichierComp("Affiches PDF", chemin);
}

// ----- MÉTIER : export Excel (.xlsx)
//  Un .xlsx est une archive ZIP de fichiers XML : elle est écrite ici
//  directement, sans bibliothèque externe (fichiers « stockés », sans compression).
static quint32 calculerCrc32(const QByteArray &data)
{
    static quint32 table[256];
    static bool pret = false;
    if (!pret) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        pret = true;
    }
    quint32 crc = 0xFFFFFFFFu;
    for (char ch : data) crc = table[(crc ^ quint8(ch)) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

static void ecrire16(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

static void ecrire32(QByteArray &out, quint32 v)
{
    for (int i = 0; i < 4; ++i) out.append(char((v >> (8 * i)) & 0xFF));
}

// archive ZIP : liste de {nom du fichier, contenu}
static QByteArray creerZip(const QList<QPair<QByteArray, QByteArray>> &fichiers)
{
    QByteArray out, central;
    for (const auto &f : fichiers) {
        const quint32 position = quint32(out.size());
        const quint32 crc = calculerCrc32(f.second);
        const quint32 taille = quint32(f.second.size());
        ecrire32(out, 0x04034b50); ecrire16(out, 20); ecrire16(out, 0); ecrire16(out, 0);
        ecrire16(out, 0); ecrire16(out, 0x21);
        ecrire32(out, crc); ecrire32(out, taille); ecrire32(out, taille);
        ecrire16(out, quint16(f.first.size())); ecrire16(out, 0);
        out += f.first;
        out += f.second;

        ecrire32(central, 0x02014b50); ecrire16(central, 20); ecrire16(central, 20);
        ecrire16(central, 0); ecrire16(central, 0); ecrire16(central, 0); ecrire16(central, 0x21);
        ecrire32(central, crc); ecrire32(central, taille); ecrire32(central, taille);
        ecrire16(central, quint16(f.first.size())); ecrire16(central, 0); ecrire16(central, 0);
        ecrire16(central, 0); ecrire16(central, 0); ecrire32(central, 0); ecrire32(central, position);
        central += f.first;
    }
    const quint32 debutCentral = quint32(out.size());
    out += central;
    ecrire32(out, 0x06054b50); ecrire16(out, 0); ecrire16(out, 0);
    ecrire16(out, quint16(fichiers.size())); ecrire16(out, quint16(fichiers.size()));
    ecrire32(out, quint32(central.size())); ecrire32(out, debutCentral); ecrire16(out, 0);
    return out;
}

static QString nomColonne(int index)   // 0 -> A, 1 -> B…
{
    QString nom;
    for (int n = index + 1; n > 0; n = (n - 1) / 26) nom.prepend(QChar('A' + (n - 1) % 26));
    return nom;
}

void HackTime::exporterExcelComp()
{
    if (filtreeComp.isEmpty()) {
        QMessageBox::information(this, "Exporter Excel", "Aucune compétition à exporter.");
        return;
    }
    QString chemin = QFileDialog::getSaveFileName(
        this, "Enregistrer le fichier Excel",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/Competitions_HackTime.xlsx",
        "Classeur Excel (*.xlsx)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".xlsx", Qt::CaseInsensitive)) chemin += ".xlsx";

    // lignes du tableau : en-tête, puis une ligne par compétition affichée
    QVector<QStringList> lignes;
    lignes.append({"Nom", "Thème", "Date début", "Date fin", "Mode", "Membres max",
                   "Statut", "Salle", "Jury", "Sponsors", "Description"});
    for (const Competition &c : filtreeComp) {
        const QStringList x = infosComp.value(c.getId(), VIDE);
        lignes.append({c.getNom(), c.getTheme(),
                       c.getDateDebut().toString("dd/MM/yyyy"), c.getDateFin().toString("dd/MM/yyyy"),
                       c.getMode(), QString::number(c.getNbMaxMembres()), c.getStatut(),
                       c.getSalle().isEmpty() ? x.value(0) : c.getSalle(), c.getNomJury(), x.value(3), x.value(2)});
    }
    const QList<int> colonnesNombres = {5};                          // Membres max
    const QList<int> largeurs = {34, 24, 13, 13, 13, 13, 13, 18, 34, 34, 60};

    const QByteArray entete = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    QString feuille =
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetViews><sheetView workbookViewId=\"0\">"
        "<pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/>"
        "</sheetView></sheetViews><cols>";
    for (int i = 0; i < largeurs.size(); ++i)
        feuille += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(i + 1).arg(largeurs[i]);
    feuille += "</cols><sheetData>";
    for (int r = 0; r < lignes.size(); ++r) {
        feuille += QString("<row r=\"%1\"%2>").arg(r + 1).arg(r == 0 ? " ht=\"22\" customHeight=\"1\"" : "");
        for (int c = 0; c < lignes[r].size(); ++c) {
            const QString ref = nomColonne(c) + QString::number(r + 1);
            const QString style = r == 0 ? "1" : "2";    // 1 = en-tête bleu, 2 = cellule avec bordure
            const QString valeur = lignes[r][c].toHtmlEscaped();
            if (r > 0 && colonnesNombres.contains(c))
                feuille += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref, style, valeur);
            else
                feuille += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                               .arg(ref, style, valeur);
        }
        feuille += "</row>";
    }
    feuille += QString("</sheetData><autoFilter ref=\"A1:%1%2\"/></worksheet>")
                   .arg(nomColonne(lignes[0].size() - 1)).arg(lignes.size());

    const QByteArray styles = entete +
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF1665E8\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
        "<borders count=\"2\"><border><left/><right/><top/><bottom/><diagonal/></border>"
        "<border><left style=\"thin\"><color rgb=\"FFD5DFEE\"/></left><right style=\"thin\"><color rgb=\"FFD5DFEE\"/></right>"
        "<top style=\"thin\"><color rgb=\"FFD5DFEE\"/></top><bottom style=\"thin\"><color rgb=\"FFD5DFEE\"/></bottom><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"3\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"/></xf></cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
    const QByteArray classeur = entete +
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"Compétitions\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>";
    const QByteArray liensClasseur = entete +
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "</Relationships>";
    const QByteArray liensRacine = entete +
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>";
    const QByteArray types = entete +
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "</Types>";

    const QByteArray xlsx = creerZip({{"[Content_Types].xml", types},
                                      {"_rels/.rels", liensRacine},
                                      {"xl/workbook.xml", classeur},
                                      {"xl/_rels/workbook.xml.rels", liensClasseur},
                                      {"xl/styles.xml", styles},
                                      {"xl/worksheets/sheet1.xml", entete + feuille.toUtf8()}});
    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "Exporter Excel",
                             "Impossible d'écrire le fichier. Il est peut-être ouvert dans Excel : fermez-le et réessayez.");
        return;
    }
    f.write(xlsx);
    f.close();
    afficherFichierComp("Exporter Excel", chemin);
}

// message de fin d'export, avec un bouton pour ouvrir le fichier
void HackTime::afficherFichierComp(const QString &titre, const QString &chemin)
{
    QMessageBox boite(QMessageBox::Information, titre,
                      "Fichier enregistré :\n" + QDir::toNativeSeparators(chemin), QMessageBox::NoButton, this);
    QPushButton *ouvrir = boite.addButton("Ouvrir", QMessageBox::AcceptRole);
    boite.addButton("Fermer", QMessageBox::RejectRole);
    boite.exec();
    if (boite.clickedButton() == ouvrir) QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

// ----- MÉTIER : calendrier des compétitions (nouvelle interface)
//  À gauche : le calendrier (jours colorés selon le statut, aujourd'hui en orange)
//  À droite : TOUTES les compétitions en cartes ; celles du jour choisi sont mises en avant.
//  Clic sur une carte : le calendrier va à sa date. Double-clic : carte « Détails ».
void HackTime::ouvrirCalendrierComp()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Calendrier des compétitions");
    dlg.resize(1040, 660);
    dlg.setStyleSheet(
        "QDialog { background:#F4F7FC; }"
        "QLabel { color:#0E1A2B; background:transparent; }"
        "QFrame#carteCal { background:#FFFFFF; border:1px solid #DCE5F0; border-radius:12px; }"
        "QPushButton#btnCal { background:#FFFFFF; color:#1665E8; border:1px solid #1665E8;"
        "  border-radius:8px; padding:6px 14px; font-weight:600; }"
        "QPushButton#btnCal:hover { background:#EAF1FF; }"
        "QCalendarWidget QWidget#qt_calendar_navigationbar { background:#1665E8; border-top-left-radius:10px;"
        "  border-top-right-radius:10px; min-height:44px; }"
        "QCalendarWidget QToolButton { color:white; font-size:15px; font-weight:700; background:transparent;"
        "  border:0; padding:4px 10px; }"
        "QCalendarWidget QToolButton:hover { background:rgba(255,255,255,0.18); border-radius:6px; }"
        "QCalendarWidget QToolButton::menu-indicator { image:none; }"
        "QCalendarWidget QSpinBox { color:white; background:#1665E8; border:0; font-size:15px; font-weight:700; }"
        "QCalendarWidget QAbstractItemView { background:#FFFFFF; color:#0E1A2B; font-size:13px;"
        "  selection-background-color:#1665E8; selection-color:white; outline:0; }"
        "QCalendarWidget QAbstractItemView:disabled { color:#C3CCD9; }"
        "QListWidget { background:transparent; border:0; outline:0; }"
        "QListWidget::item { border:0; padding:0; margin:0 0 8px 0; }"
        "QListWidget::item:selected { background:transparent; }"
        "QScrollBar:vertical { width:9px; background:transparent; }"
        "QScrollBar::handle:vertical { background:#C3CCD9; border-radius:4px; min-height:30px; }");

    QLocale fr(QLocale::French);

    // ---------------------------------------------------------------- partie gauche
    QFrame *gauche = new QFrame(&dlg);
    gauche->setObjectName("carteCal");
    QVBoxLayout *lg = new QVBoxLayout(gauche);
    lg->setContentsMargins(16, 16, 16, 16);
    lg->setSpacing(12);

    QLabel *titre = new QLabel("📅  Calendrier des compétitions", gauche);
    titre->setStyleSheet("font-size:18px; font-weight:800;");
    QPushButton *btnAujourdhui = new QPushButton("Aujourd'hui", gauche);
    btnAujourdhui->setObjectName("btnCal");
    btnAujourdhui->setCursor(Qt::PointingHandCursor);
    QHBoxLayout *entete = new QHBoxLayout;
    entete->addWidget(titre);
    entete->addStretch();
    entete->addWidget(btnAujourdhui);
    lg->addLayout(entete);

    QCalendarWidget *cal = new QCalendarWidget(gauche);
    cal->setGridVisible(false);
    cal->setFirstDayOfWeek(Qt::Monday);
    cal->setLocale(fr);
    cal->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    cal->setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
    cal->setMinimumSize(520, 380);

    // en-têtes des jours et week-end
    QTextCharFormat entJours;
    entJours.setForeground(QColor("#64748B"));
    entJours.setFontWeight(QFont::DemiBold);
    cal->setHeaderTextFormat(entJours);
    QTextCharFormat weekend;
    weekend.setForeground(QColor("#94A3B8"));
    cal->setWeekdayTextFormat(Qt::Saturday, weekend);
    cal->setWeekdayTextFormat(Qt::Sunday, weekend);

    // chaque jour de compétition coloré selon le statut
    for (const Competition &c : listeComp) {
        QTextCharFormat f;
        f.setBackground(QColor(statutBg(c.getStatut())));
        f.setForeground(QColor(statutFg(c.getStatut())));
        f.setFontWeight(QFont::Bold);
        for (QDate d = c.getDateDebut(); d.isValid() && d <= c.getDateFin(); d = d.addDays(1))
            cal->setDateTextFormat(d, f);
    }
    // aujourd'hui : orange souligné (par-dessus la couleur de statut éventuelle)
    {
        QTextCharFormat f = cal->dateTextFormat(QDate::currentDate());
        f.setForeground(QColor("#FF6B00"));
        f.setFontWeight(QFont::Black);
        f.setFontUnderline(true);
        cal->setDateTextFormat(QDate::currentDate(), f);
    }
    lg->addWidget(cal, 1);

    // légende sous forme de pastilles
    QHBoxLayout *legende = new QHBoxLayout;
    legende->setSpacing(8);
    for (const QString &s : STATUTS) {
        QLabel *p = new QLabel(s, gauche);
        p->setStyleSheet(QString("background:%1; color:%2; border-radius:10px; padding:3px 12px;"
                                 "font-size:12px; font-weight:600;").arg(statutBg(s), statutFg(s)));
        legende->addWidget(p);
    }
    QLabel *pAuj = new QLabel("Aujourd'hui", gauche);
    pAuj->setStyleSheet("color:#FF6B00; font-size:12px; font-weight:700; text-decoration:underline;");
    legende->addWidget(pAuj);
    legende->addStretch();
    lg->addLayout(legende);

    QLabel *resumeMois = new QLabel(gauche);
    resumeMois->setStyleSheet("color:#475569; font-size:13px;");
    lg->addWidget(resumeMois);

    // ---------------------------------------------------------------- partie droite
    QFrame *droite = new QFrame(&dlg);
    droite->setObjectName("carteCal");
    QVBoxLayout *ld = new QVBoxLayout(droite);
    ld->setContentsMargins(16, 16, 16, 16);
    ld->setSpacing(8);
    QLabel *titreListe = new QLabel(droite);
    titreListe->setStyleSheet("font-size:16px; font-weight:800;");
    QLabel *infoJour = new QLabel(droite);
    infoJour->setWordWrap(true);
    infoJour->setStyleSheet("color:#1665E8; font-size:13px; font-weight:600;");
    QListWidget *liste = new QListWidget(droite);
    liste->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    liste->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // tout visible, sans défiler à gauche/droite
    liste->setResizeMode(QListView::Adjust);
    liste->setWordWrap(true);
    droite->setMinimumWidth(400);
    liste->setSelectionMode(QAbstractItemView::NoSelection);
    QLabel *aide = new QLabel("Clic : aller à la date  ·  Double-clic : afficher dans les détails", droite);
    aide->setStyleSheet("color:#94A3B8; font-size:11px;");
    ld->addWidget(titreListe);
    ld->addWidget(infoJour);
    ld->addWidget(liste, 1);
    ld->addWidget(aide);

    // toutes les compétitions, de la plus ancienne à la plus récente
    QVector<Competition> triees = listeComp;
    std::sort(triees.begin(), triees.end(), [](const Competition &x, const Competition &y) {
        return x.getDateDebut() < y.getDateDebut();
    });
    titreListe->setText(QString("Toutes les compétitions (%1)").arg(triees.size()));

    // une carte par compétition ; « cartes » garde le cadre de chaque carte (pour la mise en avant)
    QVector<QFrame *> cartes;
    for (const Competition &c : triees) {
        QListWidgetItem *it = new QListWidgetItem(liste);
        it->setData(Qt::UserRole, c.getId());
        QFrame *carte = new QFrame;
        QHBoxLayout *lc = new QHBoxLayout(carte);
        lc->setContentsMargins(12, 10, 12, 10);
        lc->setSpacing(10);
        QLabel *ico = new QLabel(themeIcon(c.getTheme()));
        ico->setStyleSheet("font-size:22px; border:0; background:transparent;");
        QLabel *texte = new QLabel(QString("<b style='font-size:14px'>%1</b><br>"
                                           "<span style='color:#64748B'>%2 → %3<br>%4</span>")
                                       .arg(c.getNom().toHtmlEscaped(),
                                            fr.toString(c.getDateDebut(), "d MMM yyyy"),
                                            fr.toString(c.getDateFin(), "d MMM yyyy"),
                                            c.getTheme().toHtmlEscaped()));
        texte->setStyleSheet("border:0; background:transparent;");
        texte->setWordWrap(true);   // un nom long passe à la ligne au lieu d'élargir la liste
        texte->setMinimumWidth(10);
        QLabel *badge = new QLabel(c.getStatut());
        badge->setStyleSheet(QString("background:%1; color:%2; border:0; border-radius:10px; padding:3px 10px;"
                                     "font-size:11px; font-weight:700;")
                                 .arg(statutBg(c.getStatut()), statutFg(c.getStatut())));
        lc->addWidget(ico);
        lc->addWidget(texte, 1);
        lc->addWidget(badge, 0, Qt::AlignTop);
        carte->setProperty("couleurStatut", statutFg(c.getStatut()));
        it->setSizeHint(QSize(10, carte->sizeHint().height() + 14));   // largeur : celle de la liste
        liste->setItemWidget(it, carte);
        cartes << carte;
    }
    if (triees.isEmpty()) {
        liste->addItem("Aucune compétition enregistrée.");
    }

    // style d'une carte : normale, ou mise en avant (compétition du jour choisi)
    auto styler = [](QFrame *carte, bool enAvant) {
        const QString couleur = carte->property("couleurStatut").toString();
        carte->setStyleSheet(enAvant
            ? QString("QFrame { background:#EAF1FF; border:2px solid %1; border-left:6px solid %1;"
                      " border-radius:10px; }").arg(couleur)
            : QString("QFrame { background:#FFFFFF; border:1px solid #E2E8F0; border-left:6px solid %1;"
                      " border-radius:10px; }").arg(couleur));
    };

    auto majJour = [=](const QDate &d) {
        int duJour = 0;
        int premiere = -1;
        for (int i = 0; i < triees.size(); ++i) {
            const bool ceJour = d >= triees.at(i).getDateDebut() && d <= triees.at(i).getDateFin();
            styler(cartes.at(i), ceJour);
            if (ceJour) {
                ++duJour;
                if (premiere < 0) premiere = i;
            }
        }
        infoJour->setText(QString("%1 : %2").arg(
            fr.toString(d, "dddd d MMMM yyyy"),
            duJour == 0 ? QString("aucune compétition ce jour-là")
                        : QString("%1 compétition(s) en cours (encadrées)").arg(duJour)));
        if (premiere >= 0) liste->scrollToItem(liste->item(premiere), QAbstractItemView::PositionAtTop);
    };

    // nombre de compétitions du mois affiché
    auto majMois = [=](int annee, int mois) {
        const QDate debutMois(annee, mois, 1);
        const QDate finMois = debutMois.addMonths(1).addDays(-1);
        int n = 0;
        for (const Competition &c : triees)
            if (c.getDateDebut() <= finMois && c.getDateFin() >= debutMois) ++n;
        resumeMois->setText(QString("<b>%1</b> : %2 compétition(s) ce mois-ci")
                                .arg(fr.toString(debutMois, "MMMM yyyy"), QString::number(n)));
    };

    connect(cal, &QCalendarWidget::selectionChanged, &dlg, [cal, majJour]() { majJour(cal->selectedDate()); });
    connect(cal, &QCalendarWidget::currentPageChanged, &dlg, majMois);
    connect(btnAujourdhui, &QPushButton::clicked, &dlg, [cal]() {
        cal->setSelectedDate(QDate::currentDate());
        cal->showToday();
    });
    connect(liste, &QListWidget::itemClicked, &dlg, [this, cal](QListWidgetItem *it) {
        const int i = indexDeComp(it->data(Qt::UserRole).toInt());
        if (i < 0) return;
        const QDate debut = listeComp.at(i).getDateDebut();
        cal->setCurrentPage(debut.year(), debut.month());
        cal->setSelectedDate(debut);
    });
    connect(liste, &QListWidget::itemDoubleClicked, &dlg, [this, &dlg](QListWidgetItem *it) {
        const int id = it->data(Qt::UserRole).toInt();
        if (id <= 0) return;
        idSelectionneComp = id;
        afficherDetailsComp();
        dlg.accept();
    });

    // ---------------------------------------------------------------- assemblage
    QHBoxLayout *l = new QHBoxLayout(&dlg);
    l->setContentsMargins(16, 16, 16, 16);
    l->setSpacing(16);
    l->addWidget(gauche, 3);
    l->addWidget(droite, 2);

    // ouverture sur la compétition sélectionnée (sinon aujourd'hui), au bon mois
    const int i = indexDeComp(idSelectionneComp);
    const QDate depart = i >= 0 ? listeComp.at(i).getDateDebut() : QDate::currentDate();
    cal->setCurrentPage(depart.year(), depart.month());
    cal->setSelectedDate(depart);
    majJour(depart);
    majMois(depart.year(), depart.month());
    dlg.exec();
}

// ----- MÉTIER : affiche d'une compétition, dessinée sur une page A4 du PDF
// ----- MÉTIER : style de l'affiche selon le thème de la compétition
// chaque thème a ses couleurs, son slogan et son motif décoratif
struct StyleAfficheComp {
    QColor fond1, fond2, fond3;   // dégradé du fond
    QColor accent;                // bloc des dates, pastilles
    QColor bandeau;               // texte « HACKATHON · THÈME »
    QColor libelle;               // petits titres des cartes
    QString slogan;
    int motif;
};

static StyleAfficheComp styleAfficheComp(const QString &theme)
{
    const QString t = theme.toLower();
    if (t.startsWith("environ"))
        return {QColor("#08301F"), QColor("#14674A"), QColor("#2E9E5B"), QColor("#C2610C"), QColor("#F6C177"),
                QColor("#A8E6C1"), "Innover pour une planète plus verte", 1};
    if (t.startsWith("sant"))
        return {QColor("#08283A"), QColor("#0E5E6F"), QColor("#109CA1"), QColor("#D62839"), QColor("#FF9AA5"),
                QColor("#A6E3E9"), "La technologie au service de la vie", 2};
    if (t.startsWith("duc") || t.startsWith("édu") || t.startsWith("educ"))
        return {QColor("#1A1744"), QColor("#3730A3"), QColor("#5B5FE9"), QColor("#C26A06"), QColor("#FCD34D"),
                QColor("#C7D2FE"), "Apprendre, partager, transmettre", 3};
    if (t.startsWith("ville"))
        return {QColor("#0B1324"), QColor("#16325A"), QColor("#0B7A99"), QColor("#0E7490"), QColor("#67E8F9"),
                QColor("#A5F3FC"), "Imaginer la ville connectée de demain", 4};
    if (t.startsWith("agri"))
        return {QColor("#2E2010"), QColor("#5E4519"), QColor("#9A7020"), QColor("#4D7C0F"), QColor("#F3D27A"),
                QColor("#F3E3B5"), "Cultiver l'innovation, nourrir l'avenir", 5};
    if (t.startsWith("intel"))
        return {QColor("#150926"), QColor("#3B0F6B"), QColor("#6D35E0"), QColor("#C0266D"), QColor("#F9A8D4"),
                QColor("#DDD6FE"), "Des idées intelligentes pour demain", 6};
    if (t.startsWith("dév") || t.startsWith("dev"))
        return {QColor("#0D1117"), QColor("#161B22"), QColor("#1B5E3A"), QColor("#238636"), QColor("#7EE787"),
                QColor("#9BE9A8"), "Coder, tester, livrer", 7};
    if (t.startsWith("fin"))
        return {QColor("#0A1628"), QColor("#14365C"), QColor("#1E4E79"), QColor("#9A6B00"), QColor("#F5D576"),
                QColor("#F5DE9B"), "Réinventer la finance de demain", 8};
    return {QColor("#0B1B3A"), QColor("#12317A"), QColor("#1665E8"), QColor("#FF6B00"), QColor("#FF8A3D"),
            QColor("#9DB8F5"), "Relevez le défi, innovez ensemble", 0};
}

// motif décoratif dessiné derrière le texte (formes légères, transparentes)
static void dessinerMotifAfficheComp(QPainter &p, const StyleAfficheComp &s)
{
    p.save();
    QColor clair(255, 255, 255, 30);
    QColor acc = s.accent;
    acc.setAlpha(70);
    p.setBrush(Qt::NoBrush);

    switch (s.motif) {
    case 1: {   // Environnement : feuilles
        auto feuille = [&](QPointF centre, double taille, double angle, const QColor &col) {
            p.save();
            p.translate(centre);
            p.rotate(angle);
            QPainterPath f;
            f.moveTo(0, -taille);
            f.quadTo(taille * 0.6, 0, 0, taille);
            f.quadTo(-taille * 0.6, 0, 0, -taille);
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            p.drawPath(f);
            p.setPen(QPen(QColor(255, 255, 255, 50), 2));
            p.drawLine(QPointF(0, -taille * 0.9), QPointF(0, taille * 0.9));
            p.restore();
        };
        feuille(QPointF(545, 95), 80, 35, QColor(255, 255, 255, 28));
        feuille(QPointF(490, 60), 45, -20, acc);
        feuille(QPointF(55, 760), 90, -40, QColor(255, 255, 255, 22));
        feuille(QPointF(120, 800), 50, 25, acc);
        break;
    }
    case 2: {   // Santé : croix + ligne de battements de cœur
        auto croix = [&](QPointF c, double t, const QColor &col) {
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            p.drawRoundedRect(QRectF(c.x() - t / 6, c.y() - t / 2, t / 3, t), 4, 4);
            p.drawRoundedRect(QRectF(c.x() - t / 2, c.y() - t / 6, t, t / 3), 4, 4);
        };
        croix(QPointF(530, 90), 110, clair);
        croix(QPointF(470, 160), 40, acc);
        croix(QPointF(60, 730), 70, clair);
        QPainterPath ecg;
        ecg.moveTo(0, 405);
        ecg.lineTo(70, 405); ecg.lineTo(82, 385); ecg.lineTo(94, 430); ecg.lineTo(108, 360);
        ecg.lineTo(122, 420); ecg.lineTo(134, 405); ecg.lineTo(595, 405);
        p.setPen(QPen(QColor(255, 255, 255, 45), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(ecg);
        break;
    }
    case 3: {   // Éducation : chapeaux de diplômé + lignes de cahier
        auto chapeau = [&](QPointF c, double t, const QColor &col) {
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            QPolygonF losange;
            losange << QPointF(c.x(), c.y() - t * 0.35) << QPointF(c.x() + t, c.y())
                    << QPointF(c.x(), c.y() + t * 0.35) << QPointF(c.x() - t, c.y());
            p.drawPolygon(losange);
            p.drawRect(QRectF(c.x() - t * 0.55, c.y() + t * 0.1, t * 1.1, t * 0.45));
            p.setPen(QPen(col, 3));
            p.drawLine(QPointF(c.x() + t * 0.8, c.y()), QPointF(c.x() + t * 0.8, c.y() + t * 0.6));
        };
        chapeau(QPointF(510, 90), 75, clair);
        chapeau(QPointF(80, 770), 60, acc);
        p.setPen(QPen(QColor(255, 255, 255, 14), 1));
        for (int y = 580; y < 780; y += 22) p.drawLine(QPointF(0, y), QPointF(595, y));
        break;
    }
    case 4: {   // Ville intelligente : silhouette de ville + ondes wifi
        const int hauteurs[] = {90, 140, 70, 170, 110, 60, 150, 95, 130, 75, 160, 100};
        double x = 0;
        for (int i = 0; i < 12; ++i) {
            const double l = 49.6;
            const QRectF imm(x, 782 - hauteurs[i], l - 4, hauteurs[i]);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 20));
            p.drawRect(imm);
            p.setBrush(acc);
            for (double wy = imm.top() + 10; wy < 770; wy += 18)
                for (double wx = imm.left() + 8; wx < imm.right() - 8; wx += 14)
                    p.drawRect(QRectF(wx, wy, 6, 8));
            x += l;
        }
        p.setPen(QPen(QColor(255, 255, 255, 40), 5, Qt::SolidLine, Qt::RoundCap));
        for (int r = 30; r <= 90; r += 30)
            p.drawArc(QRectF(520 - r, 110 - r, 2 * r, 2 * r), 45 * 16, 90 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 50));
        p.drawEllipse(QPointF(520, 110), 8, 8);
        break;
    }
    case 5: {   // Agriculture : soleil + sillons du champ
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 214, 102, 45));
        p.drawEllipse(QPointF(520, 95), 60, 60);
        p.setPen(QPen(QColor(255, 214, 102, 45), 4, Qt::SolidLine, Qt::RoundCap));
        for (int a = 0; a < 360; a += 30) {
            const double r = a * 3.14159265358979 / 180.0;
            p.drawLine(QPointF(520 + 75 * std::cos(r), 95 + 75 * std::sin(r)),
                       QPointF(520 + 100 * std::cos(r), 95 + 100 * std::sin(r)));
        }
        p.setPen(QPen(acc, 3));
        for (int k = 0; k < 6; ++k) {
            QPainterPath sillon;
            sillon.moveTo(0, 700 + k * 16);
            sillon.cubicTo(200, 680 + k * 16, 400, 730 + k * 16, 595, 700 + k * 16);
            p.drawPath(sillon);
        }
        break;
    }
    case 6: {   // Intelligence artificielle : réseau de neurones
        const QList<QPointF> noeuds = {{470, 60}, {540, 120}, {500, 190}, {420, 140}, {565, 230},
                                       {40, 650}, {110, 700}, {60, 760}, {150, 770}, {30, 720}};
        p.setPen(QPen(QColor(255, 255, 255, 35), 1.5));
        for (int i = 0; i < noeuds.size(); ++i)
            for (int j = i + 1; j < noeuds.size(); ++j)
                if (QLineF(noeuds[i], noeuds[j]).length() < 130) p.drawLine(noeuds[i], noeuds[j]);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < noeuds.size(); ++i) {
            p.setBrush(i % 2 ? acc : QColor(255, 255, 255, 60));
            p.drawEllipse(noeuds[i], 9, 9);
        }
        break;
    }
    case 7: {   // Développement : grille + symboles de code
        p.setPen(QPen(QColor(255, 255, 255, 10), 1));
        for (int g = 0; g <= 595; g += 30) p.drawLine(QPointF(g, 0), QPointF(g, 842));
        for (int g = 0; g <= 842; g += 30) p.drawLine(QPointF(0, g), QPointF(595, g));
        QFont f("Consolas");
        f.setPixelSize(90);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, 30));
        p.drawText(QRectF(380, 40, 200, 110), Qt::AlignCenter, "</>");
        p.setPen(acc);
        p.drawText(QRectF(10, 690, 200, 100), Qt::AlignCenter, "{ }");
        break;
    }
    case 8: {   // Finance : graphique en barres + flèche montante
        p.setPen(Qt::NoPen);
        const int barres[] = {50, 80, 65, 110, 150};
        for (int i = 0; i < 5; ++i) {
            p.setBrush(i == 4 ? acc : QColor(255, 255, 255, 25));
            p.drawRect(QRectF(420 + i * 32, 200 - barres[i], 22, barres[i]));
        }
        p.setPen(QPen(QColor(255, 255, 255, 60), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF() << QPointF(415, 175) << QPointF(470, 140) << QPointF(510, 155) << QPointF(570, 70));
        p.drawPolyline(QPolygonF() << QPointF(548, 70) << QPointF(570, 70) << QPointF(570, 92));
        p.setPen(QPen(QColor(255, 255, 255, 20), 6));
        p.drawEllipse(QPointF(70, 760), 55, 55);
        p.drawEllipse(QPointF(110, 790), 40, 40);
        break;
    }
    default: {  // Autre : cercles
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(s.accent.red(), s.accent.green(), s.accent.blue(), 40));
        p.drawEllipse(QPointF(560, 90), 170, 170);
        p.setBrush(QColor(255, 255, 255, 18));
        p.drawEllipse(QPointF(40, 780), 200, 200);
        break;
    }
    }
    p.restore();
}

void HackTime::dessinerAfficheComp(QPainter &p, const Competition &c)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    // on dessine dans un repère de 595 x 842 (taille A4 en points)
    p.setWindow(0, 0, 595, 842);
    const QRectF page(0, 0, 595, 842);
    auto police = [](int taille, int graisse = QFont::Normal) {
        QFont f("Segoe UI");
        f.setPixelSize(taille);
        f.setWeight(QFont::Weight(graisse));
        return f;
    };
    const QStringList x = infosComp.value(c.getId(), VIDE);
    QLocale fr(QLocale::French);

    // fond : couleurs et motif selon le thème de la compétition
    const StyleAfficheComp style = styleAfficheComp(c.getTheme());
    QLinearGradient fond(0, 0, 595, 842);
    fond.setColorAt(0.0, style.fond1);
    fond.setColorAt(0.6, style.fond2);
    fond.setColorAt(1.0, style.fond3);
    p.fillRect(page, fond);
    dessinerMotifAfficheComp(p, style);

    // logo
    QImage logo(":/images/logo_hacktime_clair.png");
    if (!logo.isNull()) {
        const QSizeF t = QSizeF(logo.size()).scaled(QSizeF(190, 70), Qt::KeepAspectRatio);
        p.drawImage(QRectF((595 - t.width()) / 2, 40, t.width(), t.height()), logo);
    }

    // bandeau thème
    p.setPen(style.bandeau);
    p.setFont(police(14, QFont::Bold));
    p.drawText(QRectF(40, 125, 515, 22), Qt::AlignCenter,
               QString("HACKATHON  ·  %1").arg(c.getTheme().toUpper()));
    QFont italique = police(13);
    italique.setItalic(true);
    p.setFont(italique);
    p.setPen(QColor(255, 255, 255, 200));
    p.drawText(QRectF(40, 147, 515, 20), Qt::AlignCenter, style.slogan);

    // titre
    p.setPen(Qt::white);
    p.setFont(police(44, QFont::Black));
    QRectF zoneTitre(40, 172, 515, 140);
    QRectF utilise = p.boundingRect(zoneTitre, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, c.getNom());
    if (utilise.height() > 140) p.setFont(police(32, QFont::Black));
    p.drawText(zoneTitre, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap, c.getNom());

    // bloc dates (orange)
    const QRectF blocDates(95, 325, 405, 70);
    p.setPen(Qt::NoPen);
    p.setBrush(style.accent);
    p.drawRoundedRect(blocDates, 14, 14);
    p.setPen(Qt::white);
    p.setFont(police(13, QFont::DemiBold));
    p.drawText(blocDates.adjusted(0, 8, 0, -38), Qt::AlignCenter, "DATES");
    p.setFont(police(20, QFont::Bold));
    const QString dates = c.getDateDebut() == c.getDateFin()
        ? fr.toString(c.getDateDebut(), "d MMMM yyyy")
        : QString("Du %1 au %2").arg(fr.toString(c.getDateDebut(), "d MMMM"),
                                     fr.toString(c.getDateFin(), "d MMMM yyyy"));
    p.drawText(blocDates.adjusted(0, 28, 0, -6), Qt::AlignCenter, dates);

    // quatre cartes d'information
    const QString salleC = c.getSalle().isEmpty() ? x.value(0) : c.getSalle();
    const QString lieu = c.getMode() == "En ligne" ? QString("En ligne") : (salleC.isEmpty() ? QString("À préciser") : salleC);
    const QList<QPair<QString, QString>> infos = {
        {"MODE", c.getMode()},
        {"LIEU", lieu},
        {"ÉQUIPES", QString("%1 membres max").arg(c.getNbMaxMembres())},
        {"JURY", c.getNomJury().isEmpty() ? QString("À annoncer") : c.getNomJury()}};
    for (int k = 0; k < infos.size(); ++k) {
        const QRectF carte(40 + (k % 2) * 262.5, 420 + (k / 2) * 86, 252.5, 74);
        p.setPen(QPen(QColor(255, 255, 255, 60), 1));
        p.setBrush(QColor(255, 255, 255, 26));
        p.drawRoundedRect(carte, 12, 12);
        p.setPen(style.libelle);
        p.setFont(police(11, QFont::Bold));
        p.drawText(carte.adjusted(16, 10, -16, -44), Qt::AlignLeft | Qt::AlignVCenter, infos[k].first);
        p.setPen(Qt::white);
        p.setFont(police(17, QFont::Bold));
        p.drawText(carte.adjusted(16, 30, -16, -8), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                   infos[k].second);
    }

    // description
    if (!x.value(2).isEmpty()) {
        p.setPen(QColor("#DCE6FA"));
        p.setFont(police(13));
        p.drawText(QRectF(50, 600, 495, 90), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, x.value(2));
    }

    // sponsors
    if (!x.value(3).isEmpty()) {
        p.setPen(style.libelle);
        p.setFont(police(11, QFont::Bold));
        p.drawText(QRectF(40, 700, 515, 18), Qt::AlignCenter, "AVEC LE SOUTIEN DE");
        p.setPen(Qt::white);
        p.setFont(police(15, QFont::Bold));
        p.drawText(QRectF(40, 720, 515, 40), Qt::AlignCenter | Qt::TextWordWrap,
                   QString(x.value(3)).replace(",", "  ·  "));
    }

    // pied de page
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRect(QRectF(0, 782, 595, 60));
    p.setBrush(style.accent);
    p.drawRect(QRectF(0, 782, 595, 4));   // liseré de la couleur du thème
    p.setPen(Qt::white);
    p.setFont(police(15, QFont::Bold));
    p.drawText(QRectF(40, 782, 330, 60), Qt::AlignLeft | Qt::AlignVCenter, "Inscriptions ouvertes · HackTime");
    const QRectF pastille(430, 799, 125, 26);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(statutBg(c.getStatut())));
    p.drawRoundedRect(pastille, 13, 13);
    p.setPen(QColor(statutFg(c.getStatut())));
    p.setFont(police(12, QFont::Bold));
    p.drawText(pastille, Qt::AlignCenter, c.getStatut());

    p.restore();
}

// ----- MÉTIER : statistiques dans l'onglet « Statistiques » (comme le module Employés)
void HackTime::ouvrirStatistiquesComp()
{
    ui->ongletsComp->setCurrentWidget(ui->ongletStatsComp);
}

// construit (ou reconstruit) le contenu de l'onglet des statistiques
void HackTime::remplirOngletStatsComp()
{
    QScrollArea *zone = ui->zoneStatsComp;

    // ---- calculs (à partir des compétitions lues dans Oracle)
    const int total = int(listeComp.size());
    int places = 0;
    QMap<QString, int> parStatut, parTheme, parMode;
    for (const Competition &c : listeComp) {
        places += c.getNbMaxMembres();
        parStatut[c.getStatut()]++;
        parTheme[c.getTheme()]++;
        parMode[c.getMode()]++;
    }
    const int faites = parStatut.value("En cours") + parStatut.value("Terminée");
    const int taux = total ? qRound(100.0 * faites / total) : 0;

    QWidget *contenu = new QWidget;
    QVBoxLayout *l = new QVBoxLayout(contenu);
    l->setContentsMargins(0, 0, 8, 0);
    l->setSpacing(14);

    auto carte = [](const QString &titre) {
        QFrame *fr = new QFrame;
        fr->setObjectName("carteStat");
        QVBoxLayout *lc = new QVBoxLayout(fr);
        lc->setContentsMargins(18, 14, 18, 16);
        lc->setSpacing(10);
        QLabel *t = new QLabel(titre);
        t->setStyleSheet("font-size:16px; font-weight:800;");
        lc->addWidget(t);
        return fr;
    };

    // ---- 4 indicateurs
    QHBoxLayout *kpis = new QHBoxLayout;
    kpis->setSpacing(12);
    const QList<QStringList> valeurs = {
        {"🏆", "Compétitions", QString::number(total), "#1665E8"},
        {"🪑", "Places (membres max)", QString::number(places), "#10B981"},
        {"👤", "Participants estimés", QString::number(places * 4), "#FF6B00"},
        {"📈", "Taux de participation", QString::number(taux) + " %", "#7C3AED"}};
    for (const QStringList &v : valeurs) {
        QFrame *k = new QFrame;
        k->setObjectName("carteStat");
        QVBoxLayout *lk = new QVBoxLayout(k);
        lk->setContentsMargins(16, 12, 16, 12);
        QLabel *haut = new QLabel(v[0] + "  " + v[1]);
        haut->setStyleSheet("color:#64748B; font-size:13px;");
        QLabel *chiffre = new QLabel(v[2]);
        chiffre->setStyleSheet(QString("color:%1; font-size:30px; font-weight:800;").arg(v[3]));
        lk->addWidget(haut);
        lk->addWidget(chiffre);
        kpis->addWidget(k);
    }
    l->addLayout(kpis);

    // ---- courbes par mois (même dessin que la carte de la page, en grand)
    QFrame *cCourbes = carte("Évolution par mois (date de début)");
    QWidget *zoneCourbes = new QWidget;
    zoneCourbes->setMinimumHeight(300);
    zoneCourbes->installEventFilter(this);
    zoneCourbesStatsComp = zoneCourbes;
    cCourbes->layout()->addWidget(zoneCourbes);
    QLabel *note = new QLabel("Courbe bleue : somme des « membres max » des compétitions qui commencent ce mois-là. "
                              "Courbe orange : participants estimés (4 par équipe).");
    note->setWordWrap(true);
    note->setStyleSheet("color:#94A3B8; font-size:11px;");
    cCourbes->layout()->addWidget(note);
    l->addWidget(cCourbes);

    // ---- répartitions : une barre par valeur
    auto repartition = [&](const QString &titre, const QMap<QString, int> &donnees,
                           const std::function<QString(const QString &)> &couleur,
                           const std::function<QString(const QString &)> &icone) {
        QFrame *c = carte(titre);
        QList<QPair<int, QString>> lignes;
        for (auto it = donnees.cbegin(); it != donnees.cend(); ++it) lignes.append({it.value(), it.key()});
        std::sort(lignes.begin(), lignes.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        if (lignes.isEmpty()) {
            QLabel *vide = new QLabel("Aucune donnée");
            vide->setStyleSheet("color:#94A3B8;");
            c->layout()->addWidget(vide);
        }
        for (const auto &li : lignes) {
            QWidget *ligne = new QWidget;
            QHBoxLayout *lh = new QHBoxLayout(ligne);
            lh->setContentsMargins(0, 0, 0, 0);
            QLabel *nom = new QLabel(icone(li.second) + "  " + li.second);
            nom->setMinimumWidth(150);
            QProgressBar *b = new QProgressBar;
            b->setRange(0, qMax(1, total));
            b->setValue(li.first);
            b->setTextVisible(false);
            b->setFixedHeight(10);
            b->setStyleSheet(QString("QProgressBar::chunk { background:%1; border-radius:5px; }").arg(couleur(li.second)));
            QLabel *nb = new QLabel(QString("%1  (%2 %)").arg(li.first)
                                        .arg(total ? qRound(100.0 * li.first / total) : 0));
            nb->setMinimumWidth(70);
            nb->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            lh->addWidget(nom);
            lh->addWidget(b, 1);
            lh->addWidget(nb);
            c->layout()->addWidget(ligne);
        }
        static_cast<QVBoxLayout *>(c->layout())->addStretch();
        return c;
    };
    QHBoxLayout *bas = new QHBoxLayout;
    bas->setSpacing(12);
    bas->addWidget(repartition("Par statut", parStatut,
                               [](const QString &s) { return statutFg(s); },
                               [](const QString &) { return QString("●"); }));
    bas->addWidget(repartition("Par mode", parMode,
                               [](const QString &) { return QString("#1665E8"); },
                               [](const QString &m) { return modeIcon(m); }));
    l->addLayout(bas);
    l->addWidget(repartition("Par thème", parTheme,
                             [](const QString &) { return QString("#FF6B00"); },
                             [](const QString &t) { return themeIcon(t); }));
    l->addStretch();

    zone->setWidget(contenu);   // l'ancien contenu est supprimé par la QScrollArea
}

// ----- SCÉNARIO ARDUINO : borne de la compétition en cours (Arduino Uno + LCD Keypad Shield 16x2)
//  ligne 1 = nom de la compétition + sa salle           ex. « AI FOR GOODD - SALLE AMPHI 1 »
//  ligne 2 = tout le planning d'un jour, qui défile    ex. « JOUR 1 : 9H OUVERTURE > 11H PAUSE CAFE > ... »
//  Chaque écran vient de requêtes Oracle (classe métier) : COMPETITION (nom, salle) et PLANNING.
//  Qt -> Arduino : "C|ligne1|ligne2" ; l'Arduino lit la ligne et l'affiche, en faisant défiler
//  les lignes de plus de 16 caractères.
//  Compétition en cours = statut « En cours » ou date du jour entre la date de début et de fin
//  (on montre alors le jour d'aujourd'hui) ; s'il n'y en a pas : la prochaine compétition.
static const int DELAI_BORNE_MS = 5000;

void HackTime::initArduinoComp()
{
    // la minuterie tourne même sans carte : les messages sont alors visibles dans
    // « Sortie de l'application » de Qt Creator (test de la liaison avec Oracle sans Arduino)
    minuterieArduinoComp = new QTimer(this);
    minuterieArduinoComp->setInterval(DELAI_BORNE_MS);
    connect(minuterieArduinoComp, &QTimer::timeout, this, &HackTime::ecranSuivantArduinoComp);

    const int r = arduinoComp.connect_arduino();
    if (r != 0) {
        ui->bellComp->setToolTip(r == -1 ? "Borne Arduino non branchée" : "Borne Arduino : port occupé");
        return;
    }
    ui->bellComp->setToolTip("Borne Arduino connectée sur " + arduinoComp.getarduino_port_name());
}

// texte pour l'écran LCD : majuscules, sans accents (le LCD n'a pas les lettres accentuées)
static QString texteLcd(const QString &t, int max = 40)
{
    QString s = t.toUpper().normalized(QString::NormalizationForm_D);
    s.remove(QRegularExpression("[^\\x20-\\x7E]"));
    s.remove('|');                       // '|' sépare les deux lignes dans le message
    return s.simplified().left(max);
}

// "09:00" -> "9H", "09:30" -> "9H30"
static QString heureCourte(const QString &hhmm)
{
    const QTime t = QTime::fromString(hhmm, "HH:mm");
    if (!t.isValid()) return hhmm;
    return t.minute() ? QString("%1H%2").arg(t.hour()).arg(t.minute(), 2, 10, QChar('0'))
                      : QString("%1H").arg(t.hour());
}

// compétitions à montrer sur la borne : celles en cours, sinon la prochaine
static QVector<Competition> competitionsBorne(const QVector<Competition> &toutes)
{
    const QDate aujourdhui = QDate::currentDate();
    // 1) le statut choisi dans l'application décide : seulement les compétitions « En cours »
    QVector<Competition> enCours;
    for (const Competition &c : toutes)
        if (c.getStatut() == "En cours")
            enCours.append(c);
    // 2) aucune « En cours » : celles dont les dates couvrent aujourd'hui (sauf terminées / annulées)
    if (enCours.isEmpty())
        for (const Competition &c : toutes)
            if (c.getDateDebut() <= aujourdhui && aujourdhui <= c.getDateFin()
                && !c.getStatut().startsWith("Termin") && !c.getStatut().startsWith("Annul"))
                enCours.append(c);
    // ordre : d'abord celles dont les dates couvrent AUJOURD'HUI, puis les autres,
    // chaque groupe trié par date de début
    std::stable_sort(enCours.begin(), enCours.end(), [&](const Competition &x, const Competition &y) {
        const bool xAuj = x.getDateDebut() <= aujourdhui && aujourdhui <= x.getDateFin();
        const bool yAuj = y.getDateDebut() <= aujourdhui && aujourdhui <= y.getDateFin();
        if (xAuj != yAuj) return xAuj;
        return x.getDateDebut() < y.getDateDebut();
    });
    if (!enCours.isEmpty()) return enCours;

    int prochaine = -1;                  // date de début la plus proche à partir d'aujourd'hui
    for (int i = 0; i < toutes.size(); ++i)
        if (toutes.at(i).getDateDebut() >= aujourdhui
            && (prochaine < 0 || toutes.at(i).getDateDebut() < toutes.at(prochaine).getDateDebut()))
            prochaine = i;
    if (prochaine >= 0) return {toutes.at(prochaine)};
    return {};
}

void HackTime::ecrireLcdComp(const QString &ligne1, const QString &ligne2)
{
    // ligne 1 : nom + salle (défile si > 16 caractères) ; ligne 2 : le planning du jour (défile)
    const QString message = QString("C|%1|%2").arg(texteLcd(ligne1, 60), texteLcd(ligne2, 220));
    qDebug().noquote() << "Borne LCD" << (arduinoComp.estConnecte() ? "(envoyé) :" : "(carte absente) :") << message;
    if (arduinoComp.estConnecte())
        arduinoComp.write_to_arduino((message + "\n").toLatin1());
}

// (re)démarre la borne au premier jour
// (appelé après la connexion et après chaque ajout / modification / suppression)
void HackTime::envoyerArduinoComp()
{
    if (!minuterieArduinoComp) return;
    jourArduinoComp = 0;
    ecranSuivantArduinoComp();
    minuterieArduinoComp->start();       // relance le compte (durée = temps du défilement)
}

// un écran = UN JOUR d'une compétition :
//   ligne 1 : « NOM - SALLE AMPHI 1 »
//   ligne 2 : tout le planning du jour, qui défile sur l'écran :
//     « JOUR 1 : 9H OUVERTURE > 11H PAUSE CAFE > 11H15 WORKSHOP > ... > FIN 19H30 »
//   (l'étape en cours est marquée « (EN COURS) »).
// Compétition du jour : on affiche le jour d'aujourd'hui ; sinon chaque jour l'un après l'autre.
// L'écran reste affiché le temps que la ligne 2 défile une fois en entier.
void HackTime::ecranSuivantArduinoComp()
{
    if (roleComp.isEmpty()) {            // personne n'est connecté au module
        ecrireLcdComp("HACKTIME", "EN ATTENTE...");
        return;
    }
    const QVector<Competition> aAfficher = competitionsBorne(listeComp);
    if (aAfficher.isEmpty()) {
        ecrireLcdComp("AUCUNE", "COMPETITION");
        return;
    }
    indexArduinoComp = (indexArduinoComp % aAfficher.size() + aAfficher.size()) % aAfficher.size();

    // jours à montrer pour une compétition (requête Oracle : table PLANNING)
    auto joursBorne = [](const Competition &c, QMap<int, QVector<EtapePlanning>> &parJour) {
        parJour.clear();
        for (const EtapePlanning &e : Competition::planning(c.getId())) parJour[e.jour].append(e);
        const QDate auj = QDate::currentDate();
        if (c.getDateDebut() <= auj && auj <= c.getDateFin())
            return QList<int>{int(c.getDateDebut().daysTo(auj)) + 1};   // seulement aujourd'hui
        QList<int> jours;
        const int nb = qMax(1, int(c.getDateDebut().daysTo(c.getDateFin())) + 1);
        for (int j = 1; j <= nb; ++j) jours << j;
        return jours;
    };
    QMap<int, QVector<EtapePlanning>> parJour;
    QList<int> jours = joursBorne(aAfficher.at(indexArduinoComp), parJour);
    if (jourArduinoComp >= jours.size()) {        // tous les jours affichés : compétition suivante
        indexArduinoComp = (indexArduinoComp + 1) % aAfficher.size();
        jourArduinoComp = 0;
        jours = joursBorne(aAfficher.at(indexArduinoComp), parJour);
    }
    const Competition c = aAfficher.at(indexArduinoComp);
    const int jour = jours.value(jourArduinoComp, 1);
    const QVector<EtapePlanning> etapes = parJour.value(jour);

    // ligne 1 : nom + salle de la compétition
    const QString salleC = c.getMode() == "En ligne" ? QString("EN LIGNE")
                         : (!c.getSalle().isEmpty() ? c.getSalle()
                                                    : infosComp.value(c.getId(), VIDE).value(0));
    const QString ligne1 = c.getNom() + (salleC.isEmpty() ? QString() : " - SALLE " + salleC);

    // ligne 2 : le planning du jour en une seule ligne
    const QString maintenant = QTime::currentTime().toString("HH:mm");
    const bool aujourdhui = c.getDateDebut().addDays(jour - 1) == QDate::currentDate();
    QStringList morceaux;
    for (const EtapePlanning &e : etapes) {
        QString m = heureCourte(e.heureDebut) + " " + e.activite;
        if (aujourdhui && e.heureDebut <= maintenant && maintenant < e.heureFin) m += " (EN COURS)";
        morceaux << m;
    }
    const QString ligne2 = QString("JOUR %1 : ").arg(jour)
                           + (etapes.isEmpty() ? QString("PAS DE PLANNING")
                                               : morceaux.join(" > ") + " > FIN " + heureCourte(etapes.last().heureFin));
    ecrireLcdComp(ligne1, ligne2);
    ++jourArduinoComp;

    // durée d'affichage : le temps que la ligne 2 défile une fois (250 ms par caractère, comme l'Arduino)
    if (minuterieArduinoComp)
        minuterieArduinoComp->setInterval(qMax(DELAI_BORNE_MS, int(texteLcd(ligne2, 220).size() + 6) * 250 + 1500));
}

// ----- MÉTIER : onglet « Planning » — planning détaillé de chaque compétition
//  On choisit la compétition et le jour, puis les 4 activités et leurs salles, la durée
//  et le lieu des 3 pauses. La journée suit toujours le même rythme :
//    activité 2 h -> pause café -> activité 2 h -> déjeuner -> activité 2 h -> pause café
//    -> activité 3 h -> fin de la journée
//  Les heures sont calculées automatiquement. Enregistrer = les 7 étapes du jour sont
//  écrites dans la table PLANNING (classe métier Competition). La borne Arduino les affiche.

// apparence d'un type d'activité : emoji, libellé, couleur
struct TypeEtapeComp { const char *emoji; const char *libelle; const char *couleur; };
static TypeEtapeComp typeEtapeComp(const QString &type)
{
    if (type == "ATELIER")   return {"🛠️", "Atelier", "#7C3AED"};
    if (type == "FORMATION") return {"🎓", "Formation", "#0EA5E9"};
    if (type == "PAUSE")     return {"☕", "Pause", "#F59E0B"};
    if (type == "REPAS")     return {"🍽️", "Repas", "#10B981"};
    if (type == "CEREMONIE") return {"🎤", "Cérémonie", "#FF6B00"};
    return {"💻", "Travail", "#1665E8"};
}

// durée lisible : 90 -> "1 h 30", 15 -> "15 min"
static QString dureeComp(int minutes)
{
    if (minutes < 60) return QString("%1 min").arg(minutes);
    return minutes % 60 ? QString("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'))
                        : QString("%1 h").arg(minutes / 60);
}

int HackTime::idPlanningComp() const
{
    return planCompetitionComp ? planCompetitionComp->currentData().toInt() : 0;
}

// salle de la compétition choisie : colonne SALLE (sinon l'ancienne salle du fichier), « EN LIGNE » si en ligne
QString HackTime::sallePlanningComp() const
{
    const int id = idPlanningComp();
    for (const Competition &c : listeComp)
        if (c.getId() == id) {
            if (c.getMode() == "En ligne") return "EN LIGNE";
            const QString s = c.getSalle().isEmpty() ? infosComp.value(id, VIDE).value(0) : c.getSalle();
            return s.simplified().toUpper();
        }
    return QString();
}

int HackTime::nbJoursPlanningComp() const
{
    const int id = idPlanningComp();
    for (const Competition &c : listeComp)
        if (c.getId() == id)
            return qBound(1, int(c.getDateDebut().daysTo(c.getDateFin())) + 1, 60);
    return 1;
}

void HackTime::preparerPlanningComp()
{
    // carte « Détails » : seulement les informations (pas de bouton) ; pas de carte « Actions rapides »
    ui->btnDetailsComp->hide();
    ui->cardActionsComp->hide();

    ongletPlanningComp = new QWidget;
    ongletPlanningComp->setObjectName("ongletPlanningComp");
    QVBoxLayout *v = new QVBoxLayout(ongletPlanningComp);
    v->setContentsMargins(0, 12, 0, 0);
    v->setSpacing(12);

    // ---- 1. choix de la compétition et du jour
    QHBoxLayout *barre = new QHBoxLayout;
    barre->setSpacing(10);
    planCompetitionComp = new QComboBox;
    planCompetitionComp->setMinimumWidth(220);
    planJourComp = new QComboBox;
    planJourComp->setMinimumWidth(170);
    QLabel *lc = new QLabel("Compétition");
    QLabel *lj = new QLabel("Jour");
    for (QLabel *l : {lc, lj}) l->setStyleSheet("color:#475569; font-weight:bold;");
    QPushButton *btnAffiche = new QPushButton("🖨️  Affiche du planning");
    btnAffiche->setToolTip("Affiche PDF du planning du jour, à imprimer ou à partager");
    btnAffiche->setCursor(Qt::PointingHandCursor);
    btnAffiche->setStyleSheet("QPushButton { background:#FFFFFF; color:#1a5ae8; border:1px solid #1a5ae8;"
                              " border-radius:8px; padding:7px 12px; font-weight:bold; }"
                              "QPushButton:hover { background:#EEF4FF; }");
    barre->addWidget(lc);
    barre->addWidget(planCompetitionComp);
    barre->addSpacing(6);
    barre->addWidget(lj);
    barre->addWidget(planJourComp);
    barre->addStretch();
    barre->addWidget(btnAffiche);
    v->addLayout(barre);

    QHBoxLayout *corps = new QHBoxLayout;
    corps->setSpacing(14);

    // ---- 2. à gauche : le formulaire du jour (activités, pauses, salles)
    QFrame *carte = new QFrame;
    carte->setObjectName("carteStat");
    QVBoxLayout *lf = new QVBoxLayout(carte);
    lf->setContentsMargins(18, 14, 18, 16);
    lf->setSpacing(10);
    QLabel *titre = new QLabel("Programme du jour");
    titre->setStyleSheet("font-size:16px; font-weight:800;");
    lf->addWidget(titre);

    QHBoxLayout *ligneDebut = new QHBoxLayout;
    QLabel *ld = new QLabel("La journée commence à");
    QLabel *lfin = new QLabel("et finit à");
    for (QLabel *l : {ld, lfin}) l->setStyleSheet("color:#475569; font-weight:bold;");
    planDebutJourComp = new QTimeEdit(QTime(9, 0));
    planDebutJourComp->setTimeRange(QTime(6, 0), QTime(14, 0));
    planFinSaisieComp = new QTimeEdit(QTime(19, 30));
    planFinSaisieComp->setTimeRange(QTime(12, 0), QTime(23, 55));
    for (QTimeEdit *t : {planDebutJourComp, planFinSaisieComp}) t->setDisplayFormat("HH:mm");
    ligneDebut->addWidget(ld);
    ligneDebut->addWidget(planDebutJourComp);
    ligneDebut->addSpacing(8);
    ligneDebut->addWidget(lfin);
    ligneDebut->addWidget(planFinSaisieComp);
    ligneDebut->addStretch();
    lf->addLayout(ligneDebut);

    // la salle vient de la compétition (champ Salle de la liste des compétitions)
    planSalleInfoComp = new QLabel;
    planSalleInfoComp->setStyleSheet("background:#EEF4FF; color:#1E3A8A; border-radius:8px; padding:7px 10px;");
    lf->addWidget(planSalleInfoComp);

    // grille : heure | activité ou pause | salle
    QGridLayout *g = new QGridLayout;
    g->setHorizontalSpacing(10);
    g->setVerticalSpacing(8);
    g->setColumnStretch(1, 1);
    QLabel *t0 = new QLabel("Horaire"), *t1 = new QLabel("Activité / pause");
    for (QLabel *t : {t0, t1}) t->setStyleSheet("color:#94A3B8; font-size:12px; font-weight:bold;");
    g->addWidget(t0, 0, 0);
    g->addWidget(t1, 0, 1);

    const QStringList activites = {"OUVERTURE", "WORK", "WORKSHOP", "FORMATION", "MENTORAT", "ICEBREAKER",
                                   "TESTS", "PITCH", "DELIBERATION", "REMISE DES PRIX"};
    auto heure = [](bool pause) {
        QLabel *h = new QLabel;
        h->setFixedWidth(96);
        h->setStyleSheet(pause ? "color:#B45309; font-weight:bold;" : "color:#0F172A; font-weight:bold;");
        return h;
    };
    auto liste = [](const QStringList &items, int largeur) {
        QComboBox *c = new QComboBox;
        c->setEditable(true);
        c->addItems(items);
        c->lineEdit()->setMaxLength(largeur);
        return c;
    };
    const char *nomsPauses[3] = {"☕  Pause café", "🍽️  Déjeuner", "☕  Pause café"};
    int ligne = 1;
    for (int i = 0; i < 4; ++i) {
        planHeureActComp[i] = heure(false);
        planActComp[i] = liste(activites, 30);
        g->addWidget(planHeureActComp[i], ligne, 0);
        g->addWidget(planActComp[i], ligne, 1);
        ++ligne;
        if (i == 3) break;
        // la pause qui suit l'activité i
        planHeurePauseComp[i] = heure(true);
        QWidget *pause = new QWidget;
        QHBoxLayout *hp = new QHBoxLayout(pause);
        hp->setContentsMargins(0, 0, 0, 0);
        QLabel *np = new QLabel(QString::fromUtf8(nomsPauses[i]));
        np->setStyleSheet("color:#B45309; font-weight:bold;");
        planDureePauseComp[i] = new QComboBox;
        for (int m : {10, 15, 20, 30, 45, 60, 90})
            planDureePauseComp[i]->addItem(dureeComp(m), m);
        planDureePauseComp[i]->setCurrentIndex(planDureePauseComp[i]->findData(i == 1 ? 60 : 15));
        hp->addWidget(np);
        hp->addStretch();
        QLabel *ldur = new QLabel("durée");
        ldur->setStyleSheet("color:#B45309;");
        hp->addWidget(ldur);
        hp->addWidget(planDureePauseComp[i]);
        QFrame *fond = new QFrame;   // bande claire pour repérer les pauses
        fond->setStyleSheet("background:#FFF7ED; border-radius:8px;");
        g->addWidget(fond, ligne, 0, 1, 2);
        g->addWidget(planHeurePauseComp[i], ligne, 0);
        g->addWidget(pause, ligne, 1);
        ++ligne;
    }
    lf->addLayout(g);

    planFinJourComp = new QLabel;
    planFinJourComp->setStyleSheet("color:#475569; font-weight:bold; padding-top:4px;");
    lf->addWidget(planFinJourComp);

    QHBoxLayout *boutons = new QHBoxLayout;
    planEnregistrerComp = new QPushButton("💾  Enregistrer la journée");
    planEffacerComp = new QPushButton("🗑️  Effacer la journée");
    planEnregistrerComp->setStyleSheet("QPushButton { background:#1a5ae8; color:white; border:none; border-radius:8px;"
                                       " padding:9px 14px; font-weight:bold; }"
                                       "QPushButton:disabled { background:#A7BCEB; }");
    planEffacerComp->setStyleSheet("QPushButton { background:#FFFFFF; color:#DC2626; border:1px solid #DC2626;"
                                   " border-radius:8px; padding:9px 14px; font-weight:bold; }"
                                   "QPushButton:disabled { color:#F0A7A7; border-color:#F0A7A7; }");
    for (QPushButton *b : {planEnregistrerComp, planEffacerComp}) b->setCursor(Qt::PointingHandCursor);
    boutons->addWidget(planEnregistrerComp, 1);
    boutons->addWidget(planEffacerComp);
    lf->addLayout(boutons);
    lf->addStretch();
    corps->addWidget(carte, 3);

    // ---- 3. à droite : la frise du jour enregistré (lu dans Oracle)
    QFrame *carteFrise = new QFrame;
    carteFrise->setObjectName("carteStat");
    QVBoxLayout *lfr = new QVBoxLayout(carteFrise);
    lfr->setContentsMargins(18, 14, 18, 16);
    lfr->setSpacing(8);
    QLabel *titreFrise = new QLabel("Planning enregistré");
    titreFrise->setStyleSheet("font-size:16px; font-weight:800;");
    planResumeComp = new QLabel;
    planResumeComp->setStyleSheet("color:#64748B; font-size:13px;");
    lfr->addWidget(titreFrise);
    lfr->addWidget(planResumeComp);
    QScrollArea *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    QWidget *frise = new QWidget;
    frise->setObjectName("frisePlanningComp");
    planListeComp = new QVBoxLayout(frise);
    planListeComp->setContentsMargins(0, 0, 6, 0);
    planListeComp->setSpacing(6);
    zone->setWidget(frise);
    lfr->addWidget(zone, 1);
    corps->addWidget(carteFrise, 2);
    v->addLayout(corps, 1);

    ui->ongletsComp->addTab(ongletPlanningComp, "🗓️  Planning");
    ongletPlanningComp->setStyleSheet(
        "QWidget#ongletPlanningComp, QWidget#frisePlanningComp { background:transparent; }"
        "QComboBox, QTimeEdit { background:#FFFFFF; color:#1F2937; border:1px solid #D6DEEB;"
        " border-radius:8px; padding:5px 8px; min-height:22px; }"
        "QComboBox:focus, QTimeEdit:focus { border:1px solid #2563EB; }");

    // ---- signaux
    connect(planCompetitionComp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { remplirJoursPlanningComp(); });
    connect(planJourComp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { afficherPlanningComp(); });
    connect(planDebutJourComp, &QTimeEdit::timeChanged, this, [this]() { majHeuresJourComp(); });
    connect(planFinSaisieComp, &QTimeEdit::timeChanged, this, [this]() { majHeuresJourComp(); });
    for (int i = 0; i < 3; ++i)
        connect(planDureePauseComp[i], QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this]() { majHeuresJourComp(); });
    connect(planEnregistrerComp, &QPushButton::clicked, this, &HackTime::enregistrerJourneeComp);
    connect(planEffacerComp, &QPushButton::clicked, this, &HackTime::effacerJourneeComp);
    connect(btnAffiche, &QPushButton::clicked, this, &HackTime::exporterPlanningPdfComp);
    majHeuresJourComp();
}

// liste des compétitions (la sélection est gardée)
void HackTime::remplirChoixPlanningComp()
{
    if (!planCompetitionComp) return;
    static bool tablePrete = false;   // une fois : colonnes du planning détaillé dans Oracle
    if (!tablePrete) tablePrete = Competition::preparerTablePlanning();
    const int choisi = idPlanningComp() > 0 ? idPlanningComp() : idSelectionneComp;
    {
        QSignalBlocker bloque(planCompetitionComp);
        planCompetitionComp->clear();
        for (const Competition &c : listeComp)
            planCompetitionComp->addItem(c.getNom(), c.getId());
        const int i = planCompetitionComp->findData(choisi);
        planCompetitionComp->setCurrentIndex(i >= 0 ? i : 0);
    }
    remplirJoursPlanningComp();
}

// jours de la compétition choisie : « Jour 1 — sam. 05/12 » ; aujourd'hui sélectionné s'il en fait partie
void HackTime::remplirJoursPlanningComp()
{
    if (!planJourComp) return;
    const int id = idPlanningComp();
    QDate debut;
    for (const Competition &c : listeComp)
        if (c.getId() == id) debut = c.getDateDebut();
    const int ancien = planJourComp->currentData().toInt();
    {
        QSignalBlocker bloque(planJourComp);
        planJourComp->clear();
        const QLocale fr(QLocale::French);
        for (int j = 1; j <= nbJoursPlanningComp(); ++j)
            planJourComp->addItem(QString("Jour %1  —  %2").arg(j).arg(fr.toString(debut.addDays(j - 1), "ddd dd/MM")), j);
        int jour = ancien;
        const QDate auj = QDate::currentDate();
        if (debut.isValid() && auj >= debut && debut.daysTo(auj) < planJourComp->count())
            jour = int(debut.daysTo(auj)) + 1;
        const int i = planJourComp->findData(jour);
        planJourComp->setCurrentIndex(i >= 0 ? i : 0);
    }
    afficherPlanningComp();
}

// les 7 étapes du jour, calculées à partir du formulaire
QVector<EtapePlanning> HackTime::journeeFormulaireComp() const
{
    QStringList activites, salles;
    QList<int> durees;
    for (int i = 0; i < 4; ++i) {
        activites << planActComp[i]->currentText().simplified();
        salles << sallePlanningComp();   // la salle de la compétition, toute la journée
    }
    for (int i = 0; i < 3; ++i) durees << planDureePauseComp[i]->currentData().toInt();
    return Competition::construireJournee(planJourComp ? planJourComp->currentData().toInt() : 1,
                                          planDebutJourComp->time().toString("HH:mm"),
                                          planFinSaisieComp->time().toString("HH:mm"),
                                          activites, salles, durees);
}

// recalcule les horaires affichés à côté de chaque activité et pause
void HackTime::majHeuresJourComp()
{
    if (!planDebutJourComp || !planFinSaisieComp || !planHeureActComp[3]) return;
    const QVector<EtapePlanning> e = journeeFormulaireComp();   // 0,2,4,6 = activités ; 1,3,5 = pauses
    for (int i = 0; i < 4; ++i)
        planHeureActComp[i]->setText(e.at(2 * i).heureDebut + " - " + e.at(2 * i).heureFin);
    for (int i = 0; i < 3; ++i)
        planHeurePauseComp[i]->setText(e.at(2 * i + 1).heureDebut + " - " + e.at(2 * i + 1).heureFin);
    int minimum = 9999;   // plus courte activité, pour prévenir si la journée est trop courte
    for (int i = 0; i < 4; ++i)
        minimum = qMin(minimum, int(QTime::fromString(e.at(2 * i).heureDebut, "HH:mm")
                                        .secsTo(QTime::fromString(e.at(2 * i).heureFin, "HH:mm")) / 60));
    planFinJourComp->setText(minimum < 30 ? "⚠️  Journée trop courte : les activités durent moins de 30 min."
                                          : "🏁  Fin de la journée : " + e.last().heureFin
                                                + "   ·   activités de " + dureeComp(minimum) + " à "
                                                + dureeComp(int(QTime::fromString(e.at(6).heureDebut, "HH:mm")
                                                                    .secsTo(QTime::fromString(e.at(6).heureFin, "HH:mm")) / 60)));
    planFinJourComp->setStyleSheet(minimum < 30 ? "color:#DC2626; font-weight:bold; padding-top:4px;"
                                                : "color:#475569; font-weight:bold; padding-top:4px;");
}

// met les étapes enregistrées dans le formulaire (ou la journée proposée si le jour est vide)
void HackTime::remplirFormulaireJourComp(const QVector<EtapePlanning> &etapes)
{
    QVector<EtapePlanning> e = etapes;
    const bool formatJournee = e.size() == 7 && e.at(1).type == "PAUSE" && e.at(3).type == "REPAS"
                               && e.at(5).type == "PAUSE";
    if (!formatJournee)   // jour vide ou ancien format : on propose une journée type
        e = Competition::modeleJournee(planJourComp->currentData().toInt(), nbJoursPlanningComp(),
                                       sallePlanningComp());
    // pas de recalcul à chaque champ : une seule mise à jour à la fin
    planDebutJourComp->blockSignals(true);
    planFinSaisieComp->blockSignals(true);
    for (int i = 0; i < 3; ++i) planDureePauseComp[i]->blockSignals(true);
    planDebutJourComp->setTime(QTime::fromString(e.first().heureDebut, "HH:mm"));
    planFinSaisieComp->setTime(QTime::fromString(e.last().heureFin, "HH:mm"));
    for (int i = 0; i < 4; ++i) planActComp[i]->setCurrentText(e.at(2 * i).activite);
    for (int i = 0; i < 3; ++i) {
        const EtapePlanning &p = e.at(2 * i + 1);
        const int minutes = QTime::fromString(p.heureDebut, "HH:mm").secsTo(QTime::fromString(p.heureFin, "HH:mm")) / 60;
        const int k = planDureePauseComp[i]->findData(minutes);
        if (k >= 0) planDureePauseComp[i]->setCurrentIndex(k);
    }
    planDebutJourComp->blockSignals(false);
    planFinSaisieComp->blockSignals(false);
    for (int i = 0; i < 3; ++i) planDureePauseComp[i]->blockSignals(false);
    majHeuresJourComp();
}

// frise du jour enregistré (relue dans Oracle) + formulaire
void HackTime::afficherPlanningComp()
{
    if (!planListeComp) return;
    while (QLayoutItem *it = planListeComp->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    planEtapesComp.clear();
    const int id = idPlanningComp();
    const int jour = planJourComp->currentData().toInt();
    if (id > 0)
        for (const EtapePlanning &e : Competition::planning(id))
            if (e.jour == jour) planEtapesComp.append(e);

    bool estAujourdhui = false;
    for (const Competition &c : listeComp)
        if (c.getId() == id)
            estAujourdhui = c.getDateDebut().addDays(jour - 1) == QDate::currentDate();
    const QString maintenant = QTime::currentTime().toString("HH:mm");

    if (planEtapesComp.isEmpty()) {
        QLabel *vide = new QLabel(id > 0 ? "Pas encore de planning pour ce jour.\n\n"
                                           "Choisissez les activités à gauche,\npuis « Enregistrer la journée »."
                                         : "Aucune compétition.");
        vide->setAlignment(Qt::AlignCenter);
        vide->setStyleSheet("color:#94A3B8; font-size:13px; padding:30px; border:1px dashed #CBD5E1;"
                            " border-radius:10px;");
        planListeComp->addWidget(vide);
        planResumeComp->setText("");
    }

    for (const EtapePlanning &e : planEtapesComp) {
        const TypeEtapeComp ty = typeEtapeComp(e.type);
        const bool enCours = estAujourdhui && e.heureDebut <= maintenant && maintenant < e.heureFin;
        QFrame *carte = new QFrame;
        carte->setStyleSheet(QString("QFrame { background:%1; border:1px solid #E2E8F0;"
                                     " border-left:4px solid %2; border-radius:8px; }"
                                     "QLabel { border:none; background:transparent; }")
                                 .arg(QString(enCours ? "#ECFDF5" : "#FFFFFF"), QString(ty.couleur)));
        QHBoxLayout *h = new QHBoxLayout(carte);
        h->setContentsMargins(10, 6, 10, 6);
        h->setSpacing(10);
        QLabel *heure = new QLabel(e.heureDebut);
        heure->setFixedWidth(42);
        heure->setStyleSheet("font-weight:bold; color:#0F172A;");
        const bool pause = e.type == "PAUSE" || e.type == "REPAS";
        QLabel *texte = new QLabel(QString::fromUtf8(ty.emoji) + "  " + (pause ? QString("<i>") : QString("<b>"))
                                   + e.activite.toHtmlEscaped() + (pause ? QString("</i>") : QString("</b>")));
        QLabel *fin = new QLabel(enCours ? "● en cours" : "→ " + e.heureFin);
        fin->setStyleSheet(enCours ? "color:#16A34A; font-weight:bold;" : "color:#94A3B8;");
        h->addWidget(heure);
        h->addWidget(texte, 1);
        h->addWidget(fin);
        planListeComp->addWidget(carte);
    }
    planListeComp->addStretch();
    if (!planEtapesComp.isEmpty())
        planResumeComp->setText(QString("%1 → %2   ·   📍 %3").arg(planEtapesComp.first().heureDebut,
                                                                  planEtapesComp.last().heureFin,
                                                                  planEtapesComp.first().salle));

    const QString salle = sallePlanningComp();
    planSalleInfoComp->setText(salle.isEmpty()
                                   ? "📍  Pas de salle : choisissez-la dans la liste des compétitions (✏️)."
                                   : "📍  Salle : <b>" + salle.toHtmlEscaped() + "</b>   (fixée dans la compétition)");
    remplirFormulaireJourComp(planEtapesComp);
    const bool modif = peutModifierComp() && id > 0;
    planEnregistrerComp->setEnabled(modif);
    planEffacerComp->setEnabled(modif && !planEtapesComp.isEmpty());
}

// 💾 ENREGISTRER LA JOURNÉE : contrôles, puis les étapes du jour sont remplacées par les 7 nouvelles
void HackTime::enregistrerJourneeComp()
{
    const int id = idPlanningComp();
    if (id <= 0 || !peutModifierComp()) return;
    for (int i = 0; i < 4; ++i) {
        if (planActComp[i]->currentText().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Planning", QString("Choisissez l'activité %1.").arg(i + 1));
            return;
        }
    }
    if (sallePlanningComp().isEmpty()) {
        QMessageBox::warning(this, "Planning", "Cette compétition n'a pas de salle.\n"
                                               "Choisissez-la dans la liste des compétitions (✏️ Modifier).");
        return;
    }
    const QVector<EtapePlanning> journee = journeeFormulaireComp();
    if (planFinSaisieComp->time() <= planDebutJourComp->time()) {
        QMessageBox::warning(this, "Planning", "L'heure de fin doit être après l'heure de début.");
        return;
    }
    for (int i = 0; i < 4; ++i)
        if (QTime::fromString(journee.at(2 * i).heureDebut, "HH:mm")
                .secsTo(QTime::fromString(journee.at(2 * i).heureFin, "HH:mm")) < 30 * 60) {
            QMessageBox::warning(this, "Planning", "La journée est trop courte : chaque activité doit durer au moins "
                                                   "30 minutes. Choisissez une heure de fin plus tard.");
            return;
        }
    for (const EtapePlanning &e : planEtapesComp) Competition::supprimerEtape(e.id);
    for (const EtapePlanning &e : journee)
        if (!Competition::ajouterEtape(id, e)) {
            QMessageBox::critical(this, "Planning", "Enregistrement impossible :\n" + Competition::derniereErreur()
                                                        + "\n\nAvez-vous exécuté planning_detaille.sql ?");
            break;
        }
    afficherPlanningComp();
    envoyerArduinoComp();   // la borne affiche le planning à jour
}

// 🗑️ EFFACER LA JOURNÉE : supprime toutes les étapes du jour
void HackTime::effacerJourneeComp()
{
    if (planEtapesComp.isEmpty() || !peutModifierComp()) return;
    if (QMessageBox::question(this, "Planning", "Supprimer le planning de ce jour ?") != QMessageBox::Yes) return;
    for (const EtapePlanning &e : planEtapesComp)
        if (!Competition::supprimerEtape(e.id)) {
            QMessageBox::critical(this, "Planning", "Suppression impossible :\n" + Competition::derniereErreur());
            break;
        }
    afficherPlanningComp();
    envoyerArduinoComp();
}

// 🖨️ AFFICHE DU JOUR : planning en frise, décoré selon le THÈME de la compétition
//   (mêmes couleurs, motif et slogan que l'affiche de la compétition : feuilles pour
//    Environnement, réseau de neurones pour l'IA, immeubles pour Ville intelligente...)
void HackTime::exporterPlanningPdfComp()
{
    // tous les jours de la compétition dans UN SEUL PDF : une page par jour
    // (requête Oracle : Competition::planning, triée par jour puis par heure)
    const int id = idPlanningComp();
    Competition c;
    for (const Competition &x : listeComp)
        if (x.getId() == id) c = x;
    QMap<int, QVector<EtapePlanning>> parJour;
    if (id > 0)
        for (const EtapePlanning &e : Competition::planning(id)) parJour[e.jour].append(e);
    if (parJour.isEmpty()) {
        QMessageBox::information(this, "Affiche du planning",
                                 "Cette compétition n'a pas encore de planning : enregistrez au moins une journée.");
        return;
    }
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/HackTime";
    QDir().mkpath(dossier);
    QString chemin = QFileDialog::getSaveFileName(
        this, "Affiche du planning",
        dossier + QString("/Planning_%1.pdf").arg(c.getNom().simplified().replace(' ', '_')),
        "Document PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive)) chemin += ".pdf";

    QPdfWriter pdf(chemin);   // même réglage que les affiches des compétitions
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Portrait);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    pdf.setResolution(300);
    pdf.setTitle("Planning " + c.getNom());
    pdf.setCreator("HackTime");
    QPainter p;
    if (!p.begin(&pdf)) {
        QMessageBox::warning(this, "Affiche du planning",
                             "Impossible de créer le fichier. Il est peut-être ouvert : fermez-le et réessayez.");
        return;
    }
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setWindow(0, 0, 595, 842);
    auto police = [](int taille, int graisse = QFont::Normal, bool italique = false) {
        QFont f("Segoe UI");
        f.setPixelSize(taille);
        f.setWeight(QFont::Weight(graisse));
        f.setItalic(italique);
        return f;
    };

    const StyleAfficheComp style = styleAfficheComp(c.getTheme());
    const QList<int> jours = parJour.keys();
    for (int page = 0; page < jours.size(); ++page) {
    const int jour = jours.at(page);
    const QVector<EtapePlanning> &etapes = parJour[jour];
    if (page > 0) pdf.newPage();

    // ---- décor du thème : dégradé + motif (feuilles, circuits, immeubles...)
    QLinearGradient fond(0, 0, 595, 842);
    fond.setColorAt(0.0, style.fond1);
    fond.setColorAt(0.6, style.fond2);
    fond.setColorAt(1.0, style.fond3);
    p.fillRect(QRectF(0, 0, 595, 842), fond);
    dessinerMotifAfficheComp(p, style);

    // ---- en-tête : logo (proportions gardées), thème, titre
    QImage logo(":/images/logo_hacktime_clair.png");
    if (!logo.isNull()) {
        const QSizeF t = QSizeF(logo.size()).scaled(QSizeF(160, 56), Qt::KeepAspectRatio);
        p.drawImage(QRectF((595 - t.width()) / 2, 26, t.width(), t.height()), logo);
    }
    p.setPen(style.bandeau);
    p.setFont(police(13, QFont::Bold));
    p.drawText(QRectF(40, 88, 515, 20), Qt::AlignCenter, QString("HACKATHON  ·  %1").arg(c.getTheme().toUpper()));
    p.setPen(Qt::white);
    p.setFont(police(40, QFont::Black));
    p.drawText(QRectF(40, 108, 515, 50), Qt::AlignCenter, "PLANNING");
    p.setFont(police(22, QFont::Bold));
    p.drawText(QRectF(40, 156, 515, 30), Qt::AlignCenter, QString("JOUR %1  ·  %2").arg(jour).arg(c.getNom().toUpper()));

    // ---- pastilles : date et salle du jour (couleur d'accent du thème)
    const QLocale fr(QLocale::French);
    const QString date = fr.toString(c.getDateDebut().addDays(jour - 1), "dddd dd MMMM yyyy").toUpper();
    auto pastille = [&](const QRectF &r, const QString &t) {
        p.setPen(Qt::NoPen);
        p.setBrush(style.accent);
        p.drawRoundedRect(r, 12, 12);
        p.setPen(Qt::white);
        p.setFont(police(13, QFont::Bold));
        p.drawText(r, Qt::AlignCenter, t);
    };
    pastille(QRectF(70, 198, 270, 28), date);
    QString salle = c.getSalle();
    for (const EtapePlanning &e : etapes)
        if (salle.isEmpty() && e.salle != "-") salle = e.salle;
    pastille(QRectF(350, 198, 175, 28), "SALLE : " + (salle.isEmpty() ? QString("EN LIGNE") : salle));

    // ---- carte claire qui porte la frise (lisible sur tous les décors)
    const QRectF carte(45, 244, 505, 520);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 235));
    p.drawRoundedRect(carte, 18, 18);

    const int n = int(etapes.size());
    const double haut = carte.top() + 22, bas = carte.bottom() - 22;
    const double pas = qMin(66.0, (bas - haut) / n);
    const double xLigne = 160;
    p.setPen(QPen(style.accent, 2.5));
    p.drawLine(QPointF(xLigne, haut + pas / 2), QPointF(xLigne, haut + pas * (n - 0.5)));
    for (int i = 0; i < n; ++i) {
        const EtapePlanning &e = etapes.at(i);
        const bool pause = e.type == "PAUSE" || e.type == "REPAS";
        const double y = haut + pas * i + pas / 2;

        // heure dans une pastille
        const QRectF pill(68, y - 13, 76, 26);
        p.setPen(QPen(style.accent, 1.5));
        p.setBrush(pause ? QColor(255, 255, 255) : style.accent);
        p.drawRoundedRect(pill, 13, 13);
        p.setPen(pause ? style.accent : QColor(Qt::white));
        p.setFont(police(13, QFont::Bold));
        p.drawText(pill, Qt::AlignCenter, QString(e.heureDebut).replace(':', 'h'));

        // point sur la ligne (couleur du type)
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(QColor(typeEtapeComp(e.type).couleur));
        p.drawEllipse(QPointF(xLigne, y), pause ? 6 : 8, pause ? 6 : 8);

        // activité
        const QString titre = e.activite.left(1) + e.activite.mid(1).toLower();
        p.setPen(pause ? QColor("#B45309") : style.fond1);
        p.setFont(police(pause ? 14 : 17, pause ? QFont::DemiBold : QFont::Black, pause));
        p.drawText(QRectF(180, y - 20, 350, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   titre);
        p.setPen(QColor("#64748B"));
        p.setFont(police(12));
        p.drawText(QRectF(180, y + 1, 350, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   QString(e.heureDebut).replace(':', 'h') + "  →  " + QString(e.heureFin).replace(':', 'h'));
    }

    // ---- pied de page : slogan du thème
    QFont slogan = police(14, QFont::DemiBold, true);
    p.setFont(slogan);
    p.setPen(QColor(255, 255, 255, 230));
    p.drawText(QRectF(40, 780, 515, 24), Qt::AlignCenter, style.slogan);
    p.setPen(style.bandeau);
    p.setFont(police(12, QFont::Bold));
    p.drawText(QRectF(40, 804, 515, 20), Qt::AlignCenter,
               QString("HACKTIME  ·  %1  ·  PAGE %2 / %3").arg(c.getNom().toUpper()).arg(page + 1).arg(jours.size()));
    }   // fin de la page du jour
    p.end();
    afficherFichierComp("Affiche du planning", chemin);
}

// =====================================================================
// === MODULE EQUIPE ===================================================
// =====================================================================

// 💡 Étudiant responsable du module Équipe écrit ici

void HackTime::initEquipe()
{
    // Module Équipes (equipes.h / equipes.cpp, classe GestionEquipes) : CRUD équipes, membres, chef,
    // carte des lieux, Accueil & trajet, porte d'accueil Arduino, Smart Team Advisor et rapport PDF.
    // Il remplace l'ancien contenu statique de la page : on garde la barre latérale de HackTime
    // (widget_2) et on met le module à la place de l'ancien stackedWidget.
    // pageEquipes contient un « horizontalLayoutWidget » à taille fixe (1311 x 671) créé dans Designer :
    // c'est lui qui gardait la page petite. On le fait remplir toute la page (marges 0).
    if (!ui->pageEquipes->layout()) {
        auto *remplir = new QVBoxLayout(ui->pageEquipes);
        remplir->setContentsMargins(0, 0, 0, 0);
        remplir->setSpacing(0);
        remplir->addWidget(ui->horizontalLayoutWidget);
    }
    ui->horizontalLayoutWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QWidget *conteneur = ui->stackedWidget->parentWidget();
    if (!conteneur->layout()) {
        auto *disposition = new QHBoxLayout(conteneur);
        disposition->setContentsMargins(0, 0, 0, 0);
        disposition->setSpacing(9);
        ui->widget_2->setFixedWidth(191);   // largeur de la barre latérale (comme dans hacktime.ui)
        disposition->addWidget(ui->widget_2);
        disposition->addWidget(ui->stackedWidget, 1);
    }

    auto *moduleEquipes = new GestionEquipes(ui->stackedWidget);
    ui->stackedWidget->addWidget(moduleEquipes);

    // La porte d'accueil utilise la même carte série que la borne des compétitions / la pointeuse :
    // on libère le port pendant que sa fenêtre est ouverte, puis on le reprend.
    connect(moduleEquipes, &GestionEquipes::portSerieDemande, this, [this]() {
        m_reprendreBorne = arduinoComp.estConnecte();
        arduinoComp.close_arduino();
    });
    connect(moduleEquipes, &GestionEquipes::portSerieLibere, this, [this]() {
        if (m_reprendreBorne) arduinoComp.connect_arduino();
    });
    ui->stackedWidget->setCurrentWidget(moduleEquipes);
}

// =====================================================================
// === MODULE PARTICIPANT ==============================================
// =====================================================================

// Module Participants : l'interface et la logique sont dans participantui.cpp (classe ModuleParticipants)
// et la classe métier dans participant.cpp (classe Participant, espace de noms Metier).

void HackTime::initParticipant()
{
    auto *module = new ModuleParticipants(ui, this);
    moduleParticipants = module;
    // La borne des compétitions prend le port au démarrage : la page Participants le donne au buzzer
    connect(module, &ModuleParticipants::portSerieDemande, this, [this]() {
        arduinoComp.close_arduino();
    });
}

// =====================================================================
// === MODULE ATELIER ==================================================
// =====================================================================

// 💡 Étudiant responsable du module Atelier écrit ici

void HackTime::initAtelier()
{
    // Gestion des ateliers : CRUD de la page (atelierui.cpp) + assistant IA (atelierassistant.cpp).
    // Les deux modules appartiennent à la fenêtre (parent Qt) : rien à libérer.
    auto *crud = new ModuleAtelier(ui, this);
    auto *assistant = new ModuleAtelierIA(ui, this);
    connect(assistant, &ModuleAtelierIA::ateliersModifies, crud, &ModuleAtelier::recharger);
    connect(assistant, &ModuleAtelierIA::formulairePreRempli, crud, &ModuleAtelier::formulairePreRempli);
}

// =====================================================================
// === MODULE EMPLOYE ==================================================
// =====================================================================

// 💡 Étudiant responsable du module Employé écrit ici

// ======================================================================
//  Petites fonctions utilitaires pour l'affichage
// ======================================================================
namespace {

const int LIGNES_PAR_PAGE_EMP = 8;

// Colonnes de la liste des employés
enum { ColEmpId, ColEmpNom, ColEmpPrenom, ColEmpEmail, ColEmpRole, ColEmpLogin, ColEmpCompetitions, ColEmpCharge, ColEmpActions };

// Tri associé à chaque colonne de la liste
const Employe::Tri TRIS_EMP[] = {Employe::ParId, Employe::ParNom, Employe::ParPrenom, Employe::ParEmail,
                             Employe::ParRole, Employe::ParLogin, Employe::ParCompetitions,
                             Employe::ParCompetitions};

// Catégories du filtre « Charge » et des statistiques par charge
const char *const CATEGORIES_CHARGE_EMP[] = {"Libre", "Normal", "Complet", "En alerte", "Non concerné"};

QToolButton *boutonIconeEmp(const QString &icone, const QString &infobulle)
{
    QToolButton *b = new QToolButton;
    b->setObjectName("icone");
    b->setText(icone);
    b->setToolTip(infobulle);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QString couleurRoleEmp(const QString &role)
{
    if (role == "ADMINISTRATEUR")
        return "bleu";
    if (role == "JURY")
        return "orange";
    return "vert";
}

QString couleurStatutEmp(const QString &statut)
{
    if (statut == "EN_COURS")
        return "vert";
    if (statut == "PLANIFIEE")
        return "bleu";
    return "gris";
}

QString stylePastilleEmp(const QString &couleur)
{
    QString fond = "#e5e9f1";
    QString encre = "#5d6880";
    if (couleur == "vert") {
        fond = "#dcf5e5"; encre = "#1c9552";
    } else if (couleur == "orange") {
        fond = "#fff0dc"; encre = "#a85f00";
    } else if (couleur == "bleu") {
        fond = "#e2ebff"; encre = "#1a5ae8";
    } else if (couleur == "rouge") {
        fond = "#fde5e5"; encre = "#d33a3a";
    }
    return QString("background:%1;color:%2;border-radius:8px;padding:4px 12px;font-weight:bold;")
        .arg(fond, encre);
}

QLabel *pastilleEmp(const QString &libelle, const QString &couleur)
{
    QLabel *label = new QLabel(libelle);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(stylePastilleEmp(couleur));
    return label;
}

// Place un widget dans une cellule de tableau, aligné à gauche.
QWidget *dansCelluleEmp(QWidget *w)
{
    QWidget *conteneur = new QWidget;
    QHBoxLayout *l = new QHBoxLayout(conteneur);
    l->setContentsMargins(8, 4, 8, 4);
    l->addWidget(w);
    l->addStretch();
    return conteneur;
}

// Le tableau défile horizontalement au lieu d'élargir la fenêtre au-delà de
// l'écran ; les colonnes à pastille ont une largeur fixe (la pastille est un
// widget, ResizeToContents ne la voit pas).
void tableauSoupleEmp(QTableWidget *table, const QList<QPair<int, int> > &largeursFixes)
{
    table->setSizePolicy(QSizePolicy::Ignored, table->sizePolicy().verticalPolicy());
    table->setMinimumWidth(0);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    for (int i = 0; i < largeursFixes.size(); ++i) {
        table->horizontalHeader()->setSectionResizeMode(largeursFixes.at(i).first, QHeaderView::Fixed);
        table->horizontalHeader()->resizeSection(largeursFixes.at(i).first, largeursFixes.at(i).second);
    }
}

QTableWidgetItem *celluleEmp(const QString &contenu)
{
    QTableWidgetItem *item = new QTableWidgetItem(contenu);
    item->setToolTip(contenu);
    return item;
}

// Barre de charge : verte, orange quand le maximum est atteint, rouge en alerte.
void reglerBarreEmp(QProgressBar *barre, int actives, bool alerte)
{
    const int pourcentage = actives * 100 / Employe::MAX_ACTIVES;
    QString couleur = "#1c9552";
    if (alerte)
        couleur = "#d33a3a";
    else if (actives >= Employe::MAX_ACTIVES)
        couleur = "#ff8c1a";

    barre->setRange(0, 100);
    barre->setValue(qMin(100, pourcentage));
    barre->setTextVisible(false);
    barre->setFixedHeight(12);
    barre->setStyleSheet(QString("QProgressBar{border:none;background:#eef2f9;border-radius:6px;}"
                                 "QProgressBar::chunk{background:%1;border-radius:6px;}").arg(couleur));
}

QString texteChargeEmp(int actives)
{
    return QString("%1 / %2").arg(actives).arg(Employe::MAX_ACTIVES);
}

bool chargePlusForteEmp(const QPair<int, int> &a, const QPair<int, int> &b)
{
    if (a.first != b.first)
        return a.first > b.first;
    return a.second < b.second;
}

} // namespace

// ---------------------------------------------------------------- Initialisation du module
void HackTime::initEmploye()
{
    // Ce que hacktime.ui ne décrit pas : menus, listes fournies par les
    // classes métier, largeur des colonnes, graphique et signaux.
    preparerBarreHauteEmp();
    preparerOngletListeEmp();
    preparerOngletStatistiquesEmp();
    preparerOngletChargeEmp();
    preparerPointageEmp();
    preparerOngletAffectationEmp();
    preparerCarteDetailsEmp();
    preparerCarteFormulaireEmp();

    // Graphique des statistiques, placé dans le cadre « stats » de hacktime.ui
    m_statsEmp = new StatsWidget(ui->stats);
    QVBoxLayout *dispositionStats = new QVBoxLayout(ui->stats);
    dispositionStats->setContentsMargins(0, 0, 0, 0);
    dispositionStats->addWidget(m_statsEmp);

    // Message temporaire affiché en bas de la page
    m_toastEmp = new QLabel(ui->pageEmployes);
    m_toastEmp->hide();
    m_toastTimerEmp = new QTimer(this);
    m_toastTimerEmp->setSingleShot(true);
    connect(m_toastTimerEmp, &QTimer::timeout, m_toastEmp, &QWidget::hide);

    // « Mot de passe oublié ? » de la page de connexion : code envoyé par e-mail (SMTP)
    connect(ui->BForgotCompet, &QPushButton::clicked, this, &HackTime::motDePasseOublieEmp);

    // Notifications Windows : icône HackTime dans la zone de notification
    preparerNotificationsWindowsEmp();

    // Notifications : les nouvelles entrées de la table NOTIFICATION sont vérifiées toutes les 15 s
    m_dernierIdNotifEmp = Notification::dernierId();
    m_timerNotifEmp = new QTimer(this);
    connect(m_timerNotifEmp, &QTimer::timeout, this, &HackTime::verifierNotificationsEmp);
    connect(m_timerNotifEmp, &QTimer::timeout, this, &HackTime::verifierRappelsEmp);   // compétitions proches
    m_timerNotifEmp->start(15000);

    // Juste après la connexion (on quitte la page de connexion) : rappels des compétitions proches
    connect(ui->stackedHackTime, &QStackedWidget::currentChanged, this, [this]() {
        if (ui->stackedHackTime->currentWidget() != ui->pageLogin)
            QTimer::singleShot(1500, this, &HackTime::verifierRappelsEmp);
    });

    // À l'ouverture de la page Employés : compte connecté affiché et données rechargées
    connect(ui->stackedHackTime, &QStackedWidget::currentChanged, this, [this]() {
        if (ui->stackedHackTime->currentWidget() != ui->pageEmployes)
            return;
        m_utilisateurEmp = auteurEmp();
        ui->boutonUtilisateur->setText("👤  " + m_utilisateurEmp + "  ▾");
        rafraichirToutEmp();
    });

    // Lien avec le module Compétitions : une compétition ajoutée par le bouton « Enregistrer »
    // de la page Compétitions est confiée à l'employé le moins chargé (table GERER).
    // (ce signal est traité après on_btnSaveComp_clicked, donc après l'INSERT)
    for (const CompetitionGeree &c : CompetitionGeree::toutes())
        m_dernierIdCompEmp = qMax(m_dernierIdCompEmp, c.id);
    connect(ui->btnSaveComp, &QPushButton::clicked, this, &HackTime::affecterNouvellesCompetitionsEmp);

    m_employes = Employe::tous();
    if (!m_employes.isEmpty())
        m_selectionEmp = m_employes.first().getId();
    rafraichirToutEmp();
    remplirFormulaireEmp(nullptr);
}
// ---------------------------------------------------------------- Barre du haut
void HackTime::preparerBarreHauteEmp()
{
    // Cloche : alertes de charge + notifications (panneau dessiné, voir panneauNotificationsEmp)
    m_menuAlertesEmp = new QMenu(this);
    m_menuAlertesEmp->setStyleSheet("QMenu { background: white; border: 1px solid #d5dcea; padding: 0; }");
    ui->cloche->setMenu(m_menuAlertesEmp);

    // Compte connecté (affiché à l'ouverture de la page)
    QMenu *menu = new QMenu(this);
    QAction *historique = menu->addAction("📋  Historique des notifications");
    connect(historique, &QAction::triggered, this, &HackTime::afficherHistoriqueEmp);
    // notifications Windows : réglage mémorisé d'un lancement à l'autre
    m_notifsWindowsEmp = QSettings("HackTime", "Employes").value("notificationsWindows", true).toBool();
    QAction *notifsWindows = menu->addAction("🖥️  Notifications Windows");
    notifsWindows->setCheckable(true);
    notifsWindows->setChecked(m_notifsWindowsEmp);
    connect(notifsWindows, &QAction::toggled, this, [this](bool active) {
        m_notifsWindowsEmp = active;
        QSettings("HackTime", "Employes").setValue("notificationsWindows", active);
        messageEmp(active ? "Notifications Windows activées." : "Notifications Windows désactivées.");
    });
    menu->addSeparator();
    QAction *demo = menu->addAction("Ajouter des employés de démonstration");
    connect(demo, &QAction::triggered, this, &HackTime::ajouterEmployesDemo);
    ui->boutonUtilisateur->setMenu(menu);

    connect(ui->rechercheHaut, &QLineEdit::textChanged, this, [this](const QString &valeur) {
        {
            const QSignalBlocker bloqueur(ui->recherche);
            ui->recherche->setText(valeur);
        }
        ui->onglets->setCurrentIndex(0);
        m_pageEmp = 0;
        rafraichirListeEmp();
    });
}

// ---------------------------------------------------------------- Onglet « Liste »
void HackTime::preparerOngletListeEmp()
{
    ui->triCombo->addItem("Ordre d'ajout", int(Employe::ParId));
    ui->triCombo->addItem("Nom", int(Employe::ParNom));
    ui->triCombo->addItem("Rôle", int(Employe::ParRole));
    ui->triCombo->addItem("Login", int(Employe::ParLogin));
    ui->triCombo->addItem("Compétitions gérées", int(Employe::ParCompetitions));

    ui->filtreRole->addItem("Tous");
    const QStringList roles = Employe::listeRoles();
    for (int i = 0; i < roles.size(); ++i)
        ui->filtreRole->addItem(Employe::libelleRole(roles.at(i)), roles.at(i));

    ui->filtreCharge->addItem("Toutes");
    for (int i = 0; i < 5; ++i)
        ui->filtreCharge->addItem(QString::fromUtf8(CATEGORIES_CHARGE_EMP[i]));

    // Largeur des colonnes et tri par clic sur l'en-tête
    QHeaderView *enTete = ui->tableEmployes->horizontalHeader();
    enTete->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    enTete->setSectionResizeMode(QHeaderView::ResizeToContents);
    enTete->setSectionResizeMode(ColEmpEmail, QHeaderView::Stretch);
    tableauSoupleEmp(ui->tableEmployes, QList<QPair<int, int> >() << qMakePair(int(ColEmpRole), 150)
                                                              << qMakePair(int(ColEmpCharge), 150));
    // L'identifiant reste stocké dans la colonne cachée (sélection), mais n'est pas affiché
    ui->tableEmployes->setColumnHidden(ColEmpId, true);
    enTete->setSectionsClickable(true);
    enTete->setSortIndicatorShown(true);

    // PDF : contrat de travail de l'employé sélectionné (pas toute la liste)
    ui->boutonPdf->setText("Contrat PDF");
    ui->boutonPdf->setToolTip("Contrat de travail PDF de l'employé sélectionné : uniquement ses données");

    // Signaux
    connect(ui->boutonPdf, &QPushButton::clicked, this, &HackTime::exporterPdfEmp);
    connect(ui->boutonExcel, &QPushButton::clicked, this, &HackTime::exporterExcelEmp);
    connect(ui->recherche, &QLineEdit::textChanged, this, [this](const QString &valeur) {
        {
            const QSignalBlocker bloqueur(ui->rechercheHaut);
            ui->rechercheHaut->setText(valeur);
        }
        m_pageEmp = 0;
        rafraichirListeEmp();
    });
    QComboBox *filtres[] = {ui->filtreRole, ui->filtreCharge};
    for (int i = 0; i < 2; ++i) {
        connect(filtres[i], QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            m_pageEmp = 0;
            rafraichirListeEmp();
        });
    }
    connect(ui->triCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        m_triEmp = Employe::Tri(ui->triCombo->itemData(index).toInt());
        m_croissantEmp = m_triEmp != Employe::ParCompetitions;
        rafraichirListeEmp();
    });
    connect(enTete, &QHeaderView::sectionClicked, this, &HackTime::trierParColonneEmp);
    connect(ui->tableEmployes, &QTableWidget::itemSelectionChanged, this, [this]() {
        const QList<QTableWidgetItem *> selection = ui->tableEmployes->selectedItems();
        if (selection.isEmpty())
            return;
        QTableWidgetItem *premier = ui->tableEmployes->item(selection.first()->row(), ColEmpId);
        if (premier)
            selectionnerEmploye(premier->data(Qt::UserRole).toInt());
    });
    connect(ui->tableEmployes, &QTableWidget::cellDoubleClicked, this, [this](int ligne, int) {
        QTableWidgetItem *premier = ui->tableEmployes->item(ligne, ColEmpId);
        if (!premier)
            return;
        const int id = premier->data(Qt::UserRole).toInt();
        QTimer::singleShot(0, this, [this, id]() { modifierEmploye(id); });
    });
    connect(ui->pagePrecedente, &QPushButton::clicked, this, [this]() { changerPageEmp(-1); });
    connect(ui->pageSuivante, &QPushButton::clicked, this, [this]() { changerPageEmp(1); });
}

// ---------------------------------------------------------------- Onglet « Statistiques »
void HackTime::preparerOngletStatistiquesEmp()
{
    connect(ui->statsRole, &QPushButton::clicked, this, [this]() {
        m_statsParChargeEmp = false;
        rafraichirStatistiquesEmp();
    });
    connect(ui->statsCharge, &QPushButton::clicked, this, [this]() {
        m_statsParChargeEmp = true;
        rafraichirStatistiquesEmp();
    });
}

// ---------------------------------------------------------------- Onglet « Charge de travail »
void HackTime::preparerOngletChargeEmp()
{
    QHeaderView *enTete = ui->tableCharge->horizontalHeader();
    enTete->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    enTete->setSectionResizeMode(QHeaderView::ResizeToContents);
    enTete->setSectionResizeMode(2, QHeaderView::Fixed);
    enTete->resizeSection(2, 190);
    enTete->setSectionResizeMode(5, QHeaderView::Stretch);
    tableauSoupleEmp(ui->tableCharge, QList<QPair<int, int> >() << qMakePair(4, 175));

    // colonne « Service » : pointage par badge (en service depuis..., temps du jour)
    ui->tableCharge->setColumnCount(7);
    ui->tableCharge->setHorizontalHeaderItem(6, new QTableWidgetItem("Service (badge)"));
    enTete->setSectionResizeMode(6, QHeaderView::Fixed);
    enTete->resizeSection(6, 230);

    connect(ui->boutonCorrigerCharge, &QPushButton::clicked, this, &HackTime::corrigerAlertesEmp);
}

// ---------------------------------------------------------------- Onglet « Affectation »
void HackTime::preparerOngletAffectationEmp()
{
    ui->rapportVue->hide();

    QHeaderView *enTete = ui->tableCompetitions->horizontalHeader();
    enTete->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    enTete->setSectionResizeMode(QHeaderView::ResizeToContents);
    enTete->setSectionResizeMode(1, QHeaderView::Stretch);
    enTete->setSectionResizeMode(5, QHeaderView::Fixed);
    enTete->resizeSection(5, 270);
    tableauSoupleEmp(ui->tableCompetitions, QList<QPair<int, int> >() << qMakePair(3, 130));
    ui->tableCompetitions->setColumnHidden(0, true);

    connect(ui->boutonCorriger, &QPushButton::clicked, this, &HackTime::corrigerAlertesEmp);
    connect(ui->boutonToutRepartir, &QPushButton::clicked, this, &HackTime::toutRepartirEmp);
}

// ---------------------------------------------------------------- Colonne de droite
void HackTime::preparerCarteDetailsEmp()
{
    ui->detCompetitions->setWordWrap(true);
    ui->detId->hide();
    connect(ui->boutonModifier, &QPushButton::clicked, this, [this]() { modifierEmploye(m_selectionEmp); });
    connect(ui->boutonSupprimer, &QPushButton::clicked, this, [this]() { supprimerEmploye(m_selectionEmp); });
}

void HackTime::preparerCarteFormulaireEmp()
{
    // Identifiant attribué par la séquence Oracle : pas de champ dans le formulaire
    ui->libelleFId->hide();
    ui->fId->hide();

    const QStringList roles = Employe::listeRoles();
    for (int i = 0; i < roles.size(); ++i)
        ui->fRole->addItem(Employe::libelleRole(roles.at(i)), roles.at(i));
    ui->fNom->setMaxLength(50);
    ui->fPrenom->setMaxLength(50);
    ui->fEmail->setMaxLength(100);

    // Login proposé à partir de l'e-mail tant qu'il n'a pas été saisi à la main
    connect(ui->fEmail, &QLineEdit::textEdited, this, [this](const QString &email) {
        const QString login = ui->fLogin->text();
        if (login.isEmpty() || login == m_loginSuggereEmp) {
            m_loginSuggereEmp = email.section('@', 0, 0).trimmed().toLower().left(30);
            ui->fLogin->setText(m_loginSuggereEmp);
        }
    });

    ui->formErreur->hide();

    connect(ui->boutonEnregistrer, &QPushButton::clicked, this, &HackTime::enregistrerEmploye);
    connect(ui->fEffacer, &QPushButton::clicked, this, &HackTime::effacerFormulaireEmp);
}

// ======================================================================
//  Mise à jour de l'affichage
// ======================================================================
const Employe *HackTime::employeParId(int id) const
{
    for (int i = 0; i < m_employes.size(); ++i) {
        if (m_employes.at(i).getId() == id)
            return &m_employes.at(i);
    }
    return nullptr;
}

QMap<int, int> HackTime::chargeParEmploye() const
{
    QMap<int, int> charges;
    for (int i = 0; i < m_employes.size(); ++i)
        charges[m_employes.at(i).getId()] = Employe::charge(m_employes.at(i).getId(), m_competitionsEmp);
    return charges;
}

// Catégorie du filtre « Charge » : Libre, Normal, Complet, En alerte, Non concerné
QString HackTime::categorieCharge(const Employe &e) const
{
    QString couleur;
    const QString etat = Employe::etat(e, m_competitionsEmp, &couleur);
    if (couleur == "rouge")
        return "En alerte";
    return etat;
}

QList<Employe> HackTime::listeFiltreeEmp() const
{
    const QString role = ui->filtreRole->currentData().toString();
    const QList<Employe> liste = Employe::filtrer(m_employes, ui->recherche->text(), role,
                                                  chargeParEmploye(), m_triEmp, m_croissantEmp);
    if (ui->filtreCharge->currentIndex() <= 0)
        return liste;

    const QString categorie = ui->filtreCharge->currentText();
    QList<Employe> resultat;
    for (int i = 0; i < liste.size(); ++i) {
        if (categorieCharge(liste.at(i)) == categorie)
            resultat << liste.at(i);
    }
    return resultat;
}

QList<int> HackTime::idsEnAlerte() const
{
    QList<int> ids;
    const QList<Alerte> liste = Employe::alertes(m_employes, m_competitionsEmp);
    for (int i = 0; i < liste.size(); ++i)
        ids << liste.at(i).idEmploye;
    return ids;
}

void HackTime::rafraichirToutEmp()
{
    m_employes = Employe::tous();
    m_competitionsEmp = CompetitionGeree::toutes();
    if (!employeParId(m_selectionEmp))
        m_selectionEmp = m_employes.isEmpty() ? 0 : m_employes.first().getId();

    rafraichirIndicateursEmp();
    rafraichirListeEmp();
    rafraichirStatistiquesEmp();
    rafraichirChargeEmp();
    rafraichirPointageEmp();
    rafraichirAffectationEmp();
    rafraichirDetailsEmp();
}

void HackTime::rafraichirIndicateursEmp()
{
    int organisateurs = 0;
    for (int i = 0; i < m_employes.size(); ++i) {
        if (m_employes.at(i).getRole() == "ORGANISATEUR")
            ++organisateurs;
    }
    int actives = 0;
    for (int i = 0; i < m_competitionsEmp.size(); ++i) {
        if (m_competitionsEmp.at(i).estActive())
            ++actives;
    }
    const QList<Alerte> liste = Employe::alertes(m_employes, m_competitionsEmp);
    const int nombre = liste.size();

    ui->kpiTotalEmp->setText(QString::number(m_employes.size()));
    ui->kpiActifs->setText(QString::number(organisateurs));
    ui->kpiDepartements->setText(QString::number(actives));
    ui->kpiSurcharge->setText(QString::number(nombre));
    ui->kpiSurcharge->setStyleSheet(nombre > 0 ? "color:#d33a3a;" : "");

    // Cloche : alertes de charge + notifications non lues
    const int nonLues = Notification::nombreNonLues();
    const int proches = competitionsProchesEmp().size();   // compétitions dans 0 à 2 jours
    const int total = nombre + nonLues + proches;
    ui->cloche->setText(total > 0 ? QString("🔔 %1").arg(total) : QString("🔔"));
    ui->cloche->setStyleSheet(nombre > 0 ? "QToolButton{color:#d33a3a;}"
                                         : (nonLues + proches > 0 ? "QToolButton{color:#1a5ae8;}" : ""));
    ui->cloche->setToolTip(QString("%1 alerte(s), %2 notification(s) non lue(s), %3 compétition(s) à venir")
                               .arg(nombre).arg(nonLues).arg(proches));

    // Le menu de la cloche contient un panneau dessiné (alertes + notifications)
    m_menuAlertesEmp->clear();
    QWidgetAction *panneau = new QWidgetAction(m_menuAlertesEmp);
    panneau->setDefaultWidget(panneauNotificationsEmp(liste, nonLues));
    m_menuAlertesEmp->addAction(panneau);
    ui->onglets->setTabText(2, nombre > 0 ? QString("⏱  Charge de travail (%1)").arg(nombre)
                                        : QString("⏱  Charge de travail"));
}

void HackTime::rafraichirListeEmp()
{
    const QList<Employe> lignes = listeFiltreeEmp();
    const int total = lignes.size();
    const int pages = qMax(1, (total + LIGNES_PAR_PAGE_EMP - 1) / LIGNES_PAR_PAGE_EMP);
    m_pageEmp = qBound(0, m_pageEmp, pages - 1);
    const int debut = m_pageEmp * LIGNES_PAR_PAGE_EMP;
    const int fin = qMin(total, debut + LIGNES_PAR_PAGE_EMP);

    QFont gras = ui->tableEmployes->font();
    gras.setBold(true);

    {
        const QSignalBlocker bloqueur(ui->tableEmployes);
        ui->tableEmployes->clearContents();
        ui->tableEmployes->setRowCount(fin - debut);
        int ligneSelection = -1;

        for (int i = debut; i < fin; ++i) {
            const Employe &e = lignes.at(i);
            const int ligne = i - debut;
            const int id = e.getId();
            const int actives = Employe::charge(id, m_competitionsEmp);
            const int gerees = Employe::nombreGerees(id, m_competitionsEmp);

            // Colonne cachée : garde l'identifiant pour retrouver l'employé sélectionné
            QTableWidgetItem *cle = new QTableWidgetItem;
            cle->setData(Qt::UserRole, id);
            ui->tableEmployes->setItem(ligne, ColEmpId, cle);

            QTableWidgetItem *nom = celluleEmp(e.getNom());
            if (Employe::enAlerte(e, m_competitionsEmp)) {
                nom->setText(e.getNom() + "  ⚠");
                nom->setToolTip("En alerte de charge");
            }
            ui->tableEmployes->setItem(ligne, ColEmpNom, nom);
            ui->tableEmployes->setItem(ligne, ColEmpPrenom, celluleEmp(e.getPrenom()));
            QTableWidgetItem *email = celluleEmp(e.getEmail());
            email->setForeground(QColor("#65708b"));
            ui->tableEmployes->setItem(ligne, ColEmpEmail, email);
            ui->tableEmployes->setItem(ligne, ColEmpRole, new QTableWidgetItem);
            ui->tableEmployes->setCellWidget(ligne, ColEmpRole, dansCelluleEmp(pastilleEmp(e.libelleRole(), couleurRoleEmp(e.getRole()))));
            ui->tableEmployes->setItem(ligne, ColEmpLogin, celluleEmp(e.getLogin()));
            QTableWidgetItem *competitions = celluleEmp(QString("%1 / %2").arg(actives).arg(gerees));
            competitions->setToolTip(QString("%1 compétition(s) active(s) sur %2 gérée(s)").arg(actives).arg(gerees));
            ui->tableEmployes->setItem(ligne, ColEmpCompetitions, competitions);

            QString couleur;
            const QString etat = Employe::etat(e, m_competitionsEmp, &couleur);
            ui->tableEmployes->setItem(ligne, ColEmpCharge, new QTableWidgetItem);
            ui->tableEmployes->setCellWidget(ligne, ColEmpCharge, dansCelluleEmp(pastilleEmp(etat, couleur)));

            // Boutons Modifier / Supprimer (l'action est différée : le tableau
            // ne doit pas être reconstruit pendant le clic sur un de ses boutons)
            QWidget *actions = new QWidget;
            QHBoxLayout *la = new QHBoxLayout(actions);
            la->setContentsMargins(4, 0, 4, 0);
            la->setSpacing(2);
            QToolButton *modifier = boutonIconeEmp("✏️", "Modifier " + e.nomComplet());
            QToolButton *supprimer = boutonIconeEmp("🗑️", "Supprimer " + e.nomComplet());
            la->addWidget(modifier);
            la->addWidget(supprimer);
            la->addStretch();
            ui->tableEmployes->setItem(ligne, ColEmpActions, new QTableWidgetItem);
            ui->tableEmployes->setCellWidget(ligne, ColEmpActions, actions);
            connect(modifier, &QToolButton::clicked, this, [this, id]() {
                QTimer::singleShot(0, this, [this, id]() { modifierEmploye(id); });
            });
            connect(supprimer, &QToolButton::clicked, this, [this, id]() {
                QTimer::singleShot(0, this, [this, id]() { supprimerEmploye(id); });
            });

            if (id == m_selectionEmp)
                ligneSelection = ligne;
        }

        if (ligneSelection >= 0)
            ui->tableEmployes->selectRow(ligneSelection);
        else
            ui->tableEmployes->clearSelection();
    }

    // Indicateur de tri dans l'en-tête
    int colonneTri = 0;
    for (int c = ColEmpCharge; c >= 0; --c) {
        if (TRIS_EMP[c] == m_triEmp)
            colonneTri = c;
    }
    ui->tableEmployes->horizontalHeader()->setSortIndicator(colonneTri, m_croissantEmp ? Qt::AscendingOrder
                                                                         : Qt::DescendingOrder);

    // Pied de liste
    if (total == 0) {
        ui->piedListe->setText(m_employes.isEmpty()
                                 ? "Aucun employé enregistré. Ajoutez le premier avec le formulaire."
                                 : "Aucun employé ne correspond à cette recherche.");
    } else {
        ui->piedListe->setText(QString("Affichage de %1 à %2 sur %3 employé%4")
                                 .arg(debut + 1).arg(fin).arg(total).arg(QString(total > 1 ? "s" : "")));
    }
    ui->pageCourante->setText(QString("%1").arg(m_pageEmp + 1));
    ui->pageCourante->setToolTip(QString("Page %1 sur %2").arg(m_pageEmp + 1).arg(pages));
    ui->pagePrecedente->setEnabled(m_pageEmp > 0);
    ui->pageSuivante->setEnabled(m_pageEmp < pages - 1);
}

void HackTime::rafraichirStatistiquesEmp()
{
    if (!m_statsParChargeEmp) {
        m_statsEmp->setDonnees(Employe::statistiquesParRole(m_employes));
        return;
    }
    QList<QPair<QString, int> > donnees;
    for (int c = 0; c < 5; ++c) {
        const QString categorie = QString::fromUtf8(CATEGORIES_CHARGE_EMP[c]);
        int n = 0;
        for (int i = 0; i < m_employes.size(); ++i) {
            if (categorieCharge(m_employes.at(i)) == categorie)
                ++n;
        }
        if (n > 0)
            donnees << qMakePair(categorie, n);
    }
    m_statsEmp->setDonnees(donnees);
}

void HackTime::rafraichirChargeEmp()
{
    const QList<Alerte> liste = Employe::alertes(m_employes, m_competitionsEmp);
    ui->cadreAlerte->setVisible(!liste.isEmpty());
    ui->cadreOk->setVisible(liste.isEmpty());
    if (!liste.isEmpty()) {
        QString html = QString("<b>%1 alerte%2 de charge</b><ul style=\"margin-top:4px;\">")
                           .arg(liste.size()).arg(QString(liste.size() > 1 ? "s" : ""));
        for (int i = 0; i < liste.size(); ++i)
            html += "<li>" + liste.at(i).message.toHtmlEscaped() + "</li>";
        html += "</ul>";
        ui->texteAlerte->setText(html);
    }

    // Employés les plus chargés en premier
    QList<QPair<int, int> > ordre;
    for (int i = 0; i < m_employes.size(); ++i)
        ordre << qMakePair(Employe::charge(m_employes.at(i).getId(), m_competitionsEmp), i);
    std::sort(ordre.begin(), ordre.end(), chargePlusForteEmp);

    const QMap<int, QDateTime> enService = Pointage::enService();
    ui->tableCharge->clearContents();
    ui->tableCharge->setRowCount(ordre.size());
    QFont gras = ui->tableCharge->font();
    gras.setBold(true);

    for (int ligne = 0; ligne < ordre.size(); ++ligne) {
        const Employe &e = m_employes.at(ordre.at(ligne).second);
        const int actives = ordre.at(ligne).first;

        QTableWidgetItem *nom = celluleEmp(e.nomComplet());
        nom->setFont(gras);
        ui->tableCharge->setItem(ligne, 0, nom);
        QTableWidgetItem *role = celluleEmp(e.libelleRole());
        role->setForeground(QColor("#65708b"));
        ui->tableCharge->setItem(ligne, 1, role);

        QProgressBar *barre = new QProgressBar;
        reglerBarreEmp(barre, actives, Employe::enAlerte(e, m_competitionsEmp));
        QWidget *conteneur = new QWidget;
        QHBoxLayout *lb = new QHBoxLayout(conteneur);
        lb->setContentsMargins(8, 0, 8, 0);
        lb->addWidget(barre);
        ui->tableCharge->setItem(ligne, 2, new QTableWidgetItem);
        ui->tableCharge->setCellWidget(ligne, 2, conteneur);

        QTableWidgetItem *nombre = celluleEmp(texteChargeEmp(actives));
        nombre->setFont(gras);
        ui->tableCharge->setItem(ligne, 3, nombre);

        QString couleur;
        const QString etat = Employe::etat(e, m_competitionsEmp, &couleur);
        ui->tableCharge->setItem(ligne, 4, new QTableWidgetItem);
        ui->tableCharge->setCellWidget(ligne, 4, dansCelluleEmp(pastilleEmp(etat, couleur)));

        const QList<CompetitionGeree> gerees = Employe::activesDe(e.getId(), m_competitionsEmp);
        QStringList resume;
        QStringList detail;
        for (int c = 0; c < gerees.size(); ++c) {
            resume << gerees.at(c).nom;
            detail << QString("%1 (%2)").arg(gerees.at(c).nom, gerees.at(c).periode());
        }
        QTableWidgetItem *competitions = new QTableWidgetItem(resume.isEmpty() ? QString("Aucune") : resume.join(", "));
        competitions->setToolTip(detail.join("\n"));
        if (resume.isEmpty())
            competitions->setForeground(QColor("#65708b"));
        ui->tableCharge->setItem(ligne, 5, competitions);

        // service du jour (pointage par badge)
        const qint64 jour = Pointage::secondesAujourdhui(e.getId());
        const QString total = jour > 0 ? QString("  ·  %1 h %2 aujourd'hui").arg(jour / 3600)
                                             .arg((jour % 3600) / 60, 2, 10, QChar('0'))
                                       : QString();
        ui->tableCharge->setItem(ligne, 6, new QTableWidgetItem);
        if (enService.contains(e.getId())) {
            QLabel *p = pastilleEmp("En service depuis " + enService.value(e.getId()).toString("HH:mm"), "vert");
            p->setToolTip("Début du service : " + enService.value(e.getId()).toString("dd/MM/yyyy HH:mm") + total);
            ui->tableCharge->setCellWidget(ligne, 6, dansCelluleEmp(p));
        } else {
            QTableWidgetItem *hors = celluleEmp("Hors service" + total);
            hors->setForeground(QColor("#65708b"));
            ui->tableCharge->setItem(ligne, 6, hors);
        }
    }
}

void HackTime::rafraichirAffectationEmp()
{
    ui->tableCompetitions->clearContents();
    ui->tableCompetitions->setRowCount(m_competitionsEmp.size());
    QFont gras = ui->tableCompetitions->font();
    gras.setBold(true);

    for (int ligne = 0; ligne < m_competitionsEmp.size(); ++ligne) {
        const CompetitionGeree &c = m_competitionsEmp.at(ligne);
        const int idCompetition = c.id;

        ui->tableCompetitions->setItem(ligne, 0, new QTableWidgetItem);
        QTableWidgetItem *nom = celluleEmp(c.nom);
        nom->setFont(gras);
        nom->setToolTip(c.nom + " - " + c.theme);
        ui->tableCompetitions->setItem(ligne, 1, nom);
        ui->tableCompetitions->setItem(ligne, 2, celluleEmp(c.periode()));
        ui->tableCompetitions->setItem(ligne, 3, new QTableWidgetItem);
        ui->tableCompetitions->setCellWidget(ligne, 3, dansCelluleEmp(pastilleEmp(c.libelleStatut(), couleurStatutEmp(c.statut))));
        ui->tableCompetitions->setItem(ligne, 4, celluleEmp(c.libelleMode()));

        // Responsable : organisateurs et administrateurs d'abord, puis le jury
        QComboBox *choix = new QComboBox;
        choix->addItem("Aucun responsable", 0);
        QList<int> jury;
        for (int i = 0; i < m_employes.size(); ++i) {
            const Employe &e = m_employes.at(i);
            if (!e.peutGerer()) {
                jury << i;
                continue;
            }
            choix->addItem(QString("%1 (%2)").arg(e.nomComplet(), texteChargeEmp(Employe::charge(e.getId(), m_competitionsEmp))),
                           e.getId());
        }
        if (!jury.isEmpty())
            choix->insertSeparator(choix->count());
        for (int i = 0; i < jury.size(); ++i) {
            const Employe &e = m_employes.at(jury.at(i));
            choix->addItem(e.nomComplet() + " - jury", e.getId());
        }
        // GERER : la liste montre le premier responsable, les autres en info-bulle
        const int position = choix->findData(c.responsables.isEmpty() ? 0 : c.responsables.first());
        choix->setCurrentIndex(position);
        if (c.responsables.size() > 1) {
            QStringList noms;
            for (int r = 0; r < c.responsables.size(); ++r) {
                const Employe *resp = employeParId(c.responsables.at(r));
                if (resp)
                    noms << resp->nomComplet();
            }
            choix->setToolTip("Responsables : " + noms.join(", "));
        }
        choix->setEnabled(c.estActive());
        if (!c.estActive())
            choix->setToolTip("Compétition terminée");

        QWidget *conteneur = new QWidget;
        QHBoxLayout *lc = new QHBoxLayout(conteneur);
        lc->setContentsMargins(6, 4, 6, 4);
        lc->addWidget(choix);
        ui->tableCompetitions->setItem(ligne, 5, new QTableWidgetItem);
        ui->tableCompetitions->setCellWidget(ligne, 5, conteneur);
        connect(choix, QOverload<int>::of(&QComboBox::activated), this, [this, choix, idCompetition](int index) {
            const int idEmploye = choix->itemData(index).toInt();
            QTimer::singleShot(0, this, [this, idCompetition, idEmploye]() {
                changerResponsableEmp(idCompetition, idEmploye);
            });
        });
    }

    // Compte rendu de la dernière répartition automatique
    ui->rapportVue->setVisible(m_rapportVisibleEmp);
    if (!m_rapportVisibleEmp)
        return;
    if (m_rapportEmp.isEmpty()) {
        ui->rapportVue->setHtml("Aucun changement : la répartition actuelle est déjà la meilleure.");
        return;
    }
    int reussies = 0;
    QString lignes;
    for (int i = 0; i < m_rapportEmp.size(); ++i) {
        const LigneRapport &r = m_rapportEmp.at(i);
        if (r.deplacee) {
            ++reussies;
            lignes += QString("<li>%1 : %2 → <b>%3</b></li>")
                          .arg(r.competition.nom.toHtmlEscaped(), r.ancien.toHtmlEscaped(), r.nouveau.toHtmlEscaped());
        } else {
            lignes += QString("<li style=\"color:#d33a3a;\">%1 : %2.</li>")
                          .arg(r.competition.nom.toHtmlEscaped(), r.raison.toHtmlEscaped());
        }
    }
    const int echecs = m_rapportEmp.size() - reussies;
    QString titre = QString("<b>%1 compétition%2 confiée%2 à un nouveau responsable")
                        .arg(reussies).arg(QString(reussies > 1 ? "s" : ""));
    if (echecs > 0)
        titre += QString(", %1 sans solution").arg(echecs);
    titre += "</b>";
    ui->rapportVue->setHtml(titre + "<ul style=\"margin-top:4px;\">" + lignes + "</ul>");
}

void HackTime::rafraichirDetailsEmp()
{
    const Employe *e = employeParId(m_selectionEmp);
    ui->detVide->setVisible(e == nullptr);
    ui->detContenu->setVisible(e != nullptr);
    if (!e)
        return;

    const int actives = Employe::charge(e->getId(), m_competitionsEmp);
    QString couleur;
    const QString etat = Employe::etat(*e, m_competitionsEmp, &couleur);

    ui->detAvatar->setText(e->initiales());
    ui->detNom->setText(e->nomComplet());
    ui->detStatut->setText(e->libelleRole());
    ui->detStatut->setStyleSheet(stylePastilleEmp(couleurRoleEmp(e->getRole())));
    ui->detEmail->setText(e->getEmail());
    ui->detRole->setText(e->libelleRole());
    ui->detLogin->setText(e->getLogin());
    ui->detNbCompetitions->setText(QString("%1 compétition(s), dont %2 active(s)")
                                       .arg(Employe::nombreGerees(e->getId(), m_competitionsEmp)).arg(actives));

    const QList<CompetitionGeree> gerees = Employe::activesDe(e->getId(), m_competitionsEmp);
    QStringList noms;
    for (int i = 0; i < gerees.size(); ++i)
        noms << QString("%1 (%2)").arg(gerees.at(i).nom, gerees.at(i).periode());
    ui->detCompetitions->setText(noms.isEmpty() ? QString("Aucune") : noms.join("\n"));

    ui->detCharge->setText(QString("%1 compétitions actives  (%2)").arg(texteChargeEmp(actives), etat));
    ui->detCharge->setStyleSheet(couleur == "rouge" ? "color:#d33a3a;font-weight:bold;" : "");
    reglerBarreEmp(ui->detBarre, actives, Employe::enAlerte(*e, m_competitionsEmp));
}

void HackTime::remplirFormulaireEmp(const Employe *e)
{
    ui->formErreur->hide();
    m_editionEmp = e ? e->getId() : 0;
    m_loginSuggereEmp.clear();
    ui->formTitre->setText(e ? "✏️  Modifier " + e->nomComplet() : QString("＋  Ajouter un employé"));
    ui->fEffacer->setText(e ? "Annuler" : "Effacer");

    ui->fNom->setText(e ? e->getNom() : QString());
    ui->fPrenom->setText(e ? e->getPrenom() : QString());
    ui->fEmail->setText(e ? e->getEmail() : QString());
    ui->fRole->setCurrentIndex(qMax(0, ui->fRole->findData(e ? e->getRole() : QString("ORGANISATEUR"))));
    ui->fLogin->setText(e ? e->getLogin() : QString());
    ui->fMdp->clear();
    ui->fMdp->setPlaceholderText(e ? "Laisser vide pour le garder" : "6 caractères, lettres et chiffres");
}

void HackTime::messageEmp(const QString &contenu, bool erreur)
{
    m_toastEmp->setText(contenu);
    m_toastEmp->setStyleSheet(QString("background:%1;color:white;border-radius:10px;"
                                   "padding:12px 18px;font-weight:bold;")
                               .arg(QString(erreur ? "#b02a2a" : "#0f1a38")));
    m_toastEmp->adjustSize();
    QWidget *centre = ui->pageEmployes;
    m_toastEmp->move((centre->width() - m_toastEmp->width()) / 2, centre->height() - m_toastEmp->height() - 26);
    m_toastEmp->raise();
    m_toastEmp->show();
    m_toastTimerEmp->start(4000);
}

void HackTime::signalerNouvellesAlertesEmp(const QList<int> &avant)
{
    const QList<Alerte> liste = Employe::alertes(m_employes, m_competitionsEmp);
    for (int i = 0; i < liste.size(); ++i) {
        if (!avant.contains(liste.at(i).idEmploye)) {
            messageEmp("Alerte : " + liste.at(i).message, true);
            notificationWindowsEmp("⚠️  HackTime — alerte de charge", liste.at(i).message, true);
            return;
        }
    }
}

// ======================================================================
//  Employés : ajouter, consulter, modifier, supprimer
// ======================================================================
void HackTime::selectionnerEmploye(int id)
{
    m_selectionEmp = id;
    rafraichirDetailsEmp();

    // Surligne la ligne correspondante si elle est sur la page affichée
    const QSignalBlocker bloqueur(ui->tableEmployes);
    for (int ligne = 0; ligne < ui->tableEmployes->rowCount(); ++ligne) {
        QTableWidgetItem *premier = ui->tableEmployes->item(ligne, ColEmpId);
        if (premier && premier->data(Qt::UserRole).toInt() == id) {
            ui->tableEmployes->selectRow(ligne);
            return;
        }
    }
    ui->tableEmployes->clearSelection();
}

void HackTime::modifierEmploye(int id)
{
    const Employe *e = employeParId(id);
    if (!e)
        return;
    selectionnerEmploye(id);
    remplirFormulaireEmp(e);
    ui->fNom->setFocus();
}

void HackTime::effacerFormulaireEmp()
{
    remplirFormulaireEmp(nullptr);
}

void HackTime::enregistrerEmploye()
{
    // Récupération des informations saisies dans le formulaire
    QString nom = ui->fNom->text().trimmed();
    QString prenom = ui->fPrenom->text().trimmed();
    QString email = ui->fEmail->text().trimmed().toLower();
    QString role = ui->fRole->currentData().toString();
    QString login = ui->fLogin->text().trimmed();
    QString mdp = ui->fMdp->text();

    Employe e(m_editionEmp, nom, prenom, email, role, login, mdp);

    // Contrôles de saisie
    static const QRegularExpression formatEmail("^[^\\s@]+@[^\\s@]+\\.[^\\s@]{2,}$");
    static const QRegularExpression formatLogin("^[A-Za-z0-9._-]+$");
    const bool modification = m_editionEmp != 0;
    QString erreur;
    QString erreurMdp;
    QWidget *champ = nullptr;
    if (e.getNom().isEmpty()) {
        erreur = "Saisissez le nom.";
        champ = ui->fNom;
    } else if (e.getPrenom().isEmpty()) {
        erreur = "Saisissez le prénom.";
        champ = ui->fPrenom;
    } else if (e.getEmail().isEmpty()) {
        erreur = "Saisissez l'adresse e-mail.";
        champ = ui->fEmail;
    } else if (!formatEmail.match(e.getEmail()).hasMatch()) {
        erreur = "Adresse e-mail invalide. Exemple : prenom.nom@hacktime.tn";
        champ = ui->fEmail;
    } else if (Employe::emailExiste(e.getEmail(), m_editionEmp)) {
        erreur = "Cette adresse e-mail est déjà utilisée par un autre employé.";
        champ = ui->fEmail;
    } else if (e.getLogin().isEmpty()) {
        erreur = "Saisissez le login.";
        champ = ui->fLogin;
    } else if (!formatLogin.match(e.getLogin()).hasMatch()) {
        erreur = "Le login ne peut contenir que des lettres sans accent, des chiffres, « . », « _ » et « - ».";
        champ = ui->fLogin;
    } else if (Employe::loginExiste(e.getLogin(), m_editionEmp)) {
        erreur = "Ce login est déjà utilisé par un autre employé.";
        champ = ui->fLogin;
    } else if (!modification && mdp.isEmpty()) {
        erreur = "Saisissez le mot de passe.";
        champ = ui->fMdp;
    } else if (!mdp.isEmpty() && !Employe::motDePasseValide(mdp, &erreurMdp)) {
        erreur = erreurMdp;
        champ = ui->fMdp;
    }
    if (!erreur.isEmpty()) {
        ui->formErreur->setText(erreur);
        ui->formErreur->show();
        champ->setFocus();
        return;
    }

    // Vérification de l'adresse e-mail (nouvel employé, ou e-mail modifié) :
    //  1. le domaine doit recevoir des e-mails (DNS MX) ;
    //  2. un code est envoyé à l'adresse et doit être retapé (voir verificationemail.cpp).
    const Employe *ancien = employeParId(m_editionEmp);
    const bool emailNouveau = !modification || !ancien || ancien->getEmail().toLower() != e.getEmail();
    if (emailNouveau) {
        QString erreurEmail;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool domaineValide = Smtp::domaineRecoitEmails(e.getEmail(), &erreurEmail);
        QApplication::restoreOverrideCursor();
        if (!domaineValide) {
            ui->formErreur->setText("Adresse e-mail incorrecte : " + erreurEmail);
            ui->formErreur->show();
            ui->fEmail->setFocus();
            return;
        }
        VerificationEmail verification(e.getEmail(), e.getPrenom(), this);
        if (!verification.envoyerCode(&erreurEmail)) {
            ui->formErreur->setText("Adresse e-mail incorrecte : le code de vérification n'a pas pu être envoyé.\n"
                                    + erreurEmail);
            ui->formErreur->show();
            ui->fEmail->setFocus();
            return;
        }
        if (verification.exec() != QDialog::Accepted) {
            ui->formErreur->setText("Adresse e-mail non vérifiée : l'employé n'a pas été enregistré.");
            ui->formErreur->show();
            ui->fEmail->setFocus();
            return;
        }
    }

    const QList<int> avant = idsEnAlerte();
    QString erreurSql;
    const bool ok = modification ? e.modifier(&erreurSql) : e.ajouter(&erreurSql);
    if (!ok) {
        messageEmp("Enregistrement impossible : " + erreurSql, true);
        return;
    }

    const QString nomComplet = e.nomComplet();
    notifierEmp(modification ? "MODIFICATION" : "AJOUT",
                QString("Employé %1 : %2 (%3)").arg(modification ? "modifié" : "ajouté", nomComplet, e.libelleRole()));
    m_selectionEmp = e.getId();
    m_editionEmp = 0;
    rafraichirToutEmp();
    remplirFormulaireEmp(nullptr);

    // Affiche la page de la liste où se trouve l'employé enregistré
    const QList<Employe> lignes = listeFiltreeEmp();
    for (int i = 0; i < lignes.size(); ++i) {
        if (lignes.at(i).getId() == m_selectionEmp) {
            m_pageEmp = i / LIGNES_PAR_PAGE_EMP;
            rafraichirListeEmp();
            break;
        }
    }

    messageEmp(modification ? nomComplet + " a été enregistré."
                         : nomComplet + " a été ajouté.");
    signalerNouvellesAlertesEmp(avant);
}

void HackTime::supprimerEmploye(int id)
{
    const Employe *e = employeParId(id);
    if (!e)
        return;
    const QString nomComplet = e->nomComplet();

    // ses lignes dans GERER sont supprimées avec lui (ON DELETE CASCADE)
    const int gerees = Employe::nombreGerees(id, m_competitionsEmp);
    QString detail = "La fiche de cet employé sera supprimée définitivement de la base.";
    if (gerees > 0)
        detail += QString("\nIl ne gérera plus ses %1 compétition(s).").arg(gerees);

    QMessageBox boite(this);
    boite.setWindowTitle("Supprimer un employé");
    boite.setIcon(QMessageBox::Warning);
    boite.setText("Supprimer " + nomComplet + " ?");
    boite.setInformativeText(detail);
    QPushButton *annuler = boite.addButton("Annuler", QMessageBox::RejectRole);
    QPushButton *confirmer = boite.addButton("Supprimer", QMessageBox::DestructiveRole);
    boite.setDefaultButton(annuler);
    boite.exec();
    if (boite.clickedButton() != confirmer)
        return;

    bool test = Etmp.supprimer(id);
    if (!test) {
        messageEmp("La suppression a échoué. Réessayez.", true);
        return;
    }
    notifierEmp("SUPPRESSION", "Employé supprimé : " + nomComplet);
    const bool etaitEnEdition = (m_editionEmp == id);
    if (etaitEnEdition)
        m_editionEmp = 0;
    rafraichirToutEmp();
    if (etaitEnEdition)
        remplirFormulaireEmp(nullptr);
    messageEmp(nomComplet + " a été supprimé.");
}

// ======================================================================
//  Liste : pagination, tri, export
// ======================================================================
void HackTime::changerPageEmp(int decalage)
{
    m_pageEmp += decalage;
    rafraichirListeEmp();
}

void HackTime::trierParColonneEmp(int colonne)
{
    if (colonne < 0 || colonne > ColEmpCharge) {
        rafraichirListeEmp();   // colonne « Actions » : on remet simplement l'indicateur en place
        return;
    }
    if (m_triEmp == TRIS_EMP[colonne]) {
        m_croissantEmp = !m_croissantEmp;
    } else {
        m_triEmp = TRIS_EMP[colonne];
        m_croissantEmp = m_triEmp != Employe::ParCompetitions;
    }
    {
        const QSignalBlocker bloqueur(ui->triCombo);
        const int index = ui->triCombo->findData(int(m_triEmp));
        if (index >= 0)
            ui->triCombo->setCurrentIndex(index);
    }
    rafraichirListeEmp();
}

// Filtres de la liste, rappelés en tête des exports
QString HackTime::descriptionFiltresEmp() const
{
    QStringList filtres;
    if (!ui->recherche->text().trimmed().isEmpty())
        filtres << "recherche « " + ui->recherche->text().trimmed() + " »";
    if (ui->filtreRole->currentIndex() > 0)
        filtres << "rôle " + ui->filtreRole->currentText();
    if (ui->filtreCharge->currentIndex() > 0)
        filtres << "charge " + ui->filtreCharge->currentText();
    const QString tri = "tri par " + ui->triCombo->currentText().toLower();
    return filtres.isEmpty() ? "aucun (tous les employés), " + tri : filtres.join(", ") + ", " + tri;
}

// Export PDF : contrat de travail de l'employé sélectionné, avec uniquement ses données (voir rapportemploye.cpp)
void HackTime::exporterPdfEmp()
{
    const Employe *e = employeParId(m_selectionEmp);
    if (!e) {
        messageEmp("Sélectionnez un employé dans la liste pour éditer son contrat PDF.", true);
        return;
    }
    const QString nomFichier = "contrat-" + Employe::sansAccents(e->nomComplet()).replace(' ', '-') + ".pdf";
    QString chemin = QFileDialog::getSaveFileName(this, "Contrat de travail de " + e->nomComplet(), nomFichier,
                                                  "Document PDF (*.pdf)");
    if (chemin.isEmpty())
        return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive))
        chemin += ".pdf";

    // l'employeur est représenté par le compte connecté : « Prénom Nom (login) »
    QString representant = auteurEmp();
    for (int i = 0; i < m_employes.size(); ++i) {
        if (m_employes.at(i).getLogin().compare(representant, Qt::CaseInsensitive) == 0)
            representant = m_employes.at(i).nomComplet() + " (" + m_employes.at(i).getLogin() + ")";
    }

    RapportEmploye rapport(QList<Employe>() << *e, m_employes, m_competitionsEmp, representant, QString());
    if (rapport.exporterFichePdf(*e, chemin))
        messageEmp("Contrat de travail de " + e->nomComplet() + " exporté : " + chemin);
    else
        messageEmp("L'export PDF a échoué. Vérifiez que le dossier est accessible.", true);
}

// Export Excel : classeur .xlsx à 3 feuilles (Employés, Statistiques, Compétitions)
void HackTime::exporterExcelEmp()
{
    const QList<Employe> lignes = listeFiltreeEmp();
    if (lignes.isEmpty()) {
        messageEmp("Aucun employé à exporter avec ces filtres.", true);
        return;
    }
    QString chemin = QFileDialog::getSaveFileName(this, "Exporter vers Excel",
                                                  "employes-hacktime.xlsx", "Classeur Excel (*.xlsx)");
    if (chemin.isEmpty())
        return;
    if (!chemin.endsWith(".xlsx", Qt::CaseInsensitive))
        chemin += ".xlsx";

    RapportEmploye rapport(lignes, m_employes, m_competitionsEmp, auteurEmp(), descriptionFiltresEmp());
    QString erreur;
    if (rapport.exporterExcel(chemin, &erreur))
        messageEmp("Classeur Excel exporté (3 feuilles) : " + chemin);
    else
        messageEmp(erreur, true);
}

// ======================================================================
//  Charge et répartition des compétitions
// ======================================================================
void HackTime::afficherRapportEmp(const QList<LigneRapport> &rapport)
{
    m_rapportEmp = rapport;
    m_rapportVisibleEmp = true;
    int deplacees = 0;
    for (int i = 0; i < rapport.size(); ++i) {
        if (rapport.at(i).deplacee)
            ++deplacees;
    }
    if (deplacees > 0)
        notifierEmp("AFFECTATION", QString("Répartition automatique : %1 compétition(s) confiée(s) à un nouveau responsable")
                                       .arg(deplacees));
    rafraichirToutEmp();
    ui->onglets->setCurrentIndex(3);

    int echecs = 0;
    for (int i = 0; i < rapport.size(); ++i) {
        if (!rapport.at(i).deplacee)
            ++echecs;
    }
    if (echecs > 0)
        messageEmp(QString("%1 compétition(s) sans responsable disponible : ajoutez un organisateur.").arg(echecs), true);
    else if (rapport.isEmpty())
        messageEmp("Aucun changement nécessaire.");
    else
        messageEmp(QString("%1 compétition(s) confiée(s) à un nouveau responsable.").arg(rapport.size()));
}

void HackTime::corrigerAlertesEmp()
{
    afficherRapportEmp(Employe::corrigerAlertes());
}

void HackTime::toutRepartirEmp()
{
    afficherRapportEmp(Employe::toutRepartir());
}

void HackTime::changerResponsableEmp(int idCompetition, int idEmploye)
{
    const QList<int> avant = idsEnAlerte();
    if (!CompetitionGeree::changerResponsable(idCompetition, idEmploye)) {
        messageEmp("Le responsable n'a pas pu être enregistré. Réessayez.", true);
        return;
    }
    QString nomCompetition;
    for (int i = 0; i < m_competitionsEmp.size(); ++i) {
        if (m_competitionsEmp.at(i).id == idCompetition)
            nomCompetition = m_competitionsEmp.at(i).nom;
    }
    const Employe *responsable = employeParId(idEmploye);
    notifierEmp("AFFECTATION", responsable
                    ? QString("« %1 » confiée à %2").arg(nomCompetition, responsable->nomComplet())
                    : QString("« %1 » n'a plus de responsable").arg(nomCompetition));
    m_rapportVisibleEmp = false;
    rafraichirToutEmp();
    signalerNouvellesAlertesEmp(avant);
}

// Après « Enregistrer » dans la page Compétitions : chaque nouvelle compétition
// (ID plus grand que le dernier connu) reçoit le responsable le moins chargé.
void HackTime::affecterNouvellesCompetitionsEmp()
{
    const QList<int> avant = idsEnAlerte();
    bool nouvelle = false;
    for (const CompetitionGeree &c : CompetitionGeree::toutes()) {
        if (c.id <= m_dernierIdCompEmp)
            continue;
        m_dernierIdCompEmp = c.id;
        nouvelle = true;
        const LigneRapport ligne = Employe::affecterNouvelle(c.id);
        if (ligne.deplacee && !ligne.nouveau.isEmpty())
            notifierEmp("AFFECTATION", QString("Nouvelle compétition « %1 » confiée à %2")
                                           .arg(c.nom, ligne.nouveau));
        else
            notifierEmp("AFFECTATION", QString("Nouvelle compétition « %1 » : %2")
                                           .arg(c.nom, ligne.raison));
    }
    if (!nouvelle)
        return;
    m_rapportVisibleEmp = false;
    rafraichirToutEmp();
    signalerNouvellesAlertesEmp(avant);
}

// =====================================================================
//  SCÉNARIO ARDUINO DU MODULE EMPLOYÉS : pointeuse à badge RFID
//  Arduino Uno + lecteur RC522, sur la MÊME carte que la borne LCD du module
//  Compétitions (arduino/borne_competitions/borne_competitions.ino) : on utilise
//  la même liaison série (arduinoComp) ; la borne n'y lit rien, seul ce module lit.
//  Arduino -> Qt : "BADGE:0A 1B 2C 3D" (un badge passé sur le lecteur)
//  1er passage : début du service (INSERT dans POINTAGE)
//  2e passage  : fin du service   (UPDATE de FIN)
//  Qt -> Arduino : "B|ligne1|ligne2" : message du badge affiché 4 s sur l'écran LCD
//                  (ex. "B|DEBUT 08:12|YOSR YOSR"), puis la borne reprend son affichage
// =====================================================================
void HackTime::preparerPointageEmp()
{
    QFrame *carte = new QFrame(ui->ongletCharge);
    carte->setProperty("carte", true);
    QVBoxLayout *l = new QVBoxLayout(carte);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(10);

    QHBoxLayout *entete = new QHBoxLayout;
    QLabel *titre = new QLabel("💳  Pointage par badge (Arduino + RFID)");
    titre->setProperty("texte", "h2");
    entete->addWidget(titre);
    entete->addStretch();
    m_etatPointeuseEmp = new QLabel;
    entete->addWidget(m_etatPointeuseEmp);
    l->addLayout(entete);

    // boutons sur leur propre ligne : l'onglet ne s'élargit pas au-delà de la fenêtre
    QHBoxLayout *actions = new QHBoxLayout;
    m_boutonPointeuseEmp = new QPushButton("🔌  Connecter la pointeuse");
    m_boutonPointeuseEmp->setProperty("variante", "contour");
    m_boutonPointeuseEmp->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_boutonPointeuseEmp);
    QLabel *libelleChoix = new QLabel("Employé :");
    actions->addWidget(libelleChoix);
    m_choixBadgeEmp = new QComboBox;
    m_choixBadgeEmp->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_choixBadgeEmp->setMinimumWidth(220);
    m_choixBadgeEmp->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_choixBadgeEmp, 1);
    m_boutonAssocierEmp = new QPushButton("🔗  Associer le prochain badge");
    m_boutonAssocierEmp->setProperty("variante", "primaire");
    m_boutonAssocierEmp->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_boutonAssocierEmp);
    m_boutonRetirerBadgeEmp = new QPushButton("Retirer le badge");
    m_boutonRetirerBadgeEmp->setProperty("variante", "danger");
    m_boutonRetirerBadgeEmp->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_boutonRetirerBadgeEmp);
    l->addLayout(actions);

    QLabel *aide = new QLabel("Choisissez l'employé, cliquez sur « Associer le prochain badge » puis passez le badge : "
                              "il lui est attribué (chaque employé a son propre badge). Ensuite, le 1er passage "
                              "commence son service et le 2e le termine.");
    aide->setProperty("texte", "discret");
    aide->setWordWrap(true);
    l->addWidget(aide);

    m_dernierPassageEmp = new QLabel("Dernier passage : aucun");
    m_dernierPassageEmp->setStyleSheet("background:#f3f6fc;border:1px solid #e1e7f2;border-radius:9px;padding:8px 12px;");
    m_dernierPassageEmp->setWordWrap(true);
    l->addWidget(m_dernierPassageEmp);

    m_tablePointageEmp = new QTableWidget(0, 6);
    m_tablePointageEmp->setHorizontalHeaderLabels(QStringList() << "Employé" << "Badge" << "Début du service"
                                                  << "Fin du service" << "Durée" << "État");
    m_tablePointageEmp->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tablePointageEmp->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tablePointageEmp->verticalHeader()->setVisible(false);
    m_tablePointageEmp->verticalHeader()->setDefaultSectionSize(40);
    m_tablePointageEmp->setShowGrid(false);
    m_tablePointageEmp->setMinimumHeight(240);
    QHeaderView *enTete = m_tablePointageEmp->horizontalHeader();
    enTete->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    enTete->setSectionResizeMode(QHeaderView::Stretch);
    enTete->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    enTete->setSectionResizeMode(5, QHeaderView::Fixed);
    enTete->resizeSection(5, 150);
    l->addWidget(m_tablePointageEmp);

    ui->dispositionCharge->addWidget(carte, 1);

    connect(m_boutonPointeuseEmp, &QPushButton::clicked, this, [this]() { connecterPointeuseEmp(false); });
    connect(m_boutonAssocierEmp, &QPushButton::clicked, this, &HackTime::armerAssociationBadgeEmp);
    connect(m_boutonRetirerBadgeEmp, &QPushButton::clicked, this, &HackTime::retirerBadgeEmp);
    // autre employé choisi pendant l'attente du badge : c'est lui qui le recevra
    connect(m_choixBadgeEmp, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        if (m_associationEmp != 0)
            m_associationEmp = m_choixBadgeEmp->currentData().toInt();
        rafraichirPointageEmp();
    });
    connect(arduinoComp.getserial(), &QSerialPort::readyRead, this, &HackTime::lirePointeuseEmp);

    // toutes les 5 s : carte rebranchée ? durées des services en cours mises à jour
    m_timerPointeuseEmp = new QTimer(this);
    connect(m_timerPointeuseEmp, &QTimer::timeout, this, [this]() {
        if (!arduinoComp.estConnecte())
            connecterPointeuseEmp(true);
        if (ui->stackedHackTime->currentWidget() == ui->pageEmployes)
            rafraichirPointageEmp();
    });
    m_timerPointeuseEmp->start(5000);

    // les badges sont enregistrés dans Oracle (EMPLOYE.BADGE) : ceux associés lors d'un
    // lancement précédent fonctionnent tout de suite, sans les associer à nouveau
    QString erreurSchema;
    if (!Pointage::assurerSchema(&erreurSchema)) {
        m_dernierPassageEmp->setText("⚠️  Badges : base non prête (" + erreurSchema.toHtmlEscaped()
                                     + "). Exécutez tout_relier_oracle.sql.");
    } else {
        const int n = Pointage::nombreBadges();
        m_dernierPassageEmp->setText(n == 0
            ? QString("Aucun badge enregistré dans la base : associez un badge à un employé.")
            : QString("💾  %1 badge%2 enregistré%2 dans la base Oracle : passez-le%3 sur le lecteur pour pointer.")
                  .arg(n).arg(n > 1 ? "s" : "").arg(n > 1 ? "s" : ""));
    }
}

// Ouvre la liaison série commune (borne LCD + lecteur de badge) si le module
// Compétitions ne l'a pas déjà ouverte, puis affiche son état.
void HackTime::connecterPointeuseEmp(bool silencieux)
{
    if (!arduinoComp.estConnecte()) {
        const int r = arduinoComp.connect_arduino();
        if (r == 0) {
            m_tamponPointeuseEmp.clear();
            if (!silencieux || ui->stackedHackTime->currentWidget() == ui->pageEmployes)
                messageEmp("Pointeuse connectée sur " + arduinoComp.getarduino_port_name());
        } else if (!silencieux) {
#ifdef SANS_SERIALPORT
            messageEmp("Module Qt Serial Port absent : installez-le avec Qt Maintenance Tool.", true);
#else
            messageEmp(r == -1 ? "Aucune carte Arduino branchée (vérifiez le câble USB)."
                               : "Port de l'Arduino occupé : fermez le moniteur série de l'Arduino IDE.", true);
#endif
        }
    }
    // une fois par connexion (la borne a pu ouvrir le port avant ce module) : état du
    // lecteur RC522, la réponse RC522_OK / ERREUR_RC522 est affichée par lirePointeuseEmp
    if (!arduinoComp.estConnecte()) {
        m_etatLecteurDemandeEmp = false;
    } else if (!m_etatLecteurDemandeEmp) {
        m_etatLecteurDemandeEmp = true;
        arduinoComp.write_to_arduino("?\n");
    }
    if (!m_etatPointeuseEmp)
        return;
    const bool ok = arduinoComp.estConnecte();
    m_etatPointeuseEmp->setText(ok ? "Connectée (" + arduinoComp.getarduino_port_name() + ")" : "Non connectée");
    m_etatPointeuseEmp->setStyleSheet(stylePastilleEmp(ok ? "vert" : "gris"));
    m_boutonPointeuseEmp->setVisible(!ok);
}

// message affiché 4 s sur l'écran LCD de la borne (sans accents, comme la borne)
static QByteArray messageLcdEmp(const QString &ligne1, const QString &ligne2)
{
    return QString("B|%1|%2\n").arg(texteLcd(ligne1), texteLcd(ligne2)).toLatin1();
}

void HackTime::lirePointeuseEmp()
{
    m_tamponPointeuseEmp += arduinoComp.read_from_arduino();
    int fin;
    while ((fin = m_tamponPointeuseEmp.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tamponPointeuseEmp.left(fin)).trimmed();
        m_tamponPointeuseEmp.remove(0, fin + 1);
        qDebug().noquote() << "Pointeuse (Arduino) :" << ligne;
        if (ligne.startsWith("BADGE:"))
            traiterBadgeEmp(ligne.mid(6));
        else if (ligne == "ERREUR_RC522")
            messageEmp("Lecteur RC522 non détecté : vérifiez les câbles (3.3V, GND, SDA = broche 2, RST = broche 3).", true);
        else if (ligne == "RC522_OK")
            messageEmp("Lecteur de badge RC522 détecté : vous pouvez passer les badges.");
    }
}

void HackTime::armerAssociationBadgeEmp()
{
    if (m_associationEmp != 0) {                 // second clic : annulation
        m_associationEmp = 0;
        rafraichirPointageEmp();
        return;
    }
    const Employe *e = employeParId(m_choixBadgeEmp->currentData().toInt());
    if (!e) {
        messageEmp("Choisissez d'abord l'employé qui recevra le badge.", true);
        return;
    }
    if (!arduinoComp.estConnecte())
        connecterPointeuseEmp(false);
    m_associationEmp = e->getId();
    rafraichirPointageEmp();
    messageEmp("Passez le badge sur le lecteur pour l'associer à " + e->nomComplet() + ".");
}

void HackTime::retirerBadgeEmp()
{
    const Employe *e = employeParId(m_choixBadgeEmp->currentData().toInt());
    if (!e)
        return;
    const QString badge = Pointage::badgeDe(e->getId());
    if (badge.isEmpty()) {
        messageEmp(e->nomComplet() + " n'a pas de badge.", true);
        return;
    }
    if (QMessageBox::question(this, "Retirer le badge",
                              QString("Retirer le badge %1 à %2 ?\nSon service en cours est terminé maintenant ; ses pointages sont conservés.")
                                  .arg(badge, e->nomComplet())) != QMessageBox::Yes)
        return;
    QString erreur;
    if (Pointage::retirerBadge(e->getId(), &erreur))
        notifierEmp("POINTAGE", QString("Badge %1 retiré à %2").arg(badge, e->nomComplet()));
    else
        messageEmp("Le badge n'a pas pu être retiré dans la base : " + erreur, true);
    rafraichirPointageEmp();
}

void HackTime::traiterBadgeEmp(const QString &badge)
{
    const QString uid = Pointage::normaliser(badge);
    if (uid.isEmpty())
        return;
    const QString heure = QDateTime::currentDateTime().toString("HH:mm:ss");

    // 1) association du badge à l'employé choisi
    if (m_associationEmp != 0) {
        const Employe *e = employeParId(m_associationEmp);
        const QString nom = e ? e->nomComplet() : Employe::codeDepuisId(m_associationEmp);
        QString erreur;
        const bool ok = Pointage::associer(m_associationEmp, uid, &erreur);
        m_associationEmp = 0;
        arduinoComp.write_to_arduino(ok ? messageLcdEmp("BADGE ENREGISTRE", nom)
                                        : messageLcdEmp("ERREUR", "BADGE NON ENREGISTRE"));
        if (ok) {
            m_dernierPassageEmp->setText(QString("💾  <b>%1</b> — badge <b>%2</b> enregistré dans la base pour <b>%3</b> "
                                                 "(valable aussi aux prochains lancements)")
                                             .arg(heure, uid, nom.toHtmlEscaped()));
            notifierEmp("POINTAGE", QString("Badge %1 associé à %2").arg(uid, nom));
        } else {
            messageEmp("Le badge n'a pas pu être enregistré dans la base : " + erreur, true);
        }
        rafraichirToutEmp();
        return;
    }

    // 2) pointage : début ou fin du service
    const Pointage::Resultat r = Pointage::scanner(uid);
    if (!r.ok) {
        arduinoComp.write_to_arduino(messageLcdEmp("BADGE INCONNU", uid));
        m_dernierPassageEmp->setText(QString("⛔  <b>%1</b> — badge <b>%2</b> inconnu : sélectionnez un employé "
                                             "puis « Associer le badge ».").arg(heure, uid));
        notificationWindowsEmp("💳  Badge inconnu", "Badge " + uid + " : " + r.erreur, true);
        rafraichirPointageEmp();
        return;
    }
    arduinoComp.write_to_arduino(r.debutService
                                     ? messageLcdEmp("DEBUT " + r.debut.toString("HH:mm"), r.employe)
                                     : messageLcdEmp("FIN " + r.fin.toString("HH:mm"), r.employe));
    QString message;
    if (r.debutService) {
        message = QString("%1 a commencé son service à %2").arg(r.employe, r.debut.toString("HH:mm"));
    } else {
        Pointage p;
        p.debut = r.debut;
        p.fin = r.fin;
        message = QString("%1 a terminé son service à %2 (durée %3)")
                      .arg(r.employe, r.fin.toString("HH:mm"), p.duree());
    }
    m_dernierPassageEmp->setText(QString("%1  <b>%2</b> — %3")
                                     .arg(r.debutService ? "🟢" : "🔴", heure, message.toHtmlEscaped()));
    notifierEmp("POINTAGE", message);
    rafraichirToutEmp();
}

void HackTime::rafraichirPointageEmp()
{
    if (!m_tablePointageEmp)
        return;
    connecterPointeuseEmp(true);

    // liste des employés avec leur badge (pas reconstruite pendant que la liste est ouverte)
    if (!m_choixBadgeEmp->view()->isVisible()) {
        const QMap<int, QString> badges = Pointage::badges();
        QStringList textes;
        QList<int> ids;
        for (const Employe &e : m_employes) {
            ids << e.getId();
            textes << e.nomComplet() + (badges.contains(e.getId()) ? "   —   💳 " + badges.value(e.getId())
                                                                  : QString("   —   sans badge"));
        }
        bool identique = m_choixBadgeEmp->count() == textes.size();
        for (int i = 0; identique && i < textes.size(); ++i)
            identique = m_choixBadgeEmp->itemText(i) == textes.at(i) && m_choixBadgeEmp->itemData(i).toInt() == ids.at(i);
        if (!identique) {
            const int choisi = m_choixBadgeEmp->count() ? m_choixBadgeEmp->currentData().toInt() : m_selectionEmp;
            m_choixBadgeEmp->clear();
            for (int i = 0; i < textes.size(); ++i)
                m_choixBadgeEmp->addItem(textes.at(i), ids.at(i));
            const int index = m_choixBadgeEmp->findData(choisi);
            m_choixBadgeEmp->setCurrentIndex(index >= 0 ? index : 0);
        }
    }

    // bouton d'association : rappelle l'employé qui attend son badge
    if (m_associationEmp != 0) {
        const Employe *e = employeParId(m_associationEmp);
        m_boutonAssocierEmp->setText("⏳  Passez le badge pour " + (e ? e->nomComplet() : QString()) + "  (annuler)");
    } else {
        m_boutonAssocierEmp->setText("🔗  Associer le prochain badge");
    }
    m_boutonRetirerBadgeEmp->setEnabled(m_associationEmp == 0);

    const QList<Pointage> liste = Pointage::derniers(50);
    m_tablePointageEmp->clearContents();
    m_tablePointageEmp->setRowCount(liste.size());
    QFont gras = m_tablePointageEmp->font();
    gras.setBold(true);
    for (int i = 0; i < liste.size(); ++i) {
        const Pointage &p = liste.at(i);
        QTableWidgetItem *nom = celluleEmp(p.employe);
        nom->setFont(gras);
        m_tablePointageEmp->setItem(i, 0, nom);
        m_tablePointageEmp->setItem(i, 1, celluleEmp(p.badge.isEmpty() ? QString("—") : p.badge));
        m_tablePointageEmp->setItem(i, 2, celluleEmp(p.debut.toString("dd/MM/yyyy  HH:mm:ss")));
        m_tablePointageEmp->setItem(i, 3, celluleEmp(p.enCours() ? QString("—") : p.fin.toString("dd/MM/yyyy  HH:mm:ss")));
        m_tablePointageEmp->setItem(i, 4, celluleEmp(p.duree()));
        m_tablePointageEmp->setItem(i, 5, new QTableWidgetItem);
        m_tablePointageEmp->setCellWidget(i, 5, dansCelluleEmp(pastilleEmp(p.enCours() ? "En service" : "Terminé",
                                                                           p.enCours() ? "vert" : "gris")));
    }
}

void HackTime::ajouterEmployesDemo()
{
    QMessageBox boite(this);
    boite.setWindowTitle("Employés de démonstration");
    boite.setIcon(QMessageBox::Question);
    boite.setText("Ajouter des employés de démonstration ?");
    boite.setInformativeText("4 organisateurs et 2 membres du jury sont ajoutés à la table EMPLOYE "
                             "(mot de passe « hacktime26 »). Rien n'est supprimé ni modifié.");
    QPushButton *annuler = boite.addButton("Annuler", QMessageBox::RejectRole);
    QPushButton *confirmer = boite.addButton("Ajouter", QMessageBox::AcceptRole);
    boite.setDefaultButton(confirmer);
    boite.exec();
    if (boite.clickedButton() == annuler)
        return;

    const int ajoutes = Employe::ajouterDemo();
    if (ajoutes < 0) {
        messageEmp("L'ajout des employés de démonstration a échoué.", true);
        return;
    }
    if (ajoutes > 0)
        notifierEmp("AJOUT", QString("%1 employé(s) de démonstration ajouté(s)").arg(ajoutes));
    rafraichirToutEmp();
    messageEmp(ajoutes == 0 ? QString("Les employés de démonstration sont déjà dans la base.")
                         : QString("%1 employé(s) de démonstration ajouté(s).").arg(ajoutes));
}

// ======================================================================
//  Notifications (table NOTIFICATION) et mot de passe oublié
// ======================================================================

// « aujourd'hui », « demain », « dans 2 jours »
static QString texteJoursEmp(int jours)
{
    if (jours == 0)
        return "aujourd'hui";
    if (jours == 1)
        return "demain";
    return QString("dans %1 jours").arg(jours);
}

// Couleurs d'une notification selon son action (fond de la pastille, couleur de l'icône)
static void couleursActionEmp(const QString &action, QString *fond, QString *encre)
{
    if (action == "AJOUT") {
        *fond = "#dcf5e5"; *encre = "#1c9552";
    } else if (action == "SUPPRESSION") {
        *fond = "#fde5e5"; *encre = "#d33a3a";
    } else if (action == "AFFECTATION") {
        *fond = "#efe7ff"; *encre = "#7a4be0";
    } else if (action == "MOT_DE_PASSE") {
        *fond = "#fff0dc"; *encre = "#a85f00";
    } else {
        *fond = "#e2ebff"; *encre = "#1a5ae8";
    }
}

// Clic sur un cadre du panneau de la cloche. L'action est différée (singleShot) :
// elle recharge la cloche, ce qui détruit le panneau, donc pas pendant son propre clic.
class ClicEmp : public QObject
{
public:
    ClicEmp(QWidget *cible, std::function<void()> action)
        : QObject(cible), action(action)
    {
        cible->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *evenement) override
    {
        if (evenement->type() == QEvent::MouseButtonRelease) {
            QTimer::singleShot(0, action);
            return true;
        }
        return false;
    }

private:
    std::function<void()> action;
};

static QString libelleActionEmp(const QString &action)
{
    if (action == "AJOUT")
        return "Ajout";
    if (action == "SUPPRESSION")
        return "Suppression";
    if (action == "AFFECTATION")
        return "Affectation";
    if (action == "MOT_DE_PASSE")
        return "Sécurité";
    return "Modification";
}

// Une carte du panneau : pastille + texte + étiquette d'action et date (+ point bleu si non lue)
static QFrame *ligneNotificationEmp(const QString &icone, const QString &fond, const QString &encre,
                                    const QString &etiquette, const QString &texte, const QString &detail,
                                    bool nonLue, bool alerte)
{
    QFrame *ligne = new QFrame;
    ligne->setObjectName("ligneNotif");
    ligne->setAttribute(Qt::WA_Hover);
    ligne->setCursor(Qt::PointingHandCursor);
    ligne->setProperty("etat", alerte ? "alerte" : (nonLue ? "nonlue" : "lue"));
    QHBoxLayout *l = new QHBoxLayout(ligne);
    l->setContentsMargins(12, 11, 14, 11);
    l->setSpacing(12);

    QLabel *pastille = new QLabel(icone);
    pastille->setFixedSize(40, 40);
    pastille->setAlignment(Qt::AlignCenter);
    pastille->setStyleSheet(QString("background:%1;border-radius:20px;font-size:17px;").arg(fond));
    l->addWidget(pastille, 0, Qt::AlignTop);

    // hauteur calculée avec la vraie police : le texte peut tenir sur plusieurs lignes
    const int largeurTexte = 312;
    QFont policeMessage = QApplication::font();
    policeMessage.setPointSizeF(9.5);
    policeMessage.setBold(nonLue || alerte);
    const int hauteurMessage = QFontMetrics(policeMessage)
                                   .boundingRect(QRect(0, 0, largeurTexte, 10000), Qt::TextWordWrap, texte)
                                   .height() + 2;

    QVBoxLayout *textes = new QVBoxLayout;
    textes->setSpacing(5);
    QLabel *message = new QLabel(texte);
    message->setWordWrap(true);
    message->setFont(policeMessage);
    message->setFixedSize(largeurTexte, hauteurMessage);
    message->setStyleSheet(QString("color:%1;").arg(alerte ? "#b02a2a" : (nonLue ? "#0f1a38" : "#3d4a66")));
    textes->addWidget(message);

    QHBoxLayout *infos = new QHBoxLayout;
    infos->setSpacing(8);
    QLabel *tag = new QLabel(etiquette);
    tag->setStyleSheet(QString("background:%1;color:%2;border-radius:7px;padding:1px 8px;"
                               "font-size:7.5pt;font-weight:bold;").arg(fond, encre));
    infos->addWidget(tag);
    QLabel *quand = new QLabel(detail);
    quand->setStyleSheet("color:#8a94a8;font-size:8pt;");
    infos->addWidget(quand);
    infos->addStretch();
    textes->addLayout(infos);
    l->addLayout(textes, 1);

    QLabel *point = new QLabel;
    point->setFixedSize(10, 10);
    point->setStyleSheet(nonLue ? "background:#1a5ae8;border-radius:5px;" : "background:transparent;");
    l->addWidget(point, 0, Qt::AlignVCenter);

    const QList<QLabel *> etiquettes = ligne->findChildren<QLabel *>();
    for (int i = 0; i < etiquettes.size(); ++i)
        etiquettes.at(i)->setAttribute(Qt::WA_TransparentForMouseEvents);
    ligne->setMinimumHeight(qMax(40, hauteurMessage + 5 + 18) + 22);
    return ligne;
}

// Contenu de la cloche : en-tête, alertes de charge, 8 dernières notifications, historique
QWidget *HackTime::panneauNotificationsEmp(const QList<Alerte> &alertes, int nonLues)
{
    QFrame *panneau = new QFrame;
    panneau->setObjectName("panneauNotif");
    panneau->setFixedWidth(470);
    panneau->setStyleSheet(
        "QFrame#panneauNotif { background: white; }"
        "QLabel { background: transparent; }"
        "QLabel#titreNotif { color: #0f1a38; font-size: 13.5pt; font-weight: bold; }"
        "QLabel#sousTitreNotif { color: #8a94a8; font-size: 8.5pt; }"
        "QLabel#badgeNotif { background: #1a5ae8; color: white; border-radius: 10px; padding: 3px 10px;"
        "                    font-size: 8pt; font-weight: bold; }"
        "QLabel#sectionNotif { color: #8a94a8; font-size: 7.5pt; font-weight: bold; }"
        "QPushButton#lienNotif { border: 1px solid #d6e2ff; border-radius: 8px; background: #f5f8ff;"
        "                        color: #1a5ae8; font-weight: bold; font-size: 8.5pt; padding: 6px 10px; }"
        "QPushButton#lienNotif:hover { background: #e9effc; }"
        "QPushButton#lienNotif:disabled { color: #b6bfd0; border-color: #eef1f6; background: white; }"
        "QFrame#ligneNotif { border-radius: 12px; background: white; border: 1px solid #eef1f6; }"
        "QFrame#ligneNotif[etat=\"nonlue\"] { background: #f4f7ff; border: 1px solid #dfe8ff; }"
        "QFrame#ligneNotif[etat=\"alerte\"] { background: #fff5f5; border: 1px solid #fbd9d9; }"
        "QFrame#ligneNotif:hover { background: #eaf0fd; border: 1px solid #c9d8ff; }"
        "QFrame#separateurNotif { background: #eef1f6; }"
        "QPushButton#piedNotif { border: none; background: #f8faff; color: #1a5ae8;"
        "                        font-weight: bold; padding: 13px; }"
        "QPushButton#piedNotif:hover { background: #eef3ff; }");

    QVBoxLayout *racine = new QVBoxLayout(panneau);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ---- en-tête : titre, nombre de nouvelles, « tout lu »
    QWidget *entete = new QWidget;
    QHBoxLayout *le = new QHBoxLayout(entete);
    le->setContentsMargins(18, 16, 14, 12);
    le->setSpacing(10);
    QVBoxLayout *titres = new QVBoxLayout;
    titres->setSpacing(1);
    QHBoxLayout *ligneTitre = new QHBoxLayout;
    ligneTitre->setSpacing(8);
    QLabel *titre = new QLabel("Notifications");
    titre->setObjectName("titreNotif");
    ligneTitre->addWidget(titre);
    if (nonLues > 0) {
        QLabel *badge = new QLabel(QString("%1 nouvelle%2").arg(nonLues).arg(nonLues > 1 ? "s" : ""));
        badge->setObjectName("badgeNotif");
        ligneTitre->addWidget(badge);
    }
    ligneTitre->addStretch();
    titres->addLayout(ligneTitre);
    QLabel *sousTitre = new QLabel("Gestion des employés · modifications enregistrées");
    sousTitre->setObjectName("sousTitreNotif");
    titres->addWidget(sousTitre);
    le->addLayout(titres, 1);
    QPushButton *toutLu = new QPushButton("✔  Tout lu");
    toutLu->setObjectName("lienNotif");
    toutLu->setCursor(Qt::PointingHandCursor);
    toutLu->setToolTip("Marquer toutes les notifications comme lues");
    toutLu->setEnabled(nonLues > 0);
    connect(toutLu, &QPushButton::clicked, this, [this]() {
        m_menuAlertesEmp->close();
        QTimer::singleShot(0, this, [this]() {
            Notification::marquerToutLu();
            rafraichirIndicateursEmp();
        });
    });
    le->addWidget(toutLu, 0, Qt::AlignTop);
    racine->addWidget(entete);

    QFrame *separateur = new QFrame;
    separateur->setObjectName("separateurNotif");
    separateur->setFixedHeight(1);
    racine->addWidget(separateur);

    QVBoxLayout *liste = new QVBoxLayout;
    liste->setContentsMargins(12, 6, 12, 12);
    liste->setSpacing(6);

    // ---- alertes de charge (ouvrent l'onglet « Charge de travail » sur l'employé)
    if (!alertes.isEmpty()) {
        QLabel *section = new QLabel(QString("ALERTES DE CHARGE  ·  %1").arg(alertes.size()));
        section->setObjectName("sectionNotif");
        section->setContentsMargins(4, 8, 0, 2);
        liste->addWidget(section);
        for (int i = 0; i < alertes.size(); ++i) {
            const int id = alertes.at(i).idEmploye;
            QFrame *ligne = ligneNotificationEmp("⚠️", "#fde5e5", "#d33a3a", "Alerte", alertes.at(i).message,
                                                 "Cliquez pour voir sa charge", false, true);
            new ClicEmp(ligne, [this, id]() {
                m_menuAlertesEmp->close();
                ui->onglets->setCurrentIndex(2);
                selectionnerEmploye(id);
            });
            liste->addWidget(ligne);
        }
    }

    // ---- compétitions qui commencent aujourd'hui, demain ou dans 2 jours (ouvrent l'onglet Affectation)
    const QList<RappelCompetitionEmp> proches = competitionsProchesEmp();
    if (!proches.isEmpty()) {
        QLabel *sectionProches = new QLabel(QString("COMPÉTITIONS À VENIR  ·  %1").arg(proches.size()));
        sectionProches->setObjectName("sectionNotif");
        sectionProches->setContentsMargins(4, 8, 0, 2);
        liste->addWidget(sectionProches);
        for (int i = 0; i < proches.size(); ++i) {
            const CompetitionGeree &c = proches.at(i).competition;
            const QString quand = texteJoursEmp(proches.at(i).jours);
            const QString role = proches.at(i).role == "responsable" ? "vous en êtes responsable"
                               : proches.at(i).role == "jury"       ? "vous êtes jury"
                                                                    : c.libelleMode();
            QFrame *ligne = ligneNotificationEmp("📅", proches.at(i).jours == 0 ? "#fff0dc" : "#e2ebff",
                                                 proches.at(i).jours == 0 ? "#a85f00" : "#1a5ae8",
                                                 quand.left(1).toUpper() + quand.mid(1),
                                                 QString("« %1 » commence %2").arg(c.nom, quand),
                                                 c.dateDebut.toString("dd/MM/yyyy") + "  ·  " + role,
                                                 proches.at(i).jours <= 1, false);
            new ClicEmp(ligne, [this]() {
                m_menuAlertesEmp->close();
                ui->onglets->setCurrentIndex(3);
            });
            liste->addWidget(ligne);
        }
    }

    // ---- 8 dernières modifications
    QLabel *section = new QLabel("ACTIVITÉ RÉCENTE");
    section->setObjectName("sectionNotif");
    section->setContentsMargins(4, 8, 0, 2);
    liste->addWidget(section);
    const QList<Notification> notifications = Notification::dernieres(8);
    if (notifications.isEmpty()) {
        QLabel *vide = new QLabel("🔕\nAucune notification pour le moment\n"
                                  "Les ajouts, modifications et suppressions apparaîtront ici.");
        vide->setAlignment(Qt::AlignCenter);
        vide->setStyleSheet("color:#8a94a8;font-size:9pt;padding:26px 10px;");
        liste->addWidget(vide);
    }
    for (int i = 0; i < notifications.size(); ++i) {
        const Notification &n = notifications.at(i);
        QString fond, encre;
        couleursActionEmp(n.getAction(), &fond, &encre);
        QFrame *ligne = ligneNotificationEmp(n.icone(), fond, encre, libelleActionEmp(n.getAction()),
                                             n.getMessage(), n.quand() + "  ·  par " + n.getAuteur(),
                                             !n.estLue(), false);
        new ClicEmp(ligne, [this]() {
            m_menuAlertesEmp->close();
            afficherHistoriqueEmp();
        });
        liste->addWidget(ligne);
    }
    racine->addLayout(liste);

    // ---- pied : historique complet
    QFrame *separateurBas = new QFrame;
    separateurBas->setObjectName("separateurNotif");
    separateurBas->setFixedHeight(1);
    racine->addWidget(separateurBas);
    QPushButton *historique = new QPushButton("📋   Voir tout l'historique  →");
    historique->setObjectName("piedNotif");
    historique->setCursor(Qt::PointingHandCursor);
    connect(historique, &QPushButton::clicked, this, [this]() {
        m_menuAlertesEmp->close();
        QTimer::singleShot(0, this, &HackTime::afficherHistoriqueEmp);
    });
    racine->addWidget(historique);
    return panneau;
}

// Login du compte connecté : celui saisi sur la page de connexion
QString HackTime::auteurEmp() const
{
    const QString login = ui->EditLoginCompet->text().trimmed();
    return login.isEmpty() ? QString("inconnu") : login;
}

// Chaque modification du module est enregistrée dans NOTIFICATION
void HackTime::notifierEmp(const QString &action, const QString &message)
{
    Notification n(action, message, auteurEmp());
    if (n.ajouter()) {
        m_dernierIdNotifEmp = Notification::dernierId();   // déjà affichée : pas de doublon
        notificationWindowsEmp(n.icone() + "  HackTime — Gestion des employés", message);
    }
    rafraichirIndicateursEmp();
}

// Toutes les 15 s : une notification enregistrée ailleurs (autre poste, mot de passe
// réinitialisé...) met la cloche à jour, s'affiche en bas de la page et dans Windows.
void HackTime::verifierNotificationsEmp()
{
    const int dernier = Notification::dernierId();
    if (dernier <= m_dernierIdNotifEmp)
        return;
    const int ancien = m_dernierIdNotifEmp;
    m_dernierIdNotifEmp = dernier;
    rafraichirIndicateursEmp();

    QList<Notification> nouvelles;
    const QList<Notification> dernieres = Notification::dernieres(10);
    for (int i = 0; i < dernieres.size(); ++i) {
        if (dernieres.at(i).getId() > ancien)
            nouvelles << dernieres.at(i);
    }
    if (nouvelles.isEmpty())
        return;
    if (ui->stackedHackTime->currentWidget() == ui->pageEmployes)
        messageEmp("🔔  " + nouvelles.first().getMessage());
    if (ui->stackedHackTime->currentWidget() == ui->pageLogin)
        return;   // pas de notification Windows avant la connexion
    if (nouvelles.size() == 1)
        notificationWindowsEmp(nouvelles.first().icone() + "  HackTime — nouvelle notification",
                               nouvelles.first().getMessage() + "\npar " + nouvelles.first().getAuteur());
    else
        notificationWindowsEmp(QString("🔔  HackTime — %1 nouvelles notifications").arg(nouvelles.size()),
                               nouvelles.first().getMessage() + "\n… et " + QString::number(nouvelles.size() - 1)
                                   + " autre(s). Cliquez pour ouvrir HackTime.");
}

// ---------------------------------------------------------------- Notifications Windows

// Icône HackTime dans la zone de notification de Windows (à côté de l'horloge)
void HackTime::preparerNotificationsWindowsEmp()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    m_trayEmp = new QSystemTrayIcon(QIcon(":/images/icon.png"), this);
    m_trayEmp->setToolTip("HackTime — Gestion des employés");

    QMenu *menuTray = new QMenu(this);
    QAction *afficher = menuTray->addAction("Afficher HackTime");
    connect(afficher, &QAction::triggered, this, &HackTime::afficherFenetreEmp);
    QAction *historique = menuTray->addAction("Historique des notifications");
    connect(historique, &QAction::triggered, this, [this]() {
        afficherFenetreEmp();
        afficherHistoriqueEmp();
    });
    m_trayEmp->setContextMenu(menuTray);

    // clic sur la notification Windows ou sur l'icône : HackTime revient au premier plan
    connect(m_trayEmp, &QSystemTrayIcon::messageClicked, this, &HackTime::afficherFenetreEmp);
    connect(m_trayEmp, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason raison) {
        if (raison == QSystemTrayIcon::Trigger || raison == QSystemTrayIcon::DoubleClick)
            afficherFenetreEmp();
    });
    m_trayEmp->show();
}

// Notification Windows (bannière en bas à droite + centre de notifications)
void HackTime::notificationWindowsEmp(const QString &titre, const QString &message, bool alerte)
{
    if (!m_trayEmp || !m_notifsWindowsEmp)
        return;
    m_trayEmp->showMessage(titre, message, alerte ? QSystemTrayIcon::Warning : QSystemTrayIcon::Information, 6000);
}

// ---------------------------------------------------------------- Rappels de compétitions proches

// Compétitions (planifiées ou en cours) qui commencent aujourd'hui, demain ou dans 2 jours
// et qui concernent le compte connecté : celles qu'il gère (GERER) ou juge (ID_JURY) ;
// toutes pour un compte administrateur (accès TOUT).
QList<RappelCompetitionEmp> HackTime::competitionsProchesEmp() const
{
    QList<RappelCompetitionEmp> proches;
    const QString login = auteurEmp();
    int idConnecte = 0;
    for (int i = 0; i < m_employes.size(); ++i) {
        if (m_employes.at(i).getLogin().compare(login, Qt::CaseInsensitive) == 0)
            idConnecte = m_employes.at(i).getId();
    }
    if (idConnecte == 0)
        return proches;
    const bool administrateur = Employe::acces(idConnecte) == "TOUT";

    QList<int> jugees;
    const QList<CompetitionGeree> jury = CompetitionGeree::jugeesPar(idConnecte);
    for (int i = 0; i < jury.size(); ++i)
        jugees << jury.at(i).id;

    const QDate aujourdhui = QDate::currentDate();
    const QList<CompetitionGeree> competitions = CompetitionGeree::toutes();
    for (int i = 0; i < competitions.size(); ++i) {
        const CompetitionGeree &c = competitions.at(i);
        const qint64 jours = aujourdhui.daysTo(c.dateDebut);
        if (c.statut == "TERMINEE" || jours < 0 || jours > 2)
            continue;
        QString role;
        if (c.responsables.contains(idConnecte))
            role = "responsable";
        else if (jugees.contains(c.id))
            role = "jury";
        else if (administrateur)
            role = "administration";
        else
            continue;
        RappelCompetitionEmp rappel;
        rappel.competition = c;
        rappel.jours = int(jours);
        rappel.role = role;
        proches << rappel;
    }
    std::sort(proches.begin(), proches.end(), [](const RappelCompetitionEmp &a, const RappelCompetitionEmp &b) {
        return a.jours < b.jours;
    });
    return proches;
}

// Notification Windows pour chaque compétition proche, une seule fois par jour
// (les rappels déjà affichés sont mémorisés dans QSettings : login|compétition|date)
void HackTime::verifierRappelsEmp()
{
    if (ui->stackedHackTime->currentWidget() == ui->pageLogin)
        return;   // rappels seulement une fois connecté
    QSettings reglages("HackTime", "Employes");
    const QString aujourdhui = QDate::currentDate().toString("yyyy-MM-dd");
    QStringList dejaVus;
    const QStringList memorises = reglages.value("rappels").toStringList();
    for (int i = 0; i < memorises.size(); ++i) {
        if (memorises.at(i).endsWith("|" + aujourdhui))   // on oublie les rappels des jours passés
            dejaVus << memorises.at(i);
    }

    const QList<RappelCompetitionEmp> proches = competitionsProchesEmp();
    QList<RappelCompetitionEmp> nouveaux;
    for (int i = 0; i < proches.size(); ++i) {
        const QString cle = auteurEmp().toLower() + "|" + QString::number(proches.at(i).competition.id) + "|" + aujourdhui;
        if (dejaVus.contains(cle))
            continue;
        dejaVus << cle;
        nouveaux << proches.at(i);
    }
    reglages.setValue("rappels", dejaVus);
    if (nouveaux.isEmpty())
        return;

    // Windows ne garde que la dernière bulle envoyée au même moment : plusieurs rappels
    // sont donc regroupés dans une seule notification.
    if (nouveaux.size() == 1) {
        const RappelCompetitionEmp &r = nouveaux.first();
        const QString role = r.role == "responsable" ? "Vous en êtes responsable"
                           : r.role == "jury"       ? "Vous faites partie du jury"
                                                    : "Compétition de la plateforme";
        notificationWindowsEmp(QString("📅  HackTime — compétition %1").arg(texteJoursEmp(r.jours)),
                               QString("« %1 » commence %2 (%3).\n%4 · %5")
                                   .arg(r.competition.nom, texteJoursEmp(r.jours),
                                        r.competition.dateDebut.toString("dd/MM/yyyy"), role, r.competition.libelleMode()),
                               r.jours == 0);
    } else {
        QStringList lignes;
        bool aujourdhuiInclus = false;
        for (int i = 0; i < nouveaux.size(); ++i) {
            lignes << QString("• « %1 » %2 (%3)").arg(nouveaux.at(i).competition.nom, texteJoursEmp(nouveaux.at(i).jours),
                                                       nouveaux.at(i).competition.dateDebut.toString("dd/MM"));
            aujourdhuiInclus = aujourdhuiInclus || nouveaux.at(i).jours == 0;
        }
        notificationWindowsEmp(QString("📅  HackTime — %1 compétitions à venir").arg(nouveaux.size()),
                               lignes.join("\n"), aujourdhuiInclus);
    }
    if (ui->stackedHackTime->currentWidget() == ui->pageEmployes)
        rafraichirIndicateursEmp();   // seulement s'il y a du nouveau : un panneau ouvert n'est pas refermé
}

void HackTime::afficherFenetreEmp()
{
    if (isMinimized())
        showNormal();
    show();
    raise();
    activateWindow();
    // si le compte est connecté, on ouvre la page Employés (la page de connexion reste sinon)
    if (ui->stackedHackTime->currentWidget() != ui->pageLogin
        && ui->stackedHackTime->currentWidget() != ui->pageEmployes && accesAutorise("EMPLOYES"))
        allerEmployes();
}

// Historique complet (QTableView + QSqlQueryModel) ; tout passe à « lu »
void HackTime::afficherHistoriqueEmp()
{
    QDialog dialogue(this);
    dialogue.setWindowTitle("Historique des notifications");
    dialogue.resize(980, 540);
    dialogue.setStyleSheet(
        "QDialog { background: #f6f8fc; }"
        "QLabel#titreHisto { color: #0f1a38; font-size: 16pt; font-weight: bold; }"
        "QLabel#sousTitreHisto { color: #5a6782; }"
        "QTableView { background: white; border: 1px solid #e1e7f2; border-radius: 10px; gridline-color: transparent;"
        "             alternate-background-color: #f6f8fc; selection-background-color: #e2ebff;"
        "             selection-color: #0f1a38; color: #0f1a38; }"
        "QTableView::item { padding: 8px 10px; border-bottom: 1px solid #eef2f8; }"
        "QHeaderView::section { background: #111b2b; color: white; font-weight: bold; border: none;"
        "                       padding: 10px; }"
        "QPushButton { background: #1a5ae8; color: white; border: none; border-radius: 8px;"
        "              padding: 9px 22px; font-weight: bold; }"
        "QPushButton:hover { background: #154bc4; }");
    QVBoxLayout *disposition = new QVBoxLayout(&dialogue);
    disposition->setContentsMargins(24, 20, 24, 20);
    disposition->setSpacing(12);

    Notification n;
    QSqlQueryModel *modele = n.afficher();
    modele->setParent(&dialogue);
    const int nonLues = Notification::nombreNonLues();
    QLabel *titre = new QLabel("📋  Historique des notifications", &dialogue);
    titre->setObjectName("titreHisto");
    QLabel *sousTitre = new QLabel(QString("%1 modification(s) enregistrée(s) dans la table NOTIFICATION · %2 non lue(s)")
                                       .arg(modele->rowCount()).arg(nonLues), &dialogue);
    sousTitre->setObjectName("sousTitreHisto");
    disposition->addWidget(titre);
    disposition->addWidget(sousTitre);

    QTableView *vue = new QTableView(&dialogue);
    vue->setModel(modele);
    vue->setEditTriggers(QAbstractItemView::NoEditTriggers);
    vue->setSelectionBehavior(QAbstractItemView::SelectRows);
    vue->setAlternatingRowColors(true);
    vue->setShowGrid(false);
    vue->verticalHeader()->hide();
    vue->verticalHeader()->setDefaultSectionSize(38);
    vue->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    vue->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    vue->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    disposition->addWidget(vue);
    QPushButton *fermer = new QPushButton("Fermer", &dialogue);
    fermer->setCursor(Qt::PointingHandCursor);
    connect(fermer, &QPushButton::clicked, &dialogue, &QDialog::accept);
    disposition->addWidget(fermer, 0, Qt::AlignRight);
    dialogue.exec();

    Notification::marquerToutLu();
    rafraichirIndicateursEmp();
}

// « Mot de passe oublié ? » : code par e-mail puis nouveau mot de passe (voir motdepasseoublie.cpp)
void HackTime::motDePasseOublieEmp()
{
    MotDePasseOublie dialogue(ui->EditLoginCompet->text().trimmed(), this);
    if (dialogue.exec() != QDialog::Accepted)
        return;
    ui->EditLoginCompet->setText(dialogue.loginReinitialise());
    ui->EditPWDCompet->clear();
    ui->lblErrLoginCompet->hide();
    ui->EditPWDCompet->setFocus();
    QMessageBox::information(this, "Mot de passe oublié",
                             "Votre mot de passe a été changé.\nConnectez-vous avec le nouveau mot de passe.");
}
