---
date: 2026-12-18
type: note
tags: [evx, backend, connexion]
statut: actif
---

# Connexion au backend Evx

Le serveur Evx et le redirect HTTP envoient les requêtes au backend local Core-Backend / EvolutionX Backend.
Adresse par défaut dans le code : `http://127.0.0.1:5595`, modifiable avec l'argument `-CoreBackend=<url>`.

## Points clés

- `Core/Public/Configuration.h` : `Backend = L"http://127.0.0.1:5595"`.
- `Core/Private/Configuration.cpp` : l'argument `-CoreBackend=...` remplace cette adresse ; le serveur et `CoreRedirect.dll` partagent `Configuration::Get().Backend`.
- `Redirect/HttpRedirect.cpp` : tous les hôtes Epic partent vers le backend (`Redirect: Epic hosts go to <url>` dans le log) ; `Redirect_log_*.txt` montre le résultat de chaque requête.
- Backend local visé par l'utilisateur : `C:\Users\Evolut\Desktop\EvolutionX\EvolutionX Backend` (hors dépôt, non accessible depuis la VM Linux).
- `- [ ] À vérifier :` le backend local écoute bien sur le port **5595** (ou passer le bon port avec `-CoreBackend=http://127.0.0.1:<port>` dans les arguments du serveur/launcher).
- `- [ ] À vérifier :` le launcher CoreV2 pointe vers ce backend (`-CoreBackend` / `-httpproxy`) et le serveur démarre après le backend.
- `- [ ] À vérifier :` dans le panneau admin, `allowedBuilds` accepte **12.41** (sinon message de build refusé, boucle `oauth/token` dans `Redirect_log`).
- `- [ ] À vérifier :` un seul client par compte (deux clients du même compte s'expulsent) et les réglages bots du backend : `Force player AIs` et `Fill players' teams with bots` (`bots.count` = 20 dans Evx force déjà 20 bots même si `Force player AIs` est désactivé).
- Rappel des règles : ne jamais lancer un client Fortnite ni un match complet depuis les agents ; un boot headless utilise un port backend de **test** (jamais 5595).

## Liens

- [[Evx - Gameserver]]
- [[CustomBots - Version 3.0.2]]
- [[2026-12-18 - Controle backend et bots]]
- [[00 Accueil]]

## Sources / Références

- `Core/Public/Configuration.h`, `Core/Private/Configuration.cpp`, `Core/Private/BackendRequest.cpp`
- `Redirect/HttpRedirect.cpp`
- `docs/agents/headless-server-testing.md`
