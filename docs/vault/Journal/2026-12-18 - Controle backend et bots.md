---
date: 2026-12-18
type: journal
tags: [evx, backend, custombots, verification]
statut: actif
---

# 2026-12-18 - Controle backend et bots

Passe de contrôle sur demande de l'utilisateur : relecture des `.md`, base de connaissances Obsidian, connexion au backend local et bots visibles dès la première partie.
Version livrée : **3.0.2** (correctif v3.0.1 de démarrage 12.41 inclus).

## Points clés

- **Fait** : lecture de `AGENTS.md`, `README.md`, docs `custom-bots/01..06`, `TEST_VENDREDI.md`, `PLAN_CUSTOM_BOTS.md`, `docs/agents/` ; comparaison avec les `.md` de CoreV2 (écarts = noms Evx/Core uniquement) ; copie verbatim dans `docs/vault/Sources/CoreV2/`.
- **Fait** : coffre Obsidian créé dans `docs/vault/` (accueil, projets, concepts, journal, sources) — aucun MCP Obsidian n'est connecté dans cette session, donc les notes sont écrites dans le dépôt, prêtes à ouvrir/copier dans le coffre local.
- **Fait** : `bots.count` par défaut 0 → **20** dans `CustomBotsConfig.h`, `bots_config.example.json`, docs 01/README/TEST ; les bots apparaissent dès la première partie sans réglage backend (`SetSettings` impose le nombre et force les bots Phoebe/Core). `0` laisse le panneau/backend décider.
- **Vérifié** : `bash tools/tests/custombots/run_tests.sh` vert (version `3.0.2`, JSON d'exemple valide), `git diff --check` ; compilation MSVC par la CI Windows ; release `v3.0.2` publiée.
- **Non vérifié ici** : backend `C:\Users\Evolut\Desktop\EvolutionX\EvolutionX Backend` (hors VM Linux), port réellement écouté, et comportement en jeu (aucun boot headless ni client Fortnite).
- `- [ ] À vérifier :` port du backend local (5595 par défaut ou `-CoreBackend=http://127.0.0.1:<port>`), `allowedBuilds` avec 12.41, et partie 12.41 avec `Server_log` : `Hook UEngine::Init (FortEngine)`, hold `UEngine::Start`, `Server ready`, puis `CustomBots: ... takes over the native bot ...` et `CustomBots: match summary: v3.0.2 ...`.

## Liens

- [[Connexion au backend Evx]]
- [[CustomBots - Version 3.0.2]]
- [[Evx - Gameserver]]
- [[00 Accueil]]

## Sources / Références

- `CHANGELOG.md` section `[v3.0.2]`
- `docs/custom-bots/TEST_VENDREDI.md` protocole `v3.0.2`
- Logs précédents : `Server_log_3996.txt`, `Redirect_log_9720.txt`, `Redirect_log_13200.txt`
