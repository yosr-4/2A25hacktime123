// =====================================================================
//  Moteur de l'assistant IA du module Atelier (sans interface graphique).
//   - construit le contexte à partir d'Oracle (ateliers, compétitions, conflits)
//   - fournisseurs d'IA (choisis dans « ⚙️ Réglages IA ») :
//       * Pollinations : GRATUIT, sans compte ni clé (par défaut). Limite du service : une question
//                        toutes les ~45 s ; l'assistant attend tout seul entre deux questions.
//       * Ollama       : GRATUIT et illimité, l'IA tourne sur votre PC (ollama.com), rien ne sort du PC.
//       * Compatible   : tout service au format OpenAI /v1/chat/completions (Groq, OpenRouter... clé gratuite).
//       * Anthropic    : API Claude (clé payante).
//       * Hors-ligne   : réponses locales simples, aucun réseau.
//   - l'IA ne modifie jamais la base : elle PROPOSE un atelier et l'organisateur valide
//  Seules les données ATELIER et COMPETITION sont envoyées (jamais employés, mots de passe ni participants).
// =====================================================================
#ifndef ASSISTANTIA_H
#define ASSISTANTIA_H

#include "atelierdata.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

class QNetworkReply;
class QTimer;

namespace AtelierIA {

// Atelier proposé par l'IA, vérifié par l'application avant d'être montré
struct Proposition
{
    QString titre, description, salle, nomCompetition;
    int idCompetition = 0;
    int dureeMin = 60;
    int capacite = 30;
    QDateTime debut;
    QStringList erreurs;          // bloquantes (conflit de salle, compétition inconnue...)
    QStringList avertissements;   // informatives (date passée, hors période...)

    QDateTime fin() const { return debut.addSecs(qint64(dureeMin) * 60); }
    InfoAtelier versAtelier() const;
};

// Réglages enregistrés (QSettings « HackTime / AssistantAtelier »)
struct Reglages
{
    QString fournisseur;        // "pollinations", "ollama", "compatible", "anthropic" ou "horsligne" ("" = pas encore choisi)
    QString urlOllama, modeleOllama;
    QString urlCompatible, modeleCompatible, cleCompatible;
    QString modeleAnthropic;
    bool cleAnthropicPresente = false;
};

class AssistantEngine : public QObject
{
    Q_OBJECT

public:
    enum class Mode { HorsLigne, Anthropic, Compatible };

    explicit AssistantEngine(QObject *parent = nullptr);

    // ----- configuration
    static Reglages reglages();
    // cleAnthropic : vide = ne pas toucher à la clé déjà enregistrée
    static void enregistrerReglages(const Reglages &r, const QString &cleAnthropic);
    static QString cleApi();                    // variable ANTHROPIC_API_KEY, sinon QSettings
    static QString fournisseurActif();          // jamais vide : par défaut « pollinations » (gratuit, sans clé)
    static Mode mode();
    static bool iaActive() { return mode() != Mode::HorsLigne; }
    static bool serveurLocal();                 // Ollama : tout reste sur cet ordinateur
    static bool gratuitLimite();                // service gratuit anonyme : une question toutes les ~45 s
    static QString nomModele();                 // modèle du mode actif
    static QString libelleMode();               // texte de l'en-tête de la fenêtre
    static QString urlPollinations();
    static QString modelePollinations();
    static QString urlOllamaParDefaut();
    static QString modeleOllamaParDefaut();

    // ----- contrôle d'une proposition avec les données actuelles d'Oracle
    static void validerProposition(Proposition &p);
    // ----- réponses simples sans IA
    static QString repondreHorsLigne(const QString &question);

    bool occupe() const { return m_reponse != nullptr || m_enAttente; }

public slots:
    void poser(const QString &question);
    void nouvelleConversation();
    void appliquerReglages();     // à appeler après un changement de réglages

signals:
    void reponse(const QString &texte, bool horsLigne);   // texte en Markdown
    void proposition(const AtelierIA::Proposition &p);
    void erreur(const QString &message);
    void statut(const QString &texte);                    // « attente du service gratuit... » (vide = rien à signaler)

private slots:
    void surReponseReseau();
    void tickAttente();

private:
    QString construireContexte(bool compact) const;
    QString promptSysteme(bool avecOutils) const;
    bool utiliseLesOutils() const;
    void lancer();                                        // applique le délai du service gratuit puis envoie
    void demarrerAttente(int secondes, const QString &raison);
    void envoyerMaintenant();
    void envoyerAnthropic();
    void envoyerCompatible(bool avecOutils);
    void traiterAnthropic(const QJsonObject &json);
    void traiterCompatible(const QJsonObject &json);
    void finaliser(QString texte, Proposition prop, bool aProposition, bool tronque);
    void annulerDernierMessage();
    QString texteAttente() const;

    QNetworkAccessManager m_reseau;
    QNetworkReply *m_reponse = nullptr;
    QJsonArray m_historique;     // messages {role, content} de la conversation
    Mode m_modeEnCours = Mode::HorsLigne;
    bool m_sansOutils = false;   // le modèle ne sait pas appeler d'outils : proposition via un bloc JSON

    QElapsedTimer m_dernierEnvoi;
    bool m_dernierEnvoiValide = false;
    int m_tentatives = 0;        // nouvelles tentatives après « limite atteinte »
    bool m_enAttente = false;
    int m_attenteRestante = 0;
    QString m_raisonAttente;
    QTimer *m_minuteurAttente = nullptr;
};

}   // namespace AtelierIA

#endif // ASSISTANTIA_H
