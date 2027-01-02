# Notes de comportement — DOOM 64 Kex (Nightdive, 2020)

Ces notes décrivent le **comportement** de l'exécutable Kex, observé par rétro-ingénierie, pour
que UCZDoom le reproduise fidèlement. Elles ne contiennent **aucun code** de l'exécutable (code
propriétaire) : seulement des faits, des valeurs et des adresses permettant de les revérifier.

## Exécutable analysé

| Élément | Valeur |
|---|---|
| Fichier | `DOOM64_x64.exe` (installation Steam, identique à la copie de travail) |
| Taille | 6 136 320 octets |
| SHA-256 | `9fe16f104112a03313337147c3b20edb42c6691be4e09a9fe6af2bfd90d29496` |
| Base d'image | `0x140000000` (adresses ci-dessous valables pour ce fichier uniquement) |

**Origine du code** : les chemins de compilation restés dans l'exécutable
(`F:\devstuff\doom64ex\kex3_osiris\source\p_setup.cpp`) montrent que le Doom 64 de Kex est le code
de **Doom64EX porté sur le moteur Kex3**. Doom64EX est donc la bonne référence de départ ; les écarts
relevés ci-dessous priment sur EX.

## Méthode

- Ghidra 12.2 en mode headless (JDK 25, Temurin 25.0.5.1), import et auto-analyse : 13 059 fonctions.
- Script d'export `ExportKexDecomp.java` : chaînes et fonctions qui les utilisent, liste des
  fonctions, décompilation ciblée et complète. Projet et exports **hors du dépôt**
  (`D:\UZDOOM64\ghidra`).
- Particularité de l'environnement : lancé depuis une application Windows empaquetée (MSIX),
  Ghidra voit ses écritures dans `%APPDATA%` virtualisées ; avec Java 25, cela casse le module
  OSGi (Felix : « The data file must be inside the data dir »). Solution : `XDG_CONFIG_HOME`,
  `XDG_CACHE_HOME` et `TEMP` pointés vers `D:\UZDOOM64\ghidra\`.

## Fonctions repérées

| Adresse | Rôle (identifié par ses messages) |
|---|---|
| `140178df0` | `P_SetupLevel` : chargement d'une carte (`p_setup.cpp`) |
| `1401772d0` / `140177b00` / `140177890` | `P_LoadSectors` / `P_LoadSideDefs` / `P_LoadLineDefs` |
| `1401774e0` / `140176fc0` / `1401771b0` / `140177d00` | nœuds / segs / sous-secteurs / blockmap |
| `140177f30` / `14017e3c0` | `P_GroupLines` / specials au démarrage |
| `1401741a0` | chargement d'une **sauvegarde** (`p_savemgr.cpp`) |
| `140176cf0` | table de hachage des textures (`T_START`..`T_END`) |
| `140177690` | `P_LoadLeafs` |
| `140177890` | `P_LoadLineDefs` |
| `140163410` | `P_SpawnMapThing` |
| `140164a80` | `PIT_CheckLine` (collision avec les lignes) |
| `14017a910` | exécution des specials de ligne (gros aiguillage) |
| `14017dfb0` | `P_AddSectorSpecial` |
| `140155910` / `1401565c0` / `140157c80` | parseurs SKYDEFS / MAPINFO / ANIMDEFS |
| `1401933e0` / `140193cf0` / `140193180` | DOOMSND.DLS / musique (`DM_START`) / sons (`DS_START`) |
| `1401953d0` / `140194a50` / `140195480` / `140193960` | sons : jouer depuis une origine / démarrer un son / volume et panoramique selon la distance / volume du canal |
| `140031050` | variable `p_fixlineskips` (1 au départ) |
| `14002bd00`, `140030740`, `140032820` | variables de luminosité (`g_brightness`, `r_brightness`) |

## Questions tranchées

### 1. Flag de ligne `0x800` : bloque tous les déplacements

Dans `PIT_CheckLine`, sur une ligne à double face :
- un projectile ignore `BLOCKING` (0x1) et `BLOCKMONSTERS` (0x2), comme dans Doom ;
- **si le flag `0x800` est présent, la ligne bloque tout objet en mouvement** : projectiles,
  monstres **et joueurs** ;
- sinon, l'ouverture est calculée normalement, et la ligne est ajoutée aux lignes à déclencher si
  son special porte le bit « traverser » `0x1000` (64 au maximum, message « spechit overflow »).

⇒ Kex suit **RE** (bloque les projectiles, et même tout mouvement) et **non Doom64EX** (où `0x800`
règle l'alignement de la texture du milieu).

### 2. Mot special des lignes

`special & 0x1FF` ≥ 256 → macro d'index `(special & 0x1FF) − 256`, vérifié contre le nombre de
macros de la carte (« linedef %i has unknown macro »). Structure interne d'une ligne : flags 32 bits
à `+0x18`, special `+0x1C`, tag `+0x1E`, côtés `+0x20/+0x22`.

### 3. `P_SpawnMapThing` et options des objets

| Élément | Comportement Kex |
|---|---|
| Type 1 | mémorisé comme départ du joueur 1, pas d'objet créé ici |
| Difficulté | skill 0 et 1 → bit `0x1` ; 2 → `0x2` ; 3 et 4 → `0x4` |
| Type inconnu | message « Unknown type », objet ignoré |
| `0x20` (spawn) | objet **retenu** dans une liste (bit effacé), créé plus tard par le special 224 |
| Hauteur | sol (ou plafond si le type a `SPAWNCEILING`) + z de la carte |
| Angle | arrondi au multiple de 45° |
| `0x8` | `MF_AMBUSH` |
| `0x40` | déclencheur au toucher (`MF_TRIGTOUCH`) |
| `0x80` | déclencheur à la mort (`MF_TRIGDEATH`) |
| `0x100` | `MF_COUNTSECRET`, et le total de secrets de la carte augmente |
| `0x200` | `MF_NOINFIGHTING` |
| `0x1000` (nightmare) | **points de vie × 2** et flag d'objet `0x20000000` (aspect « nightmare ») |
| `0x10`, `0x400`, `0x800` | non testés dans cette fonction |
| Objet solide coincé | **supprimé** (« Stuck mobj… was removed »), retiré des totaux d'ennemis et d'objets |
| Durée d'état initiale | tirée au hasard avec la table `rndtable` vanilla |

### 4. Types d'objets

La table des objets de Kex compte **131 types**. Tous les types utilisés par les 40 cartes y
figurent (sauf le type 1, traité à part) : **les Lost Levels n'ajoutent aucun type d'objet.**
Index notables : 1-3 bots marines (3008-3010), 17 Cyberdemon titre (3014), 19 Mother Demon (3013),
20 caméra (0), 22 lanceur de fléchettes (2050), 23 déclencheur (89), 24 marqueur laser (90).

### 5. Specials de ligne

L'aiguillage gère **99 numéros**, exactement ceux de RE : 1-6, 8, 10, 16, 17, 19, 22, 25, 30, 31,
36-39, 43, 44, 52-54, 56-59, 66, 67, 90-94, 100, 108-110, 117-119, 121-125, 141, 200-210, 212,
214, 218-254. Les numéros 211, 213 et 215-217 n'y figurent pas (sans effet, comme dans RE).
**Les Lost Levels n'ajoutent aucun special.** Le special 30 a bien un cas dans l'aiguillage, mais
il crée un déplacement de sol sans vitesse ni destination : le secteur reste occupé et ne bouge
pas, comme dans RE où son code est absent (Doom64EX, lui, monte le sol au voisin suivant). Détails
des specials de base dans « Specials de base » ci-dessous.

### 6. Hachage des textures

Formule identique à celle du wadgen de Doom64EX (départ `0x4E67C6A7` = 1315423911,
`h ^= toupper(c) + h·32 + (h >> 2)` sur 8 caractères au plus, 16 bits). La table suit l'ordre des
lumps entre `T_START` et `T_END`. La recherche est **linéaire depuis le début** : en cas de
collision, **la première texture gagne** ; un hachage inconnu donne la texture d'index 0 (« ? »).
Utilisée pour les textures des côtés et pour les sols/plafonds des secteurs.

### 7. Filtrage des textures et shaders

La variable `r_filtering` (enregistrée en `140032e20`, option de menu « Filtrage : ») vaut **1 par
défaut** ; sa description indique qu'à 0 le filtrage « au plus proche » est utilisé. Les shaders
`progs/doomSceneFilter` (filtre 3 points de la N64) et `progs/doomSceneNoFilter` sont chargés en
`140032580` et `140032660`. `st_hudlinearfilter` (`140033610`) vaut 0 : HUD sans filtrage linéaire.
**Par défaut, Kex dessine donc le monde avec le filtre 3 points.** Les sources de ces shaders, sous
GPL v2+, sont décrites dans [kex-shaders.md](kex-shaders.md). Le rappel de `r_filtering`,
`140187f30`, choisit le shader ; l'arme est toujours dessinée sans filtre (`140191d20`). Vérifié et
porté à l'étape 5.5 (section « Étape 5.5 dans UCZDoom »).

### 8. Textures : liste, mods, décodage, animations

- **Liste** : `R_InitTextures` (`140182fa0`) prend les lumps entre `T_START` et `T_END` dans l'ordre
  du répertoire, lit seulement la taille (en-tête PNG), met les traductions de texture et de palette à
  l'identité et retient `firstSWX` (premier nom en « SWX », n° 332 dans l'IWAD). Le hachage
  (`140176cf0`) est reconstruit à chaque niveau ; côtés (`140177b00`) et secteurs (`1401772d0`)
  cherchent dans l'ordre (premier trouvé, inconnu → 0).
- **Mods** : `W_Init` (`140199240`) exige les sections de l'IWAD ; pour un PWAD, `T_START`/`TT_START`,
  `S_START`/`SS_START`, `DM_`, `DS_` sont acceptés. La fusion (`14019bc60`) retire de la section T
  toute texture de même nom qu'une texture du PWAD, puis insère les textures du PWAD à la fin de la
  section, dans leur ordre.
- **Décodage** (`1401825d0`, libpng 1.6.12) à la demande : PNG 4 bits → palette N = entrées
  N×16..N×16+15 du PLTE (palette 0 si trop court) ; PNG 8 bits, N = 1 à 15 → lump `PAL` + 4 lettres
  + N (ex. `PALSARG1`) ; N = 16 = mode synthétique des objets « nightmare ». Transparence = `tRNS`
  seulement. Mode opaque (`1400973d0`) pour les murs sauf `ML_DRAWMASKED` ou `BLANK` (n° 1).
- **Mémoire vidéo** (`140183d30`) : 4 pages de 1024×1024 RGBA8 (tableau « DoomVirtualTexture »),
  adresse = décalage linéaire, remplacement des blocs les moins utilisés.
- **Animations** : lecteur ANIMDEFS `140157c80` (`animpic`, `restartdelay`, `frames`, `speed`,
  `rewind`, `cyclepalettes` ; mots inconnus ignorés ; un seul lump, le dernier ; une définition du
  même nom remplace la précédente, voir l'étape 5.4) ; préparation au chargement du niveau
  (`14017a470`, image courante −1) ; chaque tic (`14017d950`, appelé par `P_Ticker`) : la pause
  `restartdelay` décompte d'abord, puis un pas toutes les speed + 1 tics ; image = base + n° (lumps
  consécutifs) ou, avec `cyclepalettes`, palette = n° ; en fin : pause, puis aller-retour (`rewind`)
  ou retour à l'image 0.
- **Interrupteurs** (`14017a910`) : flags 0x2000 / 0x4000 / 0x6000 = haut / bas / milieu ; nouvelle
  texture `((tex − firstSWX) ^ 1) + firstSWX` ; retour après 15 tics (`14017e720`).
- **Sol liquide** (flag de secteur 4) : seconde couche = texture + 1, défilement +0,5 par tic.

## Chargement d'une carte (`140178df0`, analyse de la phase 2)

- Ordre : table des textures, ouverture du WAD imbriqué, MACROS, VERTEXES, SECTORS, SIDEDEFS,
  LINEDEFS, SSECTORS, BLOCKMAP, NODES, SEGS, LEAFS, REJECT, LIGHTS, regroupement des lignes, THINGS,
  préchargement des textures, animations, specials.
- Kex utilise **les nœuds, segs, sous-secteurs et LEAFS de la carte** (pas de reconstruction).
- BLOCKMAP lu tel quel : ses listes sont parcourues dès le premier élément (pas de 0 à sauter).
- SECTORS : textures de sol et de plafond par hachage ; la texture de plafond sert aussi à
  retrouver la définition du ciel (SKYDEFS).
- THINGS : le type 1 mémorise le départ du joueur ; angle = `(angle / 45) × 45°` ; un objet dont le
  bit de difficulté manque n'est pas créé ; bit `0x20` : mis en réserve pour le special 224.

## Mods : chargement (vérifié avant l'étape 2.7)

- **PWAD** : `W_Init` (`140199240`) ajoute chaque fichier qui suit `-file` (jusqu'au paramètre
  suivant en `-`) ; la fusion (`14019bc60`) traite `T_`/`TT_`, `S_`/`SS_`, `DS_`, `DM_` (voir
  « Textures »). Les autres lumps (`MAPINFO`, `SKYDEFS`, `ANIMDEFS`, `PAL…`, images) restent globaux ;
  `G_START`/`G_END` n'est pas une section pour Kex.
- **Cartes** (`14019a670`) : nom `MAP%02d` ; si le lump qui suit s'appelle `THINGS`, la carte est
  « à plat » dans le WAD (drapeau `14072e66e`) et ses lumps sont lus à la suite du marqueur, par
  position (1 `THINGS` … 13 `MACROS`) ; sinon le lump est un WAD imbriqué. Le reste (`SCRIPTS`, source
  des macros enregistrée par Doom Builder 64) n'est jamais lu. Doom64EX (`W_CacheMapLump`) et RE ne
  connaissent que les cartes imbriquées.
- **MAPINFO** (`1401565c0`) : un nombre en `0x…` est lu par `strtol` (hexadécimal), tout autre par
  `atoi` (décimal). Le découpeur de mots (voir « SKYDEFS ») coupe `levelnum = 08` en `0` et `8` :
  Kex lit 0 et saute le 8. Sans effet trouvé, car il cherche les cartes par leur nom, `MAP%02d`
  (`140157a90`, `140157bb0`) ; UCZDoom lit 8 (UZDoom y voyait un nombre octal invalide).
- **Archives `.kpf`** (`kpf.cpp`, `1400601e0`) : zip chargés par `-file` (ou tout paramètre qui
  contient `.kpf`) et tous ceux du dossier `mods/` ; fichiers lus par chemin :
  `localization/loc_*.txt`, `gfx/*.png`, `progs/` (shaders)…
- **Objet de type inconnu** (`140163410`) : message « Unknown type » et objet non créé.
- **Specials sans `case`** dans `14017a910` (33, 34, 112… vus dans des mods) : sans effet.
- Ni DECORATE, ni DEHACKED, ni ACS : un mod Kex ne contient que des données.

## Specials de base (analyse de l'étape 2.5)

Aiguillage `14017a910` (`P_UseSpecialLine`), avec les fonctions qu'il appelle. Comparé ligne à ligne
avec RE (`p_spec.c`, `p_doors.c`, `p_floor.c`, `p_ceilng.c`, `p_plats.c`, `p_telept.c`) :
**Kex reprend RE pour tous les mécanismes de base**, et non Doom64EX là où les deux divergent.

- **Activation par un non-joueur** : jamais par un projectile ; sans le flag de ligne `0x1000` :
  jamais une ligne secrète ni une ligne à clé, et seulement use + 1, cross + 4 / 10 / 39 / 125,
  shoot + 2. Avec `0x1000`, plus de restriction. Identique à RE.
- **Clés** (joueur) : carte **ou** crâne de la couleur ; sinon message `$p_need_red_key` /
  `$p_need_blue_key` / `$p_need_yellow_key` (textes de `Doom64.kpf`), son « oof », clé marquée pour
  le clignotement de l'interface, et rien d'autre.
- **Fin d'activation** : si l'action a réussi et que le mot special a `use` ou `shoot`, la texture
  désignée par les flags `0x2000` / `0x4000` / `0x6000` bascule (son `switch2` pour les sorties
  52 et 124, `switch1` sinon) ; non répétable : special mis à 0 ; répétable : retour de la texture
  après **15 tics** (`14017e720` ; RE : 30 demi-tics de la N64, soit 15 tics ; EX : 15), avec le
  son `switch1` ; pas de second bouton pour une ligne qui en a déjà un. Quand un bouton revient,
  Kex efface aussi les entrées suivantes de sa liste de boutons (taille du `memset` : toute la
  liste), si bien qu'un autre interrupteur pressé dans les 15 tics peut rester enclenché ; RE
  n'efface que l'entrée qui revient. UCZDoom suit RE sur ce point.
- **Plaques d'interrupteur** (`1401854a0`, trois appels de `140184e10`) : mêmes règles que
  `R_WallPrep` / `R_RenderSwitch` de RE (position par `flags & 0x18000`, texture prise dans une
  case inutilisée du côté, hauteur avec le décalage Y du côté) ; `140184e10` dessine un carré de
  32 centré sur le milieu de la ligne, haut = paramètre, bas = haut − 32, couleur de la table des
  lumières du secteur (couleur « objets »), sans décalage devant le mur. Détails dans `specs.md`
  § 12.
- **Texture d'interrupteur** : la formule s'applique au numéro de texture même s'il ne s'agit pas
  d'une texture « SWX » ; dans les cartes, seules quatre portes de MAP36 ont un drapeau
  d'interrupteur sur une texture `BLANK` (sans effet visible) [données].
- **Portes** (`14015a1d0` manuelles, `140159e60` à tag) : identiques à RE. Vitesse 2 (rapides 8),
  attente 120 tics, haut = plafond voisin le plus bas − 4. Portes manuelles 1 / 31 / 117 / 118 :
  le **sol descend aussi** au sol voisin le plus bas + 4 (s'il est plus bas) et la porte se referme
  à la hauteur du sol d'origine (porte « split »). 31 et 118 effacent le special à l'ouverture.
- **Sols, plafonds, escaliers, plateformes** : mêmes types, vitesses et hauteurs que RE.
  6 = écraseur à 4 / tic jusqu'au sol + 8 (EX : 2) ; 22 = plateforme à 1 / tic jusqu'au sol
  suivant, copie du sol de la ligne, special du secteur effacé (EX : autre type) ; 66 / 67 =
  plateforme à 1 / tic, + 24 / + 32, copie du sol (EX : descente-attente-montée) ; escaliers 1,5 et
  6 / tic, marches de 8 et 16 ; plateformes 2 (perpétuelle), 8, 16 (rapides), 1 (avec copie),
  attente 90 tics.
- **Plafonds** (thinker `140154c40`, création `140154e50` et dans `14017a910`) : types 0 vers le
  sol, 2 vers le sol + 8 sans dégâts (44), 3 écraseur (25), 4 rapide (6), 5 silencieux (141) ;
  bloqué en descente : vitesse 0,25 pour les types 2 et 3 seulement ; en bas : types 3 et 5
  repartent à **2** (le 141, lancé à 4, descend donc à 2 dès le deuxième cycle), type 4 garde 4 ;
  en haut : les écraseurs redescendent. Son de mouvement tous les 8 tics, sauf le 141. Comme RE.
  Un plafond qui monte n'est pas retenu par ce qui est dessous (voir « Mouvement d'un sol ou d'un plafond »).
- **Sols** (`14015d040`) : comme RE, sauf le **special 37** : texture et special pris au premier
  voisin (lignes à double face) dont le sol est **à la hauteur d'arrivée**, comme Doom (RE prend
  le premier voisin, quelle que soit sa hauteur) ; sans voisin trouvé, le special devient 0 à
  l'arrivée. Son de mouvement tous les 4 tics.
- **Sorties 52 / 124** : un thinker de délai lance la fin du niveau après `exitdelay` tics, lu dans
  le MAPINFO de la carte (15 pour 38 cartes, 120 pour 2) ; carte suivante = carte + 1 (52) ou
  `tag` (124).
- **Téléport 39 / 125** (`14017e880`) : jamais un projectile ; destination = objet de type 14 dont
  le tid vaut le tag ; ne téléporte que si l'objet est passé du côté arrière de la ligne. **Ajout
  Kex** (mise à jour de 2022) : pour un joueur, si le test échoue, il est refait avec la position
  + la moitié de la vitesse (téléporteurs traversés à grande vitesse), sous le contrôle de la
  variable `p_fixlineskips` (« If 1, avoid skipping linedefs when player is moving fast »).
  Brouillard au départ (z + moitié de la taille) et à l'arrivée (20 unités devant la
  destination), joueur immobilisé 9 tics, vitesse remise à 0. Le 39 compte toujours comme non
  réussi (jamais effacé, pas d'interrupteur) ; pour le 125, Kex garde le résultat du téléport
  (RE : toujours non réussi), donc une ligne 125 non répétable s'efface au premier monstre
  téléporté.
- **Fin de niveau** (`14017f330`, appelé par le thinker de délai) : action « niveau terminé »
  (intermission), ou une autre action si la carte a un drapeau de son MAPINFO (fin d'épisode) ;
  succès Steam au passage.

## Fondu d'entrée (étape 2.5e)

- Début de carte (`14017eb30`) : si la carte n'est pas chargée d'une sauvegarde, création du
  thinker `kexDoomThinkerFadeBright` (facteur 0), puis activation de la première ligne de tag 999
  par le joueur. Au chargement de la carte, la table des lumières est calculée avec le facteur 0
  (tout noir).
- Tic (`140160990`) : facteur + **2,0** ; s'il reste sous `g_brightness` + **100**, la table est
  recalculée avec ce facteur (`140160a00`) ; sinon le thinker s'arrête **sans** appliquer la
  valeur finale : la lumière reste au dernier pas (+ 98 avec le réglage par défaut, 1,3 % plus
  sombre) jusqu'au prochain changement de luminosité (`14017f4c0`) ou de l'amplificateur.
  RE (`T_FadeInBrightness`) applique la valeur finale ; Doom64EX (`p_lights.cc`) et DZDoom
  (`p_tick.cpp`, `p_lights.cpp`) s'arrêtent comme Kex. UCZDoom suit Kex (choix de
  l'utilisateur).
- Reprise d'une sauvegarde : Kex ne refait ni le fondu ni la ligne 999 ; Doom64EX refait les deux
  (`P_Start` après `G_DoLoadGame`) ; DZDoom refait le fondu (compteur remis à 0 par
  `P_SpawnSpecials`, non sauvegardé).
- Constantes lues dans l'exécutable : pas 2,0 (`140423268`), 100,0 (`140423380`).

## Sons (étape 2.5f)

- Moteur audio : **FMOD** (`s_seq.cpp`), propriétaire ; UCZDoom utilise OpenAL Soft, libsndfile
  (décodage des WAV) et ZMusic. Les 93 lumps entre `DS_START` et `DS_END` sont des WAV PCM 16 bits
  mono à 22 050 Hz (`NOSOUND` : vide, 44 100 Hz), blocs `fmt ` et `data` seulement.
- **Numérotation** : `140194a50` joue le son n depuis le lump d'indice « `DS_START` + 1 + n »
  (nom + « .wav ») ; `140193180` les précharge dans cet ordre. Donc `NOSOUND` = 0, `SFX_033` = 1…
  son n = `SFX_<n + 32>`, de 0 à 92 (`SFX_0124`). Les vibrations des manettes
  (`tactile/SFX_0xx.bnvib`) portent le nom du lump joué au même endroit (pistolet : son 1 et
  `SFX_033` ; montée de la tronçonneuse : son 5 et `SFX_037`. Correction de la phase 3 : cette note
  attribuait le son 5 au pistolet).
- **Ces numéros ne sont pas ceux de l'énumération de RE et Doom64EX** (`sounds.h`, `sfx_None` = 0
  à `sfx_rectsit` = 92) : mêmes numéros pour les premiers sons d'armes, puis des décalages (portes :
  15 / 16 dans Kex, 17 / 18 pour `sfx_doorup` / `sfx_doordown` ; portes rapides : 76 / 77 contre 79
  / 80) et des sons placés ailleurs (« oof » de clé ou d'utilisation impossible : 92, copie exacte
  de `SFX_057`). La règle « numéro RE + 32 » ne vaut pas pour les lumps de Kex. Recoupement : les
  durées des lumps choisis par Kex sont celles des sons nommés de DZDoom (`SNDDORUP` 1,312 s,
  `SNDSWCH1` 0,650 s, `SNDTELPT` 1,631 s…, extraits de la ROM à 11 025 Hz).
- Sons des mécanismes (numéros passés à `1401953d0`) :

  | Mécanisme | RE | Kex | Lump | Durée | Où (Kex) |
  |---|---|---|---|---|---|
  | porte : ouverture / fermeture | `sfx_doorup` / `sfx_doordown` | 15 / 16 | `SFX_047` / `SFX_048` | 1,312 / 1,579 s | `140159e60`, `140159b80`, `14015a1d0` |
  | porte rapide : ouverture / fermeture | `sfx_door2up` / `sfx_door2dwn` | 76 / 77 | `SFX_108` / `SFX_109` | 0,499 / 0,459 s | idem |
  | plateforme : départ / arrêt | `sfx_pstart` / `sfx_pstop` | 13 / 14 | `SFX_045` / `SFX_046` | 1,176 / 0,546 s | `140165890`, `1401656c0` |
  | sol ou plafond en mouvement (tous les 8 tics) | `sfx_secmove` | 17 | `SFX_049` | 0,258 s | `140154c40`, `1401656c0` |
  | interrupteur / interrupteur de sortie (52, 124) | `sfx_switch1` / `sfx_switch2` | 18 / 19 | `SFX_050` / `SFX_051` | 0,650 / 0,419 s | `14017a910` |
  | téléport (au départ et à l'arrivée) | `sfx_telept` | 26 | `SFX_058` | 1,631 s | `14017e880` |
  | clé manquante, plaque hors de portée | `sfx_oof`, `sfx_noway` | 92 | `SFX_0124` | 0,372 s | `14017a910`, `140160f30` |
  | atterrissage (phase 3) | `sfx_oof` | 25 | `SFX_057` | 0,372 s | `14017ff70` |
  | corps écrasé (phase 3) | `sfx_slop` | 23 | `SFX_055` | 1,007 s | `1401555f0` |
  | apparition par le special 224 (phase 4) | `sfx_spawn` | 10 | `SFX_042` | 0,508 s | `14017a910` |

- **Distance** (`140195480`, origine et auditeur en 2D) : distance approchée
  `max(|dx|, |dy|) + min(|dx|, |dy|) / 2` ; au-delà de 1700, le son n'est pas joué ; sous 200,
  volume 127 ; entre les deux, `v = (1700 − d) × 127 / 1500` (entier) puis `v × (v / 127)²` en
  virgule fixe 16.16 : **courbe cubique** (RE : linéaire). Volume 0 → son non joué. Le panoramique
  vient de l'angle vers la source (128 au centre). Les sons du joueur lui-même ou sans origine sont
  à 127, au centre.
- **Volume propre à chaque son** : table de 93 entrées de 16 octets en `1403ec9f0` (flottant `t`,
  drapeau de boucle, début et fin de boucle) ; à l'initialisation (`1401933e0`), facteur
  `2 − 10^(t / 120)` borné à [0, 1] (constantes `140423268` = 2, `140423300` = 10, `14042338c` =
  120). Volume du canal (`140193960`) = volume de distance / 128 × 0,85 × facteur. Exemples :
  `t` = 12 → 0,741 (plateformes, « oof ») ; 19,1 → 0,557 (mouvement) ; 4,9 → 0,901 (portes
  rapides) ; 0 → 1 (portes, interrupteurs, téléport). Deux sons bouclent : 80 (`SFX_112`, échantillons
  6852 à 94720) et 83 (`SFX_115`, 8100 à 68940).
- Au plus 6 copies d'un même son démarrées au même tic (corrigé à la 7.3), et un son ne prend pas plus de la moitié
  des canaux. Réverbération : drapeaux 1 / 2 du secteur de l'origine (phase 7).

## Défilements, miroirs et sols liquides (analyse de l'étape 2.6)

- `14017d950` = `P_UpdateSpecials` (chaque tic) : animations de textures, puis défilements,
  retour des boutons, compteur des liquides. La liste des lignes défilantes est faite au début de
  la carte (`14017e3c0`, lignes avec un flag `0x1e0000`) et sauvegardée avec la partie.
- **Murs** : côté avant seulement (`sidenum[0]`, donc toutes ses sections) ; `0x20000` (droite) :
  décalage X + 1 ; `0x40000` (gauche) : − 1 ; `0x80000` (haut) : décalage Y + 1 ; `0x100000`
  (bas) : − 1 ; 1 unité par tic (30 par seconde), les flags opposés s'annulent. Le décalage est
  replié dans ± 1024 unités. RE (`P_UpdateSpecials`) : mêmes pas, mais `else if` entre directions
  opposées et décalage masqué dans 0-127 (saut visible au premier tic si le décalage de départ en
  sort ; aucune texture défilante de Kex n'est plus large que 128) ; Doom64EX : comme Kex, sans
  repli.
- **Sols et plafonds** : tous les secteurs ayant `0x800` (sol) ou `0x400` (plafond) ; vitesse 1,
  ou 3 avec `0x10` (rapide) ; `0x1000` (gauche) : décalage X + v ; `0x2000` (droite) : − v ;
  `0x4000` (haut) : décalage Y + v ; `0x8000` (bas) : − v ; repli dans ± 64. Rendu des sols
  (`140186e40`) : `u = x + décalage X`, `v = −y + décalage Y` si le secteur a `0x800` (le plafond
  utilise `0x400`). RE inverse le signe de Y à la fois dans la mise à jour et dans le rendu : même
  mouvement à l'écran (gauche = vers l'ouest, haut = vers le nord). Doom64EX : comme Kex.
- **Poussée du joueur** (`14017dd30`, `P_PlayerInSpecialSector`, seulement si le joueur est
  exactement au sol) : sol défilant `0x800` → vitesse + `0x2000` (0,125 unité par tic), ou
  `0x6000` si rapide, dans la direction des flags (gauche = ouest, droite = est, haut = nord, bas =
  sud). RE : `P_Thrust` de `0x1000` multiplié par les 2 vblanks d'une image à 30 Hz, soit la même
  valeur ; Doom64EX : `0x1000 × 2`. Seul le joueur est poussé (pas les monstres ni les objets).
  DZDoom utilise à la place un défilement « carry » de Boom (vitesse 0,75, tous les objets).
- **Miroirs** (`1401854a0`) : bit 0 des options de sommet = `0x80000000` (miroir vertical), bit 1
  = `0x40000000` (horizontal) ; le shader de Kex replie les coordonnées en dents de scie (voir
  [kex-shaders.md](kex-shaders.md)), comme `G_TX_MIRROR` de la N64 (RE `R_RenderWall`) et
  `GL_MIRRORED_REPEAT` de Doom64EX. En miroir vertical, Kex ajoute une hauteur de texture au
  décalage Y de la section haute et de la section du milieu ancrée en bas (`DONTPEGBOTTOM`), comme
  Doom64EX (`r_bsp.cc`) : la première répétition visible y est donc retournée.
  Seuls les murs reçoivent les bits miroir : les plaques d'interrupteur (`140184e10`), les sols
  (`140186e40`) et les sprites ne passent que la luminosité du secteur. Le shader
  (`doomSceneMain.shader`, lignes 141-187) replie la coordonnée une fois sans filtre et pour chacun
  des trois texels du filtre 3 points ; Kex le fait dans le shader parce que ses textures sont
  rangées dans des pages 1024 × 1024 lues texel par texel.
- **Coordonnée verticale `v` des sections** (`1401854a0`, en hauteurs de texture, `row` =
  décalage Y, `+1` en miroir vertical là où c'est indiqué) : haute calée en bas
  `1 + row/h (+1) + (plafond arrière − z)/h`, haute `DONTPEGTOP` `1 + row/h (+1) + (plafond avant
  − z)/h` ; milieu calé en haut `row/h + (haut − z)/h`, milieu `DONTPEGTOP` seul `(row − z)/h`
  (ancré au monde), milieu `DONTPEGBOTTOM` `1 + row/h (+1) + (bas − z)/h` ; basse
  `row/h + (sol arrière − z)/h`, basse `DONTPEGBOTTOM` `row/h + (plafond avant − z)/h`. Comparée à
  UZDoom (`DoTexture`, `DoMidTexture`) : mêmes valeurs, sauf la haute `DONTPEGTOP` (UZDoom − 1) et
  la basse `DONTPEGBOTTOM` (UZDoom + 1), sans effet hors miroir vertical. Pour retrouver la même
  parité en miroir vertical, UCZDoom ajoute une hauteur de texture aux sections qu'UZDoom place
  « depuis le bas » (`peg` : haute sans `DONTPEGTOP`, milieu à une face et basse avec
  `DONTPEGBOTTOM`) et au milieu à deux faces avec `DONTPEGBOTTOM` (étape 2.6b). Il faut aussi que la
  réduction des coordonnées d'UZDoom garde cette parité, ce que la 2.6b n'avait pas vu : voir
  « Correction avant la phase 6 : textures en miroir vertical ».
- **Sols liquides** (`0x4` ; dessin `140186e40`) : deux couches : la texture du sol, opaque,
  décalée en X du compteur des liquides (`DAT_1406690d4`, + 0,5 par tic, repli à 64), puis la
  texture suivante (+ 1) à l'alpha 160 / 255, décalée en Y du même compteur en sens inverse ; avec
  `0x800`, les décalages du secteur s'ajoutent. RE : couches inversées (texture + 1 opaque, puis la
  texture du sol à l'alpha 160). Fait à l'étape 5.3 (voir « Étape 5.3 dans UCZDoom »).

## Luminosité (étape 2.4)

- `g_brightness` (`140727e90`, 0-100, défaut « 50 ») : `140160a00` recalcule la table de lumières
  avec le facteur `(max(g_brightness, amplificateur) + 100) / 100` (gris : `min(255, i × f)` tronqué ;
  couleurs : HSV flottant `14006f460` / `14006f6a0`, valeur × f plafonnée à 1).
- `r_brightness` (`140728e30`, 0-2, défaut « 1.0 ») : `14018a390` / `14018a490`, appelé après la scène
  3D et avant l'interface (`14017f280`) : rectangle plein écran gris `min(r, 1) × 255`, mélange
  source `DST_COLOR`, destination `ONE` (table `1400cd9b0`), puis une seconde passe avec `r − 1`.
  **Pas dessiné pendant le flash d'invulnérabilité** (vu à l'étape 3.7c) : `14018a390` passe le
  compteur d'invulnérabilité du joueur (`+0x3c`) et `14018a490` ne dessine que s'il est sous 62
  avec le bit 8 à 0.
- `r_filtering` : défaut « 1 » (filtre 3 points).

## Acteurs (analyse de la phase 3)

Analyse du 02/12/2026, comparée point par point à DOOM64-RE et Doom64EX (voir aussi
[analyses.md](../analyses.md) § 2 et § 4, et [specs.md](../specs.md) § 13). « FU » = 1,0 en
virgule fixe 16.16.

### Tables

| Table | Adresse | Forme |
|---|---|---|
| états | `1403e31a0` | 797 × `0x20` : sprite, image (`0x8000` = pleine lumière), tics, action, état suivant |
| objets (`mobjinfo`) | `1403e9540` | 131 × `0x60`, 24 entiers (ordre de RE : n° d'éditeur, états, santé, sons, réaction, douleur, vitesse, rayon et hauteur en FU, masse, dégâts, flags, **palette**, **alpha**) |
| noms de sprites | `1404af100` | 128 entrées : celles d'EX (127, jusqu'à `RBLD` / `GBLD`) plus `BOLT`, utilisé par aucun état mais dessiné pour le laser de l'Unmaker (sprite 127, étape 3.14c) |
| armes | `1404af520` | 10 × `0x18` : munition, états montée / descente / prêt / tir / éclair |
| munitions | `1403ec798` / `1403ec7b0` | chargeurs {10, 4, 20, 1} ; maximum {200, 50, 300, 50} |
| déplacements | `1403ec7a8` / `1403ec718` / `1403ec7c0` | avant et côté {`0xE000`, `0x16000`} ; table de rotation de RE |
| hasard | `1403e2fa0` | `rndtable` de Doom, 256 octets |

- **Les 131 objets et les 797 états sont identiques à RE et à Doom64EX**, champ par champ ; seuls
  les numéros de sons suivent l'ordre de Kex (tableau des sons plus bas). Toutes les différences
  sont dans le code. Exemple : la correction des dégâts du Hell Knight (mise à jour de 2022) est
  dans `A_BruisAttack`, pas dans la table.
- Flags d'objet : disposition de RE (`0x200` = gravité, `0x2000` = déclencheur à la mort,
  `0x40000` = déclencheur au toucher, `0x4000000` = cible visible, `0x8000000` = secret,
  `0x10000000` = laser, `0x20000000` = nightmare, `0x40000000` = ombre, `0x80000000` = pas de
  combats entre monstres). Doom64EX échange `0x2000` et `0x20000000` (aucune entrée de la table
  n'utilise ces deux bits).
- Actions (une par adresse, retrouvées par les états) : `14015ac60` `A_Fall`, `14015ac70`
  `A_Look`, `14015ada0` `A_Chase`, `14015b070` `A_FaceTarget`, `14015b0f0` `A_Tracer`,
  `14015b2d0` `A_OnDeathTrigger`, `14015b3a0`-`14015ca50` attaques et effets des monstres
  (`A_PosAttack` … `A_TargetCamera`), `140166830`-`140168b00` armes (`A_WeaponReady` …
  `A_FireLaser`). Fonctions utiles : `14015dc30` / `14015ddb0` / `14015de30` dons de munition,
  d'arme et ramassage ; `14015ea20` / `14015ec10` mort et dégâts ; `140162e70` / `1401639d0` /
  `140163c20` création d'objet, de missile, de missile du joueur ; `140164140` fondu ;
  `1401645c0` explosions des boss ; `1401538f0` / `140153bb0` mouvements XY et Z des objets ;
  `14017ff70` / `1401803f0` / `140180510` / `1401806e0` joueur (mouvement, hauteur de vue, mort,
  réflexion) ; `14017f4c0` boucle de jeu ; `14018fe90` / `1401825d0` dessin et chargement des
  sprites ; `140197240` flashs d'écran.

### Déroulement d'un tic (`14017f4c0`) : modèle de RE
1. Les autres thinkers tournent (portes, sols, lumières…).
2. Vue des monstres : pour les objets qui comptent comme ennemis, vivants, dont l'état en est à
   son dernier tic, le flag « cible visible » est effacé puis remis si `P_CheckSight` réussit.
3. Pour chaque objet (hors joueurs) : mouvement XY s'il a une vitesse, mouvement Z s'il n'est pas
   au sol ou a une vitesse verticale, puis décompte des tics ; à 0, **un seul** passage à l'état
   suivant, sans jouer l'action : elle est mise de côté (« latecall »).
4. Une dernière passe joue toutes les actions mises de côté.

Conséquences : au plus un changement d'état par tic ; un état à 0 tic dure 1 tic ; les actions
jouent après que tous les objets ont bougé. Un changement d'état demandé par une action joue la
nouvelle action tout de suite, sans enchaîner les états à 0 tic. Le joueur fait exception : ses
états s'enchaînent et ses actions jouent aussitôt (`14017ff70`). Les mouvements sont ceux de RE
(pas de 16 au plus, vitesse arrondie à `~7`, friction `0xD200` au sol seulement, arrêt sous
`0x1000`).

**Revérifié à l'étape 3.4** (Kex, RE `p_base.c` / `p_mobj.c` / `p_tick.c`, EX, DZDoom) :
- **Première passe** (`14017f4c0`), pour chaque objet qui n'est ni un joueur ni en cours de
  suppression :
  - action en attente effacée ;
  - mouvement XY s'il a une vitesse ;
  - si le mouvement a mis une action en attente (missile qui touche, Lost Soul qui cogne, missile
    contre le ciel), ni mouvement Z ni décompte ce tic ;
  - sinon mouvement Z (pas au sol ou vitesse verticale), puis, si `tics != -1` et `--tics < 1` :
    - pas d'état suivant : suppression en attente (`140162a20`) ;
    - sinon état, tics, sprite et image posés (tics ÷ 2 pour le Demon et le Spectre avec
      `-fast`, `1401629e0`), action en attente = celle de l'état.
- **Dernière passe** : dans l'ordre de la liste des objets (les plus anciens d'abord), le suivant
  étant lu avant l'appel.
- **`P_SetMobjState`** (`140162af0`) :
  - état 0 : suppression ;
  - sinon état, tics, sprite et image posés, puis action jouée aussitôt ;
  - puis l'action en attente est effacée, sauf si l'objet est en cours de suppression : un
    changement d'état annule aussi une suppression en attente ;
  - **aucune boucle** sur les états à 0 tic (Doom et EX en ont une).
- **`P_RemoveMobj`** (`140162a20`) : retire l'objet du monde et le marque (`140153d30`) ; il est
  libéré dans la dernière passe.
- Après les deux passes : `P_UpdateSpecials` (`14017d950`), macros, puis réflexion du joueur
  (`1401806e0`). Rien ne tourne au tout premier tic d'un niveau (temps du niveau 0 ; RE :
  `gamevbls < gametic`).
- **Doom64EX** : actions jouées dans `P_SetMobjState` avec la boucle de Doom ; `mobjfunc` ne sert
  qu'au missile qui touche et aux suppressions, appelé juste après la réflexion de l'objet ; joueur
  en premier. **DZDoom** : machine à états de GZDoom, pas de « latecall ».
- **UCZDoom** (3.4) :
  - drapeau `D64LATECALL` ;
  - `AActor::SetState` sans boucle sur les états à 0 tic, qui annule l'attente ;
  - `AActor::Tick` → `D64_AdvanceState` ;
  - `D64_RunLateCalls` après `RunThinkers` et avant `P_UpdateSpecials`, comme Kex.
  
  Pas encore faits :
  - les actions mises en attente par le mouvement (missile qui touche, Lost Soul) : avec les
    missiles (3.9 et suivantes) ;
  - la passe de vue : avec l'IA (3.9) ;
  - le premier tic sauté : non reproduit, il ne sert qu'aux démos.

### Décorations, restes et marqueurs (vérifiés à l'étape 3.5)

- **Table** : 42 décorations et restes (34, 1003-1051, 2051, 24), mêmes valeurs dans Kex, RE et
  EX (taille, solidité, `SPAWNCEILING`, `NOBLOCKMAP`, alpha, images). DZDoom reprend les mêmes
  tailles et alpha.
  - Aucune ne tombe ; 16 suspendues au plafond, 15 solides.
  - Animées : bougie, torches, feux, corps qui tressaille.
  - Images pleine lumière : les trois feux colorés.
  - Alpha : feux colorés 192, grand feu 140.
  - Sprites : `A001`-`A036`, `CAND`, `FIRE`, `BFLM` / `RFLM` / `YFLM`, `TRE1`-`3`, `LMP1`-`2`.
    Tous sont présents dans `DOOM64.WAD`, sauf `A002`, `A009`, `A011`, `A024` et `A025`, qu'aucune
    décoration n'utilise.
- **Rendu des objets** (RE `r_phase3.c`) :
  - l'alpha de l'objet s'applique toujours à son sprite ;
  - `MF_SHADOW` ne change pas le rendu ;
  - une image pleine lumière prend le blanc au lieu de la couleur « objets » du secteur, la
    luminosité du secteur restant ajoutée. C'était déjà le cas dans `hw_sprites.cpp`.
- **Objets suspendus** (`P_SpawnMobj` `140162e70`) : z = plafond − taille, puis + z de la carte,
  comme RE.
  - 29 objets ont un z positif (MAP04 : 16 lampes, MAP07 : 9 lampes, MAP12, MAP21, MAP23) : ils
    naissent donc **au-dessus du plafond**.
  - Correction (étape 5.6) : ils n'y restent pas. Dès le premier tic, `P_ZMovement` (`140153bb0`,
    appelé pour tout objet qui n'est pas sur son sol) les ramène sous le plafond (z = plafond −
    taille), comme RE (`p_base.c`). UZDoom fait de même : les 16 lampes de MAP04 pendent sous le
    plafond (z 202 pour un plafond à 256). L'ancienne note (« visibles dans Kex, cachés par UZDoom »)
    était fausse.
- **Objet solide coincé** (`P_SpawnMapThing` `140163410`) : juste après la création d'un objet
  solide qui n'est pas un joueur, test de place `140153430` (= `PB_CheckPosition` de RE).
  - Échec si la boîte coupe une ligne à une face, une ligne `0x1` / `0x2` (sauf missile) ou `0x800`,
    ou chevauche en carré un objet solide déjà créé.
  - Seuls les blocs du BLOCKMAP de la carte couverts par la boîte sont parcourus, sans la marge
    `MAXRADIUS` de Doom : un objet dont le centre est dans un autre bloc n'est pas vu.
  - Si l'objet est coincé : message « Stuck mobj (type %i) was removed at (%i, %i) », totaux
    d'ennemis et d'objets diminués, objet supprimé.
  - Les objets retenus (`0x20`) ne sont testés qu'à leur apparition (special 224). RE teste avant
    de créer, sans message ; Doom64EX fait comme Kex.
  - Données : 2 objets retirés en difficulté moyenne (poteaux de MAP05 et MAP08), 6 en difficulté
    maximale (s'y ajoutent 4 monstres dans MAP05, MAP20 et MAP21).
- **Marqueurs** : RE et Kex les cherchent par leur type.
  - Caméra (`MT_CAMERA`, type 0) : specials 200, 201, 243.
  - Lanceur de fléchettes (`MT_DEST_PROJECTILE`, 2050) : `EV_SpawnTrapMissile`, special 202 ;
    fléchettes ou traceurs vers l'activateur, depuis chaque lanceur dont le tid est le tag.
  - Déclencheur (`MT_FAKEITEM`, 89, rayon 32, `SPECIAL | NOSECTOR`) : touché, il lance le special
    de son tid.
  - Marqueur laser (90) : créé par l'Unmaker, jamais placé dans les cartes.
  - Nombre dans les 40 cartes : 23 caméras, 202 lanceurs, 76 déclencheurs.

### Tonneau et explosions (vérifiés à l'étape 3.5b)

- **Table** (identique dans RE et EX) :
  - tonneau : type 89 (`MT_PROP_BARREL`, n° 1001), santé 20, rayon 16, taille 50, masse 100,
    solide, tirable, sans sang (`0x80006`), sans gravité tant qu'il est intact, son de mort 52 ;
  - images : `BAR1 A` sans fin ; mort `S_627`-`S_630` : `BAR1` B, C, D 5 tics, puis E pleine
    lumière 5 tics avec l'action, puis supprimé ;
  - explosion : type 90 (`MT_EXPLOSION1`), rayon 20, taille 16, `NOBLOCKMAP`, alpha 80, `MISL` B 6,
    C 5, D, E, F 2 tics, pleine lumière. Seul le tonneau la crée.
- **Action** (`14015c900`, = `A_BarrelExplode` de Doom64EX) :
  - son 52 (`SFX_084`, facteur de volume 1) ;
  - explosion créée en x + 1, y + 1, z + 2 × taille actuelle : la taille est divisée par 4 à la
    mort, donc z + 25. RE : au centre, z + taille de la table ÷ 2 (même hauteur) ;
  - attaque de zone, puis déclencheur à la mort (`14015b2d0`).
- **Attaque de zone** (`140161360`, = `P_RadiusAttack` de Doom64EX), dégâts fixés à 128 dans la
  fonction :
  - blocs du BLOCKMAP couverts par ± 128 autour du point (RE : ± 160, avec `MAXRADIUS`) ; seuls
    les objets liés au bloc de leur centre sont vus ;
  - objets tirables seulement ; épargnés : le Cyberdemon, et les Lost Souls et Pain Elementals
    quand la source est une Lost Soul ;
  - distance = max(|dx|, |dy|) − rayon de l'objet, en unités entières (arrondi vers le bas), au
    moins 0 ; aucun test de hauteur ; ignoré si la distance atteint 128 ;
  - sinon, si l'objet voit le point (`140179ed0`) : 128 − distance de dégâts (`14015ec10`),
    infligés par le tonneau au nom de sa cible.
- **Mort** (`14015ea20`) :
  - la première image de mort perd 0 ou 1 tic (`P_Random() & 1`, comme RE ; Doom et Doom64EX :
    0 à 3) ;
  - le tueur ne devient pas la cible : la cible reste le premier objet qui a blessé le tonneau sans
    le tuer (`P_DamageMobj`, seuil 90), ou aucun.
- **Écrasement** (RE `PIT_ChangeSector`) : seuls les corps arrivés à leur dernière image
  (`tics == -1`) deviennent des restes ; un tonneau en train d'exploser ne l'est jamais.
- **Doom64EX** : comme Kex, sauf le hasard de la mort (0 à 3 tics). **DZDoom** : `A_Explode` de
  GZDoom (`OLDRADIUSDMG`), explosion à z + 25 sans décalage, alpha 80, déclencheur par ACS,
  réapparition en deathmatch (idées seulement).
- Données : 58 tonneaux (MAP01 : 10, tous avec le déclencheur à la mort, tid 8 ; MAP02 : 3 ;
  MAP04 : 17 ; MAP05 : 24, dont un groupe serré ; MAP24 : 4).

### Poussée des dégâts (`14015ec10`, vérifiée à l'étape 3.6b)
- Dans `P_DamageMobj`, après la division par 2 des dégâts du joueur en difficulté 0 et avant
  l'armure. Seulement s'il y a un « infligeur », si la cible n'a pas `MF_NOCLIP` (`0x1000`) et si
  la source n'est pas un joueur dont l'arme prête est la tronçonneuse (arme 0).
- Poussée = `dégâts × 0x190000 / masse` (soit dégâts × 25 / masse, en virgule fixe 16.16). La
  multiplication déborde au-delà de 1 342 de dégâts (le télé-écrasement de Kex en fait 10 000).
- Chute en avant : si les dégâts sont sous 40, dépassent la santé (avant les dégâts) et que la
  cible est **plus de** 64 unités au-dessus de l'infligeur, `P_Random() & 1` (tiré seulement
  dans ce cas) : angle + 180° et poussée × 4.
- Puis `poussée >> 16` : la poussée est ramenée à des unités entières (arrondi vers le bas)
  **après** le × 4. Vitesse + poussée × `finecosine` / `finesine` de l'angle de l'infligeur vers
  la cible (0 s'ils sont au même point).
- **Joueurs seulement** : chaque axe de la vitesse est ensuite borné à ± 16 (`0x100000`). Les
  monstres n'ont aucune limite.
- **RE** (`p_inter.c`) : identique. **Doom64EX** (`p_inter.cc`) : identique, sauf la borne de
  ± 16, appliquée à tous les objets. **DZDoom** : règle de GZDoom 1.9.1 sans changement (dégâts
  × 12,5 × recul de l'arme / 100 / masse, au plus 32, chute en avant seulement sous 10 et pour un
  objet qui tombe).
- UCZDoom (`D64ApplyKickback`, `doom64shared.zs`) : règle de Kex pour les objets `D64PHYSICS`. Le
  « recul » de l'arme d'UZDoom (`Weapon.Kickback`, 100 par défaut, 0 pour la tronçonneuse) est
  gardé comme facteur. Écarts : pas de débordement (UZDoom n'applique aucune poussée au
  télé-écrasement) ; angle en virgule flottante au lieu de la table de 8 192 angles.

### Gravité, collision entre objets, ramassage (vérifiés à l'étape 3.2)
- **Gravité** : `140153bb0` (objets) : position + vitesse verticale, puis, si l'objet est
  au-dessus du sol et a le flag gravité, vitesse = −2 si elle était nulle, sinon − 0,75 (`0xC000`).
  `14017ff70` (joueur) : même chose avec − 1 (`0x10000`) ; atterrissage sous −8 : vue tassée
  (`vitesse >> 3`) et son 25. Doom64EX : −1 / −1.
- **Collision entre objets** (`140164950`, appelée par `P_TryMove` via `140164fe0` /
  `140164c90`) : seuls les objets solides, ramassables ou touchables comptent ; contact si
  `max(|dx|, |dy|) + min(|dx|, |dy|) / 2` est plus petit que la somme des rayons (octogone), sans
  condition ; seuls les missiles comparent les hauteurs. Doom64EX : octogone seulement avec une
  option de compatibilité, sinon carré.
- **Ramassage** (`14015de30`, début) : écart de hauteur objet − joueur compris entre −8 et la
  taille du joueur (comme RE et Doom64EX).

### Joueur (vérifié à l'étape 3.3)
- **Commandes** (`1401801e0`) : avancer et pas de côté valent `0xE000` en marchant, `0x16000` en
  courant (tables `1403ec7a8` / `1403ec718`, identiques à RE et EX) ; la manette ajoute
  `table × axe`, bornée.
- **Rotation au clavier** :
  - table `1403ec7c0` = celle de RE (50, 50, 83, 83, 100, 116, 133, 150, 150, 166 en marchant ;
    133 … 233 en courant) ;
  - le palier avance tant que la touche est enfoncée deux tics de suite (au plus le dixième) ;
  - angle = valeur << 17, doublé par `1401806e0`.
  - Pendant la lecture d'une démo, la table de course ne sert que si l'on n'avance ni ne recule, et si le stick n'est pas exactement à 0 en hauteur (voir « Démos d'origine »).
- **Réflexion** (`1401806e0`) : mouvement et états (`14017ff70`), puis commandes, puis secteur
  spécial. Ensuite, si le joueur n'est pas mort et n'est pas immobilisé (`reactiontime`) :
  - angle + rotation × 2 ;
  - poussée `commande × 2` le long de l'angle, **au sol seulement** (avant, puis de côté à
    angle − 90°) ;
  - puis hauteur de vue, utilisation, armes et compteurs : recul de visée `× 3 / 4` par tic,
    éclair du BFG − 6.
- **Mouvement** (`14017ff70`) :
  - `P_TryMove` vers position + vitesse, sinon glissement ;
  - au sol (et, pour un cadavre, sur le sol de son secteur) : arrêt si les deux vitesses sont
    sous `0x1000`, sinon `(vitesse >> 8) × 0xD2` ;
  - la poussée du tic est donc appliquée au mouvement du tic suivant : même vitesse de croisière
    que l'ordre d'UZDoom (poussée, mouvement, friction), avec un tic d'écart au démarrage ;
  - montée d'une marche : vue abaissée de la hauteur gagnée, retour `(56 − vue) >> 2` ;
  - atterrissage sous −8 : vue tassée `vitesse >> 3`, son 25 ;
  - au plafond : vitesse montante annulée.
- **Hauteur de vue** (`1401803f0`) :
  - balancement = `(vx² + vy²) / 4` sur la vitesse de l'objet (pas une vitesse séparée), plafonné
    à 16 ;
  - en l'air : vue = z + hauteur de vue (comme Doom64EX ; RE : z + 56 bornée au plafond) ;
  - au sol : angle `temps du niveau × 409` (période de 20 tics), vue = z + hauteur + sinus × bal. / 2,
    bornée au **plafond du secteur** − 4 ;
  - vivant : hauteur + delta, bornée à 56 (delta remis à 0) et à 28 (delta au moins 1) ; puis
    delta + 0,5 par tic (Doom : 0,25).
- **Mort** (`140180510`) :
  - vue qui descend de 1 par tic jusqu'à 8, delta à 0 ;
  - au sol se calcule à l'envers (vrai quand le joueur est en l'air), d'où une vue sans
    balancement au sol ;
  - se tourne de 5° par tic vers l'attaquant (et décompte le flash rouge en le regardant) ;
  - phrase `$p_mock_00` … `11` toutes les 1 800 tics (le compteur part de la mort,
    `14015ea20`) ;
  - renaissance seulement quand la vue est à 8 et qu'on tire ou utilise (RE pareil ; Doom64EX :
    « utiliser » à tout moment) ;
  - recul : `− recul / 4` par tic tant qu'il dépasse `0x80000`, sinon 0.
- **Vue** (`140188d70`) : inclinaison = celle de l'objet + recul (vers le haut, comme le
  `pitch += recoilpitch` de Doom64EX).
- **Ordre du tic** : Kex bouge le joueur (`14017ff70`) avant de calculer ses yeux ; UZDoom (comme
  Doom) calcule les yeux pendant la réflexion du joueur, puis bouge l'objet. Depuis l'étape D.3, les
  yeux suivent la chute dans le même tic (« Le mouvement du joueur, nombre par nombre »).
- Doom64EX : mêmes valeurs, sauf gravité −1 / −1, friction `FixedMul`, renaissance immédiate,
  13 phrases. DZDoom (licence DOOM, idées) : vitesses par `ForwardMove` / `SideMove` × `Speed 2`,
  drapeau « pas de poussée en l'air », renaissance sous 8, table de rotation × 4 (133 noté 525).

### Où RE et Doom64EX divergent : ce que fait Kex

| Point | RE | EX | Kex |
|---|---|---|---|
| Gravité des monstres | −2 puis −0,75 / tic | −1 / −1 | **RE** (seulement au-dessus du sol, avec le flag gravité) |
| Gravité du joueur | −2 puis −1 | −1 / −1 | **RE** ; atterrissage sous −8 : vue tassée (`vitesse >> 3`) et son 25 |
| Corps à corps Baron / Hell Knight | 11-88 | 11-32 | **RE** (valeurs console) |
| Pain Elemental : limite d'âmes | toujours, à 17 | option, au-delà de 17 | toujours active, au-delà de 17 |
| Pain Elemental : recul de l'âme | 92 | 136 | **EX** (136, hauteur + 16) ; âme bloquée : 10 000 de dégâts + explosion de 128 |
| `A_FadeOut` / `A_FadeIn` | conditionnels | sans condition | **EX** (−8 jusqu'à 48, +8 jusqu'à 255) ; mort du Pain Elemental −0x3F |
| Mother Demon : missiles des bras | vitesse 9, dans l'axe | vitesse 18, ±90° | **EX** (4 missiles, pas de tir s'il y en a plus de 8) |
| Poussée des dégâts limitée à ±16 | joueurs | tous | **RE** (joueurs ; étape 3.6b) |
| Portée « utiliser » | 70 | 64 | **EX : 64** (`140160f30`, point visé à `finesine × 64`) |
| Missile contre un plafond de ciel | explose | supprimé | **EX** (supprimé) |
| Missile contre un mur de ciel | supprimé | supprimé | supprimé seulement si le plafond arrière est plus bas que le missile (règle d'origine en lecture de démo) |
| Laser de l'Unmaker | dégâts directs à la cible | `P_LineAttack` | **EX** (`P_LineAttack`, portée 4096, 10-80) |
| Attaques des monstres | pente maximale, sans visée | visée | **RE** (sauf `A_PlayAttack` des bots, visée) |
| Lance-roquettes et BFG maintenus | tir répété | relâcher | **RE** (tir répété) |
| Coordonnées des armes | 0 / 0 / 96 | 1 / 32 / 128 | **EX** ; montée et descente 7 par tic |
| Tir allié | permis | option | **toujours impossible** |
| Clé déjà possédée | ramassée | refusée | **RE** (ramassée sans message) |
| Message du medikit « dont vous aviez besoin » | santé après ramassage < 25 (bogue) | idem | **corrigé** (santé avant < 25) |
| Flashs d'écran | rouge ≤ 144, bonus +7 | rouge ≤ 160, bonus +8 | **EX** |
| Mode rapide | (ajout de GEC) | large | `-fast` seulement : tics du Demon / Spectre (états 46-58) ÷ 2, projectiles Imp 20, Baron / Hell Knight 20, Cacodemon 25 ; jamais lié à la difficulté |

### Objets « nightmare » (option de carte `0x1000`, revérifiés à l'étape 3.12)
- `P_SpawnMapThing` (`140163410`) : pour tout type d'objet, santé × 2 et flag `0x20000000`, après
  le test de l'objet coincé. La santé de la table ne change pas : un monstre nightmare est déchiqueté
  sous − sa santé de table (`P_KillMobj` `14015ea20`).
- `P_SpawnMissile` (`1401639d0`) : si le tireur a le flag, le missile le reçoit et part à **2 × la
  vitesse de sa table**, sans le bonus de `-fast` ; sa vitesse verticale est calculée avec cette
  vitesse doublée. La table n'est pas modifiée : les tirs tournés du Mancubus (`A_FatAttack1-3`)
  reprennent la vitesse de leur table, et les missiles faits sans `P_SpawnMissile` (feu et missiles
  des bras de la Mother Demon, âmes du Pain Elemental) ne sont ni doublés ni nightmare.
- Ce sont les deux seules lectures du flag dans le jeu ; la troisième est le dessin des sprites
  (`14018fe90`) : palette 16 au lieu de celle du type.
- Rendu : palette 16, calculée au chargement de l'image (`1401825d0`) : pour chaque pixel, couleur
  passée en TSV (`14006f460`), valeur `V' = (V³)^0,272 = V^0,816` (`1404231b4`), puis TSV → RVB
  (`14006f6a0`) avec la teinte 0,35556 (vert, 128°, `1404231c8`) et la saturation 1 (`1404231fc`),
  opacité = `V' × 255` (celle du PNG n'est pas reprise ; la couleur transparente des sprites de
  `DOOM64.WAD` est noire, donc invisible). **Silhouette verte, les pixels sombres deviennent
  transparents.** Couleur de sommet inchangée (couleur « objets » du secteur, blanc en pleine
  lumière).
- Données : aucun objet nightmare dans les 40 cartes de `DOOM64.WAD` ; 250 dans DOOM64RR (dont 62
  lanceurs de fléchettes, 61 Demons, 50 bonus de santé, 5 Mother Demons), une partie en attente du
  special 224 (`0x20`) : il devra leur garder l'option (phase 4).
- **UCZDoom** (étape 3.12b) : la même formule dans le shader (`getTexel`, bit `TEXF_D64Nightmare`,
  OpenGL / Vulkan / GLES), sur le texel lu, avant la couleur du secteur : `(0, v, 0,13333 v)`, opacité
  `v × alpha de l'image` (l'alpha de l'image écarte seulement la couleur transparente, noire de toute
  façon). Le sprite passe par la passe translucide (mélange), comme tous les sprites de Kex. Écarts :
  avec un filtrage linéaire, la formule s'applique après le filtrage (Kex : sur l'image, avant) ;
  pas de silhouette dans le rendu logiciel, ni sur les modèles 3D.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Santé | × 2, déchiqueté sous − santé de la table | pas d'objets nightmare (ajout de Kex) | × 2 | pas d'objets nightmare | × 2, santé de départ aussi | — |
| Missiles | × 2, sans le bonus `-fast` ; tirs tournés à la vitesse de la table | — | × 2 | — | non | — |
| Rendu | palette 16 : vert, `V^0,816`, opacité = valeur | — | couleur (64, 255, 0), mélange `SRC_COLOR` | — | ombre additive colorée ou soustraction (réglage) | — |

### Palettes des sprites (`1401825d0`, dessin `14018fe90`, revérifiées à l'étape 3.6)
- PNG avec bloc `grAb` (décalages). Palette p = celle du **type** d'objet (`info->palette`, lue au
  dessin et au préchargement), ou 16 pour un objet nightmare. Rien par objet ni par joueur.
- p = 0 : palette du PNG. Pour p > 0 :
  - image 4 bits : les 16 premières couleurs sont remplacées par les couleurs p×16 à p×16+15 de
    son PLTE (aucun changement s'il en a moins) ;
  - image 8 bits, p < 16 : si le lump `PAL` + 4 lettres du sprite + p existe (`PALPOSS1`), ses
    768 octets (256 couleurs RVB, sans en-tête) remplacent les couleurs du PLTE ; la transparence
    du `tRNS` ne change pas. Sinon, les 16 premières couleurs prennent la ligne p.
- **RE** : `info->palette` choisit la palette N64 rangée après le sprite (`r_phase3.c`).
  **Doom64EX** (`I_ReadImage`) : même nom de lump et même repli ; donne en plus une palette à
  chaque joueur en multijoueur (type de départ − 1). **DZDoom** : sprites recolorés à l'avance
  dans ses données (`SPOS`, `BOS2`, `TRO2`, `SAR2`, `PLA1`-`3`), idées seulement.
- Types de palette non nulle (table) : sergent (`MT_POSSESSED2`), Spectre (`MT_DEMON2`),
  Nightmare Imp (`MT_IMP2`), **Baron** (`MT_BRUISER1` ; le Hell Knight garde la 0) et bot 1 :
  palette 1 ; bot 2 : palette 2.
- `DOOM64.WAD` : `PALPOSS1`, `PALSARG1`, `PALTROO1`, `PALBOSS1`, `PALPLAY1`-`3` (`PALPLAY3`
  inutilisé), plus des `PAL…0` identiques à la palette des PNG. Ces sprites sont des PNG 8 bits à
  256 couleurs, couleur 0 transparente ; aucun sprite 4 bits n'a plus de 16 couleurs.
- Couleur de sommet blanche si l'image est en pleine lumière, sinon couleur « objets » du secteur ;
  alpha = alpha de l'objet. `r_greenblood` remplace `BLUD` par `GBLD`.

### Armes
- Coordonnées 1 / 32 / 128, montée et descente 7 par tic ; balancement `1 + bob·cos(128·t)`,
  `32 + bob·sin` sur une demi-amplitude ; alpha des éclairs 100 (sauf BFG), 160 mitrailleuse, 170
  éclair du BFG ; recul de visée `0x2AA8000` (fusils, mitrailleuse, roquettes), × 3/4 par tic ;
  mitrailleuse : x ± 1, y 35 ou 31 selon la parité des munitions (EX : 34 / 30).
- Dégâts : poing 3-24 (× 10 en furie, portée 80) ; tronçonneuse 3-24 (portée 81) ; balle 4-16
  (première balle du pistolet précise) ; fusil 7 plombs ; super fusil 20 × 5-15, 2 cartouches,
  recul de 2 au sol ; roquette z 42, 30 devant, recul de 2 ; plasma et BFG z 32 (40 / 30 devant) ;
  BFG 40 cellules, 40 rayons sur 90°, 15 + 15 × somme des tirages.
- Unmaker : 0 artefact 1 rayon (tics de l'état), 1 artefact 1 rayon en 5 tics, 2 artefacts
  2 rayons en 4 tics (départ −1°, pas 2°), 3 artefacts 3 rayons en 4 tics, écart
  `((refire & 3) + 1) × 3°` ; 1 cellule par rayon ; l'angle n'avance qu'après un rayon manqué.
- Visée automatique : octet par joueur recopié d'une variable globale (`14054342c`, défaut 1,
  forcé à 1 en démo), **sans cvar** ; portée 1024, essais au centre puis ±5,6°.

### Armes du joueur, première partie (vérifiées à l'étape 3.13)
- **Table** (`1404af520`, 6 entiers par arme : munition, états de montée, descente, attente, tir,
  éclair) et états (`1403e31a0`), identiques à RE : 0 tronçonneuse `SAWG`, 1 poing `PUNG`,
  2 pistolet `PISG`, 3 fusil `SHT1`, 4 super fusil `SHT2`, 5 mitrailleuse `CHGG`, 6 lance-roquettes
  `ROCK`, 7 plasma `PLAS`, 8 BFG `BFGG`, 9 Unmaker `LASR` ; munitions 0 balles, 1 cartouches,
  2 cellules, 3 roquettes, 5 aucune.
- **`A_WeaponReady`** (`140166830`) : remet le joueur à son image de repos s'il est dans ses images
  d'attaque (états 6 et 7) ; arme suivante en attente ou joueur mort → descente ; sinon, sans tir :
  `sx = 1 + bob·cos(a)`, `sy = 32 + bob·|sin(a)|`, `a = 128 × temps` (8192 par tour : 64 tics en x,
  32 en y), comme Doom ; avec le tir : **`P_FireWeapon`** (`140166720`) : munitions vérifiées,
  joueur à l'état 6 (`PLAY` E 12 puis F en pleine lumière 6, puis repos), arme remise à (1, 32),
  état de tir, bruit pour les monstres.
- **`P_CheckAmmo`** (`140166530`) : 40 cellules pour le BFG, 2 cartouches pour le super fusil,
  1 sinon ; sans assez de munitions, l'arme suivante dans l'ordre plasma, super fusil (plus de 2
  cartouches), mitrailleuse, fusil, pistolet, tronçonneuse, roquettes, BFG (plus de 40), Unmaker,
  poing (l'ordre de Doom) ; triche des munitions infinies respectée.
- **`A_ReFire`** (`140166940`, décodée à la main) : touche tenue, aucune arme en attente, joueur
  vivant → `refire + 1` et `P_FireWeapon` ; sinon `refire = 0` et `P_CheckAmmo`. **`A_Raise`**
  (`140166b10`, décodée) : − 7 par tic jusqu'à 32 ; **`A_Lower`** (`140166980`) : + 7 jusqu'à 128 ;
  mort : l'arme reste en bas. **`P_BringUpWeapon`** (`140166350`) : (1, 128), opacités de l'arme et
  de l'éclair remises à 255, son 5 pour la tronçonneuse, 80 (bourdonnement) pour le plasma.
- **`A_GunFlash`** (`140166b50`) : joueur à l'état 7 (F en pleine lumière 6) ; opacité de l'éclair
  100 sauf pour le BFG ; état de l'éclair. Le pistolet, le fusil et le super fusil mettent leur
  éclair eux-mêmes (opacité 255), la mitrailleuse à 160.
- **Dessin de l'arme** (`140191220`) : écran virtuel de 320 × 240 centré, échelle hauteur / 240 ;
  sommet du sprite à `sy − décalage haut` depuis le haut de l'écran, bord gauche à
  `sx − décalage gauche − 160` depuis le centre ; opacité = opacité du joueur × celle du sprite
  d'arme / 255 (joueur invisible à 127 : l'arme aussi) ; couleur « objets » du secteur, ou blanc
  en pleine lumière. Pistolet au repos (décalages 124, 122) : sommet à 154 / 240 de la hauteur.
- **`A_Punch`** (`140166ba0`) : `((P_Random & 7) + 1) × 3` (× 10 en furie) ; angle ± (deux tirages,
  premier − second) << 18 ; portée 80, fenêtre ± 0,75 ; s'il touche : son 53 et le joueur se tourne
  vers lui. **`A_Saw`** (`140166cb0`) : mêmes dégâts, angle (troisième − deuxième tirage) << 18,
  portée 80 + 1/65536 ; dans le vide son 7, sinon son 8 et rotation de Doom (± 4,5°, ou jusqu'à
  4,29° de la cible), `JUSTATTACKED`. **`A_ChainSawReady`** (`140166e40`) : son 6 puis
  `A_WeaponReady`. L'impact « mêlée » (état 490) n'est que pour une portée de 80 exactement
  (`P_SpawnPuff` `140163800`) : le poing, pas la tronçonneuse.
- **`P_BulletSlope`** (`140167180`) : `P_AimLineAttack` à 1024 au centre, puis + 5,625°, puis
  − 5,625° (visée automatique toujours active). **`P_GunShot`** (`140167200`) :
  `((P_Random & 3) + 1) × 4`, angle (troisième − deuxième) << 18 sauf pour un tir précis, portée
  2048, à la pente visée. **`A_FirePistol`** (`140167290`) : son 1, état 7, munition − 1, éclair,
  visée, balle précise si `refire = 0`.
- Suite à l'étape 3.13b : section « Armes du joueur, deuxième partie ».
- **Choix par numéro** (`1401806e0`, commande `weapon N`) : N = l'index de la table ; 1 donne la
  tronçonneuse si on l'a et qu'elle n'est pas en main, 3 le super fusil de même. **`P_GiveWeapon`**
  (`14015ddb0`) : 2 recharges de munitions (1 si l'arme a été lâchée), et l'arme devient la suivante
  si elle est nouvelle ; ramassage : son 90, message `$p_got_*`. Objets des armes (2005 `CSAW`,
  2001 `SHOT`, 82 `SGN2`, 2002 `MGUN`…) : rayon 20, taille 16, sans gravité. Furie : passage au
  poing s'il n'est pas en main.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Place de l'arme | 320 × 240, repos (1, 32) | même dessin, coordonnées 0 / 96 | comme Kex | `ResW 320`, `ResH 241` | `WeaponScaleY 1.0` | armes de GZDoom |
| Montée, descente | 7 par tic | 7 | 7 | celles de GZDoom | réglables | — |
| Balancement | Doom, sans lissage, arrêt net au tir | idem | idem | `BobStyle Normal` de GZDoom | le sien | — |
| Opacité de l'éclair | 100 (`A_GunFlash`, sauf BFG), 160 mitrailleuse, sinon 255 | 100 au seul lance-roquettes | comme Kex | `FlashAlpha` | la sienne | — |
| Tronçonneuse | fenêtre ± 0,75, pas de visée verticale | idem | visée verticale | `A_Saw` de GZDoom | son `A_D64Saw` | — |
| Recul de la vue | fusils, mitrailleuse, roquettes | idem | idem | `A_SetPitch` | par paliers, aussi au pistolet | `A_D64Recoil` |

### Armes du joueur, deuxième partie (vérifiées à l'étape 3.13b)
- **États** (`1403e31a0`, relus dans l'exécutable : 729 à 760, identiques à RE) : fusil `SHT1`
  (tir 733 : A 4 `A_FireShotgun`, B 18, C 5, A 3, A 7 `A_ReFire` ; l'état 732, A 2, n'est jamais
  utilisé ; éclair D en pleine lumière 4) ; super fusil `SHT2` (tir 742 : A 1, A 4
  `A_FireShotgun2`, B 7, B 5 `A_CheckReload`, B 5 × 3, B 5 `A_LoadShotgun2`, C 4 `A_CloseShotgun2`,
  A 5 `A_ReFire` ; éclair D 4) ; mitrailleuse `CHGG` (tir 756 : A 3 et B 3 `A_FireCGun`, B 0
  `A_ReFire` ; éclairs D 3 puis C 3). Table des armes : munitions 1 / 1 / 0 (cartouches, cartouches,
  balles).
- `A_ReFire` agit dès l'entrée de son état : touche tenue, le fusil tire toutes les 30 tics
  (4 + 18 + 5 + 3), le super fusil toutes les 41.
- **`A_FireShotgun`** (`140167350`) : son 2, joueur à l'état 7, 1 cartouche, éclair (opacité
  inchangée, donc 255), `P_BulletSlope`, recul `0x2AA8000`, puis 7 fois le tir de `P_GunShot`
  jamais précis (dégâts du 1er tirage, angle 3e − 2e << 18). RE ne met pas le joueur à l'état 7.
- **`A_FireShotgun2`** (`1401674b0`) : son 56, état 7, 2 cartouches, éclair, visée, recul ; **au sol**
  (`player + 0x230`, le même champ que la vue `1401803f0` et la poussée `1401806e0`) : vitesse
  + 2 × (cos, sin) de l'angle + 180° (RE : `P_Thrust` de `FRACUNIT`, que le N64 double aussi) ;
  20 plombs : dégâts `5 × (1er tirage % 3 + 1)`, angle (2e − 3e) << 19 (± 11,2°), pente visée
  + (4e − 5e) << 5 (± 0,12), portée 2048.
- **`A_CheckReload`** (`140166970`, décodée à la main) : un saut vers `P_CheckAmmo`.
  **`A_LoadShotgun2`** (`140167b80`) : son 57 ; **`A_CloseShotgun2`** (`140167b90`) : son 58, sans
  nouveau tir (celui d'UZDoom appelle `A_ReFire`).
- **`A_FireCGun`** (`140167680`, octets relus) : rien si la munition est à 0 ; son 1, état 7,
  munition − 1 ; `sx` = ± 1 au hasard ; `sy` = **31 si la munition avant le tir est paire, 35 si elle
  est impaire** (`0x230000 − ((−1 − 2a) & 2) << 17` ; RE et EX : 30 / 34) ; opacité de l'éclair 160 ;
  éclair = premier éclair + (état courant − 756), donc D puis C ; recul ; visée ; balle précise si
  `refire = 0`.
- **`P_MovePsprites`** (`1401691f0`) : l'arme, puis l'éclair, dans la même passe ; l'éclair suit la
  position de l'arme. Un éclair posé par une action de l'arme perd donc tout de suite un tic :
  3 tics → 2 affichés (pistolet, mitrailleuse : D, D, rien, C, C, rien), 4 → 3 (fusils). UZDoom
  attend le tic suivant, et fait partir le premier tir après sa passe.
- **Position interpolée** : le dessin (`140191220`) lit la position de l'arme dans deux champs à part
  du sprite d'arme (`+ 0x44`, `+ 0x74`), comme une interpolation entre deux tics.
- **`P_CheckAmmo`** (`140166530`, relue) : ordre plasma (cellules), super fusil (**plus de 2**
  cartouches), mitrailleuse (balles), fusil (cartouches), pistolet (balles, sans regarder s'il est
  possédé), tronçonneuse, roquettes, BFG (plus de 40), Unmaker (plus que son coût), poing.
- **`P_GiveAmmo`** (`14015dc30`) : recharges `1403ec798` = 10 balles, 4 cartouches, 20 cellules,
  1 roquette ; une demi-recharge pour 0 ; × 2 en difficulté 0 et 4 ; si la munition était à 0 :
  balles avec le poing → mitrailleuse si possédée, sinon pistolet ; cartouches avec le poing ou le
  pistolet → fusil ; cellules avec le poing ou le pistolet → plasma ; roquettes avec le poing →
  lance-roquettes.
- **Sons** (`140194a50`) : Kex prend un canal libre et **ne coupe jamais** le son précédent d'une même
  origine ; il refuse seulement une 6e copie démarrée au même tic, ou un son qui occupe déjà la
  moitié des canaux. La mitrailleuse (son 1 de 22 tics, un tir toutes les 3 tics) superpose donc ses
  tirs. Volumes (`1403ec9f0`) : sons 1 et 2 : 0,557 ; 56 : 1 ; 57 et 58 : 0,707.
- **UCZDoom** (étape 3.13b) : `A_D64FireShotgun`, `A_D64FireShotgun2`, `A_D64FireCGun` (fonctions
  de `Weapon`), recul par `PlayerPawn.D64SetRecoilPitch` (gardé par `Doom64Player`) ; `A_CheckReload`
  d'UZDoom ; sons de chargement par `A_StartSound` ; sons des armes avec `CHANF_OVERLAP` ;
  `A_D64SetFlash` retire le premier tic de l'éclair ; super fusil `MinSelectionAmmo1 3`. Écarts :
  au ramassage de munitions à 0, UZDoom choisit la meilleure arme de ce type si l'arme en main est
  « faible » (poing ou pistolet ; `CheckWeaponSwitch`, non virtuelle) : le super fusil plutôt que le
  fusil, la mitrailleuse même avec le pistolet en main.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Fusil | 7 balles imprécises, état 7 du joueur, recul | sans l'état 7 | comme Kex | `A_FireBullets` 7 × 4 | `A_D64Bullets` 7 | `A_FireShotgun` de Doom + `A_D64Recoil` |
| Poussée du super fusil | 2 vers l'arrière, au sol seulement | `P_Thrust` 1 (doublé sur N64), au sol | `P_Thrust` 1 × 2, au sol | `ThrustThing` 2, toujours | réglage `ce_weaponthrust`, toujours | aucune |
| Plombs du super fusil | 20 × 5-15, ± 11,2°, pente ± 0,12 | idem | idem (hasard d'EX) | `A_FireBullets` (± 7,1° en hauteur) | ± 11,2°, ± 7,1° | `A_FireShotgun2` de Doom |
| Sons de chargement | 57, 58, sans nouveau tir | idem | idem | `A_LoadShotgun2` / `A_CloseShotgun2` de GZDoom | les siens | les siens, canal 5 |
| Position de la mitrailleuse | x ± 1, y 31 / 35 selon la parité | y 30 / 34 | y 30 / 34 | `FBF_RANDOMOFFSET` | x 0 / − 2, y 32 / 34 | x de − 1 à 1, y variable |
| Éclair de la mitrailleuse | 160, D puis C, 2 tics sur 3 | 160 | 160 | `FlashAlpha 0.627` | le sien | 100 |
| Sons superposés | oui (canal libre) | non relu | non relu | son du tir sur le canal de l'arme | `CHAN_AUTO` pour les tirs | canal de l'arme |

### Armes du joueur, troisième partie : lance-roquettes et plasma (vérifiées à l'étape 3.14a)
- **États** (`1403e31a0`, 761 à 796 relus, identiques à RE) : lance-roquettes `ROCK` (tir 764 : B 8
  `A_GunFlash`, B 10 `A_FireMissile`, B 0 `A_ReFire` ; éclair C 3, D 4, E 4, F 4 en pleine lumière) ;
  plasma `PLAS` (montée 773 : A 0 `A_PlasmaAnimate` puis A 1 `A_Raise` ; tir 775 : E 2 en pleine
  lumière `A_FirePlasma`, A 2 `A_PlasmaAnimate`, A 1 `A_ReFire` ; pas d'éclair dans la table, la
  bobine B, C, D de 2 tics en boucle, 778 à 780, sur le calque de l'éclair) ; BFG 781-790 et Unmaker
  791-796 pour les étapes 3.14b et 3.14c. Munitions : roquettes 3, cellules 2.
- Touche tenue : une roquette toutes les 18 tics, une boule de plasma toutes les 4 (`A_ReFire` agit
  dès l'entrée de son état).
- **`A_FireMissile`** (`140166f60`) : 1 roquette, recul `0x2AA8000`, poussée de 2 vers l'arrière au
  sol (comme le super fusil), `P_SpawnPlayerMissile` du type 25 (la roquette du Cyberdemon).
- **`A_PlasmaAnimate`** (`140167060`) : éclair = 778 + compteur, puis compteur + 1 modulo 3 ; un seul
  compteur pour tout le jeu (RE : `pls_animpic`).
- **`A_FirePlasma`** (`1401670a0`) : 1 cellule, éclair retiré, `P_SpawnPlayerMissile` du type 26 ; ni
  recul ni état du joueur.
- **`P_SpawnPlayerMissile`** (`140163c20`, comme RE) : hauteur et avance selon le type (25 : 42 et 30 ;
  26 : 32 et 40 ; 27 : 32 et 30 ; sinon 32 et 0) ; visée `P_AimLineAttack` (`140179540`) depuis cette
  hauteur, portée 1024, au centre puis ± 5,625° ; sans cible : angle du joueur, pente 0 ; missile
  créé à z + hauteur, **son de départ joué depuis le missile** (octets relus ; RE : depuis le joueur),
  vitesse × (cos, sin, pente) ; puis, si le **dernier tracé** de visée s'est arrêté sur une ligne à
  moins de `0xC80` (50 unités sur 1024), ou si `P_TryMove` vers le point situé à l'avance devant le
  joueur échoue : `P_ExplodeMissile` tout de suite. **Corrigé à l'étape 3.16b** : ce `P_TryMove`
  (`140160e10`, celui de RE `p_map.c`) blesse aussitôt l'objet tirable que `PIT_CheckThing`
  (`140164950`) a gardé, de ((r & 7) + 1) × les dégâts du missile, puis le missile explose. À bout
  portant, le monstre prend donc ces dégâts directs **et** le souffle. La 3.14a ne donnait que le
  souffle : les dégâts en fin de tic ne valent que pour le vol (`P_XYMovement`).
- **`P_AimLineAttack`** : départ à z + hauteur (z + moitié + 12 si 0), fenêtre ± 0,75 ; une ligne à
  une face, une ouverture fermée ou une fenêtre refermée arrête le tracé et garde la ligne et sa
  fraction ; la première chose touchable dans la fenêtre devient la cible.
- **`P_BringUpWeapon`** (`140166350`) : son 80 si l'arme qui sort est le plasma (et note qu'il joue) ;
  quand une autre arme sort, coupe tous les canaux qui jouent ce son (RE et EX : coupé dans
  `A_Lower`).
- **Son 80** (`SFX_112`, volume 0,184) : boucle de la table (`1403ec9f0`) donnée à
  `FMOD::Channel::setLoopPoints(6852, 4, 94720, 4)`, l'unité 4 étant `FMOD_TIMEUNIT_PCMBYTES` : des
  octets, donc les échantillons 3426 à 47360 de ce WAV 16 bits mono (le son 83, `SFX_115`, boucle de
  4050 à 34470). Tir du plasma : son 3 (0,469) ; explosion : son 12 (0,823).
- **Objets** (table `1403e9540`) : type 26, boule de plasma `PLSS` A / B 3 en pleine lumière, mort C 2
  (opacité × 3/4, `14015ca30`), D à H 2 ; rayon 13, taille 8, vitesse 40, dégâts 5 ; type 25 = la
  roquette (vitesse 30, dégâts 20, fumée, explosion de rayon 128) ; type 27 = boule du BFG (3.14b).
- **UCZDoom** (étape 3.14a) : natif `D64SpawnPlayerMissile` (hauteur et avance en paramètres),
  `D64_AimLineAttack` avec la hauteur de départ et la fraction de la ligne qui l'arrête,
  `D64PlasmaAnimPic` (compteur du jeu) ; `A_D64FireMissile`, `A_D64FirePlasma`, `A_D64PlasmaAnimate` ;
  bourdonnement sur un canal à part, coupé par `Doom64Weapon.PlayUpSound` (et à la renaissance) ;
  points de boucle posés au chargement des sons (`D64_SetSoundLoops`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Départ du missile | z + 42 / 32, 30 / 40 devant, visée depuis cette hauteur | idem | idem, vitesse réduite par la vue | `A_FireCustomMissile` (+ 4 ou − 8) | `A_FireProjectile` | missiles de Doom |
| Mur ou monstre tout près | explosion immédiate (ligne à 50 unités, `P_TryMove`) | idem | idem | non | non | non |
| Son de départ | depuis le missile | depuis le joueur | depuis le missile | du missile | les siens | ceux de Doom |
| Poussée du lance-roquettes | 2 vers l'arrière au sol | `P_Thrust` 1 (doublé), au sol | `P_Thrust` × 2, au sol | `ThrustThing` 2, toujours | réglage | aucune |
| Bobine du plasma | B, C, D en boucle, départ par un compteur du jeu | idem (`pls_animpic`) | idem | inventaire `PLS_AnimPic` | ses images | ses images |
| Bourdonnement | son 80 en boucle de 3426 à 47360, coupé quand une autre arme sort | coupé par `A_Lower` | coupé par `A_Lower` | `A_PlaySound` en boucle (son entier) | `CHANF_LOOPING` | `CHANF_LOOP` |

### Armes du joueur, quatrième partie : le BFG (vérifié à l'étape 3.14b)
- **États** (781 à 790, identiques à RE) : A 20 `A_BFGsound` (`140167b20` : son 4), B 10
  `A_GunFlash` (le BFG garde son éclair opaque), B 10 `A_FireBFG`, B 20 `A_ReFire` ; éclair C 8, D 5,
  E 3 en pleine lumière. Touche tenue : un tir toutes les 40 tics.
- **`A_FireBFG`** (`140167030`, décodée à la main) : 40 cellules (`add [munition], -40`), puis
  `P_SpawnPlayerMissile` du type 27 (z + 32, 30 devant) ; ni recul ni état du joueur.
- **Boule** (type 27) : `BFS1` A / B 2 en pleine lumière ; rayon 13, taille 8, vitesse 40 (aussi avec
  `-fast`, qui n'accélère que les boules de l'Imp, du Baron, du Hell Knight et du Cacodemon), dégâts
  100, son de mort 11 (0,557) ; mort : C 8 `A_BFGFlash`, D 6 opacité × 3/4 (`14015ca30`), E 3
  `A_BFGSpray`, F 3 × 3/4, G 2, H 2.
- **`A_BFGFlash`** (`1401677f0`, décodée à la main) : sans tireur, rien ; si le tireur est un joueur,
  son `bfgcount` (`+ 0x110`) passe à 100 ; opacité de la boule 170. RE : `players[0].bfgcount`.
- **`A_BFGSpray`** (`140167820`, comme RE) : 40 visées depuis le tireur (z + moitié + 12, fenêtre
  ± 0,75, portée 1024 + 1/65536), de l'angle de la boule − 45° par pas de `0x1999999` (2,25°) ; chaque
  chose trouvée : objet de type 46 au milieu de sa hauteur, puis dégâts du tireur (infligés et causés)
  `15 + Σ (15 tirages & 7)` (15 à 120) ; enfin opacité de la boule × 3/4.
- **Type 46** (`MT_BFGSPREAD`) : `BFE2` A 4, B 3 (× 3/4), C à F 2, en pleine lumière ; rayon 20,
  taille 16, ne tombe pas.
- **Flash vert** (`140197240`) : juste après celui de l'invulnérabilité, si `bfgcount` n'est pas nul,
  couleur (0, `bfgcount`, 0) ; `bfgcount` − 6 par tic, vivant (`1401806e0`) ou mort (`140180510`),
  borné à 0 (RE `p_user.c` aussi).
- **`P_CheckAmmo`** : le BFG n'est choisi seul qu'avec plus de 40 cellules.
- **UCZDoom** (étape 3.14b) : `A_D64FireBFG` (`Weapon`), `A_D64BFGFlash` et natif `A_D64BFGSpray`
  (`Actor`), compteur par `PlayerPawn.D64SetBFGCount` / `D64GetBFGCount` (gardé par `Doom64Player`,
  lu par `D64FlashColor`) ; `Doom64BFG9000` (`MinSelectionAmmo1 41`), `Doom64BFGBall`,
  `Doom64BFGExtra` ; type de dégâts `BFGSplash` d'UZDoom pour les rayons (messages de mort).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Tir | son, éclair 20 tics plus tard, boule 10 tics après, 40 cellules | idem | idem | `A_FireCustomMissile` | le sien | `A_FireBFG` de Doom |
| Boule | vitesse 40, dégâts 100, aussi avec `-fast` | idem | idem | `FastSpeed 80` | la sienne | celle de Doom |
| Flash vert | (0, `bfgcount`, 0), 100 puis − 6 par tic, au joueur qui a tiré | idem, au joueur 0 | au joueur qui a tiré | `A_BFGFlash("00 ff 00", 100)` | un bonus `D64BFGFlash` | selon la distance |
| Opacité de la boule à l'explosion | 170, puis × 3/4 trois fois | idem | idem | — | 0,8 puis 0,67 | `A_FadeAlpha` |
| Rayons | 40 sur 90° depuis le tireur, 15 à 120, objet 46 | idem | idem | `A_BFGSpray` de GZDoom | celui de GZDoom | celui de GZDoom |

### Armes du joueur, cinquième partie : l'Unmaker et son laser (vérifiés à l'étape 3.14c)
- **États** (791 à 796, identiques à RE) : prêt A 2 `A_WeaponReady` ; tir A 8 `A_FireLaser`, A 3
  `A_ReFire` ; éclair B 3 en pleine lumière. Munitions : cellules.
- **`A_FireLaser`** (`140168b00`, appel de `P_LineAttack` relu en octets) :
  - artefacts du joueur (`+ 0x5c`, bits 1, 2, 4) comptés : `((a & 3) != 0) + ((a & 3) == 3) +
    ((a & 4) != 0)` (Doom64EX : la table 0, 1, 1, 2, 1, 2, 2, 3 de la N64) ;
  - 0 : 1 laser, image de 8 tics ; 1 : 1 laser, image de **5** tics ; 2 : 2 lasers, 4 tics, départ
    à l'angle − `0xB60000` (1°), écart `0x16C0000` (2°) ; 3 : 3 lasers, 4 tics, écart
    `((refire & 3) + 1) × 0x2220000` (3° à 12°), départ à l'angle − écart ;
  - le nombre de lasers est gardé dans une variable du jeu (`140540f78`, 1 au départ) : c'est le
    coût que `P_CheckAmmo` exige, et le seuil (« plus que ») pour choisir l'Unmaker seul ;
  - pour chaque laser : visée depuis z + 40, portée 4096 ; 1 cellule ; dégâts `((P_Random & 7) + 1)
    × 10` ; `P_LineAttack(joueur, angle, 4096, pente visée ou 0, dégâts)`, qui part du milieu + 12 ;
    l'angle n'avance que si ce tir n'a touché aucune chose ;
  - le laser : début à 30 unités devant le joueur (selon **son** angle) et z + 40 ; fin = là où le
    tir s'est arrêté ; avance de 32 par tic le long du tir (`cos`, `sin`, pente × 32) ; longueur
    entière ; découpé (`140167ba0`), un objet laser (`kexDoomThinkerLaser`), un objet de type 28 à la
    fin ;
  - après les lasers : son 79 (0,741), joueur posé directement sur l'état 7 (F en pleine lumière
    6), éclair (opacité inchangée).
- **Mode laser du tir** (`140179640`, portée `0x10000000`) : ni impact ni sang ; une chose touchée :
  fin 10 unités avant elle, dégâts du joueur ; un mur : fin 4 unités avant (même contre une face
  `BLANK`, même sous un ciel si l'autre côté est aussi un ciel) ; au-dessus d'un plafond de ciel ou
  sans rien toucher : la fin reste à la position du joueur (ses pieds).
- **Découpe** (`140167ba0`, `P_LaserCrossBSP` de RE) : à chaque nœud dont la ligne sépare les deux
  bouts, morceau coupé au point d'intersection (calcul entier 16.16), longueur partagée ; dans chaque
  sous-secteur, un marqueur de type 24 (numéro 90, drapeau `0x10000000`) au milieu du morceau.
- **Réflexion** (`140168a70`) : compteur du premier morceau + 64 par tic ; sous sa longueur, son début
  avance d'un pas (32 unités) ; sinon, le morceau et son marqueur disparaissent et le suivant prend la
  suite ; après le dernier, l'objet de fin s'efface (`P_FadeMobj` − 24 jusqu'à 0).
- **Dessin** (`14018e8d0`, appelé par `14018fe90` pour les objets au drapeau `0x10000000`, sprite
  127 = `BOLT` A) : une bande du début actuel du morceau à sa fin, tournée vers la caméra (côté =
  produit vectoriel du laser et de sa part perpendiculaire à la vue), de (décalage haut − hauteur) ×
  0,35 à (décalage haut + hauteur) × 0,35 unités de la ligne : 0 à 1,4 pour `BOLT` (16 × 2, décalages
  8 et 2, rouge) ; couleur de sommet (255, 0, 0, opacité du marqueur). La table des sprites de Kex
  compte 128 noms : ceux de RE, puis `RBLD`, `GBLD`, `BOLT`. RE : bande horizontale de 2 unités, rouge
  au centre, sans texture ; Doom64EX : `BOLT` à plat, de − 2 à 0, teinte rouge.
- **Objets** : type 24, invisible sans laser, rayon 20, taille 16 ; type 28 (`LASS` A / B 3 en pleine
  lumière), rayon 8, taille 8.
- **UCZDoom** (étape 3.14c) : natif `D64FireLaser` (un laser), mode laser de `D64_LineAttack`,
  `d64_laser.cpp` (réflexion `DDoom64Laser`, découpe par les nœuds **d'UZDoom**, qui reconstruit
  ceux des cartes : les coupes ne sont pas celles de Kex), drapeau `D64RENDERLASER` dessiné par
  `HWSprite` ; `A_D64FireLaser` (`Weapon`) ; `Doom64Unmaker` (son coût `AmmoUse1` et son seuil
  `MinSelAmmo1` suivent le dernier tir), `Doom64LaserMarker`, `Doom64LaserPuff`.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Lasers selon les artefacts | 1 / 1 / 2 / 3, images 8 / 5 / 4 / 4 tics | idem (table) | idem | états par artefact | les siens | les siens |
| Dégâts | tir de Kex sans impact, 10 à 80 | `P_DamageMobj` après la visée | comme Kex | `A_FireLaser` de GEC | `LineAttack` + son impact | les siens |
| Fin du laser | où le tir s'arrête | fraction de la visée, ou 2048 | comme Kex | marqueurs GEC | son impact | — |
| Disparition | + 64 par tic, début + 32, morceaux par nœud BSP | idem | idem | — | la sienne | la sienne |
| Dessin | bande `BOLT` de 1,4 face à la caméra, rouge | bande horizontale de 2, rouge au centre | `BOLT` à plat, 2 de large | marqueurs | son objet | le sien |

### Ramassage (`14015de30`) : messages de `Doom64.kpf`
- `$p_got_armor` (100, type 1, si < 100), `$p_got_megaarmor` (200, type 2), `$p_got_health_bonus`
  / `$p_got_armor_bonus` (+2, plafond 200), clés `$p_got_keycard_*` / `$p_got_skull_*` (message
  seulement si nouvelle), `$p_got_stimpack` (+10), `$p_got_medikit` / `$p_got_medineed` (+25),
  `$p_got_supercharge` (+100, plafond 200), `$p_got_invulnerability` (900 tics),
  `$p_got_berserk` (santé 100, furie 90 → 1), `$p_got_invisibility` (1800 tics),
  `$p_got_radiation_shield` (1800), `$p_got_computer_map`, `$p_got_light_amp` (3600 tics,
  facteur 300), `$p_got_megasphere` (santé 200, armure 200 type 2), munitions `$p_got_clip` (10,
  5 si lâché) … `$p_got_cell_pack` (100), `$p_got_shells_4` (`_8` en difficultés 0 et 4),
  `$p_got_backpack`, armes `$p_got_chainsaw` … `$p_got_unmaker`, objet secret
  `$p_got_secret_item` (ajout de Kex). Artefacts : `ART1` → `$p_got_artifact1`, **`ART2` →
  `$p_got_artifact3`, `ART3` → `$p_got_artifact2`** (bits 1 / 2 / 4).
- Munitions × 2 en difficultés 0 et 4 ; changement automatique d'arme quand la munition était à 0.
- Sons : objets 24, bonus 78, armes 90. Déclencheur au toucher (ou objet 89) : ligne de tag = tid,
  sinon macro ; l'objet 89 n'est jamais retiré.
- **Revérifié à l'étape 3.7a** (santé, armures, munitions, sac) :
  - portée : objet au plus à la taille du joueur au-dessus de ses pieds, au plus 8 en dessous ;
  - santé : `stimpack` +10 et `medikit` +25 refusés à 100 ou plus, plafond 100 ; message du
    `medikit` « dont vous aviez besoin » si la santé d'arrivée est sous 50, soit celle d'avant sous
    25 (RE et Doom64EX regardent la santé d'après : bogue corrigé) ; bonus +2 jusqu'à 200 (Doom :
    +1) ; supercharge +100 jusqu'à 200 ;
  - armures : verte (100, type 1) refusée à 100 ou plus, bleue (200, type 2) à 200 ou plus, quel
    que soit le type ; bonus +2 jusqu'à 200 (Doom : +1), type 1 s'il n'y en avait pas ;
    mégasphère : santé 200 et, sous 200 d'armure, 200 de type 2 ;
  - munitions refusées au maximum (200, 50, 300, 50 ; × 2 avec le sac) : chargeur 10 (5 lâché),
    boîte 50, cartouches 4, boîte 20, roquette 1, caisse 5, cellule 20, pack 100 ; le sac double
    une fois les maximums et donne une recharge de chaque munition ;
  - sons : 24 pour ces objets, les clés, le sac et les artefacts ; 78 pour la supercharge, la
    mégasphère et les bonus de pouvoir ; joué pour le joueur local, sans origine ;
  - frames et drapeaux : ceux de la table des objets, identique à RE (`BON1` ABCD 3 tics,
    `BON2` ABCDCB 3, `MEGA` ABCDCB 4 en pleine lumière, `ARM1`/`ARM2` AB 6 en pleine lumière) ;
    `COUNTITEM` sur les bonus, la supercharge, la mégasphère et les bonus de pouvoir sauf la
    combinaison ; aucun objet ne tombe.
- Doom64EX : comme RE. DZDoom : classes DECORATE dérivées des objets de GZDoom, fondu
  d'apparition (`FTF_D64FADE`) ; idées seulement.
- **Bonus de pouvoir, revérifiés à l'étape 3.7b** (ramassage `14015de30`, pensée du joueur
  `14017f4c0`, lumière `140160b30`) :
  - invulnérabilité 900 tics ; combinaison 1800 ; carte : refusée si déjà connue ;
  - furie : santé + 100 jusqu'à 100 si elle est sous 100, compteur de force 90 qui descend jusqu'à
    1 (voile rouge, étape 3.7c ; poing × 10 tant qu'il dure), passage au poing ;
  - invisibilité 1800 : drapeau d'ombre (les monstres visent mal), objet joueur dessiné à
    l'alpha 127, et à 255 pendant les 61 derniers tics quand le compteur (avant sa baisse) a le
    bit 8 à 0 (RE inverse le drapeau d'ombre à la place) ; drapeau retiré à la fin ;
  - visière 3600 : pour le joueur local seulement, facteur 300 ; la lumière des cartes prend le
    plus grand du facteur et de `g_brightness`, plus 100 (`140160b30`, constante 100.0 en
    `140423380`) : 400 % au lieu de 150 % par défaut ; quand la visière est finie, le facteur
    baisse de 4 par tic jusqu'à 0. Remis à 0 quand le joueur renaît (`140140990`), sauvegardé
    avec la partie, mais pas remis à 0 par la carte suivante (« Le joueur d'une carte à l'autre »). RE : plus grand de `brightness + 100` et du facteur, baisse pendant les 120
    derniers tics ;
  - les voiles d'écran (blanc d'invulnérabilité, rouge de furie, vert de combinaison) font partie
    des flashs additifs (`ST_UpdateFlash` de RE, voir étape 3.7c).
- Alpha de l'arme du joueur invisible : RE 144 ; fonction de Kex pas encore trouvée (étape 3.13).

### Clés, verrous et artefacts (vérifiés à l'étape 3.8)
- **Table** (`1403e9540`, états `1403e31a0`, structure de 32 octets ; identiques à RE) :
  - clés : sprites 39-44 (`BKEY`, `RKEY`, `YKEY`, `YSKU`, `RSKU`, `BSKU`), états 531-542 : image A
    5 tics, puis A en pleine lumière 5 tics ; rayon 20, taille 16, `SPECIAL | NOTDMATCH`, pas de
    gravité ;
  - artefacts : sprites 45-47 (`ART1`-`ART3`), états 543-566 : ABCDEDCB en pleine lumière, 4 tics
    chacune ; rayon 20, taille 16, `SPECIAL` seulement.
- **Ramassage** (`14015de30`) :
  - clé : si le joueur l'a déjà (cartes `+0x54` bleue, `+0x55` jaune, `+0x56` rouge, crânes `+0x57`
    bleu, `+0x58` jaune, `+0x59` rouge), pas de message ; sinon message, compteur de flash (`+0x10c`)
    mis à 4, clé donnée ;
  - artefacts : bit 1 / 2 / 4 ajouté à `+0x5c` **sans condition**, message rangé dans la 3e ligne
    de messages du joueur (`+0xf0` ; les ramassages utilisent la 1re, `+0xc0`, l'objet secret la
    2e, `+0xd8`), succès « ACH_PERSISTENCE » quand les trois y sont (ignoré) ;
  - puis, pour tous : déclencheur au toucher, compteurs objets / secret, objet retiré, flash + 4,
    son 24 (aucun des cas clés et artefacts ne change le son).
- **Verrous** (`14017a910`) : bit `0x400` bleu, sinon `0x800` jaune, sinon `0x200` rouge ; carte ou
  crâne ; sans eux : message `$p_need_*_key` (1re ligne), son 92 (« oof »), marque pour le
  clignotement de la clé dans l'interface (`+0x248`, phase 6).
- **Interrupteurs d'artefact** 90 / 91 / 92 (`1401624f0`, appelé avec 0 / 1 / 2) :
  - sans l'artefact : message `$p_need_artifact`, sans son ; rend « échec » ;
  - avec lui : cherche la première ligne de tag = tag + 1 et la passe à `14017a910` avec le joueur
    (special, bascule d'interrupteur, effacement) ;
  - aucune ligne trouvée : Kex passe la ligne d'indice −1 (lecture hors du tableau) ; UCZDoom
    rend « échec » ;
  - activé par un monstre (drapeau `0x1000`) : Kex lirait un joueur nul ; UCZDoom ne fait rien.
- **RE** : artefacts refusés si déjà possédés, message selon le nombre d'artefacts, son du bonus de
  pouvoir ; 90-92 ne testent que le premier artefact (`(artifacts & 1) << n`) et jouent « oof ».
  **Doom64EX** : message par type, refus seulement en réseau, bon artefact testé : Kex suit EX.
  **DZDoom** : idées seulement.
- Données : 89 clés et 7 artefacts (MAP29, MAP30, MAP31, MAP39) ; interrupteurs 90-92 dans MAP28
  (90 → 91 → 92, sans ligne de tag 42) et MAP39 (sols 19 de tags 15, 17, 19).

### IA des monstres et tirs instantanés (vérifiés à l'étape 3.9)
- **Passe de vue** (`14017f4c0`, avant les mouvements) : pour chaque objet qui compte comme ennemi
  (`COUNTKILL`), pas un cadavre, dont l'état en est à son dernier tic (`tics == 1`), le drapeau
  « cible visible » (`0x4000000`) est effacé, puis remis si `P_CheckSight` (`140179ed0`) voit la
  cible. Les attaques s'en servent ; aucune ne refait de test de vue.
- **`P_LookForPlayers`** (`14015a910`) :
  - sans cible vivante et vue, le monstre prend le **joueur 0** s'il est vivant, sans le voir, et
    rend « non » ; les bots (types 1-3) prennent le monstre vivant le plus proche ;
  - avec une cible vue : « oui », sauf si elle est derrière (entre 90° et 270°) à plus de 80 unités,
    quand le secteur n'a pas entendu de bruit et sans `allaround`.
- **`A_Look`** (`14015ac70`) :
  - sinon, le bruit du secteur réveille, sauf une embuscade ; seuil remis à 0 ;
  - son de vue 27-29 → 27 ou 28, 30-31 → 30 ou 31 ; à pleine puissance pour le Cyberdemon (16) et
    la Mother Demon (19) ;
  - puis l'état « See ».
- **`A_Chase`** (`14015ada0`) :
  - réaction − 1 ; seuil − 1, ou 0 sans cible vivante ;
  - virage de 45° vers `movedir` ;
  - sans cible tirable : nouvelle recherche, sinon état « Spawn » ;
  - après une attaque : nouvelle direction, sauf en difficulté 4 ou avec `-fast` ;
  - mêlée si `P_CheckMeleeRange` (`14015a4f0` : cible vue, distance approchée < 80 du centre, sans
    hauteur), avec le son d'attaque ;
  - missile si état de missile, (difficulté 4, `-fast` ou `movecount` à 0) et cible vue :
    - aussitôt si le monstre vient d'être touché ;
    - sinon si la réaction est à 0 : distance approchée − 64 (− 192 sans mêlée), moitié pour le Lost
      Soul (type 14), au plus 200, et tir si ce nombre ≤ `P_Random` ;
  - sinon `movecount − 1` et `P_Move`, ou une nouvelle direction ;
  - son d'activité si `P_Random` < 3.
- **`P_Move`** (`14015a550`) :
  - un objet avec gravité hors de son sol ne marche pas ;
  - vitesses par direction en `0x10000` / `47000` (diagonales) ;
  - un objet qui flotte et ne passe pas monte ou descend de 4 ;
  - sinon, si la ligne qui l'a bloqué (`blockline`) a un special : `movedir` = aucune, et
    `P_UseSpecialLine` si c'est une ligne « utiliser » (`0x4000`).
  - **`P_TryWalk`** (`14015a640`) : `movecount` = `P_Random & 7` (Doom : `& 15`).
  - **`P_NewChaseDir`** (`14015a690`) : l'algorithme de Doom (seuil 10 unités, diagonale, axe
    principal ou l'autre une fois sur 5, ancienne direction, les autres, demi-tour en dernier).
- **`A_FaceTarget`** (`14015b070`) : retire l'embuscade ; angle vers la cible, ± `(r2 − r1) << 21`
  si elle a `SHADOW`.
- **`A_Pain`** (`14015c890`) : son de douleur, à pleine puissance pour la Mother Demon.
- **`A_Scream`, `A_XScream`, `A_Fall`** : absents de l'export Ghidra, décodés à la main dans
  l'exécutable :
  - `A_Scream` : son de mort 40-42 → 40 ou 41, 43-44 → 43 ou 44, avec origine, pour tous ;
  - `A_XScream` : son 23 ;
  - `A_Fall` : retire `SOLID` seulement.
  - **Les objets lâchés** le sont dans `P_KillMobj`, au sol.
- **`A_PosAttack`** (`14015b3a0`) : son 1, `A_FaceTarget`, angle ± `(r2 − r1) << 20`, dégâts
  `((P_Random & 7) + 1) × 3`, portée 2048, pente « maximale ».
- **`P_LineAttack`** (`1401799d0`) :
  - départ à 12 unités au-dessus du milieu du tireur ;
  - pente « maximale » : fenêtre ± 0,75 ; pour le joueur, pente tirée de son angle de vue, donc 0
    (corrigé à l'étape D.5) ;
  - portée 4096 = laser : position seulement.
- **`PTR_ShootTraverse`** (`140179640`) :
  - ligne avec un special « tir » (`0x2000`) traversée : `P_UseSpecialLine` ;
  - ligne à deux faces : la fenêtre se resserre sur l'ouverture (sols ou plafonds différents) ; le
    tir continue tant qu'elle reste ouverte ;
  - sinon arrêt, 4 unités avant la ligne, à la hauteur du milieu de la fenêtre de départ ;
  - pas de puff si une des trois textures du côté avant est `BLANK` (différence avec RE), ni sur
    le ciel (au-dessus du plafond, ou deux plafonds de ciel) ;
  - objet tirable dans la fenêtre : touché au milieu de sa partie visible, 10 unités avant lui ;
    sang, ou puff s'il a `NOBLOOD` ; puis les dégâts.
- **`P_SpawnPuff`** (`140163800`) : `MT_SMOKE_SMALL`, hauteur ± `(r2 − r1) << 10`, montée de 1 par
  tic, tics − `P_Random & 1` ; image C (`S_490`) à la portée de mêlée (80).
- **`P_SpawnBlood`** (`1401638b0`) :
  - trois gouttes, chacune décalée de la précédente (`<< 11` en hauteur, `<< 12` en x et y) ;
  - montée de 2, tics − `P_Random & 1` ;
  - image C sous 9 de dégâts (RE : aussi B de 9 à 12).
- **Table** : Zombieman 20 de santé, rayon 32, taille 87, vitesse 8, douleur 200 ; sons vue 27,
  attaque 1, douleur 22, mort 40, activité 49. Imp : vue 30, douleur 22, mort 43, activité 50.
  Demon : vue 32, attaque 37, douleur 21, mort 45, activité 51. Boule de l'Imp : vitesse 10,
  dégâts 3, sons 91 et 12.
- **RE** : mêmes fonctions (sauf les gouttes de 9 à 12 et les côtés `BLANK`). **Doom64EX** : vise
  les monstres. **DZDoom** : IA de GZDoom.

### Imp, missiles des monstres et impact en fin de tic (vérifiés à l'étape 3.9b)
- **`A_TroopMelee`** (`14015b6e0`) : `A_FaceTarget`, puis, à portée de mêlée, son 38 et
  `((P_Random & 7) + 1) × 3`.
- **`A_TroopAttack`** (`14015b750`) : `A_FaceTarget`, puis l'attaque de missile `14015ab10` (direction
  0 / 1 / 2 = 0, + 45°, − 45°), dont le tableau par type donne le missile, la hauteur au-dessus des
  pieds et le décalage en avant :
  - Mancubus : 69, 50 en avant ;
  - Imp et Nightmare Imp : 64 ;
  - Cacodemon : 46 ;
  - Baron et Hell Knight : 48 ;
  - Arachnotron : 28, 20 en avant, non visé ;
  - Cyberdemon (et celui du titre) : 88, 45 en avant.
- **`P_SpawnMissile`** (`1401639d0`) :
  - le missile part du point donné, avec le son de départ joué par le missile ;
  - il est visé vers la cible (ou suit l'angle du tireur), à ± 22° si la cible a `SHADOW` ;
  - vitesse de la table ; × 2 et drapeau nightmare si le tireur est nightmare ; avec `-fast`, 20
    pour l'Imp, le Baron et le Hell Knight, 25 pour le Cacodemon ;
  - vitesse verticale vers le milieu de la hauteur de la cible, en distance / vitesse tics (au moins
    1) ;
  - s'il n'a pas de place au départ (`P_CheckPosition` seulement, sans avancer : `140164fe0`), il
    explose aussitôt.
- **Impact** :
  - `P_XYMovement` (`1401538f0`, pas de 16 au plus) et `P_ZMovement` (`140153bb0`) ne font pas
    exploser le missile qui touche ;
  - ils mettent de côté son action (`+0xd8`) : impact `140162d00` contre un mur ou un objet, en
    gardant l'objet touché ; explosion contre le sol ou un plafond ; suppression contre un plafond
    de ciel, un mur de ciel plus bas que lui, ou une ligne à une face dont le milieu est `BLANK` ;
  - après un impact du mouvement XY, ni mouvement vertical ni décompte ce tic ;
  - la dernière passe du tic joue l'action.
- **`140162d00`** :
  - dégâts `((P_Random & 7) + 1) × dégâts` à l'objet touché (source : le tireur) ;
  - fléchettes : sang ou puff et son 84 ;
  - puis l'explosion.
- **`P_ExplodeMissile`** (`140162bb0`) :
  - état de mort, vitesses à 0, tics − `P_Random & 1`, plus missile ;
  - arrête les sons venant du missile, puis joue son son de mort.
- **Table** :
  - Imp : santé 60, rayon 42, taille 94, vitesse 8, douleur 200 ; sons 30 (vue), 22, 43, 50 ;
  - boule de l'Imp : rayon 6, taille 8, vitesse 10, dégâts 3, sons 91 (départ) et 12 (impact),
    images `BAL1` ABC 4, puis DEFGHI 1, en pleine lumière.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) |
|---|---|---|---|---|
| Griffe | se tourne, portée vue < 80, son 38, 3 à 24 | idem | ne se tourne pas | `A_CustomMeleeAttack` de GZDoom |
| Départ de la boule | 64 au-dessus des pieds, visée, vers le milieu de la cible | idem | idem | `A_CustomMissile` 64 |
| Son de départ | joué par la boule | joué par l'Imp | joué par la boule | GZDoom |
| Vitesse | 10 ; 20 avec `-fast` ; × 2 nightmare | 10 | 10 ; × 2 nightmare | 10, `FastSpeed` 20 |
| Départ bloqué | test de place, explosion | idem | essai de déplacement | GZDoom (avance d'une demi-vitesse) |
| Impact | en fin de tic, ni mouvement vertical ni décompte | idem | appelé juste après le mouvement de l'objet | immédiat (GZDoom) |
| Explosion | tics − (0 ou 1) | idem | idem | `-RANDOMIZE` |

### Demon et mode rapide `-fast` (vérifiés à l'étape 3.9c)
- **Table** : Demon (3002, type 4) : santé 150, rayon 44, taille 100, vitesse 12, douleur 180,
  masse 400 ; sons 32 (vue), 37 (attaque, joué par `A_Chase` au début de la morsure), 21
  (douleur), 45 (mort), 51 (activité) ; facteurs de volume 1, 0,901, 0,901, 1, 0,741.
- **États** 44 à 64 : attente `SARG` **B** et **D**, 8 tics chacune, `A_Look` ; course AABBCCDD,
  2 tics, `A_Chase` ; morsure E et F 8 tics `A_FaceTarget`, G 8 tics `A_SargAttack` ; douleur H 2,
  H 2 `A_Pain` ; mort I 8, J 8 `A_Scream`, K 4, L 4 `A_Fall`, M 4 déclencheur de mort
  (`14015b2d0`, étape 3.15), N. Les états 65 à 68 (actions `14015c7d0` et `14015c7e0`, fondus)
  sont ceux du Spectre (étape 3.10).
- **`A_SargAttack`** (`14015b780`) : sans cible, rien ; `A_FaceTarget`, puis, à portée de mêlée,
  `(P_Random & 7) × 4 + 4` dégâts (4 à 32), sans son.
- **`-fast`** (drapeau `14075b218`, posé seulement par l'option `-fast` de la ligne de commande) :
  - `P_SetMobjState` (`140162af0`) et l'avance des états de la passe du tic (`14017f4c0`, par
    `1401629e0`) : pour les types 4 et 5 (Demon, Spectre) entrant dans les états 46 à 58 (course,
    morsure, douleur), tics ÷ 2, au moins 1 ;
  - `P_SpawnMobj` (`140162e70`) : pas de temps de réaction (0 au lieu de celui de la table) ;
  - `P_SpawnMissile` : vitesses 20 (Imp, Baron, Hell Knight) et 25 (Cacodemon) ;
  - `A_Chase` : missile sans attendre la fin du décompte des pas, et pas de nouvelle direction
    juste après une attaque. La difficulté cachée « Nightmare! » ne prend au mode rapide que ce
    dernier point (section suivante).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Taille, santé, vitesse | 44 × 100, 150, 12 | idem | idem | idem | idem | 30 × 56 (cartes de Doom II), vitesse 10 |
| Attente | images B et D, 8 tics | idem | idem | A et B, 8 tics | A et B, 8 tics | A et B, 10 tics |
| Morsure | 4 à 32, se tourne, son au début de l'attaque | idem | idem | 4 à 32, portée 60 | celle de Doom, 4 à 40 | celle de Doom, 4 à 40 |
| Mort | chute à l'image L (rien n'est lâché), déclencheur à M | idem | idem | `A_NoBlocking`, ACS | `A_NoBlocking` | `A_NoBlocking` |
| Mode rapide | `-fast` seul : états 46-58 ÷ 2 (au moins 1), Demon et Spectre ; réaction 0 | N64 : aucun ; ajout GEC : nightmare = morsure 4 tics, vitesse 17 | `-fast` ou nightmare : états 44-58 (attente comprise) ÷ 2 sauf 1 tic ; réaction 0 en nightmare seulement | pas de mode rapide | course, E, F et douleur rapides, mais pas G | course, morsure et douleur rapides |

### La difficulté cachée « Nightmare! » (relue le 31/12/2026)
Tous les usages de la difficulté (`gameskill`, `140543430`) ont été relus dans l'exécutable : 25 instructions.

- **Elle existe, elle marche, mais aucun menu ne la propose** : la fiche de la difficulté (`14002a0a0`) a quatre lignes, et
  `14014abd0` prend le numéro de la ligne. Il faut lancer Kex avec `-skill 5 -warp 1` (`140139ad0`). Sans `-warp`,
  `-skill` est perdu : l'écran-titre remet la difficulté à 2, puis le menu donne la sienne.
- **Son nom vient de Kex** : la place d'une sauvegarde porte le nom de la ligne du menu ou, au-delà de la quatrième,
  « Nightmare! » (`140150ac0`). `Doom64.kpf` ne l'a pas ; les quatre autres noms y sont en anglais dans les cinq langues.
- **Ce qu'elle change** :
  - `A_Chase` (`14015ada0`) : après une attaque, le monstre ne prend pas de nouvelle direction, et il peut tirer à chaque pas.
    Dans les autres difficultés, il fait d'abord 0 à 7 pas (`14015a640`), et ne tire qu'à la fin de ce compte ;
  - munitions ramassées × 2, comme en « Be Gentle! » (`14015dc30`, `14015de30`) ;
  - objets des cartes : ceux de « Watch Me Die! » (drapeau `0x4`, `140163410`).
- **Ce qu'elle ne change pas** : dégâts reçus (seule la difficulté 0 les divise, `14015ec10`), vitesse des monstres et des missiles
  (`-fast` seul, `14075b218`), temps de réaction. Aucun monstre ne revient à la vie dans Kex, quelle que soit la difficulté.
- **Mot de passe** : deux bits pour la difficulté (`140152a50`), donc 4 devient 0 : « Be Gentle! ».
- **Effet** : règle rejouée à part, un monstre qui voit sa cible attaque 1,2 à 2,5 fois plus (Imp à 400 unités : 46 fois par
  minute au lieu de 21). Mesuré dans UCZDoom, dix cartes, tous les monstres réveillés pendant 30 s : 584 attaques au lieu de 299.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Nom | « Nightmare! » | aucune dans le jeu de la N64 ; « Nightmare! », ajout de la Team GEC | « Hardcore! » | aucune | « Hardcore! » et « Doomslayer! », à lui | « Redemption Denied! », à lui |
| Au menu | non | oui, cinquième ligne, en (102, 160) | si « Features » est débloqué | — | oui | oui |
| Attaques sans pause | oui | oui, et sans le drapeau « vient d'attaquer » | oui | — | par le mode rapide d'UZDoom | — |
| Plus rapides | non | Demon et Spectre 17, morsure 4 tics ; missiles 20, 20, 30, 35 | attente, course et morsure ÷ 2 ; missiles 20, 20, 30, 35 ; réaction 0 | — | « Hardcore! » | — |
| Retour à la vie | non | non | oui, après 12 s | — | non | non |
| Munitions | × 2 | × 2 | × 2 | — | × 1,5 et × 3 | normales |
| Mot de passe | devient « Be Gentle! » | gardée par le bit `0x40` de l'octet 5 | devient « Be Gentle! » | — | — | — |

**UCZDoom** (31/12/2026, demande de l'utilisateur, qui a choisi « comme Kex ») :
- cinquième difficulté de `mapinfo/doom64.txt` : `SpawnFilter = Nightmare` (mêmes objets : `MakeSkill`), `AmmoFactor = 2`. La ligne tombe en
  y 160, sans rien changer au menu. Nom : `D64_SKILL_NIGHTMARE` (`language.txt`), « Nightmare! » dans toutes les langues ;
- `D64_AttacksAtOnce` (`d64_enemy.cpp`) : le mode rapide, ou une difficulté qui a ce filtre, celle d'un mod aussi ; jamais un monstre
  marqué `NEVERFAST`.

**Écarts voulus** (choix de l'utilisateur) : elle est au menu ; le mot de passe la garde (« Étape 6.4b »). `-skill 5 -warp 1` marche comme dans Kex, avec `-fast` aussi.

### Sergent, Nightmare Imp et Spectre (vérifiés à l'étape 3.10a)
- **Sergent** (9, type 8) : santé 30, rayon 32, taille 87, vitesse 8, douleur 170, palette 1
  (`POS1`) ; sons 28 (vue, tirée au hasard avec 27), 22, 41 (mort, avec 40), 49 ; attente A B
  10 tics, course AABBCCDD 3 tics, tir E 10 (`A_FaceTarget`), F 10 (`A_SPosAttack`), E 10 ;
  douleur G 3, G 3 ; mort et éclatement comme le Zombieman. `P_KillMobj` lâche un fusil (type 84,
  marqué « lâché »).
- **`A_SPosAttack`** (`14015b430`) : son 2 (`SFX_034`, facteur 0,557) joué par le Sergent,
  `A_FaceTarget`, puis 3 plombs : angle + (premier tirage − second) × 2^20 (l'inverse du
  Zombieman), dégâts `(P_Random % 5 + 1) × 3` (3 à 15), portée 2048, tir de Kex.
- **Nightmare Imp** (3007, type 10) : l'Imp (mêmes états, sons, griffe et `A_TroopAttack`) avec
  santé 60, vitesse 16, douleur 128, palette 1 (`TRO1`), opacité 180 et `SHADOW` (`0x40000000`) ;
  sa boule (type 30) : vitesse 20, opacité 100, `BAL3` ABC 4 tics puis DEFGHI 2 tics en pleine
  lumière, dégâts 3, sons 91 / 12. `-fast` ne la change pas (seulement les types 29, 31, 32, 33).
- **Spectre** (58, type 5) : le Demon avec un rayon de 50, la palette 1 (`SAR1`) et quatre états
  d'entrée de 1 tic : 65 (vue, avant la course), 66 (morsure), 67 (douleur) avec `A_FadeOut`
  (`14015c7d0`), 68 (mort) avec `A_FadeIn` (`14015c7e0`). Opacité de départ 255 : il est
  **opaque tant qu'il attend**.
- **`A_FadeOut` / `A_FadeIn`** : appel de `140164140(objet, −8, 48, 0)` / `(objet, 8, 255, 0)`,
  sans condition ; elle crée un `kexDoomThinkerMobjFade` (pas, opacité visée, drapeaux à poser à la
  fin). Son tic (`140164040`) : si l'opacité vaut celle visée, fin ; sinon le pas ; en montée,
  arrivée → opacité visée, drapeaux posés, fin ; en descente, arrivée → opacité visée, objet retiré
  si elle vaut 0 (et compte ajusté), fin. Chaque appel crée son fondu : deux fondus de même sens
  s'ajoutent, et un fondu montant lancé pendant un fondu descendant l'annule.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Tir du Sergent | 3 plombs de 3 à 15, sans visée verticale | idem | plombs visés en hauteur | `A_CustomBulletAttack` | — | `A_SPosAttack` de Doom |
| Nightmare Imp | vitesse 16, opacité 180, `SHADOW` | idem | idem | opacité 180, sans `SHADOW` | opacité 180, sans `SHADOW` | opacité 180, sprite à part |
| Sa boule avec `-fast` | 20 (inchangée) | — | 35 | 40 | 35 | 20 × réglage du mod |
| Spectre en attente | opaque | opaque | opaque | opaque | opaque, puis vers 0,19 | opaque, puis vers 0,2 |
| Fondu du Spectre | − 8 jusqu'à 48 à chaque vue, morsure et douleur ; + 8 à la mort ; fondus cumulés | seulement s'il est opaque, avec `SHADOW` ; la mort repart de 48 | comme Kex | `A_FadeTo` de GZDoom | une seule cible de fondu, mise à l'échelle de 35 Hz | ± 0,025 par tic selon l'état (opaque en attente et mort) |

### Cacodemon, Lost Soul et Pain Elemental (vérifiés à l'étape 3.10b)
- **Cacodemon** (3005, type 11) : santé 400, rayon 55, taille 90, vitesse 8, douleur 128, masse
  400, `FLOAT` sans gravité ; sons 33, 21, 46, 51 ; attente `HEAD` ABCD 15 tics ; attaque E F G
  5 tics (`A_FaceTarget`), G 0 tic `A_HeadAttack` (`14015b7f0`) : `A_FaceTarget`, puis morsure
  `(P_Random & 7 + 1) × 8` (8 à 64) à portée de mêlée, sinon la boule à 46. Douleur B 3, B 3, B 6 ;
  mort H I J K L 8 tics, M.
- **Boule du Cacodemon** (type 31) : rayon 6, taille 8, vitesse 20 (25 avec `-fast`), dégâts 5,
  `BAL2` ABC 4 tics ; explosion D 6 tics avec `14015ca20` (opacité divisée par 2 : `sar` d'un
  bit), E 5, F G H 2, en pleine lumière.
- **Lost Soul** (3006, type 14) : santé 60, rayon 28, taille 64, vitesse 8, douleur 256, masse 50,
  dégâts 3, opacité 192, `FLOAT`, compté parmi les monstres ; sons 36 (attaque), 21, 12, 51 ;
  attente ABC 5 tics (pas en pleine lumière), course ABC 3 ; attaque D 6 (`A_FaceTarget`), E 4
  `A_SkullAttack`, puis D E 4 tics en boucle ; douleur F 3, F 3 ; mort G H I J 5 tics (cri, chute,
  déclencheur), K 4 avec `14015c4a0` (opacité divisée par 4), L 3, M N 2, O P 1, en pleine lumière,
  puis retiré. Corps sans gravité (`P_KillMobj` : la gravité est ajoutée sauf pour lui).
- **`A_SkullAttack`** (`14015c3a0`) : drapeau `SKULLFLY`, son d'attaque, `A_FaceTarget`, vitesse 40
  dans la direction, vitesse verticale vers le milieu de la cible en distance approchée / 40 tics
  (au moins 1).
- **Fin de la charge** : `P_XYMovement` (`1401538f0`) met de côté le choc (`140162df0`) dès que le
  mouvement est bloqué, par un objet ou un mur, et garde l'objet touché ; la dernière passe du tic
  fait `(P_Random & 7 + 1) × 3` dégâts à cet objet, enlève `SKULLFLY`, arrête l'âme et la remet à
  son état d'attente. Le test de `P_XYMovement` (`140153430`) ne voit que les objets **solides** :
  la charge traverse les objets à ramasser. Pas de rebond au sol ni au plafond
  (`P_ZMovement` `140153bb0` : vitesse verticale à 0). Touchée pendant la charge (`P_DamageMobj`
  `14015ec10`), l'âme est arrêtée, sans douleur, et garde `SKULLFLY` : comme le tic ne déplace que
  les objets qui ont une vitesse, elle reste suspendue dans ses images D et E.
- **Vol** (`P_ZMovement`, comme `P_FloatChange` de RE) : un objet `FLOAT` qui a une cible monte ou
  descend de 4 si la distance approchée est sous 3 fois l'écart entre sa cible (pieds + sa propre
  demi-hauteur) et lui, **même pendant une charge**.
- **Pain Elemental** (71, type 18) : santé 400, rayon 60, taille 112, vitesse 8, douleur 128, masse
  400, `FLOAT` ; sons 61, 62, 63, 51 ; attente A 5, course A 3 ; attaque B B C 5 tics en pleine
  lumière (`A_FaceTarget`), C 0 `A_PainAttack` (`14015c720` : `A_FaceTarget`, deux âmes à
  ± `0x15550000`) ; douleur D 6, D 6 ; mort E F G H 8 tics (cri, `A_PainDie` `14015c770` : plus
  solide, trois âmes à + 90°, 180°, − 90°, puis le déclencheur), H I J avec `14015c7c0` (opacité
  − 63), I J K L 5 tics, puis retiré.
- **`A_PainShootSkull`** (`14015c4c0`) : aucune âme s'il y a déjà plus de 17 Lost Souls ; départ à
  (rayon du Pain Elemental + 28) × 3 / 2 + 4 = 136 unités devant, 16 au-dessus des pieds ; si elle
  n'a pas de place (`P_TryMove` sur place, `140160e10`) ou si une ligne **à une face** est entre
  eux (`140161a80`), elle reçoit 10 000 de dégâts du Pain Elemental et explose (`140161360`, 128,
  qui n'atteint ni les Lost Souls ni les Pain Elementals quand la source est un Lost Soul) ; sinon
  elle prend la cible du Pain Elemental, passe à son état d'attaque et charge aussitôt. Une ligne à
  deux faces qui bloque (une grille) n'empêche pas l'âme d'apparaître derrière.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Attaque du Cacodemon | morsure 8 à 64, sinon boule à 46 | idem | idem | `A_CustomComboAttack` 8 à 64, 46 | `A_HeadAttack` d'UZDoom | rayon 31 × 56 (cartes de Doom II) |
| Fin de la charge | en fin de tic, retour à l'attente, seuls les objets solides l'arrêtent | idem (`L_SkullBash`) | idem (`P_SkullBash`) | choc immédiat de GZDoom | choc d'UZDoom, nouvelle cible | choc d'UZDoom |
| Âme touchée en charge | arrêtée, reste suspendue | même arrêt aux dégâts | même arrêt aux dégâts | GZDoom (repart) | UZDoom | UZDoom |
| Vol | ± 4, aussi en charge, demi-hauteur du monstre | idem (`P_FloatChange`) | idem | GZDoom (pas en charge) | UZDoom | UZDoom |
| Limite d'âmes | aucune au-delà de 17 | 17 au plus | comme Kex | 17 | `A_DualPainAttack` d'UZDoom | 17 |
| Âme bloquée | tuée, explosion de 128 qui épargne âmes et Pain Elementals | chemin vérifié avant la place | comme Kex | option de GZDoom | — | tuée sans explosion |
| Mort du Pain Elemental | 3 âmes, opacité − 63 trois fois, retiré | idem | idem | − 0x3F | `A_FadeOut` 0,247 | — |

### Hell Knight, Baron, Arachnotron et Mancubus (vérifiés à l'étape 3.11a)
- **Hell Knight** (69, type 13) et **Baron** (3003, type 12) : santé 500 / 1000, rayon 24, taille
  100, vitesse 8, douleur 50, masse 1000 ; le Baron a la palette 1 (`BOS1`), le Hell Knight la 0
  (`BOSS`) ; sons 59 / 34 (vue), 21, 60 / 47 (mort), 51. Attente A B 10 tics, course AABBCCDD 3 ;
  attaque (mêlée et missile) E F 8 tics `A_FaceTarget`, G 8 `A_BruisAttack` (`14015b900`) : sans
  se tourner, à portée de mêlée son 38 et `(P_Random & 7 + 1) × 11` (11 à 88), sinon la boule à 48 ;
  douleur H 2, H 2 ; mort I J K L M 8 tics, N.
- **Boules** (types 32 et 33, `BAL7` et `BAL8`) : rayon 6, taille 8, vitesse 15 (20 avec `-fast`),
  dégâts 8 ; explosion C 3, D E 3 avec `14015ca30` (opacité × 3 / 4), F G H 2, en pleine lumière.
- **Arachnotron** (68, type 15) : santé 500, rayon 64, taille 80, vitesse 12, douleur 128, masse
  600 ; sons 64, 21, 65, 66 et 67 (pas). Vue : A 20 tics sans action, puis la course A B B C C D D
  3 tics dont la première image joue le pas (`A_BabyMetal` `14015c9c0`). Attaque : A 15
  (`14015b5e0` : `A_FaceTarget`, compteur à 5), E 6 `A_BspiAttack` (`14015b610` : `A_FaceTarget`,
  attaques de missile des côtés 1 et 2), E 1 `A_SpidRefire` (`14015b650`), puis E 6 de nouveau.
  `A_SpidRefire` : `A_FaceTarget` ; 10 fois sur 256 rien ; sans cible vivante vue, état de vue et
  compteur à 5 ; sinon le compteur baisse et, à 0, l'état d'attaque et compteur à 5 (5 tirs entre
  deux visées).
- **Plasma** (type 34, `APLS`) : rayon 13, taille 8, vitesse 25, dégâts 3, son de départ 3 (celui du
  fusil à plasma), A B 2 tics ; explosion C à H 3 tics.
- **Mancubus** (67, type 6) : santé 600, rayon 60, taille 108, vitesse 8, douleur 80, masse 1000 ;
  sons 69, 70, 71, 49 et 68 (bras levés). Course A à F, 4 tics chacune deux fois. Attaque : H 20
  (`A_FatRaise` `14015c150` : `A_FaceTarget`, son 68), G 10 `A_FatAttack1`, H 10, G 10
  `A_FatAttack2`, H 10, G 10 `A_FatAttack3`, H 10. Les boules partent 69 au-dessus des pieds, 50 en
  avant à ± 45°, visées ; `A_FatAttack1` : côté droit, puis côté gauche tourné de + 22,5°
  (`0x10000000`) ; `A_FatAttack2` : côté gauche, puis côté droit à − 22,5° ; `A_FatAttack3` : côté
  droit à − 5,625° (`0x04000000`), côté gauche à + 5,625°. Une boule tournée reprend la vitesse de sa
  table (`P_SpawnMissile` l'a doublée pour un tireur nightmare : les tirs tournés repartent à la vitesse
  de la table, vérifié à l'étape 3.12).
- **Boule du Mancubus** (type 35, `MANF`) : rayon 6, taille 8, vitesse 20, dégâts 8 ; explosion D 6,
  E 4, F 3, G 2 avec l'opacité × 3 / 4, H I 2.
- **`P_SpawnMissile`** : la vitesse verticale vers la cible est calculée même pour un missile non
  visé (sauf le type 39).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Griffe du Baron et du Hell Knight | 11 à 88, sans se tourner | idem | 11 à 32 | 11 à 32, portée 60 | celle d'UZDoom | la sienne |
| Sprites | Baron palette 1, Hell Knight palette 0 | idem | idem | sprites séparés précalculés | sprites séparés | sprites séparés |
| Tirs de l'Arachnotron | 2 plasmas parallèles, 20 unités à ± 45°, 5 tirs entre deux visées | idem | compteur d'un tir de plus | `A_CustomMissile` à ± 14 de côté | celui d'UZDoom | ± décalage de côté, visés |
| Mancubus | 6 boules, 50 unités à ± 45°, ± 22,5° puis ± 5,625° | idem | idem | ± 35 de côté | celui d'UZDoom | celui d'UZDoom |

### Flashs d'écran (`140197240`, vérifiés à l'étape 3.7c)
- Couleur ajoutée par le shader de la scène à chaque pixel (`texel × couleur + flash`), puis la
  luminosité d'écran `r_brightness` s'applique aussi au flash. Valeur rangée en `1405415b8`, la
  première qui s'applique :
  - invulnérabilité (compteur > 61 ou bit 8) : gris 128 ;
  - BFG (compteur du joueur `+0x110`, − 6 par tic) : vert = compteur ;
  - dégâts (`+0x108` : + 2 × dégâts après l'armure, au plus 100, − 1 par tic ; plafond 160 dans
    le flash, celui de Doom64EX) ou furie (compteur 90 → 1 ; 1 compte pour 0, au plus 32) : rouge,
    le plus grand des deux ;
  - combinaison (compteur > 61 ou bit 8) : (0, 32, 4) ;
  - ramassages (`+0x10c` : + 4 par objet, − 1 par tic) : n = (compteur + 8) / 8, au plus 100,
    couleur (10n, 10n, n) avec 10n sur 8 bits ;
  - sinon la valeur de `14053ad54` (0xff000000), soit aucune couleur.
- RE (`ST_UpdateFlash`) : même ordre, rouge plafonné à 144, ramassage `(n + 7) / 8` ; Doom64EX :
  valeurs de Kex, et un mode de superposition (`st_flashoverlay`) que Kex n'a pas. DZDoom : flashs
  de GZDoom en mode additif (`blend_type`), idées seulement.
- Le flash est dans le shader de la scène (`doomSceneMain.shader` : `final.rgb += out_flash.rgb`,
  après `× couleur`, avant le brouillard), passé par sommet aux murs, sols, plaques, sprites et à
  l'arme (`140184e10`, `1401854a0`, `140186e40`, `14018fe90`, `140191220`).
- Pendant le flash d'invulnérabilité, la luminosité d'écran n'est pas appliquée (voir
  « Luminosité ») : la vue est la scène + gris 128, délavée mais lisible, et non × 2 (toute
  blanche).

### Dégâts, mort, joueur
- Dégâts (`14015ec10`) : joueur ÷ 2 en difficulté 0 ; armure 1/3 ou 1/2 ; invulnérable = aucun
  dégât ; flash rouge `+ 2 × dégâts` (≤ 100) ; poussée `dégâts × 25 / masse` (tronquée), chute en
  avant sous certaines conditions, aucune poussée venant d'un joueur à la tronçonneuse ; douleur si
  tirage < chance de douleur ; seuil 90 au changement de cible.
- Mort (`14015ea20`) : hauteur ÷ 4, gravité ajoutée (sauf Lost Soul) ; Zombieman → chargeur,
  sergent → fusil (lâchés) ; gibs seulement si santé < −santé de départ.
- Joueur : poussée × 2 au sol seulement, friction `(vitesse >> 8) × 0xD2`, vue 56 (minimum 28),
  balancement plafonné à 16, mort : vue qui descend de 1 par tic jusqu'à 8 et tourne de 5° vers
  l'attaquant, phrase moqueuse `$p_mock_*` toutes les 1800 tics. Pouvoirs : invulnérabilité 900,
  furie 90, invisibilité 1800 (alpha 127), combinaison 1800, amplificateur 3600.
- Hasard : `P_Random` sur la table de Doom (index `140668124`) ; `M_Random` (index `140668134`)
  seulement pour le feu du ciel et les éclairs ; remis à zéro en nouvelle partie, démo et
  chargement, sauvegardés.

### Cyberdemon et Mother Demon (vérifiés à l'étape 3.11b)
- **Cyberdemon** (16, type 16) : santé 4000, rayon 70, taille 170, vitesse 16, douleur 20, masse
  1000 ; sons 35 (vue), 21, 48 (mort), 51. Seul type épargné par l'attaque de zone (`140161360`
  saute le type 16 ; ni le Cyberdemon du titre ni la Mother Demon). Attente F 10 ; course A 4
  `A_Hoof` (`14015c960` : son 54 puis `A_Chase`), A B B C C 4, D 4 `A_Metal` (`14015c990` : son
  55), D 4 ; attaque E* 6 `A_FaceTarget`, puis trois fois F 12 `A_CyberAttack` (`14015b870` : avec
  une cible, `A_FaceTarget` puis l'attaque de missile `14015ab10`, direction 1 : roquette 88
  au-dessus des pieds, 45 unités en avant à + 45°, visée) séparées par E* 12 `A_FaceTarget` ;
  douleur F 10 `A_Pain` ; mort G 30 `14015b8a0`, H 8, I 7, J 6, K 5, L 4 `A_Fall` (`14015ac60`,
  décodée : SOLID retiré), M 4, N 4 (déclencheur, étape 3.15), O.
- **Sons sans origine** (`FUN_140194a50(son, 0, 127, 128)`, pleine puissance partout) : la vue du
  Cyberdemon et de la Mother Demon (`A_Look` `14015ac70`, types 16 et 19), la douleur de la Mother
  Demon (`A_Pain` `14015c890`, type 19), la mort des deux (`1401645c0`).
- **Mort des boss** (`1401645c0`, appelée avec 4 / 12 pour le Cyberdemon, 3 / 32 pour la Mother
  Demon `14015c0a0`) : le son de mort, puis un thinker `kexDoomThinkerMobjExp` (tic `140164480`) :
  délai 0 au départ ; à chaque tic délai − 1 et, sous 1 : délai remis à 4 (ou 3) et, si l'objet
  existe encore, une `MT_EXPLOSION2` (type 91) à `(P_Random − P_Random) × 0x4000` (± 63,75) sur
  chaque axe, à deux fois la taille de l'objet au-dessus de ses pieds, avec le son 52 quand le
  compteur est pair ; le compteur baisse, le thinker s'arrête à 0 (12 ou 32 explosions, la
  première au tic qui suit la mort). La taille d'un mort est déjà divisée par 4 (`P_KillMobj`
  `14015ea20`) : les explosions sont donc autour de la moitié de sa taille vivante, comme RE
  l'écrit (`z + info->height / 2`). Les succès Steam (`ACH_RIP_AND_TEAR`, `ACH_MOTHER`,
  `ACH_WALK_THE_PATH`) sont ignorés.
- **Explosion** (type 91) : `MISL` B à F 2 tics en pleine lumière, opacité 80, sans gravité.
- **Roquette** (type 25, `MISL`) : rayon 11, taille 8, vitesse 30, dégâts 20, sons 9 (départ) et 52
  (explosion) ; A* 2 `A_SpawnSmoke` (`14015c9f0`, décodée : fumée grise type 40 à sa place, vitesse
  verticale 0,5) ; explosion B* 3 `A_Explode` (`14015c8f0`, décodée : attaque de zone de 128 au nom
  de sa cible), B* 3, C* 3, C* 3, D* 2 avec l'opacité × 3 / 4 (`14015ca30`), E* F* 2.
- **Fumées** (types 40 grise et 41 rouge, `PUF2` / `PUF3`) : opacité 120, A à E 2 tics en pleine
  lumière, sans gravité.
- **Cyberdemon du titre** (3014, type 17) : santé 4000, rayon 40, taille 110, vitesse 0, ni douleur
  ni mort (tué, il est retiré). F 1 `A_TargetCamera` (`14015ca50`, décodée : seuil au maximum, cible
  = premier objet de la liste dont le tid vaut le sien + 1, puis état d'attaque ; sinon rien) ;
  attaque E* 18 `A_CyberAttack`, F 18 `A_FaceTarget`, en boucle. MAP33 : tid 99, caméra de tid 100.
- **Mother Demon** (3013, type 19) : santé 5000, rayon 80, taille 150, vitesse 30, douleur 50,
  masse 1000 ; sons 89 (vue), 86 (attaque), 88 (douleur), 87 (mort), 85. Attente A B C D 8 ; course
  A A A B B B C C C D D D 3 tics `A_RectChase` (`14015b980` : cible vivante à moins de 600 unités,
  distance approchée : `A_FaceTarget`, son 86 depuis elle, état de mêlée ; sinon `A_Chase`) ;
  mêlée G* 12 `A_RectGroundFire`, E 12, F* 12 `A_RectMissile`, E 8 ; douleur H 18 `A_Pain` puis
  l'attaque ; mort I 60 `14015c0a0`, J K 8, L 5, M 4, N 3 (déclencheur), O 2, puis retirée (pas de
  `A_Fall` : elle bloque jusque-là). Pas d'état de missile.
- **`A_RectGroundFire`** (`14015be60`) : avec une cible, `A_FaceTarget` ; trois feux (type 38) à sa
  place, à l'angle « son angle + angle du feu vers sa propre cible », qui est elle-même (angle de
  (0, 0) = 0, `1401887e0`) : dans la direction où elle regarde, puis − 45° et + 45°, à leur vitesse
  (20), sans vitesse verticale ; le troisième joue son son 73. Doom64EX : pareil ; RE : vers la
  cible.
- **Feu** (type 38, `FIRE`) : rayon 16, taille 64, vitesse 20, dégâts 5, opacité 180, avec gravité.
  A* B* C* D* 3 tics `A_MoveGroundFire` (`14015c050` : ramené au sol s'il est au-dessus et monte ;
  un feu type 87 sur le sol sous lui, fondu de − 8 jusqu'à 0, `140164140`). `P_ZMovement`
  (`140153bb0`) ne le fait pas exploser au sol (le seul missile) ; plafond : explosion. Impact
  (`140162d00`) : un joueur touché reçoit + 1500 / masse de vitesse verticale (15). Pas d'état de
  mort : il disparaît.
- **`A_RectMissile`** (`14015ba20`) : avec une cible, `A_FaceTarget` ; rien si 9 missiles du type
  39 existent déjà ; sinon quatre, à l'angle − 90° : 68 unités de côté et 68 au-dessus des pieds
  (seuil 5), 50 et 139 (seuil 1), puis les mêmes à + 90° ; vers le côté, à leur vitesse (18), sans
  vitesse verticale, `tracer` = sa cible ; pas de son.
- **Missile guidé** (type 39, `RBAL`) : rayon 11, taille 8, vitesse 18, dégâts 10, son 52 à
  l'impact ; A B 2 `A_RectTracer` (`14015be40`, décodée : seuil < 0 → `A_Tracer`, sinon seuil − 1) ;
  explosion C* 4, D* 3 (opacité / 2, `14015ca20`), E* à H* 2.
- **`A_Tracer`** (`14015b0f0`) : fumée rouge à (x − vx, y − vy, z), vitesse verticale 1, durée
  − (`P_Random` & 3), au moins 1 ; seuil − 1 et rien de plus s'il était sous − 100 ; vers un
  `tracer` vivant : 22,5° (`0x10000000`) vers lui, ou juste sur lui ; vitesse de la table dans
  cette direction ; pente vers les 3 / 4 de sa taille en (distance approchée / vitesse) tics, au
  moins 1 : + 0,25 si la vitesse verticale n'atteint pas la pente, sinon − 0,125.
- **Gravité des objets** : la − 0,75 par tic (`140153bb0`, revérifiée) n'avait pas été posée sur
  les classes Doom 64 à la 3.2 / 3.4 (elles tombaient à − 1) : `Gravity 0.75` sur `Doom64Monster`,
  `Doom64Missile`, `Doom64Decoration` et le sang (type 43, drapeau gravité `0x200`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Roquette du Cyberdemon | 88 au-dessus, 45 unités à + 45°, visée | idem | idem | 88, 31 de côté | 88, 31 de côté | 73 × échelle, 45 de côté |
| Fumée de la roquette | monte de 0,5 | idem | 1 | 1 | sa propre traînée | roquette de Doom |
| Explosions de mort | 12 / 4 tics, 32 / 3 tics ; z + 2 × taille du mort ; son si compteur pair | z + taille / 2 ; son si impair | 13 et 33, tous les 5 et 4 tics | comme EX | comme Kex, son si pair | z + 16 à 96, au rayon |
| Sons des boss | vue, douleur de la Mother et morts sans origine | idem, plus l'attaque de la Mother | comme Kex | GZDoom | ceux d'UZDoom | ceux de GZDoom |
| Feu au sol | 3 feux dans sa direction, vitesse 20, gravité, pas d'explosion au sol, + 15 en hauteur au joueur | vers la cible ; hauteur mise à 15 | comme Kex | ± 45°, `FLOORHUGGER`, dégâts « ThrustZ » | rebondit, monte les marches | — |
| Missiles des bras | 4, vitesse 18, pas au-delà de 9 | vitesse 9 | comme Kex | `RevenantTracer`, ± 67 / 49 de côté | ± 67 / 49 de côté | — |
| Guidage | 22,5° tous les 2 tics, + 0,25 / − 0,125 | idem | ± 0,25 | `A_CustomTracer` | angle selon la vitesse | — |
| Mother : attaque | à moins de 600 (distance approchée) | idem, son sans origine | idem | portée de mêlée 600 | 600 (distance exacte) | — |
| Cyberdemon du titre | vise le tid + 1, une roquette toutes les 36 tics | idem | idem | idem | attend 35 tics | — |

### Bots (vérifiés à l'étape 3.11c)
- **Table** (`1403e9540`, types 1 à 3, identiques à RE et EX) : 3008 / 3009 / 3010, santé 100,
  rayon 32, taille 87, vitesse 16 (3010 : 0), masse 100, douleur 255 / 256, réaction 0, sons de
  douleur 20 et de mort 39 (ceux du joueur), pas de son de vue, drapeaux `SOLID`, `SHOOTABLE`,
  gravité, `DROPOFF`, `COUNTKILL`, `NOTDMATCH` (`0x2400606`) ; palettes 1, 2 et 0 (`PLA1`, `PLA2`,
  `PLAY`).
- **États** 25-43 (sprite `PLAY`) : E 10 `A_Look` ; A B C D 4 `A_Chase` ; douleur G 4, G 4
  `A_Pain` ; tir E 4, F* 4 trois fois, chacun avec l'attaque : `A_PosAttack` (`14015b3a0`) pour 3008
  et 3010, `A_PlayAttack` (`14015b510`) pour 3009. Mort de 3008 et 3010 : N à V (déchiquetés, 5 tics,
  `A_XScream` = son 23, `A_Fall`) ; 3009 : H à M (10 tics, `A_Scream` = son 39), déchiqueté sous
  − 100 de santé.
- **`P_LookForPlayers`** (`14015a910`) : sans cible vivante vue, un objet de type 1 à 3 parcourt
  tous les objets (pas ceux en cours de retrait) et prend le plus proche (distance approchée,
  le premier trouvé en cas d'égalité) qui compte comme ennemi (`COUNTKILL`), vivant, de type
  supérieur à 3 (ni bot ni joueur), même s'il ne le voit pas ; puis « non », comme les monstres.
  Il se réveille à la passe de vue suivante s'il le voit. Un bot ne vise jamais le joueur, sauf s'il
  le blesse.
- **`A_PlayAttack`** (`14015b510`) : avec une cible, son 1 (pistolet), `A_FaceTarget`, pente donnée
  par `P_AimLineAttack` (`140179540`, parcours `140179370`, identiques à RE : fenêtre ± 0,75 depuis
  z + taille / 2 + 12, réduite par les ouvertures, arrêtée par une ligne à une face ou une ouverture
  fermée, milieu de la partie visible du premier objet tirable, 0 sinon) à la portée 2048 ; angle
  ± (deux tirages, premier − second) << 20, dégâts (tirage % 5 + 1) × 3 = 3 à 15. `P_LineAttack`
  (`1401799d0`) : pente donnée → fenêtre de ± 1 (1 / 65 536) ; son 4ᵉ paramètre n'est pas lu (le
  tir part toujours de z + taille / 2 + 12).
- **`P_DamageMobj`** (`14015ec10`, comme RE et EX) : un joueur ne blesse pas un autre joueur (les
  bots ne sont pas des joueurs). Riposte seulement sans le drapeau `0x80000000` (option de carte
  `0x200`), seuil à 0, avec une source tirable qui n'est pas lui : cible = source, seuil 90, état
  « See » s'il était à son état d'apparition. **Avec l'option 0x200, aucun changement de cible,
  même vers le joueur** (UZDoom : le joueur reste permis) ; touché par sa propre cible, le seuil
  n'est remis à 90 que s'il était à 0 (UZDoom : à chaque coup).
- **`P_KillMobj`** (`14015ea20`) : un bot tué compte comme ennemi tué (pour le joueur 0 s'il ne
  l'a pas tué lui-même) ; il ne lâche rien.
- **Données** : 20 bots, tous dans MAP33 (carte du titre) : 12 × 3008, 8 × 3009, tid 99, 16 avec
  l'option `0x200` ; aucun 3010 dans `DOOM64.WAD` (DOOM64RR en place 5). MAP33 compte 28 ennemis :
  les 20 bots, 5 Mancubus, 2 Arachnotrons et le Cyberdemon du titre.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Cible | l'ennemi vivant le plus proche (ni bot ni joueur), même caché | idem | idem | `A_LookEx` « cible tuable » | drapeau `MARINEBOT`, ses propres règles | pas de bots |
| Compte des tués | oui | idem | idem | oui | non (`-COUNTKILL`) | — |
| Tir des bots 1 et 3 | 6 × `A_PosAttack`, 3-24, sans visée verticale | idem | idem | `A_CustomBulletAttack` | `A_PosAttack` d'UZDoom | — |
| Tir du bot 2 | 6 × `A_PlayAttack`, visé, 3-15 | idem | idem | `A_CustomBulletAttack` | son `A_PlayAttack` | — |
| Douleur, réaction | 4 + 4 tics, réaction 0 | idem | idem | 3 + 3 tics, réaction 8 | comme Kex | — |
| 3010 | bot immobile (vitesse 0), palette 0 | idem | idem | idem | autre objet (cible d'entraînement) | — |
| Option 0x200 | jamais de riposte, même au joueur | idem | idem | règle de GZDoom (joueur permis) | règle d'UZDoom | — |

### Déclencheurs au toucher et à la mort (vérifiés à l'étape 3.15)
- **Options de carte** (`P_SpawnMapThing` `140163410`) : `0x40` → drapeau d'objet `0x40000`
  (toucher), `0x80` → `0x2000` (mort). Les objets retenus par `0x20` gardent leurs options jusqu'au
  special 224 (phase 4).
- **Mort** (`A_OnDeathTrigger` `14015b2d0`, comme RE) : rien sans le drapeau `0x2000`. Kex parcourt
  tous les objets (sauf ceux en cours de retrait) ; s'il en reste un **de même tid avec une santé
  positive**, rien : joueurs, objets à ramasser et décorations comptent aussi (santé de la table,
  1000 pour la plupart). Sinon, la première ligne dont le tag est le tid (tag 0 compris) est passée à
  `P_UseSpecialLine` (`14017a910`) avec l'objet mort comme activateur. Aucune ligne de ce tag :
  rien. Ligne sans effet : l'activateur et le tid vont dans la file des macros (`14015a450`, 4
  places, lue quand une macro se termine).
- **Images** : la table de Kex est celle de RE. États 63 (Demon et Spectre, `SARG M`), 96 (`FATT
  N`), 116 / 125 (`POSS K` / `T`), 145 / 154 (sergent), 177 / 185 (Imp et Nightmare Imp, `TROO O` /
  `W`), 210 (`HEAD L`), 231 / 252 (`BOSS M`), 269 (`SKUL J`), 296 (`BSPI K`), 321 (`CYBR N`), 368
  (`RECT N`) ; le Pain Elemental à la fin de `A_PainDie` (`14015c770`), le tonneau à la fin de
  `14015c900`. Les bots (types 1 à 3) meurent avec les images du joueur (10 à 24) : **aucun
  déclencheur**.
- **Toucher** (ramassage `14015de30`) : seulement après un ramassage réussi (un objet refusé ne
  déclenche rien). Si l'objet a `0x40000` ou est le déclencheur (type 23, `MT_FAKEITEM`, n° 89), et
  si son tid n'est pas 0 : `P_ActivateLineByTag(tid, joueur)`, et la file des macros si elle rend
  faux. Puis compteurs, retrait, flash et son ; le déclencheur 89 s'arrête avant : jamais retiré, ni
  message, ni son, ni flash. Il rejoue donc sa ligne à chaque contact, y compris quand un sol qui
  bouge revérifie la position du joueur.
- **`P_ActivateLineByTag`** (`14017a8c0`) : `P_UseSpecialLine` sur la première ligne de ce tag ;
  **vrai** si aucune ligne n'a ce tag (RE : faux, donc mise en file).
- **`P_UseSpecialLine`** (`14017a910`), pour une ligne trouvée par son tag :
  - son activation (traverser, utiliser, tirer) n'est pas regardée ;
  - règles de l'activateur : pour un joueur, les clés ; pour un autre objet, missile refusé, puis,
    sans `THINGTRIGGER` (`0x1000`), ni ligne secrète, ni verrou, et seulement utiliser + 1,
    traverser + 4 / 10 / 39 / 125, tirer + 2 ;
  - si le special a agi : interrupteur basculé si la ligne est « utiliser » ou « tirer », special
    effacé sauf s'il est répétable ;
  - rend vrai seulement si le special a agi (RE : vrai pour tout special connu, même sans effet).
- **Données** (40 cartes) : 649 objets avec le déclencheur à la mort (dont 280 retenus par `0x20`) ;
  206 au toucher (dont 73 objets 89 et 33 retenus) ; 76 objets 89 (3 sans `0x40`, déclenchés
  quand même). Les lignes visées sont surtout des macros (phase 4) et le special 224 (phase 4). Cas
  sans macro testables dès la 3.15 :
  - MAP01 : les 10 tonneaux (tid 8) font descendre la plateforme de la ligne 1163 ;
  - MAP04 : les spectres ouvrent la porte de la ligne 896 ;
  - MAP16 et MAP37 : des sols descendent ;
  - MAP23 : la mort des arachnotrons vise la ligne 413, sans `THINGTRIGGER` et dont le special
    n'est pas permis aux monstres, donc refusée ;
  - MAP24 et MAP25 : la mort des Cyberdemons lance une sortie (secrète vers MAP28, normale vers
    MAP26) ;
  - MAP08 et MAP20 : objets 89.
  Tid 0 : 2 objets au toucher (rien) et 4 à la mort (le joueur vivant les bloque). 8 objets visent
  un tid sans ligne.
- **UCZDoom** (étape 3.15) :
  - drapeaux `D64TRIGTOUCH` / `D64TRIGDEATH`, posés par les options `0x40` / `0x80` ;
  - action `A_D64OnDeathTrigger` ;
  - `D64TouchTrigger`, appelé par `Inventory.Touch` (le tid est lu avant le ramassage : UZDoom
    retire le tid d'un objet gardé) et par `Doom64TriggerItem` (devenu `SPECIAL`) ;
  - `D64_UseSpecialLine` / `D64_ActivateLineByTag`, aussi utilisés par les interrupteurs d'artefact.

  File des macros : faite à l'étape 4.1 (avant, un message en mode `developer`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Qui empêche le déclencheur de mort | tout objet du tid encore en santé, joueurs compris | idem | objets tirables seulement, hors joueurs | `ThingCount(0, tid)` (ACS) | tirables vivants, hors joueurs (`CountLiving`) | — |
| `A_Fall` en plus | non | non | oui | non | — | — |
| Images de mort | 16 états de la table, `A_PainDie`, tonneau | idem | idem | mêmes images (ACS) | les siennes | — |
| Bots | aucun déclencheur | idem | idem | — | — | — |
| Toucher avec le tid 0 | rien | ligne de tag 0 | rien | special de l'objet | special de l'objet | — |
| Objet 89 | jamais retiré, sa ligne à chaque contact | idem | idem | special `TouchTrigger` (ACS) | idem | — |
| Aucune ligne de ce tag | rien | file des macros | rien | — | — | — |
| Ligne sans effet | file des macros (4 places) | idem, mais « sans effet » = special inconnu | file des tags | `P_QueueSpecial` (ACS) | idem | — |
| Réseau | — | — | armes et clés à déclencheur recréées | — | — | — |

### Hasard (vérifié à l'étape 3.16)
- **Table** (`1403e2fa0`) : les 256 octets de `rndtable` de Doom, identiques octet par octet à ceux
  de RE (`d_main.c`).
- **Deux index** : `P_Random` (`140668124`) pour la simulation, `M_Random` (`140668134`) pour le
  ciel (feu `14018b5f0`, éclairs `14018b9e0`, revérifiés en phase 5). Un tirage avance l'index de 1 (sur 256),
  puis lit la table. `P_Random` n'est pas une fonction : son code est recopié à chaque tirage, et
  une différence `a − b` avance l'index de 2.
- **Remise à 0** des deux index :
  - **à chaque carte** (`P_SetupLevel` `140178df0`), comme RE ;
  - en nouvelle partie (`140140c00`, menus `14014ec70` / `14014f8c0`, `-warp` `140139ad0`) ;
  - à la lecture d'une démo (`140140e00`) et au démarrage (`14017eb30`).
  Une sauvegarde les garde (`140171f30`, relus par `1401741a0`).
- **Tirages de `P_Random`**, relevés dans le code machine (toutes les instructions qui lisent ou
  écrivent l'index, y compris `A_Scream`, absente de l'export) :
  - IA :
    - `P_TryWalk` `14015a640` (`movecount` = r & 7) ;
    - `P_NewChaseDir` `14015a690` (r > 200, puis r & 1) ;
    - `A_Look` `14015ac70` : sons de vue 27 à 29 → 27 + (r & 1), 30 et 31 → 30 + (r & 1) ;
    - `A_Chase` `14015ada0` (tir, puis son d'activité si r < 3) ;
    - `A_FaceTarget` `14015b070` (2, cible `SHADOW`) ;
    - `A_Tracer` `14015b0f0` (fumée, r & 3) ;
    - `A_SpidRefire` `14015b650`.
  - Attaques des monstres :
    - `A_PosAttack` `14015b3a0` (angle `(r2 − r1) << 20`, puis dégâts) ;
    - `A_SPosAttack` `14015b430`, `A_PlayAttack` `14015b510` ;
    - `A_TroopMelee` `14015b6e0`, `A_SargAttack` `14015b780`, `A_HeadAttack` `14015b7f0`,
      `A_BruisAttack` `14015b900` ;
    - `A_Scream` `14015c800` : sons de mort 40 à 42 → 40 + (r & 1), 43 et 44 → 43 + (r & 1) ;
    - `P_SpawnMissile` `1401639d0` (2, cible `SHADOW`) ;
    - explosions des boss `140164480` (6).
  - Impacts :
    - `P_SpawnPuff` `140163800` (3) ;
    - `P_SpawnBlood` `1401638b0` (7 par goutte, 3 gouttes) ;
    - impact d'un missile `140162d00` : ((r & 7) + 1) × dégâts ;
    - charge d'une âme `140162df0` ;
    - `P_ExplodeMissile` `140162bb0` (r & 1) ;
    - `P_TryMove` `140160e10` : un missile ou une âme qui touche un objet pendant ce déplacement.
  - Dégâts, mort, apparition :
    - `P_DamageMobj` `14015ec10` (chute en avant r & 1, douleur) ;
    - `P_KillMobj` `14015ea20` (r & 1) ;
    - `P_SpawnMapThing` `140163410` (durée d'état).
  - Joueur :
    - armes : `A_Punch` `140166ba0`, `A_Saw` `140166cb0`, `P_GunShot` `140167200`,
      `A_FireShotgun` `140167350`, `A_FireShotgun2` `1401674b0`, `A_FireCGun` `140167680`,
      `A_BFGSpray` `140167820`, `A_FireLaser` `140168b00` ;
    - joueur mort : `P_DeathThink` `140180510` (phrase).
  - Specials, lumières, secteurs (phase 4) :
    - lumières `14015f150`, `14015f230`, `14015f5d0`, `14015fa00` ;
    - `P_AddSectorSpecial` `14017dfb0` ;
    - special 240 (ligne au hasard, dans `14017a910`) ;
    - apparition par le special 224 `1401555f0` ;
    - séisme `140162330` ;
    - plateforme perpétuelle `140165890` ;
    - secteurs à dégâts `14017dd30` (r < 5).
- **UCZDoom** :
  - `d64_random.cpp` : table, `D64_Random` (`P_Random`), `D64_MRandom` (`M_Random`), remise à 0
    dans `P_SetupLevel` ; les index vont dans la sauvegarde (après la carte) ;
  - fonctions ZScript `D64Random` / `D64MRandom` ; commande `d64_random` ;
  - étape 3.16a : tous les tirages de notre code natif Doom 64 ; dégâts d'impact des missiles
    (`P_DoMissileDamage`) ; explosions des boss ; choix des sons de vue et de mort en paire
    (`D64_PickSound`, `A_D64Scream` devenue native). UZDoom tire ces sons `$random` avec le
    `rand()` du C.
  - étape 3.16b :
    - armes du joueur (ZScript, `D64Random`) ;
    - `P_DamageMobj` : chute en avant (`D64ApplyKickback`), puis un tirage de douleur à chaque coup
      qu'une chose `D64PHYSICS` survit (`ReactToDamage`, même si elle ne peut pas avoir mal), pas
      pour un joueur invulnérable ;
    - `P_KillMobj` : un tirage à chaque mort, joueur compris ;
    - `P_SpawnMapThing` : sur une carte Doom 64, la durée est tirée **après** le retrait des objets
      coincés, pour chaque objet de la carte ;
    - `P_DeathThink` : la phrase est tirée pour tout joueur mort ;
    - `P_TryMove` du missile du joueur au départ (dégâts directs, voir `P_SpawnPlayerMissile`).
  - Les tirages des specials, des lumières et du ciel viendront avec leurs phases (4 et 5).
  - Les générateurs d'UZDoom (`FRandom`) ne touchent pas ces index : le reste du moteur peut tirer
    à sa façon sans décaler la suite de Kex. La suite reste quand même liée à l'ordre de pensée des
    objets (étape optionnelle des démos).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Générateur | table de Doom, un index | idem | celui de Boom (une graine par usage, `rngseed`) | ceux de GZDoom (`FRandom`) | ceux d'UZDoom ; la table seulement pour son ciel de feu | ceux d'UZDoom |
| Remise à 0 | chaque carte, nouvelle partie, démo | chaque carte (et `P_Start`), nouvelle partie | `M_ClearRandom` : graines refaites à chaque carte | graine de partie | idem | idem |
| Sauvegarde | les deux index | — (pas de sauvegarde) | graines | états des générateurs | idem | idem |
| Ciel | second index (`M_Random`) | second index, table lue directement pour le feu | `P_Random(pr_misc)` | — | table | — |
| Sons en paire | `P_Random & 1` | idem | `P_Random(pr_see / pr_scream) & 1` | `$random` de SNDINFO | idem | idem |

### Numéros des sons des acteurs (son n = lump `SFX_<n + 32>`)
1 pistolet · 2 fusil · 3 plasma · 4 BFG · 5-8 tronçonneuse (montée, ralenti, dans le vide,
touche) · 9 roquette · 10 apparition · 11 explosion BFG · 12 impact · 20 douleur du joueur ·
21 / 22 douleur des monstres · 23 gibs · 24 objet · 25 atterrissage · 27-29 Zombieman (vue) ·
30-31 Imp (vue) · 32 Demon · 33 Cacodemon · 34 Baron · 35 Cyberdemon · 36 Lost Soul ·
37 morsure · 38 griffe · 39 mort du joueur · 40-42 morts des Zombiemen · 43-44 morts des Imps ·
45-48 morts (Demon, Cacodemon, Baron, Cyberdemon) · 49-51 sons d'activité · 52 explosion ·
53 coup de poing · 54 sabot · 55 métal · 56-58 super fusil · 59-60 Hell Knight · 61-63 Pain
Elemental · 64-67 Arachnotron · 68-71 Mancubus · 73 traceur · 74 fléchette · 78 bonus ·
79 laser · 80 bourdonnement du plasma (boucle) · 84 fléchette contre un mur · 85-89 Mother Demon ·
90 arme ramassée · 91 boule de feu · 92 « oof ». Numéros 72, 75 et 83 déduits de l'ordre des
lumps, sans usage trouvé. Sons sans origine (pleine puissance) : vue du Cyberdemon et de la
Mother Demon, douleur de la Mother Demon.

### Questions restées ouvertes
- Placement et échelle des armes à l'écran : la fonction de dessin n'a pas été trouvée (à régler
  par captures comparées).
- Réglage qui fixe la visée automatique (`14054342c`) : aucun, elle vaut toujours 1 (étape D.5) ;
  `Default.cfg` de `Doom64.kpf` lie pourtant le clic droit à « jump », alors qu'aucun code de saut n'a été trouvé (clés MAPINFO
  `allowjump` / `allowfreelook` lues mais sans usage).
- ~~Avance et fondu exacts du laser~~ : confirmés dans Kex le 02/01/2027 (`140168a70`), 64 unités par tic et fondu de 24.

## Specials, macros et lumières (analyse de la phase 4, 11/12/2026)

Fonctions de Kex lues : aiguillage `14017a910` (`P_UseSpecialLine`), file des macros `14015a450`,
fin de macro `140160cb0` (aussi le special 248), remise à zéro `140160be0`, exécution dans le tic
`14017f4c0`, sauvegarde `14016f460`, ligne 999 `14017eb30`, `P_AddSectorSpecial` `14017dfb0`,
`P_PlayerInSpecialSector` `14017dd30`, copies `1401625a0` / `140162740`, fondu de couleur
`140160700`. Comparé à RE (`p_spec.c`, `p_macros.c`, `p_misc.c`, `p_lights.c`), Doom64EX
(`p_macros.cc`), DZDoom (macros converties en scripts ACS, fonctions ACS 500-506), DOOM 64 CE
(`acs/ungec.acs`, lu en mémoire) et Unseen Evil (cartes de Doom II : aucun special Doom 64). Le détail
de chaque fonction sera revérifié à l'étape qui l'utilise.

### Macros
- **Données en mémoire** (chargement dans `P_SetupLevel` `140178df0`, lump de moins de 8 octets :
  aucune macro) : chaque macro devient une suite d'enregistrements de 16 octets
  `{lot, tag, special, numéro}`. Ses `count + 1` enregistrements sont lus ; le lot du dernier est
  forcé à 0 (terminateur), son tag et son special sont gardés. Une macro est utilisable si son
  **premier lot est > 0** : 250 / 251 en changent le signe, 0 = macro épuisée.
- **Lancement** (special 256 + n d'une ligne) :
  - une macro tourne déjà : rien, la ligne n'a pas agi (un déclencheur passe alors dans la file) ;
  - premier lot ≤ 0 : rien ; s'il vaut 0, le special de la ligne est effacé ;
  - sinon : la macro n devient la macro active, l'activateur est gardé, la ligne est copiée dans une
    ligne temporaire, et le numéro n est mis à part (comme le correctif `[GEC]` de RE) ;
  - le lancement compte comme réussi : l'interrupteur bascule (ligne « utiliser » ou « tirer »), et
    le special est **effacé tout de suite** s'il n'est pas répétable. RE ne l'efface qu'à la fin ;
    l'effet est le même, puisqu'une seule macro tourne à la fois.
- **Exécution** (`14017f4c0`, après les thinkers et `P_UpdateSpecials` `14017d950`), si une macro
  tourne et n'attend rien :
  - activateur absent : l'objet du joueur 0 ;
  - les enregistrements sont joués dans l'ordre : tag et special copiés dans la ligne temporaire,
    puis `P_UseSpecialLine(activateur, ligne temporaire)` ;
  - au changement de lot : lot suivant 0, fin de la macro ; sinon, si le **dernier special du lot a
    créé un thinker** (la fin de la liste des thinkers a changé ; les objets sont dans une autre
    liste et ne comptent pas), la macro attend que ce thinker soit retiré (chaque thinker efface ce
    pointeur en partant) ; sinon le lot suivant est joué **dans le même tic**. Identique à RE.
  - Ligne temporaire : son mot special est celui de l'enregistrement. Aucun enregistrement des
    40 cartes ni de DOOM64RR n'a de bits d'activation [données] : pas d'interrupteur. Son special
    est effacé après un succès, sans effet.
- **Fin** (`140160cb0`, aussi le special 248) :
  - la macro s'arrête ;
  - si la ligne de départ n'est pas répétable : macro épuisée (premier lot à 0), special de la
    ligne à 0 ;
  - puis **une** entrée de la file : `P_ActivateLineByTag(tag, activateur)`.

  Le 248 ne réussit que si une macro tournait. Identique à RE.

  Un 248 **joué par la macro elle-même** l'arrête aussi. Le code machine de `14017f4c0` relit
  ensuite le pointeur de la macro (`mov rcx, [140668308]`) puis l'enregistrement suivant
  (`mov eax, [rcx]`) : avec un pointeur nul, Kex lit l'adresse 0 et devrait planter. Un seul cas
  dans les données : MAP07, macro 24 (ligne 1121), dont le premier enregistrement est un 248.
  UCZDoom arrête simplement la macro.
- **File** (`14015a450`) : 4 places en anneau (index & 3), `{activateur, tag}`, remplie par les
  déclencheurs au toucher et à la mort dont la ligne n'a rien fait (3.15) ; une entrée est vidée à
  chaque fin de macro (`140160cb0`). Pas de test de place, et la file est dite vide quand l'index
  d'écriture vaut celui de lecture : après 5 déclenchements, il n'en reste qu'un ; après exactement
  4, 8, 12 ou 16, la file paraît vide et **tous sont perdus**. Taille 4 et masque 3 lus dans
  l'exécutable (`140540eb8`, `140540ec0`). Identique à RE.
  **Écart voulu d'UCZDoom** (choix de l'utilisateur, 31/12/2026) : une file dont les 4 places sont
  prises compte comme pleine, pas comme vide. Tous les autres cas sont ceux de Kex. Sans cela, dans
  MAP28, 4, 8, 12 ou 16 monstres écrasés ensemble par le dernier portail empêchaient la Mother Demon
  de venir (trois de nos essais, avec 8 signaux) ; d'après ce code, Kex se bloquerait aussi.
- **203** : thinker d'attente de `tag` tics (`140162170`).
- **204** : `macrointeger = tag` (valeur globale, gardée d'une macro à l'autre et sauvegardée).
- **246** (reprise), si une macro tourne :
  - compteur à 0 : recherche, depuis le début de la macro, du premier enregistrement dont le lot vaut
    `macrointeger` ; s'il existe et que `tag` ≠ 0 : compteur = `tag` (négatif = sans fin), reprise à
    cet enregistrement ;
  - compteur ≠ 0 : compteur positif décrémenté ; s'il arrive à 0, la macro continue après le 246 ;
    sinon elle repart de l'enregistrement de reprise ;
  - ne réussit jamais. Identique à RE.
- **250 / 251** : macro `(tag & 0x1ff) − (tag & 0x100)` activée / désactivée par le signe de son
  premier lot ; réussissent toujours. Identique à RE.
- **Ligne 999** (`14017eb30`, au début de la carte avec le fondu d'entrée, pas au chargement d'une
  sauvegarde) : la première ligne de tag 999 passe à `P_UseSpecialLine` avec l'objet du joueur 0.
  Dans les données : seulement des macros (MAP20, MAP33).
- **Sauvegarde** (`14016f460`) : `macrointeger`, compteur du 246, enregistrement courant, numéro de
  la macro, enregistrement de reprise, activateur, ligne de départ, ligne temporaire, thinker
  attendu. **Remise à zéro** (`140160be0`) : macro, file et compteur à chaque carte.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Moteur | natif | natif | natif | scripts ACS par carte (conversion GEC) | scripts ACS repris de DZDoom | aucun (cartes de Doom II) |
| Lots sans thinker | lot suivant dans le même tic | idem | un lot par tic (décalage d'un tic, relevé par Kaiser) | `Delay` ACS | idem DZDoom | — |
| Activateur | celui du lancement, joueur 0 s'il manque | celui du lancement | joueur 0 si le déclencheur est un objet à ramasser | activateur ACS | idem | — |
| File | 4 places, vidée en fin de macro, `{activateur, tag}` ; 4 d'affilée : tous perdus | idem | 16 tids, joués quand aucune macro ne tourne, par le joueur 0 | 16 tags en ACS, sans activateur | idem DZDoom | — |
| Special de la ligne de départ | effacé au lancement | effacé à la fin | effacé à la fin | — | — | — |
| 246 | compteur `tag`, reprise au lot `macrointeger` | idem | autre compteur | ACS | ACS | — |
| 248 | fin + une entrée de la file | idem | retire le thinker attendu | ACS | ACS | — |
| 250 / 251 | change le signe du premier lot | idem | `!id` (perd le numéro) | ACS | ACS | — |
| Ligne 999 | début de carte, pas au chargement | début de carte | aussi au chargement d'une sauvegarde | script `ENTER` | script `ENTER` | — |

**UCZDoom** (étape 4.1) :
- `LoadDoom64Macros` (chargeur) lit le lump comme Kex, dans `FLevelLocals::Doom64MacroRecords` et
  `Doom64MacroStarts` ;
- `DDoom64Macros` (`d64_macros.cpp`) est le moteur de la carte. C'est un thinker, sauvegardé avec
  elle comme le thinker ACS d'UZDoom, mais il ne fait rien dans la boucle des thinkers :
  `D64_RunMacros` le lance après les thinkers et les actions de fin de tic (`p_tick.cpp`) ;
- « le dernier special a créé un thinker » : chaque thinker Doom 64 qui existe aussi dans la liste
  de Kex (portes, sols, plafonds, plateformes, délai de sortie, attente du 203, et plus tard les
  lumières…) appelle `D64_NoteThinker` à sa création. Les objets ne comptent pas, comme dans Kex ;
- l'activateur est un pointeur d'UZDoom : un objet retiré du jeu devient nul, et c'est alors le
  joueur 0, comme dans Kex quand l'activateur manque. Kex garde l'objet en mémoire grâce à un
  compteur de références ;
- ligne 999 : `G_DoLoadLevel`, une fois les joueurs placés, ni au chargement d'une sauvegarde ni au
  retour dans un niveau (`D64_StartMap`) ;
- `macrointeger` : variable globale, sauvegardée avec les macros de la carte ;
- commandes : `d64_macro [n]` (état, file, enregistrements de la macro n), `d64_debugmacros 1`
  (chaque enregistrement joué, avec son tic).

### Specials de ligne de la phase 4
- **17** (strobe, `14015f5d0` avec 30) : secteurs du tag sans thinker de lumière. Inutilisé dans les
  données (IWAD et DOOM64RR).
- **93** : retire le drapeau « pas d'entre-tuerie » (bit 31) des objets dont le tid vaut le tag.
  **94** : réveille les objets du tid qui ont un état de vue (cible = activateur, seuil à 0, état de
  vue posé directement, sans action ; 19 types dans la table `1403e9540`, joueur et bots compris,
  sans le Cyberdemon du titre) ; Kex ignore en plus les **cadavres** (drapeau `0x100000`) et un
  activateur en cours de retrait (RE ne teste ni l'un ni l'autre).
- **200 / 201** (caméra qui suit ou fixe, `1401540f0`), **243** (caméra mobile, thinker
  `MoveCamera`, segments de 164 tics vers les objets tid, tid + 1…), **225** (séisme, thinker
  `Quake`, son 83 sans origine, `tag` tics, tirages dans `140162330`).
- **202** (fléchettes, type 37) et **231** (traceur, type 36) depuis les lanceurs (n° 2050) du tid
  (`1401646c0`).
- **205-209** : une couleur du secteur = entrée `macrointeger` (`1401628f0`). Inutilisés dans les
  données.
- **Sols et plafonds par valeur** (`14015d040` sols, `140154e50` plafonds, `macrointeger`) :
  - 210 / 212 : relatifs, vitesses 2 / 3 ; 226 / 228 : 8 / 12 ; 227 / 229 : instantanés ;
  - 244 / 245 : hauteur absolue, instantanés ; 247 / 252 : hauteur absolue, vitesses 3 / 2 ;
  - « instantané » : 8 192 (plafonds) et 12 288 (sols) unités par tic dans Kex, 4 096 dans RE ;
    même effet aux dimensions des cartes.
- **214 / 241** : ascenseur / ouverture en deux (`14015da70`). **232** : écrase une fois (vitesse
  8). **236-239** : plateformes par valeur (`140165890`, types 7 à 10).
- **Copies** depuis la **première** ligne ou le premier secteur de tag `macrointeger`, vers ceux de
  tag `tag` :
  - lignes (`1401625a0`) : 218 drapeaux (TWOSIDED de la destination gardé), 219 textures, 230
    special. **Kex copie aussi les textures du côté arrière** quand la destination a deux faces ou
    un côté arrière ; RE ne copie que le côté avant ;
  - secteurs (`140162740`) : 220 drapeaux, 221 special (puis `P_AddSectorSpecial` : un nouveau
    thinker de lumière), 222 les cinq couleurs, 223 sols et plafonds.
- **224** (objets retenus par l'option `0x20`, de tid = tag) :
  - `P_SpawnMapThing`, puis son 10 ;
  - Spectre (type 5) : alpha 48 et drapeau `0x40000000` ;
  - autres objets : alpha 0, puis fondu de + 8 par tic jusqu'à l'alpha de la table (`140164140`) ;
  - drapeaux « tirable » et « à ramasser » retirés pendant le fondu ; RE retire « tirable »
    seulement, ou les trois (avec « solide ») pour un objet non tirable : à revérifier à l'étape.
- **233** : `reactiontime` de l'activateur = tag. Le blocage finit avec la carte (voir « Le joueur d'une
  carte à l'autre »).
- **242** : fondu de sortie (− 8 par tic jusqu'à 0, `140164140`) des objets du tid, sauf les
  destinations de téléport (type 21) ; un objet avec le déclencheur à la mort (`0x2000`) perd tous
  ses drapeaux.
- **249** : téléport silencieux vers la destination (type 21) du tid : angle, z au sol, vitesse 0,
  sans brouillard.
- **234 / 235** (fondus de couleur, thinker `LightMorph` `140160700`) :
  - 235 : les cinq couleurs des secteurs de tag `tag` vont vers celles du premier secteur de tag
    `macrointeger` ;
  - 234 : couleurs de la table LIGHTS par tags. Kex change la **première** entrée de tag `tag` vers
    chaque entrée de tag `macrointeger` ; RE change **chaque** entrée de tag `tag` vers la première
    de tag `macrointeger`. À revérifier à l'étape des lumières : 3 usages, dans une seule carte.
- **240** : une ligne au hasard (un tirage `P_Random % n`) parmi celles de tag `tag` dont le
  special diffère de celui de la ligne, lancée avec l'activateur ; réussit.
- **253** : menu « Features » débloqué (sauf pendant une démo). **254** : fondu du logo de MAP33
  (phases 5 et 6) ; ne réussit pas.
- **211, 213, 215-217** : absents de l'aiguillage (message « Unknown Special »).

### Sols, plafonds et plateformes par valeur (vérifiés à l'étape 4.2)

Code machine relu (script Ghidra `DumpKexAsm.java`, hors dépôt) là où la décompilation mélange les
cas : `EV_DoFloor` `14015d040` (table de saut `14015d418`), `EV_DoCeiling` `140154e50`, thinker des
plafonds `140154c40`, des sols `14015cf90` (`T_MovePlane` `14015cad0`), `EV_DoPlat` `140165890`,
thinker des plateformes `1401656c0`, séparation `14015da70` et son thinker `14015d960`.
`macrointeger` = valeur du 204.

- **Sols** (type 11 : 212 à 3, 228 à 12, 229 à 12 288 unités par tic ; type 12 : 247 à 3, 244 à
  12 288) :
  - type 11 : destination = sol + `macrointeger` ; monte si `macrointeger` > 0, sinon descend ;
  - type 12 : destination = `macrointeger` ; monte si `macrointeger` dépasse la partie entière du
    sol (arrondie vers 0), sinon descend ;
  - jamais d'écrasement ; à vitesse ≥ 12 288 (`0x30000000`), aucun son de mouvement.
- **Plafonds** (type 6 : 210 à 2, 226 à 8, 227 à 8 192 ; type 8 : 252 à 2, 245 à 8 192 ;
  type 7 : 232 à 8) :
  - type 6 : `macrointeger` ≥ 0 : monte au plafond + `macrointeger` ; sinon descend au plafond +
    `macrointeger` ;
  - type 8 : monte à `macrointeger` si le plafond est en dessous ou à cette hauteur, sinon descend ;
  - types 6 et 8 : retirés à destination, sans écrasement ;
  - type 7 (« écrase une fois ») : descend en écrasant jusqu'au sol + 8, remonte au plafond de
    départ, puis s'arrête ; pas de ralentissement sur un obstacle (réservé aux types 2 et 3) ;
  - à vitesse > `0x1fffffff` (8 192), aucun son, comme le 141 ;
  - seuls les types 3, 4 et 5 (25, 6, 141) relancent les écraseurs arrêtés par le 57.
- **Plateformes** (types 7 à 10 : 236 et 238 à 8, 237 et 239 à 16 unités par tic, attente
  90 tics, son de départ) :
  - 236 / 237 : point bas = sol − `macrointeger`, **jamais au-dessus du sol** ; descend, attend,
    remonte au sol, puis s'arrête ;
  - 238 / 239 : point haut = sol + `macrointeger`, **jamais sous le sol** ; monte, attend, redescend,
    puis s'arrête.
- **Séparation** (214 « ascenseur », 241 « ouverture ») :
  - plafond → plafond + `macrointeger` ; sol → sol + `macrointeger` (214) ou sol − `macrointeger`
    (241) ;
  - le plafond monte si `macrointeger` ≥ 0 ; pour le 214 le sol suit le plafond, pour le 241 il va
    dans l'autre sens ;
  - 2 unités par tic pour chaque plan, sans aucun son ; si un objet gêne, les deux plans reviennent
    là où ils étaient (rien n'est écrasé) ; le thinker finit quand les deux sont arrivés.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| « Instantané » (227, 229, 244, 245) | plafonds 8 192, sols 12 288 unités par tic | 4 096 | vitesse × 2 048 (227, 245 : 4 096 ; 229, 244 : 6 144) | specials de ZDoom (ACS) | specials de ZDoom (`Floor_MoveByValue`…) dans ses scripts ACS | — (cartes de Doom II) |
| Mouvement muet | plafonds ≥ 8 192, sols ≥ 12 288 | drapeau `instant` (≥ 4 096) | ≥ vitesse × 1 024 | — | — | — |
| Sens du 244 / 247 | partie entière du sol | hauteur exacte | hauteur exacte | — | — | — |
| Bornes des 236-239 | point bas ≤ sol, point haut ≥ sol | aucune | comme Kex | — | — | — |
| Vitesse du 239 | 16 | 16 | 8 (même vitesse que le 238) | — | — | — |
| 214 / 241 | 2 par tic, muets, retour des deux plans si gêné | idem | idem | — | — | — |
| 232 | 8 par tic, jusqu'au sol + 8, puis remonte et s'arrête | idem | idem | — | — | — |

**Usage** [données] : uniquement dans des macros. IWAD : 244 (270), 212 (242), 245 (220),
247 (170), 228 (120), 210 (66), 226 (49), 241 (41), 214 (32, MAP04), 252 (24), 239 (19), 238 (18),
229 (17), 237 (12), 236 (10), 227 (5), 232 (2).

**UCZDoom** (étape 4.2) : nouveaux types de `DDoom64Floor` (`floorCustom`,
`floorCustomToHeight`), `DDoom64Ceiling` (`ceilCustom`, `ceilCrushAndRaiseOnce`,
`ceilCustomToHeight`), `DDoom64Plat` (`platCustomDownUp`…), nouveau thinker `DDoom64Split` ; seuils
de son de Kex (`D64_FLOORSILENT`, `D64_CEILSILENT`) à la place de l'ancien seuil commun de 4 096 ;
commande de test `d64_special <numéro> <tag> [macrointeger] [ligne]`.

### Objets (vérifiés à l'étape 4.3)

Fonctions de Kex lues : aiguillage `14017a910` (cas 93, 94, 224, 233, 242, 249), `P_SpawnMapThing`
`140163410`, fondu `P_FadeMobj` `140164140` et son thinker `MobjFade` `140164040`, fléchettes
`1401646c0`, `P_SpawnMissile` `1401639d0`, télé-fragmentation `14017e7c0`, table des objets (types
22, 36, 37). Drapeaux d'objet de Doom 64 : `MF_TRIGDEATH` `0x2000`, `MF_TELEPORT` `0x8000`,
`MF_CORPSE` `0x100000`, **`MF_COUNTKILL` `0x400000`, `MF_COUNTITEM` `0x800000`** (pas les valeurs de
Doom), `MF_SHADOW` `0x40000000`, `MF_NOINFIGHTING` `0x80000000`.

- **Objets retenus** (`P_SpawnMapThing`) : la difficulté et le mode de jeu sont vérifiés d'abord ;
  un objet avec l'option `0x20` va alors dans une liste (14 octets), **sans l'option**, au lieu
  d'apparaître. La liste n'est jamais vidée : un 224 répété les refait apparaître.
- **224** : chaque objet de la liste dont le tid vaut le tag passe par `P_SpawnMapThing` (objet
  coincé retiré, durée tirée), puis :
  - son 10 depuis l'objet ;
  - Spectre (type 5) : opacité 48 et `MF_SHADOW` (qui ne change pas le rendu de Kex) ;
  - autre objet : opacité 0, `MF_SHOOTABLE` et `MF_SPECIAL` retirés et mis de côté (`MF_SOLID`
    reste), fondu de + 8 par tic jusqu'à l'opacité de la table, qui rend les drapeaux mis de côté ;
  - réussit si au moins un objet apparaît.
- **Fondu** (`MobjFade`) : rien à faire si l'opacité est déjà atteinte ; sinon le pas, puis la
  valeur finale ; fondu vers 0 : l'objet est retiré, et le **total des objets à ramasser** perd un
  si l'objet comptait (`MF_COUNTITEM` ; rien pour les monstres). C'est un thinker : une macro
  l'attend.
- **242** : chaque objet du tid sauf les destinations de téléport (type 21) : `MF_SPECIAL` retiré ;
  avec `MF_TRIGDEATH`, **tous** ses drapeaux à 0 ; `MF_SHOOTABLE` retiré ; fondu de − 8 par tic
  jusqu'à 0, puis retrait. `MF_SOLID` reste (sauf drapeaux à 0).
- **93** : `MF_NOINFIGHTING` retiré des objets du tid.
- **94** : rien si l'activateur est en cours de retrait ; chaque objet du tid avec un état de vue
  et sans `MF_CORPSE` prend l'activateur pour cible, seuil 0, et passe à son état de vue (durée,
  sprite, image), **sans son action**.
- **202 / 231** (`1401646c0`) : depuis chaque lanceur (type 22) du tid ;
  - 202 : fléchette (type 37) sans cible, dans l'angle du lanceur, depuis ses pieds ;
  - 231 : traceur (type 36) visé sur l'activateur, depuis 2 × la hauteur du lanceur (16 → 32), puis
    avancé d'un déplacement, avec l'activateur pour cible de guidage ;
  - le lanceur est le propriétaire du missile ; réussit s'il y a un lanceur.
- **`P_SpawnMissile`** : la place au départ n'est vérifiée (`140164fe0`, sans avancer) **que si le
  missile a une cible** ; DOOM64-RE la vérifie toujours. Les fléchettes partent donc des niches des
  murs. Les traceurs de MAP02 (lanceurs à 14,1 unités d'un mur en diagonale, boîte de 11) y
  touchent le mur : ils explosent au départ, dans Kex comme dans UCZDoom.
- **233** : `reactiontime` de l'activateur = tag ; finit avec la carte.
- **249** : première destination (type 21) du tid ; pour un joueur, télé-fragmentation à
  l'arrivée (10 000 de dégâts à chaque objet tirable à moins de rayon du joueur + 4 + son rayon,
  qui perd `MF_SOLID` et `MF_SHOOTABLE`) ; puis `P_TryMove` avec `MF_TELEPORT`, z au sol, angle de
  la destination, vitesse 0 ; ni brouillard ni gel.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| 224 : drapeaux pendant le fondu | tirable et ramassable retirés, solide gardé | tirable seulement, ou les trois si non tirable | rien ; objet solide sans place retiré ; temps de réaction 18 | specials de ZDoom en ACS | idem DZDoom | — (cartes de Doom II) |
| Retrait en fin de fondu | total des objets − 1 si compté | rien | rien | — | — | — |
| 242 : objets visés | tous sauf les destinations de téléport | tous | comme Kex | — | — | — |
| 242 : drapeaux | ramassable et tirable retirés ; `TRIGDEATH` → tous à 0 | les trois retirés | comme Kex | — | — | — |
| 94 | ni cadavre, ni activateur en cours de retrait | réveille aussi les cadavres | ressuscite les cadavres, monstres comptés seulement | — | — | — |
| Fléchette sans cible : place au départ | non vérifiée | vérifiée | vérifiée | — | — | — |
| 249 | télé-fragmentation, `P_TryMove`, z au sol | comme Kex, mais z de la destination | télé-fragmentation, `P_TeleportMove`, z de la destination | — | — | — |

**Usage** [données] : 1 487 objets retenus dans 38 cartes (surtout Lost Souls, Imps, Nightmare
Imps, Hell Knights) ; 224 dans 365 enregistrements de macros et sur 72 lignes ; 242 (120 + 4),
202 (50 + 14), 231 (16 + 13), 233 (10), 249 (4), 94 (2), 93 (0).

**UCZDoom** (étape 4.3) : `FLevelLocals::Doom64HeldThings` (chargeur), `d64_things.cpp`
(`D64_SpawnHeldThings`, `D64_FadeOutThings`, `D64_AllowInfighting`, `D64_AlertThings`,
`D64_FreezeActivator`, `D64_SilentTeleport`, `D64_StartFade`), `D64_SpawnTrapMissile`
(`d64_enemy.cpp`), `Doom64MobjFade` étendu (drapeaux rendus, total des objets), `Doom64Dart`,
`Doom64TracerMissile` ; un objet opaque prend le style translucide pendant son fondu et retrouve
son style normal à 255.

### Lumières (vérifiées à l'étape 4.4)

Fonctions de Kex lues : `P_AddSectorSpecial` `14017dfb0`, thinkers `LightFlash` `14015f230`,
`FireFlicker` `14015f150`, `Strobe` `14015f5d0` / `14015f6b0` / `14015f570`, `Glow` `14015faf0` /
`14015fa00`, chaîne `14015ff60` / `14015fde0`, `Combine` `140160240` / `1401600f0` (table de saut
relue dans le code machine), fondu de couleur `140160700` / `140160650`, table LIGHTS dans
`P_SetupLevel` et luminosité `140160a00` ; ordre de `P_SetupLevel` : objets, puis `P_SpawnSpecials`
`14017e3c0`.

- **Lumière d'un secteur** : entier court en `+0xc` du secteur, 0 au chargement. Chaque thinker
  garde le special de son secteur ; s'il change, la lumière revient à 0 et le thinker part.
- **1** : premier changement après `(P_Random & 63) + 1` tics ; à 32 : 0 pendant `(r & 7) + 1`
  tics, sinon 32 pendant `(r & 32) + 1` tics (1 ou 33). Kex garde le special 1 (RE l'efface).
- **17** : tous les 3 tics, `P_Random & 31`.
- **Strobes** : 2 / 3 / 204 / 206 : 16 pendant 3 tics, 0 pendant 15 / 30 / 7 / 90, premier
  changement après `(P_Random & 7) + 1` tics ; 202 / 208 : 127 pendant 1 tic, 0 pendant 3 / 6,
  sans tirage. Le special de ligne 17 crée le même strobe que le 3 dans les secteurs du tag qu'aucun
  mécanisme n'occupe.
- **8 / 9 / 11** : 2 tous les 2 tics, de 0 à 32 (8) ou 48 (9, 11), bornées ; pour 11, nouveau haut
  `(r & 31) + 17` en bas et nouveau bas `r & 15` en haut. Doom64EX ne borne pas en haut (dépasse de
  2). La lumière est un entier court : en descendant vers un bas de 0, elle passe un instant à − 2,
  puis revient à 0 et la variation remonte (`14015fa00`, relu à l'étape 4.5a).
- **205** : + 2 par tic jusqu'à 48, puis − 2 jusqu'à 0. Au chargement, la « tête » est le secteur
  avant de la première de ses lignes qui a son tag (sinon celui de sa dernière ligne) : le secteur
  attend qu'elle soit allumée. À 8 en montant, chaque secteur arrière de ses lignes, sans special et
  de tag + 1, reçoit le 205 et s'allume. Sans tête, à 0, le secteur perd son special.
- **SYNCSPECIALS** (drapeau 8) : pas de thinker propre ; le premier thinker du même genre dans la
  liste (scintillement : 1 ; strobe : 2, 3, 202, **203**, 204, **205**, 206, 208 ; variation : 8, 9,
  11 ; feu : 17) est suivi, et sa lumière est copiée à chaque tic. RE laisse 203 et 205 de côté.
- **Hasard** : les tirages des lumières suivent ceux des objets au chargement (MAP01 : 60 + 7,
  MAP02 : 44 + 11, MAP05 : 102 + 15).
- **Table LIGHTS** (12 octets par entrée) : `[6..8]` couleur de base (gris pour 0-255), `[0..2]`
  couleur réglée par la luminosité (`140160a00`), `[3..5]` couleur affichée, `[10]` tag.
- **Fondu de couleur** (`140160700`) : l'entrée a prend tout de suite la base de b ; sa couleur
  affichée va de sa couleur réglée vers celle de b, de 4 / 256 par tic (64 tics), puis le thinker
  finit au 65ᵉ tic (une macro l'attend) : la couleur affichée devient alors la couleur réglée.
  - **Plusieurs secteurs partagent la même entrée**, et le 235 lance un thinker par secteur et par
    couleur. Tous partent de la couleur réglée, inchangée jusqu'à la fin : ils font donc le même
    fondu. MAP33 : 42 secteurs, 210 thinkers, 5 entrées changées. Mesuré dans une vidéo de Kex de
    l'utilisateur (29/12/2026) : 64 tics, en ligne droite, à 1 % près de la règle.
  - **234** : la première entrée de tag `tag` prend la couleur de chaque entrée de tag
    `macrointeger` (RE : chaque entrée de tag `tag` prend celle de la première de tag
    `macrointeger`) ; une seule carte (MAP30), une lumière par tag : même résultat.
  - **235** : pour chaque secteur de tag `tag`, ses cinq entrées prennent celles du premier secteur
    de tag `macrointeger`, **gris compris** (code machine : 5 appels sans test ; RE : seulement
    ≥ 256) ; dans les cartes, un gris ne prend jamais qu'un gris identique (84 cas sur 815).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Fin d'un thinker de lumière | lumière remise à 0 | lumière laissée | lumière remise à 0 | thinkers de GZDoom | thinkers ZScript | — (cartes de Doom II) |
| Special 1 | gardé | effacé à la création | — | — | — | — |
| Variation (8, 9, 11) | bornée en haut | bornée | dépasse de 2 | — | — | — |
| SYNCSPECIALS : strobes | 2, 3, 202-206, 208 | sans 203 ni 205 | — | — | — | — |
| 234 | la première de tag `tag` | chaque entrée de tag `tag` | — | ACS | ACS | — |
| 235 | cinq entrées, gris compris | couleurs ≥ 256 | comme Kex | `SectorCopy`, une couleur par secteur | par secteur | — |
| 235 : départ du fondu | couleur réglée | couleur affichée | comme Kex | celle du secteur | celle du secteur | — |
| Hasard | table de Kex | table de RE | générateur de Boom | GZDoom | UZDoom | — |

**Usage** [données] : specials de secteur 1 (136), 2 (19), 3 (6), 8 (10), 9 (80), 11 (116),
17 (229), 202 (17), 204 (5), 205 (9), 206 (8), 208 (25) ; SYNCSPECIALS sur 166 secteurs ; 235 dans 96
enregistrements de macros (16 cartes), 234 dans 3 (MAP30) ; le special de ligne 17 n'est pas utilisé.

**UCZDoom** (étape 4.4) : `d64_lights.cpp` (lumière gardée en gris dans les couleurs additives des
secteurs, que le rendu d'UZDoom ajoute déjà au texel ; thinkers `DDoom64LightFlash`,
`DDoom64FireFlicker`, `DDoom64Strobe`, `DDoom64Glow`, `DDoom64SequenceLight`, `DDoom64CombineLight`,
`DDoom64LightMorph`) ; special Doom 64 des secteurs dans `Doom64SectorSpecials` ; tags des lumières
dans `Doom64LightTags` ; couleurs de la table gardées comme Kex, base, réglée et affichée (`Doom64LightsSet`, `Doom64LightsShown`, 29/12/2026), données aux secteurs une fois par tic si elles changent ; données Doom 64
des cartes sauvegardées (`D64_SerializeLevel`).

### Copies de secteur et couleurs par valeur (vérifiées à l'étape 4.5a)

Fonctions de Kex lues : aiguillage `14017a910` (cas `0xcd`-`0xd1` et `0xdc`-`0xdf`), copies de
secteur `140162740`, couleurs `1401628f0`, `P_AddSectorSpecial` `14017dfb0`.

- **Source et destinations** (`140162740`) :
  - la source est le **premier** secteur (plus petit numéro) dont le tag vaut `macrointeger` ;
    sans source, rien n'est fait et le special échoue ;
  - les destinations sont tous les secteurs dont le tag vaut celui de la ligne, dans l'ordre des
    numéros ;
  - le special réussit seulement s'il y a au moins une destination.
- **220** : drapeaux du secteur (`+0x1c`) ; **222** : les cinq couleurs (`+0x12` à `+0x1a`), d'un
  coup, sans fondu ; **223** : sol (`+8`) et plafond (`+0xa`).
- **221** : special (`+0xe`), puis `P_AddSectorSpecial` **à chaque fois**, même si la destination
  avait déjà ce special : un second thinker démarre alors. Un ancien thinker d'un autre special
  remet la lumière à 0 et part à son tic suivant (règle de la 4.4).
- **205-209** (`1401628f0`) : la couleur k (sol, plafond, objets, haut des murs, bas des murs) des
  secteurs du tag prend l'entrée `macrointeger` de la table ; réussit si le tag a un secteur.
  Inutilisés dans les cartes.
- **Usage** [données] :

  | Special | IWAD | DOOM64RR |
  |---|---|---|
  | 220 | 119 | 200 |
  | 221 | 88 | 207 |
  | 222 | 186 | 504 |
  | 223 | 238 | 362 |

  Le 220 change surtout le sol liquide, SYNCSPECIALS, les dégâts, la réverbération et le secteur
  caché (et, dans DOOM64RR, le défilement des sols). Le 221 ajoute ou retire surtout les lumières
  208, 17 et 11.
- **Exemple** (MAP01, armure bleue) : l'objet 99 (tid 49, au toucher) lance la ligne 1139, donc la
  macro d'index 4 : `204` (43) puis `222` sur le tag 47. Les secteurs 98 et 99 (la salle bleue et
  sa porte secrète) prennent aussitôt les couleurs du secteur 149 (le couloir brun).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Source, destinations | 1er secteur de tag `macrointeger` ; secteurs du tag de la ligne | idem | idem | ACS `SectorCopy` (même règle) | `SectorCopy` en ZScript (même règle) | — (cartes de Doom II) |
| Réussite | au moins une destination | idem | idem | — | — | — |
| 222 | numéros des 5 entrées de la table | idem | idem | couleurs déjà calculées | couleurs déjà calculées | — |
| 221 | special puis thinker, toujours | seulement si le special change | toujours | thinkers de GZDoom | sautée si le secteur a déjà une lumière | — |
| 220 | drapeaux | idem | idem | drapeaux de GZDoom | drapeaux d'UZDoom, et un secret de plus au total | — |
| 223 | sol et plafond | idem | idem | textures d'UZDoom | textures d'UZDoom | — |
| 205-209 | couleur k = `macrointeger` | arguments inversés (`macrointeger` choisit la couleur) | comme Kex | — | — | — |

**UCZDoom** (étape 4.5a) : `d64_copies.cpp` (`D64_ModifySector`, `D64_ModifySectorColor`) :
- 222 et 205-209 changent les numéros de `Doom64SectorLights`, puis demandent le recalcul des
  couleurs à la fin du tic (`Doom64ColorsDirty`), comme les fondus de la 4.4 ;
- 221 passe par `D64_SetSectorSpecial` et `D64_AddSectorSpecial` (4.4) ;
- 220 copie `Doom64SectorFlags`, que la poussée des sols et SYNCSPECIALS relisent déjà ;
- 223 copie les textures d'UZDoom du sol et du plafond (ciel compris). Le ciel de chaque lettre
  (F_SKYA à F_SKYK) reviendra en phase 5 ;
- le défilement des sols changé par le 220 vient avec la 4.5b.

### Copies de ligne et défilements (vérifiés à l'étape 4.5b)

Fonctions de Kex lues : aiguillage `14017a910` (cas `0xda`, `0xdb`, `0xe6`), copies de ligne
`1401625a0`, `P_UpdateSpecials` `14017d950` (défilements, retour des boutons).

- **Source et destinations** (`1401625a0`) : la source est la **première** ligne dont le tag vaut
  `macrointeger` ; les destinations sont toutes les lignes du tag du special, dans l'ordre des
  numéros. Le special réussit dès que la source existe, même sans destination.
- **218** : drapeaux de la source ; la destination garde son propre `TWOSIDED` (`4`). Les drapeaux
  de Kex disent aussi quelles lignes la carte automatique a vues (`0x100`) : la destination prend
  l'état de la source.
- **219** : les trois textures du côté avant de la source (`+8`, `+0xa`, `+0xc` du côté) ; celles
  du côté arrière si la destination a `TWOSIDED` ou un côté arrière. Kex lit alors le côté arrière
  de la source sans vérifier qu'il existe : aucune carte n'en a besoin.
- **230** : mot special de la source (numéro, activation, clés, répétition) ; la destination garde
  son tag.
- Textures : Kex garde les numéros de la liste des textures dans les côtés et décide au dessin.
  Le milieu d'une ligne à deux faces sans DRAWMASKED garde donc son numéro : les plaques
  d'interrupteur le dessinent, et un 218 qui ajoute DRAWMASKED le montre.
- **Défilements** (`14017d950`) :
  - murs : liste des lignes à drapeau de défilement faite au début de la carte (`14017e3c0`),
    drapeaux relus à chaque tic. Une ligne de la liste change de sens ou s'arrête avec le 218 ; une
    ligne hors de la liste ne défile jamais ;
  - sols et plafonds : **tous** les secteurs, drapeaux relus à chaque tic (`0xc00`). Un secteur a
    une seule paire de décalages, avancée tant que le sol ou le plafond défile, et dessinée sur le
    sol (ou le plafond) seulement tant qu'il a son drapeau.
- **Retour des boutons** : la texture du bouton reprend `numéro ^ 1`.
- **Usage** [données] :

  | Special | IWAD | DOOM64RR |
  |---|---|---|
  | 218 | 212 | 421 |
  | 219 | 96 | 619 |
  | 230 | 305 | 475 |

  Le 218 change surtout DONTDRAW (`0x80`, 646 fois), les plaques (`0x2000` / `0x10000`, 269 fois),
  SECRET et BLOCKMONSTERS, BLOCKING, les mélanges de couleur et les miroirs ; dans DOOM64RR aussi
  les défilements.
- **Exemples** : MAP01, interrupteur 1169 (macro 0) : 219 et 218 enlèvent la grille 1062 (plus de
  DRAWMASKED ni de BLOCKING) ; MAP08, ligne 1265 (macro 9) : des plaques apparaissent sur les
  lignes 1222-1224 ; MAP02, ligne 1786 (macro 9) : les lignes 1780, 1411, 1288 reçoivent le special
  de la ligne 1779 (macro 21).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Source, réussite | 1re ligne de tag `macrointeger` ; réussit si elle existe | idem | idem | ACS `LineCopy` | `LineCopy` en ZScript | — (cartes de Doom II) |
| 218 | drapeaux, `TWOSIDED` gardé | idem | idem | drapeaux de GZDoom, répétition gardée | drapeaux d'UZDoom et des côtés | — |
| 219 | avant, et arrière si deux faces | avant seulement | comme Kex, puis retire les drapeaux d'interrupteur sans texture | comme EX | comme Kex | — |
| 230 | mot special | idem | idem | special d'UZDoom | special d'UZDoom | — |
| Murs défilants | liste du début, drapeaux relus | liste du début, drapeaux relus | idem | scrollers de GZDoom | scrollers d'UZDoom | — |
| Sols défilants | tous les secteurs, à chaque tic | liste du début | — | scrollers de GZDoom | scrollers d'UZDoom | — |

**UCZDoom** (étape 4.5b) :
- numéros des textures des côtés gardés (`Doom64SideTextures`), textures d'UZDoom refaites par
  `D64_ApplySideTextures` (au chargement, après 218 et 219, au basculement des interrupteurs) ;
- drapeaux d'UZDoom refaits par `D64_TranslateLineFlags`, puis l'activation par
  `D64_SetLineSpecial` ; couleurs recalculées à la fin du tic ;
- un `DScroller` pour chaque mur de la liste, même à vitesse nulle, dont le 218 change la vitesse ;
  le 220 crée, change ou arrête ceux des sols et plafonds. Chaque plan a son propre décalage : un
  plan qui s'arrête revient à 0, et un plan qui démarre pendant que l'autre défile prend son
  décalage. Seul écart : un décalage laissé en place sans aucun drapeau puis repris plus tard
  repart de 0 (aucune carte ne le fait) ;
- plaques d'interrupteur dessinées et basculées depuis les numéros : les 15 plaques de l'IWAD qui
  prennent le milieu caché d'une ligne à deux faces (ex. MAP02 ligne 286) étaient invisibles et ne
  basculaient pas depuis la 2.5b.

### Séisme, ligne au hasard, menu et logo (vérifiés à l'étape 4.6a)

Fonctions de Kex lues : aiguillage `14017a910` (cas `0xe1`, `0xf0`, `0xfd`, `0xfe`), thinker
`Quake` `140162330` (code machine relu), vue `140188d70`, arme `140191220`, ciel (fondu du fond).

- **225** (séisme) : thinker de `tag` tics, puis le son 83 (`SFX_115`, sans origine, en boucle par
  sa table) sauf avec `-nosound` ; le special réussit toujours. À chaque tic :
  - le compte baisse ; à 0, les décalages reviennent à 0, le son s'arrête et le thinker part :
    `tag − 1` secousses ;
  - sinon, deux tirages `P_Random` : angle `((r & 1) << 24) − 0x80` (BAM), puis hauteur
    `((r & 1) << 18) − 2` (16.16). La vue tourne donc d'environ 1,4° ou pas, et monte d'environ 4
    unités ou pas ;
  - la vue (joueur ou caméra) ajoute l'angle et la hauteur (`140188d70`) ; l'arme d'un joueur au sol
    bouge de `angle >> 24` (0 ou − 1) et `hauteur >> 16` (3 ou − 1) dans son cadre 320 × 240 ; la
    carte automatique est secouée aussi ;
  - une macro attend la fin du séisme comme celle des autres thinkers.
- **240** : parmi les lignes du tag dont le numéro de special diffère de celui de la ligne (240),
  une ligne tirée au hasard (`P_Random % n`) est utilisée par l'activateur, avec son special, son
  interrupteur et sa répétition. Le special réussit s'il y a une telle ligne, quoi qu'elle fasse.
  Pas de limite à 16 lignes et pas de test de macro en cours (RE a les deux).
- **253** : variable `g_unlockfeatures` = 1, sauf pendant une démo ; réussit.
- **254** : le fond du ciel de MAP33 (logo) apparaît en fondu, + 8 par tic jusqu'à 255, pour les
  ciels qui ont l'option de fondu du fond ; le special échoue.
- **Usage** [données] : 225 (50 fois, 18 cartes), 240 (4 lignes : MAP02, MAP08, MAP15), 253
  (MAP32), 254 (MAP33).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Secousse de la vue (225) | angle `((r & 1) << 24) − 0x80`, hauteur `((r & 1) << 18) − 2` | `− 128 << 16` et `− 2 << 16` : ± 0,7°, ± 2 unités | comme Kex | séisme de GZDoom | `QuakeEx` d'UZDoom | — (cartes de Doom II) |
| Ordre des tirages | angle, puis hauteur | hauteur, puis angle | comme Kex | — | — | — |
| Son | 83 en boucle, arrêté à la fin | arrêté au départ et à la fin | joué au départ, arrêté à la fin | `world/quake` | `world/quake` | — |
| Arme | secouée si le joueur est au sol | idem | — | — | — | — |
| 240 | toutes les lignes du tag, macro en cours permise | 16 lignes, rien si une macro tourne | liste de lignes | ACS | ACS | — |
| 253 / 254 | `g_unlockfeatures` ; fondu du fond du ciel, échoue | idem (254 réussit) | idem | — | — | — |

**UCZDoom** (étape 4.6a) :
- `d64_view.cpp` : thinker `DDoom64Quake`, rangé avec les lumières (`STAT_LIGHT`) pour tourner avant
  les objets comme dans la liste de Kex ; décalages ajoutés à la vue (`R_SetupFrame`) et à l'arme
  (`hw_weapon.cpp`), multipliés par le réglage d'accessibilité `r_quakeintensity` d'UZDoom (1 par
  défaut) ; `d64_debugquake 1` affiche chaque tic ;
- 240 et 253 (`d64_unlockfeatures`) dans `d64_specials.cpp` ; le menu « Features » viendra en
  phase 6, et le fondu du fond du ciel du 254 avec les ciels (phase 5) ;
- non faits ici : la secousse de la carte automatique (phase 6).

### Caméras (vérifiées à l'étape 4.6b)

Fonctions de Kex lues : `1401540f0` (200 / 201), thinkers `AimCamera` `140153eb0` et
`MoveCamera` `140154630`, aiguillage `14017a910` (cas `0xf3`, 243), vue `140188d70`, arme
`140191220`, flashs `140197240`, `P_SpawnPlayer` `1401631e0`.

- **Caméra d'un joueur** (`cameratarget`, joueur `+ 0x238`) : l'objet d'où vient la vue ; vue à la
  hauteur de l'objet (`z`) avec son angle et son inclinaison. Tant que ce n'est pas le joueur :
  pas d'arme (`140191220`), pas de flash d'écran (drapeau `0x10` du joueur, `140197240`) ; les
  sons s'entendent depuis la caméra (RE).
- **200 / 201** (`1401540f0`) : rien si la caméra actuelle a déjà le tid `tag` ; sinon le premier
  objet du tid `tag` devient la caméra, la vue y saute sans interpolation. Si c'est le joueur, la
  vue lui revient. Sinon, avec 200, la caméra se tourne vers le joueur et un thinker `AimCamera` la
  tourne ensuite d'au plus 5° par tic (`ANG5`) tant qu'elle reste la vue. Réussit si l'objet
  existe. Le joueur prend à chaque carte le tid de son départ (`P_SpawnPlayer`) : les cartes rendent
  la vue au joueur par un 200 sur ce tid.
- **243** (thinker `MoveCamera`) : avec un joueur activateur seulement ; le premier objet du tid
  `tag` devient la vue, après avoir pris l'angle et la position (pas la hauteur) de l'ancienne
  vue. À chaque tic, la vue :
  - se tourne vers la place d'origine de cet objet, 1° par tic au plus (`ANG1`) ;
  - à partir de 48 unités, s'incline vers elle, 1° par tic au plus ;
  - vole en 164 tics vers la caméra (objet de type 0) du tid `tag + 1`, puis `tag + 2`… par pas
    de 1 / 164 (virgule fixe) ;
  - sans caméra suivante, le thinker finit et la vue reste là.
  Le special réussit toujours. Une macro attend la fin des deux thinkers.
- **Place d'une caméra qui vole** (relu le 31/12/2026) : le thinker écrit x, y et z dans l'objet, rien
  d'autre. Le sol et le plafond qui bornent sa hauteur (`140153bb0`) restent donc ceux de sa place de
  départ : elle traverse un sol plus haut sans être posée dessus. Elle reste aussi dans la case de sa
  place de départ : un joueur traversé par un objet qui vole ne le ramasse pas.
- **Hauteur de la vue** (`140188d70`) : le `z` de l'objet, quel qu'il soit, sans borne de sol ni de
  plafond. Pour un joueur, celle de ses yeux.
- **Usage** [données] : 201 puis 200 sur le joueur (MAP01, MAP07, MAP08), 243 (MAP32 : armure bleue
  ; MAP33 : écran titre, caméras 100 à 111).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Caméra | par joueur | une seule, globale | par joueur | caméra de GZDoom (ACS) | `ChangeCamera` (ACS) | — (cartes de Doom II) |
| 200 | tourne de 5° par tic au plus | test toujours vrai : face au joueur aussitôt | comme Kex | — | — | — |
| 243 | réussit ; thinker fini sans caméra suivante | échoue ; thinker sans fin | réussit | — | script ZScript | — |
| Tid du joueur | celui de son départ | idem | idem | — | — | — |
| Arme, flashs | cachés pendant une caméra | arme et HUD cachés | — | — | — | — |
| Sol plus haut sur le trajet | traversé | idem (`T_MoveCamera`) | idem (`T_MovingCamera`) | place écrite directement (`SetXYZ`) | caméra d'UZDoom (`InterpolationPoint`) | — |

**UCZDoom** (étape 4.6b) :
- `d64_view.cpp` : `D64_SetAimCamera`, `D64_SetMovingCamera`, thinkers `DDoom64AimCamera` et
  `DDoom64MoveCamera` (angles en BAM, pas en virgule fixe comme Kex), sur la caméra du joueur
  d'UZDoom (`player_t::camera`), qui cache déjà l'arme et entend les sons depuis la caméra ;
- pas de flash d'écran pendant une caméra (`D64_DrawFlash`) ;
- le joueur prend le tid de son départ dans les cartes Doom 64 (`FPlayerStart::tid`,
  `SpawnPlayer`) ; depuis le 31/12/2026, aussi quand il vient d'une autre carte (`D64_PlayerArrives`) ;
- `Doom64Camera` : `CameraHeight 0` (UZDoom met l'œil à mi-hauteur par défaut) ; depuis le 31/12/2026,
  la vue de tout objet de DOOM 64 est à son `z`, sans borne (`R_SetupFrame`, `d64Camera`) ;
- depuis le 31/12/2026, `D64_PlaceCamera` : la caméra qui vole garde le sol et le plafond de sa place de
  départ, et quitte les cases (cinquième bogue de portage, voir le journal) ;
- un activateur qui n'est pas un joueur prend le premier joueur pour 200 / 201 (Kex lirait un
  joueur nul ; RE n'a qu'une caméra) ;
- non faits ici : le HUD caché pendant une caméra (HUD Doom 64, phase 6).

### Le joueur d'une carte à l'autre (relu le 31/12/2026, septième bogue de portage)

Fonctions de Kex relues : fin d'une carte `14017ee20`, début `14017eb30`, `P_SpawnPlayer` `1401631e0`
et `P_SpawnMobj` `140162e70`, renaissance `140140990`, tic du joueur `1401806e0`.

- **Kex crée un nouvel objet pour le joueur à chaque carte.** Ce que la carte d'avant a fait à l'objet
  finit donc avec elle : temps sans bouger (233), compteur de cible, élan de la tronçonneuse. Son tid
  est celui du départ de la nouvelle carte, 0 s'il n'en a pas.
- **Remis à 0 dans le joueur** : pouvoirs et clés (`14017ee20`) ; compteurs de dégâts, de ramassage et
  du BFG (les deux fonctions) ; tirs à la suite (`refire`), recul de la vue et messages (`1401631e0`).
  La hauteur de la vue revient à 56 et l'arme remonte du bas de l'écran.
- **Hauteur du départ** : celle du sol, plus le `z` du départ dans la carte (`1401631e0` : `z` de l'objet
  + `z` du départ). Le sol et le plafond sont ceux du secteur sous le centre du joueur (`140162e70`) ;
  un plafond plus bas juste à côté ne compte pas. Un départ en l'air fait donc tomber le joueur : sans
  prise sur ses touches pendant la chute, vue tassée et son 25 à l'arrivée. Un départ sous le sol ou
  au-dessus du plafond est ramené au premier tic.
  Vu en jeu dans MAP23 par l'utilisateur (31/12/2026) : Kex, la Nintendo 64 et Doom64EX.
- **Gardés** : santé, armure, armes, munitions, triches, et **la lumière de la visière** (`1406692e4`).
  Toutes les instructions de l'exécutable qui la touchent ont été relues : seules une renaissance et
  une partie chargée la remettent en place. Le pouvoir, lui, est retiré : la lumière baisse de 4 par
  tic dès le début de la carte suivante. Le joueur passe après les lumières dans le tic : elle
  l'emporte donc sur la montée depuis le noir. La carte commence à 396 % et revient à la normale en
  63 tics.
- Les décalages du séisme (`140669324`, `140669328`) ne sont pas remis à 0 non plus : une carte quittée
  pendant un séisme laisserait la vue décalée dans la suivante. Aucune macro du jeu ni de DOOM64RR ne
  le fait ; UCZDoom les remet à 0.
- **Usage** [données] : aucune macro du jeu ne quitte sa carte pendant un blocage. Dans DOOM64RR, 30
  macros de 25 cartes le font ; MAP01 demande 9 000 tics pour une scène d'environ 1 300. Tid des
  départs du jeu : 6 (MAP01), 47 (MAP07), 52 (MAP08), 33 (MAP32), 26 (MAP38), 0 ailleurs. Départs qui ont
  un `z` : MAP23 (360) et MAP31 (64) ; DOOM64RR, 8 cartes sur 61.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| 233 | temps sans bouger = `tag` | idem | idem | script : joueur figé, attente de `tag` tics, joueur libéré | le même script | pas cette action ; joueur figé à la sortie, libéré avant la carte suivante |
| Joueur de la carte suivante | nouvel objet | idem (`P_SpawnPlayer`) | idem | le même objet (GZDoom) | le même (UZDoom) | le même (UZDoom) |
| Son tid | celui du départ | idem | idem | l'ancien | l'ancien | l'ancien |
| Recul, éclair du BFG | remis à 0 | éclair seulement | les deux | — | — | — |
| Hauteur du départ | sol du secteur + `z` | idem | idem | sol (GZDoom ; `z` seulement sur demande de la carte) | idem (UZDoom) | idem (UZDoom) |
| Lumière de la visière | gardée | coupée (`ST_InitEveryLevel`) | gardée | — | — | — |

**UCZDoom** (31/12/2026) :
- UZDoom emmène le même objet d'une carte à l'autre. `D64_PlayerArrives` (`d64_things.cpp`), appelée à
  l'arrivée par `RemoveTravellingObjects` (`g_level.cpp`), le rend comme neuf : blocage et compteur de
  cible remis à leur départ, tid du départ. Elle passe avant la ligne 999, qui peut le bloquer de
  nouveau ;
- `Doom64Player.Travelled` : recul et éclair du BFG à 0 ; la lumière de la visière continue
  (`D64VisorFactor`, `Doom64LightAmpFade`) ;
- `LoadDoom64Things` (`maploader/doom64.cpp`) demande la hauteur du départ (`LEVEL_USEPLAYERSTARTZ`), que
  les autres cartes d'UZDoom n'utilisent pas. Cela évite aussi une règle d'UZDoom qui fait descendre un
  joueur sous le plafond voisin, même dans le sol (MAP35 de DOOM64RR) ;
- sur une carte qui n'est pas de DOOM 64, le tid, le blocage et la hauteur suivent la règle d'UZDoom.

### Après la mort du joueur (relu le 02/01/2027, bilan du portage)

Fonctions de Kex relues : joueur mort `140180510`, « Restart Level » `14014ad20`, tic de la carte `14017f4c0`,
`P_SpawnPlayer` `1401631e0`, renaissance `140140990`, mot de passe `140152f00`.

- **La carte recommence du début, avec les armes de départ** : poing et pistolet, 50 balles, 100 de santé.
  Rien n'est chargé, même si la partie a été sauvegardée ou si elle vient d'une sauvegarde.
- Une fois la vue descendue à 8, « tirer » ou « utiliser » met le joueur à l'état 2 (à renaître). « Restart Level » met le
  même état : les deux font exactement la même chose, avec la « fonte » rouge.
- `140140990` efface tout le joueur, triches comprises, et garde seulement ses trois compteurs (victimes,
  objets, secrets), que la carte remet à 0 ensuite. Elle n'est appelée que pour un joueur à renaître, et par
  le choix d'un mot de passe.
- **Un mot de passe ne sert qu'une fois** : il remplit le joueur au moment du choix (`140143dc0`, `140152f00`). Après une mort, la
  renaissance remet les armes de départ : la carte recommence avec le pistolet. Les signes, eux, restent écrits dans le menu.
- **Kex ne sauvegarde jamais tout seul** : dix places et la sauvegarde rapide, toujours demandées.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Après la mort | la carte recommence, armes de départ | idem (`ga_died`, `P_SpawnPlayer`) | idem (`G_DoReborn` : `ga_loadlevel`) | dernière sauvegarde, si elle existe (GZDoom) | dernière sauvegarde (UZDoom) | idem CE |
| Sauvegarde automatique | aucune | aucune (mots de passe) | aucune | au début de chaque carte (GZDoom) | idem (UZDoom) | idem (UZDoom) |

**UCZDoom** (02/01/2027) : UZDoom rechargeait la dernière sauvegarde, le plus souvent celle qu'il fait tout seul au début
de chaque carte : le joueur gardait ses armes. `D64_RestartsOnDeath` (`d64_menus.cpp`), lue par `FLevelLocals::DoReborn`
(`g_game.cpp`), fait recommencer la carte. Réglage `d64_restartondeath` (1 : Kex ; 0 : UZDoom), aussi dans « Toutes les
options », « Options Annexes », à la place de celui d'UZDoom. Les sauvegardes automatiques restent dans « Load Game » ; seule la
console les annonce.

### Secrets, dégâts, 666 et écrasement (vérifiés à l'étape 4.7)

Fonctions de Kex lues : `P_PlayerInSpecialSector` `14017dd30`, son appel dans `P_PlayerThink`
`1401806e0`, `P_SpawnSpecials` `14017e3c0`, `P_ChangeSector` `1401557f0`, `PIT_ChangeSector`
`1401555f0`.

- **Appel** : à chaque tic, pour un joueur (même mort : l'appel est avant le test de mort) dont le
  secteur a un drapeau `0x9e0` ; rien tant qu'il n'est pas exactement au sol du secteur.
- **Secret** (`0x20`) : compté dans le total au chargement (`14017e3c0`) ; trouvé : compteur du
  joueur + 1, message `$p_found_secret_area` (parmi les autres messages, sans son), drapeau retiré.
  Un 220 qui donne ce drapeau plus tard ne change pas le total.
- **Dégâts** : 5 (`0x40`) et 10 (`0x80`) tous les 32 tics de la carte (`leveltime & 31`), sans la
  combinaison ; 20 (`0x100`) aussi avec la combinaison si `P_Random < 5`. Ce tirage n'a lieu
  qu'avec la combinaison, mais à chaque tic, même hors des tics de dégâts.
- **666** (`1401557f0`) : quand un sol ou un plafond bouge dans un secteur de special 666,
  l'écrasement passe en mode 2 : toute chose tirable qui n'a plus la place prend `0x7fffffff`
  (morte), que le mécanisme écrase ou non.
  **Sauf un joueur invincible**, par la triche ou par la sphère : `14015ec10` sort avant de compter les dégâts, quel que soit
  leur nombre. Ni blessure, ni flash, ni tirage au hasard. Dès que la sphère finit, il meurt au tic suivant. Avec « Demigod Mode », il
  garde 10 de santé. (Relu le 02/01/2027, bilan du portage : ma note de l'étape 4.7 disait « même invulnérable ».)
- **Écrasement** (`1401555f0`) : pour une chose qui n'a plus la place :
  - mort au repos (santé ≤ 0 **et** durée − 1, donc animation de mort finie) : état 498 (`A027 A`,
    tas de chair), son 23. Hauteur et rayon ne changent pas (DOOM64-RE les met à 0 ; sans effet) ;
  - mort dont l'animation n'est pas finie : elle continue jusqu'au bout, avec ses actions (cri,
    signal `A_OnDeathTrigger` `14015b2d0`, âmes du Pain Elemental) ; la chose n'est plus tirable,
    donc elle ne bloque pas ;
  - objet lâché (`0x20000`) : retiré ;
  - chose non tirable : ne bloque pas ;
  - chose tirable : bloque ; mode 2 : `0x7fffffff` ; sinon, si le mécanisme écrase, 10 tous les 4
    tics (`leveltime & 3`) et du sang (objet 43) à mi-hauteur, vitesse `(P_Random − P_Random) / 16`
    sur chaque axe.
- **Usage** [données] : 73 secteurs secrets, dégâts 58 / 25 / 35, 666 sur 19 secteurs (MAP28 :
  pièges), 512 dans DOOM64RR.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Secret | message, sans son | idem | idem, avec une image | secret de GZDoom | `SECF_SECRET` d'UZDoom (+ 1 au total si copié) | — (cartes de Doom II) |
| Rythme des dégâts | tics de la carte | tics du jeu (`gametic`) | tics de la carte | dégâts de GZDoom | dégâts d'UZDoom | — |
| 666 | `0x7fffffff` à toute chose coincée | `MAXINT` | 99 999 | — | special `AutoKill` d'UZDoom | — |
| Joueur invincible dans un secteur 666 | rien | idem (`p_inter.c`) | idem (`p_inter.cc`) | — | — | — |
| Sang d'écrasement | 4 tirages de Kex | idem | idem | GZDoom | UZDoom | — |
| Tas de chair | état 498 (`A027`), son 23, seulement au repos | idem | idem | GZDoom : dès qu'il est écrasé | UZDoom : dès qu'il est écrasé | UZDoom |
| Mort en cours sous l'écraseur | continue, signal compris | idem | idem | coupée | coupée | coupée |

**UCZDoom** (étape 4.7) :
- `D64_PlayerInSpecialSector` (`d64_scroll.cpp`) : secrets (compteurs d'UZDoom par
  `P_GiveSecret`, sans son ni message d'UZDoom ; le réglage `cl_showsecretmessage` est gardé) et
  dégâts ; total des secrets compté au chargement (`D64_SpawnSectorSpecials`) ;
- `D64_Crunch` (`d64_mobj.cpp`), appelé par `P_DoCrunch` d'UZDoom dans les cartes Doom 64 : 666,
  et sang de Kex (`Doom64Blood`, tirages de Kex) au lieu du sang et des éclaboussures d'UZDoom. Le 666 inflige 999 999, un de
  moins que le télé-écrasement d'UZDoom, que ni la sphère ni `god` n'arrêtent (02/01/2027) ;
- état `Crush` (`A027 A`, son 23) de `Doom64Monster` et `Doom64Player`, que le `Grind` d'UZDoom
  prend pour un cadavre écrasé ;
- `Grind` (`p_mobj.cpp`), sur une carte DOOM 64 : un mort ne devient un tas de chair que si sa
  durée est − 1 (31/12/2026). Jusque-là, il le devenait dès que le plafond atteignait son quart de
  hauteur, soit 12 à 34 tics après sa mort sous un écraseur rapide ou un 666 ; le signal, qui part
  15 à 85 tics après la mort selon le monstre, était perdu (bogue de MAP28) ;
- écart gardé : les objets lâchés et les choses non tirables suivent le `Grind` d'UZDoom.

**Durée de la mort** (table des états `1403e31a0`, tics depuis la mort ; de 0 à 1 en moins, tirés au
hasard, et 1 de plus en moins si un écraseur tue, car il passe avant les choses dans le tic) :

| Chose | Signal | Repos | Chose | Signal | Repos |
|---|---|---|---|---|---|
| Zombieman, Shotgun Guy | 15 | 20 | Hell Knight, Baron | 32 | 40 |
| Imp, Nightmare Imp | 22 | 28 | Arachnotron | 41 | 48 |
| Demon | 24 | 28 | Mancubus | 24 | 30 |
| Spectre | 25 | 29 | Cyberdemon | 64 | 68 |
| Cacodemon | 32 | 40 | Pain Elemental | 16 | disparaît (52) |
| Lost Soul | 15 | disparaît (33) | Mother Demon | 85 | disparaît (90) |

Le joueur est au repos après 50 tics. Un Pain Elemental, un Lost Soul, une Mother Demon et un
tonneau ne deviennent donc jamais un tas de chair.

### Mouvement d'un sol ou d'un plafond (relu le 30/12/2026, bogue de MAP02)

Fonctions de Kex lues : `T_MovePlane` `14015cad0`, les mêmes calculs repris dans les thinkers des plafonds `140154c40`, des portes `140159b80` et des plateformes `1401656c0`, séparation `14015d960`, `P_ChangeSector`
`1401557f0`, `PIT_ChangeSector` `1401555f0`. DOOM64-RE (`p_floor.c`) fait exactement la même chose.

À chaque tic, le plan avance d'un pas (le dernier pas s'arrête à la hauteur voulue), puis `P_ChangeSector` dit si une chose n'a plus la place. Si une chose gêne :
- **plafond qui monte** : elle ne compte pas, sauf au dernier pas. Là, le plafond revient d'un pas, mais il est dit arrivé ;
- **plafond qui descend en écrasant** : il continue à travers elle. Au dernier pas, il revient d'un pas, et `P_ChangeSector` est appelée une seconde fois : si le tic est un multiple de 4, la chose est donc blessée **deux fois**
  dans ce tic ; il est dit arrivé ;
- **plafond qui descend sans écraser** : il revient d'un pas ; il est dit bloqué, sauf au dernier pas, où il est dit arrivé ;
- **sol**, montant ou descendant, écrasant ou non : il revient d'un pas et n'est **jamais** dit arrivé, même au dernier pas. Un sol réessaie donc à chaque tic ; une plateforme bloquée en montant redescend ;
- **porte** : le plafond d'abord, puis le sol, qui est testé à chaque tic même s'il est déjà à sa place ;
- **séparation** (214, 241) : les deux plans bougent, puis un seul test ; si une chose gêne, les deux reviennent.

Le test de `P_ChangeSector` porte sur tout ce qui est dans les cases du secteur, avec 32 unités autour : une chose sous un écraseur est aussi vue, et blessée, par les écraseurs voisins.
Aucune limite n'empêche un sol de dépasser le plafond de son secteur, ni un plafond de passer sous le sol ; des macros s'en servent (MAP06, macro 23 : sol à 384 avant que le plafond y monte).
`noclip` (`MF_NOCLIP`) n'est pas regardé : le joueur est écrasé comme les autres.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Plafond qui monte, chose dessous | monte ; test au dernier pas seulement | idem | idem | monte toujours | monte toujours (UZDoom) | idem CE |
| Bas de la descente | revient d'un pas, blesse encore | idem | idem, un tic plus tard | revient d'un pas | reste en bas si le dernier pas est entier | idem CE |
| Sol bloqué au dernier pas | réessaie | idem | dit arrivé | dit arrivé | dit arrivé | idem CE |
| Sol au-dessus du plafond | permis | permis | permis | limité | limité | limité |
| `noclip` sous un écraseur | blessé | blessé | blessé | pas blessé | pas blessé | pas blessé |

**UCZDoom** : `DDoom64Mover::MoveFloorTo` et `MoveCeilingTo` (`d64_movers.cpp`) suivent cette règle, au lieu d'appeler `sector_t::MoveFloor` et `MoveCeiling` ; `DDoom64Split` bouge les deux plans avant le test ; le sol des portes est
testé à chaque tic. Pour les actions d'UZDoom qu'un mod lancerait sur une carte DOOM 64, `sector_t::MoveCeiling` ne retient plus un plafond qui monte. `Grind` (`p_mobj.cpp`) ne protège plus un joueur `noclip` de DOOM 64
(`god` protège toujours).

### Données inconnues et contrôle des cartes (vérifiés à l'étape 4.8)

Fonctions de Kex lues : `P_UseSpecialLine` `14017a910` (son aiguillage et le lancement des macros),
`P_AddSectorSpecial` `14017dfb0`, `P_SpawnMapThing` `140163410`, table des objets `1403e9540`,
fin de carte `14017f330` et `14013e5c0`.

- **Specials de ligne** : l'aiguillage a 99 cas, 0 compris (le 0 ne fait rien). Ce sont les
  numéros 1-6, 8, 10, 16, 17, 19, 22, 25, 30, 31, 36-39, 43, 44, 52-54, 56-59, 66, 67, 90-94, 100,
  108-110, 117-119, 121-125, 141, 200-210, 212, 214 et 218-254.
  - Tout autre numéro (255 compris) ne fait rien. La console reçoit « P_UseSpecialLine: Unknown
    Special: %i » avec le mot entier, signé.
  - La ligne ne change pas : pas d'interrupteur, special gardé.
  - Les clés sont testées avant : un verrou bleu (`0x400`) passe d'abord, puis jaune (`0x800`),
    puis rouge (`0x200`). Seul le premier bit présent compte.
- **Macros** : une macro d'index trop grand (≥ nombre de macros) ne fait rien, sans message. Une
  macro lancée pendant qu'une autre tourne ne fait rien non plus.
- **Specials de secteur** : 0, 1, 2, 3, 8, 9, 11, 17, 202, 204, 205, 206, 208, et 666, testé
  d'abord.
  - Les autres écrivent « P_AddSectorSpecial: Unknown Sector Special %i » dans la console.
  - Un secteur SYNCSPECIALS copie une lumière avant ce test, sans message.
- **Objets** : 107 numéros dans la table, plus le type 1 (départ du joueur), traité à part.
  - Un autre numéro (2-4, 11, 32000…) ne fait rien apparaître.
  - Le message « P_SpawnMapThing: Unknown type » est seulement préparé dans une chaîne réutilisée
    ailleurs, jamais affiché.
- **Textures** : un hachage inconnu donne l'entrée 0 (« ? »), comme EX (déjà noté, étape 1.3).
- **Sorties** :
  - `14017f330` lance la fin de carte ; `14013e5c0` cherche la carte suivante par son numéro.
  - Si elle n'existe pas : texte de cluster puis fin du jeu (écrans de la phase 6).
  - La carte du titre (33) repart sur la boucle de titre.
- **Données** :
  - IWAD : rien d'inconnu sauf les specials de secteur 13 (MAP07, 2 secteurs), 18 (MAP10, 12) et
    207 (MAP21, 4).
  - Sorties vers des cartes absentes : MAP28 et MAP39 (124 vers 99) et MAP40 (macro, 52 vers 41).
    MAP30 n'en est pas une (note corrigée à l'étape 6.5a) : sa ligne de tag 70 est un modèle, dont la
    macro 16 copie le special (230) sur l'interrupteur de tag 13. Elle mène donc à MAP13.
  - DOOM64RR : special 112 (MAP04, une ligne), 33 et 34 (MAP22, dans une macro). Objets 11
    (départs deathmatch, 66) et 32000 (caméras de Doom Builder, 4). Pas de sortie dans les arènes
    MAP52-59.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Special de ligne inconnu | rien ; message dans la console | rien, sans message | rien ; avertissement dans la console (même texte) | cartes converties : specials de GZDoom | specials d'UZDoom | — (cartes de Doom II) |
| Special de secteur inconnu | message dans la console | rien, sans message | avertissement dans la console | — | — | — |
| Objet inconnu | rien n'apparaît, sans message | erreur fatale | erreur fatale | objet « Unknown » de GZDoom | objet « Unknown » d'UZDoom | — |
| Texture inconnue | « ? » (entrée 0) | — (numéros directs de la ROM) | entrée 0 | noms en UDMF | noms en UDMF | — |
| Macro absente | rien, sans message | lecture hors du tableau | lecture hors du tableau | — | — | — |

**UCZDoom** (étape 4.8) :
- `D64_IsKnownSpecial` (`d64_specials.cpp`) : les 98 numéros de Kex.
  - `D64_RunSpecial` refuse les autres avec le message de Kex.
  - Le message reste dans la console (`PRINT_NONOTIFY`), comme celui de Kex qui n'apparaît pas
    à l'écran.
- `D64_IsKnownSectorSpecial` (`d64_lights.cpp`) : message de Kex dans la console.
- Objets : dans une carte Doom 64, un numéro qu'aucun MAPINFO ne connaît ne fait rien apparaître.
  - Avant, UZDoom créait son objet « Unknown ».
  - Le message reste dans la console.
  - Les numéros d'UZDoom (départs 2-4 et deathmatch 11, caméra de Doom Builder 32000) gardent
    leur objet : ce sont des ajouts d'UZDoom (coopératif, deathmatch).
- Macro absente : le message d'UCZDoom reste dans la console.
- Commande `d64_checkmaps [carte]` (`d64_checkmaps.cpp`) : lit les cartes Doom 64 des fichiers
  chargés, sans les charger. Elle classe ce qu'elle trouve en trois groupes :
  - **à faire** : ce que Kex connaît et pas UCZDoom. Ce sont les objets sans classe Doom 64
    (le reste est garanti par construction) ;
  - **inconnu de Kex** : specials de ligne, de macro et de secteur, objets, textures, macros
    absentes. Ces cas sont traités comme dans Kex ;
  - **notes** : sorties (et cartes absentes), carte sans sortie, verrou sans sa clé dans la
    carte, numéros d'UZDoom.

### Specials et drapeaux de secteur
- **`P_AddSectorSpecial`** (`14017dfb0`), au chargement et par le 221 :
  - drapeau SYNCSPECIALS (8) : `140160240` (s'accroche au premier thinker du même type) ;
  - 1 : scintillement (thinker `LightFlash`, durée `(P_Random & 63) + 1`) ;
  - 2 / 3 : strobe 15 / 30 (`14015f5d0`) ; 204 : strobe 7 ; 206 : strobe 90 ;
  - 8 / 9 / 11 : glow (`14015faf0`, 0 / 1 / 2) ;
  - 17 : feu (thinker `FireFlicker`, 3) ;
  - 202 / 208 : `14015f6b0` (3 / 6) ; 205 : lumière en chaîne (`14015ff60`) ;
  - 666 : rien ici ; autres (13, 18 et 207 dans les cartes) : message « Unknown Sector Special ».
- **`P_PlayerInSpecialSector`** (`14017dd30`) :
  - secret (`0x20`) : compteur + 1, message, drapeau retiré ;
  - dégâts 5 / 10 tous les 32 tics (`0x40` / `0x80`), 20 (`0x100`) avec un tirage `P_Random` ;
  - poussée au sol : faite à la 2.6a.
- **Lumière d'un secteur** : valeur additive 0-255 que le shader de Kex ajoute au texel
  (`texel + lumière / 255`) et que ces thinkers font varier. UCZDoom la mettra dans
  `AdditiveColors` (0 aujourd'hui).
- Thinkers de lumière à lire à leur étape : `14015f150`, `14015f230`, `14015f5d0`, `14015f6b0`,
  `14015fa00`, `14015faf0`, `14015ff60`, `140160240`. Selon Kaiser, Kex a corrigé les strobes et les
  glows de Doom64EX pour retrouver ceux de la N64.

### Usage dans les données [données]
- **IWAD (40 cartes)** : 673 macros, 5 804 enregistrements en 1 665 lots, 816 lignes qui lancent
  une macro. Les plus utilisés dans les macros : 204 (1 943), 224 (365), 230 (305), 244 (270),
  212 (242), 223 (238), 245 (220), 203 (218), 218 (212), 222 (186), 247 (170). Directement sur des
  lignes : 224 (72), 202 (14), 231 (13), 248 (8), 240 (4), 242 (4).
- **Jamais utilisés** : 17, 93, 205-209 (aussi absents de DOOM64RR).
- **Enregistrements à special 0** : 69 (IWAD), 148 (DOOM64RR) ; Kex ne fait rien et n'agit pas.
- **Specials de secteur** : 1 (136), 2 (19), 3 (6), 8 (10), 9 (80), 11 (116), 13 (2), 17 (229),
  18 (12), 202 (17), 204 (5), 205 (9), 206 (8), 207 (4), 208 (25), 666 (19). Drapeaux : secrets 73,
  dégâts 58 / 25 / 35, SYNCSPECIALS 166.
- **DOOM64RR (61 cartes)** : 1 515 macros, 15 901 enregistrements ; les mêmes specials, plus 5, 16,
  33, 34, 43, 58, 112 et beaucoup de 242 directs (534) ; 666 sur 512 secteurs.

## Ciels, brouillard et effets (analyse de la phase 5, 15/12/2026)

Fonctions de Kex lues :
- lecteur SKYDEFS `140155910` (enregistrement `140158820`, recherche par nom `140156500`) ;
- choix du ciel : `P_LoadSectors` `1401772d0`, remise à zéro dans `P_SetupLevel` `140178df0`,
  sauvegarde `1401741a0` ;
- préparation `14018d260` ; tic dans `P_Ticker` `14017f4c0` ;
- brouillard dans la vue `14018a830`, projection `140189330` ;
- dessin `14018cc80` : image `14018bc80` / `14018be10`, nuages `14018c0e0` / `14018c380`, feu
  `14018b360` / `14018b5f0` / `14018c8d0`, fond en fondu `14018d170` ;
- éclairs `14018b9e0` ; sols `140186e40` ; animations `14017d950`.

Code machine relu (`DumpKexAsm.java`) : `14018cc80`, `14018b9e0`, `14018c0e0`, `14018c8d0`.

Comparé à :
- RE : `r_phase2.c`, `p_setup.c`, `r_main.c`, `r_phase3.c`, `p_spec.c`, `i_main.c`, `p_tick.c` ;
- Doom64EX : `r_sky.cc`, `r_scene.cc`, `r_bsp.cc`, `p_spec.cc`, `r_wipe.cc` ;
- DZDoom : `gl_skynew.cpp`, `gl_skydome.cpp`, `gl_flats.cpp`, `gl_wipe.cpp` ;
- DOOM 64 CE et Unseen Evil : lus en mémoire, idées seulement.

### SKYDEFS [Ghidra] [données]
- **Format** :
  ```
  sky "TEXTURE" {
      pic = "…"  backpic = "…"
      fogcolor = r g b  basecolor = r g b  highcolor = r g b  lowcolor = r g b
      fogfactor = n
      cloud  thunder  fire  fadeinbackground  void
  }
  ```
  - Couleurs en hexadécimal, alpha 255 ; noir par défaut. Kex prend les **trois premiers mots** après
    `=` et saute les autres. Son découpeur (`140068a20`, nombres `140068370`) arrête un nombre au
    premier caractère qui n'en fait pas partie, et un `0` initial est un mot à lui seul, sauf devant
    `x`, `.` ou `e` : `5a 2a 00` donne `5`, `a`, `2`, donc (05, 0a, 02). Un mot qui commence par une
    lettre reste entier (`aa`, `d0`).
  - `fogfactor` est un entier ; absent, il vaut 0 (le brouillard couvre alors tout, cas absent des
    données).
  - Drapeaux : `cloud` 1, `thunder` 2, `fire` 4, `backpic` 8, `fadeinbackground` 0x10, `void` 0x20.
  - Un mot inconnu est ignoré.
- **IWAD** : 11 ciels.

  | Ciel | Images | Couleurs (base / haute / basse) | Brouillard | Options |
  |---|---|---|---|---|
  | `F_SKYA` | CLOUD | b080ff / 0 / 000015 | 985, noir | nuages, éclairs |
  | `F_SKYB` | CLOUD | ff3030 / 100000 / 100000 | 985 | nuages |
  | `F_SKYC` | CLOUD + MOUNTB | d07040 / 0 / 401000 | 985 | nuages |
  | `F_SKYD` | — | 0 / ff0000 / ff6000 | 985 | feu |
  | `F_SKYE` | CLOUD | d07040 / 0 / 401000 | 975, (48, 16, 8) | nuages |
  | `F_SKYF` | SPACE | 0 | 985 | — |
  | `F_SKYG` | SPACE + EVIL | 0 | 995 | fond en fondu |
  | `F_SKYH` | — | 003838 | 975, (0, 64, 64) | vide |
  | `F_SKYI` | — | 0 / 00ff00 / 707000 | 985 | feu |
  | `F_SKYJ` | CLOUD + MOUNTC | b080ff / 0 / 000015 | 985 | nuages, éclairs |
  | `F_SKYK` | SPACE + MOUNTA | 0 | 985 | — |

- **DOOM64RR** : 46 ciels, dont 32 utilisés.
  - Leurs noms sont n'importe quelle texture (`INDUST`, `PANIC`, `SKY1`…), pas seulement `F_SKY…`.
  - Nouvelles images : `SPACE2`, `CLOUD2`, `MOUNTSP1`…
  - `fogfactor` de 940 à 999 ; brouillards de couleur.

### Choix du ciel d'une carte [Ghidra]
- Dans `P_LoadSectors`, chaque secteur dont la texture de plafond a une entrée SKYDEFS devient le
  ciel de la carte : **le dernier l'emporte**, et seul son numéro de texture compte ensuite comme
  ciel.
  - Un plafond de ce numéro n'est pas dessiné : on voit le fond.
  - Un sol de ce numéro n'est pas dessiné non plus.
  - Les autres textures `F_SKY…` ou de SKYDEFS sont des textures de sol ordinaires.
  - Sans entrée : pas de ciel, brouillard noir de 985.
- **Sauvegarde** : la partie garde le numéro de la texture ; le reste (images, couleurs, feu,
  éclairs, fondu) repart de zéro au chargement.
- **Données** :
  - IWAD : une seule lettre par carte. 37 cartes ont un ciel ; MAP03, MAP06 et MAP21 n'en ont pas.
    Sols de ciel : MAP15 (1), MAP29 (1), MAP31 (32).
  - DOOM64RR : un seul ciel par carte, sols de ciel dans 5 cartes.
- **RE** : la lettre du dernier plafond ≥ `F_SKYA` choisit l'un des 11 ciels écrits dans le code ;
  tout plafond ou sol `F_SKY…` est du ciel, quelle que soit la lettre.
- **Doom64EX** : SKYDEFS comme Kex.
- **DZDoom** : ciel par carte dans le MAPINFO, boîte à ciel `skyconsole` des GLDEFS.
- **UCZDoom aujourd'hui** : toute texture `F_SKY…` est le ciel (`D64_TextureOfIndex`) ; les
  ciels nommés de DOOM64RR ne le sont pas.

### Champ de vision (relu le 01/01/2027, neuvième bogue de portage)
`140189330` calcule la vue de chaque image ; c'est le seul endroit qui lit `r_fov`.
- **74° de haut en bas** au départ, quelle que soit la forme de l'écran : `1400706d0` prend `tan(74° / 2)` en hauteur, puis multiplie par largeur / hauteur. Un écran plus large montre donc plus sur
  les côtés, jamais plus en haut ni en bas ; un écran 5:4 montre moins sur les côtés.
- **Toutes les vues** : celle du joueur, et aussi celles des caméras (200, 201, 243), suivent le réglage.
- **Toujours 74** dans la carte-titre et dans les démos (drapeau `140730c70`, constante `140423370`).
- **Parcours de la carte** : 0,5 radian de plus, puis l'angle sur le côté coupé au degré, 65 en 16:9 (« Lignes vues » dans « Carte automatique »).
- Les nuages ont leur propre vue, toujours à 74 (`14018c380`). L'arme, l'affichage et les images du ciel ne dépendent pas de cet angle.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| De haut en bas | 74° | 73,74° (`guFrustum`, 8 × 6 à 8 : 90° de large en 4:3) | 74° (`r_fov`, `dglViewFrustum`) | 73,74° (les 90° de GZDoom) | 73,74° (les 90° d'UZDoom, `pixelratio` 1,0) | les 90° d'UZDoom |
| Caméras | le réglage du joueur | la même vue | le réglage du joueur | 90 | 90 | 90, et un angle à elle dans ses crédits |
| Écran 5:4 | 74° | sans objet | 74° | 90° de large, donc plus de hauteur | idem | idem |

**Dans UCZDoom** : le réglage `fov` d'UZDoom est l'angle en largeur sur un écran 4:3. Son 90 fait 73,74° de haut en bas : depuis l'étape 2.4c, notre image était 0,47 % plus grande que celle de Kex, soit
4 à 5 pixels au bord d'un écran de 1920 × 1080 (mesuré sur deux captures de l'utilisateur : 0,46 % en largeur, 0,48 % en hauteur).
- `D64_FieldOfView` (`d64_view.cpp`, appelée par `D_Display`) donne maintenant à 90 la valeur exacte de 74 ; les autres angles suivent : `tan(v / 2) = tan(fov / 2) × tan(37°)`. Le réglage enregistré des
  joueurs, 90, n'a pas à changer.
- Une caméra de DOOM 64 prend l'angle du joueur, sauf si un mod lui donne le sien (`CameraFOV`) ; avant, elle restait à 90.
- Même hauteur sur tous les écrans, aussi en 5:4 (`hw_entrypoint.cpp`) ; avant, UZDoom y gardait la largeur : 77,3°.
- **Lignes vues** : l'angle de côté d'UZDoom (`FrustumAngle`) est une estimation, jusqu'à 9° trop large. Dans une vue en diagonale, il dépassait celui de Kex : 24 lignes découvertes trop tôt au départ
  de MAP05, 14, 17, 31 et 34. `D64_PictureAngle` donne le bord exact de l'image, et la règle de Kex décide seule.

### Dessin du ciel [Ghidra]
Le ciel est un **fond dessiné avant le monde**, à l'écran, sans brouillard ni flash :
- il n'est dessiné que si une surface de ciel était visible à l'image précédente : précisément,
  si un sous-secteur parcouru avait un sol ou un plafond de ciel (`R_Subsector` `140182090`,
  revérifié avant la 5.3) ;
- les sols et plafonds de ciel ne sont pas dessinés, et rien d'autre ne représente le ciel : le
  monde se dessine par-dessus le fond, même au-dessus d'un plafond de ciel ;
- l'image suivant le chargement est sautée ;
- coordonnées dans un écran virtuel de 240 lignes de haut et de 240 × (largeur / hauteur) de large.

- **Vide** (`void`) : écran rempli de `basecolor`.
- **Image** (`pic`, sans `cloud`) :
  - lignes `128 − hauteur` à 128 (SPACE 256 × 128 : lignes 0 à 128), opaque ;
  - `u` = −angle / 2³⁰ : 4 répétitions par tour ;
  - `v` de **0,006** à 1 (`14018be10`, constante `140423174`, revu le 01/01/2027) : le bord du haut n'est pas montré. L'image paraît un peu plus haute : 0,8 ligne en haut, rien en bas. Doom64EX et
    DZDoom : pareil ; RE : 0. Fait dans UCZDoom (`PICTURE_TOP`), aussi pour les montagnes et l'écran-titre ;
  - largeur de l'écran = 240 × rapport texels, soit 1,25 répétition à 4:3.
- **Fond** (`backpic`, sans `fadeinbackground`) : même dessin jusqu'à la ligne 170, avec la
  transparence de l'image (montagnes).
- **Fond en fondu** (`fadeinbackground`, `F_SKYG` de MAP33) :
  - l'image est redessinée jusqu'à la ligne 240, ce qui remplit l'écran ;
  - puis (`14018d170`, code machine relu à l'étape 5.1a) un voile noir sur tout l'écran, puis le
    fond (EVIL, 196 × 192) **à la hauteur de l'écran, centré, proportions gardées** (`1400a6730`
    reçoit la largeur et la hauteur de l'image), tous deux avec l'alpha d'un compteur ;
  - compteur : 0 au chargement (`14018d260`) ; le special 254 (`DAT_140669016 = 1`) le lance,
    + 8 par tic jusqu'à 255 dans `P_Ticker`, seulement quand le ciel était visible ; le special
    échoue ;
  - dans MAP33, le 254 est dans la macro 2 (ligne 999), après la caméra et environ 1 400 tics,
    70 tics avant la sortie (special 52).
- **Murs `BLANK`** : la texture `BLANK` est entièrement transparente (couleur 0 transparente dans
  `tRNS`). Le milieu d'un mur à une face est chargé en mode opaque (`1401854a0`), mais le
  décodeur ne rend jamais `BLANK` opaque (`140183ab0` : `lump != première texture + 1`) : un mur à
  une face en `BLANK` reste invisible et laisse voir le ciel du fond. RE n'en dessine aucun
  (`R_RenderWall` : `texture != 16`). C'est le bord de MAP33 (24 murs, `0x201`), que la caméra du
  titre, à 9 000 puis 20 000 unités de haut, voit tout autour des lettres ; 16 cartes de l'IWAD en
  ont (54 dans MAP31). La 2.2 le croyait noir.
- **Sols et plafonds transparents** : `140186e40` charge leurs textures en gardant la transparence
  (dernier argument de `140183d30` = 0, contre 1 pour le milieu des murs). Un sol `BLANK` est donc
  invisible et montre le ciel du fond, et les grilles `C88` et `CASFL28` (47 % de pixels
  transparents) sont ajourées. Dans MAP33, la macro 3 de Doom Builder (index 2) copie avec le 223 le
  sol `BLANK` du secteur 45 (tag 14) sur le secteur 1 (tag 12, `CASF104`) : le logo EVIL se voit
  autour des lettres (comparaison de l'utilisateur avec Kex, 16/12/2026). Sols `BLANK` : MAP33,
  MAP37 (2) ; `C88` : MAP20, MAP35, MAP37 ; `CASFL28` : un plafond de MAP16 ; `SFLATAR` (2 pixels
  transparents) : MAP02, MAP08.
- **Nuages** (`cloud`) :
  - d'abord un dégradé : haut `highcolor` × 2, bas `lowcolor` × 2 (octets sans saturation) ;
  - puis CLOUD (64 × 64, gris) × `basecolor`, à l'**alpha 0x60** (96 / 255), mélangé par-dessus
    (`SRC_ALPHA`, `ONE_MINUS_SRC_ALPHA`, table `1400cd9b0`) ;
  - le tout sur un quadrilatère en perspective : champ vertical 74°, proche 0,1, loin 1 000 ;
    coins `(±225 × rapport, −160, 121)` en haut et `(±225 × rapport, −300, 0)` en bas ;
  - `u` = 2 × (angle >> 19) / 8192 − décalage X, sur 1,125 × rapport ; `v` = décalage Y, sur 2 ;
  - décalages à chaque tic : `X = (X − (cos >> 14)) & 0x3fff`, `Y = (Y + (sin >> 13)) & 0x3fff`
    (cosinus et sinus de la vue en 16.16, unités de 1 / 4096) ;
  - RE : addition, `couleur × texture + dégradé`, quadrilatère `±300`, hauteur 120 ;
  - Doom64EX : comme Kex dans son chemin simple (alpha 0x60, 1,5 et 2 répétitions).
- **Éclairs** (`cloud` + `thunder`) :
  - compteur à 180 au départ, − 2 par tic ;
  - à 0, premier éclair : son 81 ou 82 (`SFX_113` / `SFX_114`) tiré par `M_Random`, sans origine,
    volume 127, sauf avec `-nosound` ;
  - puis 6 éclairs : pairs, rouge et vert des couleurs haute et basse + 8 (≤ 255) ; impairs, − 8
    (≥ 0) ; **le bleu ne change pas** (code machine relu) ;
  - éclair suivant après `(M_Random & 7) + 1` ; après le 6ᵉ, attente `((M_Random & 7) + 1) × 60`.
  - RE : + 17 sur le rouge, le vert et le bleu des sommets, sans saturation ; Doom64EX : + 17 sur
    le rouge et le vert.
- **Feu** (`fire`) :
  - le lump FIRE (64 × 64) est lu à la préparation : les numéros de couleur >> 4 (0-15) ;
  - un tic sur deux (tic impair), propagation colonne par colonne : l'index de `M_Random` avance
    une fois, puis `rndtable` est lue de 2 en 2. Le pixel du dessus devient `pixel − (r & 1)`,
    décalé de `((x − (r & 3)) + 1) & 63` ;
  - palette grise `i × 16` ;
  - dessiné sur la moitié haute de l'écran, `u` = −angle / 2²⁸ (16 répétitions par tour), sur
    240 × rapport / 64 ; `v` de 0,01 à 1 ;
  - multiplié par le dégradé : haut `highcolor`, bas `lowcolor` ;
  - RE : deux tampons et `pixel − ((r & 1) << 4)` sur des valeurs 8 bits, même résultat.
- **Tics** : défilement des nuages, éclairs, feu et fondu du fond avancent dans `P_Ticker` (pas en
  pause), et seulement si le ciel était visible.
- Deux compteurs (+ 0,00225 et + 0,00075 par tic) ne sont jamais lus : restes du ciel en dôme de
  Doom64EX (`sky_cloudpan1` / `2`).

### Brouillard [Ghidra]
- **Calcul** (`14018a830`) :
  - `f` = `fogfactor` du ciel (985 sans ciel), couleur = `fogcolor` (noir sans ciel) ;
  - `proche = 2f / ((1000 − f) × (1000 + f))`, `loin = min(10 × proche, 1)` ;
  - ces deux valeurs portent sur la profondeur `−z_vue / 3808` : 3808 est le plan lointain de la
    projection (`140189330`) ;
  - le shader fait `smoothstep(proche, loin, profondeur)` puis le mélange vers la couleur (voir
    [kex-shaders.md](kex-shaders.md)).
  - Carte automatique affichée (`+0x224 & 3` du joueur) : 0,9 et 1, mais le monde n'est alors pas
    dessiné.
- **Distances** :

  | `fogfactor` | Début | Fin |
  |---|---|---|
  | 985 | 252 | 2 520 |
  | 975 | 150 | 1 504 |
  | 995 | 760 | 3 808 |
  | 950 (DOOM64RR) | 74 | 742 |
  | 940 (DOOM64RR) | 62 | 615 |

  La courbe N64 de RE commence plus loin : 469 pour 985, 296 pour 975.
- **Rien au-delà de 3 808** (revu le 31/12/2026) : c'est le plan lointain de la projection (`140189330`,
  `1400706d0`, constante `140423454`) ; aucun `GL_DEPTH_CLAMP`, qui l'empêcherait de couper, trouvé dans
  l'exécutable, et la vidéo de l'utilisateur montre la coupe. Un mur, un sol ou un objet plus loin n'est pas dessiné ; on voit le ciel à
  sa place. Avec un `fogfactor` de 999, le brouillard commence à 3 806 : on ne le voit donc jamais.
  - RE : pareil (`guFrustum`, 8 à 3 808). Doom64EX : pas de plan lointain (`dglViewFrustum`). DZDoom,
    CE, Unseen Evil : 65 536, celui de GZDoom et d'UZDoom.
- **Ordre** : le flash d'écran est ajouté **avant** le brouillard (shader de la scène). Une
  surface lointaine dans le brouillard perd donc le flash, et le ciel (autre shader) n'a ni
  brouillard ni flash. UCZDoom l'ajoute aussi dans le shader, avant le brouillard, depuis
  l'étape 5.2b (en couche sur toute la vue de la 3.7c à la 5.2a).
- **RE** : brouillard matériel de la N64 (`128000 / (1000 − FogNear)`,
  `(128000 − 256 × FogNear) / (1000 − FogNear)`).
- **Doom64EX** : brouillard linéaire d'OpenGL de `5 / p` à `30 / p` (`p = (1000 − f) / 1000`) s'il
  est noir, exponentiel sinon.
- **DZDoom** : linéaire approché, 985 écrit en dur.
- **CE, Unseen Evil** : brouillards et shaders de GZDoom.

### Sols liquides (revérifiés) [Ghidra]
- Couche 1 : la texture du sol (après animation), opaque, décalée en X d'un compteur.
- Couche 2 : la texture suivante (numéro après animation + 1), à l'alpha 0xA0, décalée en Y du
  compteur en sens inverse.
- Avec `0x800`, les décalages du secteur s'ajoutent aux deux couches.
- Compteur : + 0x8000 par tic (0,5 unité), replié à 64 (`& 0x3fffff`), remis à 0 au chargement de la
  carte, gardé par les sauvegardes.
- RE : couches inversées. Doom64EX : ordre de RE (corrigé à l'étape 5.3 : sa liste est triée par
  numéro de texture décroissant, donc la texture + 1 est dessinée d'abord, opaque). DZDoom
  (`gl_flats.cpp`, LGPL) : le sol traité deux fois, la seconde à l'alpha 0,627 (0xA0). CE : un shader
  de matériau qui mêle les deux textures.
- Données : 283 secteurs dans 25 cartes.

### `cyclepalettes` [Ghidra] [données]
- IWAD : 8 animations, toutes sur des PNG 4 bits à plusieurs palettes de 16 couleurs (entrées
  `N × 16` du PLTE) :

  | Texture | Taille | Palettes | Animation |
  |---|---|---|---|
  | SPORTA | 64 × 64 | 9 | 9 images, vitesse 3 |
  | SMONF, C307B, CASFL98 | 64 × 64 | 5 | 5 images, aller-retour |
  | STRAKR, STRAKB, STRAKY | 16 × 128 | 5 | 5 images, aller-retour |
  | CTEL | 64 × 64 | 8 | 8 images, vitesse 3 |

- DOOM64RR : ses 8 animations sont là, mais 7 sont redéfinies plus loin dans le même lump en
  animations d'images (seul CASFL98 reste en palettes, voir l'étape 5.4).
- Kex : le numéro de l'image devient le numéro de palette de la texture (table par texture, lue
  au dessin), avec le même rythme que les autres animations.
- RE : `texture << 4 | palette`. Doom64EX : `GL_SetNewPalette`. DZDoom : rien (textures
  converties). UCZDoom : ces 8 animations étaient lues (1.3b) mais restaient fixes jusqu'à la 5.4.

### Transitions d'écran
- **Kex** : « fonte » rouge puis fondu à la sortie d'une carte, fondu seul ailleurs (corrigé à la phase 6 :
  l'analyse de la phase 5 ne les avait pas trouvés, ce sont deux états du jeu ; voir « Interface »).
- **RE** : « melt » teinté de rouge (`P_Stop`), puis fondu de 248 à 0 par pas de 8.
- **Doom64EX** : option `r_wipe` (`WIPE_MeltScreen`, `WIPE_FadeScreen`).
- **DZDoom** : `MapWipe Melt64` (`gl_wipe.cpp`, LGPL).
- **CE** : shader de post-traitement facultatif.
- Faites à l'étape 6.4a : voir « Étape 6.4a dans UCZDoom ».

### Comparaison

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Définition des ciels | SKYDEFS | 11 ciels écrits dans le code | SKYDEFS | MAPINFO + GLDEFS `skyconsole` | GLDEFS, shaders de matériau | ciels de GZDoom |
| Ciel d'une carte | dernier plafond qui a une entrée SKYDEFS ; seul ce numéro est du ciel | dernier plafond ≥ `F_SKYA` ; tout `F_SKY…` est du ciel | SKYDEFS | `sky1` du MAPINFO | idem | idem |
| Nuages | dégradé × 2, puis nuages × base à l'alpha 0x60, en perspective 74° | `couleur × texture + dégradé` | comme Kex (chemin simple) | d'après EX | shader | images |
| Éclairs | rouge et vert ± 8, saturés | rouge, vert, bleu + 17 | rouge et vert + 17 | d'après EX | shader | — |
| Feu | 16 niveaux, tic impair, `M_Random` | 8 bits, deux tampons | d'après RE | d'après EX | shader | images précalculées |
| Images | lignes 128 / 170 / 240 d'un écran de 240, 4 répétitions par tour | idem | idem, ou en dôme | idem | idem | — |
| Brouillard | `smoothstep` de Kex, profondeur / 3808 | brouillard matériel N64 | linéaire ou exponentiel d'OpenGL | linéaire approché | GZDoom | GZDoom |
| Flash et brouillard | flash avant le brouillard, pas sur le ciel | flash avant le brouillard, ciel compris | flash avant le brouillard, pas sur le ciel | additif, atténué par le brouillard | couches d'UZDoom sur toute la vue | couches d'UZDoom sur toute la vue |
| Sols liquides | sol opaque + texture suivante à 0xA0 | inversé | comme RE (corrigé à la 5.3) | comme RE | shader | shader |
| `cyclepalettes` | palette = image | `texture << 4 \| palette` | `GL_SetNewPalette` | — | animations | — |
| Transition de fin de carte | « fonte » puis fondu (corrigé à la phase 6) | « melt » puis fondu | option `r_wipe` | `Melt64` | shader facultatif | — |

### Étape 5.1a dans UCZDoom (15/12/2026)
- **SKYDEFS** (`d64_skydefs.cpp`) : lu comme Kex `140155910` (couleurs noires et opaques par défaut,
  `fogfactor` absent = 0, `backpic` pose le drapeau `0x8`, mots inconnus ignorés, même nom =
  remplacement). Un ciel dont la texture manque est seulement ignoré (Kex s'arrête :
  « W_GetNumForName: … not found! »).
- **Choix** (`doom64.cpp`, `d64_sky.cpp`) : dernier secteur dont le plafond a une entrée, comme
  `1401772d0` ; ce numéro seul reçoit la texture-repère `D64SKY` (le `skyflatname`), au plafond
  et au sol ; les autres `F_SKY…` sont des sols ordinaires ; numéro gardé par les sauvegardes,
  fondu remis à 0 au chargement d'une partie (`14018d260`).
- **Dessin** (`hw_d64sky.cpp`) : écran virtuel de 240 lignes, sans brouillard ni flash ; en fond
  de toute la vue avant le monde si une surface de ciel était visible à l'image précédente, et
  dans le portail de ciel d'UZDoom (qui marque le ciel comme vu). Le fond plein écran remplace le
  « vide » d'UZDoom, comme dans Kex. (Le portail est retiré avant la 5.3 : il cachait de la
  géométrie, voir « Correction avant la 5.3 ».)
- **`BLANK`** : n'est plus dessiné en noir sur les murs à une face (lecture fausse de la 2.2,
  corrigée par `140183ab0`).
- **Pas encore** : nuages et éclairs (5.1b), feu (5.1c) : ces ciels restent noirs ; l'image qui
  suit le chargement n'est pas sautée (sans effet visible).

### Étape 5.1a-bis dans UCZDoom (16/12/2026)
- Un sol ou un plafond `BLANK` n'a plus de texture (`D64_PlaneTexture`) : UZDoom ne le dessine pas
  et le ciel du fond se voit ; le 223 copie ce « sans texture ».
- Les sols et plafonds transparents des cartes Doom 64 passent dans la liste masquée d'UZDoom
  (`HWDrawInfo::AddFlat`, test alpha), comme ses sols 3D : leurs trous ne sont plus noirs.
- Les lettres du titre sont plus sombres dans Kex que chez nous : sans doute le brouillard (ciel
  `F_SKYG`, `fogfactor` 995, caméra à plus de 9 000 unités), à voir à l'étape 5.2.

### Étape 5.1b dans UCZDoom : nuages et éclairs (16/12/2026)
**Revérifié dans Kex** (décompilation, code machine, constantes lues dans l'exécutable) :
- `14018c0e0` / `14018c380` : quadrilatère construit en `(±225 × rapport, −160, 121)` et
  `(±225 × rapport, −300, 0)`, tourné par `Rz(π)` puis `Rx(−π/2)` (`14006ff80`, `14006fe70`),
  projeté en perspective 74°, proche 0,1, loin 1 000 (`1400706d0`). Vu par la caméra : bord proche
  à 160 unités devant et 121 au-dessus (haut de l'écran), bord lointain à 300 devant, sur
  l'horizon ; la moitié basse de l'écran reste noire. Les sommets de droite à l'écran portent `u0`,
  ceux de gauche `u0 + 1,125 × rapport` ; `v` va de `Y` (bord proche) à `Y + 2`.
- Passe 1 : dégradé sans texture, sans mélange, couleurs par sommet haut = haute × 2, bas =
  basse × 2 (octets qui débordent), interpolées en perspective. Passe 2 : CLOUD × base, alpha
  0x60, mélange `SRC_ALPHA` / `ONE_MINUS_SRC_ALPHA`.
- `u0 = 2 × (angle >> 19) / 8192 − X`, `X` et `Y` en 1 / 4 096 : à chaque tic où le ciel était
  vu, `X = (X − (viewcos >> 14)) & 0x3fff`, `Y = (Y + (viewsin >> 13)) & 0x3fff` (`viewsin` et
  `viewcos` tirés de la table `finesine` en `140669a70`, remplie au démarrage) ; jamais remis à 0.
- Éclairs `14018b9e0` (détail dans « Dessin du ciel ») : sons 81 / 82 = `SFX_113` / `SFX_114`,
  facteur de volume 1 (table `1403ec9f0`), joués sans origine ; le premier éclair consomme trois
  tirages de `M_Random` (son, un perdu, délai), les suivants un ; couleurs de travail remises à
  celles du ciel par `14018d260`.
**Fait** : `d64_sky.cpp` (défilement, éclairs, couleurs de travail dans le niveau), `hw_d64sky.cpp`
(dégradé par les plans de dégradé du shader d'UZDoom, interpolés au sommet comme la couleur par
sommet de Kex ; nuages en perspective), sons `doom64/sky/thunder1` / `thunder2`. Table `finesine`
recalculée par la formule de Doom (celle de Kex n'est pas dans le fichier).
**Filtrage du ciel** (vérifié après la comparaison de l'utilisateur sur MAP12 : nuages lisses dans
Kex, pixelisés chez nous) : les images du ciel sont chargées par `140184280(nom, 0, 1)` ; la
texture est créée par `140184340`, qui appelle `1400a23e0(…, 2 − (param_2 ≠ 0), param_3)` ; ce
mode est rangé dans la texture (`1400a0ca0`, `+0x40`). Le ciel reçoit le mode 2 (filtrage lissé),
les images nettes de l'intermission le mode 1. Le réglage `r_filtering` ne touche que le filtre
3 points du shader du monde : le ciel est toujours lissé. UCZDoom ajoute pour cela quatre modes
d'échantillonnage `CLAMP_LINEAR…` (OpenGL, Vulkan, GLES), utilisés par le ciel seulement.

### Étape 5.1c dans UCZDoom : ciel de feu (16/12/2026)
**Revérifié dans Kex** (décompilation, constantes lues dans l'exécutable) :
- `14018b360` (au chargement d'une carte ou d'une partie, par `14018d260`) : index de la palette du
  lump FIRE (PNG 8 bits de 64 × 64) décalés de 4 bits (16 niveaux) ; palette grise `i × 16`, opaque.
- `14018b5f0` (dans `P_Ticker`, quand le ciel était vu et que le temps de la carte, déjà augmenté
  de 1, est impair ; temps remis à 0 par `14017eb30`, gardé par les sauvegardes) : un tirage de
  `M_Random` donne une place `s` dans la table du hasard ; colonnes de gauche à droite, lignes 1 à
  63 de haut en bas : pixel nul → la ligne du dessus, même colonne, devient 0 ; sinon
  `r = table[s]`, `s += 2`, et la ligne du dessus reçoit, à la colonne `(x − (r & 3) + 1) & 63`,
  le niveau moins `r & 1`.
- `14018cc80` remplit chaque image une texture 64 × 64 avec la palette ; `14018c8d0` la dessine
  sur la moitié haute de l'écran (lignes 0 à 120 de 240), `u` de `−angle / 2^28` (16 répétitions
  par tour) sur `240 × rapport / 64`, `v` de 0,01 à 1, couleurs par sommet haute (en haut) et
  basse (ligne 120) du ciel (pas les couleurs de travail des éclairs), mélange `SRC_ALPHA`.
- Filtrage de la texture du feu : créée par un pointeur que je n'ai pas retrouvé ; lissée comme
  les autres images du ciel (à confirmer par la comparaison avec Kex).
**Fait** : feu dans `d64_sky.cpp` (lecture des index bruts du PNG par `M_ReadIDAT`), texture
procédurale `D64FIRE` (`d64_textures.cpp`), renvoyée à la carte graphique au début de chaque image
où le feu a bougé (`D64_RefreshSkyTextures`, `hw_entrypoint.cpp`), dessin dans `hw_d64sky.cpp`
(dégradé par les plans de dégradé du shader).

### Étape 5.2a dans UCZDoom : brouillard (16/12/2026)
**Revérifié dans Kex** : `14018a830` (formule ci-dessus, « Brouillard ») ; `14018a6d0`, qui reçoit
le drapeau `fadeinbackground`, règle seulement la taille de l'image de rendu (pas le brouillard).
Sur le titre, Kex ne dessine rien au-delà de son plan lointain (3 808) : les lettres sont donc
dans le brouillard du ciel `F_SKYG` (995, de 760 à 3 808), ce qui les assombrit (capture de
l'utilisateur).
**Fait** : `Level->Doom64FogNear` et `Doom64FogColor` calculés avec le ciel (`D64_ResetSky`) ;
`SetFog` (`hw_setcolor.cpp`) les applique à tout ce que la scène dessine dans une carte Doom 64,
même en pleine lumière (noir pour le rendu additif, comme UZDoom) ; mode de brouillard `-4` des
shaders OpenGL / Vulkan, variante `DEF_FOG_D64` de GLES ; le ciel reste sans brouillard. Un
`fogfactor` de 1 000 ou plus ne donne aucun brouillard.
**Complété le 31/12/2026** (sixième bogue de portage, voir le journal) : la limite de 3 808 manquait, et les
murs plus lointains étaient peints de la couleur du brouillard. `D64_FarClip` (`hw_d64sky.cpp`) donne la
limite à la vue (`mFarClip`), et le plan de coupe 0 de `main.vp`, sinon réservé aux portails, coupe là ; en
GLES, le test est dans `main.fp`. Le plan lointain d'UZDoom ne coupe rien : il est désactivé
(`SetDepthClamp`). Pas de limite avec `r_distance_cull_type 2`, le brouillard d'UZDoom, ni dans une vue
isométrique.

### Étape 5.2b dans UCZDoom : flash dans le shader, courbe N64 en option (16/12/2026)
**Revérifié dans Kex** :
- `doomSceneMain.shader` : `final.rgb += glow / 255`, `final *= couleur`, puis
  `final.rgb += out_flash.rgb`, puis le brouillard (`mix` vers sa couleur). Le flash ne touche
  pas l'alpha.
- La valeur du flash (`1405415b8`, choisie à chaque tic par `140197240`) est copiée dans les
  sommets :
  - des plaques (`140184e10`) ;
  - des murs (`1401854a0`) ;
  - des sols (`140186e40`) ;
  - des sprites (`14018fe90`) ;
  - de l'arme (`140191220`).
- Le laser de l'Unmaker (`14018e8d0`) remplit les sommets que `14018fe90` a déjà préparés avec le
  flash, sans toucher à ce champ : il reçoit donc le flash aussi.
- Le ciel (`14018cc80`, shader `doomSimpleNoAlpha` : `texture × couleur`) ne reçoit pas de flash,
  ni l'interface.
- Rien dans Kex pour une courbe de brouillard « N64 » : c'est une option d'UCZDoom, prise de RE.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Où le flash est ajouté | shader de la scène, après `× couleur`, avant le brouillard | combinateur (`G_CC_D64COMB08` : `× shade + ENVIRONMENT`), avant le brouillard du mélangeur | combinateur d'OpenGL (unité 2, `GL_ADD`), avant le brouillard d'OpenGL ; option `st_flashoverlay` : couche sur l'écran | shader, après la lumière ; le flash lui-même atténué par le brouillard (`uBlendMode` 1) | couches d'UZDoom par-dessus la vue (`GetBlend` des bonus) | couches d'UZDoom ; vert du BFG par `screen.Dim` |
| Ce qui le reçoit | murs, plaques, sols, sprites, laser, arme | murs, sols, sprites, arme, et le **ciel** (`COMB09` à `COMB14`) ; pas le laser (`COMB16`) | murs, sols, sprites, arme ; pas le ciel | murs, sols, sprites, décalques, arme (mode 2, sans brouillard) ; pas le ciel | toute la vue, ciel compris | toute la vue, ciel compris |
| Courbe du brouillard | `smoothstep` (étape 5.2a) | brouillard matériel : de `FogNear` à 1 000 sur la profondeur `z / w` de sa projection (8 à 3 808) | linéaire ou exponentiel d'OpenGL | linéaire approché | GZDoom | GZDoom |

- **Courbe N64** (RE `r_main.c`) : la projection `guFrustum(…, 8, 3808)` donne
  `z / w = 3816 / 3800 − 60928 / (3800 × profondeur)` ; le brouillard matériel
  (`128000 / (1000 − FogNear)`, `(128000 − 256 × FogNear) / (1000 − FogNear)`) vaut
  `(500 × z / w + 500 − FogNear) / (1000 − FogNear)`, borné à 0..1. Il commence à
  `60928 / (7616 − 7,6 × FogNear)` unités (469 pour 985, 296 pour 975, 1 128 pour 995) et devient
  plein à 3 808. La N64 le calcule par sommet ; UCZDoom le calcule par pixel.

**Fait** :
- `FRenderState::SetD64Flash` : une couleur par dessin (`uD64Flash`, à la place d'un des blocs de
  remplissage de `StreamData`, sans changer sa taille), ajoutée par `main.fp` (OpenGL, Vulkan,
  GLES) après la lumière et avant le brouillard, à 0 pour tout le reste.
- `D64_FlashColor` (`d64_colors.cpp`) : la couleur de `PlayerPawn.D64FlashColor`, calculée à chaque
  image pour la vue principale (`RenderViewpoint`, `D64SceneFlash`).
- Ce flash est posé :
  - par `SetFog` sur tout ce que la scène dessine (murs, plaques, sols, sprites, laser,
    décalques), sauf le rendu additif, qui l'ajouterait deux fois ;
  - par `DrawPSprite` sur l'arme.
- Remis à 0 :
  - pour le ciel (`D64_DrawSky`) ;
  - pour le 2D (`Draw2D`) ;
  - après la vue principale ;
  - pour les caméras-textures et l'image des sauvegardes.
- La couche 2D de la 3.7c ne sert plus qu'au rendu logiciel, qui n'a pas ce shader.
- Option `d64_n64fog` (0 par défaut) : la courbe N64 ci-dessus à la place de celle de Kex (mode de
  brouillard `-5`, variante `DEF_FOG_D64 2` en GLES), avec le même `fogfactor` et la même couleur.
  `d64_skydefs` affiche ses distances.

### Correction avant la 5.3 dans UCZDoom : le ciel ne cache plus la géométrie (16/12/2026)
**Signalé par l'utilisateur** (captures UCZDoom / Kex) :
- MAP01 : au départ, le rebord du trou du plafond est caché au-dessus des quatre plateformes
  volantes ;
- MAP09 : les quatre piliers du centre s'arrêtent à mi-hauteur ;
- MAP31 : le mur grillagé au bout du pont de poutres est coupé en haut et en bas.

Dans les trois cas, UCZDoom montrait le ciel à la place. Dans Kex, Doom64EX et sur la N64, on voit
toute la géométrie. La texture `BLANK` n'est pas en cause : MAP01 n'en a aucune.

**Revérifié dans Kex** :
- `R_Subsector` (`140182090`) : un sous-secteur parcouru dont le sol ou le plafond est le ciel
  (`sector + 8` / `+ 10` = texture du ciel) pose le drapeau `140669017`. Ce drapeau, remis à 0 avec
  la projection (`140189330`), décide si `14018cc80` dessine le fond. Rien d'autre ne dessine le ciel.
- `R_AddLine` (`140181e30`) : coupe par les angles, comme Doom64EX. Une ligne ne masque jamais ce
  qui est derrière elle quand :
  - elle porte `0x200` ou `0x400` ;
  - ou l'un des quatre plans (sols et plafonds des deux côtés) est le ciel.
  Sinon, elle masque si elle est à une face, ou fermée : sol et plafond arrière à la même hauteur,
  plafond arrière ≤ sol avant, ou sol arrière ≥ plafond avant. Les textures ne comptent pas.
- `1401854a0` (murs) :
  - section basse du sol arrière au sol avant ;
  - section haute du plafond avant au plafond arrière, sauf si les deux plafonds sont du ciel ;
  - aucune n'est coupée par l'autre plan du secteur avant.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Ciel | fond seulement ; dessiné si un sous-secteur parcouru a un sol ou un plafond de ciel (image suivante) ; aucune surface de ciel | fond ; `rendersky` si le plafond avant d'une ligne vue est du ciel (`R_AddLine`) | fond (`R_DrawSky`) ; `bRenderSky` posé par un sous-secteur à sol ou plafond de ciel | portails de ciel ; drapeau de secteur `sky_hack_console` (GEC) : murs de ciel aplatis | ciel d'UZDoom ; `noskywalls` posé ligne par ligne par son propre post-traitement (265 lignes) | cartes de Doom II : sans objet |
| Murs | jamais coupés ; pas de section haute entre deux plafonds de ciel | jamais coupés ; pas de section haute si le plafond arrière est du ciel (`R_WallPrep`) | comme Kex (`R_GenerateLowerSegPlane`, `R_GenerateUpperSegPlane`) | coupés comme dans GZDoom, sauf entre deux secteurs `sky_hack_console` | `drawfullheight` sur toutes les lignes | sans objet |
| Occlusion | rien avec `0x200` / `0x400` ou un plan de ciel ; sinon ligne fermée | `0x200` / `0x400`, puis ligne fermée, sans règle du ciel | comme Kex (`R_AddClipLine`) | règle de GZDoom + drapeau de ligne `no_occlusion` (GEC) | règle d'UZDoom | sans objet |

Sur les 40 cartes :
- 1 344 côtés (27 cartes) ont une section qui dépasse le plafond ou le sol avant ;
- 611 lignes fermées touchent un ciel ;
- 95 lignes à une face portent `0x200` ou `0x400` (MAP02, MAP10, MAP20, MAP22, MAP24, MAP28,
  MAP33).

Aucun milieu masqué n'a de section haute ou basse `BLANK` : la hauteur du milieu masqué d'UZDoom
donne le même résultat que Kex.

**Ce qui cachait la géométrie dans UCZDoom** :
- les murs de ciel d'UZDoom (`SkyNormal`, `SkyTop`, `SkyBottom`, jusqu'à ± 32 768), dessinés
  comme des portails qui masquent ce qui est derrière eux. Dans MAP01, les lignes 408 à 417
  (secteur 79, ciel à 192 / plateforme 80, à 176) en dressaient un au-dessus des plateformes ;
- les sections coupées au plafond ou au sol avant. Dans MAP09, les piliers (secteur 24, fermé à
  520) étaient coupés à 256, le plafond de ciel de la cour.

**Fait** :
- `HWWall::SkyPlane` (`hw_sky.cpp`) ne crée plus de portail pour un plan de ciel d'une carte
  Doom 64 : le ciel n'est plus que le fond de la 5.1a.
- `HWDrawInfo::DoSubsector` (`hw_bsp.cpp`) pose `Doom64SkyVisible` comme `140182090`. Le crochet du
  portail de ciel (`hw_skyportal.cpp`) est retiré.
- `D64_TranslateLineFlags` pose `ML_DRAWFULLHEIGHT` sur toutes les lignes : sections à pleine
  hauteur.
- `D64_CheckClip` (`hw_fakeflat.cpp`) applique la règle de `140181e30` : `hw_CheckClip` l'appelle
  pour une carte Doom 64, et une ligne à une face `0x200` / `0x400` ne masque plus rien
  (`HWDrawInfo::AddLine`).

**Test de l'utilisateur** (16/12/2026) : MAP01, MAP09 et MAP31 comme dans Kex. Sur MAP31, le ciel
coupe le haut de deux poutres volantes. La capture de Kex au même endroit montre le même défaut :
c'est le comportement de Kex, gardé.

**Suite oubliée, corrigée le 01/01/2027** : les murs de ciel d'UZDoom cachaient aussi ce qu'il dessine
en trop derrière un mur. Sans eux, des plafonds entiers dépassaient dans le ciel (MAP17, MAP37). Voir
« Ce que la vue atteint ».

### Étape 5.3 dans UCZDoom : sols liquides, textures des sols sur 64 unités (17/12/2026)
**Revérifié dans Kex** (`140186e40`, dessin des sols et plafonds d'un sous-secteur) :
- couche 1 : la texture du sol après animation (`DAT_1406692f8`), opaque (alpha 0xFF), `u + compteur`
  (en 1/64) ;
- couche 2 : l'entrée suivante de la liste (`DAT_140669300 + 1 + image courante`), donc l'image
  courante + 1, sans nouvelle animation ; même palette que le sol ; alpha 0xA0 ; `v − compteur` ;
- avec `0x800`, les décalages du secteur (`+0x20`, `+0x24`) s'ajoutent aux deux couches ;
- pas de couche 2 sur un sol de ciel (le sol de ciel n'est pas dessiné du tout) ;
- compteur `DAT_1406690d4` : `+ 0x8000 & 0x3fffff` à la fin de `P_UpdateSpecials` (`14017d950`),
  remis à 0 par `P_SpawnSpecials` (`14017e3c0`), sauvegardé ; lu tel quel au dessin, sans
  interpolation (Kex a `cl_interpolation`, mais pas pour ce compteur) ;
- **textures des sols et plafonds** : `u = x / 64`, `v = −y / 64` (en répétitions), que le shader
  multiplie par la taille de la texture (attribut 4 de `doomSceneMain`). Une texture couvre donc
  toujours 64 × 64 unités, même en 128 × 128 ou 16 × 128. Plafonds : même calcul (`+0x98`, `0x400`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Couche opaque | le sol, X + compteur | la texture + 1, X + compteur (ou les décalages du secteur à la place) | la texture + 1 (tri décroissant des numéros), X + compteur | la texture + 1, X + compteur | le sol, X (shader de matériau) | une seule texture qui défile (`liquid.fp`) |
| Couche à 0xA0 | la texture + 1, Y − compteur | le sol, à 160 | le sol, Y − compteur | le sol, relevé de 0,5 | la texture suivante, mêlée à 0,627 dans le shader | — |
| Compteur | + 0,5 / tic, repli à 64, sauvegardé | + 0,5 / tic | + 0,5 / tic, remis à 0 | + 0,5 / tic | temps en secondes | temps |
| Taille des textures | 64 × 64 unités, quelle que soit la texture | 64 × 64 (N64) | taille de la texture | taille de la texture | taille de la texture | taille de la texture |

Données :
- IWAD : 283 secteurs liquides dans 25 cartes (BLOODA 121, WATERA 86, SLIMEA 59, SLUDGEA 7…), 34
  avec `0x800` (fleuve de sang de MAP17). La texture suivante est toujours 64 × 64, sauf C53 → C54
  (16 × 128, MAP23, deux secteurs de 8 × 8 unités). Tous les autres sols et plafonds sont en 64 × 64.
- DOOM64RR : 876 secteurs liquides dans 46 cartes (BLOODA1A → BLOODA1B, WATERA1 → WATERB2… en
  128 × 128) et environ 2 000 sols et plafonds en 128 × 128 ou 256 × 256.

**Fait** :
- `D64_UpdateLiquids` (`d64_scroll.cpp`, appelée après `P_UpdateSpecials`), remise à 0 dans
  `D64_SpawnScrollers`, sauvegarde dans `D64_SerializeLevel` ; commande `d64_liquid`.
- `HWFlat::ProcessSector` (`hw_flats.cpp`) : couche 1 = le sol ; couche 2 = l'entrée suivante de
  `Doom64Textures` après l'image courante, alpha × 160 / 255, dans la liste translucide des plans.
- `HWFlat::DrawFlat` : pour une carte Doom 64, `D64_FlatTexturePlane` règle l'échelle (taille / 64,
  une texture par 64 unités) et ajoute le compteur (X couche 1, − Y couche 2) ; la couche 2 est
  avancée d'un rien dans la profondeur (`SetDepthBias`) pour passer devant la couche 1.
- Choix de l'utilisateur : la règle des 64 unités vaut pour tous les sols et plafonds Doom 64.

### Étape 5.4 dans UCZDoom : palettes animées (`cyclepalettes`), animations en tics de jeu (18/12/2026)
**Revérifié dans Kex** :
- **Lecture** (`140157c80`) : un seul lump `ANIMDEFS`, le dernier chargé. Les définitions vont dans
  une table par nom (`140158af0`, noms comparés à la casse près) : une définition du même nom
  remplace la précédente.
- **Départ** (`14017a470`, au chargement de la carte, partie sauvegardée comprise) : image −1,
  prochain pas au tic 0, pas de pause, en avant. Les tables d'images (`DAT_1406692f8`) et de
  palettes (`DAT_140669308`) ne sont pas remises à zéro : elles gardent la dernière image de la
  carte précédente jusqu'au premier pas.
- **Chaque tic** (`14017d950`, avant `leveltime + 1` dans `P_Ticker`) :
  - une pause en cours décompte d'abord ;
  - sinon, si le prochain pas est passé (`prochain < leveltime`) : `prochain = leveltime + speed`,
    image ± 1, puis `image[pic] = pic + n°`, ou avec `cyclepalettes` (octet `+0x19` de la
    définition) `palette[pic] = n°` ;
  - à la dernière image (`frames − 1` en avant, 0 en arrière) : pause `restartdelay`, puis
    demi-tour (`rewind`) ou image −1.
- **Temps** : `leveltime` (`14075b1f0`), remis à 0 à chaque carte, + 1 par tic de jeu, gardé par
  les sauvegardes. Il ne bouge ni en pause ni dans les menus.
- **Dessin** (`1401854a0` murs et plaques, `140186e40` sols) : la texture `image[pic]` avec la
  palette `palette[pic]`, toutes deux lues sur le numéro d'origine (`140183d30`). La seconde couche
  d'un sol liquide prend la palette du sol.
- **Palette n d'une image** (`1401825d0`, libpng) :
  - PNG 4 bits : les entrées `16n` à `16n + 15` du PLTE remplacent les 16 premières ; rien ne
    change si le PLTE n'a pas plus de `16n` entrées ;
  - PNG 8 bits, n de 1 à 15 : le lump `PAL` + les 4 premières lettres du lump de l'image + n
    (`PALSPOR1`) s'il existe, dont les 768 octets remplacent les couleurs. Sinon les entrées `16n` à
    `16n + 15` remplacent les 16 premières, sans contrôle : au-delà du PLTE, elles sont noires (la
    palette de libpng a 256 entrées mises à zéro). Un nom de plus de 8 caractères (n ≥ 10) n'est
    jamais trouvé ;
  - la transparence (`tRNS`) ne change pas ;
  - n = 16 donne la silhouette « nightmare » ; au-delà, `140183ab0` ne donne aucune texture.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Palette animée | image n = palette n de la texture, lue au dessin | `textures[pic] = (lump << 4) \| n`, palette n de la texture dans la ROM (`(texture & 15) << 5`) | `palettetranslation[pic] = n`, texture rechargée pour chaque palette (`GL_SetNewPalette`) | images précalculées à part (`SPORTAB` à `SPORTAI`…) dans son `DOOM64.pk3`, ANIMDEFS de ZDoom | images précalculées à part (`SPORT1`…, reprises de Retribution), ANIMDEFS de GZDoom | textures fixes, une seule image |
| Palette n, PNG 4 bits | entrées `16n` à `16n + 15`, rien si le PLTE est trop court | palettes de la ROM | entrées `16n` à `16n + 15`, sans contrôle | — | — | — |
| Palette n, PNG 8 bits | lump `PAL…n`, sinon entrées `16n` à `16n + 15` | — | lump `PAL…n`, sinon une palette de 16 couleurs | — | — | — |
| Rythme | tics de la carte : un pas toutes les speed + 1, pause `restartdelay`, remis à 0 au chargement, arrêté en pause | `!(gametic & speed)` (masque), pause `delay` | comme Kex (`leveltime`) | durées en tics (C307B : 50 au lieu de 51) | durées converties à 35 Hz | — |
| Plusieurs définitions | dernier lump ; même nom = remplacement | table écrite dans le code | dernier lump ; les doublons tournent tous les deux | — | — | — |

Données :
- IWAD : 8 animations en palettes, toutes en PNG 4 bits dont le PLTE a autant de palettes que
  d'images : SPORTA (9), CTEL (8), SMONF, STRAKR, STRAKB, STRAKY, C307B, CASFL98 (5). Utilisées
  dans 30 cartes ; SPORTA (téléporteurs) et STRAKB dès MAP01, CTEL dans 16 cartes. Aucun sol
  liquide ne les utilise. Aucun PNG 4 bits de l'IWAD n'a un PLTE qui ne soit pas un multiple de 16.
- DOOM64RR : son ANIMDEFS reprend les 15 animations de l'IWAD, puis redéfinit SPORTA, SMONF,
  STRAKR, STRAKB, STRAKY, C307B et CTEL en animations d'images (ses propres textures, dont 5 en PNG
  8 bits). Dans Kex, ces secondes définitions remplacent les premières : seul CASFL98 (PNG 4 bits,
  5 palettes) change de palette. 76 animations au total. Un sol liquide de MAP53 est en CASFL98 :
  sa seconde couche, CASFL99, n'a qu'une palette.

**Fait** :
- Animations Doom 64 en tics de jeu, hors des animations d'UZDoom (qui suivent le temps réel) :
  `ResetDoom64Animations` au chargement de la carte (`doom64.cpp`, partie sauvegardée comprise) et
  `TickDoom64Animations` à chaque tic, avec `P_UpdateSpecials` (`p_tick.cpp`). La règle de Kex est
  reprise telle quelle (état image / prochain pas / pause / sens). Différence : au premier tic
  d'une carte, UCZDoom montre l'image 0 au lieu de la dernière image de la carte précédente.
- `cyclepalettes` : au démarrage, chaque palette qui change l'image devient une texture à part
  (`D64_PaletteImage`, `d64_sprites.cpp`, règle de `1401825d0` ci-dessus), sans nom recherchable ;
  l'animation passe d'une palette à l'autre. `Doom64Textures.AddAlias` rattache ces textures à leur
  entrée (sols liquides : l'entrée suivante).
- Un seul ANIMDEFS au format de Kex est lu, le dernier ; même nom = remplacement. Les ANIMDEFS au
  format d'UZDoom sont tous lus, comme avant.
- Précache : toutes les images de ces animations (`MarkDoom64AnimationFrames`).
- Pas fait (aucun cas dans l'IWAD ni dans DOOM64RR) : la seconde couche d'un sol liquide garde la
  palette 0 de l'entrée suivante au lieu de prendre la palette du sol ; palettes 16 et plus.
- `d64_animations` affiche l'image, le sens et la pause de chaque animation.

### Correction avant la 5.5 dans UCZDoom : les grilles des sections haute et basse (18/12/2026)
**Signalé par l'utilisateur** (captures UCZDoom, Doom Builder 64 et Kex) : MAP17, porte à grille
de la ligne 1101 (`C101`, entre deux `C97` en miroir ; porte split 117, clé bleue). Dans
UCZDoom, les trous de la grille sont noirs ; dans Kex, Doom64EX et sur la N64, on voit la cage
et le monstre derrière.

**Vérifié dans Kex** (`1401854a0`, dessin des murs) :
- La section haute et la section basse sont chargées « opaques » : `140183d30` → `140183ab0`, qui
  appelle `1400973d0` sur l'image décodée (sauf pour `BLANK`). `1400973d0` met l'alpha de chaque
  pixel à 255 : un trou garde la couleur de son entrée de palette (noire dans DOOM64.WAD).
- Elles gardent leur transparence quand la ligne a DRAWMASKED (`0x200`), ou quand le milieu du côté
  dessiné est `BLANK`. Le milieu ne doit pas être l'entrée 0 (`?`) : un côté sans milieu (« - »)
  reste opaque.
- Le milieu d'une ligne à deux faces n'est dessiné qu'avec DRAWMASKED et garde toujours sa
  transparence. Le milieu d'une ligne à une face est opaque. UZDoom faisait déjà les deux.
- Le shader de la scène (`doomSceneMain.shader`) ne rejette aucun pixel : l'alpha est mélangé,
  sans tampon de profondeur, dans l'ordre de dessin.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Trous des sections haute et basse | gardés avec DRAWMASKED ou un milieu `BLANK` (sauf `?`) ; sinon opaques, couleur de la palette | toujours transparents : tous les murs en `G_RM_TEX_EDGE2` (`r_phase3.c`) | toujours transparents : test alpha pour tous les murs (`r_scene.cc`) | toujours transparents : `NoAlphaMask` dans son MAPINFO Doom 64 (test alpha des murs pleins, `gl_scene.cpp`) ; ses lignes UDMF portent aussi `enablealphatest` | ses lignes portent `user_enablealphatest`, qu'UZDoom ne lit pas ; son shader `64.fp` ne rejette pas les trous (non lancé) | cartes de Doom II : sans objet |
| Pixels à moitié transparents (textures de mods) | mélangés | sans objet (textures de la N64) | non vérifié | non vérifié | sans objet | sans objet |

**Données** :
- IWAD : 21 sections hautes gardent leurs trous dans Kex. Ce sont toutes des grilles de porte :
  MAP10 (8, `C88`), MAP16 (3, `C97` / `C101`), MAP17 (10, `C97` / `C101`). Aucune section basse.
- 149 autres sections à trous restent opaques dans Kex, par exemple `C47` en bas dans MAP09 et
  MAP14, ou `C88` en haut dans MAP17 (lignes 1067, 1072). La N64 et Doom64EX y montrent des
  trous ; on suit Kex.
- DOOM64RR : 857 sections gardent leur transparence (803 hautes, 54 basses, 33 cartes), dont
  500 avec des pixels à moitié transparents (textures RVBA, dont les vitres `GLASS…`) ; 39 restent
  opaques.

**Fait** :
- `D64_SectionKeepsAlpha` (`hw_walls.cpp`) applique la règle de Kex. `HWWall::PutWall` pose alors
  `HWF_D64MASKED` sur la section haute ou basse.
- `HWDrawInfo::AddWall` (`hw_drawlistadd.cpp`) range ces sections avec les murs masqués (test
  alpha), comme un milieu masqué. Une texture à moitié transparente est mélangée dans la passe
  translucide, comme Kex la mélange.
- Les sections opaques de Kex ne changent pas : UZDoom les dessinait déjà opaques.

### Étape 5.5 dans UCZDoom : filtre 3 points de la N64 (18/12/2026)
Demande de l'utilisateur : « vas-y lance étape 5.5 ». Réglage par défaut choisi par l'utilisateur :
« Activé comme Kex ».

**Vérifié dans Kex** [Ghidra] [données] :
- `r_filtering` (défaut 1, enregistrée en `140032e20`) a pour rappel `140187f30`. Ce rappel range
  dans `140541518` le shader `progs/doomSceneFilter` (objet `140542500`, chargé par `140032580`)
  si la valeur est vraie, sinon `progs/doomSceneNoFilter` (objet `1405423f0`, `140032660`). Le lien
  que l'étape 0.6 avait déduit des noms est confirmé.
- La scène (`140189cc0`, appelée par `14018a830`) dessine avec ce shader : murs (`1401854a0`),
  sols et plafonds (`140186e40`), plaques d'interrupteur (`140184e10`), sprites (`14018fe90`). La
  carte automatique l'utilise aussi (`140136700`, `14013fbb0`, phase 6).
- L'arme (`140191220`) est dessinée par `140191d20`, qui lie toujours `doomSceneNoFilter`
  (`140542418` = objet `1405423f0` + `0x28`) : **l'arme n'est jamais filtrée**.
- Le ciel a ses propres images lissées (mode 2, étape 5.1b). Le HUD n'est pas filtré
  (`st_hudlinearfilter` 0).
- Shader (`doomSceneMain.shader` avec `USE_FILTERING`, GPL v2+) :
  - la coordonnée est repliée en miroir si besoin, puis reculée de 0,75 texel ;
  - quatre texels sont lus au niveau 0 (le point, à droite, en bas, en diagonale), chacun replié ;
  - trois d'entre eux sont mélangés, ceux du triangle qui contient le point (`fx + fy < 1` ou non).
  - Sans filtre : texel au plus proche, après un recul de 0,25 texel.
- Les texels transparents gardent la couleur de leur palette, et le filtre la mélange :
  - DOOM64.WAD : noire pour les 18 textures à trous et pour 944 des 947 sprites (les 3 autres sont
    gris très foncé, 12 à 15) ;
  - DOOM64RR : noire pour 97 % des pixels transparents des images RVBA (566 images entièrement
    noires sur 760) et pour 270 entrées de palette sur 277.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Filtre des murs, sols et sprites | 3 points de la N64 dans le shader ; `r_filtering`, **activé par défaut** (`140187f30`) | 3 points du RDP (`G_TF_BILERP`, `i_main.c`), toujours, sauf la triche [GEC] `CF_FILTER` | bilinéaire d'OpenGL par défaut (`r_filter` 0, `gl_main.cc`), ou au plus proche | filtres de GZDoom ; son `doom64.ini` met `gl_texture_filter=2` (bilinéaire) ; pas de 3 points | 3 points tiré de mupen64plus-libretro (`shaders/64.fp`), réglage `ce_filter`, **désactivé par défaut** | pas de 3 points ; bilinéaire sur des images de menu (`shaders/d64ue/bilinear.fp`) |
| Arme | jamais filtrée (`140191d20`) | filtrée comme le reste | comme le monde | comme le monde | non vérifié | sans objet |
| Position du point lu | −0,75 texel avec le filtre, −0,25 sans | matériel de la N64 | — | — | −0,5 texel | — |
| Texels transparents | couleur de la palette (noire), mélangée par le filtre | palette | non vérifié | non vérifié | non vérifié | sans objet |

**Fait** :
- Réglage `d64_filtering` (défaut 1, enregistré, `hw_setcolor.cpp`), nommé d'après `r_filtering`.
  À 0, UZDoom reprend son propre filtrage (`gl_texture_filter`).
- Drapeau de texture `TEXF_D64Filter` (`0x800000`, `textures.h`), posé par
  `FRenderState::SetD64Filter` :
  - `SetFog` le pose pour chaque surface d'une carte Doom 64 (murs, sols, plafonds, plaques,
    sprites, laser) ;
  - l'arme (`hw_weapon.cpp`), le ciel (`hw_d64sky.cpp`), le 2D (`hw_draw2d.cpp`) et la fin de la
    scène (`hw_entrypoint.cpp`) le retirent.
- Shader : `d64Filter3Point` dans `getTexel`, avec l'algorithme de Kex (attribution Samuel
  Villarreal, GPL v2+) :
  - `main.fp` pour OpenGL et Vulkan ;
  - `shaders_gles/glsl/main.fp` pour GLES (variante `DEF_TEXTURE_FLAGS & 0x80`, bit 30 de la clé
    des variantes).
  - Les texels sont lus en leur centre par `textureLod(…, 0)` : l'échantillonneur d'UZDoom garde la
    répétition ou le blocage aux bords, sans mipmap. Un filtrage linéaire de la carte graphique
    (`gl_texture_filter` 4) change le résultat de 1 ou 2 / 255 au plus.
  - Un texel d'alpha 0 est lu noir, la couleur de Kex. UZDoom le recolore avec ses voisins
    (`FTexture::SmoothEdges`).
- GLES en GLSL 1.00 (vrais appareils GLES 2, sans `textureSize` ni `textureLod`) : pas de filtre.

**Écarts restants (notés)** :
- Kex mélange l'alpha des bords (pas de tampon de profondeur). UZDoom gardait son test alpha sur
  les sprites et les grilles : bords nets au seuil de 0,5. Les sprites sont mélangés depuis
  l'étape 5.6, les grilles depuis la correction avant la phase 6.
- Sans filtre, Kex lit le texel au plus proche après un recul d'un quart de texel. UCZDoom garde
  son propre filtrage (`d64_filtering 0`) : écart d'un quart de texel, invisible. Pour l'arme, jamais
  filtrée, cela faisait un pixel sur un écran de 1920 × 1080 : corrigé le 01/01/2027
  (`HUDSprite::GetWeaponRect`).
- Kex coupe net le bord d'un objet dont l'image est pleine jusqu'au bord (vu de près sur la boîte de
  munitions du départ de MAP01). UZDoom ajoute un bord transparent à chaque image d'objet : le filtre
  y adoucit les quatre côtés.
- Kex tronque vers 0 un indice de texel négatif (`GetRemappedCoordinates`) ; UCZDoom répète
  normalement la texture.
- La silhouette verte des objets nightmare est calculée après le filtre ; Kex filtre la palette 16
  déjà appliquée. Léger écart sur les bords.
- Avec une texture agrandie par UZDoom (`gl_texture_hqresizemode`), le filtre porte sur les texels
  agrandis.

### Étape 5.6 dans UCZDoom : sprites mélangés comme Kex (18/12/2026)
Demande de l'utilisateur : « Lancer la 5.6 ». Après la comparaison, il a choisi seulement « Bords
des sprites » (ni les grilles, ni les sprites non coupés par les murs).

**Vérifié dans Kex** [Ghidra] :
- Table des états de rendu GL (`kexRHIStateGL::vftable`, script `DumpKexRefs.java`) : `+0x40`
  mélange (`GL_BLEND`, `1400cdbd0`), `+0x48` test de profondeur (`GL_DEPTH_TEST`, `1400cdc20`),
  `+0x50` fonction de profondeur, `+0x58` fonction de mélange, `+0x60` / `+0x68` faces cachées,
  `+0x70` mode des polygones, `+0x78` écriture de profondeur (`glDepthMask`, `1400cdef0`).
- La scène (`140189cc0`) et l'arme (`140191d20`) : faces arrière cachées, mélange activé
  (`SRC_ALPHA`, `ONE_MINUS_SRC_ALPHA`), puis `1400530d0` : **test et écriture de profondeur
  coupés**. Tout est dessiné en un seul appel, dans l'ordre des sommets ; le shader ne rejette
  aucun pixel.
- Ordre (`140189950`) : sous-secteurs visibles de l'arrière vers l'avant ; dans chacun, les murs
  (`1401854a0`), les sols et plafonds (`140186e40`), puis ses sprites triés par distance (`qsort`),
  sans l'objet du joueur.
- Sprites (`14018e2d0`) : objets du secteur dont le sous-secteur est celui-ci, visibles (alpha non
  nul, dans le champ de vue). Avec `r_clipallspritetypes` (défaut 1 : tous les objets, sinon
  seulement les cadavres et les objets touchables) :
  - `r_clipspritefragments` à 1 (défaut) : `14018dd80` ajoute le sprite à chaque sous-secteur
    visible que sa boîte touche ; `14018eec0` découpe le sprite par les arêtes du sous-secteur
    (lump LEAFS), sauf les arêtes d'un mur à une face : le sprite y passe devant le mur ;
  - à 0 : le sprite entier va dans le plus proche de trois sous-secteurs (son centre et ses deux
    bords), comme RE.
- Conséquences visibles : les bords d'un sprite, adoucis par le filtre 3 points, se mélangent au
  décor avec la frange sombre des texels transparents (noirs) ; un sprite n'est jamais coupé par
  le sol, le plafond ou un mur à une face de son sous-secteur.
- Objets placés au-dessus du plafond : ramenés dessous dès le premier tic (`140153bb0`), voir
  « Objets suspendus ».

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Profondeur | aucune : ordre de dessin par sous-secteur (`1400530d0`, `140189950`) | aucune : même ordre (`R_RenderAll`, `R_RenderWorld`) | tampon de profondeur ; sprites après le monde, triés par distance (`r_scene.cc`, `r_drawlist.cc`) | tampon de GZDoom | celui d'UZDoom | celui de GZDoom |
| Bords des sprites | mélangés, aucun pixel rejeté | mélangés (`G_RM_XLU_SURF2_CLAMP`, `r_phase3.c`) | mélangés, test alpha à 0,01 (`ALPHACLEARGLOBAL`) | test alpha 0,5 (`doom64.ini` : `gl_sprite_blend=false`) | test alpha d'UZDoom (0,5) ; shader `64.fp` sur les sprites | test alpha de GZDoom |
| Sprite qui dépasse dans un mur | fragments par sous-secteur ; jamais coupé par un mur à une face | entier, dans le plus proche de trois sous-secteurs (cadavres et objets touchables, `R_AddSprite`) | coupé par la profondeur | coupé | coupé | coupé |
| Sprite qui dépasse du sol ou du plafond | jamais coupé | jamais coupé | coupé | coupé (`gl_spriteclip=0`) | rapproché de la caméra (`gl_spriteclip -1` d'UZDoom) | idem |
| Objet né au-dessus du plafond | ramené dessous au premier tic (`140153bb0`) | idem (`P_ZMovement`) | — | — | — | — |

**Fait** :
- Réglage `d64_spriteblend` (défaut 1, enregistré, `hw_sprites.cpp`). Kex n'a pas de réglage : il
  mélange toujours. Le nom suit `gl_sprite_blend` d'UZDoom.
- `HWSprite::Process` : sur une carte Doom 64, un sprite face à la caméra de style normal ou
  translucide (`SRC_ALPHA` / `ONE_MINUS_SRC_ALPHA`) est mélangé sans test alpha
  (`STYLEHW_NoAlphaTest`) et rangé avec les objets translucides, triés par UZDoom. Les modèles,
  les sprites plats ou muraux et les autres styles gardent les règles d'UZDoom.
- Aucun shader changé : OpenGL, Vulkan et GLES suivent le même chemin.

**Écarts restants (notés)** :
- UZDoom garde son tampon de profondeur : un sprite qui dépasse dans un mur reste coupé ; un sprite
  qui dépasse du sol ou du plafond est rapproché de la caméra par `gl_spriteclip -1`, dans des
  limites. Option « sprites devant les murs » écartée par l'utilisateur (risque près des angles).
- Les grilles (milieux masqués, sections et sols à trous) gardaient le test alpha à 0,5 (choix de
  l'utilisateur à la 5.6) : mélangées depuis la correction avant la phase 6 (ci-dessous).
- Les sprites mélangés n'écrivent plus la profondeur, comme les objets translucides d'UZDoom : leur
  ordre entre eux et avec l'eau ou les murs translucides vient du tri d'UZDoom.

### Correction avant la phase 6 dans UCZDoom : grilles mélangées comme Kex (18/12/2026)
L'utilisateur a comparé la cage du zombie de MAP01 (captures) : dans Kex, les barreaux sont plus
épais, bordés d'un dégradé sombre et doux ; dans UCZDoom, ils étaient fins, aux bords nets.

**Cause** : Kex dessine les grilles comme le reste de la scène, sans test alpha (`1400530d0`,
`140189cc0`) ; les milieux masqués et les sols gardent leur alpha (`140183d30`, `140186e40`, voir
« Correction avant la 5.5 »). Leurs texels transparents sont noirs : le filtre 3 points mêle ce noir
au bord des barreaux, qui s'épaississent d'un dégradé sombre. UZDoom coupait tout ce qui est sous
0,5 (`gl_mask_threshold`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Bords des grilles (murs et sols à trous) | mélangés, aucun pixel rejeté | couverture tirée de l'alpha (`G_RM_TEX_EDGE2`, `r_phase3.c`) : bords nets | test alpha à 0,01 (`ALPHACLEARGLOBAL`, `gl_main.cc`) : presque tout le bord gardé | test alpha à 0,5 (`gl_mask_threshold` de `doom64.ini`) | test alpha d'UZDoom (0,5) | test alpha de GZDoom (0,5) |

**Fait** :
- Réglage `d64_maskblend` (défaut 1, enregistré, `hw_walls.cpp`), à côté de `d64_spriteblend`.
- `HWWall::PutWall` : sur une carte Doom 64, un milieu masqué ou une section à trous
  (`HWF_D64MASKED`) dont la texture a des trous passe dans la liste translucide, style
  `STYLE_Translucent`, drapeau `HWF_D64BLEND` ; `RenderTranslucentWall` le dessine sans test alpha.
- `HWDrawInfo::AddFlat` : un sol ou un plafond à trous d'une carte Doom 64 va dans la liste
  translucide avec `HWFlat::d64blend` ; `DrawFlat` le dessine sans test alpha.
- Filtre, miroirs, couleurs et brouillard restent ceux des murs (`RenderTexturedWall`).

**Écart restant (noté)** : comme les sprites, ces grilles n'écrivent plus la profondeur ; leur
ordre avec les sprites, l'eau et les autres objets translucides vient du tri d'UZDoom.

### Correction avant la phase 6 dans UCZDoom : sons de douleur et de mort du joueur (18/12/2026)
L'utilisateur a constaté que le joueur ne criait ni quand il était blessé (monstres, sols qui
blessent) ni quand il mourait, alors qu'il le fait dans Kex, sur la N64 et dans Doom64EX.

**Vérifié dans Kex** [Ghidra] :
- `P_DamageMobj` (`14015ec10`) ne joue aucun son pour le joueur : seulement la vibration de
  manette `tactile/SFX_052.bnvib` (nom du lump du son 20). `P_KillMobj` (`14015ea20`) non plus.
- Les sons viennent des états du joueur (table identique à RE) : douleur (chance 255) 4 tics, puis
  `A_Pain` → son 20 (`SFX_052`) ; mort 10 tics (moins 0 ou 1 tic au hasard dans `P_KillMobj`), puis
  `A_Scream` → son 39 (`SFX_071`), quelle que soit la santé ; gibs (santé sous − 100, la santé de
  départ) 5 tics, puis `A_XScream` → son 23 (`SFX_055`). Facteurs de volume : 0,901 (20), 1 (39),
  1 (23).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Douleur | `A_Pain` de l'état de douleur, son 20 | `sfx_plrpain` à chaque dégât dans `P_DamageMobj`, et `A_Pain` | `A_Pain` de l'état de douleur | `*pain100` (+ `$playersounddup`) | `*pain100` à `*pain25` | `*pain100` (+ doublons) |
| Mort | `A_Scream` (son 39) ; gibs sous − 100 | `sfx_plrdie` dans `P_KillMobj`, ou `sfx_slop` et gibs forcés sous − 50 ; `A_Scream` | `A_PlayerScream` : toujours `sfx_plrdie` | `*death`, `*xdeath` (même son) | `*death`, `*xdeath` | `*death` |
| Gibs | `A_XScream` (son 23) | `A_XScream` (`sfx_slop`) | idem | `*gibbed` | `*gibbed` | `*gibbed` |

**Cause dans UCZDoom** : le joueur Doom 64 (états hérités de `DoomPlayer`) cherche ses sons de
joueur : `*pain100` à `*pain25` selon la santé (`A_Pain`), `*death` ou `*xdeath` à − 50 ou moins
(`A_PlayerScream`), `*gibbed` (`A_XScream`). Le SNDINFO de Doom, lu avant celui de Doom 64, les
associe à des lumps absents de DOOM64.WAD : rien n'était joué.

**Fait** : `filter/doom64/sndinfo.txt` : `$playersound` `*pain100` → `SFX_052` (doublé pour
`*pain75`, `*pain50`, `*pain25`, volume 0,901) ; `*death` → `SFX_071`, doublé pour `*xdeath` (Kex
joue toujours le son 39 à la mort) ; `*gibbed` → `SFX_055`.

### Correction avant la phase 6 dans UCZDoom : missiles entre monstres du même type (21/12/2026)
L'utilisateur a comparé MAP03 dans les deux moteurs (deux vidéos) : dans UCZDoom, les Nightmare
Imps qui se touchent avec leurs boules de feu se blessent et se tuent ; dans Kex, les boules
explosent sur eux sans les blesser.

**Vérifié dans Kex** [Ghidra] :
- Le test de position du mouvement (`140153430`, appelé par `P_XYMovement` `1401538f0`) ne garde
  l'objet touché par un missile (`DAT_140668168`) que s'il peut le blesser. Si le tireur
  (`target`, `+0x58`) a le même type que l'objet (`+0x94`) : l'objet est traversé s'il est le
  tireur ; sinon le déplacement est bloqué sans garder l'objet, sauf pour le type 0 (joueur). Un
  objet solide qui ne peut pas être blessé bloque aussi sans être gardé.
- L'impact différé (`140162d00`) ne blesse l'objet gardé que s'il existe : sans objet, ni dégâts ni
  tirage de `P_Random`, puis l'explosion (`140162bb0`). Même règle dans `PIT_CheckThing`
  (`140164950`) de `P_CheckPosition`.
- Pas de paire Hell Knight / Baron comme dans Doom : seul le type exact compte.
- Charges des Lost Souls : l'objet touché est toujours gardé (`140153430`), puis blessé
  (`140162df0`). Tirs instantanés et mêlée : pas de règle de type (RE `p_shoot.c`, `P_LineAttack` de
  Kex relu à l'étape 3.9a). Souffles : seulement leurs propres exceptions (Cyberdemon ; Lost Soul et
  Pain Elemental face au souffle d'un Lost Soul, étape 3.5b).
- Écart gardé, très rare : sans objet gardé, Kex supprime le missile au lieu de le faire exploser si
  la ligne de plafond du même déplacement donne sur un ciel (`1401538f0`) ; UZDoom teste les objets
  avant les lignes et ne voit pas cette ligne.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Missile sur un objet du type du tireur | explose sans blesser (`140153430`, `140162d00`) | idem (`PIT_CheckThing`, `p_base.c`) | idem (`p_map.cc`) | règle d'espèce de GZDoom, plus un drapeau `[GEC]` `DONTHARMCLASS` | espèces d'UZDoom ; espèce propre au Nightmare Imp | une espèce par classe |
| Hell Knight / Baron | types différents : ils se blessent | idem | idem | `DOHARMSPECIES` | `DONTHARMSPECIES` | sans objet |
| Joueurs entre eux | se blessent | idem | idem | idem | idem | idem |

**Cause dans UCZDoom** :
- notre impact de fin de tic (`D64_DeferMissileImpact`, étape 3.9b) blessait l'objet arrêtant le
  missile (`BlockingMobj`), même quand UZDoom l'avait reconnu intouchable (`CanAttackHurt`) ;
- et UZDoom donne à tous les monstres Doom 64 l'espèce de leur première classe « monstre »,
  `Doom64Monster` (`AActor::GetSpecies`).

**Fait** :
- `Doom64Monster.BeginPlay` : chaque classe est sa propre espèce, si elle n'en déclare pas ;
- `P_CanAttackHurt` (`p_map.cpp`, autour de `CanAttackHurt`) ;
- `D64_DeferMissileImpact` ne garde pas un objet que le tireur ne peut pas blesser : explosion sans
  dégâts.

### Correction avant la phase 6 dans UCZDoom : couleurs du ciel et du brouillard (21/12/2026)
L'utilisateur a comparé deux vues dans les deux moteurs (quatre captures) : le ciel de MAP10, marron et
noir dans UCZDoom, orange dans Kex ; le brouillard de MAP24 de DOOM64RR, orange dans UCZDoom,
vert très sombre dans Kex. Ce sont deux erreurs différentes de notre portage.

**Dégradé des nuages** (étape 5.1b) : la règle notée était juste (haut `highcolor` × 2, bas `lowcolor`
× 2, puis CLOUD × `basecolor` à l'alpha 0x60), mais notre dessin ne montrait que la couleur du haut.
Le shader sans texture d'UZDoom (`func_notexture.fp`) ne connaît que la première couleur
(`uObjectColor`). De plus, OpenGL et GLES n'envoient un dégradé qu'après `EnableGradient(true)` : le
ciel de feu n'avait lui aussi que sa couleur du haut dans ces deux rendus.

**Lecture des couleurs** (étape 5.1a) [code machine] : voir « SKYDEFS ». `140068370` est une table de
sauts que Ghidra n'a pas décompilée ; lue dans le code machine :

| État | Continue avec | Sinon |
|---|---|---|
| après `0` initial | `x` (hexadécimal), `.` , `e` | fin du mot |
| entier (`1` à `9`, ou `-`) | chiffre, `.` , `e` | fin du mot |
| hexadécimal (`0x`) | chiffre, `a` à `f` | fin du mot |
| après `.` | chiffre, `e` | fin du mot |
| après `e` | `+`, `-` ou chiffre, puis chiffres | fin du mot |

Aucune couleur de l'IWAD ne change ; 15 sur 178 dans DOOM64RR (ciels `SKY1`, `SKY1B`, `SKY2`, `SKY2A`,
`SKY4`, `SKY4B`, `SKY5`, `SKY6`, `SKY7`, `SKY9`, `INTRO`, `SPACE1`, `GREYSKY`). Vérifié sur la
capture de Kex : brouillard mesuré (10, 19, 2), attendu (05, 0a, 02) × 2 = (10, 20, 4).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Dégradé des nuages | haut `highcolor` × 2, bas `lowcolor` × 2 | couleurs par sommet (`r_phase2.c`) | couleurs par sommet (`r_sky.cc`) | `highcolor` / `lowcolor` (`skyconsole`) | shader, `HIGH_COLOR` / `LOW_COLOR` | nuages à lui (cartes de Doom II) |
| `fogcolor = 5a 2a 00` | (05, 0a, 02) | couleurs dans le code | (5a, 2a, 00) : mots séparés par des espaces (`sc_main.cc`) | valeurs décimales | sans objet | sans objet |

**Fait** :
- `hw_d64sky.cpp` : dégradé dessiné avec l'image des nuages en pochoir blanc (`TM_STENCIL`), sans
  mélange, donc par `getTexel`, qui applique les deux couleurs ; `EnableGradient` pour les nuages et
  le feu. Aucun shader modifié.
- `d64_skydefs.cpp` : `NextKexWord` coupe les mots comme Kex ; `ParseSkyColor` prend les trois premiers.
  Avec `developer 2`, un message signale chaque couleur lue autrement que son écriture.

### Correction avant la phase 6 dans UCZDoom : textures en miroir vertical (22/12/2026)
L'utilisateur a comparé MAP03 dans les deux moteurs (huit captures, lignes données par Doom Builder
64) : sous les deux écrans (lignes 53 et 55) et sous la petite trappe (ligne 16), la texture basse
`SPACEAI` montrait dans UCZDoom sa bande sombre au lieu de la bande claire qui continue les murs
voisins.

**Cause** : ces lignes ont « Lower Unpegged » (`DONTPEGBOTTOM`) **et** le miroir vertical (`VMIRROR`).
- Kex compte alors la texture depuis le plafond avant : la section commence à (144 − 40) / 64 = 1,625
  répétition (ligne 16) ou 1,75 (lignes 53 et 55), donc dans la deuxième copie, celle que le miroir
  retourne.
- UZDoom ramène les coordonnées près de zéro en retirant un nombre entier de répétitions
  (`HWWall::CheckTexturePosition`). Sans miroir, l'image ne change pas. En miroir vertical, un nombre
  **impair** la retourne : 1,625 devenait 0,625, dans la copie normale.
- Kex ne réduit pas ses coordonnées : il leur ajoute 512 (`DAT_14042340c`), un nombre pair, qui garde le
  sens de chaque copie.

**Étendue** (formules de `1401854a0` appliquées aux données) : dans DOOM64.WAD, 674 sections sur les
4 526 en miroir vertical, dans 21 cartes : MAP06 (243), MAP05 et MAP20 (68 chacune), MAP39 (53), MAP15
et MAP28 (40 chacune), MAP37 (30), MAP03 (23), MAP12 (20), MAP29 (17), MAP17 (16), MAP23 (12), MAP08 (11),
MAP34 (10), et 7 ou moins dans MAP11, 13, 19, 21, 22, 24 et 38. Ce sont 260 sections hautes, 205 basses
et 209 milieux à une face ; aucune dans MAP01 ni MAP02. DOOM64RR : 6 378 dans 54 cartes.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Basse « Lower Unpegged » | (plafond avant − sol arrière) / h | même hauteur (`r_phase3.c`) | même hauteur (`r_bsp.cc`) | comme GZDoom | cartes UDMF à lui | cartes de Doom II |
| Miroir vertical | shader | `G_TX_MIRROR` | `GL_MIRRORED_REPEAT` | `GL_MIRRORED_REPEAT` | clé `user_uv_wrap_v_mirror`, qu'UZDoom ne lit pas | sans objet |
| Réduction des coordonnées | + 512 (pair) | — | aucune | même défaut, corrigé par GEC : nombre pair (`gl_walls.cpp`) | celle d'UZDoom | sans objet |

**Fait** : `HWWall::CheckTexturePosition` retire un nombre pair de répétitions quand la ligne est en
miroir vertical, pour les sections haute et basse et le milieu à une face (`DoTexture`). Le milieu à deux
faces (`DoMidTexture`) n'utilise pas cette réduction. Ces murs sont aussi bornés en hauteur
(`HWF_CLAMPY`) : le shader replie déjà la coordonnée dans une seule copie, et un filtrage d'UZDoom
(`d64_filtering` à 0) ne doit pas mêler au bord la ligne opposée de la texture. Rien ne change pour les
murs sans miroir vertical ni pour les autres jeux.

### Correction avant la phase 6 dans UCZDoom : grilles en miroir horizontal (22/12/2026)
L'utilisateur a demandé si « Mirror Texture Horizontal » et « Mirror Texture Vertical » font exactement
comme Kex, Doom64EX et la N64. Le code diffère d'un moteur à l'autre, la règle est la même : une copie de
la texture sur deux est retournée, sur les murs seulement.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Retournement | shader (`doomSceneMain.shader`) | `G_TX_MIRROR` (`r_phase3.c`) | `GL_MIRRORED_REPEAT` (`r_drawlist.cc`) | `GL_MIRRORED_REPEAT` (`gl_walls_draw.cpp`) | clés `user_uv_wrap_*`, qu'UZDoom ne lit pas | sans objet |
| Vertical : une hauteur de plus pour la haute sans `DONTPEGTOP` et le milieu `DONTPEGBOTTOM` | oui, comme pour la haute `DONTPEGTOP` | non : hauteur arrondie à 128 | oui (`r_bsp.cc`) | oui | sans objet | sans objet |
| Réduction horizontale | + 512 (pair), toutes les sections | `& 127` | aucune | milieu à deux faces : reste de deux largeurs | celle d'UZDoom | sans objet |

**Filtre 3 points** : Kex ne replie pas le premier des quatre texels, UCZDoom les replie tous. Même
résultat : ce texel recule de moins d'un texel, et la conversion en entier de Kex (`GetRemappedCoordinates`)
donne alors le premier texel, comme le repli.

**Toutes les sections comparées** (position calculée avec `1401854a0` et avec notre code) :
- vertical : 66 786 sections sur 66 786 comme Kex dans DOOM64.WAD ; dans DOOM64RR, toutes celles en miroir ;
- horizontal : comme Kex partout, sauf le **milieu des lignes à deux faces**. `HWWall::DoMidTexture` ramenait
  son décalage dans la première copie en retirant un nombre entier de largeurs ; un nombre impair
  retournait la texture. 35 grilles dans DOOM64.WAD (`C97`, `SPACECP`, `SPACECM` : MAP02 2, MAP18 9,
  MAP25 1, MAP29 4, MAP37 19) et 9 222 milieux dans DOOM64RR. D'après le code, une texture qui défile
  (`SHIELDG3`, MAP08 du mod) se retournait aussi à chaque largeur ; pas visible sur nos captures.

**Fait** : en miroir horizontal, `DoMidTexture` garde le décalage dans deux largeurs (nombre pair retiré), et
borne la texture en largeur, comme en hauteur pour le miroir vertical. Aucun écart ne reste, en
horizontal, sur les deux jeux de cartes.

**Kex et la N64 diffèrent** (d'après DOOM64-RE, pas vérifié sur une console) : la N64 arrondit à 128 la
hauteur de la section haute, au lieu d'ajouter une hauteur de texture. Même copie pour les textures de 64
de haut, l'autre pour celles de 128 : 29 sections hautes dans DOOM64.WAD (portes de MAP07, `SDOORGA` et
`SDOORGB`, 24 ; MAP06, 2 ; MAP37, 3). Doom64EX fait comme Kex. Kex fait foi : UCZDoom fait comme lui.

**Noté, pas corrigé** (sans rapport avec les miroirs) : quand la section haute est `BLANK`, Kex cale le milieu
à deux faces au plafond avant (il ne le raccourcit qu'après avoir dessiné une section haute) ; UCZDoom au
plus bas des deux plafonds. Aucun cas dans DOOM64.WAD, 40 grilles dans MAP37 de DOOM64RR. Corrigé le
30/12/2026 (section suivante).

### Hauteur et couleur du milieu d'une ligne à deux faces (relu le 30/12/2026, vitres de DOOM64RR)
L'utilisateur a vu de la pierre derrière les vitres `GLASS6` de MAP05 de DOOM64RR ; dans Kex, on voit la pièce
de l'autre côté (deux vidéos). La vitre est la section **haute** d'un secteur de 2 unités d'épaisseur et 1 de haut
(secteur 365 : sol 32, plafond 33). La ligne opposée, vue de l'intérieur du secteur, a de la pierre au milieu.

**Kex** (`1401854a0`), une fois les sections haute et basse dessinées :
- **bas** du milieu : le sol avant ; le sol arrière s'il est plus haut et que la section basse n'est pas `BLANK` ;
- **haut** : le plafond avant ; le plafond arrière s'il est plus bas, que la section haute n'est pas `BLANK`, et que
  les deux plafonds ne sont pas du ciel ;
- la texture est calée sur ces mêmes hauteurs ; un milieu à l'envers (bas au-dessus du haut) n'est pas visible, car les
  faces arrière sont cachées ;
- **couleurs** (BLENDING) : au sommet du haut, la couleur du dégradé du secteur avant **à la hauteur du plafond arrière**
  s'il est plus bas ; au sommet du bas, à la hauteur du sol arrière s'il est plus haut. Ce calcul ne regarde ni `BLANK` ni
  le ciel : le milieu qui va plus loin garde cette couleur à son bord, et le dégradé est étiré.

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Haut et bas du milieu | dans le secteur avant, moins les sections haute et basse | idem (`R_WallPrep`, `r_phase3.c`) | idem (`R_GenerateMiddleSegPlane`, `r_bsp.cc`) | règle de GZDoom : jusqu'au plafond arrière plus haut et au sol arrière plus bas | règle d'UZDoom, la même (`wrapmidtex` sur ses lignes) | cartes de Doom II |
| Section haute ou basse `BLANK` | elle ne coupe pas le milieu | elle le coupe | elle le coupe | elle ne le coupe pas | elle ne le coupe pas | — |
| Les deux plafonds sont du ciel | pas de coupe en haut | idem (`ceilingpic` à − 1) | idem | règle de GZDoom | règle d'UZDoom | — |

**Cause dans UCZDoom** : UZDoom laisse dépasser le milieu au-delà du secteur avant, exprès, et compte sur les plans de ce
secteur pour cacher le reste. Derrière une vitre, rien ne le cache : la pierre allait de 32 à 96 au lieu de 32 à 33.
**Second effet** : le shader calcule le dégradé aux quatre coins du mur, puis l'étale. Un mur qui dépasse avait donc un dégradé
étalé sur toute sa hauteur, partie cachée comprise : couleurs un peu fausses, même quand rien ne dépassait à l'écran.

**Données** :
- DOOM64.WAD : 616 milieux sur 1 736 dépassaient, dans 21 cartes (MAP18 : 175, MAP37 : 108, MAP02 : 69, MAP14 : 64). La partie en
  trop est cachée partout ; seul le dégradé des grilles était faux.
- DOOM64RR : 4 210 milieux sur 67 257, dans 53 cartes ; 629 avaient, d'après les données, une partie en trop visible, dans 17
  cartes. Vitres de MAP02, 04, 05, 11, 12, 13, 14 et 52, clôtures de MAP50 (hautes de 88 unités, elles montaient au ciel), murs de MAP60.
- Dégradé étiré par une section haute `BLANK` : 46 milieux de DOOM64RR (MAP37 : 40, MAP19 : 6), aucun dans DOOM64.WAD.

**Fait** : `D64_MiddleRange` (`d64_copies.cpp`), la règle de Kex, appelée par `HWWall::DoMidTexture` pour les hauteurs et pour le
calage, sur les cartes DOOM 64 seulement ; `D64_SetMiddleGradient` (`hw_walls.cpp`) pour le dégradé étiré. `d64_line` affiche le
bas et le haut du milieu.

### Ce que la vue atteint (relu le 01/01/2027, dixième bogue de portage)
L'utilisateur a vu un morceau de plafond flotter dans le ciel de MAP17, puis disparaître dès qu'il bougeait un peu. C'était le plafond
entier du secteur 22 (hauteur 400), dans l'escalier courbe du couloir nord, derrière le mur de la cour. Kex, la Nintendo 64 et Doom64EX ne le
montrent pas.

**Kex** parcourt la carte avec les nœuds du WAD, depuis la vue :
- `140182310` : à chaque nœud, le côté proche **et** le côté lointain ne sont parcourus que si leur boîte n'est pas cachée par les murs déjà
  vus (`140181cc0`, `140181970`) ;
- `140182090` : un sous-secteur atteint (un « morceau ») est noté, avec la liste de ses segs visibles (`140181e30`). Avec moins de trois côtés dans
  `LEAFS`, il est sauté, ses murs aussi. Son secteur est celui de son premier seg qui a un côté (`140177f30`) ;
- `140181e30` : un seg visible est noté tel quel ; s'il ferme la vue, il cache ce qui est derrière lui (règle de la « correction avant la
  5.3 »). Ses secteurs sont ceux de ses propres côtés. Un secteur arrière n'est fermé que si son sol et son plafond sont **à la même hauteur** : un sol
  plus haut que le plafond ne ferme rien par lui-même (MAP11, et 14 cartes de DOOM64RR) ;
- `140189950` : dessin de l'arrière vers l'avant, morceau par morceau : ses **segs visibles**, un par un (`1401854a0` : section basse, puis haute, puis
  milieu) ; **son** sol et **son** plafond, le polygone de `LEAFS` (`140186e40`) ; puis les objets ;
- objets : un objet n'est pris que si son propre morceau est atteint (`14018e2d0`) ; son image est alors découpée par tous les morceaux **atteints**
  que touche sa boîte (`14018dd80`, `14018eec0`). Ce qui tombe dans un morceau non atteint n'est pas dessiné. Un mur à une face ne le coupe pas : un
  objet au bord du vide garde la partie qui dépasse.

Ce qu'un mur plus proche cache n'est donc pas dessiné du tout, et ne peut pas dépasser au-dessus de ce mur, sous un ciel ouvert. À l'inverse, tout ce que la
vue atteint est dessiné, même une partie de la carte séparée du reste par des lignes à une face, si ces lignes ne cachent rien (`0x200`, `0x400`).

| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Découpage | celui du WAD | celui de la cartouche (`R_RenderBSPNode`) | celui du WAD | refait pour ses cartes converties | refait pour ses cartes converties | cartes de Doom II |
| Partie proche cachée par un mur | pas parcourue | idem | idem (`R_RenderBSPNode`) | parcourue | parcourue | parcourue |
| Sols et plafonds | les morceaux atteints | idem (`R_RenderWorld`) | idem (`R_AddLeaf`) | idem (`DrawSubsectors` de GZDoom 1.9.1) | le secteur entier | le secteur entier |
| Murs | les segs visibles | idem (`R_AddLine`) | idem (`R_AddClipLine`) | toute la ligne | toute la ligne | toute la ligne |
| Objets | si leur morceau est atteint | idem (`R_AddSprite`) | idem (`R_AddSprites`) | tous ceux du secteur | tous ceux du secteur | tous ceux du secteur |
| Derrière un mur, sous le ciel | pas dessiné | pas dessiné | pas dessiné | caché par le ciel de GZDoom | caché par le ciel d'UZDoom | caché par le ciel |

**Cause dans UCZDoom** : dès qu'un morceau d'un secteur était atteint, UZDoom dessinait tout le plafond, toute la ligne et tous les objets du secteur ;
son ciel cache d'habitude ce qui dépasse. Je l'avais retiré le 16/12/2026 (« correction avant la 5.3 ») sans voir cette suite. UZDoom refaisait
aussi son propre découpage de la carte, et n'examinait pas la partie proche.

**Données** :
- calculé depuis 3 000 places par carte avec le découpage du WAD : cela pouvait se voir dans MAP12, 13, 17, 22, 23, 31, 34 et 38 (et, pour les
  objets seulement, MAP11) ; dans au moins 13 cartes de DOOM64RR. Avec le découpage d'UZDoom, MAP37 aussi (vu dans une image) ;
- les découpages du WAD sont complets, avec des morceaux convexes. Leurs coins sont arrondis à 1/65 536 d'unité, le plus souvent à moins de 0,02 unité de la
  ligne qui les a coupés, au pire à 0,1 ; un coin d'un morceau tombe souvent au milieu d'un côté du voisin. Un morceau de MAP35 et six de DOOM64RR ont
  moins de trois côtés. Trois morceaux du jeu et 122 de DOOM64RR touchent plusieurs secteurs.

**Vu aussi dans Kex** : dans la cour de MAP17, un minuscule bout de ces plafonds, dans 7 vues sur 10 000. Avec `noclip`, seulement les morceaux atteints :
le 765, puis les 764 et 765 (vidéo de l'utilisateur).

**Fait** (cartes DOOM 64 seulement) :
- `MapLoader::LoadDoom64Nodes` (`doom64.cpp`) : le niveau garde les nœuds, les sous-secteurs et les segs du WAD. Les coins d'un morceau qui tombent sur un côté
  du voisin (à 0,1 unité près) sont ajoutés à ce côté : aucun pixel ne reste ouvert entre deux morceaux. Les segs du WAD sont gardés à part, tels quels
  (`Level->Doom64Segs`). Données mauvaises ou `gennodes 1` : UZDoom refait les siens, et les règles suivantes valent pour eux aussi ;
- `HWDrawInfo::RenderBSPNode`, `DoSubsector`, `AddDoom64Segs`, `AddLine` (`hw_bsp.cpp`) : côté proche examiné, segs du WAD vérifiés et dessinés un par un, objets
  ajoutés une fois le parcours fini (`AddDoom64Things`). Les « morceaux de carte séparés » d'UZDoom (`mapsection`) ne limitent plus rien ;
- `HWWall::Process` (`hw_walls.cpp`) : un mur par seg ; la plaque d'un interrupteur, une seule fois par ligne ;
- `D64_DrawReachedFlats` (`hw_d64pieces.cpp`) : les triangles des morceaux atteints ; `CreateVerticesForDoom64Subsector` (`hw_vertexbuilder.cpp`) fait ces triangles ;
- `HWSprite::PutDoom64Sprite` (`hw_sprites.cpp`) : l'image d'un objet est coupée par les morceaux qu'elle traverse, et seules ses parties dans les morceaux atteints
  sont dessinées ;
- `D64_CheckClip` (`hw_fakeflat.cpp`) : règle exacte du secteur fermé, avec ses vraies hauteurs (UZDoom « ferme » d'office un secteur dont le sol dépasse le plafond) ;
- commande `d64_pieces [images]` : écrit dans le journal la place de la vue et les morceaux atteints, avec leurs segs visibles.

**Comparé à la règle de Kex**, rejouée à part depuis les données du WAD : 10 000 vues au hasard dans les 40 cartes (664 542 morceaux, 917 984 bouts de murs) et 3 416 dans les
61 cartes de DOOM64RR (1 504 499 et 2 116 421) : aucun écart. Nos calculs sont exacts, ceux de Kex arrondis (angles en `float32`, côté d'un nœud en unités entières) : avec ses
arrondis, environ 2 vues sur 1 000 changent, d'un morceau de bord invisible à l'œil.

**DOOM64RR** : des décors entiers manquaient chez nous, parce qu'UZDoom ne dessine pas une partie de carte séparée de celle du joueur par des lignes à une face. Dans 32 de ses cartes, une
vue peut en atteindre une : le château au loin de MAP25 (dès le départ), 26 et 27, des bâtiments de MAP02, 06, 19, 23, 31 et 40, des statues de MAP16 et 18. Ils sont là maintenant. Dans le jeu, 9 cartes
en ont, mais aucune des 400 vues comparées ne change pour cette raison.

**Écart gardé** : Kex efface en entier un objet dont le propre morceau n'est pas atteint. Ici, la partie qui dépasse d'un coin de mur reste visible.

## Interface (analyse de la phase 6, 22/12/2026)
Lu dans l'export Ghidra, plus deux fonctions décompilées à part (`14019d220`, `14019da60`). Tout est dessiné
dans un écran virtuel de 320 × 240, sans filtre (`st_hudlinearfilter` 0). Couleurs en R, V, B, alpha.

### États du jeu (`14013a1d0`)
Chaque écran a quatre fonctions : début, fin, dessin, tic. L'écran suivant est dans `14070d84c`.

| N° | Écran | Fonctions |
|---|---|---|
| 1 | carte | `14017eb30`, `14017ee20`, `14017f280`, `14017f4c0` |
| 2 | chargement d'une carte | `140140ce0` |
| 4 | statistiques | `1401415a0`, `140141830`, `140141d20`, `1401418b0` |
| 5 | défilé des monstres | `14013f130`, `14013f260`, `1401404b0`, `14013f2b0` |
| 6 | texte de l'histoire | `14013e5c0`, `14013ea70`, `14013ed80`, `14013eb40` |
| 7 | mentions légales | `14013c770`, `14013c920`, `14013c980`, `14013cc20` |
| 8 | titre | `14013d150`, `14013d320`, `14013d3b0`, `14013d4b0` |
| 9 | crédits | `14013d550`, `14013d8e0`, `14013d9e0`, `14013e200` |
| 10, 14 | démo, choix de la démo | `140141030`, `140141490` |
| 11, 12 | transitions : fondu, « fonte » | `14019ce30`, `14019d250` |

### Affichage en jeu (`140198290`, tic `140197350`)
- **Nombres** (grande police) : santé centrée en (49, 215), munitions en (160, 215), armure en (271, 215),
  rouge (255, 0, 0, 160). Munitions de l'arme demandée si on en change, rien pour une arme sans munitions.
- **Libellés** (`140197a00`), gris (104, 104, 104, 180) : anglais dans STATUS, « Health » en (29, 203)-(69, 209),
  « Armor » en (253, 203)-(289, 209) ; français, allemand, italien et espagnol dans `STFR`, `STDE`, `STIT`,
  `STES`, avec leurs positions (table `1405425c0`).
- **Clés** : 9 × 10 en y 216, x 78 / 88 / 98, blanc à l'alpha 160 ; cartes et crânes aux mêmes places. RE les met
  en 78 / 89 / 100. Une clé refusée clignote : 8 tics par moitié, 7 moitiés, son 24 à chaque apparition.
- **Clé qui clignote** (`14017a910`, types de clés `14017e3c0`) : le crâne si la carte a un crâne de cette couleur, sinon la
  carte ; objets retenus compris. Dans RE, un seul crâne suffit pour les trois couleurs.
- **Libellés anglais** (`140197a00`) : « ARMOR » est lu 0,19 point plus loin que son bord dans STATUS (0,0025 de sa largeur), et les deux libellés sur 5,8 lignes au lieu de 6. C'est moins d'un pixel : ils
  restent à leur place exacte dans UCZDoom.
- **Caché** avec la carte automatique (`14017f280`), sur l'écran-titre et dans les démos (`140730c70`).
  Réglages `st_showhud` et `st_showmessages`, à 1.

### Messages (`140197350`, `140198290`)
Relus à l'étape 6.2b, avec une vidéo de l'utilisateur (voir « Étape 6.2b dans UCZDoom »).
- **Trois lignes**, dessinées de la troisième à la première à partir de (20, 20) : une par sorte de message (joueur
  `+0xc0`, `+0xd8`, `+0xf0` ; couleurs en `14041ee68`). Une sorte sans message ne prend pas de place.
  - Ligne 0, blanche : ramassages (`14015de30`), clé demandée (`14017a910`), artefact demandé (`1401624f0`), phrases du joueur
    mort (`140180510`), course automatique (`140180b20`, « Autorun: On »), sauvegarde rapide (`1401472c0`, « Quick saved... »).
  - Ligne 1, jaune (255, 255, 0) : zone secrète (`14017dd30`) et objet secret (`$p_got_secret_item`), sans son.
  - Ligne 2, rouge (255, 0, 0) : artefacts.
- Un nouveau message remplace celui de sa sorte. Il reste 120 tics, puis perd 8 d'alpha par tic, et disparaît au 150ᵉ. Il est
  aussi écrit dans la console. Effacés au début d'une carte (`14017eb30`).
- Petite police, lignes de 8 (`140196980`). Si une ligne du texte dépasse x = 300, il est coupé au dernier espace avant.
- Pas de message sous un menu, et leur durée s'arrête : tout le tic de la carte est sauté (`14017f4c0`).
- **Carte automatique** (`140136ed0`) : les messages remplacent le titre, sans fondu, même avec `st_showmessages` à 0.

### Polices
Relues à l'étape 6.1 (voir « Étape 6.1 dans UCZDoom »).
- **Grande** (`140195a40`, image SYMBOLS de 260 × 155, table `1403ed710` de 157 entrées : code, x, y, largeur,
  hauteur, décalage) : les 97 entrées de RE (chiffres, signes, lettres, réglette, crânes, flèches, boîte,
  boutons), puis 60 lettres accentuées et signes (`' ¡ ® ¿ _`).
  - Le **bas** d'une lettre est à y + 14 (y + 15 pour la cédille). Elle avance de sa largeur. Espace et signe
    absent (virgule, `…`, parenthèses, `/`) : 6 pixels vides. Une ligne = 16.
  - `À Á Â È É Ê Ì Í Î Ò Ó Ô Ù Ú Û Ý Ỳ` prennent le dessin de la lettre **sans accent** ; `Ä Ç Ë Ï Ñ Ö Ü Æ Œ Ÿ ß`
    et toutes les minuscules accentuées ont le leur.
  - Codes : `/r` flèche gauche, `/l` droite, `/u` haut, `/d` bas, `/b` boîte, `/s` `/t` réglette ; un code inconnu
    arrête le dessin. Les textes de Kex n'utilisent que `/u`, `/d` et `/r` (`m_more_up`, `m_more_down`, `m_return`).
- **Petite** (`140196980`, image SFONT de 256 × 64, table `1403ecfc0` de 147 entrées : code, colonne, ligne) :
  cases de 8 × 8, `!` à `` ` `` puis `Ä Ç Ë Ï Ö Ü ß À Á Â Æ È É Ê Ì Í Î Ñ Ò Ó Ô Ù Ú Û Ÿ Ỳ Ý Œ ¡ ¿` sur la 4ᵉ ligne ; une
  minuscule prend la case de sa majuscule. Une ligne = 8.
- **Couleur** : les lettres sont grises, multipliées par la couleur du texte, sans filtre. Menus et statistiques
  (192, 0, 0) ; affichage et défilé (255, 0, 0) ; messages jaunes (255, 255, 0).

### Carte automatique (tic `1401356d0`, dessin `140136ed0`)
Relue à l'étape 6.3 avec deux vidéos de l'utilisateur (la troisième, 1 min 25, ne montre que la carte).
- **Touche** : fermée, **sols**, **lignes**, fermée (`+0x224` du joueur : 1 sols, 2 lignes, 4 déplacée). Pas lue quand le joueur est mort : une
  carte ouverte le reste. Fermée au début de chaque carte (`14017eb30`).
- **Vue** : de dessus, 45° de champ vertical, tournée avec le joueur (toujours pointé vers le haut), hauteur 850 à chaque apparition du joueur
  (`1401631e0`, `+0x220`), de 200 à 3000 avec les touches de zoom (R et Q par défaut), 32 par tic. Un séisme la déplace de l'angle >> 7 et de la
  hauteur, pris comme des unités.
- **Déplacement** : « utiliser » tenu, le joueur ne tourne plus et la souris (ou le stick) déplace la vue : 1024 par radian, 128 au plus par tic, ×
  hauteur × 0,001067 unité ; bornée au rectangle du BLOCKMAP tourné comme la vue (`140134fd0`). Relâché : retour au joueur.
- **Sols** (`140136700`) : les sous-secteurs du WAD (contours `LEAFS`), quand la ligne de leur **premier seg** a été vue (`0x100`), sauf ciel et secteurs
  `0x200`. Couleur du sol × texture, sans lumière, 64 unités par texture, sans défilement, filtre 3 points, une seule couche pour un
  liquide. La carte complète (bonus) ne les montre pas ; la triche, si.
- **Lignes** (`140136300`) : jamais celles à `0x80`. Pas encore vue mais montrée par la carte complète ou la triche : gris (128, 128, 128). Secret : rouge
  (164, 0, 0). Special, sauf `0x2000000` : jaune (204, 204, 0). Une face : rouge. Deux faces : brun (138, 92, 48).
- **Lignes vues** (`140181e30`) : toute ligne tournée vers le joueur et pas cachée, jusqu'à un angle plus large que l'image (`140189330`) :
  partie entière de atan(tan((74° + 0,5 rad) / 2) × rapport d'écran), soit 65° en 16:9. Les points sont comparés avec un angle approché
  (y / (|x| + |y|), `140181c30`), donc un peu plus loin selon la direction : 69° quand le joueur regarde le long d'un axe. Le monde est encore
  parcouru sous la carte ouverte (`14018a830`) : elle se complète en marchant.
- `am_showcrosslines` (0 par défaut) : lignes à franchir en vert (16, 164, 16), ou bleu (16, 16, 164) si seul le côté avant compte.
- **Joueur** (`140135e50`) : triangle de 32 unités, plein sur les sols, trois lignes sinon ; vert de 79 à 255 et retour par pas de 16 (95 au
  départ), 79 une fois mort. Avec la triche « Map Everything » (`0x40`), les objets aussi : rouge (164, 0, 0) si on peut les blesser ou si ce sont des
  projectiles, bleu (51, 115, 179) sinon.
- **Luminosité d'écran** (`14018a390`) par-dessus la carte : par défaut tout est **deux fois plus clair**. Le brun devient (255, 184, 96), le gris blanc, le
  bleu (102, 230, 255). Dans une vidéo, une ligne d'un pixel perd la moitié de sa couleur, d'où le (216, 184, 144) relevé à l'étape 6.2b.
- **Textes**, pas éclaircis, rien sous un menu : titre `$am_level_name` en blanc à (20, 20) (nom seul pour `classtype` 2), remplacé par les messages ;
  artefacts 3, 2, 1 (sprites `0x2f`, `0x2e`, `0x2d`) à x 280, puis 40 plus à gauche chacun, y 255, blanc alpha 128. Ni santé, ni temps, ni
  monstres.

### Menus (dessin `140144d60`, tic `1401472c0`)
Relu le 22/12/2026 avec une vidéo de l'utilisateur (tous les menus, 6 min 55) : les places mesurées à l'image
sont celles des fiches de l'exécutable.
- **Fiche d'un menu** : x, y, x et y du titre, titre, lignes, échelle (`+0x30`), ligne choisie à l'ouverture (`+0x34`), colonne des
  valeurs (`+0x38`), première ligne visible (`+0x60`). Une ligne : texte, action, sorte (0 ou 2 valeur, 1 réglette, 3 touche,
  5 nouvelles), grande ou petite police, réglage, décalage. Construites par `140029aa0` à `14002ffd0`.
- Titre centré en y 20, lignes tous les 20, rouge (192, 0, 0). Crâne animé (8 images, 4 tics chacune) à 37 pixels
  à gauche et 9 au-dessus de la ligne. Seul « Features » est en petite police : blanc, lignes tous les 10, petite
  flèche à 16 à gauche.
- **Réglette** : 108 de large, 20 sous le texte de sa ligne, qui prend donc 40. Valeurs rouges dans la colonne ; touches
  en blanc.
- **Longues listes** : les lignes s'arrêtent à y 181 (`140143a20`). Au-dessus et au-dessous, « ▲ More… » et « ▼ More… » en
  blanc (`$m_more_up`, `$m_more_down`). La fenêtre avance pour montrer la ligne choisie (`140143bc0`).
- **Échelle** (`140144b30`) : l'écran virtuel est agrandi de ce facteur, donc le menu entier rapetisse, titre et crâne
  compris. Bindings, Load, Save et Video partent de 1,5, les autres de 1. Si un texte ne tient pas (200 × échelle, ou la
  colonne des valeurs − 20), l'échelle monte de 1 − place / largeur, et la colonne s'éloigne. Refait à chaque changement de langue. Mesuré
  en anglais : Display 1,24, Video 1,64, Save 1,66 ; règle exacte, retrouvée à l'étape 6.6c : voir « Étape 6.6c ».
- **Fondu** entre deux menus : alpha − 20 puis + 20 par tic, soit 13 tics chacun. La pause s'ouvre sans fondu.
- **Fond** : l'image du jeu ou du titre est assombrie de moitié sous tous les menus (`140145db0`), sauf « Start ».
- Sons : 18 pour bouger, 1 pour choisir. La souris choisit la ligne qu'elle survole.
- Le choix de la campagne n'apparaît que si les Lost Levels ou les « Features » sont débloqués.

| Menu | Fiche | Place | Échelle | Lignes |
|---|---|---|---|---|
| « Start », sur l'image du titre | `140541480` | 130, 180 | 1 | Start |
| Principal, « DOOM 64 » | `1405417d0` | 115, 70 | 1 | New Game, Load Game, Options, Bethesda.net, News, Quit Game |
| Campagne | `1405415c0` | 100, 80 | 1 | DOOM 64, The Lost Levels |
| Difficulté | `140541250`, `1405413c0` | 102, 80 | 1 | Be Gentle!, Bring It On! (choisie), I Own Doom!, Watch Me Die! ; dans UCZDoom, aussi « Nightmare! », cachée dans Kex |
| Pause | `1405419d0` et cinq autres | 112, 80 | 1 | Options, Main Menu, Restart Level, Features, Load Game, Save Game, Quit Game |
| Oui / Non (« Non » choisi) | `140540980`, `140540d80`, `1405411a0`, `1405405b0` | 144, 96 | 1 | quitter, menu principal, recommencer, écraser |
| Options | `140540510` | 120, 64 | 1 | Input, Sound, Display, Language, Video, Password, Achievements, Credits (au titre seulement), Return |
| Input | `140540700` | 120, 64 | 1 | Bindings, Mouse, Controller, Return |
| Bindings | `140540830` | 104, 80 | 1,5 | Reset Binds, 29 commandes, Return ; colonne 176 |
| Mouse | `140540ee0` | 112, 64 | 1 | Overall Sensitivity, X Sensitivity, Acceleration, Smoothness, Reset to Defaults, Return |
| Controller | `140540f80` | 96, 64 | 1 | Turn et Move Sensitivity, Min Deadzone L et R, Swap Sticks, Vibration, Vibration Intensity, Reset, Return ; colonne 168 |
| Sound | `1405408d0` | 102, 64 | 1 | Music Volume, Sound Volume, Reset, Return |
| Display | `140540a20` | 96, 64 | 1 | Overall et Environmental Brightness, Status Bar, Messages, Filtering, Antialiasing, Max FPS, Field Of View, Blood Color, Reset, Return ; colonne 144 |
| Language | `140540b70` | 118, 64 | 1 | Deutsch, English, Español, Français, Italiano, Return |
| Video | `140540660` | 112, 88 | 1,5 | Graphics API, Window Mode, VSync, Resolution, Interpolation, Monitor, Apply Changes, Return ; colonne 144 |
| Load, Save | `140540cd0`, `140540420` | 112, 64 | 1,5 | sauvegarde rapide (Load) et dix places (« Level: 24 Skill: … » ou « No save »), Return |
| Password | `140541bb0` | 84, 60 | 1 | quatre rangées de huit signes tous les 20, cadre blanc, signe choisi qui clignote ; 16 signes en y 160 (« Étape 6.7a ») |
| Features | `1405410f0` | 40, 50 | 1 | Warp To Level, Invulnerable, Health Boost, Security Keys, Weapons, Map Everything ; avertissement jaune en bas |

- **Pause** : six listes (`1401472c0`) selon trois points : « Features » débloqué ou non, joueur mort (pas de Save Game),
  écran autre qu'une carte (ni Restart Level ni Save Game).
- Bethesda.net, News, Achievements et le nom du profil en bas à droite sont des services en ligne de Bethesda.
- Dans UCZDoom : « Étape 6.6a ».

### Fin de carte
- **Transitions** (RE : les mêmes ; la note de la phase 5, qui disait « aucune », était fausse). Chaque fois qu'on quitte une
  carte : « fonte » (`14019d5c0`), l'image glisse vers le bas en se teintant de rouge pendant 80 tics, puis fondu au noir de
  26 tics (− 10 par tic). Tous les autres changements d'écran, partie chargée comprise : le fondu seul. Détail : « Étape 6.4a ».
  - Le tic de l'écran rend 3 pour la fonte, 2 pour le fondu (`14013a1d0`). 3 vient de la fin de carte (`14017f330`), de la reprise
    après la mort ou de « Restart Level » (`14014ad20`, `14017f4c0`), du retour au menu principal (`14014acd0`) et du choix d'une
    carte dans « Features » (`14014f8c0`).
  - Vu sur les vidéos du 22/12/2026 : au début d'une partie, le menu disparaît d'un coup, l'image du titre reprend sa pleine
    lumière, puis s'éteint ; au retour au menu principal, fonte de 80 tics puis fondu de 26 ; la santé et l'arme fondent avec l'image.
- **Statistiques** (départ `1401415a0`, tic `1401418b0`, dessin `140141d20`) : un seul écran, sur l'image EVIL ; compteurs, temps, carte
  suivante et mot de passe s'ajoutent les uns sous les autres. Un appui affiche tout, un second continue. Musique 21. Détail : « Étape 6.4b ».
- Pas de statistiques si la carte a `nointermission`, ni si le cluster de la suivante l'a (MAP32) (`14017f330`).
- **Mot de passe** (`140152a50`, lecture `140152f00`) : 16 signes parmi 32, comme RE. Format : « Étape 6.4b ». Trois mots secrets : la 4ᵉ démo,
  les Lost Levels et les « Features ».

### Textes et fin du jeu
- **Texte** entre deux clusters (`14013eb40`) : image du cluster, lignes blanches centrées qui apparaissent une par une. Avec
  `scrolltextend`, le texte défile pendant 240 tics ; un texte de sortie mène alors au défilé. Détail : « Étape 6.5a ».
- **Défilé** (`14013f2b0`) : 14 monstres et le joueur, fond EVIL, sprite en (160, 180), nom rouge en y 208, sortie
  du noir de + 2 par tic. Les touches de rotation le font tourner, une autre le tue. RE : sprite en (160, 190). Voir la fin
  débloque les Lost Levels. Détail : « Étape 6.5b ».

### Titre
- Démarrage : `gfx/legals.png` puis `gfx/PhotosensitivityWarning.png`, 150 tics chacune ; MAP33 ; les démos 1 à 3
  (4 si débloquée) ; le titre `gfx/Doom64_HiRes.png`, avec la musique 23 et « Start » seul, 900 tics ; puis de nouveau les
  démos. Détail : « Étape 6.8a ».
- Crédits : ouverts par le menu, 1 477 lignes qui montent d'un pixel par tic sur cinq logos. Les images `USLEGAL`,
  `IDCRED2` et `WMSCRED` de la N64 ne servent pas ; `TITLE` est chargée, mais pas dessinée. Détail : « Étape 6.8b ».

### Comparaison
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Nombres | rouge, alpha 160 | (224, 0, 0, 128) | rouge, alpha 127 ; 2ᵉ affichage au choix | SBARINFO, alpha 127 | ZScript | ZScript |
| Messages | trois lignes de couleur | un seul | un seul | GZDoom | UZDoom | UZDoom |
| Clé refusée | clignote | clignote | clignote | clignote | — | — |
| Statistiques | EVIL, mot de passe | idem, pauses de 90 tics | idem | GZDoom adapté | ZScript | ZScript |
| Transitions | « fonte » puis fondu | idem | option `r_wipe` | `Melt64`, `FadeScreen` | ZScript | — |
| Textes | centrés, blancs | en haut, gris | `pic_x`, `pic_y` | TextScreen ajouté | ZScript | textes à lui |
| Défilé | 14 monstres et le joueur | idem | idem | `Doom64Cast` | ZScript | — |
| Menus | crâne, fondu, fond assombri | idem | style à lui, plus d'options | ListMenu et `MENUFADE` | ZScript | ZScript |
| Titre | avertissements, MAP33, démos, image HD | avertissement, MAP33, démos, crédits | TITLE, démos | PAGEDEFS | — | TITLEMAP |

### Dans UZDoom
- Les images du WAD et de `Doom64.kpf` sont lues à l'exécution : des définitions `TEXTURES` et `FONTDEFS` peuvent
  découper SYMBOLS, SFONT et STATUS sans rien copier dans le dépôt.
- Existent déjà : barre d'état, statistiques, menus et scènes (`ScreenJob`) en ZScript, couleurs de carte par
  MAPINFO (`automap`), carte texturée, cartes de titre.
- À ajouter en C++ : la « fonte » et le fondu de Doom 64 (`src/common/2d/wipe.cpp`), la boucle de titre de Kex
  (`D_DoAdvanceDemo`), les règles des clusters (`nointermission`, `scrolltextend`).

### Étape 6.1 dans UCZDoom : les polices (22/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Grande police | SYMBOLS, table du programme | idem, sans accents (`ST_DrawString`) | idem, sans accents (`Draw_BigText`) | `DBIGFONT` (FON2) | `fonts/bigfont` | `fonts/bigfont` |
| Hauteur des lettres | bas à y + 14 | capitales à y, minuscules à y + 2 | bas à y + 14 | — | — | — |
| Espace, ligne | 6, 16 | 6, — | 6, 16 | — | 6, 14 | — |
| Majuscules `É`, `À`… | sans accent | absentes | absentes | absentes | avec | avec |
| Signe absent | blanc de 6 | blanc de 6 | la lettre d'avant est répétée | — | — | — |
| Petite police | SFONT, 8 × 8, ligne 8 | idem sans accents, ligne 9 | idem sans accents | `SMALLFNT` (FON2) | `fonts/smallfont` | `d64_smallfont` |
| Flèches | codes `/u` `/d` `/r` `/l` | octets `0x80` à `0x90` | mêmes codes, origine de ceux de Kex | — | — | — |
| Couleur | lettre × couleur | idem | idem | couleurs de GZDoom | `textcolo` | `textcolo` |

**Fait** (`src/gamedata/textures/d64_fonts.cpp`) : au démarrage, les lettres sont découpées dans les images du
jeu, aux positions de Kex. `BigFont` et `SmallFont` d'UZDoom en viennent, sauf si un mod a les siennes. La
dernière image chargée l'emporte, comme dans Kex : DOOM64RR a sa planche SYMBOLS.
- Les flèches ont leur code Unicode ; `d64_strings.cpp` y change les codes isolés (« /r Retour »), pas les
  adresses `https://…`.
- Une couleur de texte qui va du noir à une couleur donne lettre × couleur : `Doom64Red`, `Doom64BrightRed` et
  `Doom64Yellow` (`filter/doom64/textcolors.txt`).

**Écarts voulus** : les lettres que SFONT n'a pas (polonais, russe, grec…) viennent de la police de console
d'UZDoom, en majuscules comme le reste. Dans la grande, une lettre accentuée absente de Kex perd son accent
(`ę` → `e`), comme UZDoom le fait partout.

**À savoir** :
- `DrawText` d'UZDoom ajoute un pixel entre deux lignes d'un même texte : les écrans de Kex à plusieurs lignes
  (étape 6.5) donneront la hauteur eux-mêmes (`DTA_CellY`, 16 ou 8).
- La grande police n'a pas de cyrillique : les menus en russe restent incomplets, comme avant l'étape. À voir
  avec les menus (6.6a).

### Étape 6.2a dans UCZDoom : l'affichage en jeu (22/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Nombres | grande police, centrés en x 49, 160, 271, y 215 | idem | idem | − 1 pixel | 320 × 200, y 183,5 | idem |
| Couleur | (255, 0, 0), alpha 160 | (224, 0, 0), alpha 128 | rouge, alpha 127 | rouge, alpha 127 | rouge, alpha 127 | rouge, alpha 144 ou plus |
| Munitions | arme demandée, sinon arme en main | idem | arme en main | arme en main | arme en main | arme en main |
| Libellés | gris 104, alpha 180, quatre langues en images | anglais, alpha 144 | anglais, alpha 144 | anglais, alpha 144 | images à lui | images à lui |
| Clés | x 78 / 88 / 98, y 216, alpha 160 | x 78 / 89 / 100, alpha 128 | deux affichages au choix | x 78 / 88 / 98, alpha 128 | liste à lui | mêmes places |
| Clé refusée | 3 apparitions de 8 tics, son 24 | idem | idem | clignote | — | clignote |
| Carte ou crâne qui clignote | par couleur | les trois ensemble | par couleur | — | — | — |

**Fait** : `Doom64StatusBar` (`filter/doom64/zscript/ui/statusbar/doom64_sbar.zs`), sur un écran virtuel de 320 × 240, sans bande
réservée : même affichage avec la barre d'état d'UZDoom ou en plein écran. Les libellés et les clés sont découpés dans les images
du WAD (`textures.txt`), choisis selon la langue (`language.txt`). `D64_CheckKeys` signale la clé refusée au joueur
(`PlayerPawn.D64KeyRefused`), l'affichage en tire le clignotement et le son.

**Écarts voulus** : l'affichage reste visible quand la carte automatique est dessinée par-dessus la vue, une option d'UZDoom ;
la barre d'inventaire d'UZDoom reste pour les mods. Pour cacher l'affichage : `screenblocks 12`, au lieu de `st_showhud`.

**Dans UZDoom** : `DrawString` des barres d'état commence ses textes un pixel à droite (compensé). L'affichage ne prend pas de
place à la vue : `DPSprite::GetYAdjust` garde donc l'arme à sa place du plein écran avec la taille d'écran « barre d'état ».

### Étape 6.2b dans UCZDoom : les messages (22/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Place | (20, 20), ligne 8 | (20, 20), ligne 9 | (20, 20) | (20, 20) | (20, 20) | HUD à lui |
| Nombre | trois, une par sorte | un | un, ou des images au choix | un | réglage `con_notifylines` | un, et un au centre |
| Couleurs | blanc, jaune (secrets), rouge (artefacts) | blanc | blanc | celles de GZDoom | gris de sa police | à lui |
| Durée | 120 tics, puis − 8 par tic jusqu'au 150ᵉ | 150, alpha = tics restants × 8 | 150, − 5 par tic sur les 30 derniers | 3 secondes | 5 secondes, dont 1 de fondu | 5 secondes |
| Longueur | coupé avant x = 300 | non coupé | non coupé | non coupé | coupé à 320 | — |
| Objet secret (23 dans 9 cartes) | « You found a secret item! », sans son | compté, sans message | compté, sans message | secret de GZDoom | secret d'UZDoom | — |
| Carte automatique | à la place du titre, sans fondu | idem | idem | idem | idem | — |
| Menu ouvert | cachés, durée arrêtée | — | — | affichés | affichés | — |

**Vidéo de l'utilisateur** (4 min 21, vue en entier) : deux lignes ensemble (secret en jaune, objet en blanc 8 pixels dessous),
chacune avec sa durée ; 4 secondes en pleine lumière puis 1 de fondu, mesurées à l'image ; la ligne blanche remonte quand la jaune
disparaît. La ligne rouge n'y est pas : la commande `giveartifact` de Kex n'affiche rien. Elle vient du code seul.

**Fait** : `Doom64StatusBar` reçoit tous les messages (`ProcessNotify`) et les dessine. Deux marques de `Printf`, `PRINT_D64SECRET` et
`PRINT_D64ARTIFACT`, disent de quelle sorte est un message ; la barre d'état d'un mod les affiche comme les autres. Un objet secret
montrait le message d'UZDoom au centre de l'écran, avec un son : il a celui de Kex (`Inventory.Touch`).

**Écarts voulus** :
- Les messages que seul UZDoom a (mort, triche, sauvegarde, discussion, console) viennent sous ceux de Kex, en blanc, avec la même
  durée, au plus `con_notifylines`.
- Avec `show_messages` à 0, rien sur la carte automatique non plus.
- « Quick saved... » : étape 6.6b. « Autorun: On » : étape 6.6d.

### Étape 6.3 dans UCZDoom : la carte automatique (23/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Touche | sols, lignes, fermée | idem | idem | une vue, réglages de GZDoom | UZDoom | UZDoom |
| Rotation | avec le joueur | idem | idem | idem (`am_rotate` 1) | réglage | réglage |
| Hauteur de départ | 850 à chaque carte | non cherchée | 640, gardée | échelle de GZDoom | UZDoom | UZDoom |
| Zoom | 200 à 3000, 32 par tic | 200 à 1500, avec « utiliser » | 200 à 1500 | GZDoom | UZDoom | UZDoom |
| Déplacement | « utiliser » + souris | « utiliser » + stick, sans marcher | touche à part | GZDoom | UZDoom | UZDoom |
| Sols visibles | 1re ligne du sous-secteur vue | sous-secteur affiché une fois | comme Kex | GZDoom | UZDoom | UZDoom |
| Carte complète | lignes seulement | sols et lignes | lignes | GZDoom | UZDoom | UZDoom |
| Couleurs | rouge, jaune, brun, gris, doublés à l'écran | les mêmes, non doublés | idem RE, clés en couleur au choix | les mêmes, bloc `automap` | bloc `automap`, rouge (152, 0, 0) | — |
| Joueur | triangle plein ou en lignes, 79 à 255 | idem | idem, 95 à 255 | clignote | flèche d'UZDoom | flèche d'UZDoom |
| Artefacts | x 280, 240, 200, y 255, alpha 128 | idem | idem | y 210 centré | à droite, plus grands | — |
| Mort | reste ouverte | idem | se ferme | se ferme | se ferme | se ferme |

**Vidéos de l'utilisateur** : carte ouverte au départ de MAP01 sans bouger ; calculée depuis le WAD et comparée à l'image de Kex, elle donne les mêmes
formes (les 35 sous-secteurs jugeables), et 400 points des sols à la même couleur (écart moyen 4, la compression). Triangle mesuré 83 pixels,
calculé 83,8. « Map Everything » activé puis désactivé : triangles, lignes blanches, retour à l'état d'avant. La vidéo ne montre ni le zoom, ni le
déplacement, ni la mort : ces points viennent du code seul. Des données de compte sont lisibles dans la console : vidéos hors du dépôt.

**Fait** : `d64_automap.cpp` a les règles, `am_map.cpp` dessine. Le chargeur garde les sous-secteurs du WAD (`Doom64Subsectors`) ; le rendu utilisait
encore ceux qu'UZDoom reconstruit, jusqu'au 01/01/2027 (« Ce que la vue atteint »). `Clipper::SafeAddClipRangeDoom64` élargit le parcours du monde comme Kex, sans changer l'image. UZDoom ne notait pas
« vues » les lignes sans texture dont les deux côtés sont dans le même secteur : 56 dans l'IWAD, dont 12 jaunes (MAP10, MAP28, MAP31, MAP36).

**Écarts voulus** :
- `d64_automap 0` rend la carte d'UZDoom et toutes ses options, aux couleurs de Kex (bloc `automap` du MAPINFO), avec des sols à la bonne taille et à la
  bonne couleur.
- Avec la carte de Kex restent : molette et touches de zoom d'UZDoom, suivi coupé (F) et flèches, P (l'autre vue), G (grille), 0 (tout voir),
  épaisseur et transparence des lignes, `am_overlay` (les lignes par-dessus la vue 3D), les autres joueurs. `am_cheat` 1 montre la carte, 2 les
  objets aussi. `am_showtriggerlines` remplace `am_showcrosslines`.
- Les touches pour tourner déplacent aussi la vue (Kex : la souris et le stick seulement).
- « Map Everything » dans le menu Features : « Étape 6.6b ».

### Étape 6.4a dans UCZDoom : les transitions (23/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Fonte | 80 tics, opacité 16 / 255 ; le haut descend de 0 à 20 lignes, le bas de 0 à 40 ; rouge + 1 | 79 images, 22 / 255, 0 à 40 lignes partout, rouge + 15 dans la copie (environ + 1,3) | 80 tics, 16 / 255, 0 à 40 lignes partout, rouge + 1 | `Melt64` : 80 pas, comme EX, environ 1 pixel réel par pas | shader : coulée et rouge | shader : étirement, 50 % de rouge |
| Fondu après la fonte | − 10 par tic, 26 tics, la fonte continue | − 8, 32 images, image figée | − 6, 43 tics, figée | − 6, figée | — | + 3 par tic |
| Fondu seul | − 10 par tic, 26 tics | − 8, 32 images | − 6 ou − 8 | `FadeScreen`, − 8 | fondu enchaîné d'UZDoom | — |
| Fonte quand | toute carte quittée | toute carte quittée, sauf une démo arrêtée | idem, sauf « warp » rapide ; réglage `r_wipe` | `mapwipe = Melt64` | fin et mort | fin de carte |
| Partie chargée | fondu seul | sans objet | aucune transition | celle de GZDoom | UZDoom | UZDoom |
| Moment | avant le chargement, écran noir pendant | idem | idem | après le chargement | pendant la partie | pendant la partie |
| Musique | arrêtée au début, sauf `continuemusiconexit` (MAP33) | arrêtée au début | idem Kex | GZDoom | UZDoom | UZDoom |
| Console pendant l'effet | s'ouvre et se ferme, l'effet continue | pas de console | bloquée (`r_wipe.cc` ne lit pas les touches) | bloquée | elle marche (l'effet passe pendant la partie) | idem |
| Partie, console ouverte | continue | — | continue | pause | pause (UZDoom) | pause (UZDoom) |

**Formule de la fonte** (`14019d5c0` pour une image, `14019d400` pour la copie, `14019da60` pour le tic, `14019d250` au départ). Chaque image est
faite à partir de la précédente, gardée en 8 bits par couleur :
- p part de 0 (une image est dessinée avant le premier tic) et gagne 1,5 par tic, jusqu'à 120 ;
- l'image est redessinée sur elle-même avec une opacité de 16 / 255, à partir de la ligne d = p / 6 (écran de 240 lignes) et sur 240 + d lignes : le
  rectangle de Kex (`1400961c0`) prend une largeur et une hauteur, pas un coin opposé. Elle est donc aussi étirée, et le bas descend deux fois plus
  que le haut. La première lecture (une simple descente) ne collait pas à la vidéo : l'image coulait 1,4 fois trop lentement ;
- puis le rouge gagne 2 × (1 − p / 360), arrondi en dessous : 2 à la première image, 1 ensuite ;
- à partir du 80ᵉ tic, ce qui est montré est multiplié par 245, 235… 5 / 255 (`14019d090`), mais l'image gardée continue de fondre ; fin au 105ᵉ tic.

**Fondu seul** (`14019ce30`, `14019d090`, `14019d220`) : la dernière image, fixe, multipliée par 255, 245… 5 / 255.

**Quatrième vidéo de l'utilisateur** (1 min 31, 60 images par seconde) : cinq fontes (menu principal deux fois, « Restart Level », mort, fin de MAP01) et
trois fondus (nouvelle partie, partie chargée, statistiques vers MAP02). La formule rejouée sur trois fontes, de la première image au noir, donne un
écart moyen de 1,1 niveau sur 255, le bruit de la compression. Hors du dépôt (données de compte lisibles dans la console).
- La montée de lumière au départ d'une carte n'est pas une transition (« Fondu d'entrée ») : 73 tics mesurés. Sur la partie chargée, 56 : elle reprend où
  elle en était dans la sauvegarde. UCZDoom sauvegarde aussi ce facteur.
- Titre et statistiques arrivent d'un coup, sans fondu d'entrée.

**Fait** : `d64_wipe.cpp`. `D64_LeaveScreen` est appelée avant que l'écran soit détruit (`G_DoCompleted`, `G_DoWorldDone`, `G_DoNewGame`, `G_InitNew`,
`G_DoLoadGame`, `D_StartTitle`), pas après le chargement comme les transitions d'UZDoom : la carte suivante et sa musique commencent quand l'écran
est noir. La dernière image est redessinée sans menu ni console. Entre les statistiques et un texte, le fondu seul (`D64_NextPicture`), comme Kex.

**Console** (cinquième vidéo de l'utilisateur, 15 s, hors du dépôt) : ouverte et fermée cinq fois pendant la fonte de Kex, qui garde son rythme ; elle est
dessinée par-dessus, pas prise dans l'image. Elle ne met jamais le jeu en pause : au départ de MAP02, la lumière monte derrière elle, et le tic de
la carte ne s'arrête que pour un menu (`14017f4c0`, `140148b90`). Dans UCZDoom, la boucle de la transition lit donc les touches et fait bouger la
console ; les menus ne s'ouvrent pas. Une commande validée pendant l'effet attend sa fin.

**Écarts voulus** :
- `d64_wipe 0` rend les transitions d'UZDoom (`wipetype`) ; `d64_consolepause 1` rend sa pause quand la console est ouverte.
- La console garde l'aspect et le glissement de celle d'UZDoom (celle de Kex apparaît d'un coup, sur 68 % de l'écran).
- Après une mort, UZDoom reprend la dernière sauvegarde s'il y en a une : la fonte est jouée aussi.
- Les touches appuyées pendant la fonte ne font pas passer l'écran suivant.
- Aucune transition en réseau, comme dans UZDoom.
- Boucle du titre (6.8), textes et fin (6.5), « Restart Level » (6.6a) : à leurs étapes.

### Étape 6.4b dans UCZDoom : les statistiques (23/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Fond | EVIL, toute la hauteur, pleine lumière | EVIL en (63, 25), moitié de lumière | EVIL en (63, 25), pleine lumière | réglage non trouvé | image à lui, par cluster | EVIL |
| Places | titres x 57, valeurs x 210, « % » x 248 ; y 60 / 78 / 99 / 120 | idem | idem | idem (bloc `statscreen`) | x 50, lignes de 26 ou 28 | lignes de 20 |
| Titres | tous dès le début, sauf « Time » | chacun avec son compteur | comme Kex | comme Kex | tous | tous |
| Compteur | + 4 par tic | + 4 | + 4 | + 2 | + 2 (UZDoom) | + 2 |
| Attente entre deux lignes | 61 tics | 91 tics | 61 tics | 60 tics | 1 s | 1 s |
| Temps | d'un coup ; minutes sans limite | d'un coup ; « --:-- » après une heure | comme Kex | d'un coup | compté | compté |
| Son de la carte suivante | seulement entre deux Lost Levels | toujours | comme Kex | non | UZDoom | UZDoom |
| Touches | tirer, utiliser | presque tous les boutons | tirer, utiliser | les commandes du joueur | n'importe laquelle | n'importe laquelle |
| Carte suivante | sous les compteurs | idem | idem | idem, sans mot de passe | second écran, ou le même (réglage) | sous les compteurs |
| Mot de passe | cartes 1 à 39 | cartes 2 à la dernière | cartes 1 à 33 | aucun | réglage `psw_enabled` | faux : somme de contrôle de la carte |
| Menu | ne s'ouvre pas | pas de menu | s'ouvre | s'ouvre | s'ouvre | s'ouvre |
| Musique | MUSDONE | idem | idem | idem | la sienne | la sienne |
| Pas d'écran | carte `nointermission`, ou cluster suivant `nointermission` | vers MAP32 | comme Kex | `NoIntermission` | `nointermission` | `nointermission` |

**Sixième vidéo de l'utilisateur** (1 min 11, 60 images par seconde, hors du dépôt : données de compte lisibles dans la console) : MAP01 en « Watch Me
Die! », 23 % de monstres, 9 % d'objets, 25 % de secrets, compteurs laissés jusqu'au bout. Tout concorde au tic près avec le code.

**Déroulement** (écran de 320 × 240 ; tic 0 = l'écran apparaît, d'un coup) :
- dès le tic 0 : nom de la carte et « Finished » en blanc (y 20 et 36, centrés), « Kills », « Items », « Secrets » et leurs « % » en rouge
  (192, 0, 0) ; mesuré sur la vidéo : 0,752 fois le blanc, soit 192 / 255 ;
- tic 1 : son 52. Tic 2 : premier compteur. Chaque valeur part de − 1 et gagne 4 par tic (3, 7, 11…). Quand elle dépasse le total, elle prend le
  total, avec le son 52. Son 1 à chaque tic compté dont le numéro (`14075b1fc`) est un multiple de 4 ;
- le compteur suivant commence 61 tics plus tard (`14075b1fc` − départ < 61 : rien) ;
- « Time » et le temps (y 120) apparaissent avec la dernière valeur des secrets ;
- 61 tics plus tard, d'un coup : « Entering » (y 145), la carte suivante (161), « Password » (187), le mot de passe (203). Son 52 seulement si les
  deux cartes ont un numéro au-dessus de 33 ;
- rien de tout cela s'il n'y a pas de carte suivante ;
- appui sur tirer ou utiliser : le premier donne toutes les valeurs, le second quitte (fondu) ; son 52 à chacun.
- Pourcentage : quotient entier ; 100 si la carte n'a rien à compter.
- Fond (`140140690`, `1400a6730`) : EVIL (196 × 192) agrandie à la hauteur de l'écran, centrée, avec un filtre lissé ; écart de 0,8 niveau sur 255
  avec la vidéo (1,8 sans filtre).
- `1401415a0` ferme les menus et met à 0 `1404af83d`, que le tic des menus (`1401472c0`) lit avant d'en ouvrir un.

**Mot de passe** (80 bits, 16 signes de 5 bits parmi `bcdfghjklmnpqrstvwxyz0123456789?`) :
| Octet | Contenu |
|---|---|
| 0 | carte × 4 + difficulté (0 à 3 ; « Nightmare! » y devient 0) |
| 1 | armes : tronçonneuse, fusil, super fusil, mitrailleuse, lance-roquettes, plasma, BFG, Unmaker (bits 0 à 7) |
| 2, 3 | balles, cartouches, cellules, roquettes : 4 bits chacune, en huitièmes du maximum (200, 50, 300, 50 ; le double avec le sac), arrondis au-dessus |
| 4 | santé et armure, en huitièmes de 200, arrondis au-dessus |
| 5 | type d'armure (bits 0 et 1), artefacts (2 à 4), sac (7) ; bits 5 et 6 jamais lus |
| 6 à 9 | deux contrôles des trois mots précédents, octet fort d'abord : l'inverse de leur somme, puis l'inverse de leur « ou exclusif » |

Puis chaque octet, dans l'ordre, est mêlé par « ou exclusif » à un autre (1, 8, 9, 5, 6, 2, 7, 0, 4, 3). Preuve : le mot de la vidéo,
`CG5K ZBPS TTPT N1K8`, passe les deux contrôles et donne MAP02, difficulté 3, fusil, 32 cartouches (6 / 8), santé 92 (4 / 8), armure verte 100 (4 / 8).

**Totaux** : ceux d'UCZDoom comparés au WAD (drapeaux `MF_COUNTKILL` et `MF_COUNTITEM` de la table de Kex, options, secteurs secrets) : 160 cas
(40 cartes, 4 difficultés), 157 égaux ; les trois autres ont un ou deux monstres coincés, retirés comme dans Kex (`140163410`).

**Fait** : `Doom64KexStatusScreen` (`filter/doom64/zscript/ui/statscreen/doom64_statscreen.zs`), `d64_password.cpp` (écriture et lecture),
`d64_statscreen.cpp` (fond lissé, réglage, menus). Textes de `Doom64.kpf` (`in_kills`…), donc dans la langue du jeu.

**Écarts voulus** :
- `d64_statscreen 0` rend l'écran d'UZDoom, avec ses réglages et son second écran, sur l'image EVIL.
- Le son du compteur suit les tics de l'écran, pas ceux du jeu : dans UZDoom, plusieurs tics d'écran peuvent passer pendant un seul tic de jeu.
- Carte suivante de numéro 40 ou plus (mods) : pas de mot de passe. Kex affiche celui d'un écran précédent, ou seize « b ».
- « Nightmare! » (31/12/2026) : bit 6 de l'octet 5 (`0x40`), celui que la Team GEC a pris dans DOOM64-RE, dont les mots marchent donc aussi. La difficulté de l'octet 0 est alors
  3 : Kex, la N64 et Doom64EX ne lisent pas ce bit (relu dans les trois) et donnent « Watch Me Die! », avec les mêmes objets.
- Tirer et utiliser au même tic pendant le compte : tout s'affiche. Kex reste alors bloqué sur des valeurs incomplètes jusqu'à l'appui suivant.
- `wi_autoadvance` (UZDoom) fait partir l'écran tout seul, une fois tout affiché.
- Coopératif et deathmatch : écrans d'UZDoom (Kex n'a pas ces modes).
- Fin du jeu et textes : étape 6.5. Taper un mot de passe : étape 6.7a.

### Étape 6.5a dans UCZDoom : les textes et la fin du jeu (23/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Une ligne | 43 tics, 15 après un appui | 32 tics, un appui n'accélère pas | 43 tics, un appui n'accélère pas | en fondu, `TextSpeed` 2 | en fondu, vitesse réglable | ses propres textes |
| Place, couleur | centré autour de y 120, blanc | y 15, 43 ou 71, gris (192) | comme Kex | y 15, 43 ou 71 | réglée page par page | — |
| Fond | toute la hauteur de l'écran | EVIL en (63, 25), moitié de lumière ; FINAL, 160 / 255 | place `pic_x`, `pic_y` | `PicPosition` 64, 30 | plein écran | — |
| Avant le texte | 32 tics | rien (EVIL), 27 tics (FINAL) | 32 tics | 64 tics à la fin | fondu | — |
| Après un appui, à la fin | le texte monte, 240 tics | monte tout seul, 216 tics | comme Kex | monte tout seul, 248 tics | fondu des lignes ou montée | — |
| Fin du jeu | la carte suivante n'existe pas | numéro de carte 34 ou plus | la carte suivante n'existe pas | `next = "Doom64_End"` | carte `CAST` | fin de Doom II |
| Musique | celle du cluster, sinon silence | silence ; musique de la fin | comme Kex | `NOSOUND` ; MUSFINAL | la sienne | la sienne |
| Menu | ne s'ouvre pas | s'ouvre | ne s'ouvre pas | s'ouvre | s'ouvre | s'ouvre |

**Septième vidéo de l'utilisateur** (7 min 20, 60 images par seconde, hors du dépôt : données de compte lisibles dans la console) : MAP08 vers MAP09 sans
appuyer puis en appuyant, fin de MAP28 deux fois, un tour complet du défilé.

**Déroulement du texte** (départ `14013e5c0`, tic `14013eb40`, appui `14013eaf0`, dessin `14013ed80`) :
- l'image du cluster remplit la hauteur de l'écran, comme EVIL dans les statistiques. `pic_x` et `pic_y` sont lus, mais ne servent pas ;
- un compteur monte de 8 par tic jusqu'à 255 : 32 tics sans texte. Avec `scrolltextend`, il donne aussi la lumière de l'image, qui sort du noir ;
- n lignes tous les 14 pixels, à partir de y = 120 − 7 × n. La ligne en cours gagne 6 d'alpha par tic ; à 255, la suivante commence. Mesuré : 43,0 tics
  par ligne ;
- appui (tirer ou utiliser) : 18 par tic pour toutes les lignes qui restent. Mesuré : 15,0 tics ;
- quand tout est écrit, un appui continue : carte suivante, avec un fondu. Avec `scrolltextend`, le texte monte d'abord d'un pixel par tic ;
- après la montée, le défilé arrive d'un coup, si le texte est un texte de sortie (`exittext`). Sinon, la carte suivante ;
- une ligne vide compte comme une ligne ; le texte s'arrête avant une dernière ligne vide.

**Quand** (`1401418b0`) : le cluster change, et celui de la carte suivante a un texte d'entrée, ou celui de la carte finie un texte de sortie. Une carte
suivante qui n'existe pas n'a pas de cluster : il reste le texte de sortie. MAP28 (cluster 6) et MAP39 (cluster 7) en ont un, avec `scrolltextend`. MAP40
n'a pas de cluster : `140140d70` ne trouve pas la carte et revient au titre.

**Fait** : `Doom64StoryScreen` (`filter/doom64/zscript/ui/intermission/doom64_story.zs`), `d64_story.cpp` (choix du texte). Une sortie vers une carte absente
termine le jeu, au lieu d'écrire un message. `d64_checkmaps` suit les copies de special : MAP30 mène à MAP13.

**Écarts voulus** :
- `d64_storyscreen 0` rend l'écran de texte d'UZDoom.
- Si le cluster fini a un texte de sortie et que le suivant existe, UCZDoom montre ce texte de sortie. Kex montre alors le texte du suivant, même
  vide. Aucun cas dans le jeu.
- Les textes qu'un mod écrit pour une carte (`exittext` d'une carte, séquences de fin) restent à UZDoom.

### Étape 6.5b dans UCZDoom : le défilé (24/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Personnages | 14 monstres et le joueur | idem | idem | idem (`D64CAST.TXT`) | plus de personnages (réglages) | défilé de Doom II |
| Place du sprite | (160, 180), échelle 1 | (160, 190) | (160, 180) | y 180 | y 180 environ | — |
| Lumière | + 2 par tic jusqu'à 250 | jusqu'à 192 | jusqu'à 250 | 2, 250 | fondu rouge | — |
| Spectre, âme perdue, diablotin cauchemardesque | 48, 192, 180 / 255 | idem | tous opaques | acteurs à part | 0,19 et 0,67 | — |
| Attaque | images 12 à 24 | 12 à 24 (20 pour le Mancubus) | comme Kex | comme GZDoom | comme Doom II | — |
| Tourner | touches de rotation, stick droit | gauche, droite | touches de rotation | flèches et croix, quel que soit le réglage | pas de côté | — |
| Flèches gauche et droite au départ | liées à « tourner » (`default.cfg`), la croix de la manette aussi | croix de la manette | tournent | liées à « tourner » | — | — |
| Tuer | toute autre touche de jeu, si aucune n'est tenue | les autres boutons | toute autre touche de jeu | n'importe laquelle | idem | — |
| Cadavre | 30 tics | 30 | 30 | GZDoom | — | — |
| Cyberdemon tué | 30 tics sur sa première image de mort | 10 | 30 | — | — | — |
| Menu | s'ouvre et arrête tout, musique comprise | s'ouvre | s'ouvre | s'ouvre | s'ouvre | s'ouvre |

**Quand** (`14013eb40`) : après un texte de **sortie** qui monte (`scrolltextend`), que la carte suivante existe ou non. Un texte de sortie sans
`scrolltextend` mène à la carte suivante, ou au titre si elle manque. Dans le jeu : MAP28 et MAP39.

**Règle** (départ `14013f130`, tic `14013f2b0`, personnages `1403e30a0`), une fois par tic :
- lumière + 2, jusqu'à 250 ; elle repart de 0 à chaque personnage ;
- vivant : un appui sur « tourner à gauche » le tourne de + 1 huitième, « à droite » de − 1 (`DAT_140727e08`). Sinon, une touche de jeu alors qu'aucune
  n'était tenue le tue : son 2 (fusil), son de mort de sa fiche, état de mort ;
- durée de l'image − 1 ; tant qu'elle est positive, rien d'autre ;
- image sans durée ou sans suite : personnage suivant, avec son cri. Un cadavre reste donc 30 tics (durée − 1 comptée 30) ;
- sinon image suivante, avec le son des attaques. À la 12ᵉ, attaque : missile, puis mêlée, en alternance **d'un personnage à l'autre** ; celle qui existe
  si l'autre manque. À la 24ᵉ, ou de retour à l'état de marche, on recommence ;
- le deuxième état d'attaque du joueur (7) le ramène à la marche.

| Personnage | Cri | Mort | Attaque : image et son |
|---|---|---|---|
| Zombieman, Shotgun Guy | 27, 28 | 40, 41 | missile 1 : 1, 2 |
| Imp, Nightmare Imp | 30 | 43 | missile 1 : 91 ; mêlée 2 : 38 |
| Demon, Spectre | 32 | 45 | mêlée 1 et 2 : 37 |
| Lost Soul | — | 12 | missile 1 : 36 |
| Cacodemon | 33 | 46 | missile 2 : 91 |
| Hell Knight, Baron | 59, 34 | 60, 47 | 2 : 91 (missile et mêlée) |
| Arachnotron | 64 | 65 | missile 1, 3, 5… : 3 |
| Pain Elemental | 61 | 63 | missile 3 : 36 |
| Mancubus | 69 | 71 | missile 1, 3, 5 : 91 |
| Cyberdemon | 35 | 48 | missile 1, 3, 5 : 9 |
| Our Hero | — | 39 | missile 1 : 56 |

**Dessin** (`1401404b0`, `14013fbb0`) : EVIL sur toute la hauteur, puis le nom en grande police, centré, y 208, (255, 0, 0), puis le sprite par-dessus,
avec ses décalages, son retournement, sa palette, sa transparence et le filtre 3 points.

**Fait** : `Doom64CastScreen` (`filter/doom64/zscript/ui/intermission/doom64_cast.zs`), `Screen.D64DrawSprite` et `d64_cast` (`d64_story.cpp`). Les images
et les durées sont celles des états de nos classes : un mod qui remplace un monstre le voit ici, avec ses sons.

**Erreur corrigée** : `Doom64Player` gardait la mort de Doom, qui a une image de plus. Son cadavre s'arrêtait sur `PLAY N`, la première image des
morceaux, et les morceaux finissaient sur `PLAY W`, qui n'existe pas. États 10 à 24 de Kex : `HIJKL` 10 tics puis `M` ; `NOPQRSTU` 5 tics puis `V`.

**Écarts voulus** :
- Les flèches et la croix de la manette tournent le personnage même liées à autre chose (dans Kex, seulement les touches liées à « tourner »). Les
  réglages de départ d'UZDoom ne lient pas les flèches ; ceux de Doom 64 le font maintenant (`filter/doom64/engine/defbinds.txt`), pour jouer aussi.
- Le stick droit tourne par huitièmes de tour, à chaque poussée ; dans Kex, il tourne sans à-coups.
- `d64_cast` montre le défilé sans finir le jeu. La touche « fin de partie » (`menu_endgame`) ramène au titre, en attendant le menu de l'étape 6.6a.
- `d64_storyscreen 0` : texte d'UZDoom, puis l'écran-titre, sans défilé.

### Étape 6.6a dans UCZDoom : les menus (24/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Principal | 115, 70, sous « DOOM 64 » | New Game et Options, 115, 190 | 112, 150, lignes de 18 | 115, 162 | 115, 105, avec Save Game | 108, 138 |
| Pause | menu à part, 112, 80 | 122, 80, quatre lignes | 112, 80, sept lignes | menu à part, 122, 80 | même menu qu'au titre | même menu qu'au titre |
| Campagne | si débloquée | — | — | — | épisodes d'UZDoom | épisodes de Doom |
| Oui / Non | 144, 96 | 142, 100 | 144, 112 | boîte de GZDoom | boîte d'UZDoom | boîte d'UZDoom |
| Crâne | − 37, − 9, 8 images | idem | − 40, 8 images | − 37, − 8 | − 37, − 8 | − 38, − 7 |
| Fondu | 20 par tic | 20 par tic | durée réglable | `MENUFADE` | fondu à lui | classe à lui |
| Fond | assombri de moitié | assombri | assombri | GZDoom | UZDoom | UZDoom |
| Musique en pause | coupée | coupée | coupée | GZDoom | UZDoom | UZDoom |
| Sauvegardes | 10 places et rapide | mot de passe | 10 places | GZDoom | UZDoom | UZDoom |

**Règle** (tic `1401472c0`, dessin `140144d60`), une fois par tic :
- quand un menu en remplace un autre, l'alpha perd 20 par tic ; quand il n'en reste plus que 20, il passe à 0 et le menu change : 13 tics. Puis + 20
  jusqu'à 255 : 13 tics. Choisir, revenir et la souris attendent 255 ; monter et descendre, non ;
- liste (`140143a20`, `140143af0`) : à partir de la première ligne visible, on ajoute 20 par ligne ; dès que y atteint 181 × échelle, la suite est cachée
  derrière « ▼ More… », sauf s'il ne reste aucune ligne. Le début de la liste avance pour que la ligne choisie se voie ;
- ligne choisie gardée dans la fiche (`+0x34`) quand on part vers un autre menu ;
- échelle (`140144b30`) : 1, plus 1 − 200 / largeur du texte le plus long s'il atteint 200 ;
- souris (`1401460f0`) : choisit la ligne sous elle (largeur du texte, 20 de haut), seulement quand elle bouge. Un clic choisit la ligne en cours, où qu'il soit ;
- molette (`140148400`) : un cran vers le bas fait avancer la liste d'une ligne si « ▼ More… » est affiché, un cran vers le haut la fait reculer si « ▲ More… » l'est. Aucun son. La ligne choisie
  reste dans la partie visible, puis la ligne sous le pointeur est choisie. RE n'a pas de souris ; Doom64EX (`M_Scroll`) défile aussi d'une ligne ; les menus en liste de GZDoom et d'UZDoom
  ignorent la molette (oubli de la 6.6a, corrigé le 24/12/2026) ;
- lettre (`1401470e0`) : la ligne suivante qui commence par elle ;
- sons : 18 pour bouger, 1 pour choisir et revenir ; aucun à l'ouverture ni à la fermeture.

**Musique** : `140194f70` arrête les sons **et la musique** à l'ouverture de la pause, dans tous les états sauf le titre ; `140195050` les rend. Preuve : le son
tombe à zéro dans la vidéo du 22/12 (13 à 33 s), et pendant le défilé dans celle du 23/12 (439 s).

**Actions** : nouvelle partie `14014abd0` (carte 1) et `14014ac50` (carte 34) ; menu principal `14014acd0` ; recommencer `14014ad20`, qui met le joueur dans
l'état « à recréer », donc la carte repart avec les armes de départ (`140140990`).

**Lost Levels** : `g_unlocklostlevels` est mis à 1 au départ du défilé (`14013f130`) et par un mot de passe (`140152f00`), puis la configuration est écrite. Tant
que ni lui ni `g_unlockfeatures` ne l'est, « New Game » mène tout de suite à la difficulté (`1401472c0`).

**Fait** : `Doom64ListMenu`, `Doom64PauseMenu`, `Doom64ConfirmMenu` (`filter/doom64/zscript/ui/menu/doom64_menus.zs`), leurs lignes dans
`filter/doom64/menudef.txt`, `d64_menus.cpp` (quel menu ouvrir, recommencer, retour au titre, Lost Levels). Le crâne est découpé dans `SYMBOLS` au chargement.

**Titre** (`14013d3b0`, `14013ced0`) : `gfx/Doom64_HiRes.png` en (56, 57), 208 × 108 sur 320 × 240, opacité 80 / 255 sur fond noir (mesuré 0,308, calculé 0,314).
Déjà fait (`d64_title.cpp`), pour que les menus se lisent ; le reste de l'écran-titre : « Étape 6.8a ».

**Écarts voulus** :
- Choix de l'utilisateur : pas de Bethesda.net, News, Achievements ni profil ; charger et sauvegarder gardent l'écran d'UZDoom.
- « No » est toujours choisi d'avance ; Kex retient « Yes » si on revient en arrière dessus.
- « Options » ouvre celles d'UZDoom jusqu'à l'étape 6.6c. « Features » : « Étape 6.6b ». « Start » : « Étape 6.8a ».
- `d64_menus 0` rend les menus d'UZDoom. `d64_unlocklostlevels 1` débloque les Lost Levels sans finir le jeu ; `d64_cast` ne les débloque pas.
- Un mod qui a son propre `MainMenu` le garde ; ses épisodes ne sont jamais bloqués.

### Étape 6.6b dans UCZDoom : « Features » et la sauvegarde rapide (24/12/2026)
| Point | Kex | DOOM64-RE | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Menu | dans la pause, si débloqué | idem | dans la pause | — | — | — |
| Lignes | 6 | 5 dans le jeu vendu, 12 dans RE | 9 : aussi monstres figés, murs traversables, fil de fer | — | — | — |
| Place ; valeurs | 40, 50 ; + 144 | 40, 50 ; + 130 | 56, 56 | — | — | — |
| Flèche | − 16, − 2 | − 10, − 1 | à lui | — | — | — |
| Cartes | toutes, sauf MAP33 | 1 à 27, départ sur la carte en cours | 1 à 32 | — | — | — |
| Invulnérable dans MAP32 | permis, mais retiré au départ | refusé | permis | — | — | — |
| Clés | les trois couleurs de la carte jouée | celles posées dans la carte | les six | — | — | — |
| Munitions | 200, 50, 300, 50 | maximum du joueur | sac à dos, puis maximum | — | — | — |
| Sauvegarde rapide | une place à elle, sans question | — | place à choisir, puis une question | GZDoom | UZDoom | UZDoom |

Vérifié sur une vidéo de l'utilisateur (24/12/2026, 4 min 36) : les six lignes, avec leur effet en jeu.

**Menu** (fiche `14002f340`, valeurs `14014f3a0`) : petite police blanche, une ligne tous les 10 ; flèche fixe (signe 0x4e de `SYMBOLS`, le même que la flèche droite de la
grande police). Colonne des valeurs à + 144, ou plus loin si un texte est long (+ 4 par ligne), et le menu recule alors de moitié ; en espagnol, 30 et + 180. Son 19 à chaque action.
- **Warp To Level** (`14014f2a0`, `14014f8c0`) : liste de MAP01 à la première carte absente. Gauche et droite, sans boucler, son 19 ; l'index 0x20 (MAP33) est toujours sauté. Le libellé
  suit `classtype` : 1 « Fun », 3 « Lost ». Entrée : son 1, hasard remis à 0, joueur recréé (armes de départ), fonte. Le choix est retenu jusqu'à la fermeture du jeu.
- **Invulnerable** (commande `god`, `14017fc70`) : bit 2 des triches. `P_DamageMobj` (`14015ec10`) sort après la poussée et avant les dégâts, quels qu'ils soient : même un téléport sur le
  joueur ne le tue pas.
- **Health Boost** (`14014ef30`) : santé à 100, même si elle était plus haute. « 100% » s'affiche jusqu'à la fermeture du menu, comme pour les deux lignes suivantes.
- **Security Keys** (`14014efb0`) : une clé par couleur, carte ou crâne selon le relevé fait au départ de la carte (`1406690d0`).
- **Weapons** (commande `giveweapons`, `14017fdb0`) : pour chaque arme, deux chargeurs, puis l'arme si elle manque, qui devient l'arme demandée. À la fin : 200 balles, 50 cartouches,
  300 cellules, 50 roquettes, même avec un sac à dos. Avec les armes de départ, c'est l'Unmaker qui monte.
- **Map Everything** (commande `showmap`, `140134f30`) : bit 0x40 des triches ; lignes et sols non vus, et triangles.
- Les triches restent d'une carte à l'autre et dans les sauvegardes (`14016cde0`) ; `140140990` les efface quand le joueur est recréé.
- **MAPINFO** (`14017eb30`, `14017ee20`) : `forcegodmode` donne l'invulnérabilité au départ de la carte et la retire à la fin ; `clearcheats` la retire au départ, aussi après un chargement.
- L'avertissement jaune sur les succès ne s'affiche que si le service de succès répond.
- **Débloqué** par `g_unlockfeatures` : special 253 (MAP32 seulement) ou mot de passe. La ligne est dans trois des six listes de la pause : en jeu, joueur mort, pendant le défilé.

**Mots de passe secrets** (`140143dc0`), détail à l'étape 6.7a : `RVNH 3CT1 CD3M 0???` débloque la 4ᵉ démo ; `K41S 3R?W 4S?H 3R3?` et `???0 3?15 ?198 3???` débloquent tout et ouvrent un menu
caché, « Development » (`14002ec50`, `14014e790` : triches et statistiques du moteur).

**Sauvegarde rapide** (`1401472c0`, `140170500`) : F6 écrit `quicksave.sav`, titre « Quicksave », sans question, seulement en jeu et joueur vivant ; puis « Quick saved... » sur la ligne blanche.
F9 le charge s'il existe, aussi depuis le titre. Rien quand un menu est ouvert.

**Réglages** (`1401472c0`, détail à l'étape 6.6c) : sur une ligne à valeurs, Entrée et droite donnent la suivante, gauche la précédente, en boucle, son 19. Sur une réglette, gauche et droite
tenues changent la valeur d'un pas par tic, son 17 tant qu'une borne n'est pas atteinte. Une ligne de touche attend un appui, 5 tics après avoir été choisie.

**Fait** : `Doom64FeaturesMenu` (`doom64_menus.zs`), lignes dans `menudef.txt`, `d64_features.cpp` (cartes, triches, `forcegodmode`, `clearcheats`), drapeau `CF_D64ALLMAP` lu par la carte
automatique en plus de `am_cheat`, sauvegarde rapide dans `d64_menus.cpp`.

**Image limitée au blanc** (correction de la 6.6a) : Kex dessine dans une image de 8 bits par couleur. Après la luminosité (étape 2.4b), une couleur ne dépasse donc pas 255, et la pause l'assombrit à
128 au plus. L'image d'UZDoom garde les valeurs au-dessus du blanc : dans la pause, les couleurs vives restaient trop claires. Mesuré sur les triangles de la carte automatique : bleu (48, 112, 180) au
lieu de (48, 112, 126), rouge 164 au lieu de 125. `D64_DrawDisplayBrightness` finit maintenant par garder, couleur par couleur, le minimum de l'image et du blanc (`STYLEOP_Min`, ajouté aux trois
rendus) : (48, 112, 128) et 128.

**Poussée** : `AActor::DoSpecialDamage` d'UZDoom annulait tout quand le joueur est invulnérable par triche ; un joueur de DOOM 64 est maintenant poussé, comme dans Kex.

**Écarts voulus** :
- pas d'avertissement jaune : UZDoom n'a pas de succès ; pas de « Features » en réseau ;
- joueur mort : santé et armes sans effet (dans Kex, elles s'écrivent, mais le joueur reste mort) ;
- une touche gauche ou droite tenue continue d'avancer, comme dans les autres menus d'UZDoom ;
- `d64_quicksave 0` : questions d'UZDoom ; `quicksaverotation` garde la priorité. Les sauvegardes rapides sont dans la liste de l'écran de chargement d'UZDoom.

### Étape 6.6c dans UCZDoom : les réglages (24/12/2026)
Vérifiée dans Kex (tic `1401472c0`, dessin `140144d60`, souris `1401460f0`, échelle `140144b30`, largeur d'un texte `140195870`, fiches `14002b630` à `14002cfe0`, « Reset to Defaults » `140149430`,
langues `14014bbc0`, souris en jeu `140180fb0`, sang `14018e2d0`), sur une vidéo de l'utilisateur (Display, Sound et Bindings, avec leur effet en jeu, 6 min 18), dans RE (`m_main.c`), Doom64EX
(`m_menu.cc`), DZDoom, puis DOOM 64 CE et Unseen Evil.

**Échelle, enfin expliquée** : `140195870` compte la fin du texte comme un signe inconnu, soit **6 de plus** que ce qui est dessiné. Avec cela, la règle de `140144b30` donne les mesures : Display
1,242 (1,2426 sur la vidéo), Video 1,639 (1,64).
- Ligne simple ou réglette : trop longue à partir de 200 × échelle de départ ; ligne à valeur ou touche : à partir de la colonne ; la place est alors la colonne − 20.
- Échelle = échelle de départ + 1 − place / largeur, pour la ligne qui en a le plus besoin. Colonne = `((échelle − départ) × échelle + 1) × colonne`, tronquée : 187 pour Display, mesuré 187.
- Le titre d'un menu réduit est centré avec ces 6 de plus : 3 plus à gauche. À l'échelle 1, il est centré sans eux.

**Lignes** (sorte en `+0x18`) :
- **valeurs** (0 et 2) : texte et numéro par paires. Entrée, clic et droite : la suivante ; gauche : la précédente ; en boucle ; son 19 ;
- **réglette** (1) : barre (signe 0x44 de `1403ed710`, 108 × 11) à y + 20 ; bouton (0x45, 6 × 11) à x + 4 − (int)(3 − 100 × place). La ligne prend 40. Touches gauche et droite **tenues** : un pas par
  tic, son 17 ; au bout, la valeur s'arrête sur la borne, sans son. Entrée ne fait rien ;
- **souris** sur une réglette : bouton tenu n'importe où sur la ligne ou la barre (de x à 320, de y à y + 31) ; place = (pointeur − début − 4) / (longueur − 8), arrondie au pas (dernière valeur / pas,
  donc 212 pas pour le champ de vision) ; s'arrête dès que le pointeur sort ; son 17 une fois par tic, seulement si la valeur change.

| Réglage de Kex | Bornes, pas, départ | Dans UCZDoom |
|---|---|---|
| `r_brightness` | 0 à 2, 0,02, 1 | `d64_displaybrightness` |
| `g_brightness` | 0 à 100, 1, 50 | `d64_brightness` |
| `st_showhud`, `st_showmessages`, `r_filtering` | Off, On ; On | `screenblocks` (12 ou 10), `show_messages`, `d64_filtering` |
| `r_antialiasing` | Off, SMAA (7), FXAA (5), FXAA-Fast (6) ; Off | `gl_fxaa` : 0, 3, 1 |
| `cl_engineFPS` | 60, 120, 144, 240, fréquence de l'écran, Max ; 60 | `vid_maxfps`, Max = 0 (sans limite) |
| `r_fov` | 74 à 140, 0,66, 74 | `fov` = 2 × atan(tan(v / 2) / tan(37°)) : 90 à 149,3 (voir « Champ de vision ») |
| `r_greenblood` | 0, 1 ; 0 | `d64_greenblood` |
| `snd_musicvolume`, `snd_volume` | 0 à 1, 0,01 ; 0,5 et 0,85 (`default.cfg`) | `d64_musicvolume`, `d64_soundvolume` (étape 7.2) |
| `cl_mbasesensitivity`, `cl_msensitivityx` | 0 à 0,8, 0,01, 0,5 ; 1 à 10, 0,09, 5 | `m_sensitivity_x`, `m_yaw`, cent pas chacun |
| `cl_maccel`, `cl_mousesmooth` | 0 à 20, 0,2, 0 ; 1 à 4, 1 | `d64_mouseaccel`, `d64_mousesmooth` |
| `g_language` | allemand, anglais, espagnol, français, italien | `language` |

- **Luminosité globale** : une couche × (1 + min(r, 1)), puis une seconde × (1 + (r − 1)) : × 4 à fond, soit deux fois le départ. Mesuré × 2,05 sur la vidéo ; ambiante à 0 et à 100 : × 0,64 et × 1,34
  (calcul 0,67 et 1,33). Notre image faisait déjà cela depuis la 2.4b, mais pas les lignes de la carte automatique (× 3) : corrigé.
- **Sang vert** : au dessin, le sprite 0x1f (`BLUD`) devient 0x7e (`GBLD`), tous deux dans le WAD. Rien d'autre ne change de couleur.
- **Souris** : à chaque pas de 1 / 60 s, angle = X × dx / max(1, (1 − générale) × 4096 × (1 − a / 21)) degrés, puis signe × |angle| ^ (1 + a / 21) si a > 0. Lissage sur n pas : (deux fois ce pas + les
  n − 1 précédents) / n ; le pas présent compte bien deux fois, donc le total tourne un peu plus que sans lissage.
- **« Reset to Defaults »** (`140540e20`) : titre en y 14, « Continue » et « Cancel » en (120, 90), « Cancel » choisi. Remet les réglages du menu d'avant, puis y revient. Son 1.
- **Images des menus** (`1401962e0` : crâne, flèche, réglette) : lues un peu plus loin que leur bord dans `SYMBOLS` (0,001 de sa largeur, 0,005 de sa hauteur, soit 0,775 pixel) et dessinées à leur
  taille entière : elles paraissent une demi-unité plus haut. Les lettres n'ont pas ce décalage. Nos crâne et flèche des étapes 6.6a et 6.6b sont corrigés aussi.
- **Langue** : le choix agit tout de suite, sans son, et le menu reste ouvert.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Options | Input, Sound, Display, Language, Video, Password | Control Pad, Control Stick, Volume, Display, Password | Controls, Setup, Sound, Display, Video, Password, Network, Region | options de GZDoom | options d'UZDoom et « Features » à lui | options d'UZDoom |
| Réglette | un pas par tic, son à chaque pas | un pas par tic, son un pas sur deux | un pas par tic | GZDoom | UZDoom | UZDoom |
| Luminosité | globale et ambiante | ambiante, 0 au départ | une, 0 à 100 | réglage à lui | — | — |
| Volumes au départ | 0,5 et 0,85 | 80 sur 100 | 80 sur 100, plus un gain (0 à 2, 1 au départ) | musique 0,5, sons 1 (`doom64.ini`) | UZDoom | UZDoom |
| Champ de vision | 74 à 140 | non | non | GZDoom | UZDoom | UZDoom |
| Sang vert | oui | non | oui, avec la région du jeu | non | — | — |
| Souris | générale, X, accélération, lissage | — | X, Y, accélération | GZDoom | UZDoom | UZDoom |

**Fait** : `Doom64SettingsMenu`, `Doom64ResetMenu` et leurs lignes (`doom64_settings.zs`), listes dans `menudef.txt`, `Doom64Menus.IsKeyHeld` (touche tenue, clavier ou manette), `d64_mouse.cpp`,
`D64_GreenBlood`. F4 ouvre « Options » de Kex.

**Écarts voulus** :
- une ligne en plus, « Toutes les options » (choix de l'utilisateur) ; « Controller » et « Video » ouvrent les écrans d'UZDoom (idem) ;
- pas de SMAA ; souris, images par seconde, anticrénelage et langue sont communs à tous les jeux d'UZDoom : « Reset to Defaults » leur rend la valeur de départ d'UZDoom ;
- une valeur choisie ailleurs et absente de la liste est affichée telle quelle (500 images par seconde au départ) ;
- UZDoom tourne la vue dès que la souris bouge : l'accélération et le lissage sont répartis sur chaque mouvement, avec le même total par pas ;
- image réduite (`screenblocks` sous 10) : entourée des briques `CASFL97` du WAD, sans cadre. Kex ne réduit pas l'image.

### Étape 6.6d dans UCZDoom : les touches (24/12/2026)
Vérifiée dans Kex (dessin `140144d60` et `140144630`, tic `1401472c0`, touches `140148400`, souris `1401460f0`, « Reset Bindings » `14014d680`, noms des touches `14004ed20` et `14004edd0`, commandes
`140138cf0` et `140180b20`, armes `14017fa90` et `1401806e0`), sur la vidéo de l'utilisateur (Bindings, une touche changée, « Reset Bindings »), dans RE (`m_main.c`, `p_user.c`), Doom64EX (`m_menu.cc`,
`g_actions.cc`, `p_user.cc`), DZDoom (`doom64.ini`), puis DOOM 64 CE et Unseen Evil.

**Menu « Bindings »** (`140540830`, fiche `14002d4f0`) : place (104, 80), titre en y 30, échelle 1,5, colonne 176. « Reset Binds », 29 commandes, « Return ».
- Touches à droite, en blanc (255), « Unbound » sinon. S'il y en a plusieurs : une à la fois, **50 tics chacune** (`tic / 50 % n`), dans l'ordre clavier, souris, manette ; toutes les lignes changent
  ensemble.
- Échelle et colonne selon la règle de la 6.6c : 1,5 et 176 en anglais ; 1,939 et 325 en français ; 1,839 et 285 en allemand et en espagnol ; 1,949 et 329 en italien.
- Souris : une ligne va de son texte jusqu'à x = 320, sur 20 de haut.
- **Capture** : Entrée ou clic, son 1. L'écran, menu compris, est multiplié par 0x40 / 255. « Enter input for » centré en y 96, la commande en y 116, couleur (192, 192, 192), à l'échelle 1. Rien
  n'est lu pendant 5 tics. Ensuite, clavier, boutons de la souris, molette ou manette : une touche déjà liée à la commande est retirée, une autre est ajoutée (elle garde ses autres commandes). Sans son.
  Une touche liée à `menu_activate` (Échap, Start) annule. Après une touche, le menu n'écoute rien pendant 10 tics.
- **« Reset Bindings »** (`140540c20`) : titre en y 14, « Continue » et « Cancel » en (120, 90), « Cancel » choisi. Toutes les touches sont effacées, puis celles de `default.cfg` sont relues.

**Noms des touches** : `$key_…` de `Doom64.kpf`, donc dans la langue du jeu ; sinon le nom anglais de la table (« Mouse Left », « Mouse Wheel Up », « Gamepad A », « D-Pad Left », « Right Trigger »…).
Les lettres et les signes sont ceux du clavier branché : sur un clavier français, Kex écrit « Z » pour la touche à gauche de E. Les sticks ne sont pas des touches.

**Armes** : `weapon n` demande l'arme n de la N64 : 0 tronçonneuse, 1 poing, 2 pistolet, 3 fusil, 4 super fusil, 5 mitrailleuse, 6 lance-roquettes, 7 plasma, 8 BFG, 9 Unmaker.
- 1 donne la tronçonneuse si on l'a et qu'elle n'est pas en main ; 3 donne le super fusil de la même façon. 0 et 4 les donnent directement ; ils n'ont pas de touche au départ.
- Arme suivante, précédente (`1401806e0`) : dans l'ordre ci-dessus, à partir de l'arme demandée, **sans boucler**. Avant la tronçonneuse vient le poing.
- Aucun test des munitions, ni ici ni pour `weapon n`.

**Course automatique** (`+autorun`) : bascule, puis « Autorun: On » ou « Autorun: Off » sur la ligne blanche des objets. Allumée, la touche « Speed » fait marcher.

**Touches de départ** (`default.cfg`) : flèches pour tourner, Z Q S D (W A S D), E utiliser, Espace courir, Verr. Maj course automatique, 1 à 8 armes, Tab carte, R et Q zoom de la carte, F5 capture,
F6 et F9 sauvegarde rapide, clic gauche tirer, molette vers le haut arme suivante. Clic droit : `jump`, une commande qui n'existe pas dans Kex. Manette : A et gâchette gauche utiliser, gâchette droite tirer,
gâchettes hautes armes, appui sur le stick gauche course automatique, Back carte, croix gauche et droite tourner, croix haut et bas zoom de la carte.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Liste | 29 commandes | Control Pad : 13 commandes, 5 réglages prêts | 38 commandes, par sujet, et les touches fixes | celle de GZDoom | celle d'UZDoom, plus 5 à lui | celle d'UZDoom |
| Plusieurs touches | une à la fois, 50 tics | un seul bouton, qui clignote | à la suite sur la ligne | à la suite | à la suite | à la suite |
| Capture | écran au quart, « Enter Input For » | le bouton est pris tout de suite | écran noir, « Press New Key For » | GZDoom | UZDoom | UZDoom |
| Touche déjà liée à la ligne | retirée | — | remise | remise | remise | remise |
| Retirer toutes les touches | non | — | Suppr | Retour arrière | Retour arrière | Retour arrière |
| Remettre au départ | « Reset Binds » | un des 5 réglages | non | GZDoom | UZDoom | UZDoom |
| Une touche, plusieurs commandes | oui | non | non | non | non | non |
| Arme suivante | sans boucler, munitions ignorées | idem | boucle, munitions ignorées | GZDoom : boucle, avec munitions | UZDoom : idem | UZDoom : idem |
| Molette vers le haut | arme suivante | — | au choix du joueur | arme précédente | celle d'UZDoom : précédente | idem |
| Course automatique | « Autorun: On » | — | « Autorun ON » | celle de GZDoom | UZDoom | UZDoom |

**Fait** : `Doom64BindingsMenu`, `Doom64ResetBindsMenu`, lignes `Doom64Key` et `Doom64MapKey` (`doom64_bindings.zs`), listes dans `menudef.txt` ; noms des touches, « Reset Bindings » et texte de la course
automatique dans `d64_keys.cpp` ; touches de départ dans `filter/doom64/engine/defbinds.txt` ; choix des armes de Kex dans `Doom64Player`.

**Écarts voulus** :
- une touche n'a qu'une commande dans UZDoom : elle quitte l'ancienne ; le zoom de la carte a ses propres touches, lues seulement quand la carte est ouverte, comme l'effet de celles de Kex ;
- Retour arrière (ou X de la manette) retire toutes les touches d'une commande (en plus) ;
- les touches d'UZDoom que Kex n'utilise pas restent : Maj court aussi, + et − zooment aussi. La liste complète est dans « Toutes les options » ;
- UZDoom compte les deux Maj, Ctrl et Alt comme la même touche (`k_mergekeys`) : elles s'appellent alors « Shift », « Ctrl » et « Alt » ;
- la direction d'un stick n'est montrée que si la commande n'a rien d'autre ;
- la rangée des chiffres est toujours nommée par ses chiffres, aussi sur un clavier français ;
- un signe que la grande police n'a pas (« ) », « * », « $ ») est écrit dans la petite police d'UZDoom ;
- la lettre du clavier est demandée à Windows ; ailleurs, le nom d'un clavier américain.

### Étape 6.7a dans UCZDoom : le menu « Password » (24/12/2026)
Vérifiée dans Kex (fiche `14002b630`, un signe `140143dc0`, lecture `140152f00`, tic `1401472c0`, dessin `140144d60`, souris `1401460f0`, touches `140148400` et `1401470e0`), sur la vidéo de l'utilisateur
(un mot de la N64 tapé à la souris, MAP11), dans RE (`m_password.c`, `p_mobj.c`), Doom64EX (`m_password.cc`, `m_menu.cc`), DZDoom (rien), puis DOOM 64 CE et Unseen Evil.

**Le mot de la vidéo**, `NJTJ WKXX 866P KQ7B`, vient d'une partie sur Nintendo 64. Relu par un calcul écrit à part : MAP11, difficulté 2, toutes les armes sauf l'Unmaker, 350 balles, 75 cartouches,
75 cellules, 100 roquettes, santé 100, armure bleue 150, premier artefact, sac à dos. La vidéo montre exactement cela : le format est le même sur la N64 et dans Kex.

**Dessin** (`140541bb0`) : titre en y 20 ; 32 signes, quatre rangées de huit, tous les 20, depuis (84, 60), rouges (192, 0, 0) ; cadre blanc (signe 0x4f de `SYMBOLS`, 20 × 18) à x − 4 du signe choisi.
Les 16 places en y 160 : x = 53 + 13 × i + 6 × (i / 4) ; un point pour une place vide. Le signe choisi et la place à remplir ne sont dessinés que si `tic & 4` : 4 tics sur 8 (mesuré : 8 images à
60 par seconde).

**Saisie** :
- Gauche, droite : − 1, + 1 ; haut, bas : − 8, + 8 ; en boucle, son 18. Souris : le signe dont le texte (élargi de 2 pixels) contient le pointeur, le dernier s'il y en a deux ; sans son.
- Entrée ou clic : le signe choisi est écrit, son 19. Lettre, chiffre ou « / » (pour « ? ») : le signe est choisi (son 18) puis écrit.
- Retour arrière ou `menu_delete` (Suppr, X de la manette) : le signe de la place à remplir est effacé, puis la place recule d'un cran ; le signe qui s'y trouve reste jusqu'au prochain appui. Son 19.
- Au 16ᵉ signe : le mot est lu tout de suite. La place reste sur le 16ᵉ, qui peut être réécrit.
- **Mot faux** : compteur de 32 tics. « Invalid Password », blanc, centré, remplace les 16 places tant que `compteur & 8` : deux fois 8 tics, avec le son 24 au début de chaque fois.
- **Mot juste** : son 1, menus fermés, joueur recréé (`140140990`), puis fondu (écran 11, action 3), aussi au milieu d'une partie. L'arme en main est le pistolet. Quantités : huitièmes × maximum / 8.
- Acceptés : cartes 0 à 39, huitièmes jusqu'à 8, type d'armure jusqu'à 2, les deux contrôles justes.
- Un mot vers MAP01 met `g_unlockfeatures` à 1 ; un mot vers une carte après la 33, `g_unlocklostlevels`.

**Les 16 signes** (`1404af510`) sont ceux de l'écran des statistiques : `140152a50` y écrit le mot de la carte finie, que le menu montre donc ensuite. Une nouvelle partie (`140140c00`, `14014ec70`, `14014f8c0`)
les efface. La place (`1407283ea`), elle, n'est jamais remise à 0.

**Mots secrets**, comparés avant la lecture : `RVNH 3CT1 CD3M 0???` met `g_unlockhecticdemo` à 1, son 1, retour à « Options » ; `???0 3?15 ?198 3???` et `K41S 3R?W 4S?H 3R3?` mettent les trois à 1, son 72,
puis ouvrent « Development » (étape 6.7b).

**Après une mort**, la carte repart avec les armes de départ. Le drapeau qui ferait relire le mot (`140666a4f`, `1401631e0`) existe encore, comme `doPassword` dans RE, mais rien ne le met à 1.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Saisie | grille de 32 signes | idem | idem, depuis x 92 | aucune | champ de texte dans les options | aucune |
| Clavier | lettres et chiffres | — | lettres et chiffres | — | texte | — |
| Bords de la grille | en boucle | arrêt au bord | en boucle | — | — | — |
| Clignotement | 4 tics, signe et place | 8 images, signe seulement | 4 tics, signe seulement | — | — | — |
| Effacer | Retour arrière, Suppr | bouton C gauche | Suppr | — | texte | — |
| Mot faux | deux fois 8 tics, son 24 | deux fois 8 tics, son 24 à la fin | 64 images, sans son | — | message | — |
| Mot juste | tout de suite | après 16 images | tout de suite | — | choix de la difficulté, puis la carte | — |
| Place en revenant au menu | la dernière | la dernière, ou la fin après les statistiques | la première vide | — | — | — |
| Cartes acceptées | 0 à 39 | 1 à la dernière | 0 à 32 | — | 1 à la dernière, avec un bit de plus | — |
| Mots secrets | trois | celui de la 4ᵉ démo ; un de plus de GEC, pour « Features » | celui de la 4ᵉ démo | — | les deux de Kex et celui de GEC | — |

**Fait** : `Doom64PasswordMenu` (`doom64_password.zs`), signes retenus, départ de la partie et objets donnés (`d64_password.cpp`), ligne « Password » d'« Options », cadre de `SYMBOLS` (`textures.txt`).

**Écarts voulus** :
- clavier français ou belge : les chiffres marchent aussi sans Maj ;
- une touche tenue n'écrit qu'un signe ;
- une nouvelle partie remet aussi la place au début : dans Kex, elle reste au 16ᵉ point d'un mot vide ;
- la carte 0 et les cartes absentes (mods) sont des mots faux ;
- au moins 1 de santé : un mot fabriqué peut dire 0 ;
- `d64_unlockhecticdemo` est retenu ; sans effet jusqu'à la D.7, qui montre la 4ᵉ démo dans la boucle du titre ;
- pas de ligne « Password » en réseau.

### Étape 6.7b dans UCZDoom : le menu caché « Development » (25/12/2026)
Fiche `140541b10`, remplie par `14002ec50` ; liste des cartes `14014e6c0`, valeurs `14014e790`, carte `14014ec70`. Lu dans l'exécutable, puis comparé à une vidéo de Kex faite par l'utilisateur
(9 min 23 : chaque ligne et son effet). Les deux concordent.

**Ouverture** : seulement par les deux mots secrets qui débloquent tout (`140143dc0`), son 72. Le menu prend la place de « Password » : « Return » et Échap ramènent à « Options ».

**Dessin** : titre `$m_development` en y 20 ; petite police blanche depuis (64, 64), une ligne tous les 10, petite flèche à (− 16, − 2). Tous les textes sont en anglais, sauf `$m_show_fps`.
- Taille (`140144b30`) : base 0,7727, colonne 112. Le plus long texte, « Enable Hectic Demo », fait 144 : (112 − 16) / 144 = 0,667 ; échelle 0,7727 + 1 − 0,667 = **1,106** ; colonne
  ((1,106 − 0,7727) × 1,106 + 1) × 112 = **153**. Mesuré dans la vidéo : 4,07 pixels par unité au lieu de 4,5, soit 1,106 ; colonne 153.
- Dans la petite police, un texte n'est pas compté avec 6 pixels de plus, contrairement à la grande.
- Valeurs « : On » et « : Off », nom de la carte après « : ». « Freeze Playloop » n'a pas de valeur.
- La souris choisit une ligne sur la largeur qu'aurait son texte dans la **grande** police.
- 19 lignes : « ▲ More… » 20 plus haut que la première ligne visible, « ▼ More… » sous la dernière.

| Ligne | Ce qu'elle fait |
|---|---|
| God Mode | commande `god` : bit 2 des triches, comme « Invulnerable » |
| Demigod Mode | `demigod`, bit 4 (`14017fbd0`). Dans `P_DamageMobj` (`14015ec10`) : dégâts, poussée et écran rouge comme d'habitude ; si la santé tombe sous 1, elle revient à **10**, sans douleur ni tirage de hasard, quels que soient les dégâts. Un joueur **déjà mort** se remet à bouger avec 0 de santé (`1401806e0` ne joue plus la mort) |
| Noclip Mode | `noclip`, bit 1 (`14017fb30`) : drapeau `0x1000` du joueur. Ni murs, ni objets, donc rien n'est ramassé ; aucune ligne déclenchée ; pas de poussée par les dégâts |
| Freeze Playloop | `freezeplayloop` (`14017eac0`) : « Game logic frozen » dans la console seulement. Le tic (`14017f4c0`) saute les thinkers (portes, lumières, fondus), la vue et le mouvement des objets, leurs actions, `P_UpdateSpecials` (défilements, eau, animations) et les macros. Continuent : le joueur avec son arme et ses bonus, les sols qui blessent, les messages, la carte automatique, le ciel, le temps. Remis à zéro au départ d'une carte et au chargement (`14017eb30`) |
| Lock Monsters | `14075b219` : dans la même boucle, un objet qui compte dans les victimes (drapeau `0x400000` : tous les monstres et les trois robots) ne bouge plus et ses images ne changent plus, même pour mourir. Le reste continue. Jamais remis à zéro ; écrit dans la sauvegarde (`140171f30`, `1401741a0`) |
| Stat RHI, Stat Engine, Stat R_Main | mesures du moteur |
| Show FPS | `con_showFPS` : « fps: 60 » en haut à droite |
| Show Virtual VRAM, Show Console Log | pages de textures ; console toujours visible |
| Give Weapons | `giveweapons`, comme « Weapons » |
| Change Map | gauche, droite, sans boucler, son 19 ; **MAP33 comprise** (« Title ») ; la même place que dans « Features ». Entrée : son 1, armes de départ, triches effacées, **fondu** (écran 11), pas la fonte |
| Warp to finale | son 1, fondu, puis le défilé tout de suite (action 5), sans texte |
| Enable Features, Enable Lost Levels, Enable Hectic Demo | les trois réglages |
| Test Demos | son 1, fondu, puis la démo suivante de la boucle du titre (`14014e650`) : la première, si la boucle n'a pas été quittée en route |

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Menu « Development » | oui, 19 lignes | non | non | non | non | non |
| Monstres figés | oui, sauvegardé | ajout de GEC, dans « Features » : même règle (`p_base.c`) | dans « Features » : même règle (`p_tick.cc`) | — | — | — |
| Jeu figé | tout sauf le joueur | — | — | `freeze` de GZDoom : objets et animations, mais pas les portes ni les lumières | UZDoom, idem | UZDoom, idem |
| Traverser les murs | oui | ligne ajoutée par GEC, sans effet trouvé | dans « Features » | `noclip` de GZDoom | UZDoom | UZDoom |
| Ne pas mourir | santé 10 | — | santé 10, en développement seulement (`p_inter.cc`) | `buddha` : santé 1 | UZDoom : 1 | UZDoom : 1 |

**Fait** : `Doom64DevelopmentMenu` (`doom64_development.zs`), actions dans `d64_features.cpp`, `CF_D64DEMIGOD` (`p_interaction.cpp`), `FROZEN_D64` (`p_tick.cpp`, `dthinker.cpp`), `D64_MonstersLocked`
(`AActor::isFrozen`), `d64_cast fade`.

**Écarts voulus** :
- quatorze lignes : sans les cinq qui parlent du moteur Kex (choix de l'utilisateur). « Enable Hectic Demo » et « Test Demos » sont venues à la D.7. Kex montre aussi quatorze lignes à la fois : les nôtres tiennent toutes, sans « More… » ;
- un joueur mort reste mort avec « Demigod Mode » ;
- « Show FPS » est l'affichage d'UZDoom.

### Étape 6.8a dans UCZDoom : le démarrage et l'écran-titre (25/12/2026)
Lu dans l'exécutable, puis comparé à une vidéo de Kex faite par l'utilisateur (20 min 35, du lancement aux crédits). Les deux concordent.

**Table des écrans** (`14053ef60`, départ, fin, dessin, tic) : 7 avertissements (`14013c770`, `14013cc20`), 2 carte, 8 titre (`14013d150`, `14013d320`, `14013d3b0`, `14013d4b0`), 14 démos (`140141490`),
9 crédits (étape 6.8b). Quand un tic rend 2, l'écran suivant vient par le fondu ; quand il rend 3, par la fonte (`14013a1d0`).

- **Avertissements** : `gfx/legals.png` puis `gfx/PhotosensitivityWarning.png`, 150 tics chacune, aussi grandes que l'écran le permet, proportions gardées. Menus fermés, aucune musique. Aucune touche ne les
  passe. À la fin, fondu, puis la carte 33 (index `0x21`) si elle existe, sinon le titre.
- **Carte-titre** : `140140c00(2)`, donc toujours « I Own Doom! ». Personne ne joue (`140730c70`) : ni santé, ni munitions, ni pointeur. Sa fin (`14017f330`) mène aux démos par la fonte ; sa musique continue
  pendant la fonte (`continuemusiconexit`).
- **Titre** (`14013d150`, dessin `14013ced0`) : musique 23 ; logo à 80 / 255 en (56, 57), 208 × 108. « Start » (fiche `140541480`) seul en (130, 180), avec le crâne ; il sort du noir en 13 tics.
  - `140148b90` : au titre, s'il n'y a aucun menu, « Start » revient. Sous « Start », l'image garde sa lumière ; sous les autres menus, elle est assombrie de moitié.
  - « Start » ouvre « DOOM 64 » ; retour y ramène ; sur « Start », retour ne fait rien. Une touche liée (F9…) agit seulement si « Start » est seul.
  - Attente (`14013d4b0`) : 900 tics avec « Start » seul, puis fondu et démos. Un autre menu ouvert remet le compte à zéro.
- **Touches** pendant la carte-titre, une démo ou les crédits (`14013abe0`) : toute touche du clavier sauf Ctrl et Alt (299, 301, 302, 304), tout bouton de souris ou de manette, molette comprise : fondu, puis
  le titre. Ni les mouvements de souris, ni les sticks. La console passe avant.
- **Pointeur** : `gfx/cursor.png`, 32 × 32. Visible seulement quand un menu est ouvert.
- **Durées** mesurées dans la vidéo : avertissements de 42,5 s à 53 s ; carte-titre de 54 s à 1 min 44 ; titre à 6 min 49, après les démos.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Avertissement | deux images, 150 tics | `USLEGAL`, 150 tics (et manette ou carte mémoire absente) | `USLEGAL`, 150 tics | `USLEGAL`, 150 | — | — |
| Ensuite | MAP33 | MAP33 | MAP33 | MAP33 | TITLEMAP | TITLEMAP |
| Boucle | démos, titre | MAP33, démos, crédits | titre, crédits, démos, MAP33 | MAP33, démos, crédits | la carte seule | la carte seule |
| Image du titre | logo HD, (56, 57), 80 / 255 | `TITLE`, mêmes place et opacité | `TITLE`, (58, 50), 100 / 255 | `TITLE` en fondu | — | `TITLE` |
| Menu au titre | « Start », puis le principal | New Game, Options | principal, sans « Start » | principal | menu d'UZDoom | menu d'UZDoom |
| Attente au titre | 900 tics | 900 | 900 | 900 | — | — |
| Une touche | va au titre | va au titre | va au titre | va au titre | ouvre le menu | ouvre le menu |
| Pointeur | `gfx/cursor.png` | — | à lui | `CURSOR` | `CURSOR` | UZDoom |

**Fait** :
- `Doom64WarningScreen` (`doom64_startup.zs`), appelé par `intro` de `mapinfo/doom64.txt`.
- `src/playsim/doom64/d64_title.cpp` : carte-titre (action de jeu `ga_d64titlemap`, `GS_TITLELEVEL` d'UZDoom), attente du titre, touches ; difficulté 2 pendant la carte, celle du joueur rendue ensuite.
- `Doom64StartMenu` (`doom64_menus.zs`, `menudef.txt`), ouvert par `D64_OpenStartMenu` (`d64_menus.cpp`) à chaque tic du titre où aucun menu n'est ouvert.
- Les images de `Doom64.kpf` font 4 000 pixels et plus : elles sont lues avant d'être montrées, sans que l'horloge compte ce temps (`Screen.D64PreparePicture`). Sinon, un court noir séparait les deux
  avertissements, et « Start » apparaissait d'un coup.

**Mesuré chez nous** : 150 tics pour chaque avertissement, 1 512 tics de MAP33, 900 tics de titre ; MAP33 filmée à côté de la vidéo de Kex : mêmes plans et mêmes combats au même moment.

**Écarts voulus** :
- les démos ne sont entrées dans la boucle qu'à l'étape D.7 (« La boucle du titre », plus bas) ;
- les films de marques (dossier `movies`) ne sont pas montrés : UZDoom ne lit pas ce format, et ils ne font pas partie des trois fichiers demandés ;
- ni icône ni nom de profil de Bethesda ;
- pendant la carte-titre, la touche de capture d'écran prend la capture au lieu de quitter ;
- sur « Start », les touches F1 à F12 font ce qu'elles font dans UZDoom (F3 : charger, F4 : options, F10 : quitter) ;
- un mod qui a sa propre `TITLEMAP`, ou une autre image de titre dans son MAPINFO, garde ce que fait UZDoom ; un mod qui a son propre menu principal n'a pas « Start » ;
- réglages : `d64_titlemap 0` (pas de carte-titre), `cl_nointros 1` ou `-nointro` d'UZDoom (le titre tout de suite), `vid_cursor` (un autre pointeur).

### Étape 6.8b dans UCZDoom : les crédits (27/12/2026)
Lu dans l'exécutable (départ `14013d550`, fin `14013d8e0`, tic `14013e200`, dessin `14013d9e0` et `14013dd50`, texte `140195a40`, menu `14014adf0` et `14014ada0`), puis comparé à la même vidéo (7 min 01 à
20 min 27). Les deux concordent.

- **Ligne « Credits »** (`14014adf0`, texte `m_credits`) : dans « Options », au titre seulement (écran 8), juste avant « Return ». Choisie : menus fermés, son 1, fondu, puis l'écran 9.
- **Musique** : l'index 0, MUSAMB01, en boucle.
- **Texte** : un tableau de 1 477 lignes (`14070d970`, 0x48 octets chacune : couleur, texte, repère, hauteur), rempli au lancement par `14000ba20`. Écran de 640 × 480, grande police, centré. La ligne i part de
  y 480 + 16 i et monte de 1 par tic ; elle est dessinée entre 480 et − 16. Titres rouges (255, 0, 0), rôles jaunes (192, 192, 0), noms blancs ; environ une ligne sur trois est vide. Un titre, une ligne vide,
  puis un rôle, ses noms, une ligne vide. **Ces textes n'ont pas été relevés** : seulement leurs couleurs et les repères.
- **Logos** (`14013dd50`), dans l'ordre : `gfx/NDS.png`, `gfx/KEX.png`, `IDCRED1` du WAD, `gfx/Bethesda.png`, `gfx/ZeniMax.png`. Couleur (80, 80, 80). Les images de `Doom64.kpf` font 1 920 × 1 080 : aussi grandes que
  l'écran le permet. `IDCRED1`, à sa taille (184 × 200) en (72, 24) d'un écran de 320 × 240. Toutes sont lissées ; le texte ne l'est pas.
- **Changement de logo** : quatre lignes, vides, portent un repère : 14, 62, 121 et 629. Quand l'une d'elles est sortie par le haut, le logo suivant vient en 60 tics pendant que l'ancien s'en va. Le premier titre
  du nouveau groupe est alors à y 144, 272, 288 ou 336.
- **Sortie du noir** : 15 tics, un quinzième par tic, par-dessus tout.
- **Fin** : quand la dernière ligne est sortie (24 113 tics, 13 min 24), fondu, puis la carte 33, ou le titre si elle n'existe pas.
- **Touches** : même règle que pour la carte-titre (`14013abe0`) : fondu, puis le titre. Aucun menu ne s'ouvre.
- **Vidéo** : sortie du noir mesurée en 15 tics ; les cinq logos à leur place et à leur lumière ; 804 s en tout.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Forme | texte qui monte, 1 477 lignes | deux écrans : `IDCRED1` et `IDCRED2`, puis `WMSCRED1` et `WMSCRED2` | les mêmes, puis `EVIL` et `FANCRED` | les mêmes, puis deux images à lui (`PAGEDEFS`) | texte dans une page d'options | une carte, avec du texte |
| Quand | par le menu, au titre | après les démos | après le titre | après les démos | par le menu | après la dernière carte |
| Fondus | logos en 60 tics | + 8 par tic, image puis texte ; 180 tics | idem | idem | — | — |
| Fond | noir | bleu sombre (0, 0, 16), puis gris (30, 30, 30) | noir | images bleue, puis grise | — | — |
| Place de `IDCRED1` | (72, 24) | (68, 21) | (72, 24) | (72, 24) | — | — |
| Une touche | va au titre | va au titre | va au titre | va au titre | — | — |
| Ensuite | MAP33 | MAP33 | démos | MAP33 | — | — |

**Fait** :
- `Doom64CreditsScreen` (`doom64_credits.zs`), la règle ci-dessus, tic par tic. `D64_ShowCredits` et `d64_credits` dans `d64_title.cpp` ; ligne « Credits » dans `menudef.txt`.
- Le texte est **le nôtre** : `filter/doom64/d64creds.txt`, 153 lignes, 1 min 38. Une ligne du fichier est une ligne de l'écran ; `#` : titre, `##` : rôle, `@` : image, ou plus d'image si elle est seule. Un mod le remplace par un lump `D64CREDS`.
- Un logo vient quand le titre de son groupe passe au milieu de l'écran (y 240) ; dans Kex, entre 336 et 144.

**Écarts voulus** :
- le texte et ses logos : l'équipe de 1997 d'abord, avec le logo de Midway du WAD (`WMSCRED1`, que Kex n'utilise pas), puis id Software, Samuel Villarreal sur le logo KEX, UZDoom, la Team GEC, UCZDoom, et les
  remerciements pour finir. Ni Nightdive, ni Bethesda, ni ZeniMax, au choix de l'utilisateur ;
- la touche de la console et celle de capture d'écran gardent leur rôle, comme pendant la carte-titre.

### La console et les menus dans UCZDoom (bogue de l'utilisateur, 24/12/2026)
Dans Kex, la console s'ouvre aussi quand un menu est ouvert ; dans UZDoom, non. Lu dans Kex : file des événements `140059420`, console `140053530`, jeu et menus `14013abe0`.
- Chaque événement est proposé à la console **d'abord**, puis au jeu, qui le donne au menu.
- La touche est celle à la place du « ` » américain (code 0x60) : « ² » sur un clavier français. Elle ouvre la console, et **la même la ferme**. Échap, lui, ne la ferme pas.
- Console ouverte : elle prend toutes les touches et la molette. Les mouvements et les boutons de la souris vont toujours au menu, qui reste ouvert et continue ses fondus derrière elle.
- La console est dessinée par-dessus le menu, et par-dessus le titre. La commande `map` ferme les menus (`1401408e0`).

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Console sur un menu | oui | pas de console | oui (`CON_Responder` avant `M_Responder`) | non (`C_ToggleConsole` de GZDoom) | non (UZDoom) | non (UZDoom) |
| Même touche pour fermer | oui, sur tous les claviers | — | oui, sur tous les claviers | seulement si elle écrit « ` » | idem | idem |

**Fait**, pour DOOM 64 seulement : `C_OverMenus` (`c_console.cpp`) et `D64_ConsoleKey` (`d64_keys.cpp`), appelée avant la console et les menus. Un départ de carte ferme les menus (`D64_LeaveScreen`).
À l'écran-titre, la console d'UZDoom était un écran à part, à la place du titre : elle descend maintenant par-dessus lui, aussi pendant le fondu.

**Écarts voulus** : Échap ferme aussi la console, comme dans UZDoom ; pendant qu'on tape un nom de sauvegarde ou qu'on choisit une touche, « ² » va au menu.

## Son et musique (phase 7, analyse du 27/12/2026)
Lu dans l'exécutable, puis mesuré dans les vidéos de l'utilisateur. Complète « Sons (étape 2.5f) ».

### Musique (départ `140193cf0`, préparation `1401933e0`, volume `1401938f0`, pause `140194f70` et `140195050`)
- FMOD 2.0.0 joue lui-même les MIDI, avec les instruments de `DOOMSND.DLS` (54 instruments, banque 0, 33 échantillons mono à 22 050 Hz). Le morceau n est le lump `DM_START` + 1 + n.
- **Boucle** : Kex relit le MIDI et cherche, dans toutes les pistes, `FF 7F 02 00 23` (début) et `FF 7F 04 00 20` (fin). Il garde le début **le plus tardif** et la fin **la plus tardive**, les convertit en
  millisecondes avec le dernier tempo lu, et donne ces deux points à FMOD. Sinon, FMOD joue le morceau en entier et recommence : c'est le cas si une marque manque, si la fin ne vient pas après le début, ou si un
  des points, ou la fin de la plus longue piste, dépasse la durée que FMOD donne au morceau.
  - Sa lecture est simplifiée [code machine] : pas d'état courant (« running status ») ; les données d'un `FF 7F` inconnu et le dernier octet de `FF 54`, `FF 58` et `FF 59` sont lus comme des événements ; après une
    piste dépassée de n octets, n octets de plus sont sautés ; tempo de départ 480 000. Un fichier qui a de telles données donne des temps beaucoup trop longs, donc aucune boucle.
  - Dans l'IWAD, toutes les pistes d'un morceau ont les mêmes marques, un seul tempo, et aucune note n'est tenue au moment du saut. 20 morceaux bouclent depuis le début ; MUSFINAL depuis la pulsation 6 402 ;
    MUSAMB16 (sans marque), MUSINTRO (sans marque de fin) et **MUSTITLE** en entier. MUSTITLE a pourtant ses marques (0 et 19 968) : Kex ne les retrouve pas, à cause des données d'éditeur (`FF 7F … 05 0F`) et de la
    mesure (`FF 58`) du fichier.
  - **Mesuré** dans les vidéos, en comparant le son de Kex avec lui-même : MUSFINAL revient après 53,329 s (ses marques : 53,329) ; MUSTITLE après 118,227 s (ses marques : 115,556 ; fichier entier : 118,142).
    FMOD attend donc 85 ms de plus avant de recommencer un morceau entier (4 096 échantillons à 48 000 Hz).
- **Filtre** : un passe-bas de 12 dB par octave à 2 500 Hz, résonance 0,707 (`FMOD_DSP_TYPE_MULTIBAND_EQ`), sur tous les MIDI sauf les morceaux 20 à 23 (MUSFINAL, MUSDONE, MUSINTRO, MUSTITLE). Pas sur une musique qui
  n'est pas un MIDI (OGG d'un mod). Le numéro est la place dans la section `DM_` : les morceaux d'un mod viennent à la fin et remplacent ceux du même nom, comme les textures (`14019bc60`).
- **Volume** : `snd_musicvolume` × 0,5 × 1,1 ; 0,5 au départ. Sur la N64, déjà × 1,1. Niveaux mesurés : voir « Étape 7.2 dans UCZDoom ».
- **Gauche et droite** (corrigé à la 7.1b : les notes disaient « mono ») : FMOD suit le contrôleur de position (CC 10) des morceaux, mais **pas** la position que la banque donne à 37 de ses 54 instruments. 21 morceaux
  gardent ce contrôleur au milieu : ils sont donc exactement au milieu. Les trois autres sont en stéréo : MUSDONE (de 54 à 104), MUSINTRO et MUSTITLE (un instrument qui va d'un côté à l'autre).
  - Partage entre les deux côtés : gauche `√((1 − p) / 2)`, droite `√((1 + p) / 2)`, avec p = (position − 64) / 64. Mesuré sur MUSDONE : − 0,071 à − 0,079 aux moments sans autre son ; calcul : − 0,0785 pour un
    instrument en 74. FluidSynth, qui suit un quart de cercle, donnerait − 0,123.

### Sons (départ `1401953d0` et `140194a50`, chaque tic `140195120`, distance `140195480`)
- **Volume** : `snd_volume` × 0,5 × 0,85 × distance / 128 × facteur du son ; 0,85 au départ. FMOD place un son du milieu à 0,707 de chaque côté. Les sons des menus et ceux du joueur : distance 127, au milieu.
- **Gauche et droite** : `128 − 160 × sinus` de l'angle, sur 128 ; tout d'un côté au-delà de 53°. La hauteur ne compte jamais.
- 64 canaux dont 8 réservés, donc 56 ; un même son : **six** départs par tic (corrigé à la 7.3 : `CMP EDI,6` en `140194ad2`), et 32 en même temps, la moitié des canaux. Un son n'en coupe pas un autre du même objet, sauf
  les cas de « Étape 7.3 dans UCZDoom ». Pas de limite par distance.
- Les sons d'un secteur partent de son centre.
- `snd_lowpassfilter`, `snd_lowpassgain` et `snd_lowpasscutofffreq` existent, mais rien ne les lit.

### Réverbération (`140045d00`, `1400457f0`, `140045580`, réglage `snd_hardwarereverb`, activé au départ)
Choisie au départ du son selon les drapeaux 1 et 2 du **secteur de sa source** (« Echo Sounds » et « Heavy Echo Sounds » dans Doom Builder 64) ; le son entier passe par un groupe à lui, avec son effet (`FMOD_DSP_TYPE_SFXREVERB`).
Sans source : aucune.

| Secteur | Fiche | Durée | Durée des aigus | Densité | Premier écho, suite |
|---|---|---|---|---|---|
| drapeau 1 | `1403ec990` | 1,75 s | 55 % | 80 % | 15 ms, 22 ms |
| drapeau 2 | `1403ec958` | 3 s | 45 % | 90 % | idem |
| 1 et 2 | `1403ec878` | 4 s | 55 % | 50 % | idem |

Diffusion 100 %. **Corrigé à la 7.4** : le rapport des aigus des fiches (1,1 ; 0,9 ; 1,1) est multiplié par 50 (`140423354`), pas par 100 ; c'est ce qui donne 55, 45 et 55 %. Les fiches ont aussi des volumes (0,32 ; 0,25 ; 1,26), que Kex ne
donne pas à FMOD : il garde ceux de FMOD, écho à − 6 dB et son direct intact. Secteurs touchés : 3 055 avec le drapeau 1 et 154 avec le 2, dans 33 cartes ; les deux ensemble, seulement dans DOOM64RR (MAP59, 15).

### Six sources
| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Instruments | `DOOMSND.DLS`, FMOD | ceux de la cartouche | `DOOMSND.SF2`, FluidSynth | `DOOMSND.SF2`, FluidSynth | aucun fichier d'instruments | musiques IT et OGG |
| Boucle | globale, points les plus tardifs ; MUSTITLE en entier | par piste | par piste | marques non lues dans son lecteur MIDI | MIDI d'UZDoom | — |
| Place des instruments | celle du morceau seulement | celles du morceau et de l'instrument, ajoutées (`n64cmd.c`) | celles du morceau et de la banque (FluidSynth) | idem | UZDoom | UZDoom |
| Filtre de la musique | 2 500 Hz sur les ambiances | aucun | aucun | aucun | UZDoom | UZDoom |
| Volumes au départ | 0,5 et 0,85 | 80 sur 100 | 80 sur 100 | GZDoom | UZDoom | UZDoom |
| Place d'un son | à plat, écart 160 | à plat, écart 96 | à plat, écart 96 | GZDoom | UZDoom | UZDoom |
| Réverbération | par source : voir « Étape 7.4 dans UCZDoom » | par source | par source | selon le secteur du joueur | selon le secteur du joueur | — |

### Essai avec FluidSynth (hors du dépôt)
Le lecteur DLS de FluidSynth 2.5.7, présent dans ZMusic mais désactivé, lit `DOOMSND.DLS` : 54 instruments sur 54. Même morceau, rendu par lui et enregistré dans Kex : enveloppes corrélées à 0,984 (MUSAMB01, 60 s) et
0,997 (MUSFINAL, 14 s). Au réglage 0,5 de FluidSynth, Kex est à 0,92 à 0,98 de ce niveau, **avec ses deux volumes à 1** (corrigé à la 7.2 : l'analyse les croyait à leur valeur de départ). Au-dessus de 2 500 Hz, l'écart grandit pour MUSAMB01 (− 4,6 dB puis − 8,8) et pas pour MUSFINAL (− 1,3 et − 2,1) : le filtre est bien là.

### Étape 7.1a dans UCZDoom : instruments et boucles (27/12/2026)
**Fait** :
- **Instruments** : le lecteur DLS de FluidSynth est activé (`enable-native-dls`, `libraries/ZMusic/thirdparty/CMakeLists.txt`). `DOOMSND.DLS`, pris à côté du WAD (sa place est déjà vérifiée au lancement), joue tous les
  MIDI de DOOM 64, ceux des mods aussi, quel que soit le synthétiseur choisi dans les options d'UZDoom. Un `$mididevice` d'un mod reste prioritaire. Les OGG et les autres formats passent comme avant.
- **Boucles** (`src/sound/d64_music.cpp`) : la règle de Kex ci-dessus, lecture simplifiée comprise. Le morceau est réécrit en mémoire avant d'être joué : une seule piste, les mêmes notes aux mêmes instants, et la boucle
  sous une forme que ZMusic connaît (contrôleurs EMIDI 118 et 119). ZMusic n'est donc pas modifié, et les MIDI des autres jeux non plus.
- Au retour, les notes s'arrêtent et chaque canal reprend l'instrument et les réglages qu'il avait à cet endroit la première fois : la deuxième fois sonne comme la première. Dans l'IWAD, cela ne change aucune note ;
  l'effet exact de FMOD ne se voit que dans quelques morceaux de DOOM64RR, non comparés.
- Un morceau joué en entier attend 85 ms avant de recommencer, comme FMOD.
- `d64_musicdls` (1) : 0 rend le synthétiseur et les boucles d'UZDoom ; le morceau repart au début. `d64_songs [noms]` : où chaque morceau boucle.

### Étape 7.1b dans UCZDoom : place des instruments et filtre (27/12/2026)
**Revérifié** : le filtre, sur trois minutes de MUSAMB01 (vidéo des crédits, sans aucun autre son). Écart de niveau entre Kex et notre rendu sans filtre, moins celui de MUSFINAL, que Kex ne filtre pas :

| Bande (Hz) | 640-1 250 | 1 250-1 800 | 1 800-2 500 | 2 500-3 500 | 3 500-5 000 | 5 000-7 000 | 7 000-10 000 |
|---|---|---|---|---|---|---|---|
| Mesuré (dB) | − 0,9 | − 1,4 | − 2,0 | − 4,0 | − 8,5 | − 12,2 | − 18,1 |
| Filtre de Butterworth à 2 500 Hz, au milieu de la bande | − 0,1 | − 0,5 | − 1,8 | − 4,7 | − 9,5 | − 15,1 | − 21,0 |

Dans les bandes hautes, le son est surtout en bas de la bande : la mesure y est donc un peu au-dessus du calcul.

**Fait** (`src/sound/d64_music.cpp`) :
- chaque instrument est ramené au milieu dans le morceau réécrit, par un message que FluidSynth connaît (NRPN 120 / 17 du standard SoundFont) ; ses positions sont lues dans `DOOMSND.DLS` au lancement ;
- le contrôleur de position suit la courbe de FMOD ;
- le filtre passe sur le son de FluidSynth, dans `FillStream` (`music.cpp`) ; `d64_musicfilter` (1), entendu tout de suite ; `d64_songs` montre le numéro de Kex et les morceaux filtrés.

**Pas de réglage** pour la place des instruments : l'écart est petit (4 % pour la plupart) et `d64_musicdls 0` rend déjà tout ce que fait UZDoom.

### Étape 7.2 dans UCZDoom : volumes (27/12/2026)
Revérifié dans l'exécutable (`1401938f0`, `140193960`, `140194a50`, `1401953d0` ; constantes `1404231d0` = 0,5, `1404231f0` = 0,85, `140423200` = 1,1, `140423178` = 1 / 128), puis mesuré dans huit vidéos.

**Réglages des vidéos** : les deux réglettes de l'utilisateur sont **à fond**, pas aux valeurs de départ. Trois preuves : l'image du menu « Sound » (vidéo du 22/12), son fichier `kexengine.cfg`, et le niveau mesuré. L'analyse de
la phase 7 croyait la musique à 0,5 : elle se trompait d'un facteur 2.

**Mesure des sons** : chaque son connu du WAD est cherché dans la bande-son, puis comparé à son fichier (rapport d'amplitude, de chaque côté).
| Son | Facteur | Calcul, réglette à 1 | Kex (vidéos) | UCZDoom, réglette à 1, volume général 0,5 |
|---|---|---|---|---|
| 17, réglette | 0,557 | 0,1662 | 0,1661 | 0,1659 |
| 18, déplacement | 1 | 0,2982 | 0,291 | 0,2950 |
| 19, choix d'une valeur | 1 | 0,2982 | 0,285 | 0,2929 |
| 1, choix d'une ligne | 0,557 | 0,1662 | 0,1632 (200 fois) | 0,1650 |
| 24, ramassage d'un objet | 1 | 0,2982 | 0,296 | 0,298 |

Les écarts des sons 18, 19 et 1 viennent des aigus : FMOD et OpenAL ne rendent pas tout à fait pareil un fichier de 22 050 Hz.

**Mesure de la musique**, réglette à 1, contre FluidSynth à son réglage 0,5 : MUSAMB01 0,95 ; MUSFINAL 0,92 ; MUSDONE 0,98 ; MUSTITLE 0,92.

**Ce qui revient au volume général** : le 0,5 que Kex met à la fois sur la musique et sur les sons est aussi le volume général de départ d'UZDoom (`snd_mastervolume`). Il prend donc sa place : avec les réglages de départ, les deux moteurs
ont le même niveau. Un volume général à 1 donne deux fois plus fort, comme pour les autres jeux.

**Fait** :
- `d64_musicvolume` (0,5) et `d64_soundvolume` (0,85), gardés avec les réglages de DOOM 64 (`src/sound/d64_sound.cpp`). Dans DOOM 64, ils remplacent `snd_musicvolume` et `snd_sfxvolume`, qui restent aux autres jeux (`I_SetGameVolumes`,
  `i_sound.cpp`).
- **Sons** : rien de plus à régler. OpenAL place un son du milieu à 0,596 de chaque côté, FMOD à 0,707 : l'écart (0,84) est presque le 0,85 de Kex. À revoir à la 7.3, qui change la place des sons.
- **Musique** : niveau donné avec le morceau (`GameSong::Volume`) : 1,1 comme Kex, et × 1,71 pour un MIDI, ce que FMOD joue de plus que FluidSynth avec la même banque. Un OGG de mod est à 1,1. Pas appliqué si le joueur active le gain
  automatique d'UZDoom (`mus_usereplaygain`), qui a son propre niveau.
- **Menus** : réglettes et « Reset to Defaults » du menu « Sound » ; dans les options d'UZDoom aussi, avec DOOM 64, « Volume des sons » et « Volume musique » commandent ces deux réglages (`ifgame(doom64)`, utilisable par un mod).
- **Sons des menus** : même niveau que les autres, comme Kex : `snd_menuvolume` part de 1 dans DOOM 64 (`defcvars.txt`) au lieu de 0,6. Une valeur déjà enregistrée ne change pas.

Résultat, à réglages égaux : musique de 0 à 0,3 dB de Kex sur les quatre morceaux, sons à 0,2 dB. Le volume propre de chacun des 113 sons du SNDINFO est celui de la table de Kex.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Départ | musique 0,5, sons 0,85 | 80 sur 100 | 80 sur 100 | musique 0,5, sons 1 | musique 1 (`defcvars.txt`) | UZDoom |
| Calcul | × 0,5 × 1,1 et × 0,5 × 0,85 | × 1,1 et × 0,85 (`s_sound.c`) | × 1,125 et × 0,925, puis un gain de 0 à 2 (`i_audio.cc`) | GZDoom | UZDoom | UZDoom |
| Volume propre à chaque son | table, 0,18 à 1 | dans la petite séquence de chaque son | idem | `$volume`, un par son | `$volume` | quelques `$volume` |
| Sons des menus | comme les autres | idem | idem | volume des menus de GZDoom | UZDoom | UZDoom |

### Étape 7.3 dans UCZDoom : place des sons (27/12/2026)
Relu dans le code machine (`140195120`, `140194a50`, `140195480`, `140193960`, `1401953d0`, `140162bb0`), puis mesuré dans quatre vidéos.

**Place d'un son** :
- Distance à plat, `max + min / 2`, en unités entières ; au-delà de 1 700, ou à volume nul, le son **ne part pas**. S'il s'éloigne ensuite, il garde son dernier volume.
- Gauche et droite : `128 − 160 × sinus`, borné ; tout d'un côté au-delà de 53°. Ni devant ni derrière.
- FMOD garde la **puissance** d'un son : gauche `√((1 − p) / 2)`, droite `√((1 + p) / 2)`. Mesuré : sur 25 sons proches de quatre vidéos, `√(g² + d²)` vaut 1,00 à 5 % près, du milieu (0,71 / 0,70) à presque tout d'un côté
  (0,10 / 0,98).
- Recalculé à chaque tic pour les sons qui ont un objet ; un son sans origine reste au milieu, à plein volume.

**Quand un son s'arrête** : Kex ne le demande que pour
- un projectile qui explose avec un son (`140162bb0`) : tous les sons **du projectile**, donc celui de son départ. Mesuré : une roquette tirée contre un mur proche s'entend à 100 % pendant 0,2 s, puis 0 % ;
- le bourdonnement du fusil à plasma (son 80) et le séisme (son 83) ;
- un changement de carte.
Tout le reste joue jusqu'au bout, même si le monstre crie de nouveau, meurt ou disparaît.

**Interrupteurs** (`14017a910`) : comme le premier DOOM et Doom64EX, Kex prend l'endroit du **premier bouton de sa liste** (`buttonlist->soundorg`), qui n'est rempli qu'après. Le son est donc sans origine : au milieu, à plein volume, sauf
si un autre interrupteur attend de revenir (15 tics). Le retour du bouton, lui, part du centre du secteur devant la ligne.

**Ce qui coupait nos sons** (signalé par l'utilisateur : tirs de l'Arachnotron, mort du Cyberdémon) : deux règles d'UZDoom.
1. Un son par objet et par voie : un nouveau cri arrêtait le précédent.
2. Le même son deux fois au plus dans un rayon de 256 unités ; le troisième est refusé. L'Arachnotron ne faisait entendre que quatre tirs sur dix ; des six explosions du Cyberdémon, deux au plus à la fois.

**Fait** :
- `d64_soundplace` (1 : Kex ; 0 : UZDoom) dans `src/sound/d64_sound.cpp` : place, limites (six départs par tic, 32 en même temps), son trop loin refusé.
- `SoundListener::Place` et `SoundEngine::CheckStart`, deux portes ajoutées au moteur sonore commun, fermées pour les autres jeux. Un son qui tourne en boucle garde la règle d'UZDoom : un nouveau son sur sa voie l'arrête (mods).
- `PlaceSource` (`oalsound.cpp`) : OpenAL ne connaît que des directions. Pour deux haut-parleurs, la direction qui donne le bon partage est calculée, puis le niveau corrigé. OpenAL Soft élargit l'avant de moitié dans ce cas : compensé.
  Avec un casque en mode HRTF ou plus de deux haut-parleurs, un son derrière le joueur reste derrière.
- Explosion d'un projectile (`p_mobj.cpp`) et interrupteurs (`d64_switches.cpp`) comme ci-dessus.
- `d64_debugsounds` : écrit dans la console chaque son qui part, est refusé ou arrêté.

**Vérifié** : 36 sons joués à des distances (20 à 1 690), des angles et des hauteurs tirés au hasard, enregistrés et comparés à un second calcul de la règle de Kex : 0 à 1,5 % d'écart, 3,3 % sur un son presque inaudible.

**Écart voulu** : UZDoom garde ses canaux (128 au départ, `snd_channels`) ; Kex refuse un son quand ses 56 sont pris.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Distance | à plat, cubique | à plat, linéaire | à plat, linéaire | GZDoom | UZDoom | UZDoom, 200 à 2 000 pour les boss |
| Écart gauche-droite | 160 : un seul côté dès 53° | 96 | 96 | GZDoom | UZDoom | UZDoom |
| Même son, limites | six par tic, 32 en tout | voix de la console | 64 voies | `$limit` 1 pour les objets | `$limit` pour 116 sons | trois sons sans limite |
| Un son en coupe un autre | non | non | non | par voie | par voie | par voie |
| Projectile qui explose | coupe son bruit de départ | idem, mais ce bruit part du tireur | comme Kex | par voie | par voie | par voie |
| Son d'un interrupteur | sans origine, en général | secteur devant la ligne | comme Kex | GZDoom | UZDoom | UZDoom |

### Étape 7.4 dans UCZDoom : l'écho des secteurs (27/12/2026)
Relu dans Kex (`1401953d0`, `140194a50`, `140045d00`, `1400457f0`, `140045580`, constantes et fiches lues dans l'exécutable), puis mesuré dans la vidéo du 25/12 (démos du jeu). Complète et corrige « Réverbération » ci-dessus.

**Deux drapeaux** de secteur : « Echo Sounds » (`0x1`) et « Heavy Echo Sounds » (`0x2`). Quand un secteur a les deux, Kex a un troisième réglage, plus long.

**Règle** : choisi au départ du son, d'après le secteur qui est sous sa source, et gardé jusqu'à la fin. L'écho suit le volume du son, donc sa distance. Aucun pour les sons que Kex joue sans source (`140194a50` appelée
directement, dernier argument 0) : menus, objets ramassés, tonnerre, clé refusée à l'écran, écran des statistiques, défilé, cri d'alerte et mort des deux boss, douleur de la Mother Demon. Une macro peut changer les drapeaux
(special 220 : MAP05 et MAP11).

**Dans les cartes** : MAP03 en a partout (155 et 16). Les quatre secteurs de MAP01 sont de petits secteurs cachés, modèles pour les macros : le joueur n'y va jamais.

**Mesures** : les musiques sont exactement au milieu, donc la différence entre la gauche et la droite ne contient que l'écho.
| Mesuré dans la démo de MAP03, fusil à pompe | « Echo » (premières salles) | « Heavy » (salle ronde) |
|---|---|---|
| Durée, graves | 1,8 s (fiche : 1,75) | 2,8 s (fiche : 3) |
| Durée à 8 000 Hz | 1,0 s (55 % : 0,96) | 1,4 s (45 % : 1,35) |
| Niveau des deux côtés, 0 à 0,4 s | − 29 à − 26 dB | le même |

- Deux tirs dans la même salle donnent le même écho, à 0,3 dB près.
- L'écho est aussi fort au milieu que sur les côtés (écart de 0 à 1 dB à 8 000 Hz, où il n'y a pas de musique) : les deux oreilles entendent deux échos différents. Il est le même des deux côtés quand le son vient d'un seul côté.
- MAP09, hors des secteurs marqués : un tir n'ajoute rien. MAP17, objet ramassé : silence complet sur les côtés.

**Fait** :
- `D64_SoundEcho` (`src/sound/d64_sound.cpp`), réglage `d64_reverb` (1 : Kex ; 0 : pas d'écho). `snd_efx 0` d'UZDoom le coupe aussi.
- Un son peut avoir son propre écho, en plus de l'environnement du lieu : `SNDF_ECHO`, `SoundEngine::GetEcho` et `OpenALSoundRenderer::SetEcho`. Il est gardé avec le son, aussi dans les sauvegardes. Aucun autre jeu n'en demande.
- Les trois échos sont dans `filter/doom64/reverbs.txt`, au format `REVERBS` d'UZDoom (numéros 64 1, 64 2 et 64 3) : un mod peut les remplacer.
- OpenAL Soft rend un écho plus fort au milieu que sur les côtés (5 dB). Il y en a donc **un pour chaque côté**, le second un peu plus petit pour ne pas être pareil : largeur de Kex retrouvée.
- L'écho d'OpenAL arrive plus tard que celui de FMOD : les retards de Kex (15 et 22 ms) sont mis à 0 et la salle est plus petite. Niveaux réglés sur la mesure.

| Nos échos, comparés à Kex | « Echo » | « Heavy » |
|---|---|---|
| Niveau, 0 à 0,4 s | 0,0 dB (varie de 0,9) | + 0,2 dB (varie de 0,9) |
| Par octave, 125 à 4 000 Hz | − 0,2 à + 2,9 dB | − 1,5 à + 1,5 dB |
| 8 000 Hz | − 2,5 dB | − 3,1 dB |
| Fin de l'écho (1 à 1,6 s) | 0 à − 4,5 dB | 0 à − 4 dB |

Les deux drapeaux ensemble : 3,9 s mesurées (fiche : 4) ; aucun moment de vidéo pour comparer, niveau déduit des deux autres.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Secteur regardé | celui de la source du son | idem (`s_sound.c`) | idem (`s_sound.cc`) | celui du joueur (`environmentsector`) ; un secteur peut couper l'écho des sons qui en partent | celui du joueur (zones d'UZDoom) | rien (cartes de Doom II) |
| « Echo Sounds » | 1,75 s | « grande salle » de la console, envoi 16 | grande salle de FluidSynth, envoi 16 | « D64_Echo », 1,9 s | « Concert Hall » d'UZDoom | — |
| « Heavy Echo Sounds » | 3 s, même force | la même salle, envoi 32 | la même salle, envoi 32 | « D64_HeavyEcho », 2,8 s | « Arena » d'UZDoom | — |
| Les deux | 4 s | le premier gagne | le premier gagne | un seul nom par secteur | idem | — |
| Sons sans source | sans écho | idem | idem | GZDoom | UZDoom | — |

Sur la N64 et dans Doom64EX, « Heavy » est donc deux fois plus fort ; dans Kex, il dure plus longtemps. On suit Kex.

**Limite** : l'effet de FMOD, propriétaire, n'est pas repris : le nôtre est celui d'OpenAL Soft, réglé pour donner le même niveau, la même largeur et les mêmes durées. Le grain de l'écho n'est pas exactement le même.

## Démos d'origine (`DEMO1LMP` à `DEMO4LMP`, relues le 28/12/2026)

**Kex n'a pas d'astuce** : il rejoue les touches dans le même code que les parties, et ce code calcule comme la N64, au bit près. Rien ne recale le joueur en route.

**Format** [données] : 16 000 octets, soit 4 000 mots de 32 bits, octet fort d'abord. 13 mots de configuration des boutons, 1 mot de sensibilité du stick (0), puis un mot par tic : boutons dans la moitié haute, stick dans
la moitié basse (gauche-droite, puis haut-bas). Ordre de la configuration : droite, gauche, avancer, reculer, tirer, utiliser, carte, courir, pas de côté, pas à gauche, pas à droite, arme précédente, arme suivante.

| Démo | Carte | Mots joués par Kex | Fin |
|---|---|---|---|
| 1 | MAP03 | 2 003, 66,8 s | START |
| 2 | MAP09 | 1 264, 42,1 s | START |
| 3 | MAP17 | 2 088, 69,6 s | START |
| 4 | MAP32 | 3 154 sur 3 985, 105,1 s | sortie de la carte |

Les quatre n'utilisent que la croix et les boutons. Le stick ne donne que −1, 0 ou 1.

**Kex** :
- `140141490` choisit : démos 1, 2 et 3, la 4ᵉ avec `g_unlockhecticdemo`, puis le titre.
- `140140e00` commence : le lump, ou un fichier `<nom>.lmp` ; configuration copiée ; hasard à 0 (`P_Random` `140668124`, `M_Random` `140668134`) ; difficulté 2, « I Own Doom! » ; carte chargée ; drapeau de démo `140730c70`.
  **Le premier mot des tics est sauté** : il lit l'octet 0x34, la sensibilité, puis repart à 0x3c.
- `140141290`, à chaque tic : un mot lu, boutons traduits (table `14053fee0`, dans l'ordre ci-dessus), START termine ; puis le tic normal `14017f4c0`. Après le dernier mot, la partie continue sans touches.
- `140141120` dessine la partie, puis « Demo » (`$g_demo_mode`) centré en y 10, rouge (192, 0, 0). Ni santé, ni munitions, ni messages (`14017f280`).
- Champ de vision de départ, 74 (`140189330`). Pas de vibration ni de succès.
- **Rien d'autre ne bouge la vue.** Le tic (`14017f4c0`) saute la lecture des touches (`140180b20`), de la souris (`140180fb0`) et du stick (`140181410`) quand le drapeau de démo est mis. Kex lit aussi les touches et la souris à chaque image, pour que la vue réponde
  tout de suite (`g_pollinputbetweenframes`, 1 au départ, `14013a760`) : là encore, sauf pendant une démo. La place et l'angle de la vue sont toujours adoucis entre deux tics (`cl_interpolation`), donc une démo tourne en douceur.
  UZDoom a la même idée (`P_NoInterpolation`, `LocalViewAngle`) ; il ne savait pas que nos démos en étaient : la souris bougeait l'image, et la vue tournait 30 fois par seconde, par à-coups. Corrigé le 28/12/2026, après la D.6.

**Ce que le drapeau de démo change dans la simulation**, rien d'autre :
- **Le bruit du stick** (`1401801e0`) : la N64 prend par erreur la hauteur du stick comme vitesse de rotation. Le joueur ne tourne à la vitesse de course que si « courir » est tenu, s'il n'avance ni ne recule, **et** si cette hauteur n'est pas
  exactement 0. RE fait pareil (`p_user.c`, `sensitivity`). La note de l'étape 3.3 oubliait la dernière condition.
- **`p_fixlineskips`** (1 au départ) est coupé : ni lignes ni téléports cherchés un demi-pas plus loin quand le joueur dépasse 16 unités par tic (`140164fe0`, `14017e880`).
- **Missile contre un mur sous le ciel** (`1401538f0`) : disparaît toujours si le plafond derrière est un ciel ; en partie, seulement s'il est plus bas que le missile.

**Ordre d'un tic** (`14017f4c0`), le même que dans RE (`P_Ticker`) :
1. portes, sols, lumières (une seule liste, dans l'ordre de création) ; rien au tout premier tic ;
2. vue des monstres dont l'état finit ;
3. mouvement puis état de chaque chose, dans l'ordre de création, **sauf le joueur** ;
4. leurs actions ;
5. défilements, macros, messages ;
6. **le joueur** (`1401806e0`) : son mouvement, sa commande, sa poussée, ses yeux, son arme.

**Nombres** : entiers 16.16 ; sinus lus dans `sinetable.lmp` de `Doom64.kpf` (10 240 valeurs, 43 à une unité près d'un calcul direct) ; angles par la table `tantoangle` de Doom (`1403ee600`, identique à celle de RE), division
`(8 × y) / (x >> 8)` ; BLOCKMAP, REJECT et NODES du WAD.

### Les ROM de l'utilisateur (28/12/2026)
Lues en mémoire seulement ; rien n'en est gardé. « Doom 64 (USA) » et « Doom 64 (USA) (Rev 1) », comparées instruction par instruction (adresses à part) :
- mêmes démos, mêmes cartes, mêmes règles de jeu. « Rev 1 » change la gestion de la carte mémoire et de la manette (`I_SystemTicker`, `I_Init`), ajoute l'écran `PLLEGAL`, déplace une fonction du son, et ajoute un test à
  `P_RefreshBrightness`. Cinq mots de ce dernier sont le seul écart dans les fichiers `p_*.c` ;
- la table du hasard est en `8005A190` dans la première édition, comme dans RE, et en `8005A240` dans « Rev 1 » : **les adresses de RE sont celles de la première édition** ;
- les quatre démos sont identiques, octet pour octet, à celles de `DOOM64.WAD` de Kex ;
- cartes : 32 des 33 comparées sont identiques à celles de Kex, aux numéros de textures près (numéro sur la N64, empreinte du nom dans Kex) ; MAP07 n'a pas pu être relue par mon outil.

| Point | Kex | RE (N64) | Doom64EX | DZDoom | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Démos d'origine | jouées | jouées | non : attend son format `DM64` | trois démos refaites pour GZDoom | aucune | aucune |
| Fin | START ; ensuite, sans touches | START ou 4 000 mots | son propre marqueur | — | — | — |
| Bruit du stick | reproduit, en démo | d'origine | — | — | — | — |
| Souris et manette pendant une démo | pas lues | les boutons de la démo remplacent ceux de la manette | remplacées par la démo | la vue ne les suit pas (`!demoplayback`, comme UZDoom) | — | — |
| Calculs | entiers | entiers | entiers | ceux de GZDoom | nombres à virgule d'UZDoom | idem |
| Collisions | d'origine, erreurs comprises | d'origine | corrigées | GZDoom | UZDoom | UZDoom |
| Hasard | table de Doom, à 0 | idem | celui de Boom | GZDoom | UZDoom | UZDoom |

### Les témoins (étape D.2, 28/12/2026)
Le même relevé, tic par tic, est pris dans trois jeux : hasard, joueur, arme, chaque chose, chaque secteur. Le premier nombre qui diffère dit où regarder.

**Console** (première édition de la cartouche, BizHawk, script hors du dépôt), adresses vérifiées à l'exécution :
- index de `P_Random` en `8005A18C`, de `M_Random` en `8005A188` (RE les note dans l'autre sens) ; tic `80063134` ; carte `80063238` ; joueur `80063240` ; démo en cours `800633A8` ; début et place de la démo `8005A180`, `8005A184` ;
  touches `80063148` ;
- liste des choses : tête en `800A6288`, suivante à + 0x1C, fiche de 0x94 octets dans l'ordre de RE (`doomdef.h`) ;
- secteurs : pointeur en `800A5E88`, nombre en `800A5EE8`, fiche de 0x78 octets. Les adresses de RE pour les données de carte (`p_setup.c`) ne sont pas les bonnes ;
- un tic toutes les deux images ; deux relevés sont identiques à l'octet près.

**Kex** (`DOOM64_x64.exe`, toujours chargé en `140000000`), lu en mémoire sans rien y écrire :
- tic `14075b1f0`, augmenté en dernier ; place dans la démo `14053ffd8` ; carte `140543428` ; index `140668124` et `140668134` ;
- joueur en `14075b220` ; tête des choses en `140542160`, suivante à + 0x30 ; secteurs `140669030`, nombre `140669018`, fiche de 0xa8 octets ;
- chose : place 0x00, drapeaux 0x18, joueur 0x20, cible 0x58, angle 0x68, sol et plafond 0x78, rayon et hauteur 0x80, vitesse 0x88, type 0x94, tics 0xa0, état 0xa8, santé 0xb0, direction 0xb4, pas 0xb8, réaction 0xbc, seuil 0xc0,
  opacité 0xc4, tid 0xe0.

**UCZDoom** : `d64_demotrace <fichier>` écrit ce relevé pendant une démo (`d64_trace.cpp` ; depuis la D.4, avec le rayon, la hauteur et le numéro de chaque chose) ; `d64_demofast 1` joue la démo sans image, en une ou deux secondes.

**Démarrage** : la console lit les deux premiers mots avant que le monde ne bouge, d'où le mot que Kex saute. Le hasard repart de 0 **après** le chargement de la carte (`P_Start` ; Kex `14017eb30`), et reste à 0 tant que rien ne se passe.

**Kex est la console** : dans les démos 1 à 3 (5 357 tics), le hasard, le joueur, les secteurs et toutes les choses sont les mêmes à chaque tic, aux détails près ci-dessous. Dans la démo 4, jusqu'au mot 1 996.

**Où Kex diffère de la console** (il décide) :
- **Fléchettes sans cible** (`P_SpawnMissile` `1401639d0`) : Kex ne vérifie leur place que s'il y a une cible ; la console, toujours. Or cette vérification vide la liste des lignes que le joueur vient de franchir. Dans MAP32, au mot
  1 997, le joueur franchit deux lignes-pièges d'un coup : un seul lancer sur la console, deux dans Kex. La suite de la démo 4 n'est donc pas la même, mais les deux arrivent à la sortie de la carte au même mot, 3 155.
- Joueur mort : il tourne vers son tueur de 5° exactement par tic (`0x38E38E3`) ; sur la console, de `0x38E0000`.
- Image du joueur au premier coup de fusil : 6 tics dans Kex, 12 sur la console. UCZDoom suit Kex.
- Gouttes de sang : les mêmes tirages, dans un autre ordre, donc d'autres places. Yeux du joueur : balancement en avance d'un tic.
- Une chose retirée reste un tic de plus dans la liste.

**Fins** : START pour les démos 1 à 3 ; la démo 4 finit par la sortie de MAP32, au mot 3 155 (105 s). Dans les démos 1, 2 et 3, le joueur meurt vers la fin (mots 1 941, 1 190 et 2 016), sur la console comme dans Kex : ce n'est pas une désynchronisation. Seule la 4 le laisse vivant.

### Le mouvement du joueur, nombre par nombre (étape D.3, 28/12/2026)
**Prouvé avant le code** : cette règle, réécrite à part et rejouée sur les relevés de Kex, donne la place et la vitesse exactes du joueur dans 8 488 tics sur 8 509. Les 21 autres sont ceux où il est blessé (poussée des dégâts).

**Nombres** : entiers de 32 bits, 1 / 65 536 d'unité. Produit : `(a × b) >> 16` sur 64 bits. Quotient : `(a << 16) / b`, borné si `|a| >> 14 ≥ |b|`. Sinus : `sinetable.lmp` de `Doom64.kpf`, 10 240 valeurs, jusqu'à 27 / 65 536 du vrai sinus.

**Déroulement** (`14017ff70`) :
1. si la vitesse n'est pas nulle : essai d'aller à place + vitesse **en un seul pas**, sinon glissement ; puis, au sol (un cadavre : sur le sol de son secteur), arrêt si les deux vitesses sont sous `0x1000`, sinon `(v >> 8) × 0xD2`. Les touches ne comptent pas ;
2. « au sol » est retenu à cet instant, avant le mouvement vertical : c'est lui qui permet la poussée des touches ;
3. mouvement vertical, puis un tic de l'image du joueur.

**Essai** (`140160e10`, `140164fe0`, test de place `140164c90`) :
- secteur sous le point par les NODES du WAD (`140188a50`) ; sol, plafond et point le plus bas partent de lui ;
- **choses** d'abord (`140164950`), dans les cases du BLOCKMAP touchées par la boîte du joueur, colonne par colonne ; une chose est rangée dans la seule case de son centre, la dernière arrivée en tête. Contact si `rayons − (dx + dy − plus petit / 2) > 0`. Un
  objet à ramasser est retenu (le dernier seul) ; une chose solide arrête tout ;
- **lignes** ensuite (`140164a80`) : boîte, puis les deux coins opposés selon la pente de la ligne. Une ligne à une face, `BLOCKING`, `0x800` ou dont un secteur est fermé arrête tout. Jusqu'à 64 lignes à franchir sont retenues ;
- côté d'une ligne (`1401615a0`) : produit des **unités entières** (`>> 16` avant de multiplier) ;
- refusé si la place est trop basse, ou si la marche dépasse 24 ;
- accepté : le joueur est déplacé, puis ses lignes sont lancées, de la dernière à la première ;
- dans les deux cas, l'objet retenu est ramassé à la fin : **un seul par essai**.

**Glissement** (`14017a100`, tracé `140161a80`, `140161890`, mur `14017a020`) : trois coins de la boîte, ceux qui avancent, cherchent le premier mur bloquant sur le trajet (128 au plus, cases du BLOCKMAP). Le joueur avance jusqu'à lui (fraction − `0x800`), puis le reste
de sa vitesse est projeté sur la direction du mur : elle vient de l'angle du seg qui commence comme la ligne (`140176fc0`). Trois essais ; ensuite, ou si aucun mur n'est trouvé, le joueur essaie un axe puis l'autre, et s'arrête si rien ne passe.

**Sol ou plafond qui bouge** (`1401557f0`, `1401555f0`) : Kex reprend tout ce qui est dans les cases du secteur, élargies de 32 unités (`140177f30`), même ce qui ne le touche pas ; le même test de place donne les hauteurs. Un joueur posé sur le sol le suit toujours, même quand il descend très vite ; UZDoom le laisse tomber au-delà de 9 unités par tic.

**Lignes franchies vite** : `p_fixlineskips` vaut 1 au départ. Hors démo, au-dessus de 16 unités par tic, les lignes sont testées une demi-vitesse plus loin, sans relancer la même au tic suivant (`+0x4c` de la ligne) ; le téléport (`14017e880`) fait le même test.
`compat_collision` du MAPINFO est lu (`+0x30` de la fiche de la carte), mais aucune fonction ne s'en sert.

**Six sources** :

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Nombres | entiers 16.16, table de sinus | idem | idem | entiers de GZDoom 1.9.1 | à virgule | à virgule |
| Pas | un seul | un seul | un seul | en morceaux | en morceaux | en morceaux |
| Friction | `(v >> 8) × 0xD2` | idem | `FixedMul(v, 0xD200)` | `scalefriction` 0,90518 | rapport à celle d'UZDoom | idem |
| Glissement | trois coins, projection | idem | idem | GZDoom | UZDoom | UZDoom |
| Choses | octogone, case du centre | idem | octogone en option | carré | UZDoom | UZDoom |
| Objets ramassés | un par essai, après | idem | idem | tous, pendant | tous | tous |
| Ordre | portes et lumières, vue, choses, macros, joueur | idem | joueur d'abord | joueur d'abord | UZDoom | UZDoom |
| Lignes franchies vite | une demi-vitesse plus loin | non | non | GZDoom | UZDoom | UZDoom |

**Dans UCZDoom** (`src/playsim/doom64/d64_move.cpp`, réglage `d64_kexmoves`) : les mêmes calculs, sur les acteurs d'UZDoom, qui gardent ces nombres sans perte.
- **Ordre du tic** (`P_Ticker`) : UZDoom fait penser le joueur au début du tic, Kex à la fin. La suite des calculs est la même : touches, portes et lumières, vue, choses, actions, macros, mouvement du joueur, touches… Seule la coupure change, et la touche se voit un tic
  plus tôt que dans Kex. Une porte lancée pendant le tic part au suivant, comme dans Kex.
- Les NODES, le BLOCKMAP et les angles des segs du WAD sont gardés au chargement ; une carte dont ils sont faux garde les mouvements d'UZDoom, avec un message.
- Gardés d'UZDoom : vol, nage, `noclip2`, saut et accroupissement si on les active, classes de joueur sans `D64PHYSICS`, `CanCollideWith` et événements des mods.

### Les monstres et les missiles, nombre par nombre (étape D.4, 28/12/2026)
**Prouvé avant le code** : la règle ci-dessous, réécrite à part et rejouée sur les relevés de Kex des quatre démos, donne la place exacte de 11 458 mouvements de missiles, 4 668 pas de monstres, 188 624 mouvements de sang, de fumée et de débris, et 417 de cadavres :
tous justes. L'élan de départ des missiles et l'angle des monstres vers leur cible aussi. Au départ des quatre démos, toutes nos choses ont la place, la hauteur et l'état de celles de Kex.

**Angle vers un point** (`1401887e0`) : table de Doom, 2 049 angles de 0 à 45° (`1403ee600`), prise à `petit côté × 8 / (grand côté >> 8)`. Elle vient d'une formule en simple précision, qui la redonne exactement. Distance approchée : grand côté + moitié du petit.

**Deux tests de place** :
- celui du joueur (`140164c90`, étape D.3) sert aussi aux **pas des monstres**, au missile que le joueur vient de lancer et à l'âme que crache un Pain Elemental. Pour eux : une ligne « bloque les monstres » arrête, sauf un missile ; un missile passe au-dessus et
  au-dessous des choses et traverse son tireur ; une ligne `0x800` ou dont un secteur est fermé est retenue : c'est elle que le monstre peut utiliser. Seules ces lignes-là : pas un mur ;
- un autre (`140153430`, le `PB_` de RE) pour **ce qui va par son élan** : missiles, âmes en charge, cadavres, sang. Case par case : les lignes, puis les choses solides seulement, en carré (`|dx|` et `|dy|` < somme des rayons), sans l'octogone. Côté d'une ligne par deux
  coins et une comparaison un peu différente. Aucune ligne n'est lancée. La dernière ligne qui a baissé le plafond, ou celle qui arrête, est retenue.

**Élan** (`1401538f0`) : chaque vitesse perd ses 3 derniers bits, puis se coupe en deux jusqu'à 16 unités au plus ; les morceaux sont égaux et refaits de la place atteinte. Marche de 24 au plus ; pas de trou de plus de 24, sauf `DROPOFF` et `FLOAT`. Arrêté : une âme cogne
à la fin du tic ; un missile touche ; le reste perd sa vitesse. Friction du joueur, au sol seulement ; un cadavre glisse tant que son sol n'est pas celui de son secteur.

**Un missile disparaît sans exploser** si rien n'est touché et si la ligne retenue est à une face avec un milieu `BLANK`, ou si le plafond du secteur derrière elle est le ciel et plus bas que le missile (en démo, sans regarder la hauteur, comme sur la console). Sous un
plafond de ciel aussi (`140153bb0`).

**Hauteur** (`140153bb0`) : z + vitesse ; un monstre volant monte ou descend de 4 vers sa cible s'il en est plus près que 3 fois l'écart, avec sa propre demi-hauteur ; au sol : vitesse au moins 0, un missile explose (pas le feu de la Mother Demon) ; sinon gravité : − 2, puis − 0,75
par tic ; au plafond : redescendu, un missile explose.

**Pas d'un monstre** (`14015a550`) : 65 536 ou 47 000 / 65 536 par unité de vitesse, en diagonale. Un monstre volant qui ne passe pas monte ou descend de 4 et le pas compte comme fait.

**Départ d'un missile** (`1401639d0`) : angle vers la cible, vitesse × sinus de la table ; vitesse verticale = écart de hauteur ÷ (distance ÷ vitesse), en divisions entières. **Impact** (`140162d00`) : dégâts, puis ce que fait la chose. La fléchette laisse le sang de sa
victime, ou une fumée et le son 84 ; le feu de la Mother Demon lance le joueur vers le haut. Ces deux-là n'ont pas d'état de mort : ils disparaissent sans tirer de nombre.

**Poussée des dégâts** (`14015ec10`) : `dégâts × 0x190000 / masse`, `× 4` en chute en avant, puis `(poussée >> 16) × sinus` : des unités entières.

**Secteur qui bouge** (`1401557f0`, `1401555f0`) : tout ce qui est dans ses cases, élargies de 32 unités, est revu : colonnes, puis lignes, puis la dernière chose arrivée d'abord. Le sang et les missiles ne sont dans aucune case : leur sol ne suit pas.

**Ordre des choses** : la liste de Kex va de la plus ancienne à la plus récente ; les fléchettes partent donc dans l'ordre de la carte.

**Six sources** :

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Nombres | entiers | entiers | entiers | entiers de GZDoom | à virgule | à virgule |
| Missiles, cadavres | leur propre test, en carré | idem | le même test que le joueur | GZDoom | UZDoom | UZDoom |
| Élan | morceaux égaux, 16 au plus | idem | morceaux par moitiés | GZDoom | UZDoom | UZDoom |
| Pas en diagonale | 47 000 / 65 536 | idem | idem | 46 341 / 65 536 | UZDoom | UZDoom |
| Chose rangée | case de son centre | idem | idem | toutes les cases touchées | idem DZDoom | idem DZDoom |
| Missile et ciel | disparaît ; règle d'origine en démo | disparaît contre un mur | disparaît | GZDoom | UZDoom | UZDoom |
| Impact d'une fléchette | sang, ou fumée et son 84 | idem | idem | idem, dans ses états de mort | fumée et son | — (cartes de Doom II) |

**Dans UCZDoom** : `d64_fixed.cpp` (nombres entiers, sinus, angles), `d64_move.cpp` (mouvements), `d64_enemy.cpp` (attaques). Toutes les choses avec `D64PHYSICS` ; un missile de mod qui rebondit, traverse ou suit le sol garde les mouvements d'UZDoom, comme les choses sans
ce drapeau. `D64MissileHit`, fonction virtuelle de `Actor`, dit ce qu'un missile fait de plus à l'impact. `d64_kexmoves 0` rend les mouvements d'UZDoom.

### La vue, les tirs, le bruit et « utiliser », nombre par nombre (étape D.5, 28/12/2026)
**Prouvé avant le code** : la règle ci-dessous, réécrite à part et rejouée sur les relevés de Kex des quatre démos, retrouve les 8 709 regards des monstres, les 1 760 traces de sang et de fumée des 91 coups de feu du joueur, au 1 / 65 536 près, et la porte ou
l'interrupteur des 13 pressions sur « utiliser ». Sans exemple dans les démos, donc lus dans Kex seulement : poing, tronçonneuse, BFG, Unmaker, tirs des zombies et des marines.

**Résultat** : avec cette règle dans le moteur, les quatre démos suivent Kex jusqu'à leur dernier tic : hasard, joueur, et chaque chose de la carte (place, hauteur, vitesse, santé, état). Restaient deux nombres du joueur, sans effet sur la partie : son compteur de cible
et, une fois mort, l'angle de sa vue (étape D.6).

**Vue** (`140179ed0`, `140179dd0`, `140179b40`) : d'abord le REJECT du WAD (utile dans 35 cartes sur 40), puis les NODES, depuis les yeux du monstre (hauteur moins son quart, `>> 2`) jusqu'à la chose. Dans chaque sous-secteur traversé, la ligne de chaque SEG, une seule fois :
elle ne compte que si le regard la coupe, en unités entières, entre 4 et 65 536 / 65 536 de son trajet. Une ligne à une face, ou un passage fermé, arrête le regard. Sinon, si les sols ou les plafonds diffèrent, ce qu'on voit encore de la chose se resserre :
`((ouverture − yeux) × 64 / (fraction >> 2)) × 256`. Ni direction, ni lumière. RE arrondit les places au milieu de 2 unités (`& ~0x1ffff | 0x10000`) ; Kex non : avec cet arrondi, deux des 8 709 regards seraient faux.

**Trajet d'un tir** (`140161a80`) : les cases du BLOCKMAP traversées. Dans chacune, les choses tirables rangées là (la dernière arrivée d'abord), puis les lignes. Une chose est coupée par une diagonale de son carré, celle qui fait face au tir. Au plus 128 rencontres,
prises ensuite de la plus proche à la plus lointaine. C'est aussi le trajet du glissement du joueur (D.3), avec les lignes seules.

**Visée** (`140179540`, `140179370`) : depuis le milieu du tireur + 12, ou une hauteur donnée (roquette 42, plasma et BFG 32, Unmaker 40). Fenêtre de pente ± `0xC000` (0,75), resserrée par chaque ligne à deux faces dont les sols ou les plafonds diffèrent ; la première chose dans la fenêtre donne
la pente, au milieu de ce qu'on en voit. Balles et missiles du joueur : devant lui, puis 5,625° à gauche, puis à droite, jusqu'à 1 024 unités.

**Tir** (`1401799d0`, `140179640`) : à la pente visée ± 1 / 65 536. Sans pente, un monstre garde la fenêtre de ± 0,75 ; **le joueur, lui, ne frappe qu'à sa hauteur** : la pente vient alors de son angle de vue haut et bas, toujours 0 dans Kex (visée automatique `+0x231` du joueur : réglage de Doom64EX, fixé à 1 dans Kex). C'est
le cas du poing et de la tronçonneuse : la chose doit passer à 44 unités au-dessus des pieds du joueur. Une ligne « tir » est lancée quand le tir la traverse. Fumée 4 unités avant le mur, à la hauteur du milieu de la fenêtre de départ ; aucune si une des trois textures du côté avant est `BLANK`, ni
au-dessus d'un plafond de ciel, ni entre deux ciels. Sang ou fumée 10 unités avant une chose, puis les dégâts. La fumée courte du poing vient quand la portée du dernier tir est exactement 80 ; une fléchette qui touche ensuite un mur la prend aussi.

**Poing** (`140166ba0`) : le joueur se tourne vers sa cible, avec la table d'angles de Doom. **Tronçonneuse** (`140166cb0`) : 4,5° par coup vers elle (`0x3333333`), puis 4,29° (`0x30c30c3`) d'un côté ou de l'autre.

**Laser** (`140168b00`, `140167ba0`) : coupé en morceaux par les NODES du WAD. **Âme d'un Pain Elemental** (`14015c4b0`) : le trajet entre les deux ne doit couper aucune ligne à une face.

**Bruit d'un tir** (`140166720`, `1401661f0`) : seulement si le secteur du joueur n'est pas celui de son dernier bruit (`+0x210`) : tirer, ouvrir une porte et tirer encore sans changer de secteur ne réveille personne derrière. Il passe une ligne si le sol avant est sous le plafond arrière, le sol arrière
sous le plafond avant, et si le secteur arrière est ouvert (le secteur avant peut être fermé) ; deux lignes « bloque le son » l'arrêtent.

**« Utiliser »** (`140160f30`) : pas un trajet. Les lignes regardées sont celles dont la boîte touche la boîte du geste (64 unités devant le joueur), vues de face. Une ligne à special l'emporte sur toutes les autres, même plus loin, même si le geste ne la coupe pas vraiment ; à défaut, la plus proche des lignes
fermées. Il faut ensuite qu'elle soit « à utiliser » et que sa plaque soit entre les pieds et la tête du joueur ; sinon, le « oof » (son `0x5c`). Hauteur de la plaque, si la ligne a un drapeau d'interrupteur (`0xe000`) : avec `0x10000`, sol arrière − 32, ou sol avant + 32 pour une ligne à une face ; sinon
plafond arrière + 32, et pas de limite pour une ligne à une face ; plus le décalage vertical du côté avant. Sur 667 places tirées au hasard près des lignes « utiliser » de dix cartes, Kex réussit 66 fois là où un trajet direct échoue, et jamais l'inverse.

**Six sources** :

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Vue | REJECT, NODES, unités entières | idem, places arrondies à 2 unités | comme Kex | GZDoom | UZDoom | UZDoom |
| Tir | entiers, BLOCKMAP, diagonale de la chose | idem | idem, visée verticale des monstres | balles de GZDoom | UZDoom | UZDoom |
| Poing, tronçonneuse | à la hauteur du joueur seulement | fenêtre de ± 0,75 | visent en hauteur, comme les balles | GZDoom | UZDoom | UZDoom |
| Mur `BLANK` | pas de fumée | seulement sous un ciel | comme Kex | réglage à lui | — | — |
| « Utiliser » | boîte de 64, lignes à special d'abord, de face | idem, portée 70, murs de dos aussi | trajet, première ligne à special | GZDoom | UZDoom | UZDoom |
| Bruit | une fois par secteur du joueur | idem | à chaque tir | GZDoom | UZDoom | UZDoom |

**Dans UCZDoom** : `d64_blocks.cpp` (cases, nœuds, trajet), `d64_shoot.cpp` (vue, visée, tir, bruit, « utiliser »), `D64_CheckUseHeight` (`d64_switches.cpp`). Le tir, la vue et le bruit suivent Kex dans toute carte DOOM 64 ; « utiliser » et le bruit, pour les joueurs avec `D64PHYSICS`. Les choses de mods
qu'on peut utiliser (`Used`, `USESPECIAL`) marchent toujours. `d64_kexmoves 0` rend les calculs d'UZDoom.

### Ce que la comparaison montrait encore (étape D.6, 28/12/2026)
**Comparaison complète** des relevés des quatre démos : hauteur des sols et des plafonds, images, drapeaux, cibles, rayon et hauteur de chaque chose, yeux du joueur, arme et éclair à l'écran. Aucun écart pour les portes, les ascenseurs, les images et les tics des armes. Restaient trois
écarts, invisibles en jeu.

**Balancement** (`1401803f0`, `140166830`) : `((vx × vx) + (vy × vy)) >> 2` en entiers, 16 au plus. Yeux : hauteur de vue + `sinus[(temps × 409) & 8191] × (balancement / 2)`. Arme au repos : x = 1 + `cosinus[(temps × 128) & 8191] × balancement`, y = 32 + `sinus[(temps × 128) & 4095] × balancement`. Les
cosinus de `sinetable.lmp` sont rangés 2 048 places après les sinus et ne leur sont pas exactement égaux. L'éclair est toujours à la place de l'arme. Rejoué sur les relevés de Kex : 8 473 balancements sur 8 505 (les 32 autres : le recul d'une arme vient après le calcul), 4 936 places de l'arme sur 4 936.

**Joueur mort** (`140180510`) : sa vue tourne de `0x38E38E3` par tic (5° arrondis) vers son tueur, dont l'angle vient de la table de Doom ; 214 tics sur 214. Son compteur de cible (`threshold`) part de 90, comme celui des monstres (`14015ec10`) ; il ne descend jamais.

**Six sources** :

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Balancement | entiers | idem | idem | GZDoom | le sien, à virgule | le sien, à virgule |
| Vue du mort | 5° par tic, table | idem | idem | GZDoom | UZDoom, modifié | UZDoom, modifié |
| Compteur | 90 | 90 | 90 | 100 | UZDoom | UZDoom |

**Dans UCZDoom** : `D64SetBob`, `D64SetBobbedViewZ` et `DeathThink` (`doom64player.zs`), `A_D64WeaponReady` (`doom64shared.zs`), `D64Sine` et `D64Cosine` (`d64_move.cpp`). **Gardé d'UZDoom**, sans effet sur la partie : une fumée retient qui a tiré ; un joueur mort prend son tueur pour cible ; son arme, déjà
sous l'écran, est retirée.

### La boucle du titre (étape D.7, 28/12/2026)
Lu dans l'exécutable, mesuré dans la vidéo de l'utilisateur du 25/12/2026 (quatre démos), et vérifié avec DOOM64RR, qui s'en sert.

**Écrans** : la boucle principale (`14013a1d0`) change d'écran quand un tic rend 2 (fondu) ou 3 (fonte), ou quand un départ demande lui-même l'écran 11 (fondu).
| Écran | Départ, fin, dessin, tic | Rôle |
|---|---|---|
| 1 | `14017eb30`, `14017ee20`, `14017f280`, `14017f4c0` | une carte |
| 2 | `140140ce0` | charge la carte en cours, puis écran 1 |
| 8 | `14013d150` … `14013d4b0` | titre |
| 10 | `140141030`, `140141040`, `140141120`, `140141480` | une démo |
| 14 | `140141490` | choisit la démo et charge sa carte (`140140e00`), puis fondu et écran 10 |

- **Place dans la boucle** : `140727d8a`, 0 à 4. Remise à 0 à la fin de MAP33, après 900 tics de titre, et après la dernière démo ; pas quand on quitte une démo par une touche.
- **Ordre** : MAP33, démos 1 à 3, la 4ᵉ si `g_unlockhecticdemo`, titre ; puis démos et titre. MAP33 ne revient qu'après les crédits.
- **Noir** : l'écran 14 n'a pas de dessin. Son fondu de 26 tics se voit donc comme du noir, en plus de la fin de la transition d'avant ; aussi avant le titre, quand la dernière démo finit par START. Dans la vidéo : 33 à 51 tics de
  noir avant une démo, 21 avant le titre après la 4ᵉ, qui finit par la sortie de la carte.
- **Sortie de la carte** pendant une démo (`14017f330`) : le titre, ou les démos si c'est MAP33. Jamais la démo suivante.
- **Joueur mort** : une fois à terre, tirer ou utiliser le fait renaître (`140180510`, état 2) ; le tic suivant rend 3 vers l'écran 2. La même carte recommence donc comme une carte ordinaire, le drapeau de démo toujours mis : ni touches, ni
  « Demo », ni affichage, jusqu'à la sortie de la carte ou une touche. Aucune des quatre démos ne le fait.
- **DOOM64RR** en dépend : sa MAP03, « Exordium », raconte l'histoire du mod avec des caméras. Une macro y écrase le joueur au premier tic ; la première pression de la démo 1, au tic 69, fait repartir la carte, qui dure alors
  5 261 tics (2 min 55), puis sort vers le titre. Son lisez-moi l'annonce : l'histoire vient après MAP33, puis toutes les 30 secondes de titre.

| Point | Kex | RE (N64) | Doom64EX | DZDoom (idées) | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Boucle | MAP33, démos, titre, puis démos, titre | MAP33, démos, crédits, puis MAP33 | titre, crédits, démos, MAP33 | MAP33, trois démos refaites, crédits | la carte seule | la carte seule |
| 4ᵉ démo | si débloquée, à chaque tour | une seule fois après le mot de passe | si débloquée | aucune | — | — |
| Sortie de la carte pendant une démo | le titre | la suite | pas de règle trouvée | celle de GZDoom | — | — |
| Une touche | le titre | le titre | le titre | le titre | le menu | le menu |
| Réglages du joueur pendant une démo | pas de réglage de ce genre | — | ceux de la démo (`G_SaveDefaults`) | ceux de la démo, comme GZDoom | — | — |

**Réglages du joueur** (propres à UZDoom), essayés sur les démos 1 et 4 : visée automatique, `sv_smartaim`, `sv_dropstyle` et nombre de cadavres ne changent rien. « Ne jamais changer d'arme », les options de compatibilité, les monstres
rapides ou absents, les munitions infinies et la gravité les désynchronisent.

**Fait** :
- `D64_AskFirstDemo`, `D64_AskNextDemo`, `D64_RestartDemoMap` (`d64_demo.cpp`), `D64_AskTitleDemos` (`d64_title.cpp`), `D64_KeepBlack` (`d64_wipe.cpp`) ; réglage `d64_titledemos` (1 : Kex ; 0 : MAP33 et titre seulement).
- `D64_BorrowSettings` : pendant MAP33 et les démos, les réglages de la partie prennent leur valeur de départ, sauf ceux des mods. Ils sont changés comme par un script : UZDoom n'enregistre donc pas ces valeurs, même si le jeu est fermé
  en pleine démo. « Ne jamais changer d'arme » est ignoré pendant une démo.
- « Enable Hectic Demo » et « Test Demos » du menu « Development ».

**Mesuré chez nous** : 29 à 41 tics de noir aux mêmes moments ; un tour complet donne aux quatre démos l'état de `d64_playdemo`, tic par tic.

**Écarts voulus** :
- une démo sans START finit avec son dernier mot ; Kex laisserait la carte tourner sans touches ;
- sans aucune démo à lire, MAP33 revient après le titre ; Kex remontrerait le titre ;
- « Test Demos » repart de la première démo quand la boucle est finie ; Kex irait au titre ;
- un mod qui change les armes ou les monstres par ZScript peut fausser les démos.

## Restant à étudier (au moment d'implémenter, avec le projet Ghidra conservé)

- Sprites « comme Kex » : étudiés à l'étape 5.6 (voir « Étape 5.6 dans UCZDoom ») ; grilles
  mélangées par la correction avant la phase 6. Reste ouvert, au choix de l'utilisateur : les
  sprites non coupés par les murs voisins.

Pour une nouvelle requête sans refaire l'analyse : relancer Ghidra headless avec
`-process DOOM64_x64.exe -noanalysis -postScript …` sur le projet `D:\UZDOOM64\ghidra\Doom64Kex`.
