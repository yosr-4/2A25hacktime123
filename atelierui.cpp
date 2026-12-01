#include "atelierui.h"
#include "ui_hacktime.h"

#include <QComboBox>
#include <QDateTimeEdit>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextDocument>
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

static QString champCsv(QString s)
{
    s.replace('"', "\"\"");
    return "\"" + s + "\"";
}

// ====================================================================
//  GraphiqueAtelier
// ====================================================================
GraphiqueAtelier::GraphiqueAtelier(QWidget *parent) : QWidget(parent), m_valeurs(12, 0)
{
    setMinimumHeight(190);
}

void GraphiqueAtelier::setValeurs(const QVector<int> &parMois)
{
    m_valeurs = parMois;
    m_valeurs.resize(12);
    update();
}

void GraphiqueAtelier::paintEvent(QPaintEvent *)
{
    static const char *mois[12] = {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"};

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = QRectF(rect()).adjusted(6, 20, -6, -24);
    const int maxi = std::max(1, *std::max_element(m_valeurs.begin(), m_valeurs.end()));
    const double colonne = r.width() / 12.0;
    const double largeur = colonne * 0.56;

    QFont f = font();
    f.setPointSizeF(8.5);
    p.setFont(f);

    p.setPen(QColor("#E3EAF6"));
    p.drawLine(QPointF(r.left(), r.bottom()), QPointF(r.right(), r.bottom()));

    for (int i = 0; i < 12; ++i) {
        const double h = r.height() * m_valeurs[i] / maxi;
        const double x = r.left() + i * colonne + (colonne - largeur) / 2.0;
        const QRectF barre(x, r.bottom() - std::max(h, 3.0), largeur, std::max(h, 3.0));

        p.setPen(Qt::NoPen);
        p.setBrush(m_valeurs[i] > 0 ? QColor("#1665E8") : QColor("#E3EAF6"));
        p.drawRoundedRect(barre, 4, 4);

        p.setPen(QColor("#6B7A99"));
        p.drawText(QRectF(r.left() + i * colonne, r.bottom() + 5, colonne, 16), Qt::AlignCenter, mois[i]);

        if (m_valeurs[i] > 0) {
            p.setPen(QColor("#0B1630"));
            p.drawText(QRectF(r.left() + i * colonne, barre.top() - 17, colonne, 15), Qt::AlignCenter,
                       QString::number(m_valeurs[i]));
        }
    }
}

// ====================================================================
//  ModuleAtelier : constructeur
// ====================================================================
ModuleAtelier::ModuleAtelier(Ui::HackTime *ihm, QWidget *fenetre)
    : QObject(fenetre), ui(ihm), m_fenetre(fenetre)
{
    // ----- graphique : remplace le widget vide de la carte « Ateliers par mois »
    m_graphique = new GraphiqueAtelier;
    if (auto *lay = qobject_cast<QVBoxLayout *>(ui->cardStatutAtelier->layout())) {
        lay->replaceWidget(ui->statsChartAtelier, m_graphique);
        ui->statsChartAtelier->hide();
        ui->statsChartAtelier->deleteLater();
    }

    // ----- tableau
    QTableWidget *t = ui->tableAtelier;
    if (t->columnCount() < 8) t->setColumnCount(8);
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
    connect(ui->btnExportPdfAtelier, &QPushButton::clicked, this, &ModuleAtelier::exporterPdf);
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
        if (!a.debut.isValid() || a.fin() < now) continue;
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
    QMessageBox::information(m_fenetre, a->titre,
        QString("<b>%1</b> (%2)<br><br>"
                "<b>Compétition :</b> %3<br>"
                "<b>Début :</b> %4<br>"
                "<b>Fin :</b> %5<br>"
                "<b>Durée :</b> %6<br>"
                "<b>Salle :</b> %7<br>"
                "<b>Capacité :</b> %8 places<br>"
                "<b>Statut :</b> %9<br><br>%10")
            .arg(a->titre.toHtmlEscaped(), a->code(), a->nomCompetition.toHtmlEscaped(),
                 a->debut.toString("dd/MM/yyyy HH:mm"), a->fin().toString("dd/MM/yyyy HH:mm"),
                 texteDuree(a->dureeMin), a->salle.toHtmlEscaped())
            .arg(a->capacite)
            .arg(a->statut(), a->description.toHtmlEscaped()));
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

void ModuleAtelier::majStatistiques()
{
    int annee = ui->fDateAtelier->currentData().toInt();
    if (annee <= 0) annee = QDate::currentDate().year();

    const QDateTime now = QDateTime::currentDateTime();
    QVector<int> parMois(12, 0);
    int nAvenir = 0, nCours = 0, nTermine = 0, capacite = 0;
    for (const InfoAtelier &a : std::as_const(m_filtered)) {
        if (a.debut.isValid() && a.debut.date().year() == annee) parMois[a.debut.date().month() - 1]++;
        const QString s = a.statut(now);
        if (s == "À venir") ++nAvenir;
        else if (s == "En cours") ++nCours;
        else ++nTermine;
        capacite += a.capacite;
    }
    m_graphique->setValeurs(parMois);
    ui->lblStats->setText(QString("📈  Ateliers par mois – %1").arg(annee));
    ui->legAvenir->setText(QString::number(nAvenir));
    ui->legCoursAtelier->setText(QString::number(nCours));
    ui->legTermine->setText(QString::number(nTermine));
    ui->lblMoyenne->setText(m_filtered.isEmpty()
        ? QString("Capacité moyenne : -")
        : QString("Capacité moyenne : %1 places").arg(qRound(double(capacite) / m_filtered.size())));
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
    majTitresFormulaire();
}

void ModuleAtelier::viderFormulaire()
{
    remplirFormulaire(InfoAtelier(), false);
}

void ModuleAtelier::formulairePreRempli()
{
    m_edition = 0;                 // un atelier proposé par l'IA est toujours un nouvel atelier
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
//  Exports (liste filtrée, toutes les pages)
// ====================================================================
void ModuleAtelier::exporterPdf()
{
    if (m_filtered.isEmpty()) {
        message("Aucun atelier à exporter avec ces filtres.", true);
        return;
    }
    QString chemin = QFileDialog::getSaveFileName(m_fenetre, "Exporter la liste en PDF",
                                                  "ateliers-hacktime.pdf", "Document PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive)) chemin += ".pdf";

    const QDateTime now = QDateTime::currentDateTime();
    QString html = "<h2 style=\"color:#0b1b58;\">HackTime - Liste des ateliers</h2>";
    html += QString("<p style=\"color:#65708b;\">%1 atelier(s) - exporté le %2</p>")
                .arg(m_filtered.size()).arg(now.toString("dd/MM/yyyy HH:mm"));
    html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\"><tr>";
    for (const QString &e : QStringList{"ID", "Titre", "Compétition", "Date", "Durée", "Salle", "Capacité", "Statut"})
        html += "<th align=\"left\" bgcolor=\"#1665E8\"><font color=\"#ffffff\">" + e + "</font></th>";
    html += "</tr>";
    for (int i = 0; i < m_filtered.size(); ++i) {
        const InfoAtelier &a = m_filtered.at(i);
        html += QString("<tr bgcolor=\"%1\"><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td><td>%7</td>"
                        "<td>%8</td><td>%9</td></tr>")
                    .arg(i % 2 == 0 ? "#f3f6fc" : "#ffffff", a.code(), a.titre.toHtmlEscaped(),
                         a.nomCompetition.toHtmlEscaped(), a.debut.toString("dd/MM/yyyy HH:mm"),
                         texteDuree(a.dureeMin), a.salle.toHtmlEscaped())
                    .arg(a.capacite)
                    .arg(a.statut(now));
    }
    html += "</table>";

    QPrinter imprimante(QPrinter::HighResolution);
    imprimante.setOutputFormat(QPrinter::PdfFormat);
    imprimante.setOutputFileName(chemin);
    imprimante.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Landscape, QMarginsF(12, 12, 12, 12)));
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&imprimante);
    message("PDF exporté : " + chemin);
}

void ModuleAtelier::exporterExcel()
{
    if (m_filtered.isEmpty()) {
        message("Aucun atelier à exporter avec ces filtres.", true);
        return;
    }
    QString chemin = QFileDialog::getSaveFileName(m_fenetre, "Exporter la liste pour Excel",
                                                  "ateliers-hacktime.csv", "Fichier Excel CSV (*.csv)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".csv", Qt::CaseInsensitive)) chemin += ".csv";

    const QDateTime now = QDateTime::currentDateTime();
    QStringList lignes;
    lignes << QString("ID;Titre;Compétition;Date;Durée (min);Salle;Capacité;Statut;Description");
    for (const InfoAtelier &a : std::as_const(m_filtered))
        lignes << QStringList{champCsv(a.code()), champCsv(a.titre), champCsv(a.nomCompetition),
                              champCsv(a.debut.toString("dd/MM/yyyy HH:mm")), QString::number(a.dureeMin),
                              champCsv(a.salle), QString::number(a.capacite), champCsv(a.statut(now)),
                              champCsv(a.description)}.join(";");

    QFile fichier(chemin);
    if (!fichier.open(QIODevice::WriteOnly)) {
        message("Impossible d'écrire le fichier. Fermez-le dans Excel s'il est ouvert, puis réessayez.", true);
        return;
    }
    fichier.write("\xEF\xBB\xBF");   // BOM UTF-8 : Excel affiche correctement les accents
    fichier.write(lignes.join("\r\n").toUtf8());
    fichier.write("\r\n");
    fichier.close();
    message("Liste exportée pour Excel : " + chemin);
}
