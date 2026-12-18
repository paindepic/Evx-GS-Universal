# 06 — Build fight : bibliothèque de patterns et boucle de combat (v2.9.0)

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
| 9 | `retreat_box` | Boîte complète : 4 murs + toit (cône ou toit plat) au niveau 1, sol existant, ni rampe ni plancher. |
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

## 4. Matériaux tactiques

`ChooseBuildMaterial(Bois, Brique, Métal, Coût, Pression, EnnemiLoin,
EnnemiLourdementArmé)` lit la pression `EBuildMaterialPressure` :

- **`FastExchange`** (pompe au contact, distance ≤ 450 uu, rechargement) :
  le **bois** reste prioritaire dès 30 pièces ; sous 30, la **brique**
  (pierre) puis le **métal** prennent le relais si leur stock atteint 30 ;
  sinon le premier matériau qui paie le coût suffit ;
- **`Sustained`** (pression normale) : le bois reste prioritaire ; contre un
  ennemi loin (≥ 1 500 uu) ou lourdement armé, le bois sous 60 pièces cède la
  place à la brique puis au métal ;
- **`Heavy`** (gros dégâts récents ≥ 35, pièce proche à 60 PV ou moins, ou
  tir subi à 60 PV ou moins, depuis le haut ou sous un ennemi au-dessus) : le
  **métal** (matériau solide) passe devant, puis la **brique**, puis le bois ;
- dans tous les cas, le choix reste dans les quantités réellement
  disponibles : un matériau sous le coût d'une pièce n'est jamais choisi ;
- sans matériau payable (`-1`), le bot ne lance pas le pattern et garde le
  combat au sol.

Les seuils de récolte existants (`MaterialHarvestTarget`, seuil de 30 par
type, `NeedsMaterials`, `MostNeededMaterial`) sont conservés. Le matériau
choisi est passé à `StartBuildingQueue` (`PreferredMaterial`) et déduit par
`BuildPiece` comme pour les autres pièces.

## 5. Boucle de combat en construction (v2.9.0)

La décision pure `ChooseBuildFightMode(Situation, Combat, Style,
BoxHealth, TriggerDistance)` rend un mode à chaque tick : `None`, `Rush`,
`Defense`, `Height`, `Edit`, `Repair` ou `Fallback` (repli). Elle lit la
distance, les PV, le bouclier, les matériaux payables, l'arme tenue, le temps
depuis le dernier tir, le temps depuis le dernier dégât, l'auteur du dégât, la
pièce bloquante, le niveau de hauteur atteint, le toit ou l'intérieur, les
dégâts récents, le rechargement, les tirs venant du haut et le style du bot.
`ChooseBuildFightLoop` en sort la décision de tick : tir (`bShoot`), pièce
(`bBuildPiece`, `Pattern`), saut (`bJump`), strafe (`bStrafe`,
`StrafeInterval`), prise de hauteur (`bTakeHeight`), descente (`bDescend`),
édition (`bEdit`, `bEditOwnCone`), repose (`bRestore`), réparation
(`bRepair`), casse de pièce adverse (`bBreakEnemyPiece`), soin (`bHeal`),
cône de contact (`bConeRequired`), matériau tactique (`MaterialKind`),
espacement des tirs (`ShotSpacing`), délai de réflexion (`ThinkDelay`) et
écart maximal entre actions (`MaxActionGap`, 0,35 s). Les six techniques
avancées de la v2.9.0 utilisent les mêmes 7 modes, les mêmes 18 patterns et
la même file de poses :

Ordre de priorité des modes :

1. `None` hors de la portée `buildFightTriggerDistance` ou sans ennemi connu.
2. `Edit` pour reposer un mur ou un cône édité dès qu'un tir est parti au
   travers.
3. `Repair` pour réparer une pièce alliée endommagée sous tir, si le style a
   `RepairDamaged` et qu'un matériau peut payer une pièce.
4. `Edit` pour ouvrir une fenêtre dans son propre mur ou son propre cône, ou
   pour casser un mur, une rampe ou un cône adverse qui bloque ou qui rush.
5. `Height` de retake sur un ennemi au-dessus, hors intérieur, hors
   critique, avec du matériau payable et sous le plafond de 3 niveaux.
6. `Defense` à 40 PV ou moins, sans bouclier (même à 100 PV), ou dès que le
   bot est touché (dégâts du même ennemi depuis moins de 2 s).
7. `Rush` du style cône et édition au contact (700 uu ou moins).
8. `Height` au fusil ou au sniper, pour le style rush même à la pompe,
   ennemi au-dessus ou distance suffisante (450 uu), hors intérieur et hors
   toit, sous le plafond de 3 niveaux.
9. `Rush` à la pompe, au contact, ou contre un ennemi qui rush.
10. `Fallback` sans matériau payable ou hors des cas précédents.

Rôles de style (`BuildStyleRole`, dérivé de la graine) :

- **`Box`** : sous le feu, pose ou tient `RetreatBox` et tire depuis la
  boîte ; la boîte à 40 PV ou sans bouclier reste prioritaire pour tous les
  styles.
- **`Rush`** : monte `RushRampWallRamp` à la hauteur (même à la pompe) puis,
  au sommet ou au contact à 450 uu ou moins, redescend pour finir à la pompe
  sans nouvelle rampe.
- **`ConeEdit`** : joue le contact (mode `Rush` à 700 uu ou moins), pose
  `ConeOnSelf` sous le feu et, au contact, finit avec le cône et l'arme sans
  nouvelle rampe.

Techniques avancées (v2.9.0, décidées par les rôles et modes existants) :

- **Tunnel** (`bTunnel`) : le style `Rush` en mode `Defense` sous le feu, non
  critique, hors intérieur, pose un pas de tunnel (`BuildTunnelCoverStep`) :
  murs latéraux droit et gauche, toit (cône) au niveau 1, mur avant et rampe
  avant, puis pousse et saute. La file de poses reste la même et le plafond
  de hauteur s'applique.
- **Box fight** (`RetreatBox`, `bBoxExit`) : la boîte est complète (4 murs +
  toit cône ou toit plat au niveau 1, sol existant, sans rampe ni plancher).
  Sous le feu, la fenêtre d'édition du mur avant s'ouvre pour tirer puis la
  pièce est reposée. Boîte fermée, santé revenue et mode hors `Defense` :
  `bBoxExit` ouvre le mur avant (`WallWindowEdit`) et pousse vers la sortie
  (`bDescend`) pour ressortir proprement.
- **Retake hauteur** (`bRetakeHeight`, `ClimbDelay`) : sur un ennemi au-dessus
  ou des tirs venant du haut, le mode `Height` pose un pas de retake
  (`BuildRetakeHeightStep`) : rampe et mur au niveau courant, cône sous les
  pieds au même niveau, cône de protection au-dessus de la tête au niveau
  suivant si le plafond de 3 niveaux le permet. Le délai d'escalade est de
  0,10 s au fusil et 0,14 s à la pompe, toujours sous 0,4 s.
- **Cônes de protection** (`bOverheadCone`) : quand l'ennemi est plus haut ou
  que les tirs viennent du haut, un cône sur soi (`ConeOnSelf`) part avant le
  tir ; la gâchette reste retenue tant que le cône monte, puis le tir repart
  dès que la ligne est libre (ou après l'édition du cône propre).
- **Murs latéraux** (`bSideWall`, `SideWallOrientation`) : un mur latéral sur
  le côté exposé (`BuildSideWallStep`, orientation 1 à droite ou 3 à gauche,
  selon la graine du style) est ajouté à la file pendant un rechargement,
  pendant le soin en boîte et lors d'un déplacement à découvert en `Rush` ou
  `Height`. Le tunnel et le retake ont déjà leurs protections et ne doublent
  pas le mur latéral.
- **Matériau tactique** (`MaterialKind`) : `ChooseBuildMaterial` lit la
  pression (`FastExchange`, `Sustained`, `Heavy`) et les stocks réels. Un
  échange rapide garde le bois, de gros dégâts prennent le métal puis la
  brique puis le seul bois payable, et un stock sous le coût d'une pièce ne
  est jamais choisi.

Règles de la boucle :

- **Tir espacé, construction libre** : `bShoot` exige une ligne de vue, une
  arme utilisable, aucun allié sur la ligne (`AllyInLineOfFire`) et
  `TimeSinceLastShot >= ShotSpacing` (pompe 0,12 s, fusil 0,20 s, sniper
  0,24 s, autre 0,16 s). La construction n'attend jamais cet espacement :
  elle démarre dès qu'un matériau est payable. Seul le cône de contact,
  obligatoire avant le tir, passe avant la salve.
- **Reprise du tir** : `RangeAttack` garde la réaction de tir d'une cible du
  build fight cachée moins de 2,5 s derrière une rampe, un mur ou une
  fenêtre ;
  le tir repart dès que la ligne de vue revient, à la cadence de l'arme.
- **Cadence par arme** : pompe, strafe 0,24 à 0,28 s et saut ; fusil, strafe
  0,32 s et rampe pour tirer depuis le haut ; sniper, strafe 0,38 s et tour
  défensive ; autre, strafe 0,30 s. Tous les délais restent sous 0,4 s :
  décision 0,05 à 0,12 s, cooldown de pattern 0,10 à 0,28 s, déplacement
  0,05 à 0,30 s, action 0,10 à 0,28 s, délai de repose 0,10 s et garde-fou
  `CustomBuildFightLastActionAt` à 0,35 s.
- **Défense sous feu** : le mode `Defense` pose un mur, une rampe ou la boîte
  de retraite, saute, strafe et ne perd pas sa cible ; une pièce fissurée
  passe en `Repair`, une pièce détruite est remplacée par la file de défense
  ou le mur défensif existant dans la même case. À 40 PV ou sans bouclier
  avec un soin utile, `bHeal` confie la boîte et le soin à la retraite
  critique, qui se met en boîte dans toutes les phases avec du bois, soigne
  sous couvert puis rend la main au combat. Sans bois, la fuite est bornée à
  2 s : le bot ne fuit pas indéfiniment et n'abandonne pas un ennemi à portée.
- **Hauteur et replacement** : `Height` monte une rampe, une tour ou le rush
  selon le rôle du style, plafonné à `MaxBuildHeightLevels` (3 niveaux,
  384 uu par niveau, 1 152 uu) ; au contact à moins de 450 uu avec un niveau
  pris, `bDescend` pousse vers l'ennemi pour finir à la pompe. En intérieur
  ou sous un toit, les rampes sont exclues : murs, plafond et cônes seulement.
- **Édition pour tirer** : un mur propre ou un cône propre qui bloque la
  ligne déclenche `Edit` (mur par `CustomBotsWallEditTick`, cône par
  `EditOwnCone` avec la classe `RoofA` ; un cône propre n'est pas retiré si
  cette classe manque). La pièce éditée est reposée avant le tir suivant
  (`NextCustomBuildFightRestoreAt`, 0,10 s) : dès qu'un tir part à travers
  elle, `RestoreEditedWall` remet la classe solide d'origine avec la même
  équipe. Les fenêtres de build fight sautent le long cooldown de repos et
  rouvrent au plus vite. Un cône (`RoofC`/`RoofS`), une rampe
  (`StairW`/`StairS`) ou un mur adverse bloquant est édité par
  `EditEnemyCone`, `EditEnemyRamp` ou l'édition de mur existante, au lieu de
  reculer.
- **Cône et anti-rush** : au contact (≤ 300 uu), un cône sur l'ennemi ou sur
  soi part avant le premier tir (`ConeOnEnemy` prioritaire si le style l'a) ;
  il est retenté après 2 s ou si l'ennemi s'éloigne à plus de 420 uu. En
  hauteur, le cône au-dessus de la tête est reposé après 2 s de menace ou
  quand la menace disparaît. Une rampe, un cône ou un mur adverse qui rush
  est édité ou cassé au lieu de reculer.
- **Fin d'échange** : ennemi mort, fui ou hors de portée, ou mode `None` :
  `CustomBotsResetBuildFight` vide la file, relâche la gâchette et arrête
  toutes les actions de build fight ; le bot reprend le butin, la rotation ou
  l'objectif de manche en cours, sans pièce posée après le combat.
- **Stabilité** : `ReplaceBuildingActor`, `NeedsRepair` et `RepairBuilding`
  gardent leurs gardes d'existence et de style ; la hauteur de chaque pièce
  est vérifiée (`CanPlaceAtBuildLevel`), une pièce occupée ou refusée vide la
  file et prend le pattern suivant du style (`NextBuildStyleSlot`), et une
  file sans progrès depuis plus de 0,3 s est abandonnée de la même façon.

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
  `RampBack`, `RampLeft`), plancher, toit plat et cône. La   grille vérifie la
  case, le support et le coût avant chaque pose ; une pièce occupée, sans
  support ou dans un allié n'est pas posée. Le matériau préféré vient de
  `Loop.MaterialKind` (`ChooseBuildMaterial`).
- **Hauteur** : chaque pièce passe par `CanPlaceAtBuildLevel(niveau,
  maxRampFloors)` (niveaux 0 à 2, 384 uu par niveau, 1 152 uu au maximum) et
  `BuildPiece` refuse tout niveau hors limites ; le plafond est aussi borné
  par `CustomBuildFightHeightLevel`.
- **Sûreté des poses** : `IsPiecePlaceClear` refuse une pièce dans la cellule
  ou sur le bord d'un coéquipier (bots et joueurs), exige un sol à moins de
  50 uu sous un mur ou une rampe de niveau 0, laisse le support des niveaux
  supérieurs à la grille structurelle (ou à une trace sous la pièce quand la
  grille n'est pas disponible), puis `BuildPiece` revérifie le niveau, la
  grille et les accesseurs natifs. Une pièce occupée, refusée ou une case
  indisponible vide la file et passe au pattern suivant du style.
- **Techniques avancées** : `bTunnel` remplace le pas du pattern par
  `BuildTunnelCoverStep`, `bRetakeHeight` par `BuildRetakeHeightStep` au
  niveau courant (`CustomBuildFightHeightLevel`) avec `Loop.ClimbDelay`, et
  `bSideWall` ajoute en tête de file un descripteur `WallRight` ou `WallLeft`
  (`BuildSideWallStep`). Un cône de contact ou de protection met
  `bCustomBuildFightConeBuilding` et retient la gâchette tant que sa file
  n'est pas finie ; `bCustomBuildFightOverheadConePlaced` est retenu 2 s
  sous la menace. La fin du pas `RetreatBox` note
  `bCustomBuildFightBoxClosed` ; `bBoxExit` ouvre le mur avant par
  `EditWallWindow` et pousse pour sortir. Les dégâts récents
  (`CustomBuildFightRecentDamage`) et une pièce propre à 60 PV ou moins
  donnent la pression `Heavy` ; le rechargement (`ReloadIndex`,
  `ReloadUntil`) et les tirs de l'attaquant au-dessus donnent
  `FastExchange` ou `bFireFromAbove`.
- **File** : `CustomBotsBuildFightNextPattern` note le prochain pattern du
  style (`NextBuildStyleSlot`), vide la file et refixe la décision à 0,04 s ;
  une file sans progrès depuis plus de 0,3 s est abandonnée de la même façon,
  et une boîte encore en recharge laisse la place au pattern suivant.
- **Déplacement** : après chaque beat, le bot pousse (`Push`) ou saute et
  pousse (`PushJump`) pendant la fenêtre du pas (0,05 à 0,30 s) ; `RangeAttack`
  continue de tirer. Le strafe et le saut de la boucle prennent le relais
  quand la vue est masquée ou qu'une file s'écoule.
- **Édition de mur** : `CustomBotsWallEditTick` ouvre la fenêtre ou le
  triangle dans `AllPlayerBuildableClasses` ; le mur ou le cône édité est
  reposé immédiatement en pièce pleine dès le premier tir, avant le tir
  suivant (`RestoreEditedWall`). L'action `EditWallWindow` du build fight
  vide la file en cours et saute le cooldown de repos pour rouvrir vite.
- **Édition d'un cône ou d'une rampe adverse** : la pièce bloquante est
  remplacée via `ReplaceBuildingActor` (type 1 avec la classe éditée
  correspondante si elle existe dans `AllPlayerBuildableClasses`, sinon type 2
  pour ouvrir le passage). Seuls `RoofC`/`RoofS` et `StairW`/`StairS` sont
  édités ; l'équipe de la pièce est conservée. Un cône propre n'est jamais
  retiré si la classe `RoofA` manque.
- **Réparation** : une pièce alliée proche et endommagée est réparée via
  `NeedsRepair` puis `RepairBuilding` avec le coût d'une pièce déduit des
  matériaux du bot, uniquement sous tir et avec un matériau payable ; les
  index natifs manquants font sortir l'action sans erreur.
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
  matériaux tactiques (bois en échange rapide, brique ou métal sous pression,
  stocks réellement payables), plafonds de hauteur et helpers de rush ;
- `TestBuildPatternLibrary` : les 10 000 combinaisons (validité, unicité,
  répartition commune/rare/épique, présence des 18 types), les styles de
  24 bots (boîte, rush, cône, actions, ordre et combinaisons distincts),
  la variété des choix dans une même situation, et le choix par situation
  (boîte à 40 PV ou sans bouclier, mur/cône/rampe bloquant, mur édité,
  réparation, rush pompe, ennemi surélevé, contact, matériau de secours) ;
- `TestBuildFightCombat` : les sept modes, la cadence pompe/fusil, la pose du
  cône de contact avant le tir, l'espacement des tirs sans retard de
  construction, la défense à 40 PV ou sans bouclier, le saut et le strafe
  sous feu, la réparation, l'édition de son mur et de son propre cône, la
  repose après le tir, l'édition des pièces adverses (mur, rampe, cône)
  contre un rush, l'intérieur et le toit sans rampes, le plafond de hauteur,
  la descente au contact, le repli sans matériaux, l'interdiction de tir sans
  ligne de vue, sans arme ou sur un allié, et l'enchaînement complet
  cône → tir → défense → édition → repose → anti-rush ;
- `TestBuildFightHardening` : plafond de hauteur (`CanPlaceAtBuildLevel`),
  rôles de style (`Box`, `Rush`, `ConeEdit`) et trois patterns différents
  dans la même situation, hauteur puis fin à la pompe du style rush, contact
  du style cône et édition, boîte et soin à 40 PV ou sans bouclier puis
  retour au combat, arrêt complet en fin d'échange, espacement des tirs sans
  retard de construction et plafond de 0,4 s pour tous les délais ;
- `TestBuildFightAdvanced` : boîte complète (4 murs + toit cône ou toit plat
  au niveau 1, sans rampe ni plancher), sortie de boîte par édition du mur
  avant et poussée, tunnel du style rush (murs latéraux, toit, mur et rampe
  avant, plafond respecté), cône de protection avant tir quand l'ennemi est
  au-dessus ou que les tirs viennent du haut puis tir dès la ligne libre,
  retake hauteur (rampe, mur, cône sous les pieds, cône au-dessus selon le
  plafond, refus des niveaux hors limite, délai d'escalade borné), murs
  latéraux au rechargement et au soin en boîte, matériau tactique (bois en
  échange rapide, métal puis brique puis bois payable en gros dégâts, refus
  des stocks sous le coût) ;
- `TestLoad100Bots` : 100 bots sur 1 800 ticks avec le cerveau, le choix de
  pattern et la boucle de buildfight à chaque tick, les trois rôles de style,
  moyenne sous 0,05 ms par tick, p99 et max sous le budget de 15 ms. Run
  final : 180 000 mises à jour cerveau, tick moyen 0,0081 ms, p99 0,0114 ms,
  max 0,0320 ms, budget 15 ms, 0 report. Le résultat final est reporté au
  CHANGELOG.

Non vérifié en jeu : la pose réelle des quatre orientations de rampe, la
boîte complète avec toit cône ou toit plat, la tour, le plafond, le cône sur
l'ennemi, les éditions de mur, de cône propre et de cône/rampe adverses, la
réparation sous tir, la repose immédiate après tir, la descente de rampe au
contact, la sortie de boîte, le tunnel, le retake hauteur, les cônes de
protection, les murs latéraux, le matériau tactique, le retour au combat
après soin, la reprise de tir après masquage par sa propre pièce et le
ressenti du build fight demandent un boot Windows/Fortnite.
