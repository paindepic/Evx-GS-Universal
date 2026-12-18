---
date: 2026-12-18
type: projet
tags: [evx, gameserver, fortnite]
statut: actif
---

# Evx - Gameserver

Evx (EvolutionX) est un mod communautaire de **CoreV2** (PongooDev) pour Fortnite : un gameserver qui tourne dans l'exe du jeu, plus un client et un redirect HTTP.
Version courante : **3.0.2** (CustomBots, 18 décembre 2026). Compatible builds x64 1.1+ (cible vérifiée 12.41).

## Points clés

- Trois DLL construites par `Evx.sln` : `Core.dll` (serveur), `CoreClient.dll`, `CoreRedirect.dll` ; le launcher CoreV2 garde ces noms.
- Règles de travail dans `AGENTS.md` (copie Evx de CoreV2) : code à la place et au nom d'Epic, déclencheur du jeu, aucun sondage, aucun hook sur code moteur intact, finders additifs pour ne pas casser 1.1+.
- Vérification : compilation Release x64 MSVC 2022 (CI Windows) + boot headless sur un port backend de test (jamais 5595) ; tests purs CustomBots avec `bash tools/tests/custombots/run_tests.sh`.
- Connexion backend : voir [[Connexion au backend Evx]].
- Couche bots : voir [[CustomBots - Version 3.0.2]].
- Builds suivis : 10.40, 12.41 (Chapitre 2 S2), 13.40 (C2 S3), 14.30/14.60 (C2 S4) — voir `docs/C2S3_C2S4_SUPPORT.md`.

## Liens

- [[CustomBots - Version 3.0.2]]
- [[Connexion au backend Evx]]
- [[Regles et methode CoreV2]]
- [[00 Accueil]]

## Sources / Références

- `README.md`, `AGENTS.md`, `CHANGELOG.md`
- `docs/custom-bots/01_BRAIN_AND_STATES.md` à `06_BUILD_FIGHT.md`, `docs/custom-bots/TEST_VENDREDI.md`
- `docs/agents/` (finders, reverse engineering, boot headless, crashs)
