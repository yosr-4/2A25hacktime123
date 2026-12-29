// =====================================================================
//  Module « Gestion des ateliers » : logique de la page pageAteliers de hacktime.ui
//  (CRUD Oracle, recherche, filtres, tri, pagination, KPI, détails, statut modifiable,
//  dépenses / recettes, fenêtre de statistiques en cercles, aperçu Excel .xlsx avec bilan financier et bouton de téléchargement).
//  Les widgets de la page portent le suffixe « Atelier »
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

class QComboBox;
class QDoubleSpinBox;
class QEvent;
class QLabel;
class QPushButton;
class QTimer;

namespace Ui { class HackTime; }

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
    void ouvrirStatistiques();        // fenêtre des statistiques (cercles)
    void exporterExcel();             // ouvre l'aperçu du classeur .xlsx (liste + bilan) ; téléchargement depuis la fenêtre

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
    // widgets ajoutés par le code (absents de hacktime.ui)
    QComboBox *m_statut = nullptr;          // statut modifiable (Automatique / À venir / En cours / Terminé)
    QDoubleSpinBox *m_depenses = nullptr;   // argent dépensé (DT)
    QDoubleSpinBox *m_recettes = nullptr;   // argent gagné (DT)
    QPushButton *m_btnStats = nullptr;      // ouvre la fenêtre des statistiques
    QLabel *m_resumeStats = nullptr;        // résumé sous le titre de la carte « Statistiques »
    QTimer *m_timerMessage = nullptr;
    QString m_sousTitre;

    QList<AtelierIA::InfoAtelier> m_all;
    QList<AtelierIA::InfoAtelier> m_filtered;
    int m_page = 0;
    int m_edition = 0;      // id de l'atelier en cours de modification (0 = ajout)

    static constexpr int LIGNES_PAR_PAGE = 8;
};

#endif // ATELIERUI_H
