# Analyses des moteurs et des données

Synthèse des analyses faites avant l'implémentation. Les numéros de ligne d'UZDoom sont ceux du
commit `b93aef4` (base de la branche `doom64`) et peuvent bouger avec les mises à jour.

---

## 1. UZDoom (moteur cible)

### Organisation
- `src/common/` : bibliothèque moteur partagée avec Raze (fichiers, textures, rendu
  OpenGL/Vulkan/GLES, audio/ZMusic, polices, menus, machine virtuelle ZScript, sérialisation, CVARs).
- `src/` : le jeu (`d_main`, `d_iwad`, `g_level`, `p_setup`, `p_openmap`, `p_saveg`), `gamedata/`
  (gameinfo, MAPINFO, xlat, animations), `maploader/`, `playsim/` et `mapthinkers/`,
  `rendering/hwrenderer/scene/`, `g_statusbar/`, `intermission/`, `utility/nodebuilder/` (ZDBSP).
- Paquets (`CMakeLists.txt`, `add_pk3`) : `wadsrc/static` → `uczdoom.pk3` (fichier n° 0) ;
  `wadsrc_extra` → `game_support.pk3` (contient `iwadinfo.txt`) ; `wadsrc_lights`, `wadsrc_bm`,
  `wadsrc_widepix`.
- Filtres par jeu : `game-DoomChex`, `game-<type>`, puis chaque préfixe de l'`Autoname` de l'IWAD
  (`d_main.cpp`, `resourcefile.cpp`). Doom 64 aura sa propre racine `doom64`.

### Ce qui existe déjà et servira
- **Couleurs « Doom 64 »** dans le rendu matériel : `sector_t::SpecialColors[5]` (sol, plafond, mur
  haut, mur bas, sprites) et `AdditiveColors[5]` (`src/gamedata/r_defs.h`), dégradés de murs
  (`hw_walls.cpp`), sols (`hw_flats.cpp`), sprites (`hw_sprites.cpp`). Le shader
  (`wadsrc/static/shaders/glsl/main.fp`) applique `texel += couleur additive` puis la multiplication
  par la couleur (dégradée) : c'est la formule de Doom 64.
- Éclairage sans atténuation à distance : options MAPINFO `nolightfade` et `evenlighting`.
- Feu « PSX/N64 » : `FireTexture` (`src/common/textures/firetexture.cpp`).
- `MF5_COUNTSECRET`, options d'objets `MTF_SECRET`, `MTF_NOINFIGHTING`, `SpawnFlags` 32 bits ;
  specials 162-167 réservés « Doom64 » (`src/playsim/p_lnspec.cpp`).
- `GameTicRate` (`src/common/utility/i_time.cpp`) : base pour la cadence 30 Hz.
- FluidSynth (dans ZMusic) contient un chargeur DLS natif, désactivé dans UZDoom, activé depuis
  l'étape 7.1a (`libraries/ZMusic/thirdparty/CMakeLists.txt`).

### Ce qui manque (à ajouter)
- Reconnaissance de l'IWAD Kex (`wadsrc_extra/static/iwadinfo.txt`, `src/d_iwad.cpp`) ; le MAPINFO de
  base doit être dans `uczdoom.pk3` (`src/gamedata/g_mapinfo.cpp`).
- **PLAYPAL** obligatoire (seul lecteur : `InitPalette`, `src/r_data/v_palette.cpp`), absent de l'IWAD
  Kex : en mode Doom 64, le moteur construit une palette neutre (étape 1.2). La **COLORMAP n'est pas
  obligatoire** : UZDoom la calcule à partir de la palette quand elle manque (`v_palette.cpp`,
  `r_swcolormaps.cpp`) ; corrigé à l'étape 1.2 (l'analyse initiale la donnait à tort obligatoire).
- Marqueurs `T_START/T_END` (`src/common/filesystem/source/file_wad.cpp`).
- Cartes en WAD imbriqué dans un lump `MAPxx` et lumps LEAFS/LIGHTS/MACROS (`src/p_openmap.cpp`,
  `src/doomdata.h`, `src/p_setup.h`).
- Chargeur binaire Doom 64 (nouveau `src/maploader/doom64.cpp`), traduction des specials en C++
  (le système xlat ne gère que 16 bits de flags : `src/gamedata/p_xlat.cpp`), macros, thinkers de
  lumière, ciels, brouillard Doom 64 (Kex et N64), filtre 3 points, miroirs, flashs additifs sur le
  monde, polices, HUD, intermission, menus, sons, musique DLS.
- Cadence : la constante `TICRATE` (35) est utilisée 194 fois dans 66 fichiers C++ et ZScript.

### Points d'attention
- `P_ActivateLine` et `P_ChangeSwitchTexture` stockent le special dans un `uint8_t`.
- Les assertions sont actives en `RelWithDebInfo` : la version doit être correcte (tags git, voir le
  journal, étape 0.1b).
- Le moteur logiciel ne gère qu'en partie les couleurs de secteur (pas de couleurs additives).
- Shaders : OpenGL et Vulkan partagent `wadsrc/static/shaders/glsl/` ; le rendu GLES a sa propre copie
  (`wadsrc/static/shaders_gles/glsl/`), qui peut tourner en GLSL ES 1.00 (GLES 2, sans `texelFetch`).
  Chaque effet Doom 64 est à ajouter aux deux.

---

## 2. Doom64EX (port PC)

- C++ (`src/engine/*`), `TICRATE 30`. Formats de cartes identiques à ceux de Kex ; son outil
  `wadgen` (ROM → WAD) définit le hachage des textures.
- **Le Doom 64 de Kex est le code de Doom64EX porté sur le moteur Kex3** (chemins de compilation
  dans l'exécutable) : EX est donc la base la plus proche de Kex.
- Écarts connus avec le N64 : générateur aléatoire style Boom, quelques specials (6, 22, 30, 66/67),
  portée « utiliser » 64, flag `0x800` = alignement du milieu (**Kex ne suit pas EX sur ce point**),
  macros réécrites librement.
- Textures : une seule liste murs + sols (`T_START`/`T_END`), mais **triée par ordre alphabétique**
  (`wad::merge`), contrairement à Kex qui garde l'ordre du WAD ; PNG 8 bits générés par wadgen
  (sous-palettes à la suite dans le PLTE) ; miroirs par `GL_MIRRORED_REPEAT` ; pas de `TT_START`.
- Licence : GPL v2 « ou ultérieure » → compatible.

### Acteurs dans Doom64EX (analyse de la phase 3, 02/12/2026)
- Tables `common/info.cc` : 131 types, 797 états, 127 sprites, champs `palette` et `alpha` en plus
  de Doom ; **identiques à RE et à Kex** (sauf l'unité des vitesses de projectiles). Objets et armes
  sont codés en dur (ni DEHACKED, ni DECORATE). Ramassage par nom de sprite
  (`P_TouchSpecialThing`, `p_inter.cc`).
- **Écarts avec RE** (et ce que fait Kex, d'après Ghidra) : gravité 1 par tic pour tous (Kex : RE,
  −0,75 pour les monstres) ; corps à corps Baron / Hell Knight 11-32 (Kex : RE, 11-88) ; limite
  d'âmes du Pain Elemental seulement avec une option (Kex : toujours) ; recul de l'âme 136 (Kex :
  EX) ; fondus sans condition (Kex : EX) ; bras de la Mother Demon à vitesse 18 (Kex : EX) ;
  poussée limitée pour tous (Kex : RE, joueurs seulement) ; portée « utiliser » 64 (Kex : EX) ;
  missile contre plafond de ciel supprimé (Kex : EX) ; laser par `P_LineAttack` (Kex : EX). Tableau
  complet : [kex/kex-notes.md](kex/kex-notes.md), « Acteurs ».
- Ajouts propres à EX (absents de Kex) : drapeaux de partie (saut, visée libre, réapparition…),
  options de compatibilité, cvar de visée automatique. Objets « nightmare » de Kex : santé × 2,
  missiles × 2, teinte verte par couleur de sommet (Kex : silhouette HSV).
- Palettes des sprites : lumps `PAL<sprite><n>` cherchés au chargement, palette choisie par le
  champ `palette` du type (ou du joueur) ; même règle que Kex.
- `tools/doom64/ex_info_to_zscript.py` lit `info.cc` et écrit un brouillon ZScript : bon squelette
  (tailles, états, sons), mais sans classes d'inventaire ni armes, et ses actions reprennent les
  noms de Doom (qui exécuteraient le code de Doom dans UZDoom) ; à réécrire à la main.

## 3. DOOM64-RE (code N64 rétro-ingénieré)

- C/libultra, `TICRATE 30`. Référence du **comportement d'origine** : specials (`p_spec.c`), macros
  (`p_macros.c`), lumières (`p_lights.c`), objets (`doominfo.c`), joueur (`p_user.c`), armes
  (`p_pspr.c`), rendu (`r_phase1-3.c` : couleurs, brouillard, ciels), HUD (`st_main.c`), intermission
  et mots de passe, finale.
- Contient quelques ajouts `[GEC]` / `[kex]` signalés dans le code. Générateur aléatoire vanilla.
- Licence : GPL v3 ; c'est du code décompilé → sert de référence, on réimplémente.

## 4. DZDoom (GZDoom 1.9.1 [GEC] Master Edition)

- Fork de GZDoom 1.9.1 par la Team GEC (Erick194), versions de décembre 2018, centré sur PSX Doom,
  PSX Final Doom et Doom 64. Ses cartes sont **converties hors ligne en UDMF** (convertisseur
  dédié) et ses macros réécrites en ACS (fonctions ACS 500-506). Il n'a ni type de jeu dédié ni
  chargeur natif : tout passe par des clés GameInfo (dont une cadence 30 Hz globale) et des CVARs.
- Fonctions intéressantes : thinkers de lumière Doom 64, luminosité additive, dégradés de murs,
  miroirs, plaques d'interrupteur, portes split, écrasement Doom 64, brouillard linéaire, ciels
  (nuages, tonnerre, feu, fond, logo titre), transitions Melt64/fondu, flashs additifs, actions
  d'objets (`A_FireLaser`…), textes de clusters, menus avec fondu, automap.
- **Textures** : DZDoom ne lit pas les textures de Doom 64 lui-même (ni `T_START`, ni hachage, ni
  palettes multiples) : il utilise des données converties à l'avance (cartes UDMF qui nomment les
  textures, images PNG). Ajouts côté rendu : miroirs (`GL_MIRRORED_REPEAT`), interrupteurs dessinés
  comme une plaque séparée devant le mur, sol liquide avec la texture suivante. Pas de
  `cyclepalettes`. Son `gl_skynew.cpp` (sans en-tête de licence) reprend le feu de Doom64EX (GPL v2+).
- **Rendu** : pas de shaders séparés pour PSX ou Doom 64 ; le shader principal de GZDoom 1.9.1
  (`main.fp`, `main.vp`) reçoit des réglages `[GEC]` (luminosité additive, flashs additifs,
  brouillard linéaire approché, éclairage et couleurs 15 bits PSX), avec un chemin OpenGL à pipeline
  fixe pour les vieilles cartes (`gl_combiners.cpp`). Pas de filtre 3 points. Détail :
  [kex/kex-shaders.md](kex/kex-shaders.md#comparaison-avec-dzdoom).
- Un éditeur dérivé de GZDoom Builder (« Doom Builder PSX ») sert à éditer ses cartes UDMF.
- **Licence** : mélange hérité de GZDoom 1.9.1 ; voir [legal/provenance.md](legal/provenance.md)
  pour ce qui est réutilisable.

### Distribution jouable « Master Edition [GEC] V2 » (analysée le 30/11/2026)

Version compilée de DZDoom avec ses données (dossier local de l'utilisateur, hors dépôt) :
- `SourcePort/` : `gzdoom.exe` (DZDoom), `gzdoom.pk3` (paquet moteur), lumières, brightmaps,
  bibliothèques (FMOD Ex, FluidSynth, OpenAL), `licenses.zip` (licences de GZDoom 1.9.1).
- `Doom64.Bat` lance `gzdoom.exe -config ../doom64/doom64.ini -file ../doom64/DOOM64.pk3` ; même
  principe pour PSX Doom et Final Doom.
- `Doom64/DOOM64.pk3` : le jeu **converti depuis la cartouche N64** (2018, sans Lost Levels) :
  33 cartes UDMF (espace `zdoom` + clés GEC : couleurs `color_*`, dégradés `use_multicolors` /
  `peg_upper_wall_color` / `peg_lower_wall_color`, `dont_peg_middle`, miroirs `uv_wrap_*`,
  interrupteurs `switchx*` / `checkfloorhgt`, défilements, `sky_hack_console`, `no_rendermidtex`…),
  acteurs DECORATE, macros réécrites dans `ACS/DOOM64.acs` (32 scripts), graphismes, sons, musiques,
  et les définitions MAPINFO, GAMEINFO, GLDEFS (ciels), PAGEDEFS (intro), D64CAST (finale),
  SBARINFO (HUD 320×240), MENUDEF, SNDINFO, REVERBS, LOCKDEFS. `DOOMSND.SF2` : banque d'instruments
  de la musique (147 programmes).
- **Confirme nos choix** : joueur `D64DoomPlayer` à rayon 19, taille 64, yeux à 56 (étape 2.4d) ;
  `PixelRatio = 1.0` (2.4c) ; `dont_peg_middle` = milieu ancré à la hauteur 0 comme notre 2.2 (DZDoom
  : murs à une face seulement, sans le décalage vertical ; nous suivons Kex) ; `TicRate30`,
  `scalefriction = 0.90518` (`0xD200 / 0xE800`).
- **Servira plus tard** (valeurs à revérifier dans RE et Kex) : déplacements du joueur
  (`ForwardMove`, `SideMove`, `MoveBob`, `AttackZOffset 12`, pas de déplacement en l'air), sprites
  d'arme dessinés dans un écran virtuel 320×240 (`Weapon.ResW 320`, `ResH 241`), formule de dégâts
  `FBF_D64FORMULA`, scripts ACS (macros), ciels `skyconsole`, HUD, intro, finale, échos, volumes.
- **Licence** : ces données GEC n'ont pas de licence (idées et valeurs seulement) ; le contenu
  issu de la cartouche (cartes, images, sons, banque SF2) n'entre jamais dans le dépôt.

### Acteurs dans DZDoom (analyse de la phase 3, 02/12/2026)
- **Données** (`DOOM64.pk3`, 24 fichiers DECORATE, environ 164 classes) : les monstres de Doom
  remplacés par `replaces` sur DOOM2.WAD ; numéros 84 et 89 déplacés en 584 et 589 (conflit avec
  Doom II) ; variantes de palette **précuites en sprites séparés** (`SPOS`, `BOS2`, `TRO2`, `SAR2`,
  `PLA1-3`) ; objet générique `ThingSpawn` (n° 500) pour les objets à faire apparaître plus tard ;
  armes dans un écran virtuel 320 × 240 (`Weapon.ResW` / `ResH`) ; correspondance des sons Doom 64
  vers les noms logiques de ZDoom (SNDINFO). Objets « nightmare » non gérés.
- **Valeurs qui s'écartent de Kex** : corps à corps du Baron 11-32 (copié d'EX), gravité 1,
  artefacts 1043 / 1044 aux sprites inversés, artefacts comptés comme objets, décorations à leur
  vraie hauteur (GZDoom gère la hauteur des objets), réaction de l'Arachnotron 5, décalages
  approchés du Mancubus et du Cyberdemon.
- **Code GEC des acteurs** : surtout dans des fichiers sous licence DOOM (`p_mobj.cpp`,
  `p_enemy.cpp`, `p_map.cpp`, `p_user.cpp`, `actor.h`) ou sans en-tête (`a_doomweaps.cpp`
  `A_FireLaser`, `a_painelemental.cpp`, `a_revenant.cpp`, `a_keys.cpp`, `a_artifacts.cpp`) →
  **idées seulement**. Les ajouts dans des fichiers BSD (`thingdef_codeptr.cpp` : formule
  `FBF_D64FORMULA`, `A_FadeTo` avec `FTF_D64FADE`, `A_ActorExplode`, `A_TargetCamera` ;
  `thingdef_properties.cpp` : `Weapon.ResW` / `ResH`) sont réutilisables mais triviaux : UCZDoom
  réécrit tout depuis Kex, RE et EX.
- **Idées retenues** : variantes de palette sous forme de sprites distincts (faites ici au
  chargement, depuis les lumps `PAL` de l'utilisateur), échelle d'arme 320 × 240 (UZDoom a déjà
  `Weapon.WeaponScaleY`), clé qui clignote après un refus (HUD, phase 6).

## 5. Données Kex

**DOOM64.WAD** (IWAD, 1668 lumps) :
- sections `S_START..S_END` (951 sprites), `T_START..T_END` (503 textures, murs **et** sols),
  `DS_START..DS_END` (93 sons WAV), `DM_START..DM_END` (24 MIDI) ;
- 19 palettes `PALxxxxN` pour les variantes de monstres (ex. `PALTROO1` = Nightmare Imp) ;
- images PNG : titre, écrans de fin, crédits, polices `SFONT` et `SYMBOLS`, ciels (CLOUD, FIRE, SPACE,
  MOUNTA/B/C) ;
- `MAPINFO`, `ANIMDEFS`, `SKYDEFS` au **format Kex** : le MAPINFO est de la même famille de syntaxe
  que celui d'UZDoom (`map MAP01 "$map_name_01" { levelnum = 1 … }`), lu tel quel, avec des clés
  propres à Kex à ajouter ; l'ANIMDEFS (`animpic "SMONAA" { frames speed restartdelay … }`) est
  incompatible et demande son propre lecteur ; UZDoom ne lit pas de SKYDEFS ;
- **ni PLAYPAL, ni COLORMAP, ni TEXTURE1/PNAMES** ;
- graphismes en **PNG indexés** : textures 4 bits avec parfois plusieurs palettes de 16 couleurs
  (animations `cyclepalettes`), sprites 8 bits avec décalages `grAb` et index 0 transparent.

**Doom64.kpf** (zip) : `localization/loc_*.txt` (noms de cartes, textes de clusters, messages, en
anglais, français, allemand, italien, espagnol), `sinetable.lmp`, images de l'interface Kex, et le
**code source des shaders Kex** (`progs/`, GPL v2+) : ils ne se chargent pas dans UZDoom, mais leurs
algorithmes (couleur, brouillard, filtre 3 points de la N64, miroirs) se portent dans les shaders
d'UZDoom ; voir [kex/kex-shaders.md](kex/kex-shaders.md).

**DOOMSND.DLS** : banque d'instruments pour les MIDI (installation Steam).

**DOOM64_x64.exe** : voir [kex/kex-notes.md](kex/kex-notes.md).

État de départ (étape 0.1) : UZDoom prend `DOOM64.WAD` pour un IWAD de type Doom, puis s'arrête faute
de PLAYPAL.

## 6. Sources : article de Kaiser et notes de mise à jour de 2022

Kaiser (Samuel Villarreal), auteur de Doom64EX et du remaster Kex, a publié la liste des différences
entre Doom64EX 2.5 et le remaster officiel :
[« Differences between Doom 64 EX 2.5 versus the official remaster »](https://doom64ex.wordpress.com/2020/03/24/differences-between-doom-64-ex-2-5-versus-the-official-remaster/)
(24/03/2020). Le remaster a ensuite reçu une mise à jour (« DOOM 64 | Minor Update », Steam,
24/02/2022), annoncée sur le même blog. Résumé dans nos mots et conséquences pour le projet :

| Point (Kex par rapport à Doom64EX) | Conséquence pour UCZDoom |
|---|---|
| Plusieurs logiques de Doom64EX étaient fausses et ont été corrigées pour que les démos N64 se rejouent : lumières clignotantes et pulsantes, scripts décalés d'un tic (porte bleue de « Breakdown », « Main Engineering »), vitesses de deux types de plateformes (« RaiseToNearest », « RaiseAndChange » : moitié), hasard des plateformes perpétuelles, rendu des nuages | Doom64EX n'est jamais une référence de comportement à lui seul : RE et l'exécutable Kex font foi (phases 2.5, 4 et 5) |
| Pas de tampon de profondeur : ordre de dessin du jeu d'origine, sprites jamais coupés par les sols et les murs, découpés selon les sous-secteurs | étape 5.6 : confirmé dans Kex ; bords des sprites mélangés (`d64_spriteblend`), puis des grilles (`d64_maskblend`, correction avant la phase 6) ; UZDoom garde son tampon de profondeur (sprites contre les murs : choix de l'utilisateur, notes Kex) |
| Pas de vue haut / bas ni de saut | désactivés par défaut en mode Doom 64, activables en option |
| Objets autres que le joueur : gravité 25 % plus faible | conforme aux specs (§ 13), phase 3 |
| Détection de collision d'origine conservée, bugs compris : nécessaire aux démos | **à faire** : étapes D.3 à D.5, dans tout DOOM 64 (choix de l'utilisateur, 28/12/2026) |
| Les projectiles du joueur explosent aussitôt s'il est à ~5 unités d'un mur | phase 3 (armes) |
| Les monstres déclenchent les lignes « death trigger » (drapeau `0x1000`, pièges à fléchettes de « Even Simpler ») | phases 2.5 et 4 |
| Second réglage de luminosité : une couche ajoutée sur tout l'écran | `r_brightness`, voir specs § 12 (étape 2.4) |
| Les démos marchent, la cachée et la carte d'introduction comprises | étapes D.1 à D.7 ; ce que Kex change pendant une démo : notes Kex, « Démos d'origine » |
| Filtre 3 points, shaders, écran large, carte automatique d'origine, sons WAV | faits (phases 5 à 7) |
| Mise à jour 2022 : dégâts du Hell Knight revenus aux valeurs console, téléporteur à grande vitesse, blocages dans « Evil Sacrifice » et « Wretched Vats » | valeurs de RE (phase 3) ; nos fichiers Steam sont déjà à jour |

**Relu en entier le 28/12/2026** pour les démos. Sept points de l'article ont été corrigés pour elles, ou s'y voient. Dans UCZDoom, six sont faits : minutage des macros (4.1), gravité des choses (3.2), missiles du joueur près d'un mur
(3.14a, 3.16b), monstres et lignes « death trigger » (2.5, 3.15), lumières (4.4), vitesses et hasard des plateformes (4.2). Il reste le plus gros : la collision d'origine.

## 7. Mods de la communauté pour Kex : « Doom 64 Reloaded » (analysé le 05/12/2026)

Question de l'utilisateur : les mods faits pour Doom 64 Kex se chargeront-ils dans UCZDoom ?
Un mod Kex ne contient que des données (voir [kex/kex-notes.md](kex/kex-notes.md), « Mods :
chargement ») : c'est le but, atteint au fil des phases. Mod de test choisi par l'utilisateur :
**Doom 64 Reloaded**, 30th Anniversary Edition (AtomicFrog, juin 2026), copie de l'utilisateur hors
du dépôt. Rien n'en est copié ni converti : UCZDoom lit le fichier au lancement, comme Kex. Son
readme interdit de porter ou convertir ses cartes vers un autre moteur ; il faudra demander l'avis de
son auteur avant toute annonce publique.

**Le dossier** : `DOOM64RR.wad` (le mod), `RR_ESPANOL.wad` (un `MAPINFO` aux noms `$map_name_xx`),
`kpf\Doom64\` (textes `localization/` et images `gfx/`) et `kpf\BNet\gfx\`, que ses fichiers `.bat`
copient dans le `Doom64.kpf` et le `BNet.kpf` du jeu (avec 7-Zip, copie `.bak` avant) avant de lancer
`DOOM64_x64.exe -file DOOM64RR.wad -skipmovies` (variantes `-fast -skill 5` et espagnole), un
`#UNINSTALL.bat`, un readme, un historique des versions et le manuel N64 d'origine en PDF.

**`DOOM64RR.wad`** (2 780 lumps) :
- 61 cartes **à plat** (MAP01-MAP60, MAP62), 57 avec un lump `SCRIPTS` ; jusqu'à 16 229 lignes,
  1 448 secteurs et 122 macros par carte (IWAD : 3 671, 334 et 56) ;
- 1 206 textures, 451 sprites (dont 416 en RVBA), 92 sons en WAV stéréo 48 kHz, 56 musiques (55 MIDI,
  1 OGG), 49 images entre `G_START` et `G_END`, `PALPOSS1` (nouveau sergent), `MAPINFO` (clés toutes
  connues), `SKYDEFS` (46 ciels), `ANIMDEFS` (83 animations) ;
- par rapport à l'IWAD : objets 11 (départs deathmatch), 3010 (bot 3), 32000 (inconnu) ; 250 objets
  « nightmare » ; specials de ligne 5, 16, 43, 57, 58, 94, 141, 200, 201 et 33, 34, 112 (sans effet
  dans Kex) ;
- **129 731 lignes absentes du BLOCKMAP** (un constructeur de nœuds spécial les retire pour que les
  monstres passent les escaliers ; IWAD : aucune) et **70 469 sidedefs partagées** (IWAD : aucune).

**Ce que cela demande à UCZDoom** :
| Point | Étape |
|---|---|
| Cartes à plat, `levelnum = 08` | 2.7 (fait) |
| Textes du mod sans toucher au jeu : `-file DOOM64RR.wad "...\kpf\Doom64"` | marche déjà (2.7, vérifié) |
| BLOCKMAP de la carte au lieu de celui reconstruit (collisions comme Kex) | étape à prévoir (phase 3 ou 4) |
| Macros, specials, objets nightmare | phases 3 et 4 |
| `SKYDEFS`, `cyclepalettes` | phase 5 |
| Codes de mise en forme des textes (`/r`, `/l`), images `gfx/`, menus | phase 6 |
| Musique MIDI et OGG, sons stéréo placés dans l'espace | phase 7 |
| `-skill 5` (difficulté cachée « Nightmare! ») et `-fast` | marchent dans UCZDoom (31/12/2026). Dans Kex, `-skill` ne vaut qu'avec `-warp` : le lanceur rapide du mod n'y donne donc que `-fast` |
| Dossier `mods/` | phase 8 |

## 8. Mods UZDoom inspirés de Doom 64 : DOOM 64 CE et Unseen Evil (analysés le 06/12/2026)

**Statut** (règle du projet, rappelée par l'utilisateur le 06/12/2026) : le moteur Kex est **la**
référence. Ces mods ne sont **ni des références ni des sources** : ce sont des tests de
compatibilité, que UCZDoom doit continuer à faire tourner comme UZDoom officiel. Copies de
l'utilisateur, hors dépôt, analysées en lecture seule (fichiers ouverts en mémoire, rien
d'exécuté, rien de copié).

**DOOM 64 CE 4.0.0** (molecicco, 11/09/2026, `D:\UZDOOM64\DOOM64.CE-4.0.0`)
- Conversion totale pour UZDoom 5.0+, en ZScript. Elle s'appuie sur Doom 64 Retribution, et une
  partie de son code est adaptée de DZDoom. Son readme dit qu'elle ne vise pas l'exactitude.
- Fichiers : `DOOM64.CE.ipk3` (7 340 entrées : 790 classes `D64…`, 175 cvars `ce_*`…, cartes UDMF
  converties, shaders, ACS), 7 add-ons (musique, sons, brightmaps, PBR…), un UZDoom 5.0.1 officiel
  et un patcher.
- **Installation** :
  - `doom64-install.bat` applique `patcher/DOOM64.bps` au DOOM64.WAD de Steam, qu'il lit sans le
    modifier (SHA-256 attendu `05ec…5365`). Le résultat est un `DOOM64.IWAD` : MAPINFO, ANIMDEFS,
    `T_START`/`T_END` et MOUNTx de Kex renommés en `XMAPINFO`, `XNIMDEFS`, `TX_START`… ; 12 musiques
    et MAP35/MAP37 retouchées ; une IWADINFO ajoutée, « DOOM 64 (Steam/Unsupported) ».
  - Le patcher assemble aussi les Lost Levels (MAP34-40) en pk3.
  - L'ipk3 a sa propre IWADINFO : `Name = "DOOM 64"`,
    `Required = "DOOM 64 (Steam/Unsupported)"`, `Load` des add-ons.
- **Ce que cela montre (idées seulement)** :
  - 35 Hz avec des durées mises à l'échelle (`D64_TICRATE = 30`, `SCALE_FRAME`) ;
  - clés à deux images (`BKEY A` / `BKEY B` en pleine lumière), alors que Kex utilise `A` puis `A`
    en pleine lumière ;
  - verrous 129-131 en `Any { carte crâne }` ;
  - filtre 3 points tiré de mupen64plus-libretro ;
  - menus « Features » à préréglages (Faithful… Experimental).
- **Licence** : aucune pour son propre code (seuls les fichiers Nashgore sont sous MIT) ; données
  dérivées de Doom 64. Rien n'est repris.

**Doom 64: Unseen Evil 1.0.3** (DrPyspy, 10/2024, `D:\UZDOOM64\D64UnseenEvil-v1.0.3`)
- Mod pour GZDoom 4.12.2+ qui donne l'ambiance de Doom 64 aux cartes de **Doom / Doom II** : armes,
  monstres, textures. Ce n'est pas un portage de Doom 64.
- Un pk3 : 318 classes, presque toutes `D64UE_…`, plus **`Doom64ArmorBonus`** ; il référence aussi
  `Doom64StatusScreen` dans son MAPINFO. Pas de licence trouvée.

**Collisions trouvées avec UCZDoom, et corrections** (étape « Compatibilité avec les mods
UZDoom »)

| Collision | Cause | Correction |
|---|---|---|
| DOOM 64 CE ne démarrait plus | notre entrée iwadinfo s'appelait « DOOM 64 » comme l'IWADINFO de l'ipk3 ; UZDoom garde alors l'entrée du moteur (`d_iwad.cpp`, `CheckIWADInfo`) : l'ipk3 devenait notre Doom 64 Kex (kpf et DLS exigés, `Required` perdu) | entrée renommée « DOOM 64 (Kex) » |
| Unseen Evil ne démarrait plus | sa classe `Doom64ArmorBonus` existait déjà dans `uczdoom.pk3` (étape 3.7a) : erreur fatale « Class name … already exists » | les classes Doom 64 ne sont compilées qu'en mode Doom 64 (`filter/doom64/zscript.zs`) ; ce qui sert à tous les jeux est dans `doom64shared.zs` |

- Aucune autre collision : cvars, commandes, drapeaux `D64PHYSICS` / `D64LATECALL`, fonctions natives.
- À éviter pour la suite : `Doom64StatusScreen` (Unseen Evil). Un script privé compare nos noms
  globaux à ceux de ces mods à chaque étape qui en ajoute.

## 9. Options d'UZDoom absentes de Kex : lumières dynamiques, brightmaps, multijoueur (analysées le 21/12/2026)

Lecture seule du code et des données ; à confirmer par des captures au début de l'étape 8.a.

**Dans les autres sources**

| Point | Kex | RE (N64) | Doom64EX | DZDoom | DOOM 64 CE (indicatif) | Unseen Evil (indicatif) |
|---|---|---|---|---|---|---|
| Lumières dynamiques | rien trouvé | rien trouvé | rien trouvé | en option (`Lights_D64.pk3`) | `gldefs/` | non regardé |
| Brightmaps | rien trouvé | rien trouvé | rien trouvé | en option (`Brightmaps_D64.pk3`) | add-on séparé | non regardé |
| Multijoueur | aucune trace de coopératif ni de deathmatch dans les chaînes de l'exécutable | départs deathmatch en commentaire dans le code | en réseau (`net/`, `d_net.cc`) | non regardé | non regardé | non regardé |

Les fichiers de DZDoom et de CE servent d'idées seulement : rien n'est copié.

**Lumières dynamiques et brightmaps : pourquoi le rendu est faussé**
- Les secteurs Doom 64 ont `lightlevel` 255 (`maploader/doom64.cpp`). Leur couleur et leur luminosité
  passent par `uObjectColor` et `uAddColor`, appliqués au texel dans `getTexel` (`main.fp`), donc avant
  la lumière.
- Lumière dynamique normale (`material_normal.fp`) : `Base × clamp(color + lumière, 0, 1,4)`, avec
  `color` déjà à 1. Elle ajoute au plus 40 %, à un texel déjà assombri par la couleur du secteur.
  Les lumières « additives » sont ajoutées après et ne sont pas touchées.
- Brightmap (`getLightColor`, `main.fp`) : `min(color + Bright, 1)`, avec `color` déjà à 1 : aucun
  effet.
- `lights.pk3` et `brightmaps.pk3` n'ont pas de `filter/doom64`.

**Multijoueur : ce qui manque**
- Cartes de l'IWAD : un seul départ (joueur 1) sur les 40, aucun départ deathmatch (type 11), aucun
  objet avec les options `0x10`, `0x400` ou `0x800`. DOOM64RR a 66 départs deathmatch.
- UZDoom refuse le deathmatch sans départ (`DeathMatchSpawnPlayer`). En coopératif, il choisit un
  départ existant (`PickPlayerStart`) : tous les joueurs au même endroit, où ils peuvent se tuer en
  apparaissant (`P_PlayerStartStomp`).
- Monstres : `D64_LookForPlayers` ne prend que le joueur 1, comme Kex.
- `LoadDoom64Things` ne lit pas les options `0x10`, `0x400` et `0x800`.
- Macros, specials et caméras sans activateur se rabattent sur le joueur 1.
- Le réseau utilise `TICRATE` (`d_net.cpp`), donc 30 Hz en mode Doom 64. Jamais testé à plusieurs.

**Étapes prévues (phase 8, une à la fois)**
- **8.a Rendu** : sur les cartes Doom 64, ajouter lumière dynamique et brightmap à la couleur du
  secteur au lieu de les multiplier par elle (GLSL et GLES). Sans lumière ni brightmap, l'image doit
  rester identique au pixel.
- **8.b Définitions** : `wadsrc_lights/static/filter/doom64/gldefs.txt`, écrit pour le projet.
  Brightmaps sans aucune image du jeu dans le dépôt ; piste : les calculer au chargement depuis la
  palette de chaque image.
- **8.c Coopératif** : départs 2 à 4 près du joueur 1, monstres qui cherchent tous les joueurs,
  options d'objet multijoueur, clés, caméras et macros à plusieurs ; tests avec deux instances
  locales. En solo, le comportement de Kex ne change pas.
- **8.d Deathmatch** : cartes de mods qui ont des départs ; pour les 40 cartes, à décider.
