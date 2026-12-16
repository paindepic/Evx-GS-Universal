# Plan — Rebrand ultime Core / CoreV2 → Evx

> Mise à jour v1.1.0 (16 décembre 2026) : la marque Evx et la solution `Evx.sln`
> restent, mais les sorties `Evx*.dll` ont été supprimées ; seules
> `Core.dll`, `CoreClient.dll` et `CoreRedirect.dll` sont produites et publiées.

Objectif : passer de la marque « Core / Core V2 » à une marque unique Evx
(nom long possible : EvolutionX), sans casse technique ni perte de crédit.

## 0. Statut d'exécution (mis à jour)

- **Nom retenu** : `Evx` (nom long d'affichage : `EvolutionX`), conformément à
  la recommandation.
- **Vague 1 — faite** : README réécrit (`Evx-GS-Universal` corrigé, crédit
  PongooDev/CoreV2 conservé), textes visibles Boot/Backend en Evx, docs et
  modèles d'issues mis à jour (les liens Core-ServerAssets/Core-Launcher
  externes restent en crédit).
- **Vague 2 — faite avec transition** : `Core.sln` → `Evx.sln` ; sorties
  `Evx.dll`, `EvxClient.dll`, `EvxRedirect.dll` ; workflow CI `EVX_BUILD_NUMBER`
  / `EVX_COMMIT`, release titrée `Evx Build N` (tag `build-N` conservé).
  **Copies de compatibilité** `Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`
  produites par `PostBuildEvent` et jointes à la release pour les launchers
  existants.
- **Vague 3 — non retenue** : dossiers/namespaces internes `Core/`, crédits
  `CoreV2 #...` et identifiants historiques conservés.
- **Non vérifié ici** : build MSVC et boot headless (environnement Linux sans
  MSVC/jeu) ; la CI doit confirmer les 6 fichiers et la bannière Evx.

## 1. Décision de nom proposée

- **Nom court recommandé : `Evx`** — déjà présent dans le dépôt
  (`paindepic/Evx-GS-Universal`) et dans le README (« Evx-GS-Universal »,
  actuellement mal orthographié « Evx-GS-Universak »).
- **Nom long : `EvolutionX`** — utilisable uniquement comme sous-titre ou
  nom d'affichage complet si le propriétaire préfère une marque en toutes
  lettres.
- Règle de nommage proposée :
  - `Evx` pour les binaires, la solution, les dossiers et les textes courts ;
  - `EvolutionX` réservé au README/titres si le nom long est validé ;
  - ne pas mélanger les deux dans un même identifiant technique.
- Si le propriétaire choisit `EvolutionX` comme nom unique, remplacer `Evx`
  par `EvolutionX` dans les phases 1 à 3 (les identifiants très longs sont
  déconseillés pour les DLL).

## 2. Inventaire des références « Core »

Relevé indicatif dans le dépôt : environ 130 fichiers mentionnent
`CoreV2`/`Core V2`/`Core.dll`/`CoreClient`/`CoreRedirect`/`Core.sln`.

| Élément | Emplacement actuel | Visible par le joueur / l'utilisateur | Action proposée |
| --- | --- | --- | --- |
| Nom du dépôt / README | `README.md` titre `Evx-GS-Universak` + lien PongooDev/CoreV2 | Oui | Corriger la faute en `Evx-GS-Universal` ; réécrire la présentation Evx ; garder le crédit à PongooDev/CoreV2 et `LICENSE` |
| Logo / avatar | URL GitHub dans `README.md` | Oui | Remplacer par le logo Evx validé ; garder l'ancien crédit si requis par la licence |
| Solution | `Core.sln` | Développeurs | Vague 2 : `Evx.sln` (garder les projets `Server`, `Client`, `Redirect`) |
| DLL serveur | `Server/Server.vcxproj` → `TargetName=Core` (`Core.dll`) | Oui (launcher, logs) | Vague 2 : `Evx.dll`, après coordination du launcher/injecteur |
| DLL client | `Client/Client.vcxproj` → `CoreClient.dll` | Oui | Vague 2 : `EvxClient.dll` |
| DLL redirect | `Redirect/Redirect.vcxproj` → `CoreRedirect.dll` | Oui | Vague 2 : `EvxRedirect.dll` |
| Workflow CI | `.github/workflows/build.yml` : `Core.sln`, `x64/Release/Core*.dll`, `CORE_BUILD_NUMBER`, `CORE_COMMIT`, release `build-N` | Oui | Vague 2 : noms Evx, chemins et variables `EVX_*`, titres `Evx Build N` ; garder le déclencheur push/main |
| Logs de démarrage | `Server/Boot.cpp` (`Server_log`, `Core V2 startup complete`, `Core V2`), `Log::Initialize(L"Server")` | Oui | Vague 1 : textes visibles `Evx` ; garder les catégories de log internes si des outils les lisent |
| Textes de version | macros `CORE_BUILD_NUMBER` / `CORE_COMMIT` dans `Server/Boot.cpp` et le workflow | Oui (logs) | Vague 2 : `EVX_BUILD_NUMBER` / `EVX_COMMIT`, à changer des deux côtés |
| Documentation | `AGENTS.md`, `docs/agents/*`, `docs/custom-bots/*`, `CHANGELOG.md`, `.claude/skills/*` | Développeurs | Vague 1 : marque Evx dans les titres et textes ; garder les notes historiques et crédits |
| Modèles GitHub | `.github/ISSUE_TEMPLATE/*` | Oui | Vague 2/3 : noms des builds, textes Evx |
| Identifiants internes | dossier `Core/`, namespaces `Core`, `Finder`, `Natives`, `Log`, includes `Core/Public/...`, noms de fonctions/hooks | Non visibles | **Ne pas renommer** dans le rebrand initial : trop de churn et de risque de régression ; renommage optionnel en vague 3 seulement |
| Crédits et historique | liens vers `PongooDev/Core`, `PongooDev/CoreV2`, commentaires historiques, offsets `Core.dll+0x...` dans docs/issues | Oui (attribution) | **Conserver** les liens et crédits ; mettre à jour seulement le nom du produit actuel |

## 3. Principes du rebrand

1. **Séparer marque visible et identifiants techniques.** La première vague
   change uniquement ce que lisent les utilisateurs et développeurs (README,
   textes, logs, docs, métadonnées GitHub) sans casser la compilation ni les
  launchers existants.
2. **Une seule source de vérité par nom.** Un tableau de correspondance
   (`Ancien → Nouveau`) est tenu dans ce document et appliqué aux projets,
   au workflow et aux docs dans le même lot.
3. **Attribution conservée.** Le crédit « basé sur CoreV2 de PongooDev » et
   la licence restent dans le README et `LICENSE`. Un rebrand n'efface pas
   l'historique open source.
4. **Pas de renommage à l'aveugle.** Chaque remplacement est listé et relu ;
   les noms internes du moteur/Unreal et les dossiers `Engine/`,
   `FortniteGame/` ne sont jamais touchés.
5. **CI et build validés avant fusion.** Toute vague qui touche les binaires
   exige un build `Release | x64` propre et un boot headless avant push sur
   `main`, comme le reste du projet.

## 4. Vague 1 — Marque visible sans changement technique

But : les joueurs et le dépôt affichent Evx, sans changer les DLL ni le
fonctionnement.

| # | Tâche | Fichiers | Vérification |
| --- | --- | --- | --- |
| 1.1 | Corriger le titre README `Evx-GS-Universal` et la présentation (Evx / EvolutionX) | `README.md` | Relecture ; crédit PongooDev/CoreV2 conservé |
| 1.2 | Mettre à jour le logo et la description GitHub (dépôt, topics, site) | Réglages GitHub hors dépôt | Contrôle visuel |
| 1.3 | Remplacer « Core V2 » par « Evx » dans les textes visibles des docs (`AGENTS.md`, `docs/agents/*`, `docs/custom-bots/*`, `CHANGELOG.md`, `.claude/skills/*`) | docs uniquement | `grep` de contrôle ; les crédits et liens PongooDev restent |
| 1.4 | Personnaliser les messages de log visibles (`Server/Boot.cpp` : bannière de démarrage, nom du fichier de log si souhaité) | `Server/Boot.cpp` | Boot headless : bannière Evx, aucune régression de log |
| 1.5 | Mettre à jour les modèles d'issues et textes d'aide | `.github/ISSUE_TEMPLATE/*` | Relecture |
| 1.6 | Vérifier que rien n'a changé côté binaires/workflow | `git diff --name-only` | Aucun fichier `.vcxproj`, `.sln`, `.yml` touché |

Livrable : dépôt et documentation à la marque Evx, `Core.dll` /
`CoreClient.dll` / `CoreRedirect.dll` toujours produits comme avant.

## 5. Vague 2 — Binaires, solution et CI aux noms Evx (changement cassant)

But : les livrables s'appellent `Evx.dll`, `EvxClient.dll`, `EvxRedirect.dll`.

Prérequis : le launcher, l'injecteur et le backend qui chargent ou
téléchargent `Core*.dll` doivent accepter les nouveaux noms (ou une copie de
compatibilité doit être fournie). Sans cette coordination, la vague 2 casse
les installations existantes.

| # | Tâche | Fichiers | Vérification |
| --- | --- | --- | --- |
| 2.1 | Renommer `Core.sln` en `Evx.sln` (mettre à jour les guillemets/chemins internes si besoin) | `Core.sln` → `Evx.sln` | Ouverture MSBuild 2022 |
| 2.2 | Changer `TargetName` : `Core` → `Evx`, `CoreClient` → `EvxClient`, `CoreRedirect` → `EvxRedirect` | `Server/Server.vcxproj`, `Client/Client.vcxproj`, `Redirect/Redirect.vcxproj` + `.filters` si chemins | Build `Release | x64` : 3 DLL aux nouveaux noms |
| 2.3 | Adapter le workflow : solution, `FILES`, variables `EVX_BUILD_NUMBER` / `EVX_COMMIT`, bannière de release `Evx Build N` | `.github/workflows/build.yml` | CI sur branche : build et release de test |
| 2.4 | Adapter les macros de build dans `Server/Boot.cpp` (noms `EVX_*`, bannière Evx, log) | `Server/Boot.cpp` | Boot headless : build number et commit Evx affichés |
| 2.5 | Mettre à jour toutes les docs qui nomment les DLL ou la solution (`README`, `AGENTS.md`, `docs/agents/*`, docs custom-bots, modèles d'issues) | docs | `grep` anciens noms ; aucun `Core.dll` actif restant hors crédits/historique |
| 2.6 | Décider de la compatibilité : soit bascule franche (launcher mis à jour), soit copies `Core*.dll` temporaires pendant une release | workflow / doc d'installation | Installation neuve testée |
| 2.7 | Mettre à jour `Runtime/dlls/manifest.json` et les scripts de distribution s'ils existent hors de ce dépôt | dépôt du launcher / dev kit | Le launcher démarre le jeu avec les DLL Evx |

Livrable : release `Evx Build N` avec `Evx.dll`, `EvxClient.dll`,
`EvxRedirect.dll`.

## 6. Vague 3 — Nettoyage interne (optionnel, non bloquant)

À faire seulement si le propriétaire veut un rebrand « 100 % » :

- renommer les dossiers/namespaces internes (`Core/Public` → `Evx/Public`)
  uniquement avec un inventaire complet des includes et des `.vcxproj` ;
- remplacer les commentaires et références restantes à « Core V2 » dans le
  code, sans toucher aux noms Unreal, aux offsets historiques ni aux crédits ;
- renommer les catégories de log ou les anciens noms de fichiers de log
  visibles par les utilisateurs ;
- mettre à jour les badges, workflows secondaires et modèles.

Recommandation : garder cette vague en réserve. Le bénéfice joueur est nul
et le risque de conflit avec les mises à jour venant de l'amont
(PongooDev/CoreV2) est élevé.

## 7. Table de correspondance des noms

| Ancien | Nouveau (Evx) | Variante nom long |
| --- | --- | --- |
| Core / Core V2 / CoreV2 (produit) | Evx | EvolutionX |
| `Core.sln` | `Evx.sln` | `EvolutionX.sln` |
| `Core.dll` | `Evx.dll` | `EvolutionX.dll` |
| `CoreClient.dll` | `EvxClient.dll` | `EvolutionXClient.dll` |
| `CoreRedirect.dll` | `EvxRedirect.dll` | `EvolutionXRedirect.dll` |
| `CORE_BUILD_NUMBER` / `CORE_COMMIT` | `EVX_BUILD_NUMBER` / `EVX_COMMIT` | `EVOLUTIONX_*` |
| Release `build-N` | `Evx Build N` (ou tag conservé) | `EvolutionX Build N` |
| `Server_log_<pid>.txt` (optionnel vague 3) | `Evx_log_<pid>.txt` | `EvolutionX_log_<pid>.txt` |

## 8. Vérifications et rollback

Avant de valider une vague :

1. **Recherche** : lister les occurrences restantes de `CoreV2`, `Core V2`,
   `Core.dll`, `CoreClient`, `CoreRedirect`, `Core.sln` ; chaque reste doit
   être soit un crédit/une référence historique, soit un identifiant interne
   volontairement conservé.
2. **Build** : MSBuild 2022 `Release | x64` : 3 DLL, 0 erreur ; vérifier les
   noms des sorties dans `x64/Release/`.
3. **Boot** : boot headless 10.40 et un build récent : `Server ready`,
   bannière Evx, aucune `[Fatal]`, aucun nouveau `not found`.
4. **CI** : lancer le workflow sur une branche ; vérifier que la release
   téléverse les bons fichiers.
5. **Rollback** : chaque vague est un commit séparé (ou une branche) ; en cas
   de casse, revenir au commit précédent et rétablir les noms `Core*` sans
   toucher aux correctifs fonctionnels.

## 9. Ordre d'exécution conseillé

```text
Vague 1 (README, docs, textes, logs, GitHub)   ← sans risque, à faire d'abord
        ↓ build + boot de contrôle
Vague 2 (Evx.sln, Evx*.dll, workflow, macros)  ← coordination launcher obligatoire
        ↓ build + boot + release de test
Vague 3 (dossiers/namespaces internes)         ← optionnel, plus tard
```

## 10. Décisions prises pour l'exécution

1. Nom unique : **Evx** ; **EvolutionX** comme nom long d'affichage dans le
   README.
2. Release de transition : les binaires `Evx*.dll` sont publiés **avec** des
   copies `Core*.dll` pour les launchers non mis à jour.
3. Vague 3 non retenue : les dossiers/namespaces internes et les références
   historiques `CoreV2 #...` restent tels quels.
