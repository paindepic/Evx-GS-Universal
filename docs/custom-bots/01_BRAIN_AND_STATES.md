# 01 — Cerveau, états et cadence CPU (Evx / CustomBots)

> [!WARNING]
> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Ce document analyse d'abord comment `Server/` (`Core.dll`, cible du projet
`Server` de `Evx.sln`) s'appuie sur le tick, les événements `ProcessEvent`, le cycle de
match et la réflexion UE4 d'Evx (base CoreV2).
Il décrit ensuite le module isolé `Server/CustomBots/` : ses 4 ancrages, sa
machine à 9 états, le mix de difficulté par partie et la structure complète de
`bots_config.json`. Cible : Evx 10.40 → Chapitre 2 12.41 (variante vérifiée
SDK) ; les autres 12.x (12.00, 12.10, 12.21, 12.30) passent par la même
réflexion dynamique et les replis d'accesseurs (`03_COMBAT_AND_TURBO_BUILDING.md`
§0.3–0.5).
dynamique native (aucun offset spécifique à une seule version).

Le module vit dans `Server/CustomBots/` et compile uniquement dans `Core.dll`
(projet `Server/Server.vcxproj`, `WITH_SERVER_CODE=1`). Il n'est pas compilé
dans `CoreClient.dll` ni dans `CoreRedirect.dll` : chaque référence dans les
fichiers partagés est entourée de `#if WITH_SERVER_CODE`.

## 0. Analyse brève : `Server/` et le cycle de vie Evx

### 0.1 Démarrage, `Tick` et cadence serveur

- `Server/dllmain.cpp` appelle `Boot::Initialize()` à l'attachement de
  `Core.dll`. `Server/Boot.cpp` initialise le log, MinHook, les permissions de
  triche et les réglages serveur, puis `InstallHooks()` prépare les points
  d'entrée du jeu (swaps de vtables et redirections de fonctions strippées
  uniquement ; les fonctions intactes sont appelées par leurs API).
- Le travail long de démarrage est poussé sur la première frame du game thread
  via `GameThread::Enqueue` (`Core/Public/GameThread.h`), avant les ticks du
  monde. `Boot.cpp` y fixe la cadence serveur avec
  `UGameEngine::SetServerTickRate()` (30 Hz) et résout les finders et classes
  dynamiques (`Finder::Resolve...`).
- Un `Tick` de jeu Evx vient du tick du monde Unreal ou de la fonction de
  tick d'un acteur/manager. Le manager de bots enregistre sa propre
  `FCoreAthenaBotManagerTickFunction` (`TG_PrePhysics`, chaque frame, activée
  sur serveur dédié) ; si l'enregistrement `FTickFunction` n'existe pas sur le
  build, il retombe sur un timer du `FTimerManager` du monde.
- Conséquence pour `Server/CustomBots/` : aucun thread, aucune boucle de
  sondage et aucun timer supplémentaire. Le cerveau est appelé depuis le
  `Tick` existant du manager (ancre 2), avec sa propre cadence de 0,20 s par
  bot et son budget strict de 15 ms par frame.

### 0.2 `ProcessEvent` et appels de fonctions réfléchies

- Evx ne hooke pas globalement `UObject::ProcessEvent` (code moteur intact).
  `Core/Public/Finder.h` et `Core/Private/Resolve.cpp` résolvent son index de
  vtable (`Finder::ResolveProcessEvent()`, `Natives::ProcessEventIndex`) pour
  que le moteur et les appels de fonctions Blueprint/UFunctions passent par
  lui normalement.
- `Core/Public/ReflectionParams.h` (`Reflection::FParams`) prépare un tampon
  de paramètres à partir de la `UFunction`, retrouve chaque paramètre par nom
  (`FindPropertyByName`) et appelle `Object->ProcessEvent(Function, Buffer)`
  pour exécuter une fonction réfléchie. Les événements de jeu (dégâts, tirs,
  changements de phase, délégués) arrivent par le flux natif du jeu et
  `ProcessEvent` côté Unreal.
- Seul `Server/Diag1157.cpp` installe temporairement un échange de vtable
  `ProcessEvent` sur `UAbilitySystemComponent` (diagnostic ciblé, pas un hook
  global). `Server/CustomBots/` n'ajoute aucun hook `ProcessEvent`.
- Conséquence pour l'ancre 3 « ProcessEvent (tirs / dégâts) » : les tirs et
  dégâts déclenchés par le Gameplay Ability System sont captés par les deux
  notifications natives déjà présentes dans Evx — `ApplyBotDamage` dans le
  manager et la baisse de vie/bouclier lue dans le tick du contrôleur — puis
  transmis à `CustomBots::OnBotDamaged`. Le flux de dégâts n'est pas modifié.

### 0.3 Cycle de match

- À la fin de l'initialisation du monde, `AFortGameModeZone::FinishWorldInitialization`
  (`FortGameModeZone.cpp`) appelle `Athena->BindMatchEvents()` puis
  `FCoreAthenaBotManager::Create(Athena)`. C'est le point de création du
  manager de bots, utilisé comme ancre 1 (Init match) par
  `CustomBots::OnMatchInit`.
- `Server/Boot.cpp` installe les redirections/vtables des fonctions de game
  mode (dont `AFortGameModeAthena::HookVTables`, `HookCallSites`,
  `HookMatchAssignmentVTables`, `HookBuildingVTables`, les mutateurs et les
  événements de phase). Les événements de playlist, d'échauffement, de bus,
  de tempête et de fin de partie arrivent par les délégués et les fonctions
  natives du jeu.
- La phase du match est lue via `AFortGameStateAthena::GamePhase`
  (`EAthenaGamePhase`) et ses événements `GamePhaseChanged`. Le manager
  détecte `GetEndGame` dans son `Tick` : c'est l'ancre 4 (Fin de match),
  `CustomBots::OnMatchEnded`, qui journalise le bilan CPU et remet le runtime
  à zéro.
- Les bots Core (10.40 et builds sans Phoebe) sont créés, possédés et mis à
  jour par `FCoreAthenaBotManager` et `FCoreAthenaBotController`.
- **Pont natif Phoebe (Chapitre 2 / 12.x)** : les pawns créés par
  `BP_Phoebe_Mutator_C` via `AFortAthenaAIBotController` sont enregistrés dans
  `FCoreAthenaBotManager::NativeBots` (à la configuration du bot et par scan
  périodique). Chaque wrapper `FCoreAthenaBotController` (`bNativeBridge`)
  **prend le pawn en main dès le début de la manche** (v2.1.0) :
  échauffement, bus, vol de départ, chute, parachute et sol sont pilotés par
  le CustomBot. La prise en main a lieu au tick du manager suivant
  `OnNativeConfigured` (la configuration native termine `SetStartupInventory`
  et démarre le BT, que `StopNativeBrain` arrête aussitôt) ; aucun état de
  pawn (vol, avion, échauffement) ne la diffère plus. `StopNativeBrain()`
  appelle `StopLogic` avec `Reason` (Safe stop) et vérifie
  `IsRunning`/`IsPaused` ; la propriété reste tenue même si l'arrêt est encore
  en cours, `RunBehaviorTree` refuse alors tout démarrage du BT Epic et
  `RefreshNative` retente l'arrêt à chaque tick. Le BT Epic ne reprend jamais
  la main avant la mort, la fin de manche ou `enabled: false` :
  `ExitAircraft` ne relance plus le BT, `PlaceBotsInAircraft` ne redémarre pas
  celui des pawns possédés, `RefreshNative` arrête toute relance (faille,
  tremplin, respawn, réanimation, `RestartLogic`) et conserve la propriété
  après une mort (`OnNativePawnLost`) pour reprendre le pawn suivant. Le bus
  est piloté par le CustomBot : `UpdateFlightPath` assigne aussi un POI et
  l'heure de saut optimale aux bots natifs, `TickNativeAircraft` saute et
  `FreeFalling` descend vers le POI. `RefreshNative` garantit aussi qu'un pawn
  surplus ou quand CustomBots est désactivé a bien son BT Epic lancé
  (`StartNativeBrain`, `ReleaseNative` sur `enabled: false` ou fin de match) ;
  les avertissements restent uniques sur toute la manche. Un saut, une chute
  ou un véhicule ne relâche pas le pawn (pas de double cerveau).
  L'inventaire natif est importé dans l'état virtuel du cerveau avec ses GUIDs
  d'origine (pioche conservée, armes, soins, utilitaires, pièges, munitions,
  matériaux) : aucun item natif n'est supprimé ni recréé. Le tick du
  contrôleur, les directives CustomBots et `FollowPath` (navmesh natif via
  `MoveTowards`/`MoveToLocation`) pilotent le même pawn sans le recréer ni le
  téléporter. À la mort, le jeu natif garde la main (drop, respawn, comptage,
  condition de victoire) ; `OnBotConfigured` réinitialise le wrapper pour le
  pawn suivant (compétences, cibles, rechargement, inventaire). Le pont
  journalise une ligne à la prise en main et une ligne à chaque rendu, avec
  la raison, jamais par tick.
- Sur ces builds, le tick du manager est activé par `Create`/`SetSettings`
  dès que CustomBots est actif ; `bots.count` (ou le nombre du panneau si
  `bots.count` vaut 0), `team.teamSize` (regroupement des bots natifs par
  `PlaceBotOnTeam`), la difficulté (`InitializeSkills`), les noms lisibles
  (`PickNativeBotName`) et `testbot` passent par le pont. La limite effective
  est `min(bots.count ou panneau, brain.maxBots)` (ou `maxBots` si aucun
  nombre n'est demandé) ; avec `bots.count` à 20 par défaut, les bots sont
  présents dès la première partie sans réglage du panneau ; les testbots sont comptés dedans et prioritaires,
  les bots réguliers en trop passent surplus (non pilotés, BT Epic relancé,
  ligne unique) sans détruire leur contrôleur. Un `testbot` est refusé proprement
  avant spawn si la limite est déjà pleine de testbots, sinon il remplace un
  régulier (devenu surplus) ; il est marqué dès le spawn, avant son loadout,
  pour ne jamais laisser de pawn orphelin. Les wrappers en surplus ou disparus
  ne reçoivent plus de directive et ne comptent plus dans `maxBots` ; le
  runtime CustomBots les apparie par pointeur de wrapper et remet à zéro leur
  mémoire quand le pawn change (respawn). À la fin de match, tous les wrappers
  natifs sont rendus au BT Epic avant l'arrêt du tick ; un rechargement après
  la fin de match ne relance rien.

### 0.4 Réflexion UE4 dans Evx

- `Core/Public/Reflection.h` expose `Reflection::FTypeInfo` (classe ou
  `UScriptStruct`, nom natif et paquet, anciens noms acceptés) et
  `Reflection::FMemberInfo` (propriété réfléchie d'un propriétaire donné, avec
  taille, type et disponibilité `IsAvailable()`). Les offsets sont lus depuis
  la structure Unreal résolue au runtime (`FindPropertyByName`,
  `GetOffset_ForInternal()`), jamais écrits en dur pour une version.
- `Finder` et `Core/Private/Resolve.cpp` retrouvent les `UFunction`, slots de
  vtable, pointeurs de fonctions et classes par nom ou par motif propre au
  build ; les résultats sont stockés dans `Core/Public/Natives.h` et les
  builders `Has...`/`IsAvailable()` permettent aux builds plus anciens
  d'ignorer proprement ce qui n'existe pas.
- `Reflection::FParams` copie les paramètres avec `InitializeStruct` /
  `DestroyStruct` et `UStruct::GetStructureSize` pour ne jamais dépasser la
  frame attendue par `ProcessEvent`.
- Conséquence pour `Server/CustomBots/` : toutes les lectures passent par les
  accesseurs publics de `FCoreAthenaBotManager` et de
  `FCoreAthenaBotController` (eux-mêmes construits sur cette réflexion) et par
  les tests `Has...()` des propriétés. La classe de contrôleur est cherchée à
  l'exécution (`/Script/FortniteGame.FortAthenaAIBotController`, repli
  `AAIController`), sans offset ni adresse fixe.

## 1. Architecture modulaire `Server/CustomBots/`

| Fichier | Rôle |
| --- | --- |
| `CustomBotsTypes.h/.cpp` | Enums `EBrainState` (9 états), `EDifficulty`, noms lisibles, snapshot `FBotSnapshot`. |
| `CustomBotsConfig.h/.cpp` | Lecture de `bots_config.json`, valeurs par défaut, bornes, journal. |
| `CustomBotsBrain.h/.cpp` | `ChooseState`, `DifficultyForIndex`, `ResolveSkillLevel`. |
| `CustomBotsNavigation.h/.cpp` | Saut du bus, piqué, sprint-jump, Look Around, récolte en mouvement, contournement. |
| `CustomBotsCombat.h/.cpp` | Cône de vision, `LineTrace` strict, mémoire de cible, audio, Turbo-Build, combo, Box-Take. |
| `CustomBotsSurvival.h/.cpp` | Ordre de soin, rotation de tempête, Endgame Tarp, véhicules, utilitaires. |
| `CustomBotsTeam.h/.cpp` | Escouade, réanimation, emote, libellés `[STATE] Nom` / `[TURBO-BUILD]` / `[HEAL]`. |
| `CustomBotsRuntime.h/.cpp` | Orchestration : contexte par bot, cadence 0,20 s, budget 15 ms, ancrages, libellé de debug, journalisation. |
| `bots_config.example.json` | Exemple complet de configuration externe. |

Règles appliquées :

- **Module isolé** : seul `Server/CustomBots/` contient la logique ; les
  fichiers partagés ne portent que les 4 appels d'ancrage sous
  `#if WITH_SERVER_CODE`. Aucun nouveau hook, aucune boucle de sondage.
- **Zéro offset hardcodé** : toutes les valeurs viennent des accesseurs publics
  de `FCoreAthenaBotManager` et `FCoreAthenaBotController`, des propriétés
  réfléchies (`APlayerState::HasPlayerNamePrivate()`, `HasPlayerId()`, etc.) et
  de recherches de classes par nom (`FindObject<UClass>` /
  `/Script/FortniteGame.FortAthenaAIBotController`, repli `AAIController`).
  Aucune adresse mémoire ni aucun décalage de structure n'est écrit en dur.
- **Vérifications strictes `!= nullptr`** : chaque acteur, pawn, contrôleur,
  player state, manager et pointeur de config est testé avant usage
  (`if (!Manager)`, `if (!Pawn)`, `if (!Bot)`, `if (!World)`…). Un bot détruit
  ou en attente de destruction (`IsPendingKill()`) est ignoré.
- **Aucun hook sur du code moteur intact** : `UObject::ProcessEvent` n'est pas
  hooké (règle `AGENTS.md`). Voir § 2.3 pour l'ancre « ProcessEvent ».
- **Aucune boucle de sondage autonome** : le cerveau est appelé par le tick
  existant de `FCoreAthenaBotManager` (`FCoreAthenaBotManagerTickFunction` ou
  timer de repli).
- **Conteneurs Unreal** : `TArray`, `FString`, `TMap`, `TWeakObjectPtr` et
  `FMath` dans le code de jeu. Le parseur JSON interne du `.cpp` de config
  utilise `std::wstring`/`std::vector`, comme `Core/Configuration`.
- **Portabilité 10.40 → 12.41** : les signatures varient d'une version à
  l'autre ; seules les API publiques stables de Core et les accesseurs
  `Has...`/`GetMember_...` sont utilisés. Les classes absentes d'une version
  sont traitées comme nulles sans faire échouer le match. Variante cible
  vérifiée SDK : 12.41 ; 12.00/12.10/12.21/12.30 ne sont pas vérifiées en jeu
  et s'appuient sur les replis d'accesseurs (un avertissement unique par
  manque, `03_COMBAT_AND_TURBO_BUILDING.md` §0.4).

**v1.12.3 — jamais passif et pont sans supposition** : côté pawn Phoebe, une
cible morte est nettoyée (`IsKilledTarget`, le DBNO reste une cible à finir),
une cible hors de portée est approchée (même pour un sniper posté), une cible
sans ligne de vue est approchée puis balayée (timeout 1,25 s puis `Hunt` /
`Search` / `Wander`), un bot sans arme chargée prend la pioche ou évade
(700 uu), un inventaire natif indisponible importe l'arme tenue du pawn puis
retombe sur pioche/évasion, une cible introuvable déclenche chasse/balayage et
la tempête fait courir au cercle (seuil `Storm` 0,75) sauf contact ≤ 600 uu.
Tableau complet des replis dans `03_COMBAT_AND_TURBO_BUILDING.md` §0.3 ; audit
des accesseurs manquants (§0.4) : un seul avertissement par accesseur et
repli sûr. Tous ces changements sont réservés au pont natif
(`bNativeBridge && CustomBots::IsEnabled()`) : 10.40 garde son comportement.

## 2. Les 4 ancrages Evx

| # | Ancre | Fonction hôte | Appel ajouté |
| --- | --- | --- | --- |
| 1 | Init match | `FCoreAthenaBotManager::Create` (`CoreAthenaBotManager.cpp`) | `CustomBots::OnMatchInit(GameMode)` |
| 2 | Tick cadencé 0,20 s | `FCoreAthenaBotManager::Tick`, juste après `RefreshEnemies(Now)` (les wrappers natifs pris en relais sont ensuite tickés dans la même frame) | `CustomBots::OnManagerTick(Now, DeltaSeconds)` |
| 3 | ProcessEvent (tirs / dégâts) | `FCoreAthenaBotManager::ApplyBotDamage`, contrôle de baisse de vie/bouclier dans `FCoreAthenaBotController::Tick` et `FCoreAthenaBotController::FireShot` | `CustomBots::OnBotDamaged(Victim, Attacker, Damage)` ; `CustomBots::OnBotFired(Shooter)` |
| 4 | Fin de match | `FCoreAthenaBotManager::Tick`, branche `EAthenaGamePhase::GetEndGame` (état « fin de match » / `GetEndGame`) | `CustomBots::OnMatchEnded()` |

### 2.1 Ancre 1 — Init match

`OnMatchInit` réinitialise entièrement l'état runtime (contextes de bots,
compteurs, statistiques, tables de correspondance) et journalise la config
active. Elle est appelée une fois par match, quand le game mode crée le
manager.

### 2.2 Ancre 2 — Tick cadencé 0,20 s

Le cerveau n'est pas évalué à chaque frame pour chaque bot : `OnManagerTick`
suit `ThinkIntervalSeconds` (défaut `0.20 s`) avec un étalement par index
(`Index % 8`) pour éviter que tous les bots ne calculent dans la même frame.
Chaque bot mémorise `NextThinkAt` et n'est recalculé que lorsque
`Now >= NextThinkAt`.

### 2.3 Ancre 3 — ProcessEvent, tirs, constructions et bruit

Le jeu déclenche les tirs et l'application des dégâts via le Gameplay Ability
System, lui-même atteint par `UObject::ProcessEvent`. Conformément à
`AGENTS.md`, `ProcessEvent` (code moteur intact) n'est **pas** hooké. Evx
expose déjà deux notifications fiables des dégâts :

1. `FCoreAthenaBotManager::ApplyBotDamage` : dégâts appliqués par Core aux
   bots (tirs de bots, explosions, tempête) ;
2. la baisse de `GetHealth() + GetShield()` détectée dans le tick du
   contrôleur de base pour les tirs venant des joueurs ou d'armes natives.

Ces deux chemins alimentent `CustomBots::OnBotDamaged(Victim, Attacker, Damage)`.
Depuis la v1.8.0, les tirs sont en plus captés **dès le tir** sans modifier le
moteur :

- deux natifs ajoutés par `UClass::AddNativeFunction` (`OnWeaponEquippedDelegate`
  sur `AFortPawn`, `OnLocalAmmoChanged` sur `AFortWeapon`) écoutent les
  délégués déjà diffusés par le jeu. Les pawns et armes des joueurs, bots
  natifs et sbires sont suivis et liés par `AddUniqueDynamic` (`WatchPawnWeapon`,
  `RefreshWeaponWatchers`) ; les bots Core restent couverts par
  `CustomBots::OnBotFired(Shooter)` depuis `FireShot` (voie native ou voie
  Core) ;
- chaque baisse d'`AmmoCount` ou signal `OnLocalAmmoChanged` appelle
  `NotifyGunfire`, qui note le tir (`NoteGunfireNoise`) pour les bots ennemis
  dans `hearingRadius` ; un balayage de secours dans `OnManagerTick`
  (`PollWeaponWatchers`) compare `AmmoCount` au tick précédent si un délégué
  manque sur un build, un seul avertissement est journalisé (jamais un par tick) et le balayage `AmmoCount` prend le relais ;
- les bruits de pas et autres bruits tiers sont lus par réflexion dans
  `UAISense_Hearing::NoiseEvents` (même chaîne
  `PerceptionSystem -> Senses -> AISense_Hearing` que `DescribeHearingSenses`
  dans `FortCheatManager`), avec un hash de file pour ne pas rejouer un
  événement qui n'est pas vidé et un rayon borné à `hearingRadius` ;
- les constructions des bots (`BuildPiece`) appellent `CustomBots::OnNoise`
  (rayon 10 m), comme celles des joueurs (`AFortPlayerController::CreateBuildingActor`
  et `ServerRepairBuildingActor`, dans `FortPlayerControllerBuilding.cpp`).

Un tir entendu à moins de `shotReactionRadius` (2500 uu = 25 m par défaut) est
mémorisé avec sa source (`NoteGunfireNoise`). Si le bot n'a pas de cible
active, `ShouldReactToGunfire` déclenche la réaction : le cerveau vise la
source, le contrôleur la reçoit par `SetCustomBotsDirective` et la choisit
dans `UpdateCurrentTarget` lorsqu'elle est à portée et encore ennemie. Un log
court et throttlé (2 s par source) indique la source (joueur ou bot), la
distance et l'état visé : `CustomBots: Lucas hears gunfire from Player_1
(player) at 1420 uu: no active target -> hunt` ou `target Emma (active,
kept)`.

La fonction `OnBotDamaged` mémorise la cible, l'attaquant, l'heure et le bruit
audio associé pour le Turbo-Build défensif et la réaction aux tirs, sans
modifier le flux de dégâts. Le contexte runtime du bot est retrouvé par
pointeur (`TWeakObjectPtr<FCoreAthenaBotController>`), pas par index de
tableau : un bot de test apparu en cours de match ne peut pas écrire dans le
contexte d'un autre bot. Si le bot n'a pas encore été vu par le cerveau (moins
de 0,20 s), le dégât est ignoré jusqu'à sa première pensée.

### 2.4 Ancre 4 — Fin de match

À l'entrée dans la phase `GetEndGame`, le manager rend tous les wrappers
natifs (`ReleaseNative("endgame")`, sans relancer le BT Epic), appelle
`OnMatchEnded` puis arrête le tick et sort du `Tick` courant. `OnMatchEnded`
journalise le bilan complet du match puis remet le runtime à zéro :
`FMatchSummary` compte les bots créés, les entrées dans chaque état
(`RecordMatchState`, `FormatMatchStates`), les mises à jour du cerveau, le
temps moyen (`MatchSummaryAverageMs`) et maximum, les reports pour budget et
les compteurs d'événements plafonnés (`FormatMatchCounters` : rotations et
dégâts de tempête, dégâts, bruit/écartés, accesseurs usages/avertissements,
surplus, échecs BT démarrage/arrêt, dépassements de budget). La ligne
produite est
`CustomBots: match summary: N bots, states [LOOT 2, HUNT 5], M brain updates,
avg ... ms, max ... ms, D deferred reports; counters: storm 0/0, damage 0, noise 0/0 clamped, accessors 0/0 warns, surplus 0, bt 0/0, budget 0`.
Un match sans activité CustomBots (désactivé dès le départ) ne produit ni
lignes de tick ni bilan. Les délégués sont désabonnés au reset (pawns et
armes), et `InitDelegateNatives` n'est appelé qu'au premier tick actif.

### 2.5 Budget CPU : < 15 ms/frame pour 100 bots, max 4 spawns/tick

- **Plafond** : `brain.maxBots = 100` contextes au maximum (les 100 bots
  natifs d'une partie Phoebe tiennent dans le runtime) ; `bots.count` est
  borné 0-100 (défaut `20` = bots visibles sans réglage backend, `0` =
  panneau/backend, `> 0` = nombre imposé).
- **Cadence** : 0,20 s par bot, étalée en 8 tranches de 25 ms. À 100 bots,
  cela fait environ 500 mises à jour/s, soit ~16,7 cerveaux par frame à 30 Hz.
- **Budget strict par frame et garde-fou** : en début de boucle,
  `FrameStartMs = FPlatformTime::Seconds() * 1000`. Avant chaque bot dû, si
  `FPlatformTime::Seconds() * 1000 - FrameStartMs >= brain.frameBudgetMs`
  (défaut `15.0 ms`), le bot est **reporté** (`Deferred++`) et reste dû pour la
  frame suivante (son `NextThinkAt` n'avance pas). Si un seul cerveau dépasse
  le budget (`ThinkMs > FrameBudgetMs`), `BudgetOverruns++`, les autres bots
  dus sont reportés, la boucle s'arrête pour cette frame et un avertissement
  unique par match est écrit (`a brain thought took ... over the ... ms frame
  budget`).
- **Pas d'allocation dans la boucle** : les contextes `FBotRuntime` sont
  persistants et mis à jour en place (plus de reconstruction de `Bots` ni de
  copie de `FString` par frame) ; les tableaux de coéquipiers et de candidats
  sont des buffers scratch réutilisés ; `EnforceNativeBotLimit` fait deux
  passes sans allocation ; `NoteNoiseForBots` itère directement les contextes
  (pas de `GetAllBots` ni de `FindRuntime` linéaire par auditeur).
- **Pas de recherche O(n²) coûteuse** : `RefreshEnemies` remplit
  `EnemyPawnBots` en parallèle de `EnemyPawns` ; `UpdateCurrentTarget` lit le
  wrapper propriétaire en O(1) par ennemi au lieu d'un `FindBot` linéaire
  (O(n²) par bot pour 100 bots) ; le tri des candidats utilise `Algo::Sort`
  (sans allocation) et un seul scan des ennemis pour l'attaquant. La file de
  bruit est plafonnée à 32 entrées par scan et 100 auditeurs par événement
  (les surplus sont comptés dans `NoiseClamped`).
- **Max 4 spawns par tick** : le manager tient `SpawnsThisTick`, remis à zéro
  au début de chaque `Tick()`. `RegisterBot` et `SpawnTestBot` refusent tout
  nouveau spawn si `SpawnsThisTick >= CustomBots::GetMaxSpawnsPerTick()`
  (`bots.maxSpawnsPerTick`, borné 1 à 4, défaut `4`). Cela lisse les pics de
  spawn (création de contrôleur, player state, pawn, inventaire) sur plusieurs
  frames.
- **Coût du snapshot** : un seul `LineTraceSingle` par ennemi éligible dans le
  cône de vision, aucune allocation dans `ChooseState`, pas de trace pour les
  ennemis hors cône ou hors portée. Estimation à 30 Hz pour 100 bots :
  ~16,7 cerveaux par frame ; chaque cerveau parcourt ~100 ennemis (la plupart
  éliminés par portée/cône avant trace), un petit nombre de traces et les
  listes locales de loot/conteneurs. Coût typique attendu : quelques ms par
  frame au plus, plafonné à 15 ms par le budget.
- **Mesure** : le test portable `TestLoad99Bots` (99 bots, 1800 ticks,
  178 200 mises à jour, mesure hors moteur) donne un cerveau ~0,000 ms/bot,
  un tick moyen de 0,0046 ms et un pire tick de 1,5845 ms pour 0 report ; la
  mesure réelle en jeu figure dans `avg`/`max`/`deferred reports` et
  `budget` du bilan `OnMatchEnded`. Un budget < 15 ms/frame pour 100 bots est
  l'objectif de référence.

## 3. Machine à 9 états

État : `CustomBots::EBrainState` (9 valeurs). Les libellés affichés sont
retournés en majuscules par `StateName` (`NONE`, `TRAVELTOPOI`, `LOOT`,
`HARVEST`, `SEARCH`, `HUNT`, `STORM`, `REGROUP`, `WANDER`).

| # | État | Condition d'entrée (snapshot) | Comportement attendu | Sortie |
| --- | --- | --- | --- | --- |
| 0 | `None` | `bDead` ou `bWarmup` | Le contrôleur de base gère l'échauffement et la mort. | Le bot quitte l'échauffement ou revit. |
| 1 | `TravelToPOI` | Aucune urgence, aucun ennemi, aucun loot proche, `bHasPOI` | Se rendre au prochain point de loot (`GetNextPOI` / `GetPOI`). | Loot trouvé, ennemi, tempête, ou POI atteint. |
| 2 | `Loot` | `bLootNearby` ou `bNeedsHeal` | Ramasser l'arme, les munitions ou le soin utile le mieux noté (distance × priorité de rareté pour les armes). | Loot pris, soin ramassé, ennemi ou tempête. |
| 3 | `Harvest` | `bNeedsMaterials && bHarvestTargetAvailable` | Récolter des matériaux : cible proche ou, sinon, arbre/roche/mur jusqu'à 25 m rejoint à pied. | Matériaux suffisants ou ennemi. |
| 4 | `Search` | `bContainerNearby` | Ouvrir le coffre ou la caisse de munitions le plus proche ; les coffres restent voulus tant qu'une arme est sous légendaire, qu'il manque des munitions (< 120) ou des soins (< 2 types). | Conteneur fouillé, ennemi ou tempête. |
| 5 | `Hunt` | `bEnemyPresent` ou `bEnemyVisible` (vue, mémoire 5 s ou son) | Poursuivre et combattre la cible mémorisée. | Cible éliminée, mémoire expirée, tempête. |
| 6 | `Storm` | `bInStorm`, `bOutsideNextZone` ou `bStormUrgent` | Rejoindre le prochain cercle avant la fermeture. | De retour dans le prochain cercle. |
| 7 | `Regroup` | `bTeammateDown` ou `bSquadSeparated` | Se regrouper, réanimer un coéquipier à terre. | Coéquipier ranimé ou escouade réunie. |
| 8 | `Wander` | Aucune condition ci-dessus | Explorer dans la zone sûre en attendant le prochain cercle. | Toute condition plus prioritaire. |

### 3.1 Priorité exacte

`ChooseState(const FBotSnapshot&, const FBrainMemory&)` teste les conditions
dans cet ordre, sans exception :

```text
dead || warmup                        -> None
inStorm || outsideNextZone || urgent  -> Storm
teammateDown || squadSeparated        -> Regroup
enemyPresent || enemyVisible          -> Hunt
containerNearby                       -> Search
lootNearby || needsHeal               -> Loot
needsMaterials && harvestAvailable    -> Harvest
hasPOI                                -> TravelToPOI
sinon                                 -> Wander
```

Conséquences voulues :

- La tempête passe avant tout le reste.
- `Regroup` passe avant `Hunt` : un coéquipier à terre est prioritaire.
- `Search` passe avant `Loot` pour un conteneur à moins de 45 m (4500 uu) ;
  `Loot` couvre les objets au sol à moins de 30 m (3000 uu) et le besoin de
  soin.
- `TravelToPOI` ne démarre que lorsque le loot et la récolte sont faits.

### 3.2 Snapshot (source de chaque champ)

`FBotSnapshot` est construit par `CustomBots::RunBotThink` :

| Champ | Source |
| --- | --- |
| `Health`, `Shield` | `AFortPlayerPawnAthena::GetHealth()`, `GetShield()` |
| `Materials` | `FCoreAthenaBotController::GetMaterialCount()` |
| `bWarmup` | `FCoreAthenaBotManager::IsWarmup()` |
| `bDead` | `!FCoreAthenaBotController::IsAlive()` |
| `bInStorm` | `GetCurrentSafeZone(Center, Radius)` puis distance 2D |
| `bOutsideNextZone` | `GetSafeZone(Center, Radius)` puis distance 2D |
| `bStormUrgent` | hors zone suivante et `GetSafeZoneFinishShrinkTime() - Now <= 15 s` |
| `bNeedsHeal` | `Health < healBandageThreshold` (défaut 50 PV ; le bouclier est géré par `ChooseHealItem`, doc 04) |
| `bEnemyVisible` | cône `visionConeDegrees` + `LineTraceSingle` strict (doc 03), sur `GetEnemyPawns()` et les boss/sbires MANG de `GetBossPawns()` |
| `bEnemyPresent` | visible, ou mémoire de cible vivante ≤ `targetMemorySeconds` (5 s), ou son récent ≤ 5 s |
| `bLootNearby` | `GetLoot()` le plus proche à moins de 3000 uu |
| `bContainerNearby` | `GetContainers()` le plus proche à moins de 4500 uu |
| `bHasPOI` | `GetNextPOI()` puis `GetPOI(index)` |
| `bTeammateDown`, `bSquadSeparated` | `TeammatesOf` / `PlayerTeammatesOf`, DBNO ou distance > `regroupRadius` |
| `bNeedsMaterials` | `Materials < materialHarvestTarget` |
| `bHarvestTargetAvailable` | `bNeedsMaterials && !bEnemyVisible` |

### 3.3 Libellé de debug affiché au-dessus de la tête

Quand le mode debug est actif (`"debug": true` dans `bots_config.json`), le
cerveau choisit un libellé live pour chaque bot :

| Libellé | Condition |
| --- | --- |
| `NONE` | bot mort ou en échauffement |
| `TURBO-BUILD` | `turboBuildDefensive` actif, phase de build par vivants ouverte (`PlayersLeft() <= buildPhaseLightAlive`), matériaux > 0 et le bot a été touché depuis ≤ `turboBuildWindow` (1,5 s par défaut) |
| `HEAL` | `bNeedsHeal` (santé < `healBandageThreshold` ou bouclier ≤ 0) et aucun ennemi visible |
| `TRAVELTOPOI`, `LOOT`, `HARVEST`, `SEARCH`, `HUNT`, `STORM`, `REGROUP`, `WANDER` | état courant du cerveau |

Le libellé complet est `[LIBELLÉ] NomDuBot` : par exemple `[HUNT] Lucas`,
`[TURBO-BUILD] Lucas`, `[HEAL] Lucas`. Il est écrit dans le nom répliqué du
`AFortPlayerStateAthena` du bot (`SetDebugDisplayName`), qui est celui affiché
par la plaque de nom native du jeu au-dessus de sa tête. Aucun acteur ni
composant de texte supplémentaire n'est créé. Le nom de base (`GetBotName()`)
reste inchangé, ce qui permet de retrouver le bot dans le journal et les
commandes.

Le libellé est mis à jour à chaque pensée (toutes les 0,20 s) seulement s'il a
changé, puis répliqué avec `ForceNetUpdate()`. Les transitions sont aussi
journalisées quand `debug` ou `debugLog` est actif :
`CustomBots: <ANCIEN> -> <NOUVEAU> ([LIBELLÉ] Nom)`.

### 3.4 Remplacement 1:1 de l'ordre de base (v1.14.0)

Quand `CustomBots::IsEnabled()` est vrai et que l'état du cerveau n'est pas
`None`, le cerveau remplace l'ordre de base de `ChooseGoal` : chaque état
appelle l'exécuteur du contrôleur pour cet état, et aucun repli sur l'ordre
de base n'est fait tant que le cerveau est actif. `BuildGoalActionOrder`
(`CustomBotsBrain.h/.cpp`, testé par `TestGoalRouting`) donne l'exécuteur de
l'état courant puis ceux de priorité inférieure, dans l'ordre exact du
cerveau, jusqu'à `Wander` (toujours possible) :

| État du cerveau | Exécuteur (contrôleur) | Focus / règle |
| --- | --- | --- |
| `Storm` | `Storm` (ou `CustomBotsUseVehicle` / `CustomBotsVehicleTick`) | focus `StormMoveTarget` recalculé à chaque pensée ; seule source de rotation (`bHeadingForSafeZone` = état `Storm`) |
| `Regroup` | `StayWithTeam` (réanimation avant) | focus = coéquipier à terre ou hors de `regroupRadius` (pas le plus proche) |
| `Hunt` | `Investigate` / avancée vers le focus (`Tick`) | focus = ennemi vu, mémorisé ou bruit entendu |
| `Search` | `SearchContainer` | conteneur trié par distance au focus |
| `Loot` | `Loot` | pickup trié par distance au focus |
| `Harvest` | `Harvest` | seulement avec une arme utilisable |
| `TravelToPOI` | `SelectNextPOI` | POI de base (`GetNextPOI`) ou focus |
| `Wander` | `Wander` | toujours possible, ferme l'ordre |
| `None` | ordre de base | échauffement, mort, premières frames avant la première pensée |

- Ordre de repli si l'exécuteur de l'état ne s'applique pas (pickup non
  voulu, cible introuvable, etc.) : les états de priorité inférieure, dans
  l'ordre `Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI >
  Wander`. Exemple : `Loot` → `Loot`, `Harvest`, `TravelToPOI`, `Wander`.
- Les branches opportunistes de base « à moins de 15 m » (`Loot(1500)`,
  `SearchContainer(1500/5000)`) sont coupées quand CustomBots est actif : les
  états `Loot` et `Search` du cerveau les remplacent.
- Les fonctions de base sans état dans le cerveau restent des exécuteurs ou
  des priorités de base : objectif de mode (`GoForObjectivePickup`), marqueur
  d'escouade (`FollowMapMarker`), chasse aux boss MANG, poursuite du dernier
  ennemi vu, soin (`Heal`), réanimation (`ReviveTeammate`), déblocage
  (`Harvest`/`TryToUnstuck`), perception (`UpdateCurrentTarget`), combat
  (`RangeAttack`/`ManageWeapon`).
- **v2.0.0-beta.1 — aucun doublon de base sous CustomBots** : `CompatRules.h`
  porte `ShouldUseBaseDefensiveBuild`, `ShouldUseBaseOpportunisticLoot` et
  `ShouldLogBotStatus`. Quand CustomBots est actif, la réaction aux dégâts
  n'appelle plus `DefensiveBuilding` ni `Bunker`, `Heal` ne pose plus la boîte
  de base, le marqueur d'escouade ne déclenche plus `Loot(4000)` /
  `Loot(1500)` / `SearchContainer(1500)`, et le statut par bot toutes les 20 s
  ainsi que `LogMovementDiagnostics` ne s'écrivent plus hors `debug: true`.
  `CustomBots` désactivé garde tout inchangé.
- **Pont Phoebe (v2.0.0-beta.1)** : `IsEpicNativeBrainAllowed` n'autorise le
  BT Epic que si le pont ne possède pas le pawn (CustomBots coupé ou bot en
  surplus) ; un pawn pris en main remis en chute/parachute (faille, tremplin)
  reste sous le vol CustomBots (`BeginFreeFalling`) au lieu d'être rendu à
  Epic. **v2.1.0** : la prise en main a lieu dès le
  début de la manche (échauffement, bus, vol, chute, parachute) et le BT Epic
  ne reprend jamais la main avant la mort, la fin de manche ou `enabled: false` ;
  le bus et la descente vers le POI sont pilotés par le CustomBot.
- **Variété et bilan (v2.0.0-beta.1)** : `CustomBots::GetMatchSeed()` mélange
  `combat.buildSeed` à une part aléatoire tirée à `OnMatchInit` ;
  `InitializeSkills` transmet cette graine à `BuildSeedForBot` (slot dans
  l'octet bas), donc chaque manche change les patterns et engagements. À
  `OnMatchEnded`, `FMatchSummary` porte `AliveBots`, `Kills`, `Builds` et
  `StormDeaths` (`NoteStormDeath` sur mort `OutsideSafeZone`), affichés en
  tête par `FormatMatchCounters` (`alive X, kills Y, builds Z, storm deaths
  W, ...`).
- `CustomBots` désactivé : `ShouldHeadForSafeZone`, l'ordre de base de
  `ChooseGoal` et les branches opportunistes restent strictement inchangés
  (10.40, 12.41 et builds 1.1+).

## 4. Mix de difficulté par partie : 40 % Moyens, 40 % Bons, 20 % Élite

- `DifficultyForIndex(BotIndex, mediumPercent, goodPercent, elitePercent)` :
  `roll = abs(BotIndex) % 100` ; `cutMedium = mediumPercent * 100 / total`,
  `cutGood = cutMedium + goodPercent * 100 / total`.
  - `roll < cutMedium` → `Medium` ;
  - `roll < cutGood` → `Good` ;
  - sinon → `Elite`.
- **Défauts** : `mediumPercent = 40`, `goodPercent = 40`, `elitePercent = 20`
  (total 100). Pour 10 bots consécutifs : indices 0-3 Moyens, 4-7 Bons, 8-9
  Élite ; le cycle se répète tous les 100 bots. La répartition est déterministe
  et sans aléatoire, donc reproductible d'une partie à l'autre.
- **Niveaux de compétence** : `Medium = 4`, `Good = 7`, `Elite = 9`
  (`mediumSkillLevel`, `goodSkillLevel`, `eliteSkillLevel`, bornés 1 à 10).
  Ces niveaux sont passés à `FCoreAthenaBotManager::SkillsForLevel`.
- **Branchement** : dans `FCoreAthenaBotController::InitializeSkills`, la ligne
  `EffectiveLevel = CustomBots::ResolveSkillLevel(BotIndex, Level);` remplace
  le niveau uniquement si `enabled && difficulty.enabled`. Sinon le niveau
  d'origine (panneau admin / backend) est conservé.
- Le mix ne change ni les équipes, ni le nombre de bots, ni le spawn. Le bot
  de test (`testbot`) reçoit lui aussi son niveau via son `BotIndex`.

## 5. Configuration externe `bots_config.json`

Emplacement, par ordre :

1. variable d'environnement `BOTS_CONFIG_PATH` (chemin complet) ;
2. sinon à côté de `Core.dll` (`GetModuleHandleExW` + `GetModuleFileNameW`).

Lecture unique par processus (`LoadConfig`), tolérante :

- fichier absent → valeurs par défaut + une ligne
  `CustomBots: no bots_config.json next to Core.dll, defaults in use (...)` ;
- JSON invalide ou trop grand (> 1 Mo) → valeurs par défaut + avertissement
  `CustomBots: bots_config.json is not valid JSON; defaults in use` ;
- clés absentes → défaut conservé ; valeurs bornées (ex. `maxBots` 1-256,
  `visionConeDegrees` 10-360, `maxRampFloors` 1-3, niveaux 1-10,
  `maxSpawnsPerTick` 1-4, `count` 0-100, `shotReactionRadius` 0 à
  `hearingRadius`) ;
- parseur : objets, tableaux, chaînes (échappements JSON), nombres, booléens,
  `null`, BOM UTF-8 accepté.

Rechargement sans recompiler : `CustomBots::ReloadConfig()` (commande
`cheat reloadbotsconfig`, alias `reloadbots`) relit le fichier à chaud. Si le
fichier manque ou est invalide, l'ancienne configuration reste active et un
avertissement explique pourquoi ; sinon les nouvelles valeurs s'appliquent
immédiatement (les écritures se font sur une copie avant de remplacer la
configuration active).

Structure JSON complète (toutes les clés, valeur = défaut) :

```json
{
  "enabled": true,
  "debug": false,
  "debugLog": false,
  "bots": {
    "count": 20,
    "maxSpawnsPerTick": 4
  },
  "brain": {
    "thinkIntervalSeconds": 0.20,
    "frameBudgetMs": 15.0,
    "maxBots": 100
  },
  "difficulty": {
    "enabled": true,
    "mediumPercent": 40,
    "goodPercent": 40,
    "elitePercent": 20,
    "mediumSkillLevel": 4,
    "goodSkillLevel": 7,
    "eliteSkillLevel": 9
  },
  "navigation": {
    "optimalJumpGlideSpeed": 1600.0,
    "optimalJumpFallTime": 4.5,
    "diveFarDistance": 300.0,
    "breakRoofOnLanding": true,
    "sprintJumpInterval": 1.15,
    "lookAroundPeriod": 3.5,
    "lookAroundYaw": 25.0,
    "materialHarvestTarget": 250.0,
    "cliffCheckDistance": 120.0
  },
  "combat": {
    "visionConeDegrees": 100.0,
    "visionRange": 12000.0,
    "targetMemorySeconds": 5.0,
    "hearingRadius": 8000.0,
    "shotReactionRadius": 2500.0,
    "reactionDelaySeconds": 0.50,
    "turboBuildDefensive": true,
    "turboBuildWindow": 1.5,
    "turboBuildCooldown": 0.35,
    "maxRampFloors": 3,
    "shotgunRange": 1500.0,
    "comboCrouch": true,
    "meleeJump": true,
    "boxTakeEnabled": true,
    "resetEdits": true,
    "boxTakeMaxDistance": 600.0,
    "boxEditEnabled": true,
    "boxEditMaxDistance": 4000.0,
    "boxEditEnemyWalls": true,
    "boxEditTriangle": true,
    "buildFightEnabled": true,
    "buildFightAggression": 8,
    "buildFightTriggerDistance": 4500.0,
    "buildFightMinMaterials": 30,
    "buildFightTurtleHealth": 25.0,
    "buildFightBoxChance": 0.12,
    "buildSeed": 0,
    "buildPhaseLightAlive": 50,
    "buildPhaseFullAlive": 20,
    "bossHuntingEnabled": true,
    "bossHuntRange": 35000.0,
    "bossMaxHunters": 4,
    "unarmedMeleeRange": 600.0
  },
  "survival": {
    "healBandageThreshold": 50.0,
    "healMedkitThreshold": 35.0,
    "shieldPotionThreshold": 40.0,
    "criticalRetreat": true,
    "criticalRetreatHealth": 40.0,
    "criticalRetreatShield": 0.0,
    "stormContactDistance": 600.0,
    "vehicleMinDistance": 20000.0,
    "endgameTarp": true,
    "endgameTarpMinPhase": 2,
    "safeZoneEdgeBuffer": 500.0,
    "utilitiesEnabled": true,
    "utilityCooldown": 4.0,
    "utilityEnemyRadius": 2500.0,
    "boogieBombRadius": 900.0
  },
  "team": {
    "regroupRadius": 2500.0,
    "reviveSearchRadius": 5000.0,
    "reviveSafeEnemyDistance": 5000.0,
    "downedGraceSeconds": 8.0,
    "downedReviveGraceSeconds": 20.0,
    "emoteSafeDistance": 4500.0,
    "emoteCombatQuietTime": 4.0,
    "testBotCommandEnabled": true,
    "debugOverheadLabels": false
  }
}
```

Clés principales :

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `enabled` | `true` | Interrupteur maître de la couche. `false` : tous les points d'entrée retournent immédiatement. |
| `debug` | `false` | Mode debug : booléen, ou objet `{ "enabled": true, "overheadLabels": true }`. Active à la fois le journal des transitions (`debugLog`) et les libellés `[STATE] Nom` au-dessus de la tête. Prioritaire sur `debugLog` et `team.debugOverheadLabels`. |
| `debugLog` | `false` | Ancien alias : journal des transitions uniquement (utilisé si `debug` est absent). |
| `bots.count` | `20` | Nombre de bots voulu pour la partie (borné 0-100). Défaut `20` : les bots sont présents dès la première partie sans réglage du panneau ou du backend. `0` laisse le panneau admin / backend décider ; `> 0` active les bots Core et impose ce nombre lors de la réponse de warmup. |
| `bots.maxSpawnsPerTick` | `4` | Plafond de spawns par tick (borné 1-4) : garde-fou CPU appliqué à `RegisterBot` et `SpawnTestBot`. |
| `brain.thinkIntervalSeconds` | `0.20` | Période du cerveau par bot (min 0,01 s). |
| `brain.frameBudgetMs` | `15.0` | Budget CPU strict par frame pour le cerveau (min 0,25 ms). |
| `brain.maxBots` | `100` | Nombre maximum de contextes suivis (1-256). |
| `difficulty.*` | 40 / 40 / 20, niveaux 4 / 7 / 9 | Mix de difficulté par partie ; `enabled: false` conserve le niveau du panneau. |
| `team.testBotCommandEnabled` | `true` | Autorise la commande `testbot`. |
| `combat.buildPhaseLightAlive` | `50` | Seuil de vivants (joueurs + bots) sous lequel les patterns légers commencent ; au-dessus, aucun build. |
| `combat.buildPhaseFullAlive` | `20` | Seuil de vivants sous lequel tous les patterns (familles complètes) sont ouverts. |
| `combat.buildSeed` | `0` | Graine de match mélangée à chaque bot ; l'octet bas reste l'emplacement du bot. |
| `combat.buildFightTurtleHealth` | `25.0` | Seuil de vie très basse pour la boîte rare. |
| `combat.buildFightBoxChance` | `0.12` | Probabilité de choisir la boîte quand la vie est sous le seuil. |
| `combat.shotReactionRadius` | `2500.0` | Rayon de réaction aux tirs (uu, 25 m) : un bot sans cible active va vers la source. |
| `combat.reactionDelaySeconds` | `0.50` | Plafond du délai avant le premier tir (s) : réaction humaine d'environ 0,5 s ; les bots elite gardent 0,3 s. |
| `combat.meleeJump` | `true` | Saut en combat contre une cible visible : corps-à-corps ≤ 350 uu, tir ≤ 3000 uu (30 m). |
| `combat.bossHuntingEnabled` | `true` | Active la chasse aux boss et sbires MANG (12.00+). |
| `combat.bossHuntRange` | `35000` | Portée de chasse d'un garde (uu, 350 m). |
| `combat.bossMaxHunters` | `4` | Bots maximum poursuivant le même garde. |
| `combat.unarmedMeleeRange` | `600.0` | Portée (uu) sous laquelle deux bots sans arme se battent à la pioche. |
| `survival.criticalRetreatHealth` | `40.0` | Seuil de PV sous lequel un bot menacé se retire pour se soigner. |
| `survival.criticalRetreatShield` | `0.0` | Seuil de bouclier sous lequel il se retire pour se soigner (0 = plus de bouclier). |
| `survival.stormContactDistance` | `600.0` | En rotation, distance (uu) d'un ennemi visible encore combattu au lieu de courir vers la zone. |
| `team.reviveSafeEnemyDistance` | `5000.0` | Distance (uu, 50 m) : aucun ennemi debout plus près avant de ranimer. |
| `team.downedGraceSeconds` | `8.0` | Grâce avant d'achever un ennemi à terre. |
| `team.downedReviveGraceSeconds` | `20.0` | Grâce prolongée quand un coéquipier debout peut ranimer l'ennemi à terre. |

Les sections `navigation`, `combat`, `survival` et `team` sont détaillées dans
les documents 02 à 05. Clés de compatibilité acceptées : `debugLog` et
`team.debugOverheadLabels` (utilisées seulement si `debug` est absent).

## 6. Commandes visibles en jeu : `testbot` et mode debug

### 6.1 `testbot` — 1 bot armé devant le joueur

- Entrée : table `CoreCommands` de `AFortPlayerController::RunServerCheat`
  (`FortPlayerController.cpp`) : alias `testbot` →
  `UFortCheatManager::TestBot`. Utilisable en console/chat via
  `cheat testbot` (serveur ou client autorisé), ou `testbot` dans la console
  de triche.
- Comportement (`UFortCheatManager::TestBot`) :
  1. refuse si `team.testBotCommandEnabled` est faux ;
  2. exige un match Battle Royale et un pawn vivant ;
  3. si le build utilise les bots natifs Epic (Chapitre 2, 11.00+), appelle
     `SpawnBot` (mutateur Phoebe, 1 bot) puis `GivePhoebeTestBotLoadout` :
     fusil et pompe chargés en main (`SwapGrantedItems`), 300 munitions par
     arme, 3 Medkits, 6 Bandages et 500 bois/pierre/métal dans
     l'`AFortInventory` du contrôleur `AFortAthenaAIBotController` ; le wrapper
     natif est marqué `testbot` (`MarkNativeTestBot`, jamais surplus) et son
     inventaire est resynchronisé (`SyncNativeBotInventory`) si le pont l'a
     déjà pris en relais ;
  4. sinon appelle `FCoreAthenaBotManager::SpawnTestBot(Spot, Yaw + 180°)` :
     - `Spot` = position du joueur + 250 uu dans sa direction ;
     - création du contrôleur (`FortAthenaAIBotController` ou `AAIController`),
       player state Athena, équipe libre via `GetNextBotTeamAndSquadId`,
       nom lisible `Sparring <Prénom>` (liste `ReadableBotNames`),
       `InitializeSkills(Settings.Level)` puis niveau
       effectif par le mix de difficulté ;
     - pawn spawné à `Spot + 100 uu` en Z, face au joueur, tick du manager
       activé ;
     - le bot est marqué `bTestBot` : `CountAliveBots` et
       `RemoveSurplusBots` l'ignorent, il n'est jamais retiré comme surplus ;
     - un seul bot par commande, compté dans `SpawnsThisTick` (max 4/tick).
  5. équipement immédiat via l'inventaire existant du contrôleur
     (`GiveGrantedItem`) : fusil d'assaut (`Assault_Auto`, repli `Assault`),
     pompe (`Shotgun_Standard`, repli `Shotgun`), 300 munitions de réserve
     pour chaque arme via `GetWeaponInfo().AmmoDefinition`, 3 Medkits et 6
     Bandages ; matériaux fixés à **500 bois, 500 pierre, 500 métal** via
     `SetMaterials(500, 500, 500)` ;
  6. réponse dans le chat/console : `testbot: Sparring Lucas spawned in front
     of you (2 weapons, heals, 500 materials)`.
- En cas d'échec : message explicite (pas de partie BR, pas de pawn, plafond
  4 spawns/tick atteint, aucune équipe libre, commande désactivée).

### 6.2 Mode debug — état live au-dessus de la tête

Quand `"debug": true` dans `bots_config.json` :

- les libellés `[HUNT] Lucas`, `[TURBO-BUILD] Lucas`, `[HEAL] Lucas`, etc.
  sont affichés au-dessus de chaque bot via le nom répliqué de son player
  state (plaque de nom native du jeu) ;
- chaque transition d'état est journalisée :
  `CustomBots: WANDER -> LOOT ([LOOT] BotName)` ;
- `debug: false` (défaut) laisse les noms de bots intacts et ne journalise pas
  les transitions.

Depuis la v1.10.0, désactiver le mode debug en cours de match (rechargement
à chaud) restaure le nom lisible du bot sur son player state ; aucun libellé
technique ne reste visible.

### 6.3 Rechargement à chaud de `bots_config.json`

`cheat reloadbotsconfig` (alias `cheat reloadbots`) appelle
`UFortCheatManager::ReloadBotsConfig` → `CustomBots::ReloadConfig()`. Les
nouvelles valeurs sont lues sans redémarrer le serveur ni recompiler :

- fichier valide → confirmation dans le chat
  (`bots_config.json reloaded: enabled|disabled, shotReactionRadius ...,
  reactionDelaySeconds ..., meleeJump ..., buildSeed ..., buildPhaseLightAlive ...,
  buildPhaseFullAlive ..., criticalRetreatHealth ..., stormContactDistance ...,
  reviveSafeEnemyDistance ...`) et nouvelles valeurs actives ;
- fichier absent ou JSON invalide → l'ancienne configuration reste active,
  message explicite et avertissement dans le journal du serveur.

Le rechargement ne réinitialise pas les bots en cours de match ; il change les
réglages lus ensuite (rayon de réaction, saut, soins, construction, etc.).

## 7. Journal et vérification

Au démarrage d'un match (`OnMatchInit`) :

```text
CustomBots: match init (enabled true, think 0.2 s, budget 15 ms, max bots 100, difficulty mix 40/40/20 % at levels 4/7/9)
```

Avec `"debug": true`, chaque changement d'état :

```text
CustomBots: WANDER -> LOOT ([LOOT] BotName)
```

Réaction à un tir proche : **aucune ligne en match normal** (les logs par
tick sont supprimés) ; avec `debug`/`debugLog` actif seulement, une ligne au
plus toutes les 2 s par source :

```text
CustomBots: Lucas hears gunfire from Player_1 (player) at 1420 uu: no active target -> hunt
CustomBots: Lucas hears gunfire from Emma (bot) at 900 uu: target Noah (active, kept)
```

À la fin du match :
`CustomBots: match summary: N bots, states [LOOT 2, HUNT 5], M brain updates, avg ... ms, max ... ms, D deferred reports; counters: ...`.

Critères d'acceptation :

- [ ] `Evx.sln` Release | x64 compile sur Windows (MSVC v143, MSBuild 2022) et produit les trois DLL Evx (et leurs copies `Core*.dll`).
- [ ] Au boot d'un match avec bots : la ligne `CustomBots: match init` apparaît, aucune erreur.
- [ ] Avec 100 bots : aucun frame au-dessus du budget de 15 ms pour le cerveau, reports comptés ; jamais plus de 4 spawns par tick.
- [ ] Mix 40/40/20 : les indices 0-3, 4-7, 8-9 de chaque tranche de 10 reçoivent les niveaux 4, 7, 9.
- [ ] `cheat testbot` fait apparaître `Sparring Lucas` à ~2,5 m devant le joueur, armé (AR + pompe + soins) avec 500 matériaux.
- [ ] Avec `"debug": true`, la plaque au-dessus de `Lucas` affiche `[HUNT] Lucas`, `[TURBO-BUILD] Lucas` ou `[HEAL] Lucas` selon l'état ; couper `debug` restaure `Lucas`.
- [ ] Sans `bots_config.json`, comportement identique aux défauts.

## 8. Statut d'implémentation

Implémenté et branché dans cette modification :

- chargement `bots_config.json` (`enabled`, `debug`, `bots.count`,
  `bots.maxSpawnsPerTick`, sections brain/difficulty/navigation/combat/
  survival/team), bornes et journal ;
- cerveau 9 états (`ChooseState`) sur données réelles, cadence étalée 0,20 s,
  budget 15 ms/frame, plafond 4 spawns/tick, statistiques de fin de match ;
- mix de difficulté 40/40/20 appliqué dans `InitializeSkills` ;
- ancrages 1 (Init), 2 (Tick), 3 (tirs/dégâts via notifications natives sans
  hook `ProcessEvent`), 4 (fin de match) ;
- `cheat testbot` : spawn immédiat de `Sparring <Prénom>` armé (AR, pompe,
  soins, 500 matériaux) devant le joueur, protégé du retrait des surplus ;
- mode debug : libellé live `[HUNT] Lucas` / `[TURBO-BUILD] Lucas` /
  `[HEAL] Lucas` au-dessus de la tête via le nom répliqué du player state, et
  journal des transitions ; le nom lisible est restauré quand on le coupe.

Intégration des exécuteurs (mise à jour) :

- **remplacement 1:1 (v1.14.0)** : quand CustomBots est actif et que l'état
  du cerveau n'est pas `None`, `ChooseGoal` suit l'ordre du cerveau
  (`BuildGoalActionOrder`, §3.4) au lieu de l'ordre de base ; rotation
  tempête pilotée par l'état `Storm` seul, `Storm` suit le focus
  `StormMoveTarget`, `StayWithTeam` suit le focus `Regroup`, branches
  opportunistes `Loot(1500)`/`SearchContainer(1500/5000)` coupées ;
- **bêta v2.0.0-beta.1** : doublons de base coupés sous CustomBots (défense,
  boîte de soin, loot opportuniste du marqueur, logs de statut par bot hors
  debug) via `CompatRules.h`, vol pris en main conservé sur Phoebe, graine par
  manche (`GetMatchSeed`) et bilan vivants/kills/constructions/morts tempête ;
- `CustomBotsRuntime` pousse à chaque tick cérébral une directive au
  contrôleur (`SetCustomBotsDirective`) : état, point de focus, soin,
  turbo-build, endgame tarp, matériaux ;
- le contrôleur applique Storm (rotation), Regroup (`StayWithTeam`), Hunt
  (avancée vers la dernière position connue), la priorité d'objectif du
  cerveau (Search et Loot trient aussi par distance au focus du cerveau),
  `ChooseHealItem`, `CustomBotsTurboBuild`, `CustomBotsEndgameTarp`, le filtre
  de réanimation, la condition d'émote et les véhicules de rotation
  (`ChooseVehicleKind` : Quadcrasher, Driftboard, Baller, Motorboat ; doc 04).
- l'édition des murs (`combat.boxEditEnabled`) est branchée dans le contrôleur
  et **active par défaut** depuis la v1.7.0 (désactivable avec
  `boxEditEnabled: false`) ; l'appel natif `ReplaceBuildingActor` avec
  contrôleur nul n'a pas encore été vérifié en boot : mur propre ou ennemi
  (`boxEditEnemyWalls`), triangle si la classe existe (`boxEditTriangle`) sinon
  fenêtre ; `resetEdits` remet la classe solide et l'équipe d'origine quand le
  combat est fini (doc 03) ;
- les utilitaires et pièges sont portés et ramassés (`Utilities`, `Traps`),
  `CustomBotsUtilityTick` exécute `ChooseUtility` (Rift-To-Go, Boogie-Woogie,
  Tremplin, Grappin, **Bulle protectrice** via l'`AbilitySet` du gadget) et
  `CustomBotsTrapTick` pose les pièges au sol, sur un mur entre le bot et
  l'ennemi ou sous un plafond (`TrapKindOf`, doc 04) ;
- **construction par bot (v2.6.0, boucle de combat v2.10.0, bibliothèque étendue v2.12.0)** : bibliothèque de
  28 patterns et 15 540 combinaisons communes/rares/épiques
  (`BuildPatternForCombo`, `ChooseBuildPattern`), style ordonné de 14 à 16
  patterns tiré par bot (toujours une boîte, un rush, un cône et les actions
  d'édition/repose/réparation), matériaux bois prioritaire puis pierre/métal,
  phases par vivants (`buildPhaseLightAlive` 50, `buildPhaseFullAlive` 20) ;
  en v2.8.0, `ChooseBuildFightMode` et `ChooseBuildFightLoop` décident à
  chaque tick des 7 modes (rush, défense, hauteur, édition, réparation,
  repli, aucun), du tir espacé sans retard de construction, du saut, du
  strafe, de l'édition/repose, de la réparation et de la cadence sous 0,4 s ;
  chaque style a un rôle de combat (`Box`, `Rush`, `ConeEdit`), une pièce
  occupée ou une file bloquée plus de 0,3 s passe au pattern suivant, la
  hauteur et les alliés sont contrôlés avant chaque pose, le bot se met en
  boîte et se soigne à 40 PV ou sans bouclier, et la fin d'échange vide la
  file et rend la main au butin, à la rotation ou à l'objectif (doc 06) ;
  en v2.9.0, les mêmes modes et patterns pilotent le tunnel, la boîte
  complète et sa sortie, le retake hauteur, les cônes de protection, les murs
  latéraux et le matériau tactique selon la pression et les stocks ; en
  v2.10.0, le profil de combat par rôle (`BuildStyleCombatProfile`) fixe
  portée d'engagement, pièces avant premier tir, part de défense et seuil de
  soin, et les décisions pures de combat en construction gèrent la recherche
  d'angle (`bSeekAngle`), la fenêtre d'attaque (`bAttackWindow`), la poursuite
  (`bPursue`), la défense de hauteur (`bHoldHeight`) et la sortie propre
  (`bDisengage`, `ExitReason`) sans nouveau style ni nouvelle file ; les logs
  de debug par pattern restent retirés ; en v2.11.0, `BuildStyleCombatProfile`
  varie le profil par la graine existante du bot dans les bornes du rôle,
  `ChooseTeamBuildSupport` et les pures d'équipe couvrent l'équipier à terre
  ou en soin, l'équipier en combat de construction, la pièce ennemie bloquante
  et la hauteur partagée, `CustomBotsTeamBuildTick` réutilise la file de poses
  et `CustomBotsTeamBreakTick` la boucle de pioche existante, et les logs
  périodiques comme `cheat botsstatus` affichent style, profil, mode,
  support d'équipe et nombre de protections (docs 03, 05, 06) ; en v2.12.0,
  six constructions étendues (double rampe, rampe et mur latéral, cône-saut,
  coin de boîte, couverture de sortie, surcroît de hauteur) et quatre
  contre-constructions (anti-boîte, anti-tunnel, contre-rampe, anti-cône)
  rejoignent les styles optionnels et les décisions existantes, avec 28
  patterns et 15 540 combinaisons au total ; la v3.0.0 finalise la journée de
  build fight sans changer ces compteurs (28 patterns, 15 540 combinaisons,
  555 variantes par type, 7 modes, 3 rôles) ;
- **réaction aux joueurs, tirs et bruit (v1.8.0)** : tirs captés par les
  délégués natifs `OnWeaponEquippedDelegate` / `OnLocalAmmoChanged` et par le
  balayage `AmmoCount` de secours, bruits de pas lus dans `NoiseEvents`,
  constructions des bots dans `CustomBots::OnNoise`, réaction à moins de
  `shotReactionRadius` (2500 uu) avec log court, mur défensif au premier tir
  remplacé quand il casse, saut en combat (`meleeJump`, ≤ 30 m au tir), soin de
  bouclier après chaque deuxième kill, bilan de match `FMatchSummary` et
  commande `reloadbotsconfig` (docs 01, 03, 05).
- **survie, tempête, équipe et identité (v1.10.0)** : retraite critique à
  40 PV ou sans bouclier avec soin/bouclier utile, temps d'usage réels des
  consommables, course vers la zone prioritaire sauf ennemi visible au
  contact (`stormContactDistance`) avec log court, `SquadId` partagé en duos
  et escouades, réanimation seulement sans ennemi debout à moins de 50 m
  (`reviveSafeEnemyDistance`), grâce DBNO 8 s/20 s, duel à la pioche entre
  deux bots sans arme (`unarmedMeleeRange`), 208 prénoms lisibles uniques et
  filtre `IsReadableBotName` (docs 01, 03, 04, 05).
- **combat par classe, navigation et robustesse (v1.11.0)** : bandes de portée
  et dispersion de repli par classe (pistolet, PM, fusil d'assaut, pompe,
  sniper, lance-roquettes), erreur de visée sur cible mobile/en saut, sniper
  et lance-roquettes qui gardent leurs distances, cues de tir/impact par défaut
  si l'aptitude manque (flash de bouche déjà géré par le cue du jeu),
  classement pentes/montagnes, arrivée POI et repli sur le focus
  `TravelToPOI`, sortie de véhicule replacée au sol à côté du véhicule,
  gardes contre les acteurs manquants et `team.teamSize` = 2 (duos) par défaut
  (docs 02, 03, 04, 05).
- **nettoyage (v1.11.1)** : helpers morts supprimés (`IsUrgentState`,
  `DifficultyName`, `BuildPatternBook`, `BuildGrammarCombinationCount`,
  `BuildPatternSignature`, `BuildPieceKindName`, `WeaponClassFromName`,
  `HorizontalDistance`, `YawFromTo`, `ResetConfig`, `BuildOverheadLabel`,
  `FormatOverheadLabel`), champs mémoire et snapshot jamais lus retirés, logs
  de pattern supprimés et avertissement unique si un délégué de tir manque
  (balayage `AmmoCount` en repli). Checklist de test :
  [`TEST_VENDREDI.md`](TEST_VENDREDI.md).
- **anti-blocage et qualité de déplacement (v1.12.5)** : déblocage étagé
  (saut/pas de côté, contournement latéral, abandon de cible/but), séparation
  douce et priorité alliée en couloir/porte, saut par fenêtre/ouverture,
  cibles inaccessibles marquées 8 s et retour Hunt/Search, tir sans LOS/allier/
  équipe bloqué ; actif sur pawn Phoebe et custom bot sous
  `CustomBots::IsEnabled()` (docs 02 §5ter, 03 §0.6).

Limites connues et travail restant :

- La **Bulle protectrice** dépend de l'`AbilitySet` du gadget et de l'aptitude
  `Bubble`/`Shield` (sinon la première du set) ; la **pose de pièges** (sol,
  mur, plafond via le nom de classe et `BlueprintClass`) dépend de la surface
  trouvée et son orientation mur/plafond n'est pas vérifiée en boot (doc 04,
  section 5). L'édition des murs (ennemi, triangle, fenêtre) est active par
  défaut (`boxEditEnabled`, true ; la mettre à false pour la désactiver) mais
  l'appel natif `ReplaceBuildingActor` avec `Placer` nul n'est pas vérifié en
  boot. Les véhicules sont branchés pour les Quadcrasher, Driftboard, Baller
  et Motorboat (Chapitre 2, dormant en 10.40) mais non vérifiés en match.
- Sur les builds à bots natifs Epic (Chapitre 2), le pont natif pilote les
  pawns Phoebe avec le même cerveau et les mêmes directives, et `testbot`
  donne le loadout au bot Phoebe en le marquant testbot ; la compilation
  Windows (CI) est validée, mais le boot et le comportement en match 12.x ne
  sont pas vérifiés dans cet environnement.
- Le rendu du libellé passe par la plaque de nom du player state (pas de
  composant texte 3D séparé, absent du dépôt).
- Aucune compilation MSVC ni test en jeu n'a pu être exécuté dans cet
  environnement Linux ; voir `CHANGELOG.md` pour les commandes Windows.

## 9. Passe 2 CustomBots (v2.2.0) — ressources, butin, atterrissage, escouade

- Le snapshot matériaux du runtime utilise `NeedsMaterials` (total sous
  `materialHarvestTarget` ou un type sous 30, jamais en combat ni en
  rotation) : l'état `Harvest` et l'objectif de récolte ne s'activent plus
  pendant une rotation tempête, et les états `Loot`/`Search` abandonnent le
  butin hors zone (`IsLootInStorm`).
- Les décisions de choix de POI, de toit, de ramassage et de suivi de rush
  sont des fonctions pures de `CustomBotsNavigation`, `CustomBotsCombat`,
  `CustomBotsBuildFight` et `CustomBotsTeam`, appelées par le manager et le
  contrôleur : même cerveau sur 10.40, 12.41, 13.40 et 14.60 (14.30 via
  14.60).
- Détail des règles : `02_BUS_DROP_AND_NAVIGATION.md` §6, `03_COMBAT_AND_TURBO_BUILDING.md`
  §0 ter, `04_SURVIVAL_VEHICLES_AND_ITEMS.md` §9, `05_TEAMPLAY_AND_DEBUG_TOOLS.md`
  §1.4 et `06_BUILD_FIGHT.md` §3.

## 10. Passe 3 CustomBots (v2.3.0) — prochain cercle, dernier cercle et fin de manche

- **Rotation calculée** : le runtime remplace `ShouldRotateToStorm` par
  `ShouldRotateToNextCircle(Location, NextCenter, NextRadius, SecondsToShrink,
  450, SafeZoneEdgeBuffer, bInStorm, bHasNextZone, 15)` : trajet vers le
  cercle suivant tamponné à vitesse de sprint plus 15 s de réserve ; dans la
  tempête ou sans temps de fermeture connu, le bot part immédiatement. Le
  cerveau garde `Storm` en priorité absolue ; le contrôleur calcule en plus
  `bLateOnZone` et `bStormEnemyInStorm` pour `ShouldFightDuringRotation`.
- **Tempête avant combat et butin** : `ShouldFightDuringRotation` refuse tout
  combat si le bot est dans la tempête, en retard sur la zone, face à une
  cible dans la tempête ou en désavantage de PV + bouclier ; seul un ennemi
  visible au contact (`stormContactDistance`), hors tempête et à armes
  égales ou supérieures est combattu. `RangeAttack` abandonne une cible
  entrée dans la tempête et coupe le rush pompe en tempête. `ShouldHealBeforeRotation`
  fait prendre un soin ou un bouclier avant le départ depuis la zone sûre.
- **Dernier cercle** : `IsEndgameCircle` (rayon suivant <= 4500 ou <= 10
  vivants) ; `Wander` tient la position `EndgameHoldPosition` (25–40 % du
  rayon, dispersée par graine et index, couvert intérieur conservé) et
  balaye les angles avec `EndgameLookYaw` (±70°) ; `ShouldBuildEndgameDefense`
  étend le tarp à une défense sur ennemi visible dans le petit cercle.
- **Fin de manche** : `NoteMatchWinner` nomme le gagnant dans
  `FormatMatchCounters` (`winner ...`) ; les compteurs existants restent
  inchangés. Détail : `04_SURVIVAL_VEHICLES_AND_ITEMS.md` §10,
  `05_TEAMPLAY_AND_DEBUG_TOOLS.md` §1.5 et `TEST_VENDREDI.md` bêta v2.3.0.

## 11. Passe 4 CustomBots (v2.4.0) — objectifs de saison et cerveau

- **Choix d'objectif** : chaque bot reçoit un objectif de manche
  (`ChooseSeasonObjective(Season, Seed, BotIndex)`) parmi éliminations,
  dégâts, ramassage, coffres, tempête évitée et POI nommé, avec des cibles
  par saison (`SeasonObjectiveTarget` : 10.40 Syndicate, 12.41 Phoebe,
  13.40 Apollo, 14.60 Marvel ; `SeasonOfBuild` mappe les versions majeures).
  Le pool équilibré (`ESeason::Unknown`) est utilisé au runtime car aucun
  numéro de build n'est exposé au serveur ; les pondérations par saison
  restent disponibles et testées.
- **But dans le cerveau** : `FBotSnapshot::bPursueObjective` et
  `ObjectiveState` placent l'objectif après `Storm`, `Regroup` et `Hunt`,
  avant `Search`/`Loot` : POI nommé → `TravelToPOI` vers le POI mémorisé,
  coffre proche → `Search`, butin proche → `Loot`, éliminations/dégâts avec
  ennemi → `Hunt`. La progression lit les compteurs du contrôleur
  (`GetKills`, `GetPickedUpItems`, `GetContainersSearched`, dégâts infligés,
  sortie de tempête, distance POI <= 1500 uu) via
  `SetSeasonObjectiveProgress` / `AdvanceSeasonObjective`.
- **Bilan et toasts** : `FMatchSummary` compte les objectifs choisis et
  accomplis, par type (`ObjectiveCompletions`), `FormatMatchCounters` ajoute
  `objectives X/Y` et `FormatMatchObjectives` donne le détail
  (`eliminations 1, chest 1`). Un toast `CustomBots: <bot> completed its
  <objectif> objective` est écrit en `Warning`, plafonné à 12 par manche
  pour éviter le spam. `OnMatchEnded` écrit aussi la liste des objectifs.

## 12. Passe 5 (v2.5.0) — stabilité, mesure et observation

- **Garde des chemins chauds** : `OnBotRemoved` vide l'entrée runtime
  (pointeur, pawn, cerveau, combat, label) avant qu'un contrôleur soit libéré
  par `RemoveSurplusBots` ; un pawn `bIsDying`/`IsDead` est vu comme mort par
  le cerveau ; un pickup détruit ou sans définition est ignoré ; un piège
  n'est pas posé par un pawn mourant ; un joueur ou état en pending kill est
  ignoré par le spectateur.
- **Mesure 100 bots** : le test portable exécute 100 bots × 1 800 ticks et
  imprime moyenne, p99 et max du tick cérébral avec le budget de 15 ms ; les
  chemins de cette nuit restent sous le budget et aucun report n'est attendu.
- **Bilan lisible** : `FormatMatchSummaryLine` produit une ligne unique avec
  version, graine de manche, durée, nombre de bots, objectifs remplis, kills,
  constructions, morts par tempête, gagnant, états, temps cerveau et
  compteurs ; `OnMatchEnded` l'écrit en `Log::Info`. `OnMatchInit` note aussi
  version et graine.
- **Diagnostic** : `CustomBots::DescribeState` alimente
  `cheat botsstatus [index | name]` (voir `05_TEAMPLAY_AND_DEBUG_TOOLS.md`).
