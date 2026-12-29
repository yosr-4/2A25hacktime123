#include "atelierui.h"
#include "atelierxlsx.h"
#include "atelierapercu.h"
#include "ui_hacktime.h"

#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFileDialog>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMap>
#include <QMessageBox>
#include <QPaintEvent>
#include <QPair>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <utility>

using namespace AtelierIA;

// ---------------------------------------------------------------- aides
static QColor couleurStatut(const QString &s)
{
    if (s == "En cours") return QColor("#16A34A");
    if (s == "Terminé") return QColor("#94A3B8");
    return QColor("#1665E8");   // À venir
}

static QString styleBadge(const QString &s)
{
    if (s == "En cours") return "background-color:#E6F7EE;color:#16A34A;";
    if (s == "Terminé") return "background-color:#EEF2F8;color:#64748B;";
    return "background-color:#E8F0FE;color:#1665E8;";
}

static QString texteDuree(int minutes)
{
    const int h = minutes / 60, m = minutes % 60;
    if (h == 0) return QString("%1 min").arg(m);
    if (m == 0) return QString("%1 h").arg(h);
    return QString("%1 h %2").arg(h).arg(m, 2, 10, QChar('0'));
}

// 1 234,50 DT (format français, comme le reste de l'application)
static QString texteMontant(double v, int decimales = 2)
{
    return QLocale(QLocale::French).toString(v, 'f', decimales) + " DT";
}

// Palette des cercles (la même que le graphique du module Employés)
static QColor couleurPalette(int i)
{
    static const char *const c[] = {"#1a5ae8", "#ff8c1a", "#1fa35b", "#7a4be0", "#0fa3b1", "#e0508f",
                                    "#c9a400", "#6b7691", "#d33a3a", "#3fb0ff", "#8a5a2b", "#4a9b2f"};
    return QColor(c[i % 12]);
}

// ====================================================================
//  DonutAtelier : graphique en cercle (anneau) + légende, dessiné avec QPainter
//  (même principe que l'anneau du module Employés, mais découpé en tranches).
//  Remplace l'ancien histogramme à barres : utilisé dans la fenêtre des statistiques.
// ====================================================================
namespace {

class DonutAtelier : public QWidget
{
public:
    struct Tranche { QString nom; double valeur; QColor couleur; };

    explicit DonutAtelier(QWidget *parent = nullptr) : QWidget(parent) { setMinimumSize(380, 260); }

    // centreHaut / centreBas : texte au milieu du cercle ; unite : ajoutée aux valeurs de la légende
    void setDonnees(const QList<Tranche> &tranches, const QString &titre, const QString &centreHaut,
                    const QString &centreBas, const QString &unite = QString(), int decimales = 0)
    {
        m_tranches = tranches;
        m_titre = titre;
        m_centreHaut = centreHaut;
        m_centreBas = centreBas;
        m_unite = unite;
        m_decimales = decimales;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QColor texte("#0B1630"), discret("#6B7A99"), piste("#EEF2F8");

        int haut = 8;
        if (!m_titre.isEmpty()) {
            QFont f = font();
            f.setBold(true);
            f.setPointSizeF(f.pointSizeF() + 1.5);
            p.setFont(f);
            p.setPen(texte);
            p.drawText(QRect(8, 6, width() - 16, 24), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
            haut = 38;
        }

        double total = 0;
        int nbTranches = 0;
        for (const Tranche &t : m_tranches)
            if (t.valeur > 0) { total += t.valeur; ++nbTranches; }

        const QRectF zone(8, haut, width() - 16, height() - haut - 8);
        const double diametre = std::max(80.0, std::min(zone.height() - 8, zone.width() * 0.5));
        const QRectF cercle(zone.left() + 4, zone.top() + (zone.height() - diametre) / 2.0, diametre, diametre);
        const double epaisseur = diametre * 0.2;
        const QRectF interieur = cercle.adjusted(epaisseur, epaisseur, -epaisseur, -epaisseur);

        if (total <= 0) {   // aucune donnée : anneau vide
            QPainterPath vide;
            vide.addEllipse(cercle);
            vide.addEllipse(interieur);
            p.setPen(Qt::NoPen);
            p.setBrush(piste);
            p.drawPath(vide);
            p.setPen(discret);
            p.setFont(font());
            p.drawText(interieur, Qt::AlignCenter, "Aucune donnée");
            return;
        }

        // ---- tranches : départ en haut, sens horaire
        double depart = 90.0;
        for (const Tranche &t : m_tranches) {
            if (t.valeur <= 0) continue;
            const double angle = 360.0 * t.valeur / total;
            QPainterPath chemin;
            chemin.arcMoveTo(cercle, depart);
            chemin.arcTo(cercle, depart, -angle);                 // bord extérieur (sens horaire)
            chemin.arcTo(interieur, depart - angle, angle);       // bord intérieur (retour)
            chemin.closeSubpath();
            p.setPen(QPen(Qt::white, 2));
            p.setBrush(t.couleur);
            p.drawPath(chemin);
            depart -= angle;
        }

        // ---- texte au centre
        QFont gras = font();
        gras.setBold(true);
        QFont grand = gras;
        grand.setPointSizeF(std::max(10.0, diametre / 11.0));
        p.setFont(grand);
        p.setPen(texte);
        p.drawText(interieur.adjusted(0, -12, 0, -12), Qt::AlignCenter, m_centreHaut);
        p.setFont(font());
        p.setPen(discret);
        p.drawText(interieur.adjusted(0, 18, 0, 18), Qt::AlignCenter, m_centreBas);

        // ---- légende à droite du cercle
        const double lx = cercle.right() + 28;
        const double largeurLegende = zone.right() - lx;
        if (largeurLegende < 120) return;
        const double ligne = 26.0;
        const int maxLignes = std::max(1, int(zone.height() / ligne));
        double y = zone.top() + std::max(0.0, (zone.height() - std::min(nbTranches, maxLignes) * ligne) / 2.0);
        const QLocale fr(QLocale::French);
        const QFontMetrics fm(font());
        const double largeurValeur = std::min(150.0, largeurLegende * 0.5);
        int dessinees = 0;
        for (const Tranche &t : m_tranches) {
            if (t.valeur <= 0) continue;
            if (dessinees++ >= maxLignes) break;
            p.setPen(Qt::NoPen);
            p.setBrush(t.couleur);
            p.drawEllipse(QRectF(lx, y + (ligne - 12) / 2.0, 12, 12));

            p.setFont(font());
            p.setPen(texte);
            const double largeurNom = largeurLegende - 20 - largeurValeur;
            p.drawText(QRectF(lx + 20, y, largeurNom, ligne), Qt::AlignVCenter | Qt::AlignLeft,
                       fm.elidedText(t.nom, Qt::ElideRight, int(largeurNom) - 6));

            p.setFont(gras);
            p.drawText(QRectF(lx + 20 + largeurNom, y, largeurValeur, ligne), Qt::AlignVCenter | Qt::AlignRight,
                       QString("%1%2  ·  %3 %").arg(fr.toString(t.valeur, 'f', m_decimales), m_unite,
                                                    QString::number(100.0 * t.valeur / total, 'f', 0)));
            y += ligne;
        }
    }

private:
    QList<Tranche> m_tranches;
    QString m_titre, m_centreHaut, m_centreBas, m_unite;
    int m_decimales = 0;
};

}   // namespace

// ====================================================================
//  ModuleAtelier : constructeur
// ====================================================================
ModuleAtelier::ModuleAtelier(Ui::HackTime *ihm, QWidget *fenetre)
    : QObject(fenetre), ui(ihm), m_fenetre(fenetre)
{
    // ----- carte « Statistiques » : plus de barres, juste un résumé + un bouton qui ouvre la fenêtre des cercles
    {
        QFrame *carte = ui->cardStatutAtelier;
        QLayout *lay = carte->layout();
        const QList<QWidget *> enfants = carte->findChildren<QWidget *>();
        for (QWidget *w : enfants)
            if (w != ui->lblStats) w->hide();                 // ancien graphique, légende et « capacité moyenne »
        for (int i = lay->count() - 1; i >= 0; --i) {
            QLayoutItem *it = lay->itemAt(i);
            if (it->widget() == ui->lblStats) continue;
            delete lay->takeAt(i);                            // retire l'espace des anciens éléments
        }
        ui->lblStats->setText("📊  Statistiques");

        m_resumeStats = new QLabel;
        m_resumeStats->setWordWrap(true);
        m_resumeStats->setStyleSheet("color:#6B7A99;");
        m_btnStats = new QPushButton("📊   Voir les statistiques");
        m_btnStats->setCursor(Qt::PointingHandCursor);
        m_btnStats->setStyleSheet("QPushButton{background-color:#1665E8;color:white;border:none;}"
                                  "QPushButton:hover{background-color:#0F52C2;color:white;}");
        lay->addWidget(m_resumeStats);
        lay->addWidget(m_btnStats);
    }

    // ----- export PDF supprimé : l'export Excel (.xlsx) le remplace et contient le bilan financier
    ui->btnExportPdfAtelier->hide();
    ui->btnExportPdfAtelier->deleteLater();
    // le bouton Excel ouvre une fenêtre d'aperçu du classeur ; le téléchargement se fait depuis cette fenêtre
    ui->btnExportExcelAtelier->setText("📊   Ouvrir Excel");
    ui->btnExportExcelAtelier->setToolTip("Ouvrir la liste filtrée dans un aperçu Excel (dépenses, recettes, bénéfice) "
                                          "avec un bouton pour la télécharger en .xlsx");

    // ----- formulaire : statut modifiable + dépenses + recettes (lignes ajoutées sous la description)
    {
        auto etiquette = [](const QString &texte) {
            auto *l = new QLabel(texte);
            l->setStyleSheet("color:#6B7A99;font-weight:600;");
            return l;
        };
        const QString styleChamp = "background-color:white;border:1px solid #D9E1EE;border-radius:8px;padding:7px 10px;";

        m_statut = new QComboBox;
        m_statut->addItem("Automatique (selon la date)", QString());
        for (const QString &code : QStringList{"A_VENIR", "EN_COURS", "TERMINE"})
            m_statut->addItem(libelleStatut(code), code);
        m_statut->setToolTip("« Automatique » calcule le statut avec la date et la durée.\n"
                             "Choisissez un statut pour le fixer vous-même.");

        auto monnaie = [&](QDoubleSpinBox *&champ) {
            champ = new QDoubleSpinBox;
            champ->setRange(0.0, 99999999.99);
            champ->setDecimals(2);
            champ->setSingleStep(10.0);
            champ->setSuffix(" DT");
            champ->setGroupSeparatorShown(true);
            champ->setStyleSheet("QDoubleSpinBox{" + styleChamp + "}");
        };
        monnaie(m_depenses);
        monnaie(m_recettes);
        m_depenses->setToolTip("Argent dépensé pour cet atelier (intervenant, matériel, salle...)");
        m_recettes->setToolTip("Argent gagné grâce à cet atelier (inscriptions, sponsor...)");

        QGridLayout *grille = ui->addFormLayoutAtelier;
        grille->addWidget(etiquette("Statut"), 8, 0);
        grille->addWidget(m_statut, 8, 1);
        grille->addWidget(etiquette("Dépenses"), 9, 0);
        grille->addWidget(m_depenses, 9, 1);
        grille->addWidget(etiquette("Recettes"), 10, 0);
        grille->addWidget(m_recettes, 10, 1);
    }

    // ----- tableau
    QTableWidget *t = ui->tableAtelier;
    if (t->columnCount() < 10) t->setColumnCount(10);
    t->setHorizontalHeaderItem(8, new QTableWidgetItem("Dépenses"));
    t->setHorizontalHeaderItem(9, new QTableWidgetItem("Recettes"));
    QHeaderView *h = t->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Interactive);
    h->setSectionResizeMode(1, QHeaderView::Stretch);   // Titre
    h->setSectionResizeMode(2, QHeaderView::Stretch);   // Compétition
    h->setStretchLastSection(false);
    t->setColumnWidth(0, 70);
    t->setColumnWidth(3, 130);
    t->setColumnWidth(4, 80);
    t->setColumnWidth(5, 100);
    t->setColumnWidth(6, 80);
    t->setColumnWidth(7, 100);
    t->setColumnWidth(8, 100);
    t->setColumnWidth(9, 100);

    // ----- filtres
    ui->fStatutAtelier->addItem("Tous", -1);
    ui->fStatutAtelier->addItem("À venir", 0);
    ui->fStatutAtelier->addItem("En cours", 1);
    ui->fStatutAtelier->addItem("Terminé", 2);
    ui->fSortAtelier->addItems({"Date (récent d'abord)", "Date (ancien d'abord)", "Titre (A → Z)",
                                "Capacité (décroissante)", "Compétition"});
    ui->fCompetition->addItem("Toutes", 0);
    ui->fDateAtelier->addItem("Toutes", 0);

    // ----- message temporaire dans le sous-titre de l'en-tête
    m_sousTitre = ui->lblSubAtelier->text();
    m_timerMessage = new QTimer(this);
    m_timerMessage->setSingleShot(true);
    connect(m_timerMessage, &QTimer::timeout, this, [this] {
        ui->lblSubAtelier->setText(m_sousTitre);
        ui->lblSubAtelier->setStyleSheet(QString());
    });

    // ----- connexions
    connect(ui->searchAtelier, &QLineEdit::textChanged, this, &ModuleAtelier::appliquerFiltres);
    connect(ui->topSearchAtelier, &QLineEdit::textChanged, ui->searchAtelier, &QLineEdit::setText);
    connect(ui->fCompetition, &QComboBox::currentIndexChanged, this, &ModuleAtelier::appliquerFiltres);
    connect(ui->fStatutAtelier, &QComboBox::currentIndexChanged, this, &ModuleAtelier::appliquerFiltres);
    connect(ui->fDateAtelier, &QComboBox::currentIndexChanged, this, &ModuleAtelier::appliquerFiltres);
    connect(ui->fSortAtelier, &QComboBox::currentIndexChanged, this, &ModuleAtelier::appliquerFiltres);

    connect(ui->tableAtelier, &QTableWidget::itemSelectionChanged, this, &ModuleAtelier::selectionChangee);
    connect(ui->tableAtelier, &QTableWidget::cellDoubleClicked, this, [this](int, int) { modifier(); });

    connect(ui->btnSaveAtelier, &QPushButton::clicked, this, &ModuleAtelier::enregistrer);
    connect(ui->btnClearAtelier, &QPushButton::clicked, this, &ModuleAtelier::viderFormulaire);
    connect(ui->btnEdit, &QPushButton::clicked, this, &ModuleAtelier::modifier);
    connect(ui->btnDelete, &QPushButton::clicked, this, &ModuleAtelier::supprimer);
    connect(ui->btnDetailsAtelier, &QPushButton::clicked, this, &ModuleAtelier::voirDetails);
    connect(ui->btnDuplicate, &QPushButton::clicked, this, &ModuleAtelier::dupliquer);
    connect(ui->btnProchain, &QPushButton::clicked, this, &ModuleAtelier::allerAuProchain);
    connect(ui->btnReset, &QPushButton::clicked, this, &ModuleAtelier::reinitialiserFiltres);
    connect(ui->btnPrevAtelier, &QPushButton::clicked, this, &ModuleAtelier::pagePrecedente);
    connect(ui->btnNextAtelier, &QPushButton::clicked, this, &ModuleAtelier::pageSuivante);
    connect(m_btnStats, &QPushButton::clicked, this, &ModuleAtelier::ouvrirStatistiques);
    connect(ui->btnExportExcelAtelier, &QPushButton::clicked, this, &ModuleAtelier::exporterExcel);

    // la page relit la base à chaque affichage (les compétitions ont pu changer ailleurs)
    ui->pageAteliers->installEventFilter(this);

    viderFormulaire();
    afficherDetails(nullptr);
}

bool ModuleAtelier::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->pageAteliers && event->type() == QEvent::Show)
        QTimer::singleShot(0, this, [this] { rafraichir(idSelectionne()); });
    return QObject::eventFilter(watched, event);
}

void ModuleAtelier::recharger() { rafraichir(idSelectionne()); }

void ModuleAtelier::message(const QString &texte, bool erreur)
{
    ui->lblSubAtelier->setText(texte);
    ui->lblSubAtelier->setStyleSheet(erreur ? "color:#D92D20;font-weight:700;" : "color:#16A34A;font-weight:700;");
    m_timerMessage->start(6000);
}

// ====================================================================
//  Chargement des données
// ====================================================================
void ModuleAtelier::rafraichir(int idASelectionner)
{
    remplirCompetitions();

    QString err;
    m_all = chargerAteliers(&err);
    if (!err.isEmpty()) message("Lecture des ateliers impossible : " + err, true);

    remplirAnnees();
    majKpis();
    appliquerFiltres();
    if (idASelectionner > 0) selectionnerId(idASelectionner);
}

// liste de compétitions du formulaire et du filtre (on garde le choix en cours)
void ModuleAtelier::remplirCompetitions()
{
    const QVariant choixForm = ui->aComp->currentData();
    const QVariant choixFiltre = ui->fCompetition->currentData();
    QSignalBlocker b1(ui->aComp), b2(ui->fCompetition);

    ui->aComp->clear();
    ui->fCompetition->clear();
    ui->fCompetition->addItem("Toutes", 0);

    const QList<InfoCompetition> comps = chargerCompetitions();
    if (comps.isEmpty()) ui->aComp->addItem("— Aucune compétition —", 0);
    for (const InfoCompetition &c : comps) {
        ui->aComp->addItem(c.nom, c.id);
        ui->fCompetition->addItem(c.nom, c.id);
    }
    int i = ui->aComp->findData(choixForm);
    if (i >= 0) ui->aComp->setCurrentIndex(i);
    i = ui->fCompetition->findData(choixFiltre);
    if (i >= 0) ui->fCompetition->setCurrentIndex(i);
}

void ModuleAtelier::remplirAnnees()
{
    const QVariant choix = ui->fDateAtelier->currentData();
    QSignalBlocker b(ui->fDateAtelier);
    ui->fDateAtelier->clear();
    ui->fDateAtelier->addItem("Toutes", 0);

    QSet<int> annees;
    for (const InfoAtelier &a : std::as_const(m_all))
        if (a.debut.isValid()) annees.insert(a.debut.date().year());
    QList<int> liste = annees.values();
    std::sort(liste.begin(), liste.end(), std::greater<int>());
    for (int y : std::as_const(liste)) ui->fDateAtelier->addItem(QString::number(y), y);

    const int i = ui->fDateAtelier->findData(choix);
    if (i >= 0) ui->fDateAtelier->setCurrentIndex(i);
}

// ====================================================================
//  Filtres, tri, pagination
// ====================================================================
void ModuleAtelier::appliquerFiltres()
{
    const QString q = ui->searchAtelier->text().trimmed();
    const int comp = ui->fCompetition->currentData().toInt();
    const QVariant dStatut = ui->fStatutAtelier->currentData();
    const int statut = dStatut.isValid() ? dStatut.toInt() : -1;
    const int annee = ui->fDateAtelier->currentData().toInt();
    const QDateTime now = QDateTime::currentDateTime();

    m_filtered.clear();
    for (const InfoAtelier &a : std::as_const(m_all)) {
        if (comp > 0 && a.idCompetition != comp) continue;
        if (annee > 0 && a.debut.date().year() != annee) continue;
        if (statut >= 0) {
            const QString s = a.statut(now);
            const int code = s == "À venir" ? 0 : (s == "En cours" ? 1 : 2);
            if (code != statut) continue;
        }
        if (!q.isEmpty() && !a.titre.contains(q, Qt::CaseInsensitive)
            && !a.salle.contains(q, Qt::CaseInsensitive)
            && !a.description.contains(q, Qt::CaseInsensitive)
            && !a.nomCompetition.contains(q, Qt::CaseInsensitive)
            && !a.code().contains(q, Qt::CaseInsensitive))
            continue;
        m_filtered << a;
    }

    switch (ui->fSortAtelier->currentIndex()) {
    case 0: std::sort(m_filtered.begin(), m_filtered.end(), [](const InfoAtelier &x, const InfoAtelier &y) { return x.debut > y.debut; }); break;
    case 1: std::sort(m_filtered.begin(), m_filtered.end(), [](const InfoAtelier &x, const InfoAtelier &y) { return x.debut < y.debut; }); break;
    case 2: std::sort(m_filtered.begin(), m_filtered.end(), [](const InfoAtelier &x, const InfoAtelier &y) { return x.titre.localeAwareCompare(y.titre) < 0; }); break;
    case 3: std::sort(m_filtered.begin(), m_filtered.end(), [](const InfoAtelier &x, const InfoAtelier &y) { return x.capacite > y.capacite; }); break;
    case 4: std::sort(m_filtered.begin(), m_filtered.end(), [](const InfoAtelier &x, const InfoAtelier &y) { return x.nomCompetition.localeAwareCompare(y.nomCompetition) < 0; }); break;
    }

    m_page = 0;
    remplirTable();
    majStatistiques();
}

void ModuleAtelier::remplirTable()
{
    const int total = m_filtered.size();
    const int pages = std::max(1, (total + LIGNES_PAR_PAGE - 1) / LIGNES_PAR_PAGE);
    m_page = std::clamp(m_page, 0, pages - 1);
    const int debut = m_page * LIGNES_PAR_PAGE;
    const int fin = std::min(total, debut + LIGNES_PAR_PAGE);
    const QDateTime now = QDateTime::currentDateTime();

    {
        QSignalBlocker bloquer(ui->tableAtelier);
        ui->tableAtelier->clearContents();
        ui->tableAtelier->setRowCount(fin - debut);

        auto cellule = [](const QString &texte, Qt::Alignment al = Qt::AlignVCenter | Qt::AlignLeft) {
            auto *it = new QTableWidgetItem(texte);
            it->setTextAlignment(al);
            return it;
        };

        for (int r = 0; r < fin - debut; ++r) {
            const InfoAtelier &a = m_filtered.at(debut + r);
            const QString statut = a.statut(now);

            QTableWidgetItem *id = cellule(a.code());
            id->setData(Qt::UserRole, a.id);
            id->setForeground(QColor("#6B7A99"));
            QTableWidgetItem *titre = cellule(a.titre);
            QFont gras = titre->font();
            gras.setBold(true);
            titre->setFont(gras);
            QTableWidgetItem *st = cellule(statut, Qt::AlignCenter);
            st->setForeground(couleurStatut(statut));
            st->setFont(gras);

            ui->tableAtelier->setItem(r, 0, id);
            ui->tableAtelier->setItem(r, 1, titre);
            ui->tableAtelier->setItem(r, 2, cellule(a.nomCompetition));
            ui->tableAtelier->setItem(r, 3, cellule(a.debut.toString("dd/MM/yyyy HH:mm")));
            ui->tableAtelier->setItem(r, 4, cellule(texteDuree(a.dureeMin)));
            ui->tableAtelier->setItem(r, 5, cellule(a.salle));
            ui->tableAtelier->setItem(r, 6, cellule(QString::number(a.capacite), Qt::AlignCenter));
            ui->tableAtelier->setItem(r, 7, st);
            ui->tableAtelier->setItem(r, 8, cellule(texteMontant(a.depenses), Qt::AlignVCenter | Qt::AlignRight));
            ui->tableAtelier->setItem(r, 9, cellule(texteMontant(a.recettes), Qt::AlignVCenter | Qt::AlignRight));
        }
    }

    ui->footerAtelier->setText(total == 0
        ? QString("Aucun atelier à afficher")
        : QString("Affichage de %1 à %2 sur %3 ateliers").arg(debut + 1).arg(fin).arg(total));
    ui->lblPage->setText(QString("Page %1 / %2").arg(m_page + 1).arg(pages));
    ui->btnPrevAtelier->setEnabled(m_page > 0);
    ui->btnNextAtelier->setEnabled(m_page < pages - 1);

    selectionChangee();
}

void ModuleAtelier::pagePrecedente() { --m_page; remplirTable(); }
void ModuleAtelier::pageSuivante() { ++m_page; remplirTable(); }

void ModuleAtelier::reinitialiserFiltres()
{
    {
        QSignalBlocker b1(ui->searchAtelier), b2(ui->topSearchAtelier), b3(ui->fCompetition),
                       b4(ui->fStatutAtelier), b5(ui->fDateAtelier), b6(ui->fSortAtelier);
        ui->searchAtelier->clear();
        ui->topSearchAtelier->clear();
        ui->fCompetition->setCurrentIndex(0);
        ui->fStatutAtelier->setCurrentIndex(0);
        ui->fDateAtelier->setCurrentIndex(0);
        ui->fSortAtelier->setCurrentIndex(0);
    }
    appliquerFiltres();
}

void ModuleAtelier::allerAuProchain()
{
    const QDateTime now = QDateTime::currentDateTime();
    int id = 0;
    QDateTime meilleur;
    for (const InfoAtelier &a : std::as_const(m_all)) {
        if (!a.debut.isValid() || a.fin() < now || a.statut(now) == "Terminé") continue;
        if (id == 0 || a.debut < meilleur) {
            id = a.id;
            meilleur = a.debut;
        }
    }
    if (id == 0) {
        message("Aucun atelier à venir.", true);
        return;
    }
    reinitialiserFiltres();
    selectionnerId(id);
}

// ====================================================================
//  Sélection et détails
// ====================================================================
int ModuleAtelier::idSelectionne() const
{
    QTableWidget *t = ui->tableAtelier;
    if (!t->selectionModel() || !t->selectionModel()->hasSelection()) return 0;
    const int row = t->currentRow();
    if (row < 0 || !t->item(row, 0)) return 0;
    return t->item(row, 0)->data(Qt::UserRole).toInt();
}

const InfoAtelier *ModuleAtelier::atelierParId(int id) const
{
    for (const InfoAtelier &a : m_all)
        if (a.id == id) return &a;
    return nullptr;
}

// affiche la page qui contient l'atelier puis le sélectionne
void ModuleAtelier::selectionnerId(int id)
{
    for (int i = 0; i < m_filtered.size(); ++i) {
        if (m_filtered.at(i).id != id) continue;
        m_page = i / LIGNES_PAR_PAGE;
        remplirTable();
        for (int r = 0; r < ui->tableAtelier->rowCount(); ++r) {
            if (ui->tableAtelier->item(r, 0) && ui->tableAtelier->item(r, 0)->data(Qt::UserRole).toInt() == id) {
                ui->tableAtelier->selectRow(r);
                ui->tableAtelier->scrollToItem(ui->tableAtelier->item(r, 0));
                return;
            }
        }
    }
}

void ModuleAtelier::selectionChangee()
{
    const int id = idSelectionne();
    afficherDetails(id > 0 ? atelierParId(id) : nullptr);
}

void ModuleAtelier::afficherDetails(const InfoAtelier *a)
{
    const bool ok = a != nullptr;
    ui->btnEdit->setEnabled(ok);
    ui->btnDelete->setEnabled(ok);
    ui->btnDetailsAtelier->setEnabled(ok);
    ui->btnDuplicate->setEnabled(ok);

    if (!ok) {
        for (QLabel *l : {ui->dNomAtelier, ui->dIdAtelier, ui->dBadgeAtelier, ui->dComp, ui->dDate,
                          ui->dDuree, ui->dSalleAtelier, ui->dCap, ui->dDesc})
            l->setText("-");
        ui->dBadgeAtelier->setStyleSheet(QString());
        return;
    }
    const QString statut = a->statut();
    ui->dNomAtelier->setText(a->titre);
    ui->dIdAtelier->setText(QString("%1  •  %2").arg(a->code(), a->nomCompetition));
    ui->dBadgeAtelier->setText(statut);
    ui->dBadgeAtelier->setStyleSheet(styleBadge(statut));
    ui->dComp->setText(a->nomCompetition.isEmpty() ? QString("-") : a->nomCompetition);
    ui->dDate->setText(a->debut.toString("dd/MM/yyyy 'à' HH:mm"));
    ui->dDuree->setText(texteDuree(a->dureeMin));
    ui->dSalleAtelier->setText(a->salle.isEmpty() ? QString("-") : a->salle);
    ui->dCap->setText(QString("%1 places").arg(a->capacite));
    ui->dDesc->setText(a->description.isEmpty() ? QString("-") : a->description);
}

void ModuleAtelier::voirDetails()
{
    const InfoAtelier *a = atelierParId(idSelectionne());
    if (!a) return;
    const QString couleurBenefice = a->benefice() > 0.005 ? "#16A34A" : (a->benefice() < -0.005 ? "#D92D20" : "#B54708");
    QStringList lignes;
    lignes << QString("<b>%1</b> (%2)<br>").arg(a->titre.toHtmlEscaped(), a->code())
           << QString("<b>Compétition :</b> %1").arg(a->nomCompetition.toHtmlEscaped())
           << QString("<b>Début :</b> %1").arg(a->debut.toString("dd/MM/yyyy HH:mm"))
           << QString("<b>Fin :</b> %1").arg(a->fin().toString("dd/MM/yyyy HH:mm"))
           << QString("<b>Durée :</b> %1").arg(texteDuree(a->dureeMin))
           << QString("<b>Salle :</b> %1").arg(a->salle.toHtmlEscaped())
           << QString("<b>Capacité :</b> %1 places").arg(a->capacite)
           << QString("<b>Statut :</b> %1%2").arg(a->statut(), a->statutManuel.isEmpty() ? QString(" (automatique)") : QString())
           << QString("<b>Dépenses :</b> %1").arg(texteMontant(a->depenses))
           << QString("<b>Recettes :</b> %1").arg(texteMontant(a->recettes))
           << QString("<b>Bénéfice :</b> <span style='color:%1'><b>%2</b> (%3)</span><br>")
                  .arg(couleurBenefice, texteMontant(a->benefice()), a->verdict())
           << a->description.toHtmlEscaped();
    QMessageBox::information(m_fenetre, a->titre, lignes.join("<br>"));
}

// ====================================================================
//  Indicateurs et statistiques
// ====================================================================
void ModuleAtelier::majKpis()
{
    const QDateTime now = QDateTime::currentDateTime();
    int capacite = 0, avenir = 0;
    QSet<int> comps;
    for (const InfoAtelier &a : std::as_const(m_all)) {
        capacite += a.capacite;
        comps.insert(a.idCompetition);
        if (a.statut(now) == "À venir") ++avenir;
    }
    ui->kpiTotalAtelier->setText(QString::number(m_all.size()));
    ui->kpiCapacite->setText(QString::number(capacite));
    ui->kpiComps->setText(QString::number(comps.size()));
    ui->kpiAvenir->setText(QString::number(avenir));
}

// La carte « Statistiques » ne montre plus qu'un résumé : les cercles sont dans la fenêtre ouvrirStatistiques().
void ModuleAtelier::majStatistiques()
{
    const QDateTime now = QDateTime::currentDateTime();
    int nAvenir = 0, nCours = 0, nTermine = 0;
    double depenses = 0, recettes = 0;
    for (const InfoAtelier &a : std::as_const(m_filtered)) {
        const QString s = a.statut(now);
        if (s == "À venir") ++nAvenir;
        else if (s == "En cours") ++nCours;
        else ++nTermine;
        depenses += a.depenses;
        recettes += a.recettes;
    }
    if (m_filtered.isEmpty()) {
        m_resumeStats->setText("Aucun atelier avec ces filtres.");
        return;
    }
    m_resumeStats->setText(QString("%1 atelier(s) : %2 à venir · %3 en cours · %4 terminé(s)<br>"
                                   "Dépenses %5 · Recettes %6 · Bénéfice <b>%7</b>")
                               .arg(m_filtered.size()).arg(nAvenir).arg(nCours).arg(nTermine)
                               .arg(texteMontant(depenses), texteMontant(recettes), texteMontant(recettes - depenses)));
}

// Fenêtre des statistiques : des cercles (statuts, mois, finances) sur la liste actuellement filtrée.
void ModuleAtelier::ouvrirStatistiques()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QLocale fr(QLocale::French);

    // ----- chiffres
    int nStatut[3] = {0, 0, 0};                         // À venir, En cours, Terminé
    int annee = ui->fDateAtelier->currentData().toInt();
    if (annee <= 0) annee = QDate::currentDate().year();
    int parMois[12] = {0};
    QMap<QString, QPair<double, double>> parCompetition;   // nom -> (dépenses, recettes)
    double depenses = 0, recettes = 0;
    int rentables = 0, deficitaires = 0;
    const InfoAtelier *meilleur = nullptr, *pire = nullptr;

    for (const InfoAtelier &a : std::as_const(m_filtered)) {
        const QString s = a.statut(now);
        ++nStatut[s == "À venir" ? 0 : (s == "En cours" ? 1 : 2)];
        if (a.debut.isValid() && a.debut.date().year() == annee) ++parMois[a.debut.date().month() - 1];
        const QString comp = a.nomCompetition.isEmpty() ? QString("Sans compétition") : a.nomCompetition;
        parCompetition[comp].first += a.depenses;
        parCompetition[comp].second += a.recettes;
        depenses += a.depenses;
        recettes += a.recettes;
        if (a.benefice() > 0.005) ++rentables;
        else if (a.benefice() < -0.005) ++deficitaires;
        if (!meilleur || a.benefice() > meilleur->benefice()) meilleur = &a;
        if (!pire || a.benefice() < pire->benefice()) pire = &a;
    }
    const int total = m_filtered.size();

    // ----- fenêtre
    QDialog dlg(m_fenetre);
    dlg.setWindowTitle("Statistiques des ateliers");
    dlg.resize(1000, 640);
    dlg.setStyleSheet("QDialog{background-color:#F4F7FC;}"
                      "QTabWidget::pane{border:1px solid #E6ECF5;border-radius:10px;background:white;}"
                      "QTabBar::tab{background:#EEF2F8;color:#6B7A99;padding:9px 18px;margin-right:4px;"
                      "border-top-left-radius:8px;border-top-right-radius:8px;font-weight:600;}"
                      "QTabBar::tab:selected{background:white;color:#1665E8;}"
                      "QPushButton{background-color:white;color:#1B2A4A;border:1px solid #D9E1EE;border-radius:9px;"
                      "padding:9px 16px;font-weight:600;}"
                      "QPushButton:hover{border-color:#1665E8;color:#1665E8;}");
    auto *racine = new QVBoxLayout(&dlg);
    auto *titre = new QLabel(QString("<span style='font-size:18px;font-weight:800;color:#0B1630;'>📊  Statistiques des ateliers</span><br>"
                                     "<span style='color:#6B7A99;'>%1 atelier(s) — liste actuellement filtrée</span>").arg(total));
    racine->addWidget(titre);

    auto *onglets = new QTabWidget;
    racine->addWidget(onglets, 1);

    // --- onglet 1 : statuts
    {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        auto *d = new DonutAtelier;
        d->setDonnees({{"À venir", double(nStatut[0]), couleurStatut("À venir")},
                       {"En cours", double(nStatut[1]), couleurStatut("En cours")},
                       {"Terminé", double(nStatut[2]), couleurStatut("Terminé")}},
                      "Répartition par statut", QString::number(total), "ateliers");
        l->addWidget(d, 1);
        onglets->addTab(page, "Statuts");
    }
    // --- onglet 2 : ateliers par mois
    {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        QList<DonutAtelier::Tranche> tranches;
        int totalAnnee = 0;
        for (int m = 0; m < 12; ++m) {
            totalAnnee += parMois[m];
            QString nom = fr.monthName(m + 1);
            nom[0] = nom[0].toUpper();
            tranches.append({nom, double(parMois[m]), couleurPalette(m)});
        }
        auto *d = new DonutAtelier;
        d->setDonnees(tranches, QString("Ateliers par mois – %1").arg(annee), QString::number(totalAnnee), "ateliers");
        l->addWidget(d, 1);
        onglets->addTab(page, "Par mois");
    }
    // --- onglet 3 : finances (dépenses / recettes par compétition + bilan)
    {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        QList<DonutAtelier::Tranche> tDep, tRec;
        int i = 0;
        for (auto it = parCompetition.constBegin(); it != parCompetition.constEnd(); ++it, ++i) {
            tDep.append({it.key(), it.value().first, couleurPalette(i)});
            tRec.append({it.key(), it.value().second, couleurPalette(i)});
        }
        auto *ligne = new QHBoxLayout;
        auto *dDep = new DonutAtelier;
        dDep->setDonnees(tDep, "Dépenses par compétition", fr.toString(depenses, 'f', 0), "DT dépensés", " DT", 0);
        auto *dRec = new DonutAtelier;
        dRec->setDonnees(tRec, "Recettes par compétition", fr.toString(recettes, 'f', 0), "DT gagnés", " DT", 0);
        ligne->addWidget(dDep);
        ligne->addWidget(dRec);
        l->addLayout(ligne, 1);

        const double benefice = recettes - depenses;
        const QString couleur = benefice > 0.005 ? "#16A34A" : (benefice < -0.005 ? "#D92D20" : "#B54708");
        QString bilan = QString("Dépenses <b>%1</b> · Recettes <b>%2</b> · Bénéfice <b style='color:%3'>%4</b>")
                            .arg(texteMontant(depenses), texteMontant(recettes), couleur, texteMontant(benefice));
        if (depenses > 0) bilan += QString(" · Rendement <b style='color:%1'>%2 %</b>").arg(couleur, fr.toString(100.0 * benefice / depenses, 'f', 1));
        bilan += QString("<br>%1 atelier(s) rentable(s) · %2 déficitaire(s) · %3 équilibré(s)")
                     .arg(rentables).arg(deficitaires).arg(total - rentables - deficitaires);
        if (meilleur && pire && total > 1)
            bilan += QString("<br>Le plus rentable : <b>%1</b> (%2) · Le moins rentable : <b>%3</b> (%4)")
                         .arg(meilleur->titre.toHtmlEscaped(), texteMontant(meilleur->benefice()),
                              pire->titre.toHtmlEscaped(), texteMontant(pire->benefice()));
        auto *lblBilan = new QLabel(bilan);
        lblBilan->setWordWrap(true);
        lblBilan->setTextFormat(Qt::RichText);
        l->addWidget(lblBilan);
        onglets->addTab(page, "Finances");
    }

    auto *boutons = new QHBoxLayout;
    auto *btnPng = new QPushButton("Exporter l'onglet en PNG");
    auto *btnFermer = new QPushButton("Fermer");
    btnFermer->setStyleSheet("QPushButton{background-color:#1665E8;color:white;border:none;}"
                             "QPushButton:hover{background-color:#0F52C2;color:white;}");
    boutons->addWidget(btnPng);
    boutons->addStretch();
    boutons->addWidget(btnFermer);
    racine->addLayout(boutons);

    connect(btnPng, &QPushButton::clicked, &dlg, [&] {
        const QString f = QFileDialog::getSaveFileName(
            &dlg, "Exporter en PNG",
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/statistiques_ateliers.png",
            "Images PNG (*.png)");
        if (f.isEmpty()) return;
        if (onglets->currentWidget()->grab().save(f, "PNG"))
            QMessageBox::information(&dlg, "Succès", "Image exportée avec succès !");
        else
            QMessageBox::critical(&dlg, "Erreur", "Impossible d'enregistrer l'image.");
    });
    connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

// ====================================================================
//  Formulaire : ajout / modification
// ====================================================================
QString ModuleAtelier::prochainCode() const
{
    int maxi = 0;
    for (const InfoAtelier &a : m_all) maxi = std::max(maxi, a.id);
    return QString("A-%1").arg(maxi + 1, 3, 10, QChar('0'));
}

void ModuleAtelier::majTitresFormulaire()
{
    const bool edition = m_edition > 0;
    ui->lblAddAtelier->setText(edition ? "✏️  Modifier l'atelier" : "＋  Ajouter un atelier");
    ui->btnSaveAtelier->setText(edition ? "Mettre à jour" : "Enregistrer");
    ui->aIdAtelier->setText(edition ? QString("A-%1").arg(m_edition, 3, 10, QChar('0')) : prochainCode());
}

void ModuleAtelier::remplirFormulaire(const InfoAtelier &a, bool enModification)
{
    m_edition = enModification ? a.id : 0;
    ui->aErrAtelier->clear();
    ui->aConflictAtelier->clear();

    ui->aTitre->setText(a.titre);
    const int i = ui->aComp->findData(a.idCompetition);
    ui->aComp->setCurrentIndex(i >= 0 ? i : 0);
    if (a.debut.isValid()) {
        ui->aDate->setDateTime(a.debut);
    } else {
        QDateTime d = QDateTime::currentDateTime().addSecs(3600);   // prochaine heure ronde
        d.setTime(QTime(d.time().hour(), 0));
        ui->aDate->setDateTime(d);
    }
    ui->aDuree->setValue(a.dureeMin > 0 ? a.dureeMin : 60);
    ui->aCap->setValue(a.capacite > 0 ? a.capacite : 30);
    ui->aSalleAtelier->setText(a.salle);
    ui->aDesc->setPlainText(a.description);
    const int iStatut = m_statut->findData(a.statutManuel);
    m_statut->setCurrentIndex(iStatut >= 0 ? iStatut : 0);
    m_depenses->setValue(a.depenses);
    m_recettes->setValue(a.recettes);
    majTitresFormulaire();
}

void ModuleAtelier::viderFormulaire()
{
    remplirFormulaire(InfoAtelier(), false);
}

void ModuleAtelier::formulairePreRempli()
{
    m_edition = 0;                 // un atelier proposé par l'IA est toujours un nouvel atelier
    m_statut->setCurrentIndex(0);  // statut automatique, montants à zéro (l'IA ne les connaît pas)
    m_depenses->setValue(0);
    m_recettes->setValue(0);
    ui->aErrAtelier->clear();
    ui->aConflictAtelier->clear();
    majTitresFormulaire();
}

InfoAtelier ModuleAtelier::lireFormulaire() const
{
    InfoAtelier a;
    a.id = m_edition;
    a.titre = ui->aTitre->text().simplified();
    a.idCompetition = ui->aComp->currentData().toInt();
    a.nomCompetition = ui->aComp->currentText();
    a.debut = ui->aDate->dateTime();
    a.dureeMin = ui->aDuree->value();
    a.capacite = ui->aCap->value();
    a.salle = ui->aSalleAtelier->text().simplified();
    a.description = ui->aDesc->toPlainText().simplified();
    a.statutManuel = m_statut->currentData().toString();
    a.depenses = m_depenses->value();
    a.recettes = m_recettes->value();
    return a;
}

void ModuleAtelier::enregistrer()
{
    ui->aErrAtelier->clear();
    ui->aConflictAtelier->clear();

    InfoAtelier a = lireFormulaire();

    // ----- contrôle de saisie
    const QString erreur = verifierSaisie(a);
    if (!erreur.isEmpty()) {
        ui->aErrAtelier->setText("⚠️ " + erreur);
        return;
    }

    // ----- conflit de salle (on relit la base : un autre utilisateur a pu ajouter un atelier)
    QString errLecture;
    const QList<InfoAtelier> frais = chargerAteliers(&errLecture);
    if (errLecture.isEmpty()) {
        const QList<InfoAtelier> conflits = ateliersEnConflit(frais, a.salle, a.debut, a.dureeMin, a.id);
        if (!conflits.isEmpty()) {
            const InfoAtelier &o = conflits.first();
            ui->aConflictAtelier->setText(QString("⚠️ Conflit de salle : « %1 » occupe %2 de %3 à %4.")
                                              .arg(o.titre, o.salle, o.debut.toString("dd/MM HH:mm"),
                                                   o.fin().toString("HH:mm")));
            ui->aErrAtelier->setText("⚠️ Choisissez un autre créneau ou une autre salle.");
            return;
        }
    }

    // ----- hors période de la compétition : on demande confirmation
    for (const InfoCompetition &c : chargerCompetitions()) {
        if (c.id != a.idCompetition) continue;
        if (c.debut.isValid() && c.fin.isValid() && (a.debut.date() < c.debut || a.debut.date() > c.fin)) {
            const auto rep = QMessageBox::question(
                m_fenetre, "Date hors période",
                QString("La date choisie est en dehors de la période de la compétition « %1 » (%2 → %3).\n\n"
                        "Enregistrer quand même ?")
                    .arg(c.nom, c.debut.toString("dd/MM/yyyy"), c.fin.toString("dd/MM/yyyy")));
            if (rep != QMessageBox::Yes) return;
        }
        break;
    }

    // ----- écriture dans Oracle
    const bool modification = m_edition > 0;
    QString err;
    const bool ok = modification ? modifierAtelier(a, &err) : ajouterAtelier(a, &err);
    if (!ok) {
        ui->aErrAtelier->setText("⚠️ Erreur base de données : " + err);
        return;
    }

    const int id = a.id;
    const QString code = a.code();
    viderFormulaire();
    rafraichir(id);
    majTitresFormulaire();
    message(modification ? "✅ Atelier " + code + " mis à jour." : "✅ Atelier " + code + " ajouté.");
}

void ModuleAtelier::modifier()
{
    const InfoAtelier *a = atelierParId(idSelectionne());
    if (!a) return;
    remplirFormulaire(*a, true);
    ui->rightScrollAtelier->ensureWidgetVisible(ui->cardAddAtelier);
    ui->aTitre->setFocus();
}

void ModuleAtelier::dupliquer()
{
    const InfoAtelier *a = atelierParId(idSelectionne());
    if (!a) return;
    InfoAtelier copie = *a;
    copie.id = 0;
    copie.titre += " (copie)";
    remplirFormulaire(copie, false);
    ui->rightScrollAtelier->ensureWidgetVisible(ui->cardAddAtelier);
    ui->aTitre->setFocus();
    message("Copie chargée dans le formulaire : ajustez la date ou la salle, puis enregistrez.");
}

void ModuleAtelier::supprimer()
{
    const InfoAtelier *a = atelierParId(idSelectionne());
    if (!a) return;
    const int id = a->id;
    const QString titre = a->titre;
    if (QMessageBox::question(m_fenetre, "Supprimer l'atelier",
                              QString("Supprimer définitivement l'atelier « %1 » ?").arg(titre))
        != QMessageBox::Yes)
        return;

    QString err;
    if (!supprimerAtelier(id, &err)) {
        QMessageBox::warning(m_fenetre, "Suppression impossible", err);
        return;
    }
    if (m_edition == id) viderFormulaire();
    rafraichir();
    majTitresFormulaire();
    message("🗑️ Atelier « " + titre + " » supprimé.");
}

// ====================================================================
//  Excel (.xlsx) de la liste filtrée, toutes les pages : le bouton ouvre d'abord une fenêtre d'APERÇU du classeur
//  (atelierapercu.h) ; le fichier n'est écrit que si l'utilisateur clique sur « Télécharger » dans cette fenêtre.
//  Feuille « Ateliers » : une ligne par atelier avec dépenses, recettes, bénéfice, rendement, verdict.
//  Feuille « Bilan par compétition » : mêmes totaux regroupés par compétition.
//  Bénéfice = Recettes - Dépenses ; Rendement = Bénéfice / Dépenses ; Verdict = Rentable / Équilibré / Déficitaire.
//  Ce sont de vraies formules Excel : si vous changez un montant dans le classeur, tout se recalcule.
// ====================================================================
void ModuleAtelier::exporterExcel()
{
    using namespace AtelierXlsx;
    if (m_filtered.isEmpty()) {
        message("Aucun atelier à exporter avec ces filtres.", true);
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    auto texte = [](const QString &t, int style = Normal) { return Cellule(t, style); };
    auto nombre = [](double v, int style = Normal) { return Cellule(v, style); };
    // verdict / rendement en formules Excel, à partir des cellules du bénéfice et des dépenses de la même ligne
    auto formuleVerdict = [](const QString &benef) {
        return QString("IF(%1>0.005,\"Rentable\",IF(%1<-0.005,\"Déficitaire\",\"Équilibré\"))").arg(benef);
    };
    auto verdictDe = [](double b) { return b > 0.005 ? QString("Rentable") : (b < -0.005 ? QString("Déficitaire") : QString("Équilibré")); };
    auto cellRendement = [&](double dep, double benef, const QString &celDep, const QString &celBenef, int style) {
        return Cellule(dep > 0 ? QVariant(benef / dep) : QVariant(QString()), style,
                       QString("IF(%1=0,\"\",%2/%1)").arg(celDep, celBenef));
    };

    // ---------------- feuille 1 : les ateliers
    Feuille f1;
    f1.nom = "Ateliers";
    f1.largeurs = {9, 32, 26, 17, 11, 15, 15, 15, 12, 14};
    f1.lignes << QList<Cellule>{texte("ID", Entete), texte("Titre", Entete), texte("Compétition", Entete),
                                texte("Date", Entete), texte("Statut", Entete), texte("Dépenses", Entete),
                                texte("Recettes", Entete), texte("Bénéfice", Entete), texte("Rendement", Entete),
                                texte("Verdict", Entete)};
    double totDep = 0, totRec = 0;
    for (const InfoAtelier &a : std::as_const(m_filtered)) {
        const int r = f1.lignes.size() + 1;                    // numéro de ligne Excel de cette ligne
        const QString F = QString("F%1").arg(r), G = QString("G%1").arg(r), H = QString("H%1").arg(r);
        f1.lignes << QList<Cellule>{texte(a.code()), texte(a.titre), texte(a.nomCompetition),
                                    texte(a.debut.toString("dd/MM/yyyy HH:mm")), texte(a.statut(now), Centre),
                                    nombre(a.depenses, Montant), nombre(a.recettes, Montant),
                                    Cellule(a.benefice(), Montant, QString("%1-%2").arg(G, F)),
                                    cellRendement(a.depenses, a.benefice(), F, H, Pourcent),
                                    Cellule(a.verdict(), Centre, formuleVerdict(H))};
        totDep += a.depenses;
        totRec += a.recettes;
    }
    const int derniere = f1.lignes.size();                     // dernière ligne de données
    f1.lignesFiltre = derniere;
    {
        const int rt = derniere + 2;                           // ligne TOTAL (une ligne vide avant)
        f1.lignes << QList<Cellule>();                         // ligne vide
        const QString plageF = QString("F2:F%1").arg(derniere), plageG = QString("G2:G%1").arg(derniere);
        const QString F = QString("F%1").arg(rt), G = QString("G%1").arg(rt), H = QString("H%1").arg(rt);
        f1.lignes << QList<Cellule>{texte("TOTAL", TotalTexte), texte(QString("%1 atelier(s)").arg(m_filtered.size()), TotalTexte),
                                    texte("", TotalTexte), texte("", TotalTexte), texte("", TotalTexte),
                                    Cellule(totDep, TotalMontant, QString("SUM(%1)").arg(plageF)),
                                    Cellule(totRec, TotalMontant, QString("SUM(%1)").arg(plageG)),
                                    Cellule(totRec - totDep, TotalMontant, QString("%1-%2").arg(G, F)),
                                    cellRendement(totDep, totRec - totDep, F, H, TotalPourcent),
                                    Cellule(verdictDe(totRec - totDep), TotalTexte, formuleVerdict(H))};
        int priorite = 1;
        f1.apresDonnees = reglesSigne(QString("H2:H%1 H%2").arg(derniere).arg(rt), priorite)
                        + reglesVerdict(QString("J2:J%1 J%2").arg(derniere).arg(rt), priorite);
    }

    // ---------------- feuille 2 : bilan par compétition
    struct Ligne { QString nom; int n = 0; double dep = 0, rec = 0; };
    QMap<QString, Ligne> parComp;
    for (const InfoAtelier &a : std::as_const(m_filtered)) {
        const QString nom = a.nomCompetition.isEmpty() ? QString("Sans compétition") : a.nomCompetition;
        Ligne &l = parComp[nom];
        l.nom = nom;
        ++l.n;
        l.dep += a.depenses;
        l.rec += a.recettes;
    }
    Feuille f2;
    f2.nom = "Bilan par compétition";
    f2.largeurs = {32, 11, 15, 15, 15, 12, 14};
    f2.lignes << QList<Cellule>{texte("Compétition", Entete), texte("Ateliers", Entete), texte("Dépenses", Entete),
                                texte("Recettes", Entete), texte("Bénéfice", Entete), texte("Rendement", Entete),
                                texte("Verdict", Entete)};
    for (const Ligne &l : std::as_const(parComp)) {
        const int r = f2.lignes.size() + 1;
        const QString C = QString("C%1").arg(r), D = QString("D%1").arg(r), E = QString("E%1").arg(r);
        const double b = l.rec - l.dep;
        f2.lignes << QList<Cellule>{texte(l.nom), nombre(l.n, Centre), nombre(l.dep, Montant), nombre(l.rec, Montant),
                                    Cellule(b, Montant, QString("%1-%2").arg(D, C)),
                                    cellRendement(l.dep, b, C, E, Pourcent),
                                    Cellule(verdictDe(b), Centre, formuleVerdict(E))};
    }
    const int derniere2 = f2.lignes.size();
    f2.lignesFiltre = derniere2;
    {
        const int rt = derniere2 + 2;
        f2.lignes << QList<Cellule>();
        const QString C = QString("C%1").arg(rt), D = QString("D%1").arg(rt), E = QString("E%1").arg(rt);
        f2.lignes << QList<Cellule>{texte("TOTAL", TotalTexte),
                                    Cellule(int(m_filtered.size()), TotalTexte, QString("SUM(B2:B%1)").arg(derniere2)),
                                    Cellule(totDep, TotalMontant, QString("SUM(C2:C%1)").arg(derniere2)),
                                    Cellule(totRec, TotalMontant, QString("SUM(D2:D%1)").arg(derniere2)),
                                    Cellule(totRec - totDep, TotalMontant, QString("%1-%2").arg(D, C)),
                                    cellRendement(totDep, totRec - totDep, C, E, TotalPourcent),
                                    Cellule(verdictDe(totRec - totDep), TotalTexte, formuleVerdict(E))};
        int priorite = 1;
        f2.apresDonnees = reglesSigne(QString("E2:E%1 E%2").arg(derniere2).arg(rt), priorite)
                        + reglesVerdict(QString("G2:G%1 G%2").arg(derniere2).arg(rt), priorite);
    }

    // aperçu du classeur : le bouton « Télécharger » de la fenêtre écrit le fichier .xlsx
    const QString resume = QString("%1 atelier(s)  ·  2 feuilles  ·  aperçu avant téléchargement").arg(m_filtered.size());
    afficherApercu(m_fenetre, {f1, f2}, "Ateliers_HackTime.xlsx", resume,
                   [this](const QString &msg, bool erreur) { message(msg, erreur); });
}
