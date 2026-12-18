# 06 — Build fight : bibliothèque de patterns et boucle de combat (v2.11.0)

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

## 5. Boucle de combat en construction (v2.10.0)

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
la même file de poses. La v2.10.0 ajoute le profil de combat par rôle
(`FBuildStyleCombatProfile`, `BuildStyleCombatProfile(Role, Seed)`) et les
décisions pures de combat en construction (fenêtre d'attaque, recherche
d'angle, poursuite, défense de hauteur, sortie propre), sans nouveau style,
sans nouveau pattern et sans nouvelle file ; la v2.11.0 rend ce profil
variable par bot dans les bornes du rôle et ajoute les décisions pures
d'équipe (`ChooseTeamBuildSupport`, `ETeamBuildSupport`, `FTeamBuildDecision`) :

Ordre de priorité des modes :

1. `None` hors de la portée `buildFightTriggerDistance` (mise à l'échelle par
   le rôle et la graine du bot : 0,82–0,88 boîte, 0,97–1,03 cône/édition,
   1,12–1,18 rush) ou sans ennemi connu
   (y compris une pièce ennemie bloquante) ; aussi sortie propre
   (`bDisengage`, `ExitReason`) quand un tiers est à 12 m ou moins, quand la
   vie est basse (40 PV ou moins) sans soin, ou quand l'ennemi est hors de
   portée.
2. `Edit` pour une pièce éditée ouverte : fenêtre d'attaque courte (un tir
   dès que la ligne, l'arme, l'absence d'allié, la cadence et le nombre de
   pièces du style le permettent), puis repose immédiate après le tir ou au
   bout de 0,45 s.
3. `Repair` pour réparer une pièce alliée endommagée sous tir, si le style a
   `RepairDamaged` et qu'un matériau peut payer une pièce.
4. `Edit` pour ouvrir une fenêtre dans son propre mur ou son propre cône, ou
   pour casser un mur, une rampe ou un cône adverse qui bloque ou qui rush.
5. `Height` de retake sur un ennemi au-dessus, hors intérieur, hors
   critique, avec du matériau payable et sous le plafond de 3 niveaux.
6. `Fallback` dès qu'aucun matériau payable ne reste (`bDisengage`,
   `NoMaterials`), avant toute défense ou construction.
7. `Defense` à 40 PV ou moins, sans bouclier (même à 100 PV), dès que le bot
   est touché (dégâts du même ennemi depuis moins de 2 s), ou défense
   préventive du rôle : boîte visible à portée `400 + 900 × DefenseShare`
   (1 030 uu pour `Box`), cône/édition visible en rechargement (850 uu).
8. `Rush` du style cône et édition au contact (700 uu ou moins).
9. `Height` au fusil ou au sniper, pour le style rush même à la pompe,
   ennemi au-dessus ou distance suffisante (450 uu), hors intérieur et hors
   toit, sous le plafond de 3 niveaux.
10. `Rush` à la pompe, au contact, ou contre un ennemi qui rush.
11. `Fallback` hors des cas précédents.

Rôles de style (`BuildStyleRole`, dérivé de la graine) et profil de combat
(`FBuildStyleCombatProfile`) :

- **`Box`** (prudent) : engage à 0,85 × la portée, pose 3 pièces avant son
  premier tir, part de défense 0,70 et de soin 0,60 ; seuil de soin précoce
  50 PV (en plus des 40 PV et du sans-bouclier communs). Sous le feu, pose ou
  tient `RetreatBox` et tire depuis la boîte ; en défense préventive, boxe un
  ennemi visible à 1 030 uu ou moins.
- **`ConeEdit`** (équilibré) : 1,00 × la portée, 2 pièces avant le premier
  tir, défense 0,50, soin 0,40 ; seuil de soin 46,7 PV. Joue le contact (mode
  `Rush` à 700 uu ou moins), pose `ConeOnSelf` sous le feu et couvre en
  rechargement dès 850 uu.
- **`Rush`** (agressif) : 1,15 × la portée, 1 pièce avant le premier tir,
  défense 0,30, soin 0,25 ; seuil de soin 44,2 PV. Monte
  `RushRampWallRamp` à la hauteur (même à la pompe), poursuit en tunnel sous
  le feu et ne redescend que sous pression réelle ou manque de matériaux.

Le premier tir attend le nombre de pièces réellement posées par la file du
build fight (`Combat.PiecesPlaced`), puis `Combat.bFirstShotFired` reste vrai
pour l'échange ; tous les styles se soignent à 40 PV ou sans bouclier, et
`Loop.HealThreshold` transmet le seuil du rôle à la retraite critique
(`CustomBuildFightHealThreshold`).

Techniques avancées (v2.9.0, décidées par les rôles et modes existants) :

- **Tunnel** (`bTunnel`) : le style `Rush` en mode `Defense` sous le feu, non
  critique, hors intérieur, pose un pas de tunnel (`BuildTunnelCoverStep`) :
  murs latéraux droit et gauche, toit (cône) au niveau 1, mur avant et rampe
  avant, puis pousse et saute. La file de poses reste la même et le plafond
  de hauteur s'applique.
- **Box fight** (`RetreatBox`, `bBoxExit`) : la boîte est complète (4 murs +
  toit cône ou toit plat au niveau 1, sol existant, sans rampe ni plancher).
  Sous le feu, la fenêtre d'édition du mur avant s'ouvre pour tirer puis la
  pièce est reposée. Boîte fermée, santé revenue, hors soin et hors critique :
  `bBoxExit` ouvre le mur avant (`WallWindowEdit`) et pousse vers la sortie
  (`bDescend`) pour ressortir proprement, y compris en `Defense`.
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
  pendant le soin en boîte, lors d'un déplacement à découvert en `Rush` ou
  `Height` et pendant la poursuite ou le retake (`bPursue`) ; seul le tunnel,
  qui contient déjà ses deux murs latéraux, ne le double pas.
- **Matériau tactique** (`MaterialKind`) : `ChooseBuildMaterial` lit la
  pression (`FastExchange`, `Sustained`, `Heavy`) et les stocks réels. Un
  échange rapide garde le bois, de gros dégâts prennent le métal puis la
  brique puis le seul bois payable, et un stock sous le coût d'une pièce ne
  est jamais choisi.

Décisions de combat en construction (v2.10.0, pures et testées) :

- **Chercher et casser la ligne de vue** (`bSeekAngle`) : ennemi abrité
  (invisible mais connu par tir, même attaquant, rush ou pièce endommagée) ou
  pièce ennemie fraîchement posée. Une pièce ennemie bloquante passe en
  `Edit` pour être cassée (`EnemyConeEdit`, `EnemyRampEdit`, `WallWindowEdit`).
  En `Defense`, le rôle choisit la technique existante pour retrouver un
  angle : tunnel `RushRampWallRamp` pour `Rush`, rampe/mur/tour pour `Box`,
  rampe/mur/cône pour `ConeEdit` ; le strafe passe à 1,0 et aucun tir ne
  part sans ligne de vue.
- **Fenêtre d'attaque** (`bAttackWindow`) : pièce éditée ouverte, un seul tir
  au plus par fenêtre, uniquement si l'ennemi est visible, l'arme utilisable,
  aucun allié sur la ligne, aucune pièce bloquante, le nombre de pièces du
  style atteint et `TimeSinceLastShot >= ShotSpacing` ; la pièce est reposée
  dès le tir (`bShotSinceEdit`) ou après 0,45 s sans tir (`TimeSinceEdit`),
  avant toute nouvelle édition. `bShootNow` exclut désormais toute pièce
  bloquante (`bOwnWallBlocks`, `bOwnConeBlocks`, `bEnemyPieceBlocks`) : aucun
  chargeur gaspillé dans un mur.
- **Poursuite en construction** (`bPursue`) : ennemi qui fuit (distance en
  hausse de 80 uu ou plus à l'échantillon de 0,35 s, `bEnemyFleeing`) ou qui
  monte (`bEnemyAbove`). En `Height`, `Rush` ou `Defense`, le bot suit avec
  rampe, cône, tunnel ou changement de niveau (`RampToEnemy`, `WallRamp`,
  `RushRampWallRamp`, `DefensiveTower`), garde un mur latéral (même pendant
  le retake, `bSideWall` n'est plus exclu par `bRetakeHeight`), et pousse vers
  l'ennemi (`AddMovementInput`). Une boîte fermée non critique et hors soin
  est ouverte par `bBoxExit` pour ne pas rester coincé dans une boîte vide.
- **Défense de hauteur** (`bHoldHeight`) : une fois en hauteur (niveau > 0),
  le bot garde la hauteur avec cône au-dessus, mur de bord et contre-rampe
  (`SlowEnemy`, `WallRamp`, `ConeOnSelf`, `CeilingBlock`) plus un mur latéral
  et un strafe réduit à 0,75 ; il ne redescend (`bDescend`) que sous pression
  réelle (critique, `RecentDamage >= 35`, pièce à 60 PV ou moins, tir subi à
  60 PV ou moins) ou manque de matériaux (stock total sous 30).
- **Fin d'échange** (`ExitReason`, `bDisengage`) : `NoMaterials` (aucun
  matériau payable), `LowHealth` (40 PV ou moins sans soin ; avec soin, la
  boîte et le soin gardent la main), `OutOfReach` (hors portée ou cible
  perdue), `ThirdParty` (un autre ennemi que la cible à 12 m ou moins,
  détecté dans `CustomBotsFillBuildFightSituation`). Le contrôleur vide la
  file et arrête toute action ; le cerveau reprend son action existante
  (récolte, soin, butin, rotation ou objectif) sans boucle de pièces.
- **Robustesse** : aucun drapeau de construction (`bBuildPiece`, `bTakeHeight`,
  `bRetakeHeight`, `bTunnel`, `bOverheadCone`, `bSideWall`, `bConeRequired`)
  n'est laissé vrai sans matériau ; aucun geste sans cible valide ;
  `IsPiecePlaceClear` refuse aussi la cellule ou le bord de tout autre joueur
  ou bot (`GetEnemyPawns`), en plus des coéquipiers ; la file est bornée à
  `BuildPatternMaxPieces` (8 descripteurs) ; la fenêtre d'édition se referme
  en 0,45 s au plus et le garde-fou de file reste à 0,30 s (écart d'action
  0,35 s).

## 6. Équipe, duo et identité de style par bot (v2.11.0)

- **Profil stable par bot** : `BuildStyleCombatProfile(EBuildStyleRole Role,
  uint32_t Seed)` remplace l'ancien profil fixe par rôle ; le hash de
  `Style.Seed` (identité déjà tirée de la graine de manche et de l'index du
  bot) fait varier portée, pièces avant le premier tir, part de défense et
  part de soin dans les bornes du rôle, sans donnée en double ni config par
  bot. Bornes : `Box` 0,82–0,88 / 3–4 / 0,66–0,74 / 0,56–0,64 ; `ConeEdit`
  0,97–1,03 / 2–3 / 0,46–0,54 / 0,36–0,44 ; `Rush` 1,12–1,18 / 1–2 /
  0,26–0,34 / 0,21–0,29. Seuil de soin précoce dérivé :
  49,3–50,7 PV (boîte), 46,0–47,3 PV (cône/édition), 43,5–44,8 PV (rush) ;
  40 PV ou sans bouclier restent le socle commun.
- **Priorité d'équipe pure** : `ChooseTeamBuildSupport` traite dans l'ordre
  `CoverDowned` → `CoverHealing` → `BreakEnemyPiece` → `HighGroundSpread`
  (deux hauts dans la même cellule ou à 320 uu ou moins : côté opposé à
  l'équipier, mur de bord si matériaux, cône seulement si la graine du bot
  l'attribue) → `ProtectMate` (équipier en combat de construction à portée :
  mur côté menace, ou cône si la menace est inconnue ou si le mur couperait
  la ligne de tir de l'équipier ou du bot). Pour un équipier à terre ou qui
  se soigne : boîte `RetreatBox` sous menace proche, mur côté menace si la
  ligne est libre, sinon cône sans bloquer la ligne ; aucun geste sans
  matériau ou si l'équipier a déjà une couverture. Une pièce ennemie bloque
  la ligne de l'équipier ou du bot : `BreakEnemyPiece` désigne la pièce
  (équipier prioritaire, cône/rampe/mur éditable selon sa classe) sans
  nouvelle arme.
- **Exécution contrôleur** : `CustomBotsTeamBuildTick` (avant la boucle de
  combat, même file de poses `StartBuildingQueue` que les patterns, donc
  murs/cônes/boîte centrés sur la cellule de l'équipier par décalage de
  grille) ; pour un équipier à terre ou en soin, la file et la boucle de
  combat en cours sont vidées pour poser la protection avant la réanimation
  ou le soin. `CustomBotsTeamBreakTick` réutilise la boucle de pioche
  existante (`Harvest`/`SwingAtBuilding`) sur la pièce bloquante sans
  nouvelle arme ni nouvelle API ; la casse reste prioritaire sur le tir et
  ignore le garde de combat le temps du barrage. En hauteur, le mur latéral
  existant du mode `Height` prend le côté libre attribué par la graine de
  l'équipe. Compteur `CustomTeamProtections` incrémenté à chaque protection
  d'équipier acceptée.
- **Lisibilité** : mêmes canaux (`LogAthenaBots`, uniquement sous
  `debugLog` déjà en place pour la ligne périodique toutes les 20 s) et mêmes
  commandes ; la phrase de build existante est étendue (`buildstyle <rôle>
  engage <échelle> pieces <n> heal <seuil> buildfight <mode> team <support>
  protections <n>`), et `cheat botsstatus <index|nom>` ajoute les mêmes
  champs après l'objectif, sans nouveau flag ni spam.
- **Preuves portables** : profils distincts 24/24 boîte, 39/39 cône-édition,
  37/37 rush dans le test 100 bots ; 120 000 protections d'équipier (30 000
  par support protect-mate, cover-downed, cover-healing, high-ground-spread)
  et 60 000 casses de pièce ennemie ; test portable final vert : tick moyen
  0,0129 ms, p99 0,0180 ms, max 0,0651 ms, 0 report.

Réglages remplacés par la v2.10.0 (supprimés, pas empilés) : la défense
uniforme « critique ou sous le feu » devient seuils de rôle et sortie vie
basse sans soin ; le repli sans matériau après défense devient sortie
immédiate avant construction ; la descente systématique au contact en `Rush`
devient pression réelle ou manque de matériaux ; le soin réservé à 40 PV ou
sans bouclier devient seuil de rôle (40 PV et sans bouclier restent le socle
commun) ; la repose uniquement après tir devient fenêtre d'attaque bornée à
0,45 s ; l'exclusion `Defense` de la sortie de boîte devient « hors soin et
hors critique » ; l'exclusion `bRetakeHeight` du mur latéral devient
poursuite/retake protégé ; le contrôle des pièces limité aux coéquipiers
devient tous les pawns ; le compteur de pièces avant premier tir et le seuil
de soin passent par des champs uniques (`PiecesPlaced`, `HealThreshold`).

Règles de la boucle :

- **Tir espacé, construction libre** : `bShoot` exige une ligne de vue, une
  arme utilisable, aucun allié sur la ligne (`AllyInLineOfFire`), aucune pièce
  bloquante, le nombre de pièces du style posé pour le premier tir
  (`bFirstShotFired`, `PiecesPlaced`) et `TimeSinceLastShot >= ShotSpacing`
  (pompe 0,12 s, fusil 0,20 s, sniper 0,24 s, autre 0,16 s). La construction
  n'attend jamais cet espacement : elle démarre dès qu'un matériau est
  payable. Seul le cône de contact, obligatoire avant le tir, passe avant la
  salve.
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
  ou le mur défensif existant dans la même case. Avec un soin utile,
  `bHeal` confie la boîte et le soin à la retraite critique dès 40 PV, sans
  bouclier ou au seuil du rôle (`HealThreshold` : 50 PV boîte, 46,7 PV
  cône/édition, 44,2 PV rush), qui se met en boîte dans toutes les phases avec
  du bois, soigne sous couvert puis rend la main au combat. Sans soin à 40 PV
  ou moins, le bot sort proprement (`LowHealth`) ; sans bois, la fuite est
  bornée à 2 s : le bot ne fuit pas indéfiniment et n'abandonne pas un ennemi
  à portée.
- **Hauteur et replacement** : `Height` monte une rampe, une tour ou le rush
  selon le rôle du style, plafonné à `MaxBuildHeightLevels` (3 niveaux,
  384 uu par niveau, 1 152 uu). Une fois en hauteur, `bHoldHeight` garde la
  hauteur avec cône, mur de bord et contre-rampe ; `bDescend` ne pousse vers
  l'ennemi sous 450 uu qu'en cas de pression réelle ou de manque de
  matériaux (stock total sous 30). En intérieur ou sous un toit, les rampes
  sont exclues : murs, plafond et cônes seulement.
- **Édition pour tirer** : un mur propre ou un cône propre qui bloque la
  ligne déclenche `Edit` (mur par `CustomBotsWallEditTick`, cône par
  `EditOwnCone` avec la classe `RoofA` ; un cône propre n'est pas retiré si
  cette classe manque). Une pièce éditée ouverte reste en `Edit` : fenêtre
  d'attaque (`bAttackWindow`), un tir si la ligne, l'arme, l'absence d'allié,
  la cadence et le nombre de pièces du style le permettent, puis repose dès
  le tir ou au bout de 0,45 s (`TimeSinceEdit`). `RestoreEditedWall` remet la
  classe solide d'origine avec la même équipe ; les fenêtres de build fight
  sautent le long cooldown de repos et rouvrent au plus vite. Un cône
  (`RoofC`/`RoofS`), une rampe (`StairW`/`StairS`) ou un mur adverse
  bloquant est édité par `EditEnemyCone`, `EditEnemyRamp` ou l'édition de mur
  existante, au lieu de reculer.
- **Cône et anti-rush** : au contact (≤ 300 uu), un cône sur l'ennemi ou sur
  soi part avant le premier tir (`ConeOnEnemy` prioritaire si le style l'a) ;
  il est retenté après 2 s ou si l'ennemi s'éloigne à plus de 420 uu. En
  hauteur, le cône au-dessus de la tête est reposé après 2 s de menace ou
  quand la menace disparaît. Une rampe, un cône ou un mur adverse qui rush
  est édité ou cassé au lieu de reculer.
- **Fin d'échange** : ennemi mort, fui, hors de portée, tiers proche
  (`ThirdParty`), vie basse sans soin (`LowHealth`) ou matériaux épuisés
  (`NoMaterials`), ou mode `None` : `CustomBotsResetBuildFight` vide la file,
  relâche la gâchette et arrête toutes les actions de build fight ; le bot
  reprend son action existante (récolte, soin, butin, rotation ou objectif),
  sans pièce posée après le combat ni boucle de pièces inutiles.
- **Stabilité** : `ReplaceBuildingActor`, `NeedsRepair` et `RepairBuilding`
  gardent leurs gardes d'existence et de style ; la hauteur de chaque pièce
  est vérifiée (`CanPlaceAtBuildLevel`), une pièce occupée ou refusée vide la
  file et prend le pattern suivant du style (`NextBuildStyleSlot`), une file
  sans progrès depuis plus de 0,3 s est abandonnée de la même façon et la
  file reste bornée à 8 descripteurs (`BuildPatternMaxPieces`).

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
  ou sur le bord d'un coéquipier (bots et joueurs) et de tout autre joueur ou
  bot (`GetEnemyPawns`), exige un sol à moins de 50 uu sous un mur ou une
  rampe de niveau 0, laisse le support des niveaux supérieurs à la grille
  structurelle (ou à une trace sous la pièce quand la grille n'est pas
  disponible), puis `BuildPiece` revérifie le niveau, la grille et les
  accesseurs natifs. Une pièce occupée, refusée ou une case indisponible vide
  la file et passe au pattern suivant du style ; `StartBuildingQueue` borne la
  file à 8 descripteurs (`BuildPatternMaxPieces`).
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
- **File et compteurs** : `CustomBotsBuildFightNextPattern` note le prochain
  pattern du style (`NextBuildStyleSlot`), vide la file et refixe la décision
  à 0,04 s ; une file sans progrès depuis plus de 0,3 s est abandonnée de la
  même façon, et une boîte encore en recharge laisse la place au pattern
  suivant. `TickBuildingQueue` incrémente `CustomBuildFightPiecesPlaced`
  uniquement quand une pièce de la file build fight est réellement posée ;
  `FireShot` marque `bCustomBuildFightFirstShotFired` pour la cible en cours.
  `CustomBuildFightEnemyFleeing` est échantillonné toutes les 0,35 s (+80 uu
  ou plus en vue), le tiers proche est lu dans la situation (12 m), et
  `bDisengage` vide la file et rend la main au cerveau sans délai.
- **Déplacement** : après chaque beat, le bot pousse (`Push`) ou saute et
  pousse (`PushJump`) pendant la fenêtre du pas (0,05 à 0,30 s) ; `RangeAttack`
  continue de tirer. Le strafe et le saut de la boucle prennent le relais
  quand la vue est masquée ou qu'une file s'écoule ; leur intensité passe à
  1,0 pour chercher un angle (`bSeekAngle`), 0,75 pour tenir la hauteur
  (`bHoldHeight`) et 0,9 sinon ; en poursuite (`bPursue`) le bot ajoute une
  poussée vers l'ennemi. `bSideWall` ajoute un mur latéral même pendant le
  retake en poursuite ; `bHoldHeight` et `bAttackWindow` gardent leurs
  gardes dans les actions d'édition et de repose.
- **Édition de mur** : `CustomBotsWallEditTick` ouvre la fenêtre ou le
  triangle dans `AllPlayerBuildableClasses` ; le mur ou le cône édité est
  reposé en pièce pleine dès le premier tir, avant le tir suivant, ou au bout
  de 0,45 s de fenêtre sans tir (`RestoreEditedWall`, `Combat.TimeSinceEdit`
  calculé depuis `CustomEditedWallAt`). L'action `EditWallWindow` du build
  fight vide la file en cours et saute le cooldown de repos pour rouvrir
  vite ; aucune édition ni repose n'est relancée tant que `bAttackWindow`
  est ouvert.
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
  la descente au contact sous pression réelle, le repli sans matériaux,
  l'interdiction de tir sans ligne de vue, sans arme ou sur un allié, et
  l'enchaînement complet cône → tir → défense → édition → repose → anti-rush ;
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
- `TestBuildFightDecisions` : profil de combat par rôle (portée 0,85 /
  1,00 / 1,15, pièces avant premier tir 3 / 2 / 1, parts de défense et de
  soin ordonnées), recherche d'angle sur ennemi abrité ou pièce ennemie
  fraîche, fenêtre d'attaque (tir si ligne/cadence/allié/pièce, repos après
  tir ou 0,45 s, aucun tir dans un mur), poursuite d'un ennemi qui fuit ou
  monte avec mur latéral et sortie de boîte, défense de hauteur (cône, mur de
  bord, contre-rampe, descente seulement sous pression ou stock sous 30),
  seuils de soin par rôle (48 / 45 / 40 PV), sorties propres (`NoMaterials`,
  `LowHealth`, `OutOfReach`, `ThirdParty`), robustesse (aucun geste sans
  cible ou matériau, aucun tir sans arme ou sur un allié) ; grille de 15
  décisions par style : boîte 13 défenses (86,7 %) et 3 soins (20,0 %),
  cône/édition 9 défenses (60,0 %) et 2 soins (13,3 %), rush 7 défenses
  (46,7 %) et 1 soin (6,7 %) ;
- `TestLoad100Bots` : 100 bots sur 1 800 ticks avec le cerveau, le choix de
  pattern et la boucle de buildfight à chaque tick, les trois rôles de style,
  comptage des décisions par style (boucles, défenses, soins, tirs),
  moyenne sous 0,05 ms par tick, p99 et max sous le budget de 15 ms. Run
  final : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen
  0,0001 ms/bot, tick moyen 0,0108 ms, p99 0,0235 ms, max 0,0499 ms, budget
  15 ms, 0 report. Décisions par style sur 1 800 ticks : boîte 43 200 boucles,
  19 013 défenses (44,0 %), 7 192 soins (16,6 %), 8 451 tirs ; cône/édition
  66 600 boucles, 16 101 défenses (24,2 %), 9 528 soins (14,3 %), 13 965 tirs ;
  rush 70 200 boucles, 16 947 défenses (24,1 %), 9 765 soins (13,9 %),
  15 818 tirs. Le résultat final est reporté au CHANGELOG.

Non vérifié en jeu : la pose réelle des quatre orientations de rampe, la
boîte complète avec toit cône ou toit plat, la tour, le plafond, le cône sur
l'ennemi, les éditions de mur, de cône propre et de cône/rampe adverses, la
réparation sous tir, la repose immédiate après tir ou après 0,45 s, la
descente de rampe sous pression ou manque de matériaux, la sortie de boîte,
le tunnel, le retake hauteur, les cônes de protection, les murs latéraux, le
matériau tactique, la recherche d'angle sur ennemi abrité, la fenêtre
d'attaque (un tir par fenêtre), la poursuite en construction, la défense de
hauteur, les seuils de soin par style, les sorties propres (matériaux, vie
basse, hors portée, tiers à 12 m), le refus de pose sur un autre joueur, le
retour au combat après soin, la reprise de tir après masquage par sa propre
pièce et le ressenti du build fight demandent un boot Windows/Fortnite.
