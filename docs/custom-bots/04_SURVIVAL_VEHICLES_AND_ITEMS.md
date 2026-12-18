# 04 — Survie, véhicules et objets utilitaires

> [!WARNING]
> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Code : `CustomBotsSurvival.h/.cpp`. Paramètres : section `survival` de
`bots_config.json` (et `combat`/`navigation` pour les seuils liés).

## 1. Retraite critique et soins à couvert

### 1.1 Ordre de priorité des soins

`ChooseHealItem(Health, Shield, Bandages, Medkits, SmallShields, ShieldPotions,
ChugJugs, BandageThreshold, MedkitThreshold, ShieldThreshold)` :

| Ordre | Condition | Objet |
| --- | --- | --- |
| 1 | `Health < healMedkitThreshold` et possède un Medkit | `Medkit` |
| 2 | `Health < healBandageThreshold` et possède un Bandage | `Bandage` |
| 3 | `Shield < shieldPotionThreshold` et possède un Small Shield | `SmallShield` |
| 4 | `Shield < shieldPotionThreshold` et possède un Shield Potion | `ShieldPotion` |
| 5 | santé **et** bouclier sous les seuils et possède un Chug Jug | `ChugJug` |
| — | sinon | `None` |

Défauts : `healBandageThreshold = 50`, `healMedkitThreshold = 35`,
`shieldPotionThreshold = 40`. Un Medkit passe avant le Bandage car il rend
100 PV contre 15. Le Small Shield passe avant la Shield Potion (25 BV en 2 s
contre 50 BV en 5 s) quand le bouclier manque.

### 1.2 À couvert

- La décision de soin n'est prise que hors combat immédiat : aucun dégât dans
  les 2 s, aucun ennemi visible dans le cône, ou dans une boîte (`Bunker`,
  contrôleur de base).
- Le contrôleur de base annule le soin dès qu'un ennemi est en combat
  (`CancelHeal`), et pose une boîte pour se soigner (`Bunker(Now, nullptr, false)`).
- Retraite critique (v1.10.0) : à `criticalRetreatHealth` (40 PV) ou moins,
  ou avec un bouclier à `criticalRetreatShield` (0) ou moins, avec un soin de
  santé ou de bouclier utile en stock et une menace (cible en vue ou attaquant
  subi depuis moins de 8 s), `CustomBotsCriticalRetreat` (appelé dans `Tick`)
  fait sortir le bot du combat avant de soigner : boîte déterministe (quatre
  murs et un toit via `StartBuildingQueue`, sans tirage aléatoire) s'il a des
  matériaux, sinon fuite à 900 uu opposée à la menace pour casser la ligne de
  vue. `HideEndTime` le garde à couvert, `Heal` démarre dès qu'il n'est plus
  en combat, puis le combat reprend au-dessus du seuil. `survival.criticalRetreat`
  (défaut vrai) désactive ce comportement. En Tempête, l'état `Storm` reste
  prioritaire. Non vérifié en boot.
- Temps d'usage : `HealUseTimeFor` donne le repli quand l'aptitude du build
  n'expose pas `TriggerDuration` (mini-bouclier 2 s, bandage 4 s, potion de
  bouclier 5 s, medkit 10 s, Chug Jug 15 s). Le soin reste annulé en combat
  (`CancelHeal`) et n'est jamais lancé en plein duel découvert.

## 2. Rotation de Tempête

`ShouldRotateToStorm(Location, SafeCenter, SafeRadius, bInStorm, SecondsToShrink, ReserveSeconds)` :

```text
si bInStorm -> true
(Dx, Dy) = Location - SafeCenter (2D)
bOutside = Dx² + Dy² > SafeRadius²
true <=> bOutside && 0 <= SecondsToShrink <= ReserveSeconds
```

- `bInStorm` est calculé par le snapshot : distance 2D au centre du cercle
  **courant** (`GetCurrentSafeZone`) supérieure au rayon courant.
- `bOutsideNextZone` : distance 2D au centre du **prochain** cercle
  (`GetSafeZone`) supérieure au rayon du prochain cercle.
- `SecondsToShrink` : `FCoreAthenaBotManager::GetSafeZoneFinishShrinkTime() - Now`.
- `ReserveSeconds` est la marge de trajet (fixée par l'exécuteur selon la
  distance, au moins 15 s dans le snapshot `bStormUrgent`).
- Le snapshot buffer `safeZoneEdgeBuffer` (500 uu) sert à viser l'intérieur du
  cercle et non son bord exact.

Une fois le bot dans le prochain cercle, l'état `Storm` s'arrête : il peut de
nouveau looter, se regrouper ou se battre.

Priorité de course (v1.10.0) : `ShouldFightInStorm(bNeedsRotation,
bEnemyVisible, EnemyDistance, ContactDistance)` ne renvoie vrai que si un
ennemi est **visible** et à `stormContactDistance` (600 uu, 6 m) ou moins.
Dans la tempête ou avec la zone loin, le bot court vers la zone sûre au lieu
de se battre, sauf contact déjà engagé ; le véhicule de rotation reste
utilisé pour les longs trajets. Un log court throttlé (5 s par bot) est
écrit quand il court : `Battle Royale bots: <Nom> runs to the safe zone
(X m to the circle)`.

## 3. Endgame Tarp (tunnel bas de fin de partie)

`ShouldBuildEndgameTarp(StormPhase, Health, bBeingShot, bNeedsRotation, bConfigEnabled, MinPhase)` :

```text
true <=> bConfigEnabled
       && StormPhase >= MinPhase (défaut 2)
       && !bNeedsRotation
       && (Health < 60 || bBeingShot)
```

Comportement : dans les cercles finaux, si le bot est touché ou a moins de
60 PV et n'a pas besoin de courir vers la zone, il construit un abri bas
(murs + toit, un tunnel de 1 à 2 pièces de profondeur) et s'y soigne, au lieu
de s'exposer debout. `StormPhase` vient de l'état de partie
(`AFortGameStateAthena::GamePhase` côté contrôleur de base) ; les phases de
tempête avancées correspondent au rétrécissement final.

## 4. Véhicules pour les longues rotations (> 200 m)

`ChooseVehicleKind(DistanceToSafeZone, bOnWater, bHasQuadcrasher, bHasHoverboard,
bHasMobileBubble, bHasMotorboat, bHasCar, MinDistance)` :

| Ordre | Condition | Véhicule |
| --- | --- | --- |
| 0 | `DistanceToSafeZone <= MinDistance` | `None` |
| 1 | sur l'eau | `Motorboat` (si disponible) |
| 2 | au sol, Quadcrasher disponible | `Quadcrasher` |
| 3 | au sol, voiture Chapitre 2 disponible | `Car` |
| 4 | Hoverboard disponible | `Hoverboard` |
| 5 | Bulle Mobile disponible | `MobileBubble` |
| — | aucun | `None` |

- `MinDistance = vehicleMinDistance` (défaut 20000 uu = 200 m). En dessous, le
  bot y va à pied (plus rapide que monter et descendre).
- Chapitre 1 : Quadcrasher, Hoverboard (planche de glisse), Bulle Mobile
  (Baller, `OctopusVehicle_C` / `AFortOctopusVehicle`). Chapitre 2 : ajout du
  Bateau (`Motorboat`) sur l'eau et voitures de Saison 3/4 (`Car` : Antelope,
  Goat, SimpleCar, WaterJackal).
- La détection des véhicules à proximité se fait par recherche d'acteurs
  (`AFortAthenaVehicle` et sous-classes) dans un rayon de 3000 uu autour du
  bot ; l'entrée/sortie de siège utilise les fonctions de véhicule restaurées
  par Core (`AFortAthenaVehicle::HookVTables`, `HookVehicleInterfaceVTables`),
  déjà présentes dans le dépôt.

### 4.1 Branchement (Lot C)

- `CustomBotsUseVehicle` (contrôleur de base, appelé quand le bot doit
  rejoindre le cercle et que le bord du prochain cercle est à plus de
  `vehicleMinDistance`) cherche toutes les 2 s les `AFortAthenaVehicle` à
  moins de 3000 uu et retient les Quadcrasher (nom de classe contenant
  `Quad`), les Driftboard / Hoverboard (`Jackal`, `Driftboard`), les Baller
  (`MobileBubble` : `Octopus`, `Baller`), les voitures Chapitre 2 (`Car` :
  `Antelope`, `Goat`, `SimpleCar`, `WaterJackal`, testées avant `Jackal`) et
  les Motorboat (`Motorboat`, `Boat`). Il les passe à `ChooseVehicleKind` ;
  un Motorboat à moins de 3000 uu
  tient lieu de signal « sur l'eau » (le bot n'a pas d'état d'eau réfléchi).
  Le Bateau est un véhicule Chapitre 2 : aucun n'existe en 10.40, la branche
  reste donc inactive sur le build cible. Tous utilisent le même chemin
  générique `AFortAthenaVehicle` (siège, état physique, sortie).
- Le bot marche jusqu'au véhicule choisi (`MoveTowards`), puis entre par
  `AFortAthenaVehicle::ForceSeatSinglePawn(Pawn, -1)` s'il est à moins de
  2,5 m ; un siège refusé ou un trajet de plus de 20 s le renvoie au chemin
  `Storm` à pied.
- `CustomBotsVehicleTick`, appelé chaque frame pendant la conduite, applique
  au véhicule l'état physique d'un conducteur
  (`AFortAthenaVehicle::ServerUpdatePhysicsParams_Implementation`) : le
  véhicule est tourné vers le centre du prochain cercle et reçoit une
  vitesse de 1100 uu/s ; sa physique le déplace avec son passager.
- Il sort du véhicule (`AFortPlayerPawn::ServerOnExitVehicle`) quand le bot
  atteint 75 % du rayon du prochain cercle, quand la rotation n'est plus
  nécessaire, quand le véhicule n'a pas avancé de 2 m en 3 s (bloqué ou
  cassé) ou au bout de 45 s ; le turbo-build et la boîte défensive sont
  coupés pendant la conduite.
- **Sortie au sol à côté du véhicule (v1.11.0)** : après `LeaveVehicle`,
  `PlacePawnBesideVehicle` essaie les 6 points de `VehicleExitPoint` (droite et
  gauche à 1,8 m puis 2,4 m, arrière et avant à 2,6 m), trace le sol sous
  chacun (ignore les pawns, tolère 7 m en Z), puis place le pawn à
  `Hit.Z + demi-hauteur + 2` et force la réplication. Sans sol trouvé, il
  reste où le jeu l'a laissé et un avertissement court est écrit.
- Prérequis vérifiés avant de monter : `ForceSeatSinglePawn`,
  `ServerOnExitVehicle` et `CustomBots::IsEnabled()`. Comportement sans
  CustomBots inchangé.

## 5. Utilitaires et pièges

`ChooseUtility(bNeedsRotation, bNeedsEscape, bEnemyNearby, bEnemyIsPlayer,
bTeamFight, bHasRift, bHasShieldBubble, bHasGrappler, bHasLaunchPad, bHasBoogieBomb)` :

| Ordre | Situation | Objet |
| --- | --- | --- |
| 1 | rotation nécessaire + Faille disponible | `RiftToGo` (Faille à emporter) |
| 2 | combat d'équipe + Bulle disponible | `ShieldBubble` (Bulle protectrice) |
| 3 | ennemi proche **et joueur** + Boogie disponible | `BoogieBomb` (Boogie-Woogie) |
| 4 | fuite nécessaire + Tremplin disponible | `LaunchPad` (Tremplin) |
| 5 | ennemi proche + Grappin disponible | `Grappler` |

Notes :

- « Faille à débris » est prise comme la **Faille à emporter** (Rift-To-Go,
  l'objet de téléportation vers le ciel) : c'est l'objet de rotation long
  correspondant dans 10.40–12.41.
- La Boogie-Woogie n'est utilisée que sur un **joueur** ; l'étourdir contre un
  bot n'a pas d'intérêt face à sa précision scriptée.
- **Pièges** : un piège (Dégâts, Lance-flammes, Pics) posé dans un couloir,
  sous un escalier ou à l'entrée d'une boîte ennemie est placé au sol devant
  le bot quand il est en `Hunt`/`BoxTake` et possède un piège. Les fonctions
  de base `ABuildingTrap` et `AFortPlayerControllerAthena` gèrent la pose
  côté Core ; le module ne fait que la décision (aucun offset).
**Branché** : les bots portent des gadgets utilitaires (`Utilities`) et des
pièges (`Traps`) en plus des armes, munitions, soins et matériaux. Ils les
ramassent au sol (`WantsPickup`, `FCoreAthenaBotManager` les ajoute à sa liste
de loot), les reçoivent par `GiveGrantedItem`/`GiveItem` (dont `testbot`), les
miroitent dans `SyncSpectatorInventory`, les oublient avec
`RemoveGrantedItem`/`ClearInventory` et les lâchent à la mort avec
`DropInventory`. `CustomBotsUtilityTick` exécute `ChooseUtility`
(`survival.utilitiesEnabled`) :

- **RiftToGo** en rotation : donne `GA_Rift_Athena_Skydive` si besoin puis
  envoie `Abilities.Generic.Rift.Trigger` au pawn ;
- **BoogieBomb** sur une cible joueur : `TryActivateAbilitiesByTag`
  (`Gameplay.Action.Player.DanceStunned`) sur les ennemis dans
  `survival.boogieBombRadius` (rayon 9 m) ;
- **ShieldBubble** en combat d'équipe : lit `UFortGadgetItemDefinition::AbilitySet`,
  donne ses `GameplayAbilities` au pawn (`GiveAbility`), active l'aptitude
  dont le nom contient `Bubble`/`Shield` (sinon la première) via
  `TryActivateAbility` avec l'item comme `SourceObject` ; si l'activation
  échoue, `ChooseUtility` est recalculé sans la Bulle pour ne pas masquer
  Boogie/Tremplin/Grappin ;
- **LaunchPad** en fuite et **Grappler** sur ennemi proche :
  `AFortPawn::LaunchCharacterJump` (impulsion verticale + direction) ;
- cooldown `survival.utilityCooldown` (4 s) et rayon
  `survival.utilityEnemyRadius` (25 m).

**Pièges** (`CustomBotsTrapTick`, `survival.trapsEnabled`) : quand le bot a un
piège et une cible vivante à portée (`survival.trapPlaceDistance`, 9 m), il
lit la propriété `BlueprintClass` de l'item (`UFortDecoItemDefinition`, soft
class ou classe dure selon le build), vérifie que la classe est un
`ABuildingTrap`, puis choisit le type par le nom de classe (`TrapKindOf` :
`Floor`, `Wall`, `Ceiling` ; une classe inconnue est laissée de côté) :

- **sol** : trace vers l'avant puis repli sous le bot (refus des pawns et
  pièges existants), 5 uu au-dessus du sol, orienté vers l'ennemi ;
- **mur** : trace des yeux vers la poitrine de l'ennemi ; accepte un mur
  vertical (`ABuildingSMActor` non piège, normale quasi horizontale) et pose
  le piège 5 uu devant la surface, son avant aligné sur la normale (face au
  bot) ; rien si aucun mur ne bloque la ligne de vue ;
- **plafond** : trace vers le haut jusqu'à 4 m ; accepte un toit ou plancher
  (`ABuildingSMActor` non piège, normale vers le bas), pose le piège 5 uu
  dessous, renversé (`roll` 180°), orienté vers l'ennemi.

Le piège est ensuite initialisé comme avant : `InitializeBuildingActor`
(`Spawned`) puis `PostInitializeSpawnedBuildingActor`, `bPlayerPlaced`, équipe
du bot, décrément de `Traps`, miroir de l'inventaire et
`survival.trapCooldown` (2,5 s).

**Limites** : la pose de pièges dépend de la présence de `BlueprintClass` et
du nom de classe ; l'orientation des pièges muraux et de plafond (normale de
surface, `roll` 180°) n'a pas été vérifiée en boot. La Bulle protectrice
dépend de l'`AbilitySet` du gadget et de l'aptitude `Bubble`/`Shield` (sinon
la première aptitude du set). Le tout n'a été vérifié ni en compilation MSVC
locale ni en boot en match ici : seule la CI GitHub Actions compile.

## 6. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `survival.healBandageThreshold` | 50.0 | PV sous lesquels utiliser un Bandage |
| `survival.healMedkitThreshold` | 35.0 | PV sous lesquels utiliser un Medkit |
| `survival.shieldPotionThreshold` | 40.0 | bouclier sous lequel utiliser un soin de bouclier |
| `survival.criticalRetreat` | true | active la retraite sous `healMedkitThreshold` (boîte ou fuite avant soin) |
| `survival.vehicleMinDistance` | 20000.0 | distance (uu) au-dessus de laquelle prendre un véhicule |
| `survival.endgameTarp` | true | active l'Endgame Tarp |
| `survival.endgameTarpMinPhase` | 2 | phase de tempête minimale pour le tunnel |
| `survival.safeZoneEdgeBuffer` | 500.0 | marge intérieure au bord du cercle (uu) |
| `survival.utilitiesEnabled` | true | active les exécuteurs d'utilitaires |
| `survival.utilityCooldown` | 4.0 | délai minimal entre deux utilisations (s) |
| `survival.utilityEnemyRadius` | 2500.0 | rayon de « ennemi proche » pour les utilitaires (uu) |
| `survival.boogieBombRadius` | 900.0 | rayon d'étourdissement de la Boogie-Woogie (uu) |
| `survival.trapsEnabled` | true | active la pose de pièges au sol |
| `survival.trapPlaceDistance` | 900.0 | distance maximale à l'ennemi pour poser un piège (uu, bornée 100–3000) |
| `survival.trapCooldown` | 2.5 | délai minimal entre deux poses de piège (s, minimum 0,5) |

## 7. Vérification

Tests de logique :

- `ChooseHealItem` : PV 30 + Medkit → `Medkit` ; PV 45 + Bandage → `Bandage` ;
  bouclier 20 + Small Shield → `SmallShield` ; bouclier 20 + Shield Potion →
  `ShieldPotion` ; PV 45 + bouclier 20 + Chug Jug → `ChugJug` ; rien → `None`.
- `ShouldRotateToStorm` : dans la tempête → vrai ; hors zone suivante à 10 s
  du rétrécissement avec réserve 15 s → vrai ; dans le cercle → faux.
- `HealUseTimeFor` : mini 2 s, bandage 4 s, potion 5 s, medkit 10 s, Chug
  Jug 15 s, `None` 0 s.
- `ShouldRetreatForHeal` : 40 PV → vrai ; 100 PV sans bouclier → vrai ;
  100 PV + 50 bouclier → faux ; sans soin utile → faux ; mort → faux.
- `ShouldFightInStorm` : contact visible à 5 m → vrai ; ennemi à 7 m → faux ;
  pas de vue ou pas de rotation → faux.
- `ChooseVehicleKind` : 250 m + Quadcrasher → `Quadcrasher` ; 250 m + voiture
  seule → `Car` ; 150 m → `None` ; 250 m sur l'eau + Bateau → `Motorboat`.
- `ChooseUtility` : rotation + Faille → `RiftToGo` ; ennemi bot + Boogie →
  pas de `BoogieBomb` ; combat d'équipe + Bulle → `ShieldBubble`.
- `ShouldPlaceTrap` : 500 uu avec piège et config active → vrai ; 1200 uu →
  faux ; sans piège ou config coupée → faux ; borne minimale de 100 uu.
- `TrapKindOf` : `Trap_Floor_*` → `Floor`, `Trap_Wall_*` → `Wall`,
  `trap_ceiling_*` → `Ceiling`, classe inconnue ou nulle → `None`.

Critères en match (v1.11.0 : sortie de véhicule au sol à côté, points de
sortie `VehicleExitPoint`, placement `PlacePawnBesideVehicle`) :

- [ ] Un bot sous 50 PV se soigne hors combat, dans l'ordre défini.
- [ ] Un bot à 40 PV ou moins, ou sans bouclier, menacé, pose une boîte ou
      rompt la vue, puis se soigne avant de reprendre le combat.
- [ ] Les soins utilisent un temps d'usage réel (mini 2 s, bandage 4 s,
      potion 5 s, medkit 10 s, Chug Jug 15 s) et ne se lancent pas en plein
      duel découvert.
- [ ] Un bot hors du cercle court vers le prochain cercle avant la fermeture,
      même avec un ennemi visible à plus de 6 m, et loggue `runs to the safe
      zone` ; il ne se bat que si l'ennemi est au contact.
- [ ] Un bot à plus de 200 m de la zone monte dans un véhicule disponible.
- [ ] Un bot en fin de partie construit un abri bas et s'y soigne.
- [ ] Un bot en combat d'équipe avec une Bulle protectrice l'active et
      conserve les autres utilitaires si elle échoue.
- [ ] Un bot avec un piège et un ennemi à moins de 9 m pose le piège au sol
      devant lui, orienté vers l'ennemi, puis l'inventaire est décrémenté.

## 8. Statut d'implémentation

Branché : `ChooseHealItem` (ordre strict et seuils de config quand un soin
classé est porté ; les consommables non classés gardent le choix natif),
`HealUseTimeFor` en repli de `TriggerDuration` dans `GetConsumableInfo`,
retraite critique `CustomBotsCriticalRetreat` (`ShouldRetreatForHeal` :
40 PV ou bouclier 0 avec soin/bouclier utile ; boîte quatre murs + toit ou
fuite hors de vue, avant `Heal` ; non bootée), rotation de tempête forcée par
l'état `Storm` (chemin `Storm` / `ShouldHeadForSafeZone`) avec
`ShouldFightInStorm` et `stormContactDistance` (course prioritaire sauf
ennemi visible au contact, log court throttlé) ; le snapshot du runtime
applique
`ShouldRotateToStorm` et `safeZoneEdgeBuffer` (cercle suivant réduit du
tampon, urgence quand le rétrécissement est à 15 s ou moins),
`CustomBotsEndgameTarp` (trois murs + toit via `StartBuildingQueue`,
cooldown), dégâts de tempête de secours, et véhicules (`ChooseVehicleKind`,
`vehicleMinDistance`) via `CustomBotsUseVehicle` / `CustomBotsVehicleTick`
(conduite des Quadcrasher, Driftboard, Baller et Motorboat Chapitre 2 —
dormant en 10.40 — par l'état physique conducteur de `AFortAthenaVehicle`,
sortie par `ServerOnExitVehicle`, repli à pied si refus ou blocage).

Déjà assuré par le contrôleur de base : annulation des soins en combat, boîte
de soin.

Branché depuis v1.1.0 : inventaire `Utilities`/`Traps`, exécuteurs
`CustomBotsUtilityTick` (RiftToGo, BoogieBomb, LaunchPad, Grappler) et
`ChooseUtility`. Depuis v1.3.0 : **Bulle protectrice** (`UseShieldBubble` via
`UFortGadgetItemDefinition::AbilitySet`, avec repli sur les autres utilitaires
si l'activation échoue) et **pose de pièges** (`CustomBotsTrapTick`,
`BlueprintClass` → `ABuildingTrap`, `TrapKindOf` pour sol, mur ou plafond,
`survival.trapsEnabled`, `trapPlaceDistance`, `trapCooldown`). Le type `Motorboat` de
`ChooseVehicleKind` est branché sur le chemin générique (détecté par nom,
actif seulement si un tel véhicule existe, donc dormant en 10.40).
L'ensemble (utilitaires, pièges, édition ennemie/triangle) n'a été vérifié ni
en compilation MSVC locale ni en boot en match ici : seule la CI GitHub
Actions compile.

## 9. Butin, munitions et matériaux (v2.2.0)

- **Butin intelligent** : `LootPickupPriority(bIsWeapon, WeaponClass, Rarity,
  bNeedsAmmo, bNeedsMaterials, bNeedsHeal, bItemIsAmmo, bItemIsMaterial,
  bItemIsHeal, bShotgunRush)` classe les objets au sol : munitions
  manquantes, matériaux bas, soins manquants, arme utile (pompe prioritaire
  en rush), puis le reste. `Loot` s'en sert dans l'`EntryScore` et ignore ou
  abandonne ce qui est hors zone ou pendant la rotation (`IsLootInStorm`,
  0,95 × rayon) ; la cadence de recherche de butin passe à 0,4 s.
- **Coffres et caisses** : `SearchContainer` n'ouvre une caisse à munitions
  que si la réserve d'une arme portée est sous `AmmoReserveTarget` ; un coffre
  reste prioritaire s'il manque une arme (classe/rareté via `IsWeaponUpgrade`),
  des soins ou des matériaux. Recherche de conteneur à 0,75 s, abandon hors
  tempête.
- **Matériaux** : `Harvest` utilise `NeedsMaterials(Bois, Pierre, Métal,
  materialHarvestTarget, 30, bEnemyPresent, bRotating)` : récolte si le total
  est sous la cible ou qu'un type est sous 30, jamais en combat ni en
  rotation, et cible le type le plus bas (`MostNeededMaterial`). Les caisses
  et pickups de matériaux sont ramassés quand les réserves sont basses ; les
  pièces (`BuildPiece`, `StartBuildingQueue`) déduisent déjà leur coût.
- **Snapshot** : `CustomBotsRuntime` calcule `bNeedsMaterials` avec le même
  helper en excluant la rotation, donc `Harvest` ne détourne plus un bot qui
  court vers le cercle.

## 10. Passe 3 (v2.3.0) — tempête, dernier cercle et véhicules

### 10.1 Rotations longues et soin avant de partir

- `ShouldRotateToNextCircle` : part quand le trajet vers le cercle suivant
  tamponné (`safeZoneEdgeBuffer`, vitesse 450 uu/s) plus 15 s de réserve ne
  tient plus avant `safeZoneFinishShrinkTime` ; dans la tempête ou si le
  temps de fermeture est inconnu, part immédiatement. Le cerveau `Storm`
  reste prioritaire sur le butin et la récolte.
- `ShouldHealBeforeRotation` : un bot blessé (sous `healBandageThreshold` ou
  bouclier <= 20) encore dans la zone sûre lance un soin ou un bouclier avant
  de repartir ; `Heal` autorise ce départ en état `Storm`
  (`bCustomHealBeforeRotation`) tout en annulant toujours le soin en combat.
- **Glissade** : aucune API de glissade n'existe sur 10.40, 12.41, 13.40 ni
  14.60 ; le sprint et le sprint-jump existants restent seuls utilisés.
- **Potions de vitesse** : aucune potion de vitesse distincte n'est
  identifiée sur ces builds ; le soin-bouclier avant rotation couvre le
  besoin utile.

### 10.2 Dernier cercle

- `IsEndgameCircle` : cercle suivant <= 4500 uu ou 10 vivants ou moins.
- `EndgameHoldPosition` : un bot déjà dans la moitié intérieure garde son
  couvert ; sinon il rejoint une position propre entre 25 et 40 % du rayon
  (angle par graine + index de bot), ce qui disperse le duo.
- `ShouldHoldEndgamePosition` + `EndgameLookYaw` : dans `Wander`, le bot
  inactif du dernier cercle s'arrête, tient sa position et balaye son regard
  à ±70° au lieu de tourner en rond ; `ShouldBuildEndgameDefense` déclenche
  le tarp ou une défense sur ennemi visible.
- Seuils de retraite critique en endgame : 60 PV / 30 bouclier, avant le duel
  suivant ; le build fight et le tarp restent hors rotation.

### 10.3 Véhicules

- Priorité : Quadcrasher > voiture (`Car`, 13.40+) > Driftboard (Hoverboard)
  > Bulle Mobile (Baller) > Motorboat uniquement sur l'eau. Le contexte eau
  vient d'une trace du sol sous le bot (`IsWaterContext` : sol absent ou
  chute > 250 uu) ; un bateau à terre est ignoré.
- Un véhicule sert à une rotation > `vehicleMinDistance` (200 m par défaut)
  ou à une chasse lointaine > 80 m (jamais si un ennemi visible est à moins
  de 35 m) ; la conduite suit la zone (`Storm`) ou le focus ennemi (`Hunt`)
  et sort dès la zone atteinte (0,75 × rayon) ou l'ennemi à 1800 uu.
- Physique conducteur (`ServerUpdatePhysicsParams_Implementation`)
  réappliquée chaque frame ; après 0,75 s sans 200 uu de progression, la
  cible de conduite est décalée latéralement pour contourner l'obstacle ;
  après 2 s sans progression (`ShouldAbandonStuckVehicle`), le bot sort et
  continue à pied.
- Sortie : `PlacePawnBesideVehicle` ne retient qu'un sol à ±350 uu
  (`IsSafeVehicleExitGround`) ; en eau profonde ou au-dessus d'une fosse, il
  ne dépose pas le pawn, attend 0,5 s et réessaie ; le pawn est ensuite placé
  au sol hors capsule du véhicule et `ForceNetUpdate` est appelé.

### 10.4 Vérification

Test portable `TestPass3EndgameVehicles` (prochain cercle, priorité tempête,
soin avant rotation, dernier cercle, défense, véhicules, sortie sûre, partage,
gagnant) ; compilation MSVC par la CI uniquement, aucun boot ni test en jeu
ici. Chemins ajoutés sous `#if WITH_SERVER_CODE` côté contrôleur ; 10.40,
12.41, 13.40 et 14.60 (proxy 14.30) partagent les mêmes fonctions pures.

## 11. Passe 4 (v2.4.0) — pièges, explosifs, carburant et saison

- **Pièges** : `ChooseTrapDecision(Distance, bHasTrap, bEnemyRushing, Health,
  bRetreating, TrapPlaceDistance, HealthThreshold, bConfigEnabled)` remplace
  `ShouldPlaceTrap` dans `CustomBotsTrapTick` : `Rush` sur l'ennemi qui rush
  dans `TrapPlaceDistance` (900 uu par défaut), `Retreat` pour couvrir une
  retraite avec PV <= `criticalRetreatHealth` (40) et poursuivant à moins de
  1,5 × la portée. Un piège porté dont la classe `BlueprintClass` contient
  floor, wall ou ceiling est posé comme avant (couvre les pièges 12.x de
  glace/fumée/rebond et le piège de saut 13.40 s'ils portent ce marqueur) ;
  une classe inconnue reste ignorée avec un avertissement plafonné.
- **Explosifs** : `ShouldUseExplosive(bHasExplosive, bTargetVisible,
  Distance, MinRange, MaxRange, bZoneClear, bAllyInSplash)` est branché dans
  `RangeAttack` pour les armes `Launcher` : tir seulement si la cible est
  visible, à 6 m ou plus et dans la portée max de la classe, sans coéquipier
  (bot ou joueur) à moins de 5 m du point d'impact. Les grenades, lance-
  grenades, bazooka, lance-roquettes et C4 restent des armes de la classe
  Launcher/explosive du contrôleur ; aucun lanceur n'est inventé.
- **Carburant** : `FuelNeededForTrip` et `ShouldRefuelBeforeTrip` calculent
  le carburant nécessaire (distance × consommation + réserve) et la décision
  de faire le plein avant un long trajet ; le SDK ne déclarant aucune API de
  carburant de véhicule dans ce dépôt, la décision reste pure et testée et
  n'est pas branchée au contrôleur.
- **Pouvoirs frontaux** : `ShouldUseFrontalPower(bHasPower, bEnemyVisible,
  EnemyDistance, MaxRange, FacingDot)` exige un pouvoir, une cible visible à
  portée et un cap vers la cible (dot >= 0,5, environ 60°) ; aucun pouvoir
  Marvel n'étant exposé par le SDK de ce dépôt, la fonction reste pure et
  testée, sans activation simulée.
- **Objets de saison** : les poissons curatifs Florp/Slurp/Small Fry sont
  déjà reconnus par les tags de soin du contrôleur ; les gadgets de saison
  (grappin, boule de neige, potions) suivent `CustomBotsCarriedKindOf` et la
  priorité de butin `SeasonLootPriority` quand leur définition expose un nom
  ou un type reconnu, sinon ils sont ignorés sans erreur.
