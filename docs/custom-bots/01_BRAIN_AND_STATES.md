# 01 — Cerveau, états et cadence CPU

Ce document spécifie le cerveau des bots personnalisés `CustomBots` et son
branchement dans CoreV2. Il s'applique à toutes les versions traitées par le
dépôt (1.1+ pour le code partagé, cible 10.40 → 12.41 pour ce module).

Le module vit dans `Server/CustomBots/` et compile uniquement dans `Core.dll`
(projet `Server/Server.vcxproj`, défini par `WITH_SERVER_CODE=1`). Il n'est pas
compilé dans `CoreClient.dll` ni dans `CoreRedirect.dll` : les points d'ancrage
partagés sont entourés de `#if WITH_SERVER_CODE`.

## 1. Fichiers et responsabilités

| Fichier | Rôle |
| --- | --- |
| `CustomBotsTypes.h/.cpp` | Enums `EBrainState` (9 états), `EDifficulty`, noms lisibles, snapshot `FBotSnapshot`. |
| `CustomBotsConfig.h/.cpp` | Lecture de `bots_config.json`, valeurs par défaut, validation, journalisation. |
| `CustomBotsBrain.h/.cpp` | `ChooseState`, `IsUrgentState`, `DifficultyForIndex`, `ResolveSkillLevel`. |
| `CustomBotsNavigation.h/.cpp` | Saut du bus, piqué, sprint-jump, Look Around, récolte en mouvement, contournement. |
| `CustomBotsCombat.h/.cpp` | Cône de vision, `LineTrace` strict, mémoire de cible, audio, Turbo-Build, combo, Box-Take. |
| `CustomBotsSurvival.h/.cpp` | Ordre de soin, rotation de tempête, Endgame Tarp, véhicules, utilitaires. |
| `CustomBotsTeam.h/.cpp` | Escouade, réanimation, emote, libellé `[STATE] Nom`, commande `testbot`. |
| `CustomBotsRuntime.h/.cpp` | Orchestration : contexte par bot, cadence, budget, ancrages, journalisation. |
| `bots_config.example.json` | Exemple complet de configuration externe. |

Règles de compilation respectées :

- Aucun offset hardcodé : toutes les données viennent des accesseurs publics de
  `FCoreAthenaBotManager` et `FCoreAthenaBotController`.
- Aucun hook sur du code moteur intact et aucun hook `ProcessEvent` :
  voir § 3 pour l'ancrage « tirs/dégâts ».
- Aucune boucle de sondage autonome : le cerveau est appelé par le tick qui
  existe déjà (`FCoreAthenaBotManager::Tick`, via sa `FCoreTickFunction` ou son
  timer de repli).
- Les conteneurs exposés à Unreal sont des `TArray`. Le parseur JSON interne
  utilise `std::wstring`/`std::vector` dans le `.cpp`, comme `Core/Configuration`.

## 2. Les 9 états

État courant : `CustomBots::EBrainState`

| # | État | Condition d'entrée (snapshot) | Comportement attendu | Sortie |
| --- | --- | --- | --- | --- |
| 0 | `None` | `bDead` ou `bWarmup` | Le contrôleur de base gère l'échauffement et la mort. | Le bot quitte l'échauffement ou revit. |
| 1 | `TravelToPOI` | Aucune urgence, aucun ennemi, aucun loot proche, `bHasPOI` | Se rendre au prochain point de loot (`GetNextPOI` / `GetPOI`). | Loot trouvé, ennemi, tempête, ou POI atteint. |
| 2 | `Loot` | `bLootNearby` ou `bNeedsHeal` | Ramasser l'arme, les munitions ou le soin le plus proche. | Loot pris, soin ramassé, ennemi ou tempête. |
| 3 | `Harvest` | `bNeedsMaterials && bHarvestTargetAvailable` | Récolter des matériaux (cible fournie par le contrôleur de base). | Matériaux suffisants ou ennemi. |
| 4 | `Search` | `bContainerNearby` | Ouvrir le coffre ou la caisse de munitions le plus proche. | Conteneur fouillé, ennemi ou tempête. |
| 5 | `Hunt` | `bEnemyPresent` ou `bEnemyVisible` (vue, mémoire 5 s ou son) | Poursuivre et combattre la cible mémorisée. | Cible éliminée, mémoire expirée, tempête. |
| 6 | `Storm` | `bInStorm`, `bOutsideNextZone` ou `bStormUrgent` | Rejoindre le prochain cercle avant la fermeture. | De retour dans le prochain cercle. |
| 7 | `Regroup` | `bTeammateDown` ou `bSquadSeparated` | Se regrouper, réanimer un coéquipier à terre. | Coéquipier ranimé ou escouade réunie. |
| 8 | `Wander` | Aucune condition ci-dessus | Explorer dans la zone sûre en attendant le prochain cercle. | Toute condition plus prioritaire. |

### 2.1 Priorité exacte

`ChooseState(const FBotSnapshot&, const FBrainMemory&)` teste les conditions
dans cet ordre, sans exception :

```text
dead || warmup                      -> None
inStorm || outsideNextZone || urgent -> Storm
teammateDown || squadSeparated      -> Regroup
enemyPresent || enemyVisible        -> Hunt
containerNearby                     -> Search
lootNearby || needsHeal             -> Loot
needsMaterials && harvestAvailable  -> Harvest
hasPOI                              -> TravelToPOI
sinon                               -> Wander
```

Conséquences voulues :

- La tempête passe avant un combat sauf si le combat est déjà engagé
  (`Hunt` reste actif tant que la tempête n'est pas déclenchée ; la règle
  précise de retraite sous tir est dans `04_SURVIVAL_VEHICLES_AND_ITEMS.md`).
- `Regroup` passe avant `Hunt` : un coéquipier à terre est une priorité.
- `Search` passe avant `Loot` pour un conteneur à moins de 45 m (4500 uu),
  tandis que `Loot` couvre les objets au sol à moins de 30 m (3000 uu) et le
  besoin de soin.
- `TravelToPOI` ne démarre que lorsque le loot et la récolte sont faits.

`IsUrgentState(State)` retourne vrai pour `Storm`, `Regroup`, `Hunt` : ce sont
les seuls états qui peuvent interrompre immédiatement un état inférieur.

### 2.2 Snapshot (source de chaque champ)

`FBotSnapshot` est construit par `CustomBots::RunBotThink` à partir de :

| Champ | Source |
| --- | --- |
| `Location`, `Health`, `Shield` | `AFortPlayerPawnAthena::GetTransform().GetLocation()`, `GetHealth()`, `GetShield()` |
| `Materials` | `FCoreAthenaBotController::GetMaterialCount()` |
| `bWarmup` | `FCoreAthenaBotManager::IsWarmup()` |
| `bDead` | `!FCoreAthenaBotController::IsAlive()` |
| `bInStorm` | `GetCurrentSafeZone(Center, Radius)` puis distance 2D |
| `bOutsideNextZone` | `GetSafeZone(Center, Radius)` puis distance 2D |
| `bStormUrgent` | hors zone suivante et `GetSafeZoneFinishShrinkTime() - Now <= 15 s` |
| `bNeedsHeal` | `Health < healBandageThreshold` ou `Shield < shieldPotionThreshold` |
| `bEnemyVisible` | cône `visionConeDegrees` + `LineTraceSingle` (voir doc 03) |
| `bEnemyPresent` | visible, ou mémoire de cible ≤ `targetMemorySeconds` (5 s), ou son récent ≤ 5 s |
| `bLootNearby` | `GetLoot()` le plus proche à moins de 3000 uu |
| `bContainerNearby` | `GetContainers()` le plus proche à moins de 4500 uu |
| `bHasPOI` | `GetNextPOI()` puis `GetPOI(index)` |
| `bTeammateDown`, `bSquadSeparated` | `TeammatesOf` / `PlayerTeammatesOf`, DBNO ou distance > `regroupRadius` |
| `bNeedsMaterials` | `Materials < materialHarvestTarget` |
| `bHarvestTargetAvailable` | `bNeedsMaterials && !bEnemyVisible` |

## 3. Ancrages CoreV2 (4 points, tous vérifiés `!= nullptr`)

| Ancre | Fonction hôte | Appel ajouté |
| --- | --- | --- |
| 1. Init match | `FCoreAthenaBotManager::Create` (`CoreAthenaBotManager.cpp`) | `CustomBots::OnMatchInit(GameMode)` |
| 2. Tick cadencé | `FCoreAthenaBotManager::Tick`, juste après `RefreshEnemies(Now)` | `CustomBots::OnManagerTick(Now, DeltaSeconds)` |
| 3. Tirs / dégâts | `FCoreAthenaBotManager::ApplyBotDamage` (tirs touchant) et la détection de perte de bouclier/vie de `FCoreAthenaBotController::Tick` (tirs joueurs) | `CustomBots::OnBotDamaged(Victim, Attacker, Damage)` |
| 4. Fin de match | `FCoreAthenaBotManager::Tick`, branche `EAthenaGamePhase::GetEndGame` | `CustomBots::OnMatchEnded()` |

Pourquoi pas de hook `ProcessEvent` : `AGENTS.md` interdit de hooker du code
moteur intact (`UObject::ProcessEvent` en est). Les deux chemins de dégâts
existants couvrent les tirs : `ApplyBotDamage` (dégâts appliqués par Core) et
la baisse de `GetHealth() + GetShield()` lue par le contrôleur (tirs du joueur
via le Gameplay Ability System). `OnBotDamaged` reçoit la victime, l'attaquant
éventuel et les dégâts, sans modifier le flux de dégâts.

Protection :

- `OnManagerTick` retourne si `!Config.bEnabled`, si `Get() == nullptr` ou si
  l'initialisation de match n'a pas eu lieu.
- Chaque bot est testé (`Bot != nullptr`, `GetPawn() != nullptr`,
  `!IsPendingKill()`).
- `OnBotDamaged` ignore `Victim == nullptr`, `Damage <= 0`, les index hors
  `[0, maxBots)`.
- Le tick de base `FCoreAthenaBotController::Tick` n'est pas remplacé : il
  continue de tourner à chaque frame pour le mouvement et le tir. La cadence
  0,20 s ne s'applique qu'à la couche cerveau `CustomBots`.

## 4. Cadence CPU : 0,20 s par bot, budget strict < 15 ms par frame

Dans `CustomBots::OnManagerTick` :

1. `Interval = max(thinkIntervalSeconds, 0.01)` — défaut `0.20 s`.
2. Étalement (staggering) : le bot d'index `Index` ne commence qu'à
   `Now + (Index % 8) * Interval / 8`. Les bots sont ainsi répartis en 8
   tranches de 25 ms, pas tous évalués dans la même frame.
3. Un bot n'est recalculé que lorsque `Now >= NextThinkAt` ; après calcul,
   `NextThinkAt = Now + Interval`.
4. Budget : `FrameStart = FPlatformTime::Seconds()` en début de boucle. Avant
   chaque bot dû, si `(FPlatformTime::Seconds() - FrameStart) * 1000 >= frameBudgetMs`
   (défaut `15.0`), le bot est sauté pour cette frame (`Deferred++`) et reste dû
   pour la frame suivante (son `NextThinkAt` n'avance pas). Le budget est donc
   strictement respecté, frame par frame.
5. Charge théorique : 99 bots / 0,20 s = 495 mises à jour par seconde. À 30 Hz
   (le tick serveur de Core, `UGameEngine::SetServerTickRate`), cela fait
   environ 16,5 cerveaux par frame ; le budget laisse ~0,9 ms par cerveau.
   Le snapshot ne fait qu'un `LineTraceSingle` par ennemi éligible dans le cône
   (pas de trace pour un ennemi hors cône), et aucune allocation dans
   `ChooseState`.
6. Statistiques : `OnMatchEnded` journalise le nombre de mises à jour, la
   moyenne, le maximum et le nombre de reports.

Réglage : `brain.thinkIntervalSeconds`, `brain.frameBudgetMs`, `brain.maxBots`
(plafond du tableau de contextes, défaut 99).

## 5. Mix de difficulté 40 % Moyens / 40 % Bons / 20 % Élite

- `DifficultyForIndex(BotIndex, mediumPercent, goodPercent, elitePercent)` :
  `roll = abs(BotIndex) % 100` ; `cutMedium = mediumPercent * 100 / total`,
  `cutGood = cutMedium + goodPercent * 100 / total`. `roll < cutMedium` →
  `Medium`, `< cutGood` → `Good`, sinon `Elite`.
- Défauts : 40 / 40 / 20 → indices 0-3, 4-7, 8-9 de chaque tranche de 10.
- Niveaux de compétence par défaut : `Medium = 4`, `Good = 7`, `Elite = 9`
  (échelle 1 à 10 de `FCoreAthenaBotManager::SkillsForLevel`, qui lit ensuite
  les courbes Phoebe à `SkillLevel` 0-3000 et les réglages de construction).
- Branchement : dans `FCoreAthenaBotController::InitializeSkills`,
  `ResolveSkillLevel(BotIndex, Level)` remplace `Level` uniquement si
  `enabled && difficulty.enabled`. Sinon le niveau d'origine (panneau admin)
  est conservé.
- Le mix ne change ni les équipes, ni le nombre de bots, ni leur spawn.

## 6. Configuration externe `bots_config.json`

Emplacement, par ordre :

1. variable d'environnement `BOTS_CONFIG_PATH` (chemin complet) ;
2. sinon à côté de `Core.dll` (`GetModuleHandleExW` + `GetModuleFileNameW`).

Lecture unique par processus (`LoadConfig`), tolérante :

- fichier absent → valeurs par défaut, une ligne `CustomBots: no bots_config.json next to Core.dll, defaults in use (...)`;
- JSON invalide ou trop grand (> 1 Mo) → valeurs par défaut, ligne d'avertissement `CustomBots: bots_config.json is not valid JSON; defaults in use` ;
- les clés absentes gardent leur défaut ; les valeurs sont bornées (ex.
  `maxBots` 1-256, `visionConeDegrees` 10-360, `maxRampFloors` 1-3, niveaux 1-10).
- Le parseur accepte objets, tableaux, chaînes (échappements JSON), nombres,
  booléens et `null`. BOM UTF-8 accepté.

Schéma complet (toutes les clés, valeur = défaut) :

```json
{
  "enabled": true,
  "debugLog": false,
  "brain": { "thinkIntervalSeconds": 0.20, "frameBudgetMs": 15.0, "maxBots": 99 },
  "difficulty": {
    "enabled": true,
    "mediumPercent": 40, "goodPercent": 40, "elitePercent": 20,
    "mediumSkillLevel": 4, "goodSkillLevel": 7, "eliteSkillLevel": 9
  },
  "navigation": {
    "optimalJumpGlideSpeed": 1600.0, "optimalJumpFallTime": 4.5,
    "diveFarDistance": 300.0, "breakRoofOnLanding": true,
    "sprintJumpInterval": 1.15, "lookAroundPeriod": 3.5, "lookAroundYaw": 25.0,
    "materialHarvestTarget": 250.0, "cliffCheckDistance": 120.0
  },
  "combat": {
    "visionConeDegrees": 100.0, "visionRange": 12000.0,
    "targetMemorySeconds": 5.0, "hearingRadius": 8000.0,
    "turboBuildDefensive": true, "turboBuildWindow": 1.5, "turboBuildCooldown": 0.35,
    "maxRampFloors": 3, "shotgunRange": 1500.0,
    "boxTakeEnabled": true, "resetEdits": true, "boxTakeMaxDistance": 600.0
  },
  "survival": {
    "healBandageThreshold": 50.0, "healMedkitThreshold": 35.0, "shieldPotionThreshold": 40.0,
    "vehicleMinDistance": 20000.0, "endgameTarp": true, "endgameTarpMinPhase": 2,
    "safeZoneEdgeBuffer": 500.0
  },
  "team": {
    "regroupRadius": 2500.0, "reviveSearchRadius": 5000.0,
    "emoteSafeDistance": 4500.0, "emoteCombatQuietTime": 4.0,
    "testBotCommandEnabled": true, "debugOverheadLabels": true
  }
}
```

## 7. Journal et vérification

Au démarrage d'un match (`OnMatchInit`) :

```text
CustomBots: loaded <chemin> (enabled true, think 0.2 s, budget 15 ms, difficulty mix 40 %/40 %/20 %)
CustomBots: match init (enabled true, think 0.2 s, budget 15 ms, max bots 99, difficulty mix 40/40/20 % at levels 4/7/9)
```

Avec `"debugLog": true`, chaque changement d'état :

```text
CustomBots: Wander -> Loot ([Loot] BotName)
```

À la fin du match : `CustomBots: match ended (N brain updates, avg ... ms, max ... ms, D deferred ...)`.

Critères d'acceptation :

- [ ] `Core.sln` Release x64 compile sur Windows (MSVC v143, MSBuild 2022) et produit les trois DLL.
- [ ] Au boot d'un match avec bots : les deux lignes `CustomBots:` apparaissent, aucune erreur.
- [ ] Avec 99 bots : `max ms` du bilan reste sous le budget de frame ; aucun report bloquant.
- [ ] Les bots 0-3, 4-7, 8-9 de chaque tranche de 10 reçoivent les niveaux 4, 7, 9 (visible dans les statistiques de compétences ou en journalisant `ResolveSkillLevel`).
- [ ] Sans `bots_config.json`, comportement identique aux défauts.

## 8. Statut d'implémentation

Implémenté et branché dans cette modification :

- chargement `bots_config.json`, valeurs par défaut, bornes, journal ;
- cerveau 9 états (`ChooseState`) calculé sur données réelles, cadence
  étalée 0,20 s, budget 15 ms, statistiques de fin de match ;
- mix de difficulté appliqué dans `InitializeSkills` ;
- ancrages 1, 2, 3, 4 (avec `GetBots()` ajouté en lecture seule au manager) ;
- libellé `[STATE] Nom` disponible via `BuildOverheadLabel`.

À brancher ensuite dans les exécuteurs du contrôleur de base (chaque doc
indique où) : application des décisions de navigation, de combat, de véhicule
et d'utilitaire au pawn. Tant que ce branchement n'est pas fait et testé en
match, le cerveau est un **conseiller** : il ne remplace aucune mécanique
native et ne dégrade aucun comportement existant.
