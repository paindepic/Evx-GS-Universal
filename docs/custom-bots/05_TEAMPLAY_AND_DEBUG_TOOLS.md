# 05 — Escouade, commandes de debug et outils

Code : `CustomBotsTeam.h/.cpp` et `CustomBotsRuntime.h/.cpp`. Paramètres :
section `team` de `bots_config.json`.

## 1. Escouade et regroupement

### 1.1 Source de l'identité d'escouade

- `SquadId` : `AFortPlayerStateAthena::SquadId` (membre réfléchi, vérifié par
  `AFortPlayerStateAthena::HasSquadId()`).
- Côté Core, `FCoreAthenaBotController::GetSquad()` retourne l'escouade
  (0 sans escouade) et `FCoreAthenaBotManager::TeammatesOf(Bot)` retourne les
  coéquipiers de la même escouade encore vivants ; `PlayerTeammatesOf(Bot)`
  ajoute les coéquipiers joueurs dans une escouade mixte.
- Dans une grande équipe (Teams of 20, 50v50), l'escouade est le sous-groupe
  de 4 et non l'équipe de 20 : `HasSquadsInTeams()` côté manager.

### 1.2 Regroupement

`IsInsideRegroupRadius(SelfLocation, LeaderLocation, Radius)` :
`Dx² + Dy² <= Radius²` (2D). Défaut `regroupRadius = 2500 uu` (25 m). Le
snapshot marque `bSquadSeparated` dès qu'un coéquipier vivant (bot ou joueur)
est à plus de 25 m. Le cerveau passe alors en `Regroup` (priorité 2, doc 01) :
le bot se dirige vers le chef d'escouade ou le centroïde des coéquipiers,
saute par-dessus les obstacles bas et ne s'arrête pas pour du loot au passage.

Le contrôleur de base possède déjà `StayWithTeam` et
`GetSquadLeash`/`GetSquadMapMarker` : le regroupement se branche dessus.

## 2. Réanimation après nettoyage (rayon 50 m)

- `IsReviveCandidateInRange(SelfLocation, DownedLocation, Radius)` :
  distance 3D² ≤ Radius². Défaut `reviveSearchRadius = 5000 uu` (50 m).
- Un coéquipier est candidat s'il est DBNO (`IsDBNO()` ou `bIsDBNO` pour un
  joueur) et qu'il n'y a plus d'ennemi menaçant (nettoyage) : aucun ennemi
  visible dans le cône, aucun dégât dans les 2 s (`IsUnderThreat`).
- Séquence : état `Regroup` (ou `Revive` côté contrôleur), approche jusqu'à
  portée d'interaction, lancement de la réanimation avec
  `AFortPlayerControllerAthena::ServerDBNOReviveStarted` / l'interaction
  DBNO, interruption si un ennemi arrive ou si la cible meurt.
- Le contrôleur de base fournit `ReviveTeammate`, `Downed`, `IsReviving`,
  `BeginReviveInteraction`, `EndReviveInteraction` ; le module fournit le
  filtre de portée et la priorité.
- Plusieurs candidats dans 50 m : le plus proche d'abord, à égalité le bot le
  plus proche du chef d'escouade.

## 3. Emotes humaines après une élimination

`CanEmoteAfterElimination(Now, LastCombatTime, NearestEnemyDistance,
DistanceToSafeZoneEdge, bHasSafeZone, EmoteSafeDistance, EmoteCombatQuietTime)` :

```text
si Now - LastCombatTime < emoteCombatQuietTime (défaut 4 s) -> false
si NearestEnemyDistance >= 0 et NearestEnemyDistance < emoteSafeDistance (4500 = 45 m) -> false
si une zone existe et DistanceToSafeZoneEdge < 0 (hors du cercle) -> false
sinon -> true
```

Le contrôleur de base déclenche `bDanceOnKill` après une élimination
(`OnPossesedPawnDied`/`AddKill`) avec une probabilité de 0,50 ; `PlayEmote`
joue l'émote de danse. Le module remplace le tirage purement aléatoire par la
condition ci-dessus : émote seulement si la zone est sûre (aucun ennemi à
moins de 45 m, pas dans la tempête) et le combat est retombé depuis
`emoteCombatQuietTime`. La durée d'émote reste 3 s (valeur du contrôleur).

## 4. Commande console / chat `testbot`

Objectif : `testbot` (ou `cheat testbot`) fait apparaître **1 bot** devant le
joueur.

Implémentation actuelle :

- `IsTestBotCommand(Message)` reconnaît `testbot` (insensible à la casse, avec
  ou sans arguments) et `CustomBots::FormatOverheadLabel` fournit le libellé.
- Dans `AFortPlayerController::RunServerCheat` (`FortPlayerController.cpp`),
  la table `CoreCommands` (commandes propres à Core, accessibles par
  `cheat <commande>`) associe désormais `testbot` à
  `UFortCheatManager::SpawnBot`, comme `spawnbot` et `bot`.
- `SpawnBot` avec aucun argument vaut `Count = 1` : il apparait un bot autour
  du joueur (rayon 600 uu, anneau, sur le navmesh), configuré avec les données
  de spawn du mutateur Phoebe, donc armé de l'inventaire de départ de ces bots.
- Commande : depuis le chat du client, `cheat testbot` ; depuis la console
  serveur, `cheat testbot` sur le contrôleur du joueur.

**Limite connue** : `UFortCheatManager::SpawnBot` exige un build avec les bots
natifs d'Epic (11.00+, `AFortAthenaMutator_Bots::FindStaticFunction_SpawnBot`
non nul). Sur 10.40 (bots backport de Core), la commande répond
`spawnbot needs a build with Epic's player bots (11.00+)`. Faire apparaître un
bot unique sur 10.40 demande une méthode publique de spawn immédiat dans
`FCoreAthenaBotManager` (hors du périmètre de cette modification) ; la voie
native 11.00–12.41 fonctionne sans changement supplémentaire.

## 5. Libellé de debug `[STATE] Nom` au-dessus de la tête

- `FString FormatOverheadLabel(EBrainState State, const FString& BotName)` :
  retourne exactement `"[Loot] MonBot"`, etc. — le nom de l'état est celui de
  `StateName` (doc 01), jamais un numéro.
- `FString CustomBots::BuildOverheadLabel(const AFortPawn* Pawn)` : retrouve le
  bot (`FCoreAthenaBotManager::FindBot`), lit l'état courant de son contexte et
  retourne le libellé. Retourne une chaîne vide si le bot est inconnu, si la
  couche est désactivée, ou si `team.debugOverheadLabels` est faux.
- Journalisation : avec `debugLog: true`, chaque transition écrit
  `CustomBots: <ancien> -> <nouveau> ([<État>] Nom)` dans le journal serveur.
- Rendu 3D au-dessus de la tête (texte flottant répliqué) : non ajouté dans
  cette modification. Il demande un composant de texte répliqué ou un widget
  monde côté client (donc une modification client non autorisée sans accord) ;
  `BuildOverheadLabel` est le point d'entrée prévu pour un tel rendu côté
  serveur (par exemple un `TextRenderComponent` ou une entrée de debug HUD
  répliquée).

## 6. Paramètres

| Clé JSON | Défaut | Effet |
| --- | --- | --- |
| `team.regroupRadius` | 2500.0 | distance (uu) au-delà de laquelle l'escouade est séparée |
| `team.reviveSearchRadius` | 5000.0 | rayon de recherche d'un coéquipier à ranimer (uu) |
| `team.emoteSafeDistance` | 4500.0 | distance minimale d'un ennemi pour danser (uu) |
| `team.emoteCombatQuietTime` | 4.0 | temps sans combat avant l'émote (s) |
| `team.testBotCommandEnabled` | true | active la commande `testbot` (par défaut via la table des commandes) |
| `team.debugOverheadLabels` | true | autorise `BuildOverheadLabel` et le libellé dans le journal |

## 7. Vérification

Tests de logique :

- `IsReviveCandidateInRange` : 49,9 m → vrai ; 50,1 m → faux.
- `IsInsideRegroupRadius` : 24,9 m → vrai ; 25,1 m → faux.
- `CanEmoteAfterElimination` : combat il y a 2 s → faux ; ennemi à 40 m →
  faux ; ennemi à 50 m, calme 5 s, dans le cercle → vrai ; hors cercle → faux.
- `FormatOverheadLabel(EBrainState::Loot, FString("Bot1"))` →
  `"[Loot] Bot1"`.
- `IsTestBotCommand("testbot")` → vrai ; `"testbots"` → faux.

En match (Windows, après compilation) :

- [ ] `cheat testbot` fait apparaître 1 bot près du joueur sur 11.00–12.41.
- [ ] Un bot à moins de 50 m d'un coéquipier DBNO, zone nettoyée, le ranime.
- [ ] Un bot qui élimine un ennemi danse seulement si la zone est sûre.
- [ ] Avec `debugLog: true`, le journal montre `[État] Nom` à chaque
      transition d'état.

## 8. Statut d'implémentation

Fourni et branché : fonctions de portée et de regroupement, condition
d'émote, format de libellé, alias `testbot` dans `CoreCommands`.

Déjà assuré par le contrôleur/manager de base : gestion des escouades
(`SquadId`, `TeammatesOf`, `PlayerTeammatesOf`), réanimation DBNO, émote
post-élimination (condition à brancher), commande `spawnbot` (11.00+).

À faire : un spawn immédiat de bot pour `testbot` sur 10.40, le branchement de
la condition d'émote et du filtre de réanimation dans le contrôleur, et le
rendu 3D du libellé si souhaité.
