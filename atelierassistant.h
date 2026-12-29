// =====================================================================
//  Module « Assistant IA » de la gestion des ateliers.
//  - ModuleAtelierIA : s'accroche à la page pageAteliers de hacktime.ui en
//    ajoutant UN bouton « 🤖 Assistant IA » dans l'en-tête (aucun widget
//    existant n'est modifié, hacktime.ui n'est pas touché).
//    Création : HackTime::initAtelier() -> new ModuleAtelierIA(ui, this)
//  - DialogAssistantAtelier : la fenêtre de discussion.
//  Signaux ateliersModifies() et formulairePreRempli() : reliés au module
//  ModuleAtelier (atelierui.h) dans HackTime::initAtelier().
// =====================================================================
#ifndef ATELIERASSISTANT_H
#define ATELIERASSISTANT_H

#include "assistantia.h"

#include <QDialog>
#include <QList>
#include <QObject>
#include <QPair>

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;

namespace Ui { class HackTime; }

class DialogAssistantAtelier : public QDialog
{
    Q_OBJECT

public:
    explicit DialogAssistantAtelier(QWidget *parent = nullptr);

signals:
    void preRemplirDemande(const AtelierIA::Proposition &p);
    void ateliersModifies();

private slots:
    void envoyer();
    void surReponse(const QString &texte, bool horsLigne);
    void surErreur(const QString &message);
    void surProposition(const AtelierIA::Proposition &p);
    void reglagesIA();
    void surStatut(const QString &texte);
    void nouvelleConversation();
    void ajouterALaBase();
    void preRemplir();
    void ignorerProposition();

private:
    enum Type { Utilisateur, Assistant, Erreur, Info };

    void construireInterface();
    void ajouterMessage(Type type, const QString &corpsHtml);
    void rafraichirChat();
    void majEtat();
    void afficherCarte(const AtelierIA::Proposition &p);
    void bienvenue();
    void attente(bool actif);

    AtelierIA::AssistantEngine *m_engine = nullptr;
    QTextBrowser *m_chat = nullptr;
    QLineEdit *m_saisie = nullptr;
    QPushButton *m_btnEnvoyer = nullptr;
    QPushButton *m_btnCle = nullptr;
    QPushButton *m_btnNouvelle = nullptr;
    QLabel *m_etat = nullptr;
    QFrame *m_carte = nullptr;
    QLabel *m_carteTexte = nullptr;
    QPushButton *m_btnAjouter = nullptr;
    QPushButton *m_btnPre = nullptr;
    QPushButton *m_btnIgnorer = nullptr;
    QList<QPushButton *> m_puces;

    QList<QPair<Type, QString>> m_messages;
    bool m_attente = false;
    QString m_texteAttente;      // « attente du service gratuit... » (vide : texte par défaut)
    AtelierIA::Proposition m_prop;
    bool m_aProp = false;
};

class ModuleAtelierIA : public QObject
{
    Q_OBJECT

public:
    ModuleAtelierIA(Ui::HackTime *ihm, QWidget *fenetre);

signals:
    void ateliersModifies();         // un atelier a été ajouté par l'assistant : relire la liste
    void formulairePreRempli();      // l'assistant a rempli le formulaire « Ajouter un atelier »

private slots:
    void ouvrir();
    void preRemplirFormulaire(const AtelierIA::Proposition &p);

private:
    Ui::HackTime *ui;
    QWidget *m_fenetre;
    DialogAssistantAtelier *m_dialog = nullptr;
};

#endif // ATELIERASSISTANT_H
