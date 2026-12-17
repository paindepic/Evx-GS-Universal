# Checklist — test CustomBots du vendredi (Orlan)

> [!WARNING]
> **Projet en alpha — en construction et en test. Rien n'est garanti.**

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
   - Preuve : les bots montent dans le bus, sautent au-dessus de leur point
     visé, piquent puis atterrissent à environ 15 m (minimum) du POI.
   - À noter si ça rate : bot resté dans le bus, saut trop tôt ou trop tard,
     atterrissage très loin, blocage en l'air ; POI et distance approximative.

3. **Loot, coffres et farm**
   - Preuve : les bots vont vers les POI, ouvrent des coffres, ramassent
     armes, munitions et soins, et récoltent arbres, roches ou murs jusqu'à
     250 matériaux.
   - À noter si ça rate : coffre ou arme au sol ignoré, bot qui tourne sans
     récolter, bot figé ; état visible (LOOT, SEARCH, HARVEST, TravelToPOI).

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
