# 🛠️ Section « Gestion des ateliers » (intégrée au projet complet)

Matière principale : **CRUD** de la page Ateliers (table Oracle `ATELIER`). Matières secondaires : **assistant IA**, **Excel**, **statistiques**.
La page est branchée par `HackTime::initAtelier()` (hacktime.cpp) : `ModuleAtelier` (page) + `ModuleAtelierIA` (assistant).

## Fonctionnalités
- **Ajouter / modifier / supprimer / dupliquer** (double-clic = modifier), contrôle de saisie, **détection des conflits de salle**,
  confirmation si la date est hors période de la compétition
- Recherche, filtres (compétition, statut, année), tri, pagination ; cartes KPI ; panneau Détails ; **statut modifiable** (Automatique / À venir / En cours / Terminé)
- **Dépenses / recettes** par atelier, bénéfice et rendement
- 🤖 **Assistant IA** : planning, conflits, propositions d'ateliers (validées par l'utilisateur). **Gratuit et sans clé** par défaut (Pollinations : une question
  toutes les ~45 s, l'assistant attend tout seul) ; **⚙️ Réglages IA** : Ollama (sur le PC), service à clé gratuite, Anthropic (payant) ou hors-ligne.
  Seules les données ATELIER et COMPETITION sont envoyées (jamais employés, participants ni mots de passe).
- 📊 **Ouvrir Excel** : aperçu du classeur (feuilles « Ateliers » et « Bilan par compétition », barre de formule) + bouton **⬇ Télécharger** (.xlsx avec formules)
- 📈 **Statistiques** : fenêtre de cercles (statut, mois, dépenses / recettes par compétition), export PNG

## Fichiers de la section (aucun autre module n'est touché)
`atelierdata.h/.cpp` (accès Oracle) · `atelierui.h/.cpp` (page) · `atelierxlsx.h` (écriture .xlsx) · `atelierapercu.h` (aperçu Excel) ·
`assistantia.h/.cpp` (moteur IA) · `atelierassistant.h/.cpp` (fenêtre de l'assistant). Ils utilisent `Competition::lister()` (competition.h) et `ui_hacktime.h`.

## Base de données : UN seul script
Exécuter **`HACKATHON_COMPLET_AVEC_ATELIER.sql`** dans SQL Developer (connexion `hackathon`, F5). C'est le `HACKATHON_COMPLET.sql` de l'équipe,
**inchangé**, auquel on a ajouté à la fin :
- **PARTIE 4** : `ATELIER.STATUT`, `DEPENSES`, `RECETTES` + contraintes (ajoutées seulement si elles manquent)
- **PARTIE 5** (facultative) : 10 ateliers de démonstration, créés **seulement si la table ATELIER est vide** (`v_demo := FALSE` pour les désactiver)

Ré-exécutable sans risque : rien n'est supprimé, aucune donnée existante n'est modifiée.

## Tester
1. Exécuter le script SQL, puis lancer l'application et se connecter : `adam123` / `adam123` (accès Ateliers) ou `hacktime123` (admin).
2. Page **Atelier** : ajouter / modifier / supprimer ; deux ateliers dans la même salle au même créneau → conflit refusé.
3. Filtres, tri, pagination ; **Ouvrir Excel** → aperçu → **Télécharger** ; **Voir les statistiques** ; **🤖 Assistant IA**.

⚠️ Le chemin du projet ne doit contenir **aucun espace** (`HackTime.pro` intègre le chemin du projet dans le programme : un espace provoque
des erreurs `linker input file not found`).
