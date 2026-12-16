# 05 — Escouade, commandes de debug et outils

Code : `CustomBotsTeam.h/.cpp`, `CustomBotsRuntime.h/.cpp` et
`UFortCheatManager::TestBot` (`FortCheatManager.cpp`). Paramètres : section
`team` de `bots_config.json`, plus `debug`, `bots.maxSpawnsPerTick` et
`team.testBotCommandEnabled`.

## 1. Escouade et regroupement

### 1.1 Source de l'identité d'escouade

- `SquadId` : `AFortPlayerStateAthena::SquadId` (membre réfléchi, vérifié par
  `AFortPlayerStateAthena::HasSquadId()`).
- Côté Core, `FCoreAthenaBotController::GetSquad()` retourne l'escouade
  (0 sans escouade) et `FCoreAthenaBotManager::TeammatesOf(Bot)` retourne les
  coéquipiers de la même escouade encore vivants ; `PlayerTeammatesOf(Bot)`
  ajoute les coéquipiers joueurs dans une escouade mixte.
- Dans une grande équipe (Teams of 20, 50v50), l'escouade est le sous-groupe
  de 4 et non l'équipe de 20 : `HasSquadsInTeams()` côté manager.

### 1.2 Regroupement

`IsInsideRegroupRadius(SelfLocation, LeaderLocation, Radius)` :
`Dx² + Dy² <= Radius²` (2D). Défaut `regroupRadius = 2500 uu` (25 m). Le
snapshot marque `bSquadSeparated` dès qu'un coéquipier vivant (bot ou joueur)
est à plus de 25 m. Le cerveau passe alors en `Regroup` (priorité 2, doc 01) :
le bot se dirige vers le chef d'escouade ou le centroïde des coéquipiers,
saute par-dessus les obstacles bas et ne s'arrête pas pour du loot au passage.

Le contrôleur de base possède déjà `StayWithTeam` et
`GetSquadLeash`/`GetSquadMapMarker` : le regroupement se branche dessus.

## 2. Réanimation après nettoyage (rayon 50 m)

- `IsReviveCandidateInRange(SelfLocation, DownedLocation, Radius)` :
  distance 3D² ≤ Radius². Défaut `reviveSearchRadius = 5000 uu` (50 m).
- Un coéquipier est candidat s'il est DBNO (`IsDBNO()` ou `bIsDBNO` pour un
  joueur) et qu'il n'y a plus d'ennemi menaçant (nettoyage) : aucun ennemi
  visible dans le cône, aucun dégât dans les 2 s (`IsUnderThreat`).
- Séquence : état `Regroup` (ou `Revive` côté contrôleur), approche jusqu'à
  portée d'interaction, lancement de la réanimation avec
  `AFortPlayerControllerAthena::ServerDBNOReviveStarted` / l'interaction
  DBNO, interruption si un ennemi arrive ou si la cible meurt.
- Le contrôleur de base fournit `ReviveTeammate`, `Downed`, `IsReviving`,
  `BeginReviveInteraction`, `EndReviveInteraction` ; le module fournit le
  filtre de portée et la priorité.
- Plusieurs candidats dans 50 m : le plus proche d'abord, à égalité le bot le
  plus proche du chef d'escouade.

## 3. Emotes humaines après une élimination

`CanEmoteAfterElimination(Now, LastCombatTime, NearestEnemyDistance,
DistanceToSafeZoneEdge, bHasSafeZone, EmoteSafeDistance, EmoteCombatQuietTime)` :

```text
si Now - LastCombatTime < emoteCombatQuietTime (défaut 4 s) -> false
si NearestEnemyDistance >= 0 et NearestEnemyDistance < emoteSafeDistance (4500 = 45 m) -> false
si une zone existe et DistanceToSafeZoneEdge < 0 (hors du cercle) -> false
sinon -> true
```

Le contrôleur de base déclenche `bDanceOnKill` après une élimination
(`OnPossesedPawnDied`/`AddKill`) avec une probabilité de 0,50 ; `PlayEmote`
joue l'émote de danse. Le module remplace le tirage purement aléatoire par la
condition ci-dessus : émote seulement si la zone est sûre (aucun ennemi à
moins de 45 m, pas dans la tempête) et le combat est retombé depuis
`emoteCombatQuietTime`. La durée d'émote reste 3 s (valeur du contrôleur).

## 4. Commande console / chat `testbot`

`cheat testbot` fait apparaître **1 bot armé** juste devant le joueur :
`UFortCheatManager::TestBot` est associé à l'alias `testbot` dans la table
`CoreCommands` de `AFortPlayerController::RunServerCheat`
(`FortPlayerController.cpp`).

Comportement :

- Refuse si `team.testBotCommandEnabled` est faux, s'il n'y a pas de match
  Battle Royale ou pas de pawn vivant.
- Sur les builds à bots natifs Epic (Chapitre 2, 11.00+), appelle
  `SpawnBot(FString())` (un bot du mutateur Phoebe apparaît autour du joueur)
  puis `GivePhoebeTestBotLoadout` sur son pawn :
  - ses armes natives (hors pioche) sont retirées et remplacées par le fusil
    d'assaut et la pompe, chargés et placés dans ses emplacements, le fusil
    en main (`AFortAthenaAIBotController::SwapGrantedItems`) ;
  - 300 munitions de réserve par arme, 3 Medkits et 6 Bandages sont ajoutés
    à son `AFortInventory` (`CreateTemporaryItemInstanceBP` +
    `AddWorldItem`), ainsi que les gadgets utilitaires (Boogie-Woogie, Faille
    à emporter, Grappin, Tremplin, Bulle protectrice) et un piège quand le
    build les a (`TestBotCarriedItems`), puis `UpdateSlotItems` replace les
    soins ;
  - 500 bois, 500 pierre et 500 métal sont ajoutés de la même façon via les
    définitions de ressources de `UFortGameData` ;
  - si le contrôleur du bot n'expose pas d'inventaire
    (`AFortAthenaAIBotController::HasInventory`), message explicite ;
  - seul le bot de test est touché, aucun autre comportement ne change.
- Sur les builds 10.40 et suivants à backport Core, appelle
  `FCoreAthenaBotManager::SpawnTestBot(Spot, Yaw + 180°)` :
  - `Spot` = position du joueur + 250 uu dans sa direction ;
  - contrôleur `FortAthenaAIBotController` (repli `AAIController`), player
    state Athena, équipe libre via `GetNextBotTeamAndSquadId`, nom `Bot_1`,
    `Bot_2`…, niveau du panneau puis mix de difficulté, pawn spawné à
    `Spot + 100 uu` en Z, face au joueur ;
  - marqué `bTestBot` : exclu de `CountAliveBots` et `RemoveSurplusBots` (il
    n'est jamais retiré comme surplus) ;
  - compté dans `SpawnsThisTick` : au plus 4 spawns par tick
    (`bots.maxSpawnsPerTick`).
- Équipement via `GiveGrantedItem` : fusil d'assaut (`Assault_Auto`, repli
  `Assault`), pompe (`Shotgun_Standard`, repli `Shotgun`), 300 munitions de
  réserve par arme (`GetWeaponInfo().AmmoDefinition`), 3 Medkits et 6
  Bandages, les gadgets utilitaires et un piège trouvés par
  `TestBotCarriedItems`. Matériaux : 500 bois, 500 pierre, 500 métal
  (`SetMaterials(500, 500, 500)`).
- Réponse : `testbot: Bot_N spawned in front of you (2 weapons, heals, utility
  items, 500 materials)` ; en cas d'échec, message explicite (plafond de
  spawn, pas de place, etc.).
- Le bot de test utilise le contrôleur Core existant pour se déplacer et
  combattre immédiatement.

## 5. Mode debug et libellé `[STATE] Nom` au-dessus de la tête

- `"debug": true` dans `bots_config.json` active simultanément le journal des
  transitions et l'affichage du libellé live au-dessus de la tête de chaque
  bot. Forme objet acceptée : `"debug": { "enabled": true,
  "overheadLabels": true }`.
- Libellés live calculés par `DebugStateLabel` (doc 01) :
  - `[HUNT] Bot_1`, `[HEAL] Bot_1`, `[TURBO-BUILD] Bot_1`, `[LOOT] Bot_1`,
    `[TRAVELTOPOI] Bot_1`… (libellés en majuscules, comme `StateName`) ;
  - `TURBO-BUILD` : le bot a des matériaux et vient d'être touché depuis ≤
    `combat.turboBuildWindow` (1,5 s) ;
  - `HEAL` : santé < `survival.healBandageThreshold` (50 PV) et aucun ennemi
    visible ;
  - `NONE` : mort ou en échauffement.
- Le libellé est écrit dans le nom répliqué du `AFortPlayerStateAthena`
  (`FCoreAthenaBotController::SetDebugDisplayName`) : la plaque de nom native
  du jeu l'affiche au-dessus de la tête, sans acteur ni composant texte
  supplémentaire. Le nom de base `GetBotName()` reste inchangé.
- `FormatDebugLabel(StateLabel, BotName)` produit `"[LIBELLÉ] Nom"` ;
  `FormatOverheadLabel(State, BotName)` produit `"[État] Nom"` à partir de
  `StateName`. `BuildOverheadLabel(Pawn)` retrouve le contexte par pointeur de
  bot et retourne le libellé courant (ou vide si le mode debug est inactif).
- Journalisation : avec `debug` ou `debugLog` actif, chaque transition écrit
  `CustomBots: <ancien> -> <nouveau> ([LIBELLÉ] Nom)` dans le journal.
- Note : désactiver `debug` en cours de match ne restaure pas les noms déjà
  préfixés ; activer le mode debug au chargement du serveur.

## 6. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `debug` | `false` | Mode debug global : journal des transitions + libellés au-dessus de la tête (prioritaire sur les anciennes clés). |
| `debugLog` | `false` | Ancien alias : journal seul, utilisé si `debug` est absent. |
| `team.testBotCommandEnabled` | `true` | autorise la commande `testbot`. |
| `team.debugOverheadLabels` | `false` | Ancien alias : libellés seuls, utilisé si `debug` est absent. |
| `team.regroupRadius` | `2500.0` | distance (uu) au-delà de laquelle l'escouade est séparée. |
| `team.reviveSearchRadius` | `5000.0` | rayon de recherche d'un coéquipier à ranimer (uu). |
| `team.emoteSafeDistance` | `4500.0` | distance minimale d'un ennemi pour danser (uu). |
| `team.emoteCombatQuietTime` | `4.0` | temps sans combat avant l'émote (s). |
| `bots.maxSpawnsPerTick` | `4` | plafond de spawns par tick (1-4), appliqué aussi à `testbot`. |

## 7. Vérification

Tests de logique :

- `IsReviveCandidateInRange` : 49,9 m → vrai ; 50,1 m → faux.
- `IsInsideRegroupRadius` : 24,9 m → vrai ; 25,1 m → faux.
- `CanEmoteAfterElimination` : combat il y a 2 s → faux ; ennemi à 40 m →
  faux ; ennemi à 50 m, calme 5 s, dans le cercle → vrai ; hors cercle → faux.
- `FormatDebugLabel(L"HUNT", FString("Bot_1"))` → `"[HUNT] Bot_1"`.
- `FormatOverheadLabel(EBrainState::Loot, FString("Bot1"))` →
  `"[LOOT] Bot1"`.

En match (Windows, après compilation) :

- [ ] `cheat testbot` fait apparaître `Bot_1` à ~2,5 m devant le joueur, armé
      (AR, pompe, soins) avec 500 matériaux, sur 10.40 via le backport Core.
- [ ] Sur Chapitre 2 (bots natifs), `cheat testbot` donne au bot Phoebe le
      même loadout (fusil + pompe en main, soins, 500 matériaux).
- [ ] Avec `"debug": true`, la plaque au-dessus de `Bot_1` affiche
      `[HUNT] Bot_1`, `[TURBO-BUILD] Bot_1` ou `[HEAL] Bot_1` selon l'état.
- [ ] Un bot à moins de 50 m d'un coéquipier DBNO, zone nettoyée, le ranime.
- [ ] Un bot qui élimine un ennemi danse seulement si la zone est sûre.

## 8. Statut d'implémentation

Fourni et branché : fonctions de portée et de regroupement, condition
d'émote (`CanEmoteAfterElimination` filtrant l'émote post-élimination),
format de libellé, commande `testbot` (spawn Core immédiat + repli natif),
mode debug avec libellé live répliqué dans le nom du player state.

Branché dans le contrôleur : l'état `Regroup` passe avant le loot et appelle
`StayWithTeam` ; `ReviveTeammate` utilise `ReviveSearchRadius` (50 m par
defaut) et `IsReviveCandidateInRange` en plus des vérifications de menace et
de tempête existantes.

Déjà assuré par le contrôleur/manager de base : gestion des escouades
(`SquadId`, `TeammatesOf`, `PlayerTeammatesOf`), réanimation DBNO.

Reste : le loadout Chapitre 2 de `testbot` (`GivePhoebeTestBotLoadout`) n'a
été vérifié que statiquement : ni la compilation MSVC ni un boot sur un build
12.x n'ont été réalisés ici.
