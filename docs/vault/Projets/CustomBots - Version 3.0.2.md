---
date: 2026-12-18
type: projet
tags: [evx, custombots, bots, buildfight]
statut: actif
---

# CustomBots - Version 3.0.2

Couche de bots intelligents ajoutée par Evx au gameserver CoreV2 : cerveau à 9 états, combat par classe d'arme, build fight et pont natif pour les bots Phoebe (Chapitre 2 / 12.x).
Version finale : **3.0.2**. Elle inclut le correctif de démarrage serveur packé 12.41 (v3.0.1) et rend les bots visibles dès la première partie (v3.0.2).

## Points clés

- **Cerveau** : 9 états (`None`, `Storm`, `Regroup`, `Hunt`, `Search`, `Loot`, `Harvest`, `TravelToPOI`, `Wander`), décision toutes les 0,20 s, budget 15 ms par frame, jusqu'à 100 bots, mix 40 % moyens / 40 % bons / 20 % élites.
- **Build fight** : 28 patterns, 555 variantes par type, 15 540 combinaisons communes/rares/épiques ; 7 modes de boucle (`None`, `Rush`, `Defense`, `Height`, `Edit`, `Repair`, `Fallback`) et 3 rôles de style (`Box`, `Rush`, `ConeEdit`).
- **Combat** : bandes de portée par arme, riposte ~0,5 s, saut et strafe, pompe → PM, retraite critique sous 40 PV ou sans bouclier, pièges, explosifs, utilitaires.
- **Équipe** : duos par défaut (`team.teamSize` = 2), réanimation hors menace, émotes en zone sûre, noms lisibles uniques.
- **Pont Phoebe 12.x** : prise en main dès l'échauffement (bus, vol, parachute, sol), BT Epic arrêté, reprise au spawn suivant, `testbot` avec loadout.
- **Visibilité première partie** : `bots.count` vaut **20** par défaut dans le code et `bots_config.example.json` ; `CustomBots::GetConfiguredBotCount()` impose ce nombre via `FCoreAthenaBotManager::SetSettings` et force les bots même si le backend a `Force player AIs` désactivé. Mettre `bots.count` à `0` rend la main au panneau admin / backend.
- **Configuration** : `bots_config.json` à côté de `Core.dll` (ou `BOTS_CONFIG_PATH`) ; rechargement à chaud `cheat reloadbotsconfig` / `reloadbots` ; commandes `testbot` et `cheat botsstatus`.
- **Limites connues** : décisions carburant et pouvoirs Marvel non branchées (pas d'API dans le SDK de ce dépôt), règles `12.00/12.10/12.21/12.30` couvertes par réflexion non testées en jeu, comportement complet en match non vérifié ici.

## Liens

- [[Evx - Gameserver]]
- [[Connexion au backend Evx]]
- [[2026-12-18 - Controle backend et bots]]
- [[00 Accueil]]

## Sources / Références

- `Server/CustomBots/` (`CustomBotsConfig.h`, `CustomBotsRuntime.cpp`, `CustomBotsBuildFight.cpp`, `bots_config.example.json`)
- `FortniteGame/Source/FortniteGame/Private/Athena/AI/CoreAthenaBotManager.cpp`, `CoreAthenaBotController.cpp`
- `docs/custom-bots/01_BRAIN_AND_STATES.md` à `06_BUILD_FIGHT.md`, `TEST_VENDREDI.md`
- `docs/plans/PLAN_CUSTOM_BOTS.md`, `CHANGELOG.md`
