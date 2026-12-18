# 06 — Build fight : bibliothèque de patterns et boucle de combat (v2.7.0)

> [!WARNING]
> **Projet en bêta — en construction et en test. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Code : `CustomBotsBuildFight.h/.cpp` (bibliothèque et décisions pures) et
l'exécuteur `CustomBotsBuildFightTick` du contrôleur
(`CoreAthenaBotController.cpp`). Paramètres : section `combat` de
`bots_config.json`.

## 1. Principe

Chaque bot reçoit une **graine à sa création** (`BuildSeedForBot(BotIndex,
BuildSeed)` : l'octet bas est l'emplacement du bot, le reste vient de la graine
de manche). La bibliothèque définit **18 patterns** et **10 000 combinaisons**
déterministes, réparties en **communes (environ 70 %)**, **rares (environ
22 %)** et **épiques (environ 8 %)**. Une combinaison fixe le pattern, la face,
le côté, le niveau, l'ordre et le timing ; toutes les fonctions sont pures,
sans allocation et sans appel moteur.

Chaque bot tire de sa graine et de son index un **style** (`BuildStyleForBot`)
composé d'un sous-ensemble ordonné de **14 à 16 patterns**. Un style garde
toujours une **boîte**, un **rush**, un **cône** et les actions
d'édition/repose/réparation. Deux bots n'ont ni le même ordre ni les mêmes
combinaisons. Les pièces restent posées par le **placement natif** du
contrôleur (`StartBuildingQueue` / `TickBuildingQueue`), coûtent des
**matériaux** et peuvent être détruites comme celles des joueurs.

## 2. Les 18 patterns

Les builders purs portent le nom du pattern (`BuildRetreatBoxPattern`,
`BuildSlowEnemyPattern`, etc.). Le cône reste toujours en dernier dans un
même enchaînement pour que la grille structurelle le soutienne.

| # | Pattern | Pièces et action |
| --- | --- | --- |
| 0 | `simple_wall` | Mur simple devant le bot, face avant. |
| 1 | `wall_ramp` | Double mur-rampe : mur avant puis rampe dans la même case. |
| 2 | `ramp_to_enemy` | Rampe simple vers l'ennemi. |
| 3 | `ramp_up` | Rampe vers le haut, 1 à 2 niveaux, plafond de 3 niveaux. |
| 4 | `ramp_return` | Rampe en retour, orientée vers l'arrière. |
| 5 | `ceiling_block` | Plafond au-dessus de la case pour bloquer un ennemi surélevé. |
| 6 | `floor_under` | Plancher sous soi. |
| 7 | `cone_on_self` | Cône 1×1 sur soi, placé après les murs. |
| 8 | `cone_on_enemy` | Cône sur la case de l'ennemi au contact. |
| 9 | `retreat_box` | Boîte de retraite : 4 murs + rampe ou cône au sommet. |
| 10 | `defensive_tower` | Tour défensive : mur, rampe, plancher, mur. |
| 11 | `rush_ramp_wall_ramp` | Rush continu rampe-mur-rampe, 2 à 3 niveaux, plafond respecté. |
| 12 | `wall_window_edit` | Édition d'un mur pour ouvrir une fenêtre de tir. |
| 13 | `enemy_cone_edit` | Édition d'un cône adverse bloquant la ligne. |
| 14 | `enemy_ramp_edit` | Édition d'une rampe adverse bloquante. |
| 15 | `restore_edited_wall` | Repose immédiate du mur édité en défense. |
| 16 | `repair_damaged` | Réparation d'une pièce endommagée sous tir. |
| 17 | `slow_enemy` | Mur entre le bot et l'ennemi, puis rampe latérale. |

## 3. Choix selon la situation (`ChooseBuildPattern`)

Ordre des tests :

1. phase `None` sans rush pompe, matériaux sous `buildFightMinMaterials`, ou
   ni arme ni dégâts récents : pas d'engagement ;
2. distance au-delà de la portée (`buildFightTriggerDistance` ×
   `0,55 + 0,045 × agression`, × 1,25 si le bot est touché, plafonnée à 18 m
   pour un ennemi non visible) : pas d'engagement ;
3. **actions immédiates** : mur édité ouvert et bot touché ou critique →
   repose immédiate ; cône adverse, rampe adverse ou mur bloquant à portée →
   édition correspondante ; pièce endommagée proche et bot touché →
   réparation ;
4. **boîte de retraite** à 40 PV ou moins, ou sans bouclier en combat ;
5. **ennemi au-dessus ou hauteur > 250 uu** : tour défensive s'il est loin,
   sinon plafond, puis rampe vers le haut ;
6. **contact (≤ 260 uu)** : cône sur l'ennemi, ralentissement, double
   mur-rampe ;
7. **toit ou pente > 0,30** : plancher sous soi, puis mur simple ;
8. **arme tenue ou rush pompe** : rush rampe-mur-rampe ;
9. **touché ou ennemi qui rush** : ralentissement, double mur-rampe, mur
   simple ;
10. **hauteur > 100 uu** : rampe vers le haut, tour défensive ;
11. **ennemi loin (≥ 1 800 uu) ou sniper tenu** : tour défensive, rampe vers
    le haut ;
12. **intérieur** : double mur-rampe, plafond, rampe en retour ;
13. **distance moyenne (≤ 600 uu)** : double mur-rampe, rampe vers l'ennemi,
    cône sur l'ennemi ;
14. repli selon l'ordre préféré du style du bot (rampe vers l'ennemi, mur
    simple, ralentissement, rampe vers le haut, rampe en retour, cône sur
    soi).

Le tirage `Roll` et le compteur de patterns font varier le choix entre les
candidats du style quand la situation n'impose pas une priorité stricte. La
graine fixe le style et les combinaisons, donc deux bots ne construisent pas
pareil dans la même situation.

## 4. Matériaux

`ChooseBuildMaterial(Bois, Pierre, Métal, Coût, EnnemiLoin, EnnemiLourdementArmé)` :

- le **bois** est prioritaire dès qu'il atteint le seuil de 30 pièces et le
  coût d'une pièce ;
- **pierre** puis **métal** prennent le relais quand le bois manque, ou quand
  l'ennemi est loin (≥ 1 500 uu) ou lourdement armé et que le bois est sous
  60 pièces ;
- sous **30 pièces** d'un matériau, le bot change de matériau ; s'il reste de
  quoi payer une pièce avec un autre matériau sous 30, il construit avec ;
- sans matériau payable (`-1`), il ne lance pas le pattern et garde le combat
  au sol.

Les seuils de récolte existants (`MaterialHarvestTarget`, seuil de 30 par
type, `NeedsMaterials`, `MostNeededMaterial`) sont conservés. Le matériau
choisi est passé à `StartBuildingQueue` (`PreferredMaterial`) et déduit par
`BuildPiece` comme pour les autres pièces.

## 5. Boucle de combat en construction (v2.7.0)

La décision pure `ChooseBuildFightMode(Situation, Combat, Style,
BoxHealth, TriggerDistance)` rend un mode à chaque tick : `None`, `Rush`,
`Defense`, `Height`, `Edit`, `Repair` ou `Fallback` (repli). Elle lit la
distance, les PV, le bouclier, les matériaux payables, l'arme tenue, le temps
depuis le dernier tir, le temps depuis le dernier dégât, l'auteur du dégât, la
pièce bloquante, le niveau de hauteur atteint, le toit ou l'intérieur et le
style du bot. `ChooseBuildFightLoop` en sort la décision de tick : tir
(`bShoot`), pièce (`bBuildPiece`, `Pattern`), saut (`bJump`), strafe
(`bStrafe`, `StrafeInterval`), prise de hauteur (`bTakeHeight`), descente
(`bDescend`), édition (`bEdit`, `bEditOwnCone`), repose (`bRestore`),
réparation (`bRepair`), casse de pièce adverse (`bBreakEnemyPiece`), soin
(`bHeal`), cône de contact (`bConeRequired`) et espacement des constructions
(`BuildSpacing`).

Ordre de priorité des modes :

1. `None` hors de la portée `buildFightTriggerDistance` ou sans ennemi connu.
2. `Edit` pour reposer un mur ou un cône édité dès qu'un tir est parti au
travers.
3. `Repair` pour réparer une pièce alliée endommagée sous tir, si le style a
   `RepairDamaged` et qu'un matériau peut payer une pièce.
4. `Edit` pour ouvrir une fenêtre dans son propre mur ou son propre cône, ou
   pour casser un mur, une rampe ou un cône adverse qui bloque ou qui rush.
5. `Defense` à 40 PV ou moins, sans bouclier avec moins de 100 PV, ou dès
   que le bot est touché (dégâts du même ennemi depuis moins de 2 s).
6. `Height` au fusil ou au sniper, ennemi au-dessus ou distance suffisante,
   hors intérieur et hors toit, sous le plafond de 3 niveaux.
7. `Rush` à la pompe, au contact, ou contre un ennemi qui rush.
8. `Fallback` sans matériau payable ou hors des cas précédents.

Règles de la boucle :

- **Tir continu** : `bShoot` exige une ligne de vue, une arme utilisable et
  aucun allié sur la ligne (`AllyInLineOfFire`) ; le tir reste exécuté par
  `RangeAttack` et `FireShot`, jamais par un chemin parallèle. Une pièce ne
  peut pas annuler une rafale : elle part entre deux rafales, quand
  `TimeSinceLastShot >= BuildSpacing` (pompe 0,12 s, fusil 0,20 s, sniper
  0,24 s, autre 0,16 s). Seul le cône de contact, obligatoire avant le tir,
  passe avant la salve.
- **Cadence par arme** : pompe, strafe 0,24 à 0,30 s, saut et rush ; fusil,
  strafe 0,45 s et rampe pour tirer depuis le haut ; sniper, strafe 0,55 s
  et tour défensive.
- **Défense sous feu** : le mode `Defense` pose un mur, une rampe ou la boîte
  de retraite (à 40 PV ou sans bouclier), saute, strafe et ne perd pas sa
  cible ; une pièce fissurée passe en `Repair`, une pièce détruite est
  remplacée par la file de défense ou le mur défensif existant dans la même
  case. Le soin sous 40 PV reste porté par la retraite critique existante.
- **Hauteur et replacement** : `Height` monte une rampe, une tour ou le rush
  selon le style, plafonné à `MaxBuildHeightLevels` (3 niveaux, 1 152 uu) ;
  au contact à moins de 450 uu avec un niveau pris, `bDescend` pousse vers
  l'ennemi pour finir à la pompe. En intérieur ou sous un toit, les rampes
  sont exclues : murs, plafond et cônes seulement.
- **Édition pour tirer** : un mur propre ou un cône propre qui bloque la
  ligne déclenche `Edit` (`CustomBotsWallEditTick` pour le mur, action
  `EditOwnCone` pour le cône, classe `RoofA` si elle existe, sinon retrait
  type 2). Dès qu'un tir part à travers la pièce éditée, `RestoreEditedWall`
  repose la classe solide d'origine avec la même équipe. Un cône, une rampe
  ou un mur adverse bloquant est édité par `EditEnemyCone`, `EditEnemyRamp`
  ou l'édition de mur existante.
- **Cône et anti-rush** : au contact (≤ 300 uu), un cône sur l'ennemi ou sur
  soi part avant le premier tir (`ConeOnEnemy` prioritaire si le style l'a) ;
  il est retenté après 2 s ou si l'ennemi s'éloigne à plus de 420 uu. Une
  rampe, un cône ou un mur adverse qui rush est édité ou cassé au lieu de
  reculer.
- **Stabilité** : chaque action a son cooldown (0,25 à 0,45 s) et les appels
  `ReplaceBuildingActor`, `NeedsRepair`, `RepairBuilding` gardent les gardes
  d'existence et de style.

## 6. Exécution dans le contrôleur

- `CustomBotsBuildFightTick(Now, bHeadingForSafeZone)` est appelé dans `Tick`
  après `CustomBotsWallEditTick`, avant la chaîne d'actions et `RangeAttack`.
  La boucle de mode, de strafe, de saut et d'édition tourne à chaque tick,
  y compris pendant qu'une file de construction du build fight se vide.
- Une file lancée par le build fight (`bCustomBuildFightQueue`) n'est jamais
  bloquante : `Tick` continue vers `RangeAttack`, `TickBuildingQueue` ne
  coupe pas le déplacement et ne vide pas la file si le bot sort de la case
  en strafant, et le bot construit tout en gardant sa cible. Les autres
  files (turbo-build, mur défensif, boîte) gardent leur comportement
  bloquant d'origine.
- Chaque beat convertit ses pièces en `FCoreAthenaBotBuildDescriptor` :
  murs et rampes avec les quatre orientations (`RampForward`, `RampRight`,
  `RampBack`, `RampLeft`), plancher, toit plat et cône. La grille vérifie la
  case, le support et le coût avant chaque pose ; une pièce occupée, sans
  support ou dans un allié n'est pas posée. Le matériau préféré vient de
  `ChooseBuildMaterial`.
- **Hauteur** : le rush rampe-mur-rampe est plafonné par
  `MaxRushRampLevelsForBuild(maxRampFloors)` (1 à 3 niveaux, 384 uu par
  niveau, 1 152 uu au maximum) et par `CustomBuildFightHeightLevel`.
- **Déplacement** : après chaque beat, le bot pousse (`Push`) ou saute et
  pousse (`PushJump`) pendant la fenêtre du pas ; `RangeAttack` continue de
  tirer. Le strafe et le saut de la boucle prennent le relais quand la vue
  est masquée ou qu'une file s'écoule.
- **Édition de mur** : `CustomBotsWallEditTick` ouvre la fenêtre ou le
  triangle dans `AllPlayerBuildableClasses` ; le mur ou le cône édité est
  reposé immédiatement en pièce pleine dès le premier tir ou dès que le bot
  est touché ou critique.
- **Édition d'un cône ou d'une rampe adverse** : la pièce bloquante est
  remplacée via `ReplaceBuildingActor` (type 1 avec la classe éditée
  correspondante si elle existe dans `AllPlayerBuildableClasses`, sinon type 2
  pour ouvrir le passage). L'équipe de la pièce est conservée.
- **Réparation** : une pièce alliée proche et endommagée est réparée via
  `NeedsRepair` puis `RepairBuilding` avec le coût d'une pièce déduit des
  matériaux du bot, uniquement sous tir et avec un matériau payable.
- **Combat en saut** et **sniper posté** restent actifs : le sniper reste en
  place sur une tour défensive visible à distance ; les sauts de combat
  gardent leur cadence et leur erreur de visée en l'air.
- **Aucun hook ni polling** : l'exécuteur est appelé depuis le `Tick`
  existant du contrôleur, sous `WITH_SERVER_CODE`, sans nouvelle API
  versionnée. Les nouveaux chemins n'ajoutent aucun nom propre à une version
  et n'utilisent que des accesseurs déjà partagés par 10.40, 12.41, 13.40 et
  14.60 (14.30 comme proxy SDK de 14.60).

## 7. Vérification

Le test portable unique (`tools/tests/custombots/run_tests.sh`) couvre :

- `TestBuildFight` : chaque builder pur (pièces, faces, niveaux, actions),
  matériaux (bois prioritaire, relais pierre/métal, changement sous 30),
  plafonds de hauteur et helpers de rush ;
- `TestBuildPatternLibrary` : les 10 000 combinaisons (validité, unicité,
  répartition commune/rare/épique, présence des 18 types), les styles de
  24 bots (boîte, rush, cône, actions, ordre et combinaisons distincts),
  la variété des choix dans une même situation, et le choix par situation
  (boîte à 40 PV ou sans bouclier, mur/cône/rampe bloquant, mur édité,
  réparation, rush pompe, ennemi surélevé, contact, matériau de secours) ;
- `TestBuildFightCombat` : les sept modes, la cadence pompe/fusil, la pose du
  cône de contact avant le tir, la construction entre deux rafales, la
  défense à 40 PV ou sans bouclier, le saut et le strafe sous feu, la
  réparation, l'édition de son mur et de son propre cône, la repose après le
  tir, l'édition des pièces adverses (mur, rampe, cône) contre un rush,
  l'intérieur et le toit sans rampes, le plafond de hauteur, la descente au
  contact, le repli sans matériaux, l'interdiction de tir sans ligne de vue,
  sans arme ou sur un allié, et l'enchaînement complet cône → tir → défense →
  édition → repose → anti-rush ;
- `TestLoad100Bots` : 100 bots sur 1 800 ticks avec le cerveau, le choix de
  pattern et la boucle de buildfight à chaque tick, moyenne sous 0,05 ms par
  tick, p99 et max sous le budget de 15 ms. Run final : 180 000 mises à jour
  cerveau, tick moyen 0,0088 ms, p99 0,0200 ms, max 0,1192 ms, budget 15 ms,
  0 report.

Non vérifié en jeu : la pose réelle des quatre orientations de rampe, la
boîte avec rampe ou cône, la tour, le plafond, le cône sur l'ennemi, les
éditions de mur, de cône propre et de cône/rampe adverses, la réparation sous
tir, la repose immédiate après tir, la descente de rampe au contact et le
ressenti du build fight demandent un boot Windows/Fortnite.
