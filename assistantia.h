// =====================================================================
//  Moteur de l'assistant IA du module Atelier (sans interface graphique).
//   - construit le contexte à partir d'Oracle (ateliers, compétitions, conflits)
//   - interroge l'API Claude (Anthropic) par HTTPS : QNetworkAccessManager
//   - l'IA ne modifie jamais la base : elle PROPOSE un atelier (outil
//     « proposer_atelier ») et l'organisateur valide
//   - sans clé API / sans réseau : mode hors-ligne (questions simples)
//  Seules les données ATELIER et COMPETITION sont envoyées à l'API
//  (jamais les employés, mots de passe ni participants).
// =====================================================================
#ifndef ASSISTANTIA_H
#define ASSISTANTIA_H

#include "atelierdata.h"

#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

class QNetworkReply;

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

class AssistantEngine : public QObject
{
    Q_OBJECT

public:
    explicit AssistantEngine(QObject *parent = nullptr);

    // ----- configuration (clé : variable d'environnement ANTHROPIC_API_KEY, sinon QSettings)
    static QString cleApi();
    static void enregistrerCleApi(const QString &cle);   // chaîne vide = supprimer
    static QString nomModele();
    static bool iaActive() { return !cleApi().isEmpty(); }

    // ----- contrôle d'une proposition avec les données actuelles d'Oracle
    static void validerProposition(Proposition &p);
    // ----- réponses simples sans IA
    static QString repondreHorsLigne(const QString &question);

    bool occupe() const { return m_reponse != nullptr; }

public slots:
    void poser(const QString &question);
    void nouvelleConversation();

signals:
    void reponse(const QString &texte, bool horsLigne);   // texte en Markdown
    void proposition(const AtelierIA::Proposition &p);
    void erreur(const QString &message);

private slots:
    void surReponseReseau();

private:
    QString construireContexte() const;
    QString promptSysteme() const;
    void annulerDernierMessage();

    QNetworkAccessManager m_reseau;
    QNetworkReply *m_reponse = nullptr;
    QJsonArray m_historique;     // messages {role, content} envoyés à l'API
};

}   // namespace AtelierIA

#endif // ASSISTANTIA_H
