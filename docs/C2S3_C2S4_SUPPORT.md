# Chapitre 2 — Saisons 3 et 4 (13.xx / 14.xx)

État du support Evx-GS-Universal (mod de CoreV2) pour le Chapitre 2 Saison 3
(13.xx) et la Saison 4 (14.xx). Ce document dit ce qui a été changé, sur
quelles preuves SDK, ce qui dépend des assets natifs du build et ce qui reste
non vérifié en jeu. Aucun client ni serveur n'a été lancé pour l'écrire.

## 1. Méthode et preuves

- Les consignes du dépôt (`AGENTS.md`, `CLAUDE.md`, `README.md`, `docs/`,
  `docs/custom-bots/`, `docs/plans/`, `docs/agents/`) et la méthode de
  [PongooDev/CoreV2](https://github.com/PongooDev/CoreV2) ont été relues avant
  les changements : comportement d'origine recréé par build, à partir des
  différences observables (SDK, réflexion, assets), sans dégrader les builds
  déjà couverts (10.40, 12.x).
- Les diffs de SDK publics ont été comparés build par build :
  - 12.41 (CL-12905909, UE 4.25) — référence déjà couverte par Core ;
  - 13.40 (CL-14113327, UE 4.26) — dernier build de la Saison 3 ;
  - 14.30 (CL-14456520, UE 4.26) — proxy le plus proche de la Saison 4 ;
  - 14.60 (CL-14786821) — cible visée, aucun SDK public retrouvé.
- Les changements sont additifs et pilotés par la réflexion : les noms récents
  sont essayés en premier, les anciens noms restent le repli, les membres ou
  fonctions absents sont ignorés avec un avertissement unique, les
  vérifications d'existence remplacent les gels de version.

## 2. Versions et détection

- La version du client est lue dans le binaire par `Core/Private/Packed.cpp`
  (`BuildChangelist()` / `Packed::Changelist()`), en analysant l'empreinte
  `++Fortnite+Release-X.Y-CL-…` (et les variantes `++Fortnite+Cert-…`). Elle
  alimente les chemins versionnés existants (par ex. 10.40, 12.x) sans ajouter
  de nouveau seuil de version global.
- La disposition des objets (UE 4.25 / 4.26) est choisie dynamiquement à
  l'exécution ; les offsets, tailles de structures et signatures des builds
  restent résolus par réflexion et finders (comme pour 12.41).
- Builds connus / cibles :
  | Saison | Dernier build | SDK | Statut dans ce dépôt |
  | --- | --- | --- | --- |
  | C2 S3 (13.xx) | 13.40 (CL-14113327) | 4.26 | diffs audités, support ajouté, non testé en jeu |
  | C2 S4 (14.xx) | 14.30 (CL-14456520) | 4.26 | proxy audité, support ajouté, non testé en jeu |
  | C2 S4 (14.60) | 14.60 (CL-14786821) | absent | cible déduite de 14.30, non vérifiée |
- Les builds intermédiaires 13.00–13.40 et 14.00–14.30/14.60 suivent le même
  chemin (réflexion + repli), mais seuls 13.40 et 14.30 ont été comparés en
  SDK ; 14.60 et les builds intermédiaires ne sont pas garantis.
- Le chargement de la carte Apollo existait déjà (`DefaultMatchURL()` bascule
  sur `BP_ZT_Apollo` / `/Game/Athena/Apollo/Maps/Apollo_Terrain` quand
  `BP_ZT_Athena` est absent). Les listes de POI, de jouets, de véhicules et
  de butin des saisons restent définies par les assets du build.

## 3. Changements 13.40 / 14.30

### Réflexion, structures et RPC

- `AFortMovementComp_GroundSpline` : `TargetSpeeds` (12.41) réécrit vers
  `ReplicatedTargetSpeeds` en 13.40+ (`DefineRenamedUStructProperty`).
- `UFortHeldObjectComponent` : `ReplicateAttachToOwningPawn` passe en
  compteur optionnel (`DefineOptionalUProperty(uint32_t, …)`) ; `OnRep_OwningPawn`
  lit le paramètre `LastOwningPawn` ajouté en 14.30.
- `AFortPlayerState` : ajout de `FEventTournamentIds` (EventId, WindowId,
  GroupId, SubGroupId) ; `ClientNotifyMatchEntered` gère les 2 chaînes
  (≤12.41), les 3 chaînes avec `EventGroupId` (13.40) et la structure
  `EventIds` (14.30 via `FStructOnScope` + `CopyStruct`). La détection
  `TakesMatchEnteredWindow` tient compte de `EventIds`.
- `AFortPlayerControllerAthena` :
  - `ServerSelectMutatorItem` prend un `int32_t PayloadData` optionnel (14.30) ;
    le hook ne le lit que si la UFunction possède ce paramètre ;
    `AFortAthenaMutator::OnMutatorItemSelected` le transmet au 3e entier de
    `CallVirtual`.
  - `ServerGiveCreativeItem` prend `const FGuid& ItemToRemoveGuid` (13.40) :
    quand la signature le porte et que le GUID est valide, l'objet ciblé est
    retiré de l'inventaire (`RemoveInventoryItem`) avant l'ajout du nouvel
    objet, comme `CreativeItemToRemoveWhenAddingInventoryItem` ; sur les
    builds à un seul paramètre, le hook transmet un GUID nul sans lire le
    registre absent.
- Renommages de propriétés (noms récents prioritaires, anciens en repli) :
  `FortWorldManager` (`FFortPlayerEarnedItemCaches::PlayerID` → `PlayerId`),
  `FortMissionManager` (`FEarnedBadgePlayerData`), `FortQuestManager`
  (`UFortRegisteredPlayerInfo`), `FortCreativeMoveTool`
  (`ActorToSelectionAtDragStart` → `UnscaledActorToSelectionAtDragStart`).
- `AFortAthenaMutator_Cobalt` : lecture de `Member_StormShieldRadius`
  protégée par `IsAvailable()` (le champ disparaît en 13.40) avec
  avertissement unique puis sortie sans crash.
- Indicated actors : `AddActorsToIndicatedList` lit `bAllowOwningPlayer`
  (13.40+) et filtre le pawn du contrôleur quand il vaut faux ; les booléens
  ajoutés en fin (`bAddAsUnique`, `bReplaceExistingEntry`) restent lus sans
  casser les anciens builds. Le changement de type du contrôleur en 14.30
  (`AController*`) ne change pas le pointeur reçu (un contrôleur Athena).

### Quêtes, signatures et variantes

- **Quêtes** : quand `UFortQuestManager::SelfCompletedUpdatedQuest` n'existe
  plus (13.40+), le toast passe par `UFortQuestManager::HandleQuestUpdated`
  (mêmes 8 paramètres que l'ancien, `AssistingPlayer` nul), qui envoie
  `AFortPlayerControllerAthena::Client_DisplayQuestUpdate` au client. La
  garde vérifie la présence des 8 paramètres et une seule ligne de log
  signale le chemin au premier toast. 12.41 et avant gardent
  `SelfCompletedUpdatedQuest` inchangé.
- **Présence des variantes** : `ServerGiveCreativeItem` (guid optionnel),
  `ServerSelectMutatorItem` (`PayloadData` optionnel),
  `ClientNotifyMatchEntered` (2 chaînes, 3 chaînes ou structure),
  `AddActorsToIndicatedList` (`bAddAsUnique`, `bAllowOwningPlayer`) et
  `UAthenaAIServiceManager` (`AIServices`) sont lus par présence plutôt que
  par une forme unique. En 14.30, `bReplaceExistingEntry` des listes
  indiquées/stencil n'est pas honoré (les entrées existantes sont
  remplacées), et les builds intermédiaires sans SDK public restent couverts
  par ces présences.

### Butin, interactions et RPC 13.40+

- `AFortPlayerPawn::ServerHandlePickupInfo` : ajout de la structure
  `FFortPickupRequestInfo` (0x24, vérifiée par `static_assert`) et du RPC
  `ServerHandlePickupInfo_Implementation` / hook de vtable. Il remplace
  `ServerHandlePickupWithSwap` et `ServerHandlePickupWithRequestedSwap`
  supprimés en 13.40, avec le même comportement (marquage
  `RequestedSwapPickups`, `PickupLocationData.PickupGuid`, fly time,
  direction, son de ramassage). Les anciens chemins restent en place pour
  ≤12.41.
- Supply drops et service de butin IA : `AthenaAISystem` expose
  `AIServiceManager` ; `UAthenaAIServiceManager` expose `AIServices` ;
  `UAthenaAIServiceLoot` expose `SupplyDropStatusUpdateRate`,
  `CachedSupplyDrops` et `UpdateSupplyDropStatus()`. Le gestionnaire de bots
  choisit le gestionnaire historique s'il a le statut, sinon le service loot
  de l'`UAthenaAISystem` (13.40+), avec un timer lié par `TWeakObjectPtr`
  pour la nouvelle cible. `AddCachedSupplyDrop` / `RemoveCachedSupplyDrop`
  sont routés vers la cible active ; le prototype public ne change pas.

### CustomBots — véhicules Chapitre 2

- Nouveau type `Car` : détection des classes `Antelope`, `Goat`, `SimpleCar`
  et `WaterJackal` (avant le test `Jackal` des Hoverboards).
- `ChooseVehicleKind(..., bool bHasCar, float MinDistance)` : sur terre, le
  Quadcrasher reste prioritaire, puis la voiture, puis Hoverboard et Bulle
  Mobile ; sur l'eau le Motorboat reste prioritaire. Un seul appelant
  (`CoreAthenaBotController`) et le test portable ont été mis à jour.

## 4. Mécaniques de saison : ce qui vient du jeu

Le serveur ne réimplémente pas les règles saisonnières dans du code Core
codé en dur : elles restent exécutées par le code natif et les Blueprints du
build chargé (comme pour 10.40/12.x), et les classes nécessaires sont
présentes dans les SDK 13.40/14.30 :

- **Carte, bus, tempête et phases** : Apollo et ses POI, le bus de bataille,
  `AFortGamePhaseMessage` / mutateurs de phase et la tempête sont pilotés par
  le mode de jeu et la playlist du build ; `DefaultMatchURL()` choisit Apollo
  quand l'ancienne carte n'existe pas.
- **Butin, coffres, armes, raretés, poissons, Flopper et mythiques** :
  proviennent des tables de butin et définitions d'objets du build
  (`UFortItemDefinition`, `AFortItemSpawner`, coffres et `LootTierData`) ;
  les paquets de ramassage et de dépôt passent par les RPC corrigés ci-dessus.
- **Saison 3** : l'eau et les marées (`AFortWaterBodyActor`,
  `AFortWaterFloodSetupActor`, mutateur `WaterBuild`), les voitures
  (`AFortAthenaJackalVehicle`, `AFortAthenaWaterJackal`,
  `AFortAthenaAntelopeVehicle`, `AFortAthenaGoatVehicle`,
  `AFortAthenaSimpleCar`, `UFortAthenaVehicleFuelComponent` et
  `AFortAthenaMutator_StormVehicleHelper`) et les objets de saison sont des
  acteurs et composants natifs du build ; CustomBots peut conduire ces
  voitures via `AFortAthenaVehicle` (siège, état physique, sortie).
- **Saison 4** : la zone Stark, les pouvoirs Marvel (`GalileoEquipment` et
  aptitudes associées), les drones et les mutateurs de saison sont des
  classes Blueprint/natives du build ; ils s'exécutent dès que leurs assets
  sont chargés et ne dépendent pas de nouveaux hooks Core.
- **Règles de match (durée, réanimation, équipes)** : définies par la
  playlist et les mutateurs (`AFortGameModeAthena`, `AFortAthenaMutator`,
  réanimation) ; Core les laisse au jeu et corrige uniquement les signatures
  qui changeaient (sélection de mutateur, butin, match entered).

## 5. Ce qui reste fragile ou non vérifié en jeu

- **Aucun boot ni test de jeu** n'a été fait (règle d'Orlan) et aucune
  compilation MSVC locale n'est possible ici : seule la CI Windows compile.
- Les finders d'offsets/patterns de Core (point d'entrée, fonctions natives,
  stubs, vtables) n'ont pas pu être confrontés aux exécutables 13.40 / 14.60.
  Un offset ou un pattern propre à 10.40/12.41 qui ne correspondrait plus
  ferait échouer le hook concerné (avec garde null/avertissement quand elle
  existe) ; c'est le principal risque de boot.
- Le build 14.60 n'a pas de SDK public : les noms et signatures supposés
  identiques à 14.30 peuvent différer (par ex. `FEventTournamentIds`,
  `UAthenaAIServiceLoot`, `ServerHandlePickupInfo`).
- `ServerHandlePickupInfo` reconstruit le comportement des anciens RPC de
  ramassage à partir du SDK ; les drapeaux `bUseRequestedSwap` / fly time /
  son n'ont pas été validés par un vrai client.
- `ServerGiveCreativeItem` retire l'objet de `ItemToRemoveGuid` avant
  l'ajout (best guess : `CreativeItemToRemoveWhenAddingInventoryItem`) ;
  l'ordre exact et le comportement d'Epic (retrait avant/après ajout, cas
  d'inventaire plein) n'ont pas été validés en jeu. Les accesseurs de
  CustomBots vers les nouvelles signatures de mutateurs et d'indicated actors
  n'ont pas été exercés.
- Les mécaniques saisonnières (marées/eau, zone Stark, pouvoirs Marvel,
  drones, carburant) dépendent entièrement des assets et Blueprints du build ;
  si un asset ou un nom de classe diffère, Core ne les recrée pas.
- CustomBots : la détection `Car` se base sur les noms de classes SDK
  (`Antelope`, `Goat`, `SimpleCar`, `WaterJackal`) ; la conduite réelle d'une
  voiture (physique, sièges, sortie) n'a pas été testée, seule la logique
  `ChooseVehicleKind` est couverte par le test portable.
- Le fallback des toasts de quête 13.40+ passe par
  `UFortQuestManager::HandleQuestUpdated` (l'équivalent SDK de
  `SelfCompletedUpdatedQuest`, qui appelle `Client_DisplayQuestUpdate`) ; le
  chemin réel n'a pas été validé en jeu. Si `HandleQuestUpdated` a une autre
  forme en 14.60 ou si son corps y est vide, le toast peut manquer même si la
  progression reste synchronisée.
- Les variantes intermédiaires 13.xx / 14.xx n'ont pas de SDK public (seuls
  12.41, 13.40 et 14.30 sont comparés) : les signatures optionnelles sont
  acceptées par présence, mais les builds entre ces points et 14.60 restent
  non testés ; en 14.30, `bReplaceExistingEntry` des listes indiquées/stencil
  n'est pas honoré (les entrées existantes sont remplacées) et
  `FFortPickupRequestInfo` garde la disposition 13.40/14.30 (0x24).

## 6. Vérification portable

Un seul test portable existe pour cette livraison :

```bash
bash tools/tests/custombots/run_tests.sh
```

Il compile le module CustomBots (g++) et vérifie les règles pures (dont
`ChooseVehicleKind` avec `Car`) ainsi que `Core/Public/CompatRules.h` :
choix du fallback de toast de quête (`SelfCompletedUpdatedQuest` /
`HandleQuestUpdated`), portée et retrait du GUID créatif, payload de
`ServerSelectMutatorItem` ; il valide aussi les helpers de la bêta
`v2.0.0-beta.1` (`ShouldUseBaseDefensiveBuild`,
`ShouldUseBaseOpportunisticLoot`, `ShouldLogBotStatus`,
`IsEpicNativeBrainAllowed`, `BridgeKeepsNativeFlight`), les compteurs
`alive/kills/builds/storm deaths` de `FormatMatchCounters` et
`BuildSeedForBot` (slot dans l'octet bas, graine de manche différente →
patterns différents) ; il valide aussi le JSON d'exemple. Résultat attendu :
`CustomBots tests OK` et `bots_config.example.json OK`. Il ne compile pas
les fichiers FortniteGame (MSVC/Windows), couverts par la CI GitHub Actions.

## 7. Checklist de test en jeu pour Orlan

Tester d'abord 13.40 (CL-14113327), puis 14.60 (CL-14786821) et 14.30 si
disponible ; garder les logs de boot et de match.

### Boot et stabilité
- [ ] Le serveur démarre sur 13.40 / 14.60 sans crash, sans boucle de
      `missing` ni spam d'avertissements ; une seule ligne par accesseur
      absent.
- [ ] Le joueur entre en match, voit le bus, la carte Apollo et le HUD de
      phase ; passage bus → vol plané → sol → tempête → fin de match.
- [ ] Aucun crash lors de la fermeture de manche / retour au lobby.

### Partie standard (S3 13.40)
- [ ] Carte S3 avec eau et marées, POI corrects, tempête et phases conformes
      au build.
- [ ] Coffres, butin au sol, armes/raretés S3, poissons, Flopper et armes
      mythiques S3 présents et ramassables (clic, échange d'arme, dépôt).
- [ ] Voitures S3 (Antelope, Goat, SimpleCar, WaterJackal) : montée en
      siège, conduite, carburant, sortie ; conduite d'une voiture par un bot
      CustomBots sur une longue rotation.
- [ ] Objets de saison S3 (kit de réparation, fusil de chasse, etc.) et
      règles de réanimation/équipes conformes.
- [ ] Quêtes : accomplir un objectif ; le toast s'affiche une fois (log
      `HandleQuestUpdated` au premier toast, pas de ligne
      `SelfCompletedUpdatedQuest`), progression synchronisée.

### Partie standard (S4 14.x)
- [ ] Carte S4, zone Stark et POI ; bus, tempête et phases conformes.
- [ ] Butin/coffres/armes/raretés S4, poissons, Flopper et mythiques S4.
- [ ] Pouvoirs Marvel (activation, effets, cooldown), drones et objets de
      saison S4 ; règles de match et réanimation.
- [ ] Aucun crash sur les RPC de mutateur (`ServerSelectMutatorItem` avec
      payload) ni sur les événements de match (`ClientNotifyMatchEntered`).
- [ ] Quêtes : même contrôle des toasts et de la progression qu'en S3.

### Créatif (si testé)
- [ ] Prendre un objet dans l'inventaire Créatif en remplaçant un objet
      existant (13.40+) : l'ancien objet est retiré, le nouveau ajouté une
      seule fois, quick bar à jour ; log « the item to swap out was removed ».
- [ ] Prendre un objet sans GUID de retrait valide (ou build ≤12.41) : aucun
      retrait, comportement inchangé.

### Bots natifs et CustomBots
- [ ] Bots natifs Phoebe actifs (saut du bus, atterrissage, combat, butin,
      tempête, fin de match) sur 13.40 et 14.60.
- [ ] CustomBots actifs sur 13.40/14.60 : prise en main des bots, combat,
      construction, soins, tempête, ramassage (via `ServerHandlePickupInfo`),
      supply drops (statut mis à jour via le service loot), indicated actors.
- [ ] Un bot CustomBots à plus de 200 m du cercle monte dans un véhicule
      disponible (`Quadcrasher` prioritaire, sinon voiture S3/S4, sinon
      Hoverboard/Bulle, Bateau sur l'eau) et en sort correctement.
- [ ] `enabled: false` : comportement Epic inchangé, aucun `takes over` ; puis
      `enabled: true` reprend les bots en ≤ 1 s.

### Non-régression 10.40 et 12.x
- [ ] 10.40 : boot, match, bus/tempête, butin, bots/backport, CustomBots
      inchangés ; aucune nouvelle ligne d'avertissement.
- [ ] 12.41 (et 12.x disponible) : ramassage via les anciens RPC, mutateurs
      sans payload, quêtes via l'ancien toast (aucune ligne
      `HandleQuestUpdated`), `ServerGiveCreativeItem` sans retrait,
      `ClientNotifyMatchEntered` à 2 chaînes, comportement inchangé.

### À noter dans le rapport
- Build exact (CL), version DLL, crash éventuel avec la pile, lignes
  `missing`/`warning`/`error` du log, et pour chaque point ce qui diverge du
  vrai Fortnite de l'époque (carte, butin, tempête, voiture, pouvoir, bot).

## 8. Bêta v2.0.0-beta.1 — un seul cerveau par pawn, tous builds

- **Sélection du cerveau** : `CompatRules.h` porte les règles pures utilisées
  par le contrôleur et lues par le test portable. Sous `CustomBots`, la
  défense de base (`DefensiveBuilding`/`Bunker` sur dégâts et dans `Heal`) et
  le loot opportuniste du marqueur (`Loot(4000)`, `Loot(1500)` /
  `SearchContainer(1500)`) sont coupés : seuls les exécuteurs CustomBots (mur
  au premier tir, retraite critique, boîte, tarp, états `Loot`/`Search`)
  décident. `enabled: false` garde strictement le comportement d'origine.
- **Un seul cerveau sur Phoebe (12.x et plus)** : `IsEpicNativeBrainAllowed`
  n'autorise le BT Epic que si le pont ne possède pas le pawn (CustomBots
  coupé ou bot en surplus) ; un pawn pris en main ne rend jamais la main au BT
  avant la mort, la fin de match ou la désactivation.
  `BridgeKeepsNativeFlight` garde un pawn pris en main remis en
  chute/parachute (faille, tremplin) sous le vol CustomBots
  (`BeginFreeFalling`) au lieu de le rendre à Epic. L'échauffement, le bus et
  le saut initial restent Epic (ressources moteur) ; au sol, le CustomBot
  décide jusqu'à la fin de manche.
- **Par build** : 10.40 (pawns Core, aucun pont natif) ; 12.x (pont Phoebe) ;
  13.40/14.60 (mêmes hooks de ramassage/mutateurs/indicateurs, `Car` en
  véhicule, mêmes capacités CustomBots par présence/réflexion). Les variantes
  sans SDK public (15.50, intermédiaires) n'installent un hook que si la
  UFunction existe et que l'implémentation est un stub : une capacité absente
  ne produit aucun paquet, seulement une ligne d'avertissement unique.
- **Variété** : `GetMatchSeed()` mélange `combat.buildSeed` à une part
  aléatoire tirée à `OnMatchInit` ; `InitializeSkills` transmet cette graine à
  `BuildSeedForBot` (slot du bot dans l'octet bas). Chaque manche change les
  patterns et les décisions d'engagement.
- **Bilan** : `OnMatchEnded` remplit `AliveBots` (`GetAliveBotCount`), `Kills`
  et `Builds` (somme sur `GetAllBots` de `GetKills()`/`GetPiecesBuilt()`) et
  `StormDeaths` (`NoteStormDeath` depuis `OnPossesedPawnDied` quand
  `DeathCause == OutsideSafeZone`) ; `FormatMatchCounters` les écrit en tête du
  bilan.
- **Non vérifié en jeu** : ces règles sont couvertes par le test portable et la
  compilation CI uniquement ; le comportement réel (absence de double mur, vol
  après faille, variété perçue d'une manche à l'autre, cohérence des compteurs)
  reste à confirmer par Orlan (voir `docs/custom-bots/TEST_VENDREDI.md`, section
  bêta).
