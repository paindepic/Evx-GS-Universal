# Checklist — test CustomBots du vendredi (Orlan)

> [!WARNING]
> **Version 3.0.2 — version finale de CustomBots. Rien n'est garanti.**

Manche de référence avec `bots_config.json` par défaut (ou
`bots_config.example.json`), `debug` à `false`. Garder le journal serveur
ouvert pendant toute la manche. Pour chaque échec, noter l'heure, le bot
visible, ce qui était attendu et la ligne de journal correspondante.

1. **Démarrage et chargement de la config**
   - Preuve : ligne `CustomBots: match init (...)` puis une seule ligne de
     chargement (`loaded ...` ou `defaults in use`) ; aucune erreur
     `CustomBots:` dans les 30 premières secondes.
   - À noter si ça rate : message d'erreur, config absente ou invalide,
     nombre de bots spawnés.

2. **Bus, saut et vol plané**
   - Preuve : les bots montent dans le bus, choisissent en priorité les
     grandes villes nommées, sautent au-dessus de leur point visé (toit quand
     le POI en a, sinon sol) et atterrissent dispersés autour du point, puis
     descendent du toit vers le butin ; aucun bot collé à un autre.
   - À noter si ça rate : bot resté dans le bus, saut trop tôt ou trop tard,
     tous les bots sur le même petit coin ou collés, bot bloqué sur un toit ;
     POI et distance approximative.

3. **Loot, coffres et farm**
   - Preuve : les bots vont vers les POI, ouvrent coffres et caisses de
     munitions/matériaux/soins selon leurs besoins, prennent les armes
     meilleures (pompe > fusil > pistolet > pioche, rareté), laissent le
     surplus au sol, abandonnent le butin hors zone ou sous la tempête, et
     récoltent arbres, roches ou murs (total < 250 ou un type < 30) sans
     jamais récolter en combat ni en rotation.
   - À noter si ça rate : coffre ou arme au sol ignoré, bot planté devant un
     objet inutile, bot qui tourne sans récolter, récolte pendant la tempête,
     bot figé ; état visible (LOOT, SEARCH, HARVEST, TravelToPOI).

4. **Tempête, véhicules et sortie**
   - Preuve : dès la tempête ou la zone suivante, les bots courent vers le
     cercle, prennent un véhicule si le trajet est long, puis sortent et
     apparaissent au sol à côté du véhicule.
   - À noter si ça rate : bot qui reste dans la tempête, ne trouve pas de
     véhicule, sort dans un mur, le vide ou sous le véhicule ; ligne
     `leaves its ...` ou `found no ground beside ...`.

5. **Combat par classe, sauts et mouvement**
   - Preuve : pompe à 7-14 m, fusil d'assaut à 25-80 m, pistolet 8-40 m,
     PM 10-32 m, sniper à 55-220 m (recule sous 20 m), lance-roquettes à
     25-70 m (recule sous 6 m) ; aucun tir à travers un mur ; sur cible
     mobile ou en saut, certaines balles ratent sans laser parfait ; les bots
     sautent pendant les échanges (jusqu'à 30 m), se déplacent latéralement
     en changeant de côté souvent, ripostent en environ 0,5 s et ne laissent
     aucun bot ennemi en vue sans riposte ; deux équipes de bots se combattent
     même sans joueur dans la partie.
   - À noter si ça rate : arme tenue, distance approximative, bot qui tire
     trop loin ou ne tire pas, bot immobile ou sans saut en fight, bot ennemi
     ignoré, aucun combat entre bots sans joueur, tirs à travers un obstacle,
     dégâts incohérents.

6. **Sons, impacts et flash**
   - Preuve : chaque tir produit un son et un impact visibles, avec flash de
     bouche ; pas de silence si l'aptitude manque (repli sur le cue par
     défaut).
   - À noter si ça rate : arme silencieuse, impact ou flash absent, ligne
     `sending the default fire cue` ou `impact cue` répétée.

7. **Réaction aux tirs et au bruit**
   - Preuve : un bot sans cible à moins de 25 m d'un tireur se tourne et va
     vers la source ; les pas et constructions proches attirent les bots au
     voisinage ; ligne `hears gunfire` au plus une fois toutes les 2 s par
     source.
   - À noter si ça rate : aucune réaction, réaction à un tir trop lointain,
     bruit ignoré, spam de `hears gunfire`.

8. **Construction par phases et build fight**
   - Preuve : aucun build tant que plus de 50 vivants ; entre 50 et 20,
     murs simples, rampes courtes et remplacements ; sous 20, patterns variés
     (rampe et mur, prise de hauteur, combat en saut, sniper posté, boîte
     rare sous 25 PV, mur au premier tir) ; pas d'escalier infini ; aucune
     ligne de debug par pattern dans le journal.
   - À noter si ça rate : nombre de vivants au tableau des scores, matériaux,
     bot qui ne construit pas, pièces mal posées ou mur qui enferme le bot,
     pattern répété. Essayer `boxEditEnabled: false` si l'édition de mur pose
     problème.

9. **Duos, réanimation et fin de combat**
   - Preuve : les bots en duos partagent équipe et `SquadId`, se regroupent à
     moins de 25 m ; un coéquipier à terre est ranimé si aucun ennemi debout
     n'est à moins de 50 m ; un ennemi à terre est achevé après environ 8 s
     (ou 20 s si un coéquipier peut le ranimer) ; émote seulement dans une
     zone sûre ; noms lisibles et uniques.
   - À noter si ça rate : bot isolé de son duo, réanimation sous le feu,
     ennemi achevé trop vite ou trop tard, émote en plein combat, nom technique.

10. **Soins et retraite critique**
    - Preuve : sous 50 PV, bandage ; sous 35 PV, medkit ; bouclier sous 40,
      petit bouclier puis potion ; sous 40 PV ou sans bouclier avec menace et
      soin disponible, le bot se retire, se couvre et se soigne hors de vue,
      sans se soigner en plein feu.
    - À noter si ça rate : PV et bouclier, objet utilisé, soin commencé sous
      les tirs, bot qui reste immobile ou fuit sans se soigner.

11. **Journal, délégués et fin de manche**
    - Preuve : aucune erreur ou avertissement répété en boucle ; si un
      délégué de tir manque, un seul avertissement puis le balayage des
      munitions prend le relais (pas de spam par tick) ; à la fin, ligne
      `CustomBots: match summary: ...` avec bots, états, temps et reports.
    - À noter si ça rate : toute ligne répétée (copier 2 ou 3 occurrences avec
      les heures), crash ou écran figé, absence de bilan de fin de match.

12. **Rechargement à chaud (optionnel, avant la manche suivante)**
    - Preuve : `cheat reloadbotsconfig` (ou `reloadbots`) confirme le
      rechargement ; un fichier invalide conserve l'ancienne configuration
      avec un message clair.
    - À noter si ça rate : message d'échec, valeurs non prises en compte sans
      rebuild.

13. **Match Chapitre 2 Saison 2 (12.x) — bots natifs Phoebe (pont CustomBots)**
    - Conditions : build 12.x avec bots natifs Phoebe (`BP_Phoebe_Mutator_C`),
      `bots_config.json` avec `enabled: true`, `bots.count` réglé (par défaut
      20, ou 100 pour un match plein), `team.teamSize` à 2, `debug: false`,
      journal serveur ouvert.
    - Preuve au démarrage : ligne `CustomBots: native bridge armed for Epic's
      Phoebe bots (active: CustomBots owns warmup, bus, flight and ground from
      the start)`, puis `CustomBots: native bridge registered <nom>
      (<contrôleur>)` (une fois), puis `CustomBots: bots.count <N> applied ...`
      si `bots.count` est réglé ; aucun paquet de lignes par tick.
    - Preuve prise en main dès le départ : dès l'échauffement, une seule ligne
      `CustomBots: <nom> takes over the native bot <contrôleur> (...)` par bot ;
      sur le bus et au vol, `CustomBots: <nom> jumps from the bus ... (POI
      chosen)` puis la descente vers le POI par `FreeFalling` ; aucun bot ne
      reste muet, ne tremble ni ne se déplace en double (BT Epic arrêté,
      mouvement natif coupé, pas de téléportation).
    - Preuve bus et vol : les bots Phoebe montent dans l'avion, sautent à
      leur heure de saut et atterrissent près de leur POI ; ligne `Battle
      Royale bots: the bus left with <N> native bot(s), CustomBots bridge
      active` au départ du bus, et aucune reprise du BT Epic (aucune ligne de
      rendu du pawn à Epic, même après faille, tremplin, respawn ou
      réanimation). `enabled: false` rend la main au BT de base.
    - Preuve nombre et doublons : le nombre de pawns Phoebe visibles
      correspond à `bots.count` (ou au nombre du panneau si `bots.count` vaut
      0), sans bots Core en double ni dépassement de `maxBots` (100) ; si des
      pawns dépassent le nombre demandé, vérifier une seule ligne `... are
      surplus; Epic's behavior tree drives them` et aucun pilotage double.
    - Preuve équipes : si `team.teamSize` diffère de la playlist, ligne
      `CustomBots: native bots grouped into teams of <N> (...)` et équipes de
      N bots avec `SquadId` cohérent au tableau des scores (duos par défaut).
    - Preuve noms : prénoms lisibles et uniques (aucun `Bot_1`, aucun doublon
      avec les joueurs ou le bot de test), affichés dans le kill feed.
    - Preuve `testbot` : `cheat testbot` fait apparaître un bot Phoebe près du
      joueur avec fusil d'assaut, pompe, soins et 500 matériaux ; il est marqué
      `testbot`, n'est pas retiré comme surplus et reçoit sa ligne `takes over`
      puis tire et riposte après atterrissage.
    - Preuve combat et bruit : les bots Phoebe tirent, infligent des dégâts aux
      joueurs et aux autres bots, réagissent aux tirs et aux pas proches ; si
      un délégué de tir manque sur ce build, un seul avertissement puis le
      balayage des munitions prend le relais (pas de spam par tick).
    - Preuve mort et respawn : à la mort, une seule ligne `hands the native
      bot ... back to Epic's behavior tree (pawn lost)` (ou le traitement de
      mort natif sans blocage du BT) ; au respawn / reconfiguration, le wrapper
      repart proprement et reprend la main au sol avec une nouvelle ligne
      `takes over` ; aucun bot ne reste sans directive ni BT Epic bloqué.
    - Preuve fin de match, rehost et rechargement : à `GetEndGame`, une ligne
      de rendu `(endgame)` par bot puis `CustomBots: match summary: ...` ; un
      nouveau match/rehost réarme le pont proprement ; `reloadbotsconfig` avec
      `enabled: false` rend la main au BT Epic et arrête le tick, puis un
      rechargement avec `enabled: true` relance le tick et reprend les bots au
      sol ; aucun bot ne reste sans directive après rechargement.
    - **v1.12.2 — limite 100 + testbot** : avec 100 bots actifs, `cheat testbot`
      doit soit remplacer un régulier (devenu surplus : une seule ligne
      `... are surplus; Epic's behavior tree drives them`, total piloté ≤ 100),
      soit être refusé avant spawn avec une ligne `testbot refused: ... active
      at the limit ...` ; jamais de pawn sans contrôleur ni de dépassement.
    - **v1.12.2 — BT Epic qui résiste** : si `StopLogic` n'est pas confirmé,
      le bot continue de bouger et de tirer (piloté par Epic), le pont retente
      toutes les 2 s et n'écrit qu'une ligne d'avertissement (`didn't stop after
      two StopLogic requests ... retries every 2 s`) ; pas de bot figé ni de
      spam, et la prise en main arrive dès que l'arrêt est confirmé.
    - **v1.12.2 — respawn** : après la mort d'un bot natif, vérifier que le
      pawn suivant (réutilisé ou recréé) repart avec un BT Epic lancé ou une
      nouvelle prise en main au sol (`takes over`), sans rester sans cerveau ni
      BT ; un surplus ou CustomBots désactivé doit avoir son BT Epic lancé.
    - **v1.12.2 — rechargement et véhicule** : le chargeur se remplit à la fin
      du rechargement (munitions visibles côté joueur et bot) ; en sortant d'un
      véhicule, le bot est bien à côté au sol même si `ServerOnExitVehicle`
      échoue (ligne `exit failed, placed beside`).
    - **v1.12.2 — réanimation duo** : en duos, un bot à terre est ranimé par
      son coéquipier (interaction, barre de réanimation, retour debout) ; en
      vérifier aussi la tempête, les rampes et l'édition de mur sur pawn Phoebe.
    - **v1.12.3 — jamais passif** : observer plusieurs bots Phoebe en combat et
      hors combat ; aucun ne reste immobile sans agir. Vérifier chaque repli :
      cible tuée → le bot change de cible ou repart en chasse/déplacement ;
      cible hors de portée (sniper posté compris) → il s'approche ; cible sans
      ligne de vue → il approche le dernier point connu puis balaie autour
      (ou repart en Hunt/Search/Wander après ~1,25 s) ; arme vide sans réserve
      → pioche/charge au contact ou évasion (700 uu) ; inventaire natif
      indisponible (`CustomBots: native inventory ... missing/null ...` ou
      `using the pawn's held ...`) → arme tenue puis pioche/évasion ;
      cible introuvable → Hunt/Search/Wander ; tempête → il court au cercle
      (seuil 0,75) sauf contact ≤ 600 uu où il se bat, et aucun soin ne
      démarre hors zone.
    - **v1.12.3 — combat Phoebe attendu** : saut en fight (≤ 30 m, cible
      visible), strafe rapide avec changement de côté toutes les 0,30–0,65 s,
      réaction totale ≤ 0,50 s (réaction visuelle + premier tir), mur posé au
      premier tir (ou premier tir + rampe selon la phase), build fight
      (rampe/mur, prise de hauteur), soin à couvert (boîte ou retrait hors
      vue), combat contre joueurs **et** contre autres bots même sans joueur à
      proximité. Noter tout bot qui reste planté, ne strafe pas ou tire après
      plus d'une demi-seconde.
    - **v1.12.3 — accesseurs manquants (12.x)** : sur une variante 12.00/12.10/
      12.21/12.30/12.41, vérifier qu'un accesseur absent ne provoque ni crash
      ni spam : une seule ligne `CustomBots: ... missing ...` par accesseur,
      puis le repli du tableau §0.4 est actif (path following, strafe, saut,
      tir, ADS, rechargement, soin, pioche, pose/édition, sprint, véhicule).
    - **v1.12.3 — variantes 12.x** : cible vérifiée SDK 12.41 ; 12.00/12.10/
      12.21/12.30 couvertes par réflexion/finders et replis (non vérifiées en
      jeu). Indiquer le build exact testé ; aucun offset/nom propre à 12.41
      n'est codé en dur dans le pont.
    - **v1.12.3 — non-régression 10.40** : en match 10.40 (backport + custom
      bots Core), confirmer les mêmes timings, strafes (0,45–1,05 s),
      réactions (somme brute hors plafond natif), sauts et décisions qu'en
      v1.12.2 ; aucune nouvelle ligne d'avertissement d'accesseur native.
    - **v1.12.4 — validité et changement de pawn** : laisser un bot mourir,
      réapparaître ou être remplacé en pleine manche ; aucun RPC, tir ou
      mouvement ne part sur l'ancien pawn, le wrapper repart proprement
      (`takes over` sur le nouveau pawn au sol, `hands ... back (pawn
      changed)` sur l'ancien), aucune ligne de crash/GC. Vérifier aussi un
      contrôleur natif détruit et une cible tuée pendant la perception
      (`UpdateCurrentTarget`, réanimation, tempête).
    - **v1.12.4 — hooks neutres** : lancer un match 12.x avec
      `enabled: false` (ou recharger `enabled: false` en match) : aucun bot
      piloté par CustomBots, aucun `takes over`, aucun délégué CustomBots actif,
      comportement Epic inchangé (noms, inventaire, largage à mort, warmup)
      sans erreur ni spam ; puis `enabled: true` reprend les bots au sol en
      ≤ 1 s. Vérifier les logs de hooks manquants : gardes null/offset, aucun
      crash si un accesseur ou délégué manque.
    - **v1.12.4 — charge 100 bots** : match réel à 100 bots Phoebe (tick 0,20 s,
      `brain.frameBudgetMs` 15 ms). Surveiller le bilan final : `avg`, `max`,
      `deferred reports` et `budget 0` ; aucun dépassement durable, pas de
      frame figée, pas de recherche de cible O(n²) (ciblage fluide même quand
      les 100 bots se voient), aucune avalanche de logs par tick (seulement
      transitions debug si `debug`, résumé 15 s éventuel, bilan final).
      Vérifier `counters` : `storm`, `damage`, `noise ... clamped`,
      `accessors ... warns`, `surplus`, `bt` cohérents ; si `budget > 0`,
      une seule ligne d'avertissement de budget par match.
    - **v1.12.4 — tempête mobile et endgame** : observer la fermeture des
      cercles (déplacement + rétrécissement) : les bots en tempête courent vers
      le cercle vivant, ne restent pas bloqués sur un point fixe dépassé,
      entrent dans le cercle courant puis visent le cercle suivant côté bot ;
      pas de ligne de tempête par bot. À `GetEndGame` : tous les wrappers sont
      rendus (`endgame`), le bilan complet avec `counters` est écrit, le tick
      s'arrête et rien ne bouge/tire après ; rehost/rechargement repart
      proprement.
    - **v1.12.4 — déchargement DLL** : si un chargeur ou `FreeLibrary` tente de
      décharger Core, CoreClient ou CoreRedirect en pleine manche, le module
      reste épinglé (avertissement unique dans le log du module si l'épinglage
      échoue au boot) : ni le serveur ni le client ne doivent sauter dans du
      code démonté ; vérifier les logs de boot et l'absence de crash après
      tentative de déchargement.
    - **v1.12.5 — anti-blocage et déplacement** : en match réel (Phoebe
      natifs et custom bots), observer les bots contre murs, collines, portes,
      baies vitrées et bâtiments : plus aucun bot ne reste plusieurs secondes
      sur un point fixe hors soin/bunker volontaire ; un bot bloqué saute et
      change de côté (~1,5–3 s selon l'état), contourne par un point latéral,
      puis abandonne cible/but avec un court détour et repart.
    - **v1.12.5 — alliés et portes** : plusieurs bots dans un couloir ou une
      porte : pas de paquet qui se pousse ; un bot cède le passage à l'autre
      (priorité au plus petit `BotIndex`, joueur prioritaire), séparation douce
      en marche ; devant une porte avec ennemi en vue, les alliés ne bloquent
      pas la ligne de tir.
    - **v1.12.5 — cibles inaccessibles et combat** : ennemi sur un toit,
      derrière un mur ou hors zone sûre : après ~3,5–5 s sans LOS/progression,
      le bot le marque inaccessible et change de cible ou revient Hunt/Search
      (jamais planté à camper) ; aucun tir sans ligne de vue (hors prise de
      boîte), aucun tir ni dégât sur un coéquipier, pas de rafale à travers un
      allié ; les bots sautent par une fenêtre/ouverture quand c'est possible.
    - **v1.12.5 — non-régression 10.40** : en 10.40 (backport + custom bots),
      vérifier que strafes 0,45–1,05 s, réactions brutes, sauts et décisions
      restent identiques à v1.12.4 ; avec `enabled: false`, comportement
      strictement inchangé.
    - **v1.13.0 — Chapitre 2 S3 (13.40) et S4 (14.30/14.60)** : voir la
      checklist complète dans
      [`docs/C2S3_C2S4_SUPPORT.md`](../C2S3_C2S4_SUPPORT.md) §7 : boot, carte
      Apollo, bus, tempête/phases, butin/coffres/armes/poissons/Flopper/
      mythiques, eau/marées, voitures + carburant, zone Stark/pouvoirs Marvel/
      drones, règles de match, bots natifs et CustomBots (dont véhicules
      `Car`), puis non-régression 10.40 et 12.x.
    - **v1.13.1 — quêtes et créatif 13.40+** : sur 13.40 / 14.x, vérifier que
      les toasts de quête s'affichent (log `HandleQuestUpdated`), que prendre
      un objet créatif avec un GUID de retrait retire bien l'ancien objet, et
      qu'en 10.40 / 12.41 les quêtes et le créatif restent sur l'ancien
      comportement (aucune ligne `HandleQuestUpdated`).
    - **v1.14.0 — remplacement 1:1 (10.40, 12.x, 13.40/14.x)** : avec
      `debug: true` (ou en observant les états), vérifier que chaque bot agit
      selon son état : `STORM` court vers le cercle (même sans
      `ShouldHeadForSafeZone`), `REGROUP` rejoint le coéquipier à terre ou
      éloigné même si un autre coéquipier est proche, `HUNT` poursuit l'ennemi
      vu/mémorisé/entendu, `SEARCH` ouvre le conteneur proche, `LOOT` ramasse
      l'objet voulu, `HARVEST` récolte, `TRAVELTOPOI` rejoint le POI, `WANDER`
      explore ; aucun bot ne reste immobile avec un état `LOOT`/`SEARCH`/
      `HARVEST` alors qu'un exécuteur de priorité inférieure peut agir.
      Vérifier aussi qu'un bot en `REGROUP` ne s'arrête pas pour du loot au
      passage, qu'un bot en `STORM` ne commence pas de soin ni de build, et
      qu'avec `enabled: false` le comportement de base (ordre de base, tempête
      `ShouldHeadForSafeZone`, loot à 15 m) est inchangé.
    - À noter si ça rate : toute ligne `takes over`/`hands ... back` répétée ou
      absente, bot figé ou muet, double mouvement, téléportation, nombre de
      bots différent, équipe incorrecte, crash, boucle d'avertissements, log
      par tick, dépassement de budget durable ou point de tempête figé.

---

## Version 3.0.2 — protocole final de test en jeu d'Orlan (dans l'ordre, court)

> Correctif v3.0.2 : `bots.count` vaut 20 par défaut, donc les bots apparaissent dès la première partie sans réglage du backend ou du panneau admin (`0` laisse le panneau/backend décider) ; le protocole ci-dessous est inchangé, avec la version `3.0.2` attendue dans le bilan. Le correctif v3.0.2 du démarrage serveur packé 12.41 reste inclus.

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : **version finale 3.0.2** (28 patterns,
15 540 combinaisons, 555 variantes par type, 7 modes, 3 rôles ; commandes
`reloadbotsconfig`, `reloadbots`, `testbot` et `cheat botsstatus`). Test
portable final avant ces essais : 100 bots, 1 800 ticks, 180 000 mises à
jour cerveau, cerveau moyen 0,0003 ms/bot, tick moyen 0,0299 ms, p99
0,0730 ms, max 0,1618 ms, budget 15 ms, 0 report ; profils distincts :
boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000 protections
d'équipier et 60 000 casses de pièce ennemie ; places de patterns par rôle :
boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition
553 (72, 52), rush 588 (81, 55) ; 3 300 décisions de contre-construction sur
56 452 décisions engagées (5,84 %), 3 839 décisions de constructions
étendues, 13 177 sélections de contre-construction et 617 de construction
étendue dans la boucle.

1. **Non-régression 10.40 / 12.41 / 13.40 / 14.60** — partie complète avec
   bots actifs, combat, construction et tempête : aucun crash, aucun bot
   figé, aucune boucle de pièces, budget respecté, pas d'avertissement
   d'accesseur nouveau, version `3.0.2` dans le bilan et
   `cheat botsstatus`. À noter : style illisible, premier tir avant les pièces
   du rôle, soin manquant à 40 PV, régression de performance ou plantage.
2. **Combat en construction complet** — cône de contact avant le premier tir,
   fenêtre éditée ouverte puis reposée après un seul tir (0,45 s au plus),
   boîte et soin sous couvert, reprise du tir dès que la ligne revient, aucun
   chargeur gaspillé dans un mur ou un allié, sortie propre en fin d'échange.
   À noter : double tir dans la même fenêtre, pièce laissée ouverte, bot qui
   reste en boîte ou fuit indéfiniment.
3. **Rôles et variation par bot** — boîte prudente (défense préventive, 3–4
   pièces avant tir), cône-édition équilibrée (contact à 700 uu), rush
   agressif (hauteur puis pompe) ; deux bots du même rôle gardent des seuils
   et profils différents mais stables toute la manche. À noter : bots
   identiques ou valeurs hors bornes du rôle.
4. **Sortie de boîte et `ExitCover`** — boîte fermée, santé revenue, hors soin
   et hors critique : le mur avant s'ouvre (`EditWallWindow`) puis le bot
   pousse pour sortir ; hors boîte fermée, `ExitCover` construit un mur devant
   puis un mur latéral avec poussée. À noter : bot coincé, mur non ouvert ou
   mur latéral posé en double.
5. **Équipe et duo** — équipier à terre ou qui se soigne : boîte, mur ou cône
   avant la réanimation ou le soin ; équipier en combat de construction : mur
   côté menace ou cône sans couper la ligne ; pièce ennemie bloquante cassée
   à la pioche ; deux bots en hauteur sur des bords opposés. À noter : bot
   passif, mur dans la ligne de tir, pièce sur l'équipier ou file vidée en
   boucle.
6. **Murs latéraux et techniques avancées** — mur latéral au rechargement, au
   soin et à découvert sans doublon sur les patterns qui en ont déjà un ;
   tunnel, retake hauteur, cônes de protection, matériau tactique selon la
   pression et les stocks réels. À noter : sur-construction, flanc nu,
   matériau non payable choisi.
7. **Constructions étendues** — double rampe en hauteur, rampe et mur latéral
   au rush à découvert, cône-saut, coin de boîte en rechargement, surcroît de
   hauteur au-dessus d'une rampe. À noter : pièce au mauvais niveau, rampe
   avant le cône, plafond de 3 niveaux dépassé.
8. **Contre-constructions et repli sans matériau** — anti-boîte à la pioche,
   anti-tunnel, contre-rampe, anti-cône sur la pièce réelle ; sans matériau
   payable, `CounterRamp` et `AntiTunnel` retombent sur les éditions gratuites
   (`EnemyRampEdit`, `WallWindowEdit`) sans bloquer la file. À noter :
   mauvaise pièce visée, pioche bloquée, arme perdue ou bot immobile sans
   matériau.
9. **Réparation et pièces ennemies** — réparation sous tir uniquement avec un
   matériau payable, sans obstacle entre les yeux et la pièce ; édition ou
   casse des seules pièces `bPlayerPlaced`, équipe conservée après édition.
   À noter : réparation à travers un mur, pièce non joueur éditée ou équipe
   perdue.
10. **Commandes, logs et désactivation** — `cheat botsstatus` (et `<index>`
    ou `<nom>`) montre rôle, portée, pièces avant tir, seuil de soin, mode,
    support d'équipe et protections ; `reloadbotsconfig` et `reloadbots`
    rechargent sans rebuild ; `cheat testbot` et `corecheats` listent les
    commandes ; `enabled: false` ou fin de manche vide file, récolte forcée
    et support d'équipe, et rend la main au BT Epic. À noter : champ manquant,
    ligne à chaque tick, file ou mode resté actif après désactivation.
11. **Points fragiles non branchés à noter** — carburant, pouvoirs Marvel,
    pêche, drones et objectifs 12.x (capture, coffres à temps, zones
    mutantes) restent non simulés ; l'édition de cône/rampe adverse, la
    réparation et la détection intérieur/toit demandent une confirmation en
    jeu réel.

---

## Historique — Bêta v3.0.0-beta.2 — protocole final de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : **version finale bêta, contre-audit de l'audit
final** (28 patterns, 15 540 combinaisons, 7 modes, 3 rôles et 5 commandes
inchangés). Test portable final avant ces essais : 100 bots, 1 800 ticks,
180 000 mises à jour cerveau, cerveau moyen 0,0004 ms/bot, tick moyen
0,0430 ms, p99 0,1426 ms, max 3,0386 ms, budget 15 ms, 0 report ; profils
distincts : boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000 protections
d'équipier et 60 000 casses de pièce ennemie ; places de patterns par rôle :
boîte 359 (59 constructions étendues, 26 contre-constructions), cône-édition
553 (72, 52), rush 588 (81, 55) ; 3 300 décisions de contre-construction sur
56 452 décisions engagées (5,84 %), 3 839 décisions de constructions
étendues, 13 177 sélections de contre-construction et 617 de construction
étendue dans la boucle.

1. **Non-régression 10.40 / 12.41 / 13.40 / 14.60** — partie complète avec
   bots actifs, combat, construction et tempête : aucun crash, aucun bot
   figé, aucune boucle de pièces, budget respecté, pas d'avertissement
   d'accesseur nouveau, version `3.0.0-beta.2` dans le bilan et
   `cheat botsstatus`. À noter : style illisible, premier tir avant les pièces
   du rôle, soin manquant à 40 PV, régression de performance ou plantage.
2. **Combat en construction complet** — cône de contact avant le premier tir,
   fenêtre éditée ouverte puis reposée après un seul tir (0,45 s au plus),
   boîte et soin sous couvert, reprise du tir dès que la ligne revient, aucun
   chargeur gaspillé dans un mur ou un allié, sortie propre en fin d'échange.
   À noter : double tir dans la même fenêtre, pièce laissée ouverte, bot qui
   reste en boîte ou fuit indéfiniment.
3. **Rôles et variation par bot** — boîte prudente (défense préventive, 3–4
   pièces avant tir), cône-édition équilibrée (contact à 700 uu), rush
   agressif (hauteur puis pompe) ; deux bots du même rôle gardent des seuils
   et profils différents mais stables toute la manche. À noter : bots
   identiques ou valeurs hors bornes du rôle.
4. **Sortie de boîte et `ExitCover`** — boîte fermée, santé revenue, hors soin
   et hors critique : le mur avant s'ouvre (`EditWallWindow`) puis le bot
   pousse pour sortir ; hors boîte fermée, `ExitCover` construit un mur devant
   puis un mur latéral avec poussée. À noter : bot coincé, mur non ouvert ou
   mur latéral posé en double.
5. **Équipe et duo** — équipier à terre ou qui se soigne : boîte, mur ou cône
   avant la réanimation ou le soin ; équipier en combat de construction : mur
   côté menace ou cône sans couper la ligne ; pièce ennemie bloquante cassée
   à la pioche ; deux bots en hauteur sur des bords opposés. À noter : bot
   passif, mur dans la ligne de tir, pièce sur l'équipier ou file vidée en
   boucle.
6. **Murs latéraux et techniques avancées** — mur latéral au rechargement, au
   soin et à découvert sans doublon sur les patterns qui en ont déjà un ;
   tunnel, retake hauteur, cônes de protection, matériau tactique selon la
   pression et les stocks réels. À noter : sur-construction, flanc nu,
   matériau non payable choisi.
7. **Constructions étendues** — double rampe en hauteur, rampe et mur latéral
   au rush à découvert, cône-saut, coin de boîte en rechargement, surcroît de
   hauteur au-dessus d'une rampe. À noter : pièce au mauvais niveau, rampe
   avant le cône, plafond de 3 niveaux dépassé.
8. **Contre-constructions et repli sans matériau** — anti-boîte à la pioche,
   anti-tunnel, contre-rampe, anti-cône sur la pièce réelle ; sans matériau
   payable, `CounterRamp` et `AntiTunnel` retombent sur les éditions gratuites
   (`EnemyRampEdit`, `WallWindowEdit`) sans bloquer la file. À noter :
   mauvaise pièce visée, pioche bloquée, arme perdue ou bot immobile sans
   matériau.
9. **Réparation et pièces ennemies** — réparation sous tir uniquement avec un
   matériau payable, sans obstacle entre les yeux et la pièce ; édition ou
   casse des seules pièces `bPlayerPlaced`, équipe conservée après édition.
   À noter : réparation à travers un mur, pièce non joueur éditée ou équipe
   perdue.
10. **Commandes, logs et désactivation** — `cheat botsstatus` (et `<index>`
    ou `<nom>`) montre rôle, portée, pièces avant tir, seuil de soin, mode,
    support d'équipe et protections ; `reloadbotsconfig` et `reloadbots`
    rechargent sans rebuild ; `cheat testbot` et `corecheats` listent les
    commandes ; `enabled: false` ou fin de manche vide file, récolte forcée
    et support d'équipe, et rend la main au BT Epic. À noter : champ manquant,
    ligne à chaque tick, file ou mode resté actif après désactivation.
11. **Points fragiles non branchés à noter** — carburant, pouvoirs Marvel,
    pêche, drones et objectifs 12.x (capture, coffres à temps, zones
    mutantes) restent non simulés ; l'édition de cône/rampe adverse, la
    réparation et la détection intérieur/toit demandent une confirmation en
    jeu réel.

---

## Historique — Bêta v3.0.0-beta.1 — protocole final de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : **version finale bêta**, audit du build fight et
du combat en construction (28 patterns, 15 540 combinaisons, 7 modes, 3 rôles
et 5 commandes inchangés). Test portable final avant ces essais : 100 bots,
1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0003 ms/bot, tick
moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, budget 15 ms, 0 report ;
profils distincts : boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000
protections d'équipier et 60 000 casses de pièce ennemie ; places de patterns
par rôle : boîte 359 (59 constructions étendues, 26 contre-constructions),
cône-édition 553 (72, 52), rush 588 (81, 55) ; 3 300 décisions de
contre-construction sur 56 452 décisions engagées (5,84 %), 3 839 décisions
de constructions étendues, 13 177 sélections de contre-construction et 617 de
construction étendue dans la boucle.

1. **Non-régression 10.40 / 12.41 / 13.40 / 14.60** — partie complète avec
   bots actifs, combat, construction et tempête : aucun crash, aucun bot
   figé, aucune boucle de pièces, budget respecté, pas d'avertissement
   d'accesseur nouveau, version `3.0.0-beta.1` dans le bilan et
   `cheat botsstatus`. À noter : style illisible, premier tir avant les pièces
   du rôle, soin manquant à 40 PV, régression de performance ou plantage.
2. **Combat en construction complet** — cône de contact avant le premier tir,
   fenêtre éditée ouverte puis reposée après un seul tir (0,45 s au plus),
   boîte et soin sous couvert, reprise du tir dès que la ligne revient, aucun
   chargeur gaspillé dans un mur ou un allié, sortie propre en fin d'échange.
   À noter : double tir dans la même fenêtre, pièce laissée ouverte, bot qui
   reste en boîte ou fuit indéfiniment.
3. **Rôles et variation par bot** — boîte prudente (défense préventive, 3–4
   pièces avant tir), cône-édition équilibrée (contact à 700 uu), rush
   agressif (hauteur puis pompe) ; deux bots du même rôle gardent des seuils
   et profils différents mais stables toute la manche. À noter : bots
   identiques ou valeurs hors bornes du rôle.
4. **Sortie de boîte et `ExitCover`** — boîte fermée, santé revenue, hors soin
   et hors critique : le mur avant s'ouvre (`EditWallWindow`) puis le bot
   pousse pour sortir ; hors boîte fermée, `ExitCover` construit un mur devant
   puis un mur latéral avec poussée. À noter : bot coincé, mur non ouvert ou
   mur latéral posé en double.
5. **Équipe et duo** — équipier à terre ou qui se soigne : boîte, mur ou cône
   avant la réanimation ou le soin ; équipier en combat de construction : mur
   côté menace ou cône sans couper la ligne ; pièce ennemie bloquante cassée
   à la pioche ; deux bots en hauteur sur des bords opposés. À noter : bot
   passif, mur dans la ligne de tir, pièce sur l'équipier ou file vidée en
   boucle.
6. **Murs latéraux et techniques avancées** — mur latéral au rechargement, au
   soin et à découvert sans doublon sur les patterns qui en ont déjà un ;
   tunnel, retake hauteur, cônes de protection, matériau tactique selon la
   pression et les stocks réels. À noter : sur-construction, flanc nu,
   matériau non payable choisi.
7. **Constructions étendues** — double rampe en hauteur, rampe et mur latéral
   au rush à découvert, cône-saut, coin de boîte en rechargement, surcroît de
   hauteur au-dessus d'une rampe. À noter : pièce au mauvais niveau, rampe
   avant le cône, plafond de 3 niveaux dépassé.
8. **Contre-constructions et repli sans matériau** — anti-boîte à la pioche,
   anti-tunnel, contre-rampe, anti-cône sur la pièce réelle ; sans matériau
   payable, `CounterRamp` et `AntiTunnel` retombent sur les éditions gratuites
   (`EnemyRampEdit`, `WallWindowEdit`) sans bloquer la file. À noter :
   mauvaise pièce visée, pioche bloquée, arme perdue ou bot immobile sans
   matériau.
9. **Réparation et pièces ennemies** — réparation sous tir uniquement avec un
   matériau payable, sans obstacle entre les yeux et la pièce ; édition ou
   casse des seules pièces `bPlayerPlaced`, équipe conservée après édition.
   À noter : réparation à travers un mur, pièce non joueur éditée ou équipe
   perdue.
10. **Commandes, logs et désactivation** — `cheat botsstatus` (et `<index>`
    ou `<nom>`) montre rôle, portée, pièces avant tir, seuil de soin, mode,
    support d'équipe et protections ; `reloadbotsconfig` et `reloadbots`
    rechargent sans rebuild ; `cheat testbot` et `corecheats` listent les
    commandes ; `enabled: false` ou fin de manche vide file, récolte forcée
    et support d'équipe, et rend la main au BT Epic. À noter : champ manquant,
    ligne à chaque tick, file ou mode resté actif après désactivation.
11. **Points fragiles non branchés à noter** — carburant, pouvoirs Marvel,
    pêche, drones et objectifs 12.x (capture, coffres à temps, zones
    mutantes) restent non simulés ; l'édition de cône/rampe adverse, la
    réparation et la détection intérieur/toit demandent une confirmation en
    jeu réel.

---

## Historique — Bêta v2.12.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : **bibliothèque de patterns étendue et
contre-constructions** (28 patterns, 15 540 combinaisons, 7 modes et 3 rôles
inchangés, mêmes file de poses et commandes). Test portable final avant ces
essais : 100 bots, 1 800 ticks, 180 000 mises à jour cerveau, cerveau moyen
0,0003 ms/bot, tick moyen 0,0314 ms, p99 0,0667 ms, max 0,0992 ms, budget
15 ms, 0 report ; places de patterns dans les styles : boîte 359 (59
constructions étendues, 26 contre-constructions), cône-édition 553 (72, 52),
rush 588 (81, 55) ; 3 300 décisions de contre-construction sur 56 452
décisions engagées (5,84 %), 3 839 décisions de constructions étendues,
13 177 sélections de contre-construction et 617 constructions étendues dans
la boucle.

1. **Double rampe** — ennemi plus haut ou écart de hauteur : un bot dont le
   style contient `DoubleRamp` monte avec deux rampes parallèles ou en
   éventail par niveau, sans dépasser le plafond de 3 niveaux ni poser sur un
   allié. À noter : une seule rampe, pièce à un niveau interdit, rampe dans
   le vide ou sur un coéquipier.
2. **Rampe et mur latéral au rush à découvert** — rush à la pompe ou sous
   feu à découvert : le bot pose la rampe et le mur latéral ensemble, puis
   monte en restant couvert du côté exposé. À noter : flanc nu, mur manquant
   ou rampe posée sans protection.
3. **Cône-saut** — changement de niveau rapide vers un ennemi au-dessus :
   cône puis rampe montent dans l'ordre, le cône restant en dernier dans son
   pas. À noter : rampe avant le cône, cône bloqué par la grille ou bot qui
   reste au sol.
4. **Coin de boîte** — bot en rechargement ou menacé sur un côté exposé :
   deux murs perpendiculaires puis un toit au niveau 1 forment un coin
   protecteur sans boîte complète. À noter : murs parallèles, toit manquant
   ou pièce sur l'ennemi.
5. **Couverture de sortie** — bot sous feu dans une boîte fermée : le mur
   avant s'ouvre (`EditWallWindow`) puis le bot pousse pour sortir ; hors
   boîte fermée, `ExitCover` construit un mur devant puis un mur latéral avec
   poussée ; le style sans `ExitCover` garde l'ouverture de mur existante.
   À noter : bot coincé dans la boîte, mur non posé ou sortie sans couverture.
6. **Surcroît de hauteur** — l'adversaire gagne du terrain au-dessus d'une
   rampe déjà posée : un cône part au-dessus de la rampe avant la suite de
   l'escalade. À noter : cône au mauvais niveau, rampe non prolongée ou bot
   qui redescend.
7. **Anti-boîte** — l'adversaire se ferme derrière un mur ou un toit à
   portée : le bot trace la pièce ennemie réelle, passe à la pioche
   (`BreakEnemyPiece`), la casse en quelques coups puis reprend l'angle ou
   pose un cône. À noter : mauvaise pièce visée, bot qui tire dans le mur,
   pioche bloquée ou arme perdue.
8. **Anti-tunnel** — l'adversaire tunnelise vers le bot : un mur et une
   rampe coupent le tunnel au lieu de reculer, tandis que le style sans
   `AntiTunnel` garde l'édition de mur. À noter : bot passif, tunnel non
   coupé ou pièce posée sur l'adversaire.
9. **Contre-rampe** — l'adversaire monte sur une rampe : cône puis rampe
   passent au-dessus pour reprendre la hauteur, sans attendre l'édition de
   secours. À noter : bot qui reste en contrebas, rampe au même niveau ou
   plafond dépassé.
10. **Anti-cône** — un cône adverse bloque le tir depuis le haut : le bot
    l'édite ou le casse avant de tirer, une fois le geste choisi par la
    recherche d'angle ; le style sans `AntiCone` garde `EnemyConeEdit`. À
    noter : tir dans le cône, cône resté fermé ou mauvais timing de tir.
11. **Variété par rôle et graine** — chaque bot garde 14 à 16 patterns (8
    obligatoires + 6 à 8 optionnels parmi 20) ; les nouveaux types ne sont
    pas tous présents chez tous les bots et se répartissent entre boîte,
    cône-édition et rush (voir les places de styles ci-dessus). À noter :
    tous les bots avec les mêmes cinq nouveaux patterns, style illisible ou
    rôle absent.
12. **Non-régression 10.40 / 12.41 / 13.40 / 14.60** — 28 patterns, 15 540
    combinaisons, 7 modes, file de poses et commandes existantes inchangées ;
    aucun avertissement d'accesseur nouveau, pas de crash ni de bot figé. À
    noter : style illisible, premier tir avant les pièces du rôle, soin
    manquant à 40 PV, régression de performance ou plantage.

---

## Bêta v2.11.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : **équipe, duo et identité de style par bot**
(mêmes 7 modes, 18 patterns, 10 000 combinaisons, mêmes file de poses et
mêmes commandes). Test portable final avant ces essais : 100 bots, 1 800
ticks, 180 000 mises à jour cerveau, cerveau moyen 0,0001 ms/bot, tick moyen
0,0129 ms, p99 0,0180 ms, max 0,0651 ms, 0 report ; profils distincts par
rôle : boîte 24/24, cône-édition 37/37, rush 39/39 ; 120 000 protections
d'équipier (30 000 `protect-mate`, 30 000 `cover-downed`, 30 000
`cover-healing`, 30 000 `high-ground-spread`) et 60 000 casses de pièce
ennemie.

1. **Protection du duo** — l'équipier construit face à un ennemi : le bot
   pose un mur côté menace (ou un cône si le mur couperait la ligne de tir de
   l'équipier ou du bot), sans bloquer son tir ni son déplacement. À noter :
   bot passif, mur dans la ligne de tir de l'équipier, pièce posée sur
   l'équipier, file bloquée ou pièce impossible à poser.
2. **Couverture d'un équipier à terre ou qui se soigne** — menace proche :
   boîte autour de l'équipier avant la réanimation ou le soin ; menace connue
   avec ligne libre : mur côté menace ; menace inconnue : cône sans bloquer la
   ligne. La réanimation et le soin existants reprennent ensuite. À noter :
   réanimation ou soin lancé à découvert, boîte incomplète, bot qui reste
   planté sans geste.
3. **Casser une pièce adverse** — une pièce ennemie gêne le tir de
   l'équipier ou du bot : le bot sélectionne la pièce de l'équipier en
   priorité et la casse à la pioche par la boucle de coups existante (cône,
   rampe ou mur), sans nouvelle arme, puis reprend son combat. À noter :
   mauvaise pièce cassée, bot qui tire dans la pièce, blocage sans fin, arme
   changée ou perdue.
4. **Défense à deux en hauteur** — deux bots de la même équipe montent en
   hauteur : ils ne se marchent pas dessus, prennent des bords opposés, se
   répartissent mur de bord et cône et se couvrent mutuellement. À noter :
   bots superposés, même bord ou même pièce, mur latéral manquant.
5. **Identité de style par bot** — deux bots du même rôle n'engagent plus
   exactement pareil : portée, pièces avant le premier tir et seuil de soin
   varient légèrement et restent dans les bornes du rôle (`Box` 0,82–0,88 /
   3–4 pièces / 49,3–50,7 PV ; `ConeEdit` 0,97–1,03 / 2–3 / 46,0–47,3 PV ;
   `Rush` 1,12–1,18 / 1–2 / 43,5–44,8 PV) ; 40 PV ou sans bouclier restent
   soignés pour tous. À noter : deux bots identiques, valeur hors bornes ou
   qui change en cours de manche pour un même bot.
6. **Lisibilité** — avec `debug: true`, la ligne périodique existante
   `Battle Royale bots: ...` montre `buildstyle`, `engage`, `pieces`, `heal`,
   `buildfight`, `team` et `protections` sans nouvelle ligne ni spam ;
   `cheat botsstatus <index|nom>` affiche les mêmes champs et le nombre de
   protections d'équipier. À noter : champ manquant, phrase de log cassée,
   ligne à chaque tick ou canal supplémentaire.
7. **Non-régression 10.40 / 12.41 / 13.40 / 14.60** — les 7 modes, les 18
   patterns, la file de poses, les décisions de combat de la v2.10.0 et les
   commandes existantes restent identiques ; aucun avertissement d'accesseur
   nouveau, pas de crash ni de bot figé. À noter : style illisible, premier
   tir avant les pièces du rôle, soin manquant à 40 PV, régression de
   performance ou plantage.

---

## Bêta v2.10.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : le **combat en construction par style et les
décisions** (mêmes 7 modes, 18 patterns et 10 000 combinaisons, même file de
poses). Test portable final avant ces essais : 100 bots, 1 800 ticks,
180 000 mises à jour cerveau, tick moyen 0,0108 ms, p99 0,0235 ms, max
0,0499 ms, 0 report ; parts de décisions par style sur 1 800 ticks — boîte
44,0 % de défenses et 16,6 % de soins, cône/édition 24,2 % et 14,3 %, rush
24,1 % et 13,9 % (grille de 15 décisions : 86,7 % / 20,0 %, 60,0 % / 13,3 %,
46,7 % / 6,7 %).

1. **Style lisible** — sur un même échange, le bot prudent (`Box`) engage de
   plus près (0,85 × la portée), pose plus de pièces avant son premier tir
   (3 contre 2 pour `ConeEdit` et 1 pour `Rush`) et prend plus de décisions de
   défense et de soin (seuil de soin précoce 50 PV contre 46,7 et 44,2 PV ;
   40 PV ou sans bouclier restent soignés pour tous). À noter : style
   illisible, premier tir avant les pièces du rôle, soin manquant à 40 PV.
2. **Chercher la ligne de vue** — adversaire abrité ou pièce adverse
   fraîchement posée : le bot ne reste pas planté, il casse la pièce ennemie
   ou retrouve un angle par rampe, mur, cône ou tunnel selon son rôle, sans
   tirer sans ligne de vue. À noter : bot immobile derrière un mur, tir à
   travers une pièce, pièce adverse jamais éditée.
3. **Fenêtre d'attaque** — la fenêtre éditée s'ouvre, un seul tir part dès
   que la ligne et la cadence de l'arme le permettent, puis le mur ou le cône
   se repose aussitôt (ou au bout de 0,45 s sans tir) ; aucun chargeur n'est
   vidé dans un mur ou sur un allié. À noter : rafale dans le mur, mur resté
   ouvert, repos manquant après le tir.
4. **Poursuite en construction** — adversaire qui fuit ou monte : le bot le
   suit par rampe, cône, tunnel ou changement de niveau avec un mur latéral,
   et sort d'une boîte fermée au lieu d'y rester coincé. À noter : bot qui
   regarde fuir, flanc nu, boîte vide sans sortie.
5. **Défense de hauteur** — une fois en hauteur, le bot garde le dessus avec
   cône au-dessus, mur de bord et contre-rampe ; il ne redescend que sous
   pression réelle (gros dégâts, vie critique) ou manque de matériaux (stock
   total sous 30). À noter : descente gratuite au contact, bot qui reste en
   hauteur à sec ou sous gros tirs.
6. **Fin d'échange** — matériaux épuisés, vie basse sans soin, adversaire
   hors de portée ou troisième ennemi à 12 m ou moins : plus aucune pièce ni
   boucle inutile, le bot reprend proprement son action existante (récolte,
   soin, butin, rotation ou objectif). À noter : pièce posée sans matériau,
   file qui continue, bot figé après la sortie.
7. **Robustesse** — aucun geste sans matériau ou cible valide, aucune pièce
   sur un coéquipier, un autre joueur ou un bot, file toujours bornée (8
   descripteurs) et jamais bloquée plus de 0,3 s ; mouvement et butin
   reprennent aussitôt la sortie faite. À noter : pièce sur un joueur, file
   qui gonfle, bot bloqué plus d'un court instant.
8. **Vérification statique et reliquats** — 10.40, 12.41, 13.40, 14.60
   (proxy 14.30) : nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle
   API versionnée, 18 patterns et 10 000 combinaisons toujours comptés ;
   refaire aussi les points des bêtas v2.9.0 à v2.6.0 (tunnel, boîte, retake,
   cônes, murs latéraux, matériau tactique, rampes orientées, édition et
   repose, réparation, fin d'échange, boucle, butin, POI, Phoebe, bilan).

---

## Bêta v2.9.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : les **techniques avancées de build** (mêmes 7 modes,
18 patterns et 10 000 combinaisons, même file de poses).

1. **Tunnel** — le style rush, sous le feu et hors intérieur, avance avec les
   deux murs latéraux, le toit, le mur et la rampe avant, sans pièce dans le
   vide, dans un allié ou au-delà de 3 niveaux. À noter : flanc exposé, pièce
   manquante, tunnel en intérieur.
2. **Box fight** — la boîte se ferme avec 4 murs et un toit (cône ou toit
   plat, sol existant, ni rampe ni plancher), la fenêtre s'ouvre pour tirer
   puis se repose, et le bot sort par le mur avant en poussant quand la santé
   revient. À noter : boîte sans toit, bot enfermé, sortie sans édition.
3. **Retake hauteur** — sur un ennemi au-dessus, le bot pose rampe, mur,
   cône sous les pieds et cône au-dessus de la tête sous le plafond, monte au
   rythme prévu (0,10 s au fusil, 0,14 s à la pompe) puis reprend le tir.
   À noter : rampe au-delà du plafond, cône manquant, bot figé en hauteur.
4. **Cônes de protection** — quand l'ennemi est plus haut ou que les tirs
   viennent du haut, le cône au-dessus de la tête part avant le tir, la
   gâchette reste retenue pendant la pose, puis le tir repart dès que la ligne
   est libre. À noter : tir avant le cône, cône sans effet, bot qui ne tire
   plus.
5. **Murs latéraux** — le côté exposé est couvert par un mur latéral pendant
   un rechargement, pendant le soin en boîte et lors d'un déplacement à
   découvert. À noter : mur du mauvais côté, mur pendant le tunnel ou le
   retake, côté exposé nu.
6. **Matériau tactique** — en échange rapide le bot garde le bois ; sur gros
   dégâts ou pièce à 60 PV ou moins il prend le métal, sinon la brique,
   sinon le seul bois payable, sans jamais choisir un stock sous le coût.
   À noter : matériau absent choisi, bois rare non remplacé, mauvaise pièce
   après un gros coup.
7. **Vérification statique et reliquats** — 10.40, 12.41, 13.40, 14.60
   (proxy 14.30) : nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle
   API versionnée ; refaire aussi les points des bêtas v2.8.0 à v2.6.0
   (rampes orientées, mur et cône, édition et repose, réparation, fin
   d'échange, boucle, butin, POI, Phoebe, bilan).

---

## Bêta v2.8.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : le **buildfight durci** (timings, styles, soins,
fin d'échange).

1. **Rampes orientées** — un bot qui monte pose ses rampes dans les quatre
   orientations (avant, droite, arrière, gauche), au bon niveau, sans pièce
   dans le vide, dans un allié ou au-delà de 3 niveaux. À noter : rampe
   flottante, pièce traversant un coéquipier, montée au-delà du plafond.
2. **Mur et cône** — un mur ou un cône bloque la ligne puis une fenêtre
   s'ouvre et la pièce est reposée ; au contact, le cône sur l'ennemi ou sur
   soi part avant le tir. À noter : mur sans sol, cône dans un allié, cône
   manquant, fenêtre jamais reposée.
3. **Boîte de retraite** — sous le feu, le style boîte pose sa boîte et tire
   depuis ; à 40 PV ou sans bouclier avec un soin et du bois, le bot se met en
   boîte, se soigne, puis revient au combat sans fuir indéfiniment. À noter :
   bot qui fuit sans fin, boîte sans toit, soin à découvert, ennemi abandonné
   à portée.
4. **Édition de son mur et du mur adverse** — le bot ouvre une fenêtre dans
   son propre mur ou son cône, tire, puis repose la pièce avant le tir
   suivant ; contre une pièce adverse qui rush, il l'édite au lieu de
   reculer. À noter : pièce non reposée, édition en boucle, mur adverse
   ignoré.
5. **Réparation** — une pièce alliée fissurée sous tir est réparée avec un
   matériau payable, sans couper le tir ni le déplacement. À noter :
   réparation sans matériau, bot figé, pièce ennemie réparée.
6. **Cône avant tir** — au contact (≤ 300 uu), le cône sur l'ennemi ou sur soi
   part avant la première salve, retenté après 2 s ou au-delà de 420 uu. À
   noter : tir avant le cône, cône posé deux fois, bot qui reste sans tirer.
7. **Hauteur au fusil** — au fusil ou au sniper, le bot pose une rampe, monte
   jusqu'à 3 niveaux, reprend le tir dès que la ligne revient et redescend au
   contact pour finir à la pompe ; le style rush monte aussi à la pompe puis
   redescend. En intérieur ou sous un toit, murs, plafond et cônes seulement.
   À noter : rampe en intérieur, bot figé en hauteur, tir jamais repris.
8. **Fin d'échange** — ennemi mort, fui ou hors de portée : la file se vide,
   les actions de buildfight s'arrêtent, plus aucune pièce n'est posée et le
   bot reprend le butin, la rotation ou l'objectif de manche. À noter : pièce
   posée après le combat, bot qui reste en mode buildfight, butin ou rotation
   bloqués.
9. **Vérification statique** — 10.40, 12.41, 13.40, 14.60 (proxy 14.30) :
   nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle API versionnée ;
   refaire aussi les points des bêtas v2.7.0 et v2.6.0 (boucle, patterns,
   édition, butin, POI, Phoebe, bilan).

---

## Bêta v2.7.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : le **buildfight en combat rapproché**.

1. **Boucle de buildfight** — un bot au fusil qui voit un ennemi à portée
   enchaîne tir, construction, saut ou strafe, puis reprend le tir dès que
   la ligne revient ; une pièce ne le fige jamais et ne coupe jamais sa
   rafale. À la pompe, il rush, saute et tire par courtes salves ; au fusil,
   il pose une rampe et tire depuis le haut. À noter : bot figé pendant une
   construction, rafale annulée, cible oubliée.
2. **Défense sous feu** — touché par le même ennemi, le bot pose un mur ou
   une rampe entre eux, saute derrière, strafe, se soigne ou se replace à
   40 PV ou moins ou sans bouclier, et remet la pièce dès qu'elle est
   fissurée ou détruite. Il ne reste jamais immobile sous le feu. À noter :
   bot debout sous les tirs, pièce détruite non remplacée, soin sans couvert.
3. **Hauteur et replacement** — au fusil, le bot monte une rampe pour
   prendre la hauteur, plafonne à 3 niveaux, se replace sur le côté ou
   derrière l'ennemi et redescend au contact pour finir à la pompe. En
   intérieur ou sous un toit, il n'utilise que murs, plafond et cônes. À
   noter : rampe en intérieur, montée au-delà du plafond, bot bloqué en
   hauteur.
4. **Édition pour tirer** — le bot ouvre une fenêtre dans son mur ou son
   cône, tire dès que la ligne s'ouvre, puis repose la pièce pleine ; il
   tente aussi d'éditer un mur, une rampe ou un cône adverse pour ouvrir son
   angle. À noter : fenêtre jamais reposée, édition qui se répète en boucle,
   mur adverse ignoré.
5. **Cône et anti-rush** — au contact, un cône part sur l'ennemi ou sur le
   bot avant le premier tir (retenté après 2 s) ; face à une rampe, un cône
   ou un mur adverse de rush, le bot l'édite ou le casse au lieu de reculer.
   À noter : tir avant le cône, bot qui recule devant le rush, pièce
   adverse intacte.
6. **Décision et non-régression** — le mode change bien selon distance,
   PV, bouclier, matériaux, arme tenue, temps depuis le dernier tir et style ;
   aucun tir sans ligne de vue, sans arme ou sur un allié ; seuils de
   retraite à 40 PV ou sans bouclier respectés ; `match summary` et
   `cheat botsstatus` restent lisibles sans spam. À noter : mode incohérent,
   tir sur un allié, bot passif sans ligne de vue, logs répétés.
7. **Vérification statique** — 10.40, 12.41, 13.40, 14.60 (proxy 14.30) :
   nouveaux chemins sous `WITH_SERVER_CODE`, aucune nouvelle API versionnée ;
   refaire aussi les points des bêtas v2.6.0 et v2.1.0 (patterns, rush pompe,
   édition, butin, POI, Phoebe, bilan).

---

## Bêta v2.6.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Objectif : les **patterns de build** et le **build fight**.

1. **Rush rampe-mur-rampe** — un bot à la pompe monte en enchaînant rampe,
   mur et rampe, sans dépasser 3 niveaux (1 152 uu), puis s'arrête et tire
   dès que l'ennemi est en dessous et visible. À noter : rampe dans le vide,
   montée sans fin, bot bloqué au sommet, mur manquant.
2. **Double mur-rampe et ralentissement** — au contact ou sous tir, un mur
   monte entre le bot et l'ennemi, suivi d'une rampe latérale ; aucun mur
   dans un allié, aucune pièce sans support. À noter : mur dans un
   coéquipier, rampe latérale dans le décor ou en travers du passage.
3. **Tour, plafond, plancher et cônes** — ennemi surélevé : plafond
   au-dessus du bot ou tour (mur, rampe, plancher, mur) ; toit ou pente :
   plancher sous soi ; contact : cône sur l'ennemi ou cône sur soi ; le cône
   arrive toujours après les murs. À noter : pièce flottante, cône avant les
   murs, plancher sous un allié.
4. **Boîte de retraite et styles variés** — à 40 PV ou sans bouclier, le bot
   pose 4 murs puis une rampe ou un cône ; deux bots côte à côte n'ont pas le
   même ordre ni le même enchaînement de patterns. À noter : boîte
   incomplète, bot enfermé sans issue, patterns identiques d'un bot à l'autre.
5. **Édition, repose et réparation** — un mur plein entre le bot et l'ennemi
   s'édite en fenêtre ou triangle pour tirer ; touché, le bot repose
   immédiatement le mur plein ; un cône ou une rampe adverse bloquant est
   édité ou retiré ; une pièce fissurée proche est réparée sous tir. À noter :
   mur édité jamais reposé, réparation sans matériaux, pièce ennemie non
   touchée, oscillation édition/repose.
6. **Matériaux et budget** — bois utilisé en priorité ; avec moins de 30
   pièces de bois, le bot passe à la pierre ou au métal, sinon construit avec
   ce qu'il reste ou reste au sol ; `match summary` et
   `cheat botsstatus` restent lisibles en une ligne, sans spam. À noter :
   construction sans matériaux, pattern impossible à payer, spam de logs.

---

## Bêta v2.5.0 — protocole de test en jeu d'Orlan (dans l'ordre, court)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert. Les logs détaillés restent désactivés ; le bilan de fin et
`cheat botsstatus` donnent les preuves.

1. **Rush pompe** — un bot armé d'une pompe ferme la distance, construit
   rampe/mur, saute et tire à portée courte sans toucher un allié ; aucun tir
   sans ligne de vue. À noter : bot immobile, tir dans un allié ou mur.
2. **Prise en main dès le bus** — en 12.41+ (Phoebe) et 10.40, les bots
   montent dans le bus, sautent vers un POI nommé, atterrissent dispersés et
   obéissent au cerveau dès l'échauffement ; `enabled: false` rend la main au
   comportement de base. À noter : bot resté dans le bus ou muet.
3. **Butin et matériaux** — coffres/caisses ouverts, ordre arme > munitions >
   soins > boucliers > matériaux > objet de saison, surplus laissé au sol,
   récolte seulement hors combat et hors rotation (total < 250 ou type < 30),
   matériaux pour construire. À noter : objet inutile ramassé, bot bloqué.
4. **Fin de manche et véhicules** — rotation vers le prochain cercle avec
   véhicule si long trajet, sortie sur sol sûr (jamais dans l'eau profonde),
   abandon après 2 s bloqué ; dernier cercle tenu avec balayage des angles et
   défense ; `match summary` lisible avec version, graine, durée, bots,
   objectifs, kills, constructions, morts tempête et gagnant. À noter :
   véhicule cassé sous le bot, bot qui reste dedans ou dans la tempête.
5. **Gameplay de saison** — objectif de manche suivi (toast max 12 par
   manche, marqué dans le bilan), pièges sur rush ou retraite, explosifs
   seulement à zone dégagée, poissons curatifs en 12.41, boss MANG chassés
   selon la config ; rien n'est simulé si le SDK ne l'expose pas (pêche,
   drones, pouvoirs Marvel, carburant). À noter : piège sur classe inconnue,
   tir explosif dans un allié.
6. **Spectateur et fin de manche** — blessé par la tempête puis mort, le bot
   spectate un coéquipier vivant, sinon le dernier joueur ou bot vivant,
   jusqu'à la fin ; la manche se termine proprement (bilan, menu ou rehost)
   sans bot bloqué. Tester aussi `cheat botsstatus` et
   `cheat botsstatus <index | nom>` : une seule ligne de réponse, sans spam.

---

## Bêta v2.4.0 — protocole de test en jeu d'Orlan (dans l'ordre)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert ; refaire aussi les points de la bêta v2.3.0 ci-dessous.

1. **Objectif de manche** — résultat attendu : chaque bot suit un objectif
   (éliminations, dégâts, ramassage, coffres, tempête évitée ou POI nommé)
   visible dans ses états (`HUNT`, `LOOT`, `SEARCH`, `TRAVELTOPOI`, `STORM`)
   sans bloquer le combat ni la tempête ; à l'accomplissement, une ligne
   `CustomBots: <bot> completed its <objectif> objective` apparaît (max 12
   par manche) et le bilan contient `objectives X/Y` et `objectives [détail]`.
   À noter : objectif impossible à voir, spam de toasts, compteur incohérent.
2. **Priorité de ramassage** — résultat attendu : à besoin égal, un bot prend
   une arme avant des munitions, des munitions avant un soin, un soin avant un
   bouclier, un bouclier avant des matériaux, des matériaux avant un gadget de
   saison, et ouvre coffres/caisses quand ils sont utiles. À noter : gadget
   prioritaire sur une arme ou un soin manquant.
3. **Pièges et explosifs** — résultat attendu : un piège est posé sur un
   ennemi qui rush à moins de 9 m ou pour couvrir une retraite sous 40 PV
   (portée 1,5 ×) ; un lance-roquettes/lance-grenades ne tire pas à moins de
   6 m ni si un coéquipier est à moins de 5 m de l'impact ; aucun dégât allié.
   À noter : piège sur classe inconnue, tir explosif dans un allié.
4. **Tempête et spectateur** — résultat attendu : un bot pris dans la tempête
   subit les dégâts puis meurt ; mort par tempête, chute ou bot, il spectate
   un coéquipier vivant, sinon le dernier joueur ou bot vivant, jusqu'à la fin
   de la manche, sans bloquer la fin de manche ni le bilan. À noter : bot
   figé, spectateur qui s'arrête avant la fin, manche qui ne se termine pas.
5. **Saisons 12.x / 13.40 / 14.60** — résultat attendu : poissons curatifs
   utilisés comme soins en 12.41 ; pièges de glace/fumée/rebond et piège de
   saut posés s'ils exposent une classe floor/wall/ceiling ; aucun lancement
   simulé de pêche, drone, pouvoir Marvel ou objectif de map 12.x absent du
   SDK ; boss MANG chassés comme avant sur 12.41+.
6. **Carburant et pouvoirs (décisions pures)** — vérifier par le test
   portable uniquement : `ShouldRefuelBeforeTrip` / `FuelNeededForTrip` et
   `ShouldUseFrontalPower` ; en jeu, aucun ravitaillement ni pouvoir n'est
   déclenché tant qu'une API SDK n'est pas exposée.
7. **Bilan, fin de manche et rehost** — résultat attendu : `match summary`
   contient objectifs, compteurs et gagnant ; retour au menu ou relance sans
   crash ni spam, aucun bot bloqué en fin de manche.
8. **Non-régression** — refaire les points v2.3.0, v2.2.0 et v2.1.0 ;
   `enabled: false` inchangé ; aucun registre ou cheat nouveau ; tick moyen
   sous 0,05 ms pour 99 bots.

---

## Bêta v2.3.0 — protocole de test en jeu d'Orlan (dans l'ordre)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert ; refaire aussi les points de la bêta v2.2.0 ci-dessous.

1. **Next circle et priorité tempête** — résultat attendu : un bot hors du
   cercle suivant tamponné part à temps (trajet + 15 s de réserve), jamais
   ne traverse un mur de tempête pour un ennemi ou un butin, abandonne une
   cible entrée dans la tempête et coupe le rush pompe dans la tempête ; un
   bot blessé encore en zone sûre prend un soin ou un bouclier avant de
   repartir. À noter : bot en retard, bot qui tire dans la tempête, soin
   annulé par la rotation.
2. **Dernier cercle** — résultat attendu : les bots tiennent une position
   (couvert, arbre, rocher, bâtiment ou tarp), balayent les angles à ±70° au
   lieu de courir en rond, et ne se déplacent que pour le cercle suivant ou
   le combat ; défense posée sur ennemi visible à portée et matériaux, jamais
   en rotation ; retraite critique avant duel (seuils 60 PV / 30 bouclier).
   À noter : bot qui tourne en rond, aucun balayage, mur posé en rotation.
3. **Véhicules** — résultat attendu : véhicule pris pour une rotation > 200 m
   ou une chasse > 80 m, priorité Quadcrasher > voiture (13.40+) >
   Driftboard > Baller > Motorboat sur l'eau uniquement ; conduite vers la
   zone ou l'ennemi, physique relancée après un contact, braquage latéral
   après 0,75 s de blocage, sortie et marche à pied après 2 s sans 200 uu de
   progression ; sortie sur sol dégagé à ±350 uu, jamais dans l'eau profonde
   ni dans une fosse (attente 0,5 s et nouvel essai), aucun bot bloqué après
   la descente. À noter : bateau choisi à terre en 13.40/14.x, pawn déposé
   sous l'eau, bot coincé dans un véhicule ou après sortie.
4. **Combat et équipes en fin de partie** — résultat attendu : dans les
   petits cercles, couvert, murs/boîte/rampe et soins avant de reprendre le
   duel ; rush pompe agressif seulement hors tempête ; un duo reste groupé
   (rayon resserré 1400 uu), réanime dès que la zone et l'absence d'ennemi
   proche le permettent, partage un soin ou des munitions (pickup au sol) et
   ne construit jamais dans la même case que son coéquipier. À noter : duo
   séparé, soin/munitions jamais partagés, tarp superposé, réanimation dans
   la tempête.
5. **Fin de manche propre** — résultat attendu : le dernier bot ou la
   dernière équipe gagne clairement, le dernier bot ne reste pas passif ni
   à tourner en rond, et `match summary` reste cohérent : `alive X, kills Y,
   builds Z, storm deaths W`, avec `, winner <nom>` quand un gagnant est
   enregistré. À noter : gagnant absent ou différent du tableau des scores,
   compteurs incohérents, bot passif.
6. **Vérification statique et non-régression** — 10.40, 12.41, 13.40,
   14.60 (proxy 14.30) : les nouveaux chemins sont sous
   `#if WITH_SERVER_CODE` côté contrôleur, aucune nouvelle API versionnée ;
   aucune API de glissade ni potion de vitesse distincte sur ces builds
   (sprint/saut et soins/boucliers existants). Refaire les points v2.2.0 et
   v2.1.0 (rush pompe, rampes, butin, POI, Phoebe, bilan).

---

## Bêta v2.2.0 — protocole de test en jeu d'Orlan (dans l'ordre)

Builds exacts : **10.40**, **12.41**, **13.40**, **14.60**, puis **14.30**
s'il est disponible. `bots_config.json` par défaut (`debug: false`), journal
serveur ouvert ; refaire aussi les points de la bêta v2.1.0 ci-dessous.

1. **Arsenal et munitions** — résultat attendu : chaque bot porte une pompe
   en priorité (puis fusil, pistolet, pioche), garde une réserve de
   munitions par arme, laisse le surplus au sol, recharge sa pompe vide avant
   de rush ou de changer d'arme, et ne rush qu'avec une pompe chargée ; un
   fusil commun ne remplace pas une pompe. À noter : arme tenue, stock de
   munitions, rush lancé pompe vide, arme inutile ramassée.
2. **Matériaux et build fight** — résultat attendu : récolte quand le total
   passe sous 250 ou qu'un type passe sous 30, jamais en combat ni en
   rotation ; consommation visible sur les rampes, murs et planchers ; si la
   prochaine pièce n'est pas payable, le bot arrête de construire et se bat
   au sol, puis retourne récolter au calme. À noter : matériaux avant/après,
   pièce posée sans matériaux, bot immobile à sec.
3. **Butin et tempête** — résultat attendu : coffres et caisses ouverts selon
   les besoins (munitions par classe, matériaux bas, soins, meilleure arme),
   butin pris vite au début et entre deux combats, aucun bot planté devant un
   objet inutile, butin hors zone ou sous la tempête abandonné. À noter :
   objet utile ignoré, objet inutile ramassé, bot figé sur un coffre.
4. **POI, toit et dispersion** — résultat attendu : les grandes villes
   nommées sont choisies en priorité, moins de bots dans les petits coins ;
   atterrissage sur le toit quand le POI en a (environ 7 fois sur 10) puis
   passage à l'intérieur/au butin, sinon au sol ; bots dispersés, aucun collé
   à un autre ; stagnation 1,5 / 2 / 2,5 s puis cible abandonnée après 3,5 à
   5 s, portes et ouvertures franchies. À noter : POI, toit ou sol, bots
   empilés, bot bloqué plus de 5 s.
5. **Escouade en rush** — résultat attendu : en duo, le coéquipier le plus
   proche suit l'attaquant à distance de soutien, sur un angle différent
   (face/flanc/hauteur), du côté opposé, sans partager la même rampe ni la
   même case de construction ; en fin de combat, les deux se regroupent et se
   soignent. À noter : les deux sur le même angle ou la même rampe, suiveur
   qui bloque l'attaquant, duo qui ne se regroupe pas.
6. **Non-régression** — résultat attendu : les points de la bêta v2.1.0
   (prise en main Phoebe, rush pompe, rampes, combat rapproché, bilan,
   variantes 10.40/12.41/13.40/14.60) restent conformes.

---

## Bêta v2.1.0 — protocole de test en jeu d'Orlan (dans l'ordre)

Builds exacts à tester : **10.40**, **12.41**, **13.40**, **14.60**, puis
**14.30** s'il est disponible. `bots_config.json` par défaut (`debug: false`),
journal serveur ouvert ; dérouler les points dans cet ordre.

1. **Boot** (chaque build) — résultat attendu : le serveur démarre sans crash
   ni spam ; une seule ligne par capacité absente ; aucune erreur
   `CustomBots:`.
2. **Entrée en match et prise en main Phoebe** — résultat attendu : bus,
   carte, saut et atterrissage. Sur 10.40, chaque bot est piloté par son
   CustomBot de bout en bout ; sur 12.x / 13.40 / 14.x (bots Phoebe), le
   CustomBot prend le pawn dès l'échauffement et le garde sur le bus, le vol,
   la chute et le parachute jusqu'à l'atterrissage vers le POI ; le BT Epic ne
   redémarre jamais (aucune reprise après faille, tremplin, respawn ou
   réanimation) ; `enabled: false` rend la main au BT de base ; aucun bot muet,
   aucun doublon de pawn.
3. **Vraie sensation de joueurs** — résultat attendu : réaction ≤ 0,5 s,
   strafes et sauts (≤ 30 m), **rush au fusil à pompe sur les joueurs comme
   sur les autres bots** (pompe en main, avance sans hésiter, tir à portée),
   **rampes de rush enchaînées rampe + mur + plancher sans dépasser la
   hauteur max du build**, **attaque de face ou de flanc / par-dessus selon
   le couvert et la hauteur** avec des choix différents selon le bot et
   l'engagement, mur au premier tir, édition de mur allié ou adverse à courte
   portée, build fight et prise de hauteur, changements d'arme, rechargements,
   soins à couvert, retraite sous 40 PV ou sans bouclier, aucun tir sans ligne
   de vue ni sur un allié (même pendant le rush), cibles mobiles ratées,
   combats entre bots même sans joueur, aucun bot planté plus de quelques
   secondes.
4. **Un seul cerveau / aucun doublon** — résultat attendu : un bot touché ne
   pose pas deux murs (base + CustomBots) ; un bot qui se soigne ne pose pas
   de boîte de base en plus ; à l'arrivée sur un marqueur d'escouade, pas de
   loot opportuniste de base hors état `Loot`/`Search` ; sur les builds Phoebe,
   aucune ligne de rendu du pawn à Epic et aucun BT Epic relancé (échauffement,
   bus, faille, tremplin, respawn ou réanimation), aucun double mouvement.
5. **Rampes de rush et hauteur** — résultat attendu : un bot qui rush avec
   une pompe construit des rampes continues (rampe + mur + plancher) vers
   l'ennemi, s'arrête de monter au plafond (`maxRampFloors`, 3 niveaux max) ou
   à la hauteur de la cible, puis engage ; aucun escalier infini, aucune pièce
   au-dessus de la limite ; à noter si ça rate : niveau de la rampe, matériaux,
   cible en contrebas ou couverte.
5. **Bilan de match** — résultat attendu : une ligne
   `CustomBots: match summary: ...` avec `alive X, kills Y, builds Z, storm
   deaths W, storm ...` ; nombres cohérents avec le tableau des scores et les
   constructions visibles ; charge du tick de l'ordre de quelques
   microsecondes par bot (budget 15 ms, 0 dépassement).
6. **Variété d'une manche à l'autre** — résultat attendu : après relance
   d'une manche, mêmes prénoms mais patterns de construction et choix
   d'engagement différents (pas les mêmes murs/rampes ni les mêmes
   trajectoires).
7. **10.40** — résultat attendu : toutes les mécaniques déjà livrées (butin,
   armes 10.40, pièges, véhicules, quêtes, tempête, spectateur, autohost,
   rehost) + CustomBots sans doublon ; aucune nouvelle ligne d'avertissement.
8. **12.41 (12.x)** — résultat attendu : pont Phoebe (bus/vol, inventaire
   natif, équipes, respawn, rechargement, véhicule, tempête mobile, endgame,
   mutateurs, objectifs de quête) ; `enabled: false` rend la main au BT Epic ;
   nombre de pawns pilotés = nombre de bots vivants affichés.
9. **13.40** — résultat attendu : carte Apollo, bus, tempête, eau et marées,
   POI, coffres, armes, poissons/Flopper/mythiques, voitures et carburant
   (montée et sortie d'un `Car`), zone Stark, pouvoirs Marvel, drones, règles
   de match, ramassage via `ServerHandlePickupInfo`, supply drops et indicated
   actors, RPC mutateur avec payload, toasts `HandleQuestUpdated`, retrait
   créatif par `ItemToRemoveGuid`.
10. **14.60 (proxy 14.30)** — résultat attendu : mêmes points que 13.40, en
    notant tout écart (noms/signatures non vérifiés faute de SDK public).
11. **14.30 (si disponible)** — résultat attendu : même passe rapide,
    notamment `ClientNotifyMatchEntered` (structure), mutateur avec payload et
    bot en voiture.
12. **Non-régression et stabilité** — résultat attendu : retour au menu puis
    relance d'une manche sans crash ni spam ; `enabled: false` strictement
    inchangé ; aucun bot fantôme ou muet ; nombre de bots pilotés = bots
    vivants affichés ; 100 bots + `testbot` dans la limite.
