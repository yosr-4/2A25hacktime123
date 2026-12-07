// =====================================================================
//  Module « Gestion des ateliers » : logique de la page pageAteliers de hacktime.ui
//  (CRUD Oracle, recherche, filtres, tri, pagination, KPI, détails, statistiques,
//  exports PDF / Excel). Les widgets de la page portent le suffixe « Atelier »
//  (tableAtelier, searchAtelier, btnSaveAtelier...).
//  Création : HackTime::initAtelier() -> new ModuleAtelier(ui, this)
//  Accès aux données : atelierdata.h (table ATELIER) et Competition::lister().
// =====================================================================
#ifndef ATELIERUI_H
#define ATELIERUI_H

#include "atelierdata.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QVector>
#include <QWidget>

class QEvent;
class QTimer;

namespace Ui { class HackTime; }

// Histogramme « ateliers par mois » (remplace le widget vide statsChartAtelier)
class GraphiqueAtelier : public QWidget
{
public:
    explicit GraphiqueAtelier(QWidget *parent = nullptr);
    void setValeurs(const QVector<int> &parMois);   // 12 valeurs, janvier -> décembre

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<int> m_valeurs;
};

class ModuleAtelier : public QObject
{
    Q_OBJECT

public:
    ModuleAtelier(Ui::HackTime *ihm, QWidget *fenetre);

public slots:
    void recharger();                 // relit la base (aussi appelé à chaque affichage de la page)
    void formulairePreRempli();       // le formulaire a été rempli par l'assistant IA : on repasse en mode « ajout »

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void appliquerFiltres();
    void selectionChangee();
    void enregistrer();
    void viderFormulaire();
    void modifier();
    void supprimer();
    void dupliquer();
    void voirDetails();
    void allerAuProchain();
    void reinitialiserFiltres();
    void pagePrecedente();
    void pageSuivante();
    void exporterPdf();
    void exporterExcel();

private:
    void rafraichir(int idASelectionner = 0);
    void remplirCompetitions();
    void remplirAnnees();
    void remplirTable();
    void majKpis();
    void majStatistiques();
    void afficherDetails(const AtelierIA::InfoAtelier *a);
    void remplirFormulaire(const AtelierIA::InfoAtelier &a, bool enModification);
    void majTitresFormulaire();
    AtelierIA::InfoAtelier lireFormulaire() const;
    QString prochainCode() const;
    int idSelectionne() const;
    const AtelierIA::InfoAtelier *atelierParId(int id) const;
    void selectionnerId(int id);
    void message(const QString &texte, bool erreur = false);

    Ui::HackTime *ui;
    QWidget *m_fenetre;
    GraphiqueAtelier *m_graphique = nullptr;
    QTimer *m_timerMessage = nullptr;
    QString m_sousTitre;

    QList<AtelierIA::InfoAtelier> m_all;
    QList<AtelierIA::InfoAtelier> m_filtered;
    int m_page = 0;
    int m_edition = 0;      // id de l'atelier en cours de modification (0 = ajout)

    static constexpr int LIGNES_PAR_PAGE = 8;
};

#endif // ATELIERUI_H
