#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QLabel>
#include <QHBoxLayout>
#include <QSoundEffect>
#include <QEvent>
#include <QList>
#include "participant.h"

class AlerteSonore;
class SonnerieCompetitions;
class QCheckBox;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onAjouterParticipantClicked();
    void onModifierParticipantClicked(int row);
    void onVoirParticipantClicked(int row);
    void onSupprimerParticipantClicked(int row);
    void exporterPdf();
    void exporterExcel();
    void onPageClicked();
    void onPrevPageClicked();
    void onNextPageClicked();

private:
    Ui::MainWindow *ui;

    QTableWidget *table = nullptr;
    QLabel *lblActifs = nullptr;
    QLabel *lblNouveaux = nullptr;
    QLabel *logoLabel = nullptr;
    QHBoxLayout *paginationLayout = nullptr;
    QSoundEffect *clickSound = nullptr;

    QList<InfoParticipant> m_liste;     // participants actuellement affichés (après recherche et tri)

    int nouveauxInscritsCount = 0;
    int currentPage = 1;
    int itemsPerPage = 5;

    void setupCustomUi();
    int ligneSelectionnee() const;
    const InfoParticipant *participantDeLigne(int row) const;
    void setupSoundEffects();
    void playClickSound();
    void setupLogoAnimation();
    QWidget* createActionButtonsWidget(int row);
    void updateCounters();
    void chargerDonneesSQL();
    void showPage(int page);
    void updatePagination();
    void applyStyleSheet();

    // ---- Demi-scénario Arduino : alerte sonore d'engagement (participantalerte.h) ----
    AlerteSonore *alerte = nullptr;
    SonnerieCompetitions *sonnerie = nullptr;        // scénario : sonnerie des compétitions
    QLabel *lblAlerteEtat = nullptr;
    QLabel *lblAlerteBilan = nullptr;
    QLabel *lblAlerteMessage = nullptr;
    QCheckBox *chkSonAuto = nullptr;
    void creerCarteAlerte();
    void majCarteAlerte();
    void ouvrirSonnerie();
    void alerteEngagement();                      // bilan Oracle -> son du buzzer
    void alerteAutomatique(int type);             // 0 = ajout, 1 = validation, 2 = relances
};

#endif // MAINWINDOW_H