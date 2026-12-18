---
date: 2026-12-18
type: note
tags: [evx, corev2, methode, epic]
statut: actif
---

# Regles et methode CoreV2

Resumé des règles de `AGENTS.md` (copie Evx de CoreV2, bloc `CLAUDE.md`) pour écrire un gameserver le plus proche possible de celui d'Epic.
La copie verbatim des `.md` CoreV2 est dans [[CoreV2 - copie conforme]].

## Points clés

- **Epic d'abord** : code dans la classe et le fichier d'Epic, avec son nom et sa signature (référence PDB 21.40 + IDA du build).
- **Déclencheur du jeu** : restaurer la fonction strippée appelée par le jeu, ou lier le délégué / timer / callback natif ; pas de boucle de sondage, pas de hook sur du code moteur intact.
- **Données réelles** : résoudre les valeurs au runtime (finders, propriétés réfléchies, acteurs, tags, données de carte) ; le backend répond à partir de l'état réel (comptes, profils, équipes, bans).
- **Ne rien casser** : finders additifs (anciens motifs d'abord), gardes `FindStaticFunction_X()` / `IsAvailable()`, replis ; builds 1.1+ préservés.
- **Sûreté** : ne jamais lancer de client ni de match complet sans accord ; pas de port 5595 pour les tests ; pas de modification `CoreClient.dll` sans accord ; pas de binaires, secrets ni données joueur commités ; pre-commit hook jamais contourné.
- **Preuve avant correction** : symboliser le crash, lire l'IDB/SDK du build, vérifier `Server ready`, `Finder: ... resolved, 0 missing`, `Reflection: ... 0 missing`, aucun `[Fatal]`.
- **Erreurs déjà vues** : voir section 8 de `AGENTS.md` (offset en dur, état répliqué écrit par Core, fonction « restaurée » non strippée, exec partagé, objet non annulé pendant GC, etc.).

## Liens

- [[Evx - Gameserver]]
- [[CustomBots - Version 3.0.2]]
- [[CoreV2 - copie conforme]]
- [[00 Accueil]]

## Sources / Références

- `AGENTS.md` (Evx) et `docs/vault/Sources/CoreV2/AGENTS.md` (CoreV2 verbatim)
- `docs/agents/` (finders, restoring-stripped-functions, reverse-engineering, headless-server-testing, crash-symbolising, building, issues-and-prs, new-build-bringup)
