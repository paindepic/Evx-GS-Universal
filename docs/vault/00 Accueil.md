---
date: 2026-12-18
type: note
tags: [evx, obsidian, index]
statut: actif
---

# Accueil — Coffre Evx / EvolutionX

Base de connaissances du gameserver **Evx (EvolutionX)**, mod de CoreV2, et de son backend local.
Les notes sont reliées entre elles par `[[Liens internes]]` ; les sources CoreV2 sont copiées dans `Sources/CoreV2/`.

## Points clés

- Gameserver : [[Evx - Gameserver]] — cible 1.1+, base CoreV2, trois DLL (`Core.dll`, `CoreClient.dll`, `CoreRedirect.dll`).
- Bots : [[CustomBots - Version 3.0.2]] — 9 états, 28 patterns de build, 15 540 combinaisons, jusqu'à 100 bots ; `bots.count` = 20 par défaut (visibles dès la première partie).
- Backend : [[Connexion au backend Evx]] — `http://127.0.0.1:5595` par défaut, `-CoreBackend=` pour changer, backend local `C:\Users\Evolut\Desktop\EvolutionX\EvolutionX Backend` à vérifier sur le PC.
- Méthode : [[Regles et methode CoreV2]] — code placé comme Epic, déclencheurs du jeu, zéro sondage, finders additifs.
- Sources : [[CoreV2 - copie conforme]] — copie verbatim des `.md` CoreV2 (dont `AGENTS.md`).
- Journal : [[2026-12-18 - Controle backend et bots]].

## Sources / Références

- Dépôt Evx : `https://github.com/paindepic/Evx-GS-Universal`
- Source d'origine : `https://github.com/PongooDev/CoreV2`
- Docs internes : `AGENTS.md`, `docs/custom-bots/`, `docs/agents/`
