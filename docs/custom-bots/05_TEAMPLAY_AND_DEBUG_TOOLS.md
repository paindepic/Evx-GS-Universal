# 05 — Escouade, commandes de debug et outils

> [!WARNING]
> **Projet en bêta — en construction et en test. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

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
`Dx² + Dy² <= Radius²` (2D). Défaut `regroupRadius = 2500 uu` (25 m). Le snapshot marque `bSquadSeparated` dès qu'un coéquipier vivant (bot ou joueur)
est à plus de 25 m. Le cerveau passe alors en `Regroup` (priorité 2, doc 01) :
le focus est le coéquipier à terre en priorité, sinon le coéquipier hors de
`regroupRadius` (le plus proche de ceux-là), et le bot se dirige vers lui sans
s'arrêter pour du loot au passage. Depuis la v1.14.0, `StayWithTeam` rejoint ce
focus (`CustomFocusLocation`) et non plus le coéquipier le plus proche : un
coéquipier proche ne masque plus un coéquipier à terre ou éloigné.

Le contrôleur de base possède déjà `StayWithTeam` et
`GetSquadLeash`/`GetSquadMapMarker` : le regroupement se branche dessus.

### 1.3 Duos et escouades (v1.10.0)

En duos et en escouades (`TeamSize > 1`), `GetNextBotTeamAndSquadId` donne
aux bots d'une même équipe le même `SquadId` (en plus du même identifiant
d'équipe) : le premier bot de l'équipe reçoit un id libre via
`GetNextUniqueSquadID`, les suivants réutilisent celui déjà porté par un bot
vivant de la même équipe. `PlaceBotOnTeam` écrit ce `SquadId` dans
`AFortPlayerStateAthena::SquadId`, donc le tableau des scores et la barre
d'escouade voient une vraie escouade. Les scores d'équipe et de bot restent
suivis par `TakeTeamScore`, `AddBotKill` et `AddTeamKillScore`.

**Duos par défaut (v1.11.0)** : `team.teamSize` vaut `2` dans les défauts et
`bots_config.example.json`. `ReadPlaylistTeams` l'applique quand la playlist
ne fournit pas de taille d'équipe (match bots seuls sans playlist) ou en match
`-CoreBotMatch` ; une playlist Solo, Duos ou Escouades normale garde sa propre
taille pour les bots Core (10.40). Sur les bots natifs Phoebe (Chapitre 2),
`ApplyNativeTeamSize` regroupe les bots en équipes de `team.teamSize` par
`PlaceBotOnTeam` quand cette taille diffère de celle de la playlist (par
exemple `teamSize` 2 sur une playlist Escouades). Valeurs : 1 = solo, 2 = duos,
4 = escouades, 0 = playlist seule. `-CoreBotTeamSize` reste prioritaire en test.

## 2. Réanimation après nettoyage (rayon 50 m)

- `IsReviveCandidateInRange(SelfLocation, DownedLocation, Radius)` :
  distance 3D² ≤ Radius². Défaut `reviveSearchRadius = 5000 uu` (50 m).
- Un coéquipier est candidat s'il est DBNO (`IsDBNO()` ou `bIsDBNO` pour un
  joueur) et qu'il n'y a plus d'ennemi menaçant (nettoyage) : aucun ennemi
  visible dans le cône, aucun dégât dans les 2 s (`IsUnderThreat`).
- Depuis la v1.10.0, `IsReviveSafeFromEnemies(NearestEnemyDistance,
  SafeDistance)` exige qu'aucun ennemi **debout** ne soit à moins de
  `team.reviveSafeEnemyDistance` (5000 uu, 50 m) ; `NearestEnemyDistance`
  parcourt les bots, joueurs vivants, boss et monstres hostiles connus. Un
  ennemi plus proche interrompt la réanimation en cours et empêche d'en
  commencer une.
- Séquence : état `Regroup` (ou `Revive` côté contrôleur), approche jusqu'à
  portée d'interaction, lancement de la réanimation avec
  `AFortPlayerControllerAthena::ServerDBNOReviveStarted` / l'interaction
  DBNO, interruption si un ennemi arrive ou si la cible meurt.
- Le contrôleur de base fournit `ReviveTeammate`, `Downed`, `IsReviving`,
  `BeginReviveInteraction`, `EndReviveInteraction` ; le module fournit le
  filtre de portée et la priorité.
- Plusieurs candidats dans 50 m : le plus proche d'abord, à égalité le bot le
  plus proche du chef d'escouade.
- Ennemi à terre : `ShouldDeferDowned` laisse `team.downedGraceSeconds`
  (8 s) avant de l'achever, porté à `team.downedReviveGraceSeconds` (20 s)
  quand un coéquipier debout est à portée de réanimation ; aucune grâce si
  aucun coéquipier ne peut le ranimer.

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
- Limite partagée : la capacité effective des bots natifs est
  `min(bots.count ou panneau, brain.maxBots)` (ou `maxBots` si aucun nombre
  n'est demandé). Un `testbot` est compté dedans et prioritaire : les bots
  réguliers en trop passent surplus (BT Epic relancé, jamais de pawn hors
  limite). Si la limite est déjà pleine de testbots, la commande est refusée
  avant spawn avec un message clair (`testbot refused: ... active at the
  limit ...`) ; aucun pawn orphelin n'est créé.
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
  - le wrapper natif est marqué `testbot` dès le spawn (avant le loadout,
    `MarkNativeTestBot`) : il n'est jamais retiré comme surplus, compte dans
    la limite et reste piloté même si le loadout échoue (message explicite si
    l'inventaire natif manque) ; son inventaire est resynchronisé
    (`SyncNativeBotInventory`) si le pont CustomBots l'a déjà pris en relais ;
  - seul le bot de test est touché, aucun autre comportement ne change.
- Sur les builds 10.40 et suivants à backport Core, appelle
  `FCoreAthenaBotManager::SpawnTestBot(Spot, Yaw + 180°)` :
  - `Spot` = position du joueur + 250 uu dans sa direction ;
  - contrôleur `FortAthenaAIBotController` (repli `AAIController`), player
    state Athena, équipe libre via `GetNextBotTeamAndSquadId`, nom lisible
    `Sparring <Prénom>` (liste `ReadableBotNames`), niveau du panneau puis mix
    de difficulté, pawn spawné à
    `Spot + 100 uu` en Z, face au joueur ;
  - marqué `bTestBot` : exclu de `CountAliveBots` et `RemoveSurplusBots` (il
    n'est jamais retiré comme surplus) ; si CustomBots est actif et que la
    limite `maxBots` est déjà atteinte, la commande est refusée avant spawn
    (`testbot refused: ... active at the limit ... for the CustomBots brain`) ;
  - compté dans `SpawnsThisTick` : au plus 4 spawns par tick
    (`bots.maxSpawnsPerTick`).
- Équipement via `GiveGrantedItem` : fusil d'assaut (`Assault_Auto`, repli
  `Assault`), pompe (`Shotgun_Standard`, repli `Shotgun`), 300 munitions de
  réserve par arme (`GetWeaponInfo().AmmoDefinition`), 3 Medkits et 6
  Bandages, les gadgets utilitaires et un piège trouvés par
  `TestBotCarriedItems`. Matériaux : 500 bois, 500 pierre, 500 métal
  (`SetMaterials(500, 500, 500)`).
- Réponse : `testbot: Sparring Lucas spawned in front of you (2 weapons,
  heals, utility items, 500 materials)` ; en cas d'échec, message explicite
  (plafond de spawn, pas de place, etc.).
- Le bot de test utilise le contrôleur Core existant pour se déplacer et
  combattre immédiatement.

### 4.1 Rechargement de `bots_config.json` sans rebuild

`cheat reloadbotsconfig` (alias `cheat reloadbots`) est associé à
`UFortCheatManager::ReloadBotsConfig` dans `CoreCommands`
(`FortPlayerController.cpp`) et appelé par `RunServerCheat` (y compris via
`ListCoreCheats`). Il appelle `CustomBots::ReloadConfig()` :

- fichier valide → les nouvelles valeurs remplacent la configuration active
  sans redémarrer le serveur ; réponse chat
    `bots_config.json reloaded: enabled|disabled, shotReactionRadius ...,
  reactionDelaySeconds ..., meleeJump ..., buildSeed ..., buildPhaseLightAlive ..., buildPhaseFullAlive ..., criticalRetreatHealth ..., stormContactDistance ...,
  reviveSafeEnemyDistance ...` et ligne de journal
  `CustomBots: loaded <chemin> (...)` ;
- fichier absent ou JSON invalide → l'ancienne configuration reste active ;
  réponse `bots_config.json not reloaded (missing or invalid); previous
  configuration kept (the server log says why)` et avertissement
  `CustomBots: reload failed, <chemin> is missing or unreadable; previous
  configuration kept` (ou `is not valid JSON`).

Le rechargement est immédiat mais ne recrée pas les bots déjà en jeu ; les
prochains ticks cérébraux et événements utilisent les nouveaux réglages. Sur
les bots natifs Phoebe, `reloadbotsconfig`/`reloadbots` réactive le tick du
manager s'il était arrêté : passer `enabled` à `false` rend la main au BT Epic
(ligne `hands the native bot ... back ... (CustomBots disabled)`) et arrête le
tick ; repasser à `true` relance le tick et le pont reprend les pawns au sol
au tick suivant (ligne `takes over ...`). Un changement de `bots.count` ou de
`team.teamSize` est réappliqué par le tick (comptage avant le bus, marquage
surplus ou regroupement d'équipes ensuite), sans redémarrer le serveur.

## 5. Mode debug et libellé `[STATE] Nom` au-dessus de la tête

- `"debug": true` dans `bots_config.json` active simultanément le journal des
  transitions et l'affichage du libellé live au-dessus de la tête de chaque
  bot. Forme objet acceptée : `"debug": { "enabled": true,
  "overheadLabels": true }`.
- Libellés live calculés par `DebugStateLabel` (doc 01) :
  - `[HUNT] Lucas`, `[HEAL] Lucas`, `[TURBO-BUILD] Lucas`, `[LOOT] Lucas`,
    `[TRAVELTOPOI] Lucas`… (libellés en majuscules, comme `StateName`) ;
  - `TURBO-BUILD` : le bot a des matériaux, la phase de build par vivants est
    ouverte (`PlayersLeft() <= combat.buildPhaseLightAlive`) et il vient d'être
    touché depuis ≤ `combat.turboBuildWindow` (1,5 s) ;
  - `HEAL` : santé < `survival.healBandageThreshold` (50 PV) ou bouclier ≤ 0,
    et aucun ennemi visible ;
  - `NONE` : mort ou en échauffement.
- Le libellé est écrit dans le nom répliqué du `AFortPlayerStateAthena`
  (`FCoreAthenaBotController::SetDebugDisplayName`) : la plaque de nom native
  du jeu l'affiche au-dessus de la tête, sans acteur ni composant texte
  supplémentaire. Le nom de base `GetBotName()` reste inchangé.
- `FormatDebugLabel(StateLabel, BotName)` produit `"[LIBELLÉ] Nom"` ;
  `FormatOverheadLabel` et `BuildOverheadLabel`, jamais appelés en production,
  ont été retirés en v1.11.1.
- Journalisation : avec `debug` ou `debugLog` actif, chaque transition écrit
  `CustomBots: <ancien> -> <nouveau> ([LIBELLÉ] Nom)` dans le journal.
- Depuis la v1.10.0, désactiver `debug` en cours de match (rechargement à
  chaud) restaure le nom lisible du bot sur son player state : aucun libellé
  technique ne reste visible.

### 5.1 Bilan de match et log de réaction aux tirs

À la fin du match (`OnMatchEnded`, phase `GetEndGame`), le runtime journalise
un bilan unique construit par `FMatchSummary` (`CustomBotsTypes.h/.cpp`) :

```text
CustomBots: match summary: 12 bots, states [LOOT 4, HUNT 9, STORM 2], 320 brain updates, avg 0.412 ms, max 2.850 ms, 3 deferred reports; counters: storm 14/9, damage 7, noise 31/0 clamped, accessors 0/0 warns, surplus 0, bt 1/0, budget 0
```

- `BotsCreated` : contextes de bots créés et suivis pendant le match ;
- `states` : nombre d'entrées dans chaque état (`RecordMatchState`), formaté
  par `FormatMatchStates` (`none` si aucun état) ;
- `brain updates`, `avg` (`MatchSummaryAverageMs`) et `max` : appels du
  cerveau et temps passé ;
- `deferred reports` : bots dus reportés à la frame suivante par le budget
  `brain.frameBudgetMs` ;
- `counters` (`FormatMatchCounters`) : `storm <rotations>/<dégâts>`,
  `damage`, `noise <événements>/<écartés> clamped`, `accessors
  <usages>/<avertissements> warns`, `surplus`, `bt <échecs
  démarrage>/<échecs arrêt>`, `budget <dépassements>`.

Aucun log par tick n'est écrit en match normal : les rotations/dégâts de
tempête, dégâts, bruit, accesseurs manquants, surplus, échecs de BT et
dépassements de budget passent uniquement par ces compteurs. `hears gunfire`
n'est écrit qu'avec `debug`/`debugLog` actif, au plus une ligne toutes les 2 s
par source (`CustomBots: <bot> hears gunfire from <source> (player|bot) at
<distance> uu: no active target -> hunt` ou `target <cible> (active, kept)`).
Un avertissement répété (accesseur, délégué de tir, BT qui résiste, budget)
reste limité à une fois.

## 6. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `debug` | `false` | Mode debug global : journal des transitions + libellés au-dessus de la tête (prioritaire sur les anciennes clés). |
| `debugLog` | `false` | Ancien alias : journal seul, utilisé si `debug` est absent. |
| `team.teamSize` | `2` | taille d'équipe des bots quand la playlist n'en fournit pas, en `-CoreBotMatch`, et pour les bots natifs Phoebe via `PlaceBotOnTeam` (2 = duos par défaut ; 1 solo, 4 escouades, 0 playlist seule). |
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
- `FormatDebugLabel(L"HUNT", FString("Lucas"))` → `"[HUNT] Lucas"`.
- `IsReadableBotName` : `Lucas`, `Emma Stone` → vrai ; `Bot_1`, `[HUNT]
  Lucas`, `Lucas1`, espaces en tête/queue/doubles, une lettre, nul → faux.
- `IsReviveSafeFromEnemies` : aucun ennemi (-1) ou 50 m → vrai ; 49,99 m →
  faux.
- `ShouldDeferDowned` : 5 s avec coéquipier proche → vrai ; 15 s → vrai ;
  20 s → faux ; 7 s sans coéquipier proche → vrai ; 8 s → faux ; aucun
  coéquipier à portée → faux.
- Défauts v1.11.0 : `teamSize = 2`, `healBandageThreshold = 50`,
  `healMedkitThreshold = 35`, `shieldPotionThreshold = 40` (validés aussi dans
  `bots_config.example.json`).
- `FMatchSummary` : `RecordMatchState` compte Loot/Hunt et ignore None et les
  états invalides ; `FormatMatchStates` → `"LOOT 1, HUNT 2"` ou `"none"` ;
  `MatchSummaryAverageMs` → 0 sans mise à jour, sinon `TotalMs / BrainUpdates`.
- Réaction et combat (v1.8.0) : `NoteGunfireNoise`, `HasRecentGunfire`,
  `ShouldReactToGunfire`, `ShouldBuildDefensiveWall`,
  `ShouldReplaceDefensiveWall`, `ShouldMeleeJump`, `ShouldCombatJump`,
  `FirstShotDelay`,
  `ShouldShieldAfterKill`, `ChooseShieldAfterKill`, défauts
  `shotReactionRadius = 2500`, `reactionDelaySeconds = 0.50`, `meleeJump = true`, `buildSeed = 0`,
  `buildPhaseLightAlive = 50`, `buildPhaseFullAlive = 20` (voir doc 03).

En match (Windows, après compilation) :

- [ ] `cheat testbot` fait apparaître `Sparring Lucas` à ~2,5 m devant le
      joueur, armé (AR, pompe, soins) avec 500 matériaux, sur 10.40 via le
      backport Core.
- [ ] Sur Chapitre 2 (bots natifs), `cheat testbot` donne au bot Phoebe le
      même loadout (fusil + pompe en main, soins, 500 matériaux), le marque
      `testbot` et le pont CustomBots le pilote.
- [ ] Avec `"debug": true`, la plaque au-dessus de `Lucas` affiche
      `[HUNT] Lucas`, `[TURBO-BUILD] Lucas` ou `[HEAL] Lucas` selon l'état ;
      couper `debug` restaure `Lucas`.
- [ ] Un bot à moins de 50 m d'un coéquipier DBNO, zone nettoyée et aucun
      ennemi debout à moins de 50 m, le ranime ; un ennemi à 40 m l'en empêche.
- [ ] En duo, les deux bots ont le même identifiant d'équipe et le même
      `SquadId` au tableau des scores, avec des scores distincts.
- [ ] Un ennemi à terre reste en vie environ 8 s (20 s si un coéquipier peut
      le ranimer) avant d'être achevé.
- [ ] Les noms des bots sont des prénoms lisibles et uniques, sans chiffre,
      underscore ni crochet ; les skins sont par défaut ou aléatoires.
- [ ] Un bot qui élimine un ennemi danse seulement si la zone est sûre.
- [ ] `cheat reloadbotsconfig` recharge le fichier à chaud ; un fichier
      invalide conserve l'ancienne configuration (message clair).
- [ ] À la fin du match, la ligne `CustomBots: match summary: ...` donne bots
      créés, états atteints, temps moyen/max et reports.
- [ ] Un bot sans cible réagit à un tir à moins de 2500 uu (log court avec
      source, distance et état visé) et va vers la source.

## 8. Statut d'implémentation

Fourni et branché : fonctions de portée et de regroupement, condition
d'émote (`CanEmoteAfterElimination` filtrant l'émote post-élimination),
format de libellé, commande `testbot` (spawn Core immédiat + repli natif),
mode debug avec libellé live répliqué dans le nom du player state.

Depuis la v1.8.0 : bilan de match `FMatchSummary` dans `OnMatchEnded`, log
court de réaction aux tirs (source, distance, cible), et rechargement à chaud
via `cheat reloadbotsconfig` / `reloadbots` (`ReloadConfig`).

Branché dans le contrôleur : l'état `Regroup` passe avant le loot et appelle
`StayWithTeam` (depuis la v1.14.0, sur le focus du cerveau : coéquipier à
terre ou hors de `regroupRadius`) ; `ReviveTeammate` utilise `ReviveSearchRadius` (50 m par
defaut) et `IsReviveCandidateInRange` en plus des vérifications de menace et
de tempête existantes. Depuis la v1.10.0 : `NearestEnemyDistance` et
`IsReviveSafeFromEnemies` bloquent la réanimation si un ennemi debout est à
moins de `reviveSafeEnemyDistance` (50 m) ; `ShouldDeferDowned` applique
`downedGraceSeconds` (8 s) et `downedReviveGraceSeconds` (20 s) ;
`GetNextBotTeamAndSquadId` partage le `SquadId` en duos et escouades ;
`ReadableBotNames` (208 prénoms) et `IsReadableBotName` remplacent les noms
techniques, et `Sparring <Prénom>` nomme le bot de test.

Déjà assuré par le contrôleur/manager de base : gestion des escouades
(`SquadId`, `TeammatesOf`, `PlayerTeammatesOf`), réanimation DBNO, scores
d'équipe et de bot (`TakeTeamScore`, `AddBotKill`, `AddTeamKillScore`), skins
par défaut ou aléatoires.

Reste : le loadout Chapitre 2 de `testbot` (`GivePhoebeTestBotLoadout`) et
son câblage au pont (`MarkNativeTestBot`, `SyncNativeBotInventory`) sont
compilés par la CI Windows mais n'ont pas été vérifiés en boot sur un build
12.x ici ; la checklist C2S2 de `TEST_VENDREDI.md` couvre ce point en jeu.


## Pont natif Phoebe — avertissements uniques (v1.12.3, compteurs v1.12.4)

Sur un pawn Phoebe sans composant/accesseur custom (variante 12.x), le pont
vérifie chaque accesseur à la prise en main (`AuditNativePawnAccessors`) et à
l'usage. Chaque manque produit **une seule** ligne d'avertissement
`CustomBots: ...` par processus (bitmask statique) puis un repli sûr : saut,
strafe, path following, tir, ADS, rechargement, soin, pioche, pose/édition,
sprint ou véhicule restent actifs ou laissent le bot en combat/déplacement.
Chaque utilisation du repli incrémente `MissingAccessorUses`, chaque
avertissement unique `MissingAccessorWarnings` (bilan final) sans nouvelle
ligne. Voir `03_COMBAT_AND_TURBO_BUILDING.md` §0.4 et la checklist §13.

## 1.4 Coordination de rush en duo (v2.2.0)

Dans `RangeAttack`, le coéquipier le plus proche qui vise la même cible est
choisi par `ShouldFollowRushAttacker(bValid, SelfDist, MateDist, SelfIndex,
MateIndex, FollowRange)` (le plus proche mène, égalité par index de bot). Le
suiveur (`bCustomRushFollower`, `CustomRushMatePawn`) reçoit :

- un plan d'attaque différent du leader par `SquadFollowApproach(LeaderPlan,
  Seed, BotIndex)` : jamais le même (frontal → flanc ou par-dessus, flanc →
  frontal ou par-dessus, par-dessus → flanc) ; `FollowerUsesRamp(Plan)`
  n'autorise la rampe que pour `Overhead` ;
- un côté par `SquadFollowSide(LeaderSide, Seed, BotIndex)`, l'opposé du
  leader quand il en a un, sinon un côté tiré au hash ;
- un point de soutien en retrait et décalé par `SquadSupportPoint(Enemy,
  Attacker, Side, DistanceDeSoutien, DécalageLatéral)` ; si ce point tombe
  dans la même case de construction qu'une pièce alliée (`SharesBuildCell`,
  `SquadBuildCellKey` 512 × 512 × 384), il est décalé pour ne pas poser la
  même rampe ni le même mur.

Hors rush ou ennemi mort, le suiveur est remis à zéro ; `Regroup` et `Heal`
ramènent les deux coéquipiers ensemble et les soignent en fin de combat.

## 1.5 Fin de partie en équipe et bilan (v2.3.0)

- **Regroupement resserré** : `EffectiveRegroupRadius` plafonne le rayon à
  1400 uu dans le dernier cercle (`IsEndgameCircle`), appliqué dans le
  snapshot runtime et dans `StayWithTeam`, pour qu'un duo reste groupé.
- **Réanimation** : `ReviveTeammate` reste conditionné à l'absence de menace
  ennemie (`reviveSafeEnemyDistance`) et à un coéquipier comme au bot hors
  tempête ; la zone doit donc le permettre avant de lancer la réanimation.
- **Partage de butin** : `CustomBotsShareTick` (toutes les 2 s, hors combat,
  hors menace et hors rotation) dépose via `DropItem` un soin de réserve
  (`ShareHealCount` : seulement si le bot en a plus d'un et que le
  coéquipier est blessé ou sans bouclier) ou l'excédent de munitions
  (`ShareAmmoCount` : au-dessus de la réserve du donneur, jusqu'à la moitié
  de cette réserve pour un coéquipier qui porte l'arme correspondante).
  `GetAmmoHeld` lit la réserve du coéquipier bot ; les coéquipiers joueurs
  reçoivent les soins au sol.
- **Construction partagée** : `CustomBotsEndgameTarp` et la tenue du dernier
  cercle vérifient `SharesBuildCell` face aux coéquipiers bots et joueurs ;
  un bot dans la même case se décale de 700 uu avant de construire.
- **Bilan et victoire** : `NoteMatchWinner` enregistre le premier gagnant
  (joueur de l'équipe ou bot) ; `FormatMatchCounters` ajoute `, winner <nom>`
  au bilan `match summary` sans modifier les compteurs vivants, kills,
  constructions et morts par tempête.

## Déplacement et combat propres (v1.12.5)

Séparation douce et priorité alliée (le `BotIndex` le plus bas passe, le joueur
= -1), déblocage étagé stagnation, saut par fenêtre/ouverture, abandon des
cibles inaccessibles (8 s) et retour Hunt/Search, aucun tir sans LOS sur un
allié ou un coéquipier ; `ApplyBotDamage` ignore les dégâts alliés. Détails :
`02_BUS_DROP_AND_NAVIGATION.md` §5ter et `03_COMBAT_AND_TURBO_BUILDING.md`
§0.6. Actif sur Phoebe natif et custom bot sous `CustomBots::IsEnabled()` ;
comportement en jeu non vérifié ici.

## 1.6 Spectateur, fin de manche et objectifs (v2.4.0)

- **Spectateur** : à la mort (tempête, chute, bot ou joueur), le bot choisit
  sa cible selon `ChooseSpectateTarget` (même ordre, sans dépendance client) : tueur s'il est encore vivant, sinon
  coéquipier vivant (même équipe, même escouade en grande équipe), sinon
  dernier joueur ou bot vivant, sinon arrêt. `FindPlayerToSpectate` cherche
  dans `AlivePlayers`, `PlayerBots` et `NativeBots` ; `TickSpectating`
  réévalue toutes les 2 s et `SpectateEndTime` reste lointain pour suivre
  jusqu'à la fin de la manche, sans dépendre d'un tueur joueur uniquement.
- **Fin de manche** : `StartEndGamePhase` et `OnMatchEnded` inchangés pour le
  flux de fin ; le bilan ajoute `objectives [détail]` et
  `objectives X/Y` dans les compteurs, avec le gagnant (`winner <nom>`) et
  les compteurs vivants/kills/builds/morts tempête existants.
- **Ramassage** : ordre strict arme > munitions > soins > boucliers >
  matériaux > objet de saison (`ClassifyLootCategory`, `SeasonLootPriority`)
  dans le score de butin ; les armes gardent `WeaponLootPriority` par classe
  et rareté.
- **Non branché (SDK absent)** : décisions pures de carburant et de pouvoir
  frontal, objectifs de map 12.x (capture, coffres à temps, zones mutantes),
  pêche, drones et pouvoirs Marvel ne sont pas simulés ; la chasse aux boss
  MANG existante reste active quand `combat.bossHuntingEnabled` est vrai.

## 1.7 Diagnostic et bilan lisible (v2.5.0)

- **Commande unique** : `cheat botsstatus` affiche en une ligne l'état de la
  manche (version, `enabled`, graine, durée, bots créés/suivis/vivants,
  objectifs `X/Y [détail]`, kills, constructions, morts tempête, gagnant,
  temps cerveau moyen/max, reports et overruns). `cheat botsstatus <index>`
  ou `cheat botsstatus <nom>` affiche un bot (nom, index, équipe, état,
  vivant, santé/bouclier, matériaux, kills, constructions, ramassages,
  coffres, objectif et progression). Elle est déclarée dans `corecheats`
  (`World`) et routée par `CoreCommands` ; aucune ligne périodique n'est
  ajoutée et `debug` reste désactivé par défaut.
- **Bilan de manche** : `OnMatchEnded` écrit une seule ligne
  `CustomBots: match summary: v3.0.0-beta.2, seed 0x..., duration ...s, N bots,
  objectives X/Y [...], kills ..., builds ..., storm deaths ..., winner ...,
  states [...], ... brain updates, avg ... ms, max ... ms, ... overruns;
  counters: ...`.
- **Garde libération** : `OnBotRemoved` est appelé avant `Bot->Destroy()`
  dans `RemoveSurplusBots` pour retirer le pointeur brut du runtime.

## 1.8 Construction coordonnée, duo et style par bot (v2.11.0)

- **Duo couvert** : `CustomBotsTeamBuildTick` choisit le coéquipier le plus
  proche (bot ou joueur de la même équipe, à 1 400 uu au plus), lit sa
  situation (à terre, en soin, en combat de construction, hauteur, menace et
  pièce ennemie bloquante par tracé de ligne) et appelle la décision pure
  `ChooseTeamBuildSupport(Situation, Style.Seed)`.
- **Priorité** : équipier à terre → `CoverDowned` ; équipier qui se soigne →
  `CoverHealing` ; pièce ennemie qui bloque sa ligne ou celle du bot →
  `BreakEnemyPiece` ; deux bots de même équipe en hauteur (même cellule 512
  ou 320 uu ou moins) → `HighGroundSpread` (bords opposés, mur de bord et cône
  répartis par graine, poussée latérale sans se marcher dessus) ; équipier en
  combat de construction à portée → `ProtectMate`. Pour les protections,
  boîte `RetreatBox` si menace proche, mur côté menace si la ligne reste
  libre, sinon cône ; aucun geste sans matériau ou si l'équipier est déjà
  couvert.
- **Réutilisation** : la file de poses existante (`StartBuildingQueue`)
  place murs, cône ou boîte au décalage de grille de la cellule de l'équipier
  (les protections à terre ou en soin vident d'abord une file ou une boucle de
  combat en cours pour que la couverture précède la réanimation ou le soin,
  avec les gestes existants). La casse de pièce (`CustomBotsTeamBreakTick`)
  réutilise la boucle de pioche `Harvest`/`SwingAtBuilding` sur la pièce
  bloquante (équipier prioritaire), sans nouvelle arme ni nouvelle API, avec
  le garde de combat levé le temps du barrage.
- **Identité par bot** : `BuildStyleCombatProfile(Role, Style.Seed)` varie
  portée, pièces avant tir, défense et soin dans les bornes du rôle à partir
  de la graine existante du bot ; aucun champ en double, aucune config par
  bot, aucun nouveau rôle.
- **Lisibilité** : la ligne périodique existante (`LogAthenaBots`, sous
  `debugLog` seulement, toutes les 20 s) garde sa phrase et ajoute
  `buildstyle`, `engage`, `pieces`, `heal`, `buildfight`, `team` et
  `protections` ; `cheat botsstatus <index|nom>` ajoute les mêmes champs
  après l'objectif ; compteur `CustomTeamProtections` visible dans les deux.
  Aucun nouveau flag, aucun canal supplémentaire, aucun spam.
- **Preuves portables** : 120 000 protections d'équipier dans le test 100
  bots (30 000 `protect-mate`, 30 000 `cover-downed`, 30 000
  `cover-healing`, 30 000 `high-ground-spread`) et 60 000 casses de pièce
  ennemie ; profils distincts : boîte 24/24, cône-édition 37/37, rush 39/39 ;
  preuves portables à la v2.11.0 : tick moyen 0,0129 ms, p99 0,0180 ms, max
  0,0651 ms, 0 report. Comportement en jeu non vérifié ici (aucun boot headless).

## 1.9 Bibliothèque étendue et contre-constructions (v2.12.0)

- **Modèle pur** : `EBuildPatternKind` compte 28 types (`BuildPatternKindCount`),
  `BuildPatternComboCount = 28 × 555 = 15 540`. Six constructions étendues
  (`DoubleRamp`, `RampSideWall`, `ConeJump`, `BoxCorner`, `ExitCover`,
  `HeightSurplus`) et quatre contre-constructions (`AntiBox`, `AntiTunnel`,
  `CounterRamp`, `AntiCone`) ; `IsPiecePatternKind` sépare les patterns à
  pièces des actions et `IsCounterPatternKind` regroupe les quatre
  contre-constructions.
- **Sélection** : `ChooseBuildPattern`, `ChooseBuildFightMode` et
  `ChooseBuildFightLoop` remplacent les branches cône/rampe/mur par les
  contre-constructions du style (repli `EnemyConeEdit`, `EnemyRampEdit`,
  `WallWindowEdit`) et ajoutent les constructions étendues selon la hauteur,
  le rush à découvert, le rechargement, le feu subi et la sortie de boîte.
  Chaque style garde 8 patterns obligatoires et en tire 6 à 8 parmi 20
  optionnels (14 à 16 patterns par bot), donc les nouveaux types restent
  variés d'un bot à l'autre.
- **Exécuteur** : `AntiBox` utilise `EBuildAction::BreakEnemyPiece` (trace de
  la pièce ennemie, file vidée puis boucle de pioche existante `Harvest` via
  `bCustomForcedHarvest`, partagée avec `CustomBotsTeamBreakTick`) ; `AntiCone`
  passe par `EditEnemyCone` ; `ExitCover` en sortie de boîte réutilise
  l'ouverture `EditWallWindow` ; les autres passent par la file de poses
  existante. Aucune nouvelle API versionnée, tout sous `WITH_SERVER_CODE`.
- **Preuves portables** : 28 patterns, 15 540 combinaisons ; test 100 bots :
  3 300 décisions de contre-construction sur 56 452 décisions engagées
  (5,84 %), 3 839 constructions étendues, 13 177 sélections de
  contre-construction et 617 de construction étendue dans la boucle ; places
  de patterns par rôle : boîte 359 (59 étendues, 26 contre-constructions),
  cône-édition 553 (72, 52), rush 588 (81, 55) ; tick moyen 0,0314 ms, p99
  0,0667 ms, max 0,0992 ms, 0 report. Comportement en jeu non vérifié ici
  (aucun boot headless).
