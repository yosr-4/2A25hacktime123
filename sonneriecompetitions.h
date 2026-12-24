#ifndef SONNERIECOMPETITIONS_H
#define SONNERIECOMPETITIONS_H

// =====================================================================
//  Demi-scénario Arduino (OUTPUT, Qt -> Arduino) : « Sonnerie des compétitions »
//
//  Le planning est lu dans Oracle (tables COMPETITION + PLANNING du module de Yousser) :
//    date du jour N = DATE_DEBUT de la compétition + (N - 1),  HEURE_DEBUT / HEURE_FIN = "HH:MM".
//  Un chronomètre (QTimer, 1 seconde) compare l'heure actuelle à ce planning :
//    - au DÉBUT d'un créneau  -> lettre 'D' -> le buzzer fait 1 bip long et aigu
//    - à la FIN   d'un créneau -> lettre 'F' -> le buzzer fait 2 bips courts et graves
//  Mode TEST : un faux créneau « début dans 5 s, fin dans 10 s » (sans toucher à la base).
//  Programme de la carte : arduino/sonnerie_competitions/sonnerie_competitions.ino
// =====================================================================

#include <QDateTime>
#include <QDialog>
#include <QElapsedTimer>
#include <QWidget>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include "participantalerte.h"

class QLabel;
class QProgressBar;
class QTableWidget;
class QCheckBox;
class QTimer;
class QLineEdit;
class QComboBox;
class QDateTimeEdit;
class QDateEdit;
class QTimeEdit;

struct Creneau
{
    QString competition;
    QString activite;
    QString salle;
    QString type = "TRAVAIL";     // TYPE_ACTIVITE du planning (module Compétitions)
    QDateTime debut;
    QDateTime fin;
    bool test = false;
    bool manuel = false;          // créneau saisi à la main dans l'interface (gardé entre deux lancements)
    QString cle() const { return competition + "|" + debut.toString(Qt::ISODate) + "|" + fin.toString(Qt::ISODate); }
};

struct EtatChrono
{
    enum Type { Aucun, AvantDebut, EnCours } type = Aucun;
    Creneau creneau;
    qint64 secondes = 0;        // secondes restantes avant le prochain événement (début ou fin)
    qint64 duree = 0;           // durée totale du créneau (si EnCours)
};

class SonnerieCompetitions : public QObject
{
    Q_OBJECT

public:
    explicit SonnerieCompetitions(AlerteSonore *buzzer, QObject *parent = nullptr);

    int chargerPlanning();                               // lit Oracle, retourne le nombre de créneaux
    void ajouterCreneau(const Creneau &c);               // (utilisé aussi par les tests)
    void lancerTest(int secDebut = 5, int secFin = 10, const QString &type = "TRAVAIL");  // faux créneau : début dans 5 s, fin dans 10 s
    void arreterTest();
    void ajouterManuel(const Creneau &c);                // créneau choisi par l'utilisateur (sauvegardé)
    bool supprimer(const Creneau &c);                    // supprime un créneau manuel ou de test
    void setActive(bool v);                              // false = PAUSE : le temps s'arrête, le buzzer joue le son 'P' ; true = reprise
    bool active() const { return !m_pause; }
    QStringList nomsCompetitions() const;                // noms des compétitions de la base (liste du formulaire)
    void jouer(bool debut, const QString &type = "TRAVAIL");                              // joue le son de début ('D') ou de fin ('F')
    void setHorloge(std::function<QDateTime()> h) { m_horloge = h; }
    QDateTime maintenant() const { return m_pause ? m_figee : reel().addMSecs(-m_decalageMs); }   // temps du chronomètre (s'arrête en pause)
    QDateTime reel() const { return m_horloge ? m_horloge() : QDateTime::currentDateTime(); }

    QList<Creneau> creneaux() const;                     // triés par heure de début
    EtatChrono etat() const;
    AlerteSonore *buzzer() const { return m_buzzer; }
    QString derniereSonnerie() const { return m_derniere; }
    QString messageDb() const { return m_messageDb; }
    int nbSonneries() const { return m_nbSonneries; }
    void verifier();                                     // appelée chaque seconde (public pour les tests)

    static QString formater(qint64 secondes);            // 3725 -> "01:02:05"
    static QString texteEtat(const EtatChrono &e);

signals:
    void tic();                                          // chaque seconde : rafraîchir l'affichage
    void sonnerie(bool debut, const QString &texte);     // un son vient d'être envoyé au buzzer
    void planningChange();

private:
    AlerteSonore *m_buzzer;
    QList<Creneau> m_db;
    QList<Creneau> m_test;
    QList<Creneau> m_manuel;
    void relirePlanning();                               // suit les modifications du planning
    int m_secondes = 0;
    void sauverManuels() const;
    void chargerManuels();
    QSet<QString> m_deja;
    QTimer *m_timer;
    bool m_pause = false;
    QDateTime m_figee;
    qint64 m_decalageMs = 0;
    QString m_derniere;
    QString m_messageDb;
    int m_nbSonneries = 0;
    std::function<QDateTime()> m_horloge;
};

// ---------------------------------------------------------------------
//  Chronomètre animé : anneau de progression, halo qui pulse, ondes à chaque sonnerie
// ---------------------------------------------------------------------
class ChronoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ChronoWidget(QWidget *parent = nullptr);
    void setEtat(const EtatChrono &e);
    void flash(bool debut);                              // onde animée au moment de la sonnerie
    void setPause(bool p) { m_pause = p; update(); }     // chronomètre en pause (sonnerie arrêtée)
    bool enPause() const { return m_pause; }
    QSize sizeHint() const override { return QSize(340, 340); }

signals:
    void clique();                                       // clic sur le chronomètre : pause / reprise

protected:
    void mousePressEvent(QMouseEvent *) override { emit clique(); }
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    EtatChrono m_etat;
    double m_frac = 0.0;          // fraction affichée (animée)
    double m_cible = 0.0;
    QElapsedTimer m_horloge;      // temps depuis le début de la seconde affichée
    QElapsedTimer m_depuisFlash;
    QElapsedTimer m_vie;
    bool m_flashDebut = true;
    bool m_flashActif = false;
    bool m_pause = false;
    qint64 m_derniereSec = -1;
    QTimer *m_anim;
};

// ---------------------------------------------------------------------
//  Fenêtre : chronomètre, planning, choix manuel des heures, boutons de test
// ---------------------------------------------------------------------
class FenetreSonnerie : public QDialog
{
    Q_OBJECT
public:
    FenetreSonnerie(SonnerieCompetitions *s, QWidget *parent = nullptr);

private:
    void rafraichir();
    void remplirTable();
    void ajouterManuel();
    void supprimerSelection();

    SonnerieCompetitions *m_s;
    QLabel *m_etatBuzzer;
    QLabel *m_journal;
    ChronoWidget *m_chrono;
    QTableWidget *m_table;
    QCheckBox *m_chkAuto;
    QComboBox *m_nom;
    QDateEdit *m_dateDebut;
    QTimeEdit *m_heureDebut;
    QDateEdit *m_dateFin;
    QTimeEdit *m_heureFin;
    QComboBox *m_type;
    QList<Creneau> m_lignes;
};

#endif // SONNERIECOMPETITIONS_H
