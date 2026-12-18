# Changelog — Evx (EvolutionX)

> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.**

## [v3.0.2] — 18 décembre 2026 — bots visibles dès la première partie

### Correctif — les bots apparaissent sans réglage du backend

- **Cause** : avec `bots.count` à `0` dans les valeurs par défaut, le nombre de bots dépendait du panneau admin / du backend (`Force player AIs`), désactivé par défaut (`forcePlayerAIs: false`, `count: 0`). Une première partie sans réglage ne montrait donc aucun bot.
- **Correction** : `CustomBots::FConfig::BotsCount` passe à `20` par défaut (et `bots_config.example.json` aussi). Dès la première partie, `FCoreAthenaBotManager::SetSettings` impose ce nombre et force les bots (natifs Phoebe sur 12.x, bots Core sur les autres builds), même si le bloc `bots` du backend est absent ou désactivé. Mettre `bots.count` à `0` dans `bots_config.json` rend la main au panneau admin / backend, comme avant.
- **Documentation** : `README.md` (FR/EN), `docs/custom-bots/01_BRAIN_AND_STATES.md`, `TEST_VENDREDI.md` et `PLAN_CUSTOM_BOTS.md` à jour ; ajout du coffre Obsidian `docs/vault/` (notes de connaissance Evx, connexion backend, copie de référence des `.md` CoreV2 dont `AGENTS.md`).
- **Vérification** : `bash tools/tests/custombots/run_tests.sh` vert (version `3.0.2` dans le bilan, JSON d'exemple valide), `git diff --check` ; compilation MSVC non disponible ici, validée par la CI Windows et la release `v3.0.2`. Backend local `C:\Users\Evolut\Desktop\EvolutionX\EvolutionX Backend` non accessible depuis la VM (port par défaut `127.0.0.1:5595` ou `-CoreBackend=`) ; comportement en jeu non vérifié ici (aucun boot headless).

## [v3.0.1] — 18 décembre 2026 — correctif de démarrage serveur packé (12.41)

### Correctif — le serveur 12.41 tenait UEngine::Init trop tard

- **Cause (`Server_log_3996`, `v3.0.0-beta.2` build-70 / `6481bbe`)** : sur 12.41 (CL-12905909, packé), `Finder::ResolveRuntime()` a pris 4,4 s (`runtime resolved` à 23.795) et le moteur a créé GEngine puis appelé `UEngine::Init` avant que `Packed::HoldEngineInit` n'ait posé le hold (crochets posés à 23.826/23.828, erreur `Packed exe: the engine was created before Core could hold its Init` à 23.850). Le moteur a démarré comme client, le hold de `UEngine::Start` n'a jamais pris et `AtStart`/`InstallHooks` n'ont pas été joués à temps : aucun `Server ready`, processus demi-client (« Crash »).
- **Correction** : `ResolveRuntime` est scindé en `ResolveRuntimeStart()` (modèle d'objets + `GEngine`/`GIsRunning`, avec `ResolveEngineReadiness` avant les finders longs) et `ResolveRuntimeRest()` (le reste) ; `ResolveRuntime()` les enchaîne comme avant pour Client et Redirect. `Server/Boot.cpp` appelle `ResolveEngineInit()` puis `Packed::HoldEngineInit()` entre les deux, puis `ResolveRuntimeRest()` et `ResolveServer()` pendant que le moteur est retenu à `UEngine::Init`.
- **« unsupported version »** : ce texte n'apparaît ni dans les trois logs fournis ni dans Evx, Core-Launcher ou Core-Backend. Les deux `Redirect_log` (clients 12.41, pids 9720/13200, 17:56:05→17:57:09) montrent `versioncheck` puis uniquement `/account/api/oauth/token` en boucle toutes les ~2 s (hôtes `.ol` et `.ak`), sans session ni requête de jeu : à vérifier côté backend 127.0.0.1:5595 (backend arrêté, `allowedBuilds` excluant 12.41, ou deux clients du même compte qui s'expulsent). Le log serveur joint vient de `v3.0.0-beta.2` (build-70), pas de `v3.0.0` (build-71).
- **Vérification** : `bash tools/tests/custombots/run_tests.sh` vert (version `3.0.1` dans le bilan), `git diff --check` ; compilation MSVC non disponible ici, validée par la CI Windows et release `v3.0.1` avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`. Boot 12.41 en jeu non vérifié ici (aucun boot headless).

## [v3.0.0] — 18 décembre 2026 — version finale de la journée build fight

### Version finale — synthèse de la journée (v2.6.0 à v3.0.0)

- **Version** : `VersionName()` passe à `3.0.0` ; README (FR/EN, statut « version finale 3.0.0 »), CHANGELOG, docs `01` à `06`, `TEST_VENDREDI.md` (protocole `v3.0.0` en tête, bêta.2 en historique) et `PLAN_CUSTOM_BOTS.md` portent la version `v3.0.0`.
- **Journée build fight** : bibliothèque portée de 18 patterns et 10 000 combinaisons (v2.6.0) à **28 patterns, 555 variantes par type et 15 540 combinaisons** (v2.12.0), avec six constructions étendues (`DoubleRamp`, `RampSideWall`, `ConeJump`, `BoxCorner`, `ExitCover`, `HeightSurplus`) et quatre contre-constructions (`AntiBox`, `AntiTunnel`, `CounterRamp`, `AntiCone`) ; boucle de combat en construction à **7 modes** (`None`, `Rush`, `Defense`, `Height`, `Edit`, `Repair`, `Fallback`) et **3 rôles** de style (`Box`, `Rush`, `ConeEdit`) avec profils variables par bot (v2.7.0 à v2.11.0) ; tunnel, boîte complète et sortie, retake hauteur, cônes de protection, murs latéraux et matériau tactique (v2.9.0) ; décisions de combat en construction (recherche d'angle, fenêtre d'attaque, poursuite, défense de hauteur, sorties propres, v2.10.0) ; construction coordonnée en duo et en équipe (v2.11.0).
- **Audits et corrections (v3.0.0-beta.1, v3.0.0-beta.2)** : rôles des tests et seuil de soin corrigés, mur latéral sans doublon, sortie de boîte, repli sans matériau payable, réparation avec ligne de vue et `IsBuildingRestricted()`, file d'équipe, pièces `bPlayerPlaced`, réinitialisation à la désactivation ; code mort supprimé ; documentation alignée sur le code ; usage résiduel de l'ancien mur dans le journal d'échec de `CustomBotsWallEditTick` corrigé.
- **Finalisation (v3.0.0)** : relecture finale sans chantier, sans fichier non suivi, sans TODO/FIXME ajouté par la journée, sans code mort ni drapeau de test actif ; statut et bannières passés de « bêta » à « version finale 3.0.0 » ; le compteur erroné « 5 commandes » du protocole bêta est remplacé dans le protocole `v3.0.0` par la liste exacte des quatre commandes (`reloadbotsconfig`, `reloadbots`, `testbot`, `cheat botsstatus`) ; le protocole en jeu garde les points fragiles (carburant, pouvoirs Marvel, pêche, drones, objectifs 12.x, édition de cône/rampe adverse, réparation, détection intérieur/toit) ; compteurs inchangés (28 patterns, 15 540 combinaisons, 555 variantes par type, 7 modes, 3 rôles).
- **Test portable final** : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0003 ms/bot, tick moyen 0,0299 ms, p99 0,0730 ms, max 0,1618 ms, budget 15 ms, 0 report ; profils distincts 24/24 boîte, 37/37 cône-édition, 39/39 rush ; 120 000 protections d'équipier et 60 000 casses de pièce ennemie ; places de patterns : boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52), rush 588 (81, 55) ; décisions : 3 300 contre-constructions sur 56 452 décisions engagées (5,84 %), 3 839 constructions étendues, 13 177 sélections de contre-construction et 617 de construction étendue dans la boucle ; grille de décisions de style inchangée (boîte 13/15 et 20,0 %, cône-édition 9/15 et 13,3 %, rush 7/15 et 6,7 %) ; test vert, JSON d'exemple valide.
- **Vérification statique** : 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) sous `WITH_SERVER_CODE` ; aucune nouvelle API versionnée ni nom propre à une version ; compilation MSVC validée par la CI Windows (jobs `build` et `custombots-tests`) et release `v3.0.0` avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`. Aucun binaire ni secret commité. Comportement en jeu non vérifié ici (aucun boot headless).

## [v3.0.0-beta.2] — 18 décembre 2026 — contre-audit des corrections

### Contre-audit de l'audit final (v3.0.0-beta.2)

- **Version** : `VersionName()` passe à `3.0.0-beta.2` ; README, CHANGELOG, docs `01` à `06`, `TEST_VENDREDI.md` et `PLAN_CUSTOM_BOTS.md` portent la version `v3.0.0-beta.2`.
- **Corrigé — journal d'échec d'édition** : dans `CustomBotsWallEditTick`, le journal d'échec après `ReplaceBuildingActor` sans pièce de remplacement utilisait encore le pointeur de l'ancien mur ; il utilise le nom capturé avant l'appel (`WallActorName`). Plus aucun usage d'une pièce remplacée après l'appel (édition de mur, édition de cône/rampe, repose et réinitialisation).
- **Corrigé — documentation** : l'entrée `v2.12.0` du CHANGELOG ne dit plus que le cône est toujours en dernier ; `ConeJump` et `CounterRamp` posent le cône avant la rampe, comme les tests et `06_BUILD_FIGHT.md`.
- **Test portable final** : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0004 ms/bot, tick moyen 0,0430 ms, p99 0,1426 ms, max 3,0386 ms, budget 15 ms, 0 report ; profils distincts 24/24 boîte, 37/37 cône-édition, 39/39 rush ; 120 000 protections d'équipier et 60 000 casses de pièce ennemie ; places de patterns : boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52), rush 588 (81, 55) ; décisions : 3 300 contre-constructions sur 56 452 décisions engagées (5,84 %), 3 839 constructions étendues, 13 177 sélections de contre-construction et 617 de construction étendue dans la boucle ; test vert, JSON d'exemple valide.
- **Vérification statique** : 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) sous `WITH_SERVER_CODE` ; aucune nouvelle API versionnée ni nom propre à une version ; compilation MSVC validée par la CI Windows et release `v3.0.0-beta.2` avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`. Comportement en jeu non vérifié ici (aucun boot headless).

## [v3.0.0-beta.1] — 18 décembre 2026 — audit final et version bêta

### Audit final, corrections réelles et clôture de la journée build fight (v3.0.0-beta.1)

- **Version** : `VersionName()` passe à `3.0.0-beta.1` ; README, CHANGELOG, docs `01` à `06`, `TEST_VENDREDI.md` et `PLAN_CUSTOM_BOTS.md` portent le statut bêta et la version `v3.0.0-beta.1`.
- **Corrigé — rôles et seuils dans les tests** : les compteurs de rôles des tests de profils et de mix étaient étiquetés à l'envers (`ConeEdit`/`Rush`) ; les libellés utilisent maintenant l'index réel de l'énumération et les chiffres publiés sont boîte 24/24, cône-édition 37/37, rush 39/39. Le seuil de soin affiché par le statut et le log périodique vient de `BuildFightHealThreshold` (configuration `buildFightTurtleHealth` et part de soin du profil), au lieu d'une formule figée à 40 PV.
- **Corrigé — sur-construction du mur latéral** : `bSideWall` n'est plus ajouté aux patterns qui possèdent déjà leur mur latéral (`RetreatBox`, `RushRampWallRamp`, `RampSideWall`, `AntiTunnel`, `BoxCorner`, `ExitCover`, `DefensiveTower`) ; les tests vérifient l'absence de doublon sur ces boucles.
- **Corrigé — sortie de boîte** : `bBoxExit` n'efface plus `bCustomBuildFightBoxClosed` avant le succès réel de l'action ; le drapeau de cône au-dessus de la tête n'est posé que lorsque la file du cône démarre. En boîte fermée, la sortie passe par l'ouverture de mur existante (`EditWallWindow`) puis la poussée ; hors boîte fermée, `ExitCover` pose bien un mur devant et un mur latéral.
- **Corrigé — repli sans matériau payable** : `CounterRamp` et `AntiTunnel` ne sont plus choisis quand aucune pièce n'est payable ; la décision retombe sur les éditions gratuites `EnemyRampEdit`/`WallWindowEdit`, vérifiées par deux tests dédiés.
- **Corrigé — contrôleur** : état de build fight, file, récolte forcée, support et casse d'équipe réinitialisés quand CustomBots est désactivé ; le retour anticipé de la récolte forcée exige une cible vivante ; la file de couverture d'un équipier n'est plus vidée à chaque tick et les cellules de l'équipier passent par la grille réelle ; la ligne de tir de l'équipier est recalculée quand le mur ne coupe plus la ligne ; `IsPiecePlaceClear` autorise un mur de bord hors de la zone de corps d'un équipier pour que la boîte de soin puisse se fermer ; la réparation exige `IsBuildingRestricted()` faux et une ligne de vue dégagée ; les pièces ennemies éditées ou cassées doivent être `bPlayerPlaced` ; la classe, l'équipe et le nom de la pièce bloquante sont capturés avant `ReplaceBuildingActor` (plus d'usage après remplacement).
- **Supprimé comme mort** : déclarations et définitions inutilisées `PatternKindName`, `PatternKindLabel`, `PatternRarityName`, `BuildMaterialPressureName`, `BuildRushRampStep`, `BuildFightExitReasonName`, `BuildSideWallStep`, champ `bHasShotgun`, helpers `CompatRules` `BridgeKeepsNativeFlight`, `ShouldTakeOverNative`, `NativeKeepsOwnershipAfterPawnLoss`, getters `GetCustomTeamEdgeSide`/`IsCustomRushFollower`, auto-affectations, doublons d'appels et branches inutiles ; tests correspondants retirés.
- **Documentation** : chiffres de rôles et de patterns corrigés partout, pourcentages de rareté exacts, profils variables par graine au lieu des valeurs fixes v2.10, ordre du cône nuancé, sortie de boîte décrite selon le comportement réel, anachronismes v2.9 et mentions d'API supprimées, exemple de bilan à la version courante, protocole `v3.0.0-beta.1` ajouté en tête de `TEST_VENDREDI.md`.
- **Test portable final** : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0003 ms/bot, tick moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, budget 15 ms, 0 report ; profils distincts 24/24 boîte, 37/37 cône-édition, 39/39 rush ; 120 000 protections d'équipier et 60 000 casses de pièce ennemie ; places de patterns : boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52), rush 588 (81, 55) ; décisions : 3 300 contre-constructions sur 56 452 décisions engagées (5,84 %), 3 839 constructions étendues, 13 177 sélections de contre-construction et 617 de construction étendue dans la boucle ; test vert, JSON d'exemple valide.
- **Vérification statique** : 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) sous `WITH_SERVER_CODE` ; aucune nouvelle API versionnée ni nom propre à une version ; compilation MSVC validée par la CI Windows et release `v3.0.0-beta.1` avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`. Comportement en jeu non vérifié ici (aucun boot headless).

## [v2.12.0] — 18 décembre 2026 — bibliothèque de patterns étendue et contre-constructions

### Bibliothèque étendue, contre-constructions et sélection par les décisions existantes (v2.12.0)

- **Ajouté — six constructions étendues** : `DoubleRamp` (deux rampes parallèles ou en éventail par niveau, `BuildDoubleRampPattern`), `RampSideWall` (rampe et mur latéral au rush à découvert, `BuildRampSideWallPattern`), `ConeJump` (cône puis rampe, `BuildConeJumpPattern`), `BoxCorner` (deux murs perpendiculaires puis toit, `BuildBoxCornerPattern`), `ExitCover` (mur devant puis mur latéral avec poussée, `BuildExitCoverPattern`) et `HeightSurplus` (cône au-dessus de la rampe à chaque niveau, `BuildHeightSurplusPattern`). Toutes respectent le modèle pur existant : orientation, niveau sous plafond, matériau, aucun allié ni joueur sur la pièce, aucun sol refusé, cône en dernier dans un pas sauf `ConeJump` et `CounterRamp` où il part avant la rampe.
- **Ajouté — quatre contre-constructions** : `AntiBox` (casse du mur ou du toit à la pioche via la nouvelle action `BreakEnemyPiece` avant l'angle ou le cône), `AntiTunnel` (murs et rampe qui coupent le tunnel), `CounterRamp` (cône puis rampe au-dessus de la rampe adverse) et `AntiCone` (édition ou casse du cône avant le tir via `EditEnemyCone`), choisies sur la pièce adverse réelle déjà détectée (`bEnemyWallBlocks`, `bEnemyRampBlocks`, `bEnemyConeBlocks`, `bEnemyRushing`, `bEnemyAbove`, `HeightDelta`).
- **Ajouté — modèle et helpers** : `BuildPatternKindCount = 28`, `BuildPatternComboCount = 28 × 555 = 15 540` (`BuildPatternVariantsPerKind = 555`), `IsPiecePatternKind` et `IsCounterPatternKind` publics, `ActionForKind`/`BuildPatternForCombo` étendus aux dix types, styles toujours à 14–16 patterns (8 obligatoires + 6–8 optionnels parmi 20) pour que les bots ne jouent pas tous les mêmes nouveaux patterns.
- **Remplacé — sélection** : `ChooseBuildPattern` et `ChooseBuildFightLoop` utilisent `PickEditCounter` (contre-construction du style avec repli sur `EnemyConeEdit`, `EnemyRampEdit`, `WallWindowEdit`) et les branches cône/rampe/mur remplacées sont supprimées ; `ChooseBuildFightMode` envoie la rampe adverse vers `Height` (`CounterRamp`) et le mur d'un tunnel vers `Rush` (`AntiTunnel`) avant l'édition de secours ; `ChooseBuildFightLoop` sélectionne `CounterRamp`/`HeightSurplus`/`DoubleRamp`/`ConeJump` en hauteur, `RampSideWall` au rush à découvert, `BoxCorner` en rechargement, `ExitCover` sous feu et à la sortie de boîte, `AntiBox`/`AntiCone`/`AntiTunnel` selon la pièce réelle.
- **Ajouté — exécution contrôleur** : `AntiBox` trace la pièce ennemie bloquante, vide la file puis réutilise la boucle de pioche existante (`Harvest`/`SwingAtBuilding`) via `bCustomForcedHarvest`, nom unique qui remplace `bCustomTeamBreaking` et sert à `CustomBotsTeamBreakTick` comme au build fight ; `AntiCone` et `AntiBox` sont routés dans la branche d'édition du build fight ; `ExitCover` en sortie de boîte réutilise l'ouverture `EditWallWindow` existante ; les autres nouveaux patterns passent par la file de poses existante. Aucune nouvelle API versionnée, tout sous `WITH_SERVER_CODE`.
- **Supprimé** : ancienne borne `Kind < WallWindowEdit` remplacée par `IsPiecePatternKind`, anciennes branches strictes cône/rampe/mur de `ChooseBuildPattern` et `ChooseBuildFightLoop`, ancienne constante de combinaisons 10 000 (18 × 555) et ancien nom `bCustomTeamBreaking` ; aucun flag, aucun chemin en double, aucun code mort.
- **Test portable final** : `TestBuildFight` couvre les dix builders et helpers ; `TestBuildPatternLibrary` valide 15 540 combinaisons et 28 types ; `TestBuildFightCombat` adapte les contre-constructions au style ; nouveau `TestBuildFightExtended` (sélection des six constructions et quatre contre-constructions, styles 14–16, variété des nouveaux types) ; `TestLoad100Bots` : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0003 ms/bot, tick moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, budget 15 ms, 0 report ; places de patterns par rôle : boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52), rush 588 (81, 55) ; 3 300 décisions de contre-construction sur 56 452 décisions engagées (5,84 %), 3 839 décisions de constructions étendues ; boucle : 13 177 sélections de contre-construction et 617 constructions étendues ; profils distincts 24/24 boîte, 37/37 cône-édition, 39/39 rush ; 120 000 protections d'équipier et 60 000 casses de pièce ; test vert, 0 report.
- **Vérification statique** : nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle API versionnée ni nom propre à une version ; 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) n'utilisent que les accesseurs partagés existants (`LineTraceSingle`, `Harvest`, `StartBuildingQueue`, `ReplaceBuildingActor`, `GetEnemyPawns`, `TeamOfPawn`, `IsDead`, `bIsDBNO`, `GetClass`).
- **Documentation** : `03_COMBAT_AND_TURBO_BUILDING.md`, `05_TEAMPLAY_AND_DEBUG_TOOLS.md`, `06_BUILD_FIGHT.md`, `01_BRAIN_AND_STATES.md`, `TEST_VENDREDI.md` (bêta v2.12.0), `CustomBotsConfig.h`, `CustomBotsTypes.h`, README et CHANGELOG à jour.

## [v2.11.0] — 18 décembre 2026 — équipe, duo et identité de style par bot

### Construction coordonnée en duo et variation par bot (v2.11.0)

- **Ajouté — décisions pures d'équipe** : `ETeamBuildSupport` (`None`, `CoverDowned`, `CoverHealing`, `ProtectMate`, `BreakEnemyPiece`, `HighGroundSpread`, `Count`), `TeamBuildSupportName`, `FTeamBuildSituation`, `FTeamBuildDecision` et `ChooseTeamBuildSupport(Situation, Seed)`. Priorité : protection d'un équipier à terre ou qui se soigne (boîte `RetreatBox` sous menace proche, mur côté menace si la ligne est libre, sinon cône sans bloquer la ligne ; aucun geste sans matériau ou si l'équipier est déjà couvert), casse d'une pièce ennemie bloquant l'équipier ou le bot (pièce de l'équipier prioritaire ; cône, rampe ou mur), répartition de deux bots en hauteur sur des bords opposés (mur de bord si matériaux, cône attribué par graine, poussée latérale), puis protection d'un équipier en combat de construction à portée (mur côté menace, ou cône si la menace est inconnue ou si le mur couperait la ligne de tir de l'équipier ou du bot).
- **Ajouté — exécution contrôleur** : `CustomBotsTeamBuildTick` réutilise la file de poses existante `StartBuildingQueue` (murs, cône ou boîte centrés sur la cellule de l'équipier par décalage de grille) et vide une file ou une boucle de combat en cours pour couvrir un équipier à terre ou en soin avant la réanimation ou le soin. `CustomBotsTeamBreakTick` réutilise la boucle de pioche existante `Harvest`/`SwingAtBuilding` sur la pièce bloquante, sans nouvelle arme ni nouvelle API, garde de combat levé le temps du barrage. En hauteur, le mur latéral existant du mode `Height` prend le côté libre attribué. Compteur `CustomTeamProtections`.
- **Ajouté — identité de style par bot** : `BuildStyleCombatProfile(EBuildStyleRole Role, uint32_t Seed)` remplace l'ancien profil fixe par rôle ; le hash de `Style.Seed` (déjà dérivé de la graine de manche et de l'index du bot) fait varier portée, pièces avant le premier tir, part de défense et part de soin dans les bornes du rôle, sans donnée en double ni config par bot. Bornes : `Box` portée 0,82–0,88, 3–4 pièces, défense 0,66–0,74, soin 0,56–0,64 ; `ConeEdit` 0,97–1,03, 2–3, 0,46–0,54, 0,36–0,44 ; `Rush` 1,12–1,18, 1–2, 0,26–0,34, 0,21–0,29. Seuil de soin précoce dérivé : 49,3–50,7 PV / 46,0–47,3 PV / 43,5–44,8 PV ; 40 PV ou sans bouclier restent le socle commun.
- **Ajouté — lisibilité** : la ligne périodique existante `Battle Royale bots: %s at ...` (`LogAthenaBots`, sous `debugLog` seulement) garde sa phrase et ajoute `buildstyle`, `engage`, `pieces`, `heal`, `buildfight`, `team` et `protections` ; `FBotStatus`/`FormatBotStatusLine` (`cheat botsstatus <index|nom>`) ajoutent les mêmes champs après l'objectif. Aucun nouveau flag, aucun canal supplémentaire.
- **Supprimé** : l'ancienne signature `BuildStyleCombatProfile(EBuildStyleRole)` et ses valeurs fixes 0,85 / 1,00 / 1,15, 3 / 2 / 1, 0,70 / 0,50 / 0,30, 0,60 / 0,40 / 0,25 ; les appels internes et tests passent par `BuildStyleCombatProfile(Role, Style.Seed)`. Aucun code mort ni chemin en double : 18 patterns, 10 000 combinaisons, 7 modes et 3 rôles inchangés.
- **Test portable final** : `TestBuildFightDecisions` étendu (variation stable et bornée par rôle, 64 échantillons, profils distincts, priorité et branches d'équipe) ; `TestLoad100Bots` : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0001 ms/bot, tick moyen 0,0129 ms, p99 0,0180 ms, max 0,0651 ms, budget 15 ms, 0 report ; profils distincts : boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000 protections d'équipier (30 000 `protect-mate`, 30 000 `cover-downed`, 30 000 `cover-healing`, 30 000 `high-ground-spread`) et 60 000 casses de pièce ennemie ; décisions de style sur 1 800 ticks : boîte 44,0 % de défenses et 16,6 % de soins, cône/édition 24,2 % et 14,3 %, rush 24,1 % et 13,9 %. Test vert, 0 report.
- **Vérification statique** : nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle API versionnée ni nom propre à une version ; 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) n'utilisent que les accesseurs partagés `GetEnemyPawns`, `TeamOfPawn`, `IsDead`, `bIsDBNO`, `GetClass`, `LineTraceSingle`, `AddMovementInput`, `StartBuildingQueue` et la boucle `Harvest`/`SwingAtBuilding` existante.
- **Documentation** : `03_COMBAT_AND_TURBO_BUILDING.md`, `05_TEAMPLAY_AND_DEBUG_TOOLS.md`, `06_BUILD_FIGHT.md`, `01_BRAIN_AND_STATES.md`, `TEST_VENDREDI.md` (bêta v2.11.0), `CustomBotsConfig.h`, README et CHANGELOG à jour.

## [v2.10.0] — 18 décembre 2026 — décisions de combat en construction

### Combat en construction par style et sortie propre (v2.10.0)

- **Ajouté — profil par style** : `FBuildStyleCombatProfile` (`BuildStyleCombatProfile`) dérive du rôle existant (`Box`, `ConeEdit`, `Rush`) sans nouveau style ni donnée en double : portée d'engagement 0,85 / 1,00 / 1,15, pièces avant le premier tir 3 / 2 / 1, part de défense 0,70 / 0,50 / 0,30, part de soin 0,60 / 0,40 / 0,25 et seuil de soin précoce 50 / 46,7 / 44,2 PV (40 PV ou sans bouclier restent le socle commun). `Loop.HealThreshold` transmet le seuil à la retraite critique (`CustomBuildFightHealThreshold`).
- **Ajouté — recherche d'angle** : `bSeekAngle` sur ennemi abrité (connu par tir, attaquant, rush ou pièce endommagée) ou pièce ennemie fraîchement posée ; le rôle choisit la technique existante (tunnel rush, rampe/mur/tour boîte, rampe/mur/cône cône-édition) ou édite la pièce bloquante, strafe 1,0, aucun tir sans ligne de vue.
- **Ajouté — fenêtre d'attaque** : pièce éditée ouverte → mode `Edit`, `bAttackWindow`, un seul tir si l'ennemi est visible, l'arme utilisable, aucun allié sur la ligne, aucune pièce bloquante, la cadence par arme et les pièces du style posées ; repose dès le tir ou au bout de 0,45 s (`Combat.TimeSinceEdit` depuis `CustomEditedWallAt`). Pendant la fenêtre, les pièces manquantes du style peuvent être posées avant le premier tir. `bShoot` exclut `bOwnWallBlocks`, `bOwnConeBlocks` et `bEnemyPieceBlocks` : aucun chargeur gaspillé dans un mur.
- **Ajouté — poursuite** : `bPursue` quand l'ennemi fuit (échantillon 0,35 s, hausse de 80 uu ou plus, `bCustomBuildFightEnemyFleeing`) ou monte ; en `Height`, `Rush` ou `Defense`, le bot suit par rampe, cône, tunnel ou niveau (`RampToEnemy`, `WallRamp`, `RushRampWallRamp`, `DefensiveTower`) avec mur latéral (même en retake) et poussée vers l'ennemi ; une boîte fermée non critique et hors soin sort par `bBoxExit`.
- **Ajouté — défense de hauteur** : `bHoldHeight` en hauteur (niveau > 0) garde cône au-dessus, mur de bord et contre-rampe (`SlowEnemy`, `WallRamp`, `ConeOnSelf`, `CeilingBlock`), mur latéral et strafe 0,75 ; `bDescend` n'est autorisé que sous pression réelle (critique, `RecentDamage >= 35`, pièce à 60 PV ou moins, tir subi à 60 PV ou moins) ou manque de matériaux (stock total sous 30).
- **Ajouté — sortie propre** : `bDisengage` et `EBuildFightExitReason` (`NoMaterials`, `LowHealth`, `OutOfReach`, `ThirdParty`) ; tiers détecté dans `CustomBotsFillBuildFightSituation` (autre ennemi vivant hors cible à 1 200 uu ou moins) ; vie basse à 40 PV ou moins sans soin → sortie. La file est vidée, les actions arrêtées et le cerveau reprend son action existante (récolte, soin, butin, rotation ou objectif).
- **Ajouté — robustesse** : `IsPiecePlaceClear` refuse la cellule et le bord de tout autre joueur ou bot (`GetEnemyPawns`) en plus des coéquipiers ; `StartBuildingQueue` borne la file à `BuildPatternMaxPieces` (8) ; `CustomBuildFightPiecesPlaced` ne compte que les pièces réellement posées par la file build fight ; `bCustomBuildFightFirstShotFired` est posé dans `FireShot` ; aucun drapeau de construction sans matériau ni cible valide.
- **Supprimé (remplacé)** : défense uniforme « critique ou sous le feu » remplacée par sortie vie basse et défense du rôle (préventive à `400 + 900 × DefenseShare`, soit 1 030 uu boîte, 850 uu cône/édition en rechargement) ; soin réservé à 40 PV ou sans bouclier remplacé par seuil de rôle ; descente systématique au contact en `Rush` remplacée par pression réelle ou manque de matériaux ; repos uniquement après tir remplacé par la fenêtre bornée à 0,45 s ; exclusion `Defense` de la sortie de boîte remplacée par « hors soin et hors critique » ; garde `!bRetakeHeight` du mur latéral retirée ; contrôle des poses limité aux coéquipiers remplacé par tous les pawns.
- **Retiré comme mort** : aucune branche remplacée n'a été laissée en place (pas de flag ni de champ intermédiaire) ; l'ancienne constante de seuil de retraite, les anciennes décisions `bHeal`/`bDescend`/sortie de boîte et les anciens gardes de mur latéral et de pose sont supprimés du contrôleur et du module pur, remplacés par les champs uniques `PiecesPlaced`, `HealThreshold`, `ExitReason` et `bAttackWindow`.
- **Compteurs inchangés** : 18 patterns, 10 000 combinaisons, 7 modes et 3 rôles toujours comptés.
- **Test portable final** : `TestBuildFightDecisions` ajouté (grille de 15 décisions par style : boîte 13 défenses / 86,7 % et 3 soins / 20,0 %, cône/édition 9 / 60,0 % et 2 / 13,3 %, rush 7 / 46,7 % et 1 / 6,7 %) ; `TestLoad100Bots` : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0001 ms/bot, tick moyen 0,0108 ms, p99 0,0235 ms, max 0,0499 ms, budget 15 ms, 0 report. Décisions par style sur 1 800 ticks : boîte 43 200 boucles, 19 013 défenses (44,0 %), 7 192 soins (16,6 %), 8 451 tirs ; cône/édition 66 600 boucles, 16 101 défenses (24,2 %), 9 528 soins (14,3 %), 13 965 tirs ; rush 70 200 boucles, 16 947 défenses (24,1 %), 9 765 soins (13,9 %), 15 818 tirs. Test vert, 0 report.
- **Vérification statique** : nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle API versionnée ni nom propre à une version ; 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) n'utilisent que les accesseurs partagés `GetEnemyPawns`, `TeamOfPawn`, `IsDead`, `bIsDBNO`, `CustomEditedWallAt`.
- **Documentation** : `06_BUILD_FIGHT.md`, `03_COMBAT_AND_TURBO_BUILDING.md`, `01_BRAIN_AND_STATES.md`, `TEST_VENDREDI.md` (bêta v2.10.0), `CustomBotsConfig.h`, README et CHANGELOG à jour.

## [v2.9.0] — 18 décembre 2026 — techniques avancées de buildfight

### Tunnel, boîte, retake, cônes, murs latéraux et matériau tactique (v2.9.0)

- **Tunnel** : le style `Rush` en mode `Defense` sous le feu, non critique et hors intérieur, pose un pas de tunnel (`BuildTunnelCoverStep`) — murs latéraux droit et gauche, toit (cône) au niveau 1, mur et rampe avant — puis pousse et saute, dans la même file de poses et sous le plafond de hauteur.
- **Box fight** : la boîte de retraite devient complète (4 murs + toit cône ou toit plat au niveau 1, sol existant, ni rampe ni plancher) ; la fenêtre du mur avant s'ouvre pour tirer puis se repose ; boîte fermée, santé revenue et hors `Defense`, `bBoxExit` ouvre le mur avant (`EditWallWindow`) et pousse vers la sortie (`bDescend`).
- **Retake hauteur** : sur un ennemi au-dessus, hors intérieur, hors critique et sous le plafond de 3 niveaux, le mode `Height` passe avant `Defense` et pose un pas de retake (`BuildRetakeHeightStep`) — rampe et mur au niveau courant, cône sous les pieds, cône de protection au-dessus de la tête au niveau suivant si le plafond le permet — avec un délai d'escalade de 0,10 s au fusil et 0,14 s à la pompe ; les niveaux hors limite sont refusés.
- **Cônes de protection** : quand l'ennemi est plus haut ou que les tirs viennent du haut (`bFireFromAbove`), un cône sur soi (`bOverheadCone`) part avant le tir ; la gâchette reste retenue tant que le cône monte (`bCustomBuildFightConeBuilding`), puis le tir repart dès que la ligne est libre ou après l'édition du cône propre ; le cône est retenté après 2 s de menace ou quand elle disparaît.
- **Murs latéraux** : un mur sur le côté exposé (`bSideWall`, orientation 1 ou 3 selon la graine du style) est ajouté en tête de file pendant un rechargement (`ReloadIndex`/`ReloadUntil`), pendant le soin en boîte et lors d'un déplacement à découvert en `Rush` ou `Height` ; le tunnel, le retake et les patterns qui ont déjà un mur latéral ne le doublent pas.
- **Matériau tactique** : `ChooseBuildMaterial` prend une pression `EBuildMaterialPressure` (`FastExchange`, `Sustained`, `Heavy`) et les stocks réels — bois en échange rapide, brique ou métal quand le bois est court ou l'ennemi loin ou lourdement armé, métal puis brique puis seul bois payable sur gros dégâts (≥ 35 dégâts récents, pièce propre à 60 PV ou moins, ou tir subi à 60 PV ou moins, depuis le haut ou sous un ennemi au-dessus) ; un stock sous le coût d'une pièce n'est jamais choisi. Le contrôleur utilise directement `Loop.MaterialKind` pour le build fight et la réparation.
- **Compteurs inchangés** : 18 patterns, 10 000 combinaisons, 3 rôles de style et 7 modes ; les six techniques réutilisent les modes, les patterns et la file de poses existants, avec des décisions pures (`bTunnel`, `bRetakeHeight`, `bOverheadCone`, `bSideWall`, `bBoxExit`, `MaterialKind`).
- **Vérification** : `TestBuildFightAdvanced` couvre les six techniques, la boîte complète, la sortie, le plafond de hauteur, les délais et les stocks ; le test portable unique reste vert avec 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, tick moyen 0,0081 ms (seuil 0,05 ms), p99 0,0114 ms, max 0,0320 ms, budget 15 ms, 0 report. Vérification statique 10.40, 12.41, 13.40 et 14.60 sous `WITH_SERVER_CODE`, sans nouvelle API versionnée.
- **Documentation** : `06_BUILD_FIGHT.md`, `03_COMBAT_AND_TURBO_BUILDING.md`, `01_BRAIN_AND_STATES.md`, `TEST_VENDREDI.md` (bêta v2.9.0), README et CHANGELOG à jour.

## [v2.8.0] — 18 décembre 2026 — durcissement du buildfight, timings et validation

### Fiabilité, timings et styles en combat (v2.8.0)

- **Gestes sûrs** : le plafond de hauteur est appliqué à chaque pièce du build fight (`CanPlaceAtBuildLevel`, niveaux 0 à 2, 384 uu par niveau) et revérifié dans `BuildPiece` ; `IsPiecePlaceClear` refuse une pièce dans la cellule ou sur le bord d'un coéquipier (bots et joueurs), exige un sol à moins de 50 uu sous un mur ou une rampe de niveau 0 et laisse le support des niveaux supérieurs à la grille structurelle (ou à une trace sous la pièce quand la grille n'est pas disponible). Les actions d'édition vérifient la classe `RoofC`/`RoofS` ou `StairW`/`StairS` avant de remplacer, un cône propre n'est jamais retiré si la classe `RoofA` manque, et `ReplaceBuildingActor`, `NeedsRepair`, `RepairBuilding` gardent leurs gardes d'existence.
- **File jamais bloquée** : une pièce occupée, une case indisponible, un pattern vide ou un refus de pose vide la file et passe au pattern suivant du style (`NextBuildStyleSlot`, `CustomBotsBuildFightNextPattern`) ; une file sans progrès depuis plus de 0,3 s est abandonnée de la même façon, et une boîte encore en recharge cède sa place au pattern suivant au lieu d'attendre.
- **Timings de combat** : l'espacement entre tirs (`ShotSpacing` : pompe 0,12 s, fusil 0,20 s, sniper 0,24 s, autre 0,16 s) garde la gâchette sans retarder la construction, qui démarre dès qu'un matériau est payable ; la pièce éditée est reposée avant le tir suivant (`NextCustomBuildFightRestoreAt`, 0,10 s), et `RangeAttack` conserve la réaction de tir d'une cible du build fight cachée moins de 2,5 s derrière une rampe, un mur ou une fenêtre, pour tirer dès que la ligne revient. Tous les délais restent sous 0,4 s : strafe 0,24 à 0,38 s, attente de décision 0,05 à 0,12 s, cooldown de pattern 0,10 à 0,28 s, déplacement 0,05 à 0,30 s, action 0,10 à 0,28 s, garde-fou `CustomBuildFightLastActionAt` à 0,35 s.
- **Styles en combat** : chaque style reçoit un rôle déterministe (`BuildStyleRole` : `Box`, `Rush`, `ConeEdit`). Sous le même feu, le style boîte pose `RetreatBox` et tire depuis la boîte, le style rush répond par `RushRampWallRamp`, le style cône et édition pose `ConeOnSelf`. Le style rush monte à la hauteur même à la pompe puis redescend au contact pour finir à la pompe ; le style cône et édition joue le contact (mode `Rush` à 700 uu ou moins, cône et tir au contact sans nouvelle rampe).
- **Soins et repli** : 40 PV ou moins, ou sans bouclier (même à 100 PV), déclenchent `Defense` avec la boîte `RetreatBox`, `bHeal` si un soin utile est porté, et la retraite critique pose la boîte dans toutes les phases dès qu'il reste du bois ; sans boîte, la fuite est bornée à 2 s puis le bot revient au combat au lieu de fuir indéfiniment. Après le soin, la boucle reprend le combat et le tir, sans abandonner un ennemi à portée.
- **Fin d'échange** : ennemi mort, fui ou hors de portée, ou plus aucun ennemi connu : `CustomBotsResetBuildFight` vide la file, relâche la gâchette et arrête toutes les actions de build fight ; le bot reprend le butin, la rotation ou l'objectif de manche en cours, sans pièce posée après le combat.
- **Vérification statique** : nouveaux chemins sous `#if WITH_SERVER_CODE`, aucune nouvelle API versionnée ni nom propre à une version ; 10.40, 12.41, 13.40 et 14.60 (proxy 14.30) gardent les mêmes accesseurs existants (`ReplaceBuildingActor`, `NeedsRepair`, `RepairBuilding`, `LineTraceSingle`, `SphereOverlapActors`, `AddMovementInput`, `JumpPawn`).
- **Test portable final** : `TestBuildFightHardening` vérifie le plafond de hauteur, les rôles de style et trois patterns différents dans la même situation, la hauteur puis la fin à la pompe du style rush, le contact du style cône et édition, la boîte et le soin à 40 PV ou sans bouclier puis le retour au combat, l'arrêt complet en fin d'échange, l'espacement des tirs sans retard de construction et le plafond de 0,4 s pour tous les délais. `TestLoad100Bots` exécute la boucle de buildfight à chaque tick : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, tick moyen 0,0077 ms (seuil 0,05 ms), p99 0,0124 ms, max 0,0438 ms, budget 15 ms, 0 report.
- **Documentation** : `06_BUILD_FIGHT.md` et `03_COMBAT_AND_TURBO_BUILDING.md` (18 patterns et 7 modes), `01_BRAIN_AND_STATES.md`, README, `TEST_VENDREDI.md` (bêta v2.8.0) et CHANGELOG à jour.

## [v2.7.0] — 18 décembre 2026 — buildfight en combat rapproché

### Boucle de combat en construction (v2.7.0)

- **Décision pure de mode à chaque tick** (`ChooseBuildFightMode`, `ChooseBuildFightLoop` dans `CustomBotsBuildFight.h/.cpp`) : `None`, `Rush`,
  `Defense`, `Height`, `Edit`, `Repair`, `Fallback` (repli). Elle lit la
  distance, les PV (40 PV ou moins), le bouclier (sans bouclier sous 100 PV),
  les matériaux payables, l'arme tenue, le temps depuis le dernier tir, le
  temps depuis les dégâts du même ennemi, le toit ou l'intérieur, le niveau de
  hauteur, le style du bot et l'allié sur la ligne de tir.
- **Boucle de tick pure** : `bShoot`, `bBuildPiece`, `Pattern`, `bJump`,
  `bStrafe`, `bTakeHeight`, `bDescend`, `bEdit`, `bEditOwnCone`, `bRestore`,
  `bRepair`, `bBreakEnemyPiece`, `bHeal`, `bConeRequired`, `StrafeInterval`,
  `BuildSpacing` et `ThinkDelay`. Aucun tir sans ligne de vue, sans arme ou
  sur un allié ; au contact (≤ 300 uu), un cône sur l'ennemi ou sur soi part
  avant la première salve ; la construction attend l'espacement de la rafale
  (pompe 0,12 s, fusil 0,20 s, sniper 0,24 s, autre 0,16 s) ; la cadence de
  strafe dépend de l'arme (pompe 0,24 à 0,30 s, fusil 0,45 s, sniper
  0,55 s).
- **Construction non bloquante** : la file lancée par le build fight
  (`bCustomBuildFightQueue`) n'arrête plus le tir ni le déplacement. `Tick`
  appelle la boucle à chaque tick puis laisse `RangeAttack` tirer et se
  déplacer pendant que `TickBuildingQueue` pose la pièce ; la file ne se vide
  plus quand le bot sort de la case en strafant. Les files hors build fight
  gardent leur comportement bloquant d'origine.
- **Défense sous feu** : dès qu'un même ennemi blesse le bot, le mode
  `Defense` pose un mur, une rampe ou la boîte de retraite (40 PV ou sans
  bouclier), saute, strafe et garde sa cible ; une pièce fissurée passe en
  `Repair`, une pièce détruite est remplacée par la file de défense ou le mur
  défensif existant dans la même case. Le soin sous 40 PV reste porté par la
  retraite critique existante.
- **Hauteur et replacement** : au fusil ou au sniper, `Height` monte une
  rampe, une tour ou le rush du style, plafonné à 3 niveaux (1 152 uu) ; au
  contact à moins de 450 uu avec un niveau pris, `bDescend` pousse vers
  l'ennemi pour finir à la pompe. En intérieur ou sous un toit (trace
  au-dessus du bot), les rampes sont exclues au profit des murs, du plafond
  et des cônes.
- **Édition pour tirer et repose** : un mur ou un cône propre qui bloque la
  ligne déclenche `Edit` (mur par `CustomBotsWallEditTick`, cône par la
  nouvelle action `EditOwnCone`, classe `RoofA` si elle existe, sinon retrait
  type 2) ; dès qu'un tir part à travers la pièce éditée, `RestoreEditedWall`
  repose la classe solide d'origine avec la même équipe. Un cône, une rampe
  ou un mur adverse bloquant ou en rush est édité par `EditEnemyCone`,
  `EditEnemyRamp` ou l'édition de mur, au lieu de reculer.
- **Détection et stabilité** : la situation distingue le mur propre, le cône
  propre, le mur/la rampe/le cône adverse, une pièce éditée déjà ouverte et une
  pièce propre fissurée ; un cône propre au-dessus de la tête n'est pas pris
  pour un toit ; le cône de contact est retenté après 2 s ou au-delà de
  420 uu ; chaque action garde son cooldown (0,25 à 0,45 s).
- **Vérification statique** : nouveaux chemins sous `#if WITH_SERVER_CODE`,
  aucune nouvelle API versionnée ni nom propre à une version ; 10.40, 12.41,
  13.40 et 14.60 (proxy 14.30) partagent les mêmes accesseurs existants
  (`ReplaceBuildingActor`, `NeedsRepair`, `RepairBuilding`, `LineTraceSingle`,
  `AddMovementInput`, `JumpPawn`).
- **Test portable** : `TestBuildFightCombat` vérifie les sept modes, la
  cadence, le cône avant tir, la construction entre rafales, la défense à
  40 PV ou sans bouclier, le saut et le strafe, la réparation, l'édition de mur
  et de cône propres, la repose après tir, l'édition des pièces adverses
  (mur, rampe, cône) contre un rush, l'intérieur et le toit sans rampes, le
  plafond, la descente au contact, le repli sans matériaux, l'interdiction de
  tir sans ligne de vue, sans arme ou sur un allié, et l'enchaînement complet
  cône → tir → défense → édition → repose → anti-rush. `TestLoad100Bots`
  exécute le cerveau, le choix de pattern et la boucle de buildfight à chaque
  tick : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, tick moyen
  0,0088 ms (seuil 0,05 ms), p99 0,0200 ms, max 0,1192 ms, budget 15 ms,
  0 report.
- **Documentation** : `06_BUILD_FIGHT.md` (boucle de combat et vérification),
  `03_COMBAT_AND_TURBO_BUILDING.md`, `01_BRAIN_AND_STATES.md`, README,
  `TEST_VENDREDI.md` (bêta v2.7.0) et CHANGELOG à jour.

## [v2.6.0] — 18 décembre 2026 — bibliothèque de patterns de build

### Build patterns et build fight (v2.6.0)

- **Bibliothèque de 18 patterns purs** (`CustomBotsBuildFight.h/.cpp`) :
  mur simple, double mur-rampe, rampe vers l'ennemi, rampe vers le haut,
  rampe en retour, plafond bloquant, plancher sous soi, cône sur soi, cône
  sur l'ennemi au contact, boîte de retraite (4 murs + rampe ou cône), tour
  défensive (mur, rampe, plancher, mur), rush rampe-mur-rampe continu
  (2 à 3 niveaux, plafond du build respecté), édition de mur pour une fenêtre
  de tir, édition de cône adverse, édition de rampe adverse, repose
  immédiate du mur édité en défense, réparation d'une pièce endommagée sous
  tir et ralentissement (mur puis rampe latérale).
- **10 000 combinaisons** communes, rares et épiques (environ 70 %, 22 % et
  8 %), générées sans allocation à partir de la graine et d'un index de
  combinaison ; toutes les pièces ont une face, un niveau et un ordre
  déterministes.
- **Style par bot** : chaque bot tire de la graine de manche et de son index
  un sous-ensemble ordonné de 14 à 16 patterns, qui garde toujours une boîte,
  un rush, un cône et les actions d'édition/repose/réparation. Deux bots ne
  partagent ni le même ordre ni les mêmes combinaisons.
- **Choix pur selon la situation** (`ChooseBuildPattern`) : distance, hauteur
  de l'ennemi, pente, intérieur/toit, PV et bouclier (boîte à 40 PV ou sans
  bouclier), arme tenue (pompe, fusil, sniper, explosif), pièce bloquante
  (mur, cône, rampe), pièce endommagée, matériaux et graine/counter.
- **Matériaux** : le bois reste prioritaire ; pierre et métal prennent le
  relais quand le bois manque ou que l'ennemi est loin ou lourdement armé ;
  sous 30 pièces d'un matériau, le bot change de matériau ou construit avec
  ce qui reste ; seuils de récolte existants conservés.
- **Branchement réel** : `StartBuildingQueue` accepte le matériau choisi par
  la bibliothèque ; les rampes acceptent les quatre orientations
  (`RampForward`, `RampRight`, `RampBack`, `RampLeft`) avec la même grille,
  les mêmes contrôles de case claire, de support, de hauteur et de coût ; les
  actions d'édition, de repose et de réparation utilisent les accesseurs
  natifs existants (`ReplaceBuildingActor`, `NeedsRepair`, `RepairBuilding`)
  sans nouvelle API versionnée, sous `WITH_SERVER_CODE`.
- **Test portable** : `TestBuildFight` vérifie chaque pattern, les matériaux
  et les plafonds ; `TestBuildPatternLibrary` vérifie les 10 000 combinaisons,
  leur répartition de rareté, les styles, la variété entre bots et le choix
  par situation. Mesure 100 bots : 1 800 ticks, 180 000 mises à jour cerveau,
  tick moyen 0,0235 ms, p99 0,0311 ms, max 0,0520 ms, budget 15 ms, 0 report
  (moyenne sous le seuil de 0,05 ms).
- **Documentation** : `06_BUILD_FIGHT.md` réécrit, `03_COMBAT_AND_TURBO_BUILDING.md`,
  README, `TEST_VENDREDI.md` (bêta v2.6.0) et CHANGELOG à jour.

## [v2.5.0] — 18 décembre 2026 — release candidate de la nuit

### Bilan de la nuit (passes 1 à 5)

Cinq passes livrées sans boot ni test en jeu headless : rush pompe et combat
rapproché (v2.1.0), ressources/butin/atterrissage/escouade (v2.2.0), fin de
manche, dernier cercle, rotations et véhicules (v2.3.0), gameplay de saison,
objectifs, pièges/explosifs et spectateur (v2.4.0), puis stabilité,
performances, observation et diagnostic (v2.5.0). Le test portable unique
couvre les passes 1 à 5 ; la compilation MSVC est faite par la CI Windows.

### Stabilité et performances (v2.5.0)

- **Robustesse des chemins ajoutés** : un bot qui perd son contrôleur est
  retiré du runtime avant libération (`OnBotRemoved`, appelé par
  `RemoveSurplusBots`), les pointeurs bruts ne sont plus utilisés après coup ;
  un pawn en train de mourir (`bIsDying`/`IsDead`) est traité comme mort par
  le cerveau ; un joueur ou un état en pending kill est ignoré par le
  spectateur ; un pickup détruit ou sans définition est ignoré ; un piège
  n'est plus posé par un pawn mourant ; un véhicule détruit ou libéré réinitialise
  la conduite ; les dégâts d'objectif ne s'accumulent plus une fois
  l'objectif terminé ; un watcher d'arme en pending kill n'est plus lié.
- **Mesure 100 bots** : le test portable passe à 100 bots et 1 800 ticks avec
  moyenne, p99 et max du tick ; le budget reste 15 ms. Run final :
  100 bots, 1 800 ticks, 180 000 mises à jour cerveau, tick moyen 0,0059 ms,
  p99 0,0120 ms, max 0,0752 ms, budget 15 ms, 0 report.
- **Bilan de manche lisible** : une seule ligne
  `CustomBots: match summary: v2.5.0, seed 0x..., duration ..., N bots,
  objectives X/Y [...], kills ..., builds ..., storm deaths ..., winner ...,
  states [...], ... brain updates, avg ... ms, max ... ms, ... deferred
  reports, ... overruns; counters: ...` ; la ligne d'init indique aussi la
  version et la graine.
- **Diagnostic console** : nouvelle commande unique
  `cheat botsstatus [index | name]` (déclarée dans `corecheats`, catégorie
  World), qui répond en une ligne : état de la manche (version, graine,
  durée, bots suivis/créés/vivants, objectifs, kills, constructions, morts
  tempête, gagnant, temps cerveau) ou état d'un bot (nom, index, équipe,
  état, vie/bouclier, matériaux, kills, constructions, ramassages, coffres,
  objectif et progression). Aucun log périodique ajouté ; `debug` reste
  désactivé par défaut.
- **Test portable** : `TestLoad100Bots` (100 bots, 1 800 ticks, moyenne,
  p99, max, budget, 0 report) et `TestPass5StabilityAndDiagnostics`
  (version, ligne de bilan, statut de manche, statut de bot, bot introuvable) ;
  les tests des passes 1 à 4 restent appelés par le même exécutable.
- **Documentation** : `TEST_VENDREDI.md` bêta v2.5.0 (liste courte ordonnée
  pour Orlan), README et docs/custom-bots à jour.

## [v2.4.0] — 18 décembre 2026

### CustomBots — gameplay de saison bout en bout

- **Objectifs de manche** : chaque bot choisit un objectif de saison
  (`ChooseSeasonObjective` / `SeasonObjectiveTarget` : éliminations, dégâts,
  ramassage, coffres, tempête évitée, POI nommé ; pondération par saison
  10.40/12.41/13.40/14.60) et le suit dans le cerveau comme un but à part
  entière (`FBotSnapshot::bPursueObjective` / `ObjectiveState`, priorité après
  Storm/Regroup/Hunt et avant Search/Loot). Progression lue sur les compteurs
  réels (kills, dégâts infligés via `OnBotDamaged`, objets ramassés
  `GetPickedUpItems`, conteneurs `GetContainersSearched`, sortie de tempête,
  arrivée à moins de 15 m du POI) ; objectif accompli marqué dans
  `FMatchSummary` (`ObjectivesChosen/Completed`, compteurs par type,
  `FormatMatchObjectives`) et toast console plafonné à 12 par manche.
- **Ramassage** : ordre strict arme > munitions > soins > boucliers >
  matériaux > objet de saison (`ClassifyLootCategory`, `SeasonLootPriority`)
  appliqué au score de butin du contrôleur ; les armes gardent leur score de
  classe/rareté existant, les objets de saison passent après les matériaux.
- **Pièges et explosifs** : `ChooseTrapDecision` remplace `ShouldPlaceTrap` :
  piège sur ennemi qui rush à portée (`TrapPlaceDistance`) ou pour couvrir la
  retraite quand les PV sont sous `criticalRetreatHealth` et le poursuivant à
  moins de 1,5 × portée ; tout piège porté dont la classe Blueprint contient
  floor/wall/ceiling reste posé (pièges de glace/fumée/rebond 12.x et piège
  de saut 13.40 compris s'ils exposent cette classe). Un tir explosif
  (lance-roquettes, lance-grenades, bazooka, C4/grenades via la classe
  Launcher) exige cible visible, distance 6–70 m et zone dégagée : aucun
  coéquipier à moins de 5 m du point d'impact (`ShouldUseExplosive`).
- **Tempête, spectateur et fin de manche** : un bot mort (tempête, chute,
  bot ou joueur) entre en spectateur ; `FindPlayerToSpectate` suit l'ordre de
  `ChooseSpectateTarget` : tueur s'il est vivant, sinon coéquipier vivant
  (même escouade en grande équipe), sinon dernier joueur ou bot vivant,
  jusqu'à la fin de la manche ; `OnMatchEnded` écrit le bilan avec la liste
  des objectifs accomplis et `StartEndGamePhase` termine la manche.
- **Objets et saisons** : poissons curatifs déjà reconnus par les tags de
  soin 12.41 ; objets de saison ramassables comptés dans la priorité de
  butin ; `ShouldUseFrontalPower` (pouvoirs de face, cible visible à portée,
  dot >= 0,5) et `ShouldRefuelBeforeTrip` / `FuelNeededForTrip` (carburant
  avant un long trajet) sont fournis comme décisions pures testées, sans être
  branchés : le SDK de ce dépôt n'expose ni API de carburant de véhicule, ni
  pouvoir Marvel, ni drone, ni pêche, ni objectifs de map 12.x (capture,
  coffres à temps, zones mutantes) ; la chasse aux boss MANG existante reste
  le seul objectif de boss. Aucun comportement inexistant n'est simulé.
- **Portabilité et charge** : code partagé sous `#if WITH_SERVER_CODE`,
  aucune nouvelle touche de cheat ni registre, aucune nouvelle allocation
  dans la boucle du cerveau (objectifs stockés dans `FBotRuntime`) ; test
  portable `TestPass4SeasonGameplay` ajouté (objectifs, priorité de
  ramassage, piège/explosif, spectateur, fin de manche, carburant, pouvoirs,
  priorité cerveau). Vérification : `bash tools/tests/custombots/run_tests.sh`
  vert (99 bots, 1 800 ticks, 178 200 mises à jour, tick moyen 0,0030 ms,
  max 0,0560 ms, budget 15 ms, 0 report) ; compilation MSVC par la CI et test
  en jeu non effectués ici.

## [v2.3.0] — 17 décembre 2026

### CustomBots — fin de manche, dernier cercle, grandes rotations et véhicules

- **Prochain cercle et priorité tempête** : `ShouldRotateToNextCircle` calcule
  le trajet vers le cercle suivant tamponné à 450 uu/s plus 15 s de réserve
  (ou part immédiatement dans la tempête ou si le temps de fermeture est
  inconnu) ; `ShouldFightDuringRotation` réserve le combat d'une rotation à
  un ennemi visible au contact, hors tempête, hors retard de zone et contre
  un ennemi dans la tempête, et seulement si PV + bouclier du bot >= ceux de
  l'ennemi ; `ShouldHealBeforeRotation` et `bCustomHealBeforeRotation` font
  prendre un soin ou un bouclier au bot blessé encore en zone sûre avant de
  partir (garde `Heal` assouplie, annulation en combat conservée) ;
  `RangeAttack` abandonne une cible entrée dans la tempête et interdit le
  rush pompe en tempête ou depuis la tempête ; `Storm` vise le point
  intérieur à 120 uu près.
- **Dernier cercle** : `IsEndgameCircle` (cercle suivant <= 4500 uu ou <= 10
  vivants), `EffectiveRegroupRadius` (plafonné à 1400 uu en endgame),
  `EndgameHoldPosition` (point de tenue à 25–40 % du rayon, dispersé par
  graine et index, couvert conservé dans la moitié intérieure),
  `EndgameLookYaw` (balayage des angles ±70°), `ShouldHoldEndgamePosition` :
  dans `Wander`, un bot inactif du dernier cercle tient sa position et
  surveille les angles au lieu de courir en rond ; `ShouldBuildEndgameDefense`
  déclenche le tarp existant ou une défense en endgame sur ennemi visible à
  portée de build, avec matériaux et jamais en rotation ; retraite critique
  relevée à 60 PV / 30 bouclier en endgame.
- **Véhicules** : priorité Quadcrasher > voiture (`Car`, 13.40+) >
  Driftboard > Bulle Mobile > Motorboat sur l'eau (`IsWaterContext` par
  trace du sol sous le bot, plus de bateau choisi à terre) ; un véhicule sert
  aussi une chasse lointaine (> 80 m, hors ennemi visible à moins de 35 m) ;
  sortie `PlacePawnBesideVehicle` booléenne avec `IsSafeVehicleExitGround`
  (350 uu max, refuse eau profonde et fosse, attend 0,5 s et réessaie plutôt
  que de déposer le pawn) ; abandon si moins de 200 uu en 2 s
  (`ShouldAbandonStuckVehicle`), braquage latéral après 0,75 s de blocage et
  physique conducteur réappliquée chaque frame pour repartir après contact ;
  après descente, placement sur sol dégagé et `ForceNetUpdate`.
- **Escouade en fin de partie** : `CustomBotsShareTick` (toutes les 2 s, hors
  combat et menace) dépose via `DropItem` un soin de réserve
  (`ShareHealCount`, garde le dernier) ou l'excédent de munitions
  (`ShareAmmoCount`, au-dessus de la réserve du donneur, jusqu'à la moitié
  de sa réserve pour un coéquipier qui a l'arme correspondante) ; le rayon de
  regroupement resserré s'applique au runtime et à `StayWithTeam` ; le tarp
  et les positions de tenue évitent la même case de construction qu'un
  coéquipier (`SharesBuildCell`) ; la réanimation reste refusée dans la
  tempête ou sous menace ennemie.
- **Fin de manche propre** : `NoteMatchWinner` enregistre le premier nom
  gagnant (joueur ou bot) et `FormatMatchCounters` l'ajoute au bilan
  (`winner ...`), sans changer le format quand aucun gagnant n'est connu ;
  vivants, kills, constructions et morts par tempête restent ceux du bilan
  existant.
- **Tests portables** : `TestPass3EndgameVehicles` couvre le choix du
  prochain cercle, la priorité tempête contre combat, le soin avant rotation,
  le dernier cercle (rayon, tenue, balayage, défense), le choix et la sortie
  de véhicule, le partage soins/munitions et le nom du gagnant. Vérification :
  `bash tools/tests/custombots/run_tests.sh` vert (99 bots, 1 800 ticks,
  178 200 mises à jour cerveau, tick moyen 0,0033 ms, max 0,50 ms, budget
  15 ms, 0 report), `git diff --check` propre ; compilation MSVC (CI) et test
  en jeu non effectués ici.
- **Vérification statique** : nouveaux chemins sous `#if WITH_SERVER_CODE`
  côté contrôleur, aucune nouvelle API versionnée ; 10.40, 12.41, 13.40 et
  14.60 (proxy 14.30) partagent ces chemins. Aucune API de glissade dans ces
  builds (sprint et saut existants seuls, glissade ignorée proprement) et pas
  de potion de vitesse distincte identifiée (soins et boucliers avant
  rotation).

## [v2.2.0] — 17 décembre 2026

### CustomBots — ressources, butin, atterrissage et escouade pour que le rush tienne la manche

- **Armes et munitions** : ordre joueur strict pompe > fusil > pistolet >
  pioche (`EWeaponTier`, `WeaponTierOf`, `WeaponPriorityRank`), remplacement
  d'une arme par classe puis rareté (`IsWeaponUpgrade`), priorité de ramassage
  des armes (`WeaponLootPriority`, `LootPickupPriority`) ; réserves de
  munitions par classe (`AmmoReserveTarget` : pompe 80, fusil 120, pistolet
  100, arme non portée 30), ramassage plafonné et surplus laissé au sol ; la
  pompe vide est rechargée avant tout changement d'arme ou rush
  (`ManageWeapon`) et le rush n'est lancé qu'avec une pompe chargée ou
  infinie (`IsShotgunRushReady`). En inventaire plein, la nouvelle arme ne
  remplace l'ancienne que si elle est meilleure, sinon elle est ignorée.
- **Matériaux** : récolte quand le total passe sous `materialHarvestTarget`
  ou qu'un type passe sous 30 (`TotalMaterials`, `NeedsMaterials`,
  `MostNeededMaterial`), jamais en combat ni en rotation ; `Harvest` cible
  le type le plus bas ; les caisses de matériaux et le loot au sol sont
  ouverts/ramassés quand les réserves sont basses ; `ShouldFallBackToGroundFight`
  et `CanAffordRushStep` passent le bot en combat au sol quand le prochain
  pas de rush n'est pas payable, au lieu de poser des pièces à sec.
- **Butin intelligent** : score de ramassage par urgence (munitions
  manquantes, matériaux bas, soin manquant, arme utile, puis le reste) via
  `LootPickupPriority` ; coffres ouverts seulement si le contenu est utile
  (munitions selon `AmmoReserveTarget`, matériaux bas, arme ou soin
  manquant), rythme accéléré (recherche 0,75 s, pickup 0,4 s) ; tout butin
  hors zone ou sous la rotation est ignoré et la cible en cours est
  abandonnée (`IsLootInStorm`), aucun bot ne reste planté devant un objet
  inutile.
- **Atterrissage et déplacement** : score de POI par butin et nom
  (`LandingSpotScore` : grande ville nommée ×1,6, pénalité foule et
  coéquipiers), pour les bots CustomBots et natifs ; détection de toit par
  trace au-dessus des points de butin et choix toit/sol déterministe
  (`ShouldLandOnRoof`, environ 72 % de toits quand le POI en a), point de
  saut sur le toit puis `BreakDownFromRoof` vers l'intérieur, sinon au sol ;
  dispersion d'atterrissage par bot (`LandingSpreadOffset`, 0,15 à 0,70 du
  rayon, réduite sur toit) pour éviter les bots collés ; séparation douce,
  stagnation étagée 1,5 / 2 / 2,5 s et abandon de cible à 3,5–5 s déjà
  branchés et couverts par les tests.
- **Coordination d'escouade en rush** : le coéquipier le plus proche du même
  objectif suit l'attaquant (`ShouldFollowRushAttacker`), prend un angle
  différent du sien (`SquadFollowApproach` : jamais le même, flanc ou
  superposition, `FollowerUsesRamp` seulement en `Overhead`), se place sur le
  côté opposé (`SquadFollowSide`) à un point de soutien en retrait
  (`SquadSupportPoint`), décale sa case de construction si elle est partagée
  (`SharesBuildCell`, clé 512 × 512 × 384) et ne monte pas la même rampe ;
  en fin de combat, `Regroup` et `Heal` regroupent et soignent le duo.
- **Pont Phoebe 12.x** : ces règles passent par la même logique
  `CustomBots` que les bots Core ; côté Client/Redirect, les nouveaux appels
  CustomBots du contrôleur restent sous `#if WITH_SERVER_CODE` (aucun
  include supplémentaire hors garde).
- **Tests portables** : `TestPass2ResourcesLootSquad` couvre la priorité et
  la classe des armes, les réserves de munitions, `IsShotgunRushReady`, les
  seuils de matériaux et le repli au sol, le score de POI, le choix de toit,
  la dispersion, le loot sous la tempête, l'angle et le côté d'escouade, le
  point de soutien, la case de construction partagée et les délais de
  stagnation. Vérification : `bash tools/tests/custombots/run_tests.sh` vert
  (99 bots, 1 800 ticks, 178 200 mises à jour cerveau, tick moyen 0,0043 ms,
  max 2,24 ms, budget 15 ms, 0 report), `git diff --check` propre ;
  compilation MSVC (CI) et test en jeu non effectués ici.

## [v2.1.0] — 17 décembre 2026

### CustomBots — combat de vrais joueurs et prise en main complète Phoebe

- **Rush agressif au fusil à pompe** : dès qu'un ennemi (joueé ou bot) est
  connu à portée de pompe (ou rapidement atteignable), le bot équipe sa pompe
  et fonce sur lui sans hésiter ni rester à distance (`ShouldShotgunRush`,
  `ShotgunRushRange`), tire dès qu'il est à portée, saute et strafe ; aucun
  bot ne reste passif avec une cible. Les bots s'attaquent entre eux avec la
  même logique.
- **Rampes de rush continues** : en rush, le bot enchaîne rampe + mur +
  plancher vers la cible, dans la limite de hauteur du
  build (`maxRampFloors`, plafond 3 niveaux de 384 uu = 1152 uu ;
  `MaxRushRampLevelsForBuild`, `RushRampLevelsToTarget`, `CanRaiseRushRamp`,
  `ShouldStopRushRamp`, `RushRampHeightUnits`) ; à la hauteur max ou une fois
  la hauteur de la cible atteinte, la montée s'arrête et le bot engage.
- **Attaque frontale ou décalée** : `ChooseAttackPlan` choisit de face, de
  flanc (côté décalé) ou par-dessus (rampe) selon le couvert, la hauteur et
  l'orientation, avec la graine de manche et un compteur par combat ; le rush
  pompe à bout portant reste majoritairement frontal. Même logique sur tous
  les builds (10.40, 12.41, 13.40, 14.60).
- **Combat rapproché** : saut et strafe en fight, pompe prioritaire au rush,
  édition d'un mur allié ou adverse à courte portée même hors focus Hunt
  (`ShouldCloseQuarterEdit`), et règle de tir unique `CanFireAtTarget` :
  jamais sans ligne de vue (sauf boîte adverse prise) ni sur un allié, y
  compris pendant le rush.
- **Prise en main complète Phoebe (12.x, 13.40, 14.x)** : le pont prend le
  pawn dès le départ de la manche (échauffement, bus, vol de départ, chute,
  parachute) et ne le rend plus à Epic avant la mort, la fin de manche ou
  `enabled: false`. Le vol du bus jusqu'à l'atterrissage est piloté par le
  CustomBot : plan de vol et POI (`UpdateFlightPath` inclut les bots natifs),
  heure de saut optimale, sortie du bus (`TickNativeAircraft`), descente et
  parachute vers le POI (`FreeFalling`). Le BT Epic ne peut plus reprendre la
  main : `RunBehaviorTree` est bloqué pour un bot possédé, `ExitAircraft` ne
  relance plus le BT, `RestartBrainOf` de l'embarquement est sauté,
  `RefreshNative` arrête tout BT relancé et conserve la propriété après une
  mort/respawn, faille, tremplin ou réanimation ; `enabled: false` rend la
  main au BT de base (`ReleaseNative`, `StartNativeBrain`).
- **Tests portables** : `TestCompatRules` couvre la prise en main dès le
  départ et la conservation de propriété ; `TestPlayerCombatAndTakeover`
  couvre le choix de mode d'attaque (déterminisme, variété, couvert/hauteur),
  le rush pompe, l'édition rapprochée, la règle de tir, la hauteur de rampe
  et l'enchaînement rampe + mur + plancher. Vérification : `bash
  tools/tests/custombots/run_tests.sh` vert (99 bots, 1 800 ticks, 178 200
  mises à jour cerveau, tick moyen 0,0046 ms, max 2,07 ms, budget 15 ms, 0
  report) et `git diff --check` propre ; compilation MSVC (CI) et test en jeu
  non effectués ici.

## [v2.0.0-beta.1] — 17 décembre 2026

### CustomBots — première bêta : un seul cerveau, variations par manche, bilan complet

- **Doublons de base supprimés sous CustomBots** : la réaction aux dégâts
  n'appelle plus `DefensiveBuilding` ni `Bunker` (le mur au premier tir, la
  boîte et la retraite restent décidés par `CustomBotsTurboBuild`,
  `CustomBotsCriticalRetreat` et `CustomBotsEndgameTarp`), `Heal` ne pose plus
  la boîte de base, et les branches de loot opportuniste du marqueur
  d'escouade (`Loot(4000)`, `Loot(1500)`/`SearchContainer(1500)` à l'arrivée)
  sont coupées. Helpers purs dans `Core/Public/CompatRules.h` :
  `ShouldUseBaseDefensiveBuild`, `ShouldUseBaseOpportunisticLoot` ;
  `CustomBots` désactivé garde le comportement de base strictement inchangé.
- **Logs par bot** : le statut toutes les 20 s et `LogMovementDiagnostics` ne
  s'écrivent plus en match CustomBots normal (`ShouldLogBotStatus`), sauf avec
  `debug: true` (ou CustomBots désactivé). Une seule ligne d'avertissement par
  capacité absente reste la règle.
- **Pont Phoebe — jamais de retour à Epic en vol** : un pawn pris en main puis
  remis en chute/parachute (faille, tremplin) reste piloté par le vol
  CustomBots (`BeginFreeFalling`), sans rendre la
  main au BT Epic avant l'atterrissage ; `IsEpicNativeBrainAllowed` formalise
  la règle « BT Epic seulement si le pont ne possède pas le pawn ». Le bus et
  l'échauffement restent Epic (moteur), le sol est CustomBots jusqu'à la fin
  de manche.
- **Variété d'une manche à l'autre** : graine de manche (`GetMatchSeed`) =
  `buildSeed` configuré mélangé à une part aléatoire (temps + `FMath::Rand`)
  tirée à `OnMatchInit` ; `InitializeSkills` prend la graine de la manche, le
  slot du bot restant dans l'octet bas. Chaque manche change donc les patterns
  de construction et les décisions d'engagement de chaque bot.
- **Bilan de manche** : `FMatchSummary` porte `AliveBots`, `Kills`, `Builds`
  et `StormDeaths` (bots encore en match, éliminations des bots, pièces
  construites via `GetPiecesBuilt`, morts hors zone sûre via `NoteStormDeath`
  dans `OnPossesedPawnDied`), remplis à `OnMatchEnded` depuis
  `GetAliveBotCount()`, `GetKills()` et `GetPiecesBuilt()` ;
  `FormatMatchCounters` les affiche en tête (`alive X, kills Y, builds Z,
  storm deaths W, ...`).
- **Tests portables** : `TestCompatRules` couvre les 5 nouveaux helpers (dont
  l'absence de double cerveau : CustomBots on/off, surplus, pawn pris en
  main), `TestReactionsAndSummary` couvre les nouveaux compteurs et
  `BuildSeedForBot` (slot dans l'octet bas, graines de manches différentes →
  patterns différents). Vérification : `bash tools/tests/custombots/run_tests.sh`
  vert (charge 99 bots : 1 800 ticks, 178 200 mises à jour cerveau, tick
  moyen 0,0030 ms, max 0,0558 ms, budget 15 ms, 0 report) et `git diff
  --check` propre ; compilation MSVC (CI) et test en jeu non effectués ici.

## [v1.14.0] — 17 décembre 2026

### CustomBots — remplacement 1:1 des décisions de base

- **Ordre des objectifs piloté par le cerveau** : quand `CustomBots::IsEnabled()`
  est vrai et que l'état du cerveau n'est pas `None`, `ChooseGoal` n'utilise
  plus l'ordre de base. `BuildGoalActionOrder` (helpers purs
  `GoalActionForState` / `GoalActionName` / `BuildGoalActionOrder`) donne
  l'exécuteur de l'état courant puis ceux de priorité inférieure dans l'ordre
  du cerveau (`Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI
  > Wander`), jusqu'à `Wander` qui aboutit toujours. Chaque état appelle
  l'exécuteur du contrôleur correspondant (`Storm`, `StayWithTeam`,
  `Investigate`, `SearchContainer`, `Loot`, `Harvest`, `SelectNextPOI`,
  `Wander`) ; aucun repli sur l'ordre de base tant que le cerveau est actif.
  `CustomBots` désactivé et `None` (échauffement, mort, premières frames)
  gardent l'ordre de base inchangé.
- **Tempête** : le cerveau est la seule source de rotation quand CustomBots
  est actif (`bHeadingForSafeZone` = état `Storm`, plus de
  `ShouldHeadForSafeZone` prioritaire ; véhicule, retraite critique, combo et
  soin natif alignés). `Storm` suit directement le focus du cerveau
  (`StormMoveTarget`, recalculé à chaque pensée) ; les seuils de base restent
  pour CustomBots désactivé et le repli sans focus.
- **Regroupement** : `StayWithTeam` rejoint le focus du cerveau (le
  coéquipier à terre ou celui hors de `regroupRadius`), et non plus le
  coéquipier le plus proche ; un coéquipier proche ne masque plus un
  coéquipier à terre ou éloigné.
- **Loot et coffres opportunistes** : les branches de base « à moins de 15 m »
  (`Loot(1500)`, `SearchContainer(1500/5000)`) sont coupées quand CustomBots
  est actif ; les états `Loot` et `Search` du cerveau passent par l'ordre
  personnalisé (focus du cerveau). Les fonctions de base sans état dans le
  cerveau (objectif de mode, marqueur d'escouade, chasse aux boss, poursuite
  du dernier ennemi vu, bunker, soin, réanimation, déblocage, perception,
  combat) restent les exécuteurs.
- **Test portable** : `TestGoalRouting` couvre la table état → exécuteur,
  l'ordre exact des 8 états, `None`/état invalide, la troncature, le tampon
  nul et l'absence de doublon. Vérification : `bash
  tools/tests/custombots/run_tests.sh` vert et `git diff --check` propre ;
  compilation MSVC (CI) et test en jeu non effectués ici.

## [v1.13.1] — 17 décembre 2026

### Chapitre 2 S3/S4 — dernière passe statique (quêtes, créatif, signatures)

- **Toasts de quête 13.40+** : quand `SelfCompletedUpdatedQuest` a disparu,
  le toast passe par `UFortQuestManager::HandleQuestUpdated` (mêmes 8
  paramètres, `AssistingPlayer` nul), avec garde de présence des 8 paramètres
  et une seule ligne de log au premier toast ; cette fonction envoie
  elle-même `AFortPlayerControllerAthena::Client_DisplayQuestUpdate`. 12.41
  et avant gardent `SelfCompletedUpdatedQuest`.
- **`ServerGiveCreativeItem`** : `ItemToRemoveGuid` (13.40+) n'est plus
  ignoré ; si la signature le porte et que le GUID est valide, l'objet ciblé
  est retiré avant l'ajout (`RemoveInventoryItem`), avec un guid nul passé
  sur les builds à un seul paramètre (10.40–12.41 inchangés).
- **Signatures et structures** : `ServerSelectMutatorItem` sélectionne le
  payload par présence ; `UAthenaAIServiceManager::AIServices` est gardé par
  présence ; audit des signatures optionnelles (`ClientNotifyMatchEntered`,
  indicated actors) — `bReplaceExistingEntry` (14.30) reste ignoré et
  documenté.
- **Test portable** : `Core/Public/CompatRules.h` regroupe les décisions
  pures (fallback de quête, portée et retrait du guid créatif, payload de
  mutateur), couvertes par `bash tools/tests/custombots/run_tests.sh`.
- **Documentation** : `docs/C2S3_C2S4_SUPPORT.md` (§3, §5, §6, §7) et
  `docs/custom-bots/TEST_VENDREDI.md` mis à jour. Vérification : test portable
  vert, compilation MSVC par la CI ; aucun boot ni test de jeu.

## [v1.13.0] — 17 décembre 2026

### Chapitre 2 Saison 3 (13.xx) et Saison 4 (14.xx)

- **Méthode** : diffs SDK 12.41 → 13.40 (CL-14113327) → 14.30
  (CL-14456520) relus build par build ; 14.60 (CL-14786821) reste une cible
  proxy sans SDK public. Détails et checklist dans
  [`docs/C2S3_C2S4_SUPPORT.md`](docs/C2S3_C2S4_SUPPORT.md).
- **Réflexion et structures** : `TargetSpeeds` → `ReplicatedTargetSpeeds`
  (GroundSpline) ; `ReplicateAttachToOwningPawn` en compteur optionnel et
  `OnRep_OwningPawn(LastOwningPawn)` (14.30) ; `PlayerID` → `PlayerId`
  (FortWorldManager, FortMissionManager, FortQuestManager) ;
  `ActorToSelectionAtDragStart` → `UnscaledActorToSelectionAtDragStart`
  (CreativeMoveTool) ; `FEventTournamentIds` et `ClientNotifyMatchEntered`
  gérant 2 chaînes, 3 chaînes (13.40) et la structure (14.30) ;
  `AFortAthenaMutator_Cobalt` protège `StormShieldRadius` absent en 13.40.
- **RPC** : `ServerSelectMutatorItem(..., int32 PayloadData)` optionnel +
  transmission au 3e entier de `OnMutatorItemSelected` (14.30) ;
  `ServerGiveCreativeItem(..., const FGuid& ItemToRemoveGuid)` (13.40, ignoré) ;
  `AddActorsToIndicatedList` lit `bAllowOwningPlayer` (13.40+) et filtre le
  pawn du contrôleur.
- **Ramassage 13.40** : `FFortPickupRequestInfo` (0x24) et
  `ServerHandlePickupInfo_Implementation` + hook vtable, remplaçant
  `ServerHandlePickupWithSwap`/`WithRequestedSwap` supprimés en 13.40, avec
  le même comportement (échange, fly time, direction, son).
- **Bots natifs et supply drops** : `AIServiceManager`/`AIServices`/
  `UAthenaAIServiceLoot` (`SupplyDropStatusUpdateRate`, `CachedSupplyDrops`,
  `UpdateSupplyDropStatus`) ; le gestionnaire de bots bascule sur le service
  loot 13.40+ avec timer lié et route `Add/RemoveCachedSupplyDrop`.
- **CustomBots véhicules** : nouveau type `Car` (Antelope, Goat, SimpleCar,
  WaterJackal), priorité Quadcrasher > voiture > Hoverboard > Bulle Mobile,
  Motorboat sur l'eau ; contrôleur et test portable mis à jour.
- **Saisons** : carte Apollo, bus, tempête/phases, butin, armes, poissons,
  Flopper, mythiques, voitures/carburant, eau/marées, zone Stark, pouvoirs
  Marvel, drones et règles de match restent fournis par les assets et
  Blueprints du build ; aucun code de saison codé en dur n'est ajouté.
- **Vérification** : test portable unique `bash tools/tests/custombots/run_tests.sh`
  vert ; compilation MSVC par la CI. Aucun boot ni test de jeu headless
  (règle d'Orlan) ; les points non vérifiés et la checklist de test sont
  dans `docs/C2S3_C2S4_SUPPORT.md`.

## [v1.12.5] — 17 décembre 2026

### CustomBots — Anti-blocage et qualité de déplacement (Phoebe natifs et custom bots)

- **Stagnation étagée** : suivi de position par bot (`StuckAnchor`) avec
  délai court selon l'état (`StuckRecoveryDelay` : 1,5 s en combat/tempête,
  2,5 s sur long trajet, 2 s sinon) ; déblocage en trois temps
  (`AdvanceStuckRecovery`) : saut + pas de côté (0,8 s), contournement par
  point latéral dégagé (`LateralBypassPoint`/`FindClearLateralPoint`, 0,7 s),
  puis abandon de la cible/du but (`AbandonStuckTargetOrGoal`, détour court
  700 uu/2 s) ; progression > 1,4 m, arrêt ou action volontaire (soin,
  construction, réanimation, conduite, bunker, tir avec ligne de vue)
  réinitialisent le minuteur. `TryToUnstuck` existant conservé et suspendu
  pendant un contournement actif.
- **Alliés** : séparation douce (`AllySeparation`, rayon 160 uu, poids
  0,55–0,65 en chemin et en steering) et priorité en couloir/porte
  (`ShouldYieldToAlly`, `BotIndex` le plus bas prioritaire, joueur = -1) :
  le bot non prioritaire cède latéralement 0,45 s au lieu de pousser ; scan
  alliés limité à 0,15 s.
- **Obstacles et terrain** : détection de fenêtre/ouverture (`JumpThroughOpeningAhead` :
  trace basse sur mur/sol, poitrail et tête dégagés, sol même niveau
  au-delà, saut + traversée 0,75 s) en complément du saut d'obstacle bas et
  de l'ouverture de porte ; mur tenu sur chemin, portes et baies restent
  couverts par `OpenDoorInTheWay`, `SteerAroundObstacles`, `FreeItself` et le
  contournement latéral.
- **Cible inaccessible** : suivi LOS + progression (`ShouldAbandonTarget` :
  sans LOS 3,5 s et sans progression 2,5 s, ou sans LOS 5 s) ; cible marquée
  `UnreachableTarget` 8 s, sautée au ciblage/chasse/boss/bruit, focus Hunt
  ignoré (`IsFocusUnreachable`) ; cibles hors zone sûre ignorées quand le bot
  est dans la zone ; retour Hunt/Search/Detour au lieu de camper.
- **Combat propre** : aucun tir sans ligne de vue (hors prise de boîte
  volontaire) ni sur un allié ; `AllyInLineOfFire` (rayon 46 uu) bloque le
  tir, annule la rafale et fait glisser le bot latéralement pour dégager la
  ligne ; garde d'équipe dans `RangeAttack`, `FireShot` et `ApplyBotDamage`
  (aucun dégât allié même par tir perdu/explosion).
- **Gate et non-régression 10.40** : ces règles sont gatées
  `CustomBots::IsEnabled()` et actives sur les deux pawns (Phoebe natif et
  custom) comme demandé ; les constantes 10.40 existantes (strafe 0,45–1,05 s,
  réaction brute, sauts, build fight) restent inchangées ; CustomBots
  désactivé, le code 10.40 est strictement identique.
- **Test portable** : `StuckRecoveryDelay`, `AdvanceStuckRecovery`,
  `AllySeparation`, `LateralBypassPoint`, `ShouldAbandonTarget`,
  `ShouldYieldToAlly` ajoutés au test unique ; `bash tools/tests/custombots/run_tests.sh`
  vert. Comportement réel non vérifié en jeu (pas de SDK ni de run).

## [v1.12.4] — 17 décembre 2026

### CustomBots — Robustesse et charge du pont Phoebe pour 100 bots

- **Validité entre deux ticks** : chaque handler de délégué vérifie
  `bMatchActive`, `IsPendingKill`, `bIsDying`/mort avant usage ; les pawns,
  contrôleurs et cibles sont revalidés en début de `Tick` et dans
  `UpdateCurrentTarget`, `Storm`, `TakeStormDamage`, `ReviveTeammate` et
  `OnBotDamaged` ; `RefreshNative` détecte un changement de pawn, rend
  l'ancien au BT Epic puis réinitialise le wrapper (aucun pilotage d'un
  wrapper dont le pawn a changé) ; `ReviveTarget` vérifie `IsNativeGone` et
  le pawn ; `ReleaseNative` ne relance pas le BT Epic en fin de match ou
  sur contrôleur détruit ; les pointeurs nus restants (shooteur de bruit
  dédupliqué) passent en faible.
- **Hooks natifs 12.x relus et bornés** : gardes null/`This`/`IsPendingKill`
  et bornes d'offset sur `RemoveInventoryItemHK`, `ExitAircraftCall`,
  `SetStartupInventoryCall`, `DropItemsOnDeathCall`, `NameBot`/
  `GetBotNameCall`, `GetOverrideCosmeticLoadoutCall`, `OnAllBotsSpawnedHK`,
  `UnpauseWarmupFailSafeHK`, `OnCeaseRelevantHK`,
  `OnInteractionExecutionStatusChangedThunk`, `OnBotConfigured` ; arguments,
  valeurs de retour et enchaînement normal conservés ; les réparations
  natives Core restent neutres côté pont et `RegisterNativeBot` est gaté
  `CustomBots::IsEnabled()` ; les délégués ne s'installent qu'au premier tick
  actif et leurs handlers sortent immédiatement CustomBots désactivé.
- **Charge 100 bots (tick cerveau 0,20 s)** : contextes persistants mis à
  jour en place (plus de reconstruction de `Bots` ni de copies par frame),
  tableaux scratch réutilisés pour coéquipiers et candidats, `EnemyPawnBots`
  parallèle à `EnemyPawns` (plus de `FindBot` linéaire par ennemi, ciblage
  O(n) par bot), `NoteNoiseForBots` itère directement les contextes avec
  plafond de 32 événements de file et 100 auditeurs par scan, tri des
  candidats sans allocation, `EnforceNativeBotLimit` sans allocation.
  Garde-fou : un cerveau qui dépasse `brain.frameBudgetMs` incrémente
  `BudgetOverruns`, reporte les bots dus restants (`Deferred`) et n'avertit
  qu'une fois par match. Mesure portable de référence (99 bots, 1800 ticks,
  178 200 mises à jour) : cerveau ~0,000 ms/bot, tick moyen 0,0046 ms, pire
  tick 1,5845 ms, 0 report ; estimation en jeu à 30 Hz : ~16,7 cerveaux/frame,
  budget strict 15 ms/frame, coût typique attendu inférieur à quelques ms
  (snapshot + 1 trace par ennemi éligible dans le cône), maximum réel au
  bilan de fin de match.
- **Logs sans bruit par tick, compteurs plafonnés** : plus de log de
  tempête par bot/phase ni de log de bruit en match normal (`hears gunfire`
  réservé au mode debug, 1 ligne max/2 s/source) ; compteurs de synthèse
  `storm <rotations>/<dégâts>`, `damage`, `noise <événements>/<écartés>`,
  `accessors <usages>/<avertissements>`, `surplus`, `bt <démarrages/arrêts>`,
  `budget` affichés dans le bilan final (`FormatMatchCounters`) ;
  avertissements d'accesseurs et de BT toujours limités à une fois par
  processus.
- **Tempête mobile et fin de partie 12.x** : `StormMoveTarget` recalcule la
  cible à chaque appel depuis les cercles vivants (cercle courant d'abord si
  le bot est dehors ou proche du bord, puis point intérieur du cercle suivant
  côté bot) : plus de point fixe pendant que la zone bouge ; `GetEndGame`
  rend tous les bots (`endgame`, sans relance du BT), écrit le bilan complet
  puis arrête le tick et sort du `Tick` courant (aucun rafraîchissement ni
  tick de wrapper après la fin).
- **Déchargement DLL** : les trois modules (Core, CoreClient, CoreRedirect)
  sont épinglés au démarrage
  (`GetModuleHandleExW(... GET_MODULE_HANDLE_EX_FLAG_PIN ...)`) : un
  `FreeLibrary` en pleine manche ne peut plus démonter les détours, natives
  et pointeurs de code ; échec signalé par un avertissement unique au boot.
- **Test portable** : ciblage météo mobile et format des compteurs ajoutés
  au test unique ; `bash tools/tests/custombots/run_tests.sh` vert
  (compile g++ + JSON). Comportement réel à 100 bots sur 12.x non vérifié
  dans cet environnement (pas de SDK ni de run jeu).

## [v1.12.3] — 17 décembre 2026

### CustomBots — Bots Phoebe jamais passifs et pont sans supposition

- **Cerveau jamais passif (pont Phoebe)** : cible morte nettoyée
  (`IsKilledTarget`, un DBNO reste à finir), cible hors de portée approchée
  (sniper posté compris), cible sans ligne de vue approchée jusqu'au dernier
  point connu puis balayée (~260 uu) avec timeout 1,25 s et repli Hunt/Search/
  Wander, bot sans arme chargée en pioche + charge au contact/évasion 700 uu,
  inventaire natif indisponible → arme tenue du pawn puis pioche/évasion,
  cible introuvable → Hunt/Search/Wander, tempête → seuil `Storm` 0,75 quand
  le bot court au cercle, pas de soin hors zone, contact ≤ 600 uu continue le
  combat ; `RangeAttack` et `UpdateCurrentTarget` filtrent les cibles mortes.
- **Combat attendu sur pawn Phoebe** : saut en fight (≤ 30 m, garde
  mouvement/Jump), strafe native plus rapide (0,30–0,65 s par côté, 4,5/s,
  intensité 1,0), réaction totale plafonnée à 0,50 s via
  `CombatReactionDelay` (somme réaction visuelle + premier tir), mur au
  premier tir, build fight, soin à couvert et combat contre joueurs et autres
  bots même sans joueur (déjà câblé, vérifié).
- **Accesseurs/composants manquants 12.x** : détection à la prise en main
  (`AuditNativePawnAccessors`) et à l'usage, **un seul avertissement** par
  accesseur (bitmask statique) puis repli sûr pour path following, strafe,
  saut, tir, ADS, rechargement, soin, pioche, pose/édition, sprint et
  véhicule. Propriétés `CharacterMovement`, `CapsuleComponent`,
  `AbilitySystemComponent`, `MovementSet`, `CurrentMovementStyle`,
  `WeaponData`, `AmmoCount`, `ItemEntryGuid`, `ActiveAbility` optionnelles à
  la réflexion ; wrappers `Jump`, `AddMovementInput`, `PawnStartFire`,
  `PawnStopFire`, `EquipWeaponDefinition`, `IsDead` via
  `FindStaticFunction_...()`.
- **Variantes 12.x** : cible supportée 12.41 (audit SDK) ; aucun offset ou nom
  propre à 12.41 codé en dur ; 12.00/12.10/12.21/12.30 couvertes par la
  réflexion dynamique et les replis (non vérifiées en jeu).
- **Non-régression 10.40** : nouveaux comportements et replis gatés
  `bNativeBridge && CustomBots::IsEnabled()` ; les bots Core et le backport
  10.40 gardent exactement leurs timings, sauts, strafes et décisions.
- **Tests** : `CombatReactionDelay` ajouté au test portable (plafond 0,50 s,
  total sous plafond, somme brute sans CustomBots, valeurs négatives) ; docs
  01/03/05, checklist §13 et plan alignés ; code mort et scripts temporaires
  supprimés.

## [v1.12.2] — 17 décembre 2026

### CustomBots — Pont natif Phoebe : limites, BT résistant, respawn et pilote complet

- **Limite 100 bots + `testbot`** : la limite effective des bots natifs est
  `min(bots.count ou panneau, brain.maxBots)` (ou `maxBots` si aucun nombre
  n'est demandé). Les testbots comptent dans cette limite et passent en
  priorité ; les bots réguliers en trop deviennent surplus (BT Epic relancé,
  ligne unique) sans jamais laisser un pawn hors limite. `CanSpawnNativeTestBot`
  refuse proprement avant tout spawn (message clair) si toutes les places
  sont déjà prises par des testbots ; le testbot est marqué dès le spawn,
  avant son loadout, et reste enregistré même si l'inventaire natif manque.
  Sur les builds à backport Core, `testbot` est refusé clairement quand le
  cerveau CustomBots est plein (`maxBots`). `CustomBotsRuntime` apparie chaque
  runtime au pointeur du wrapper (plus par index de tableau) et remet à zéro
  cerveau/combat/libellé quand le pawn change : aucun bot ne reçoit le
  contexte d'un autre ni ne reste sans contexte.
- **BT Epic qui résiste** : `StopNativeBrain` ne coupe plus le mouvement
  avant la confirmation ; il appelle `StopLogic` avec `Reason` et vérifie
  `IsRunning`/`IsPaused`. Si le Safe stop attend l'abort d'une tâche, le pont
  laisse Epic piloter le pawn (qui continue à bouger et combattre), vérifie
  l'arrêt à chaque tick, retente `StopLogic` toutes les 2 s, puis n'avertit
  qu'une seule fois après deux échecs. `StopMovement` n'est appelé qu'une fois
  l'arrêt confirmé. Les avertissements ne sont plus réinitialisés au respawn.
- **Rendu du BT après mort/respawn** : `OnNativeConfigured` réinitialise les
  essais de prise en main en gardant les avertissements ; au sol, `RefreshNative`
  garantit soit la prise en main par CustomBots, soit un BT Epic réellement
  lancé (`StartNativeBrain`, réessai lent toutes les 2 s et avertissement
  unique) pour les pawns surplus ou quand CustomBots est désactivé, y compris
  après un respawn ou un refus de démarrage natif.
- **Délégués et API 12.x** : audit contre le SDK 12.41 (`.tmp-sdk`, non
  suivi) de chaque délégué, offset et fonction utilisés par le pont. Tout
  existe sur 12.41 : `OnWeaponEquippedDelegate` (`AFortPawn+0x9A0`),
  `OnLocalAmmoChanged` (`AFortWeapon+0x2B8`), `OnPawnLanded` (`+0x8F8`),
  `OnDied` (`+0x918`), `NoiseEvents` (`UAISense_Hearing+0x80`, `FAINoiseEvent`
  Instigator/NoiseLocation/MaxRange), `TeamMembers` (`AFortTeamInfo+0x220`),
  `SquadId` (`AFortPlayerStateAthena+0xFDC`), `TeamIndex` (`+0xE60`),
  `BotUniqueId` (`+0x13B8`), `BehaviorTree` (`+0x358`), `PlayerBotPawn`
  (`+0x400`), `CachedBotManager` (`+0x408`), `Inventory` (`+0x548`),
  `StartupInventory` (`+0x578`), `CosmeticLoadoutBC` (`+0x580`),
  `BotPlayerName` (`+0x830`), `ReviveFromDBNO`, `ServerOnExitVehicle`,
  `EquipWeaponDefinition`. Manques 12.x documentés : `PauseLogic`, `StopTree`,
  `ResumeLogic` et `Cleanup` de `UBrainComponent` ne sont pas des UFUNCTION
  (seuls `StopLogic`, `StartLogic`, `RestartLogic`, `IsRunning`, `IsPaused`
  le sont ; `RestartLogic` relance l'arbre et n'est pas utilisé pour
  l'arrêter) ; `AFortInventory::AddWorldItem` et ses variantes ne sont pas des
  UFUNCTION (réimplémentés via les natives restaurées et
  `HandleInventoryLocalUpdate`) ; `PlaceBotOnTeam` n'est pas une UFUNCTION
  (résolu par motif de chaîne) ; `OnBotConfigured` est hooké par call site ;
  `bCanActivateBotsBrain` est résolu dynamiquement (non nommé dans le dump).
- **Pilote complet du pawn natif** : le rechargement met à jour le miroir
  d'inventaire (`SyncSpectatorInventory` après chargement du chargeur) ;
  la sortie de véhicule place le pawn à côté du véhicule si
  `ServerOnExitVehicle` échoue, même sur le pont natif. Vérifiés câblés pour
  les pawns Phoebe : path following natif (`MoveToLocation`), strafe, sauts,
  tir, rechargement, soin, pioche, pose/édition de mur, build fight, rampes,
  véhicules, tempête et réanimation en duo (`GetTeamSize > 1`,
  `ReviveFromDBNO`).
- **Docs et tests** : audit 12.x et checklist v1.12.2 dans les docs 01/03/05,
  `TEST_VENDREDI.md` et le plan. Tests portables et JSON verts, CI MSBuild
  Windows verte, release v1.12.2 avec `Core.dll`, `CoreClient.dll` et
  `CoreRedirect.dll`. Comportement en match 12.x non vérifié dans cet
  environnement.

Evx ❤️

## [v1.12.1] — 17 décembre 2026

### CustomBots — Audit du pont natif Phoebe avant test C2S2

- **Conflit de contrôle** : `StopNativeBrain()` coupe aussi le mouvement du
  contrôleur (`StopMovement`) et vérifie que le BT Epic est réellement arrêté
  (`IsRunning`) ; s'il résiste, `TakeOverNative` attend et n'avertit qu'une
  fois au lieu de piloter en double. `OnNativeConfigured` ne prend plus le
  relais pendant `SetStartupInventory` : la prise en main est faite au tick du
  manager suivant, une fois la configuration native terminée.
  `CheckForBotBrainActivation` ignore les pawns déjà pilotés par le pont.
- **Bus, vol et rendu de main** : prise en main uniquement au sol en
  `MoveWalking`, hors avion (`UFortControllerComponent_Aircraft::IsInAircraft`),
  hors skydive/parachute ; rendu de main sur échauffement, vol/parachute,
  avion, CustomBots désactivé, surplus, mort du pawn, contrôleur disparu ou
  fin de match. Un saut, une chute ou un véhicule ne relâche plus le pawn déjà
  pris en relais (pas de double cerveau ni de BT Epic relancé en plein combat).
  À `GetEndGame`, tous les wrappers natifs sont rendus au BT Epic avant l'arrêt
  du tick ; un rechargement après la fin de match ne relance rien.
- **Inventaire natif** : la pioche native n'est plus retirée ni recréée ; les
  GUIDs natifs de la pioche, des armes, soins, utilitaires, pièges, munitions
  et matériaux sont conservés dans le miroir du cerveau, ce qui supprime le
  churn d'items natifs à la prise en main et à la synchronisation. Le soin
  équipé utilise le GUID natif de son item au lieu d'un nouveau GUID.
- **Comptage, équipes et `maxBots`** : le nombre demandé utilise
  `bots.count` sinon le nombre du panneau (plafonné à 100), sans doublon avec
  le mutateur ; les wrappers en surplus ou disparus ne reçoivent plus de
  directive et ne comptent plus dans `maxBots`. Le passage en surplus est
  journalisé une fois. `team.teamSize` regroupe les bots natifs par
  `PlaceBotOnTeam`.
- **Bruit, cibles et état par bot** : `CustomBotsRuntime` ne stocke plus le
  wrapper non-UObject dans un `TWeakObjectPtr` (qui le rendait invisible aux
  bruits et aux dégâts) mais un pointeur brut vérifié via la liste active du
  manager ; les bots natifs entendent donc les tirs et les pas. Les doublons
  de bruit d'un même tir (délégué munitions + dégâts) sont dédupliqués.
  Cibles, ligne de vue, rechargement et état de visée sont remis à zéro à la
  prise en main, au rendu et à la mort.
- **Logs** : une ligne lisible à l'armement du pont, une ligne à la première
  inscription, une ligne par prise en main et une ligne par rendu avec la
  raison ; aucun log par tick.
- **Docs** : checklist `TEST_VENDREDI.md` complétée par le match Chapitre 2
  Saison 2 (12.x) avec bots natifs Phoebe (pont, nombre, équipes, noms,
  testbot, combat, mort, fin de match, rechargement, crash) ; docs 01/03/05,
  README et plan alignés.
- **Vérification** : tests portables et JSON verts, CI MSBuild Windows verte,
  release v1.12.1 avec `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`.
  Comportement en match 12.x non vérifié dans cet environnement.

Evx ❤️

## [v1.12.0] — 17 décembre 2026

### CustomBots — Pont aux bots natifs Phoebe, combat réactif et sauts

- **Bots ennemis toujours combattus** : avec CustomBots, `WillEngageBot`
  renvoie vrai pour tout bot ennemi visible ; le tirage à 30 % qui laissait
  les bots s'ignorer est désactivé. Les joueurs restent classés devant, mais
  les bots se combattent aussi dans une partie sans joueur.
- **Chasse entre bots** : `Investigate` demande une seule arme chargée au lieu
  de deux et accepte les bots ennemis comme cibles (100 m, trois poursuivants
  max par cible), en plus des gardes MANG. Un bot avec une seule arme va donc
  au combat au lieu de vaquer au loot.
- **Réaction humaine** : `FirstShotDelay` plafonne le délai avant le premier
  tir à `combat.reactionDelaySeconds` (0,50 s par défaut, réglable 0,1-1,5 s,
  clé ajoutée aussi dans `bots_config.example.json` et le message
  `reloadbotsconfig`). Un bot moyen passe de 1,2 s à ~0,5 s, un sniper de 2-4 s
  à ~0,5 s ; l'elite garde ses 0,3 s et le comportement sans CustomBots est
  inchangé.
- **Sauts en fight** : `ShouldCombatJump` passe de 18 m à 30 m (3000 uu) et le
  cooldown devient aléatoire (0,85-1,85 s au tir, 1,0-1,5 s au corps-à-corps)
  pour un rythme moins mécanique ; le strafe aérien continue pendant le saut.
- **Mouvement en combat** : le strafe latéral change de côté toutes les 0,45
  à 1,05 s (50/50) à 0,95 d'intensité, au lieu de 0,9-2,2 s à 60 % de
  conservation de côté.
- **Vérification** : tests portables g++ et validation JSON.
- **Pont natif Phoebe (Chapitre 2 / 12.x)** : les bots natifs
  `AFortAthenaAIBotController` créés par `BP_Phoebe_Mutator_C` sont enregistrés
  dans `FCoreAthenaBotManager::NativeBots` et pilotés par le même cerveau
  CustomBots via `FCoreAthenaBotController` (`bNativeBridge`). Le BT Epic gère
  l'échauffement, le bus, le skydive et l'atterrissage ; au sol, CustomBots
  arrête le BT (`StopNativeBrain`), importe l'inventaire natif et applique
  toutes les directives (ciblage joueurs/bots, poursuite, réaction 0,50 s,
  sauts, strafe, mur au premier tir, build fight, retraite 40/0, soins,
  tempête, véhicule, rechargement, bilan). Le tick du manager est activé sur
  ces builds quand CustomBots est actif ; `bots.count`, `team.teamSize`, la
  difficulté, les noms lisibles et `testbot` passent par le pont. Les morts,
  drops, respawns et la condition de victoire restent ceux du jeu natif ; si
  CustomBots est désactivé, le BT Epic est relancé.
- **Portée** : CustomBots sur les bots Core (10.40 et builds sans Phoebe) et
  sur les bots natifs Phoebe (Chapitre 2 / 12.x) via le pont. Comportement en
  match réel non vérifié dans cet environnement.

Evx ❤️

## [v1.11.1] — 17 décembre 2026

### CustomBots — Nettoyage et préparation du test

- **Code mort supprimé** : helpers jamais appelés en production
  (`IsUrgentState`, `DifficultyName`, `WeaponClassFromName`,
  `BuildPieceKindName`, `BuildGrammarCombinationCount`, `BuildPatternBook`,
  `BuildPatternSignature`, `HorizontalDistance`, `YawFromTo`, `ResetConfig`,
  `BuildOverheadLabel`, `FormatOverheadLabel`) et champs de `FBrainMemory`,
  `FBotSnapshot` et `FCombatMemory` jamais lus (`StateEnteredAt`,
  `LastThinkAt`, `Difficulty`, `Now`, `Location`, `EnemyDistance`,
  `HarvestLocation`, `LastAttacker`, `LastTurboBuildAt`, `bBoxTakeActive`).
  Aucun champ de configuration n'était mort.
- **Logs de debug retirés** : les lignes par pattern de build fight
  (`starts build pattern`, `build pattern ... family ... seed ... phase`) et
  les métadonnées de file devenues inutiles sont supprimées. Les lignes
  d'action du contrôleur restent plafonnées.
- **Délégué manquant** : `InitDelegateNatives` journalise un seul
  avertissement si un délégué de tir manque (jamais un par tick) ; le
  balayage `AmmoCount` de `OnManagerTick` reste le repli silencieux, sans
  crash ni spam. Les défauts de config (`teamSize` 2, seuils de soins,
  retraite 40, tempête 600, réanimation 50 m, phases 50/20) sont inchangés.
- **Docs et checklist** : README FR/EN, docs 01 à 06, plan et CHANGELOG
  alignés sur le code réel, statut alpha en test visible dans chaque doc ;
  ajout de `docs/custom-bots/TEST_VENDREDI.md` (checklist numérotée d'une
  manche). Tests portables, JSON et CI verts ; release v1.11.1 avec les trois
  DLL.
- **Non vérifié en jeu** : le comportement en match réel et l'absence de
  spam restent à confirmer au test Windows/Fortnite.

Evx ❤️

## [v1.11.0] — 17 décembre 2026

### CustomBots — Combat crédible, navigation fiable et robustesse

- **Combat par classe d'arme** : pistolet, PM, fusil d'assaut, fusil à
  pompe, sniper et lance-roquettes ont chacun une bande de portée dédiée
  (`WeaponRangeBand`, `ClampWeaponRangeBand`) et une dispersion de repli
  (`FallbackSpreadHalfAngle`) : pistolet 8/22/40 m, PM 10/18/32 m, fusil
  d'assaut 25/45/80 m, pompe 7/8/14 m, sniper 55/60/220 m (garde ses
  distances sous 20 m), lance-roquettes 25/45/70 m (recul sous 6 m), autres
  25/40/70 m. Les bandes lues dans les tables du jeu sont bornées dans ces
  plafonds : le bot au fusil à pompe colle sa cible, le sniper reste à
  distance.
- **Dispersion ni laser ni tir au hasard** : si la ligne de statistiques n'a
  pas de spread exploitable (ou un spread nul), le tir utilise la dispersion
  de repli par classe (pompe large, fusil d'assaut moyen, sniper très serré),
  réduite en visée et à l'arrêt, élargie en l'air, bornée entre 0,02° et 12°.
  La dispersion du jeu reste prioritaire quand elle existe.
- **Cible mobile ou en saut** : `TargetMotionAimError` ajoute une erreur de
  visée latérale et verticale proportionnelle à la vitesse latérale et
  verticale de la cible, majorée quand elle est en l'air ; elle est nulle pour
  une cible immobile au sol. Les balles ratent donc quand la cible bouge ou
  saute, avec un signe qui alterne pour disperser les tirs autour d'elle.
- **Sons et visuel** : les tirs et impacts utilisent les cues du jeu
  (`GameplayCue.Weapons.Activation`, `GameplayCue.Impact.Physical`), avec un
  repli sur le cue par défaut et un log court si l'aptitude de tir manque au
  lieu d'un retour silencieux. **Le flash de bouche est déjà géré par le jeu** :
  le cue de tir est traité par `AFortWeapon::GameplayCue_Weapons_Activation`
  (son + flash de bouche) et le batch `NetMulticast_Athena_BatchedDamageCues`
  joue le tir et l'impact côté clients ; Core ne code pas de flash séparé.
- **Navigation** : détection des pentes et montagnes (`ClassifySlope` :
  marche, pente raide, montagne), arrivée aux POI par `POIArrivalRadius`
  (un tiers du rayon, minimum 15 m) avec repli sur le focus `TravelToPOI` du
  cerveau quand le gestionnaire de POI n'a plus de spot ; le bus, le piqué et
  le vol plané restent pilotés par le contrôleur. Après une sortie de véhicule,
  le pawn est replacé sur le sol à côté du véhicule (`VehicleExitPoint`, six
  emplacements autour du véhicule, trace de sol et `SetActorLocation`).
- **Fiabilité en jeu** : gardes ajoutés contre les acteurs manquants dans
  `RequestPath` (monde absent), `FireShot` (monde absent), `TakePickup`
  (pickup nul, monde ou game state absent), `GetWeaponInfo(nullptr)` (plus de
  cache nul), `GetConsumableInfo(nullptr)`, `GetPickaxeWeapon` et
  `FollowPath` ; un acteur absent est ignoré proprement.
- **Défauts prêts à tester** : `team.teamSize` (défaut 2 = duos) s'applique
  quand la playlist ne fournit pas de taille d'équipe ou en match bots seuls
  (`-CoreBotMatch`), sans casser une playlist Solo/Duos/Escouades normale
  (1 = solo, 4 = escouades, 0 = playlist seule). Les défauts de soins restent
  `healBandageThreshold` 50, `healMedkitThreshold` 35,
  `shieldPotionThreshold` 40, la réanimation `reviveSafeEnemyDistance` 5000,
  `downedGraceSeconds` 8, `downedReviveGraceSeconds` 20, et la construction
  reste réservée au milieu/fin de partie (`buildPhaseLightAlive` 50,
  `buildPhaseFullAlive` 20).
- **Tests et documentation** : tests portables étendus (classes d'armes et
  bandes, clamp des tables du jeu, dispersion de repli, erreur de cible
  mobile/en saut, pentes/montagnes, rayon POI, points de sortie véhicule,
  acteurs manquants et entrées invalides, défauts soins/duos), validation JSON
  complétée (`teamSize`, seuils de soins), docs 01 à 05, plan d'intégration,
  README FR/EN et `bots_config.example.json` mis à jour. CI et release v1.11.0
  avec les trois DLL publiées par le workflow.
- **Non vérifié en jeu** : les bandes et la dispersion réelles par classe, les
  tirs ratés sur cible mobile/en saut, les sons et impacts joués, le flash de
  bouche, le placement après sortie de véhicule, la détection des pentes, le
  déplacement vers un POI, la robustesse en match réel et les duos par défaut
  demandent un boot Windows/Fortnite.

Evx ❤️

## [v1.10.0] — 16 décembre 2026

### CustomBots — Survie, tempête, équipe et identité

- **Survie sous 40 PV ou sans bouclier** : nouveaux réglages
  `survival.criticalRetreatHealth` (40) et `survival.criticalRetreatShield`
  (0). Un bot menacé qui a un soin ou un bouclier utile quitte le combat :
  boîte de quatre murs et toit s'il a des matériaux, sinon fuite pour casser
  la ligne de vue, puis soin dès que la menace est hors de vue et avant de
  réengager. Le snapshot `bNeedsHeal` tient compte du bouclier à 0.
- **Temps d'usage réels des soins** : `HealUseTimeFor` fournit le repli
  quand l'aptitude du build n'expose pas `TriggerDuration` : mini-bouclier
  2 s, bandage 4 s, potion de bouclier 5 s, medkit 10 s, Chug Jug 15 s. Le
  soin reste annulé en combat et le bot ne se soigne pas en plein duel
  découvert.
- **Tempête prioritaire** : `survival.stormContactDistance` (600 uu, 6 m).
  Dans la tempête ou avec la zone loin, le bot court vers la zone sûre au
  lieu de se battre, sauf si un ennemi visible est déjà au contact ; le
  véhicule de rotation reste utilisé pour les longs trajets. Log court
  throttlé toutes les 5 s par bot : `runs to the safe zone (X m to the
  circle)`.
- **Escouades et duos** : en duos et en escouades, les bots d'une même
  équipe reçoivent le même `SquadId` (en plus du même identifiant d'équipe),
  visible au tableau des scores. La réanimation vérifie qu'aucun ennemi
  debout n'est à moins de `team.reviveSafeEnemyDistance` (5000 uu, 50 m)
  avant de commencer ou de continuer. Un ennemi à terre laisse un court temps
  de grâce configurable : `team.downedGraceSeconds` (8 s), porté à
  `team.downedReviveGraceSeconds` (20 s) quand un coéquipier debout est à
  portée de réanimation.
- **Corps à corps sans arme** : `combat.unarmedMeleeRange` (600 uu). Deux
  bots sans arme à portée se battent à la pioche au lieu de rester immobiles
  ou de s'ignorer ; un bot armé ou une cible armée garde le comportement
  précédent.
- **Identité** : liste de 208 prénoms lisibles et uniques (`ReadableBotNames`)
  à la place des anciens noms techniques, filtre `IsReadableBotName`
  (lettres et espaces simples uniquement, 2 à 24 caractères, sans chiffre,
  underscore ni crochet), noms de secours lisibles, bot de test renommé
  `Sparring <Prénom>`. Les libellés de debug `[STATE] Nom` restent réservés
  au mode debug et le nom lisible est restauré quand on le désactive. Skins
  par défaut ou aléatoires et scores distincts déjà branchés.
- **Tests et documentation** : tests portables étendus (temps d'usage,
  retraite 40 PV/bouclier 0, contact tempête, duel sans arme, réanimation
  sûre à 50 m, grâce DBNO, noms lisibles, valeurs par défaut) et validation
  JSON mise à jour (`criticalRetreatHealth`, `criticalRetreatShield`,
  `stormContactDistance`, `unarmedMeleeRange`, `reviveSafeEnemyDistance`,
  `downedGraceSeconds`, `downedReviveGraceSeconds`). Docs 01, 03, 04, 05,
  plan d'intégration, README FR/EN et `bots_config.example.json` mis à jour.
  CI et release v1.10.0 publiées par le workflow.
- **Non vérifié en jeu** : la boîte ou la fuite sous 40 PV, le soin hors de
  vue, les temps d'usage réels des consommables, la course vers la zone sous
  le feu, le partage du `SquadId` au tableau des scores, la réanimation
  bloquée par un ennemi à moins de 50 m, la grâce DBNO, le duel à la pioche
  entre deux bots sans arme et l'affichage des nouveaux noms demandent un
  boot Windows/Fortnite.

Evx ❤️

## [v1.9.0] — 16 décembre 2026

### CustomBots — Chaque bot construit à sa façon

- **Graine et connaissance partielle** : chaque bot reçoit à sa création une
  graine dérivée du seed de match et de son emplacement (`BuildSeedForBot`,
  octet bas = voie du bot). Il utilise **12 patterns** générés à la demande
  depuis cette graine (`BuildPatternForSeed`) ; deux bots d'un même
  lobby ont des voies et des signatures de patterns distinctes, et une même
  graine redonne exactement les mêmes patterns pendant toute la manche.
- **Patterns générés** : un pattern se décrit par ses pièces (mur, rampe,
  plancher, toit, cône), leur ordre, leurs offsets avant/droite, le niveau, la
  hauteur visée, l'orientation et le timing. Douze patterns par bot sont
  générés de façon déterministe depuis la graine (`BuildPatternForSeed`), sans
  table écrite à la main. Les pièces restent posées par le placement natif du
  contrôleur (`StartBuildingQueue` / `TickBuildingQueue`), coûtent des
  matériaux et sont destructibles.
- **Familles couvertes** : `ramp-wall-high-ground` (rampe puis mur, montée et
  tir du haut sur l'ennemi lointain), `low-health-box` (boîte seulement sous
  `buildFightTurtleHealth` = 25 PV, tirage rare `buildFightBoxChance` = 0,12
  et cooldown de 15 s), `first-hit-wall` (mur au premier tir reçu, remplacé
  quand il casse avec un cooldown ramené à 0,15 s), `ramp-height-fire`
  (prise de hauteur en rampe en tirant), `far-ramp-wall` (rampe et mur
  visibles de loin), `jump-fight` (combat en saut, famille la plus fréquente
  avec un poids de 45 et une erreur de visée en l'air pour des balles
  ratées), `sniper-posted` (bot sniper posté qui reste en place et tire à
  distance), plus `simple-wall`, `short-ramp` et `wall-replace` en phase
  légère.
- **Phases par vivants** : plus de chrono ni de phase de tempête. Les seuils
  `buildPhaseLightAlive` (50) et `buildPhaseFullAlive` (20) comptent les
  joueurs et les bots vivants (`PlayersLeft()`) : rien au début, patterns
  légers au milieu (mur simple, rampe courte, remplacement), patterns
  complets en fin. Le libellé `TURBO-BUILD` et les constructions défensives
  suivent les mêmes seuils.
- **Logs de construction** : ces lignes de debug par pattern ont été
  retirées en v1.11.1 pour éviter tout spam ; seules les lignes d'action
  plafonnées du contrôleur restent.
- **Test de charge 99 bots** : scénario portable ajouté à
  `tools/tests/custombots/test_custombots.cpp` (99 bots, 1800 ticks,
  178 200 mises à jour du cerveau) : temps moyen du cerveau par bot et par
  tick, tick moyen, tick max et reports par rapport au budget de 15 ms. Les
  chiffres mesurés sont dans la réponse de livraison et dans le journal du
  test ; le budget n'est pas dépassé, aucune optimisation n'a été nécessaire.
- **Tests et documentation** : tests portables étendus (12 patterns par bot,
  99 bots aux patterns uniques, familles,
  boîte rare, saut majoritaire, phases par vivants, saut de combat, nouvelles
  signatures combat/mur, charge 99 bots) et validation JSON mise à jour
  (`buildSeed`, `buildPhaseLightAlive`, `buildPhaseFullAlive`,
  `buildFightBoxChance`, `buildFightTurtleHealth` = 25, suppression de
  `earlyGameBuildChance` et `buildFightStartPhase`). Docs 01, 03, 05, 06,
  plan d'intégration, README FR/EN et `bots_config.example.json` mis à jour.
  CI et release v1.9.0 publiées par le workflow.
- **Non vérifié en jeu** : la pose réelle des cinq types de pièces (dont
  plancher et toit plat), la montée sur rampe, le mur au premier tir et son
  remplacement rapide, la boîte rare, le sniper posté, les balles ratées en
  saut et les seuils par vivants demandent un boot Windows/Fortnite.

Evx ❤️

## [v1.8.0] — 16 décembre 2026

### CustomBots — Réaction aux joueurs, aux tirs et au bruit

- **Tirs des joueurs et des bots dès le tir** : des natifs ajoutés par
  `UClass::AddNativeFunction` sur `AFortPawn` (`OnWeaponEquippedDelegate`) et
  `AFortWeapon` (`OnLocalAmmoChanged`) écoutent les délégués déjà diffusés par
  le jeu, sans hook moteur ni `ProcessEvent`. Les pawns et armes des joueurs,
  bots natifs et sbires sont suivis ; les bots Core restent couverts par
  `OnBotFired`. Un balayage de secours compare `AmmoCount` dans
  `OnManagerTick` si un délégué manque sur un build. Les constructions des
  bots signalent aussi leur bruit (`OnNoise`, 10 m) depuis `BuildPiece`.
- **Bruits de pas et bruits tiers** : `OnManagerTick` lit par réflexion la file
  `UAISense_Hearing::NoiseEvents` (même chaîne que le diagnostic
  `DescribeHearingSenses` de `FortCheatManager`), avec un hash de file pour ne
  pas rejouer un événement non vidé et un rayon borné à `hearingRadius`.
- **Réaction aux tirs à moins de 2500 uu** : `combat.shotReactionRadius`
  (2500 uu = 25 m par défaut) ; `NoteGunfireNoise` mémorise la source et la
  distance, `HasRecentGunfire` / `ShouldReactToGunfire` décident de la
  réaction. Un bot sans cible active va vers la source et l'engage
  (`SetCustomBotsDirective` + `UpdateCurrentTarget`) ; un log court et throttlé
  donne la source (joueur ou bot), la distance et l'état visé (`no active
  target -> hunt` ou `target X (active, kept)`).
- **Combat crédible** : les tirs ratés restent possibles (aucune visée
  parfaite ajoutée), le déplacement et le strafe existants sont conservés, le
  bot saute au corps-à-corps (`combat.meleeJump`, `ShouldMeleeJump`, ≤ 350 uu,
  `CustomBotsMeleeJump`, cooldown ~1,1 s) et prend un soin de bouclier après
  chaque deuxième élimination (`ShouldShieldAfterKill`,
  `ChooseShieldAfterKill`, priorité dans `Heal`, petit bouclier puis potion).
- **Mur défensif au premier tir** : `CustomBotsTurboBuild` passe avant
  `DefensiveBuilding`/`Bunker` dans le contrôleur et pose un mur dès le
  premier tir reçu quand l'édition des murs (`boxEditEnabled` et build
  compatible), les matériaux et le rythme de partie le permettent
  (`ShouldBuildDefensiveWall`) ; le mur construit est suivi
  (`CustomDefensiveWall`) et remplacé quand il casse
  (`ShouldReplaceDefensiveWall`, `CustomBotsDefensiveWallTick`).
  `combat.earlyGameBuildChance` passe à `0.0` par défaut : aucun build au
  début de partie, seulement au milieu et à la fin
  (`buildFightStartPhase`, défaut 4).
- **Bilan de match et rechargement à chaud** : `FMatchSummary` compte les bots
  créés, les entrées dans chaque état (`FormatMatchStates`), les mises à jour
  du cerveau, le temps moyen/max et les reports ; `OnMatchEnded` écrit une
  ligne `CustomBots: match summary: ...`. `CustomBots::ReloadConfig()` relit
  `bots_config.json` sans recompiler et garde l'ancienne configuration si le
  fichier manque ou est invalide ; commande `cheat reloadbotsconfig` (alias
  `reloadbots`) dans `UFortCheatManager::ReloadBotsConfig`, `CoreCommands` et
  `ListCoreCheats`.
- **Tests et documentation** : tests portables ajoutés pour la réaction aux
  tirs, le mur défensif et son remplacement, le saut au corps-à-corps, le soin
  de bouclier après les kills, le bilan de match et les défauts de config ;
  validation du JSON exemple étendue. Docs 01, 03, 05, 06, plan d'intégration,
  README FR/EN et `bots_config.example.json` mis à jour. CI et release v1.8.0
  publiées par le workflow.
- **Non vérifié en jeu** : la réception réelle des délégués
  `OnWeaponEquippedDelegate` / `OnLocalAmmoChanged` et de la file
  `NoiseEvents` sur les builds cibles, la pose et le remplacement réel du mur,
  le saut au corps-à-corps, le soin après kill et le rechargement à chaud
  demandent un boot Windows/Fortnite.

Evx ❤️

## [v1.7.0] — 16 décembre 2026

### CustomBots — Édition des murs active et build fights complets

- **Édition des murs par défaut** : `combat.boxEditEnabled` passe à `true`
  dans `FConfig` et dans `bots_config.example.json`. Les bots éditent le mur
  plein (propre ou ennemi) qui bloque la vue d'un ennemi connu en triangle ou
  fenêtre, puis le remettent plein après le combat (`resetEdits`). Pour
  désactiver l'édition, mettre `"boxEditEnabled": false` dans
  `bots_config.json`.
- **Build fights complets** : quand l'édition est active et disponible sur le
  build, les pièces `WallForward` des patterns ne sont plus ignorées : les
  boîtes complètes sont construites et le mur avant est ouvert par
  `CustomBotsWallEditTick`. Un nouveau garde `CustomWallEditAvailable` vérifie
  que la liste `AllPlayerBuildableClasses` et le slot natif
  `ReplaceBuildingActor` existent ; sinon les murs avant restent ignorés pour
  ne pas enfermer le bot.
- **Sécurité** : `CustomBotsWallEditTick` n'édite pas pendant un soin, sous
  `HideEndTime` (boîte de soin ou retraite critique) ou pendant une file de
  construction ; la restauration du mur (`resetEdits`) quand le combat finit
  n'est pas bloquée par ces états.
- **Documentation** : README FR/EN, docs 01, 03 et 06, plan d'intégration et
  commentaires du contrôleur mis à jour.
- **Vérification** : suite g++ portable et validation JSON mises à jour, CI
  MSVC et tests portables à exécuter sur ce commit. Limite : l'appel natif
  `ReplaceBuildingActor` avec `Placer` nul n'a toujours pas été vérifié en
  boot ; en cas de souci en jeu, remettre `boxEditEnabled: false`.

Evx ❤️

## [v1.6.1] — 16 décembre 2026

### Tests — Suite automatique des modules CustomBots en CI

- **Suite de tests** (`tools/tests/custombots/`) : `run_tests.sh` compile avec g++
  (`-Wall -Wextra -Werror`) les modules purs et lance `test_custombots.cpp`.
  La suite couvre les types et le cerveau (priorités des 9 états, mix
  40/40/20, niveaux de compétence), la navigation (saut de bus, piqué, voile,
  sprint-jump, récolte en mouvement, déblocage), le combat (cône de vision,
  ligne de vue stricte, mémoire de cible, bruit à 80 m, turbo-build, plafond
  de rampes, combo pompe → PM, prise de boîte, rythme de build), la survie
  (ordre des soins, tempête, tarp, véhicules, utilitaires, pièges sol/mur/
  plafond), l'équipe (réanimation, regroupement, émotes) et le build fight
  (1000 patterns uniques, 100 variantes par archétype, déterminisme,
  agression, styles).
- **JSON** : le script valide aussi `bots_config.example.json` (JSON valide,
  sections présentes, `boxEditEnabled` laissé à `false`).
- **CI** : nouveau job `custombots-tests` sur `ubuntu-latest` dans
  `.github/workflows/build.yml`, lancé sur push, pull request et lancement
  manuel, en plus du build Windows existant. Les stubs Linux minimaux sont
  dans `tools/tests/custombots/stubs/`.
- **Limites** : le lecteur de configuration `CustomBotsConfig.cpp` (API
  Windows) et `CustomBotsRuntime.cpp` (contrôleur/manager) ne sont pas dans
  cette suite portable ; ils restent couverts par la compilation MSVC. Aucun
  boot en jeu n'est effectué par la CI.

Evx ❤️

## [v1.6.0] — 16 décembre 2026

### CustomBots — Pièges muraux et de plafond

- **Type de piège** : `TrapKindOf` (`CustomBotsSurvival.h/.cpp`) lit le nom de
  la classe du piège (`Floor`, `Wall`, `Ceiling`, `None` si inconnu) au lieu
  d'ignorer les pièges muraux et de plafond.
- **Pose sur un mur** : `CustomBotsTrapTick` trace des yeux du bot vers la
  poitrine de l'ennemi ; si un mur vertical (`ABuildingSMActor` non piège)
  bloque la vue, le piège est posé 5 uu devant la surface, aligné sur sa
  normale (face au bot). Rien n'est posé si l'ennemi est à découvert.
- **Pose au plafond** : trace vers le haut jusqu'à 4 m ; si un toit ou un
  plancher est trouvé (normale vers le bas), le piège est posé 5 uu dessous,
  renversé (`roll` 180°), orienté vers l'ennemi.
- **Sol et classes inconnues** : le sol garde la trace avant avec repli sous le
  bot ; une classe de piège hors sol/mur/plafond est laissée de côté avec un
  avertissement au lieu d'être posée au sol par erreur.
- **Documentation et commentaires** : doc 04 (pièges et limites), doc 01
  (limites), doc 03 (statut réel de l'édition des murs, branchée mais opt-in),
  plan d'intégration et README FR/EN mis à jour ; le commentaire de
  `CustomBotsWallEditTick` mentionne le mur ennemi et le triangle.
- **Vérification** : compilation MSVC via CI, test g++ local de
  `CustomBotsSurvival.cpp` (`TrapKindOf` sur les trois types, classe inconnue
  et pointeur nul). L'orientation réelle des pièges muraux et de plafond en
  jeu reste à confirmer en boot.

Evx ❤️

## [v1.5.1] — 16 décembre 2026

### Statut du projet — alpha, en construction et en test

- **Avertissement intégré au dépôt** : le `README.md` (français et anglais)
  affiche maintenant un badge et un encadré **ALPHA — en test — en
  construction — rien n'est garanti**, avec un tableau de statut.
- **Documentation** : l'avertissement est repris en tête de
  `docs/custom-bots/01_BRAIN_AND_STATES.md` et de
  `docs/plans/PLAN_CUSTOM_BOTS.md`. Le plan d'intégration documente aussi la
  v1.5.0 (valeur des armes, choix du loot, coffres, farm actif).
- **Rappel** : EvolutionX reste un projet expérimental en alpha. Le code
  compile via la CI et les modules purs sont testés, mais rien n'est garanti
  en jeu : bugs, plantages ou fonctionnalités incomplètes restent possibles.

Evx ❤️

## [v1.5.0] — 16 décembre 2026

### CustomBots — Farm actif, valeur des armes et ouverture des coffres

- **Valeur des armes** : `WeaponValue` note chaque arme (dégâts par seconde,
  rareté, bonus boss légendaire/mythique, type d'arme). `IsBetterWeapon` et
  `WeaponSlotFor` l'utilisent pour les échanges : en inventaire plein, une arme
  de meilleure valeur remplace la plus faible quel que soit son type, et un
  légendaire/mythique garde la priorité sur la seule rareté. Le journal de
  ramassage affiche la rareté et la valeur de l'arme.
- **Choix du loot au sol** : `Loot` note aussi les pickups (une arme rare,
  épique ou légendaire vaut un détour : score = distance × priorité de rareté)
  au lieu de prendre uniquement le plus proche.
- **Coffres** : les bots ouvrent les coffres tant qu'ils ont une arme sous
  légendaire, moins de trois armes, moins de 120 munitions pour une arme ou
  moins de deux types de soins, et aussi quand le cerveau leur désigne un
  conteneur proche (état `Search`). Les coffres sont préférés aux caisses de
  munitions à distance égale (poids 0,7).
- **Farm actif** : si aucun arbre, roche ou mur n'est à moins de 8 m, `Harvest`
  cherche une cible jusqu'à 25 m (`SphereOverlapActors` + trace de vue) et le
  bot marche jusqu'à elle pour récolter ses matériaux. Le seuil global reste
  `navigation.materialHarvestTarget` (250 par défaut).
- **Vérification** : compilation MSVC via CI, tests g++ locaux des modules purs
  et validation JSON. Le farm, les échanges d'armes et l'ouverture des coffres
  en match restent à confirmer en boot.

Evx ❤️

## [v1.4.0] — 16 décembre 2026

### CustomBots — Boss et sbires MANG, armes légendaires et rythme de build

- **Détection des boss et sbires (MANG, 12.00+)** : `FCoreAthenaBotManager`
  remplit `BossPawns` (`GetBossPawns()`) toutes les 0,5 s avec les
  `AFortPlayerPawnAthena` vivants, hors joueurs et hors bots Core, dont la
  classe coupe le kill feed ou les points
  (`bShouldPawnDeathDisplayOnKillFeed` / `bShouldPawnAwardPoints` faux) ou dont
  le nom contient `MANG`, `Hench` ou `Boss`. Ces gardes sont des player bots
  (`AFortAthenaAIBotController`), pas des `AFortAIPawn` : ils n'étaient ni dans
  `EnemyPawns` ni dans `MonsterPawns`.
- **Ciblage et riposte** : `UpdateCurrentTarget` ajoute les gardes comme
  candidats sans filtre d'équipe, avec une priorité légère (`×0,85`) quand le
  bot n'a pas encore de légendaire ou de mythique ; un garde qui touche le bot
  est aussi trouvé comme attaquant. Le snapshot `CustomBotsRuntime` les voit
  aussi (état `Hunt`).
- **Chasse proactive** : dans `Tick`, un bot armé (deux armes avec munitions),
  sans coéquipier joueur et sans arme légendaire/mythique, appelle
  `Investigate(Now, true)` : il vise le garde le plus proche dans
  `combat.bossHuntRange` (350 m par défaut), dans la zone sûre, avec au plus
  `combat.bossMaxHunters` (4) bots par garde. Il continue de ramasser le loot
  proche en route ; une fois le garde mort, `HasLiveMemory` invalide la cible
  morte et le bot ramasse l'arme tombée. La disparition d'un garde dans
  `BossPawns` remet `NextLootRefresh` à zéro pour reconstruire la liste de
  loot au tick suivant (au lieu d'attendre 3 s).
- **Armes de boss** : `IsBetterWeapon` accepte un légendaire ou un mythique sur
  la seule rareté (même sans ligne de stats lisible) ; dans `WeaponSlotFor`,
  une arme légendaire/mythique remplace l'arme la plus faible de
  l'inventaire plein, quel que soit son type. `HasLegendaryOrBetterWeapon`
  vérifie la présence d'une arme de rareté ≥ 4.
- **Rythme de build** : `combat.buildFightStartPhase` (défaut 4, cinquième
  cercle et après ; 0 = dès le début) bloque les build fights avant la fin de
  partie (`CustomBotsBuildFightTick` se réinitialise et retourne `false`).
  Avant cette phase, les constructions défensives (`DefensiveBuilding`,
  `Bunker`, `CustomBotsTurboBuild`, boîte de `CustomBotsCriticalRetreat`) ne
  passent que si `combat.earlyGameBuildChance` (défaut 0,05, soit presque
  aucune) les autorise. L'Endgame Tarp garde son propre seuil
  `survival.endgameTarpMinPhase`.
- **Helpers purs** : `ShouldAllowBuild` et `ShouldStartBuildFight` dans
  `CustomBotsCombat.h/.cpp`.
- **Config** : nouvelles clés `combat.buildFightStartPhase`,
  `earlyGameBuildChance`, `bossHuntingEnabled`, `bossHuntRange`,
  `bossMaxHunters` ; `bots_config.example.json` et documentation mis à jour.
- **Vérification locale** : `CustomBotsCombat.cpp` compilé avec g++
  (`ShouldAllowBuild`, `ShouldStartBuildFight`, `HasLiveMemory` sur cible
  vivante/morte → OK) ; `bots_config.example.json` validé (JSON valide).
  Compilation MSVC via CI et boot en jeu restent à faire.
- **Limites** : la détection MANG dépend des drapeaux ou des noms de classes
  du build ; la chute des armes repose sur le `DropItemsOnDeath` natif déjà
  redirigé par Evx. La chasse réelle, le ramassage des armes mythiques et le
  déclenchement des build fights en fin de partie restent à confirmer en boot.

Evx ❤️

## [v1.3.0] — 16 décembre 2026

### CustomBots — Bulle protectrice et pose de pièges

- **Bulle protectrice** (`UseShieldBubble` dans `CustomBotsUtilityTick`) : lit
  `UFortGadgetItemDefinition::AbilitySet`, donne toutes ses
  `GameplayAbilities` au pawn (`GiveAbility`) et active l'aptitude dont le nom
  contient `Bubble`/`Shield` (sinon la première du set) via
  `TryActivateAbility`, avec l'item comme `SourceObject`. `ChooseUtility` ne
  propose désormais `ShieldBubble` que si l'`AbilitySet` est chargeable ; si
  l'activation échoue, le choix est recalculé sans la Bulle pour laisser
  Boogie-Woogie, Tremplin ou Grappin s'exécuter.
- **Pose de pièges** (`CustomBotsTrapTick`) : avec un piège en inventaire et une
  cible vivante à portée (`survival.trapPlaceDistance`, 9 m), le bot lit la
  propriété `BlueprintClass` de l'item (soft class ou classe dure selon le
  build), vérifie que c'est un `ABuildingTrap`, cherche le sol devant lui
  (repli sous le bot, refus des pawns et pièges existants) et fait apparaître
  le piège orienté vers l'ennemi. Il appelle `InitializeBuildingActor`
  (`Spawned`) puis `PostInitializeSpawnedBuildingActor`, marque
  `bPlayerPlaced`, règle l'équipe du bot, décrémente `Traps`, miroite
  l'inventaire et applique `survival.trapCooldown`. Les pièges `Wall`/`Ceiling`
  sont ignorés (seuls les pièges de sol sont posés).
- **Config** : nouvelles clés `survival.trapsEnabled` (true),
  `survival.trapPlaceDistance` (900.0, bornée 100–3000) et
  `survival.trapCooldown` (2.5, minimum 0,5) ; exemple mis à jour.
- **Vérification locale** : `CustomBotsSurvival.cpp` compilé avec g++
  (`ShouldPlaceTrap` et `ChooseUtility` → `ShieldBubble` validés).
  Compilation MSVC via la CI GitHub Actions et boot en match restent à faire.

Evx ❤️

## [v1.2.0] — 16 décembre 2026

### CustomBots — Build fight : cerveau, rush et 1000 patterns par bot

- **Analyse de la situation** (`CustomBotsBuildFight.h/.cpp`, `ChooseBuildFight`) :
  santé, bouclier, distance, hauteur de l'ennemi, cible visible ou encaissée,
  dégâts récents, arme et matériaux. Le bot choisit un **archétype** parmi
  10 : `ramp-rush`, `double-ramp`, `tower-rush`, `box-turtle`,
  `high-ground-retake`, `side-pressure`, `protected-rush`, `box-peek`,
  `jump-pressure`, `ramp-wall-cover`.
- **1000 patterns différents** : 10 archétypes × 100 variantes (5 choix au
  beat 0 × 5 au beat 1 × 4 au beat 2, plus le tempo). Vérifié localement :
  **1000 dispositions de pièces uniques sur 1000**, 100/100 variantes uniques
  par archétype. Chaque bot possède sa propre rotation (graine + permutation
  modulo 100) et un style parmi `rusher`, `high-ground`, `turtle`, `editor`.
- **Exécution** (`CustomBotsBuildFightTick`, appelé dans `Tick` avant
  `RangeAttack`) : chaque beat est une file de construction du contrôleur de
  base (`StartBuildingQueue`) aux délais courts (0,05–0,12 s), puis une
  fenêtre de déplacement `Push` / `PushJump` (saut via `Character->Jump()`).
  Pendant le rush, `CustomBotsBuildFightPushActive` fait pousser le bot de
  4,5 m au-delà de la cible dans `RangeAttack`, qui continue de tirer. Dès que
  l'ennemi est bien en dessous (> 2,6 m) et visible, le bot arrête de
  construire et prend le tir depuis son point haut. Un beat bloqué (case
  occupée, matériaux insuffisants) devient un beat de déplacement vers la
  cellule suivante.
- **Détermination et difficulté** : `buildFightAggression` (1–10, défaut 8)
  élargit la portée d'engagement et raccourcit la pause entre patterns ;
  toucher le bot étend la portée de 25 %. Une cible cachée qui ne tire pas
  n'est chassée que jusqu'à 18 m pour garder les matériaux.
- **Sécurité** : `WallForward` est ignoré à l'exécution tant que
  `combat.boxEditEnabled` est faux (défaut) : les boîtes restent ouvertes
  côté ennemi et le bot continue de voir et tirer. Aucun hook, aucun polling :
  l'exécuteur passe par le `Tick` existant et `TickBuildingQueue`.
- Nouvelles clés `bots_config.json` : `buildFightEnabled`,
  `buildFightAggression`, `buildFightTriggerDistance`,
  `buildFightMinMaterials`, `buildFightTurtleHealth` ; exemple et doc
  `docs/custom-bots/06_BUILD_FIGHT.md` mis à jour.

### Limites

- Test local du module pur (g++) : 1000 patterns uniques et décisions OK ;
  compilation MSVC par CI et boot en jeu non réalisés ici. La pose réelle des
  rampes enchaînées, la montée sur rampe et le saut de ruée restent à
  confirmer en jeu.
- `boxEditEnabled` reste `false` par défaut : l'édition de fenêtre n'est pas
  activée et les murs avant des patterns ne sont pas posés.

Evx ❤️

## [v1.1.0] — 16 décembre 2026

### Binaires : sorties `Evx*.dll` supprimées

- Les projets `Server`, `Client` et `Redirect` produisent uniquement
  **`Core.dll`**, **`CoreClient.dll`** et **`CoreRedirect.dll`** (`TargetName`
  changé, copies `PostBuildEvent` retirées). La solution garde le nom
  `Evx.sln` et la marque Evx.
- GitHub Actions ne publie plus que ces trois DLL ; les actifs `Evx*.dll`
  sont supprimés des releases.

### CustomBots — utilitaires, pièges et édition ennemie

- **Inventaire utilitaires et pièges** : `FCoreAthenaBotController` porte
  désormais `Utilities` (Faille à emporter, Boogie-Woogie, Grappin,
  Tremplin, Bulle protectrice) et `Traps`. `WantsPickup`, `GiveItem`,
  `RemoveGrantedItem`, `ClearInventory`, `DropInventory` et le miroir
  spectateur (`SyncSpectatorInventory`, `ClearSpectatorInventory`) les
  prennent en charge ; `FCoreAthenaBotManager` les ajoute au sol.
- **Exécuteurs `ChooseUtility`** (`survival.utilitiesEnabled`) :
  - **Faille à emporter** en rotation : `GA_Rift_Athena_Skydive` + événement
    `Abilities.Generic.Rift.Trigger` ;
  - **Boogie-Woogie** sur une cible joueur : `TryActivateAbilitiesByTag`
    (`Gameplay.Action.Player.DanceStunned`) sur les ennemis dans
    `survival.boogieBombRadius` ;
  - **Tremplin** en fuite et **Grappin** sur ennemi proche :
    `AFortPawn::LaunchCharacterJump` ;
  - cooldown `survival.utilityCooldown`, rayon `survival.utilityEnemyRadius`.
- **Édition des murs** (`combat.boxEditEnabled`, toujours opt-in) : le mur
  ennemi est édité aussi (`combat.boxEditEnemyWalls`, true) ; sa classe et son
  équipe d'origine sont conservées et restaurées par `resetEdits`. Recherche
  dynamique d'une classe **triangle** (`combat.boxEditTriangle`, true) puis
  repli fenêtre dans `AllPlayerBuildableClasses`.
- **`testbot`** donne aussi les gadgets utilitaires et un piège au bot
  backporté et au bot Phoebe natif (Chapitre 2).
- Nouvelles clés `bots_config.json` et exemple mis à jour.

### Limites

- **Bulle protectrice** : portée et miroir spectateur seulement, pas
  d'exécuteur (pas de chemin d'actif natif dans le dépôt).
- **Pièges** : portés, ramassés, donnés par `testbot`, miroir et lâchés à la
  mort ; la pose n'est pas exécutée (pas d'`AFortDecoTool` ni de classe
  d'acteur piège connue).
- Édition des murs, utilitaires et `testbot` vérifiés uniquement par
  compilation CI et revue statique ; aucun boot en jeu ici. Activer
  `boxEditEnabled` dans `bots_config.json` après un boot de contrôle.

Evx ❤️

## [v1.0.0] — 16 décembre 2026

### CustomBots AI — BOT Brain

- Cerveau à **9 états** : `None`, `TravelToPOI`, `Loot`, `Harvest`, `Search`,
  `Hunt`, `Storm`, `Regroup`, `Wander`, avec priorité déterministe
  `Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI > Wander`.
- Jusqu'à **99 bots** par match, réaction toutes les **0,20 s**, budget strict
  de **15 ms par frame**, 4 spawns maximum par tick et mix de difficulté
  40 % Moyens / 40 % Bons / 20 % Élite (niveaux 4 / 7 / 9).
- Combat : cône de vision 100°, ligne de vue strict, mémoire de cible 5 s,
  détection audio 80 m (tirs, dégâts, constructions), classes d'armes avec
  portées et précisions réalistes, rechargement, combat bot contre bot et
  pioche en dernier recours.
- Navigation : saut de bus optimal, piqué et voile, atterrissage sur les toits,
  sprint-jump, coups d'œil, récolte de matériaux en mouvement et déblocage
  automatique des obstacles et falaises.

### Combat, construction et édition (Box & Edit)

- **Turbo-Build défensif** déterministe : mur puis rampe plafonnée à
  `maxRampFloors` dès qu'un bot est touché, sans attendre le tirage aléatoire.
- **Prise de boîte** ennemie (`boxTakeEnabled`, 6 m par défaut) et **édition
  fenêtre du mur du bot** (`boxEditEnabled`, désactivée par défaut tant
  qu'elle n'est pas validée en boot ; `resetEdits` remet le mur plein).
- **Combo pompe → PM** sous 15 m avec strafe et crouch-spam (`comboCrouch`).
- **Endgame Tarp** : abri bas trois murs + toit dans les cercles finaux.

### Soins et survie

- Ordre de soin strict : Medkit, Bandage, Small Shield, Shield Potion,
  Chug Jug, avec seuils configurables.
- **Soins à couvert** et **retraite critique** sous 35 PV : boîte quatre murs
  + toit si le bot a des matériaux, sinon fuite hors de vue ; le soin démarre
  dès que le combat est terminé, puis le bot reprend le combat.
- Rotation Tempête avec marge `safeZoneEdgeBuffer` et prise de véhicule pour
  les longues rotations.

### Véhicules

- Conduite des **Quadcrasher**, **Driftboard**, **Baller** (Bulle Mobile) et
  **Motorboat** (Chapitre 2, dormant en 10.40) vers le prochain cercle :
  montée, état physique de conducteur, sortie à l'arrivée ou si bloqué,
  repli à pied.

### Équipe, configuration et outils de test

- Réanimation des coéquipiers à terre dans un rayon de 50 m
  (`reviveSearchRadius`) après nettoyage des ennemis proches, regroupement
  à 25 m (`regroupRadius`) et grâce de 8 à 20 s sur les ennemis à terre.
- **`testbot`** : bot armé devant le joueur (fusil, pompe, 300 munitions par
  arme, soins, 500 matériaux) ; sur Chapitre 2, loadout natif équivalent dans
  l'inventaire du bot (300 munitions par arme, 3 Medkits, 6 Bandages, 500
  matériaux). Commande pilotée par `team.testBotCommandEnabled`.
- **`bots_config.json`** : nombre de bots, difficulté, debug, navigation,
  combat, survie et équipe ; mode debug avec journal des transitions et
  libellés live `[ÉTAT] Nom` ; émotes après élimination uniquement en zone
  sûre et sans ennemi proche.
- **Rebrand Evx** : `Evx.sln`, `Evx.dll`, `EvxClient.dll`, `EvxRedirect.dll`
  et copies de compatibilité `Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`.
  GitHub Actions compile `Release | x64` et publie la release du tag `v*` avec
  les DLL et ce changelog.

### Limites connues

- `ChooseUtility` et la pose de pièges restent des helpers de décision :
  l'inventaire des bots est virtuel, sans gadgets ni `AFortDecoTool`.
- L'édition du mur ennemi et du triangle n'est pas branchée ; l'édition
  fenêtre du mur du bot reste opt-in (`boxEditEnabled: false`).

Evx ❤️

## Détails d'intégration — CustomBots et rebrand Evx

### CustomBots — exécuteurs branchés dans le contrôleur

- `CustomBotsRuntime` pousse à chaque tick cérébral une **directive**
  (`SetCustomBotsDirective`) au contrôleur : état courant, point de focus
  (centre du prochain cercle, coéquipier à rejoindre, ennemi, coffre, loot,
  POI), `turboBuild`, `endgameTarp`.
- **Tempête** : l'état `Storm` force la rotation par le chemin existant
  `ShouldHeadForSafeZone`/`Storm`.
- **Regroupement** : l'état `Regroup` passe avant le loot et appelle
  `StayWithTeam` ; le rayon de réanimation utilise
  `ReviveSearchRadius` (50 m par défaut) et `IsReviveCandidateInRange`.
- **Combat / construction** : `CustomBotsTurboBuild` pose un mur (et une rampe
  derrière, plafonnée à `maxRampFloors` réellement mise en file) dès qu'un bot
  est touché avec des matériaux, sans attendre le prochain tick cérébral ni le
  tirage aléatoire natif ; le focus `Hunt` fait avancer un bot armé vers la
  dernière position connue. `ChooseGoal` respecte l'ordre du cerveau
  (Regroup/Hunt/Search/Loot/Harvest/TravelToPOI) avant l'ordre de base.
- **Soins** : `ChooseHealItem` remplace le choix par score quand un soin
  classé avec des infos consommable valides est porté (Medkit, Bandage, Small
  Shield, Shield Potion, Chug Jug), avec les seuils de `bots_config.json` ;
  les consommables non classés (poissons, Slurp) gardent le choix natif.
- **Endgame Tarp** : `CustomBotsEndgameTarp` construit un abri bas (trois murs
  et un toit) en fin de partie quand `ShouldBuildEndgameTarp` est vrai, avec
  cooldown et sortie de la phase de soin.
- **Émotes** : `CanEmoteAfterElimination` remplace le tirage aléatoire 50 %
  dans `AddKill` ; si la zone n'est pas sûre, l'émote est annulée au lieu
  d'être jouée sous menace ou hors cercle.
- **Navigation (Lot A)** : `ComputeBusJump` choisit l'heure de saut dans
  `AssignLandingSpots` quand le spot est dans la portée de voile configurée
  (`optimalJumpGlideSpeed`/`optimalJumpFallTime`) ; `diveFarDistance`,
  `breakRoofOnLanding`, `ShouldSprintJump`, `LookAroundYaw`,
  `cliffCheckDistance`/`UnstickDirection` et
  `ShouldHarvestInMotion`/`materialHarvestTarget` pilotent `FreeFalling`,
  `BreakDownFromRoof`, `MoveTowards`, `UpdateFacing`, `SteerAroundObstacles`
  et `Harvest` depuis `bots_config.json`.
- **Combo pompe → PM (Lot B)** : `ShouldSwapToSmg` enchaîne pompe puis PM sous
  `combat.shotgunRange` dans `ManageWeapon`, avec retour à la pompe dès
  qu'elle est prête ; pendant le combo, `CustomBotsComboStance` alterne
  `Crouch`/`UnCrouch` toutes les 0,35 s (`combat.comboCrouch`, vrai par défaut)
  via les fonctions réfléchies d'`ACharacter`, et remet le bot debout dès que
  le combo s'arrête (soin, véhicule, chute, DBNO, étourdissement, tempête,
  construction) ; sans effet si le build n'expose pas ces fonctions. Non
  vérifié en boot. Le plafond de rampes du turbo-build passe par
  `CanAddRampFloor`.
- **Prise de boîte (Lot B, partielle)** : dans `RangeAttack`,
  `combat.boxTakeEnabled` et `ShouldTakeEnemyBox` (`boxTakeMaxDistance`,
  6 m par défaut) décident si un ennemi encaissé est percé par le chemin de
  base (tirs sur le mur qui le bloque, pioche si désarmé) ou traité comme un
  abri ordinaire ; `BoxEditPoint` sert de point de visée à hauteur de poitrine.
- **Édition de mur du bot (Lot B, opt-in)** : `CustomBotsWallEditTick`
  (`Tick`) remplace le mur plein du bot qui bloque la vue d'un ennemi connu
  par la fenêtre du même matériau (`WindowC`, sinon `WindowSide`, cherchée dans
  `AllPlayerBuildableClasses`) via `ABuildingSMActor::ReplaceBuildingActor`
  (type 1, niveau/miroir conservés, `Placer` nul) quand
  `combat.boxEditEnabled` est vrai (distance `boxEditMaxDistance`, 40 m) ;
  `resetEdits` remet le mur plein quand le cerveau ne `Hunt` plus. **Désactivé
  par défaut** (`boxEditEnabled: false`) : l'appel natif avec contrôleur nul
  n'a pas pu être testé en boot ici. Le mur ennemi et le triangle restent des
  helpers.
- **Focus Loot/Search** : quand le cerveau a choisi l'état `Search` ou `Loot`,
  `SearchContainer` et `Loot` trient les cibles par distance au point de focus
  du runtime (`CustomFocusLocation`) au lieu de la position du bot.
- **Véhicules (Lot C)** : pour une rotation de Tempête dont le bord du
  prochain cercle est à plus de `survival.vehicleMinDistance` (200 m), le
  contrôleur cherche un Quadcrasher, un Driftboard, un Baller
  (`MobileBubble`, classes `Octopus`/`Baller`) ou un Motorboat
  (`Motorboat`/`Boat`, Chapitre 2, dormant en 10.40) à moins de 30 m
  (`ChooseVehicleKind`), marche jusqu'à lui, monte par
  `ForceSeatSinglePawn`, le conduit vers le cercle en lui appliquant l'état
  physique d'un conducteur (`ServerUpdatePhysicsParams_Implementation`) et
  en descend par `ServerOnExitVehicle` (arrivée à 75 % du rayon, rotation
  finie, bloqué 3 s ou 45 s). Repli à pied si le siège est refusé, le
  véhicule est trop loin ou la sortie manque ; rien ne change sans
  CustomBots.
- **`testbot` Chapitre 2 (Lot D)** : sur les builds à bots natifs Epic
  (11.00+), `cheat testbot` remplace les armes natives du bot Phoebe (hors
  pioche) par le fusil d'assaut et la pompe, chargés et en main, via
  `AFortAthenaAIBotController::SwapGrantedItems`, puis ajoute à son
  `AFortInventory` 300 munitions par arme, 3 Medkits, 6 Bandages et 500
  bois/pierre/métal (`CreateTemporaryItemInstanceBP` + `AddWorldItem`,
  `UpdateSlotItems` pour les soins). Message explicite si le bot n'expose pas
  d'inventaire ; seul le bot de test est touché.
- **Bruit des tirs (Lot B)** : `FCoreAthenaBotController::FireShot` appelle
  `CustomBots::OnBotFired` à chaque tir d'un bot (voie native ou voie Core,
  hors pioche et hors échauffement) ; `CustomBotsRuntime` note le bruit avec
  `NoteAudioNoise` pour chaque bot ennemi du tireur à moins de
  `hearingRadius` (80 m par défaut). `OnBotDamaged` note aussi le bruit de
  l'attaquant pour les autres bots ennemis à portée. Quand aucun ennemi n'est
  vu ni mémorisé, le snapshot vise `LastHeardLocation` (lieu du bruit) pour
  l'état `Hunt`. Le compteur `CustomRampFloors` du contrôleur est reporté au
  runtime à chaque pensée via `GetCustomRampFloors()`. Les tirs des joueurs ne
  sont entendus que lorsqu'ils touchent un bot.
- **Bruit des constructions (Lot B)** : `AFortPlayerController::CreateBuildingActor`
  et `ServerRepairBuildingActor` (`FortPlayerControllerBuilding.cpp`) appellent
  `CustomBots::OnNoise(Pawn, position, BuildingNoiseRange)` quand CustomBots
  est actif ; les bots ennemis du joueur dans 10 m retiennent le bruit. Le
  piqué de `FreeFalling` passe par `CustomBots::DiveSteering`.
- **Limites restantes** : `ChooseUtility` et la pose de pièges restent au
  niveau des helpers de décision — l'inventaire de jeu des bots est virtuel
  (armes, munitions, soins, matériaux ; l'`AFortInventory` optionnel sur 8.20+
  n'est qu'un miroir HUD spectateur), sans set d'aptitudes gadget ni
  `AFortDecoTool`/contrôleur joueur (doc 04, section 5). L'édition du mur
  ennemi et le triangle restent des helpers, et l'édition fenêtre du mur du
  bot est désactivée par défaut
  (`boxEditEnabled: false`, appel natif avec `Placer` nul non testé en boot).
  La conduite des véhicules (Baller et Motorboat compris), le loadout
  `testbot` Chapitre 2 et le bruit des tirs et des constructions n'ont été
  vérifiés que statiquement : rien de tout cela n'a été compilé ni booté ici.

### Rebrand Evx (vagues 1 et 2)

- README réécrit en **Evx (EvolutionX)**, faute `Evx-GS-Universak` corrigée,
  crédit PongooDev/Core et CoreV2 conservé.
- Bannière et journal de démarrage : `Evx starting (...)`,
  `Evx startup complete` ; User-Agent HTTP `Evx` ; macros CI `EVX_BUILD_NUMBER`
  et `EVX_COMMIT` (repli `CORE_*` dans `Server/Boot.cpp`).
- `Core.sln` renommé **`Evx.sln`** ; sorties renommées **`Evx.dll`**,
  **`EvxClient.dll`**, **`EvxRedirect.dll`**.
- **Copies de compatibilité** `Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`
  produites par un `PostBuildEvent` dans chaque projet et jointes à la release
  CI, pour les launchers non mis à jour. Tag de release `build-N` conservé,
  titre `Evx Build N`.
- Vague 3 (dossiers/namespaces internes `Core/`, `CoreV2 #...` historiques)
  non retenue : crédits et identifiants internes conservés.

## Détails — Couche d'IA de bots modulaire `Server/CustomBots/`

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
  **détection audio 80 m** : dégâts reçus, bruit de l'attaquant noté pour les
  autres bots ennemis à portée, et tirs des bots (`OnBotFired` depuis
  `FireShot`) notés via `NoteAudioNoise` dans `hearingRadius` ; le snapshot
  vise le lieu du bruit quand aucun ennemi n'est vu.
- **Turbo-Build défensif** : déclencheur dès qu'un bot est touché
  (`turboBuildWindow` 1,5 s, cooldown 0,35 s, au moins 1 matériau), avec
  paramètres `ShouldTurboBuild`, `CanAddRampFloor`, `ShouldSwapToSmg`,
  `ShouldTakeEnemyBox`, `BoxEditPoint`.
- **Prise de boîte (partielle)** : `boxTakeEnabled` et `ShouldTakeEnemyBox`
  (`boxTakeMaxDistance`, 6 m) gatent la percée d'un ennemi encaissé et
  `BoxEditPoint` sert de point de visée ; l'édition fenêtre du mur du bot et
  `resetEdits` sont branchés derrière `boxEditEnabled` (false par défaut),
  l'édition du mur ennemi et le triangle restent des helpers.
- **Combo Pompe-PM** sous 15 m (`shotgunRange`) avec strafe/crouch-spam.
- **Interdiction des escaliers infinis** : plafond de 2 à 3 paliers de rampe
  (`maxRampFloors`, défaut 3).

### Survie, véhicules & utilitaires

- **Ordre de soin** : Medkit, Bandage, Small Shield, Shield Potion, Chug Jug,
  seuils configurables (35 / 50 / 40), retraite et soin à couvert.
- **Retraite critique** : `CustomBotsCriticalRetreat` (dans `Tick`) sort le
  bot du combat sous `healMedkitThreshold` (35 PV) quand il a un soin de santé
  et une menace : boîte déterministe quatre murs + toit via
  `StartBuildingQueue` s'il a des matériaux, sinon fuite à 900 uu opposée à
  la menace ; `HideEndTime` le garde à couvert puis `Heal` démarre hors
  combat. `survival.criticalRetreat` (défaut vrai) désactive ce comportement.
  Non vérifié en boot.
- **Rotation de Tempête** (`ShouldRotateToStorm`) : hors du prochain cercle,
  marge de fermeture, tampon de bord de zone (500 uu).
- **Endgame Tarp** : abri/tunnel bas dans les cercles finaux
  (`endgameTarp`, phase ≥ 2, PV < 60 ou sous tir).
- **Véhicules** pour les rotations de plus de **200 m** : Quadcrasher,
  Driftboard, Baller (Bulle Mobile) et Motorboat (Chapitre 2, dormant en
  10.40) conduits vers le cercle (`ChooseVehicleKind`).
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
