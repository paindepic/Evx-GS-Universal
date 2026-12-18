# Plan — Création et mise en service des bots custom

> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.**

Document de planification. Aucun code C++ n'est modifié par ce plan.
Référence technique : `docs/custom-bots/01_BRAIN_AND_STATES.md` à
`06_BUILD_FIGHT.md`.

## 0. Statut d'intégration (mis à jour)

- **Correctif v3.0.2 — bots visibles dès la première partie** : `bots.count`
  passe à `20` par défaut (`CustomBotsConfig.h`, `bots_config.example.json`,
  docs 01, README FR/EN, `TEST_VENDREDI.md`) ; `SetSettings` impose ce nombre
  et force les bots même quand le backend laisse `Force player AIs` désactivé
  (`0` dans `bots_config.json` laisse le panneau/backend décider). Ajout du
  coffre Obsidian `docs/vault/` (notes Evx, connexion backend, copie de
  référence des `.md` CoreV2 dont `AGENTS.md`). Test portable vert
  (version `3.0.2`), compilation MSVC par la CI, release `v3.0.2`. Backend
  local et comportement en jeu non vérifiés ici.
- **Correctif v3.0.1 — démarrage serveur packé 12.41** :
  `ResolveRuntime` scindé en `ResolveRuntimeStart()` (modèle d'objets et
  `GEngine`/`GIsRunning`, `ResolveEngineReadiness` avant les finders longs) et
  `ResolveRuntimeRest()` (le reste), `ResolveRuntime()` les enchaînant comme
  avant ; `Server/Boot.cpp` résout `UEngine::Init` puis appelle
  `Packed::HoldEngineInit` avant le reste des finders runtime et serveur, car
  sur 12.41 (CL-12905909) le hold de #831 arrivait 55 ms après la création de
  GEngine (moteur lancé en client, aucun `Server ready`). « unsupported
  version » absent des trois logs et du code ; les deux `Redirect_log`
  montrent une boucle `oauth/token` (backend/login à vérifier). Test portable
  vert, compilation MSVC par la CI, release `v3.0.1`. Boot 12.41 en jeu non
  vérifié ici.
- **Version finale v3.0.0 — finalisation de la journée build fight** :
  relecture finale (arbre propre, aucun fichier non suivi, aucun TODO/FIXME
  ajouté par la journée, aucun code mort ni drapeau de test) ; version `3.0.0`
  dans le code, les tests, README, docs et plans ; statut et bannières
  passés à « version finale 3.0.0 » ; protocole `v3.0.0` ajouté en tête de
  `TEST_VENDREDI.md` (bêta.2 en historique) avec la liste exacte des quatre
  commandes (`reloadbotsconfig`, `reloadbots`, `testbot`, `cheat botsstatus`)
  et les points fragiles conservés (carburant, pouvoirs Marvel, pêche,
  drones, objectifs 12.x, édition de cône/rampe adverse, réparation,
  détection intérieur/toit) ; compteurs inchangés (28 patterns, 15 540
  combinaisons, 555 variantes par type, 7 modes, 3 rôles) ; test portable
  final vert (100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau
  moyen 0,0003 ms/bot, tick moyen 0,0299 ms, p99 0,0730 ms, max 0,1618 ms,
  budget 15 ms, 0 report) ; release `v3.0.0` avec `Core.dll`, `CoreClient.dll`
  et `CoreRedirect.dll`. Comportement en jeu non vérifié ici (aucun boot
  headless).
- **Bêta v3.0.0-beta.2 — contre-audit de l'audit final** :
  relecture ligne par ligne du commit `6ef95d0e` ; un usage résiduel
  de l'ancien mur dans le journal d'échec de `CustomBotsWallEditTick`
  corrigé (nom capturé avant `ReplaceBuildingActor`), entrée `v2.12.0`
  du CHANGELOG alignée sur l'ordre réel du cône (`ConeJump`, `CounterRamp`) ;
  aucun autre défaut, compteurs inchangés (28 patterns, 15 540 combinaisons,
  7 modes, 3 rôles) ; test portable final (100 bots, 1 800 ticks,
  180 000 mises à jour cerveau, cerveau moyen 0,0004 ms/bot, tick moyen
  0,0430 ms, p99 0,1426 ms, max 3,0386 ms, budget 15 ms, 0 report) ;
  release `v3.0.0-beta.2` avec `Core.dll`, `CoreClient.dll` et
  `CoreRedirect.dll`. Comportement en jeu non vérifié ici (aucun boot
  headless).
- **Bêta v3.0.0-beta.1 — audit final et clôture de la journée build fight** :
  audit complet du code v2.1.0 à v2.12.0 (construction, combat, équipe,
  tests, documentation) ; corrections réelles (rôles des tests, mur latéral
  sans doublon, sortie de boîte, repli sans matériau payable, réparation,
  file d'équipe, pièces `bPlayerPlaced`, réinitialisation à la désactivation,
  seuil de soin centralisé) ; suppression du code mort et des helpers
  inutilisés (`CompatRules`, patterns) ; bibliothèque de 28 patterns et
  15 540 combinaisons, 7 modes et 3 rôles inchangés ; test portable final :
  100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen
  0,0003 ms/bot, tick moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, budget
  15 ms, 0 report ; documentation alignée sur la bêta et release
  `v3.0.0-beta.1` avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`.
  Comportement en jeu non vérifié ici (aucun boot headless).
- **Bêta v2.0.0-beta.1 — un seul cerveau, variété, bilan** : helpers
  `ShouldUseBaseDefensiveBuild`, `ShouldUseBaseOpportunisticLoot`,
  `ShouldLogBotStatus`, `IsEpicNativeBrainAllowed` (`CompatRules.h`) ; sous
  CustomBots, plus de `DefensiveBuilding`/`Bunker` de base (dégâts et `Heal`),
  plus de loot opportuniste du marqueur, plus de log de statut par bot hors
  `debug` ; un pawn Phoebe pris en main remis en chute/parachute reste piloté
  par le vol CustomBots ; graine de manche
  (`GetMatchSeed`) pour varier patterns et engagements ; `FMatchSummary` +
  `FormatMatchCounters` avec vivants, kills, constructions et morts par
  tempête. Test portable étendu vert ; compilation MSVC (CI) et jeu non
  vérifiés ici.
- **Remplacement 1:1 des décisions de base (v1.14.0)** : quand CustomBots est
  actif et que l'état du cerveau n'est pas `None`, `ChooseGoal` suit l'ordre
  du cerveau (`BuildGoalActionOrder` : état courant puis états de priorité
  inférieure, jusqu'à `Wander`) au lieu de l'ordre de base ; chaque état
  appelle l'exécuteur du contrôleur (Storm, StayWithTeam, Investigate,
  SearchContainer, Loot, Harvest, SelectNextPOI, Wander). Rotation tempête
  pilotée par l'état `Storm` seul (`bHeadingForSafeZone`, véhicule, retraite
  critique, combo, soin natif alignés) et `Storm` suit le focus
  `StormMoveTarget` ; `StayWithTeam` suit le focus `Regroup` (coéquipier à
  terre ou hors `regroupRadius`) ; branches opportunistes de base
  `Loot(1500)`/`SearchContainer(1500/5000)` coupées sous CustomBots. Les
  fonctions de base sans état dans le cerveau (objectif de mode, marqueur
  d'escouade, boss, dernier ennemi vu, bunker, soin, réanimation, déblocage,
  perception, combat) restent des exécuteurs. `CustomBots` désactivé et `None`
  gardent l'ordre de base inchangé. Test portable `TestGoalRouting` vert ;
  compilation MSVC (CI) et comportement réel non vérifiés ici.
- **Anti-blocage et qualité de déplacement (v1.12.5)** : helpers portables
  `StuckRecoveryDelay`, `AdvanceStuckRecovery`, `AllySeparation`,
  `LateralBypassPoint`, `ShouldAbandonTarget`, `ShouldYieldToAlly` ; dans le
  contrôleur : stagnation étagée (saut/pas de côté → contournement latéral →
  abandon cible/but + détour court), séparation douce et yield allié
  (couloir/porte, priorité `BotIndex`/joueur), saut par fenêtre/ouverture
  (`JumpThroughOpeningAhead`), cibles inaccessibles marquées 8 s et retour
  Hunt/Search (`IsFocusUnreachable`), cibles hors zone ignorées, combat propre
  (pas de tir sans LOS/hors prise de boîte, `AllyInLineOfFire`, gardes équipe
  dans `RangeAttack`/`FireShot`/`ApplyBotDamage`). Gate
  `CustomBots::IsEnabled()` sur les deux pawns (Phoebe natif et custom),
  constantes 10.40 intactes ; test portable unique étendu vert. Comportement
  réel non vérifié en jeu.
- **Robustesse et charge du pont Phoebe (v1.12.4)** : validité entre ticks
  (délégués, pawn/contrôleur/cibles, changement de pawn, `ReviveTarget`),
  hooks natifs bornés et neutres CustomBots désactivé, module épinglé
  (`GetModuleHandleExW` PIN) contre un déchargement en pleine manche ;
  contextes runtime persistants sans allocation par frame, `EnemyPawnBots`
  parallèle (ciblage O(n) par bot), buffers scratch, plafonds bruit
  (32 entrées/scan), garde-fou de dépassement du budget 15 ms (report +
  avertissement unique) ; logs par tick supprimés et compteurs plafonnés
  dans `FormatMatchCounters` au bilan ; `StormMoveTarget` dynamique et
  `GetEndGame` qui rend tout, écrit le bilan, arrête le tick et sort ;
  test portable unique étendu (tempête mobile, compteurs) vert. Comportement
  réel à 100 bots sur 12.x non vérifié sans run jeu.
- **Nettoyage et préparation du test (v1.11.1)** : suppression des helpers
  jamais appelés en production (`IsUrgentState`, `DifficultyName`,
  `WeaponClassFromName`, `BuildPieceKindName`, `BuildGrammarCombinationCount`,
  `BuildPatternBook`, `BuildPatternSignature`, `HorizontalDistance`,
  `YawFromTo`, `ResetConfig`, `BuildOverheadLabel`, `FormatOverheadLabel`),
  des champs de mémoire et de snapshot jamais lus et des logs de debug par
  pattern (avec leurs métadonnées de file) ; un seul avertissement si un
  délégué de tir manque, avec le balayage `AmmoCount` en repli sans spam ni
  crash ; README FR/EN, docs 01 à 06, plan et CHANGELOG alignés ; checklist
  `docs/custom-bots/TEST_VENDREDI.md` ajoutée. Tests portables et JSON verts ;
  comportement en jeu non vérifié sans Fortnite.
- **Combat par classe, navigation et robustesse (v1.11.0)** : bandes de portée
  et dispersion de repli par classe d'arme (pistolet 8-40 m, PM 10-32 m,
  fusil d'assaut 25-80 m, pompe 7-14 m, sniper 55-220 m avec recul sous 20 m,
  lance-roquettes 25-70 m avec recul sous 6 m), dispersion bornée 0,02-12°
  (ni laser ni tir au hasard), erreur de visée sur cible mobile ou en saut,
  cues de tir/impact par défaut si l'aptitude manque (flash de bouche déjà
  géré par `AFortWeapon::GameplayCue_Weapons_Activation`), `ClassifySlope`
  (pentes/montagnes), `POIArrivalRadius` et repli focus `TravelToPOI`,
  `VehicleExitPoint`/`PlacePawnBesideVehicle` (sortie au sol à côté du
  véhicule), gardes d'acteurs manquants (`RequestPath`, `FireShot`,
  `TakePickup`, `GetWeaponInfo(nullptr)`, `GetConsumableInfo(nullptr)`,
  `GetPickaxeWeapon`, `FollowPath`), `team.teamSize` = 2 (duos par défaut
  hors playlist explicite). Tests portables et JSON verts ; comportement en
  jeu non vérifié sans Fortnite.
- **Survie, tempête, équipe et identité (v1.10.0)** : retraite critique à
  40 PV ou sans bouclier avec soin/bouclier utile (`criticalRetreatHealth`,
  `criticalRetreatShield`), temps d'usage réels des consommables
  (`HealUseTimeFor` : mini 2 s, bandage 4 s, potion 5 s, medkit 10 s, Chug
  Jug 15 s), course vers la zone prioritaire sauf ennemi visible au contact
  (`stormContactDistance` 600 uu, log court throttlé), `SquadId` partagé en
  duos et escouades, réanimation seulement sans ennemi debout à moins de
  50 m (`reviveSafeEnemyDistance` 5000 uu), grâce DBNO 8 s/20 s
  (`downedGraceSeconds`, `downedReviveGraceSeconds`), duel à la pioche entre
  deux bots sans arme (`unarmedMeleeRange` 600 uu), 208 prénoms lisibles
  uniques (`ReadableBotNames`, `IsReadableBotName`) et bot de test
  `Sparring <Prénom>`. Tests portables et JSON verts, compilation CI et
  release v1.10.0 ; comportement en jeu non vérifié sans Fortnite.
- **Construction par bot (v1.9.0)** : graine à la création
  (`BuildSeedForBot`), 12 patterns par bot générés à la demande
  (`BuildPatternForSeed` : 5 types de pièces, ordre, offsets, niveau,
  hauteur, orientation, timing), 10 familles (`simple-wall`, `short-ramp`,
  `wall-replace`, `ramp-wall-high-ground`, `low-health-box` rare sous 25 PV,
  `first-hit-wall`, `ramp-height-fire`, `far-ramp-wall`, `jump-fight`
  majoritaire, `sniper-posted`), phases par vivants
  (`buildPhaseLightAlive` 50, `buildPhaseFullAlive` 20) sans chrono,
  saut de combat jusqu'à 18 m avec balles ratées en l'air, mur au premier tir remplacé avec
  cooldown 0,15 s, boîte rare et sniper posté. Test portable de charge 99 bots
  (1800 ticks, 178 200 mises à jour du cerveau) : budget de 15 ms non
  dépassé, 0 report. Tests portables et JSON verts, compilation CI et release
  v1.9.0 ; pose réelle des pièces, montée, mur, boîte, sniper et seuils par
  vivants non vérifiés en boot.
- **Réaction aux joueurs, tirs et bruit (v1.8.0)** : tirs des joueurs, bots
  natifs et sbires captés dès le tir par les délégués
  `OnWeaponEquippedDelegate` / `OnLocalAmmoChanged` via des natifs
  `UClass::AddNativeFunction` (sans hook moteur ni `ProcessEvent`), avec
  balayage `AmmoCount` de secours ; bruits de pas lus par réflexion dans
  `UAISense_Hearing::NoiseEvents` (hash anti-doublon) ; constructions des bots
  dans `CustomBots::OnNoise` ; réaction à moins de `shotReactionRadius`
  (2500 uu) vers la source avec log court source/distance/état visé ; mur
  défensif posé au premier tir (édition + matériaux + phase) et remplacé
  quand il casse ; `earlyGameBuildChance` par défaut `0.0` (aucun build au
  début) ; saut au corps-à-corps (`meleeJump`), soin de bouclier après
  chaque deuxième kill, bilan de match `FMatchSummary` et rechargement à
  chaud (`ReloadConfig`, `cheat reloadbotsconfig`). Tests portables et
  compilation CI OK (v1.8.0) ; délégués, file de bruit, mur, saut, soin et
  rechargement non vérifiés en boot.
- **Édition des murs active par défaut et build fights complets (v1.7.0)** :
  `combat.boxEditEnabled` passe à `true` par défaut (exemple JSON et docs
  alignés) ; `CustomBotsBuildFightTick` garde les pièces `WallForward` quand
  l'édition est disponible sur le build (`CustomWallEditAvailable` : liste
  `AllPlayerBuildableClasses` et slot natif `ReplaceBuildingActor` présents),
  et les ignore sinon. `CustomBotsWallEditTick` n'édite pas pendant un soin,
  sous `HideEndTime` ou pendant une file de construction. Tests portables et
  compilation CI OK (v1.7.0) ; l'appel natif `ReplaceBuildingActor` avec
  `Placer` nul n'est pas vérifié en boot.
- **Tests automatiques en CI (v1.6.1)** : `tools/tests/custombots/run_tests.sh`
  compile et exécute avec g++ les modules purs (types, cerveau, navigation,
  combat, survie, équipe, build fight) et valide
  `bots_config.example.json`. Le job `custombots-tests` de
  `.github/workflows/build.yml` le lance sur `ubuntu-latest`. Le lecteur
  Windows `CustomBotsConfig.cpp` et le runtime/contrôleur restent couverts
  par la compilation MSVC ; aucun boot en jeu.
- **Pièges muraux et de plafond (v1.6.0)** : `TrapKindOf`
  (`CustomBotsSurvival.h/.cpp`) classe le piège par son nom de classe
  (`Floor`, `Wall`, `Ceiling`, `None`) ; `CustomBotsTrapTick` pose le piège
  au sol (trace avant, repli sous le bot), sur un mur vertical entre le bot
  et l'ennemi (trace yeux → cible, normale de surface) ou sous un plafond
  (trace vers le haut jusqu'à 4 m, piège renversé). Une classe inconnue est
  laissée de côté. Vérifié localement (g++ sur `CustomBotsSurvival.cpp`) et
  compilation CI OK (v1.6.0) ; orientation mur/plafond à confirmer en boot.
- **Farm actif, valeur des armes et coffres (v1.5.0)** : `WeaponValue` note
  chaque arme (DPS, rareté, bonus boss légendaire/mythique, type) ;
  `IsBetterWeapon` et `WeaponSlotFor` s'en servent pour les échanges (la
  meilleure valeur remplace la plus faible en inventaire plein). `Loot`
  choisit les pickups au score distance × priorité de rareté et le journal
  affiche rareté et valeur. `SearchContainer` ouvre les coffres tant qu'une
  arme est sous légendaire, qu'il manque des munitions (< 120) ou des soins
  (< 2 types), et aussi sur un conteneur désigné par l'état `Search`.
  `Harvest` cherche une cible jusqu'à 25 m (`SphereOverlapActors` + trace de
  vue) et marche jusqu'à elle quand rien n'est à moins de 8 m. Compilation CI
  OK (v1.5.0) ; boot en jeu restant à faire.
- **Boss/sbires MANG et rythme de build (v1.4.0)** : `FCoreAthenaBotManager`
  expose `BossPawns` (`GetBossPawns()`) pour les sbires et boss MANG 12.00
  (pawns player-bot AI, drapeaux kill feed/points ou nom `MANG`/`Hench`/`Boss`).
  `UpdateCurrentTarget` et le snapshot runtime les ciblent sans filtre
  d'équipe ; `Tick` lance `Investigate(Now, true)` pour les bots sans arme
  légendaire/mythique (`bossHuntingEnabled`, `bossHuntRange`, `bossMaxHunters`).
  `IsBetterWeapon` et `WeaponSlotFor` priorisent les armes légendaires et
  mythiques (remplacement de l'arme la plus faible), et `HasLiveMemory`
  oublie les cibles mortes pour ramasser leur butin. Rythme de build :
  `buildFightStartPhase` (défaut 4) coupe les build fights avant la fin de
  partie ; `earlyGameBuildChance` (0,05 en v1.4.0, **0.0 depuis la v1.8.0**)
  gate `DefensiveBuilding`, `Bunker`, `CustomBotsTurboBuild`, le remplacement
  du mur défensif et la boîte de retraite critique au début
  (`ShouldAllowBuild`, `ShouldStartBuildFight`). **Depuis la v1.9.0**, ces
  seuils de phase de tempête sont remplacés par les seuils de vivants
  (`buildPhaseLightAlive` 50, `buildPhaseFullAlive` 20) : plus de chrono.
  Vérifié localement (g++ sur `CustomBotsCombat.cpp`, JSON valide) et
  compilation CI OK (v1.4.0) ; boot restant à faire.
- **Bulle protectrice et pose de pièges (v1.3.0)** : `UseShieldBubble` lit
  `UFortGadgetItemDefinition::AbilitySet`, donne ses aptitudes au pawn et
  active l'aptitude `Bubble`/`Shield` (sinon la première), avec repli de
  `ChooseUtility` sans la Bulle si l'activation échoue ; `CustomBotsTrapTick`
  lit `BlueprintClass` de l'item piège, vérifie `ABuildingTrap`, fait
  apparaître un piège de sol devant le bot, l'initialise
  (`InitializeBuildingActor` + `PostInitializeSpawnedBuildingActor`), le
  marque joueur, règle son équipe et consomme le piège (`survival.trapsEnabled`,
  `trapPlaceDistance`, `trapCooldown`). Vérifié localement sur le module pur
  (`ShouldPlaceTrap`, `ChooseUtility`) ; compilation CI et boot restent à faire.
- **Build fight (v1.2.0, remplacé par les patterns générés v1.9.0)** :
  `CustomBotsBuildFight.h/.cpp` (10 archétypes × 100 variantes = 1000 patterns
  aux layouts de pièces uniques, choix par situation, 4 styles de bot,
  permutation propre à chaque bot) et
  `CustomBotsBuildFightTick` branché dans `Tick` avant `RangeAttack` : analyse
  santé/distance/hauteur/cible encaissée/dégâts/arme/matériaux, files
  `StartBuildingQueue` rapides, fenêtres `Push`/`PushJump` honorées par
  `RangeAttack` (`CustomBotsBuildFightPushActive`), arrêt du build dès que
  l'ennemi est bien en dessous et visible, mur avant omis tant que
  `boxEditEnabled` est faux (doc 06). Vérifié localement sur le module pur
  (1000 layouts uniques) ; compilation CI et boot restent à faire.
- **Branché dans le contrôleur (v1.1.0)** : directive runtime (`SetCustomBotsDirective`),
  inventaire `Utilities`/`Traps` et exécuteurs `CustomBotsUtilityTick`
  (`ChooseUtility` : Rift-To-Go, Boogie-Woogie, Tremplin, Grappin ; Bulle
  protectrice et pose de pièges ajoutées en v1.3.0), édition des murs
  propres/ennemis avec recherche de triangle (`boxEditEnemyWalls`,
  `boxEditTriangle`, toujours sous `boxEditEnabled` opt-in),
  rotation tempête (snapshot : `ShouldRotateToStorm` + `safeZoneEdgeBuffer`),
  regroupement (`StayWithTeam`), focus Hunt, priorité de
  choix d'objectif, soins (`ChooseHealItem`), retraite critique
  (`CustomBotsCriticalRetreat` : boîte ou fuite hors de vue sous
  `healMedkitThreshold`, avant soin ; `survival.criticalRetreat`), turbo-build déterministe
  (`CustomBotsTurboBuild`, plafond de rampes via `CanAddRampFloor`), Endgame
  Tarp (`CustomBotsEndgameTarp`), filtre de réanimation (rayon configuré),
  condition d'émote (`CanEmoteAfterElimination`) et véhicules
  (`ChooseVehicleKind`/`vehicleMinDistance` : `CustomBotsUseVehicle` et
  `CustomBotsVehicleTick`, Quadcrasher, Driftboard, Baller et Motorboat
  Chapitre 2, dormant en 10.40).
- **Bruit et mémoire audio** : depuis la v1.8.0, les tirs des joueurs, bots
  natifs et sbires sont captés par les délégués `OnWeaponEquippedDelegate` /
  `OnLocalAmmoChanged` (natifs `UClass::AddNativeFunction`) et le balayage
  `AmmoCount` de secours ; `OnBotFired` (`FireShot`) et `OnBotDamaged` notent
  le bruit pour les bots ennemis dans `hearingRadius` (`NoteAudioNoise`,
  `NoteGunfireNoise`). Les pas et bruits tiers sont lus par réflexion dans
  `UAISense_Hearing::NoiseEvents` ; les constructions/réparations des joueurs
  (`CreateBuildingActor`/`ServerRepairBuildingActor`) et des bots
  (`BuildPiece`) appellent `CustomBots::OnNoise` (10 m). Un tir à moins de
  `shotReactionRadius` (2500 uu) détourne un bot sans cible active vers sa
  source (log court). Le compteur `CustomRampFloors` du contrôleur est
  reporté au runtime (`GetCustomRampFloors`).
- **Navigation (Lot A)** : `ComputeBusJump` fixe l'heure de saut dans
  `AssignLandingSpots` quand le spot est dans la portée de voile configurée ;
  `DiveSteering`/`diveFarDistance` (`FreeFalling`), `breakRoofOnLanding`
  (`BreakDownFromRoof`), `ShouldSprintJump` (`MoveTowards` sur un chemin),
  `LookAroundYaw` (`UpdateFacing` au calme), `cliffCheckDistance` et
  `UnstickDirection` (`SteerAroundObstacles`), `ShouldHarvestInMotion` et
  `materialHarvestTarget` (`Harvest`).
- **Combo pompe → PM (Lot B)** : `ShouldSwapToSmg` enchaîne la pompe puis la
  PM sous `shotgunRange` dans `ManageWeapon`, retour à la pompe dès qu'elle est
  prête. Pendant le combo, `CustomBotsComboStance` alterne `Crouch`/`UnCrouch`
  (`combat.comboCrouch`, vrai par défaut) et remet le bot debout à la fin.
- **Déjà couvert par le contrôleur de base** : atterrissage toit, combat et
  ciblage natif, dégâts de tempête, saut/chute du bus (repli quand
  `ComputeBusJump` ne s'applique pas).
- **Prise de boîte (Lot B, partielle)** : `boxTakeEnabled` et
  `ShouldTakeEnemyBox` (`boxTakeMaxDistance`) gatent la percée d'un ennemi
  encaissé dans `RangeAttack`, avec `BoxEditPoint` comme point de visée ;
  l'édition d'un mur (propre ou ennemi, en triangle ou fenêtre) par
  `CustomBotsWallEditTick` et le retour au mur plein (`resetEdits`) sont
  branchés derrière `boxEditEnabled` (**true par défaut**, désactivable ; appel
  natif avec `Placer` nul non testé en boot). Search et Loot trient aussi par
  distance au focus du cerveau.
- **`testbot` Chapitre 2 (Lot D)** : sur les builds à bots natifs Epic,
  `TestBot` appelle `SpawnBot` puis `GivePhoebeTestBotLoadout` : armes natives
  remplacées par le fusil et la pompe (`SwapGrantedItems`), 300 munitions par
  arme, 3 Medkits, 6 Bandages et 500 bois/pierre/métal dans l'`AFortInventory`
  du bot Phoebe ; message explicite sans inventaire. Compilé par la CI
  Windows ; non vérifié en boot 12.x ici.
- **Non vérifié ici** : boots headless et tests en jeu (environnement Linux
  sans MSVC/jeu). La compilation `Release | x64` est vérifiée par la CI
  GitHub Actions. Voir `CHANGELOG.md`.

## 1. État actuel (point de départ)

Déjà en place dans `Server/CustomBots/` (commits `17cd38d3`, `7aa695f4`) :

- cerveau à 9 états (`None`, `TravelToPOI`, `Loot`, `Harvest`, `Search`,
  `Hunt`, `Storm`, `Regroup`, `Wander`), cadence 0,20 s par bot et budget
  strict de 15 ms/frame pour 99 bots ;
- 4 ancrages dans le manager/contrôleur de bots (init match, tick cadencé,
  tirs/dégâts via notifications natives sans hook `ProcessEvent`, fin de
  match), plafond de 4 spawns par tick ;
- `bots_config.json` (nombre de bots, plafond de spawn, mode debug, mix de
  difficulté 40/40/20, navigation, combat, survie, équipe) ;
- commande `cheat testbot` : `Sparring <Prénom>` armé (AR, pompe, soins, 500
  matériaux) devant le joueur, protégé du retrait des surplus ;
- mode debug : libellés live `[HUNT] Lucas`, `[TURBO-BUILD] Lucas`,
  `[HEAL] Lucas` via le nom répliqué du player state, nom lisible restauré
  quand le debug est coupé ;
- 5 documents dans `docs/custom-bots/`.

Limites au point de départ (avant l'intégration ci-dessus) :

- le cerveau était une **couche conseillère** : les décisions n'étaient pas
  exécutées par les fonctions du contrôleur de base ;
- aucun build MSVC `Release | x64` ni boot headless n'a encore été validé ;
- sur Chapitre 2 natif (Phoebe), `testbot` utilise l'inventaire du mutateur
  natif, pas le loadout forcé AR/pompe/500 matériaux ;
- les filtres de réanimation et la condition d'émote n'étaient pas branchés
  dans les exécuteurs.

## 2. Objectif final

Des bots custom jouables de 10.40 au Chapitre 2 12.41 :

1. ils exécutent réellement le cerveau dans le contrôleur de base, sans
   régression pour les builds 1.1+ ;
2. le budget CPU reste < 15 ms/frame pour 99 bots, avec au plus 4 spawns par
   tick ;
3. `testbot` et le mode debug donnent un retour immédiat en jeu ;
4. la configuration externe `bots_config.json` pilote le nombre, la
   difficulté et le debug sans recompilation ;
5. chaque étape est compilée en `Release | x64` (MSBuild VS 2022) et validée
   par un boot headless avant push sur `main`.

## 3. Contraintes à respecter (AGENTS.md)

- Seulement les 4 points d'ancrage existants ; aucun hook sur du code moteur
  intact (`UObject::ProcessEvent` compris).
- Aucune boucle de sondage ; le cerveau reste appelé depuis le tick existant
  du manager (`FCoreAthenaBotManagerTickFunction` ou timer de repli).
- Résolution dynamique uniquement : zéro offset hardcodé pour une version,
  tests `Has...`/`IsAvailable()` pour les propriétés et classes optionnelles,
  vérifications strictes `!= nullptr`.
- Conteneurs Unreal (`TArray`, `TMap`, `FString`, `FMath`) ; pas de
  `std::` dans le code de jeu.
- Pas de modification de `CoreClient.dll` ; tout le travail est côté serveur
  (`Server/CustomBots/` + points d'ancrage `#if WITH_SERVER_CODE`).
- Si un nouveau fichier source est ajouté : l'ajouter à la main aux trois
  projets et filtres (règle AGENTS), sans script de synchronisation.
- Rapport honnête : séparer ce qui est vérifié en boot/live de ce qui n'est
  que statique.

## 4. Phases de réalisation

### Phase 0 — Socle vérifié (bloquant)

But : avoir une base qui compile et démarre avant de brancher les
exécuteurs.

| Tâche | Détail | Critère de sortie |
| --- | --- | --- |
| 0.1 Compilation | `Evx.sln` Release x64 avec MSBuild 2022 (chemin complet), corriger les erreurs de compilation éventuelles du module et des ancrages | 0 erreur, 3 DLL Evx (+ copies) générées |
| 0.2 Boot headless 10.40 | Boot serveur de test (port backend de test, jamais 5595), match Battle Royale | `Server ready`, lignes `CustomBots: match init`, aucune ligne `[Fatal]`, aucun nouveau `not found` |
| 0.3 Boot Chapitre 2 | Même vérification sur un build 12.x avec le backport ou Phoebe | Même résultat, aucune erreur |
| 0.4 Baseline CPU | Match de test avec `bots.count` à 99 ou valeur max supportée ; relever `CustomBots: match ended (... avg ..., max ..., deferred ...)` | `max` du cerveau < 15 ms ; aucun dépassement bloquant |
| 0.5 Tests logiques | Vérifications hors runtime des helpers purs (types, cerveau, navigation, survie, équipe, config), sans framework de test | Résultats consignés dans le rapport |
| 0.6 `testbot` | `cheat testbot` en match 10.40 | `Sparring Lucas` apparaît devant le joueur, armé, 500 matériaux |

### Phase 1 — Exécuteurs du cerveau

Chaque lot branche les helpers existants sur les fonctions déjà présentes du
contrôleur de base (`FCoreAthenaBotController`). Aucun nouveau hook : on
appelle les fonctions natives/contrôleur aux moments déjà prévus.

#### Lot A — Navigation et déplacement (doc 02)

| Sujet | À brancher | Fichier cible | Test d'acceptation |
| --- | --- | --- | --- |
| Saut du bus | Angle/heure de saut optimaux, piqué vers toit/coffre, sortie du bus | `CoreAthenaBotController.cpp` (décision de saut) + helpers `CustomBotsNavigation` | Le bot quitte le bus près de sa cible, sans tomber hors zone |
| Atterrissage toit | Casser le toit à la pioche à l'atterrissage | contrôleur (action pioche) | Le bot entre dans le bâtiment sous le toit |
| Sprint-jump / Look Around | Rythme de sprint-jump, coups d'œil périodiques | contrôleur (mouvement/rotation) | Déplacement humain, pas de tremblement ni de blocage |
| Récolte en mouvement | Récolter en avançant sans casser la trajectoire | contrôleur (récolte) | Matériaux augmentent en déplacement |
| Déblocage | Contourner obstacle/falaise, sauter par-dessus un muret | contrôleur (navigation) | Le bot ne reste plus bloqué plus de 2 s |

#### Lot B — Combat et construction (doc 03)

| Sujet | À brancher | Fichier cible | Test d'acceptation |
| --- | --- | --- | --- |
| Perception | Nourrir la cible du contrôleur avec le cône de vision, le `LineTrace` strict, la mémoire 5 s et l'audio | contrôleur (mise à jour de cible) | Le bot réagit à vue/son, ne voit pas à travers les murs |
| Turbo-Build | Poser murs/rampes/sols défensifs via la file de construction existante (`FCoreAthenaBotBuildingQueue`) quand touché avec matériaux | contrôleur (construction) | Le bot se couvre sous le feu, sans escalier infini |
| Prise de boîte | Casser/éditer le mur, créer l'ouverture, remettre les éditions à zéro | contrôleur (édition) | Le bot entre dans la boîte et la remet en état |
| Combo | Pompe puis arme de poing au corps-à-corps (< 15 m) | contrôleur (choix d'arme/tir) | Enchaînement visible à moins de 15 m |
| Limite d'escaliers | Refuser plus de 3 rampes/étages (`maxRampFloors`) | contrôleur (construction) | Aucune tour infinie |

#### Lot C — Survie, véhicules et objets (doc 04)

| Sujet | À brancher | Fichier cible | Test d'acceptation |
| --- | --- | --- | --- |
| Soins | Ordre de priorité (`ChooseHealItem`) et soin à couvert hors combat | contrôleur (utilisation d'objet) | Le bot utilise le bon soin et reste à couvert |
| Rotation tempête | Rejoindre le cercle suivant, gérer les dégâts de tempête | contrôleur (mouvement/objectif) | Le bot entre dans le cercle avant fermeture |
| Endgame Tarp | Tunnel bas en fin de partie (phase ≥ 2, PV < 60 ou sous tir) | contrôleur (construction) | Tunnel construit en zone finale |
| Véhicules | Prendre un véhicule pour une rotation > 200 m, repli en zone sûre | contrôleur (véhicule) | Le bot roule vers le cercle puis descend |
| Utilitaires/pièges | Faille, Bulle, Boogie-Boogie (joueurs), Tremplin, Grappin, pièges selon priorité | contrôleur (objets) | Choix cohérent selon distance/état |

#### Lot D — Équipe et debug (doc 05)

| Sujet | À brancher | Fichier cible | Test d'acceptation |
| --- | --- | --- | --- |
| Regroupement | Distance > 25 m ou coéquipier DBNO → `Regroup` | contrôleur (déplacement) | Le bot rejoint son escouade |
| Réanimation | Filtre `IsReviveCandidateInRange` + zone nettoyée → ranimer | contrôleur (réanimation) | Un coéquipier DBNO à moins de 50 m est ranimé |
| Emote | `CanEmoteAfterElimination` remplace le tirage aléatoire | contrôleur (émote) | Pas d'émote sous menace ou hors cercle |
| `testbot` Chapitre 2 | Donner le même loadout (AR, pompe, soins, 500 matériaux) au bot natif Phoebe, ou conserver et documenter la limite | contrôleur natif/mutateur (sans toucher `CoreClient`) | Test en 12.x validé ou limite clairement affichée |
| Debug | Vérifier `[HUNT] Lucas`, `[TURBO-BUILD] Lucas`, `[HEAL] Lucas` au-dessus de la tête | déjà branché via nom répliqué du player state | Libellé visible et changé à chaque transition ; nom lisible restauré quand debug est coupé |

### Phase 2 — Configuration, administration et performance

1. **Config externe** : vérifier la lecture `bots_config.json` (à côté de
   `Core.dll` ou `BOTS_CONFIG_PATH`), les bornes et le comportement fichier
   absent/invalide. Valider que `bots.count > 0` impose le nombre de bots et
   active les bots Core.
2. **Mode debug** : `"debug": true` active journal + libellés ; vérifier la
   priorité sur les anciens alias `debugLog` et
   `team.debugOverheadLabels`.
3. **Mix de difficulté** : contrôler en jeu que les indices 0-3, 4-7, 8-9
   reçoivent les niveaux 4, 7, 9 ; documenter si le mode de difficulté est
   visible dans les logs.
4. **Anti-pic CPU** : vérifier que `RegisterBot` et `SpawnTestBot` ne
   dépassent jamais `bots.maxSpawnsPerTick` (1-4) et que le budget de frame
   reporte les cerveaux en retard (`deferred`) sans les perdre.
5. **Supervision** : conserver les lignes de log `CustomBots: match init`,
   `match ended` et les transitions ; ajouter si utile un compteur de reports
   par match.

### Phase 3 — Tests et validation

Matrice minimale avant chaque push :

| Vérification | Commande / moyen | Attendu |
| --- | --- | --- |
| Compilation complète | MSBuild 2022 `Evx.sln` Release x64 | 3 DLL Evx (+ copies), 0 erreur |
| Tests des modules purs | `bash tools/tests/custombots/run_tests.sh` (job CI `custombots-tests`) | `CustomBots tests OK`, JSON valide |
| Boot 10.40 | Serveur headless de test, port backend de test | `Server ready`, `CustomBots: match init`, 0 `[Fatal]` |
| Boot Chapitre 2 | Même méthode sur un build 12.x | Même résultat |
| Boots de régression | Builds 1.x/anciens touchés par le code partagé | Aucune nouvelle erreur `not found`/`[Fatal]` |
| `testbot` 10.40 | `cheat testbot` | AR + pompe + soins + 500 matériaux, face au joueur |
| `testbot` Ch2 | `cheat testbot` | Bot natif ou loadout complet selon arbitrage Phase 1 |
| Debug | `"debug": true` | `[HUNT]`, `[TURBO-BUILD]`, `[HEAL]` visibles ; transitions journalisées |
| Budget 99 bots | `bots.count` au maximum, match de test | `max` < 15 ms, reports maîtrisés, ≤ 4 spawns/tick |
| Scénarios en jeu | Observation des états Storm, Regroup, Loot, Harvest, Hunt, Search, TravelToPOI, Wander | Chaque état atteint et libellé correct sur le bot de test |

Rappel : ne pas lancer de client Fortnite ni de match complet sans accord du
propriétaire ; les tests serveur se font en boot headless sur port de test.

### Phase 4 — Nettoyage, documentation et publication

1. Supprimer les helpers devenus inutiles ; garder le module sans code mort.
2. Mettre à jour `docs/custom-bots/01` à `05` (statut réel, limites, ordre
   exact des soins/constructions).
3. Mettre à jour `CHANGELOG.md` avec ce qui est vérifié en boot/live et ce
   qui reste statique.
4. Ajouter les nouveaux fichiers aux `.vcxproj`/`.filters` à la main si Phase 1
   en crée.
5. Commit avec le détail des vérifications ; `git fetch origin && git rebase
   origin/main` ; rebuild si le rebase change du code ; push sur `main`.
6. Laisser la CI publier la release `build-<n>`.

## 5. Ordre conseillé et dépendances

```text
Phase 0 (socle + builds)
  ├─ Lot A Navigation (saut du bus, déplacement) ─┐
  ├─ Lot B Combat/construction ───────────────────┤
  ├─ Lot C Survie/véhicules ──────────────────────┤
  └─ Lot D Équipe/debug/testbot Ch2 ──────────────┘
                ↓
Phase 2 configuration + CPU (99 bots / 4 spawns)
                ↓
Phase 3 matrice de tests (boots + scénarios)
                ↓
Phase 4 nettoyage, docs, push CI
```

Lots A et B d'abord : ils couvrent la majorité du temps de jeu et dépendent
le plus des fonctions de mouvement/combat du contrôleur. C et D peuvent
avancer en parallèle s'ils ne touchent pas les mêmes fichiers du contrôleur.

## 6. Risques et parades

| Risque | Parade |
| --- | --- |
| Erreurs de compilation sur les builds 1.x/Ch2 (membres absents) | Gater chaque accès par `Has...()`/`IsAvailable()` ; ne pas appeler une méthode fatale si absente |
| Budget 15 ms dépassé avec 99 bots | Profiler par bot, réduire les traces, garder l'étalement `Index % 8`, vérifier `deferred` dans le bilan |
| Bots bloqués dans les bâtiments/terrain | Priorité au déblocage et au navmesh du contrôleur ; tester sur plusieurs types de POI |
| Horloge de spawn dépassée | Tester `bots.maxSpawnsPerTick` 1 et 4, vérifier `SpawnsThisTick` |
| Régression sur les bots natifs Chapitre 2 | Ne pas modifier le mutateur Phoebe ; `testbot` délègue sur ce chemin ; garder la limite documentée |
| Conflit avec `CoreClient.dll` | Interdiction de le modifier ; tout reste dans le serveur et les ancrages `#if WITH_SERVER_CODE` |

## 7. Definition of done

- [ ] Compilation `Evx.sln` Release x64 propre (`Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`, 0 erreur).
- [ ] Boots headless 10.40 + Chapitre 2 + régressions ciblées : `Server ready`, `CustomBots: match init`, aucune nouvelle erreur.
- [ ] Les lots A à D exécutent leurs décisions en jeu ; chaque test d'acceptation observé (lots A à D branchés en statique, dont véhicules Quadcrasher/Driftboard/Baller/Motorboat, `testbot` Chapitre 2, utilitaires Rift/Boogie/Tremplin/Grappin/Bulle protectrice,   pose de pièges et édition murs propres/ennemis/triangle ; édition des murs active par défaut (`boxEditEnabled: true`, désactivable) ; aucun boot effectué).
- [ ] `testbot` conforme (loadout complet ou limite Ch2 documentée).
- [ ] `bots_config.json` pilote nombre, difficulté, debug ; bornes respectées.
- [ ] 99 bots : budget cerveau < 15 ms/frame, ≤ 4 spawns/tick.
- [ ] Docs 01-05 et CHANGELOG à jour ; commit poussé sur `main` après rebase ; rapport honnête live/statique.

## 8. v1.12.2 — fermeture des fragilités du pont Phoebe

- [x] **Limite partagée `testbot`** : capacité native
  `min(bots.count ou panneau, maxBots)` (ou `maxBots` si 0) ; testbots comptés
  et prioritaires, réguliers en surplus ; précheck `CanSpawnNativeTestBot`
  avec refus clair avant spawn ; marquage testbot avant loadout (jamais de pawn
  orphelin) ; refus clair côté Core à `maxBots` ; runtime CustomBots apparié par
  pointeur de wrapper et mémoire remise à zéro quand le pawn change.
- [x] **BT Epic qui résiste** : `StopLogic` avec `Reason` sans `StopMovement`
  avant confirmation ; vérification `IsRunning`/`IsPaused` chaque tick ; retry
  toutes les 2 s ; un seul avertissement après deux échecs ; Epic continue de
  piloter le bot (jamais figé) ; `StopMovement` seulement après arrêt confirmé.
- [x] **Respawn** : `OnNativeConfigured` remet les essais à zéro sans effacer
  les avertissements ; au sol `RefreshNative` garantit soit la prise en main,
  soit un BT Epic lancé (surplus / CustomBots désactivé), dans tous les cas.
- [x] **Audit API 12.x** : délégués, offsets, noms et natives vérifiés contre le
  SDK 12.41 ; manques documentés dans `03_COMBAT_AND_TURBO_BUILDING.md` §0.1
  (`PauseLogic`/`StopTree`/`Cleanup` non réfléchies, `RestartLogic` relance,
  `AddWorldItem` non UFUNCTION, `PlaceBotOnTeam` par chaîne, `OnBotConfigured`
  par call site, `bCanActivateBotsBrain` dynamique).
- [x] **Pilote natif complet** : `SyncSpectatorInventory` après rechargement ;
  repli `PlacePawnBesideVehicle` si `ServerOnExitVehicle` échoue ; couverture
  vérifiée (path following, strafe, saut, tir, rechargement, soin, pioche,
  pose/édition de mur, build fight, rampes, véhicule, tempête, réanimation).
- [x] Docs, tests portables et JSON, CI Windows, release v1.12.2.
- [ ] Validation en jeu 12.x par Orlan (checklist `TEST_VENDREDI.md` §13).


## 9. v1.12.3 — bots Phoebe jamais passifs et pont sans supposition

- [x] **Cerveau jamais passif** : cible morte nettoyée (`IsKilledTarget`,
  DBNO conservé), hors portée approchée même en sniper posté, sans ligne de
  vue approche puis balayage (timeout 1,25 s puis Hunt/Search/Wander), sans
  arme/munitions pioche + charge/évasion 700 uu, inventaire natif indisponible
  → arme tenue native puis pioche/évasion, cible introuvable → Hunt/Search/
  Wander, tempête → seuil `Storm` 0,75 + pas de soin hors zone (contact
  ≤ 600 uu continue le combat).
- [x] **Combat Phoebe** : saut ≤ 30 m déjà câblé (garde mouvement/Jump),
  strafe native 0,30–0,65 s / 4,5 / 1,0, réaction totale plafonnée 0,50 s
  (`CombatReactionDelay`), mur au premier tir, build fight, soin à couvert,
  combat joueurs + bots ; cible morte nettoyée dans `RangeAttack` et
  `UpdateCurrentTarget`.
- [x] **Accesseurs manquants 12.x** : helpers `Has...()` sur `AFortPawn`,
  `AFortWeapon`, `ACharacter` ; propriétés optionnelles à la réflexion ;
  wrappers `Jump`/`AddMovementInput`/`PawnStartFire`/`PawnStopFire`/
  `EquipWeaponDefinition`/`IsDead` via `FindStaticFunction_...()` ; audit à la
  prise en main et avertissements uniques par bitmask ; replis complets §0.4.
- [x] **Variantes 12.x** : cible supportée 12.41 vérifiée SDK ; pas d'offset ni
  de nom 12.41 codé en dur ; 12.00/12.10/12.21/12.30 via réflexion/finders et
  replis, documentées non vérifiées en jeu.
- [x] **Non-régression 10.40** : nouveaux comportements/replis gatés
  `bNativeBridge && CustomBots::IsEnabled()` ; wrappers moteur sûrs uniquement
  quand l'accesseur manque ; 10.40 inchangé.
- [x] **Code mort** : anciennes branches passives remplacées (pas empilées),
  script de patch temporaire supprimé, aucun helper mort ajouté.
- [x] Docs 01/03/05, checklist §13, plan et CHANGELOG alignés ; test portable
  et JSON exécutés une fois ; commit poussé, CI MSBuild Windows verte,
  release v1.12.3 (`Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`).
- [ ] Validation en jeu 12.x par Orlan (checklist `TEST_VENDREDI.md` §13).

## 10. v1.12.5 — anti-blocage et qualité de déplacement

- [x] **Stagnation** : suivi de position + délai court selon l'état (1,5 s
  combat/tempête, 2,5 s long trajet, 2 s sinon), étapes saut/pas de côté,
  contournement latéral dégagé, abandon cible/but avec détour 700 uu/2 s ;
  reset sur progression > 1,4 m, arrêt ou action volontaire.
- [x] **Alliés** : séparation douce 160 uu, priorité en couloir/porte
  (`BotIndex` le plus bas, joueur = -1), yield latéral 0,45 s, scan 0,15 s.
- [x] **Obstacles/terrain** : saut par fenêtre/ouverture (`JumpThroughOpeningAhead`),
  portes/baies/murs/pentes via `OpenDoorInTheWay`, `SteerAroundObstacles`,
  `FreeItself` et contournement latéral.
- [x] **Cibles inaccessibles** : `ShouldAbandonTarget` (3,5/2,5 s ou 5 s),
  marquage 8 s, saut au ciblage/boss/bruit/mémoire, focus Hunt ignoré, hors
  zone ignoré, retour Hunt/Search/Detour.
- [x] **Combat propre** : pas de tir sans LOS (hors prise de boîte), pas de
  tir/dégât allié (`AllyInLineOfFire`, `FireShot`, `RangeAttack`,
  `ApplyBotDamage`), pas de gêne alliée devant une porte.
- [x] **Non-régression 10.40** : règles gatées `CustomBots::IsEnabled()` sur
  les deux pawns, timings/constantes 10.40 inchangés.
- [x] **Tests et docs** : test portable unique étendu vert, docs 01/02/03/05,
  checklist §13, plan et CHANGELOG alignés.
- [ ] Compilation CI Windows, release v1.12.5 (Core.dll, CoreClient.dll,
  CoreRedirect.dll) et validation en jeu par Orlan.
