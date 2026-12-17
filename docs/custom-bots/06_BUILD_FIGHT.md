# 06 — Build fight : graine, familles et exécution

> [!WARNING]
> **Projet en alpha — en construction et en test. Rien n'est garanti.** Les fonctionnalités décrites ici peuvent être incomplètes ou changer ; le comportement en jeu n'est pas garanti.

Code : `CustomBotsBuildFight.h/.cpp` (patterns et décisions) et
l'exécuteur `CustomBotsBuildFightTick` du contrôleur
(`CoreAthenaBotController.cpp`). Paramètres : section `combat` de
`bots_config.json`.

## 1. Principe

Chaque bot reçoit une **graine à sa création** (`BuildSeedForBot(BotIndex,
BuildSeed)` : l'octet bas est l'emplacement du bot, le reste vient du seed de
match). Il utilise **12 patterns** (indices 0 à 11) générés à la demande depuis
cette graine (`BuildPatternForSeed`) : deux bots d'un même lobby ne partagent
jamais la même voie, et une même graine redonne exactement les mêmes patterns
pendant toute la manche.

Un pattern se décrit par ses **pièces** (mur, rampe, plancher, toit, cône),
leur **ordre**, leurs **offsets** avant/droite, leur **niveau**, la **hauteur
visée**, l'**orientation** et le **timing**. Chaque pattern est généré
déterministement à partir de la graine et de son index, sans table écrite à la
main.

Les pièces restent posées par le **placement natif** du contrôleur
(`StartBuildingQueue` / `TickBuildingQueue`), coûtent des **matériaux** et
peuvent être **détruites** comme celles des joueurs.

## 2. Paramètres (`bots_config.json`, section `combat`)

| Clé | Défaut | Rôle |
| --- | --- | --- |
| `buildFightEnabled` | `true` | Active le build fight (le cerveau et l'exécuteur sont coupés si faux). |
| `buildFightAggression` | `8` | 1 à 10 : portée d'engagement et détermination (pause plus courte entre patterns, portée plus large). |
| `buildFightTriggerDistance` | `4500` | Distance de déclenchement (uu, plan horizontal), multipliée par `0,55 + 0,045 × agression` et par `1,25` si le bot est touché. |
| `buildFightMinMaterials` | `30` | Matériaux minimums (tous types confondus) pour lancer un build fight. |
| `buildFightTurtleHealth` | `25.0` | Seuil de **vie très basse** pour la boîte rare. |
| `buildFightBoxChance` | `0.12` | Probabilité de choisir la boîte quand la vie est sous le seuil. |
| `buildSeed` | `0` | Graine de match mélangée à chaque bot ; l'octet bas reste l'emplacement du bot. |
| `buildPhaseLightAlive` | `50` | Seuil de vivants (joueurs + bots) sous lequel les patterns légers commencent. |
| `buildPhaseFullAlive` | `20` | Seuil de vivants sous lequel tous les patterns sont ouverts. |

**Phases par vivants** : `PlayersLeft()` compte les joueurs et les bots
vivants. Au-dessus de `buildPhaseLightAlive` : **rien** (aucun build, aucun
build fight). Sous `buildPhaseLightAlive` : patterns **légers** (mur simple,
rampe courte, remplacement de mur). Sous `buildPhaseFullAlive` : patterns
**complets** (toutes les familles). Aucun chrono ni phase de tempête n'est
utilisé. Exception (v2.1.0) : un rush au fusil à pompe peut construire ses
rampes de rush même hors phase, dans la limite de hauteur du build (voir
« Rush pompe et hauteur de rampe »). Les constructions défensives
(`DefensiveBuilding`, `Bunker`, `CustomBotsTurboBuild`, remplacement du mur,
boîte de retraite) suivent les mêmes seuils.

Une cible non visible et qui ne tire pas n'est chassée que jusqu'à 18 m
(`Reach` plafonné) : le bot garde ses matériaux pour un combat qu'il voit.
Sans arme, il ne construit que s'il est touché.

## 3. Décision (`CustomBots::ChooseBuildFight`)

Ordre des tests :

1. phase `None` -> pas d'engagement ;
2. matériaux < `buildFightMinMaterials`, ou ni arme ni dégâts récents -> pas
   d'engagement (`NextDecisionDelay = 0,30 s`) ;
3. distance > portée -> pas d'engagement (`0,20 s`) ;
4. **phase légère** : touché -> `wall-replace` ; ennemi <= 12 m ->
   `simple-wall` ; sinon `short-ramp` ;
5. **phase complète** : sniper avec munitions + ennemi visible >= 20 m ->
   `sniper-posted` ; sinon vie <= `buildFightTurtleHealth` et tirage <
   `buildFightBoxChance` -> `low-health-box` (rare, cooldown 15 s côté
   contrôleur) ; sinon tirage pondéré :
   - `jump-fight` : 45 (le plus fréquent) ;
   - `ramp-height-fire` : 15 ;
   - `ramp-wall-high-ground` : 12 ;
   - `far-ramp-wall` : 10 (si ennemi >= 18 m ou visible) ;
   - `first-hit-wall` : 8 (si le bot est touché).

Le pattern est ensuite choisi parmi les 12 patterns du bot pour la famille et
l'index `PatternCounter + (Seed & 1)` : les bots varient leurs enchaînements
au lieu de répéter le même.

### Rush pompe et hauteur de rampe (v2.1.0)

Pendant un rush au fusil à pompe (`bShotgunRush`), `ChooseBuildFight` accepte
l'engagement même hors phase de vivants et tire une famille à rampe
(`jump-fight` 55 %, `ramp-height-fire` 30 %, `ramp-wall-high-ground` 15 %).
Les helpers purs fixent la limite de hauteur du build : `BuildLevelHeight =
384 uu`, `MaxBuildHeightLevels = 3`, `MaxRushRampLevelsForBuild(maxRampFloors)`
borne à 1-3 niveaux, `RushRampHeightUnits(levels)` donne la hauteur en unités
(3 niveaux = 1152 uu), `RushRampLevelsToTarget(HeightDelta, maxFloors)` donne
les niveaux nécessaires sans jamais dépasser le plafond, `CanRaiseRushRamp` et
`ShouldStopRushRamp` arrêtent la montée. `BuildRushRampStep(niveau, max,
ennemiAuDessus, variante)` produit une marche chaînée **rampe + mur +
plancher** (déplacement `Push` ou `PushJump`). Dans l'exécuteur, les rampes
d'un rush ne sont posées que si le plan d'attaque est `Overhead` et que le
niveau reste sous le plafond du build et sous la hauteur nécessaire ; à la
limite (ou en plan frontal/flanc), la rampe est omise et le bot engage.

### Matériaux bas et repli au sol (v2.2.0)

Le coût d'une pièce est vérifié avant chaque pas de rush :
`CanAffordRushStep(Bois, Pierre, Métal, CoûtPièce, NombrePièces)` et
`ShouldFallBackToGroundFight(Bois, Pierre, Métal, CoûtPièce, bPompeRush)`
(pures, dans `CustomBotsBuildFight`) coupent le build quand le bot ne peut pas
payer la pièce suivante. `CustomBotsBuildFightTick` retourne alors
`false` (combat au sol, `RangeAttack` continue) au lieu de vider les
matériaux ou de poser à sec ; `NeedsMaterials` / `MostNeededMaterial`
relancent la récolte dès que le calme revient. Le suiveur d'escouade
n'utilise une rampe que si son plan forcé est `Overhead` (`FollowerUsesRamp`)
et décale sa case si elle est déjà prise (`SharesBuildCell`).

## 4. Génération et familles

`BuildPatternForSeed(Seed, Index)` est déterministe et sans allocation.
Chaque voie (`Seed & 0xFF`) est répartie sur les champs de variation
(orientation 4, offset droite 5, offset avant 2, timing 8, hauteur 4, ordre
4) par un pas premier avec 5120 : les 99 voies d'un lobby donnent 1 188
patterns distincts, et deux bots voisins ne partagent jamais un pattern au
même index.

| # | Famille | Comportement |
| --- | --- | --- |
| 0 | `simple-wall` | Mur simple (phase légère). |
| 1 | `short-ramp` | Rampe courte avec poussée (phase légère). |
| 2 | `wall-replace` | Mur puis remplacement + plancher (phase légère). |
| 3 | `ramp-wall-high-ground` | Rampes enchaînées puis mur + toit au sommet ; le bot monte et tire du haut sur l'ennemi lointain. |
| 4 | `low-health-box` | Boîte 4 murs + cône (hauteur et ordre selon la voie), seulement sous 25 PV et tirage rare. |
| 5 | `first-hit-wall` | Mur posé dès le premier tir reçu, puis remplacement rapide. |
| 6 | `ramp-height-fire` | Trois rampes en poussée avec mur et plancher : prise de hauteur en tirant. |
| 7 | `far-ramp-wall` | Trois rampes puis mur, cône et plancher : rampe et mur visibles de loin. |
| 8-9 | `jump-fight` | Rampes, murs et planchers en `PushJump` : combat en saut, famille la plus fréquente. |
| 10 | `sniper-posted` | Rampe puis mur + toit + plancher : le bot sniper reste posté et tire à distance. |
| 11 | `ramp-height-fire` | Variante supplémentaire de prise de hauteur en tirant. |

Chaque pattern a 1 à 4 beats, 1 à 8 pièces par beat, des délais de pièce de
0,04 à 0,14 s et des fenêtres de déplacement de 0,15 à 0,90 s. Le cône reste
toujours en dernier pour que la grille structurelle le soutienne.

## 5. Exécution dans le contrôleur

- `CustomBotsBuildFightTick(Now, bHeadingForSafeZone)` est appelé dans `Tick`
  après `CustomBotsCriticalRetreat` et avant `RangeAttack` :
  - phase `None` : il se réinitialise et retourne `false` ;
  - si le beat courant n'est pas encore construit, il convertit les pièces du
    pattern en `FCoreAthenaBotBuildDescriptor` (mur avec orientation, rampe,
    plancher, toit plat, cône) et appelle `StartBuildingQueue` ;
  - file vide : il démarre la fenêtre de déplacement du beat (`Push` ou
    `PushJump` avec saut via `Character->Jump()`). Pendant cette fenêtre il
    retourne `false`, `RangeAttack` tire et `CustomBotsBuildFightPushActive`
    fait pousser le bot de 4,5 m au-delà de la cible ;
  - à la fin du beat, il passe au suivant ; le pattern se termine quand tous
    les beats sont joués ou dès que l'ennemi est bien en dessous et visible ;
  - un beat dont aucune pièce n'a pu être posée devient un beat de déplacement.
- **Combat en saut** : `ShouldCombatJump` autorise un saut jusqu'à 30 m
  (`CustomBotsMeleeJump`, cooldown aléatoire 0,85-1,85 s) ; en l'air, le
  strafe continue et `RangeAttack` ajoute une erreur latérale à la visée pour
  que certaines balles ratent.
- **Sniper posté** : quand la famille `sniper-posted` est active et que la
  cible est visible à au moins 12 m, `RangeAttack` reste en place et tire au
  lieu de poursuivre.
- **Mur au premier tir** : hors build fight, `CustomBotsTurboBuild` pose un mur
  dès le premier tir reçu (édition + matériaux + phase ouverte) et le remplace
  quand il casse avec un cooldown ramené à 0,15 s.
- **Boîte rare** : `CustomBotsCriticalRetreat` ne boxe que sous
  `buildFightTurtleHealth` (25 PV) et en phase complète ; sinon il fuit.
- **Sécurité du mur avant** : `boxEditEnabled` vrai par défaut ; si l'édition
  manque sur le build, les murs avant sont ignorés pour ne pas enfermer le bot.
- **Aucun hook ni polling** : l'exécuteur est appelé depuis le `Tick` existant
  du contrôleur, sur les mêmes files et le même tick cadencié que le reste de
  CustomBots.

## 6. Journal et vérification

Le build fight n'émet **aucun log de debug** : les lignes « starts build
pattern » et « build pattern ... family ... seed ... phase » de la v1.9.0 ont
été retirées en v1.11.1, avec les métadonnées de journal associées. Les
constructions restent visibles dans les lignes d'action plafonnées du
contrôleur.

Vérifié localement (g++ sur le module pur) : 12 patterns par bot et par
graine, 99 bots aux 99 graines et aux 1 188 patterns uniques, familles
couvertes, boîte rare sous 25 PV avec tirage 0,12, `jump-fight` majoritaire
(> 40 % des tirages), phases par vivants (50 / 20), `ShouldCombatJump`
jusqu'à 3000 uu et scénario de charge 99 bots (1800 ticks, 178 200 mises à
jour du cerveau) : temps moyen du cerveau par bot et par tick, tick moyen,
tick max et reports sous le budget de 15 ms (chiffres dans le journal du test
et la réponse de livraison). Non vérifié en jeu : la pose réelle des cinq
types de pièces (dont plancher et toit plat), la montée sur rampe, le mur au
premier tir et son remplacement rapide, la boîte rare, le sniper posté, les
balles ratées en saut et les seuils par vivants demandent un boot
Windows/Fortnite.
