# 04 — Survie, véhicules et objets utilitaires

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
- Retraite critique : sous `healMedkitThreshold` (35 PV) avec un soin de
  santé en stock et une menace (cible en vue ou attaquant subi depuis moins
  de 8 s), `CustomBotsCriticalRetreat` (appelé dans `Tick`) fait sortir le bot
  du combat avant de soigner : boîte déterministe (quatre murs et un toit via
  `StartBuildingQueue`, sans tirage aléatoire) s'il a des matériaux, sinon
  fuite à 900 uu opposée à la menace. `HideEndTime` le garde à couvert, `Heal`
  démarre dès qu'il n'est plus en combat, puis le combat reprend au-dessus du
  seuil. `survival.criticalRetreat` (défaut vrai) désactive ce comportement.
  En Tempête, l'état `Storm` reste prioritaire. Non vérifié en boot.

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
bHasMobileBubble, bHasMotorboat, MinDistance)` :

| Ordre | Condition | Véhicule |
| --- | --- | --- |
| 0 | `DistanceToSafeZone <= MinDistance` | `None` |
| 1 | sur l'eau | `Motorboat` (si disponible) |
| 2 | au sol, Quadcrasher disponible | `Quadcrasher` |
| 3 | Hoverboard disponible | `Hoverboard` |
| 4 | Bulle Mobile disponible | `MobileBubble` |
| — | aucun | `None` |

- `MinDistance = vehicleMinDistance` (défaut 20000 uu = 200 m). En dessous, le
  bot y va à pied (plus rapide que monter et descendre).
- Chapitre 1 : Quadcrasher, Hoverboard (planche de glisse), Bulle Mobile
  (Baller, `OctopusVehicle_C` / `AFortOctopusVehicle`). Chapitre 2 : ajout du
  Bateau (`Motorboat`) sur l'eau.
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
  (`MobileBubble` : `Octopus`, `Baller`) et les Motorboat (`Motorboat`,
  `Boat`). Il les passe à `ChooseVehicleKind` ; un Motorboat à moins de 3000 uu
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
- **Pourquoi ces décisions ne sont pas exécutées** : l'inventaire de jeu du
  bot est virtuel dans `FCoreAthenaBotController` (`WeaponList`, `Ammo`,
  `Consumables`, `Materials`) : `GiveItem` et `WantsPickup` n'acceptent que
  les armes de combat, les munitions, les soins classés
  (`GetConsumableInfo`, santé/bouclier) et les matériaux. Sur 8.20+, le
  contrôleur sous-jacent peut avoir un `AFortInventory`, mais c'est un miroir
  pour le HUD spectateur (`SyncSpectatorInventory`), pas une voie d'usage. Les
  objets utilitaires n'ont pas de tags `Weapon.Ranged`/`Weapon.Melee`
  (`IsFightingWeapon` les refuse, comme le Grappin) et les gadgets demandent
  `ApplyGadgetData` + set d'aptitudes. La pose d'un piège passe par
  `AFortDecoTool::ServerCreateBuildingAndSpawnDeco_Implementation` puis
  `AFortPlayerController::CreateBuildingActor` : le bot est un `AAIController`
  sans `AFortDecoTool`, sans piège suivi en inventaire, et un spawn direct de
  `ABuildingTrap` contournerait l'équipe et l'initialisation du piège. Sans
  boot pour valider ces chemins, `ChooseUtility` et la pose de pièges restent
  des helpers de décision.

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

## 7. Vérification

Tests de logique :

- `ChooseHealItem` : PV 30 + Medkit → `Medkit` ; PV 45 + Bandage → `Bandage` ;
  bouclier 20 + Small Shield → `SmallShield` ; bouclier 20 + Shield Potion →
  `ShieldPotion` ; PV 45 + bouclier 20 + Chug Jug → `ChugJug` ; rien → `None`.
- `ShouldRotateToStorm` : dans la tempête → vrai ; hors zone suivante à 10 s
  du rétrécissement avec réserve 15 s → vrai ; dans le cercle → faux.
- `ChooseVehicleKind` : 250 m + Quadcrasher → `Quadcrasher` ; 150 m → `None` ;
  250 m sur l'eau + Bateau → `Motorboat`.
- `ChooseUtility` : rotation + Faille → `RiftToGo` ; ennemi bot + Boogie →
  pas de `BoogieBomb`.

Critères en match :

- [ ] Un bot sous 50 PV se soigne hors combat, dans l'ordre défini.
- [ ] Un bot sous 35 PV menacé pose une boîte ou rompt la vue, puis se soigne
      avant de reprendre le combat.
- [ ] Un bot hors du cercle court vers le prochain cercle avant la fermeture.
- [ ] Un bot à plus de 200 m de la zone monte dans un véhicule disponible.
- [ ] Un bot en fin de partie construit un abri bas et s'y soigne.

## 8. Statut d'implémentation

Branché : `ChooseHealItem` (ordre strict et seuils de config quand un soin
classé est porté ; les consommables non classés gardent le choix natif),
retraite critique `CustomBotsCriticalRetreat` (boîte quatre murs + toit ou
fuite hors de vue sous `healMedkitThreshold`, avant `Heal` ; non bootée),
rotation de tempête forcée par l'état `Storm` (chemin `Storm` /
`ShouldHeadForSafeZone`) ; le snapshot du runtime applique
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

Encore au stade helpers, non branchés : `ChooseUtility` et la pose de pièges.
Raisons : inventaire de jeu virtuel limité aux armes, munitions, soins et
matériaux ; pas de set d'aptitudes gadget/`ApplyGadgetData` ni de
`AFortDecoTool`/contrôleur joueur côté bot (détail section 5) ; les bots ne
portent ni gadget, ni piège, ni outil de pose. Le type `Motorboat` de
`ChooseVehicleKind` est branché sur le chemin générique (détecté par nom,
actif seulement si un tel véhicule existe, donc dormant en 10.40). Le
branchement des véhicules (Baller et Motorboat compris) n'a été vérifié que
statiquement : aucune compilation MSVC ni boot en match n'a été réalisé ici.
