#ifndef EQUIPES_H
#define EQUIPES_H

#include <QMainWindow>
#include <QList>
#include <QString>
#include <QStringList>

class QResizeEvent;
class PorteAccueil;

class QPushButton;
class QTextEdit;
class QFrame;
class QLabel;
class QLineEdit;
class QComboBox;
class QScrollArea;

struct Equipe
{
    int idEquipe = 0;
    int idCompetition = 0;
    int idChef = 0;
    int maxMembres = 0;
    QString nom;
    QString competition;
    QString chef;
    QString membres;
    QString date;
    QString ville;
    QString statut;
    QStringList nomsMembres;
};

QT_BEGIN_NAMESPACE
namespace Ui { class GestionEquipes; }
QT_END_NAMESPACE

class GestionEquipes : public QMainWindow
{
    Q_OBJECT
public:
    explicit GestionEquipes(QWidget *parent = nullptr);
    ~GestionEquipes();

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void chargerPage(int page);
    void onTeamSelected(int row, int column);
    void on_btnAjouter_clicked();
    void filtrerEquipes(const QString &text);
    void filtrerParComboBox();
    void on_btnStatistiques_clicked();
    void ouvrirSmartTeamAdvisor();
    void ouvrirTeamProximity();
    void genererRapportPDF();
    void ouvrirPorteAccueil();

private:
    Ui::GestionEquipes *ui;
    QList<Equipe> toutesLesEquipes;
    QList<Equipe> equipesAffichees;
    int currentPage = 1;
    PorteAccueil *porte = nullptr;

    QFrame *panneauDroit = nullptr;
    QScrollArea *pageScrollArea = nullptr;
    QLineEdit *editNomEquipe = nullptr;
    QLineEdit *editDateEquipe = nullptr;
    QComboBox *comboNouvelleCompetition = nullptr;
    QComboBox *comboNouvelleVille = nullptr;
    QLabel *lblStatTotal = nullptr;
    QLabel *lblStatActives = nullptr;
    QLabel *lblStatCours = nullptr;
    QLabel *lblStatIncompletes = nullptr;
    QLabel *lblDetailNom = nullptr;
    QLabel *lblDetailCompetition = nullptr;
    QLabel *lblDetailChef = nullptr;
    QLabel *lblDetailMembres = nullptr;
    QLabel *lblDetailDate = nullptr;
    QLabel *lblDetailVille = nullptr;
    QLabel *lblDetailStatut = nullptr;

    void initialiserPanneauDroit();
    void actualiserStatistiques();
    void afficherDetailsEquipe(const Equipe &equipe);
    bool chargerEquipesDepuisOracle();
    void ouvrirGestionChef(int idEquipe);
    void ouvrirGestionMembres(int idEquipe, int maxMembres, QPushButton *labelNombre, QTextEdit *listeMembres);
};

#endif // EQUIPES_H