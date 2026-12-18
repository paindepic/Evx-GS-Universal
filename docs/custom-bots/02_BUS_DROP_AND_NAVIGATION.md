# 02 — Saut du bus, chute et navigation

> [!WARNING]
> **Version 3.0.0 — version finale de CustomBots. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Ce document spécifie le calcul du saut optimal du bus, la descente en piqué,
la casse du toit à l'atterrissage, les déplacements humains et la récolte en
mouvement. Code : `CustomBotsNavigation.h/.cpp`, paramètres : section
`navigation` de `bots_config.json`, snapshot et cerveau : doc 01.

## 1. Ce que fait déjà le contrôleur de base

Evx (base CoreV2) possède déjà, dans `FCoreAthenaBotController` :

- `EnterAircraft`, `JumpOffBus`, `FreeFalling` : montée dans l'appareil,
  saut, pilotage en chute libre et sous voile ;
- `ThankBusDriver` : remerciement au chauffeur (probabilité 0,35, une fois,
  via `AFortPlayerControllerAthena::ServerThankBusDriver_Implementation`) ;
- `BreakDownFromRoof` : casse la pièce sous ses pieds avec la pioche pour
  descendre d'un toit ou d'un étage ;
- `Harvest` : coup de pioche sur arbre, roche ou mur, matériaux crédités par
  `OnResourcesHarvested` ;
- `TryToUnstuck`, `BuildWayUp`, `BreakUpThroughCeiling`, `SteerAroundObstacles`.

Le module `CustomBots` fournit les décisions paramétrables et ne casse pas ces
fonctions : elles restent les exécuteurs.

## 2. Saut optimal du bus

Données : position du bus `B`, direction de vol horizontale `D`
(normalisée), vitesse `V` (`optimalJumpGlideSpeed` sert de vitesse de voile ;
la vitesse du bus vient de l'appareil), cible au sol `T`, hauteur au-dessus du
sol `H`, temps de chute `t_f` (`optimalJumpFallTime`).

### 2.1 Portée horizontale

`HorizontalReach(H, t_f, v_g)` :

```text
si H <= 0                       -> Reach = 0
sinon t = clamp(t_f, 0.1, 10)   -> Reach = max(v_g, 0) * t
```

Avec les défauts `v_g = 1600 uu/s` (16 m/s) et `t_f = 4,5 s` : portée de
référence 7200 uu (72 m). Le paramètre borne la portée utilisée pour viser
(les valeurs réelles de chute restent celles du moteur du pawn).

### 2.2 Point de saut

`ComputeBusJump(B, D, V, T, H, t_f, v_g, OutSecondsToJump)` :

```text
(Dx, Dy)     = T - B en 2D
Along        = (T - B) · D                    projection sur la trajectoire
Perp²        = max(|T - B|² - Along², 0)     distance perpendiculaire au couloir
si Perp² > Reach² : hors de portée -> false
Lead         = sqrt(Reach² - Perp²)           distance avant le point le plus proche
JumpAlong    = Along - Lead
OutSecondsToJump = max(JumpAlong / V, 0)      temps avant le saut
```

Le bot doit sauter quand `OutSecondsToJump == 0`. Le même calcul est utilisé
pour choisir le point de largage des bots de l'échauffement vers un POI :
`ComputeBusJump` retourne vrai et la valeur du délai.

### 2.3 Remerciement au chauffeur

Le remerciement reste celui du contrôleur de base (`ThankBusDriver`) : humain,
pas systématique. Aucun paramètre du module ne le force. Condition de base :
le bot est encore dans le bus, `bThankedBusDriver` est faux, tirage aléatoire
0,35, délai aléatoire avant le saut.

## 3. Descente en piqué vers toits et coffres

`DiveSteering(From, To, FarDistance, bOutDive)` :

```text
(Dx, Dy) = To - From en 2D ; distance = sqrt(Dx² + Dy²)
bOutDive = distance > FarDistance (défaut 300 uu)
loin  : vecteur (0.8*Dx/d, 0.8*Dy/d, -0.6) normalisé   (piqué rapide)
proche: vecteur (0.5*Dx/d, 0.5*Dy/d, -0.87) normalisé  (piqué vertical)
```

Le vecteur obtenu est l'entrée de mouvement (`AddMovementInput`) du pawn en
chute, exactement comme `FreeFalling` du contrôleur de base. La cible vient de
`FCoreAthenaBotLandingSpot::Location` (`GetNextPOI` / `GetPOI`) ou du point de
largage de l'équipe (`SquadDropSpot` côté manager).

## 4. Atterrissage sur un toit : destruction à la pioche

Quand le bot atterrit sur un toit ou un étage alors que sa destination est en
dessous (`Location.Z - Destination.Z > seuil`), la pièce sous les pieds est
cassée à la pioche :

- décision activée par `navigation.breakRoofOnLanding` (défaut `true`) ;
- exécuteur : `FCoreAthenaBotController::BreakDownFromRoof` / `FreeItself`
  (coup de pioche, `SwingAtBuilding`, matériaux crédités) ;
- aucune pièce n'est cassée si le bot est en combat, sous DBNO, ou si la
  destination est au même niveau (tolérance 100 uu) ;
- la casse d'un toit pour descendre ne compte pas comme un blocage : le
  minuteur de déblocage n'est pas réinitialisé.

## 5. Déplacements humains

### 5.1 Sprint-jump

`ShouldSprintJump(Now, NextJumpTime, Interval)` : renvoie vrai quand
`Now >= NextJumpTime`, puis fixe `NextJumpTime = Now + max(Interval, 0.1)`.
Défaut `sprintJumpInterval = 1.15 s`. Utilisation : saut d'obstacle bas ou
respiration de course, un saut au plus par intervalle ; jamais pendant la
visée, sous DBNO ou en réanimation.

### 5.2 Look Around (coups d'œil caméra)

`LookAroundYaw(TimeSeconds, AmplitudeDegrees, PeriodSeconds)` :

```text
offset = sin(2π * TimeSeconds / Period) * Amplitude
```

Défauts : `lookAroundPeriod = 3.5 s`, `lookAroundYaw = 25°`. L'offset s'ajoute
au yaw de visée du bot, uniquement hors combat, au calme et à l'arrêt ou en
marche lente. En combat, la visée suit la cible (doc 03).

### 5.3 Récolte de matériaux en mouvement

`ShouldHarvestInMotion(Materials, Target, bInCombat, bNeedsRotation)` :

```text
true  <=>  !bInCombat && !bNeedsRotation && Materials < Target
```

Défaut `materialHarvestTarget = 250` (bois + pierre + métal). Le bot cueille
au passage un arbre, une roche ou un mur proche sans s'arrêter ; la récolte
elle-même est celle du contrôleur de base (`Harvest`). Si rien n'est à moins
de 8 m, `Harvest` cherche une cible jusqu'à 25 m (`SphereOverlapActors` filtré
sur `ABuildingSMActor` + trace de vue vers le milieu de la cible) et le bot
marche jusqu'à elle pour farmer ses matériaux.

### 5.4 Déblocage automatique : obstacles et falaises

- Direction de contournement : `UnstickDirection(GoalDirection, SideSign)` =
  vecteur horizontal perpendiculaire à la direction du but (±1 = côté).
- Détection : `cliffCheckDistance = 120 uu`. Le contrôleur de base trace
  devant lui (`LineTraceSingle`) ; si le sol manque à moins de cette distance
  ou si un mur bloque, le bot essaie le côté qui ouvre (`UnstickDirection`),
  saute (sprint-jump) ou construit une rampe (`BuildWayUp`, plafond doc 03).
- `UnstickDirection` ne retourne jamais un vecteur vertical : pas de saut dans
  le vide sans contrôle.

## 5bis. Pentes, montagnes, POI et sortie de véhicule (v1.11.0)

- **Pentes et montagnes** : `ClassifySlope(UnderZ, NearZ, FarZ)` classe le sol
  sous le bot, à 1 m puis à 2,5 m devant lui : `Walkable` (montées sous les
  seuils), `Steep` (une montée > 70 uu ou > 90 uu, ou une montée totale
  > 120 uu), `Mountain` (les deux montées > 70 uu et > 90 uu).
  `IsSteepSlopeAhead` du contrôleur utilise ce classement quand CustomBots est
  actif : le bot ne saute pas dans une pente raide ou une montagne, il
  contourne ou construit une rampe (`FreeItself`, `BuildWayUp`).
- **Arrivée aux POI** : `POIArrivalRadius(Rayon)` = `max(rayon * 0,33, 1500)`
  (minimum 15 m). `SelectNextPOI` utilise ce rayon ; quand le gestionnaire de
  POI n'a plus de spot alors que le cerveau est en `TravelToPOI`, le bot marche
  vers le focus `CustomFocusLocation` du cerveau et s'arrête au même rayon
  (15 m).
- **Bus et vol plané** : inchangés, `EnterAircraft`, `JumpOffBus`, `FreeFalling`,
  `ComputeBusJump` et `DiveSteering` pilotent le début de partie (déjà testés).
- **Sortie de véhicule au sol** : `VehicleExitPoint(Location, Yaw, Slot)`
  propose 6 points autour du véhicule (droite/gauche 180 uu, droite/gauche
  240 uu, arrière/avant 260 uu). Après `LeaveVehicle`, `PlacePawnBesideVehicle`
  trace le sol sous chaque point (ignore les pawns, sol à moins de 700 uu en Z
  du véhicule), puis place le pawn à `Hit.Z + demi-hauteur + 2` avec
  `SetActorLocation(..., false, true)` et `ForceNetUpdate`. Si aucun point n'a
  de sol, le pawn reste où le jeu l'a laissé et un avertissement court est
  journalisé.

## 5ter. Anti-blocage et qualité de déplacement (v1.12.5)

Helpers portables (testés) : `StuckRecoveryDelay(bInCombat, bInStorm, bLongTravel)`
(1,5 s combat/tempête, 2,5 s long trajet, 2 s sinon), `AdvanceStuckRecovery`
(stades : saut + pas de côté, puis `LateralBypass` 0,8 s après, puis `Abandon`
1,2 s après ; progression > 1,4 m ou action volontaire = reset),
`AllySeparation` (poussée douce dans un rayon de 160 uu),
`LateralBypassPoint` / `UnstickDirection` (point latéral à 90°),
`ShouldAbandonTarget` (sans LOS 3,5 s et sans progression 2,5 s, ou sans LOS
5 s), `ShouldYieldToAlly` (`BotIndex` le plus bas prioritaire, joueur = -1).

Dans `FCoreAthenaBotController` (gaté `CustomBots::IsEnabled()`, actif sur pawn
Phoebe natif et custom bot) :

- `UpdateMovementQuality` suit la position chaque tick ; saut + pas de côté,
  puis contournement (`FindClearLateralPoint`, 320 uu, essai de l'autre côté),
  puis abandon (`AbandonStuckTargetOrGoal` : cible marquée 8 s, but/loot/coffre/
  chasse remis à zéro, détour 700 uu sur 2 s). `TryToUnstuck` existant reste
  actif et est suspendu pendant un contournement.
- `MoveTowards` intègre la séparation alliée (0,55–0,65 en chemin et steering)
  et le yield latéral 0,45 s quand un allié prioritaire bloque devant, dans un
  couloir ou une porte ; `UpdateAllyMovementState` scanne les coéquipiers tous
  les 0,15 s.
- `JumpThroughOpeningAhead` : détecte une fenêtre/ouverture (bas bloqué,
  poitrail/tête dégagés, sol au même niveau au-delà) et saute à travers ;
  portes, murs et pentes gardent `OpenDoorInTheWay`, `SteerAroundObstacles`,
  `FreeItself` et le contournement.
- Cibles inaccessibles : `UpdateMovementQuality` marque `UnreachableTarget`
  (8 s) et la saute dans `UpdateCurrentTarget` (candidats, boss, bruit,
  boxed-in, mémoire), `Investigate`/focus Hunt (`IsFocusUnreachable`), et
  ignore les cibles hors zone sûre quand le bot y est.
- Actions volontairement immobiles (soin, réanimation, file de construction,
  conduite, bunker, tir avec LOS) ne déclenchent jamais le déblocage.

## 6. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `navigation.optimalJumpGlideSpeed` | 1600.0 | vitesse horizontale de voile utilisée pour la portée |
| `navigation.optimalJumpFallTime` | 4.5 | temps de chute de référence (s) |
| `navigation.diveFarDistance` | 300.0 | en dessous, piqué plus vertical |
| `navigation.breakRoofOnLanding` | true | casse le toit à l'atterrissage |
| `navigation.sprintJumpInterval` | 1.15 | intervalle minimal entre deux sauts de course (s) |
| `navigation.lookAroundPeriod` | 3.5 | période du mouvement de tête (s) |
| `navigation.lookAroundYaw` | 25.0 | amplitude du movement de tête (degrés, 0-90) |
| `navigation.materialHarvestTarget` | 250.0 | matériaux visés avant d'arrêter la récolte |
| `navigation.cliffCheckDistance` | 120.0 | distance de détection falaise/obstacle (uu) |

## 7. Vérification

Test statique / calcul :

- `ComputeBusJump` avec bus à (0,0,0), `D=(1,0,0)`, `V=4000`, cible à
  (30000, 0, 0), `H=50000`, `t_f=4.5`, `v_g=1600` → `Reach=7200`,
  `Along=30000`, `Perp=0`, `Lead=7200`, `JumpAlong=22800`,
  `OutSecondsToJump=5.7 s`.
- Cible décalée de 8000 uu sur le côté → `false` (hors couloir).
- `LookAroundYaw(0, 25, 3.5) = 0`, `LookAroundYaw(0.875, 25, 3.5) = 25`.

Critères en match (à faire sur Windows après compilation) :

- [ ] Les bots sautent au bon moment pour atteindre leur POI (distance à
      l'atterrissage < 15 m du point visé).
- [ ] Un bot atterrissant sur un toit descend dans la maison à la pioche.
- [ ] Aucun bot ne reste coincé au-dessus d'une falaise : il contourne, saute
      ou construit une rampe dans la limite du plafond.
- [ ] Le journal ne montre aucune erreur `CustomBots:`.

## 8. Statut d'implémentation

Fourni : `Normalize`, `HorizontalReach`,
`ComputeBusJump`, `DiveSteering`, `LookAroundYaw`, `ShouldSprintJump`,
`ShouldHarvestInMotion`, `UnstickDirection`, et depuis la v1.11.0
`ClassifySlope`, `POIArrivalRadius`, `VehicleExitPoint`,
`VehicleExitCandidateCount`, et depuis la v1.12.5 `StuckRecoveryDelay`,
`AdvanceStuckRecovery`, `EStuckAction`, `AllySeparation`, `LateralBypassPoint`,
`ShouldAbandonTarget`, `ShouldYieldToAlly`.

Exécuté dans le contrôleur de base et le manager : `ComputeBusJump` fixe
l'heure de saut dans `FCoreAthenaBotManager::AssignLandingSpots` quand le spot
est dans la portée de voile configurée (sinon l'angle de base reste) ;
`optimalJumpGlideSpeed`/`optimalJumpFallTime` alimentent ce calcul ;
`DiveSteering` et `diveFarDistance` pilotent le piqué de `FreeFalling` ;
`breakRoofOnLanding` coupe
`BreakDownFromRoof` ; `ShouldSprintJump` cadence les sauts de course dans
`MoveTowards` (sur un chemin, hors combat) ; `LookAroundYaw` ajoute le coup
d'œil au focal point dans `UpdateFacing` (au calme, sans cible ni point de
visée) ; `ShouldHarvestInMotion` et `materialHarvestTarget` pilotent `Harvest` ;
`cliffCheckDistance` et `UnstickDirection` pilotent `SteerAroundObstacles` ;
`ClassifySlope` est branché dans `IsSteepSlopeAhead`, `POIArrivalRadius` et le
focus `TravelToPOI` dans `SelectNextPOI`, et `VehicleExitPoint` dans
`PlacePawnBesideVehicle` après chaque sortie de véhicule. Tests portables
verts ; comportement en jeu non vérifié ici. Nettoyage v1.11.1 :
`HorizontalDistance` et `YawFromTo`, jamais appelés en production, ont été
retirés.

## 6. Passe 2 (v2.2.0) — choix du POI, atterrissage sur toit et dispersion

- **Score de POI** : `LandingSpotScore(Loot, bNamed, Bots, Squadmates)` =
  `Loot × (bNamed ? 1,6 : 1) / (1 + 1,35 × Bots + 2 × Squadmates)`. Les
  grandes villes nommées passent devant les petits coins, la foule et les
  coéquipiers déjà placés font baisser le score. Le manager marque les noms
  dans `GatherLandingSpots` et `AssignLandingSpots` répartit les bots
  CustomBots et natifs avec ce score (les joueurs restent prioritaires) ;
  `enabled: false` garde l'ancien tirage.
- **Toit ou sol** : le manager trace vers le haut au-dessus des points de
  butin des 40 meilleurs spots (`bHasRoof`, `RoofPoint`) ; le contrôleur
  reçoit `SetLandingSpot(..., bLandOnRoof, RoofPoint)`. `ShouldLandOnRoof`
  choisit le toit de façon déterministe (hash graine + index, environ 72 %)
  quand le POI en a un ; au saut, la cible est le toit puis la descente
  passe par `BreakDownFromRoof` pour rejoindre le butin, sinon la cible est
  le spot au sol.
- **Dispersion** : `LandingSpreadOffset(Seed, BotIndex, Radius)` répartit les
  bots dans une couronne de 0,15 à 0,70 rayon (réduite sur toit) autour du
  point de saut, pour qu'aucun bot n'atterrisse collé à un autre ; la
  séparation douce reste active au sol.
- **Tempête** : `IsLootInStorm(Location, Center, Radius, bNeedsRotation)`
  abandonne le butin hors zone (`> 0,95 × rayon`) ou pendant la rotation ;
  la stagnation étagée 1,5 / 2 / 2,5 s et l'abandon de cible à 3,5–5 s sont
  couverts par `TestPass2ResourcesLootSquad`.
