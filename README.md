<p align="center">
  <img src="https://raw.githubusercontent.com/Evolution-X/.github/refs/heads/main/profile/Banner.svg" alt="EvolutionX (Evx) — mod de Core V2 pour Fortnite" width="100%" />
</p>

<p align="center">
  <a href="https://github.com/PongooDev/CoreV2"><img alt="Mod de Core V2" src="https://img.shields.io/badge/mod%20de-Core%20V2-8b5cf6?style=for-the-badge" /></a>
  <a href="https://discord.gg/coreuni"><img alt="Discord Core" src="https://img.shields.io/badge/Discord-coreuni-5865F2?style=for-the-badge&amp;logo=discord&amp;logoColor=white" /></a>
  <a href="https://github.com/paindepic/Evx-GS-Universal/releases/latest"><img alt="Dernière release" src="https://img.shields.io/github/v/release/paindepic/Evx-GS-Universal?style=for-the-badge&amp;label=release&amp;color=22d3ee" /></a>
  <a href="LICENSE"><img alt="Licence GPL-3.0" src="https://img.shields.io/badge/licence-GPL--3.0-a78bfa?style=for-the-badge" /></a>
  <a href="#-statut-du-projet"><img alt="Statut : version finale 3.0.2" src="https://img.shields.io/badge/statut-version%20finale%203.0.2-22c55e?style=for-the-badge" /></a>
</p>

<p align="center">
  <a href="#français"><b>🇫🇷 Français</b></a> · <a href="#english"><b>🇬🇧 English</b></a>
</p>

---

## Français

**EvolutionX (Evx)** est un **mod de [Core V2](https://github.com/PongooDev/CoreV2)** pour Fortnite. Il reprend le gameserver communautaire de PongooDev et ajoute une couche **CustomBots AI** : des bots qui analysent la situation, prennent des décisions, construisent vite et se battent comme de vrais joueurs.

> [!WARNING]
> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.**
> EvolutionX est un projet expérimental en développement actif. Des fonctionnalités peuvent être incomplètes, instables ou non vérifiées en jeu, et le comportement peut changer à tout moment. Utilisez-le à vos risques : aucune garantie de stabilité, de compatibilité ou de fonctionnement n'est fournie.

### 🚧 Statut du projet

| Statut | À retenir |
| --- | --- |
| **Version finale** | Version `v3.0.2` (CustomBots AI), prête pour les tests en jeu. |
| **En test** | Le code compile (CI) et les modules purs sont testés, mais le comportement complet en match n'est pas garanti. |
| **Rien n'est garanti** | Des bugs, des plantages ou des fonctionnalités incomplètes sont possibles. |

> **Origine du projet.** EvolutionX est un mod communautaire non officiel de Core V2. Tout le crédit de la base revient à **PongooDev** et aux contributeurs de Core V2.
> Code source d'origine : **[PongooDev/CoreV2](https://github.com/PongooDev/CoreV2)** · Discord officiel de Core : **[discord.gg/coreuni](https://discord.gg/coreuni)**.

### ✨ Ce qu'EvolutionX ajoute

| Système | Détails |
| --- | --- |
| 🧠 **Cerveau CustomBots** | 9 états (`None`, `Storm`, `Regroup`, `Hunt`, `Search`, `Loot`, `Harvest`, `TravelToPOI`, `Wander`), décision toutes les 0,20 s, budget de 15 ms par frame, jusqu'à 100 bots et 3 niveaux de difficulté (40 % moyens, 40 % bons, 20 % élites). Quand CustomBots est actif, le cerveau remplace 1:1 l'ordre de décision de base : chaque état appelle l'exécuteur du contrôleur (tempête, regroupement, recherche, loot, récolte, POI, errance), avec repli sur les états de priorité inférieure. **v2.1.0** : rush au fusil à pompe (bots et joueurs), rampes de rush continues limitées à la hauteur max du build, attaque frontale ou décalée selon couvert/hauteur (graine de manche), combat rapproché (saut, strafe, édition de mur, jamais de tir sans ligne de vue ni sur un allié) et prise en main complète Phoebe dès l'échauffement/bus/vol jusqu'à la mort, la fin de manche ou `enabled: false`. **v2.2.0** : réserves de munitions et d'armes par classe (pompe prioritaire), récolte et repli au sol quand les matériaux manquent, butin scoré et rapide hors tempête, atterrissage sur toit ou au sol dispersé par score de POI, et coéquipier de rush en soutien avec angle, côté et case différents. **v2.3.0** : prochain cercle calculé avec délai de trajet, priorité tempête sur combat/butin et soin avant rotation, tenue du dernier cercle avec balayage des angles et défense, choix et sortie sûre des véhicules (abandon à 2 s, jamais dans l'eau profonde), partage de soins/munitions en duo et gagnant nommé dans le bilan. **v2.4.0** : objectif de manche par bot (éliminations, dégâts, ramassage, coffres, tempête évitée, POI) suivi dans le cerveau et marqué dans le bilan, ordre de butin strict arme > munitions > soins > boucliers > matériaux > objet de saison, piège sur rush ou retraite et explosifs à zone dégagée, spectateur vers tueur/coéquipier/dernier vivant jusqu'à la fin, décisions pures de carburant et de pouvoir frontal (non branchées faute d'API SDK). **v2.5.0** : bilan de manche lisible (version, graine, durée, bots, objectifs, kills, constructions, morts tempête, gagnant), commande console unique `cheat botsstatus [index | name]` déclarée dans `corecheats`, garde des pointeurs libérés/pawn mourant, mesure 100 bots (moyenne, p99, max sous 15 ms) et test portable unique couvrant les passes 1 à 5. **v2.6.0** : bibliothèque de 18 patterns de build, 10 000 combinaisons et styles par bot. **v2.7.0** : boucle de combat en construction (rush, défense, hauteur, édition, réparation, repli) décidée à chaque tick, tir maintenu entre les constructions, strafe et saut sous feu, édition puis repose de ses propres pièces et des pièces adverses. **v2.8.0** : rôles de style (boîte, rush, cône et édition), tirs espacés sans retard de construction, fenêtre reposée avant le tir suivant, file débloquée en 0,3 s vers le pattern suivant, boîte et soin à 40 PV ou sans bouclier puis retour au combat, fin d'échange nettoyée. **v2.9.0** : techniques avancées de build — tunnel du style rush, boîte complète avec toit et sortie propre, retake hauteur avec cônes, cônes de protection avant tir, murs latéraux au rechargement, au soin et à découvert, matériau tactique bois/brique/métal selon la pression et les stocks. **v2.10.0** : combat en construction par style — profil par rôle (portée, pièces avant le premier tir, parts de défense et de soin ordonnées, seuil de soin précoce ; valeurs fixes remplacées par des bornes variables par bot en v2.11.0), recherche d'angle sur ennemi abrité ou pièce adverse, fenêtre d'attaque d'un tir reposée après le tir ou à 0,45 s, poursuite avec protection latérale et sortie de boîte, hauteur gardée sauf pression réelle ou stock sous 30, sortie propre (matériaux, vie basse, hors portée, tiers à 12 m), aucune pièce sur un joueur, file bornée à 8. **v2.11.0** : construction coordonnée en duo et en équipe — protection de l'équipier en combat de construction (mur côté menace ou cône si la ligne de tir serait coupée), boîte/mur/cône autour de l'équipier à terre ou qui se soigne avant la réanimation ou le soin, casse à la pioche de la pièce ennemie qui gêne l'équipier ou le tir (pièce de l'équipier prioritaire, sans nouvelle arme), deux bots en hauteur sur des bords opposés avec mur de bord et cône répartis, et variation stable par bot (portée, pièces avant tir, défense et soin dans les bornes du rôle, dérivée de la graine existante) ; journaux de debug et `cheat botsstatus` enrichis sans nouveau flag. |
| 🏗️ **Build fight** | **Bibliothèque de patterns de build** : 28 patterns purs (mur simple, double mur-rampe, rampes vers l'ennemi, vers le haut et en retour, plafond bloquant, plancher sous soi, cônes sur soi et sur l'ennemi, boîte complète 4 murs + toit (cône ou toit plat), tour défensive, rush rampe-mur-rampe plafonné à 3 niveaux, édition de mur, de cône ou de rampe adverse, repose immédiate du mur édité, réparation d'une pièce, ralentissement mur + rampe latérale, double rampe parallèle ou en éventail, rampe et mur latéral au rush à découvert, cône-saut, coin de boîte, couverture de sortie, surcroît de hauteur au-dessus d'une rampe, anti-boîte à la pioche, anti-tunnel, contre-rampe et anti-cône), **15 540 combinaisons communes, rares et épiques**. Chaque bot tire de la graine et de son index son sous-ensemble ordonné (toujours une boîte, un rush, un cône et les actions d'édition/réparation). Choix selon distance, hauteur, terrain, PV/bouclier, arme tenue et matériaux ; bois prioritaire, pierre/métal si le bois manque ou l'ennemi est loin ou lourdement armé, changement sous 30 pièces ; aucune pièce dans le vide, dans un allié ou au-delà du plafond. **v2.6.0** : édition, repose et réparation branchées sur les accesseurs natifs existants. **v2.7.0** : boucle de buildfight (`ChooseBuildFightMode`, `ChooseBuildFightLoop`) à chaque tick — cône de contact avant le tir, construction entre deux rafales sans immobiliser le bot ni couper son tir, défense sous feu avec saut et strafe, remplacement des pièces fissurées ou détruites, prise de hauteur au fusil plafonnée à 3 niveaux puis descente au contact à la pompe, murs/plafond/cônes en intérieur ou sous toit, fenêtre éditée dans son mur ou son cône puis reposée dès le tir, pièces adverses éditées contre un rush ; file de build fight non bloquante. **v2.8.0** : durcissement du buildfight — plafond de hauteur `CanPlaceAtBuildLevel`, mur ou rampe jamais dans le vide, dans un allié ou hors limite, pièce occupée ou case indisponible qui passe au pattern suivant en 0,3 s au plus, cône de contact puis tir, reprise du tir dès que la ligne revient, boîte et soin à 40 PV ou sans bouclier, fin d'échange qui vide la file et rend le butin, la rotation ou l'objectif. **v2.9.0** : techniques avancées — tunnel (murs latéraux, toit, mur et rampe avant), boîte complète avec fenêtre éditée et sortie propre, retake hauteur (rampe, mur, cône sous les pieds et cône au-dessus de la tête), cône de protection avant tir quand l'ennemi est plus haut ou que les tirs viennent du haut, murs latéraux au rechargement, au soin et à découvert, matériau tactique selon la pression (bois en échange rapide, brique ou métal en gros dégâts) dans les stocks disponibles. **v2.10.0** : décisions de combat en construction par rôle — angle retrouvé par rampe, mur, cône, tunnel ou boîte, fenêtre d'attaque d'un seul tir avant repose (0,45 s au plus) sans gaspiller de balle dans un mur, poursuite d'un ennemi qui fuit ou monte avec mur latéral, défense de hauteur (cône au-dessus, murs de bord, contre-rampes) et descente seulement sous pression réelle ou manque de matériaux, sortie propre en fin d'échange (matériaux, vie basse, hors portée, tiers proche) vers récolte, soin, butin, rotation ou objectif ; preuves portables : 15 décisions par style donnant boîte 86,7 % de défense et 20,0 % de soins, cône/édition 60,0 % et 13,3 %, rush 46,7 % et 6,7 %, 18 patterns et 10 000 combinaisons inchangés. **v2.11.0** : équipe, duo et identité de style par bot — `ChooseTeamBuildSupport` couvre l'équipier à terre ou en soin, l'équipier en combat de construction, la pièce ennemie bloquante et la hauteur partagée ; `CustomBotsTeamBuildTick` et `CustomBotsTeamBreakTick` réutilisent la file de poses et la boucle de pioche existantes ; `BuildStyleCombatProfile(Role, Seed)` borne la variation par bot ; preuves portables : 120 000 protections d'équipier, 60 000 casses de pièce, profils distincts 24/24 boîte, 37/37 cône-édition, 39/39 rush, tick moyen 0,0129 ms, p99 0,0180 ms, max 0,0651 ms, 0 report. **v2.12.0** : bibliothèque étendue à 28 patterns et 15 540 combinaisons — double rampe, rampe et mur latéral, cône-saut, coin de boîte, couverture de sortie, surcroît de hauteur, anti-boîte (casse à la pioche via `BreakEnemyPiece`), anti-tunnel, contre-rampe et anti-cône sélectionnés par les décisions existantes selon la pièce adverse réelle, le rôle et la graine (styles de 14 à 16 patterns, nouveaux types optionnels variés) ; preuves portables : 3 300 décisions de contre-construction sur 56 452 décisions engagées (5,84 %), 3 839 constructions étendues, tick moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, 0 report. |
| ⚔️ **Combat & survie** | **Combat par classe d'arme** (pistolet, PM, fusil d'assaut, pompe, sniper, lance-roquettes) : bandes de portée et dispersion réalistes, pistolet 8-40 m, PM 10-32 m, fusil d'assaut 25-80 m, pompe 7-14 m (colle sa cible), sniper 55-220 m (garde ses distances), lance-roquettes 25-70 m ; dispersion de repli bornée (ni laser ni tir au hasard) et erreur de visée quand la cible bouge ou saute. **Sons et impacts par cues du jeu** (`GameplayCue.Weapons.Activation`, `GameplayCue.Impact.Physical`) avec repli si l'aptitude manque ; **le flash de bouche est déjà géré par le cue du jeu**, pas codé en dur dans Core. **Réaction aux joueurs, tirs et bruit**, chasse aux boss MANG, turbo-build, prise de boîte, édition des murs, combo pompe → PM, soins à couvert, **retraite critique sous 40 PV ou sans bouclier**, temps d'usage réels, **duel à la pioche entre deux bots sans arme** et Endgame Tarp. |
| 🚌 **Navigation & équipe** | Saut de bus optimal, piqué et vol plané, véhicules, **sortie de véhicule replacée sur le sol à côté du véhicule**, **rotation tempête prioritaire** (course vers la zone sauf ennemi visible au contact), **détection des pentes et montagnes** (`ClassifySlope`), **déplacement vers les POI** (rayon d'arrivée 15 m minimum et repli sur le focus `TravelToPOI`), **duos par défaut** (`team.teamSize` = 2 sans réglage), **duos et escouades** avec même identifiant d'équipe et même `SquadId`, **réanimation seulement sans ennemi debout à moins de 50 m**, **grâce DBNO 8 s / 20 s**, regroupement à 25 m, émotes après élimination et **noms lisibles uniques** (208 prénoms). |
| 💰 **Farm & loot** | **Valeur des armes** (rareté, dégâts par seconde, type) pour choisir les échanges et les pickups à privilégier, **ouverture des coffres** tant qu'une arme est sous légendaire, et **farm actif** : le bot marche jusqu'à un arbre, une roche ou un mur proche pour récolter ses matériaux. |
| 🧰 **Outils** | Fichier `bots_config.json` rechargeable à chaud (`cheat reloadbotsconfig` / `reloadbots`, sans rebuild), bilan de match (bots créés, vivants, kills, constructions, morts par tempête, états atteints, temps moyen du cerveau, reports), commande `testbot`, utilitaires (faille à emporter, Boogie-Woogie, grappin, tremplin) et pose des pièges au sol, sur les murs et au plafond. Pont natif Phoebe (Chapitre 2 / 12.x) : CustomBots prend en main les bots natifs dès le début de la manche (échauffement, bus, vol, parachute) et pilote le saut du bus et la descente vers le POI choisi, sans jamais rendre le pawn au BT Epic avant la mort, la fin de manche ou `enabled: false` ; la limite effective partagée avec `testbot`, un BT Epic laissé actif (jamais figé) tant qu'il résiste à `StopLogic` avec reprise toutes les 2 s, un repli au sol à la sortie de véhicule, des bots jamais passifs (replis cible morte/hors portée/sans vue/sans arme/inventaire/tempête) et un avertissement unique par accesseur manquant sur 12.x (cible vérifiée 12.41, autres variantes par réflexion). Compatible avec les builds Fortnite x64 pris en charge par Core V2 (1.1+), dont Chapitre 2 Saison 3 (13.40) et Saison 4 (14.30/14.60) — voir [`docs/C2S3_C2S4_SUPPORT.md`](docs/C2S3_C2S4_SUPPORT.md). |

### 📦 Installation

EvolutionX est un mod de Core V2 : il s'utilise avec le launcher et le backend de Core V2, et ne fournit ni fichier de jeu Fortnite, ni launcher, ni backend.

1. Téléchargez la [dernière release](https://github.com/paindepic/Evx-GS-Universal/releases/latest).
2. Copiez les trois DLL de la release dans votre installation Core V2, à la place des DLL serveur d'origine.
3. Lancez le jeu avec votre launcher Core V2.

Les fichiers publiés gardent les noms attendus par le launcher Core V2 : `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`.

### ⚙️ Configuration

Placez `bots_config.json` à côté de `Core.dll` (ou indiquez son chemin avec la variable `BOTS_CONFIG_PATH`). L'exemple complet est dans [`Server/CustomBots/bots_config.example.json`](Server/CustomBots/bots_config.example.json). Sans fichier, les valeurs par défaut s'appliquent, dont `bots.count` = 20 : les bots sont présents dès la première partie sans réglage du backend ; mettez `bots.count` à 0 pour laisser le panneau admin / backend décider.

```json
{
  "combat": {
    "buildFightEnabled": true,
    "buildFightAggression": 8,
    "buildFightTriggerDistance": 4500.0,
    "buildFightMinMaterials": 30,
    "buildFightTurtleHealth": 25.0,
    "buildFightBoxChance": 0.12,
    "buildSeed": 0,
    "buildPhaseLightAlive": 50,
    "buildPhaseFullAlive": 20,
    "shotReactionRadius": 2500.0,
    "meleeJump": true,
    "bossHuntingEnabled": true,
    "bossHuntRange": 35000.0,
    "bossMaxHunters": 4,
    "unarmedMeleeRange": 600.0,
    "boxEditEnabled": true
  },
  "survival": {
    "criticalRetreatHealth": 40.0,
    "criticalRetreatShield": 0.0,
    "stormContactDistance": 600.0
  },
  "team": {
    "teamSize": 2,
    "reviveSafeEnemyDistance": 5000.0,
    "downedGraceSeconds": 8.0,
    "downedReviveGraceSeconds": 20.0
  }
}
```

Rechargez `bots_config.json` sans recompiler avec `cheat reloadbotsconfig` (ou `cheat reloadbots`) : si le fichier manque ou est invalide, l'ancienne configuration reste active. La graine `combat.buildSeed` est la base mélangée à une part aléatoire à chaque manche : deux manches ne partagent pas les mêmes patterns. En fin de match, le journal affiche un bilan simple (bots créés, vivants, kills, constructions, morts par tempête, états atteints, temps moyen du cerveau, reports).

Documentation du build fight : [`docs/custom-bots/06_BUILD_FIGHT.md`](docs/custom-bots/06_BUILD_FIGHT.md) · Documentation CustomBots : [`docs/custom-bots/`](docs/custom-bots/) · Checklist de test : [`docs/custom-bots/TEST_VENDREDI.md`](docs/custom-bots/TEST_VENDREDI.md) · Chapitre 2 S3/S4 (13.xx/14.xx) : [`docs/C2S3_C2S4_SUPPORT.md`](docs/C2S3_C2S4_SUPPORT.md).

### 🛠️ Compiler

Prérequis : Windows 10/11, Visual Studio 2022 avec la charge de travail **Développement Desktop en C++** (MSVC v143), et Git avec les sous-modules.

```powershell
git clone --recursive https://github.com/paindepic/Evx-GS-Universal
msbuild Evx.sln /m /p:Configuration=Release /p:Platform=x64
```

Sortie : `x64\Release\Core.dll`, `CoreClient.dll` et `CoreRedirect.dll`.

Tests des modules CustomBots (Linux/WSL, g++, sans le jeu) : `bash tools/tests/custombots/run_tests.sh`. La CI GitHub Actions exécute aussi ces tests à chaque push.

### 🙌 Crédits & origine

> **Core V2 — PongooDev et les contributeurs**
> - Source d'origine : [github.com/PongooDev/CoreV2](https://github.com/PongooDev/CoreV2)
> - Version précédente : [github.com/PongooDev/Core](https://github.com/PongooDev/Core)
> - Discord officiel de Core : [discord.gg/coreuni](https://discord.gg/coreuni)
>
> Merci à PongooDev et à tous les contributeurs de Core V2 : sans leur travail, EvolutionX n'existerait pas. EvolutionX est un mod non officiel, sous licence **GPL-3.0** (voir [`LICENSE`](LICENSE)). Non affilié à Epic Games ; Fortnite est une marque d'Epic Games.

---

## English

**EvolutionX (Evx)** is a **mod of [Core V2](https://github.com/PongooDev/CoreV2)** for Fortnite. It builds on PongooDev's community gameserver and adds a **CustomBots AI** layer: bots that read the situation, make decisions, build fast and fight like real players.

> [!WARNING]
> **Version 3.0.2 — CustomBots final release. Nothing is guaranteed.**
> EvolutionX is an experimental project in active development. Features may be incomplete, unstable or not verified in game, and behaviour may change at any time. Use it at your own risk: no guarantee of stability, compatibility or working behaviour is provided.

### 🚧 Project status

| Status | What to know |
| --- | --- |
| **Final release** | Version `v3.0.2` (CustomBots AI), ready for in-game testing. |
| **In testing** | The code builds (CI) and the pure modules are tested, but full match behaviour is not guaranteed. |
| **Nothing is guaranteed** | Bugs, crashes and incomplete features are possible. |

> **Project origin.** EvolutionX is an unofficial community mod of Core V2. All credit for the base goes to **PongooDev** and the Core V2 contributors.
> Original source: **[PongooDev/CoreV2](https://github.com/PongooDev/CoreV2)** · Official Core Discord: **[discord.gg/coreuni](https://discord.gg/coreuni)**.

### ✨ What EvolutionX adds

| System | Details |
| --- | --- |
| 🧠 **CustomBots brain** | 9 states (`None`, `Storm`, `Regroup`, `Hunt`, `Search`, `Loot`, `Harvest`, `TravelToPOI`, `Wander`), decisions every 0.20 s, 15 ms per-frame budget, up to 100 bots and 3 difficulty tiers (40% medium, 40% good, 20% elite). When CustomBots is enabled, the brain replaces the base decision order 1:1: each state calls the controller's executor (storm, regroup, search, loot, harvest, POI, wander), falling back to lower-priority states. **v2.1.0**: shotgun rush (players and bots), continuous rush ramps capped at the build's max height, frontal or offset attack chosen from cover/height with the match seed, close-quarters combat (jump, strafe, wall edit, never fire without line of sight or at an ally), and full Phoebe takeover from warmup/bus/flight until death, match end or `enabled: false`. **v2.2.0**: class-based weapon and ammo reserves (shotgun first), material harvesting and ground fallback when short, scored fast looting outside the storm, roof or ground landing spread by POI score, and a rush squadmate in support with a different angle, side and build cell. **v2.3.0**: next circle deadline with travel time, storm over fight/loot and heal before rotation, final-circle hold with angle sweep and defense, vehicle choice and safe exit (2 s stuck abandon, never deep water), heal/ammo sharing in duos and named winner in the summary. **v2.4.0**: per-bot match objective (eliminations, damage, pickups, chests, storm survived, POI) followed by the brain and marked in the summary, strict loot order weapon > ammo > heal > shield > material > season item, rush/retreat traps and clear-zone explosives, spectator toward killer/teammate/last alive until the end, pure fuel and frontal-power decisions (not wired because the SDK exposes no such API). **v2.5.0**: readable match summary (version, seed, duration, bots, objectives, kills, builds, storm deaths, winner), single console command `cheat botsstatus [index | name]` declared in `corecheats`, freed-pointer and dying-pawn guards, 100-bot measurement (avg, p99, max under 15 ms) and one portable test covering passes 1 to 5. **v2.6.0**: 18-pattern build library, 10 000 combinations and per-bot styles. **v2.7.0**: per-tick buildfight combat loop (rush, defense, height, edit, repair, fallback), firing kept between builds, jump and strafe under fire, own and enemy pieces edited then restored. **v2.8.0**: style roles (box, rush, cone and edit), shot spacing without delaying construction, edited window restored before the next shot, blocked queue sent to the next pattern within 0.3 s, box and heal at 40 health or without shield then back to the fight, end of exchange cleaned up. **v2.9.0**: advanced build techniques — rush tunnel, complete box with roof and clean exit, height retake with cones, overhead protection cone before firing, lateral walls while reloading, healing and moving in the open, tactical wood/brick/metal material chosen from pressure and real stocks. **v2.10.0**: buildfight combat by style — role profile (engagement reach, pieces before the first shot, ordered defense and heal shares, early heal threshold; fixed values replaced by per-bot bounds in v2.11.0), angle search against a sheltered enemy or fresh enemy piece (ramp, wall, cone, tunnel or box), one-shot attack window restored after the shot or within 0.45 s, pursuit of a fleeing or climbing enemy with lateral protection and clean box exit, high ground kept (overhead cone, edge walls, counter-ramps) and descent only under real pressure or material shortage, clean end-of-exchange exit (materials, low health, out of reach, third party within 12 m) handing back to harvest, heal, loot, rotation or objective, no piece on any player, queue bounded to 8. **v2.11.0**: team protections, cover for downed or healing mates, pickaxe break of blocking enemy pieces, high-ground spread and per-bot profile variation from the existing seed; debug log and `cheat botsstatus` enriched without any new flag. |
| 🏗️ **Build fight** | **Build pattern library**: 28 pure patterns (simple wall, double wall-ramp, ramps toward the enemy, up and back, blocking ceiling, floor under self, cones on self and on the enemy, complete box 4 walls + roof (cone or flat roof), defensive tower, ramp-wall-ramp rush capped at 3 levels, wall, enemy cone and enemy ramp edits, immediate restore of the edited wall, damaged piece repair, slow-down wall + side ramp, parallel or fan double ramp, ramp and lateral wall on an open rush, cone-jump, box corner, exit cover, height surplus above a ramp, pickaxe anti-box, anti-tunnel, counter-ramp and anti-cone), **15 540 common, rare and epic combinations**. Each bot draws its ordered subset from the seed and its index (always a box, a rush, a cone and the edit/repair actions). Choice by distance, height, terrain, health/shield, held weapon and materials; wood first, stone/metal when wood is short or the enemy is far or heavily armed, switch under 30 pieces; no piece in the void, through an ally or above the cap. **v2.6.0**: edit, restore and repair wired to the existing native accessors. **v2.7.0**: buildfight loop (`ChooseBuildFightMode`, `ChooseBuildFightLoop`) every tick — contact cone before firing, builds between bursts without stopping the bot or cutting its fire, defense under fire with jump and strafe, replacement of cracked or destroyed pieces, rifle height capped at 3 levels then descent to the shotgun at contact, walls/ceiling/cones indoors or under a roof, window edited in its own wall or cone then restored after the shot, enemy pieces edited against a rush; non-blocking buildfight queue. **v2.8.0**: buildfight hardening — `CanPlaceAtBuildLevel` height cap, wall or ramp never in the void, in an ally or above the cap, occupied cell or unavailable slot sent to the next style pattern within 0.3 s, contact cone then shot, firing resumed as soon as the line returns, box and heal at 40 health or without shield, end of exchange clearing the queue and handing back loot, rotation or objective. **v2.9.0**: advanced techniques — tunnel (side walls, roof, front wall and ramp), complete box with edited window and clean exit, height retake (ramp, wall, cone under the feet and overhead cone), overhead protection cone before firing when the enemy is above or fire comes from above, lateral walls while reloading, healing and moving in the open, tactical material from pressure (wood in fast exchanges, brick or metal under heavy damage) inside the real stocks. **v2.10.0**: buildfight combat decisions by role — line of sight sought and broken with ramp, wall, cone, tunnel, box or enemy-piece edit, short attack window of one shot before restore (0.45 s at most) with no round wasted in a wall, construction pursuit of a fleeing or climbing enemy with lateral wall, high-ground defense (overhead cone, edge walls, counter-ramps) with descent only under real pressure or material shortage, clean exchange exit (materials, low health, out of reach, third party near) to harvest, heal, loot, rotation or objective; portable proof: 15 decisions per style give box 86.7% defense and 20.0% heal, cone/edit 60.0% and 13.3%, rush 46.7% and 6.7%, 18 patterns and 10 000 combinations unchanged at that stage. **v2.11.0**: team, duo and per-bot style identity — `ChooseTeamBuildSupport` covers a downed or healing mate, a building mate, a blocking enemy piece and shared high ground; `CustomBotsTeamBuildTick` and `CustomBotsTeamBreakTick` reuse the existing placement queue and pickaxe loop; `BuildStyleCombatProfile(Role, Seed)` bounds per-bot variation; portable proof: 120,000 teammate protections, 60,000 piece breaks, distinct profiles 24/24 box, 37/37 cone/edit, 39/39 rush, average tick 0.0129 ms, p99 0.0180 ms, max 0.0651 ms, 0 reports. **v2.12.0**: library extended to 28 patterns and 15,540 combinations — double ramp, ramp and lateral wall, cone-jump, box corner, exit cover, height surplus, pickaxe anti-box (`BreakEnemyPiece`), anti-tunnel, counter-ramp and anti-cone selected by the existing decisions from the real enemy piece, the role and the seed (styles of 14 to 16 patterns, optional new kinds varied per bot); portable proof: 3,300 counter-construction decisions out of 56,452 engaged decisions (5.84%), 3,839 extended construction decisions, average tick 0.0314 ms, p99 0.0667 ms, max 0.0992 ms, 0 reports. |
| ⚔️ **Combat & survival** | **Weapon-class combat** (pistol, SMG, assault rifle, shotgun, sniper, rocket launcher): realistic range bands and spread, pistol 8-40 m, SMG 10-32 m, assault rifle 25-80 m, shotgun 7-14 m (closes in), sniper 55-220 m (keeps its distance), launcher 25-70 m; bounded fallback spread (neither a laser nor random fire) and aim error when the target moves or jumps. **Gunfire and impacts use the game's cues** (`GameplayCue.Weapons.Activation`, `GameplayCue.Impact.Physical`) with a fallback when the ability is missing; **the muzzle flash is already handled by the game cue**, not hard-coded in Core. **Reaction to players, gunfire and noise**, MANG boss hunting, turbo-build, box taking, wall editing, pump → SMG combo, covered healing, **critical retreat at or under 40 HP or without shield**, real use times, **pickaxe duel between two unarmed bots** and endgame tarp. |
| 🚌 **Navigation & team** | Optimal bus jump, dive and glide, vehicles, **vehicle exit placed on the ground beside the vehicle**, **storm-first rotation** (runs to the zone unless a visible enemy is in contact), **slope and mountain detection** (`ClassifySlope`), **movement to POIs** (15 m minimum arrival radius and `TravelToPOI` focus fallback), **duos by default** (`team.teamSize` = 2 with no setup), **duos and squads** with the same team id and `SquadId` on the scoreboard, **revive only when no standing enemy is within 50 m**, **DBNO grace 8 s / 20 s**, regroup at 25 m, safe emotes after eliminations and **readable unique names** (208 first names). |
| 💰 **Farming & loot** | **Weapon value** (rarity, damage per second, kind) to pick swaps and the best pickups, **chest opening** while any gun is below legendary, and **active farming**: the bot walks to a nearby tree, rock or wall to harvest materials. |
| 🧰 **Tools** | `bots_config.json` with hot reload (`cheat reloadbotsconfig` / `reloadbots`, no rebuild), a match summary (bots created, alive, kills, builds, storm deaths, states reached, average brain time, deferred reports), the `testbot` command, utility items (Rift-to-Go, Boogie Bomb, Grappler, Launch Pad) and trap placement on the ground, walls and ceilings. Native Phoebe bridge (Chapter 2 / 12.x): CustomBots takes the native bots over from the start of the round (warmup, bus, flight, parachute) and drives the bus jump and drop to the chosen POI, never handing the pawn back to Epic's behavior tree before death, match end or `enabled: false`; the effective limit shared with `testbot`, Epic's tree left driving (never frozen) while it resists `StopLogic` with a 2 s retry, a ground fallback when leaving a vehicle, bots that are never passive (dead/out-of-reach/no-LOS/unarmed/inventory/storm fallbacks) and one warning per missing 12.x accessor (12.41 verified target, other variants through reflection). Supports the Fortnite x64 builds handled by Core V2 (1.1+), including Chapter 2 Season 3 (13.40) and Season 4 (14.30/14.60) — see [`docs/C2S3_C2S4_SUPPORT.md`](docs/C2S3_C2S4_SUPPORT.md). |

### 📦 Installation

EvolutionX is a mod of Core V2: it runs with the Core V2 launcher and backend, and ships no Fortnite game files, launcher or backend.

1. Download the [latest release](https://github.com/paindepic/Evx-GS-Universal/releases/latest).
2. Copy the three DLLs from the release into your Core V2 install, replacing the original server DLLs.
3. Launch the game with your Core V2 launcher.

The published files keep the names expected by the Core V2 launcher: `Core.dll`, `CoreClient.dll` and `CoreRedirect.dll`.

### ⚙️ Configuration

Place `bots_config.json` next to `Core.dll` (or point to it with the `BOTS_CONFIG_PATH` environment variable). The full example is in [`Server/CustomBots/bots_config.example.json`](Server/CustomBots/bots_config.example.json). Without a file, the defaults apply, including `bots.count` = 20: bots are present on the first match without backend setup; set `bots.count` to 0 to let the admin panel / backend decide.

```json
{
  "combat": {
    "buildFightEnabled": true,
    "buildFightAggression": 8,
    "buildFightTriggerDistance": 4500.0,
    "buildFightMinMaterials": 30,
    "buildFightTurtleHealth": 25.0,
    "buildFightBoxChance": 0.12,
    "buildSeed": 0,
    "buildPhaseLightAlive": 50,
    "buildPhaseFullAlive": 20,
    "shotReactionRadius": 2500.0,
    "meleeJump": true,
    "bossHuntingEnabled": true,
    "bossHuntRange": 35000.0,
    "bossMaxHunters": 4,
    "unarmedMeleeRange": 600.0,
    "boxEditEnabled": true
  },
  "survival": {
    "criticalRetreatHealth": 40.0,
    "criticalRetreatShield": 0.0,
    "stormContactDistance": 600.0
  },
  "team": {
    "teamSize": 2,
    "reviveSafeEnemyDistance": 5000.0,
    "downedGraceSeconds": 8.0,
    "downedReviveGraceSeconds": 20.0
  }
}
```

Reload `bots_config.json` without rebuilding with `cheat reloadbotsconfig` (or `cheat reloadbots`): if the file is missing or invalid, the previous configuration stays active. The `combat.buildSeed` is the base mixed with a fresh random part each match: two matches do not share the same patterns. At the end of the match, the log prints a simple summary (bots created, alive, kills, builds, storm deaths, states reached, average brain time, deferred reports).

Build fight docs: [`docs/custom-bots/06_BUILD_FIGHT.md`](docs/custom-bots/06_BUILD_FIGHT.md) · CustomBots docs: [`docs/custom-bots/`](docs/custom-bots/) · Test checklist: [`docs/custom-bots/TEST_VENDREDI.md`](docs/custom-bots/TEST_VENDREDI.md).

### 🛠️ Build

Requirements: Windows 10/11, Visual Studio 2022 with the **Desktop development with C++** workload (MSVC v143), and Git with submodules.

```powershell
git clone --recursive https://github.com/paindepic/Evx-GS-Universal
msbuild Evx.sln /m /p:Configuration=Release /p:Platform=x64
```

Output: `x64\Release\Core.dll`, `CoreClient.dll` and `CoreRedirect.dll`.

CustomBots module tests (Linux/WSL, g++, no game needed): `bash tools/tests/custombots/run_tests.sh`. GitHub Actions CI also runs these tests on every push.

### 🙌 Credits & origin

> **Core V2 — PongooDev and contributors**
> - Original source: [github.com/PongooDev/CoreV2](https://github.com/PongooDev/CoreV2)
> - Earlier version: [github.com/PongooDev/Core](https://github.com/PongooDev/Core)
> - Official Core Discord: [discord.gg/coreuni](https://discord.gg/coreuni)
>
> Thank you to PongooDev and every Core V2 contributor: EvolutionX would not exist without your work. EvolutionX is an unofficial mod under the **GPL-3.0** license (see [`LICENSE`](LICENSE)). Not affiliated with Epic Games; Fortnite is a trademark of Epic Games.
