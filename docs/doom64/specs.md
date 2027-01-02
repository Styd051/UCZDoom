# Spécifications techniques de DOOM 64 (version Kex)

Référence pour l'implémentation dans UCZDoom. Unités : distances en unités de carte, vitesses par
tic à **30 Hz**, `fixed` = virgule fixe 16.16. Marques de fiabilité : voir le [README](README.md).

**Règle de référence** (rappelée par l'utilisateur le 06/12/2026) : **le moteur Doom 64 Kex est LA
référence**. Elle couvre son exécutable analysé avec Ghidra (notes de comportement seulement), ses
données et ses shaders. Le mode Doom 64 reproduit ce que fait Kex, même quand Kex diffère de la N64.

| Source | Rôle |
|---|---|
| Kex | la référence : c'est elle qui décide |
| DOOM64-RE (N64) | aide à lire le code de Kex, qui en descend ; base d'une option « comme la N64 » ; ne l'emporte jamais sur Kex |
| Doom64EX, DZDoom | appui : formats, idées d'intégration dans un moteur GZDoom |
| Mods (DOOM 64 CE, Unseen Evil, DOOM64RR…) | pas des références : tests de compatibilité seulement |

Un point introuvable dans Kex est signalé avant de coder, avec un repli proposé.

---

## 1. Conteneur des cartes [données]

- Chaque carte `MAP01`…`MAP40` est un **lump unique contenant un WAD imbriqué** (en-tête `IWAD` ou
  `PWAD`). Son label interne est toujours `MAP01`.
- Lumps de la carte, lus **par position** et non par nom : LABEL, THINGS, LINEDEFS, SIDEDEFS,
  VERTEXES, SEGS, SSECTORS, NODES, SECTORS, REJECT, BLOCKMAP, LEAFS, LIGHTS, MACROS.
- Données en little-endian, non compressées sur PC.
- Cartes : MAP01-32 jeu principal, MAP33 carte titre, MAP34-39 Lost Levels, MAP40 « Panic ».
- **Mods** [Ghidra] : Kex accepte aussi une carte « à plat », comme les enregistre Doom Builder 64 :
  un lump `MAPxx` vide suivi des lumps de la carte dans le WAD (si le lump qui suit s'appelle
  `THINGS`, `14019a670`). Ils sont lus par position, de `THINGS` à `MACROS` ; ce qui suit (le lump
  `SCRIPTS` de l'éditeur) est ignoré. UCZDoom lit les deux formes (étape 2.7). Les nombres des
  `MAPINFO` sont lus en décimal (`levelnum = 08`), ou en hexadécimal après `0x`.

## 2. THINGS — 14 octets [données] [Ghidra]

`int16 x, y, z, angle, type, options, tid`

- Angle arrondi au multiple de 45°. Hauteur : sol (ou plafond si le type a `SPAWNCEILING`) + `z`.
- Type 1 = départ du joueur 1, avec la même règle de hauteur ; **type 0 = caméra** (objet réel, à ne
  pas ignorer).
- Type absent de la table de Kex (107 numéros, plus le 1) : **rien n'apparaît**, sans message
  [Ghidra] (RE et EX : erreur fatale). UCZDoom : rien non plus pour un numéro qu'aucun MAPINFO ne
  connaît ; les numéros d'UZDoom (départs 2-4 et 11, caméra 32000) restent des ajouts.
- Objet solide qui ne tient pas à sa place : **supprimé** et retiré des totaux [Ghidra].
- Options (correspondance Kex [Ghidra]) :

| Bit | Rôle |
|---|---|
| `0x1` / `0x2` / `0x4` | difficultés : skill 0-1 → `0x1`, 2 → `0x2`, 3-4 → `0x4` |
| `0x8` | ambush |
| `0x10` | multijoueur seulement (non testé par Kex en solo) |
| `0x20` | **retenu** : créé plus tard par le special 224 |
| `0x40` | déclencheur au toucher : après un ramassage réussi, la ligne de tag = tid (sauf tid 0), § 9 |
| `0x80` | déclencheur à la mort : sur une image de mort, quand plus aucun objet du tid n'a de santé, § 9 |
| `0x100` | secret (compté dans le total) |
| `0x200` | pas de combat entre monstres |
| `0x400` / `0x800` | pas en deathmatch / pas en réseau [RE] (non testés par Kex en solo) |
| `0x1000` | nightmare : **points de vie × 2**, aspect vert [Ghidra] |

Les cartes Kex n'utilisent que les bits `0x1`-`0x200` [données].

## 3. LINEDEFS — 16 octets [données]

`u16 v1, v2 ; u32 flags ; u16 special ; u16 tag ; u16 side[2]` (`0xFFFF` = pas de côté)

| Flag | Nom | Rôle |
|---|---|---|
| `0x1` / `0x2` / `0x4` | BLOCKING / BLOCKMONSTERS / TWOSIDED | comme Doom |
| `0x8` / `0x10` | DONTPEGTOP / DONTPEGBOTTOM | alignement (voir § 12) |
| `0x20` / `0x40` / `0x80` / `0x100` | SECRET / SOUNDBLOCK / DONTDRAW / MAPPED | comme Doom |
| `0x200` | DRAWMASKED | texture du milieu affichée sur une ligne double face |
| `0x400` | DONTOCCLUDE | ne masque pas ce qui est derrière |
| `0x800` | BLOCKALL | **bloque tout déplacement : projectiles, monstres, joueurs** [Ghidra] (EX : alignement du milieu, non retenu) |
| `0x1000` | THINGTRIGGER | les monstres peuvent activer le special |
| `0x2000` / `0x4000` | SWITCHX02 / X04 | étage de la texture d'interrupteur (`0x2000` haut, `0x4000` bas, `0x6000` milieu) |
| `0x8000` / `0x10000` | SWITCHX08 / CHECKFLOORHEIGHT | position de la plaque d'interrupteur |
| `0x20000`…`0x100000` | SCROLL RIGHT / LEFT / UP / DOWN | défilement du côté avant : décalage X + 1 / − 1, Y + 1 / − 1 par tic ; seules les lignes qui ont un de ces drapeaux au début de la carte défilent, selon leurs drapeaux du moment (218) [Ghidra] |
| `0x200000` / `0x400000` | BLENDFULLTOP / BLENDFULLBOTTOM | dégradé de couleur non interpolé |
| `0x800000` | BLENDING | dégradé de couleur sur les murs |
| `0x1000000` | TRIGGERFRONT | ne se déclenche que de l'avant vers l'arrière |
| `0x2000000` | HIDEAUTOMAPTRIGGER | |
| `0x4000000` | INVERSEBLEND | inverse le dégradé de la section haute |
| `0x40000000` / `0x80000000` | HMIRROR / VMIRROR | répétition en miroir |

Les cartes Kex utilisent les flags jusqu'à `0xC7FFFFFF` [données].

## 4. Mot special d'une ligne [données] [Ghidra]

| Partie | Rôle |
|---|---|
| `special & 0x1FF` | numéro du special ; **≥ 256 = macro** d'index `(special & 0x1FF) − 256` |
| `0x200` / `0x400` / `0x800` | clé rouge / bleue / jaune requise (carte **ou** crâne) |
| `0x1000` | activé en traversant |
| `0x2000` | activé par un tir |
| `0x4000` | activé par « utiliser » |
| `0x8000` | répétable |

- Clés : un seul bit compte, testé dans l'ordre bleu (`0x400`), jaune (`0x800`), rouge (`0x200`)
  [Ghidra].
- Numéro inconnu de Kex : rien, la ligne garde son special ; la console reçoit « P_UseSpecialLine:
  Unknown Special » avec le mot entier [Ghidra]. Macro d'index trop grand : rien, sans message.

## 5. SIDEDEFS — 12 octets et textures [données] [Ghidra]

`int16 xoff, yoff ; u16 top, bottom, mid ; int16 sector`

- Les textures (murs, sols et plafonds) sont désignées par un **hachage 16 bits du nom** :
  `h = 1315423911 ; pour chaque caractère (8 au plus) : h ^= toupper(c) + (h << 5) + (h >> 2) ;
  résultat = h & 0xFFFF` (calcul en 32 bits non signés).
- Table construite dans l'ordre des lumps entre `T_START` et `T_END`. Recherche linéaire : en cas de
  collision, **la première texture gagne** ; hachage inconnu → texture 0 (« ? ») [Ghidra].
- Le WAD Kex contient deux lumps « ? » (identiques, n° 0 et 354) et 1 collision sur 502 noms
  [données].
- **Une seule liste pour murs et sols**, et le **rang** dans cette liste compte [Ghidra] : n° 0 `?`
  = repli ; n° 1 `BLANK` = section de mur non dessinée ; premier nom en `SWX` (n° 332) = base des
  interrupteurs (texture ↔ `((n − base) ^ 1) + base`) ; sol liquide = texture + 1 ; animation =
  textures consécutives. Doom64EX, lui, trie la liste par ordre alphabétique [EX].
- **Mods** [Ghidra] : textures entre `T_START`/`T_END` ou `TT_START`/`TT_END` (sprites `SS_START`).
  Une texture de mod retire toute texture précédente du même nom (8 caractères, sans casse) et
  s'ajoute **à la fin** de la liste, ce qui décale les rangs suivants.
- **Images** [données] [Ghidra] : 503 PNG indexés 4 bits, tailles puissances de 2 (64×64 le plus
  souvent) ; 494 ont 16 couleurs, 9 ont 5, 8 ou 9 palettes de 16 couleurs à la suite (palette N =
  entrées N×16 à N×16+15, utilisée par `cyclepalettes`) ; 18 ont un `tRNS` (couleur 0 transparente).
  Sprites 8 bits : palette N = lump `PAL` + 4 premières lettres + N.
  Un objet utilise la palette de son type (sergent, Spectre, Nightmare Imp, Baron, bot 1 : 1 ;
  bot 2 : 2) ; un lump `PAL` (768 octets RVB) remplace les couleurs, la transparence reste.
  UCZDoom : sprites recolorés créés au démarrage (`POS1`, `SAR1`, `TRO1`, `BOS1`, `PLA1`-`3` :
  3 premières lettres + n), aussi pour les lumps `PAL` des mods (étape 3.6, commande
  `d64_sprites`).
- **Transparence** [Ghidra] : elle ne vient que du `tRNS`. Les murs sont dessinés opaques sauf avec
  `DRAWMASKED` (0x200) ou la texture `BLANK` ; les sols gardent l'alpha.
- **Animations (ANIMDEFS Kex)** [données] [Ghidra] [EX] :
  `animpic "NOM" { restartdelay = N  frames = N  speed = N  [rewind]  [cyclepalettes] }`. Images =
  textures qui suivent NOM dans la liste ; seule NOM est animée. En tics de 30 Hz : chaque image dure
  speed + 1 tics, la dernière 1 + max(restartdelay, speed) ; puis retour à la première, ou avec
  `rewind` aller-retour (la première image reçoit alors la même pause). `cyclepalettes` change la
  palette de NOM (palette N = image N) au lieu de l'image. Remise à zéro au début de chaque niveau.
  `DOOM64.WAD` : 15 animations, dont 8 en `cyclepalettes`.
  Les animations comptent les tics de la carte : remises à zéro au chargement (partie sauvegardée
  comprise), arrêtées en pause. Un seul lump ANIMDEFS est lu, le dernier ; une définition du même
  nom remplace la précédente (DOOM64RR redéfinit ainsi 7 des 8 animations en palettes).
  Palette N d'un PNG 4 bits : entrées N×16 à N×16+15 à la place des 16 premières, rien si le PLTE
  est trop court ; d'un PNG 8 bits : lump `PAL` + 4 lettres + N, sinon entrées N×16 à N×16+15 (noires
  au-delà du PLTE). UCZDoom (étape 5.4) : une texture par palette, créée au démarrage ;
  animations Doom 64 en tics de jeu, hors des animations d'UZDoom (temps réel).

## 6. SECTORS — 24 octets, flags et LIGHTS [données] [RE]

`int16 floor, ceil ; u16 floorpic, ceilpic ; u16 colors[5] ; int16 special ; int16 tag ; u16 flags`

- `colors` (index dans la table des lumières) : [0] sol, [1] plafond, [2] objets (et murs sans
  BLENDING), [3] mur haut, [4] mur bas.
- **LIGHTS** — 6 octets : `u8 r, g, b, pad ; int16 tag`. Table de couleurs : index 0-255 = gris
  `rgb(i, i, i)` ; index 256 + k = entrée k du lump LIGHTS.
- Flags de secteur :

| Flag | Rôle |
|---|---|
| `0x1` / `0x2` | réverbération / réverbération forte |
| `0x4` | sol liquide |
| `0x8` | synchronise les effets de lumière |
| `0x10` | défilement rapide (× 3) |
| `0x20` | secret : compté dans le total au chargement ; trouvé (compteur, message `$p_found_secret_area`, sans son) quand le joueur est au sol dans le secteur, puis le drapeau est retiré [Ghidra] |
| `0x40` / `0x80` / `0x100` | dégâts de 5 / 10 / 20 PV tous les 32 tics de la carte, pour un joueur au sol ; la combinaison protège des 5 et 10, et du 20 sauf si un tirage (fait à chaque tic avec la combinaison) est < 5 [Ghidra] |
| `0x200` | caché sur la carte automatique avec les sols |
| `0x400` / `0x800` | défilement du plafond / du sol |
| `0x1000` / `0x2000` / `0x4000` / `0x8000` | défilement vers l'ouest / l'est / le nord / le sud, 1 unité par tic (3 si rapide) ; un sol défilant pousse le joueur au sol de 0,125 unité par tic de vitesse (0,375 si rapide) [Ghidra] ; drapeaux de tous les secteurs relus à chaque tic (220) ; UCZDoom : étapes 2.6a et 4.5b |

## 7. Géométrie [données] [RE]

- VERTEXES 8 octets (`fixed x, y`), SEGS 12, SSECTORS 4, NODES 28 : comme Doom.
- LEAFS : pour chaque sous-secteur, `int16 n` puis `n × {int16 vertex, int16 seg ou −1}` : un polygone
  convexe, celui du sol et du plafond. Coins arrondis : jusqu'à 0,1 unité à côté du bord du voisin.
- La carte est dessinée avec **son propre découpage** (NODES, SSECTORS, SEGS, LEAFS), comme dans Kex :
  il décide de ce que la vue atteint (§ 12). UCZDoom le garde depuis le 01/01/2027
  (`LoadDoom64Nodes`) et ne refait le sien que si ces données sont mauvaises.
- REJECT standard. **BLOCKMAP sans 0 en tête de liste** (642 listes sur 644 dans MAP01) : à
  reconstruire plutôt qu'à lire tel quel.
- Vérifié sur les 40 cartes [données] : aucune ligne de longueur nulle, aucun secteur ouvert, aucun
  côté partagé, aucune texture inconnue ; 6 341 sommets sur 73 837 ont une partie fractionnaire ;
  1 016 lignes ont le même secteur des deux côtés ; 1 secteur a le plafond sous le sol.
- **Ciel** [RE] [données] : les 11 dernières textures de la liste sont `F_SKYA`…`F_SKYK` (rangs
  492 à 502). Un plafond qui en porte une est un ciel (la lettre désigne le ciel), un sol n'est pas
  dessiné. Chaque carte n'emploie qu'une seule lettre ; 34 secteurs ont un « sol ciel ». **Kex**
  [Ghidra] : seul le numéro choisi avec SKYDEFS est du ciel (voir « Ciels » plus bas) ; fait à
  l'étape 5.1a.
- Textures spéciales [données] [EX] : `BLANK` est entièrement transparente (section non dessinée) ;
  `?` est une image visible (« I SUCK AT MAKING MAPS »), utilisée surtout sur des sections
  invisibles (34 hauts, 1 bas et 78 milieux visibles au départ : rendu Kex à vérifier).
- Au chargement (pas à la reprise d'une sauvegarde) : fondu d'entrée de la luminosité (facteur de
  lumière 0 → luminosité + 100, + 2 par tic, soit 75 tics avec le réglage par défaut ; Kex, EX et
  DZDoom s'arrêtent au dernier pas, + 98, RE applique + 100) [RE] [Ghidra] [EX]
  et activation automatique de la **ligne taggée 999**.

## 8. MACROS [données] [RE] [Ghidra]

**Format** : `int16 nombre de macros, int16 total d'actions`, puis pour chaque macro `int16 count`
suivi de **`count + 1`** enregistrements `{int16 lot, int16 tag, int16 special}`. Le dernier est
un terminateur : Kex force son lot à 0 et garde le reste. Format vérifié sur les 40 cartes. Jusqu'à
56 macros par carte et 164 actions par macro. Un lump de moins de 8 octets n'a aucune macro.

**Exécution** (Kex, identique à RE ; détail dans les notes Kex, « Specials, macros et lumières ») :
- une seule macro active à la fois ; elle est utilisable si son premier lot est > 0 ;
- au lancement : activateur et ligne gardés, interrupteur basculé, special de la ligne effacé s'il
  n'est pas répétable ;
- après les thinkers de chaque tic, les enregistrements s'exécutent dans l'ordre, avec
  l'activateur gardé (le joueur 0 s'il manque) et une copie de la ligne de départ ;
- au changement de lot, la macro **attend la fin du thinker créé par le dernier special du lot**
  (porte, sol, attente…) ; si ce special n'en a pas créé, le lot suivant part dans le même tic ;
  un lot suivant de numéro 0 termine la macro ;
- fin (ou special 248) : si la ligne de départ n'est pas répétable, la macro est épuisée (premier
  lot à 0) et la ligne perd son special ; puis un déclenchement de la file part ;
- file circulaire de 4 déclenchements en attente (morts et ramassages dont la ligne n'a rien
  fait) ; dans Kex, 4 déclenchements d'affilée la font paraître vide et sont perdus ; dans UCZDoom,
  elle est alors pleine (écart voulu, 31/12/2026, pour que MAP28 ne se bloque jamais) ;
- 203 = attente de `tag` tics ; 204 = `macrointeger = tag` (valeur globale, jamais remise à 0,
  sauvegardée) ; 246 = reprise au premier lot `macrointeger`, `tag` = nombre de reprises (négatif =
  sans fin) ; 250 / 251 = activer / désactiver la macro `tag − 256` ;
- ligne de tag 999 lancée au début de la carte par le joueur 0, pas au chargement d'une sauvegarde.

## 9. Activation des specials [RE] [Ghidra]

- **Traverser** : lignes double face ; déclenche quand le centre change de côté (TRIGGERFRONT :
  avant → arrière seulement). Les lignes traversées sont collectées pendant le déplacement
  (64 au maximum) [Ghidra].
- **Utiliser** : portée **64** dans Kex [Ghidra, `140160f30`] (70 dans RE ; la 2.5a avait retenu
  70, corrigé à la phase 3) ; parmi les lignes dont la boîte touche celle du geste, vues de face, une
  ligne à special d'abord, sinon la plus proche des lignes fermées (étape D.5) ; pour une plaque
  d'interrupteur, la hauteur du joueur est vérifiée : le centre de la plaque (avec `0x10000`, sol
  arrière + Y − 32, ou sol avant + Y + 32 pour une ligne à une face ; sinon plafond arrière + Y + 32)
  doit être entre les pieds et la tête du joueur, sinon « oof ». 21 interrupteurs ne
  sont pas atteignables depuis le sol juste devant eux : il faut d'abord qu'un sol bouge [données].
- **Tirer** : toute ligne « tir » traversée par un tir instantané.
- Monstres sans THINGTRIGGER : seulement use+1, cross+4/10/39/125, shoot+2.
- Specials 90 / 91 / 92 : exigent le premier / deuxième / troisième artefact (Kex `1401624f0` ;
  RE ne teste que le premier pour les trois, bogue corrigé par Kex). Sans lui : message
  `$p_need_artifact`, **sans son** (RE : « oof »). Avec lui : la première ligne de tag + 1 est
  jouée comme si le joueur l'utilisait, quelle que soit son activation (special, interrupteur si
  ligne « utiliser » ou « tir », special effacé s'il ne se répète pas). Monstres : rien.
  UCZDoom : étape 3.8 (`d64_specials.cpp`).
- **Déclencheurs** [Ghidra] (étape 3.15) : au toucher (option `0x40`, et toujours pour l'objet 89)
  et à la mort (option `0x80`), la première ligne dont le tag est le tid est jouée comme si
  l'activateur l'utilisait, quelle que soit son activation (`P_ActivateLineByTag` `14017a8c0` →
  `P_UseSpecialLine` `14017a910`) :
  - règles du joueur (clés) ou des monstres (THINGTRIGGER, sinon les quelques specials permis) ;
  - interrupteur si la ligne est « utiliser » ou « tir », special effacé sauf s'il est répétable ;
  - aucune ligne de ce tag : rien ; ligne sans effet : file des macros de 4 places (étape 4.1) ;
  - mort (`A_OnDeathTrigger` `14015b2d0`) : seulement quand aucun objet de ce tid n'a de santé,
    joueurs, objets et décorations compris ; 16 images de mort, la fin de `A_PainDie` et celle du
    tonneau ; pas pour les bots ;
  - toucher : seulement après un ramassage réussi, pas pour le tid 0 ; l'objet 89 n'est jamais
    retiré et rejoue sa ligne à chaque contact.
- Clé manquante (joueur) : message de `Doom64.kpf` (« You need a red key. »…) et son « oof »
  [Ghidra].
- Après succès : l'interrupteur bascule (retour après **15 tics** [Ghidra] ; RE compte 30 demi-tics
  de la N64, soit aussi 15 tics) et le special est effacé sauf si répétable ; 39, 243 et 246 ne
  sont jamais effacés.
- Lignes « tir » à double face : 9 dans les cartes (ascenseurs de MAP04, MAP15, MAP17…) [données] ;
  UZDoom déclenche déjà les lignes « impact » qu'un tir instantané traverse (règle reprise de
  Hexen), comme RE.

## 10. Specials de ligne

Kex gère **99 numéros** (98 plus le 0, qui ne fait rien), exactement ceux de RE, plus le
special 30 [Ghidra] ; UCZDoom les gère tous (`d64_checkmaps`, étape 4.8). Vitesses à 30 Hz :
sol 3, plafond 2, porte 2 (rapide 8), plateforme 2 [RE].

| N° | Effet [RE] |
|---|---|
| 1 | porte manuelle « split » : ouvre au plafond voisin le plus bas − 4, attend 120 tics, referme ; abaisse aussi le sol au plus bas + 4 |
| 2 / 3 / 4 | porte taggée : ouvrir / fermer / ouvrir-attendre-fermer |
| 5 | sol jusqu'au plafond voisin le plus bas |
| 6 | écraseur rapide (4/tic dans les deux sens) jusqu'au sol + 8, répété, ne ralentit pas ; comme tout plafond, rien ne le retient quand il monte, sauf au dernier pas [Ghidra] |
| 8 | escalier, marches de 8, vitesse 1,5 |
| 10 | plateforme descend-attend (90)-remonte, vitesse 8 |
| 16 | ferme, attend 900 tics, rouvre |
| 17 | stroboscope lent (16 pendant 3 tics, 0 pendant 30) dans les secteurs du tag qu'aucun sol ou plafond ne déplace |
| 19 | sol jusqu'au sol voisin le plus haut |
| 22 | plateforme jusqu'au sol suivant + copie du sol (vitesse 1) |
| 25 | écraseur 2/tic (0,25 pendant l'écrasement, 2 de nouveau en bas) |
| 30 | Kex : déplacement de sol sans vitesse ni destination, le secteur reste occupé [Ghidra] (code absent de RE ; EX : sol jusqu'au suivant) ; utilisé par aucune carte |
| 31 | porte manuelle : ouvrir |
| 36 | sol turbo (12) jusqu'au plus haut + 8 |
| 37 / 38 | sol jusqu'au plus bas (37 : + copie du sol et du special du voisin dont le sol est à la hauteur d'arrivée [Ghidra] ; RE : du premier voisin) |
| 39 | téléport vers l'objet 14 de tid = tag, en passant du côté avant au côté arrière ; joueur immobilisé 9 tics |
| 43 / 44 | plafond jusqu'au sol / jusqu'au sol + 8 |
| 52 | sortie vers la carte suivante (numéro + 1) après `exitdelay` tics du MAPINFO (15 ; 120 pour deux cartes) [Ghidra] |
| 53 / 54 | plateforme perpétuelle / arrêt |
| 56 / 57 | sol écrasant jusqu'au plafond − 8 / arrêt des écraseurs |
| 58 / 59 | sol + 24 (59 : + copie) |
| 66 / 67 | sol + 24 / + 32 avec copie du sol, vitesse 1 |
| 90 / 91 / 92 | interrupteur d'artefact : joue la ligne taggée tag + 1 (MAP39 : sols 19 ; MAP28 : chaîne 90 → 91 → 92 sans ligne finale) |
| 93 / 94 | retire le « pas de combat » / réveille les objets de tid = tag (Kex : ni les cadavres, état de vue sans son action) [Ghidra] |
| 100 | escalier turbo, marches de 16, vitesse 6 |
| 108 / 109 / 110 | porte rapide : ouvrir-attendre / ouvrir / fermer |
| 117 / 118 | porte manuelle rapide |
| 119 | sol jusqu'au sol suivant |
| 121 / 122 / 123 | plateformes rapides |
| 124 | sortie secrète vers la carte `tag`, après `exitdelay` [Ghidra] (RE : 120 tics si `tag` ≥ 34 : finale) |
| 125 | téléport pour monstres seulement (Kex : réussi si le monstre est téléporté) |
| 141 | écraseur silencieux, 4/tic à la première descente puis 2/tic [Ghidra] |
| 200 / 201 | la vue vient du premier objet du tid (le joueur : la vue lui revient) ; 200 : la caméra se tourne vers le joueur, 5° par tic au plus ; le joueur a le tid de son départ [Ghidra] |
| 202 | fléchettes depuis les lanceurs (2050) de tid = tag, dans leur angle ; Kex ne vérifie pas leur place au départ [Ghidra] |
| 203 / 204 | attente de `tag` tics / `macrointeger = tag` |
| 205-209 | couleur sol / plafond / objets / mur haut / mur bas des secteurs du tag = entrée `macrointeger` de la table [Ghidra] (RE : arguments inversés) ; inutilisés dans les cartes |
| 210 / 212 / 214 | plafond (2/tic) / sol (3/tic) / ascenseur (sol et plafond, 2/tic, muet) ± `macrointeger` [Ghidra] |
| 218 / 219 / 230 | copie flags (`TWOSIDED` de la ligne gardé) / textures (côté avant, et arrière si deux faces) / mot special (tag gardé) de la première ligne de tag `macrointeger` vers les lignes du tag ; réussit si cette ligne existe [Ghidra] |
| 220-223 | copie flags / special / couleurs / sols du premier secteur de tag `macrointeger` vers les secteurs du tag ; réussit s'il y a une destination ; 221 démarre toujours le thinker du special copié ; 222 sans fondu [Ghidra] |
| 224 | fait apparaître les objets retenus de tid = tag (fondu + 8 par tic, ni touchables ni ramassables avant la fin ; Spectre à 48) [Ghidra] |
| 225 | séisme : `tag − 1` secousses (vue : + 1,4° ou rien, + 4 unités ou rien, deux tirages par tic ; arme d'un joueur au sol), son 83 en boucle ; une macro attend sa fin [Ghidra] |
| 226-229 | plafond (8/tic, instantané) / sol (12/tic, instantané) ± `macrointeger` ; instantané = 8 192 / 12 288 unités par tic dans Kex, muet [Ghidra] |
| 231 | traceur depuis les lanceurs de tid = tag, sur l'activateur, à 2 × la hauteur du lanceur |
| 232 | écrase une fois : 8/tic jusqu'au sol + 8, remonte même si une chose est dessous, s'arrête ; au dernier pas de la descente, un écraseur peut blesser deux fois dans le même tic [Ghidra] |
| 233 | gèle l'activateur (`tag` tics) ; finit avec la carte : le joueur est neuf dans la suivante [Ghidra] |
| 234 | la première lumière (LIGHTS) de tag `tag` prend en 64 tics la couleur de chaque lumière de tag `macrointeger` (Kex ; RE dans l'autre sens) |
| 235 | les cinq couleurs des secteurs de tag `tag` prennent en 64 tics celles du premier secteur de tag `macrointeger` (Kex : gris compris ; RE : couleurs ≥ 256 seulement) ; les secteurs qui partagent une couleur changent ensemble, depuis la même couleur de départ |
| 236-239 | plateformes de `macrointeger` : descendre-attendre-remonter (236 à 8/tic, 237 à 16) ou l'inverse (238, 239) ; Kex garde le point bas sous le sol et le point haut au-dessus [Ghidra] |
| 240 | utilise une ligne tirée au hasard (`P_Random % n`) parmi celles du tag dont le special diffère ; Kex : sans limite de nombre, même pendant une macro (RE : 16 au plus, rien si une macro tourne) [Ghidra] |
| 241 | split : plafond + n, sol − n, 2/tic, muet ; si gêné, les deux plans reviennent [Ghidra] |
| 242 | fondu de sortie des objets de tid = tag (− 8 par tic, puis retirés ; pas les destinations de téléport) [Ghidra] |
| 243 | la vue vole de l'ancienne vue vers les caméras tid + 1, tid + 2… (164 tics chacune), tournée et inclinée vers la caméra tid, 1° par tic au plus ; réussit ; elle traverse les sols et la vue est au `z` de l'objet, qui peut être n'importe lequel [Ghidra] |
| 244 / 245 | sol / plafond à la hauteur `macrointeger`, instantané (12 288 / 8 192 unités par tic) |
| 246 | reprise de batch (voir § 8) |
| 247 / 252 | sol (3/tic) / plafond (2/tic) jusqu'à la hauteur `macrointeger` |
| 248 | fin de la macro |
| 249 | téléport silencieux vers la destination de tid = tag : télé-fragmentation pour un joueur, z au sol (Kex ; RE : z de la destination), angle de la destination [Ghidra] |
| 250 / 251 | active / désactive une macro |
| 253 | débloque le menu « Features » (`g_unlockfeatures`), sauf pendant une démo |
| 254 | fondu du fond du ciel de MAP33 (logo), + 8 par tic ; échoue [Ghidra] |

Vérifié dans Kex [Ghidra] : 6, 22, 66 et 67 suivent RE (EX diverge) ; tous les mécanismes de base
ont les vitesses et hauteurs de RE ; délai des sorties 52 / 124 = `exitdelay` du MAPINFO (voir
`kex/kex-notes.md`, « Specials de base »).

Portes manuelles « split » [données] : sur les 560 lignes à special 1 / 31 / 117 / 118, **181**
ouvrent une porte dont le sol est au-dessus du sol voisin le plus bas (dès MAP01) : le bas de la
porte descend pendant que le haut monte. La ligne de tag 999 n'existe que dans MAP20 et MAP33, et
lance chaque fois une macro.

Specials utilisés directement sur les lignes des cartes Kex [données] : 1, 2, 4, 6, 8, 10, 19, 25,
31, 36-39, 52, 53, 90-92, 100, 108-110, 117, 118, 121-125, 202, 204, 224, 231, 240, 242, 248.

## 11. Specials de secteur [RE] [Ghidra] [données]

La lumière d'un secteur est **additive** (0 à 255, ajoutée au texel avant la couleur ; voir § 12).
Les thinkers de lumière (Kex `P_AddSectorSpecial` `14017dfb0`, au chargement après les objets)
s'arrêtent quand le special du secteur change, et remettent alors la lumière à 0 (Kex ; RE la
laisse). Détail : notes Kex, « Lumières ».

| N° | Effet |
|---|---|
| 1 | scintillement : 32 pendant 1 ou 33 tics, 0 pendant 1 à 8 tics (premier changement après 1 à 64 tics) |
| 2 / 3 | stroboscope : 16 pendant 3 tics, 0 pendant 15 / 30 (départ après 1 à 8 tics) |
| 8 / 9 | variation de 2 tous les 2 tics entre 0 et 32 / 48, sans fin (à chaque bout, la valeur reste 2 tics de plus) |
| 11 | variation : bornes tirées à chaque extrémité (haut 17-48, bas 0-15) |
| 17 | feu : `P_Random() & 31` tous les 3 tics |
| 202 / 208 | stroboscope : 127 pendant 1 tic, 0 pendant 3 / 6 |
| 204 / 206 | stroboscope : 16 pendant 3 tics, 0 pendant 7 / 90 |
| 205 | lumière en chaîne : + 2 par tic jusqu'à 48, puis − 2 ; à 8, allume les secteurs voisins sans special de tag + 1 |
| 666 | un sol ou un plafond qui bouge dans ce secteur tue aussitôt (`0x7fffffff`) toute chose tirable qu'il coince, qu'il écrase ou non ; un joueur invincible n'a rien [Ghidra] |
| 13 / 18 / 207 | sans effet ; message « P_AddSectorSpecial: Unknown Sector Special » dans la console [Ghidra] |

Mort écrasé (tout mécanisme) : il finit son animation de mort, avec ses actions (`A_OnDeathTrigger`), et ne devient un
tas de chair (`A027`, son 23) qu'une fois au repos, si un plan bouge encore et qu'il n'a pas la place [Ghidra, 31/12/2026].

Specials de secteur présents dans les cartes Kex : 1, 2, 3, 8, 9, 11, 13, 17, 18, 202, 204-208, 666.
SYNCSPECIALS : pas de thinker propre ; la lumière du secteur du premier thinker du même genre est
copiée à chaque tic (Kex : scintillement 1 ; stroboscope 2, 3, 202-206, 208 ; variation 8, 9, 11 ;
feu 17).

## 12. Rendu [RE] [EX] [données]

- **Couleur** : `rgb = clamp(texel + luminosité/255) × couleur_du_sommet + flash` ;
  `alpha = alpha_texel × alpha_objet`. Le shader de Kex fait les mêmes opérations dans le même ordre,
  mais **sans saturer** `texel + luminosité` avant la multiplication [données] : écart à trancher
  par comparaison de captures (étape 2.4).
- **Flashs d'écran additifs** [RE] [Ghidra] : invulnérabilité (128, 128, 128) ; BFG vert
  décroissant ; dégâts rouge (RE ≤ 144, Kex ≤ 160 ; compteur de Kex + 2 × dégâts, ≤ 100) ; berserk
  ≤ 32 ; combinaison anti-radiation (0, 32, 4) ; ramassages (10n, 10n, n), n = (compteur + 8) / 8,
  compteur + 4 par objet. Kex les ajoute dans le shader de la scène, après `× couleur` et avant le
  brouillard : murs, plaques, sols, sprites (laser compris) et arme, mais pas le ciel ni
  l'interface. La luminosité d'écran s'applique ensuite, sauf pendant le flash d'invulnérabilité
  (vue délavée mais lisible). UCZDoom : `PlayerPawn.D64FlashColor` (étape 3.7c), à la place des
  voiles d'UZDoom pour les joueurs `D64PHYSICS` ; ajouté par le shader comme dans Kex depuis
  l'étape 5.2b (`uD64Flash`), en couche sur la vue avec le rendu logiciel.
- **Murs** : sans BLENDING, couleur « objets » ; avec BLENDING, couleur haute au plafond avant et
  basse au sol avant, interpolées par section sauf BLENDFULL* ; INVERSEBLEND inverse la section haute.
- **Sprites et arme** : couleur « objets », ou blanc s'ils sont en pleine lumière.
- **Luminosité** : facteur = réglage du menu (0-100) + 100, ou 300 avec l'amplificateur de lumière
  (décroît de 4 par tic) ; gris `min(255, i × facteur / 100)`, couleurs ajustées en valeur (HSV).
  **Kex** [Ghidra] : réglage `g_brightness`, **50 par défaut** (facteur 1,5), facteur
  `(max(g_brightness, amplificateur) + 100) / 100` ; couleurs converties en HSV flottant, valeur
  multipliée puis plafonnée à 1, retour en RVB par troncature. Kex ajoute un second réglage,
  `r_brightness` (0 à 2, **1,0 par défaut**) : après l'image 3D et avant l'interface, un rectangle
  gris `min(r, 1) × 255` couvre l'écran avec le mélange `couleur_écran × gris + couleur_écran`, soit
  **× (1 + r)** (deux passes au-delà de 1) ; par défaut, l'image 3D est donc **deux fois plus
  claire** (saturée à 255).
- **Brouillard** (UCZDoom : formule de Kex, étape 5.2a ; courbe N64 en option `d64_n64fog`,
  étape 5.2b) : noir, « FogNear » 985 (ciel E : 975, couleur (48, 16, 8) ; ciel G : 995 ; ciel H :
  975, couleur (0, 64, 64)). Courbe N64 :
  `f = clamp(((1.004211 − 16.0337 / z) × 500 + 500 − FogNear) / (1000 − FogNear), 0, 1)`, plein à 3808
  (projection de RE de 8 à 3 808 ; début à 469 unités pour 985, 296 pour 975, 1 128 pour 995).
  **Kex** [données] : `f = smoothstep(near, far, −z_vue / zFar)` sur la profondeur plane, puis
  `mix(couleur, brouillard, f)`, alpha conservé ; couleur = clé `fogcolor` des SKYDEFS ;
  `near = 2 × fogfactor / ((1000 − fogfactor) × (1000 + fogfactor))`, `far = min(10 × near, 1)`,
  `zFar` = 3808 [Ghidra] (985 : de 252 à 2 520 unités ; 975 : de 150 à 1 504 ; 995 : de 760 à
  3 808). Le flash est ajouté avant le brouillard ; le ciel n'a ni brouillard ni flash. Rien n'est
  dessiné à plus de 3 808 unités de profondeur : on y voit le ciel. Choix du
  projet : Kex par défaut, courbe N64 en option.
- **Filtrage des textures** [données] [Ghidra] : Kex émule le **filtre 3 points de la N64**
  (interpolation sur un triangle de trois texels, départ décalé de −0,75 texel) ; actif par défaut
  (`r_filtering` = 1), sinon texel le plus proche (décalé de −0,25 texel). HUD sans filtrage par
  défaut (`st_hudlinearfilter` = 0). Détail : [kex/kex-shaders.md](kex/kex-shaders.md). Le monde
  (murs, sols, plafonds, plaques, sprites) suit `r_filtering` (rappel `140187f30`) ; l'arme est
  toujours dessinée sans filtre (`140191d20`) [Ghidra]. Les texels transparents gardent leur couleur
  de palette (noire dans DOOM64.WAD), mélangée par le filtre. Fait dans UCZDoom à l'étape 5.5 :
  réglage `d64_filtering` (activé par défaut, choix de l'utilisateur), filtre de Kex dans le shader
  (OpenGL, Vulkan, GLES), arme, ciel et 2D sans ce filtre ; à 0, le filtrage d'UZDoom
  (`gl_texture_filter`).
- **Miroirs** (HMIRROR / VMIRROR) [données] : répétition en miroir de la coordonnée de texture,
  `uv += ((1 − |fract(uv / 2) × 2 − 1|) − uv) × flip`. En miroir vertical, Kex ajoute une hauteur
  de texture au décalage Y de la section haute et du milieu ancré en bas [Ghidra]. Une coordonnée en
  miroir ne se décale que d'un nombre pair de répétitions (Kex ajoute 512) : un nombre impair
  retournerait la texture, en hauteur comme en largeur.
- **Projection** : 74° de haut en bas, quelle que soit la forme de l'écran, pour le joueur comme pour
  les caméras (Kex `140189330`, Doom64EX) ; la N64 : 73,74°, soit 90° de large en 4:3. Dans UCZDoom,
  le 90 du réglage `fov` vaut exactement ces 74° (`D64_FieldOfView`). Sans Z-buffer (tri de l'arrière
  vers l'avant).
- **Ordre de dessin et mélange** [Ghidra] : Kex dessine la scène sans test ni écriture de
  profondeur (`1400530d0`), avec le mélange `SRC_ALPHA` / `ONE_MINUS_SRC_ALPHA` et sans rejeter de
  pixel. Les sous-secteurs vont de l'arrière vers l'avant (`140189950`) ; dans chacun : murs, sols et
  plafonds, puis ses sprites triés par distance. Un sprite est découpé par chaque sous-secteur qu'il
  traverse (`r_clipspritefragments` et `r_clipallspritetypes`, activés par défaut), mais jamais par un
  mur à une face, ni par le sol ou le plafond de son sous-secteur. Fait dans UCZDoom à
  l'étape 5.6 (choix de l'utilisateur) : réglage `d64_spriteblend` (activé par défaut), sprites
  mélangés sans test alpha et triés avec les objets translucides. UZDoom garde son tampon de
  profondeur. Les grilles (milieux masqués, sections et sols à trous) sont mélangées de même depuis
  la correction avant la phase 6 (réglage `d64_maskblend`, activé par défaut) : leurs texels
  transparents noirs, mêlés par le filtre, épaississent les barreaux d'un dégradé sombre, comme
  dans Kex.
- **Ce que la vue atteint** [Ghidra] (`140182310`, `140182090`, `140181e30`, `140189950`) : Kex parcourt les
  nœuds de la carte depuis la vue et laisse de côté ce que des murs plus proches cachent, la partie la plus
  proche comprise. Il ne dessine que les sous-secteurs atteints : leurs segs visibles, un par un, leur sol et
  leur plafond à eux (jamais ceux de tout le secteur), et les objets qui s'y trouvent. Derrière un mur, rien ne
  dépasse donc dans un ciel ouvert. Fait dans UCZDoom le 01/01/2027 (`hw_bsp.cpp`, `hw_d64pieces.cpp`, commande
  `d64_pieces`). Écart voulu : un objet dont le centre est caché garde la partie qui dépasse d'un coin de
  mur ; Kex l'efface en entier.
- **Alignement** [RE] [Ghidra] : comme Doom pour le haut et le bas (les hauteurs de texture divisent
  128). Milieu : avec DONTPEGBOTTOM, ancré en bas ; sinon avec DONTPEGTOP, **ancré à la hauteur 0 du
  monde** (`v = (décalage − z) / hauteur`, propre à Doom 64 ; 1 526 lignes à une face et 112
  masquées) ; sinon ancré en haut. Le milieu d'une ligne double face n'est dessiné qu'avec
  DRAWMASKED et se répète verticalement sur toute l'ouverture.
- **Hauteur du milieu d'une ligne à deux faces** (`1401854a0`) [Ghidra] : du sol au plafond du secteur
  **avant**, moins ce que couvrent les sections haute et basse ; une section `BLANK` n'enlève rien,
  ni la haute entre deux ciels. Avec BLENDING, les couleurs des deux bords sont celles du plafond
  arrière plus bas et du sol arrière plus haut, même si le milieu va plus loin. UZDoom, lui, laisse
  dépasser le milieu : de la pierre bouchait les vitres de DOOM64RR, et le dégradé des grilles
  était étalé. Fait dans UCZDoom le 30/12/2026 (`D64_MiddleRange`, `D64_SetMiddleGradient`).
- **Sections de mur** (Kex, `1401854a0`) [Ghidra] : haut dessiné si le plafond arrière est plus bas,
  sauf si les deux plafonds sont des ciels ; bas si le sol arrière est plus haut (sans exception pour
  le ciel). Les deux sont **à pleine hauteur** (haut : du plafond avant au plafond arrière ; bas :
  du sol arrière au sol avant), jamais coupées par l'autre plan du secteur avant, ce qui se voit
  au-dessus d'un plafond de ciel (piliers de MAP09) ; UCZDoom pose `ML_DRAWFULLHEIGHT` depuis la
  correction faite avant la 5.3. Une section dont la texture est l'entrée 1 (`BLANK`) **n'est pas dessinée** : on voit ce
  qui est derrière (le plus souvent le ciel, dessiné en fond). Le milieu d'une ligne à une face est
  toujours dessiné en mode opaque, sauf `BLANK`, que le décodeur ne rend jamais opaque
  (`140183ab0`) : il reste invisible et laisse voir le ciel du fond, comme sur la N64 (RE ne dessine
  jamais `BLANK`) ; la 2.2 le donnait noir à tort (corrigé à l'étape 5.1a). Les sols et plafonds
  gardent leur transparence (`140186e40`) : un sol `BLANK` est invisible (titre MAP33, MAP37), les
  grilles `C88` et `CASFL28` sont ajourées (fait à l'étape 5.1a-bis). Celui d'une ligne double face seulement avec
  DRAWMASKED et s'il n'est pas `BLANK`. Le haut et le bas sont opaques, sauf si la ligne a
  DRAWMASKED ou un milieu `BLANK` (et pas `?`) ; les pixels transparents d'une texture opaque
  donnent la couleur 0 de sa palette (noire pour les 18 textures concernées). Fait dans UCZDoom
  à la correction avant la 5.5 (grilles des portes de MAP10, MAP16 et MAP17) : ces sections haute
  et basse sont dessinées avec les murs masqués (test alpha), ou mélangées dans la passe
  translucide si leur texture a des pixels à moitié transparents (mods), comme Kex les mélange.
- **Plaques d'interrupteur** [RE] [Ghidra] (`R_WallPrep` / `R_RenderSwitch` de RE ; Kex `1401854a0`
  et `140184e10`) : un interrupteur n'est pas une section de mur mais une **plaque de 32 × 32**
  dessinée en plus, pour chaque côté de ligne dessiné (avec les textures et secteurs de ce côté).
  Les drapeaux `flags & 0x18000` la placent ; la texture vient d'une case que la section n'utilise
  pas (c'est aussi celle que `SWITCHMASK` fait basculer) :

  | Drapeaux | Section (doit être dessinée) | Texture | Haut de la plaque |
  |---|---|---|---|
  | `0x8000` | haute (plafond arrière plus bas, pas ciel) | bas si `SWITCHMASK = 0x4000`, sinon milieu | plafond arrière + décalage Y + 48 |
  | `0x10000` | basse (sol arrière plus haut) | haut si `SWITCHMASK = 0x2000`, sinon milieu | sol arrière + décalage Y − 16 |
  | `0x18000` | milieu (une face, ou double face avec DRAWMASKED) | haut si `SWITCHMASK = 0x2000`, sinon bas | bas du milieu + décalage Y + 48 |

  Plaque centrée sur le milieu de la ligne (sommets v1 / v2), 32 de large, 32 de haut, texture
  entière (les 22 textures `SWX` font 32 × 32), couleur « objets » du secteur avant du côté, sans
  dégradé. RE la place 2 unités devant le mur, Kex sans décalage (pas de tampon de profondeur).
  Dans les cartes [données] : 348 lignes à plaque (209 milieu, 129 basses, 9 hautes, 1 milieu
  double face). Doom64EX et DZDoom placent la plaque autrement (d'après `SWITCHMASK`).
- **Sols liquides** : Kex [Ghidra] (`140186e40`) : la texture du sol (après animation), opaque,
  décalée en X d'un compteur (+ 0,5 par tic, repli à 64, remis à 0 au début de la carte, sauvegardé,
  sans interpolation), puis l'entrée suivante de la liste (image courante + 1) à l'alpha 160, décalée
  en Y du même compteur en sens inverse ; avec `0x800`, les décalages du secteur s'ajoutent aux deux.
  RE, Doom64EX et DZDoom : couches inversées (texture + 1 opaque, puis le sol à l'alpha 160).
  UCZDoom depuis l'étape 5.3 : comme Kex (seconde couche dans la liste translucide des plans).
- **Taille des textures des sols et plafonds** : Kex [Ghidra] (`140186e40`) donne `u = x / 64`,
  `v = −y / 64` en répétitions, que le shader multiplie par la taille de la texture : une texture
  couvre toujours 64 × 64 unités, quelle que soit sa taille (128 × 128 et 256 × 256 de DOOM64RR,
  C54 de 16 × 128 en seconde couche d'un liquide de MAP23). UCZDoom depuis l'étape 5.3 : pareil
  pour tous les sols et plafonds des cartes Doom 64 (choix de l'utilisateur).
- **Ciels** (SKYDEFS) : nuages 64×64 `couleur × texture + dégradé`, avec tonnerre ; images 256 de
  large répétées 4 fois par tour ; feu 64×64 mis à jour un tic sur deux ; vide = couleur unie ;
  fondu du logo EVIL pour MAP33. **Kex** [Ghidra] : le ciel d'une carte est le dernier plafond dont
  la texture a une entrée SKYDEFS (n'importe quel nom), et seul ce numéro de texture est du ciel ;
  nuages `dégradé × 2` puis `CLOUD × base` à l'alpha 0x60 en perspective 74° ; éclairs ± 8 sur le
  rouge et le vert ; feu à 16 niveaux. Le ciel est un fond dessiné sur tout l'écran avant le
  monde quand un sous-secteur parcouru à l'image précédente avait un sol ou un plafond de ciel
  (`140182090`) : le vide d'une carte et les murs `BLANK` le montrent ; fond en fondu (EVIL) à la
  hauteur de l'écran, centré, sous un voile noir de même opacité. **Le ciel ne cache rien** : il
  n'y a pas de surface de ciel, et le monde se dessine par-dessus le fond, même au-dessus d'un
  plafond de ciel ou sous un sol de ciel. **Occlusion** (`140181e30`, comme Doom64EX) : une ligne
  ne masque jamais ce qui est derrière elle avec `0x200` ou `0x400`, ni si l'un des quatre plans de
  ses deux secteurs est le ciel ; sinon seulement si elle est à une face ou fermée (sol et plafond
  arrière à la même hauteur, plafond arrière ≤ sol avant, ou sol arrière ≥ plafond avant), quelles que
  soient ses textures. Détail : [kex/kex-notes.md](kex/kex-notes.md), « Ciels, brouillard et effets ».
  **UCZDoom** : SKYDEFS, choix du ciel, vide, image, fond et fondu faits à l'étape 5.1a
  (`d64_skydefs.cpp`, `d64_sky.cpp`, `hw_d64sky.cpp`) ; nuages et éclairs à l'étape 5.1b (plan en
  perspective 74°, du haut de l'écran à l'horizon ; défilement selon la vue ; éclairs tirés par
  `M_Random`, sons `SFX_113` / `SFX_114`) ; images du ciel toujours lissées comme dans Kex (modes
  `CLAMP_LINEAR…`, quel que soit le filtrage choisi) ; feu à l'étape 5.1c (lump FIRE à 16 niveaux,
  propagation un tic sur deux avec `M_Random` et la table du hasard, moitié haute de l'écran avec un
  dégradé des couleurs haute et basse). Correction avant la 5.3 : plus de portails de ciel d'UZDoom
  (`HWWall::SkyPlane`), ciel vu posé par `HWDrawInfo::DoSubsector`, occlusion de Kex
  (`D64_CheckClip`) et sections à pleine hauteur.
  - **Couleurs de SKYDEFS** [code machine] (correction avant la phase 6) : les trois premiers mots
    après `=`, en hexadécimal, coupés comme Kex (`140068a20`) : un nombre s'arrête à la première
    lettre, un `0` initial est un mot à lui seul. `5a 2a 00` donne donc (05, 0a, 02) ; un mot qui
    commence par une lettre (`d0`, `ff`) reste entier. Sans effet sur l'IWAD.
  - **Dégradé** des nuages et du feu : les deux couleurs, dans les trois rendus (même correction).
- **Transitions** [code machine, vidéo] (étape 6.4a, `d64_wipe.cpp`) : une carte quittée (fin, mort, recommencer, titre, autre carte) coule vers le
  bas en rougissant pendant 80 tics, puis s'éteint en 26 tics ; tout autre changement d'écran, partie chargée comprise, a le fondu de 26 tics seul.
  L'effet passe avant le chargement, musique arrêtée. Formule et écarts : `kex/kex-notes.md`, « Étape 6.4a ». `d64_wipe 0` : transitions d'UZDoom.
- **Console** [code machine, vidéo] (étape 6.4a) : utilisable pendant les transitions ; elle ne met pas la partie en pause (`d64_consolepause 1` : si).
- **Objets nightmare** [Ghidra] : silhouette verte calculée pixel par pixel (HSV : teinte 0,35556,
  saturation 1, valeur `V^0,816`, alpha = valeur) ; Doom64EX : couleur (64, 255, 0) et mélange
  `SRC_COLOR / ONE_MINUS_SRC_COLOR`. Étape 3.12b : dans le shader (OpenGL, Vulkan, GLES) pour les
  sprites des objets `D64NIGHTMARE`, dessinés dans la passe translucide ; leurs missiles aussi.

## 13. Objets et physique [RE] [Ghidra]

- **Table des objets Kex : 131 types** ; les Lost Levels n'en ajoutent aucun [Ghidra].
- Monstres [RE] : 3004 Zombieman 20 PV · 9 Shotgun Guy 30 · 3001 Imp 60 · 3007 Nightmare Imp 60,
  vitesse 16, alpha 180 · 3002 Demon 150 · 58 Spectre 150 · 3005 Cacodemon 400 · 3006 Lost Soul 60 ·
  69 Hell Knight 500 · 3003 Baron 1000 · 68 Arachnotron 500 · 71 Pain Elemental 400 ·
  67 Mancubus 600 · 16 Cyberdemon 4000 · 3013 Mother Demon 5000 · 3014 Cyberdemon titre ·
  3008-3010 bots marines.
- **IA des monstres** [Ghidra] (étape 3.9a, `d64_enemy.cpp` : `A_D64Look`, `A_D64Chase`,
  `A_D64FaceTarget`) :
  - vue seulement à la passe de vue de chaque tic, au dernier tic de chaque état, avant les
    mouvements ;
  - cible par défaut : le joueur 0 ; réveil quand il est vu, sauf de dos à plus de 80 unités, ou au
    bruit du secteur ;
  - mêlée à moins de 80 unités du centre ;
  - missile selon la distance (− 64, ou − 192 sans mêlée, au plus 200 sur 256) ;
  - 0 à 7 pas avant de choisir une direction (Doom : 0 à 15) ;
  - un monstre bloqué n'utilise que la ligne qui l'a bloqué (porte « utiliser ») ;
  - diagonales à 47000 / 65536.
- **Tirs instantanés** [Ghidra] (`D64_LineAttack`) :
  - départ à 12 unités au-dessus du milieu du tireur, fenêtre verticale ± 0,75 qui se resserre à
    chaque ouverture ;
  - premier objet tirable dans la fenêtre, touché au milieu de sa partie visible ; sinon arrêt sur
    la ligne qui ferme la fenêtre, puff à la hauteur de départ ;
  - pas de puff sur un côté avec `BLANK` ni sur le ciel ;
  - 3 gouttes de sang (petites sous 9 de dégâts) ;
  - lignes « tir » traversées activées.
  - UCZDoom : Zombieman (`A_D64PosAttack`, 3 à 24, ± 22°, 2048) ; les armes du joueur en 3.13.
- Mort [Ghidra] : objets lâchés à la mort, au sol, sans tomber ensuite (UZDoom : quand le cadavre
  cesse de bloquer) ; seuil de changement de cible 90 (Doom 100).
- **Missiles des monstres** [Ghidra] (étape 3.9b, `A_D64MissileAttack`, `d64_mobj.cpp`) :
  - départ à une hauteur fixe au-dessus des pieds (Imp 64), visé vers le milieu de la cible ;
  - son de départ joué par le missile ;
  - explosion aussitôt s'il n'a pas de place ;
  - **impact en fin de tic** : dégâts `(1 à 8) × dégâts` à l'objet touché, puis explosion
    (tics − 0 ou 1) ; ni mouvement vertical ni décompte le tic du choc ;
  - disparition contre une ligne à une face au milieu `BLANK`.
  - **objet du type du tireur** (correction avant la phase 6) : le missile explose sans le
    blesser ni tirer de hasard, sauf entre joueurs ; le tireur lui-même est traversé. Seulement le
    type exact : un Nightmare Imp blesse un Imp, un Baron un Hell Knight (la paire Hell Knight /
    Baron de Doom n'existe plus). Tirs instantanés, mêlée et charges des Lost Souls blessent aussi
    les objets du même type (les souffles n'ont que leurs propres exceptions). UCZDoom : chaque
    classe de `Doom64Monster` est sa
    propre espèce, et l'impact de fin de tic suit la règle d'UZDoom (`CanAttackHurt`, réglages de
    combats entre monstres compris).
  - Imp : griffe 3 à 24 à portée de mêlée, boule vitesse 10 (20 avec `-fast`), dégâts 3.
- **Demon** [Ghidra] (étape 3.9c, `Doom64Demon`) : santé 150, rayon 44, taille 100, vitesse 12 ;
  attente sur les images B et D ; morsure 4 à 32 (`A_D64MeleeAttack(4)`).
- **Sergent, Nightmare Imp, Spectre** [Ghidra] (étape 3.10a, `doom64monsters2.zs`) :
  - Sergent : 3 plombs de 3 à 15 (`A_D64SPosAttack`), lâche un fusil ;
  - Nightmare Imp : l'Imp en plus rapide (16), opacité 180, `SHADOW`, boule à 20 (opacité 100,
    inchangée par `-fast`) ;
  - Spectre : le Demon (rayon 50), opaque en attente, fondu à 48 sur 255 (− 8 par tic) quand il
    voit, mord ou a mal, retour à 255 (+ 8 par tic) à sa mort (`A_D64Fade`, fondus cumulés comme
    Kex).
- **Cacodemon, Lost Soul, Pain Elemental** [Ghidra] (étape 3.10b) :
  - Cacodemon : morsure 8 à 64 de près, sinon boule à 46 (vitesse 20, 25 avec `-fast`, dégâts 5) ;
  - vol : ± 4 par tic vers la cible, même pendant une charge (`D64_FloatTowardsTarget`) ;
  - Lost Soul : charge à 40 ; bloqué par un mur ou un objet solide, choc en fin de tic (3 à 24),
    puis retour à l'attente ; pas de rebond ; touché en charge, il reste suspendu ;
  - Pain Elemental : deux âmes à ± 30°, trois à sa mort ; aucune au-delà de 17 âmes ; une âme sans
    place ou derrière une ligne à une face est tuée et explose (128) ; à sa mort, opacité − 63
    trois fois, puis il disparaît.
- **Hell Knight, Baron, Arachnotron, Mancubus** [Ghidra] (étape 3.11a, `doom64monsters3.zs`) :
  - Baron et Hell Knight : griffe 11 à 88 sans se tourner, sinon boule à 48 (vitesse 15, 20 avec
    `-fast`, dégâts 8) ;
  - Arachnotron : pause de 20 tics en voyant sa cible, puis deux plasmas parallèles (20 unités à
    ± 45°, vitesse 25) tous les 7 tics, 5 tirs entre deux visées (`A_D64SpidRefire`) ;
  - Mancubus : bras levés 20 tics, trois paires de boules (50 unités à ± 45°, 69 au-dessus des pieds),
    l'une tournée de ± 22,5° aux deux premières, les deux de ± 5,625° à la troisième
    (`A_D64MissileAttack`, paramètre `turn`).
- **Cyberdemon, Cyberdemon du titre, Mother Demon** [Ghidra] (étape 3.11b, `doom64monsters4.zs`) :
  - Cyberdemon : seul monstre épargné par les explosions ; sabots et métal dans sa course ; trois
    roquettes (88 au-dessus des pieds, 45 unités à + 45°, vitesse 30, dégâts 20, fumée grise) ;
    à sa mort, 12 explosions tous les 4 tics autour de la moitié de sa taille ;
  - Cyberdemon du titre (MAP33) : immobile, vise l'objet de tid + 1 et tire toutes les 36 tics ;
  - Mother Demon : à moins de 600 unités, attaque : trois feux au sol (vitesse 20, dans sa
    direction et à ± 45°, qui laissent un feu qui s'éteint ; un joueur touché est projeté de
    + 15 vers le haut), puis quatre missiles guidés depuis ses bras (vitesse 18, pas au-delà de 9) ;
    sa douleur mène à la même attaque ; à sa mort, 32 explosions tous les 3 tics, puis elle
    disparaît ;
  - sons de vue, de mort et douleur de la Mother entendus partout.
- **Bots marines** [Ghidra] (étape 3.11c, `doom64bots.zs`, drapeau `D64BOT`) : 3008 (rouge, `PLA1`),
  3009 (bleu-vert, `PLA2`), 3010 (couleurs du joueur, immobile) ; 100 de santé, rayon 32, taille 87 ;
  - sans cible vue, un bot prend l'ennemi vivant le plus proche (pas un bot, jamais le joueur),
    même caché, et se réveille quand il le voit ; il ne vise le joueur que si celui-ci le blesse ;
  - six balles en 24 tics : 3008 et 3010 comme le Zombieman (3 à 24, sans visée verticale), 3009
    visées vers le haut ou le bas sur sa cible (3 à 15) ;
  - ils comptent comme ennemis tués et ne lâchent rien ; sons de douleur et de mort du joueur ;
  - les 20 bots de `DOOM64.WAD` sont dans MAP33 (la bataille du titre).
- **Riposte des monstres** [Ghidra] (étape 3.11c) : un monstre blessé se tourne vers l'attaquant
  (monstre, bot ou joueur) si son seuil est à 0 ; avec l'option de carte `0x200`, jamais, même vers
  le joueur.
- **Gravité des objets** : − 2 au départ, puis − 0,75 par tic (`Gravity 0.75` des classes Doom 64,
  posée à l'étape 3.11b).
- **Option `-fast`** [Ghidra] : seulement par la ligne de commande (la difficulté « Nightmare! » n'en
  prend que le dernier point, § 14) :
  - Demon et Spectre : tics des états de course, de morsure et de douleur ÷ 2, au moins 1 (états
    `Fast` d'UZDoom) ;
  - monstres sans temps de réaction au départ ;
  - missiles plus rapides (Imp, Baron et Hell Knight 20, Cacodemon 25 : `FastSpeed`) ;
  - IA : missile sans attendre la fin du décompte des pas, pas de nouvelle direction juste après
    une attaque.
- Marqueurs : 0 caméra, 14 destination de téléport, 2050 lanceur de fléchettes, 89 déclencheur
  invisible (touché, il joue la ligne de son tid sans être ramassé, § 9), 90 marqueur laser.
- Décorations et restes [RE] [Ghidra] : 42 types (34, 1003-1051, 2051, 24).
  - Aucun ne tombe ; 16 suspendus au plafond (z = plafond − taille + z de la carte), 15 solides.
  - Feux translucides (192 / 255, grand feu 140 / 255).
  - UCZDoom : classes `Doom64…` sur `Doom64Decoration` (étape 3.5a).
- **Tonneau** (1001) [RE] [Ghidra] : santé 20, rayon 16, taille 50 ; mort `BAR1` B-D 5 tics, E
  5 tics avec l'explosion : son 52, objet 90 (alpha 80) en x + 1, y + 1, z + 25, attaque de zone
  de 128, déclencheur à la mort. Attaque de zone : objets tirables dont le centre est dans un bloc
  à ± 128, distance carrée entière moins le rayon, sans test de hauteur, dégâts 128 − distance
  s'ils voient le point ; épargne le Cyberdemon. À la mort, la première image perd 0 ou 1 tic, et
  le tueur ne devient pas la cible. UCZDoom : `Doom64ExplosiveBarrel`, actions natives
  `A_D64BarrelExplode` et `A_D64Explode` (étape 3.5b).
- **Objet solide coincé** [Ghidra] : supprimé juste après sa création (et retiré des totaux) si
  sa boîte coupe une ligne bloquante ou à une face, ou chevauche un objet solide déjà là (blocs
  du BLOCKMAP de la carte, sans marge). 2 objets en difficulté moyenne, 6 en difficulté maximale.
- Objets : 1042-1044 artefacts (bits 1, 2, 4), 84 Unmaker, 82 super fusil à pompe, 83 megasphere,
  2045 visière, clés 5 / 13 / 6 et crânes 40 / 38 / 39 ; munitions et armes de Doom.
- **Tables** [Ghidra] : 131 objets, 797 états, 128 sprites ; celles de Kex sont **identiques à RE
  et à Doom64EX** champ par champ (seuls les numéros de sons suivent l'ordre de Kex). Chaque objet
  a une **palette** (0-2) et un **alpha** (Lost Soul 192, Nightmare Imp 180, invisibilité 176,
  feux 140 / 192…). Détails, adresses et sons : [kex/kex-notes.md](kex/kex-notes.md), « Acteurs ».
- `MF_GRAVITY` inversé : seuls les objets qui l'ont tombent [RE] [Ghidra] ; les autres restent à
  « sol + z de la carte ». Gravité [Ghidra, comme RE] : monstres −2 puis −0,75 par tic, joueur −2
  puis −1. Friction `0xD200` au sol pour tous les objets. À la mort : hauteur ÷ 4 et gravité
  ajoutée (sauf Lost Soul).
- **Déroulement d'un tic** [Ghidra, comme RE] : au plus un changement d'état par tic, action jouée
  après les mouvements de tous les objets ; un état à 0 tic dure 1 tic ; un état posé par une
  action, une douleur ou une mort joue son action aussitôt et annule l'action en attente ; le
  joueur fait exception. UCZDoom : drapeau d'acteur `D64LATECALL` (étape 3.4), porté par les
  classes de base `Doom64Monster`, `Doom64Missile` et `Doom64Decoration`, et utilisable par les mods
  en ZScript comme en DECORATE.
- **Collisions entre objets** [RE] : distance octogonale (`max + min / 2`), objets de hauteur
  infinie (décorations hautes de 16).
- **Mouvement du joueur** [Ghidra] : en entiers 16.16, avec les NODES, le BLOCKMAP et les SEGS du WAD ;
  un seul pas par tic, puis glissement ; un objet ramassé par essai ; le joueur bouge en dernier dans
  le tic (notes Kex, « Le mouvement du joueur, nombre par nombre »). UCZDoom : `d64_move.cpp`, étape
  D.3 ; réglage `d64_kexmoves` (1 : Kex ; 0 : mouvements et ordre d'UZDoom), toujours Kex en démo.
- **Mouvement des monstres et des missiles** [Ghidra] : les mêmes nombres. Pas des monstres : test de
  place du joueur. Missiles, âmes en charge, cadavres et sang : leur propre test (lignes puis choses
  de chaque case, en carré), en morceaux égaux de 16 unités au plus. Un secteur qui bouge revoit tout
  ce qui est dans ses cases. Fléchette : sang, ou fumée et son 84, là où elle touche. Notes Kex, « Les
  monstres et les missiles, nombre par nombre » ; UCZDoom : étape D.4, choses avec `D64PHYSICS`.
- **Vue, tirs, bruit, « utiliser »** [Ghidra] : les mêmes nombres. Vue : REJECT, puis NODES et SEGS, en
  unités entières, yeux aux trois quarts de la hauteur. Tir : cases du BLOCKMAP, une chose est touchée
  par la diagonale de son carré ; le poing et la tronçonneuse ne frappent qu'à la hauteur du joueur.
  Bruit d'un tir : une fois par secteur où se trouve le joueur. « Utiliser » : lignes dont la boîte touche
  celle du geste, de face, celles à special d'abord. Notes Kex, « La vue, les tirs, le bruit et
  « utiliser », nombre par nombre » ; UCZDoom : `d64_blocks.cpp`, `d64_shoot.cpp`, étape D.5.
- **Balancement et vue du mort** [Ghidra] : les mêmes nombres (étape D.6). Vue et arme : sinus et cosinus
  de `sinetable.lmp` ; mort : 5° arrondis (`0x38E38E3`) par tic vers le tueur.
- Joueur [RE] [Ghidra] : commandes `0xE000` (marche) / `0x16000` (course), en avant comme de côté,
  poussée × 2 au sol seulement (pas de contrôle en l'air), friction `0xD200` au sol (soit 9,74
  unités par tic en marchant, 15,30 en courant), rotation au clavier en dix paliers, ni saut ni vue
  haut / bas, marche 24, vue 56, portée « utiliser » **64** (Kex ; RE 70), corps à corps 80,
  recul de visée décroissant de ¾ par tic, téléport qui gèle 9 tics, atterrissage sous −8 : vue
  tassée et son 25. Vue : balancement sur la vitesse du joueur (`/ 4`, au plus 16, 20 tics par
  oscillation), retour après une marche d'un quart de l'écart puis + 0,5 par tic, minimum 28 ; à
  la mort, vue jusqu'à 8, phrase moqueuse toutes les 1 800 tics, renaissance seulement vue à 8
  (tirer ou utiliser). La limite de ±16 ne vaut que pour la poussée des dégâts. Détails : notes
  Kex, « Joueur ».
- Joueur, d'une carte à l'autre [Ghidra] : Kex crée un nouvel objet à chaque carte. Plus de blocage
  (233), plus de recul ni d'éclair du BFG, tid du nouveau départ (les 200 rendent la vue au joueur
  par ce tid). Hauteur : sol du secteur + `z` du départ (MAP23 : 360 ; MAP31 : 64), donc une chute. Gardés : santé, armure, armes, munitions, artefacts et lumière de la visière. UCZDoom :
  `D64_PlayerArrives`, `Doom64Player.Travelled` ; notes Kex, « Le joueur d'une carte à l'autre ».
- **Sons du joueur** [Ghidra] : joués par ses états, comme RE, mais sans le son de douleur que RE
  joue en plus dans `P_DamageMobj` : douleur 4 tics après chaque coup (son 20, `SFX_052`), cri de
  mort 10 tics après la mort quelle que soit la santé (son 39, `SFX_071`), gibs sous − 100 (son 23,
  `SFX_055`). Dans UCZDoom : sons de joueur `*pain…`, `*death` / `*xdeath` et `*gibbed` du SNDINFO
  Doom 64 (correction avant la phase 6).
- **Poussée des dégâts** [RE] [Ghidra] : dégâts × 25 / masse, en unités entières (arrondi vers le
  bas), dans la direction de l'infligeur vers la cible ; chute en avant (× 4, vers l'infligeur)
  une fois sur deux pour une mort par moins de 40 de dégâts, plus de 64 unités au-dessus de
  l'infligeur ; vitesse du joueur ensuite bornée à ± 16 sur chaque axe, aucune limite pour les
  monstres ; rien venant d'un joueur à la tronçonneuse. UZDoom : dégâts × 12,5 / masse, au plus
  32. UCZDoom : règle de Kex pour les objets `D64PHYSICS` (étape 3.6b).
- Monstres [Ghidra] : sur les points où RE et Doom64EX divergent, Kex suit RE pour la gravité, le
  modèle de tic, les attaques sans visée verticale et le corps à corps Baron / Hell Knight (11-88),
  et Doom64EX pour le Pain Elemental (plus de 17 âmes, recul 136), la Mother Demon (bras à vitesse
  18, ±90°) et les fondus du Spectre (sans condition). Tableau complet dans les notes Kex.
- Objets « nightmare » (option `0x1000`) [Ghidra] : santé × 2, missiles × 2 en vitesse, silhouette
  verte (§ 12). Étape 3.12a (drapeau `D64NIGHTMARE`) :
  - tout type d'objet ; déchiqueté sous − la santé de sa classe (pas − la santé doublée) ;
  - ses missiles le deviennent aussi et partent à 2 × la vitesse de leur classe, sans le bonus de
    `-fast` (boule de l'Imp : 20, avec ou sans `-fast`) ; les tirs tournés du Mancubus repartent à
    la vitesse de leur classe ; le feu et les missiles des bras de la Mother Demon ne changent pas ;
  - aucun dans les 40 cartes de `DOOM64.WAD`, 250 dans DOOM64RR.
- Armes [RE] [Ghidra] : Unmaker tir instantané par `P_LineAttack` (portée 4096, 10-80 par rayon ;
  1 / 2 / 3 artefacts = cadence / 2 rayons / 3 rayons, 1 cellule par rayon) ; BFG 40 cellules ;
  coordonnées 1 / 32 / 128, montée et descente 7 par tic ; visée automatique toujours active, portée
  1024, cône ±0,75.
- **Armes, première partie** [Ghidra] (étape 3.13a, `doom64weapons.zs`, fonctions de `Weapon` dans
  `doom64shared.zs`) :
  - dessinées dans un écran de 320 × 240 (échelle hauteur / 240), au repos à (1, 32) : le pistolet
    a son sommet à 154 / 240 de la hauteur, la main visible ;
  - balancement de Doom sans lissage (x ± bob sur 64 tics, y + bob sur 32), arrêt net quand le tir
    part ; montée et descente de 7 par tic ;
  - poing : 3 à 24 (× 10 en furie), portée 80, son seulement s'il touche ; tronçonneuse : 3 à 24 toutes
    les 2 tics, portée 80 + 1/65536, rotation de 4,5° vers la cible ; pistolet : une balle de 4 à 16
    toutes les 11 tics, la première droite ;
  - le joueur commence avec le poing, le pistolet et 50 balles ; touche 1 : poing / tronçonneuse ;
    la furie passe au poing ;
  - éclair des armes à l'opacité de Kex (100 pour `A_GunFlash`, 160 mitrailleuse, sinon 255) × celle
    du joueur ; il perd son premier tic dès qu'il est posé (Kex fait avancer l'arme puis l'éclair dans
    la même passe : 3 tics → 2 affichés).
- **Armes, deuxième partie** [Ghidra] (étape 3.13b) :
  - fusil (2001) : 7 balles de 4 à 16, jamais droites, toutes les 30 tics touche tenue ;
  - super fusil (82) : 2 cartouches pour 20 plombs de 5, 10 ou 15 (± 11,2°, pente ± 0,12), poussée
    de 2 vers l'arrière au sol seulement, chargement (sons 57, 58) ; choisi seul (munitions
    épuisées) avec au moins 3 cartouches ;
  - mitrailleuse (2002) : une balle toutes les 3 tics (la première droite), arme à ± 1 en x et à 31
    ou 35 en y selon la parité des balles, éclairs D puis C à l'opacité 160, rien sans balle ;
  - recul de la vue `0x2AA8000` (3,75°, × 3/4 par tic) pour les trois ; touche 3 : super fusil puis
    fusil ; objets de rayon 20, taille 16, 8 cartouches ou 20 balles (la moitié si lâchés) ;
  - les sons d'une même origine se superposent (Kex ne coupe jamais un son pour en jouer un autre).
- **Armes, troisième partie** [Ghidra] (étape 3.14a) :
  - missiles du joueur (`P_SpawnPlayerMissile`) : visée depuis la hauteur du départ (roquette 42,
    plasma et BFG 32), au centre puis ± 5,625° ; départ à 30 (roquette, BFG) ou 40 (plasma) unités
    devant ; explosion immédiate si un mur arrête la visée à moins de 50 unités ou si le missile ne
    peut pas avancer jusque-là ; un monstre tout près prend alors ((r & 7) + 1) × les dégâts du
    missile, puis le souffle (corrigé à l'étape 3.16b : la 3.14a ne donnait que le souffle) ;
  - lance-roquettes (2003) : éclair à l'opacité 100, roquette 8 tics plus tard, recul, poussée de 2
    vers l'arrière au sol, une roquette toutes les 18 tics touche tenue ;
  - fusil à plasma (2004) : une boule toutes les 4 tics (vitesse 40, dégâts 5 à 40), sans recul ; la
    bobine B, C, D tourne en boucle sur le calque de l'éclair ; bourdonnement (son 80) en boucle
    de l'échantillon 3426 à 47360 tant qu'aucune autre arme ne sort.
- **BFG** [Ghidra] (étape 3.14b, 2006) : son, éclair opaque 20 tics plus tard, boule 10 tics après
  (40 cellules, z + 32, 30 devant), un tir toutes les 40 tics touche tenue ; choisi seul avec plus
  de 40 cellules ; boule de vitesse 40, dégâts 100 à 800 ; à l'explosion : flash vert (0, n, 0) de
  n = 100 puis − 6 par tic pour le joueur qui a tiré, opacité 170 puis × 3/4 trois fois, 40 rayons
  sur 90° depuis le tireur (15 à 120 chacun, petite explosion au milieu de la cible).
- **Unmaker** [Ghidra] (étape 3.14c, 84) : selon les artefacts (0, 1, 2, 3) : 1, 1, 2 ou 3 lasers,
  un tir toutes les 8, 5, 4 ou 4 tics touche tenue ; deux lasers à − 1° et + 1°, trois écartés de
  3° à 12° selon la répétition ; l'angle n'avance qu'après un laser qui n'a rien touché ; 1 cellule
  par laser, 10 à 80 de dégâts sans sang ; le laser (une bande rouge `BOLT` de 1,4 unité face à la
  caméra) va de 30 unités devant le joueur, 40 de haut, jusqu'où le tir s'arrête, et disparaît par
  morceaux (découpés selon les nœuds BSP) en partant du joueur ; son bout s'efface ensuite.
- Ramassage [Ghidra] : messages `$p_got_*` de `Doom64.kpf` ; clés déjà possédées ramassées sans
  message ; munitions × 2 en difficultés 0 et 4. Mêmes quantités que Doom, sauf les bonus de santé
  et d'armure (+2, Doom +1) ; message du medikit selon la santé d'avant (sous 25) ; sons 24 (objets)
  et 78 (supercharge, mégasphère, bonus de pouvoir). UCZDoom : classes `Doom64…` dérivées des
  objets de Doom (étape 3.7a, `doom64items.zs`).
- Clés et artefacts [Ghidra] (étape 3.8, `doom64keys.zs`) :
  - clés : rayon 20, taille 16, pas en deathmatch, ne tombent pas ; image A puis A en pleine
    lumière, 5 tics chacune ; nouvelle clé : message, compteur de flash mis à 4 puis + 4 ; clé déjà
    possédée : ramassée sans message (son et + 4) ; son 24 ; carte **ou** crâne sur les verrous ;
  - artefacts (1042-1044) : rayon 20, taille 16, ABCDEDCB en pleine lumière, 4 tics chacune ;
    toujours ramassés, même possédés, message à chaque fois, son 24, + 4 au flash ; textes de Kex
    croisés : `ART2` → `$p_got_artifact3`, `ART3` → `$p_got_artifact2` ; gardés toute la partie ;
    Kex range leur message dans une ligne d'interface à part (phase 6).
- Bonus de pouvoir [Ghidra] : invulnérabilité 900 tics, invisibilité 1800 (joueur à l'alpha 127,
  clignotant pendant les 61 derniers tics), combinaison 1800, visière 3600 (lumière des cartes à
  plus grand de 300 et de la luminosité, plus 100, puis − 4 par tic une fois finie ; cette baisse
  continue dans la carte suivante), furie (santé
  100, poing), carte refusée si déjà connue. Voiles d'écran : flashs additifs (§ 12, étape 3.7c).
  UCZDoom : étape 3.7b.
- Hasard [Ghidra] : table `rndtable` de Doom, un index pour la simulation (`P_Random`) et un pour le
  ciel (`M_Random`), avancés avant chaque lecture, remis à 0 à chaque carte (comme RE), en nouvelle
  partie et pour une démo, gardés par les sauvegardes. Une carte tire d'abord un nombre par objet
  dont le premier état dure (MAP01 : 60). UCZDoom : `d64_random.cpp` (étape 3.16a : monstres,
  impacts, sons en paire ; 3.16b : armes du joueur, dégâts, mort, apparition, joueur mort ; specials
  et ciel avec les phases 4 et 5).

## 14. Déroulement du jeu [RE] [données]

- Sorties secrètes : 4 → 29, 12 → 30, 18 → 31, 1 → 32. Écrans de texte entre 8 et 9 et pour ces
  quatre sorties ; pas d'écran de stats vers MAP32 ; carte suivante ≥ 34 → finale (texte, défilement,
  défilé de 15 monstres).
- Sorties des cartes Kex [données] : 24 → 28, 27 → 1 (124), 29 → 5, 30 → 13 (interrupteur de tag 13, special
  copié par une macro), 31 → 19, 32 → 2 ; 28 et 39 → 99, 40 → 41 : cartes absentes, donc fin du jeu ; 33 (titre) → 34,
  mais Kex repart sur la boucle de titre (`14017f330`).
- **Textes de l'histoire et fin** [code machine, vidéo] (étape 6.5a, `doom64_story.zs`, `d64_story.cpp`) : image du cluster sur toute la hauteur, 32 tics
  d'attente, puis des lignes blanches centrées, une toutes les 43 tics (15 après un appui). Un appui continue ; avec `scrolltextend`, le texte monte
  pendant 240 tics. Fin du jeu quand la carte suivante n'existe pas : texte de sortie du cluster (MAP28, MAP39), sinon le titre (MAP40).
  Détail et écarts : `kex/kex-notes.md`, « Étape 6.5a ». `d64_storyscreen 0` : écran d'UZDoom.
- **Défilé** [code machine, vidéo] (étape 6.5b, `doom64_cast.zs`) : après un texte de sortie qui monte, 14 monstres puis « Our Hero », en boucle, sur EVIL ;
  nom en y 208, (255, 0, 0) ; sprite en (160, 180), filtre 3 points, lumière + 2 par tic jusqu'à 250. Douze images de marche, attaque (missile et mêlée en
  alternance), et ainsi de suite. Touches de rotation et flèches : un huitième de tour ; autre touche de jeu : mort, puis le suivant. Le menu l'arrête.
  Commande `d64_cast`. Détail et sons : `kex/kex-notes.md`, « Étape 6.5b ».
- **Démarrage et titre** [code machine, vidéo] (étape 6.8a, `doom64_startup.zs`, `d64_title.cpp`) : deux avertissements de 150 tics qu'aucune touche ne passe ; MAP33, toujours en « I Own Doom! », sans
  affichage ; fonte ; titre avec « Start » seul en (130, 180) et la musique MUSTITLE. Entre MAP33 et le titre, puis après 900 tics de titre sans autre menu : les démos (étape D.7). Pendant MAP33, une touche (sauf Ctrl
  et Alt) ou un bouton mène au titre. `d64_titlemap 0` : pas de MAP33 ; `d64_titledemos 0` : pas de démos ; `cl_nointros 1` ou `-nointro` : le titre tout de suite. Détail : `kex/kex-notes.md`, « Étape 6.8a ».
- **Crédits** [code machine, vidéo] (étape 6.8b, `doom64_credits.zs`, `d64_title.cpp`) : ligne « Credits » des options, au titre seulement ; écran de 640 × 480, une ligne tous les 16, qui part de y 480 et monte de 1 par
  tic, grande police centrée, titres rouges, rôles jaunes (192, 192, 0), noms blancs ; logos à 80 / 255 derrière, qui se remplacent en 60 tics ; sortie du noir en 15 ; musique MUSAMB01. À la fin, MAP33 ; une
  touche : le titre. Texte écrit par nous : `d64creds.txt`, qu'un mod remplace (lump `D64CREDS`) ; commande `d64_credits`. Détail : `kex/kex-notes.md`, « Étape 6.8b ».
- **Menus** [code machine, vidéos] (étape 6.6a, `doom64_menus.zs`, `menudef.txt`, `d64_menus.cpp`) : titre en y 20, lignes tous les 20, (192, 0, 0), crâne de
  8 images (4 tics chacune) en (− 37, − 9), jeu assombri de moitié, fondu de 13 + 13 tics entre deux menus, « More… » au-delà de y 180. Principal (115, 70), campagne
  (100, 80), difficulté (102, 80), pause (112, 80), Oui / Non (144, 96). La pause coupe la musique. Lost Levels débloqués par la fin du jeu
  (`d64_unlocklostlevels`). La molette fait défiler les longues listes. `d64_menus 0` : menus d'UZDoom. Détail : `kex/kex-notes.md`, « Étape 6.6a ».
- **« Features »** [code machine, vidéo] (étape 6.6b, `d64_features.cpp`) : dans la pause, une fois débloqué (`d64_unlockfeatures` : special 253, un mot de passe, ou à la main). Carte au choix, invulnérabilité,
  santé à 100, clés, armes et munitions, carte complète. `forcegodmode` et `clearcheats` de MAPINFO. Détail : `kex/kex-notes.md`, « Étape 6.6b ».
- **Après la mort** [code machine] (02/01/2027, `D64_RestartsOnDeath` dans `d64_menus.cpp`) : la carte recommence du début avec les armes de départ, comme « Restart Level » ; aucune sauvegarde n'est rechargée. Les
  sauvegardes automatiques d'UZDoom restent dans « Load Game », annoncées dans la console seulement. `d64_restartondeath 0` : la dernière sauvegarde, comme UZDoom. Détail : `kex/kex-notes.md`, « Après la mort du joueur ».
- **Sauvegarde rapide** [code machine] (étape 6.6b) : F6 et F9 sans question, dans une place à elle ; « Quick saved... ». `d64_quicksave 0` : questions d'UZDoom.
- **Réglages** [code machine, vidéos] (étape 6.6c, `doom64_settings.zs`) : Options (120, 64), Input (120, 64), Sound (102, 64), Display (96, 64), Language (118, 64), Mouse (112, 64), « Reset to
  Defaults » (120, 90). Valeurs dans une colonne à 144 ; réglettes de 108 sous leur ligne, un pas par tic au clavier ou à la manette, ou à la souris. Un texte trop long rapetisse le menu et éloigne la
  colonne. « Toutes les options » ouvre celles d'UZDoom. Nouveaux réglages : `d64_greenblood`, `d64_mouseaccel`, `d64_mousesmooth`. Détail : `kex/kex-notes.md`, « Étape 6.6c ».
- **Touches** [code machine, vidéo, données] (étape 6.6d, `doom64_bindings.zs`, `d64_keys.cpp`) : « Bindings » (104, 80), échelle 1,5, 29 commandes, touches en blanc à 176, une à la fois pendant 50 tics.
  « Enter Input For » : une touche de la commande est retirée, une autre ajoutée ; Échap annule. Noms des touches de `Doom64.kpf`, avec les lettres du clavier branché. « Reset Binds » : touches de départ,
  celles de `default.cfg` par-dessus celles d'UZDoom (`filter/doom64/engine/defbinds.txt`) ; une configuration existante ne change pas toute seule. « Autorun: On » ou « Off » sur la ligne blanche.
- **Console et menus** [code machine] (`D64_ConsoleKey`) : la touche de la console l'ouvre aussi par-dessus un menu, et la ferme sur tous les claviers. Le menu reste ouvert dessous. Détail :
  `kex/kex-notes.md`, « La console et les menus dans UCZDoom ».
- **Choix d'une arme** [code machine] [RE] (étape 6.6d, `Doom64Player`) : suivante et précédente sans boucler, de la tronçonneuse à l'Unmaker ; avant la tronçonneuse vient le poing. Les munitions ne
  comptent pas.
- **Contrôle** : `d64_checkmaps [carte]` lit les cartes Doom 64 chargées sans les charger. Elle liste
  ce que Kex fait et pas encore UCZDoom (« to do »), ce que Kex ne connaît pas non plus (« unknown
  to the Kex engine ») et des notes (sorties, verrous sans clé dans la carte, numéros d'objets
  d'UZDoom). IWAD : 0 « to do » (étape 4.8).
- 4 difficultés au menu de Kex [Ghidra] [EX] [RE], plus « Nightmare! », « Bring It On! » proposée par défaut :

  | Difficulté | Objets créés (flags) | Effets |
  |---|---|---|
  | Be Gentle! (`m_skill_gentle`) | `0x1` | dégâts reçus ÷ 2, munitions ramassées × 2 |
  | Bring It On! (`m_skill_bringit`) | `0x1` | aucun |
  | I Own Doom! (`m_skill_iown`) | `0x2` | aucun |
  | Watch Me Die! (`m_skill_wmd`) | `0x4` | aucun |
  | Nightmare! (`D64_SKILL_NIGHTMARE`) | `0x4` | munitions ramassées × 2 ; les monstres attaquent sans pause |

  « Nightmare! » est cachée dans Kex : `-skill 5 -warp 1` seulement. UCZDoom la met au menu (demande de l'utilisateur, 31/12/2026), avec les
  règles de Kex : ni monstres plus rapides (`-fast`), ni retour à la vie. Détail : `kex/kex-notes.md`, « La difficulté cachée ».
- Campagnes au menu (`m_choose_campaign`) : « DOOM 64 » (MAP01) et « The Lost Levels » (MAP34).
- **Démos** [données] [Ghidra] (étape D.1, `d64_demo.cpp`) : `DEMO1LMP` à `DEMO4LMP`, sur MAP03, MAP09, MAP17 et MAP32, « I Own Doom! ». 13 mots de configuration des boutons, 1 de sensibilité, puis un mot par tic ;
  le premier est sauté. Rotation à la vitesse de course seulement si le joueur n'avance ni ne recule et si le stick n'est pas à 0 en hauteur. « Demo » rouge centré en y 10, ni santé, ni munitions, ni messages, champ de vision de
  départ. Ni la souris ni la manette ne bougent la vue, qui tourne en douceur. Fin : START, la fin des mots, la sortie de la carte ou la mort, avec la fonte ; une touche, avec le fondu. Puis le titre. `d64_playdemo <1 à 4>`, ou `d64_playdemo <lump> <carte>`. Elles sont
  synchronisées avec Kex jusqu'au dernier tic (étape D.5) ; les réglages de la partie prennent leur valeur de départ pendant ce temps. Dans la boucle du titre (D.7) : démos 1 à 3, la 4ᵉ si elle est débloquée ; START mène à la suivante, après 26 tics de noir ; la sortie de la carte mène au titre ; un joueur mort qui veut renaître fait repartir la carte seule, sans touches. Mesure (D.2) : `d64_demotrace <fichier>` écrit l'état du jeu à chaque tic, à comparer avec la console et Kex ; `d64_demofast 1` joue sans image.
- **Statistiques** [code machine, vidéo] (étape 6.4b, `doom64_statscreen.zs`) : un écran, sur l'image EVIL et la musique MUSDONE. Kills, Items et
  Secrets montent de 4 par tic, 61 tics entre deux lignes ; le temps vient avec la fin des secrets ; 61 tics plus tard, la carte suivante et son
  mot de passe. Tirer ou utiliser : tout montrer, puis continuer. Pas d'écran si la carte ou le cluster de la suivante a `nointermission`.
  Places, sons et écarts : `kex/kex-notes.md`, « Étape 6.4b ». `d64_statscreen 0` : écran d'UZDoom.
- **Mots de passe** [Ghidra] [RE] [vidéo] (`d64_password.cpp`) : 16 signes, mêmes que sur la N64 ; format dans `kex/kex-notes.md`, « Étape 6.4b ». « Nightmare! » : bit `0x40` de l'octet 5, que Kex ne lit pas.
  Commande `d64_password` : celui de la carte suivante ; `d64_password <mot>` : ce qu'il contient.
  Menu « Password » [code machine, vidéo] (étape 6.7a, `doom64_password.zs`, dans Options) : grille de 32 signes depuis (84, 60), 16 places en y 160 ; clavier, souris, manette. Le mot est lu au 16ᵉ signe :
  la partie commence, ou « Invalid Password ». Le mot de la dernière carte finie y reste jusqu'à une nouvelle partie. Trois mots secrets débloquent la 4ᵉ démo (`d64_unlockhecticdemo`),
  ou tout. Un mot vers MAP01 débloque « Features », un mot vers une Lost Level les Lost Levels. Détail : `kex/kex-notes.md`, « Étape 6.7a ».
  Menu caché « Development » [code machine, vidéo] (étape 6.7b, `doom64_development.zs`), ouvert par les deux mots secrets qui débloquent tout : God, Demigod (santé 10 au lieu de la mort), Noclip,
  « Freeze Playloop » (tout s'arrête sauf le joueur), « Lock Monsters » (sauvegardé), images par seconde, armes, choix de la carte (MAP33 comprise, par un fondu), défilé, « Features » et Lost Levels.
  Détail : `kex/kex-notes.md`, « Étape 6.7b ».
- **Affichage en jeu** [Ghidra] [données], étape 6.2a, écran virtuel de 320 × 240 : nombres rouges (255, 0, 0, 160) en grande
  police, centrés, y 215 : santé x 49, munitions x 160 (arme demandée, sinon arme en main ; rien sans munitions), armure
  x 271. Libellés gris (104, alpha 180) centrés au-dessus, y 203 : `STATUS` (anglais), `STFR`, `STDE`, `STIT`, `STES`. Clés de 9 × 10,
  y 216, x 78 bleue, 88 jaune, 98 rouge, crânes à la place des cartes, alpha 160. Une clé refusée clignote : 8 tics cachée,
  8 tics visible, trois fois, son 24 à chaque apparition. Caché sous la carte automatique.
- **Messages** [Ghidra] [données], étape 6.2b : petite police, à partir de (20, 20), lignes de 8. Trois sortes, une ligne chacune,
  de haut en bas : artefacts en rouge (255, 0, 0), secrets en jaune (255, 255, 0), tout le reste en blanc. Un message remplace celui de sa
  sorte, reste 120 tics, perd 8 d'alpha par tic, disparaît au 150ᵉ. Texte coupé au dernier espace avant x = 300. Cachés sous un menu,
  sans fondu sur la carte automatique. Objet secret : `$p_got_secret_item`, sans son.
- **Carte automatique** [Ghidra] [données], étape 6.3 : la touche montre les sols, puis les lignes, puis ferme. Vue de dessus à 45°, tournée avec
  le joueur, hauteur 850 au début de chaque carte, 200 à 3000. Sols : contours `LEAFS` des sous-secteurs dont la ligne du premier seg a été vue.
  Lignes : rouge (164, 0, 0) une face ou secret, jaune (204, 204, 0) special, brun (138, 92, 48) deux faces, gris (128, 128, 128) montrée sans avoir été
  vue ; le tout doublé par la luminosité d'écran. Triangle vert de 32 unités. Titre en (20, 20), artefacts en bas à droite. « Utiliser » tenu :
  la souris déplace la vue. Réglage `d64_automap` (0 : carte d'UZDoom).
- MAPINFO Kex : clés `levelnum, music, classtype, cluster, exitdelay, forcegodmode, clearcheats,
  nointermission, continuemusiconexit, compat_collision` ; clusters `pic, pic_x, pic_y,
  scrolltextend, nointermission, entertext, exittext` [données]. Sens [EX] [Ghidra] :
  `classtype` 0 = carte normale, 1 = carte « fun » (MAP25-27, 40), 2 = carte seule (titre de l'automap
  sans « Level N »), 3 = Lost Levels (Kex) ; `exitdelay` = tics d'attente entre la sortie et la fin de
  carte (15, ou 120 avant la finale) ; `forcegodmode` = joueurs invulnérables (titre) ;
  `clearcheats` = retire l'invulnérabilité au début ; `continuemusiconexit` = la musique continue ;
  `compat_collision` = collisions d'origine (1 par défaut dans Kex) ; `nointermission` (carte ou
  cluster) = pas de statistiques, passage à la finale ; `pic_x`, `pic_y` = position de l'image ;
  `scrolltextend` = le texte défile à la fin.
- **Textes** (`Doom64.kpf`, `localization/loc_{english,french,german,italian,spanish}.txt`)
  [données] : UTF-8 sans BOM, une entrée `clé = "valeur"` par ligne, commentaires `//`, échappements
  `\n`, blocs `#ifdef KEX_PLATFORM_NX/ORBIS … #else … #endif` pour les consoles (branche `#else` sur
  PC) ; environ 614 clés (`map_name_XX`, `cluster_text_X`, `m_…`, `in_…`, `f_…`…), dont deux en
  double à cause des blocs de plateforme. Les noms de cartes restent en anglais dans les cinq
  langues (sauf un en allemand). Codes `/r` `/l` `/u` `/d` isolés = flèches gauche, droite, haut, bas ; UCZDoom les
  change en flèches Unicode à la lecture.
- **Polices** [données] [Ghidra], étape 6.1 : images du WAD, lettres grises × couleur du texte, sans filtre.
  - Grande, `SYMBOLS` : largeurs variables, bas des lettres à y + 14, espace et signe absent 6, ligne 16 ;
    majuscules à accent grave, aigu ou circonflexe sans leur accent.
  - Petite, `SFONT` : cases de 8 × 8, minuscules = majuscules, ligne 8.
  - Dans UCZDoom : `BigFont` et `SmallFont`, couleurs `Doom64Red` (192, 0, 0), `Doom64BrightRed` (255, 0, 0),
    `Doom64Yellow` (255, 255, 0), commande `d64_fonts [texte]`. Un mod remplace les images (`SYMBOLS`, `SFONT`) ou
    les polices (`FONTDEFS`, `fonts/bigfont`, `fonts/smallfont`, `BIGFONT`, `SMALLFNT`).

## 15. Audio [données] [RE] [EX] [Kex]

- Son n **de Kex** = lump WAV `SFX_%03d` avec n + 32 (n = 92 → `SFX_0124` ; 0 = `NOSOUND`),
  PCM 16 bits mono 22 050 Hz [données] [Kex]. Les numéros de Kex ne sont **pas** ceux de
  l'énumération de RE / EX (`sfx_doorup` = 17 dans RE, porte = 15 dans Kex → `SFX_047`) : table des
  mécanismes dans [kex/kex-notes.md](kex/kex-notes.md), « Sons ». UCZDoom : SNDINFO
  `filter/doom64/sndinfo.txt` (étape 2.5f) ; lecture des WAV par libsndfile.
- Distance : RE : volume plein sous 200 unités, puis `127 × (1700 − d) / 1500` (linéaire) ; Kex :
  mêmes bornes, mais `v × (v / 127)²` (cubique) [Kex] ; UCZDoom suit Kex (`$rolloff * custom 200
  1700`, courbe construite par `sound/d64_sound.cpp`). Volume propre à chaque son (Kex,
  `2 − 10^(t / 120)`) → `$volume` du SNDINFO. Écho selon les flags du
  secteur : voir plus bas.
- Musique : 24 fichiers MIDI ; les numéros de programme sont des **instruments Doom 64 (non General
  MIDI)**, joués avec `DOOMSND.DLS` ; marques de boucle `FF 7F 02 00 23` (début) et `FF 7F 04 00 20 xx xx`
  (fin) [données]. RE et EX : chaque piste boucle à part ; Kex : une seule boucle, du début le plus tardif
  à la fin la plus tardive, et MUSTITLE en entier [Kex]. UCZDoom suit Kex (étape 7.1a, `sound/d64_music.cpp`,
  FluidSynth) ; `d64_musicdls 0` : synthétiseur et boucles d'UZDoom.
- Musique, gauche et droite : position donnée par le morceau (CC 10) seulement, partage `√((1 ± p) / 2)` ;
  celle des instruments de la banque ne compte pas [Kex] ; elle compte sur la N64 [RE]. Filtre passe-bas de
  12 dB par octave à 2 500 Hz, sauf sur les morceaux 20 à 23 [Kex] ; `d64_musicfilter` (étape 7.1b).
- Volumes : musique 0,5 et sons 0,85 au départ ; musique × 0,5 × 1,1, sons × 0,5 × 0,85 × distance × volume du
  son [Kex]. RE et EX : 80 sur 100. UCZDoom : `d64_musicvolume` et `d64_soundvolume`, à part de ceux des autres
  jeux ; le 0,5 commun est le volume général d'UZDoom, dont c'est la valeur de départ (étape 7.2).
- Place : `128 − 160 × sinus` sur 128 (RE et EX : 96), puissance constante ; son qui part au-delà de 1 700
  unités : pas joué ; six départs du même son par tic, 32 en tout ; un son n'en coupe pas un autre du même objet,
  sauf un projectile qui explose [Kex]. UCZDoom : `d64_soundplace` (étape 7.3).
- Écho : choisi au départ du son par le secteur de sa source, `0x1` (« Echo Sounds ») et `0x2` (« Heavy Echo
  Sounds »). Kex : 1,75 s ; 3 s ; 4 s avec les deux, même force. RE et EX : une seule grande salle, envoi 16 ou 32,
  `0x1` gagne. Rien pour un son sans source (menus, objets ramassés, tonnerre). UCZDoom suit Kex : `d64_reverb`,
  `filter/doom64/reverbs.txt` (étape 7.4).

## 16. Pièges pour UZDoom

- BLOCKMAP sans 0 initial ; objet de type 0 = caméra ; flag `0x800` = bloque tout.
- Éclairage additif × couleur (pas des niveaux de lumière Doom).
- Cadence 30 Hz (UZDoom : 35 Hz).
- MIDI non General MIDI, avec ses propres marques de boucle (lues depuis l'étape 7.1a).
- Deux textures « ? » dans le WAD.
- `uint8_t special` dans `P_ActivateLine` / `P_ChangeSwitchTexture` d'UZDoom (tronque ≥ 256).
