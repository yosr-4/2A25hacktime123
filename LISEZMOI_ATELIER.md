# 🛠️ Gestion des ateliers : CRUD + 🤖 Assistant IA

## Ce qui est ajouté
**CRUD complet de la page Ateliers** (table Oracle `ATELIER`), branché sur les widgets déjà présents dans `hacktime.ui` :
- **Ajouter / modifier / supprimer / dupliquer** un atelier (double-clic sur une ligne = modifier)
- **Contrôle de saisie** (titre, compétition, salle, durée, capacité, description ≤ 500) + **détection des conflits de salle** + confirmation si la date est hors période de la compétition
- **Recherche** (barre du haut ou de la liste), **filtres** (compétition, statut, année), **tri**, **pagination** (8 par page)
- **Cartes KPI**, panneau **Détails**, **histogramme par mois**, légende À venir / En cours / Terminé
- **Export PDF** et **Export Excel** (CSV) de la liste filtrée
- La liste se **relit à chaque affichage de la page** (les compétitions créées ailleurs apparaissent)

**Assistant IA** (bouton 🤖 dans l'en-tête) : questions sur le planning, conflits de salle, propositions d'ateliers validées par l'utilisateur.
Mode hors-ligne sans clé API ; pour l'IA : bouton **🔑 Clé API** (clé Anthropic) ou variable `ANTHROPIC_API_KEY`.
Un atelier ajouté par l'assistant apparaît tout de suite dans le tableau ; « Pré-remplir le formulaire » remplit le formulaire de la page.

## Installation (les modules des autres étudiants ne sont pas touchés)
**8 nouveaux fichiers** à copier à côté de `hacktime.cpp` :
`atelierdata.h/.cpp` (accès Oracle) · `atelierui.h/.cpp` (CRUD de la page) · `assistantia.h/.cpp` (moteur IA) · `atelierassistant.h/.cpp` (fenêtre de l'assistant)

**Modifications dans des fichiers existants** (voir `modifications.patch`) :
1. `HackTime.pro` : `network` ajouté à `QT +=` et les 8 fichiers dans SOURCES / HEADERS
2. `hacktime.cpp` : `#include "atelierassistant.h"` et `#include "atelierui.h"` en haut
3. `hacktime.cpp` : corps de `HackTime::initAtelier()` (zone Atelier, vide avant)

`hacktime.ui` et `hacktime.h` ne sont **pas modifiés**. Ensuite : *Construire → Exécuter qmake*, puis *Reconstruire*.

## Tester
1. SQL Developer (connexion `hackathon`) : exécuter `atelier_donnees_demo.sql` (6 ateliers dont **1 conflit volontaire** en Salle 204).
2. Lancer l'application, se connecter avec `adam123` (accès Ateliers) ou `hacktime123` (admin), ouvrir **Atelier**.
3. Ajouter un atelier, en modifier un, en supprimer un ; essayer deux ateliers dans la même salle au même créneau (le conflit bloque l'enregistrement).
4. Filtrer / trier / paginer, tester les exports.
5. 🤖 Assistant IA → « ⚠️ Conflits de salle » (sans clé) ou « 💡 Proposer un atelier » (avec clé).

## Schéma Oracle utilisé (hacktime_commune.sql)
`ATELIER (ID_ATELIER PK, TITRE NOT NULL ≤100, DESCRIPTION ≤500, DATE_ATELIER DATE NOT NULL, DUREE >0 (minutes), SALLE ≤50, CAPACITE >0, ID_COMPETITION NOT NULL → COMPETITION ON DELETE CASCADE)`.
L'ID est calculé par `MAX + 1` (comme le module Compétitions). `DUREE` est interprétée en **minutes**.
Seules les données `ATELIER` et `COMPETITION` sont envoyées à l'API de l'IA (jamais employés, mots de passe ni participants).
