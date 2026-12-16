# 06 — Build fight : cerveau, rush et 1000 patterns

Code : `CustomBotsBuildFight.h/.cpp` (décisions et bibliothèque de patterns) et
l'exécuteur `CustomBotsBuildFightTick` du contrôleur
(`CoreAthenaBotController.cpp`). Paramètres : section `combat` de
`bots_config.json`.

## 1. Principe

Un bot en combat analyse la situation (santé, bouclier, distance, hauteur de
l'ennemi, cible visible ou encaissée, dégâts récents, arme, matériaux), choisit
un **archétype** de build fight et joue un **pattern** parmi 1000. Chaque beat
du pattern est une file de construction du contrôleur de base
(`StartBuildingQueue` / `TickBuildingQueue`), suivie d'une fenêtre de
déplacement (`Push` ou `PushJump`) pendant laquelle `RangeAttack` continue de
tirer et pousse le bot vers l'ennemi.

Le bot ne fait donc pas que construire : il monte, pousse, saute, encaisse et
tire entre les beats. Une fois l'ennemi nettement en dessous (plus de 2,6 m)
et en vue, il arrête de construire et prend le tir depuis son point haut.

## 2. Paramètres (`bots_config.json`, section `combat`)

| Clé | Défaut | Rôle |
| --- | --- | --- |
| `buildFightEnabled` | `true` | Active le build fight (le cerveau et l'exécuteur sont coupés si faux). |
| `buildFightAggression` | `8` | 1 à 10 : portée d'engagement et détermination (pause plus courte entre patterns, portée plus large). |
| `buildFightTriggerDistance` | `4500` | Distance de déclenchement (uu, plan horizontal), multipliée par `0,55 + 0,045 × agression` et par `1,25` si le bot est touché. |
| `buildFightMinMaterials` | `30` | Matériaux minimums (tous types confondus) pour lancer un build fight. |
| `buildFightTurtleHealth` | `35` | Sous ce seuil de vie, un bot touché ou proche bascule sur une boîte de défense. |
| `buildFightStartPhase` | `4` | Phase de tempête (`SafeZonePhase`) à partir de laquelle les build fights démarrent : `0` = dès le début, `4` = cinquième cercle et après (fin de partie), plafonné à 32. |
| `earlyGameBuildChance` | `0.0` | Avant `buildFightStartPhase`, probabilité (0 à 1) qu'une construction défensive soit quand même autorisée ; `0` = aucune (défaut, jamais au début), `0.05` = presque aucune. |

**Rythme de partie** : tant que `SafeZonePhase < buildFightStartPhase`,
`CustomBotsBuildFightTick` se réinitialise et ne lance aucun pattern. Les
constructions défensives du contrôleur (`DefensiveBuilding`, `Bunker`,
`CustomBotsTurboBuild`, remplacement du mur défensif et boîte de
`CustomBotsCriticalRetreat`) ne passent que si le tirage
`earlyGameBuildChance` les autorise : avec le défaut `0.0` (v1.8.0), les bots
ne construisent **jamais** au début de partie. À partir de
`buildFightStartPhase`, les build fights et les constructions défensives sont
ouverts sans tirage. Mettre `buildFightStartPhase: 0` rétablit les build
fights dès le début.

Une cible non visible et qui ne tire pas n'est chassée que jusqu'à 18 m
(`Reach` plafonné) : le bot garde ses matériaux pour un combat qu'il voit.
Sans arme, il ne construit que des boîtes défensives (ou s'il est touché).

## 3. Décision (`CustomBots::ChooseBuildFight`)

Ordre des tests :

1. matériaux < `buildFightMinMaterials`, ou ni arme ni dégâts récents -> pas
   d'engagement (`NextDecisionDelay = 0,30 s`) ;
2. distance > portée -> pas d'engagement (`0,20 s`) ;
3. sans arme -> `BoxTurtle`, `BoxPeek` ;
4. vie <= `buildFightTurtleHealth` et (touché ou ennemi <= 12 m) ->
   `BoxTurtle`, `BoxPeek`, `ProtectedRush` ;
5. ennemi au-dessus de +1,4 m -> `HighGroundRetake` puis candidats du style ;
6. ennemi encaissé dans une boîte à <= 14 m -> `BoxPeek`, `ProtectedRush`,
   `JumpPressure` ;
7. distance > 18 m -> candidats du style (rush, double rampe, tower rush,
   protection selon le style) ;
8. distance > 7,5 m -> pression/jump, et boîte si touché ;
9. corps à corps -> jump pressure, side pressure, ramp wall cover ; boîte si
   style Turtle ou agression <= 4 et touché.

Le candidat est choisi par `PatternCounter + BotIndex` modulo le nombre de
candidats : les bots varient leurs enchaînements au lieu de répéter le même.

### Styles

`BuildFightStyleForBot(BotIndex, SkillLevel)` répartit les bots
déterministement entre 4 styles, affichés dans les logs :

- **rusher** : ramp rush, double rampe, rush protégé, jump pressure ;
- **high-ground** : tower rush, high ground retake, double rampe ;
- **turtle** : boîtes, couvert, ramp wall cover ;
- **editor** : box peek, side pressure, ramp wall cover.

## 4. Bibliothèque : 10 archétypes × 100 variantes = 1000 patterns

`BuildFightPattern(Id)` est déterministe et sans allocation. `Id = archétype
× 100 + variante`.

| # | Archétype | Comportement |
| --- | --- | --- |
| 0 | `ramp-rush` | Chaîne de rampes, push puis push-jump. |
| 1 | `double-ramp` | Rampes doubles (droite puis gauche au dernier beat). |
| 2 | `tower-rush` | Rampes puis couvert murs + cône au sommet. |
| 3 | `box-turtle` | Boîte 3–4 murs + cône (mur avant filtré si édition coupée), rampe intérieure. |
| 4 | `high-ground-retake` | Rampes avec push-jump et murs de flanc au dernier beat. |
| 5 | `side-pressure` | Rampes courtes, pression latérale, mur arrière. |
| 6 | `protected-rush` | Rampes puis boîte complète + cône. |
| 7 | `box-peek` | Couvert léger 2 murs + cône, rampe et flancs. |
| 8 | `jump-pressure` | Tous les beats en push-jump, murs de flanc au dernier beat. |
| 9 | `ramp-wall-cover` | Rampes puis couvert murs + cône sans un flanc. |

Variante (0 à 99) : `5 choix sur le beat 0 × 5 choix sur le beat 1 × 4 choix
sur le beat 2`. Chaque choix ajoute un ensemble de murs distinct
(`aucun`, `gauche`, `droite`, `gauche+droite`, `arrière`) ou une largeur de
rampe (`simple`, `droite`, `gauche`, `triple`) ; les boîtes choisissent en plus
leur coque (5 ensembles de murs disjoints entre `box-turtle` et `box-peek`).
Résultat vérifié : **1000 dispositions de pièces uniques** sur les 1000
patterns. Le tempo ajoute 5 délais (0,060 à 0,092 s par pièce, plus une
variation par beat) et l'ordre des pièces tourne (le cône reste toujours en
dernier pour que le grille structurelle le soutienne).

Rotation par bot : `variante = (graine(bot, skill) + compteur × 37) % 100`
(37 est premier avec 100), donc chaque bot peut jouer les 100 variantes de
chaque archétype, soit les 1000 patterns, dans un ordre qui lui est propre.

## 5. Exécution dans le contrôleur

- `CustomBotsBuildFightTick(Now, bHeadingForSafeZone)` est appelé dans `Tick`
  après `CustomBotsCriticalRetreat` et avant `RangeAttack` :
  - avant `buildFightStartPhase`, il se réinitialise et retourne `false`
    (aucun build fight en début de partie) ;
  - si une file de construction est active, il attend (c'est
    `TickBuildingQueue` du contrôleur de base qui pose les pièces) ;
  - si le beat courant n'est pas encore construit, il convertit les pièces du
    pattern en `FCoreAthenaBotBuildDescriptor` (relatifs à la cellule du bot
    et à la direction de l'ennemi) et appelle `StartBuildingQueue` avec un
    délai court (0,05–0,12 s). Il retourne `true` pour que `Tick` stoppe le tir
    et affiche l'intention `build fight` le temps de la file ;
  - file vide : il démarre la fenêtre de déplacement du beat (`Push` 0,44–0,64 s,
    `PushJump` avec saut via `Character->Jump()`). Pendant cette fenêtre il
    retourne `false`, `RangeAttack` tire et `CustomBotsBuildFightPushActive`
    fait pousser le bot de 4,5 m au-delà de la cible (même à courte distance ou
    quand l'ennemi est au-dessus) ;
  - à la fin du beat, il passe au suivant ; le pattern se termine quand tous
    les beats sont joués ou dès que l'ennemi est bien en dessous et visible ;
  - un beat dont aucune pièce n'a pu être posée (case occupée, matériaux
    insuffisants, blocage) devient un beat de déplacement : le bot avance vers
    la cellule suivante et le beat suivant réessaie.
- Priorités : la tempête (`bHeadingForSafeZone`), les soins, la retraite
  critique, les utilitaires et les véhicules passent avant ; le build fight
  s'arrête et se réinitialise quand la cible meurt, disparaît ou change.
- **Mur défensif au premier tir (v1.8.0)** : hors build fight, sur le premier
  tir reçu, `CustomBotsTurboBuild` passe avant `DefensiveBuilding` et `Bunker`
  et pose un mur (avec rampe optionnelle) si `boxEditEnabled` + édition
  disponible, matériaux et phase (`buildFightStartPhase`) le permettent
  (`ShouldBuildDefensiveWall`). Le mur est suivi (`CustomDefensiveWall`) et
  remplacé quand il casse (`CustomBotsDefensiveWallTick`,
  `ShouldReplaceDefensiveWall`).
- **Sécurité du mur avant** : depuis la v1.7.0, `combat.boxEditEnabled` est
  vrai par défaut et les pièces `WallForward` des patterns sont posées quand
  l'édition des murs est disponible sur le build (`AllPlayerBuildableClasses`
  et slot natif `ReplaceBuildingActor` présents). Les boîtes complètes sont
  alors construites et `CustomBotsWallEditTick` ouvre un triangle ou une
  fenêtre. Si `boxEditEnabled` est faux ou si l'édition manque sur le build,
  les pièces `WallForward` sont ignorées : le bot garde une couverture à trois
  murs + cône ouverte vers l'ennemi et continue de voir et de tirer sans rester
  enfermé.
- **Aucun hook ni polling** : l'exécuteur est appelé depuis le `Tick` existant
  du contrôleur, sur les mêmes files et le même tick cadencié que le reste de
  CustomBots.

## 6. Logs et vérification

Chaque bot loggue ses 36 premiers patterns :

```text
Battle Royale bots: Bot_12 starts build-fight pattern 487/1000
(high-ground-retake, rusher style, 4 steps, 12.0 m away, enemy height +180)
```

Vérifié localement (g++ sur le module pur) : 1000 patterns générés,
`UniquePieces = 1000`, `UniqueFull = 1000`, 100/100 variantes uniques par
archétype, bornes et cônes en dernier valides, décisions de boîte à basse vie
et de high-ground retake conformes. Rythme de build vérifié aussi localement
(g++ sur `CustomBotsCombat.cpp`) : `ShouldAllowBuild` (phase 0 → refus avec le
défaut `0.0`, phase 4+ → vrai), `ShouldBuildDefensiveWall` /
`ShouldReplaceDefensiveWall` (mur au premier tir et remplacement seulement au
milieu/fin de partie, avec édition et matériaux) et `ShouldStartBuildFight`
(phase 3 → faux, phase 4+ → vrai). Non vérifié en jeu : la pose réelle des
rampes enchaînées, la montée sur rampe, le saut de ruée, la pose/remplacement
du mur défensif et le déclenchement au bon cercle demandent un boot de
contrôle.
