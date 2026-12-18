# 03 — Combat, Turbo-Build et prise de boîte

> [!WARNING]
> **Projet en bêta — en construction et en test. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Code : `CustomBotsCombat.h/.cpp`. Paramètres : section `combat` de
`bots_config.json`. Mémoire de cible stockée dans `FCombatMemory`
(`CustomBots::FCombatMemory`), une par bot dans `CustomBotsRuntime`.

Principe : aucun tir à travers un mur. Le contrôleur de base trace déjà ses
tirs (`HasClearShot` : canal Visibility puis canal d'arme) ; le module applique
la même règle à la perception et à la décision.

## 0. Pont aux bots natifs Phoebe (Chapitre 2 / 12.x)

Sur les builds à bots natifs (`HasNativePlayerBots()` vrai), les directives
CustomBots ne sont plus réservées aux bots Core : le wrapper
`FCoreAthenaBotController` du contrôleur natif `AFortAthenaAIBotController`
(`bNativeBridge`) reçoit le même `SetCustomBotsDirective` toutes les 0,20 s et
applique le même cerveau au pawn Phoebe **dès le départ de la manche** :
l'échauffement, le bus, le vol de départ, la chute et le parachute sont
pilotés par CustomBots. Le tick du manager suivant
`OnNativeConfigured` appelle `StopNativeBrain()` (`StopLogic` avec `Reason`)
et prend le pawn en main sans attendre le sol ; si l'arrêt n'est pas encore
confirmé, la propriété reste tenue (`bNativeTakenOver`), `RunBehaviorTree`
refuse tout démarrage du BT Epic, et `RefreshNative` retente l'arrêt à chaque
tick. Le plan de vol inclut les bots natifs (`UpdateFlightPath` : POI, portée
de saut optimale), `TickNativeAircraft` choisit le moment du saut, appelle
`ExitAircraft` (qui ne relance plus le BT Epic) puis `FreeFalling` conduit la
descente jusqu'au POI. `PlaceBotsInAircraft` ne redémarre pas le BT des pawns
possédés ; toute relance par le jeu (faille, tremplin, respawn, réanimation,
`RestartLogic`) est annulée par le garde de `RunBehaviorTree` et l'arrêt dans
`RefreshNative`. La propriété est conservée après une mort (`OnNativePawnLost`)
et le pawn suivant est repris immédiatement ; seuls `enabled: false`, la fin de
manche (release `endgame`) ou un bot en surplus rendent la main à Epic, qui
reçoit alors `StartNativeBrain` (le pont garde la main sur tout pawn possédé). CustomBots pilote le pawn avec son inventaire natif
importé avec les GUIDs du jeu (pioche, armes, soins, utilitaires, pièges,
munitions, matériaux : aucun item natif supprimé ni recréé). Toutes les règles
de ce document s'appliquent en 1:1 : ciblage joueurs et autres bots, rush
pompe, rampes de rush, attaque frontale/décalée, sauts en fight, strafe, mur
au premier tir, build fight, édition rapprochée, retraite 40/0, soins à couvert,
tempête, sortie de véhicule, rechargement et bilan de fin de match. Les tirs et
dégâts passent par le flux natif du jeu (`UsesGameDamage` vrai sur ces builds)
et le bruit par les délégués natifs (`OnWeaponEquippedDelegate`,
`OnLocalAmmoChanged`) avec le balayage des munitions en repli et un seul
avertissement si un délégué manque ; sans téléportation ni protection
artificielle. À la mort, le jeu natif garde le drop, le respawn et le
comptage ; `CheckForBotBrainActivation` ignore les pawns déjà pilotés par le
pont. `RefreshNative` garantit aussi qu'un pawn surplus ou quand CustomBots
est désactivé a bien son BT Epic lancé (`StartNativeBrain`, avertissement
unique si le redémarrage échoue) ; les avertissements restent uniques sur
toute la manche.

## 0 bis. Rush agressif, attaque frontale/décalée et combat rapproché (v2.1.0)

- **Rush pompe** : `ShouldShotgunRush` déclenche le rush dès qu'un ennemi est
  connu à portée (`ShotgunRushRange` = 2,5 × `shotgunRange`, minimum 3000 uu à
  vue, 2000 uu sans vue). `ManageWeapon` met la pompe en main, `RangeAttack`
  avance vers la cible (ou son flanc) sans recul (`KeepAway` désactivé),
  saute en combat, strafe et tire dès la portée de la pompe ; sans ligne de
  vue il continue de fermer sur la dernière position connue. Aucun bot ne
  reste passif avec une cible.
- **Attaque frontale ou décalée** : `ChooseAttackPlan(Distance, HeightDelta,
  bEnemyVisible, bHasCover, bShotgunRush, Seed, Counter)` renvoie une approche
  `Frontal`, `Flank` (côté ±1, décalage 220-500 uu) ou `Overhead` (rampe).
  Couvert ou hauteur > 120 uu imposent flanc ou par-dessus ; à bout portant
  en rush la face reste majoritaire ; le hash de la graine de manche et du
  compteur de combat varie le choix d'un bot et d'un engagement à l'autre.
- **Combat rapproché** : `ShouldCloseQuarterEdit` déclenche l'édition d'un mur
  allié ou adverse à 12 m et moins (cooldown et `boxEditEnabled` respectés,
  même hors focus Hunt) ; `CanFireAtTarget` impose la ligne de vue (ou la
  boîte adverse prise) et interdit tout tir sur un allié ou à travers lui,
  y compris pendant le rush.
- **Rampes de rush** : voir `06_BUILD_FIGHT.md` (hauteur max du build,
  enchaînement rampe + mur + plancher, arrêt de montée puis engagement).

**v1.12.3** : le pont ne suppose plus rien d'un custom bot que le pawn Phoebe
n'a pas. Chaque accesseur/composant manquant est détecté, journalisé **une
seule fois** par processus (`CustomBots: ... missing ...`), puis remplacé par
un repli qui garde le bot actif (combat, déplacement, soin ou défense). Les
règles de repli « jamais passif », le tableau des accesseurs et la couverture
des variantes 12.x sont en §0.3 à §0.5. Les nouveaux comportements sont
gatés par `bNativeBridge && CustomBots::IsEnabled()` : 10.40 (backport et
custom bots Core) garde exactement ses timings, strafes, sauts et décisions.

## 0 ter. Passe 2 (v2.2.0) — munitions, rechargement avant rush et escouade

- **Choix et ramassage des armes** : `WeaponTierOf` et `WeaponPriorityRank`
  classent les armes pompe > fusil > pistolet > pioche ; en inventaire plein,
  `IsWeaponUpgrade` remplace la plus faible seulement si la nouvelle est
  d'une classe supérieure ou de même classe avec une meilleure rareté (un
  fusil commun ne chasse pas une pompe). `WeaponLootPriority` et
  `LootPickupPriority` font ramasser d'abord ce qui manque.
- **Munitions** : `AmmoReserveTarget` fixe la réserve (pompe 80, fusil 120,
  pistolet 100, arme non portée 30) ; `WantsPickup` et `GiveItem` plafonnent
  le stock à cette réserve et laissent le surplus au sol. `ManageWeapon`
  recharge la pompe vide avec sa réserve avant de changer d'arme ou de
  lancer le rush. `IsShotgunRushReady` (pompe portée et chargée, ou
  munitions infinies) conditionne `bShotgunRush` : aucun rush sans pompe
  prête quand le bot peut l'avoir.
- **Coordination d'escouade en rush** : dans `RangeAttack`, le coéquipier le
  plus proche qui attaque la même cible et que `ShouldFollowRushAttacker`
  désigne suit l'attaquant (`bCustomRushFollower`, `CustomRushMatePawn`).
  Son plan d'attaque est forcé par `SquadFollowApproach` (jamais le même que
  le leader ; flanc ou par-dessus, `FollowerUsesRamp` seulement en
  `Overhead`) et `SquadFollowSide` (côté opposé) ; il vise
  `SquadSupportPoint` (en retrait et sur le côté) et décale sa case si
  `SharesBuildCell` est vrai (clé 512 × 512 × 384). En fin de combat, les
  états `Regroup` et `Heal` regroupent et soignent le duo.
- **Combat au sol** : `ShouldFallBackToGroundFight` et `CanAffordRushStep`
  coupent le build de rush quand la prochaine pièce n'est pas payable ; le
  bot continue au sol au lieu de poser à sec (voir `06_BUILD_FIGHT.md`).

### 0.1 Audit API 12.x (SDK 12.41)

Chaque délégué, offset et nom utilisé par le pont a été vérifié dans les
déclarations SDK 12.41 :

- délégués : `OnWeaponEquippedDelegate` (`AFortPawn` 0x9A0),
  `OnLocalAmmoChanged` (`AFortWeapon` 0x2B8), `OnPawnLanded` (0x8F8),
  `OnDied` (0x918) ; `OnBotPawnLanded` est ajouté dynamiquement car absent en
  12.41 (signature existante `AFortPawn::OnPawnLanded`) ;
- bruit : `NoiseEvents` (`UAISense_Hearing` 0x80), `FAINoiseEvent`
  (`Instigator` 0x18, `NoiseLocation` 0x4, `MaxRange` 0x14) ;
- inventaire et équipe : `Inventory` (0x548), `StartupInventory` (0x578),
  `CosmeticLoadoutBC` (0x580), `TeamMembers` (`AFortTeamInfo` 0x220),
  `SquadId` (0xFDC), `TeamIndex` (0xE60), `BotUniqueId` (0x13B8) ;
- noms et contrôleur : `BehaviorTree` (0x358), `PlayerBotPawn` (0x400),
  `CachedBotManager` (0x408), `BotPlayerName` (0x830) ;
- natives : `AFortPlayerPawn::ReviveFromDBNO`, `ServerOnExitVehicle`,
  `StopItemInteractionAbility`, `EquipWeaponDefinition`,
  `AFortAthenaAIBotController::ServerDBNOReviveStarted`/`Interrupted`,
  `AFortInventory::AddWorldItem` (non UFUNCTION, réimplémenté via les natives
  restaurées et `HandleInventoryLocalUpdate`).

Manques et différences 12.x : `UBrainComponent` n'expose en UFUNCTION que
`StopLogic`, `StartLogic`, `RestartLogic`, `IsRunning`, `IsPaused` ;
`PauseLogic`, `ResumeLogic`, `StopTree` et `Cleanup` ne sont pas réfléchies
(et `RestartLogic` relance l'arbre, donc n'est pas utilisé pour l'arrêter).
Pour l'arrêt, le seul mécanisme appelable par réflexion en 12.x est donc le
Safe stop `StopLogic` : le pont vérifie aussi `IsPaused`, laisse l'abort en
cours se terminer (confirmation à chaque tick) et relance `StopLogic` toutes
les 2 s ;
`PlaceBotOnTeam` n'est pas une UFUNCTION (résolu par motif de chaîne) ;
`OnBotConfigured` est hooké par call site ; `bCanActivateBotsBrain` n'est pas
nommé dans le dump 12.41 (`ResolveBotBrainActivationLive` le retrouve par
motif). Les délégués manquants sur d'autres builds sont couverts par le
balayage des munitions en repli et un avertissement unique.

### 0.2 Couverture du pilote natif

Vérifié câblé pour un pawn Phoebe : déplacement cible/POI par path following
natif (`AIController->MoveToLocation` en branche `bNativeBridge`), strafe
(`AddMovementInput`), saut (`Character->Jump`), tir et rechargement
(`ManageWeapon`, `SyncSpectatorInventory` après chargement), soin (`Heal`),
pioche (`EquipPickaxe`/`EquipWeapon`), pose et édition de mur (`BuildPiece`,
`CustomBotsWallEditTick`/`ReplaceBuildingActor`), build fight et rampes,
montée/descente par rampes et navmesh, sortie de véhicule (`LeaveVehicle` puis
repli `PlacePawnBesideVehicle` si `ServerOnExitVehicle` échoue), tempête
(`TakeStormDamage`) et réanimation en duo (`GetTeamSize() > 1`,
`ReviveFromDBNO`, `BeginReviveInteraction`).

### 0.3 Règles de repli « jamais passif » (v1.12.3)

Un pawn Phoebe piloté par le pont doit toujours **se battre, se déplacer, se
soigner ou se défendre** : aucun `StopMoving` ni retour silencieux ne le
laisse inactif. Règles appliquées côté controller (gatées `bNativeBridge &&
CustomBots::IsEnabled()`) :

| Cas | Détection | Repli (jamais passif) |
| --- | --- | --- |
| Cible morte | `IsKilledTarget` : `bIsDying`, `IsPendingKill`, ou `IsDead()` hors DBNO (un DBNO reste une cible à finir) | Cible nettoyée dans `RangeAttack` et `UpdateCurrentTarget` (candidats, mémoire, boîte, bruit, dégâts) ; le bot re-cible, chasse ou passe à son objectif au tick suivant. |
| Hors de portée | `bOutOfReach` (distance > `MaxAttackRange` de l'arme sortie) | Ignore `bSniperPosted` (le sniper posté ne reste plus planté hors portée) et force `MoveTowards` vers la cible ; le tir reste bloqué tant que la cible est hors portée. |
| Sans ligne de vue | `!bHasVisualLineOfSightOnTarget` (hors boîte à casser) | Arme sortie : `FaceTowards` + `SetTargeting` sur le dernier point connu ; approche jusqu'à 90 uu puis balayage circulaire (~260 uu, angle dépendant de l'heure et du bot). Au-delà de 1,25 s sans vue, `RangeAttack` rend la main : `Hunt` approche le focus puis balaie (ou évade à 700 uu sans arme), sinon `ChooseGoal` (Search/Wander). Aucun `StopMoving`. |
| Sans arme chargée / sans munitions | `!HasUsableWeapon()` ou arme vide sans réserve | `EquipPickaxe` (ou état pioche Core si la définition/équipement manque). Cible visible ≤ 300 uu ou blessé ≤ 3 s et ≤ 1500 uu : charge à la pioche (dégâts Core par trace, 20 par défaut) ; sinon évasion à 700 uu du dernier point connu. En tempête avec contact : approche/évasion, jamais immobile. |
| Inventaire natif indisponible | `AFortAthenaAIBotController::Inventory` absent ou nul après `InitializeInventory` | Avertissement unique ; importe l'arme native en main (`AFortPawn::CurrentWeapon` + `WeaponData`/`AmmoCount`) comme arme de repli ; si aucune arme chargée : pioche/combat au contact/évasion. Aucun item natif supprimé. |
| Cible introuvable | Mémoire expirée, cible hors `TargetForgetTime`/`TargetForgetDistance`, focus sans cible | `Hunt` se déplace vers le focus puis balaie (`SearchSweepPoint`) ; à défaut `Search`, `Loot`, `TravelToPOI` ou `Wander` prennent le relais. Jamais d'arrêt sur place. |
| Tempête | `ShouldHeadForSafeZone` ou objectif Storm ; seuil `Storm()` à 0,75 quand le bot court déjà au cercle (`bHeadingForSafeZone`) | Court au cercle (véhicule si long trajet, sinon à pied) et ne démarre pas de soin hors zone (`Heal` refuse si `bHeadingForSafeZone`/Storm). Cible recalculée à chaque appel par `StormMoveTarget` depuis les cercles vivants (cercle courant d'abord si le bot est dehors ou près du bord, puis point intérieur du cercle suivant côté bot) : jamais de point fixe pendant que la zone bouge. En contact ≤ `stormContactDistance` (600 uu par défaut) : combat sur place, et si l'arme n'est pas chargée/à portée, approche ou évade ; jamais passif dans la tempête. |
| Équipement impossible | `EquipWeaponDefinition` absent/échoue | Conserve l'arme native tenue si elle correspond (`AdoptNativeHeldWeapon`), sinon `bCustomNoWeaponEquip` + pioche/état Core : dégâts de mêlée Core et évasion ; un seul avertissement, aucun nouvel essai par tick. |
| Soin à couvert | Soin lancé hors combat/zone sûre ; `Bunker`/retraite critique | Continue le soin même si l'équipement visuel de l'objet échoue (timer + `SetHealth`/`SetShield` directs) ; la retraite sans boîte (accès construction manquant) fuit dans une direction latérale si la direction opposée est nulle. |

### 0.4 Accesseurs et composants manquants sur 12.x (v1.12.3)

Chaque accesseur est testé par un helper `Has...()` ou par
`FindStaticFunction_...()` avant usage ; un manque produit **un seul**
avertissement `CustomBots: ...` (bitmask statique, pas de spam par bot ni par
tick) et le repli ci-dessous. Les propriétés `CharacterMovement`,
`CapsuleComponent`, `AbilitySystemComponent`, `MovementSet`,
`CurrentMovementStyle`, `WeaponData`, `AmmoCount`, `ItemEntryGuid` et
`ActiveAbility` sont optionnelles à la réflexion : une propriété absente ne
provoque plus de lecture fatale, elle renvoie une valeur vide traitée par le
repli. Les UFUNCTION `Jump`, `AddMovementInput`, `PawnStartFire`,
`PawnStopFire`, `EquipWeaponDefinition` et `IsDead` sont appelées via
`FindStaticFunction_...()` (no-op sûr si absentes).

| Action | Accesseur / composant requis | Repli si manquant (12.x) |
| --- | --- | --- |
| Path following | `AAIController` + `MoveToLocation` ; `UCharacterMovementComponent` et `APawn::AddMovementInput` pour le steering direct | Les chemins navmesh restent suivis ; sans `AddMovementInput`, le steering direct et le strafe sont sautés (avertissement unique), la visée et le tir continuent. |
| Strafe | `CharacterMovement` + `AddMovementInput` | Inputs de strafe sautés ; le bot reste sur place mais vise et tire (jamais passif) ; le combat au contact utilise la pioche si besoin. |
| Saut | `ACharacter::Jump` + `CharacterMovement` en `MoveWalking` | Saut sauté ; strafe, visée et tir continuent. |
| Tir | `PawnStartFire`/`PawnStopFire`, `AbilitySystemComponent`, arme/`WeaponData`/`AmmoCount` | L'aptitude native n'est pas jouée ; Core trace le tir et applique ses dégâts (`ApplyBotDamage`), les cues manquants sont sautés ; sans `AmmoCount`, le miroir de munitions du bot pilote tir et rechargement ; sans `WeaponData`, stats génériques (20 dégâts, chargeur 30) et dégâts Core. |
| ADS | `AFortPlayerPawn::bIsTargeting` | État `bTargeting` simulé pour la dispersion et le style de déplacement ; le tir reste possible. |
| Rechargement | `AmmoCount`, miroir interne, `ReloadAnimation` optionnel | Timer et miroir remplissent le chargeur puis `SyncSpectatorInventory` remet l'arme native à jour ; sans `ReloadAnimation`, pas de montage mais le rechargement logique continue ; sans `AmmoCount`, le miroir seul est mis à jour. |
| Soin | définition de consommable (inventaire), `EquipWeaponDefinition` visuel, setters santé/bouclier | Le timer de soin va au bout et applique santé/bouclier directement ; l'échec d'équipement visuel est journalisé une fois sans annuler le soin ; sans inventaire natif, aucun consommable connu (le bot court, cherche ou se bat au lieu de rester). |
| Pioche | définition de pioche, `EquipWeaponDefinition` | État pioche Core `bPickaxeEquipped` avec arme nulle : les coups infligent les dégâts de mêlée Core (20 ou `DmgPB` de la définition si lisible), sans animation ; récolte de bâtiment sauté si l'arme manque, le bot se déplace/combat. |
| Édition / pose (mur, rampe, boîte, tarp, build fight) | indices `ABuildingActor_InitializeBuildingActor`, `PostInitializeSpawnedBuildingActor`, `ReplaceBuildingActor`, classes/grid | Aucune pièce posée ni éditée ; la file est vidée et le bot garde le combat au sol (strafe, saut, tir), la retraite à couvert et le soin ; avertissement unique. |
| Sprint / style de vitesse | `CurrentMovementStyle` + setter natif | Style natif sauté ; vitesse par défaut du pawn, déplacement/visée/tir inchangés ; avertissement unique. |
| Véhicule | `ServerOnExitVehicle`, `ForceSeatSinglePawn`, classe véhicule | Aucune montée en véhicule : rotation tempête à pied ; si la sortie échoue déjà en véhicule, le pawn est replacé au sol à côté (`PlacePawnBesideVehicle`), avertissement unique si le RPC manque. |

### 0.5 Variantes 12.x : couverture et limite de vérification

- **Cible de référence : 12.41** (déclarations SDK 12.41 vérifiées en §0.1).
  Aucun offset de structure ni nom de propriété propre à 12.41 n'est codé en
  dur dans le pont : les membres sont lus par réflexion (`DefineUProperty` /
  `DefineOptionalUProperty`), les natives par `Natives.h`/finders, les
  délégués et fonctions par nom recherché au runtime
  (`FindPropertyByName`, `Resolve...Live`).
- **12.00, 12.10, 12.21, 12.30** : le pont s'appuie sur la même réflexion
  dynamique et sur les replis §0.3/§0.4 pour les membres ou UFUNCTION qui
  diffèrent (par exemple `bIsTargeting`, `CurrentMovementStyle`,
  `AbilitySystemComponent`, `EquipWeaponDefinition`, `ReloadAnimation`,
  indices de construction). Les variantes 12.00/12.10/12.21/12.30 ne
  disposaient pas d'un dump SDK local dans cette passe : elles sont couvertes
  par le code et les replis, **pas vérifiées en jeu**. La variante 12.41 est la
  cible supportée et vérifiée SDK ; toute variante où un accesseur manque doit
  produire son avertissement unique et rester active selon §0.4.
- **Non-régression 10.40** : les comportements v1.12.3 (réaction totale
  plafonnée 0,50 s, strafe 0,30–0,65 s/4,5/1,0, nettoyage cible morte,
  approche/balayage no-LOS, pioche/évasion, replis d'accesseurs) sont gatés
  `bNativeBridge && CustomBots::IsEnabled()`. Les wrappers moteur ne changent
  le comportement que si la propriété ou l'UFUNCTION manque réellement (cas
  absent en 10.40). Les bots Core et le backport 10.40 gardent donc leurs
  timings, sauts, strafes et décisions d'origine.

### 0.6 Combat propre et cibles inaccessibles (v1.12.5)

- **Pas de tir sans ligne de vue** : le tir reste conditionné à
  `bHasVisualLineOfSightOnTarget` (seule exception existante : prise de boîte
  volontaire `bCustomBoxTake`) ; aucun tir sur un coéquipier.
- **Ligne de tir alliée** : `AllyInLineOfFire(Start, End, 46 uu)` teste les
  coéquipiers bots et joueurs sur le segment ; si un allié est sur la ligne,
  `RangeAttack` annule la rafale (`StopFiring`) et ajoute un pas latéral
  0,4 s pour dégager la ligne ; `FireShot` refait la vérification avant tout
  tir. `UpdateAllyMovementState`/`ShouldYieldToAlly` font céder le bot non
  prioritaire devant une porte ou dans un couloir.
- **Pas de dégât allié** : `RangeAttack` et `FireShot` rejettent une cible de
  la même équipe, `ApplyBotDamage` ignore un dégât entre alliés
  (`TeamOfPawn` identique, hors 0xFF).
- **Cibles inaccessibles** : `ShouldAbandonTarget` (3,5 s sans LOS + 2,5 s
  sans progression, ou 5 s sans LOS) marque la cible `UnreachableTarget` 8 s ;
  `UpdateCurrentTarget` la saute, `Investigate`/Hunt (`IsFocusUnreachable`) et
  les cibles hors zone sûre sont ignorés ; le bot reprend Hunt/Search/Detour.
- Gate : règles actives sous `CustomBots::IsEnabled()` sur pawn Phoebe natif
  et custom bot ; timings 10.40 inchangés (CustomBots désactivé = code 10.40
  identique).

## 1. Cône de vision

`IsInVisionCone(ViewerLocation, ViewerYaw, TargetLocation, ConeDegrees)` :

```text
(Dx, Dy) = Target - Viewer (plan horizontal)
si Dx² + Dy² < 1        -> true (cible sur le bot)
TargetYaw = atan2(Dy, Dx) * 180/π
OffAxis = abs(mod(TargetYaw - ViewerYaw + 540, 360) - 180)   écart dans [0, 180]
true <=> OffAxis <= ConeDegrees / 2
```

Défaut `visionConeDegrees = 100` (100° d'ouverture totale, 50° de part et
d'autre). `visionRange = 12000 uu` (120 m) est la distance maximale de
perception visuelle. En dehors du cône, l'ennemi n'est pas « visible » par
cette fonction ; il peut encore être connu par la mémoire ou le son.

## 2. Ligne de vue stricte (`LineTrace`)

`HasStrictLineOfSight(Viewer, Start, End, Target)` :

- `Viewer` : le pawn du bot (`AFortPlayerPawnAthena*`), contexte du trace.
- Trace : `UKismetSystemLibrary::LineTraceSingle(Viewer, Start, End, 0, false, true, Hit, HitActor, HitComponent)`
  sur le canal **Visibility (0)**. Même API et même canal que `HasClearShot`
  du contrôleur de base (aucun offset, aucune signature inventée).
- Départ : `Location + (0, 0, 60)` (hauteur des yeux). Arrivée :
  `EnemyLocation + (0, 0, 50)` (torse).
- Résultat : `true` si le trace ne touche rien **ou** si le premier acteur
  bloquant est la cible. Un mur, une pièce construite ou un rocher qui bloque
  donne `false` : le bot ne voit pas la cible et ne tire pas.

Dans `RunBotThink`, un ennemi doit passer le cône **puis** la ligne de vue
stricte pour appeler `NoteTargetSeen`.

## 3. Mémoire de cible (5 s)

`FCombatMemory` :

| Champ | Rôle |
| --- | --- |
| `Target` (`TWeakObjectPtr<AFortPawn>`) | dernière cible vue |
| `LastKnownLocation` | dernière position connue |
| `LastSeenAt` | temps de la dernière vue |
| `LastDamagedAt` | dernier dégât reçu |
| `LastHeardAt`, `LastHeardLocation` | dernier bruit retenu (rayon d'écoute) |
| `NextTurboBuildAt`, `RampFloors` | état Turbo-Build |
| `bUsingSmg`, `NextComboSwapAt` | état du combo pompe → PM |

Fonctions :

- `NoteTargetSeen(Memory, Target, Location, Now)` : remplit `Target`,
  `LastKnownLocation`, `LastSeenAt`.
- `HasLiveMemory(Memory, Now, MemorySeconds)` : `Target` vivante (ni
  `bIsDying` ni `IsDead()`) et `Now - LastSeenAt <= targetMemorySeconds`
  (défaut 5 s). La cible est poursuivie à sa dernière position pendant 5 s
  même sans ligne de vue ; une cible morte libère la mémoire, et le bot
  ramasse ensuite l'arme tombée.
- `NoteDamaged(Memory, Now)` : mémorise l'heure du dernier dégât.
- Appelées depuis `CustomBots::OnBotDamaged` (ancrage 3) et `RunBotThink`.

## 4. Détection audio, tirs et réaction (v1.8.0)

`NoteAudioNoise(Memory, ListenerLocation, NoiseLocation, Now, HearingRadius)` :

```text
distance² = |Noise - Listener|²   (3D)
true <=> distance² <= HearingRadius²
```

Défaut `hearingRadius = 8000 uu` (80 m). Quand vrai : `LastHeardAt = Now`,
`LastHeardLocation = Noise`. Le snapshot considère un ennemi présent si un
bruit a été retenu dans les 5 s (`bEnemyPresent`).

### 4.1 Tirs dès le tir (délégués natifs, sans hook moteur)

- `AFortPawn::OnWeaponEquippedDelegate` et
  `AFortWeapon::OnLocalAmmoChanged` sont écoutés par deux natifs ajoutés avec
  `UClass::AddNativeFunction` (méthode déjà utilisée par les cheats, aucun
  hook sur du code moteur intact, aucun `ProcessEvent` global).
- `WatchPawnWeapon` lie les délégués sur les pawns et armes des joueurs, bots
  natifs et sbires (`GetEnemyPawns` / `GetBossPawns`) ; les bots Core restent
  couverts par `CustomBots::OnBotFired` depuis `FireShot` (hors pioche et
  échauffement).
- Chaque baisse d'`AmmoCount` ou signal `OnLocalAmmoChanged` appelle
  `NotifyGunfire` ; `PollWeaponWatchers` dans `OnManagerTick` sert de filet de
  secours en comparant   `AmmoCount` au tick précédent si un délégué manque sur un build. Si un
  délégué manque, un seul avertissement est journalisé (jamais un par tick) et
  le balayage sert de repli sans crash.
- `OnBotFired` et `OnBotDamaged` notent aussi le tir pour les bots ennemis
  dans `hearingRadius`.

### 4.2 Bruits de pas, constructions et bruits tiers

- `OnManagerTick` lit par réflexion `UAISense_Hearing::NoiseEvents`
  (`PerceptionSystem -> Senses -> AISense_Hearing`), la même chaîne que
  `DescribeHearingSenses` dans `FortCheatManager` : les pas et les autres
  bruits proches sont mémorisés pour les bots ennemis, dans la limite de
  `hearingRadius`. Un hash de la file évite de rejouer un événement qu'un
  build ne viderait pas.
- Constructions et réparations des joueurs :
  `AFortPlayerController::CreateBuildingActor` et
  `ServerRepairBuildingActor` (`FortPlayerControllerBuilding.cpp`) appellent
  `CustomBots::OnNoise(Source, Localisation, 1000 uu)`.
- Constructions des bots : `BuildPiece` appelle aussi `CustomBots::OnNoise`
  (1000 uu = 10 m) après chaque pièce posée.

### 4.3 Réaction à un tir proche (< 2500 uu)

`combat.shotReactionRadius` (défaut `2500.0 uu` = 25 m, borné à
`hearingRadius`) :

- `NoteGunfireNoise` mémorise le tireur, l'heure et la distance quand le bruit
  est dans `shotReactionRadius` (`LastGunfireSource`, `LastGunfireAt`,
  `LastGunfireDistance`) ; au-delà, le tir reste un simple bruit entendu ;
- `HasRecentGunfire` vérifie que la source est vivante et que le tir date de
  moins de `targetMemorySeconds` ;
- `ShouldReactToGunfire` est vrai si ce tir récent existe et que le bot n'a
  pas de cible active ;
- le cerveau vise alors la source, la passe au contrôleur par
  `SetCustomBotsDirective(..., HeardTarget)` et `UpdateCurrentTarget` la
  choisit si elle est toujours ennemie et à portée ; sinon la cible active
  est conservée ;
- log court throttlé (2 s par source) :
  `CustomBots: <bot> hears gunfire from <source> (player|bot) at <distance> uu:
  no active target -> hunt` ou `target <cible> (active, kept)`.

### 4.4 Combat crédible, réactif et toujours actif

- Les tirs ratés restent possibles (pas de visée parfaite ajoutée) et les
déplacements/strafes sont renforcés : en combat, le bot strafe latéralement
  à 0,95 d'intensité, change de côté toutes les 0,45 à 1,05 s (50/50), recule
  sous 6 m et pousse au corps-à-corps. **Sur pawn Phoebe (pont natif,
  v1.12.3)** : strafe plus rapide, 0,30 à 0,65 s par côté (4,5/s de rampe,
  intensité 1,0) ; les builds non natifs (dont 10.40) gardent 0,45–1,05 s,
  3,0/s et 0,95.
- **Réaction humaine** : `FirstShotDelay(Delay, MaxReactionSeconds, bCustomBotsEnabled)`
  plafonne le `DelayBeforeFirstShot` du jeu à `combat.reactionDelaySeconds`
  (0,50 s par défaut) quand CustomBots est actif. Un bot moyen passe ainsi de
  1,2 s à ~0,5 s (+ sa réaction visuelle de 0,1 à 0,15 s), un sniper de 2-4 s
  à ~0,5 s, et un elite garde ses 0,3 s. Sans CustomBots, le délai d'origine
  reste intact. **Sur pawn Phoebe (v1.12.3)** : `CombatReactionDelay` plafonne
  la **somme** réaction visuelle + `DelayBeforeFirstShot` à 0,50 s, pour qu'une
  arme lente ne dépasse jamais le plafond ; le total non natif reste la somme
  brute (aucun changement 10.40).
- **Aucun bot ignoré** : avec CustomBots, `WillEngageBot` renvoie vrai pour
  tout bot ennemi visible ; le tirage à 30 % qui laissait passer les autres
  bots est désactivé. Les joueurs restent classés devant, mais un bot ennemi
  n'est plus laissé de côté, même sans joueur dans la partie.
- **Chasse entre bots** : `Investigate` demande une seule arme chargée (au lieu
  de deux) et accepte les bots ennemis comme cibles au même titre que les
  joueurs (100 m, trois poursuivants max par cible), en plus des gardes MANG.
- Saut au corps-à-corps : `ShouldMeleeJump(Distance, bTargetVisible, Now,
  NextJumpAt, bConfigEnabled)` est vrai pour une cible visible à ≤ 350 uu quand
  `combat.meleeJump` est actif et le cooldown écoulé ; `CustomBotsMeleeJump`
  (appelé dans `Tick`) déclenche `ACharacter::Jump` avec un cooldown aléatoire
  de 1,0 à 1,5 s.
- Saut en combat armé : `ShouldCombatJump` autorise le saut jusqu'à 3000 uu
  (30 m) contre une cible visible, avec un cooldown aléatoire de 0,85 à 1,85 s
  pour un rythme moins mécanique ; en l'air, le strafe continue et la visée
  ajoute une erreur latérale.
- Soin de bouclier après certains kills : `ShouldShieldAfterKill(Kills,
  bHasShieldItem, Shield, MaxShield)` est vrai après chaque deuxième kill
  (2, 4, 6…) si un objet de bouclier est porté et que le bouclier n'est pas
  plein ; `ChooseShieldAfterKill` choisit un petit bouclier sous 50 de bouclier,
  sinon une potion sous 100. Dans `Heal`, ce choix passe avant l'ordre habituel
  sauf si un soin de vie (Medkit/Bandage) est dû ; le drapeau est posé par
  `AddKill` et effacé au début du soin de bouclier.

## 5. Turbo-Build défensif

Déclencheur : le bot vient d'être touché (`Now - LastDamagedAt <= turboBuildWindow`,
défaut 1,5 s), le cooldown est écoulé (`Now >= NextTurboBuildAt`), il a au moins
une ressource (`Materials > 0`) et `turboBuildDefensive` est activé :

```text
ShouldTurboBuild = bConfigEnabled && Materials > 0
                   && Now - LastDamagedAt <= WindowSeconds
                   && Now >= NextTurboBuildAt
```

Branchement dans le contrôleur (v1.8.0) : sur le premier tir reçu, l'appel à
`CustomBotsTurboBuild(Now, AttackerPawn)` passe **avant** `DefensiveBuilding`
et `Bunker`, sans attendre le tick cérébral de 0,20 s. Il pose un mur face à
l'attaquant (puis une rampe derrière si `CanAddRampFloor` l'autorise) via
`StartBuildingQueue`, plafonne les paliers avec `CanAddRampFloor`
(`maxRampFloors`, 3) et respecte `turboBuildCooldown` (0,35 s). Les ressources
sont décomptées par le contrôleur de base (`BuildPiece`).

Conditions du mur au premier tir (`ShouldBuildDefensiveWall`) :
`turboBuildDefensive` actif, `boxEditEnabled` actif et édition disponible sur
le build (`CustomWallEditAvailable`), matériaux > 0, et rythme de partie
ouvert (`ShouldAllowBuild`). Le mur construit est mémorisé
(`CustomDefensiveWall`) ; tant qu'il tient, aucun second mur n'est lancé.
Quand il est cassé ou détruit, `CustomBotsDefensiveWallTick` (appelé dans
`Tick`) le reconstruit via `ShouldReplaceDefensiveWall` dès que le cooldown
est passé et que les conditions restent réunies.

Le contrôleur de base contient déjà `DefensiveBuilding` (mur ou mur + rampe)
et `Bunker` (boîte 1x1 + plafond + rampe intérieure). Le module fournit le
déclenchement et le suivi du mur ; il ne remplace pas ces fonctions.

**Phases par vivants (v1.9.0)** : plus de chrono ni de `SafeZonePhase`. Les
constructions (`DefensiveBuilding`, `Bunker`, `CustomBotsTurboBuild`), le
remplacement du mur défensif et la boîte de `CustomBotsCriticalRetreat`
passent par `ShouldAllowBuild(AlivePlayers, LightAlive, FullAlive)` :
**aucun build au-dessus de `buildPhaseLightAlive` (50)**, patterns légers
sous 50 vivants, patterns complets sous `buildPhaseFullAlive` (20).
`PlayersLeft()` compte les joueurs et les bots vivants. Le mur au premier tir
reste prioritaire et son remplacement utilise un cooldown ramené à 0,15 s
(`CustomBotsTurboBuild`).

## 6. Prise de boîte, édition et remise à zéro

`ShouldTakeEnemyBox(SelfLocation, EnemyLocation, MaxDistance, bConfigEnabled)` :
vrai si `BoxTake` activé et distance 3D ≤ `boxTakeMaxDistance` (défaut
600 uu, soit 6 m). La cible est l'ennemi qui campe ou édite une boîte.

`BoxEditPoint(EnemyLocation, SelfLocation)` : point de visée
`(Enemy.X, Enemy.Y, Enemy.Z + 45)` — centre du mur entre les deux, à hauteur
de poitrine. Séquence planifiée :

1. prendre le mur ennemi (remplacer la pièce si le mur est à portée) ;
2. éditer une **fenêtre** (3 cases) pour ouvrir la ligne de tir ;
3. éditer un **triangle** pour passer le coin ;
4. si l'édition échoue ou si la pièce est reprise : **reset** (`resetEdits`,
   défaut `true`) remet la pièce dans son état d'origine avant de recommencer.

Paramètres : `combat.boxTakeEnabled` (true), `combat.resetEdits` (true),
`combat.boxTakeMaxDistance` (600.0), `combat.boxEditEnabled` (true),
`combat.boxEditMaxDistance` (4000.0).

Branchement actuel : dans `RangeAttack`, un ennemi encaissé n'est percé par le
chemin de base (tirs sur le mur qui bloque, pioche si le bot est désarmé) que
si `boxTakeEnabled` est vrai et que `ShouldTakeEnemyBox` le place à moins de
`boxTakeMaxDistance` ; sinon il est traité comme un abri ordinaire (le bot se
rapproche de la dernière position vue, puis prend la boîte une fois à portée).
`BoxEditPoint` remplace le point de visée standard pendant la prise. Sans
CustomBots, la règle de base est inchangée.

Édition des murs (`combat.boxEditEnabled`, **active par défaut**) :
quand le cerveau est en `Hunt` avec un focus ennemi à moins de
`boxEditMaxDistance` et qu'un mur plein (classe `PBWA_*_Solid_C`, son propre
mur ou celui de l'ennemi avec `combat.boxEditEnemyWalls`) bloque la ligne de
vue, `CustomBotsWallEditTick` le remplace via
`ABuildingSMActor::ReplaceBuildingActor` (type 1, niveau et miroir
conservés), comme `ServerEditBuildingActor`. La classe d'édition est cherchée
dans `AFortGameStateZone::AllPlayerBuildableClasses` (la liste que vérifie
`CanBePlacedByPlayer`) : d'abord une classe **triangle** (`TriangleC` ou
`Triangle` du même matériau/niveau, si `combat.boxEditTriangle` est vrai et
qu'elle existe), sinon `WindowC`, sinon `WindowSide`. L'équipe et la classe
solide d'origine sont mémorisées (`CustomEditedWallTeam`) : le mur ennemi
reste à l'équipe ennemie après l'édition. Si la classe manque, le slot natif
manque ou l'appel rend nul, l'édition est laissée de côté et journalisée. Le
bot n'a pas `AFortPlayerController` : le dernier argument (`Placer`) est
**nul**. Le réglage est **actif par défaut** depuis la v1.7.0 et l'appel
n'a pas encore été vérifié en boot : en cas de souci, mettre
`boxEditEnabled: false` dans `bots_config.json` pour revenir à l'ancien
comportement. L'édition est ignorée pendant un soin, sous `HideEndTime`
(boîte de soin ou retraite critique) et quand la file de construction est
active. Si `resetEdits` est vrai, la pièce est remise dans sa classe solide
et son équipe d'origine dès que le cerveau ne `Hunt` plus (même appel) ;
`UAthenaNavSystem::AddDirtyArea` est appelé sur la pièce remplacée.

## 7. Combo pompe → PM au corps-à-corps (< 15 m)

`ShouldSwapToSmg(Memory, Distance, ShotgunRange, bHasShotgun, bHasSmg, Now)` :

```text
si Distance > ShotgunRange (1500 uu = 15 m) ou pas de PM -> false
si pas de pompe -> true (PM seule)
si bUsingSmg    -> true
sinon -> LastDamagedAt >= 0 && Now >= NextComboSwapAt
```

Règle : sous 15 m, un coup de pompe, puis bascule sur la mitraillette
pendant que la pompe se réarme (`NextComboSwapAt` = temps de réarmement de la
pompe, à fixer par l'exécuteur). Pendant le combo : strafe latéral par
changements de direction (`StrafeSign` du contrôleur de base) et
accroupissement par à-coups (`Crouch`/`UnCrouch` via les fonctions réfléchies
`ACharacter`, `CustomBotsComboStance`), sans jamais rester immobile.

## 7bis. Saut au corps-à-corps et soin de bouclier après les kills

- **Saut au corps-à-corps et en combat armé** : `ShouldMeleeJump` (≤ 350 uu)
  et `ShouldCombatJump` (≤ 3000 uu), cible visible, cooldown écoulé,
  `combat.meleeJump` actif. `CustomBotsMeleeJump` est appelé dans `Tick`,
  vérifie que le bot est debout, en marche, sans soin/récolte/réanimation/
  véhicule, puis appelle `Character->Jump()` (cooldown 1,0-1,5 s au
  corps-à-corps, 0,85-1,85 s au tir). Log limité : `Battle Royale bots: <bot>
  jumps in combat at <cible> (<dist> uu, melee|ranged)`.
- **Soin de bouclier après certains kills** : `AddKill` pose
  `bCustomShieldAfterKill`; `ShouldShieldAfterKill(Kills, bHasShieldItem,
  Shield, MaxShield)` est vrai après chaque deuxième kill (2, 4, 6…) avec un
  objet de bouclier et un bouclier non plein. `ChooseShieldAfterKill` prend le
  petit bouclier sous 50, sinon la potion sous 100. Dans `Heal`, ce choix est
  prioritaire sauf si un soin de vie (Medkit/Bandage) est dû ; il est effacé
  dès que le soin de bouclier démarre, et le soin reste soumis à
  `IsInCombat` (le combat doit être fini).

## 7ter. Duel à la pioche entre deux bots sans arme (v1.10.0)

`ShouldEngageUnarmedDuel(bSelfArmed, bOtherArmed, Distance, MaxDistance)`
est vrai quand les deux combattants sont sans arme et à `combat.unarmedMeleeRange`
(600 uu) ou moins. `RangeAttack` et `UpdateCurrentTarget` l'utilisent :
- `UpdateCurrentTarget` accepte la cible bot sans arme ; avec CustomBots,
  `WillEngageBot` renvoie de toute façon vrai pour tout bot ennemi ;
- `RangeAttack` ne retourne plus faux pour un bot sans arme dans ce cas et
  laisse le contrôleur de base sortir la pioche et frapper.

Un bot armé, ou une cible armée, garde le comportement précédent (pas de
corps-à-corps à mains nues). Non vérifié en boot.

## 7quater. Combat par classe, dispersion et sons (v1.11.0)

### Bandes de portée

`WeaponRangeBand(Classe)` et `ClampWeaponRangeBand(Classe, Ideal, Idéal ADS, Max)`
bornent les valeurs lues dans `WeaponTypeInformation` :

| Classe | Idéale | Idéale ADS | Max | Garde ses distances |
| --- | --- | --- | --- | --- |
| Pistolet | 800 | 2200 | 4000 | — |
| PM | 1000 | 1800 | 3200 | — |
| Fusil d'assaut | 2500 | 4500 | 8000 | — |
| Fusil à pompe | 700 | 800 | 1400 | — |
| Sniper | 5500 | 6000 | 22000 | 2000 uu (20 m) |
| Lance-roquettes | 2500 | 4500 | 7000 | 600 uu (6 m) |
| Autre | 2500 | 4000 | 7000 | — |

Valeurs en uu (100 uu = 1 m). Le bot au fusil à pompe ferme la distance
jusqu'à 7-8 m et ne tire pas au-delà de 14 m ; le sniper vise 55-60 m, tire
jusqu'à 220 m et recule s'il se retrouve sous 20 m avec la cible en vue ; le
lance-roquettes recule sous 6 m.

### Dispersion

`FallbackSpreadHalfAngle(Classe, ADS, immobile, en l'air)` fournit un demi-angle
en degrés quand la ligne de statistiques n'a pas de spread exploitable ou que
le spread calculé est nul : pistolet 1,2/0,5, PM 1,8/0,9, fusil d'assaut
1,3/0,55, pompe 4,5/3,2, sniper 0,35/0,08, lance-roquettes 0,9/0,45, autre
1,6/0,8 (tir à la hanche / ADS). Multiplicateurs : immobile × 0,65, en l'air
× 1,6 ; borné par `ClampSpreadHalfAngle` entre 0,02° et 12°. La dispersion du
jeu reste prioritaire quand elle existe ; un spread nul bascule sur ce repli
(plus de laser parfait, pas de tir au hasard).

### Cible mobile ou en saut

`TargetMotionAimError(Classe, VitesseLatérale, VitesseZ, bEnAir, Distance, ADS)`
renvoie une erreur latérale et verticale en unités monde à la cible :
`|vitesse latérale| × 0,11 + 60 si en l'air`, `|vitesse Z| × 0,08 + 80 si en
l'air`, pondérées par la classe (sniper 0,6, pompe 0,8, fusil 0,9, PM 1,1,
lance-roquettes 1,2), la distance (0,7 à 1,3) et l'ADS (× 0,75), plafonnées à
260 uu latéral et 200 uu vertical. Cible immobile au sol : erreur nulle.
`RangeAttack` ajoute cette erreur à `AimError` avec un signe alterné par bot
et par temps, pour que les tirs ratent quand la cible bouge ou saute.

### Sons, impacts et flash de bouche

- Les tirs passent par `PlayWeaponFireCue` (`GameplayCue.Weapons.Activation`)
  et les impacts par `PlayWeaponImpactCue` (`GameplayCue.Impact.Physical` ou
  le cue `ImpactCues` de l'aptitude). Si `WeaponFireAbilityOf` est nul, le cue
  par défaut part quand même (avec un log court) au lieu d'un retour
  silencieux.
- La voie principale reste `PlayBatchedDamageCues`
  (`NetMulticast_Athena_BatchedDamageCues`), qui envoie tir et impact en un
  seul multicast comme le serveur le fait pour un joueur.
- **Flash de bouche** : il est déjà géré par le jeu, pas par du code Core
  séparé. Le cue de tir arrive au pawn, est transmis à son `CurrentWeapon`,
  puis `AFortWeapon::GameplayCue_Weapons_Activation` joue le son et le flash
  de bouche (et `GameplayCue_Impact` le traceur et l'impact). Le repli sur le
  cue par défaut évite le silence quand l'aptitude manque. Tout cela reste à
  confirmer en boot.

## 8. Interdiction des escaliers infinis

`CanAddRampFloor(Memory, MaxFloors)` : `Memory.RampFloors < clamp(maxRampFloors, 1, 3)`
(défaut 3). `RampFloors` compte les paliers de rampe consécutifs vers le
ciel ; il est remis à 0 dès que le bot marche sur un sol horizontal ou
redescend. Une rampe au-delà du plafond (3 étages) est refusée : le bot
s'arrête, se pose, ou contourne au sol. But : pas de tour d'escalier
infinie ni de bot perché hors de portée.

## 9. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `combat.visionConeDegrees` | 100.0 | ouverture du cône de vision (10-360) |
| `combat.visionRange` | 12000.0 | portée de vision (uu) |
| `combat.targetMemorySeconds` | 5.0 | durée de mémoire d'une cible |
| `combat.hearingRadius` | 8000.0 | rayon d'écoute du bruit tiers (uu) |
| `combat.shotReactionRadius` | 2500.0 | rayon de réaction aux tirs (uu, 25 m ; borné à `hearingRadius`) : un bot sans cible active va vers la source |
| `combat.reactionDelaySeconds` | 0.50 | plafond du délai avant le premier tir (s, borné 0,1-1,5) : réaction humaine ; l'elite garde son délai plus court |
| `combat.meleeJump` | true | saut en combat contre une cible visible : corps-à-corps ≤ 350 uu, tir ≤ 3000 uu (30 m) |
| `combat.unarmedMeleeRange` | 600.0 | portée (uu) sous laquelle deux bots sans arme se battent à la pioche |
| `combat.turboBuildDefensive` | true | active le Turbo-Build défensif |
| `combat.turboBuildWindow` | 1.5 | fenêtre après un dégât (s) |
| `combat.turboBuildCooldown` | 0.35 | délai minimal entre rafales (s) |
| `combat.maxRampFloors` | 3 | plafond de paliers de rampe (1-3) |
| `combat.shotgunRange` | 1500.0 | portée du corps-à-corps (uu) |
| `combat.comboCrouch` | true | accroupissement par à-coups pendant le combo pompe → PM |
| `combat.boxTakeEnabled` | true | active la prise de boîte |
| `combat.resetEdits` | true | reset des éditions (mur du bot remis plein) |
| `combat.boxTakeMaxDistance` | 600.0 | distance max de prise de boîte (uu) |
| `combat.boxEditEnabled` | true | active l'édition des murs (active par défaut ; `false` la désactive) |
| `combat.boxEditMaxDistance` | 4000.0 | distance max de l'ennemi pour éditer le mur (uu) |
| `combat.boxEditEnemyWalls` | true | édite aussi le mur plein de l'équipe ennemie (équipe conservée) |
| `combat.boxEditTriangle` | true | essaie une classe triangle avant la fenêtre |
| `combat.buildPhaseLightAlive` | 50 | seuil de vivants (joueurs + bots) sous lequel les patterns légers commencent |
| `combat.buildPhaseFullAlive` | 20 | seuil de vivants sous lequel les patterns complets sont ouverts |
| `combat.buildSeed` | 0 | graine de match mélangée à chaque bot (l'octet bas reste l'emplacement) |
| `combat.buildFightTurtleHealth` | 25.0 | seuil de vie très basse pour la boîte rare |
| `combat.buildFightBoxChance` | 0.12 | probabilité de boîte sous le seuil de vie |
| `combat.bossHuntingEnabled` | true | active la chasse aux boss et sbires MANG (12.00+) |
| `combat.bossHuntRange` | 35000.0 | portée de chasse d'un garde (uu, 350 m ; bornée 2000-100000) |
| `combat.bossMaxHunters` | 4 | nombre max de bots qui poursuivent le même garde (1-12) |

## 10. Vérification

Tests unitaires de logique (à faire sur Windows ou par un harness) :

- cone 100° : cible à +49° → vrai, +51° → faux, derrière → faux ;
- `HasStrictLineOfSight` : mur entre les deux → faux ; rien → vrai ;
- `HasLiveMemory` à `LastSeenAt + 5.0` → vrai, `+ 5.1` → faux ;
- `NoteAudioNoise` à 79,9 m → vrai, 80,1 m → faux ;
- `ShouldTurboBuild` : dégât il y a 1 s, matériaux 10, cooldown écoulé → vrai ;
  aucun dégât → faux ; 0 matériau → faux ;
- `CanAddRampFloor` : 2 paliers, max 3 → vrai ; 3 → faux ;
- `ShouldTakeEnemyBox` : 5,9 m → vrai, 6,1 m → faux ;
- `CustomBotsComboStance` : alterne `Crouch`/`UnCrouch` toutes les 0,35 s
  pendant le combo et remet debout dès que la cible sort de `shotgunRange`
  (non vérifié en boot) ;
- `NoteGunfireNoise` / `HasRecentGunfire` / `ShouldReactToGunfire` : source
  mémorisée à 1000 uu, ignorée à 2501 uu, réaction seulement sans cible
  active, source morte ignorée, tir hors `hearingRadius` refusé ;
- `ShouldBuildDefensiveWall` / `ShouldReplaceDefensiveWall` : mur possible
  sous 50 vivants et sous 20 vivants, jamais au-dessus de 50, refusé sans
  matériaux, sans édition ou sans config ; remplacement seulement si le mur
  est cassé, hors cooldown et dans la bonne phase ;
- `ShouldMeleeJump` : ≤ 350 uu visible → vrai, 351 uu ou sans vue → faux,
  respect du cooldown et de `meleeJump` ;
- `ShouldCombatJump` : ≤ 3000 uu visible → vrai, 3001 uu ou sans vue → faux,
  respect du cooldown et de `meleeJump` (combat en saut) ;
- `FirstShotDelay` : 1,09 s ou 1,20 s plafonné à 0,50 s, sniper 4,00 s
  plafonné à 0,50 s, elite 0,30 s conservé, 1,09 s inchangé sans CustomBots,
  borne basse 0,05 s et délai négatif ramené à 0 ;
- `CombatReactionDelay` : somme vue + arme plafonnée à 0,50 s (0,30 + 1,09 →
  0,50), total conservé sous le plafond (0,10 + 0,20 → 0,30), somme brute
  1,39 s sans CustomBots, valeurs négatives ramenées à 0 ;
- `ShouldShieldAfterKill` / `ChooseShieldAfterKill` : soin après 2e/4e kill
  seulement, petit bouclier sous 50 puis potion sous 100 ;
- `FMatchSummary` : comptage des états (None/invalide ignorés), format
  `LOOT 1, HUNT 2`, moyenne du temps cerveau et reports.

Critères en match :

- [ ] Aucun bot ne tire à travers un mur (vérifier les impacts et le journal
      des dégâts).
- [ ] Un bot touché en terrain découvert pose au moins un mur dans la seconde.
- [ ] Un bot poursuit 5 s une cible disparue derrière un mur, puis abandonne.
- [ ] Aucun escalier de plus de 3 paliers.

## 11. Statut d'implémentation

Fourni et branché : cône, `LineTrace` strict sur les ennemis éligibles,
mémoire de cible 5 s, mémoire de dégâts (ancrage 3), bruit dans le rayon 80 m,
déclencheur Turbo-Build (`CustomBotsTurboBuild` pose mur + rampe via la file
`StartBuildingQueue` existante, plafond `maxRampFloors` par salve via
`CanAddRampFloor`), focus Hunt vers la dernière position connue, combo
pompe → PM sous `shotgunRange` dans `ManageWeapon` (`ShouldSwapToSmg`, retour
à la pompe dès qu'elle est prête). Pendant ce combo, `CustomBotsComboStance`
(appelé à chaque `Tick`) alterne `Crouch`/`UnCrouch` toutes les 0,35 s via
les fonctions réfléchies d'`ACharacter` (`combat.comboCrouch`, vrai par
defaut) et remet le bot debout dès que le combo s'arrête (soin, véhicule,
chute, DBNO, étourdissement, tempête, construction) ; sans effet si le build
n'expose pas ces fonctions. Non vérifié en boot. Si la cible sort de
`shotgunRange`, ou quand le bot ne tient plus la PM, `bCustomComboUsingSmg`
est remis à faux : au retour au corps-à-corps, la pompe reprend en premier.
Prise de boîte : `boxTakeEnabled`/`ShouldTakeEnemyBox` (`boxTakeMaxDistance`)
gatent la percée de `RangeAttack` et `BoxEditPoint` sert de point de visée ;
la pièce ennemie est cassée par les tirs de base (ou la pioche si désarmé).
Édition de mur : `CustomBotsWallEditTick` (appelé dans `Tick`) édite le mur
plein (propre ou ennemi) face à un ennemi connu en triangle ou fenêtre quand
`boxEditEnabled` est vrai (défaut), puis le remet plein (`resetEdits`) quand
le combat est fini ; tri du Loot et des caisses par distance au focus du
cerveau.

Combat par classe (v1.11.0) : `CustomWeaponClassOf` mappe les types du
contrôleur vers `CustomBots::EWeaponClass` ; `ReadWeaponAttackRanges` borne les
bandes, `ApplyWeaponSpread` utilise `FallbackSpreadHalfAngle` si le spread est
absent ou nul, `RangeAttack` ajoute `TargetMotionAimError` et applique
`KeepAwayDistance` (sniper sous 20 m, lance-roquettes sous 6 m). Voir section
7quater.

Duel sans arme (v1.10.0) : `ShouldEngageUnarmedDuel` est branché dans
`RangeAttack` et `UpdateCurrentTarget` avec `combat.unarmedMeleeRange`
(600 uu) ; deux bots sans arme à portée se battent à la pioche, un bot armé
ou une cible armée garde le comportement précédent.

Tirs et bruit (v1.8.0) : les tirs des joueurs, bots natifs et sbires sont
captés dès le tir par les délégués `OnWeaponEquippedDelegate`
(`AFortPawn`) et `OnLocalAmmoChanged` (`AFortWeapon`) via des natifs
`UClass::AddNativeFunction`, plus un balayage `AmmoCount` de secours dans
`OnManagerTick` ; les tirs des bots Core passent toujours par
`CustomBots::OnBotFired` (`FireShot`). Les pas et autres bruits proches sont
lus par réflexion dans `UAISense_Hearing::NoiseEvents` (hash anti-doublon,
rayon `hearingRadius`). Les constructions des joueurs (`OnNoise` dans
`FortPlayerControllerBuilding.cpp`) et des bots (`BuildPiece`) sont entendues
à 10 m. Un tir entendu à moins de `shotReactionRadius` (2500 uu) fait réagir un
bot sans cible active : `ShouldReactToGunfire`, log court source/distance/état
visé, focus vers la source et ciblage par `UpdateCurrentTarget` via
`SetCustomBotsDirective`. Le mur défensif du premier tir est suivi et
remplacé (`CustomBotsDefensiveWallTick`), le saut au corps-à-corps et le soin
de bouclier après les kills sont branchés (sections 4.4 et 7bis).
`RampFloors` : le compteur de paliers du contrôleur (`CustomRampFloors`) est
reporté au runtime à chaque pensée via `GetCustomRampFloors()`.

L'édition des murs est branchée dans `CustomBotsWallEditTick` pour le mur du
bot comme pour celui de l'ennemi (`boxEditEnemyWalls`), avec la classe
triangle en priorité (`boxEditTriangle`) puis fenêtre ; elle est active par
defaut (`boxEditEnabled: true`) depuis la v1.7.0, mais l'appel natif
`ReplaceBuildingActor` avec `Placer` nul n'a pas encore été vérifié en boot :
mettre `boxEditEnabled: false` pour la désactiver. `BoxEditPoint` reste le
helper de point de visée de la prise de boîte. La compilation et les tests
portables sont faits par la CI ; aucun boot en match n'a été réalisé ici.

## 6. Build fight (bibliothèque de patterns et boucle de combat, v3.0.0-beta.2)

Module `CustomBotsBuildFight.h/.cpp` et exécuteur `CustomBotsBuildFightTick`
dans le contrôleur de base, détaillés dans
[`06_BUILD_FIGHT.md`](06_BUILD_FIGHT.md). En résumé : la bibliothèque contient
28 patterns (murs, double mur-rampe, rampes, plafond, plancher, cônes, boîte,
tour, rush, ralentissement, éditions, repose et réparation, plus les six
constructions étendues et les quatre contre-constructions de la v2.12.0) et
15 540 combinaisons communes/rares/épiques. Chaque bot tire de la graine de
manche et de son index un sous-ensemble ordonné qui garde toujours une boîte,
un rush, un cône et les actions d'édition/réparation. `ChooseBuildPattern`
analyse santé, bouclier, distance, hauteur, pente, intérieur/toit,
arme tenue, matériaux et pièce bloquante, puis choisit un pattern du style.
Le bois reste prioritaire ; pierre et métal prennent le relais quand le bois
manque ou que l'ennemi est loin ou lourdement armé, avec changement de
matériau sous 30 pièces.

**Boucle de combat (v2.10.0)** : `ChooseBuildFightMode` et
`ChooseBuildFightLoop` décident à chaque tick des **7 modes** (`None`,
`Rush`, `Defense`, `Height`, `Edit`, `Repair`, `Fallback`) selon la distance,
les PV (40 PV ou moins), le bouclier (sans bouclier, même à 100 PV), les
matériaux payables, l'arme tenue, le temps depuis le dernier tir, le temps
depuis les dégâts du même ennemi, le toit ou l'intérieur, le niveau de
hauteur et le style du bot. Chaque style reçoit un rôle (`BuildStyleRole` :
`Box`, `Rush`, `ConeEdit`) : le style boîte défend et tire depuis sa boîte,
le style rush monte à la hauteur puis finit à la pompe, le style cône et
édition joue le contact (mode `Rush` à 700 uu ou moins, cône et tir au
contact). L'espacement des tirs (`ShotSpacing` : pompe 0,12 s, fusil 0,20 s,
sniper 0,24 s, autre 0,16 s) garde la gâchette sans retarder la
construction ; la cadence de strafe reste sous 0,4 s (pompe 0,24 à 0,28 s,
fusil 0,32 s, sniper 0,38 s, autre 0,30 s) et tous les autres délais aussi
(décision 0,05 à 0,12 s, pattern 0,10 à 0,28 s, déplacement 0,05 à 0,30 s,
action 0,10 à 0,28 s, délai de repose 0,10 s, garde-fou 0,35 s).

Une construction ne coupe jamais le tir : la file du build fight
(`bCustomBuildFightQueue`) n'est pas bloquante, `Tick` continue vers
`RangeAttack`, et `TickBuildingQueue` laisse le bot strafer, sauter et
pousser pendant que la pièce monte. Une pièce occupée, refusée ou une file
sans progrès depuis plus de 0,3 s vide la file et passe au pattern suivant
du style (`NextBuildStyleSlot`, `CustomBotsBuildFightNextPattern`) ; chaque
pièce est bornée au plafond de hauteur (`CanPlaceAtBuildLevel`) et jamais
posée dans le vide, dans un allié ou au-delà de la limite. Le tir exige
toujours une ligne de vue, une arme utilisable et aucun allié sur la ligne ;
au contact, un cône sur l'ennemi ou sur soi part avant la première salve, et
la réaction de tir d'une cible du build fight est conservée 2,5 s pour
repartir dès que la ligne revient. Sous le feu, le bot pose un mur, une
rampe ou une boîte, saute, strafe, répare une pièce fissurée et remplace une
pièce détruite. À 40 PV ou sans bouclier avec un soin utile et du bois, il se
met en boîte, se soigne sous couvert puis revient au combat ; sans bois, la
fuite est bornée à 2 s. Au fusil ou au sniper il prend la hauteur avec une
rampe (plafonnée à 3 niveaux), se replace, garde la hauteur (cône au-dessus,
mur de bord, contre-rampe) et ne redescend que sous pression réelle ou
manque de matériaux ; en intérieur ou sous un toit, il n'utilise que murs,
plafond et cônes. Il ouvre une fenêtre dans son mur (`CustomBotsWallEditTick`)
ou son cône (`EditOwnCone`), tire au plus un coup dans cette fenêtre courte
(0,45 s avant repose) puis repose la pièce, et édite un mur, une rampe ou un
cône adverse qui rush. En fin d'échange (ennemi mort, fui, hors de portée,
tiers à 12 m ou moins, vie basse sans soin ou matériaux épuisés), la file est
vidée, les actions de build fight s'arrêtent et le bot reprend son action
existante (récolte, soin, butin, rotation ou objectif). Les éditions, la
repose immédiate, l'édition d'un cône ou d'une rampe adverse et la réparation
d'une pièce endommagée passent par les accesseurs natifs existants, sous
`WITH_SERVER_CODE`, sans nouvelle API versionnée. Les logs de debug par
pattern restent absents.

**Techniques avancées (v2.9.0)** : les mêmes 7 modes et la même file de poses,
avec les 18 patterns et 10 000 combinaisons de l'époque, portent six techniques :
**tunnel** du style rush en défense sous le feu (murs latéraux droit et
gauche, toit, mur et rampe avant, puis poussée et saut) ; **box fight**
avec boîte complète (4 murs + toit cône ou toit plat, sol existant, ni rampe
ni plancher), fenêtre éditée puis reposée pour tirer et sortie propre par
édition du mur avant et poussée ; **retake hauteur** sur un ennemi au-dessus
(mode `Height`, rampe et mur, cône sous les pieds, cône de protection
audessus de la tête si le plafond de 3 niveaux le permet, escalade à 0,10 s
au fusil et 0,14 s à la pompe) ; **cônes de protection** au-dessus de la tête
quand l'ennemi est plus haut ou que les tirs viennent du haut, gâchette
retenue jusqu'à la pose puis tir dès que la ligne est libre ; **murs
latéraux** sur le côté exposé au rechargement, au soin en boîte et lors
d'un déplacement à découvert ; **matériau tactique** selon la pression
(`FastExchange` : bois prioritaire ; `Sustained` : bois puis brique ou métal
selon la distance et l'arme ennemie ; `Heavy` : gros dégâts ou pièce à
60 PV ou moins → métal puis brique puis seul bois payable), toujours dans les
quantités réellement disponibles. Les nouveaux champs de décision
(`bTunnel`, `bRetakeHeight`, `bOverheadCone`, `bSideWall`, `bBoxExit`,
`MaterialKind`) restent purs et testés par le test portable unique.

**Décisions de combat par style (v2.10.0, variation par bot v2.11.0)** : le
profil pur `FBuildStyleCombatProfile` (`BuildStyleCombatProfile(Role, Seed)`)
dérive du rôle existant et de la graine déjà portée par le style, sans
nouveau style ni donnée en double ; deux bots du même rôle reçoivent une
variation stable et reproductible, bornée au rôle : `Box` portée 0,82–0,88,
3–4 pièces avant le premier tir, défense 0,66–0,74, soin 0,56–0,64 (seuil
précoce 49,3–50,7 PV) ; `ConeEdit` portée 0,97–1,03, 2–3 pièces, défense
0,46–0,54, soin 0,36–0,44 (46,0–47,3 PV) ; `Rush` portée 1,12–1,18,
1–2 pièces, défense 0,26–0,34, soin 0,21–0,29 (43,5–44,8 PV) ; tous se
soignent à 40 PV ou sans bouclier. Dans un échange en construction : **ligne
de vue** — un ennemi abrité ou une pièce ennemie fraîche déclenche
`bSeekAngle` (tunnel rush, rampe/mur/tour boîte, rampe/mur/cône
cône-édition, ou édition de la pièce bloquante) ; **fenêtre d'attaque** —
`bAttackWindow` ouvre un tir unique dès que la ligne et la cadence le
permettent, repose après le tir ou à 0,45 s, et `bShoot` exclut toute pièce
bloquante ; **poursuite** — `bPursue` suit un ennemi qui fuit (échantillon
0,35 s, +80 uu) ou qui monte avec rampe, cône, tunnel ou niveau, mur latéral
et poussée, en sortant d'une boîte fermée par `bBoxExit` ; **hauteur** —
`bHoldHeight` garde le dessus avec cône, mur de bord et contre-rampe,
`bDescend` seulement sous pression réelle ou stock sous 30 ; **sortie** —
`bDisengage` et `ExitReason` (`NoMaterials`, `LowHealth`, `OutOfReach`,
`ThirdParty`) vident la file et rendent la main au cerveau. Robustesse :
aucun drapeau de construction sans matériau, aucune pièce sur un coéquipier
ou tout autre joueur/bot (`IsPiecePlaceClear`), file bornée à 8 descripteurs.

**Construction coordonnée en équipe (v2.11.0)** : la décision pure
`ChooseTeamBuildSupport(Situation, Seed)` rend un `ETeamBuildSupport`
(`None`, `CoverDowned`, `CoverHealing`, `ProtectMate`, `BreakEnemyPiece`,
`HighGroundSpread`) et un `FTeamBuildDecision` ; le contrôleur
(`CustomBotsTeamBuildTick`) réutilise la file de poses existante
(`StartBuildingQueue`) pour poser murs, cônes ou boîte autour de l'équipier
(ou sur sa propre case en hauteur) : équipier à terre ou qui se soigne →
boîte sous menace proche, mur côté menace si la ligne reste libre, sinon
cône sans bloquer la ligne ni le déplacement ; équipier en combat de
construction à portée → mur côté menace ou cône si le mur couperait la
ligne de tir de l'équipier ou du bot ; pièce ennemie qui gêne l'équipier ou
le tir → `BreakEnemyPiece` (pièce de l'équipier prioritaire) cassée par la
boucle de coups de pioche existante (`CustomBotsTeamBreakTick`, sans
nouvelle arme ni nouvelle API) ; deux bots de même équipe en hauteur dans la
même cellule ou à 320 uu ou moins → bords opposés (`HighGroundSpread`),
mur de bord du côté libre et cône attribué par graine sans se marcher
dessus. Compteur `CustomTeamProtections` incrémenté à chaque file de
protection acceptée. Preuves portables v2.11.0 : 18 patterns, 10 000
combinaisons, 7 modes et 3 rôles inchangés ; profils distincts dans le test
100 bots : boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000 protections
d'équipier (30 000 protect-mate, 30 000 cover-downed, 30 000 cover-healing,
30 000 high-ground-spread) et 60 000 casses de pièce ennemie ; test portable
final : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen
0,0001 ms/bot, tick moyen 0,0129 ms, p99 0,0180 ms, max 0,0651 ms, budget
15 ms, 0 report ; décisions de style inchangées (boîte 44,0 % de défenses et
16,6 % de soins, cône/édition 24,2 % et 14,3 %, rush 24,1 % et 13,9 %).

**Bibliothèque étendue et contre-constructions (v2.12.0)** : la bibliothèque
passe à **28 patterns** et **15 540 combinaisons** (28 types × 555
variantes). Six constructions étendues : **double rampe** parallèle ou en
éventail, **rampe et mur latéral** au rush à découvert, **cône-saut** (cône
puis rampe), **coin de boîte** (deux murs perpendiculaires puis toit),
**couverture de sortie** (mur devant puis mur latéral avec poussée ; en
boîte fermée, l'action de sortie reste l'ouverture `EditWallWindow` puis la
poussée) et
**surcroît de hauteur** (cône au-dessus d'une rampe déjà posée quand
l'adversaire gagne du terrain). Quatre contre-constructions choisies sur la
pièce adverse réelle déjà détectée : **anti-boîte** (`AntiBox`, casse du mur
ou du toit à la pioche par `BreakEnemyPiece` puis angle ou cône), **anti-tunnel**
(murs et rampe qui coupent le tunnel), **contre-rampe** (cône puis rampe
au-dessus pour reprendre la hauteur) et **anti-cône** (`AntiCone`, édition
ou casse du cône avant le tir via `EditEnemyCone`). La sélection reste dans
`ChooseBuildPattern`, `ChooseBuildFightMode` et `ChooseBuildFightLoop`, avec
les drapeaux existants (`bEnemyWallBlocks`, `bEnemyRampBlocks`,
`bEnemyConeBlocks`, `bEnemyRushing`, `bEnemyAbove`, `HeightDelta`,
`bSeekAngle`, `bPursue`, `bHoldHeight`), le rôle et la graine : chaque style
garde 8 patterns obligatoires et tire 6 à 8 patterns parmi 20 optionnels (14 à
16 patterns par bot), donc les bots ne jouent pas tous les mêmes nouveaux
patterns. Preuves portables v2.12.0 : 28 patterns, 15 540 combinaisons ;
places de patterns dans les styles du test 100 bots : boîte 359 (59
constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52),
rush 588 (81, 55) ; 3 300 décisions de contre-construction sur 56 452
décisions engagées (5,84 %), 3 839 décisions de constructions étendues,
13 177 sélections de contre-construction et 617 sélections de construction
étendue dans la boucle ; 100 bots, 1 800 ticks, 180 000 mises à jour
cerveau, cerveau moyen 0,0003 ms/bot, tick moyen 0,0314 ms, p99 0,0667 ms,
max 0,0992 ms, budget 15 ms, 0 report ; profils distincts 24/24 boîte,
37/37 cône-édition, 39/39 rush ; 120 000 protections d'équipier et 60 000
casses de pièce ennemie.

## 12. Chasse aux boss et sbires MANG (v1.4.0)

En 12.00, les sbires et boss MANG sont des player bots (`AFortPlayerPawnAthena`
sous `AFortAthenaAIBotController`), pas des `AFortAIPawn` : ils n'apparaissaient
ni dans `GetEnemyPawns()` ni dans `GetMonsterPawns()`. Le manager les collecte
dans `FCoreAthenaBotManager::BossPawns` (`GetBossPawns()`) toutes les 0,5 s :
pawns vivants, hors joueurs (`AFortPlayerControllerAthena`) et hors bots Core,
dont `bShouldPawnDeathDisplayOnKillFeed` ou `bShouldPawnAwardPoints` est faux,
ou dont le nom de pawn/classe contient `MANG`, `Hench` ou `Boss`.

- **Combat** : `UpdateCurrentTarget` ajoute ces gardes aux candidats sans
  filtre d'équipe ; un garde qui blesse le bot est aussi retrouvé comme
  attaquant. Un bot sans arme légendaire/mythique (`HasLegendaryOrBetterWeapon`,
  rareté ≥ 4) les trie 15 % plus près. Le snapshot du runtime les inclut aussi
  dans la vision (`Hunt`).
- **Chasse proactive** : dans `Tick`, un bot avec au moins deux armes à
  munitions, sans coéquipier joueur et sans arme légendaire/mythique appelle
  `Investigate(Now, true)`. Il retient le garde le plus proche dans
  `bossHuntRange`, dans la zone sûre, avec au plus `bossMaxHunters` bots par
  garde (`CountHuntersOf`). `bossHuntingEnabled: false` coupe cette chasse
  (le garde reste attaqué s'il est vu ou s'il tire).
- **Armes de boss** : `RefreshLoot` capture déjà les pickups d'armes avec
  munitions ; `IsBetterWeapon` accepte un légendaire/mythique sur la seule
  rareté, et `WeaponSlotFor` remplace l'arme la plus faible de l'inventaire
  plein par une arme de rareté ≥ 4, même d'un autre type. `HasLiveMemory`
  invalide une cible morte : le bot cesse de la poursuivre et `Loot` ramasse
  l'arme tombée.
- **Chute des armes** : elle reste assurée par le `DropItemsOnDeath` natif
  d'`AFortAthenaAIBotController`, déjà redirigé par Evx pour les pawns de bots
  natifs (12.00). Quand un garde meurt (liste `BossPawns` modifiée),
  `NextLootRefresh` est remis à zéro : la liste de loot est reconstruite au
  tick suivant au lieu d'attendre 3 s, et le bot voit vite l'arme tombée.

Vérification locale : `CustomBotsCombat.cpp` compilé avec g++ (`ShouldAllowBuild`,
`ShouldStartBuildFight`, `HasLiveMemory` vivante/morte) ; JSON de config valide.
La détection réelle des gardes, leur mort et le ramassage des armes sont à
confirmer en boot 12.00.

## Passe 3 (v2.3.0) — combat de fin de partie et priorité tempête

- **Priorité tempête** : pendant une rotation, `ShouldFightDuringRotation`
  n'autorise qu'un ennemi visible au contact (`stormContactDistance`), hors
  tempête, sans retard de zone et avec PV + bouclier du bot >= ceux de
  l'ennemi ; sinon le bot court. `RangeAttack` abandonne une cible entrée
  dans la tempête tant que le bot est en sécurité et interdit le rush pompe
  quand le bot ou la cible est dans la tempête.
- **Défense de fin de partie** : `ShouldBuildEndgameDefense` (tarp existant
  trois murs + toit, ou ennemi visible à moins de `buildFightTriggerDistance`
  dans un cercle de fin de partie) déclenche `CustomBotsEndgameTarp`, hors
  rotation et avec matériaux ; la boîte de retraite critique et les rampes/
  murs du build fight restent inchangés. En fin de partie, `CustomBotsCriticalRetreat`
  relève ses seuils à 60 PV et 30 bouclier pour soigner avant le duel
  suivant ; le bot ne construit jamais dans la même case qu'un coéquipier.
- **Vérification** : logique pure couverte par `TestPass3EndgameVehicles` dans
  le test portable ; compilation MSVC via CI et comportement en jeu non
  vérifiés ici.

## Passe 4 (v2.4.0) — explosifs à zone dégagée

- `ShouldUseExplosive` et le contrôle de zone dans `RangeAttack` : un tir
  `Launcher` part seulement avec cible visible, distance 6 m à portée max de
  la classe (`WeaponRangeBand(Launcher).Max`, 70 m par défaut) et aucun
  coéquipier (joueur ou bot) à moins de 5 m du point d'impact ; le contrôle
  existant de ligne de tir, de recul sous 6 m et de mur proche reste actif.
- `ShouldUseFrontalPower(bHasPower, bEnemyVisible, EnemyDistance, MaxRange,
  FacingDot)` est la décision pure de pouvoir frontal (dot >= 0,5) ; aucun
  pouvoir Marvel n'étant exposé dans le SDK, elle reste testée sans être
  branchée.
