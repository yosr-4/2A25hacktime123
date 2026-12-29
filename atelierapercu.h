// =====================================================================
//  Aperçu d'un classeur Excel dans une fenêtre, avec un petit bouton « Télécharger ».
//  Header seul (comme atelierxlsx.h) : rien à ajouter dans la liste SOURCES du .pro.
//
//  La fenêtre affiche les mêmes feuilles que le futur fichier .xlsx : lettres de colonnes (A, B, C...),
//  numéros de ligne, onglets de feuilles en bas, barre de formule (clic sur une cellule = sa formule),
//  mêmes formats (1 234,50 DT / 12,5 %) et mêmes couleurs (vert = rentable, rouge = déficitaire).
//  Rien n'est écrit sur le disque tant que l'utilisateur ne clique pas sur « Télécharger ».
// =====================================================================
#ifndef ATELIERAPERCU_H
#define ATELIERAPERCU_H

#include "atelierxlsx.h"

#include <QBrush>
#include <QColor>
#include <QDialog>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>
#include <functional>

namespace AtelierXlsx {

// Texte affiché dans une cellule, avec les mêmes formats que le fichier .xlsx
inline QString texteAffiche(const Cellule &c)
{
    static const QLocale fr(QLocale::French);
    if (!detail::estNombre(c.valeur)) return c.valeur.toString();
    const double v = c.valeur.toDouble();
    switch (c.style) {
    case Montant:
    case TotalMontant:
        return fr.toString(v, 'f', 2) + " DT";
    case Pourcent:
    case TotalPourcent:
        return fr.toString(v * 100.0, 'f', 1) + "%";
    default:
        return v == std::floor(v) ? QString::number(qlonglong(v)) : fr.toString(v, 'f', 2);
    }
}

// remplit un tableau avec une feuille (mise en forme comme dans le classeur)
inline void remplirTableauApercu(QTableWidget *t, const Feuille &f)
{
    int nbCol = int(f.largeurs.size());
    for (const QList<Cellule> &l : f.lignes) nbCol = std::max(nbCol, int(l.size()));

    t->setColumnCount(nbCol);
    t->setRowCount(int(f.lignes.size()));
    QStringList lettres;
    for (int c = 0; c < nbCol; ++c) lettres << detail::nomColonne(c);
    t->setHorizontalHeaderLabels(lettres);    // les lignes sont numérotées 1, 2, 3... comme dans Excel
    for (int c = 0; c < nbCol; ++c) {
        const int car = c < f.largeurs.size() ? f.largeurs[c] : 12;
        t->setColumnWidth(c, car * 7 + 14);   // largeur en caractères -> pixels
    }

    // colonnes colorées comme la mise en forme conditionnelle du classeur
    int colBenefice = -1, colVerdict = -1;
    if (!f.lignes.isEmpty()) {
        for (int c = 0; c < f.lignes.first().size(); ++c) {
            const QString titre = f.lignes.first()[c].valeur.toString();
            if (titre == "Bénéfice") colBenefice = c;
            if (titre == "Verdict") colVerdict = c;
        }
    }

    for (int r = 0; r < f.lignes.size(); ++r) {
        const QList<Cellule> &ligne = f.lignes[r];
        for (int c = 0; c < nbCol; ++c) {
            const Cellule cel = c < ligne.size() ? ligne[c] : Cellule(QString());
            auto *it = new QTableWidgetItem(texteAffiche(cel));
            const bool nombre = detail::estNombre(cel.valeur);
            // pour la barre de formule : formule, et valeur brute
            it->setData(Qt::UserRole, cel.formule);
            it->setData(Qt::UserRole + 1, nombre ? QString::number(cel.valeur.toDouble(), 'g', 15) : cel.valeur.toString());

            Qt::Alignment al = nombre ? (Qt::AlignRight | Qt::AlignVCenter) : (Qt::AlignLeft | Qt::AlignVCenter);
            QFont police = it->font();
            switch (cel.style) {
            case Entete:
                it->setBackground(QColor("#2563EB"));
                it->setForeground(QColor("#FFFFFF"));
                police.setBold(true);
                al = Qt::AlignCenter;
                break;
            case TotalTexte:
            case TotalMontant:
            case TotalPourcent:
                it->setBackground(QColor("#E8EEF8"));
                police.setBold(true);
                break;
            case Centre:
                al = Qt::AlignCenter;
                break;
            default:
                break;
            }

            if (r > 0 && c == colBenefice && nombre) {              // bénéfice : vert si > 0, rouge si < 0
                const double v = cel.valeur.toDouble();
                if (v > 0) { it->setForeground(QColor("#16A34A")); police.setBold(true); }
                else if (v < 0) { it->setForeground(QColor("#D92D20")); police.setBold(true); }
            }
            if (r > 0 && c == colVerdict) {                         // verdict : vert / rouge / orange
                const QString v = cel.valeur.toString();
                if (v == "Rentable") { it->setForeground(QColor("#16A34A")); police.setBold(true); }
                else if (v == "Déficitaire") { it->setForeground(QColor("#D92D20")); police.setBold(true); }
                else if (v == "Équilibré") { it->setForeground(QColor("#B54708")); police.setBold(true); }
            }
            it->setFont(police);
            it->setTextAlignment(al);
            t->setItem(r, c, it);
        }
    }
}

// Ouvre la fenêtre d'aperçu (bloquante). notifier(texte, erreur) : message à afficher dans la page appelante.
inline void afficherApercu(QWidget *parent, const QList<Feuille> &feuilles, const QString &nomFichier,
                           const QString &resume, const std::function<void(const QString &, bool)> &notifier = nullptr)
{
    QDialog dlg(parent);
    dlg.setWindowTitle("Aperçu Excel - " + nomFichier);
    dlg.setWindowFlags(dlg.windowFlags() | Qt::WindowMinMaxButtonsHint);
    dlg.resize(1100, 660);
    dlg.setStyleSheet(
        "QDialog{background-color:#F3F6FB;}"
        "QWidget{font-family:'Segoe UI','Inter','Noto Sans',sans-serif;font-size:13px;color:#1B2A4A;}"
        "QFrame#barre{background-color:white;border:none;border-bottom:1px solid #E4EAF4;}"
        "QLabel#iconeFichier{background-color:#E6F7EE;border-radius:10px;font-size:20px;}"
        "QLabel#nomFichier{font-size:15px;font-weight:700;color:#0B1630;}"
        "QLabel#resume{color:#6B7A99;font-size:12px;}"
        "QPushButton#btnTelecharger{background-color:#1665E8;color:white;border:none;border-radius:7px;"
        "padding:5px 14px;font-weight:600;font-size:12px;}"
        "QPushButton#btnTelecharger:hover{background-color:#0F52C2;}"
        "QPushButton#btnFermer{background-color:white;color:#1B2A4A;border:1px solid #D9E1EE;border-radius:7px;"
        "padding:6px 18px;font-weight:600;}"
        "QPushButton#btnFermer:hover{border-color:#1665E8;color:#1665E8;}"
        "QFrame#barreFormule{background-color:#F8FAFD;border:none;border-bottom:1px solid #E4EAF4;}"
        "QLabel#refCellule{background-color:white;border:1px solid #D9E1EE;border-radius:4px;padding:3px 8px;font-weight:600;}"
        "QLabel#fx{color:#6B7A99;font-style:italic;font-weight:700;}"
        "QLineEdit#champFormule{background-color:white;border:1px solid #D9E1EE;border-radius:4px;padding:3px 8px;}"
        "QTabWidget::pane{border:none;border-top:1px solid #D4DAE6;}"
        "QTabBar::tab{background-color:#E8EEF8;color:#1B2A4A;padding:7px 18px;border:1px solid #D4DAE6;"
        "border-top:none;margin-right:2px;}"
        "QTabBar::tab:selected{background-color:white;color:#16A34A;font-weight:700;}"
        "QTableWidget{background-color:white;gridline-color:#D4DAE6;border:none;"
        "selection-background-color:#DCE8FD;selection-color:#0B1630;}"
        "QHeaderView::section{background-color:#F1F3F7;color:#4A5568;border:none;border-right:1px solid #D4DAE6;"
        "border-bottom:1px solid #D4DAE6;padding:4px;font-weight:600;}"
        "QScrollBar:vertical{background:transparent;width:12px;}"
        "QScrollBar::handle:vertical{background:#CBD5E8;border-radius:5px;min-height:30px;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
        "QScrollBar:horizontal{background:transparent;height:12px;}"
        "QScrollBar::handle:horizontal{background:#CBD5E8;border-radius:5px;min-width:30px;}"
        "QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal{width:0;}");

    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ----- barre du haut : nom du fichier + petit bouton « Télécharger »
    auto *barre = new QFrame;
    barre->setObjectName("barre");
    auto *bl = new QHBoxLayout(barre);
    bl->setContentsMargins(18, 12, 18, 12);
    bl->setSpacing(12);
    auto *icone = new QLabel("📊");
    icone->setObjectName("iconeFichier");
    icone->setAlignment(Qt::AlignCenter);
    icone->setFixedSize(42, 42);
    auto *titres = new QVBoxLayout;
    titres->setSpacing(1);
    auto *lblNom = new QLabel(nomFichier);
    lblNom->setObjectName("nomFichier");
    auto *lblResume = new QLabel(resume);
    lblResume->setObjectName("resume");
    titres->addWidget(lblNom);
    titres->addWidget(lblResume);
    auto *btnTelecharger = new QPushButton("⬇  Télécharger");
    btnTelecharger->setObjectName("btnTelecharger");
    btnTelecharger->setCursor(Qt::PointingHandCursor);
    btnTelecharger->setFixedHeight(30);
    btnTelecharger->setToolTip("Enregistrer ce classeur sur l'ordinateur (.xlsx)");
    bl->addWidget(icone);
    bl->addLayout(titres);
    bl->addStretch();
    bl->addWidget(btnTelecharger);
    racine->addWidget(barre);

    // ----- barre de formule (comme Excel)
    auto *barreFormule = new QFrame;
    barreFormule->setObjectName("barreFormule");
    auto *fl = new QHBoxLayout(barreFormule);
    fl->setContentsMargins(18, 6, 18, 6);
    fl->setSpacing(8);
    auto *refCellule = new QLabel;
    refCellule->setObjectName("refCellule");
    refCellule->setFixedWidth(64);
    auto *fx = new QLabel("fx");
    fx->setObjectName("fx");
    auto *champFormule = new QLineEdit;
    champFormule->setObjectName("champFormule");
    champFormule->setReadOnly(true);
    champFormule->setPlaceholderText("Cliquez sur une cellule pour voir sa valeur ou sa formule");
    fl->addWidget(refCellule);
    fl->addWidget(fx);
    fl->addWidget(champFormule, 1);
    racine->addWidget(barreFormule);

    // ----- feuilles (onglets en bas, comme Excel)
    auto *onglets = new QTabWidget;
    onglets->setTabPosition(QTabWidget::South);
    onglets->setDocumentMode(true);

    auto majFormule = [refCellule, champFormule](QTableWidget *t, int r, int c) {
        if (!t || r < 0 || c < 0) {
            refCellule->clear();
            champFormule->clear();
            return;
        }
        refCellule->setText(detail::nomColonne(c) + QString::number(r + 1));
        QTableWidgetItem *it = t->item(r, c);
        const QString formule = it ? it->data(Qt::UserRole).toString() : QString();
        const QString brut = it ? it->data(Qt::UserRole + 1).toString() : QString();
        champFormule->setText(formule.isEmpty() ? brut : "=" + formule);
    };

    for (const Feuille &f : feuilles) {
        auto *t = new QTableWidget;
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);   // aperçu : lecture seule
        t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->setShowGrid(true);
        t->verticalHeader()->setDefaultSectionSize(26);
        t->verticalHeader()->setFixedWidth(42);
        t->horizontalHeader()->setHighlightSections(false);
        t->verticalHeader()->setHighlightSections(false);
        remplirTableauApercu(t, f);
        QObject::connect(t, &QTableWidget::currentCellChanged, &dlg,
                         [t, majFormule](int r, int c, int, int) { majFormule(t, r, c); });
        onglets->addTab(t, f.nom);
    }
    QObject::connect(onglets, &QTabWidget::currentChanged, &dlg, [onglets, majFormule](int i) {
        auto *t = qobject_cast<QTableWidget *>(onglets->widget(i));
        if (t) majFormule(t, t->currentRow(), t->currentColumn());
    });
    racine->addWidget(onglets, 1);

    // ----- pied de fenêtre : état du téléchargement + Fermer
    auto *pied = new QHBoxLayout;
    pied->setContentsMargins(18, 8, 18, 10);
    auto *statut = new QLabel("Aperçu : rien n'est enregistré tant que vous ne cliquez pas sur « Télécharger ».");
    statut->setStyleSheet("color:#6B7A99;");
    statut->setOpenExternalLinks(true);
    auto *btnFermer = new QPushButton("Fermer");
    btnFermer->setObjectName("btnFermer");
    btnFermer->setAutoDefault(false);
    btnFermer->setCursor(Qt::PointingHandCursor);
    pied->addWidget(statut, 1);
    pied->addWidget(btnFermer);
    racine->addLayout(pied);

    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(btnTelecharger, &QPushButton::clicked, &dlg, [&dlg, &feuilles, nomFichier, statut, notifier]() {
        QString dossier = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (dossier.isEmpty()) dossier = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        QString chemin = QFileDialog::getSaveFileName(&dlg, "Télécharger le classeur Excel",
                                                      dossier + "/" + nomFichier, "Classeur Excel (*.xlsx)");
        if (chemin.isEmpty()) return;
        if (!chemin.endsWith(".xlsx", Qt::CaseInsensitive)) chemin += ".xlsx";

        QString err;
        if (!ecrire(chemin, feuilles, &err)) {
            statut->setStyleSheet("color:#D92D20;font-weight:600;");
            statut->setText("⚠️ Impossible d'écrire le fichier (" + err.toHtmlEscaped()
                            + "). Fermez-le dans Excel s'il est ouvert, puis réessayez.");
            if (notifier) notifier("Impossible d'écrire le fichier Excel : " + err, true);
            return;
        }
        statut->setStyleSheet("color:#16A34A;font-weight:600;");
        statut->setText("✅ Classeur téléchargé : " + chemin.toHtmlEscaped() + " &nbsp;—&nbsp; <a href=\""
                        + QUrl::fromLocalFile(chemin).toString() + "\">Ouvrir le fichier</a>");
        if (notifier) notifier("Classeur Excel téléchargé : " + chemin, false);
    });

    if (QTableWidget *premier = qobject_cast<QTableWidget *>(onglets->widget(0))) {
        premier->setCurrentCell(0, 0);
        majFormule(premier, 0, 0);
    }
    dlg.exec();
}

}   // namespace AtelierXlsx

#endif // ATELIERAPERCU_H
