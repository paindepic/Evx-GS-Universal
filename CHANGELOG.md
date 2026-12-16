# Changelog — CoreV2

> **Statut de cette entrée** : code et documentation écrits, compilation
> `Release | x64` (MSBuild VS 2022) et tests de boot sur Windows **pas encore
> exécutés** (environnement de développement Linux sans MSVC). Ne pas publier
> la release GitHub avant que `Core.sln` n'ait produit `Core.dll`,
> `CoreClient.dll` et `CoreRedirect.dll` avec 0 erreur.

## [Non publié] — Couche d'IA de bots modulaire `Server/CustomBots/`

### BOT Brain — machine à 9 états et cadence CPU

- Nouveau module isolé `Server/CustomBots/` (un `.h/.cpp` par domaine) :
  types, configuration, cerveau, navigation, combat, survie, équipe, runtime.
- Machine à 9 états : `None`, `TravelToPOI`, `Loot`, `Harvest`, `Search`,
  `Hunt`, `Storm`, `Regroup`, `Wander`. Priorité déterministe :
  `Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI > Wander`.
- Cerveau évalué toutes les **0,20 s** par bot, étalé sur 8 tranches
  (`Index % 8`), avec un **budget strict de 15 ms par frame** pour 99 bots :
  les bots dus au-delà du budget sont reportés à la frame suivante.
- Mix de difficulté **40 % Moyens / 40 % Bons / 20 % Élite** (déterminisme
  `BotIndex % 100`), niveaux de compétence 4 / 7 / 9 passés à
  `FCoreAthenaBotManager::SkillsForLevel` dans `InitializeSkills`.
- Fichier externe **`bots_config.json`** (à côté de `Core.dll`, ou
  `BOTS_CONFIG_PATH`) : valeurs par défaut si absent ou invalide, validation
  et bornes de chaque clé, journal `CustomBots:` au chargement. Exemple fourni :
  `Server/CustomBots/bots_config.example.json`.
- Ancrages limités à 4 points de CoreV2, chaque pointeur testé : init de match
  (`FCoreAthenaBotManager::Create`), tick cadencé
  (`FCoreAthenaBotManager::Tick`), tirs/dégâts (`ApplyBotDamage` et baisse
  de vie/bouclier du contrôleur), fin de match (`GetEndGame`).
- Aucun offset hardcodé, aucun hook `ProcessEvent`, aucun hook sur du code
  moteur intact, aucune boucle de sondage. Les trois DLL partagent le même
  arbre : les appels sont sous `#if WITH_SERVER_CODE` (déjà `0` côté client
  et redirect).
- Lecture seule ajoutée au manager : `FCoreAthenaBotManager::GetBots()`.

### Navigation & saut du bus

- Calcul du **saut optimal du bus** : projection de la cible sur le couloir de
  vol, portée horizontale `vitesse de voile × temps de chute` (1600 uu/s,
  4,5 s → 7200 uu par défaut), délai avant saut (`ComputeBusJump`).
- Descente en **piqué vers les toits et les coffres** (`DiveSteering`) :
  piqué long au-delà de `diveFarDistance`, piqué vertical à l'approche.
- **Destruction du toit à la pioche** à l'atterrissage
  (`navigation.breakRoofOnLanding`) via l'exécuteur existant
  `BreakDownFromRoof`.
- Déplacements humains : **sprint-jump** cadencé (`sprintJumpInterval`),
  **coups d'œil caméra** `Look Around` (sinusoïde 25° / 3,5 s),
  **récolte de matériaux en mouvement** sous `materialHarvestTarget` (250),
  **déblocage automatique** obstacles/falaises (`UnstickDirection`,
  `cliffCheckDistance`).

### Combat & Turbo-Build

- **Cône de vision** (100° par défaut, portée 120 m) + **`LineTrace` strict**
  sur le canal Visibility : aucun tir à travers un mur.
- **Mémoire de cible 5 s** (dernière position connue conservée) et
  **détection audio 80 m** (les dégâts reçus enregistrent l'attaquant comme
  bruit dans `hearingRadius`).
- **Turbo-Build défensif** : déclencheur dès qu'un bot est touché
  (`turboBuildWindow` 1,5 s, cooldown 0,35 s, au moins 1 matériau), avec
  paramètres `ShouldTurboBuild`, `CanAddRampFloor`, `ShouldSwapToSmg`,
  `ShouldTakeEnemyBox`, `BoxEditPoint`.
- **Box-Take & Edit** : fenêtre/triangle + reset (`resetEdits`), prise de mur
  ennemie à moins de 6 m (`boxTakeMaxDistance`).
- **Combo Pompe-PM** sous 15 m (`shotgunRange`) avec strafe/crouch-spam.
- **Interdiction des escaliers infinis** : plafond de 2 à 3 paliers de rampe
  (`maxRampFloors`, défaut 3).

### Survie, véhicules & utilitaires

- **Ordre de soin** : Medkit, Bandage, Small Shield, Shield Potion, Chug Jug,
  seuils configurables (35 / 50 / 40), retraite et soin à couvert.
- **Rotation de Tempête** (`ShouldRotateToStorm`) : hors du prochain cercle,
  marge de fermeture, tampon de bord de zone (500 uu).
- **Endgame Tarp** : abri/tunnel bas dans les cercles finaux
  (`endgameTarp`, phase ≥ 2, PV < 60 ou sous tir).
- **Véhicules** pour les rotations de plus de **200 m** : Quadcrasher,
  Hoverboard, Bulle Mobile, Bateau Chapitre 2 sur l'eau (`ChooseVehicleKind`).
- **Utilitaires** par priorité : Faille à emporter, Bulle protectrice,
  Boogie-Woogie (joueurs uniquement), Tremplin, Grappin (`ChooseUtility`),
  plus la décision de piège en `Hunt`/`BoxTake`.

### Équipe & commandes de debug

- **Escouades** : `SquadId` côté joueur, regroupement dans un rayon de 25 m
  (`regroupRadius`), réanimation après nettoyage dans un rayon de **50 m**
  (`reviveSearchRadius`).
- **Emotes humaines** après élimination : uniquement si aucun ennemi à moins
  de 45 m (`emoteSafeDistance`) et hors combat depuis 4 s
  (`emoteCombatQuietTime`).
- **Commande `testbot`** : `UFortCheatManager::TestBot` dans la table
  `CoreCommands` (`cheat testbot`) — fait apparaître `Bot_1` devant le joueur
  sur 10.40 via `FCoreAthenaBotManager::SpawnTestBot`, armé d'un fusil
  d'assaut, d'une pompe, de soins (Medkits/Bandages, munitions de réserve) et
  de 500 matériaux. Protégé du retrait des surplus, compté dans le plafond de
  4 spawns/tick. Sur Chapitre 2 natif, repli sur le mutateur Phoebe.
- **Mode debug `"debug": true`** : journal des transitions
  `CustomBots: <ancien> -> <nouveau> ([LIBELLÉ] Nom)` et libellé live
  `[HUNT] Bot_1`, `[TURBO-BUILD] Bot_1`, `[HEAL] Bot_1` affiché au-dessus de
  la tête via le nom répliqué du player state (plaque de nom native).
- **Configuration** : `bots.count` (0 = panneau/backend, > 0 = impose et
  active le nombre de bots), `bots.maxSpawnsPerTick` (1-4, défaut 4),
  `debug` (booléen ou objet `enabled`/`overheadLabels`), anciens alias
  `debugLog` et `team.debugOverheadLabels` conservés.

### Documentation

- `docs/custom-bots/01_BRAIN_AND_STATES.md`
- `docs/custom-bots/02_BUS_DROP_AND_NAVIGATION.md`
- `docs/custom-bots/03_COMBAT_AND_TURBO_BUILDING.md`
- `docs/custom-bots/04_SURVIVAL_VEHICLES_AND_ITEMS.md`
- `docs/custom-bots/05_TEAMPLAY_AND_DEBUG_TOOLS.md`

### Vérification

- **Statique uniquement** : relecture du code et vérification syntaxique des
  modules indépendants (types, cerveau, navigation, survie, équipe,
  configuration) ; validation JSON de `bots_config.example.json` ; validation
  XML des fichiers `.vcxproj` / `.vcxproj.filters`.
- **Non vérifié** : compilation MSVC `Release | x64`, boot headless, test en
  match, affichage effectif du libellé au-dessus de la tête, commande
  `testbot` en jeu.
- Le cerveau et les décisions sont une **couche conseillère** : les
  exécuteurs du contrôleur de base (déplacement, combat, véhicules, objets)
  restent à brancher sur les helpers pour que les décisions soient appliquées
  en jeu (voir la section « Statut d'implémentation » de chaque document).
