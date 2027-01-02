# Journal du projet UCZDoom (support natif de DOOM 64)

Le projet s'appelait UZDoom-64 jusqu'au 25/12/2026 (« Renommage », à la fin) : les étapes d'avant gardent ce nom.

Ce journal suit le projet étape par étape. Chaque étape est un petit changement cohérent,
compilé puis testé dans le moteur (lancement automatique, test de l'utilisateur, non-régression)
avant de passer à la suivante.

- Base de code : branche `doom64`, créée à partir de `trunk` (UZDoom 5.1.0 en développement),
  mise à jour avec UZDoom jusqu'au commit `b93aef4` (étape 0.2b).
- Données Doom 64 : DOOM64.WAD, Doom64.kpf et DOOMSND.DLS du remaster Kex (Nightdive, 2020), lus
  à l'exécution depuis l'installation de l'utilisateur. Aucune donnée du jeu n'est ajoutée au dépôt.

---

## Phase 0 — Préparation

### Étape 0.1 — Compilation de référence, sans modifier le code (28/11/2026)

**But** : vérifier qu'UZDoom compile et fonctionne tel quel avant toute modification.

**Ce qui a été fait**
- Configuration et compilation avec Visual Studio 2026 (MSVC x64), CMake et Ninja, comme
  l'intégration continue Windows d'UZDoom :
  `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=cl
  -DCMAKE_CXX_COMPILER=cl -DPK3_QUIET_ZIPDIR=ON`, puis `cmake --build build`.
- Son : OpenAL Soft 1.23.1 (archive officielle, empreinte SHA-256 identique à celle de la CI
  d'UZDoom) → `build\soft_oal.dll`. `soundfont\uzdoom.sf2` et `fm_banks\` copiés dans `build\`
  comme le fait le paquet officiel.

**Résultats**
- Compilation : 1754 étapes en 10,1 min, 0 erreur, 10 avertissements, tous dans des bibliothèques
  tierces (FluidSynth, ZWidget, adlmidi, timidity, libxmp). Ils servent de référence : les étapes
  suivantes ne doivent pas en ajouter.
- Tests automatiques (rendu Vulkan, GeForce GTX 1650) : Doom II MAP01, Doom E1M1, Heretic E1M1 et
  Hexen MAP01 se chargent et se ferment proprement ; le son s'ouvre (OpenAL Soft, EFX actif) et la
  musique passe par FluidSynth sans erreur.
- État de départ avec DOOM64.WAD : le fichier est pris pour un IWAD de type Doom, puis le moteur
  s'arrête sur une erreur fatale juste après le chargement des fichiers : aucune palette PLAYPAL
  n'est présente (l'IWAD Kex n'en contient pas). À corriger à l'étape 1.2.

### Étape 0.1b — Correctif de version (assertion `version.cpp:96`) (28/11/2026)

**Problème signalé** : au lancement par double-clic, assertion `v.major == VER_MAJOR`
(`src/version.cpp`, ligne 96).

**Cause** : le dépôt local n'avait aucun tag git. `cmake/UpdateRevision.cmake`
(`git describe --tags --abbrev=0 --always`) écrivait alors le hash du commit dans
`GIT_DESCRIPTION`, lu comme la version 0.0.0 au lieu de 5.1.0 (`src/version.h`). Seule la fenêtre
de lancement (sans `-iwad`) lit cette version, d'où l'absence du problème dans les tests avec
`-iwad`. Les assertions sont volontairement actives en `RelWithDebInfo` (pas de `/DNDEBUG`).

**Correctif (sans modification du code)** : ajout du dépôt officiel en remote `upstream`
(`https://github.com/UZDoom/UZDoom.git`) et récupération de ses tags. `git describe` renvoie
`5.1.0-pre` ; la version compilée devient `5.1.0-pre.354+c07c8f3`.

**Résultats**
- Recompilation incrémentale : 2,9 min, aucun nouvel avertissement.
- Lancement sans `-iwad` : la fenêtre de lancement s'ouvre sans assertion.
- Non-régression : Doom II, Doom, Heretic et Hexen OK.
- Test de l'utilisateur : validé (« tout semble fonctionner correctement »).

**Note** : la dernière version publiée d'UZDoom est la 5.0.3, issue d'une branche de maintenance
séparée de `trunk`. Le projet reste volontairement sur `trunk` (future 5.1.0).

### Étape 0.2 — Branche de travail (28/11/2026)

- Branche `doom64` créée à partir de `trunk` ; tout le travail Doom 64 s'y fait.
- Création de ce journal. Aucun code du moteur modifié : pas de recompilation nécessaire.

### Étape 0.2b — Mise à jour depuis UZDoom et publication (28/11/2026)

**Contexte** : GitHub indiquait que le fork avait 1 commit de retard sur `UZDoom/UZDoom:trunk` :
`b93aef4` (MajorCooke), « Reuse bone caches across portals », une optimisation des modèles 3D à
squelette vus à travers des portails (4 fichiers : `src/r_data/models.cpp`, `src/playsim/actor.h`,
`src/common/rendering/v_video.h`, `src/rendering/hwrenderer/hw_entrypoint.cpp`, +35/−11). Sans
lien avec Doom 64.

**Ce qui a été fait**
- `git fetch upstream trunk`, puis avance rapide de `trunk` (`git merge --ff-only upstream/trunk`) :
  aucun conflit possible, le commit amont avait notre base `c07c8f346` pour parent.
- `doom64` replacée (rebase) sur le nouveau `trunk` : sans risque, la branche n'était pas encore
  publiée.
- Recompilation et tests (voir résultats), puis publication de `trunk` et `doom64` sur le fork.

**Résultats**
- Recompilation : 6,2 min (`actor.h` est inclus presque partout), 0 erreur, 0 nouvel avertissement.
- Lancement sans `-iwad` : fenêtre de lancement sans assertion.
- Non-régression : Doom II MAP01, Doom E1M1, Heretic E1M1 et Hexen MAP01 OK, aucune erreur dans les
  journaux.
- DOOM64.WAD : comportement inchangé (erreur fatale attendue, pas de PLAYPAL).

**Règle pour les prochaines mises à jour d'UZDoom** : les intégrer entre deux étapes (jamais au milieu
d'une étape) : `trunk` ← `upstream/trunk` en avance rapide, puis **fusion (`merge`) de `trunk` dans
`doom64`** (plus de rebase une fois `doom64` publiée), suivie de la recompilation et de tous les tests.

### Étape 0.3 — Analyse Ghidra de DOOM64_x64.exe (29/11/2026)

**But** : trancher les points propres à Kex que Doom64EX et RE ne règlent pas.

**Ce qui a été fait**
- JDK 25 installé par l'utilisateur (exigé par Ghidra 12.2) ; import et auto-analyse headless de
  l'exécutable, puis export des chaînes, des fonctions et de leur décompilation. Le projet Ghidra et
  les exports restent hors du dépôt (`D:\UZDOOM64\ghidra`) : aucun code de Kex n'entre dans UZDoom-64.
- Problème rencontré : lancé depuis l'application Claude (empaquetée MSIX), Ghidra voyait ses
  écritures dans `%APPDATA%` virtualisées, ce qui faisait échouer son module OSGi avec Java 25.
  Contourné en plaçant ses réglages, son cache et ses fichiers temporaires dans `D:\UZDOOM64\ghidra`.

**Résultats** (détail dans `docs/doom64/kex/kex-notes.md`)
- Le Doom 64 de Kex est le code de Doom64EX porté sur le moteur Kex3.
- Flag de ligne `0x800` : bloque tout déplacement (projectiles, monstres, joueurs), comme dans RE.
- Option d'objet `0x1000` (nightmare) : points de vie × 2 et aspect « nightmare ».
- Les Lost Levels n'ajoutent ni type d'objet (131 types) ni special (99 specials, liste de RE ;
  le special 30 est implémenté comme dans EX).
- Hachage des textures confirmé ; en cas de collision, la première texture gagne.
- Restent à étudier au moment voulu : specials 6/22/30/66/67, luminosité et brouillard, boucles MIDI,
  `p_fixlineskips`, détail des parseurs SKYDEFS/MAPINFO/ANIMDEFS.

### Étape 0.4 — Documentation de référence (29/11/2026)

**But** : rassembler dans le dépôt tout ce que l'analyse a établi, avec le niveau de fiabilité de
chaque information.

**Ce qui a été fait** (documentation seulement, aucun code du moteur modifié)
- `README.md` : sommaire, règles du projet, légende de fiabilité ([données], [Ghidra], [RE], [EX]).
- `specs.md` : spécifications de Doom 64 (conteneur des cartes, THINGS, LINEDEFS et flags, mot
  special, textures, secteurs et lumières, géométrie, macros, activation, 99 specials de ligne,
  specials de secteur, rendu, objets et physique, déroulement, audio, pièges pour UZDoom), mises à
  jour avec les résultats de Ghidra (`0x800`, nightmare, special 30).
- `analyses.md` : UZDoom (ce qui existe, ce qui manque, points d'attention), Doom64EX, DOOM64-RE,
  DZDoom et contenu des données Kex.
- `legal/provenance.md` : licences vérifiées de chaque source, règles de réutilisation et tableau
  des reprises (vide pour l'instant).

### Étape 0.5 — Outils (29/11/2026)

**But** : préparer les outils dont les phases suivantes ont besoin (aucun code du moteur modifié).

**Ce qui a été fait** (`tools/doom64/`, Python, bibliothèque standard uniquement)
- `d64wad.py` : lecture des WAD et des cartes Doom 64 (WAD imbriqués, THINGS, LINEDEFS, SIDEDEFS,
  SECTORS, LIGHTS, MACROS) et hachage des textures.
- `inventory.py` : inventaire de ce qu'utilisent les 40 cartes (liste de contrôle des phases 2 à 4).
- `gen_palette.py` : PLAYPAL et COLORMAP neutres générés par le projet (nécessaires à l'étape 1.2).
- `ex_info_to_zscript.py` : brouillon ZScript des 131 types d'objets à partir des tables de Doom64EX
  (base de la phase 3).

**Résultats**
- Inventaire : chiffres identiques à l'analyse manuelle (105 types d'objets, 37 specials directs,
  56 macros, mêmes flags) ; 473 textures utilisées, aucun hachage inconnu. Les specials des macros
  (sans les terminateurs) font tous partie des 99 specials de Kex.
- Palette : 14 × 768 et 34 × 256 octets, 256 couleurs uniques, colormap correcte, sortie stable.
- Conversion : 797 états, 131 classes, 107 DoomEdNums, ZScript structurellement correct ;
  19 fonctions d'action propres à Doom 64 à créer en phase 3 (Mother Demon, déclencheurs à la mort,
  fondus, caméra, etc.).

### Étape 0.6 — Shaders du moteur Kex (29/11/2026)

**But** : analyser les shaders de `Doom64.kpf` (dossier `progs`), d'abord jugés inutiles à tort, à la
suite d'une question de l'utilisateur. L'utilisateur a aussi extrait `DOOM64.WAD` et `Doom64.kpf`
dans deux dossiers (hors dépôt) pour faciliter leur consultation ; les outils et le moteur continuent
de lire les fichiers d'origine.

**Ce qui a été fait** (documentation seulement, aucun code du moteur modifié)
- Lecture des 38 fichiers (36 sources, 2 binaires compilés) et de leurs licences ; vérification dans
  Ghidra de l'option de filtrage de Kex.
- Nouveau document `kex/kex-shaders.md` ; mises à jour de `specs.md` (§ 12), `analyses.md`,
  `kex/kex-notes.md`, `legal/provenance.md` et du sommaire.

**Résultats**
- Les sources des shaders sont sous **GPL v2 ou ultérieure** (Samuel Villarreal, parfois avec Night
  Dive Studios) : leurs algorithmes peuvent être portés dans UZDoom-64, avec attribution.
- Ils ne se chargent pas tels quels dans UZDoom (dialecte à macros, données propres à Kex, binaires
  compilés pour Kex) : on porte les formules dans les shaders d'UZDoom (OpenGL/Vulkan et GLES).
- Formules relevées : couleur (`texel + luminosité/255`, × couleur du sommet, + flash additif),
  brouillard `smoothstep` sur la profondeur plane, répétition en miroir, **filtre 3 points de la
  N64**. Kex active ce filtre par défaut (`r_filtering` = 1).
- DZDoom n'a pas de shaders séparés : il modifie le shader principal de GZDoom 1.9.1 et n'a pas de
  filtre 3 points.
- Changements du plan : brouillard de Kex par défaut (courbe N64 de RE en option), filtre 3 points
  ajouté ; restent à trancher la saturation de la couleur (étape 2.4), le calcul des distances du
  brouillard (phase 5) et le filtrage par défaut en mode Doom 64 (phase 5).

---

## Phase 1 — Démarrage sur l'IWAD Kex

### Étape 1.1 — Reconnaissance de l'IWAD (29/11/2026)

**But** : que le moteur reconnaisse `DOOM64.WAD` comme « DOOM 64 » au lieu de le prendre pour Doom II.

**Ce qui a changé**
- `wadsrc_extra/static/iwadinfo.txt` : entrée « DOOM 64 » (`Game = "Doom"`, `Autoname = "doom64.kex"`,
  `Config = "Doom64"`, `Compatibility = "Doom64"`), reconnue grâce à `MAP01`, `MAP33`, `SKYDEFS`,
  `PALPLAY0` et `MUSAMB01`. Elle est placée avant les entrées de Doom II, qui ne demandent que
  `MAP01`. `doom64.wad` ajouté aux noms recherchés, « DOOM 64 » à l'ordre du sélecteur.
- `src/gamedata/gi.h`, `src/d_iwad.cpp` : nouveau type `GI_DOOM64` (`0x800`), activé par
  `Compatibility = "Doom64"`.
- `src/d_steam.cpp` : dossier Steam « Doom 64 » (application 1148590), avancé depuis l'étape 1.5 pour
  que le jeu apparaisse dans le sélecteur sans réglage.

**Résultats**
- Compilation : 253 étapes en 8 min, 0 erreur, 0 avertissement.
- `DOOM64.WAD` : n'est plus pris pour Doom II (`id24res.wad`, propre à Doom II, n'est plus chargé) ;
  le démarrage s'arrête sur l'erreur attendue `GetNumForName: PLAYPAL not found!` (corrigée à
  l'étape 1.2). Message lu avec l'option `-errorlog`, qui écrit les erreurs fatales dans un fichier
  au lieu de la fenêtre.
- Lancement sans `-iwad` : « DOOM 64 (DOOM64) » apparaît dans le sélecteur (trouvé dans le dossier
  Steam), sans fenêtre d'assertion.
- Non-régression : Doom II MAP01, Doom E1M1, Heretic E1M1 et Hexen MAP01 se chargent, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.2 — Jusqu'au menu principal (29/11/2026)

**But** : démarrer `DOOM64.WAD` jusqu'au menu principal, sans erreur.

**Révision avant de commencer** (à la suite des questions de l'utilisateur) :
- Doom 64 n'a jamais eu de COLORMAP, et **UZDoom n'en exige pas** : il la calcule à partir de la
  palette quand elle manque. L'analyse initiale la donnait à tort obligatoire ; corrigé.
- Le moteur exige en revanche une palette `PLAYPAL` pour son fonctionnement interne (couleurs des
  joueurs et des textes, correspondance des couleurs, rendu logiciel), alors que chaque image de
  Doom 64 a sa propre palette. Plutôt qu'un fichier, le moteur la construit lui-même.
- `MAPINFO` et `ANIMDEFS` de `DOOM64.WAD` ne sont **ni retirés ni masqués** : ils sont lus nativement.
  Le MAPINFO Kex est de la même famille de syntaxe que celui d'UZDoom ; l'ANIMDEFS Kex est différent
  et aura son propre lecteur (étape 1.3b). DZDoom, lui, utilisait des données converties à l'avance.

**Ce qui a changé**
- `src/r_data/v_palette.cpp` : en mode Doom 64, si aucun `PLAYPAL` n'est présent, `InitPalette`
  construit une palette neutre (noir, cube 6×6×6, 40 gris ; mêmes valeurs que
  `tools/doom64/gen_palette.py`, vérifié). Un `PLAYPAL` fourni par un mod reste prioritaire ; les
  autres jeux ne changent pas.
- `wadsrc/static/mapinfo/doom64.txt` (nouveau) : réglages du moteur pour Doom 64. Base provisoire :
  ceux de Doom (`doomcommon.txt`), avec l'image `TITLE`, l'écran `IDCRED1`, pas de musique de titre
  et un épisode unique « DOOM 64 ». Référencé par `Mapinfo` dans l'entrée iwadinfo.
- `src/gamedata/textures/animations.cpp` : un ANIMDEFS dont le premier mot est `animpic` est reconnu
  comme format Kex et mis de côté avec un message, au lieu de provoquer une erreur fatale.

**Résultats**
- Compilation : 28 étapes en 3 min, 0 erreur, 0 avertissement.
- `DOOM64.WAD` : le démarrage complet passe (vérifié avec `-errorlog`, qui s'arrête volontairement à
  la fin du démarrage) et le **menu principal s'affiche**, avec le logo DOOM 64 (image `TITLE`) en
  fond et des entrées en texte (les images de menu de Doom, `M_NGAME`…, n'existent pas dans Doom 64 :
  menus Doom 64 en phase 6).
- Messages attendus dans la console : clés du MAPINFO Kex encore inconnues d'UZDoom (`classtype`,
  `exitdelay`, `pic_x`, `pic_y`, `scrolltextend`… ; étape 1.5), ANIMDEFS Kex mis de côté (1.3b),
  images de menu de Doom absentes. Lancer une partie affiche « Can't find map MAP01 » dans la console,
  sans plantage : les cartes (WAD imbriqués) sont l'objet de l'étape 1.4.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion.
- Non-régression : Doom II MAP01, Doom E1M1, Heretic E1M1 et Hexen MAP01 se chargent, sans erreur.
- Documentation corrigée (COLORMAP facultative, formats Kex) : `analyses.md`, `tools/doom64/`,
  `legal/provenance.md`.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.3 — Textures dans l'ordre de Kex (29/11/2026)

**But** : charger les 503 textures de Doom 64 et les ranger exactement comme Kex.

**Analyse préalable** (à la demande de l'utilisateur) : chargement des textures dans Kex (Ghidra),
Doom64EX et DZDoom ; détail dans `specs.md` § 5, `kex/kex-notes.md` § 8 et `analyses.md`.
- Kex : une seule liste murs + sols, dans l'ordre du WAD ; le **rang** sert au hachage des cartes,
  aux interrupteurs (premier « SWX » = n° 332), au sol liquide (+1) et aux animations ; les mods
  ajoutent leurs textures (`T_START` ou `TT_START`) en fin de liste en retirant celles de même nom.
- Doom64EX trie la liste par ordre alphabétique ; DZDoom ne lit pas les textures Doom 64 lui-même
  (données converties à l'avance).

**Ce qui a changé**
- `src/common/filesystem/include/resourcefile.h`, `src/common/filesystem/source/file_wad.cpp` :
  nouvelle liste générique `LumpFilterInfo::textureMarkers` de marqueurs de textures en plus de
  `TX_START` ; `src/d_main.cpp` y met `T` en mode Doom 64. `T_START`/`T_END` (et `TT_START`/`TT_END`,
  déjà reconnus par la règle des marqueurs doublés) délimitent alors des textures utilisables en mur
  et en sol.
- `src/gamedata/textures/d64_textures.cpp/.h` (nouveaux) : table des textures Doom 64 dans l'ordre de
  Kex (IWAD dans l'ordre du WAD ; une texture de mod retire celles de même nom et s'ajoute à la fin),
  construite au démarrage après les textures ; commande console `d64_textures` (`list` pour tout
  afficher).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation (reconfiguration CMake pour le nouveau
  fichier).
- `DOOM64.WAD` : « DOOM 64 textures: 503, first switch at 332 » ; 0 texture manquante ; n° 0 `?`,
  n° 1 `BLANK`, premier interrupteur `SWXCA` au **n° 332, valeur de Kex**. Les 503 entrées (ordre,
  noms, tailles) sont identiques au WAD (comparaison automatique). Écran titre et menu inchangés.
- Mod de test (PWAD généré pour le test, hors dépôt, avec `TT_START`, un `C1` de remplacement et une
  texture nouvelle) : 504 textures, `C1` retiré du n° 2 et placé en fin avec la nouvelle texture,
  premier interrupteur décalé au n° 331 : même comportement que Kex.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom II MAP01,
  Doom E1M1, Heretic E1M1 et Hexen MAP01 se chargent, sans erreur.
- Constat pour plus tard : la règle des marqueurs doublés d'UZDoom prend aussi `DS_START`/`DS_END`
  (sons de Doom 64) pour des marqueurs de sprites (`S_START`) ; à corriger avec les sons (les WAV
  doivent être trouvés par SNDINFO). *Corrigé à l'étape 2.5f : ce constat était faux.
  `IsMarker` ne confond pas `DS_START` avec `S_START`, et SNDINFO trouve bien les lumps `SFX_…`.*
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.3b — ANIMDEFS au format Kex (29/11/2026)

**But** : lire l'ANIMDEFS de `DOOM64.WAD` (mis de côté à l'étape 1.2) et animer les textures comme
Kex.

**Ce qui a changé**
- `src/gamedata/textures/animations.cpp/.h` : `ParseKexAnimDefs` lit les blocs `animpic` (mots
  inconnus ignorés, comme Kex) et crée des animations UZDoom à images discrètes à partir de la table
  des textures Doom 64 : images = textures qui suivent le nom dans la table, durées converties des
  tics de 30 Hz en millisecondes (chaque image speed + 1 tics, la dernière
  1 + max(restartdelay, speed), `rewind` = aller-retour avec la même pause sur la première image).
  Minutage d'après `P_CyclePicAnims` de Doom64EX, confirmé dans Kex.
- `cyclepalettes` (changement de palette, 8 animations) n'est pas encore géré : phase 5.
- Commande console `d64_animations` : liste des animations lues, de leur état et de l'étape en cours.
- `src/gamedata/textures/d64_textures.cpp/.h` : recherche d'une texture par nom (`FindName`).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `DOOM64.WAD` : plus de message « skipped » ; 15 animations lues, 7 animées (SMONAA, SMONBA, SMONCA,
  CFACEA, SMONDA, SMONEA, HTELA), 8 en attente (`cyclepalettes`). Les images de chaque animation
  sont bien les textures consécutives du WAD (ex. SMONAA → SMONAB → SMONAC → SMONAD).
- Les animations avancent dans le temps (étape relevée à trois instants : SMONBA, rapide, change
  souvent ; CFACEA reste plusieurs secondes sur la même image, à cause de sa pause de 90 tics).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom II MAP01,
  Doom E1M1, Heretic E1M1 et Hexen MAP01 se chargent, sans erreur.
- Une fois, juste après la compilation, le moteur ne s'est pas fermé dans les 60 s après `quit` (son
  journal était complet) ; non reproduit sur 6 lancements identiques. À surveiller.
- Différence connue : les animations d'UZDoom suivent le temps réel (elles continuent dans les menus
  et en pause, sans remise à zéro au début du niveau), celles de Kex les tics de jeu ; à revoir avec
  le rendu (phase 5).
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.4 — Cartes imbriquées (29/11/2026)

**But** : que le moteur trouve et ouvre les cartes de `DOOM64.WAD` : chaque lump `MAP01`…`MAP40` est
lui-même un WAD (`MAP01`, `THINGS` … `BLOCKMAP`, puis `LEAFS`, `LIGHTS`, `MACROS`).

**Non-régression élargie** (demande de l'utilisateur) : à chaque modification du code du moteur, cinq
jeux sont testés : Doom, Doom II, Heretic, Hexen et **Strife**, dans ses deux versions (Quest for the
Sigil `strife1.wad` et Veteran Edition `SVE.wad`, carte MAP02). Avant la 1.4, Strife a été vérifié sur
la version 1.3b du fork (sélecteur et MAP02 sans erreur).

**Ce qui a changé**
- `src/p_openmap.cpp` : un lump de carte qui contient un WAD entier (en-tête `IWAD`/`PWAD`) est ouvert
  comme un fichier `maps/<nom>.wad`. En mode Doom 64, `LEAFS`, `LIGHTS` et `MACROS` sont reconnus
  après `BLOCKMAP` et la carte est marquée « format DOOM 64 ».
- `src/doomdata.h`, `src/p_setup.h` : emplacements `ML_LEAFS`, `ML_LIGHTS`, `ML_MACROS` et indicateur
  `isDoom64` des données de carte.
- `src/p_setup.cpp` : tant que le chargeur Doom 64 n'existe pas (phase 2), une carte Doom 64 est
  refusée proprement (« Map 'MAP01' uses the DOOM 64 map format, which cannot be loaded yet. ») au
  lieu d'être lue avec le format de Doom.
- Commande console `d64_maps` : ouvre MAP01-MAP99 sans les charger et affiche leur contenu.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `d64_maps` : « 40 maps found, 40 opened in the DOOM 64 format » ; nombres d'objets, de lignes, de
  côtés, de sommets, de secteurs, de lumières, tailles des macros et des LEAFS identiques au WAD pour
  les 40 cartes (comparaison automatique).
- `map MAP01` : plus de « Can't find map MAP01 » ; message de refus attendu, retour à la console sans
  plantage. Messages notés pour plus tard : « Unknown texture: F_SKY1 » (ciel de Doom réglé par la
  base provisoire, ciels Doom 64 en phase 5) et nom « map_name_01 » (textes de `Doom64.kpf`, 1.5).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion (DOOM 64 et les deux Strife listés).
  Non-régression : Doom E1M1, Doom II MAP01, Heretic E1M1, Hexen MAP01, Strife MAP02 et Strife
  Veteran Edition MAP02 se chargent, sans erreur.
- Constat (code d'origine d'UZDoom, sans lien avec Doom 64) : dans `GetMapIndex`, l'entrée `LIGHTMAP`
  de la table renvoie l'index 12 (`ML_CONVERSATION`) au lieu de `ML_LIGHTMAP` (13) pour les cartes au
  format binaire. Non corrigé ici ; à signaler éventuellement à l'équipe d'UZDoom.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.5a — Doom64.kpf et ses textes (29/11/2026)

**Découpage de la 1.5** : 1.5a `Doom64.kpf` et textes ; 1.5b mots MAPINFO propres à Kex ; 1.5c
épisodes et difficultés.

**Ce qui a changé**
- `wadsrc_extra/static/iwadinfo.txt` : `Load = "Doom64.kpf"` (fichier à côté de `DOOM64.WAD`). Ses
  dossiers (`fonts/`, `gfx/`, `progs/`…) ne sont accessibles que par leur chemin complet : aucun
  conflit avec UZDoom.
- `src/gamedata/d64_strings.cpp/.h` (nouveaux) : lit `localization/loc_<langue>.txt` et ajoute les
  entrées à la table de textes d'UZDoom (anglais par défaut, français, allemand, italien, espagnol) ;
  commande console `d64_text <clé>`.
- `src/common/engine/stringtable.cpp/.h` : point d'accroche `ExtraStrings`, appelé avant les lumps
  `LANGUAGE` (les mods restent prioritaires) ; `src/d_main.cpp` l'utilise en mode Doom 64.
- Les clés de Kex n'ont aucun nom en commun avec les 2765 clés d'UZDoom.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `Doom64.kpf` chargé (145 lumps) ; la carte s'affiche « MAP01 - Staging Area » au lieu de
  « map_name_01 » (Kex ne traduit pas les noms de cartes).
- Langues : avec la langue du système (français), `in_kills` = « Victimes » et `cluster_text_1` en
  français (accents et retours à la ligne corrects) ; « Bajas » en espagnol, « Uccisioni » en
  italien, « Kills » en anglais et en allemand, comme dans les fichiers. Les textes d'UZDoom restent
  traduits.
- Sans `Doom64.kpf`, UZDoom affiche « Can't find … » et continue avec les clés à la place des textes.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition se chargent, sans erreur.
- Script de compilation de test corrigé (il annonçait la réussite même en cas d'erreur).
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.5b — Mots MAPINFO propres à Kex (29/11/2026)

**But** : qu'UZDoom comprenne tout le MAPINFO de `DOOM64.WAD` et garde les valeurs pour les phases
suivantes.

**Ce qui a changé**
- Sens de chaque mot vérifié dans Doom64EX et dans l'exécutable Kex (lecteur MAPINFO `1401565c0` ;
  détail dans `specs.md` § 14). Différences : Kex met `exitdelay` à 0 par défaut (EX : 15 ; sans effet
  ici, le MAPINFO Kex le fixe sur chaque carte) et `compat_collision` à 1.
- `src/gamedata/g_mapinfo.h/.cpp` : structures `FDoom64LevelSettings` (`classtype`, `exitdelay`,
  `forcegodmode`, `clearcheats`, `continuemusiconexit`, `compat_collision`) et
  `FDoom64ClusterSettings` (`pic_x`, `pic_y`, `scrolltextend`, `nointermission`), lues aussi dans un
  MAPINFO au format UZDoom ; commande console `d64_mapinfo [carte]`.
- Les effets (attente avant la sortie, invulnérabilité, écrans de texte…) seront branchés aux phases 4
  et 6.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `DOOM64.WAD` : plus aucun message « Unknown property » ; les 40 cartes et les 7 clusters du MAPINFO
  sont identiques au lump (comparaison automatique).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur ni « Unknown property ».
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.5c — Épisodes et difficultés (29/11/2026)

**But** : proposer les deux campagnes et les quatre difficultés de Doom 64.

**Ce qui a changé**
- Difficultés vérifiées dans l'exécutable Kex (menu et création des objets), Doom64EX et DOOM64-RE
  (détail dans `specs.md` § 14). La « nightmare » cachée de Kex n'est pas reprise au menu.
- `wadsrc/static/mapinfo/doom64.txt` : épisodes « DOOM 64 » (MAP01) et « The Lost Levels » (MAP34) ;
  difficultés Be Gentle! (dégâts ÷ 2, munitions × 2), Bring It On! (par défaut), I Own Doom!,
  Watch Me Die!. Noms tirés des textes de `Doom64.kpf`.
- `src/gamedata/g_mapinfo.cpp` : `d64_mapinfo` liste aussi les épisodes et les difficultés.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `d64_mapinfo` : 2 épisodes et 4 difficultés aux valeurs attendues ; capture du menu « Nouvelle
  partie » : « DOOM 64 » et « The Lost Levels ». Le menu des difficultés n'a pas été capturé
  automatiquement (touche non prise en compte par la fenêtre sans le focus) : vérifié par
  l'utilisateur.
- Lancement de MAP34 depuis la console : « MAP34 - Plant Ops », puis le refus attendu des cartes
  Doom 64, et retour à la console.
- Comportements constatés, sans changement de code : avec `+map` sur la ligne de commande, le refus
  apparaît en fenêtre d'erreur fatale (UZDoom traite ainsi toute erreur de carte au lancement ;
  depuis l'étape 1.4, disparaîtra quand les cartes se chargeront) ; la commande `openmenu SkillMenu`
  fait planter UZDoom, y compris avec Doom II (code d'origine : ce menu doit être appelé depuis celui
  des épisodes).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« tout fonctionne correctement », avec captures : les deux campagnes, les quatre difficultés, puis le message de MAP01 et de MAP34 sans plantage).

### Étape 1.6a — Horloge à 30 Hz (29/11/2026)

**But** : faire tourner Doom 64 à 30 tics par seconde (Doom : 35), comme sur N64.

**Analyse préalable** : Doom64EX et DOOM64-RE sont compilés avec `TICRATE 30` ; DZDoom remplace la
constante par une valeur choisie au lancement (clé `ticrate30`). UZDoom a déjà une horloge réglable
(`GameTicRate`), mais son code C++ (47 fichiers) et ses scripts (45 lignes) utilisent encore la
constante 35. **Découpage** : 1.6a horloge du moteur ; 1.6b code C++ ; 1.6c scripts du moteur.

**Ce qui a changé**
- `src/common/utility/i_time.cpp/.h` : `I_SetGameTicRate`, qui change la cadence en gardant le
  numéro de tic courant (réseau et menus gardent des numéros de tics).
- `src/d_main.cpp` : 30 en mode Doom 64, 35 sinon, réglé à l'identification de l'IWAD ; commande
  console `d64_ticrate` (cadence et mesure réelle).
- `src/doomdef.h` : constante `DOOM64_TICRATE` (30), utilisée aussi par les animations Kex.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- Mesure réelle : Doom 64 **30,00** tics par seconde (sur 15 s d'écran titre, puis après le message
  d'une carte), Doom II **35,00**. Après une erreur, UZDoom remet son compteur de jeu à zéro
  (`D_ErrorCleanup`) : `d64_ticrate` le signale et reprend la mesure à l'appel suivant.
- Le changement de cadence en cours de session ne sert qu'à la commande de débogage
  `debug_restart` ; il n'est pas testé automatiquement.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Jusqu'à la 1.6b, certaines durées exprimées en secondes restent comptées à 35 tics (par exemple les
  pages de l'écran titre durent un peu plus longtemps en Doom 64).
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.6b — Durées du code C++ à la cadence du jeu (29/11/2026)

**But** : que les durées exprimées en secondes suivent la cadence du jeu (30 pour Doom 64).

**Ce qui a changé**
- `src/doomdef.h` : `TICRATE` n'est plus la constante 35 mais la cadence du jeu (`GameTicRate`) ;
  `DOOM_TICRATE` (35) et `DOOM64_TICRATE` (30) restent des constantes. Les quelque 145 usages
  (messages, pages, réapparitions, chronomètres, sons, ACS…) la suivent sans être modifiés.
- Règle : seules les **conversions secondes → tics** suivent la cadence. Les valeurs **déjà en tics**
  ne sont pas converties : la gravité (`g_level.cpp`) et le hasard de la durée d'explosion des
  missiles (`p_mobj.cpp`), qui étaient multipliés par `35 / TICRATE` (sans effet à 35, faux à 30).
- Cas à part : défilement de l'automap (vitesse en temps réel, `am_map.cpp`), relâchement des touches
  simulées (`c_bind.cpp`), animations de particules (`animations.cpp`), limite de vitesse des sons
  (`s_doomsound.cpp`).
- Ajustements de DZDoom/Kex propres à Doom 64 (interrupteurs qui reviennent après 15 tics, flash des
  objets ramassés) : avec les specials (phase 4) et les effets (phase 5).

**Résultats**
- Compilation complète : 250 étapes, 0 erreur, 0 avertissement de compilation.
- Doom 64 : 30,00 tics par seconde mesurés, menu et animations inchangés.
- Doom II : 35 tics par seconde ; sauvegarde puis chargement d'une partie sans erreur.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Les durées de jeu de Doom 64 (portes, monstres…) se vérifieront quand les cartes se chargeront
  (phase 2 et suivantes).
- Test de l'utilisateur : validé (« Test OK »).

### Étape 1.6c — Durées des scripts du moteur (29/11/2026)

**But** : que les durées des scripts ZScript du moteur suivent aussi la cadence du jeu.

**Ce qui a changé** (`GameTicRate` au lieu de la constante `TICRATE`, qui reste à 35 pour les mods)
- Conversion tics → secondes (`Thinker.Tics2Seconds` : intermission, HUD), protection à la
  réapparition, santé au-dessus du maximum, noyade, zones dangereuses, affichage de l'inventaire,
  clignotement des bonus, caméras mobiles et ponts (`doombase.zs`, `player.zs`,
  `player_inventory.zs`, `powerups.zs`, `camera.zs`, `movingcamera.zs`, `bridge.zs`).
- Non convertis : les mouvements et le balancement de l'arme, comptés par tic (facteur
  `35 / TICRATE` sans effet), l'écart de 35 pixels de la barre de Strife, les classes propres à
  Heretic, Hexen et Strife (toujours à 35), les métamorphoses et la constante `TICRATE`.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation ; scripts compilés sans erreur au démarrage.
- Doom II : l'intermission affiche 0:20 après 700 tics, conversion correcte à 35.
- Doom 64 : 30 tics par seconde, aucune erreur de script.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

---

## Mise à jour depuis UZDoom après la phase 1 (29/11/2026)

- `trunk` avancé en rapide sur `UZDoom/UZDoom:trunk` (`0733de901`), puis **fusionné** (sans rebase)
  dans `doom64`. Un seul commit amont : `0733de901` (Ricardo Luís Vaz Silva), « fix array size
  overflow in DECORATE user variables » (6 lignes, `src/scripting/decorate/thingdef_parse.cpp`),
  sans conflit.
- Compilation : 0 erreur, 0 avertissement de compilation.
- Tests : Doom 64 (40 cartes ouvertes, 503 textures avec le premier interrupteur en 332, 15
  animations, 30 tics, aucun « Unknown property »), sélecteur sans fenêtre d'assertion, Doom,
  Doom II, Heretic, Hexen, Strife et Strife Veteran Edition sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

---

## Phase 2 — Cartes

### Analyse du chargement des cartes (29/11/2026)

Lecture seule : aucun code du moteur modifié.
- **Kex** (`P_SetupLevel`, `140178df0`) et **RE** chargent le même format ; **Doom64EX** aussi. Ils
  emploient les nœuds de la carte ; le projet les reconstruira (aucun secteur ouvert sur les 40 cartes).
- **DZDoom** n'a pas de chargeur binaire (cartes converties en UDMF) : rien à reprendre ici.
- **UZDoom** : les bits de ligne Doom 64 au-delà de `0x100` entrent en conflit avec les bits internes
  (`0x200` = special répétable, `0x400` = translucidité…) : ils seront traduits un par un.
- Vérification des 40 cartes : voir [specs.md](specs.md), § 7 et § 12.
- Correction des notes Kex : `1401741a0` charge une sauvegarde, pas une carte.

### Étape 2.1 — Géométrie des cartes (29/11/2026)

**But** : charger les cartes Doom 64 (sommets, secteurs, lignes, côtés, départ du joueur) pour se
déplacer dans MAP01.

**Ce qui a changé**
- Nouveau chargeur `src/maploader/doom64.cpp` (appelé par `MapLoader::LoadLevel` quand la carte est au
  format Doom 64 ; nouveau type `MAPTYPE_DOOM64`) : sommets en virgule fixe 16.16, secteurs (hauteurs,
  textures de sol et de plafond par hachage), lignes (drapeaux communs avec Doom seulement), côtés
  (décalages, textures), départs des joueurs (types 1 à 4). Nœuds et blockmap reconstruits par
  UZDoom. Le refus de `P_SetupLevel` est retiré.
- Table des textures : hachage des noms et recherche « premier trouvé, sinon `?` » comme Kex
  (`FDoom64Textures::NameHash` / `FindHash`).
- Milieu d'une ligne double face retiré sans DRAWMASKED (sinon `?` partout).
- Provisoire : pleine lumière (les secteurs Doom 64 n'ont pas de niveau de lumière ; couleurs en
  2.4) ; `F_SKYA`…`F_SKYK` → ciel, avec `skyflatname = "F_SKYA"` (SKYDEFS en phase 5) ; pas d'objets
  ni de specials (2.3, 2.5).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : chargée, murs, sols et plafonds texturés, automap correcte ; ciel en damier (pas encore de
  texture de ciel) ; messages « Unknown texture brdr_b » : bordure de la barre d'état de Doom, absente
  de Doom 64 (interface en phase 6).
- Les 40 cartes se chargent l'une après l'autre sans erreur ; sommets, secteurs, lignes et côtés
  identiques aux lumps (`d64_maps`) ; un départ de joueur par carte. « Sector N has no lines » sur
  MAP05 (2) et MAP21 (3) : secteurs réellement inutilisés dans les données.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion (DOOM 64 et les deux Strife listés).
  Non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 2.2 — Murs fidèles (30/11/2026)

**But** : dessiner les murs comme Kex (sections non dessinées, milieux masqués, alignements).

**Vérification dans Kex** (fonction de préparation des murs `1401854a0`) : l'image `?` est bien
dessinée ; `BLANK` n'est jamais dessinée en haut, en bas ni au milieu d'une ligne double face ; le
milieu avec DONTPEGTOP sans DONTPEGBOTTOM est ancré à la hauteur 0 (comme RE) ; les milieux masqués
se répètent sur toute l'ouverture. Détail : [specs.md](specs.md), § 12.

**Ce qui a changé**
- Chargeur : drapeau `0x800` → `ML_BLOCKEVERYTHING` ; DRAWMASKED → `ML_WRAP_MIDTEX` (milieu répété) ;
  `BLANK` en haut ou en bas → pas de texture ; `BLANK` au milieu d'une ligne double face → pas de
  texture (à une face : gardée, dessinée noire comme dans Kex).
- Deux nouveaux drapeaux de ligne (`doomdata.h`) utilisés par le rendu matériel (`hw_walls.cpp`) :
  `ML2_MIDTEX_WORLDALIGN` (milieu ancré à la hauteur 0, pour une et deux faces) et
  `ML2_NOMISSINGTEXFILL` (une section sans texture reste ouverte, sans le remplissage qu'UZDoom
  applique aux textures manquantes des cartes Doom). Les autres jeux ne les utilisent pas.

**Écarts restants** (connus) : 21 hauts de mur avec une texture à transparence, que Kex dessine
transparents (ligne DRAWMASKED ou milieu `BLANK`), restent opaques ; derrière une section `BLANK`,
Kex montre son ciel de fond : avec les ciels provisoires d'UZDoom, on peut voir du noir à la place
(ciels Doom 64 en phase 5) ; plaques d'interrupteur en 2.6 ; rendu logiciel d'UZDoom non adapté.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : grilles des fenêtres répétées sur toute la hauteur ; aucune erreur. Les 40 cartes se
  chargent (mêmes messages qu'en 2.1).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 2.3 — Objets des cartes (30/11/2026)

**But** : placer les objets des cartes comme Kex (position, hauteur, angle, difficulté, réserve).

**Vérification** : `P_SpawnMapThing` de Kex (`140163410`) et de RE font la même chose : bits de
difficulté 1 / 2 / 4, angle arrondi à 45° vers le bas, hauteur ajoutée au sol (ou au plafond pour
les objets SPAWNCEILING), tid, ambush, secret, pas de combat entre monstres, nightmare (PV × 2) ;
le bit `0x20` met l'objet en réserve pour le special 224. Les bits `0x10`, `0x400` et `0x800` ne
sont pas testés en solo et ne sont pas utilisés par les cartes.

**Ce qui a changé**
- Chargeur : tous les objets sont convertis avec ces règles ; ceux en réserve ne sont pas créés
  (1 487 sur les 40 cartes, créés plus tard par le special 224 en phase 4). Le type 0 (caméra), que
  UZDoom ne crée jamais, devient provisoirement un `MapSpot`. Pour les objets suspendus au
  plafond (SPAWNCEILING), la hauteur est inversée, car UZDoom la compte vers le bas et Kex vers le
  haut ; cela servira en phase 3 (29 objets suspendus ont une hauteur, aujourd'hui des marqueurs).
- `mapinfo/doom64.txt` : numéros d'objets provisoires (jusqu'aux acteurs Doom 64 de la phase 3).
  Les numéros communs à Doom et Doom 64 gardent leur classe Doom ; deviennent des marqueurs
  `Unknown` les objets propres à Doom 64 et ceux dont le sprite Doom manque (sergent à fusil 9,
  chevalier de l'enfer 69, cadavre 24), ainsi que l'Unmaker (84, soldat SS dans Doom) ;
  deviennent des `MapSpot` les objets invisibles (89, lanceur de monstres du boss dans Doom ; 90 ;
  2050). Le baril 1001 devient le baril explosif de Doom.

**Restant pour plus tard** : objets solides coincés retirés par Kex (phase 3), déclencheurs au
toucher / à la mort (`0x40`, `0x80`, phase 4), aspect vert des objets nightmare (phases 3 et 5).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 (« Bring It On! ») : 17 monstres, comme le calcul sur les données (23 dans Kex avec les 6
  sergents à fusil) ; 153 objets convertis et 4 en réserve. Les 40 cartes : 9 054 objets convertis
  et 1 487 en réserve (= les 10 541 objets des données), aucun « Unknown type », aucune erreur.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Article de Kaiser (30/11/2026)

Avant l'étape 2.4, l'utilisateur a signalé l'article de Kaiser sur les différences entre Doom64EX
2.5 et le remaster Kex. Lu en entier, avec les notes de la mise à jour Kex de 2022 ; résumé et
conséquences dans [analyses.md](analyses.md), § 6. À retenir : Doom64EX n'est jamais une référence
de comportement à lui seul (Kex a corrigé lumières, minutage des scripts, vitesses de plateformes,
nuages) ; Kex a un second réglage de luminosité qui éclaircit tout l'écran.

### Étape 2.4a — Couleurs des secteurs et des murs (30/11/2026)

**But** : remplacer la pleine lumière provisoire par les couleurs de Doom 64.

**Vérification dans Kex** : table de lumières (256 gris + LIGHTS) recalculée par `140160a00` avec le
facteur `(g_brightness + 100) / 100`, **`g_brightness` valant 50 par défaut** (couleurs × 1,5, en
valeur HSV pour les couleurs) ; dégradés des murs lus dans `1401854a0`. Second réglage
`r_brightness` (1,0 par défaut) : couche qui **double** la clarté de l'image 3D, prévue en 2.4b.
Détail : [specs.md](specs.md) § 12, [kex/kex-notes.md](kex/kex-notes.md).

**Ce qui a changé**
- Chargeur : table de lumières de la carte (`Doom64Lights`), 5 couleurs par secteur
  (`Doom64SectorLights`) et drapeaux Doom 64 de chaque ligne (`Doom64LineFlags`), gardés dans le
  niveau (`g_levellocals.h`) pour les effets de lumière à venir.
- Nouveau module `src/playsim/doom64/` : `d64_defs.h` (drapeaux de ligne Doom 64) et
  `d64_colors.cpp` : `D64_UpdateColors` calcule les couleurs (facteur de luminosité, conversion HSV
  comme Kex) et les donne aux secteurs (`SpecialColors` : sol, plafond, objets, haut et bas des
  murs) et aux murs (couleurs propres à chaque section d'UZDoom) : sans BLENDING, couleur des objets ;
  avec BLENDING, dégradé du haut vers le bas du secteur, limité à la section avec
  BLENDFULLTOP / BLENDFULLBOTTOM, inversé avec INVERSEBLEND. Rien n'a été changé dans le rendu :
  il savait déjà faire tout cela.
- Nouveau réglage `d64_brightness` (0 à 100, 50 par défaut comme Kex), appliqué immédiatement.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : couleurs de Doom 64 (tons rouge-brun, grilles bleues) ; `d64_brightness 0` assombrit
  l'image en direct. Image plus sombre que Kex : la couche de luminosité d'écran arrive en 2.4b.
- Les 40 cartes se chargent sans nouveau message.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 2.4b — Luminosité d'écran de Kex (30/11/2026)

**But** : reproduire le second réglage de luminosité de Kex (`r_brightness`), qui éclaircit l'image
3D ; par défaut, il la rend deux fois plus claire.

**Ce qui a changé**
- `D64_DrawDisplayBrightness` (`src/playsim/doom64/d64_colors.cpp`), appelée dans `D_Display`
  (`d_main.cpp`) juste après la vue 3D et l'arme, avant le flash des dégâts, la barre d'état,
  l'automap et les menus (même place que dans Kex) : rectangle gris plein écran mélangé comme dans
  Kex (`écran × gris + écran`, style UZDoom `DstCol` / `One`), une seconde fois au-delà de 1.
- Nouveau réglage `d64_displaybrightness` (0 à 2, 1,0 par défaut comme Kex). Rien ne change pour
  les autres jeux (seulement avec l'IWAD Doom 64).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : image deux fois plus claire par défaut ; `0` redonne l'image de la 2.4a, `2` la
  quadruple ; l'arme est éclaircie, pas le texte de la console. Le damier provisoire du ciel devient
  blanc (ciels en phase 5).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur, clarté inchangée.
- Test de l'utilisateur : validé par comparaison de captures avec Kex (clarté et teintes concordantes).

### Étape 2.4c — Corrections après comparaison avec Kex (30/11/2026)

**Origine** : l'utilisateur a comparé MAP01 dans UZDoom-64 et dans Kex (3 captures chacun, mêmes
endroits). Clarté et teintes concordent ; trois différences relevées.

**1. Grilles manquantes (bogue de l'étape 2.2)** : sur toute ligne DRAWMASKED, la texture du milieu
du **côté avant** disparaissait. La marque « milieu masqué » était notée dans les enregistrements
temporaires des côtés du chargeur, que `SaveLineSpecial` d'UZDoom réécrit ensuite pour le côté
avant. Elle est maintenant lue dans les drapeaux Doom 64 gardés par ligne (`Doom64LineFlags`).
Conséquences visibles : la grille du fond (ligne 1062, deux côtés dans le même secteur) s'affiche,
et les zombies des cages sont derrière les barreaux (avant, seule la grille du fond de la cage, vue
de l'intérieur, était dessinée). Trouvé avec une nouvelle commande de diagnostic **`d64_line <n>`**
(`src/playsim/doom64/d64_debug.cpp` : drapeaux, côtés, textures et segs d'une ligne).

**2. Proportions** : Kex rend avec un champ vertical de 74° (`r_fov`, `140189330`) et des pixels
carrés, soit le 90° horizontal 4:3 d'UZDoom sans l'étirement vertical de 1,2 du Doom PC. Ajout de
`pixelratio = 1.0` dans les `gamedefaults` de `mapinfo/doom64.txt` (hérité par les cartes du
MAPINFO Kex). L'écart restant de hauteur des yeux (41 contre 56) viendra avec le joueur Doom 64
(phase 3).

**3. Monstres devant les barreaux** : même cause que le point 1, corrigé avec lui.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : grilles du fond de la salle et du couloir visibles, zombies derrière les grilles des
  cages, image moins étirée en hauteur. Les 40 cartes se chargent, sans « Unknown property ».
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé par comparaison de captures avec Kex (grilles, zombies derrière les barreaux, proportions).

### Étape 2.4d — Taille et hauteur de vue du joueur (30/11/2026)

**Origine** : sur de nouvelles captures comparées à Kex, l'utilisateur a remarqué que le joueur
paraissait tout petit à côté des barils et des zombies, et que la vue n'était pas celle de Kex.

**Vérification** : la classe joueur provisoire était celle de Doom (rayon 16, taille 56, yeux à 41).
Doom 64 : **yeux à 56, rayon 19, taille 64** dans RE (`p_local.h`, `MT_PLAYER`), Doom64EX
(`p_local.h`, `info.cc`) et Kex (`P_CalcHeight` et table des objets lus dans l'exécutable). Le
moteur de DZDoom garde le joueur Doom ; ses valeurs Doom 64 étaient dans ses données de jeu
séparées, absentes de nos sources. À noter pour la phase 3 : propriétés d'échelle des sprites
d'arme de DZDoom (`Weapon.ResH` / `ResW`) et règle de réapparition « Jaguar » à vérifier dans RE.

**Ce qui a changé**
- Nouvelle classe `Doom64Player : DoomPlayer` (`wadsrc/static/zscript/actors/doom64/
  doom64player.zs`) : `Radius 19`, `Height 64`, `Player.ViewHeight 56`, le reste comme Doom
  jusqu'à la phase 3 ; choisie par `playerclasses` dans `mapinfo/doom64.txt` (Doom 64 seulement).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation ; scripts compilés sans erreur.
- MAP01 : la vue du départ correspond à la capture Kex (verrière à la même place, sol bleuté de la
  verrière visible au pied du mur du fond). Les 40 cartes se chargent sans nouveau message.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Reste différent : l'arme, plus grande et plus basse dans Kex (sprites d'arme Doom 64, phase 3).
- Test de l'utilisateur : validé par comparaison de captures avec Kex (baril, cage et panneau de l'ordinateur à la même taille et à la même place).

### Distribution jouable de DZDoom (30/11/2026)

L'utilisateur a ajouté la version compilée de DZDoom avec ses données (`Master Edition [GEC]_V2`).
Analyse en lecture seule résumée dans [analyses.md](analyses.md), § 4 : elle confirme les étapes
2.4c (pixels carrés) et 2.4d (joueur à rayon 19, taille 64, yeux à 56) et donne des pistes pour les
phases 3 à 7. Rappel confirmé avec l'utilisateur : UZDoom-64 doit se lancer comme Kex avec
DOOM64.WAD, Doom64.kpf et DOOMSND.DLS de la version achetée du jeu (étape 1.7 prévue).

### Étape 1.7 — Les trois fichiers du jeu obligatoires, comme dans Kex (30/11/2026)

**Origine** : l'utilisateur veut que UZDoom-64 charge et lance DOOM 64 comme le moteur Kex, avec
les trois fichiers de la version achetée du jeu (Steam, GOG ou autre boutique) : `DOOM64.WAD`,
`Doom64.kpf` et `DOOMSND.DLS`. Le projet ne fournit aucune donnée du jeu.

**Avant** : `DOOM64.WAD` était reconnu et cherché (dossiers d'UZDoom, Steam) ; `Doom64.kpf`, chargé
depuis le dossier du WAD, ne donnait qu'un avertissement s'il manquait ; `DOOMSND.DLS` n'était pas
vérifié ; GOG ne connaissait pas DOOM 64.

**Ce qui a changé**
- Nouvelle clé d'`iwadinfo` **`RequiredFiles`** (liste de fichiers, `src/d_main.h`,
  `src/d_iwad.cpp`) : fichiers qui doivent se trouver dans le même dossier que l'IWAD choisi. S'il
  en manque, UZDoom s'arrête avec un message qui nomme chaque fichier manquant, le dossier attendu et
  rappelle qu'ils viennent du jeu lui-même. Seule l'entrée DOOM 64 l'utilise :
  `RequiredFiles = "Doom64.kpf", "DOOMSND.DLS"` (`wadsrc_extra/static/iwadinfo.txt`) ; les autres
  jeux ne sont pas touchés.
- Détection GOG de DOOM 64 (`src/win32/i_steam.cpp`) : produit **1456611261** (vérifié sur
  gogdb.org), fichiers directement dans le dossier d'installation, comme la version Steam.
- Autres boutiques : mettre les trois fichiers dans un dossier de recherche d'UZDoom ou ajouter leur
  dossier sous `[IWADSearch.Directories]`. Expliqué dans [README.md](README.md), section
  « Installation : les fichiers du jeu ».

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- Installation complète (dossier Kex et installation Steam) : MAP01 se charge comme à la 2.4d.
- Copies temporaires hors du dépôt (supprimées après le test) : avec `DOOM64.WAD` seul, arrêt avec
  « Cannot start DOOM 64: file(s) missing. » listant `Doom64.kpf` et `DOOMSND.DLS` ; sans
  `DOOMSND.DLS`, seul ce fichier est listé ; le dossier attendu est indiqué dans les deux cas.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion, DOOM 64 et les deux Strife listés.
  Non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (le jeu démarre avec les trois fichiers).

### Étape 2.5 — Specials de base : analyse (30/11/2026)

Avant de coder, comparaison de Kex (Ghidra), DOOM64-RE, Doom64EX et DZDoom pour les portes, sols,
plafonds, plateformes, escaliers, interrupteurs, téléports et sorties ; résultats dans
[kex/kex-notes.md](kex/kex-notes.md) (« Specials de base ») et [specs.md](specs.md) § 9-10.
**Kex reprend RE pour tous ces mécanismes** (vitesses, hauteurs, attentes ; types des specials 6,
22, 66 et 67, où EX diverge ; 30 ne fait que bloquer le secteur). Écarts de Kex : retour des
interrupteurs après 15 tics (RE : 30), délai de sortie lu dans le MAPINFO, second test du
téléport pour les joueurs rapides, messages de clé de `Doom64.kpf`. Dans les données : 181 des
560 lignes de portes manuelles ouvrent des portes « split » (le bas de la porte descend), 9 lignes
« tir » sont à double face, et la ligne 999 (MAP20, MAP33) ne lance que des macros (reportée en
phase 4). Découpage retenu : 2.5a déclenchement et portes, 2.5b interrupteurs et tirs, 2.5c sols,
plafonds, escaliers et plateformes, 2.5d téléports et sorties, 2.5e fondu d'entrée, 2.5f sons des
mécanismes.

### Étape 2.5a — Déclenchement des specials et portes (30/11/2026)

**Ce qui a changé**
- Le chargeur garde le mot special Doom 64 de chaque ligne (numéro, clé, activation) sous la forme
  d'un nouveau special UZDoom **`Doom64_Special` (n° 162**, place réservée à Doom 64 dans UZDoom) :
  `args[0]` = mot special, `args[1]` = tag. Les bits deviennent des drapeaux UZDoom : traverser,
  utiliser, tir, répétable, `ML_FIRSTSIDEONLY` (TRIGGERFRONT) et droits des monstres
  (`src/playsim/doom64/d64_specials.cpp`).
- L'action applique les règles de Kex et RE : jamais par un projectile ; un monstre seulement si la
  ligne a THINGTRIGGER, ou sinon use + 1, cross + 4 / 10 / 39 / 125, shoot + 2 (ni ligne secrète,
  ni ligne à clé) ; clés : carte ou crâne de la couleur, sinon le message de `Doom64.kpf` (dans la
  langue du jeu) et le son « oof ».
- Nouvelle **porte Doom 64** (`src/playsim/doom64/d64_doors.cpp`) : elle bouge le plafond et, pour
  les portes manuelles, le sol (porte « split ») ; elle se referme à la hauteur d'origine du sol ;
  specials 1-4, 16, 31, 108-110, 117, 118 avec les vitesses (2, rapides 8) et l'attente (120 tics)
  de Kex ; réutiliser une porte 1 / 117 qui bouge la fait remonter, ou la referme si c'est un
  joueur ; sauvegardée avec la partie. Les autres specials ne font encore rien (sous-étapes
  suivantes).
- Portée de l'action « utiliser » : 70 (`Doom64Player`), comme RE et Kex. *(Correction de la
  phase 3 : Kex utilise 64, comme Doom64EX ; RE seul dit 70. À corriger à l'étape 3.3.)*
- Commandes de test : `d64_line` affiche aussi le special ; `d64_activate <ligne> [use|cross|shoot]`
  active une ligne (triche).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : traduction des lignes 16, 55, 87, 131, 340 conforme ; la porte split (ligne 55) s'ouvre
  en deux, attend, se referme ; la touche « utiliser » l'ouvre à 67 unités ; la porte à clé bleue
  (131) refuse avec « Une clé bleue est nécessaire. », puis s'ouvre avec la clé ; la porte 31
  (ligne 340) ne sert qu'une fois ; sauvegarde et chargement pendant qu'une porte bouge : elle finit
  son mouvement et se referme à l'heure. Les 40 cartes se chargent.
- Remarque d'outil : une commande `map` en tête de la chaîne de test est ignorée (Doom II aussi) ;
  la carte de départ est donc chargée par la ligne de commande.
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (portes de MAP01, dont les portes split et la porte à clé).

### Étape 2.5b — Interrupteurs et plaques d'interrupteur (30/11/2026)

**Vérifications avant de coder**
- Kex (`14017a910`, `14017e720` et la boucle des boutons) et RE (`p_switch.c`, `P_UpdateSpecials`) :
  la texture qui bascule est choisie par les flags de la ligne, jamais par la texture elle-même ;
  retour après 15 tics dans les deux (RE compte 30 demi-tics de la N64 : l'analyse de la 2.5 disait
  à tort « RE : 30 »). Kex refuse un second bouton sur la même ligne, mais quand un bouton revient
  il efface aussi les suivants de sa liste (défaut) : UZDoom-64 suit RE, où chaque interrupteur
  revient.
- Lignes « tir » à double face : UZDoom déclenche déjà les lignes « impact » qu'un tir instantané
  traverse (règle reprise de Hexen), comme RE ; l'analyse de la 2.5 disait le contraire. Rien à
  changer.
- Données : seules quatre portes de MAP36 ont un drapeau d'interrupteur sur une texture `BLANK`
  (sans effet visible) ; aucune porte 31 ou 118 répétable n'a d'interrupteur.

**Ce qui a changé**
- `src/playsim/doom64/d64_switches.cpp` : sur une ligne Doom 64, `P_ChangeSwitchTexture` (appelée
  par UZDoom après un « utiliser » ou un tir réussi) prend la texture désignée par les flags
  0x2000 / 0x4000 / 0x6000 (haut / bas / milieu) du côté avant, la remplace par sa voisine
  (`((n − firstSWX) ^ 1) + firstSWX`), avec le son de sortie pour 52 et 124 ; si la ligne est
  répétable et garde son special, un bouton remet la texture après 15 tics (une seule fois par
  ligne, sauvegardé avec la partie). Les portes 31 et 118 qui effacent leur special ne reviennent
  pas, comme dans RE. Les autres jeux gardent le code d'UZDoom.
- `FDoom64Textures::IndexOf` : numéro d'une texture dans la liste Doom 64.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : interrupteur répétable (ligne 762, porte rapide) SWXSAA → SWXSAB puis retour après
  15 tics ; une seconde pression pendant que la porte bouge ne fait rien (comme RE) ; interrupteur
  à usage unique (ligne 216) SWXSAA → SWXSAB, special effacé.
- Doom II MAP01 : les interrupteurs changent toujours de texture (porte et sortie).
- Lancement sans `-iwad` : sélecteur sans fenêtre d'assertion. Non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : les textures basculent, mais l'utilisateur a constaté, captures Kex à
  l'appui, que les interrupteurs eux-mêmes n'apparaissaient pas (mur nu à leur place) → suite
  ci-dessous.

**Suite : plaques d'interrupteur** (prévues en 2.6, avancées après les captures de l'utilisateur)
- Cause : dans Doom 64, un interrupteur est une **plaque de 32 × 32 dessinée devant le mur**,
  avec une texture rangée dans une case du côté que le mur n'affiche pas ; UZDoom ne dessinait que
  les sections de mur. Règles lues dans RE (`R_WallPrep`, `R_RenderSwitch`) et confirmées dans
  Kex (`1401854a0`, `140184e10`) : position par les flags 0x8000 / 0x10000 (section haute, basse
  ou milieu), hauteur avec le décalage Y du côté, centrée sur le milieu de la ligne, couleur
  « objets » du secteur ([specs.md](specs.md) § 12). Doom64EX et DZDoom les placent autrement.
- `src/rendering/hwrenderer/scene/hw_walls.cpp` : `HWWall::DoDoom64SwitchPlate`, appelée à la
  fin du traitement de chaque côté de ligne Doom 64 ; la plaque est un mur supplémentaire de 32 × 32,
  2 unités devant le mur (comme RE), texture relue à chaque image (le basculement se voit
  aussitôt), couleur des sprites du secteur (nouveau drapeau `HWF_D64SWITCHPLATE`). Le rendu
  logiciel ne dessine pas les plaques (hors périmètre, comme les autres rendus Doom 64).
- Hauteur d'utilisation (`D64_CheckUseHeight`, appelée par `P_CheckSwitchRange`) : une ligne à
  plaque ne s'utilise que si le centre de la plaque est entre les pieds du joueur et 64 unités
  au-dessus, sinon « oof » (RE `P_CheckUseHeight`, Kex).
- Commande de test `d64_viewline <ligne> [distance]` : place le joueur face à une ligne.

**Résultats (suite)**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : plaques des lignes 216 (cuivre à engrenage, comme la capture Kex de l'utilisateur),
  762 (bascule puis revient après 15 tics), 1015 (flèche vers le haut) et 119 (plaque basse à
  flèche sur la colonne de l'ascenseur, comme la capture Kex) ; MAP04 ligne 1018 (plaque haute).
- Hauteur : MAP12 ligne 1143 (centre de la plaque 124 unités au-dessus du sol devant) : utilisation
  refusée. 21 interrupteurs des cartes ne s'atteignent qu'après un mouvement de sol, comme dans RE.
- 40 cartes chargées ; Doom II : interrupteurs inchangés ; sélecteur sans fenêtre d'assertion ;
  non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (captures des trois interrupteurs de MAP01, identiques à Kex).

### Étape 2.5c — Sols, plafonds, escaliers, plateformes et écraseurs (30/11/2026)

**Vérifications avant de coder** (Kex, Ghidra) : plafonds (`140154c40`) et sols (`14015d040`)
identiques à RE, sauf le special 37, qui prend la texture et le special du voisin dont le sol est
à la hauteur d'arrivée (règle de Doom ; RE prend le premier voisin). L'écraseur 141, lancé à 4,
repart à 2 en bas et garde cette vitesse ; 25 et 44 passent à 0,25 quand quelque chose les bloque ;
6 ne ralentit pas ; 44 ne blesse pas. Notes dans [kex/kex-notes.md](kex/kex-notes.md) et
[specs.md](specs.md) § 10.

**Choix** : les mécanismes d'UZDoom s'écartent de Doom 64 sur plusieurs points (ralentissement de
l'écrasement à 1/8, vitesse du 141 après son premier cycle, sol écraseur qui avance dans ce qu'il
écrase, plusieurs mécanismes par secteur, sons en boucle) et les macros de la phase 4 ont besoin
de types qu'ils n'ont pas. Les mécanismes Doom 64 sont donc écrits dans nos fichiers, sur le
modèle de la porte de la 2.5a, en suivant RE et Kex ; le code commun d'UZDoom n'est pas modifié.

**Ce qui a changé**
- `src/playsim/doom64/d64_movers.cpp` : base `DDoom64Mover` (un seul mécanisme par secteur, sol
  et plafond ensemble ; plan bloqué ramené à sa place, comme `T_MovePlane`), sols
  (`DDoom64Floor` : 5, 19, 30, 36, 37, 38, 56, 58, 59, 119), escaliers (8 : marches de 8 à 1,5 ;
  100 : marches de 16 à 6), plafonds et écraseurs (`DDoom64Ceiling` : 6, 25, 43, 44, 141, arrêt
  57 et reprise), plateformes (`DDoom64Plat` : 10, 22, 53, 66, 67, 121, 122, 123, arrêt 54 et
  reprise), avec les sons de RE (noms Doom pour l'instant, muets en Doom 64 jusqu'aux sons) ; tous
  sauvegardés avec la partie. La porte de la 2.5a utilise maintenant la même base.
- Commande de test `d64_sector <n>` : hauteurs, texture du sol, special et mécanisme d'un secteur.
- Différence connue : UZDoom arrête un sol qui monte au niveau du plafond ; Doom 64 le laisse
  passer (cas sans objet dans les cartes testées).

**Résultats** (hauteurs relevées tic par tic avec `d64_sector`)
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : ascenseurs 853 (vitesse 8, attente 90, retour) et 119 (vitesse 16, sauvegarde et
  chargement pendant le mouvement), sol 225 (38, vitesse 3) ; porte split inchangée (ouverte à
  4 / 124, attente 120 tics). MAP22 : escalier 8 (12, 20 … 52). MAP12 : escalier 100 (144 … 192),
  special 37 (texture CASFL20 → CASFL10 du voisin à −8). MAP05 : écraseur 6 (4 dans les deux
  sens). MAP32 : écraseur 25 (2), arrêt par 57 puis reprise ; 141 (4 puis 2). MAP04 : plateforme
  perpétuelle 53 (vitesse 2, attentes 90), arrêt 54 et reprise. MAP24 : 123 (16, attente,
  retour). Specials des macros lancés à la console (`special Doom64_Special`) : 5, 22, 30, 43, 44,
  56, 58, 59, 66, 67, 119 aux hauteurs attendues.
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (ascenseurs de MAP01 et mécanismes essayés en jeu).

### Étape 2.5d — Téléports et sorties (01/12/2026)

**Vérifications avant de coder** (Kex, Ghidra `14017e880`, `14017f330`) : téléport et sortie
conformes à l'analyse de la 2.5 ; le second test du téléport pour les joueurs rapides dépend de la
variable `p_fixlineskips` de Kex. UZDoom n'en a pas besoin : il trouve toutes les lignes
traversées pendant un déplacement. Pour le 125, Kex compte le téléport comme réussi (RE : jamais),
si bien qu'une ligne 125 non répétable s'efface au premier monstre téléporté.

**Ce qui a changé** (`src/playsim/doom64/d64_specials.cpp`)
- Téléports 39 (joueurs et monstres) et 125 (monstres seulement) : destination = objet de type 14
  (`TeleportDest`) dont le tid vaut le tag ; seulement pour un objet passé de l'avant à l'arrière
  de la ligne ; jamais un projectile ; brouillard au départ et à l'arrivée (20 unités devant, à
  mi-hauteur de l'objet), télé-écrasement pour les joueurs, joueur immobilisé 9 tics, vitesse
  remise à 0, angle de la destination.
- Sorties 52 (carte suivante = numéro + 1 du MAPINFO) et 124 (carte = tag, sortie secrète) : un
  thinker attend l'`exitdelay` de la carte (15 tics ; 120 pour deux cartes), sauvegardé avec la
  partie, puis termine le niveau. L'écran d'intermission est pour l'instant celui d'UZDoom
  (intermission Doom 64 : phase 6).
- `d64_activate` affiche aussi la position du joueur.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : téléport 257 sans effet depuis l'avant ; depuis l'arrière, le joueur arrive en
  (256, −1344), tourné à 180°. Sortie 1166 (interrupteur) : fin du niveau après 15 tics vers
  MAP02, écran d'intermission affiché ; sortie secrète 1160 : vers MAP32. MAP25 : le téléport 125
  n'emmène pas le joueur. **MAP01 a maintenant tout ce qu'il faut pour être finie** (portes,
  ascenseurs, interrupteurs, clés, téléport, sortie).
- Remarque d'outil : dans les tests automatiques, l'intermission ne réagit pas aux touches
  simulées depuis la console ; le passage à MAP02 est vérifié par le message de développement de
  la sortie (`developer 3`).
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (MAP01 jouée jusqu'à l'intermission, puis passage à MAP02).

### Étape 2.5e — Fondu d'entrée (01/12/2026)

**Vérifications avant de coder** : au début d'une carte, la lumière monte du noir : facteur de
lumière + **2** par tic jusqu'à la luminosité + **100** (constantes lues dans l'exécutable de Kex).
Sur demande de l'utilisateur, comparaison des quatre moteurs :

| Moteur | Fin du fondu | Après chargement d'une sauvegarde |
|---|---|---|
| RE | applique la valeur finale (+ 100) | — (pas de sauvegardes sur N64) |
| Kex | s'arrête au dernier pas (+ 98) sans appliquer la valeur finale | pas de fondu, pas de ligne 999 |
| Doom64EX | comme Kex | refait le fondu et la ligne 999 |
| DZDoom | comme Kex | refait le fondu |

**Choix de l'utilisateur** : comme Kex (et EX, DZDoom) : la lumière reste au dernier pas (1,3 %
plus sombre) jusqu'au prochain changement de luminosité, qui applique la pleine valeur. Pas de
fondu à la reprise d'une sauvegarde. Notes dans [kex/kex-notes.md](kex/kex-notes.md) (« Fondu
d'entrée »).

**Ce qui a changé**
- `src/playsim/doom64/d64_colors.cpp` : thinker `DDoom64FadeIn` (sauvegardé avec la partie) ;
  `D64_UpdateColors` accepte un facteur de lumière ; le chargeur lance le fondu à la place du
  calcul à pleine lumière (couleurs à 0 dès la première image). À la reprise d'une sauvegarde, les
  couleurs enregistrées remplacent celles du fondu, qui ne rejoue pas.
- `d64_sector` affiche aussi la couleur du sol.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01, réglage 50 : couleur du sol du secteur 0 de 040303 (presque noir) à 4c483c (facteur
  148) en 75 tics, puis stable ; changer le réglage applique la pleine valeur 4e493d (facteur
  150). Captures : noir, mi-lumière, pleine lumière. Reprise d'une sauvegarde : couleurs
  enregistrées tout de suite, sans fondu. Le ciel (phase 5) et l'interface ne sont pas concernés.
  (Une configuration de test restée au réglage 0 depuis la 2.4 avait d'abord donné 323028 /
  343129, facteurs 98 / 100 : cohérent.)
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (fondu au début des cartes, pas de fondu au chargement d'une sauvegarde).

### Étape 2.5f — Sons des mécanismes (01/12/2026)

**Questions de l'utilisateur avant de commencer** : UZDoom sait-il lire les sons WAV de
DOOM64.WAD ? (Kex utilise FMOD ; la musique est en MIDI avec DOOMSND.DLS.) Réponse : oui, ce sont
des WAV PCM 16 bits mono à 22 050 Hz, le format le plus simple ; UZDoom les décode avec
**libsndfile** (`sndfile.dll`, chargée à l'exécution), livrée avec les versions officielles
d'UZDoom mais absente de notre compilation locale. FMOD est propriétaire : UZDoom utilise OpenAL
Soft (sortie 3D), libsndfile (décodage) et ZMusic (musique). La musique avec DOOMSND.DLS reste pour
la phase 7.

**Vérifications avant de coder** (Kex, Ghidra ; RE, EX, DZDoom)
- Kex joue son son n depuis le n-ième lump après `DS_START` (`SFX_<n + 32>`), mais **ses numéros
  ne sont pas ceux de l'énumération de RE et Doom64EX** : la porte est le son 15 dans Kex
  (`SFX_047`), `sfx_doorup` = 17 dans RE (ce qui donnerait `SFX_049`, le bruit de mouvement de
  0,26 s). Correspondance relevée à chaque appel de son des mécanismes dans Kex, puis recoupée
  avec DZDoom : les durées des lumps choisis par Kex sont exactement celles des sons nommés de
  DZDoom (`SNDDORUP`, `SNDPSTRT`, `SNDSWCH1`, `SNDTELPT`…). Doom64EX joue les sons par la banque
  SF2 avec l'énumération de RE : sans rapport avec les lumps de Kex.
- Kex : volume plein sous 200 unités, rien au-delà de 1700, **courbe cubique** entre les deux
  (RE : linéaire) ; volume propre à chaque son (table de l'exécutable). Détails dans
  [kex/kex-notes.md](kex/kex-notes.md), « Sons ».
- La note de l'étape 1.3 sur `DS_START` était fausse (voir plus haut) : aucun correctif de
  marqueur n'est nécessaire.

**Ce qui a changé**
- `wadsrc/static/filter/doom64/sndinfo.txt` (lu seulement avec DOOM64.WAD, après le SNDINFO de
  Doom) : portes `doors/dr1_open` `SFX_047`, `doors/dr1_clos` `SFX_048`, portes rapides
  `doors/dr2_open` `SFX_108` et `doors/dr2_clos` `SFX_109` ; plateformes `plats/pt1_strt`
  `SFX_045`, `plats/pt1_stop` `SFX_046`, mouvement `plats/pt1_mid` `SFX_049` ; interrupteurs
  `switches/normbutn` `SFX_050` et `switches/exitbutn` `SFX_051` ; téléport `misc/teleport`
  `SFX_058` ; `*usefail` du joueur (clé manquante, plaque hors de portée) `SFX_0124`. Volumes de
  Kex (`$volume` 0,741 / 0,557 / 0,901) et atténuation `$rolloff * custom 200 1700`.
- `src/sound/d64_sound.cpp` : courbe d'atténuation de Kex, construite par le moteur en mode
  Doom 64 si aucun lump `SNDCURVE` n'est chargé (accroche dans `S_Init`, `s_doomsound.cpp`).
- `d64_sound <son> [distance]` (`d64_debug.cpp`) : lump joué, volume et atténuation d'un son.
- Compilation locale : `sndfile.dll` (libsndfile 1.2.2 win64, archive officielle, même SHA-256
  que la CI d'UZDoom) copiée dans `build\` (hors du dépôt), comme `soft_oal.dll`.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- `d64_sound` : chaque nom pointe sur le lump attendu, avec son volume ; atténuation 1 jusqu'à
  200, 0,976 à 201, 0,496 à 500, 0,118 à 950, 0 à partir de 1400 (arrondis de Kex) ; les 11 sons
  se chargent (`developer 3`). Sans `sndfile.dll`, aucun ne se charge : c'est bien libsndfile qui
  les décode.
- MAP01 : porte 55 (ouverture puis fermeture), interrupteur 762 (bouton + porte rapide), ascenseur
  119 et sol 853 (départ, arrêt), sol 225 (mouvement), téléport 257, sortie 1166 : chacun charge
  son son.
- Doom II : sons et atténuation inchangés (`DSDOROPN`, atténuation Doom 200–1200).
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Restent pour plus tard : son des corps écrasés (`SFX_055`) et de l'atterrissage (`SFX_057`) avec
  les acteurs (phase 3) ; origine des sons de secteur (Kex : centre du secteur, UZDoom : point le
  plus proche) et réverbération par secteur (phase 7) ; la distance d'UZDoom est en 3D, celle de
  Kex en 2D.
- Test de l'utilisateur : validé (« Test OK », sons des mécanismes écoutés sur MAP01).

### Étape 2.6 — Défilements et miroirs : analyse (01/12/2026)

Comparaison de Kex (Ghidra), RE, Doom64EX et DZDoom ; notes dans
[kex/kex-notes.md](kex/kex-notes.md), « Défilements, miroirs et sols liquides ».
- Murs défilants : côté avant, 1 unité par tic dans les quatre moteurs (RE masque le décalage dans
  0-127, sans effet visible sur les données ; Kex le replie à ± 1024).
- Sols et plafonds défilants : 1 unité par tic, 3 si rapide ; poussée du **joueur seul**, au sol,
  de 0,125 unité par tic de vitesse (0,375 si rapide) dans Kex, RE et EX ; DZDoom pousse tous les
  objets avec le « carry » de Boom (non retenu).
- Miroirs : shader dans Kex, miroir matériel sur N64, `GL_MIRRORED_REPEAT` dans EX et DZDoom ; Kex
  et EX ajoutent une hauteur de texture au décalage Y de certaines sections en miroir vertical.
- Données : 511 lignes défilantes (22 cartes), 103 secteurs défilants, 5 485 lignes en miroir (37
  cartes), 283 sols liquides (25 cartes, dès MAP07) ; aucune sidedef partagée.
- Découpage : 2.6a défilements et poussée ; 2.6b miroirs ; sols liquides en phase 5.

### Étape 2.6a — Murs, sols et plafonds défilants, poussée du joueur (01/12/2026)

**Ce qui a changé**
- Le chargeur garde les flags de secteur Doom 64 (`Level->Doom64SectorFlags`, constantes
  `D64_MS_…` dans `d64_defs.h`).
- `src/playsim/doom64/d64_scroll.cpp` : au chargement d'une carte Doom 64, un scroller d'UZDoom
  (`DScroller`, interpolé et sauvegardé) pour le côté avant de chaque ligne défilante (toutes ses
  sections) et pour chaque sol ou plafond défilant, avec les pas de Kex. UZDoom applique les
  décalages des sols comme Kex (`u = x + décalage X`, `v = −y + décalage Y`) : mêmes sens.
- Poussée du joueur : à chaque tic, un joueur exactement au sol d'un secteur à sol défilant prend
  0,125 unité par tic de vitesse (0,375 si rapide) dans le sens du défilement (accroche dans
  `P_PlayerThink`). Monstres et objets ne sont pas poussés.
- Commandes de test : `d64_line` affiche les décalages du côté, `d64_sector` les flags Doom 64 et
  les décalages du sol et du plafond, nouvelle commande `d64_player` (position, vitesse, au sol).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- MAP01 : murs 449 (haut), 450 (gauche), 452 (droite), 456 (bas) : décalage de + 30 / − 30 en 30
  tics dans le bon sens ; tapis 49 (est) et 50 (nord) : sol décalé de − 30 en X / + 30 en Y. Joueur
  posé sur le tapis 49 : vitesse vers l'est + 0,113, 0,216, 0,309, 0,393… puis environ 1,1 unité par
  tic (la friction est encore celle de Doom ; physique du joueur Doom 64 : phase 3). MAP02 : mur
  480 et secteur 70 vers l'ouest.
- Sauvegarde puis chargement : les décalages reprennent au même pas (1 par tic, pas de scroller en
  double).
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Pour la phase 4 : les macros qui copient les flags d'une ligne ou d'un secteur (218, 220)
  devront créer ou retirer les scrollers ; les flags de secret et de dégâts des secteurs viendront
  avec les specials de secteur.
- Test de l'utilisateur : validé (« Test OK », défilements et tapis de MAP01 essayés en jeu).

### Étape 2.6b — Textures en miroir (01/12/2026)

**Question de l'utilisateur avant de commencer** : le miroir de Kex est-il seulement dans les
shaders de `Doom64.kpf` ? Réponse vérifiée : non, le travail est partagé. L'exécutable lit les
flags de ligne `0x40000000` / `0x80000000`, les passe au shader dans les options de chaque sommet,
**pour les murs seulement** (ni plaques d'interrupteur, ni sols, ni sprites), et décale d'une
hauteur de texture certaines sections en miroir vertical ; le shader (`doomSceneMain.shader`)
replie les coordonnées de texture. Kex le fait dans le shader parce que ses textures sont rangées
dans des pages de 1024 × 1024 ; la N64 le fait en matériel, Doom64EX et DZDoom avec
`GL_MIRRORED_REPEAT`. Détails dans [kex/kex-notes.md](kex/kex-notes.md).

**Ce qui a changé** (les deux parties, comme Kex)
- Shaders : `mirrorTexCoord` dans `wadsrc/static/shaders/glsl/main.fp` (OpenGL et Vulkan) et le
  même repli dans `wadsrc/static/shaders_gles/glsl/main.fp`, avec la formule du shader de Kex
  (GPL v2+, Samuel Villarreal) ; nouveaux bits `TEXF_MirrorS` / `TEXF_MirrorT` de `uTextureMode`
  (`textures.h`), réglage `FRenderState::SetTextureMirror`, deux bits de plus dans la clé des
  variantes GLES.
- `hw_walls.cpp` : les murs des lignes Doom 64 passent leurs flags miroir (pas les plaques) ; en
  miroir vertical, une hauteur de texture de plus pour les sections qu'UZDoom place « depuis le
  bas » et pour le milieu à deux faces ancré en bas, afin que les répétitions retournées tombent où
  Kex les met (comparaison des coordonnées section par section dans les notes Kex).

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- Captures (Vulkan) : MAP01 porte de départ 54 (chevrons symétriques), porte bleue 131 (miroir
  horizontal et vertical : cadre sur les bords, X au centre), grands murs `SPACECH` 31 / 32
  (grille continue), panneau 87 ; MAP02 porte 1288 (`SDOORC`, milieu ancré en bas : motif centré,
  plaque d'interrupteur non retournée, flèche vers le bas) ; MAP03 section basse 65.
- Même image de la porte 131 en OpenGL, en GLES et en GLES avec `gles_force_glsl_v100` (le
  journal ne dit pas si ce dernier mode a été pris ; le code n'utilise que du GLSL ES 1.00).
- 40 cartes chargées ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II
  (capture inchangée), Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Limite : les brightmaps et autres couches de matériau ne sont pas repliées (Doom 64 n'en a pas).
- Test de l'utilisateur : validé. Captures aux mêmes endroits dans les deux moteurs : porte de
  départ de MAP01 (motif en Z), porte bleue de MAP01 (X et cadre), porte à interrupteur de MAP02
  (motif octogonal, plaque à flèche vers le bas non retournée) ; même sens de répétition que Kex.

---

## Mise à jour depuis UZDoom après la phase 2 (02/12/2026)

- `trunk` avancé en rapide sur `UZDoom/UZDoom:trunk` (`4b3f20bda`), puis **fusionné** (sans rebase)
  dans `doom64`. Dix commits amont (heiko123abc, 27-30/11/2026) : nouveaux réglages de
  compatibilité `compat_nosoulceilbounce`, `compat_hitscanswitches`, `compat_monsterprojlines`,
  `compat_infinitemelee`, `compat_boomuseblocking`, `compat_boomscrollstrict`,
  `compat_nocountlost` (désactivés par défaut, activés par les préréglages de compatibilité Doom,
  Boom et MBF et par le lump `COMPLVL`), lecture du
  lump `COMPLVL` corrigée, poussée du vent corrigée (mode MBF seulement), Mikoportals. Sans effet
  sur Doom 64 : le mode Doom 64 n'active aucun de ces réglages.
- **Un conflit** (`src/doomdata.h`) : UZDoom a ajouté `ML2_PASSUSE` (`0x4`) et
  `ML2_STATIC_SPECIAL` (`0x8`), les valeurs de nos drapeaux de la 2.2. Nos drapeaux passent en haut
  du mot : `ML2_MIDTEX_WORLDALIGN` = `0x20000000`, `ML2_NOMISSINGTEXFILL` = `0x40000000`, loin des
  drapeaux qu'UZDoom ajoute par le bas. Sans ce changement, toutes les lignes Doom 64 auraient
  été vues comme « avec special » par la nouvelle règle d'utilisation de Boom. Sauvegardes non
  touchées : ces drapeaux sont posés au chargement et jamais modifiés, donc pas écrits.
- Compilation : 0 erreur, 0 avertissement de compilation.
- Tests (Vulkan) : captures de la 2.6b refaites et comparées pixel par pixel. MAP01 (lignes 54,
  131, 32, 31, 87) et MAP02 (1288) sont identiques, hors texte de la console. MAP03 varie d'un
  lancement à l'autre : deux lancements du nouveau moteur diffèrent autant entre eux qu'avec la
  capture de la 2.6b ; images semblables à l'œil. Plaque de MAP02 (GLES) identique. `d64_line 1288` affiche
  `flags2 40000000`. 40 cartes chargées sans erreur ; sélecteur sans fenêtre d'assertion ;
  non-régression : Doom, Doom II (même image que la 2.6b), Heretic, Hexen, Strife et Strife
  Veteran Edition, sans erreur.
- Note sur les tests : le test GLES de la 2.6b avait enregistré `vid_preferbackend=2` dans la
  configuration de test ; les 40 cartes et la non-régression de la 2.6b ont donc tourné en GLES.
  Vulkan est remis par défaut dans la configuration de test.
- Test de l'utilisateur : validé.

---

## Phase 3 — Acteurs

### Analyse des acteurs (02/12/2026)

Lecture seule : aucun code du moteur modifié. Demande de l'utilisateur : regarder d'abord comment
Kex, RE, Doom64EX et DZDoom gèrent les acteurs, avant d'écrire du code.
- **Sources lues** : DOOM64-RE (`doominfo.c`, `p_enemy.c`, `p_pspr.c`, `p_inter.c`, `p_mobj.c`,
  `p_base.c`, `p_user.c`, `r_phase3.c`…), Doom64EX (`info.cc`, `p_enemy.cc`, `p_pspr.cc`,
  `p_inter.cc`, `p_mobj.cc`, rendu des sprites), DZDoom (sources et `DOOM64.pk3` de la
  distribution V2, lu en mémoire), Kex (décompilation Ghidra exportée et tables lues dans
  l'exécutable), sprites et palettes de `DOOM64.WAD`, points d'accroche dans UZDoom.
- **Résultats** :
  - les tables de Kex (131 objets, 797 états) sont identiques à celles de RE et de Doom64EX ;
    toutes les différences sont dans le code ;
  - Kex suit RE pour le déroulement des tics (une action par tic, jouée après les mouvements), la
    gravité, les attaques sans visée et le corps à corps Baron / Hell Knight ; Doom64EX pour le
    Pain Elemental, la Mother Demon, le laser, les fondus et la portée « utiliser » ;
  - propre à Kex : objets « nightmare » (santé × 2, missiles × 2, silhouette verte) ;
  - les sprites portent tous la palette 0 ; les variantes (sergent, Baron, Nightmare Imp,
    Spectre, bots) viennent des lumps `PAL…` et devront être construites par le moteur ;
  - DZDoom : code des acteurs surtout sous licence DOOM ou sans licence, idées seulement.
- **Correction** : la portée « utiliser » de Kex est 64 (`P_UseLines`), pas 70 comme noté à la
  2.5a ; la note des sons attribuait le son 5 au pistolet (c'est le 1 ; le 5 est la montée de la
  tronçonneuse).
- **Documentation** : notes Kex (« Acteurs »), spécifications (§ 9, 12, 13), analyses (acteurs
  dans Doom64EX et DZDoom).
- **Découpage retenu** (16 étapes, voir le plan) : MAPINFO autonome, physique, joueur, modèle de
  tic, décorations et marqueurs, sprites recolorés, objets, clés et artefacts, IA et monstres en
  trois étapes, objets nightmare, armes en deux étapes, déclencheurs, hasard de Kex (optionnel).

### Étape 3.1 — MAPINFO Doom 64 autonome (02/12/2026)

**Vérifié avant de coder** (hauteur des objets et objets lâchés) :
- Kex (`140164950`, appelé par `P_TryMove`) : collision entre objets par distance octogonale ;
  seuls les missiles comparent les hauteurs. **Objets infiniment hauts.** DOOM64-RE
  (`PIT_CheckThing`) : pareil. Doom64EX : pareil, avec une option pour monter sur les objets.
  DZDoom : collision en hauteur de GZDoom et décorations à leur vraie taille (choix de GEC).
- Objets lâchés (`P_KillMobj`, Kex `14015ea20`, RE, EX) : créés au sol à la place du monstre,
  sans élan.

**Ce qui a changé**
- `wadsrc/static/mapinfo/doom64.txt` n'inclut plus `doomcommon.txt` (ni donc `doomitems.txt` et
  les `spawnnums` de Doom), seulement `common.txt` (départs des joueurs, marqueurs du moteur).
  Le bloc `gameinfo` de Doom y est recopié pour ce qui n'a pas encore de valeur Doom 64.
- Tableau `DoomEdNums` complet : les 107 types numérotés de Kex (le type 0, caméra, reste traduit
  par le chargeur), avec les mêmes classes provisoires qu'avant. Les numéros de Doom n'existent
  plus en mode Doom 64 : 84 et 89 n'ont plus d'autre sens possible.
- `gamedefaults` : `compat_nopassover` (objets infiniment hauts) et `compat_notossdrops` (objets
  lâchés posés au sol, sans être projetés).
- `d64_player` affiche aussi ces deux réglages.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation.
- 40 cartes : liste complète des objets (`actorlist`) avant et après : **mêmes classes, carte
  par carte** (7 908 objets). Les 10 erreurs de `menudef.txt` (graphismes de menu de Doom absents)
  existaient déjà.
- MAP01 : `d64_player` → objets infiniment hauts : oui, objets lâchés non projetés : oui ; monstres
  tués : chargeurs et fusil posés exactement à la place du monstre ; Doom II (témoin) : chargeurs
  toujours projetés.
- Sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II, Heretic, Hexen, Strife et
  Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.2 — Physique Doom 64 : gravité, collision, ramassage (02/12/2026)

**Vérifié avant de coder** (Kex, RE, Doom64EX, DZDoom) :
- Gravité : Kex `140153bb0` (objets) et `14017ff70` (joueur) : vitesse verticale −2 si elle était
  nulle, puis −0,75 par tic pour les objets ayant le flag gravité, −1 pour le joueur ; comme RE.
  Doom64EX : −1 / −1 ; DZDoom : gravité de GZDoom (−1, doublée seulement en quittant une marche).
- Collision entre objets : Kex `140164950` : octogone (`max + min / 2`), toujours ; RE pareil ;
  Doom64EX : octogone seulement avec une option ; DZDoom : carré de GZDoom.
- Ramassage : Kex `14015de30` : objet entre 8 unités sous les pieds et la taille du joueur ; RE
  et Doom64EX pareil ; UZDoom : jusqu'à 32 sous les pieds, et pas au-dessus de « haut du joueur −
  hauteur de marche ».

**Ce qui a changé**
- Nouveau drapeau d'acteur `D64PHYSICS` (`MF9_D64PHYSICS`, `0x40000000`, en haut du mot comme
  les autres ajouts du projet) ; sans lui, rien ne change.
- `AActor::FallAndSink` : avec le drapeau, vitesse verticale −2 si elle était nulle, sinon −
  gravité de l'objet (propriété `Gravity` : 1 pour le joueur, 0,75 pour les monstres plus tard),
  sans l'eau d'UZDoom.
- `PIT_CheckThing` : avec le drapeau sur l'objet qui bouge, contact dans l'octogone de Kex ; et le
  ramassage n'est plus limité par la hauteur de marche.
- `P_TouchSpecialThing` : avec le drapeau sur le joueur, portée de −8 à sa taille.
- `Doom64Player` reçoit `+D64PHYSICS`. Les monstres et objets gardent leurs classes provisoires
  de Doom jusqu'aux étapes suivantes.
- Commande de test `d64_checkpos <x> <y>` : dit si un objet bloquerait le joueur à cette
  position, et lequel.

**Résultats**
- Compilation : 0 erreur, 0 avertissement de compilation (un en-tête manquant dans la commande
  de test, corrigé).
- Chute du joueur (MAP01, `warp` à 200 puis `d64_player` à chaque tic) : vitesse 0, −2, −3, −4…
  (Kex) ; Doom II : 0, −1, −2, −3… (inchangé).
- Collision autour du baril (24, −1144), distance de contact 29 : (49, −1119) et (48, −1122)
  libres (un carré les bloquerait), (42, −1126), (45, −1129) et (49, −1144) bloquées, (54, −1144)
  libre ; Doom II, zombie (352, 1040) : diagonale 30 / 30 bloquée (carré inchangé).
- Ramassage en vol au-dessus d'un chargeur posé : à 20 unités, pas ramassé ; à environ 6 unités,
  ramassé.
- 40 cartes sans erreur ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.3 — Joueur : vérification dans les quatre moteurs (02/12/2026)

Lu avant de coder : Kex (`14017ff70` mouvement, `1401801e0` commandes, `1401806e0` réflexion,
`1401803f0` hauteur de vue, `140180510` mort, `140188d70` vue ; tables lues dans l'exécutable),
RE (`p_user.c`, `r_main.c`), Doom64EX (`p_user.cc`, `g_game.cc`, `r_main.cc`), DZDoom
(`p_user.cpp`, `g_game.cpp`, sous licence DOOM : idées seulement). Détail dans
`kex/kex-notes.md`, « Joueur (vérifié à l'étape 3.3) ». En bref, **Kex suit RE** :
- commandes 0xE000 en marchant, 0x16000 en courant, vers l'avant comme de côté (mêmes tables
  que RE et EX), poussée doublée et seulement au sol ; friction `(vitesse >> 8) × 0xD2` au sol,
  arrêt sous 0x1000 ;
- rotation au clavier en dix paliers (table de RE, décalée de 17 bits puis doublée) ;
- ni saut ni vue haut / bas (Kex lit les clés MAPINFO `allowjump` / `allowfreelook` sans s'en
  servir) ;
- portée « utiliser » 64 ;
- vue, balancement, atterrissage, mort et recul : voir l'étape 3.3b.

L'étape est découpée en deux : **3.3a** déplacements, **3.3b** vue.

### Étape 3.3a — Déplacements du joueur (02/12/2026)

**Ce qui a changé**
- `mapinfo/doom64.txt` : `normforwardmove` / `normsidemove` = `0x1C, 0x2C` (soit 0xE000 et
  0x16000, les commandes de Kex) ; `gamedefaults` : `nojump`, `nocrouch`, `nofreelook` (les
  réglages d'UZDoom, dmflags, peuvent les rétablir).
- `Doom64Player` : `Player.ForwardMove 2, 2` et `Player.SideMove 2, 2` (poussée doublée comme
  Kex), `Player.UseRange 64` (corrige le 70 de l'étape 2.5a), `ApplyAirControl` : aucune
  poussée en l'air (le `aircontrol` du MAPINFO ne s'applique pas).
- `P_XYMovement` (`p_mobj.cpp`) : avec `D64PHYSICS`, friction au sol × `0xD200 / 0xE800`, soit
  0,8203 par tic au lieu de 0,90625. La propriété d'acteur `Friction` prévue par l'analyse n'a
  pas été retenue : UZDoom en tire aussi le facteur de poussée (formule des sols boueux de Boom),
  qui tomberait presque à 0.
- `G_BuildTiccmd` (`g_game.cpp`) : en mode Doom 64, rotation au clavier par la table de Kex
  (200 … 664 en marchant, 532 … 932 en courant, en 1/65 536 de tour), un palier par tic tant que
  la touche reste enfoncée.
- `d64_player` affiche aussi l'angle et l'inclinaison de la vue.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- MAP01, `d64_player` à chaque tic :
  - en marchant, première poussée 1,75, puis vitesse × 0,8203 par tic, vers 9,74 unités par tic ;
  - en courant, première poussée 2,75, vers 15,30 unités par tic ;
  - touche relâchée : vitesse × 0,8203 par tic ;
  - Doom II inchangé (poussée 0,781, × 0,906).
- Rotation : paliers 1,824°, 2,197°, 2,549°, 2,922°, 3,296°, 3,296°, puis 3,647° en marchant ;
  4,394° … 5,120° en courant.
  - Les trois premiers paliers ne se voient pas dans ce test : les commandes lancées depuis la
    console perdent leurs trois premiers tics, et Doom II perd de même ses tics de rotation lente.
- Chute depuis z = 192 en maintenant « avancer » : aucune vitesse horizontale pendant la chute
  (−2, −3, −4… par tic), la poussée reprend au contact du sol.
- Saut, accroupissement et regard vers le haut sans effet (z et inclinaison inchangés).
- Porte de départ (ligne 54, special 1) : ouverte à 62 unités, rien à 66 (elle s'ouvrait encore à
  70 avant l'étape).
- 40 cartes sans erreur ; sélecteur sans fenêtre d'assertion (le script de test restaure
  désormais la fenêtre si elle s'ouvre réduite) ; non-régression : Doom, Doom II, Heretic, Hexen,
  Strife et Strife Veteran Edition, sans erreur.
- Test de l'utilisateur : validé (« tout semble fonctionner correctement »).
- Question de l'utilisateur sur les trois premiers paliers de rotation non mesurés : ce n'est
  pas un défaut du jeu.
  - Une vraie touche est lue juste avant que le moteur prépare la commande de chaque tic
    (`D_ProcessEvents` puis `G_BuildTiccmd`, `d_net.cpp`).
  - Les touches du test, écrites dans la console, sont jouées pendant le tic de jeu
    (`C_RunDelayedCommands`, `g_game.cpp`), donc en décalage.
  - Doom II, dont le code n'a pas changé, perd de même ses tics de rotation lente.
  - Confirmé à l'étape 3.3b avec une vraie touche simulée par Windows : tous les paliers de Kex
    apparaissent, les trois premiers compris.

### Étape 3.3b — Vue du joueur (02/12/2026)

Vérifié avant de coder : voir « Étape 3.3 — Joueur : vérification » et les notes Kex, « Joueur ».

**Ce qui a changé**
- `Doom64Player` (`doom64player.zs`) :
  - `CalcHeight` (Kex `1401803f0`) :
    - balancement calculé sur la vitesse du joueur lui-même (UZDoom utilise une vitesse séparée,
      due à la seule marche), `× movebob` (0,25 par défaut, le `/ 4` de Kex), plafonné à 16 ;
    - une oscillation tous les 20 tics ;
    - en l'air : yeux à la hauteur de vue, sans balancement ;
    - au sol : retour de la vue de + 0,5 par tic (Doom : 0,25), jamais sous 28 ; yeux sous le
      plafond du secteur − 4.
  - `DeathThink` (Kex `140180510`) :
    - vue qui descend de 1 par tic jusqu'à 8 (Doom : 6) ;
    - le joueur se tourne de 5° par tic vers son tueur ; le flash rouge ne s'efface qu'en le
      regardant ;
    - une phrase moqueuse de `Doom64.kpf` (`$p_mock_00` à `11`) toutes les 1 800 tics, comptées
      depuis la mort (`Die`) ;
    - renaissance seulement une fois la vue à 8, avec « tirer » ou « utiliser » ; les options de
      renaissance d'UZDoom sont gardées.
  - Recul de la vue (`D64RecoilPitch`, en 1/2³² de tour comme Kex) :
    - après les armes, garde ¾ par tic (mort : perd ¼ par tic, 0 sous `0x80000`) ;
    - lève la vue par `A_SetViewPitch` (interpolée) ;
    - les armes Doom 64 le régleront à l'étape 3.13.
- `GetDeltaViewHeight` (`d_player.h` et `player.zs`) : avec `D64PHYSICS`, la vue revient d'un quart
  de l'écart après une marche (Doom : un huitième).
- `filter/doom64/sndinfo.txt` : `*land` et `*grunt` → `SFX_057` (son 25 de Kex), volume 0,741 ;
  UZDoom ne joue un atterrissage que sous −8, comme Kex.
- `d64_debug.cpp` :
  - `d64_player` affiche aussi la hauteur des yeux, la hauteur de vue, son delta, le balancement,
    le recul et l'état ;
  - nouvelle commande `d64_recoil` (triche) : recul d'un tir de fusil.

**Résultats**
- Compilation : 0 erreur, 0 avertissement ; scripts chargés (mêmes 10 erreurs de menu et 21
  avertissements qu'avant, déjà connus).
- MAP01, à chaque tic :
  - Marche : yeux entre 48 et 64 (± 8), une oscillation tous les 20 tics ; en l'air, pas de
    balancement.
  - Marche de 16 (ligne 367) : vue 40, puis 44, 48,5, 53,5, 56 (delta 4, + 0,5 par tic).
  - Chute arrivant à −16 : delta −2, vue 54, 52,5, 51,5, 51, puis remontée jusqu'à 56 ; `*land` et
    `*grunt` = `SFX_057`, volume 0,741.
  - Mort (`kill`) :
    - vue de 56 à 8 en 48 tics ;
    - « utiliser » à mi-chemin ne fait pas renaître ; « tirer » à 8 fait renaître ;
    - phrase moqueuse (en français : `$p_mock_06`) entre 1 795 et 1 805 tics après la mort.
  - `d64_recoil` : vue levée de 2,81°, puis 2,11°, 1,58°, 1,19°… (¾ par tic).
  - Rotation avec une vraie touche (flèche droite simulée par Windows) : 1,10°, 1,10°, 1,82°,
    1,82°, 2,20°, 2,55°, 2,92°, 3,30°, 3,30°, puis 3,65° : la table de Kex en entier.
- Doom II, escalier de MAP01 : retour de vue en huitièmes et + 0,25 par tic (inchangé).
- 40 cartes sans erreur ; sélecteur sans fenêtre d'assertion ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Écarts connus (structure d'UZDoom, comme pour Doom) :
  - UZDoom calcule la vue avant le mouvement vertical : en chute, les yeux suivent avec un tic de
    retard ;
  - la poussée agit un tic plus tôt qu'avec Kex.
- Incident de test : un premier test des phrases a été faussé par des touches tapées pendant que
  la fenêtre du jeu avait le focus (renaissance, et `cl_run` passé à vrai dans le réglage de test,
  remis à faux). Les tests longs désactivent maintenant les touches (`unbindall`).
- Test de l'utilisateur : validé (« Test OK »).

### Question : ZScript et DECORATE avec Doom 64 (03/12/2026)

Avant la 3.4, l'utilisateur demande si Doom 64 pourra utiliser le ZScript et le DECORATE
d'UZDoom. Réponse vérifiée dans le code : **oui, c'est le même moteur**.
- Le ZScript est compilé pour tous les jeux (notre `Doom64Player` est déjà écrit en ZScript).
- `ParseAllDecorate` lit les lumps DECORATE de tous les fichiers chargés, sans condition de jeu.
- Nos drapeaux (`D64PHYSICS`, `D64LATECALL`) s'utilisent dans les deux langages.
- Kex n'a aucun langage d'acteurs (aucune chaîne DECORATE, ZSCRIPT, DEHACKED, BEHAVIOR ou LOADACS
  dans l'exécutable) : c'est un plus d'UZDoom-64.

Limites :
- 30 Hz : un mod fait pour Doom II tourne environ 14 % plus lentement ; `TICRATE` reste à 35 en
  ZScript, `GameTicRate` vaut 30.
- Les ressources de Doom II absentes de `DOOM64.WAD` doivent venir du mod.
- Un mod qui remplace `DoomImp` ne touchera plus les Imps de Doom 64 une fois qu'ils auront leurs
  classes (3.9 et suivantes).
- Pas d'ACS dans les cartes de Kex (macros en phase 4 ; LOADACS à vérifier en phase 8).
- Un script ne peut pas encore savoir qu'il tourne sous Doom 64 (`gameinfo.flags` non exporté) :
  phase 8.

**Règle retenue pour la phase 3** : tout ce qui est propre à Doom 64 reste utilisable par les
mods. Concrètement :
- les comportements sont des drapeaux d'acteur ;
- les actions sont exportées ;
- les classes `Doom64…` sont en ZScript, et on peut en hériter ou les remplacer.

### Étape 3.4 — Déroulement des états (« latecall ») et classes de base (03/12/2026)

Vérifié avant de coder dans les quatre moteurs : voir les notes Kex, « Déroulement d'un tic »
(« Revérifié à l'étape 3.4 »).
- **Kex** (`14017f4c0`, `140162af0`, `140162a20`) et **RE** (`P_RunMobjBase`, `P_MobjThinker`,
  `P_SetMobjState`) : même modèle.
- **Doom64EX** et **DZDoom** : gardent le déroulement de Doom.

**Ce qui a changé**
- Nouveau drapeau d'acteur `D64LATECALL` (`actor.h`, `thingdef_data.cpp`), utilisable en
  ZScript et en DECORATE. Pour les objets qui l'ont, sauf les joueurs :
  - quand les tics d'un état s'épuisent, `AActor::Tick` passe à l'état suivant **sans jouer son
    action** (`D64_AdvanceState`, nouveau `src/playsim/doom64/d64_mobj.cpp`) ;
  - l'action est jouée dans une dernière passe, une fois que tous les objets ont bougé
    (`D64_RunLateCalls`, appelée par `P_Ticker` après les thinkers et avant `P_UpdateSpecials`,
    comme Kex), dans l'ordre des objets ;
  - un objet dont le dernier état se termine (`Stop`) est retiré dans cette passe ;
  - `AActor::SetState` pose un seul état et joue son action aussitôt, sans enchaîner les états à
    0 tic ; un état sauté (`A_Jump`) est posé et joué aussitôt ; tout nouvel état annule l'action
    ou la suppression en attente.
- Liste des objets en attente dans le niveau (`D64LateCalls`, `g_levellocals.h`), suivie par le
  ramasse-miettes (`g_level.cpp`), vidée au changement de carte (`p_setup.cpp`) et toujours vide
  entre deux tics : rien à sauvegarder.
- Nouvelles classes de base (`zscript/actors/doom64/doom64base.zs`), qui serviront aux acteurs des
  étapes suivantes et aux mods :
  - `Doom64Monster` (`Monster`), `Doom64Missile` (`Projectile`) et `Doom64Decoration`
    (`+NOGRAVITY`) ;
  - toutes avec `+D64PHYSICS` et `+D64LATECALL` ;
  - gravité par défaut d'après la table des objets : les monstres tombent, les projectiles et les
    décorations non.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité) : des acteurs ZScript et DECORATE qui héritent de
  `Doom64Decoration`, un acteur DECORATE qui pose lui-même `+D64LATECALL`, et chacun son témoin
  `-D64LATECALL`. Sur MAP01, tic par tic :
  - états de 0 tic : avec `D64LATECALL`, un par tic (s1, s2, s3 sur trois tics) ; témoins : les
    trois dans le même tic ;
  - saut (`ResolveState` en ZScript, `A_Jump` en DECORATE) : l'action du nouvel état joue dans le
    même tic, l'état de 0 tic suivant au tic d'après ; témoins : enchaînés ;
  - `Stop` : objet retiré à la fin du tic ;
  - un observateur créé avant un objet qui bouge voit, avec `D64LATECALL`, la position de ce
    tic-ci (décalages 1, 2, 3) ; son témoin voit celle du tic précédent (0, 1, 2, 3).
- L'IA d'UZDoom avec ce modèle (`DoomImp` + `D64LATECALL`, dans le mini-mod) se comporte
  normalement :
  - réveil au tir, douleur ;
  - attaques en boucle (E 8, F 8, G 6 tics) : `A_Chase` passe aussitôt à l'attaque ;
  - mort jusqu'au cadavre (N à U) ;
  - aucune erreur.
- 40 cartes sans erreur ; sélecteur sans fenêtre d'assertion (DOOM 64 et les deux Strife listés) ;
  non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition, sans erreur.
- Rien ne change encore dans les cartes Doom 64 : aucun objet n'utilise ces classes avant la 3.5.

**Pas encore faits** :
- les actions que Kex met en attente pendant le mouvement (missile qui touche, Lost Soul qui
  cogne) : avec les missiles (3.9 et suivantes) ;
- la passe de vue des monstres : avec l'IA (3.9) ;
- le premier tic d'un niveau sauté par Kex : non reproduit (démos seulement).

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.5 — Décorations, restes et marqueurs : vérification et découpage (03/12/2026)

Vérifié avant de coder dans les quatre moteurs : voir les notes Kex, « Décorations, restes et
marqueurs ».
- **Kex** (table des objets `1403e9540`, `P_SpawnMapThing` `140163410`, test de place `140153430`,
  `P_SpawnMobj` `140162e70`) :
  - mêmes valeurs que RE pour les 42 décorations et les marqueurs ;
  - un objet solide sans place est retiré juste après sa création (« Stuck mobj… was removed ») ;
  - z d'un objet suspendu = plafond − taille + z de la carte.
- **RE** : même table ; test de place fait avant de créer l'objet, sans message.
- **Doom64EX** : comme Kex.
- **DZDoom** : mêmes tailles et alpha ; son tonneau crée une explosion.
- Données : 2 objets coincés en difficulté moyenne, 6 en difficulté maximale ; 23 caméras,
  202 lanceurs de fléchettes, 76 déclencheurs ; le marqueur laser (90) n'est jamais placé.

Découpage :
- **3.5a** : décorations et restes, marqueurs, objet coincé ;
- **3.5b** : tonneau (explosion, dégâts de zone, déclencheur à la mort), à revérifier à part.

### Étape 3.5a — Décorations, restes, marqueurs et objets coincés (03/12/2026)

**Ce qui a changé**
- Nouveau `zscript/actors/doom64/doom64decorations.zs` : 42 classes `Doom64…` sur
  `Doom64Decoration`.
  - Les tailles, drapeaux (solide, suspendu, hors blockmap), alpha et images sont ceux de la table
    de Kex et RE.
  - Le brouillon a été généré depuis `doominfo.c` de RE par un script, puis relu.
- Nouveau `doom64markers.zs` :
  - `Doom64Camera` (type 0), `Doom64DartLauncher` (2050) et `Doom64TriggerItem` (89) : invisibles,
    avec leur taille Doom 64 ;
  - leurs actions viendront avec la phase 4 et l'étape 3.15 ;
  - la destination de téléport (14) reste le `TeleportDest` d'UZDoom, et le marqueur laser (90)
    viendra avec l'Unmaker.
- `mapinfo/doom64.txt` : numéros des décorations et des marqueurs vers ces classes. Le tonneau
  (1001) reste provisoire jusqu'à la 3.5b.
- `maploader/doom64.cpp` :
  - le type 0 (caméra), qu'UZDoom ne crée jamais, reçoit directement sa classe ;
  - l'origine et la taille du BLOCKMAP de la carte sont gardées (`Doom64BlockmapOrigin` / `Size`
    dans le niveau).
- `D64_RemoveIfStuck` (`d64_mobj.cpp`), appelée par `FLevelLocals::SpawnMapThing` pour les cartes
  Doom 64, retire un objet solide coincé comme Kex :
  - ligne bloquante ou à une face coupée par sa boîte, ou objet solide chevauché dans les blocs de
    la carte ;
  - les totaux sont ajustés, avec un message de développeur.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de comptage (scratchpad, jamais commité), en difficulté moyenne : sur les 40 cartes,
  les 3 163 objets des 45 classes (décorations, marqueurs, tonneau) sont exactement ceux des
  données.
  - Le poteau coincé de MAP05 est retiré dans les deux difficultés, comme Kex.
  - Les 29 objets suspendus au-dessus du plafond sont bien à la hauteur de Kex.
- Captures : corps qui tressaille et mares de sang (MAP01), lampe sous le panneau EXIT (MAP04),
  cage et corps pendus (MAP09), flamme bleue sur sa torche (MAP10), grand feu translucide (MAP11),
  arbre (MAP12).
- 40 cartes sans erreur ni type inconnu ; non-régression : Doom, Doom II, Heretic, Hexen, Strife
  et Strife Veteran Edition, sans erreur ; sélecteur sans fenêtre d'assertion.
- Écarts connus :
  - les autres objets coincés de Kex sont des monstres encore provisoires (Nightmare Imp et
    sergent non solides, Spectre de rayon 30 au lieu de 50) : ils seront retirés avec leurs vraies
    classes (3.10-3.11) ;
  - les 29 objets au-dessus du plafond, visibles dans Kex (pas de tampon de profondeur), sont
    cachés par UZDoom : option « sprites comme Kex » en phase 5.

- Test de l'utilisateur : validé (« Test OK »).
- Captures de l'utilisateur comparées à Kex (mêmes endroits) :
  - cage et corps pendus de MAP09, torche bleue de MAP10, grand feu translucide de MAP11, arbre et
    feu de MAP12 : même place, même taille, même transparence ;
  - différences déjà prévues : ciel blanc (phase 5), textures nettes sans le filtre 3 points
    (phase 5), interface (phase 6) ;
  - la clé crâne bleue de MAP12 (objet 6, devant l'arbre) se voit dans Kex mais pas sur la capture
    UZDoom-64 : elle utilise encore la classe provisoire de Doom (`BlueSkull`, `BSKU A` puis
    `BSKU B`), et `DOOM64.WAD` n'a que l'image `BSKUA0`. Elle disparaît donc une fois sur deux.
    Dans Doom 64 (RE `doominfo.c`, `S_541` / `S_542`), les clés alternent l'image A normale et la
    même image A en pleine lumière, 5 tics chacune : à faire avec les vraies clés (étape 3.8).

### Étape 3.5b — Tonneau et explosions (04/12/2026)

**Vérifié avant de coder** dans les quatre moteurs (notes Kex, « Tonneau et explosions ») :
- **Kex** : table des objets (tonneau 89, explosion 90), action `14015c900`, attaque de zone
  `140161360`, mort `14015ea20` ;
- **RE** : mêmes tables ; explosion au centre du tonneau, zone de ± 160, mort de 0 ou 1 tic ;
- **Doom64EX** : comme Kex (explosion en x + 1, y + 1 ; zone de ± 128), sauf la mort (0 à 3 tics) ;
- **DZDoom** : `A_Explode` de GZDoom et déclencheur par ACS (idées seulement) ;
- données : 58 tonneaux ; les 10 de MAP01 ont le déclencheur à la mort (tid 8).

**Ce qui a changé**
- Nouveau `src/playsim/doom64/d64_enemy.cpp`, actions natives exportées (déclarées dans
  `doom64base.zs`, utilisables en ZScript et en DECORATE) :
  - `A_D64Explode(damage = 128)` : attaque de zone de Kex, au nom de la cible de l'objet ;
  - `A_D64BarrelExplode(spawntype)` : son de mort, objet d'explosion, attaque de 128.
- `doom64decorations.zs` : `Doom64ExplosiveBarrel` (1001) et `Doom64BarrelExplosion` (objet 90).
  - Comme Kex, le tueur ne devient pas la cible du tonneau (surcharge de `Die`).
  - L'option `sv_barrelrespawn` d'UZDoom est gardée (retour 900 tics, soit 30 s, plus tard).
- `p_interaction.cpp` (`AActor::Die`) : avec `D64LATECALL`, la première image de mort perd 0 ou
  1 tic (Doom : 0 à 3).
- `mapinfo/doom64.txt` : 1001 → `Doom64ExplosiveBarrel` ; `filter/doom64/sndinfo.txt` :
  `world/barrelx` → `SFX_084` (son 52) ; `src/CMakeLists.txt` : nouveau fichier.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité), MAP01, tonneau en (24, −1144) :
  - mort : `BAR1` B (5 ou 4 tics), C, D, puis E 5 tics ; explosion 14 ou 15 tics après le coup, en
    (25, −1143, 89), alpha 0,314, pleine lumière, son `world/barrelx` ; tonneau supprimé 5 tics
    plus tard, explosion après 17 tics ;
  - dégâts au joueur exacts : 59 à 69,7 unités (128 − 69), 37 à 91,9 unités ;
  - cible : aucune après un seul coup mortel ; le joueur s'il a d'abord blessé le tonneau sans le
    tuer ;
  - hasard de la mort sur les 10 tonneaux de MAP01 : 4 ou 5 tics ; Doom II inchangé (2 à 5) ;
  - MAP05 : réaction en chaîne, un tonneau toutes les 14 ou 15 tics ;
  - `sv_barrelrespawn 1` : tonneau invisible et non solide, de retour 30 s plus tard ;
  - transparence mesurée sur une capture (canal bleu) : 0,31. Le rouge et le vert saturent parce
    que l'image est doublée en fin de rendu (étape 2.4b), comme pour les autres images pleine
    lumière.
- 40 cartes sans erreur : 58 tonneaux, comme les données ; plus aucun `ExplosiveBarrel` de Doom.
- Non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition sans erreur ;
  sélecteur sans fenêtre d'assertion.
- Écarts connus :
  - déclencheur à la mort (tonneaux de MAP01, tid 8) : étape 3.15 ;
  - poussée des dégâts : UZDoom pousse de dégâts × 12,5 / masse (plafond 32), Kex de
    dégâts × 25 / masse (joueur borné à ± 16). Elle touche tous les dégâts, pas seulement le
    tonneau : à faire comme Kex dans une étape à part (fonction `ApplyKickback`) ;
  - règle des Lost Souls et Pain Elementals dans l'attaque de zone : avec ces monstres (3.10).

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.6 — Sprites recolorés (04/12/2026)

**Vérifié avant de coder** dans les quatre moteurs (notes Kex, « Palettes des sprites ») :
- **Kex** (`1401825d0`, `14018fe90`) : la palette vient du type de l'objet ; pour p > 0, image
  8 bits : lump `PAL<sprite><p>` (768 octets RVB) à la place des couleurs, transparence gardée ;
  image 4 bits : ligne p de son PLTE ;
- **RE** : palette du type ; **Doom64EX** : mêmes règles, plus une palette par joueur en
  multijoueur ; **DZDoom** : sprites recolorés à l'avance dans ses données (idées seulement) ;
- données : 7 lumps (`PALPOSS1`, `PALSARG1`, `PALTROO1`, `PALBOSS1`, `PALPLAY1`-`3`) ; `PAL…0`
  est exactement la palette des PNG, ce qui confirme le format.

**Ce qui a changé**
- Nouveau `src/gamedata/textures/d64_sprites.cpp` :
  - une source d'image qui relit un PNG à palette (4 ou 8 bits) avec les couleurs de Kex ;
  - au démarrage en mode Doom 64, pour chaque lump `PAL<sprite><n>` (n = 1 à 9) des fichiers
    chargés, un sprite recoloré nommé avec les 3 premières lettres et n : `POS1` (sergent), `SAR1`
    (Spectre), `TRO1` (Nightmare Imp), `BOS1` (Baron), `PLA1`-`PLA3` (bots) ;
  - chaque image vient de la dernière version chargée (un mod peut remplacer les images ou le
    lump `PAL`) ; un nom déjà pris par un sprite n'est pas remplacé ;
  - commande `d64_sprites` : liste des sprites recolorés.
- `src/d_main.cpp` : appel après la table des textures Doom 64, avant les sprites.
- Les classes des monstres utiliseront ces sprites aux étapes 3.10 et 3.11.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- `d64_sprites` : 7 sprites, 46 à 68 images chacun (toutes celles du sprite d'origine).
- Mini-mod de test (scratchpad, jamais commité), captures côte à côte : Zombieman et sergent, Imp
  et Nightmare Imp (violet), Demon et Spectre (brun), Hell Knight et Baron (rouge), joueur et
  bots ; mêmes décalages, transparence intacte.
- Un WAD de test qui remplace `PALPOSS1` recolore bien le sergent (`d64_sprites` l'indique).
- 40 cartes sans erreur ; non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife
  Veteran Edition sans erreur (`d64_sprites` refusé hors Doom 64) ; sélecteur sans fenêtre
  d'assertion.

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.6b — Poussée des dégâts comme Kex (05/12/2026)

Étape à part, relevée au test du tonneau (3.5b) : la poussée des dégâts d'UZDoom est deux fois plus
faible que celle de Kex, et elle touche tous les dégâts.

**Vérifié avant de coder** (notes Kex, « Poussée des dégâts ») :
- **Kex** (`P_DamageMobj` `14015ec10`) : dégâts × 25 / masse, ramenés à des unités entières
  (arrondi vers le bas) ; chute en avant (× 4, vers l'infligeur) une fois sur deux pour une mort
  par moins de 40 de dégâts, plus de 64 unités au-dessus de l'infligeur ; vitesse du joueur
  ensuite bornée à ± 16 sur chaque axe ; rien venant d'un joueur à la tronçonneuse ;
- **RE** : identique ; **Doom64EX** : identique, mais borne de ± 16 pour tous les objets ;
  **DZDoom** : règle de GZDoom sans changement ;
- **UZDoom** : dégâts × 12,5 × recul de l'arme / 100 / masse, au plus 32 ; chute en avant seulement
  sous 10 de poussée et pour un objet qui tombe (fonction ZScript `ApplyKickback`).

**Ce qui a changé**
- `doom64base.zs` : nouvelle fonction `D64ApplyKickback` (règle de Kex) ; le recul de l'arme
  d'UZDoom reste un facteur (100 par défaut, 0 pour la tronçonneuse, comme dans Kex).
- `interaction.zs` : `ApplyKickback` l'appelle pour les objets `D64PHYSICS` (joueur, monstres,
  missiles et décorations Doom 64, et les objets des mods qui ont ce drapeau). Les autres objets
  gardent la règle d'UZDoom.
- Aucun code C++ modifié.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité), vitesse donnée par un coup :
  - joueur (masse 100) : 10 de dégâts → 2 (UZDoom : 1,25) ; 59 → 14 ; 100 → 25 borné à 16 ; à
    30° : (16 ; 12,5), chaque axe borné à part comme dans Kex ;
  - tonneau (masse 100) : 59 → 14 ;
  - objet Doom 64 de masse 400 : 100 → 6 ; 127 → 7 ; 1 000 → 62 (aucune limite pour un monstre) ;
  - chute en avant (masse 100, santé 20, 30 de dégâts, 65 unités au-dessus) : 17 fois + 7 et
    23 fois − 30 sur 40 essais ; à 64 unités au-dessus : 20 fois + 7 sur 20 ;
  - joueur au pistolet : 25 ; à la tronçonneuse : 0 ;
  - le même objet sans `D64PHYSICS` garde la règle d'UZDoom (3,125 et 31,25).
- Vrai tonneau de MAP01 : joueur à 73 unités, 55 de dégâts → vitesse (−4,975 ; −12,010), soit 13
  dans la direction du tonneau vers le joueur, puis friction de Kex (× 0,8203 par tic).
- Doom II : joueur inchangé (100 → 12,5 ; 10 → 1,25).
- 40 cartes sans erreur ; non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife
  Veteran Edition sans erreur ; sélecteur sans fenêtre d'assertion.
- Reste : le télé-écrasement de Kex pousse le corps (débordement à 10 000 de dégâts) ; celui
  d'UZDoom ne pousse pas. Laissé tel quel.

- Test de l'utilisateur : validé (« Test OK »).

### Question : les mods Kex de la communauté marcheront-ils ? (05/12/2026)

Avant la 3.7, l'utilisateur demande si tous les mods faits pour Doom 64 Kex se chargeront dans
UZDoom-64. Réponse (vérifiée dans Kex) : un mod Kex ne contient que des données (PWAD par `-file`,
archives `.kpf` par `-file` ou dans un dossier `mods/`, aucun langage d'acteurs ni de script) ; c'est
donc le but, atteint au fil des phases (macros en phase 4, ciels en 5, menus en 6, musique en 7, `.kpf`
et dossier `mods/` en 8). Détails : `kex/kex-notes.md` (« Mods : chargement ») et `analyses.md` § 7.

L'utilisateur choisit comme mod de test **Doom 64 Reloaded** (`DOOM64RR.wad`, sa copie, hors du
dépôt), et demande d'analyser tout son dossier (`analyses.md` § 7). Ses 61 cartes sont rangées « à
plat » : d'où l'étape 2.7, ajoutée avant la 3.7.

### Étape 2.7 — Cartes « à plat » des mods (05/12/2026)

**Vérifié avant de coder** :
- **Kex** (`14019a670`) : si le lump qui suit `MAPxx` s'appelle `THINGS`, la carte est à plat dans le
  WAD ; ses lumps sont lus par position, de `THINGS` à `MACROS` ; `SCRIPTS` (Doom Builder 64) est
  ignoré. **RE** et **Doom64EX** (`W_CacheMapLump`) : cartes imbriquées seulement. **DZDoom** :
  cartes converties en UDMF (sans objet).
- Premier essai : arrêt au chargement du `MAPINFO` du mod, « Bad numeric constant "08" »
  (`levelnum = 08`). UZDoom lit un nombre qui commence par 0 en octal ; Kex (`1401565c0`) le lit en
  décimal (`atoi`), en hexadécimal seulement après `0x`.

**Ce qui a changé**
- `src/p_openmap.cpp` : en mode Doom 64, une carte à plat garde `LEAFS`, `LIGHTS` et `MACROS` (comme
  une carte imbriquée) et passe le lump `SCRIPTS` ; elle est alors chargée au format Doom 64.
- `src/gamedata/g_mapinfo.cpp` : en mode Doom 64, les nombres des `MAPINFO` sont lus sans octal
  (`FScanner::SetNoOctals`), comme Kex.
- Rien ne change pour les autres jeux. Les lumps de carte à plat ne sont pas pris pour des images
  (vérifié dans la console) : `texturemanager.cpp` n'a pas eu besoin d'être modifié.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Avec `DOOM64RR.wad` : `d64_maps` ouvre ses 61 cartes au format Doom 64 ; les 61 se chargent à la
  suite sans erreur ; `d64_textures` : 1 654 textures, aucune manquante, premier interrupteur 448
  (`SWXHDA`) ; `d64_sprites` : `POS1` vient du `PALPOSS1` du mod ; captures de MAP02, MAP05 et MAP17
  (géométrie, textures, couleurs et sprites RVBA du mod).
- Textes du mod sans modifier les fichiers du jeu : `-file DOOM64RR.wad "...\kpf\Doom64"
  RR_ESPANOL.wad` → 647 textes anglais, menus en espagnol, noms de cartes du `MAPINFO` espagnol.
- Encore absent, comme prévu : macros, ciels, musique, monstres Doom 64, BLOCKMAP de la carte.
- 40 cartes de l'IWAD sans erreur ; non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife
  Veteran Edition sans erreur ; sélecteur sans fenêtre d'assertion.

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.7a — Santé, armures, munitions et sac (05/12/2026)

La 3.7 est découpée : 3.7a (cette étape) pour la santé, les armures, la mégasphère, les munitions et
le sac ; 3.7b pour les bonus de pouvoir (invulnérabilité, furie, invisibilité, combinaison, carte,
visière), qui ont des effets à l'écran à vérifier à part.

**Vérifié avant de coder** (notes Kex, « Ramassage ») :
- **Kex** (`14015de30`, table des objets `1403e9540`) : mêmes quantités et règles que Doom, sauf les
  bonus de santé et d'armure (+2) ; messages de `Doom64.kpf` ; message du medikit selon la santé
  d'avant (sous 25) ; munitions × 2 en difficultés 0 et 4 ; sons 24 (objets) et 78 (supercharge,
  mégasphère) ; frames de la table ; aucun objet ne tombe ;
- **RE** et **Doom64EX** : mêmes règles, sauf le message du medikit (santé d'après) ;
- **DZDoom** : classes dérivées des objets de GZDoom (idées seulement).

**Ce qui a changé**
- Nouveau `doom64items.zs` : 17 classes `Doom64…` (stimpack, medikit, bonus de santé, supercharge,
  armures verte et bleue, bonus d'armure, mégasphère, munitions, sac), dérivées des objets de Doom :
  bonus +2, frames de Kex, messages `$p_got_…`, « 8 cartouches » quand la difficulté double les
  munitions, sans gravité, avec `D64PHYSICS` et `D64LATECALL`. Les munitions restent celles de Doom,
  utilisées par les armes provisoires jusqu'aux étapes 3.13 et 3.14.
- `mapinfo/doom64.txt` : les numéros de ces objets donnent les classes Doom 64.
- `filter/doom64/sndinfo.txt` : sons de ramassage (24, 78, 90 pour les armes).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité), en difficultés 1 et 0 :
  - bonus de santé 150 → 152, 199 → 200 ; bonus d'armure 0 → 2 (verte), 100 → 102, 200 → 200 ;
  - medikit 10 → 35 et 24 → 49 avec « dont vous avez VRAIMENT besoin », 25 → 50 avec le message
    normal ; stimpack refusé à 100 ;
  - supercharge 100 → 200 ; mégasphère : santé 200 et armure bleue 200 ; armure verte refusée à
    100, armure bleue 100 → 200 ;
  - chargeur 10 (20 en difficulté 0), chargeur lâché 5 (10), boîte 50, cartouches 4 avec « 4
    cartouches » (8 et « 8 cartouches » en difficulté 0), roquettes 1 et 5, cellules 20 et 100 ;
    chargeur refusé à 200 ; sac : maximums 400/100/100/600 et une recharge de chaque, puis la
    recharge seule au second ;
  - animation du bonus de santé : `BON1` A, B, C, D, 3 tics chacune ;
  - sons : `misc/i_pkup` = `SFX_056`, `misc/p_pkup` = `SFX_110`.
- 40 cartes de l'IWAD et 61 cartes de DOOM64RR sans erreur ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition sans erreur ; sélecteur sans fenêtre
  d'assertion.

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.7b — Bonus de pouvoir (05/12/2026)

**Vérifié avant de coder** (notes Kex, « Bonus de pouvoir ») :
- **Kex** (`14015de30`, pensée du joueur `14017f4c0`, lumière `140160b30`) : invulnérabilité 900
  tics, invisibilité 1800 (joueur à l'alpha 127, opaque une période de 8 tics sur deux pendant les 61
  derniers), combinaison 1800, visière 3600 (facteur de lumière 300 pour le joueur local ; lumière =
  plus grand du facteur et du réglage, plus 100 ; après la fin, − 4 par tic), furie (santé 100,
  poing, compteur 90 → 1 pour le voile rouge), carte refusée si déjà connue ;
- **RE** : mêmes durées ; invisibilité par le drapeau d'ombre, visière plus faible (plus grand de
  réglage + 100 et du facteur) qui baisse pendant les 120 derniers tics ; **Doom64EX** : comme RE ;
  **DZDoom** : classes dérivées de GZDoom, sphère d'invisibilité à l'alpha 176, ombre à l'alpha 127 ;
- les voiles d'écran (invulnérabilité blanche, furie rouge, combinaison verte) font partie des flashs
  additifs de Kex, avec ceux des dégâts et des ramassages : étape à part, 3.7c.

**Ce qui a changé**
- `doom64items.zs` : 6 objets (`Doom64InvulnerabilitySphere`, `Doom64Berserk`, `Doom64BlurSphere`,
  `Doom64RadSuit`, `Doom64Allmap`, `Doom64Infrared`) avec les durées, frames, messages et sons de
  Kex, sans les couleurs d'écran de Doom ; `Doom64PowerInvisibility` (alpha 127 et clignotement),
  `Doom64PowerStrength` (sans voile rouge pour l'instant), `Doom64PowerLightAmp` et
  `Doom64LightAmpFade` (facteur 300, puis − 4 par tic).
- `d64_colors.cpp` : fonction `D64SetInfraredFactor` (exportée) ; la lumière des cartes Doom 64 prend
  le plus grand du facteur et du réglage `d64_brightness`, plus 100 ; facteur remis à 0 au début
  d'une carte.
- `mapinfo/doom64.txt` : les numéros de ces objets donnent les classes Doom 64.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité) : invulnérabilité 900, combinaison 1800, invisibilité
  1800 (alpha 0,498, ombre) ; furie : santé 30 → 100, 150 inchangée, poing choisi ; seconde carte
  refusée ; invisibilité sur ses 70 derniers tics : opaque de 55 à 48, de 39 à 32, de 23 à 16 et de
  7 à 1, comme Kex, puis ombre retirée ; visière : couleur du sol de MAP01 (76, 72, 60) → (208, 196,
  164), puis − 4 par tic une fois finie, jusqu'à revenir à (76, 72, 60).
- 40 cartes de l'IWAD et 61 cartes de DOOM64RR sans erreur ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition sans erreur ; sélecteur sans fenêtre
  d'assertion.
- Reste : les voiles d'écran (3.7c) ; alpha de l'arme du joueur invisible (fonction de Kex à trouver,
  3.13) ; la visière ne retombe pas sur la carte suivante (le facteur repart de 0 à chaque carte).

- Test de l'utilisateur : validé (« Test OK »).

### Étape 3.7c — Flashs d'écran de Kex (05/12/2026)

**Vérifié avant de coder** (notes Kex, « Flashs d'écran ») :
- **Kex** (`140197240`) : une couleur ajoutée à chaque pixel de la vue 3D par le shader de la scène,
  la première qui s'applique : invulnérabilité (gris 128, clignotant sur les 61 derniers tics), BFG
  (vert), dégâts ou furie (rouge, le plus grand ; dégâts × 2 jusqu'à 100, furie 90 → 1 au plus 32),
  combinaison (0, 32, 4, clignotante), ramassages (+ 4 par objet ; (10n, 10n, n)) ;
- **RE** (`ST_UpdateFlash`) : même ordre, rouge ≤ 144, ramassages arrondis autrement ;
  **Doom64EX** : valeurs de Kex, plus un mode de superposition ; **DZDoom** : flashs de GZDoom en
  mode additif (idées seulement) ;
- **UZDoom** : voiles mélangés (rouge, or) et couleurs des bonus de pouvoir (`V_DrawBlend`).

**Ce qui a changé**
- `doom64base.zs` : `PlayerPawn.D64FlashColor` calcule la couleur de Kex.
- `d64_colors.cpp` : `D64_DrawFlash` l'ajoute à toute la vue (couche additive), avant la luminosité
  d'écran de la 2.4b, qui l'éclaircit aussi comme dans Kex (`d_main.cpp`).
- Pour les joueurs `D64PHYSICS` seulement : compteur de dégâts × 2 (`p_interaction.cpp`), + 4 par
  ramassage (`inventory.zs`), sans les voiles de ramassage et de douleur d'UZDoom (`v_blend.cpp`) ;
  `Doom64PowerStrength` compte de 90 à 1.
- Le vert du BFG viendra avec le BFG (3.14).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité), tic par tic : 10 de dégâts → compteur 20, rouge 19,
  18… 0 ; un ramassage → (10, 10, 1) pendant 4 tics, trois → (20, 20, 2) ; furie : rouge 32 jusqu'à
  ce que le compteur passe sous 32, puis 31… 2, puis 0 ; combinaison et invulnérabilité sur leurs 66
  derniers tics : couleur jusqu'à 56, rien de 55 à 48, couleur de 47 à 40, etc., rien de 7 à 1.
- Captures : furie et dégâts + 64 et + 76 sur le rouge, combinaison + 64 sur le vert et + 8 sur le
  bleu (couleur × 2 par la luminosité d'écran) ; invulnérabilité : vue presque blanche.
- Doom II : compteur de dégâts et voile rouge d'UZDoom inchangés.
- 40 cartes de l'IWAD et 61 cartes de DOOM64RR sans erreur ; non-régression : Doom, Doom II,
  Heretic, Hexen, Strife et Strife Veteran Edition sans erreur ; sélecteur sans fenêtre
  d'assertion.
- Remarque : la configuration des tests automatiques avait gardé `d64_displaybrightness 2` depuis la
  2.4b ; remise à 1 (valeur par défaut) pour ces captures.

**Correction après le test de l'utilisateur (06/12/2026)**
- Constat (captures dans les deux moteurs, même endroit) : avec l'invulnérabilité, UZDoom-64 donnait
  un écran entièrement blanc ; Kex une vue délavée, grisée, mais lisible.
- Cause, vérifiée dans Kex : la luminosité d'écran de la 2.4b (`14018a490`) n'est dessinée que si le
  compteur d'invulnérabilité du joueur est sous 62 avec le bit 8 à 0, donc jamais pendant le flash
  blanc. Kex montre alors la scène + gris 128, sans la doubler.
- Correction : `PlayerPawn.D64InvulnerabilityFlash` (`doom64base.zs`), utilisée par
  `D64FlashColor` et par `D64_DrawDisplayBrightness`, qui ne dessine plus sa couche pendant ce flash
  (`d64_colors.cpp`, `d_main.cpp`).
- Résultats : sol sombre de MAP01 ≈ (137, 134, 131) au lieu de 255 ; pendant les clignotements de fin
  (compteur 55 à 48), image normale, doublée, sans flash ; furie, combinaison, dégâts inchangés.
  40 cartes, 61 cartes de DOOM64RR, 5 jeux et sélecteur sans erreur.

- Test de l'utilisateur : validé (captures de l'invulnérabilité dans les deux moteurs, au même endroit : même vue délavée ; la différence de netteté vient du filtre 3 points de Kex, prévu en phase 5).

### Avant la 3.8 — Compatibilité avec les mods UZDoom : DOOM 64 CE et Unseen Evil (06/12/2026)

**Question de l'utilisateur** : DOOM 64 CE et Doom 64: Unseen Evil (mods UZDoom/GZDoom en ZScript)
serviraient-ils au projet ? Il les a téléchargés (`D:\UZDOOM64\DOOM64.CE-4.0.0`,
`D:\UZDOOM64\D64UnseenEvil-v1.0.3`).

**Règle de référence rappelée par l'utilisateur** : le moteur Doom 64 Kex est **la** référence du
portage. RE aide à lire Kex ; EX et DZDoom sont des appuis ; les mods ne sont pas des références.
La règle est notée en tête de `specs.md` et dans la mémoire du projet.

**Réponse** : ils servent comme **tests de compatibilité**, pas comme références. L'analyse en
lecture seule (`analyses.md` § 8) a trouvé deux régressions par rapport à UZDoom officiel :
- **DOOM 64 CE ne démarrait plus** (depuis l'étape 1.1) :
  - l'IWADINFO de son ipk3 s'appelle « DOOM 64 », comme notre entrée ;
  - UZDoom garde alors l'entrée du moteur (`CheckIWADInfo`, `d_iwad.cpp`), et l'ipk3 devenait notre
    Doom 64 Kex (kpf et DLS exigés, dépendance vers son `DOOM64.IWAD` perdue).
- **Unseen Evil ne démarrait plus** (depuis l'étape 3.7a) : sa classe `Doom64ArmorBonus` existait
  déjà dans `uzdoom.pk3`, d'où l'erreur fatale « Class name … already exists ».

**Choix de l'utilisateur** : nom « DOOM 64 (Kex) » ; classes Doom 64 compilées en mode Doom 64 seulement.

**Ce qui a changé**
- `wadsrc_extra/static/iwadinfo.txt` : entrée renommée « DOOM 64 (Kex) » (nom et ordre du sélecteur).
- Les cinq fichiers de classes (`doom64base`, `doom64player`, `doom64decorations`, `doom64markers`,
  `doom64items`) passent dans `wadsrc/static/filter/doom64/zscript/actors/doom64/`.
  - Ils sont inclus par un second script du moteur, `filter/doom64/zscript.zs`.
  - Les fichiers d'un filtre sont placés après les autres : ce script est compilé après `zscript.txt`,
    avec les droits du moteur, et seulement pour l'IWAD Doom 64 (filtre `doom64` de
    `Autoname = "doom64.kex"`).
- Nouveau `zscript/actors/doom64/doom64shared.zs`, pour tous les jeux, sans nommer de classe Doom 64 :
  - actions natives, poussée des dégâts, flashs de `PlayerPawn` ;
  - nouveau virtuel `Inventory.D64RedFlash`, que `Doom64PowerStrength` redéfinit pour le rouge de la
    furie ;
  - `A_D64BarrelExplode` ne fait plus apparaître d'objet par défaut ; le tonneau Doom 64 passe
    `Doom64BarrelExplosion`.
  - Une extension (`extend class`) doit rester dans le même script que la classe étendue ; le code C++
    appelle `D64FlashColor` pour tout joueur `D64PHYSICS`.
- README : « DOOM 64 (Kex) » dans le sélecteur. Provenance, analyses et specs mises à jour.

**Résultats**
- Compilation : 0 erreur, 0 avertissement ; `uzdoom.pk3` contient le filtre.
- Doom 64 (Kex), MAP01 : mêmes messages qu'avant (21 avertissements, 10 erreurs de menu déjà connues).
  - Furie : rouge 32 puis 29, 28… avec le compteur, comme à la 3.7c.
  - Tonneau : explosion `Doom64BarrelExplosion`, 55 de dégâts au joueur, comme à la 3.5b.
- **DOOM 64 CE** : démarre avec notre build et charge MAP01 « Staging Area » (capture) ; seul message,
  `i_discordrpc` inconnu, qui vient de l'amont (cvar retirée dans `trunk`).
  - Le `DOOM64.IWAD` du test a été produit par un script privé qui applique le patch BPS de CE au WAD
    de Steam, sans exécuter les outils du mod. Il reste dans le scratchpad.
- **Unseen Evil** + DOOM2.WAD : démarre, MAP01 (capture). Ses 4 erreurs non bloquantes viennent de
  fichiers manquants du mod (brightmaps, matériaux).
- Sélecteur : « DOOM 64 (Kex) » et le « DOOM 64 » de CE côte à côte, sans fenêtre d'erreur.
- 40 cartes de l'IWAD (classes Doom 64 présentes) et 61 cartes de DOOM64RR sans erreur.
- Non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition sans erreur.
- Script privé `check_mod_names.py` : aucune collision fatale.
  - Il reste `Doom64ArmorBonus`, qui ne compte qu'en mode Doom 64, où Unseen Evil ne se joue pas.
  - À relancer à chaque étape qui ajoute des noms globaux.
- Remarque : le dernier jeu choisi dans le sélecteur est retenu par son nom (`defaultiwad`). Après le
  renommage, le sélecteur ne présélectionne donc plus Doom 64 une première fois.

- Test de l'utilisateur : validé (« Test OK », 06/12/2026).

### Étape 3.8 — Clés, verrous et artefacts (06/12/2026)

**Vérifié avant de coder**, d'abord dans **Kex** (notes Kex, « Clés, verrous et artefacts ») :
- **Kex** :
  - fonctions : ramassage `14015de30`, verrous `14017a910`, interrupteurs d'artefact `1401624f0` ;
  - états lus dans la table de l'exécutable : clés en A puis A en pleine lumière, 5 tics chacune ;
    artefacts ABCDEDCB en pleine lumière, 4 tics ;
  - clé déjà possédée : ramassée sans message ; nouvelle clé : flash mis à 4 puis + 4 ;
  - artefacts : toujours ramassés, message par type avec ceux du 2e et du 3e croisés, son 24 ;
  - interrupteurs 90-92 : bon artefact testé, sinon `$p_need_artifact` sans son ; sinon la ligne de
    tag + 1 est jouée.
- **RE** : artefacts refusés si possédés ; message selon le nombre d'artefacts ; 90-92 ne testent
  que le premier artefact (bogue) et jouent « oof ».
- **Doom64EX** : comme Kex (message par type, bon artefact).
- **DZDoom** : idées seulement.

**Ce qui a changé**
- Nouveau `filter/doom64/zscript/actors/doom64/doom64keys.zs` (mode Doom 64 seulement) :
  - six clés `Doom64…` dérivées de celles de Doom, avec leur nom en `Species` : les verrous
    d'UZDoom (LOCKDEFS, ACS) les acceptent aussi ;
  - un mixin `Doom64KeyPickup` pour le ramassage de Kex ;
  - `Doom64Artifact` et ses trois artefacts, gardés toute la partie.
- `mapinfo/doom64.txt` : numéros 5, 6, 13, 38-40 et 1042-1044 vers ces classes. Les artefacts ne
  sont plus des objets inconnus, et la clé de MAP12 ne disparaît plus une image sur deux.
- `d64_specials.cpp` : les clés sont reconnues par classe ou par `Species` ; nouveaux interrupteurs
  d'artefact 90, 91 et 92.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité) :
  - nouvelle clé bleue : message, flash 0 → 8 ; la même clé ensuite : pas de message, + 4 ;
  - crâne rouge : flash remis à 8 ;
  - artefact 2 : texte de l'artefact 3, deux fois (même déjà possédé) ; artefacts 1 et 3 : leurs
    textes de Kex ;
  - verrous d'UZDoom 129 / 4 / 2 acceptés, 1 refusé, comme attendu ;
  - animations conformes aux états de Kex.
- MAP01, porte bleue (ligne 131) : sans clé, « Une clé bleue est nécessaire. » et « oof » ; avec le
  crâne bleu, la porte s'ouvre.
- MAP39 :
  - sans artefact, ligne 1612 : « Vous ne possédez pas l'aptitude pour l'activer. », sans son ;
  - avec l'artefact 2 : 1612 refusée, 1628 lance la ligne 1718 (sols de tag 17) ;
  - avec l'artefact 1 : 1612 lance 1703, et les sols de tag 15 descendent à 0 et −16.
- 40 cartes : mêmes objets qu'avant (7 794), mêmes clés ; les 5 artefacts ont leur classe.
- 61 cartes de DOOM64RR sans erreur.
- Non-régression : Doom, Doom II, Heretic, Hexen, Strife, Strife Veteran Edition ; DOOM 64 CE et
  Unseen Evil démarrent ; sélecteur sans fenêtre d'erreur ; `check_mod_names.py` sans collision
  fatale.
- Reste pour la phase 6 : clignotement de la clé manquante dans l'interface ; lignes de messages à
  part de Kex (artefacts, objet secret).

- Test de l'utilisateur : validé (« tout semble oki pour l'instant », 06/12/2026).

### Étape 3.9 — IA des monstres : vérification et découpage (06/12/2026)

**Vérifié d'abord dans Kex** (notes Kex, « IA des monstres et tirs instantanés ») :
- fonctions relues :
  - `A_Look`, `A_Chase`, `A_FaceTarget`, `P_LookForPlayers`, `P_CheckMeleeRange`, `P_Move`,
    `P_TryWalk`, `P_NewChaseDir` ;
  - la passe de vue du tic de jeu ;
  - `A_PosAttack`, `P_LineAttack`, `PTR_ShootTraverse`, `P_SpawnPuff`, `P_SpawnBlood`, `A_Pain` ;
- `A_Scream`, `A_XScream` et `A_Fall`, absents de l'export, ont été décodés à la main ;
- tables lues dans l'exécutable : états, objets (sons dans la numérotation de Kex), directions,
  volumes.

Kex suit RE, sauf trois points : les côtés `BLANK` sans puff, les petites gouttes de sang seulement
sous 9 de dégâts, et la vue libre du joueur. Doom64EX fait viser les monstres ; DZDoom garde l'IA de
GZDoom. Aucun de ces deux n'est retenu.

**Découpage** :
- **3.9a** : IA et Zombieman ;
- **3.9b** : Imp, avec sa boule de feu et l'impact mis en attente jusqu'à la fin du tic ;
- **3.9c** : Demon.

### Étape 3.9a — IA de Kex, tirs instantanés et Zombieman (06/12/2026)

**Ce qui a changé**
- **Passe de vue** (`d64_enemy.cpp`, appelée par `P_Ticker` avant `RunThinkers`) :
  - pour les monstres `D64LATECALL` vivants, au dernier tic de leur état ;
  - le résultat est gardé dans le drapeau interne `MF9_D64SEETARGET`.
- **Natifs exportés** (`doom64shared.zs`, utilisables par tous les jeux) :
  - `A_D64Look`, `A_D64Chase` et `A_D64FaceTarget`, avec la vue, la mêlée, le missile et la marche
    de Kex ;
  - `A_D64PosAttack`, sur le nouveau `D64_LineAttack` : le parcours de Kex, avec sa fenêtre ± 0,75
    qui se resserre, ses lignes « tir », son puff et ses 3 gouttes de sang.
- **En ZScript** : `A_D64Scream` et `A_D64Fall`.
- **`Doom64Monster`** : seuil de changement de cible 90, sang `Doom64Blood`, objets lâchés à la
  mort, au sol. Le joueur saigne aussi `Doom64Blood`.
- **Nouveau `doom64monsters1.zs`** : `Doom64ZombieMan` (3004), `Doom64BulletPuff`, `Doom64Blood`.
- **Sons** dans `filter/doom64/sndinfo.txt` (facteurs de volume de Kex) : vue, attaque, douleur,
  mort, activité, gibs.
- **`Doom64BlankSides`** : le chargeur garde les côtés qui ont `BLANK`, une information que le rendu
  perd en partie.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad, jamais commité), MAP01 :
  - **Réveil** : le Zombieman prend le joueur pour cible au tic 15 sans le voir, la passe de vue le
    voit au tic 24, et il se réveille au tic 25 avec son son de vue. Il marche ensuite de 8 unités
    par appel.
  - **Tir** : derrière une marche de 64 unités, le tir passe au-dessus et touche le joueur (− 9, puis
    − 12), avec 3 gouttes de sang au milieu de sa partie visible. Les tirs manqués laissent un puff
    sur le mur du fond, à la hauteur du tir.
  - **Douleur, mort, lâcher** :
    - la douleur est suivie d'une riposte ;
    - à la mort, le chargeur tombe aussitôt, au sol (z = 64), sans tomber ensuite ;
    - le corps ne bloque plus à l'image J ;
    - au-delà de 100 de dégâts, état XDeath.
  - **Porte manuelle** (lignes 54 / 55) : le Zombieman bloqué l'ouvre (sol 64 → 4, plafond 64 →
    124) et passe.
- 4 cartes jouées pendant 900 tics, joueur invulnérable : aucune erreur.
- 40 cartes : mêmes 7 794 objets, dont les 90 Zombiemen. 61 cartes de DOOM64RR sans erreur.
- Non-régression : Doom, Doom II, Heretic, Hexen, Strife et Strife Veteran Edition sans erreur.
  DOOM 64 CE et Unseen Evil démarrent, le sélecteur s'ouvre sans fenêtre d'erreur, et
  `check_mod_names.py` ne trouve aucune collision.
- **Écarts restants** :
  - la vue passe par le test d'UZDoom et non par le REJECT et le BSP de Kex ;
  - le hasard d'UZDoom remplace la table de Kex (étape 3.16) ;
  - les armes d'UZDoom ne font encore qu'une goutte de sang (armes Doom 64 en 3.13) ;
  - les déclencheurs à la mort viendront en 3.15 ;
  - l'Imp et le Demon restent provisoires (3.9b, 3.9c).

- Test de l'utilisateur : validé (« Test OK », 06/12/2026).

### Étape 3.9b — Imp, missiles des monstres et impact en fin de tic (06/12/2026)

**Règle rappelée par l'utilisateur** : à chaque étape, vérifier d'abord Kex et, dans le même temps,
DOOM64-RE, Doom64EX et DZDoom, puis montrer la comparaison. Kex décide.

**Vérifié dans les quatre moteurs** (notes Kex, « Imp, missiles des monstres et impact en fin de
tic », avec le tableau comparatif) :
- **Kex** : griffe `14015b6e0`, attaque de missile `14015b750` / `14015ab10`, `P_SpawnMissile`
  `1401639d0`, impact mis de côté par les mouvements (`1401538f0`, `140153bb0`) et joué en fin de tic
  (`140162d00`, `140162bb0`).
- **RE** : identique, sauf le son de départ, joué par l'Imp.
- **Doom64EX** : la griffe ne tourne pas l'Imp ; l'impact est appelé juste après le mouvement de
  l'objet.
- **DZDoom** : mêmes états et dégâts en DECORATE, avec l'impact immédiat de GZDoom (données GEC :
  idées seulement).

**Ce qui a changé**
- **Moteur** : un missile `D64LATECALL` qui touche pendant son mouvement est mis en attente
  (`D64_DeferMissileImpact`, drapeau interne `MF9_D64LATEIMPACT`).
  - Points d'accroche dans `P_XYMovement`, au sol et au plafond de `P_ZMovement` ; arrêt du tic dans
    `AActor::Tick`.
  - Pas de dégâts au contact dans `PIT_CheckThing`.
  - En fin de tic : dégâts à l'objet touché, puis explosion avec tics − 0 ou 1
    (`D64_ExplodeMissile`).
  - Contre une ligne à une face au milieu `BLANK`, le missile disparaît. `Doom64BlankSides` garde
    maintenant les trois textures séparément.
- **Natifs exportés** : `A_D64MeleeAttack` (griffe, morsure, coups) et `A_D64MissileAttack`
  (hauteur, décalage, angle, visée), sur `D64_SpawnMissile` (`P_SpawnMissile` de Kex).
- **`Doom64Missile`** : `+BLOODLESSIMPACT`, pas de sang d'UZDoom sur les murs.
- **`Doom64Imp` (3001) et `Doom64ImpBall`**, avec leurs sons (facteurs de volume de Kex).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), MAP01 :
  - **Boule de feu** :
    - elle part 64 unités au-dessus des pieds de l'Imp, vitesse 10, et monte de 1,23 par tic vers le
      milieu du joueur ;
    - au contact, elle s'arrête : dégâts (−9) et explosion en fin de tic, images D à I d'un tic ;
    - contre un mur, elle explose sans dégâts, sans décompte au tic du choc.
  - **Griffe** : −3 puis −24 ; le joueur est repoussé, l'Imp le poursuit.
- 40 cartes : mêmes 7 794 objets, dont les 206 Imps ; 61 cartes de DOOM64RR ; 4 cartes jouées 900
  tics sans erreur.
- Non-régression : les 5 jeux pendant 300 tics, avec leurs propres missiles ; DOOM 64 CE et Unseen
  Evil ; sélecteur ; aucune collision de noms.
- **Écart restant** : le mouvement d'UZDoom avance par pas de « rayon − 1 » (5 unités pour la boule),
  Kex par pas de 16 au plus. Au choc, la boule peut être 5 unités plus loin que dans Kex. Ce point
  est à reprendre avec les collisions (étape BLOCKMAP).

- Test de l'utilisateur : validé (« Test OK », 06/12/2026).

### Étape 3.9c — Demon et option `-fast` (07/12/2026)

**Question de l'utilisateur** : faut-il aussi comparer DOOM 64 CE et Doom 64: Unseen Evil à chaque
étape, avec Kex, RE, EX et DZDoom ?

**Réponse** : oui, en deux colonnes « indicatives », lues en mémoire sans rien exécuter ni copier
(pas de licence pour leur code).
- Elles ne décident jamais : Kex reste la référence.
- CE est un bon point de contrôle. Il suit souvent DZDoom ou Doom, et ses écarts montrent ce qu'il
  faut vérifier dans Kex. Ici : images d'attente A et B, morsure de Doom (4 à 40), image G de la
  morsure non accélérée.
- Unseen Evil adapte Doom 64 aux cartes de Doom II (Demon de 30 × 56) : ses écarts sont voulus et
  le comparer apporte peu.
- Noté dans la mémoire du projet.

**Vérifié dans les six sources** (notes Kex, « Demon et mode rapide `-fast` », avec le tableau) :
- **Kex** : table des objets et des états (44 à 64), `A_SargAttack` `14015b780` (4 à 32, sans son),
  `-fast` dans `P_SetMobjState` `140162af0`, l'avance des états du tic (`1401629e0`),
  `P_SpawnMobj` `140162e70` et `A_Chase`. L'action `14015c7d0` notée au plan pour l'état 65 est celle
  du Spectre (fondu, étape 3.10), pas du Demon.
- **RE** : mêmes états et dégâts. Pas de mode rapide sur N64 ; l'ajout GEC « nightmare » change la
  morsure (4 tics) et la vitesse (17).
- **Doom64EX** : mêmes états et dégâts. `-fast` (ou nightmare) divise aussi les états d'attente et
  ne touche pas aux états de 1 tic ; temps de réaction à 0 seulement en nightmare.
- **DZDoom** : attente sur A et B, morsure 4 à 32 à portée 60, pas de mode rapide (données GEC :
  idées seulement).
- **CE et Unseen Evil** (indicatif) : voir plus haut.

**Ce qui a changé**
- **`Doom64Demon` (3002)** dans `doom64monsters1.zs` :
  - états de Kex ; attente sur B et D ;
  - morsure `A_D64MeleeAttack(4)` ;
  - chute sans rien lâcher à l'image L ;
  - états de course, de morsure et de douleur `Fast`. Pour ces durées paires, le calcul d'UZDoom
    (tics − tics / 2) donne celui de Kex (tics / 2, au moins 1).
- **Sons** (`filter/doom64/sndinfo.txt`, facteurs de volume de Kex) :
  - `doom64/demon/sight`, `melee`, `death` ;
  - `doom64/monster/pain2` et `doom64/monster/active`, partagés avec les autres gros monstres.
- **`-fast`** (`p_mobj.cpp`) : les monstres `D64LATECALL` démarrent sans temps de réaction, comme
  dans Kex. UZDoom ne le fait qu'avec l'option « réaction instantanée ».
- Le reste de `-fast` était déjà en place :
  - `A_D64Chase` (3.9a) ;
  - vitesses rapides des missiles (`FastSpeed`, 3.9b).
- Reste pour l'étape des difficultés : la difficulté nightmare cachée de Kex, qui ne change que
  `A_Chase`.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), MAP01. Le joueur est placé sous la plateforme de départ, haute de
  64 : aucun monstre ne peut y monter, ni le Demon ni l'Imp.
  - **Mode normal** :
    - temps de réaction 8 ; réveil à la passe de vue ;
    - attente B puis D, 8 tics chacune ;
    - course de 2 tics par état ;
    - son 37, puis E 8, F 8, G 8 : morsure de −4 au début de G.
  - **Avec `-fast`** :
    - temps de réaction 0 ; course de 1 tic ;
    - morsure E 4, F 4, G 4 : −24, puis −28 ;
    - morsure ratée quand le joueur repoussé est à plus de 80 ;
    - douleur H 1 + 1 (2 + 2 sans `-fast`).
  - **Mort** (non accélérée) : I 8, J 8 avec le cri, K 4, L 4 où le corps cesse de bloquer, M 4, N.
- 40 cartes : mêmes 7 793 objets, dont les 44 Demons, tous en `Doom64Demon`. 61 cartes de
  DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms (95 classes Doom 64).

- Test de l'utilisateur : validé (« Test OK », 07/12/2026).

### Étape 3.10 — Six monstres : vérification et découpage (07/12/2026)

**Lu dans les tables de Kex** (`kexmobj.py` du scratchpad : fiches et suites d'états avec leurs
actions) : Sergent (9), Spectre (58), Nightmare Imp (3007), Cacodemon (3005), Lost Soul (3006),
Pain Elemental (71), avec 25 états à action. C'est trop pour une étape ; découpage :
- **3.10a** : les variantes de monstres déjà faits. Le Sergent (tir à trois plombs), le Nightmare
  Imp (l'Imp plus rapide, translucide, avec sa boule) et le Spectre (le Demon avec ses fondus).
- **3.10b** : les monstres volants. Le Cacodemon (vol, boule), le Lost Soul (charge) et le Pain
  Elemental (âmes lancées, mort qui s'efface).

### Étape 3.10a — Sergent, Nightmare Imp et Spectre (07/12/2026)

**Vérifié dans les six sources** (notes Kex, « Sergent, Nightmare Imp et Spectre », avec le
tableau) :
- **Kex** :
  - `A_SPosAttack` `14015b430` : son 2, 3 plombs de 3 à 15 ;
  - le Sergent lâche un fusil (`P_KillMobj` `14015ea20`) ;
  - attaque de missile `14015ab10` : la boule du Nightmare Imp, type 30, à 64 ;
  - fondus du Spectre `14015c7d0` / `14015c7e0`, absents de l'export Ghidra et décodés à la main :
    ils appellent `140164140`, qui crée un fondu `kexDoomThinkerMobjFade` (tic en `140164040`).
- **RE** : mêmes valeurs. Le fondu sortant ne part que d'un Spectre opaque et pose `SHADOW` ; le
  fondu entrant repart de 48.
- **Doom64EX** : fondus comme Kex ; les plombs du Sergent sont visés en hauteur ; la boule du
  Nightmare Imp passe à 35 avec `-fast`.
- **DZDoom** : boule à 40 avec `-fast`, Nightmare Imp sans `SHADOW`, fondus de GZDoom (idées
  seulement).
- **CE et Unseen Evil** (indicatif) : Nightmare Imp sans `SHADOW`. Leur Spectre est opaque en
  attente, comme dans Kex, puis devient plus transparent (0,19 ou 0,2) avec leurs propres fondus.

**Ce qui a changé**
- **`A_D64SPosAttack`** (`d64_enemy.cpp`) : le tir du Sergent de Kex.
- **`A_D64Fade(amount, alpha)`** et la classe **`Doom64MobjFade`** (`doom64shared.zs`, utilisables
  dans tous les jeux) : le fondu de Kex.
  - Il agit sur l'opacité sur 255, au pas donné, chaque tic.
  - Un objet effacé jusqu'à 0 est retiré.
  - Chaque appel crée son propre fondu, comme dans Kex.
- **`doom64monsters2.zs`** (classes du mode Doom 64) :
  - `Doom64ShotgunGuy` (9, sprites `POS1`) ;
  - `Doom64NightmareImp` (3007, `TRO1`, opacité 180, `SHADOW`) et `Doom64NightmareImpBall` ;
  - `Doom64Spectre` (58, `SAR1`, dérivé de `Doom64Demon`).
- Son du fusil du Sergent ; numéros 9, 58 et 3007.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), MAP01, sous la plateforme de départ :
  - **Sergent** : E 10, F 10 avec les trois plombs (un touche : −3 et 3 gouttes ; deux puffs sur
    le mur derrière le joueur), E 10. Il lâche un fusil à sa mort.
  - **Nightmare Imp** : opacité 180, pas de 16. Boule à 20 (opacité 100), aussi avec `-fast`.
    Temps de réaction 0 avec `-fast`.
  - **Spectre** :
    - opaque en attente (B, D) ;
    - au réveil, −8 par tic jusqu'à 48 (26 tics) ;
    - morsure lancée à 48 : rien ne change ;
    - à sa mort, +8 par tic jusqu'à 255 ;
    - une douleur pendant le fondu ajoute un second fondu (−16 par tic), comme dans Kex.
- 40 cartes : mêmes 7 793 objets, dont 243 Sergents, 228 Nightmare Imps et 54 Spectres. Il reste
  135 objets provisoires « Unknown » au lieu de 606. 61 cartes de DOOM64RR ; 4 cartes jouées
  900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms (37 noms globaux, dont `Doom64MobjFade`).

- Test de l'utilisateur : validé (« Test OK », 07/12/2026).

### Étape 3.10b — Cacodemon, Lost Soul et Pain Elemental (07/12/2026)

**Vérifié dans les six sources** (notes Kex, « Cacodemon, Lost Soul et Pain Elemental », avec le
tableau) :
- **Kex** :
  - `A_HeadAttack` `14015b7f0`, `A_SkullAttack` `14015c3a0`, `A_PainShootSkull` `14015c4c0`,
    `A_PainAttack` `14015c720`, `A_PainDie` `14015c770` ;
  - la charge dans `P_XYMovement` `1401538f0` et son test `140153430` (seuls les objets solides),
    le choc en fin de tic `140162df0`, le vol et le sol dans `P_ZMovement` `140153bb0` ;
  - l'arrêt d'une âme touchée dans `P_DamageMobj` `14015ec10` ;
  - trois actions d'une instruction, décodées à la main : `14015c4a0` (opacité ÷ 4), `14015c7c0`
    (− 63) et `14015ca20` (÷ 2).
- **RE** : même charge (choc en fin de tic `L_SkullBash`), même vol (`P_FloatChange`). La limite est
  de 17 âmes, et le chemin est vérifié avant la place.
- **Doom64EX** : comme Kex (choc en fin de tic `P_SkullBash`, vol sans exception) ; boule du
  Cacodemon à 30 avec `-fast`.
- **DZDoom** : choc immédiat et vol de GZDoom (idées seulement).
- **CE et Unseen Evil** (indicatif) : choc et vol d'UZDoom ; la morsure du Cacodemon de CE est
  celle d'UZDoom.

**Ce qui a changé**
- **Moteur**, seulement pour `D64PHYSICS` / `D64LATECALL` :
  - une charge bloquée attend la fin du tic (`D64_DeferSkullBash`, drapeau interne
    `MF9_D64LATEBASH`) ;
  - dans `PIT_CheckThing`, seuls les objets solides l'arrêtent ;
  - dans `D64_RunLateCalls` : dégâts à l'objet touché, arrêt, état d'attente ;
  - un nouvel état annule aussi un impact ou un choc en attente, comme dans Kex ;
  - vol de Kex dans `P_ZMovement` (`D64_FloatTowardsTarget`), sans rebond au plafond.
- **Natifs** : `A_D64ComboAttack`, `A_D64SkullAttack`, `A_D64PainAttack`, `A_D64PainDie`.
  `D64_RadiusAttack` peut épargner deux classes (l'explosion d'une âme bloquée).
- **`doom64monsters2.zs`** :
  - `Doom64Cacodemon` (3005) et `Doom64CacodemonBall` ;
  - `Doom64LostSoul` (3006, `NOAUTOOFFSKULLFLY` pour rester suspendu comme dans Kex) ;
  - `Doom64PainElemental` (71).
- Sons du Cacodemon, du Lost Soul et du Pain Elemental.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), MAP01, avec `-rngseed 7` :
  - **Cacodemon** :
    - il monte de 4 par tic vers le joueur placé sur la plateforme ;
    - boule à 46 (vitesse 20) : −5 ; à l'explosion, opacité 127 et première image de 5 tics ;
    - morsure de près : −64.
  - **Lost Soul** :
    - charge à 40 ;
    - au premier essai, il s'arrêtait sur le fusil posé au sol. J'ai corrigé : dans Kex, seuls
      les objets solides l'arrêtent, il traverse donc le fusil ;
    - choc sur le joueur en fin de tic (−18, −12, −3), puis retour à l'attente ;
    - touché en pleine charge, il s'arrête et reste suspendu dans ses images D et E, comme dans
      Kex.
  - **Pain Elemental** :
    - âmes à 136 devant, ± 30°, 16 plus haut, qui chargent aussitôt ;
    - avec 18 âmes, aucune de plus ; avec 17, une seule ;
    - mort : recul, trois âmes, opacité 192, 129, 66, puis il disparaît ;
    - âme derrière un mur : tuée, son explosion épargne les autres âmes ;
    - âmes derrière les grilles de MAP01 (lignes à deux faces qui bloquent) : elles apparaissent
      et se cognent dès leur premier pas, comme le veut la règle de Kex.
- 40 cartes : mêmes 7 793 objets, dont 46 Cacodemons, 122 Lost Souls et 23 Pain Elementals, tous
  en version Doom 64. Il reste 135 objets provisoires. 61 cartes de DOOM64RR ; 4 cartes jouées
  900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, avec leurs propres Lost Souls et Cacodemons, plus Doom II avec
    `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms (41 noms globaux).

- Test de l'utilisateur : validé (« Test OK », 07/12/2026).

### Question avant la 3.11 : les démos d'origine (08/12/2026)

**Question de l'utilisateur** : UZDoom-64 peut-il lire et jouer les quatre démos du `DOOM64.WAD` de
Kex (`DEMO1LMP` à `DEMO4LMP`) ? Ne risquent-elles pas de se désynchroniser ?

**Vérifié** (lecture seule ; notes Kex, « Démos d'origine ») :
- Ce sont des démos de la N64 : la configuration des boutons, puis l'état de la manette à chaque tic,
  sur MAP03, MAP09, MAP17 et MAP32, de 42 à 105 secondes.
- Kex les joue dans sa boucle de titre et lit la manette comme la N64.
- Doom64EX refuserait ces démos (il a son propre format). DZDoom en a réenregistré trois au format de
  GZDoom. UZDoom ne lit que ses propres démos, et pas même celles du Doom d'origine.

**Réponse** :
- Les lire, oui : le format est simple.
- Rester synchronisé, très difficile. La démo ne contient que des touches, donc tout doit être
  recalculé à l'identique : calculs en virgule fixe, hasard de Kex, BLOCKMAP d'origine, pas de
  mouvement, armes, specials et macros. UZDoom calcule en décimales. Les écarts déjà notés suffiraient
  à désynchroniser une démo en quelques secondes.
- Elles restent un bon test de fidélité.

**Choix de l'utilisateur** : une étape optionnelle en fin de projet, après la phase 4 :
- un lecteur qui lit les démos comme Kex ;
- une mesure du temps pendant lequel elles restent synchronisées ;
- la boucle de titre ne les jouera que si elles vont jusqu'au bout.

Ensuite : la 3.11.

### Étape 3.11 — Derniers monstres : découpage (08/12/2026)

**Lu dans les tables de Kex** : Hell Knight, Baron, Mancubus, Arachnotron, Cyberdemon, Cyberdemon du
titre, Mother Demon et bots. Découpage :
- **3.11a** : Hell Knight, Baron, Arachnotron et Mancubus ;
- **3.11b** : Cyberdemon, Cyberdemon du titre et Mother Demon ;
- **3.11c** : bots.

### Étape 3.11a — Hell Knight, Baron, Arachnotron et Mancubus (08/12/2026)

**Vérifié dans les six sources** (notes Kex, « Hell Knight, Baron, Arachnotron et Mancubus », avec le
tableau) :
- **Kex** : `A_BruisAttack` `14015b900`, `A_BabyMetal` `14015c9c0`, l'attaque de l'Arachnotron
  (`14015b5e0`, `14015b610`, `A_SpidRefire` `14015b650`), celle du Mancubus (`14015c150`,
  `14015c180`, `14015c210`, `14015c2a0`), `P_SpawnMissile` `1401639d0`, et le fondu des explosions
  `14015ca30` (opacité × 3 / 4, décodé à la main).
- **RE** : identique.
- **Doom64EX** : griffe de 11 à 32 ; l'Arachnotron compte un tir de plus.
- **DZDoom** : griffe de 11 à 32 ; tirs décalés sur le côté (idées seulement).
- **CE et Unseen Evil** (indicatif) : attaques d'UZDoom ou les leurs ; sprites séparés pour le Baron.

**Ce qui a changé**
- **Natifs** :
  - `A_D64SpidRefire` ;
  - `A_D64ComboAttack` peut ne pas tourner le monstre (paramètre `face`) ;
  - `A_D64MissileAttack` peut tourner le missile après son départ (paramètre `turn`).
- **`doom64monsters3.zs`** :
  - `Doom64HellKnight` (69) et `Doom64BaronOfHell` (3003, `BOS1`), avec leurs boules ;
  - `Doom64Arachnotron` (68) et son plasma ;
  - `Doom64Mancubus` (67) et sa boule.
- Sons des quatre monstres.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), MAP01, `-rngseed 7` :
  - **Mancubus** :
    - bras levés 20 tics, puis trois paires de boules, parties de 50 unités à ± 45° et visées ;
    - les angles mesurés correspondent à Kex : 7,3° et 15,2°, −6,9° et −15,2°, puis environ
      ± 1° ;
  - **Arachnotron** :
    - pause de 20 tics en voyant le joueur ;
    - deux plasmas parallèles (± 14 de côté, 14 devant, vitesse 25), tous les 7 tics ;
    - nouvelle visée après 5 tirs ;
  - **Baron** : boule à 48, vitesse 15 ;
  - **Hell Knight** : griffe de −88 (le maximum) ; boule à 20 avec `-fast`.
- 40 cartes : mêmes 7 793 objets, dont 58 Mancubus, 62 Arachnotrons, 24 Barons et 109 Hell Knights.
  Il reste 26 objets provisoires (au lieu de 135) : bots, Mother Demon, Cyberdemon du titre. 61
  cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms.

- Test de l'utilisateur : validé (« Test OK », 08/12/2026).

### Étape 3.11b — Cyberdemon, Cyberdemon du titre et Mother Demon (08/12/2026)

**Vérifié dans les six sources** (notes Kex, « Cyberdemon et Mother Demon », avec le tableau) :
- **Kex** : `A_Hoof` `14015c960`, `A_Metal` `14015c990`, `A_CyberAttack` `14015b870` (attaque de
  missile `14015ab10`, direction 1), mort `14015b8a0` / `14015c0a0` et explosions `1401645c0` /
  `140164480`, `A_RectChase` `14015b980`, `A_RectGroundFire` `14015be60`, `A_MoveGroundFire`
  `14015c050`, `A_RectMissile` `14015ba20`, `A_Tracer` `14015b0f0`, impact `140162d00`,
  `P_ZMovement` `140153bb0`, `A_Look` `14015ac70`, `A_Pain` `14015c890` ; décodés à la main :
  `A_TargetCamera` `14015ca50`, `A_RectTracer` `14015be40`, `A_SpawnSmoke` `14015c9f0`, `A_Explode`
  `14015c8f0`, `A_Fall` `14015ac60`.
- **RE** : mêmes valeurs, sauf les missiles des bras à demi-vitesse, le feu au sol visé vers la cible,
  le son d'attaque de la Mother sans origine et la hauteur du joueur touché par le feu mise à 15
  (Kex : + 15).
- **Doom64EX** : comme Kex pour la Mother Demon et le feu ; fumée de la roquette deux fois plus
  rapide, guidage ± 0,25, une explosion de mort de plus, tous les 5 / 4 tics.
- **DZDoom** (idées) : DECORATE approchée (`A_CustomMissile`, `RevenantTracer`, `FLOORHUGGER`) ; son
  thinker d'explosion reprend celui d'EX.
- **CE et Unseen Evil** (indicatif) : leurs propres versions ; CE place aussi les explosions à deux
  fois la taille du mort ; CE définit une fonction `A_D64Tracer` dans sa classe `D64Actor`.

**Ce qui a changé**
- **Natifs** (`d64_enemy.cpp`) : `A_D64RectChase`, `A_D64RectGroundFire`, `A_D64RectMissile`,
  `A_D64Tracer` (le `A_Tracer` de Kex),
  `A_D64TargetCamera` ; `A_D64Look` joue le son de vue à pleine puissance avec `FULLVOLSEE`.
- **`doom64shared.zs`** : `A_D64RectTracer`, `A_D64SpawnSmoke`, `A_D64MoveGroundFire`,
  `A_D64BossExplode` et son thinker `Doom64MobjExplode` (première explosion au tic qui suit la mort,
  comme Kex, même quand le joueur d'UZDoom tue pendant sa réflexion, avant les autres objets).
- **`doom64monsters4.zs`** : `Doom64Cyberdemon` (16), `Doom64TitleCyberdemon` (3014),
  `Doom64MotherDemon` (3013), `Doom64Rocket`, les fumées grise et rouge, `Doom64BossExplosion`,
  `Doom64MotherFire` (sans explosion au sol, `NOEXPLODEFLOOR`, monte les marches) et
  `Doom64MotherBall`.
- **Gravité 0,75** des objets Doom 64 (`Doom64Monster`, `Doom64Missile`, `Doom64Decoration`, sang) :
  prévue depuis la 3.2 (« 0,75 pour les monstres plus tard ») mais jamais posée ; ils tombaient à
  − 1 par tic au lieu de − 0,75.
- Sons des trois boss et de la roquette.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7` :
  - **Cyberdemon** (celui de MAP25, joueur à 400 unités) : marche par pas de 16, puis trois
    roquettes à 24 tics d'écart, parties de 45 unités à + 45° (31,8 / − 31,8 vers le sud), 88
    au-dessus des pieds, vitesse 30 ; fumée grise tous les 2 tics, qui monte de 0,5 ;
  - dans les couloirs de MAP01, trop étroits pour son rayon de 70, il reste coincé et ne tire pas
    (sans direction, son compteur de pas ne revient jamais à 0, comme dans Kex) ;
  - **mort** : 12 explosions, une tous les 4 tics à partir du tic suivant, à ± 63,75 et à 85 ± 63,75
    au-dessus des pieds (taille du mort 42,5) ;
  - **Cyberdemon du titre** : MAP33, une roquette toutes les 36 tics vers la caméra de tid 100 ;
    apparu ailleurs, il attend l'objet de tid + 1 puis tire ; tué, il est retiré ;
  - **Mother Demon** : à 400 unités, attaque dès qu'elle voit le joueur ; trois feux à 180°, 135° et
    225°, vitesse 20, qui laissent tous les 3 tics un feu au sol (opacité 140, − 8 par tic) ; 24 tics
    après, quatre missiles à 68 / 68 et 50 / 139 de chaque côté, seuils 5 et 1, vitesse 18 ;
    le guidage commence quand le seuil passe sous 0 : 22,5° et + 0,25 par appel ; à 750 unités, elle
    poursuit sans attaquer ;
  - un feu qui touche le joueur le projette à 15 unités par tic, jusqu'à 120 de haut ;
  - **mort** : 32 explosions prévues tous les 3 tics ; elle bloque, puis disparaît 89 tics après
    (30 explosions vues avant) ;
  - **gravité** : un Imp soulevé de 64 tombe à − 2, − 2,75, − 3,5… (− 0,75 par tic).
- 40 cartes : mêmes 7 789 objets ; 3 Cyberdemons, le Cyberdemon du titre (MAP33), la Mother Demon
  de MAP39 ; il reste 24 objets provisoires (les bots, étape 3.11c). 61 cartes de DOOM64RR ; 4
  cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms.
- **Nom de `A_D64Tracer`** : d'abord appelée `A_D64Homing` pour ne pas croiser la fonction de CE,
  elle reprend le nom de Kex à la demande de l'utilisateur. Les deux cohabitent : celle de CE
  (`D64Actor`, 6 paramètres, non virtuelle) masque la nôtre dans ses classes, ce que ZScript
  autorise (`zcc_compile.cpp` n'interdit que de redéfinir une fonction virtuelle sans `override`).
  CE MAP01 démarre sans erreur avec ce nom.
- Test de l'utilisateur : les trois boss fonctionnent en jeu ; nom changé à sa demande, puis validé
  (« Test OK », 08/12/2026).

### Étape 3.11c — Bots marines (09/12/2026)

**Vérifié dans les six sources** (notes Kex, « Bots », avec le tableau) :
- **Kex** : table des objets (types 1 à 3 = 3008-3010, états 25-43), `P_LookForPlayers` `14015a910`
  (branche des bots), `A_PosAttack` `14015b3a0`, `A_PlayAttack` `14015b510`, `P_AimLineAttack`
  `140179540` et son parcours `140179370`, `P_LineAttack` `1401799d0` (pente donnée : fenêtre de
  ± 1 / 65 536 ; 4ᵉ paramètre jamais lu), `P_DamageMobj` `14015ec10` (riposte), `P_KillMobj`
  `14015ea20` (tués comptés, rien de lâché), volumes des sons 1, 20, 23, 39.
- **RE** et **Doom64EX** : mêmes tables et même code (EX ajoute un message de mort « killed by a
  marine », absent de Kex).
- **DZDoom** (idées) : DECORATE approchée (`A_LookEx` « cible tuable », `A_CustomBulletAttack`,
  douleur 3 + 3 tics, réaction 8).
- **CE** (indicatif) : ses propres bots, qui ne comptent pas comme ennemis ; 3010 y est un autre
  objet. **Unseen Evil** : pas de bots.

**Ce qui a changé**
- **Drapeau `D64BOT`** (`actor.h`, `thingdef_data.cpp`, utilisable par les mods) : `A_D64Look` /
  `A_D64Chase` d'un bot sans cible vue prennent l'objet vivant le plus proche qui compte comme
  ennemi et n'est pas un bot (distance approchée, même caché), jamais le joueur.
- **Tir visé** (`d64_enemy.cpp`) : `D64_AimLineAttack` (visée de Kex), pente facultative pour
  `D64_LineAttack`, nouveau natif `A_D64PlayAttack` (bot 2).
- **Riposte de Kex** (`p_interaction.cpp`, objets `D64LATECALL`) : avec l'option de carte 0x200,
  plus aucun changement de cible, même vers le joueur (UZDoom le permettait) ; touché par sa propre
  cible, le seuil n'est remis à 90 que s'il était à 0.
- **`doom64bots.zs`** : `Doom64PlayerBot1` (3008, `PLA1`), `Doom64PlayerBot2` (3009, `PLA2`),
  `Doom64PlayerBot3` (3010, `PLAY`, immobile) ; sons de douleur et de mort du joueur.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **cible** : un bot 1 vise d'abord un Zombieman caché (le plus proche), reste en attente, prend
    l'Imp quand celui-ci devient le plus proche, se réveille à la passe de vue où il le voit ;
    jamais le joueur ;
  - **tir** : six balles, une toutes les 4 tics (E, F en pleine lumière) ; l'Imp touché se tourne vers
    le bot (seuil 90) ; une fois l'Imp mort, le bot reprend le Zombieman caché et se rendort ;
  - **visée** : contre un Baron sur la marche (sol 80), les balles perdues du bot 2 frappent le mur à
    134-137 d'altitude (visées vers le haut), celles des bots 1 et 3 à 117-121 (hauteur du tir) ;
    le bot 3 ne bouge pas ;
  - **option 0x200** : un bot touché par le joueur se tourne vers lui, mais garde le Baron avec
    l'option ; un Imp touché par un bot se tourne vers le bot, mais garde le joueur avec l'option ;
    un Imp endormi touché par le joueur se réveille par sa douleur dans les deux cas (comme Kex) ;
  - **morts** : bot 1 déchiqueté (N à V, 5 tics), bot 2 qui tombe (H à M, 10 tics), déchiqueté sous
    − 100 ;
  - **MAP33** : 28 ennemis (20 bots, 5 Mancubus, 2 Arachnotrons, le Cyberdemon du titre) ; la
    bataille commence d'elle-même, 10 morts en 900 tics.
- 40 cartes : mêmes objets ; les 20 objets provisoires de MAP33 sont devenus 12 bots 1 et 8 bots 2 ;
  il en reste 4 (l'Unmaker de MAP12, MAP23, MAP28 et MAP39, étape 3.14). 61 cartes de DOOM64RR ; 4
  cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms.
- Test de l'utilisateur : validé (« Test OK », 09/12/2026).

### Étape 3.12 — Objets nightmare : découpage (09/12/2026)

Vérifiée dans les six sources (notes Kex, « Objets nightmare », avec le tableau). Kex ne lit le
drapeau nightmare qu'à trois endroits : la création des objets de la carte (santé × 2), la création
des missiles (vitesse × 2) et le dessin des sprites (palette 16, la silhouette verte). Découpage :
- **3.12a** : drapeau `D64NIGHTMARE`, santé × 2, missiles × 2 (jeu seulement) ;
- **3.12b** : silhouette verte dans les shaders (OpenGL, Vulkan, GLES).

### Étape 3.12a — Objets nightmare : santé et missiles (09/12/2026)

**Vérifié dans les six sources** :
- **Kex** : `P_SpawnMapThing` `140163410` (option `0x1000` : santé × 2 et flag `0x20000000`, tout
  type), `P_SpawnMissile` `1401639d0` (missile nightmare, 2 × la vitesse de la table, sans `-fast`),
  `P_KillMobj` `14015ea20` (déchiqueté sous − la santé de la table), dessin des sprites `14018fe90`
  et palette 16 `1401825d0` (pour la 3.12b).
- **RE** : pas d'objets nightmare (ajout de Kex ; RE n'a qu'une difficulté nightmare de GEC).
- **Doom64EX** : santé × 2, missiles × 2, rendu par couleur de sommet (64, 255, 0).
- **DZDoom** : pas d'objets nightmare.
- **CE** (indicatif) : santé × 2 (santé de départ aussi), rendu au choix ; **Unseen Evil** : rien.

**Ce qui a changé**
- **Drapeau `D64NIGHTMARE`** (`actor.h`, `thingdef_data.cpp`, utilisable par les mods) et option
  d'objet `MTF_D64NIGHTMARE` (`doomdata.h`), posée par le chargeur pour l'option `0x1000`.
- **`HandleSpawnFlags`** (`p_mobj.cpp`) : santé × 2 et drapeau. Le chargeur ne passe plus par le
  multiplicateur de santé d'UZDoom, qui doublait aussi la santé de départ, donc le seuil de
  déchiquetage (Kex garde celui de la table).
- **`D64_SpawnMissile`** (`d64_enemy.cpp`) : tireur nightmare → missile nightmare, 2 × la vitesse de
  sa classe (sa propriété `Speed` ne change pas).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7` :
  - **DOOM64RR** : MAP45, 48 lanceurs de fléchettes nightmare (santé 2000, seuil − 1000) ; MAP26, 5
    Demons (300, seuil − 150) ; MAP51 en « Watch Me Die », 25 objets (Demons, Spectre, Arachnotron,
    bonus de santé, déclencheurs), exactement ceux des données pour cette difficulté ; les autres
    attendent le special 224 (phase 4, qui devra leur garder l'option) ;
  - **boule de l'Imp** : 10 ; nightmare 20 (vitesse verticale doublée aussi) ; `-fast` 20 ;
    nightmare avec `-fast` 20 ;
  - **Mancubus** nightmare : tirs droits à 40, tirs tournés à 20 ;
  - **Cyberdemon** nightmare : roquettes à 60 ;
  - **Mother Demon** nightmare : feu à 20 et missiles des bras à 18 (pas doublés, comme Kex).
- 40 cartes : objets identiques à la 3.11c (aucun objet nightmare dans `DOOM64.WAD`). 61 cartes de
  DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms.
- Test de l'utilisateur : validé (« Test OK », 09/12/2026).

### Étape 3.12b — Objets nightmare : silhouette verte (09/12/2026)

**Vérifié** (notes Kex, « Objets nightmare ») : le dessin des sprites de Kex (`14018fe90`) prend la
palette 16 pour un objet nightmare ; elle est calculée au chargement de l'image (`1401825d0`) :
couleur en TSV (`14006f460`), valeur `(V³)^0,272` (`1404231b4`), puis TSV → RVB (`14006f6a0`) avec
la teinte 0,35556 (`1404231c8`) et la saturation 1 (`1404231fc`), soit `(0, V', 0,13333 V')`, et
l'opacité `V' × 255`. Couleur de sommet inchangée. Doom64EX : teinte unie (64, 255, 0) et mélange
`SRC_COLOR` ; RE et DZDoom n'en ont pas ; CE : ombre additive ou soustraction (au choix).

**Ce qui a changé**
- Bit de texture `TEXF_D64Nightmare` (`textures.h`), posé par `FRenderState::SetD64Nightmare`
  (`hw_renderstate.h`), lu par les trois rendus (OpenGL, Vulkan : `uTextureMode` ; GLES : variante de
  shader, `gles_shader.h`).
- Shaders (`main.fp` et sa copie GLES) : la formule de Kex sur le texel lu, avant la couleur du
  secteur.
- `hw_sprites.cpp` : un sprite d'objet `D64NIGHTMARE` (pas son ombre, ni un modèle 3D) prend le bit et
  passe par la passe translucide.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Captures MAP01, scène gelée : Imp, Demon et Baron normaux à côté de leurs doubles nightmare,
  silhouettes vertes dont les parties sombres sont transparentes ; Lost Soul nightmare (flammes
  vertes) ; Nightmare Imp nightmare presque invisible (sombre et déjà translucide) ; la boule de feu
  d'un Imp nightmare est verte aussi.
- Pixels : le cœur de la boule de feu (pleine lumière) vaut (1, 255, 67), soit (0, 1, 0,131) avant le
  doublement de la luminosité d'écran : la couleur de Kex (0, V, 0,133 V) pour V = 1.
- Mêmes couleurs en OpenGL et en Vulkan ; silhouette aussi en GLES.
- 40 cartes : objets identiques. 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression, avec comparaison des captures à celles de la 3.12a pixel par pixel :
  - Doom II, SVE, Unseen Evil et MAP02 (900 tics) : identiques ; Doom : seule la tête de la barre
    d'état change ;
  - Heretic, Hexen, Strife, Doom II `-fast`, MAP01, MAP05, MAP12 : écarts du même ordre qu'entre la
    3.11c et la 3.12a (animations et monstres au hasard) ; CE : seule la lueur animée de sa barre
    d'état, qui varie aussi entre deux lancements de la même version ;
  - sélecteur.
- Note de test : les captures en OpenGL et en GLES avaient enregistré `vid_preferbackend` dans la
  configuration de test, et une première non-régression a tourné en GLES ; Vulkan remis, tout
  relancé. La souris est désormais coupée dans cette configuration (elle avait faussé deux captures).
- Comparaison de l'utilisateur (captures Kex / UZDoom-64, même endroit) : même vert ; 400 pixels les
  plus verts en moyenne (48, 176, 61) dans Kex et (57, 170, 65) dans UZDoom-64, vert maximal 227 et
  228. Écarts restants : le filtre 3 points de Kex (option prévue en phase 5), l'arme et l'interface
  (3.13, phase 6), et une ombre au sol venue de son réglage UZDoom `r_actorspriteshadow=2` (Kex n'en a
  pas) : il choisit de la laisser aussi sous les objets nightmare.
- Test de l'utilisateur : validé (« Test OK », 09/12/2026).

### Étape 3.13 — Armes, première partie : découpage (10/12/2026)

Vérifiée dans les six sources (notes Kex, « Armes du joueur, première partie », avec le tableau).
La table et les états des armes de Kex sont ceux de RE ; ce qui compte est dans les fonctions et
le dessin. Découpage :
- **3.13a** : la base des armes (dessin, balancement, montée, descente, répétition du tir, éclair,
  visée et tir de Kex), le poing, la tronçonneuse, le pistolet ;
- **3.13b** : le fusil, le super fusil, la mitrailleuse (recul, poussée du super fusil, tremblement
  de la mitrailleuse) et leurs objets.

### Étape 3.13a — Poing, tronçonneuse et pistolet (10/12/2026)

**Vérifié dans les six sources** :
- **Kex** : table des armes `1404af520`, `A_WeaponReady` `140166830`, `P_FireWeapon` `140166720`,
  `P_CheckAmmo` `140166530`, `A_Lower` `140166980`, `P_BringUpWeapon` `140166350`, `A_GunFlash`
  `140166b50`, `A_Punch` `140166ba0`, `A_Saw` `140166cb0`, `A_ChainSawReady` `140166e40`,
  `P_BulletSlope` `140167180`, `P_GunShot` `140167200`, `A_FirePistol` `140167290`, `P_SpawnPuff`
  `140163800`, dessin de l'arme `140191220`, choix par numéro `1401806e0`, `P_GiveWeapon`
  `14015ddb0`, furie dans `14015de30` ; décodées à la main : `A_ReFire` `140166940`, `A_Raise`
  `140166b10`.
- **RE** : mêmes états et mêmes fonctions (coordonnées 0 / 96 au lieu de 32 / 128, opacité 100 au
  seul lance-roquettes).
- **Doom64EX** : comme Kex, sauf la tronçonneuse (visée verticale) et la mitrailleuse (30 / 34).
- **DZDoom** (idées) : armes de GZDoom adaptées (écran 320 × 241, recul par `A_SetPitch`).
- **CE** (indicatif) : écran 320 × 240, recul par paliers (aussi au pistolet), son propre `A_D64Saw`
  dans `D64DoomWeapon` ; **Unseen Evil** : ses propres armes.

**Ce qui a changé**
- **Natifs** (`d64_enemy.cpp`) : `D64BulletSlope` (visée de Kex) et `D64LineAttack` (tir de Kex pour
  les armes) ; `D64_AimLineAttack` rend aussi la cible.
- **Fonctions de `Weapon`** (`doom64shared.zs`, utilisables par les mods) : `A_D64WeaponReady`,
  `A_D64Raise`, `A_D64Lower`, `A_D64ReFire`, `A_D64SetFlash`, `A_D64GunFlash`, `A_D64Punch`,
  `A_D64Saw`, `A_D64GunShot`, `A_D64FirePistol`. Le `A_D64Saw` de CE garde le sien dans ses armes
  (fonction non virtuelle, ce que ZScript autorise) : nom de Kex gardé.
- **`doom64weapons.zs`** : `Doom64Weapon` (`WeaponScaleY 1`, `YAdjust -40`, `DONTBOB`), `Doom64Fist`,
  `Doom64Chainsaw` (2005), `Doom64Pistol`.
- **Joueur** : poing, pistolet et 50 balles au départ, emplacements 1 et 2, images d'attaque de Kex.
- **Furie** : passage au poing de Doom 64 (elle sélectionnait le poing de Doom, absent du joueur).
- Sons du pistolet, de la tronçonneuse et du poing.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **changement d'arme** : le pistolet descend de 32 à 128 de 7 en 7, le poing remonte de 121 à 32
    de 7 en 7 ;
  - **balancement** en marchant (bob 16) : x de − 15 à 17, y de 32 à 48, sur 64 et 32 tics ;
  - **pistolet** contre un Baron : un tir toutes les 11 tics, dégâts 8, 12, 8, 4, 12, éclair `D`
    3 tics à pleine opacité ;
  - **poing** : 18, 21, 12 toutes les 17 tics ; **en furie** : passage au poing, 180, 210, 120 ;
  - **tronçonneuse** : un coup toutes les 2 tics (multiples de 3), rotation de 180° à 176,32° (cible
    à 172,03° + 90 / 21) puis par pas de 4,5° ;
  - **position** : le sommet du pistolet au repos est à 432 pixels sur 673 (attendu 154 / 240), son
    bord gauche à 535 (attendu 533) ; la main est visible comme dans Kex.
- 40 cartes : seuls les 8 objets 2005 changent (`Chainsaw` → `Doom64Chainsaw`). 61 cartes de
  DOOM64RR ; 4 cartes jouées 900 tics sans erreur (l'arme y est à sa nouvelle place).
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : captures comparées à la 3.12b, SVE
    identique, ailleurs seuls des monstres et la tête de la barre d'état changent (hasard), jamais
    l'arme ;
  - DOOM 64 CE (son `A_D64Saw` garde le sien) et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 10/12/2026).

### Étape 3.13b — Fusil, super fusil et mitrailleuse (10/12/2026)

**Vérifié dans les six sources** (notes Kex, « Armes du joueur, deuxième partie », avec le
tableau) :
- **Kex** : états 729 à 760 relus dans l'exécutable (identiques à RE), `A_FireShotgun` `140167350`,
  `A_FireShotgun2` `1401674b0`, `A_FireCGun` `140167680` (octets relus), `P_CheckAmmo`
  `140166530`, `P_GiveAmmo` `14015dc30`, `P_GiveWeapon` `14015ddb0`, `P_MovePsprites` `1401691f0`,
  sons `1401953d0` / `140194a50`, recharges `1403ec798`, volumes `1403ec9f0` ; décodées à la main :
  `A_CheckReload` `140166970` (saut vers `P_CheckAmmo`), `A_LoadShotgun2` `140167b80` (son 57),
  `A_CloseShotgun2` `140167b90` (son 58).
- **RE** : mêmes fonctions, sauf le fusil (pas d'état 7 du joueur) et la mitrailleuse (30 / 34).
- **Doom64EX** : comme RE (30 / 34), poussée du super fusil `P_Thrust` × 2.
- **DZDoom** (idées) : `A_FireBullets` de GZDoom, poussée toujours appliquée, éclair `FlashAlpha`.
- **CE** (indicatif) : ses propres `A_FireShotgun`, `A_FireShotgun2`, `A_FireCGun` (32 / 34),
  poussée par réglage ; **Unseen Evil** : armes de Doom avec son `A_D64Recoil`.

**Deux points de Kex trouvés en chemin, qui touchent aussi la 3.13a**
- **Sons superposés** : Kex prend un canal libre et ne coupe jamais le son précédent d'une même
  origine (`140194a50`). Dans UZDoom, chaque tir de la mitrailleuse (toutes les 3 tics, son de
  22 tics) coupait le précédent ; le pistolet et la tronçonneuse aussi. Les sons des armes passent en
  `CHANF_OVERLAP`. Le reste des sons (monstres, objets) sera revu avec l'audio (phase 7).
- **Éclairs** : Kex fait avancer l'arme puis l'éclair dans la même passe (`1401691f0`) ; un éclair
  posé par l'arme perd tout de suite un tic (pistolet et mitrailleuse : 2 tics affichés sur 3 ;
  fusils : 3 sur 4). `A_D64SetFlash` fait de même.

**Ce qui a changé**
- **Fonctions de `Weapon`** (`doom64shared.zs`) : `A_D64FireShotgun`, `A_D64FireShotgun2`,
  `A_D64FireCGun` ; `A_D64SetFlash` prend un décalage d'état (second éclair de la mitrailleuse, par
  `SetSafeFlash`) et retire le premier tic de l'éclair ; recul par la nouvelle fonction virtuelle
  `PlayerPawn.D64SetRecoilPitch`, que `Doom64Player` garde (aucun mod connu n'utilise ce nom).
- **`doom64weapons.zs`** : `Doom64Shotgun` (2001), `Doom64SuperShotgun` (82, `MinSelectionAmmo1 3`
  comme `P_CheckAmmo` ; ses sons de chargement sans le nouveau tir du `A_CloseShotgun2` d'UZDoom),
  `Doom64Chaingun` (2002) ; `A_CheckReload` d'UZDoom (identique).
- **Joueur et MAPINFO** : emplacements 3 et 4, numéros 82, 2001, 2002 ; le sergent lâche le fusil de
  Doom 64 ; sons des fusils (2, 56, 57, 58).
- Écart noté : au ramassage de munitions alors qu'on n'en a plus, UZDoom choisit la meilleure arme de
  ce type si l'arme en main est le poing ou le pistolet (`CheckWeaponSwitch`, non virtuelle) ; Kex
  prend le fusil (pas le super fusil) et, pour les balles, seulement avec le poing.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **fusil** contre un Baron à 300 : un tir toutes les 30 tics touche tenue, 1 cartouche, éclair D
    3 tics affichés à pleine opacité, joueur en F 6 tics, recul 2,81° puis × 3/4 ;
  - **super fusil** contre un Baron à 100 : enchaînement de Kex tic par tic (A 1, tir, B 7,
    vérification, B × 4, chargement, fermeture, A 5), 2 cartouches, 20 plombs qui touchent
    (60 gouttes de sang), 190 dégâts, poussée de 2 vers l'arrière puis × 0,8203 par tic ; contre le
    mur : 20 impacts de − 10,3° à + 10,2° (limite ± 11,2°), pentes de − 0,093 à + 0,048 (limite
    ± 0,12) ; **en l'air** : recul, aucune poussée ;
  - **mitrailleuse** : un tir toutes les 3 tics, y = 31 (70 balles) puis 35 (69), x ± 1, éclairs D
    puis C à 0,627 (160 / 255), affichés 2 tics sur 3 ; **4 sons de tir joués en même temps**
    (`listsoundchannels`) ; avec 1 balle : un tir, puis rien, puis le poing ;
  - **choix automatique** sans balles : 2 cartouches → fusil, 3 → super fusil ; **touche 3** depuis
    le pistolet : super fusil, puis fusil, puis super fusil ;
  - **ramassage** : fusil posé 8 cartouches (et passage au fusil) ; fusil lâché par un sergent
    4 cartouches (le test ramasse aussi le fusil de MAP01 en (− 256, − 1344) : 12 en tout) ;
  - **pistolet** : éclair D affiché 2 tics.
- 40 cartes : mêmes 7 789 objets, seules les armes changent de classe (23 fusils, 29 super fusils,
  32 mitrailleuses) ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : captures comparées à la 3.13a, Strife et
    SVE identiques, ailleurs seuls des monstres et la tête de la barre d'état changent (hasard),
    jamais l'arme ;
  - DOOM 64 CE (capture identique) et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms fatale (les nouveaux noms ne sont dans aucun mod connu).
- Test de l'utilisateur : validé (« Test OK », 10/12/2026).

### Étape 3.14 — Armes, deuxième partie : découpage (10/12/2026)

Vérifiée dans les six sources (notes Kex, « Armes du joueur, troisième partie », avec le tableau).
Les états 761 à 796 et la table des armes 6 à 9 sont ceux de RE. Découpage :
- **3.14a** : le tir des missiles du joueur (`P_SpawnPlayerMissile`), le lance-roquettes et le fusil
  à plasma (bobine, bourdonnement en boucle) ;
- **3.14b** : le BFG (`A_BFGsound` `140167b20`, `A_FireBFG` `140167030`, boule de type 27, ses
  40 rayons `140167820`, son éclair `1401677f0`, le flash vert de l'écran) ;
- **3.14c** : l'Unmaker (`A_FireLaser` `140168b00`, objet laser `kexDoomThinkerLaser`), les
  artefacts et le laser.

### Étape 3.14a — Lance-roquettes et fusil à plasma (10/12/2026)

**Vérifié dans les six sources** :
- **Kex** : `A_FireMissile` `140166f60`, `A_PlasmaAnimate` `140167060`, `A_FirePlasma` `1401670a0`,
  `P_SpawnPlayerMissile` `140163c20` (octets relus : son de départ joué depuis le missile),
  `P_AimLineAttack` `140179540` et son parcours `140179370`, `P_BringUpWeapon` `140166350`
  (bourdonnement), table des objets (types 25 à 27), sons et boucles (`1403ec9f0`, appel de
  `FMOD::Channel::setLoopPoints` en octets dans `140194a50`).
- **RE** : mêmes fonctions ; son de départ depuis le joueur, bourdonnement coupé dans `A_Lower`.
- **Doom64EX** : comme RE, plus une vitesse réglée par la vue (vue haut / bas).
- **DZDoom** (idées) : `A_FireCustomMissile` de GZDoom, poussée toujours appliquée, bobine par un
  objet d'inventaire.
- **CE** (indicatif) : ses propres armes, poussée par réglage ; **Unseen Evil** : armes de Doom.

**Ce qui a changé**
- **Natifs** (`d64_enemy.cpp`) : `D64SpawnPlayerMissile` (visée depuis la hauteur du départ,
  explosion immédiate près d'un mur ou d'un monstre), `D64PlasmaAnimPic` ; `D64_AimLineAttack` part de
  la hauteur donnée et rend la fraction de la ligne qui l'arrête.
- **Fonctions de `Weapon`** (`doom64shared.zs`) : `A_D64FireMissile`, `A_D64FirePlasma`,
  `A_D64PlasmaAnimate`.
- **`doom64weapons.zs`** : `Doom64RocketLauncher` (2003, tire la `Doom64Rocket` du Cyberdemon),
  `Doom64PlasmaRifle` (2004), `Doom64PlasmaBall` ; `Doom64Weapon.PlayUpSound` (son de sortie
  superposé, fin du bourdonnement quand une autre arme sort).
- **Sons** : points de boucle de Kex posés au chargement des sons en mode Doom 64
  (`D64_SetSoundLoops`, `s_advsound.cpp`) ; sons du plasma (3, 12, 80).
- **Joueur et MAPINFO** : emplacements 5 et 6, numéros 2003 et 2004 ; le bourdonnement s'arrête aussi
  à la renaissance (dans Kex, l'arme du nouveau joueur le coupe en sortant).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **lance-roquettes** : éclair C, D, E, F à l'opacité 100 / 255 (C affichée 2 tics), joueur en
    F 6 tics ; roquette 8 tics plus tard, à 30 unités devant et z + 42, vitesse 30, pente 0,029 vers
    un Baron à 300 ; poussée de 2 puis × 0,8203 ; recul 2,81° ; le Baron touché passe de 1000 à 860 ;
  - **à bout portant** (Baron à 40) : la roquette explose sur place, le Baron perd exactement 112
    (le souffle seul, 128 − 16) ;
  - **contre un mur** : à 34 unités, explosion au départ ; à 60, la roquette avance de 30 puis
    explose sur le mur au tic suivant ; même chose pour la boule de plasma à 34 ;
  - **plasma** : une boule toutes les 4 tics, à 40 unités devant et z + 32, vitesse 40 ; éclair
    retiré au tir, bobine relancée ensuite (B, C, D de 2 tics, le premier affiché 1 tic) ;
    bourdonnement joué tant que le plasma est en main (1 son), coupé quand le pistolet sort (0) ;
    « Setting loop points 3426 -> 47361 » au chargement du son ;
  - **ramassage** : 2 roquettes et passage au lance-roquettes ; fusil à plasma ramassé.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : captures comparées à la 3.13b, SVE
    identique, ailleurs seuls des monstres (dont le garde de Strife qui marche) et la tête de la
    barre d'état changent (hasard), jamais l'arme ;
  - DOOM 64 CE (capture identique) et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms fatale (les 5 nouveaux noms ne sont dans aucun mod connu).
- Test de l'utilisateur : validé (« Test OK », 10/12/2026).

### Étape 3.14b — BFG (10/12/2026)

**Vérifié dans les six sources** (notes Kex, « Armes du joueur, quatrième partie : le BFG », avec le
tableau) :
- **Kex** : états 781 à 790, `A_BFGsound` `140167b20`, `A_BFGSpray` `140167820`, flash
  `140197240`, baisse du compteur dans `1401806e0` et `140180510`, table des objets (types 27 et 46),
  sons ; décodées à la main : `A_FireBFG` `140167030` (40 cellules, type 27), `A_BFGFlash`
  `1401677f0` (compteur du tireur à 100, opacité 170).
- **RE** : mêmes fonctions, flash donné au joueur 0.
- **Doom64EX** : comme Kex (flash au joueur qui a tiré).
- **DZDoom** (idées) : armes de GZDoom, boule plus rapide avec `-fast` (pas dans Kex).
- **CE** (indicatif) : ses propres fonctions et un bonus `D64BFGFlash` ; **Unseen Evil** : armes de
  Doom, flash selon la distance.

**Ce qui a changé**
- **Natif** (`d64_enemy.cpp`) : `A_D64BFGSpray`, les 40 visées de Kex depuis le tireur.
- **`doom64shared.zs`** : `A_D64FireBFG` (`Weapon`), `A_D64BFGFlash` (`Actor`), compteur du vert par
  `PlayerPawn.D64SetBFGCount` / `D64GetBFGCount`, lu par `D64FlashColor` (0, n, 0).
- **`doom64weapons.zs`** : `Doom64BFG9000` (2006, `MinSelectionAmmo1 41`), `Doom64BFGBall`,
  `Doom64BFGExtra` ; **joueur** : compteur − 6 par tic, emplacement 7 ; sons 4 et 11.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **tir** : son au tic 42, éclair opaque au tic 62 (C affiché 7 tics sur 8), boule au tic 72,
    40 cellules ;
  - **explosion sur un Baron** : coup direct de 100, compteur vert 100 puis 94, 88… (couleur
    (0, 94, 0)), opacité de la boule 170, 127 puis 95 ; **rayons** : 20 des 40 touchent (9 sur le
    Baron du milieu, 5 sur chacun des deux autres, 1 sur un tonneau), de 54 à 88 chacun, infligés
    par le joueur, type `BFGSplash`, petite explosion au milieu de chaque cible ;
  - **choix automatique** sans balles : 40 cellules → poing, 41 → BFG ;
  - **ramassage** : 40 cellules et son message ; capture du vert à l'explosion contre un mur.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : captures comparées à la 3.14a,
    seuls des monstres (dont le garde de Strife et de SVE qui marche) et la tête de la barre d'état
    changent (hasard), jamais l'arme ;
  - DOOM 64 CE et Unseen Evil (captures identiques) ;
  - sélecteur ;
  - aucune collision de noms fatale (les 5 nouveaux noms ne sont dans aucun mod connu).
- Test de l'utilisateur : validé (« Test OK », 10/12/2026).

### Étape 3.14c — Unmaker, artefacts et laser (10/12/2026)

**Vérifié dans les six sources** (notes Kex, « Armes du joueur, cinquième partie : l'Unmaker et son
laser », avec le tableau) :
- **Kex** : états 791 à 796, `A_FireLaser` `140168b00` (appel de `P_LineAttack` relu en octets), mode
  laser du tir `140179640` / `1401799d0`, découpe `140167ba0`, réflexion `kexDoomThinkerLaser`
  `140168a70`, dessin `14018e8d0` (appelé par `14018fe90` pour le drapeau `0x10000000`), table des
  noms de sprites `1404af100` (le n° 127 est `BOLT`), types 24 et 28.
- **RE** : mêmes lasers et même découpe ; dégâts après la visée, fin du laser tirée de la visée (ou
  2048), bande horizontale sans texture.
- **Doom64EX** : comme Kex pour le tir (`P_LineAttack`, fin du laser où le tir s'arrête), `BOLT`
  dessiné à plat.
- **DZDoom** (idées) : `A_FireLaser` de GEC avec des marqueurs ; **CE** et **Unseen Evil** (indicatif) :
  leurs propres lasers.

**Ce qui a changé**
- **`d64_laser.cpp`** (nouveau) : réflexion `DDoom64Laser` (morceaux en virgule fixe 16.16, + 64 par
  tic, début + 32, sauvegardée), découpe par les nœuds BSP **d'UZDoom** (il reconstruit ceux des
  cartes : les coupes diffèrent de celles de Kex, qui garde les nœuds de la carte), marqueurs au
  milieu des morceaux, fondu du bout (− 24) par `A_D64Fade`.
- **`d64_enemy.cpp`** : natif `D64FireLaser` (un laser) ; `D64_LineAttack` gagne le mode laser.
- **Rendu** (`hw_sprites.cpp`) : un objet `D64RENDERLASER` (nouveau drapeau) est dessiné comme son
  morceau de laser, une bande `BOLT` face à la caméra, de 0 à 1,4 unité de la ligne, comme Kex.
- **`doom64shared.zs`** : `A_D64FireLaser` (`Weapon` : artefacts, images de 5 ou 4 tics, angles, coût
  et seuil de choix qui suivent le dernier tir, son, image du joueur, éclair).
- **`doom64weapons.zs`** : `Doom64Unmaker` (84), `Doom64LaserMarker`, `Doom64LaserPuff` ; emplacement 8 ;
  son 79.

**Résultats**
- Compilation : 0 erreur, 0 avertissement (seuls ceux de CMake pour les bibliothèques tierces, à la
  reconfiguration due au nouveau fichier).
- Mini-mod de test (scratchpad), `-rngseed 7`, MAP01 :
  - **sans artefact** : 1 cellule, image de 8 tics, éclair B affiché 2 tics ; le Baron touché perd 40,
    sans sang ; laser de 30 unités devant le joueur à 10 unités avant le Baron, 8 morceaux (un
    marqueur chacun) qui disparaissent un par tic, puis le bout s'efface (255, 231, 207…) ;
  - **1 artefact** : image de 5 tics ; **2 artefacts** : 2 lasers, 4 tics ; le premier touche, donc le
    second part au même angle (− 1°) ; **3 artefacts**, touche tenue : 3 lasers toutes les 4 tics,
    écarts de 3°, 6° puis 9° (répétition 0, 1, 2), 3 cellules par tir ;
  - **choix automatique** : 1 cellule → poing, 2 → Unmaker ; **ramassage** : 40 cellules ;
  - **captures** : le laser rouge fin de l'arme à la cible ; vu de côté, trois traits fins.
- Une erreur ZScript de mon code (`const` dans une fonction) a ouvert la fenêtre d'erreur chez
  l'utilisateur pendant un de mes lancements ; corrigée, et la vérification en mode batch lit
  désormais son journal au lieu de relancer le moteur en fenêtre.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics sans erreur.
- Non-régression (le dessin des sprites a changé, donc captures regardées une à une) :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : Strife identique ; ailleurs seuls des
    monstres, la tête de la barre d'état, le garde de SVE et la classe tirée au hasard dans Hexen
    changent ; tous les sprites sont dessinés comme avant ;
  - DOOM 64 CE et Unseen Evil (captures identiques) ;
  - sélecteur ;
  - aucune collision de noms fatale (les 3 nouveaux noms ne sont dans aucun mod connu).
- Test de l'utilisateur : validé (« Test OK », 10/12/2026).

### Étape 3.15 — Déclencheurs au toucher et à la mort (11/12/2026)

**Vérifié dans les six sources** (notes Kex, « Déclencheurs au toucher et à la mort », avec le
tableau) :
- **Kex** :
  - options `0x40` / `0x80` (`140163410`) ;
  - `A_OnDeathTrigger` `14015b2d0` : plus aucun objet du tid en santé, joueurs, objets et
    décorations compris ;
  - ramassage `14015de30` : après un ramassage réussi, pas pour le tid 0, objet 89 jamais retiré ;
  - `P_ActivateLineByTag` `14017a8c0` (vrai sans ligne) et `P_UseSpecialLine` `14017a910` (règles de
    l'activateur, interrupteur, effacement ; vrai seulement si le special agit) ;
  - file des macros `14015a450` ;
  - images de mort de la table : 16 états, plus `A_PainDie` et le tonneau ; aucune pour les bots.
- **RE** : même règle de mort ; pas de test du tid 0 au toucher ; sans ligne, mise en file.
- **Doom64EX** :
  - au déclencheur de mort, ne compte que les objets tirables hors joueurs, et appelle `A_Fall` ;
  - tid 0 et objet 89 comme Kex ;
  - en réseau, recrée les armes et les clés à déclencheur.
- **DZDoom** (idées) : scripts ACS `A_OnDeathTrigger` (`ThingCount`) et `TouchTrigger`.
- **CE** (indicatif) : les mêmes scripts, et `CountLiving` comme Doom64EX.
- **Unseen Evil** (indicatif) : rien.

**Ce qui a changé**
- Options `0x40` / `0x80` → nouveaux drapeaux d'objet `D64TRIGTOUCH` / `D64TRIGDEATH`
  (`MTF_D64TRIG*`, `HandleSpawnFlags`), utilisables par les mods.
- **`d64_specials.cpp`** :
  - `D64_UseSpecialLine` (une ligne jouée quelle que soit son activation, comme Kex) ;
  - `D64_ActivateLineByTag` ;
  - `D64_RunTrigger` ;
  - natif `D64TouchTrigger` ;
  - les interrupteurs d'artefact passent par la même fonction.
- **`d64_enemy.cpp`** : `A_D64OnDeathTrigger`, aussi à la fin de `A_D64PainDie` et
  `A_D64BarrelExplode`.
- **Monstres** : l'action sur leurs images de mort (18 images).
- **Bots** : le commentaire faux qui l'annonçait est retiré (ils meurent avec les images du joueur).
- **`inventory.zs`** : `Inventory.Touch` lance la ligne après un ramassage réussi. Le tid est lu
  avant le ramassage, car UZDoom le retire à un objet gardé dans l'inventaire.
- **`Doom64TriggerItem`** (89) : devient `SPECIAL`. Touché, il rejoue sa ligne à chaque contact et
  reste en place.
- La file des macros, utilisée quand la ligne ne fait rien, viendra avec les macros (phase 4). En
  attendant, un message en mode `developer`.

**Données** : 649 objets avec un déclencheur à la mort, 206 au toucher, 76 objets 89. La plupart
visent des macros ou sont retenus par l'option `0x20`, ce qui relève de la phase 4.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad) :
  - **MAP01** :
    - 9 tonneaux sur 10 détruits : rien. Le 10ᵉ : la ligne 1163 part sur son image E, 14 tics après,
      et perd son special ; la plateforme descend de 8 par tic, attend 90 tics, puis remonte ;
    - un objet vivant du même tid bloque le déclencheur. Le Pain Elemental sans le drapeau ne le
      lance jamais ; avec le drapeau, il le lance sur son image G (`A_D64PainDie`) ;
    - le Zombieman le lance sur son image K ;
  - **MAP04** : porte ouverte par la mort du spectre.
  - **MAP23** : les arachnotrons sont refusés par la règle des monstres (ligne sans `THINGTRIGGER`).
  - **MAP25** : la mort du Cyberdemon lance la sortie vers MAP26.
  - **MAP24** : la mort des Cyberdemons lance la sortie secrète vers MAP28.
  - **MAP37** : le Hell Knight lance la ligne 2100 (sans activation) sur son image M.
  - **Toucher** :
    - MAP24 : l'armure refusée à 100 ne déclenche rien, puis, une fois ramassée, ouvre la porte ;
    - MAP25 : le lance-roquettes fait descendre le sol ;
    - MAP08 : l'objet 89 reste ; sa ligne répétable relance la plateforme, mais rien pendant
      qu'elle bouge ;
    - MAP20 : objets 89 ;
    - tid 0, tid sans ligne et special 224 : rien ;
  - **Sauvegarde** rechargée : drapeaux gardés, déclencheur toujours actif.
- Un de mes lancements (`-loadgame` avec un chemin complet au lieu du nom) a ouvert la fenêtre
  d'erreur « Cannot find savegame » pendant 2 minutes. Le moteur ajoute lui-même le dossier : la
  règle est notée pour les tests suivants.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics, sans erreur.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : Strife et SVE identiques au pixel ;
    ailleurs, seuls des monstres et la classe tirée au hasard dans Hexen changent ;
  - DOOM 64 CE (identique) et Unseen Evil ; MAP01 jouée identique ;
  - la capture de MAP12 change, comme entre toutes les étapes précédentes : le hasard n'y est pas
    fixé, et les boules de feu des Imps poussent le joueur ;
  - sélecteur ;
  - aucune collision de noms fatale (88 noms globaux, dont les 4 nouveaux ; aucun dans un mod
    connu).
- Test de l'utilisateur : validé (« Test OK », 11/12/2026).

### Étape 3.16 — Le hasard de Kex : vérification et découpage (11/12/2026)

Étape optionnelle, choisie par l'utilisateur (« Faire la 3.16 »), utile surtout aux démos d'origine.

**Vérifié dans les six sources** (notes Kex, « Hasard », avec le tableau) :
- **Kex** :
  - table `1403e2fa0`, identique octet par octet à `rndtable` de Doom et de RE ;
  - index `P_Random` `140668124` (simulation) et `M_Random` `140668134` (ciel), avancés avant chaque
    lecture ;
  - remis à 0 à chaque carte (`P_SetupLevel` `140178df0`), en nouvelle partie, au démarrage et pour
    une démo ; gardés par les sauvegardes (`140171f30`, `1401741a0`) ;
  - environ 70 tirages relevés dans le code machine, y compris dans `A_Scream`, absente de l'export.
- **RE** : même table, mêmes index ; remis à 0 aussi par `P_Start`.
- **Doom64EX** : le générateur de Boom (une graine par usage).
- **DZDoom** (idées) : les générateurs de GZDoom.
- **CE** (indicatif) : ceux d'UZDoom ; la table seulement pour son ciel de feu.
- **Unseen Evil** (indicatif) : ceux d'UZDoom.

**Découpage**
- **3.16a** : le générateur, et tous les tirages de notre code natif (monstres, impacts, BFG,
  laser, plateformes), les dégâts d'impact des missiles et les sons en paire.
- **3.16b** : les armes du joueur (ZScript), `P_DamageMobj`, `P_KillMobj`, `P_SpawnMapThing`, le
  joueur mort et `P_TryMove`.
- **Phases 4 et 5** : les tirages des lumières, des specials et du ciel, à écrire avec eux.

### Étape 3.16a — Le générateur de Kex, l'IA, les attaques et les impacts (11/12/2026)

**Ce qui a changé**
- **`d64_random.cpp`** (nouveau) :
  - la table, `D64_Random` (`P_Random`) et `D64_MRandom` (`M_Random`) ;
  - remise à 0 dans `P_SetupLevel` ; les index sont gardés par les sauvegardes (`g_game.cpp`,
    relus après la carte) ;
  - `D64_PickSound` : un son `$random` est choisi par un tirage, comme les paires de sons de vue
    (27 / 28, 30 / 31) et de mort (40 / 41, 43 / 44) de Kex. UZDoom les tirait avec le `rand()` du
    C.
- **`d64_enemy.cpp`, `d64_mobj.cpp`, `d64_movers.cpp`** : les 19 générateurs d'UZDoom de notre code
  natif sont remplacés par `D64_Random`. L'ordre des tirages, relu dans Kex, était déjà le bon
  (par exemple le sang : 7 tirages par goutte).
- **`A_D64Scream`** devient native, pour le choix du son de mort.
- **`p_map.cpp`** : l'impact d'un missile Doom 64 fait ((r & 7) + 1) × dégâts avec `D64_Random`
  (Kex `140162d00`).
- **`doom64shared.zs`** : fonctions `D64Random` / `D64MRandom` pour les mods ; les explosions des
  boss tirent dans l'ordre de Kex.
- **Commande `d64_random`** : index et prochains nombres ; avec un index (triche), le règle.

**Résultats**
- Compilation : 0 erreur, 0 avertissement (seuls ceux de CMake pour les bibliothèques tierces, à la
  reconfiguration due au nouveau fichier).
- Mini-mod de test (scratchpad) :
  - **Index** : 0 au début de MAP01, 37 une fois réglé, 0 sur MAP02, 200 gardé par une sauvegarde
    rechargée.
  - **Tir d'un Zombieman** sur un tonneau : 15 dégâts depuis l'index 0 (angle sur 2 tirages, puis
    dégâts : ((220 & 7) + 1) × 3), 9 depuis l'index 10 ; l'index avance de 6 (3 pour le tir, 3 pour
    l'impact).
  - **Unmaker** : 10 dégâts depuis l'index 0, 60 depuis l'index 1.
  - **Son de mort** : `death1` depuis l'index 0 (8, pair), `death2` depuis l'index 1 (109, impair).
  - **Graines** : avec deux graines différentes d'UZDoom (7 et 99), un Zombieman et un Imp près du
    joueur font les mêmes 128 tirages, aux mêmes positions.
- Pendant les tests :
  - `developer 3`, laissé dans la configuration de test par la 3.15, est remis à 0 ;
  - une commande de comparaison mal formée a fait tourner Python en boucle 5 minutes, sans fenêtre.
    Elle a été arrêtée.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics, sans erreur ; MAP01 et MAP02 jouées
  identiques au pixel.
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : seuls des monstres, le garde de Strife
    (une autre image de sa marche) et la classe tirée au hasard dans Hexen changent ;
  - DOOM 64 CE (écart d'au plus 4 sur 255 dans un coin) et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms fatale (91 noms globaux, dont les 3 nouveaux).
- Test de l'utilisateur : validé (« Test OK », 11/12/2026).

### Étape 3.16b — Le hasard de Kex pour le joueur, les dégâts, la mort et l'apparition (11/12/2026)

**Vérifié dans Kex**, comparé à RE et Doom64EX (notes Kex, « Hasard ») :
- **Armes du joueur** (`A_Punch` `140166ba0`, `A_Saw` `140166cb0`, `P_GunShot` `140167200`,
  `A_FireShotgun` `140167350`, `A_FireShotgun2` `1401674b0`) : dégâts d'abord, puis l'écart
  d'angle. Notre ZScript suivait déjà cet ordre et ces signes.
- **`P_DamageMobj`** (`14015ec10`) :
  - chute en avant (r & 1), seulement sous 40 de dégâts, si la cible meurt et que l'agresseur est
    64 unités plus bas ;
  - puis un tirage de douleur à **chaque** coup survécu, même sans douleur possible ;
  - rien pour un joueur invulnérable.
- **`P_KillMobj`** (`14015ea20`) : un tirage à chaque mort, joueur compris.
- **`P_SpawnMapThing`** (`140163410`) : l'objet solide coincé est retiré **avant** le tirage de
  durée.
- **`P_DeathThink`** (`140180510`) : phrase `r % 12`, pour tout joueur mort.
- **`P_TryMove`** (`140160e10`) et **`PIT_CheckThing`** (`140164950`) : un missile qui touche un
  objet tirable pendant ce déplacement le blesse aussitôt. C'est le cas du missile du joueur à son
  départ (`P_SpawnPlayerMissile` `140163c20`), comme dans RE (`p_map.c`).
  - **Erreur de la 3.14a** : j'avais noté qu'à bout portant seul le souffle comptait. Le monstre
    prend en fait d'abord des dégâts directs, puis le souffle.

**Ce qui a changé**
- **`doom64shared.zs`** : les armes du joueur et la chute en avant tirent `D64Random`.
- **`p_interaction.cpp`** :
  - `ReactToDamage` tire la douleur de Kex pour une chose `D64PHYSICS` qui survit (pas pour un
    joueur invulnérable) et la passe à `TriggerPainChance` ;
  - chaque mort tire un nombre, avec 0 ou 1 tic de moins à sa première image, joueur compris.
- **`p_mobj.cpp`** : sur une carte Doom 64, la durée du premier état est tirée après le retrait des
  objets coincés.
- **`doom64player.zs`** : la phrase du joueur mort est tirée pour tout joueur, pas seulement le
  joueur local.
- **`d64_enemy.cpp`** : le missile du joueur qui ne peut pas avancer blesse l'objet tirable sur son
  chemin, de ((r & 7) + 1) × ses dégâts (`P_DoMissileDamage`), puis explose.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mini-mod de test (scratchpad) :
  - **Apparition** : MAP01, MAP02 et MAP05 tirent 60, 44 et 102 nombres au chargement, les nombres
    calculés depuis les tables de Kex ; le moteur compte les mêmes objets.
  - **Armes** : pistolet 4 puis 8 dégâts depuis les index 0 et 1, l'index avançant de 5 (dégâts,
    impact sur 3, douleur) ; poing 3 dégâts, index + 7.
  - **Mort** : première image de 5 tics depuis l'index 0 (8, pair), de 4 depuis l'index 1 (109).
  - **Roquette à bout portant** : 20 dégâts directs depuis l'index 0, 120 depuis l'index 1, avant le
    souffle.
  - **Joueur mort** : après 1 800 tics, l'index vaut 2 (la mort, puis la phrase) et la phrase est
    `p_mock_01` (« T'AURAIS PAS DÛ FAIRE ÇA. »).
  - **Graines** : la scène avec un Zombieman et un Imp reste identique avec deux graines d'UZDoom.
  - Les tonneaux de MAP01 (3.15) lancent toujours leur plateforme.
- 40 cartes ; 61 cartes de DOOM64RR ; 4 cartes jouées 900 tics, sans erreur ; MAP01 et MAP02 jouées
  identiques au pixel ; MAP05 change (un monstre meurt autrement : autre suite de tirages).
- Non-régression :
  - les 5 jeux pendant 300 tics, plus Doom II avec `-fast` : seuls des monstres, le garde de Strife
    et la classe tirée au hasard dans Hexen changent ;
  - DOOM 64 CE et Unseen Evil ;
  - sélecteur ;
  - aucune collision de noms fatale (aucun nouveau nom global).
- Test de l'utilisateur : validé (« Test OK », 11/12/2026).

---

## Mise à jour depuis UZDoom après la phase 3 (11/12/2026)

- `trunk` avancé en rapide sur `UZDoom/UZDoom:trunk` (`f7b7f0cf83`), puis **fusionné** (sans rebase)
  dans `doom64`, au début de la phase 4, à la demande de l'utilisateur (« Mise à jour puis 4.1 »).
  Quatre commits amont :
  - réglage de compatibilité `compat_gapsqueeze` (glissement contre un mur en biais calculé comme
    Doom et Boom), activé par les préréglages de compatibilité Doom, Boom et MBF ;
  - démarrage : l'écran de chargement est préparé plus tôt ;
  - deux corrections DeHackEd (munitions lâchées données à moitié, objet lâché 0 de MBF21).

  Sans effet sur Doom 64 : le mode Doom 64 n'active pas `compat_gapsqueeze` et n'a pas de DeHackEd.
- Aucun conflit.
- Compilation : 0 erreur, 0 avertissement.
- Tests :
  - démarrage avec le mod de test ;
  - 40 cartes et 61 cartes de DOOM64RR chargées sans erreur ;
  - MAP01, MAP02, MAP05 et MAP12 jouées 900 tics : captures identiques au pixel à celles de la
    3.16b ;
  - Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen Evil et
    DOOM 64 CE sans erreur ; Strife, Veteran Edition et CE identiques au pixel, ailleurs seuls des
    monstres bougent autrement (hasard) ;
  - sélecteur sans fenêtre d'assertion ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 11/12/2026).

## Phase 4 — Specials, macros et lumières

### Analyse et découpage (11/12/2026)

Demandée par l'utilisateur (« vas-y lance la phase 4 »). Analyse en lecture seule ; aucun code du
moteur modifié. Détail et tableau à six colonnes : notes Kex, « Specials, macros et lumières ».

**Vérifié dans les six sources**
- **Kex** :
  - aiguillage `14017a910`, macros (`14015a450`, `140160cb0`, `14017f4c0`, `14016f460`), ligne 999
    (`14017eb30`) ;
  - specials de secteur (`14017dfb0`) et effets au sol (`14017dd30`) ;
  - copies de lignes et de secteurs, fondus de couleur.
- **DOOM64-RE** : même moteur de macros que Kex. Écarts :
  - le special de la ligne de départ est effacé à la fin et non au lancement ;
  - le 219 ne copie que le côté avant ;
  - le 94 réveille aussi les cadavres ;
  - le 234 change chaque couleur du tag (Kex : la première), à revérifier ;
  - les sols et plafonds instantanés vont à 4 096 unités par tic (Kex : 8 192 et 12 288).
- **Doom64EX** : un lot de macro par tic ; une file de 16 tids jouée par le joueur 0 ; 250 / 251
  fautifs ; ligne 999 relancée au chargement d'une sauvegarde.
- **DZDoom** (idées) : macros converties en scripts ACS pour chaque carte.
- **DOOM 64 CE** (indicatif) : les scripts ACS de DZDoom (`acs/ungec.acs`), file de 16 sans
  activateur.
- **Unseen Evil** (indicatif) : cartes de Doom II, aucun special Doom 64.

**Données**
- IWAD : 673 macros, 5 804 enregistrements, 816 lignes qui lancent une macro.
- DOOM64RR : 1 515 macros, 15 901 enregistrements.
- Jamais utilisés : 17, 93, 205-209.
- Les objets retenus par l'option `0x20` ne sont pas encore gardés au chargement (2.3) ; la table
  MACROS n'est pas encore lue.

**Découpage proposé** (chaque étape revérifiée dans les six sources, compilée, testée, validée et
commitée à part)
- **4.1 Macros** :
  - lecture de MACROS ;
  - moteur de Kex : lots, attente du thinker créé par le dernier special d'un lot, joueur 0 ;
  - file de 4 places (déclencheurs de la 3.15) ;
  - specials 203, 204, 246, 248, 250 et 251 ;
  - ligne 999 au début de la carte ;
  - sauvegarde ; commande `d64_macro`.
- **4.2 Sols, plafonds et plateformes par valeur** : 210, 212, 214, 226-229, 232, 236-239, 241,
  244, 245, 247, 252.
- **4.3 Objets** :
  - objets retenus gardés au chargement, 224 avec le fondu d'apparition ;
  - 242, 93, 94, 202, 231, 233, 249.
- **4.4 Lumières** :
  - lumière additive des secteurs ;
  - specials de secteur, 17, SYNCSPECIALS ;
  - fondus de couleur 234 et 235 ;
  - les tirages de hasard de Kex qui vont avec.
- **4.5 Copies** : 218, 219, 230, 220-223, 205-209. Elles mettent à jour les défilements, les
  plaques d'interrupteur, les couleurs et les drapeaux Doom 64 des lignes et des secteurs.
- **4.6 Caméras, séisme et divers** : 200, 201, 243, 225, 240, 253, 254.
- **4.7 Effets des secteurs** : secrets, dégâts, 666.
- **4.8 Contrôle** : commande `d64_checkmaps` (specials, objets, textures non gérés) ; 40 cartes
  finissables ; DOOM64RR.

### Étape 4.1 — Macros (11/12/2026)

Vérifiée dans les six sources pendant l'analyse de la phase 4 (notes Kex, « Specials, macros et
lumières », avec le tableau). Kex fait comme DOOM64-RE, à deux détails près : le special de la
ligne de départ est effacé dès le lancement, et le numéro de la macro est gardé à part (comme le
correctif `[GEC]` de RE). En plus, le chargement des macros dans `P_SetupLevel` (`140178df0`) :
terminateur forcé au lot 0, aucune macro sous 8 octets.

**Changements**
- **`d64_macros.cpp` / `.h`** (nouveaux) : moteur des macros de Kex (`DDoom64Macros`, thinker de la
  carte sauvegardé avec elle, lancé après les thinkers), attente du thinker créé par le dernier
  special d'un lot, joueur 0 sans activateur, file de 4 places, specials 203 (`DDoom64Delay`), 204,
  246, 248, 250, 251, ligne 999 au début de la carte, commandes `d64_macro` et `d64_debugmacros`.
- **`src/maploader/doom64.cpp`** : `LoadDoom64Macros` ; **`g_levellocals.h`** : enregistrements et
  début de chaque macro.
- **`d64_specials.cpp`** : un special de 256 et plus lance sa macro ; les enregistrements sont joués
  avec la ligne de départ et ses drapeaux du lancement ; un déclencheur dont la ligne n'a rien fait
  va dans la file ; sans activateur, le joueur 0.
- **`d64_movers.cpp`**, délai de sortie : signalés aux macros à leur création.
- **`p_tick.cpp`** (macros après les actions de fin de tic), **`g_level.cpp`** (ligne 999).

**Résultats**
- Compilation : 0 erreur, 0 avertissement du compilateur (seuls les 3 avertissements CMake connus des
  bibliothèques tierces, à cause de la reconfiguration).
- Mesures (`d64_debugmacros 1`) :
  - **MAP01, ligne 1169** (un seul lot) : les 7 enregistrements au tic du lancement, puis la fin ; la
    ligne perd son special et la macro est épuisée (premier lot 0) ; une nouvelle utilisation ne
    fait rien ;
  - **MAP01, ligne 995** (répétable) : le lot 10 finit par un 203 de 45 tics, le lot 20 part 45 tics
    plus tard (tic 2 → 47), le lot 30 (special 0) termine la macro ; la ligne la relance ;
  - **MAP02, ligne 994** : écraseurs aux tics 2, 17, 32 et 47 ;
  - **MAP37, ligne 465** : attente de la porte rapide (16 tics), puis le 246 relance le lot 20 tous
    les 25 tics, compteur 200, 199… ;
  - **sauvegarde** pendant cette boucle puis chargement : même état (compteur 198), et la suite
    arrive aux mêmes tics que sans sauvegarde ;
  - **file** : à MAP01, la clé bleue touchée pendant l'attente (tic 8) met son déclencheur en file ;
    à la fin de la macro (tic 47), il lance la macro 3, jouée au tic suivant, comme Kex ; à MAP02,
    la mort du dernier Demon de tid 75 pendant les écraseurs met son déclencheur en file, puis il
    lance la macro 20 (ligne THINGTRIGGER) avec le Demon mort pour activateur ;
  - **file pleine** : 4 déclenchements d'affilée (Demons tués au même tic) la font paraître vide,
    et aucun ne part : c'est l'anneau de Kex et de RE (indices `& 3`) ;
  - **248** : la ligne 219 de MAP15 arrête la macro 0 qui attendait ; à MAP07, le 248 qui ouvre la
    macro 24 l'arrête sans jouer la suite (Kex lirait l'adresse 0) ;
  - **ligne 999** : au début de MAP20, la macro 16 désactive les macros 19 à 22 (premier lot −10)
    et s'épuise elle-même.
- Les tonneaux de MAP01 (3.15) lancent toujours leur plateforme.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02, MAP05 et MAP12 jouées 900 tics : captures
  identiques au pixel à celles de la fusion.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; Strife et Veteran Edition identiques au pixel ; ailleurs, seuls des
  monstres ou la classe de Hexen changent (hasard) ; CE varie d'un lancement à l'autre (un second
  lancement est identique à celui d'avant la 4.1) ; sélecteur ; aucune collision de noms fatale.
- Beaucoup de macros utilisent des specials des étapes suivantes (224, 218-223, 230, 235…) :
  ceux-là ne font encore rien (message en mode `developer`).
- Test de l'utilisateur : validé (« Test OK », 12/12/2026).

### Étape 4.2 — Sols, plafonds et plateformes par valeur (12/12/2026)

Demandée par l'utilisateur (« Lancer la 4.2 »).

**Vérifié dans les six sources** (notes Kex, « Sols, plafonds et plateformes par valeur », avec le
tableau). La décompilation de `EV_DoFloor` mélange ses cas : leur code machine a été relu avec un
petit script Ghidra (`DumpKexAsm.java`, hors dépôt).
- **Kex** :
  - sols relatifs (212, 228, 229) ou à une hauteur (247, 244) ;
  - plafonds relatifs (210, 226, 227) ou à une hauteur (252, 245) ;
  - 232 écrase une fois ;
  - plateformes 236-239, bornées par le sol ;
  - séparation 214 / 241 : 2 unités par tic, muette, les deux plans reviennent si un objet gêne ;
  - mouvements muets à partir de 12 288 (sols) et 8 192 (plafonds) unités par tic.
- **DOOM64-RE** : mêmes mécanismes, mais « instantané » = 4 096, plateformes non bornées, sens du
  244 / 247 sur la hauteur exacte.
- **Doom64EX** : instantané = vitesse × 2 048 ; le 239 va à la vitesse du 238 ; bornes comme Kex.
- **DZDoom** (idées) et **DOOM 64 CE** (indicatif) : specials de ZDoom dans des scripts ACS
  (`Floor_MoveByValue`, `Ceiling_RaiseByValue`…).
- **Unseen Evil** (indicatif) : aucune carte Doom 64.

**Changements**
- **`d64_movers.cpp` / `.h`** :
  - types `floorCustom`, `floorCustomToHeight`, `ceilCustom`, `ceilCrushAndRaiseOnce`,
    `ceilCustomToHeight`, `platCustomDownUp`, `platCustomDownUpFast`, `platCustomUpDown`,
    `platCustomUpDownFast` ;
  - thinker `DDoom64Split` et `D64_SplitSector` ;
  - seuils de son de Kex à la place de l'ancien seuil commun de 4 096 (sans effet sur les specials
    de base, tous plus lents).
- **`d64_specials.cpp`** : 210, 212, 214, 226-229, 232, 236-239, 241, 244, 245, 247 et 252, aux
  vitesses de Kex.
- **`d64_debug.cpp`** : commande de test `d64_special <numéro> <tag> [macrointeger] [ligne]`
  (triche).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures, tic par tic (MAP01, secteur 80 : sol 0, plafond 176) :
  - 210 : plafond 176 → 240 en 32 tics ; 210 avec −32 : 240 → 208 ; 226 : 8 par tic ; 227 avec
    −100 : 240 → 140 d'un coup ;
  - 212 : sol 0 → 40 en 14 tics (dernier pas d'une unité) ; 228 : 12 par tic ; 229 avec 100 : d'un
    coup ;
  - 247 : sol → 64 à 3 par tic ; 244 : → 0 d'un coup ; 252 : plafond → 200 à 2 par tic ; 245 :
    → 150 d'un coup ;
  - 236 : descente de 32 à 8 par tic, attente de 90 tics, remontée, arrêt ; 238 : l'inverse ;
    237 / 239 : 16 par tic ; 236 avec −32 : rien ne bouge (point bas borné au sol, comme Kex) ;
  - 232 (MAP02, secteur 215) : 128 → 8 à 8 par tic, puis remonte à 128 et s'arrête ;
  - 241 (MAP02, secteur 40, fermé) : s'ouvre de 64 (sol 0, plafond 128) à 2 par tic ; refermé sur
    le joueur, il ne bouge plus, sans dégâts ;
  - 214 (MAP04, secteur 27) : sol et plafond descendent ensemble de 128 à 2 par tic.
- Vraies macros :
  - MAP04, ligne 197 : les quatre ascenseurs partent ensemble ; la macro attend le dernier, de
    valeur 0, qui finit au tic suivant comme dans Kex ;
  - MAP02, ligne 1943 : le plafond monte de 128 (la macro attend la fin du dernier secteur), puis le
    227 le fait tomber d'un coup, le 244 met les sols à −96 et le 210 le remonte.
- Mesures de la 4.1 inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02, MAP05 et MAP12 jouées 900 tics : captures
  identiques au pixel à celles de la 4.1.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur (seuls le hasard des monstres et la petite variation de CE d'un
  lancement à l'autre changent) ; sélecteur ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 12/12/2026).

### Étape 4.3 — Objets retenus et specials des objets (12/12/2026)

Demandée par l'utilisateur (« Lancer la 4.3 »).

**Vérifié dans les six sources** (notes Kex, « Objets », avec le tableau) :
- **Kex** :
  - liste des objets retenus (`P_SpawnMapThing` `140163410`, difficulté vérifiée d'abord, option
    `0x20` effacée, liste jamais vidée) ;
  - 224 (fondu + 8 par tic, drapeaux mis de côté, Spectre à 48 avec `MF_SHADOW`) ;
  - fondu `MobjFade` (`140164140` / `140164040` : un objet compté retiré baisse le total des objets
    à ramasser, car `MF_COUNTITEM` vaut `0x800000` dans Doom 64) ;
  - 242, 93, 94 (sans les cadavres), 202 / 231 (`1401646c0`), 233, 249 (télé-fragmentation,
    `14017e7c0`).
  - **`P_SpawnMissile` ne vérifie la place au départ que si le missile a une cible** : les
    fléchettes partent des niches des murs.
- **DOOM64-RE** : 242 sur tous les objets du tid, en leur retirant aussi `MF_SOLID` ; 94 réveille
  les cadavres ; place des missiles toujours vérifiée ; 249 met l'objet à la hauteur de la
  destination.
- **Doom64EX** : 224 retire un objet solide sans place et donne un temps de réaction de 18 ; 94
  ressuscite les cadavres ; 249 par `P_TeleportMove`.
- **DZDoom** (idées) et **DOOM 64 CE** (indicatif) : specials de ZDoom dans des scripts ACS.
- **Unseen Evil** (indicatif) : aucune carte Doom 64.

**Changements**
- **`src/maploader/doom64.cpp`**, **`g_levellocals.h`** : objets retenus gardés dans
  `Doom64HeldThings`, convertis comme les autres, sans l'option.
- **`d64_things.cpp` / `.h`** (nouveaux) : 224, 242, 93, 94, 233, 249 et `D64_StartFade` (crée le
  `Doom64MobjFade`, le signale aux macros, et donne le style translucide à un objet opaque le temps
  du fondu).
- **`d64_enemy.cpp`** : `D64_SpawnTrapMissile` (202, 231) ; `D64_SpawnMissile` ne vérifie plus la
  place sans cible, comme Kex.
- **`doom64shared.zs`** : `Doom64MobjFade` rend les drapeaux mis de côté et le style normal, et
  baisse le total des objets au retrait.
- **`doom64markers.zs`** : `Doom64Dart`, `Doom64TracerMissile` ; **`sndinfo.txt`** : sons 10, 73, 74.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures :
  - **224** (MAP01, tid 50) : le sergent et les deux objets apparaissent à l'opacité 8, puis 16…
    144 au tic 20, 255 au tic 40 ; ni touchable ni ramassable avant, style normal rendu à la fin ;
    le second sergent n'est pas prévu pour cette difficulté ; un second 224 les refait apparaître ;
  - **242** : 255 → 247 → 239… → 111 en 18 tics, puis retrait ; le sergent reste solide ;
  - **93 / 94** (MAP09, tid 30) : `MF5_NOINFIGHTING` retiré ; les Mancubus endormis prennent le
    joueur pour cible et passent à leur état de vue ;
  - **202** (MAP02, tid 19) : deux fléchettes dans l'angle des lanceurs (225°), à 16 par tic ;
  - **231** : traceurs à 32 au-dessus des lanceurs, visés sur le joueur ; ils explosent au départ,
    car leur boîte (11) touche le mur en diagonale à 14,1 unités, comme dans Kex ;
  - **233** : le joueur ne bouge pas pendant 45 tics ;
  - **249** (MAP01, tid 20) : téléporté sans brouillard à (256, −1344), angle 180 ; un Zombieman à
    l'arrivée reçoit 10 000 de dégâts ;
  - **vraie macro** (MAP01, ligne 232) : le 224 du lot 40 fait apparaître le tid 50, et la macro
    attend la fin de leur fondu (32 tics).
- Mesures des 4.1 et 4.2 inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02, MAP05 et MAP12 jouées 900 tics : captures
  identiques au pixel à celles de la 4.2.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur (seul le hasard des monstres change) ; sélecteur ; aucune collision
  de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 12/12/2026).

### Étape 4.4 — Lumières des secteurs (12/12/2026)

Demandée par l'utilisateur (« Lancer la 4.4 »).

**Vérifié dans les six sources** (notes Kex, « Lumières », avec le tableau) :
- **Kex** :
  - `P_AddSectorSpecial` (`14017dfb0`), appelé par `P_SpawnSpecials` **après** les objets ;
  - les thinkers scintillement, feu, strobe, variation, chaîne et synchronisation (table de saut de
    `140160240` relue dans le code machine) ;
  - les fondus de couleur (`140160700` / `140160650`) ;
  - la table LIGHTS (base, couleur réglée, couleur affichée, tag) ;
  - le 235 fait varier aussi les entrées grises (code machine : 5 appels sans test).
- **DOOM64-RE** : mêmes lumières ; un thinker qui s'arrête laisse la lumière ; le special 1 est
  effacé ; la synchronisation laisse 203 et 205 ; le 234 dans l'autre sens ; le 235 seulement pour
  les couleurs ≥ 256.
- **Doom64EX** : la variation dépasse son maximum de 2 (corrigé par Kex, selon Kaiser) ;
  générateur de Boom.
- **DZDoom** (idées) et **DOOM 64 CE** (indicatif) : thinkers de GZDoom / ZScript et scripts ACS.
- **Unseen Evil** (indicatif) : aucune carte Doom 64.

**Changements**
- **`d64_lights.cpp` / `.h`** (nouveaux) :
  - lumière d'un secteur gardée en gris dans ses couleurs additives, que le rendu d'UZDoom ajoute
    déjà au texel comme Kex ;
  - thinkers de Kex et tirages de hasard ; SYNCSPECIALS ;
  - specials 17, 234, 235 ; sauvegarde des données Doom 64 des cartes.
- **Chargeur** : special Doom 64 des secteurs (`Doom64SectorSpecials`), tags de la table LIGHTS ;
  lumières lancées après les objets (`maploader.cpp`).
- **`d64_colors.cpp`** : fondus de couleur appliqués à la table, couleurs recalculées une fois par
  tic si elle change, et au chargement d'une partie avec le facteur du fondu d'entrée s'il tourne.
- **`d64_movers.cpp`** : les sols et plateformes qui changent le special du secteur (37, 59, 22)
  utilisent le special Doom 64. **`d64_debug.cpp`** : `d64_sector` affiche le special Doom 64 et
  la lumière.
- **`p_saveg.cpp`**, **`p_tick.cpp`**, **`g_levellocals.h`**.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (test mod : lumière et couleur d'un secteur à chaque tic) :
  - **tirages au chargement** : MAP01 67, MAP02 55, MAP05 117, soit ceux des objets plus ceux des
    lumières calculés depuis les données ;
  - **1** : 32 pendant 33 ou 1 tics, 0 pendant 1 à 8 tics ;
  - **8 / 9 / 11** : + 2 tous les 2 tics jusqu'à 32 / 48 / 48, puis − 2 ;
  - **strobes** : 208 et 202 à 127 pendant 1 tic, sombres 6 et 3 tics ; 3, 2 et 206 à 16 pendant 3
    tics, sombres 30, 15 et 90 tics ;
  - **17** : une valeur de 0 à 31 tous les 3 tics ;
  - **205** (MAP01, MAP03) : + 2 par tic jusqu'à 48, puis − 2 ;
  - **SYNCSPECIALS** (MAP05) : le secteur 66 a toujours la lumière du secteur 59 ;
  - **special de ligne 17** : strobe 16 / 3 tics, sombre 30 ;
  - **235** (MAP01) : en 64 tics, la couleur du sol du secteur 80 devient exactement celle du
    secteur 59 ; **234** (MAP30) : le bas des murs du secteur 42 passe du noir à l'orange de la
    lumière 263 ;
  - **vraie macro** (MAP01, ligne 232) : le lot 20 attend son fondu de couleur 65 tics ;
  - **sauvegarde** pendant un fondu de couleur puis chargement : le fondu finit au même tic sur la
    même couleur, sans saut de couleur au chargement.
- Mesures des 4.1 à 4.3 et des tonneaux de MAP01 (3.15) inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02, MAP05 et MAP12 jouées 900 tics, sans erreur.
  MAP01 et MAP05 sont identiques au pixel. MAP02 (32 pixels) et MAP12 changent : les lumières
  bougent, et leurs tirages au chargement décalent la suite du hasard des monstres.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; sélecteur ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (choix « 4.4 validée, puis 4.5 », 12/12/2026). Il a aussi filmé
  MAP01 dans les deux moteurs, à l'endroit de l'armure bleue :
  - Kex : en prenant l'armure, la salle bleue devient brune aussitôt, puis « You found a secret
    area! » s'affiche ;
  - UZDoom-64 : la salle reste bleue, sans message.
  - Cause : l'armure (objet 99, tid 49, « au toucher ») lance la ligne 1139, donc la macro d'index 4.
    Cette macro joue `204` (43) puis `222` sur le tag 47 : copie des cinq couleurs du secteur 149
    (couloir brun) vers les secteurs 98 et 99 (salle bleue). Le 222 n'existe pas encore : il arrive
    à l'étape 4.5. Le message vient du drapeau secret (`0x20`) du secteur 98 : étape 4.7.

### Étape 4.5a — Copies de secteur et couleurs par valeur (12/12/2026)

Demandée par l'utilisateur après son essai de la 4.4 (choix « 4.4 validée, puis 4.5 ») : la salle
de l'armure bleue de MAP01 restait bleue, parce que sa macro utilise le 222. La 4.5 est coupée en
deux : 4.5a (copies de secteur 220-223, couleurs 205-209), puis 4.5b (copies de ligne 218, 219, 230
et défilements).

**Vérifié dans les six sources** (notes Kex, « Copies de secteur et couleurs par valeur », avec le
tableau) :
- **Kex** : `140162740` (copies), `1401628f0` (couleurs), `P_AddSectorSpecial` `14017dfb0` ;
  source = premier secteur de tag `macrointeger`, destinations = secteurs du tag de la ligne,
  réussite seulement avec une destination ; le 221 démarre toujours le thinker du special copié.
- **DOOM64-RE** : mêmes copies ; le 221 seulement si le special change ; 205-209 appelés avec les
  arguments inversés.
- **Doom64EX** : comme Kex.
- **DZDoom** (idées) et **DOOM 64 CE** (indicatif, lu en mémoire) : `SectorCopy`, qui copie les
  couleurs déjà calculées ; CE saute le 221 si le secteur a déjà une lumière et compte un secret de
  plus quand le 220 copie ce drapeau.
- **Unseen Evil** (indicatif) : aucune carte Doom 64.

**Changements**
- **`d64_copies.cpp` / `.h`** (nouveaux) : `D64_ModifySector` (220 drapeaux, 221 special et
  thinker, 222 couleurs, 223 sol et plafond) et `D64_ModifySectorColor` (205-209). Les couleurs
  sont recalculées à la fin du tic, sans fondu.
- **`d64_specials.cpp`** : cases 205-209 et 220-223. **`d64_debug.cpp`** : `d64_sector` affiche
  aussi les entrées de la table de chaque couleur et le plafond.
- **Correction de la 4.4** (`d64_lights.cpp`) : les variations 8, 9 et 11 s'arrêtaient à 0 après
  leur premier cycle. La lumière gardée ne descend pas sous 0, donc « lumière − 2 < 0 » n'était
  jamais vrai. Dans Kex (`14015fa00`, relu), la lumière passe un instant à − 2 puis revient au bas
  et remonte. Le pas est maintenant comparé avant d'être gardé. Les mesures de la 4.4 ne
  regardaient qu'un cycle et ne l'avaient pas vu.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (`tests_45a.ps1`) :
  - **armure bleue de MAP01** (le cas de l'utilisateur) : au tic où le joueur prend l'armure, la
    macro d'index 4 joue `204` (43) et `222` (47) ; dès le tic suivant, les secteurs 98 et 99 ont
    les entrées 386-389 du secteur 149, et la couleur du sol passe de `4c4cff` à `5b4530`. Les
    captures depuis le couloir, porte secrète ouverte, montrent la salle bleue puis brune, comme la
    vidéo de Kex de l'utilisateur ;
  - **221** : MAP01 ligne 232, lot 40 : le secteur 80 reçoit le 208 du secteur 151 (127 pendant
    1 tic, sombre 6) ; MAP03 ligne 458 : le secteur 69 reçoit la variation 9 du secteur 70 ;
  - **223** : MAP02 ligne 286 : le secteur 33 prend le sol et le plafond `SFLATB` du secteur 37 ;
  - **220** : MAP07 ligne 684 : le secteur 202 prend les drapeaux `0x45` du secteur 204 ;
  - **205-209** : les cinq entrées des secteurs du tag 47 prennent les valeurs données ;
  - sans source ou sans destination : rien ne change, le special échoue ;
  - **sauvegarde** après l'armure, puis chargement : mêmes entrées. La couleur affichée passe de
    `5b4530` à `5d4631`, comme avant : le fondu d'entrée s'arrête un pas avant la valeur pleine, et
    un chargement applique la valeur pleine (2.5e) ;
  - **variations** sur 230 tics : 8 de 0 à 32, 9 de 0 à 48, 11 entre ses bornes tirées, sans fin
    (MAP01 secteurs 59, 68, 31 ; MAP03 secteur 70).
- Mesures de la 4.4 relancées (`tests_44.ps1`) : mêmes valeurs (tirages au chargement 67 / 55 / 117,
  strobes, feu, chaîne, SYNCSPECIALS, 234, 235, macro, sauvegarde).
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02, MAP05 et MAP12 jouées 900 tics, sans erreur.
  MAP01, MAP02 et MAP05 sont identiques au pixel à la 4.4. MAP12 change : ses 17 variations 11 tirent
  maintenant au hasard à chaque bout de cycle, ce qui décale le hasard des monstres.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur (mêmes petits écarts qu'à la 4.4 : monstres, messages) ; sélecteur ;
  `modcheck` ; aucune collision de noms fatale.
- Deux lancements de test sur une centaine (`c45_armor`, puis `c44_seq03`) se sont bloqués juste
  après le chargement de la carte, avant le tic 0, sans rien dans le journal. Les mêmes tests,
  relancés (trois fois pour `c44_seq03`), passent avec les mêmes valeurs. À surveiller.
- Test de l'utilisateur : validé (« Test OK », 12/12/2026).

### Étape 4.5b — Copies de ligne et défilements (14/12/2026)

Demandée par l'utilisateur (« Lancer la 4.5b »).

**Vérifié dans les six sources** (notes Kex, « Copies de ligne et défilements », avec le tableau) :
- **Kex** :
  - `1401625a0` : source = première ligne de tag `macrointeger`, réussite dès qu'elle existe ;
    218 garde le `TWOSIDED` de la ligne ; 219 copie aussi le côté arrière d'une ligne à deux faces ;
    230 copie le mot special ;
  - `14017d950` : les murs défilants sont ceux de la liste du début de la carte, drapeaux relus à
    chaque tic ; les sols et plafonds de **tous** les secteurs sont relus à chaque tic.
- **DOOM64-RE** : mêmes copies, mais le 219 ne copie que le côté avant ; les sols défilants sont
  aussi pris dans une liste du début.
- **Doom64EX** : comme Kex, et le 219 retire en plus les drapeaux d'interrupteur sans texture.
- **DZDoom** (idées) et **DOOM 64 CE** (indicatif, lu en mémoire) : `LineCopy`, qui copie les
  drapeaux et le special d'UZDoom.
- **Unseen Evil** (indicatif) : aucune carte Doom 64.

**Changements**
- **`d64_copies.cpp` / `.h`** :
  - `D64_ModifyLine` (218, 219, 230) ;
  - textures des côtés gardées en numéros de la liste des textures, comme Kex
    (`Doom64SideTextures`, sauvegardé), et textures d'UZDoom refaites par
    `D64_ApplySideTextures` ;
  - drapeaux d'UZDoom d'une ligne refaits par `D64_TranslateLineFlags`.
- **Chargeur** (`doom64.cpp`) : ces règles, qui y étaient, sont déplacées dans `d64_copies.cpp`.
- **`d64_scroll.cpp`** : un défileur pour chaque mur de la liste de Kex, même à vitesse nulle
  (`D64_UpdateLineScroller` après le 218) ; sols et plafonds démarrés, changés ou arrêtés par le
  220 (`D64_UpdateSectorScrollers`).
- **`d64_switches.cpp`** et **`hw_walls.cpp`** : interrupteurs et plaques par numéro de texture.
- **`d64_debug.cpp`** : `d64_line` affiche les textures Doom 64 des côtés.
- **Correction de la 2.5b** : les 15 plaques de l'IWAD qui prennent leur texture dans le milieu
  caché d'une ligne à deux faces (exemple : MAP02, ligne 286) n'étaient pas dessinées et ne
  basculaient pas.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (`tests_45b.ps1`) :
  - **MAP01**, interrupteur 1169 : le 219 puis le 218 enlèvent la grille 1062. Elle perd
    DRAWMASKED et BLOCKING, et prend les textures et l'état « vue » de la ligne 41. Captures avant
    et après : la grille disparaît, le passage s'ouvre ;
  - **MAP08**, ligne 1265 : les lignes 1222-1224 reçoivent un special (230), la texture `SWXSDA`
    (219) et les drapeaux de plaque (218). Captures : les plaques apparaissent sur les piliers ;
  - **MAP02**, ligne 1786 : au lot 80 (tic 667), les lignes 1780 et 1411 reçoivent le mot `0xc115`.
    Utiliser ensuite la ligne 1780 lance la macro 21 ;
  - **MAP03**, ligne 316 : le 219 copie les textures `?` de la ligne 443 sur les lignes 401 et 402 ;
  - **MAP02**, ligne 286 : la plaque `SWXSAA` est dessinée, puis bascule sur `SWXSAB` avec le son ;
  - **DOOM64RR MAP08** : le 218 ajoute DRAWMASKED aux lignes 5125 et 5127, et leur milieu `OSCAR`
    apparaît ;
  - **DOOM64RR MAP29** : le 218 de la ligne 3244 arrête le défilement des lignes 3236-3238 (décalage
    figé à − 12) et les rend bloquantes. Lancé par `d64_special`, car la macro 21 ne peut pas
    démarrer pendant que la macro 20 tourne, comme dans Kex ;
  - **220** (MAP01) : le sol du secteur 7 se met à défiler (+ 1 par tic vers le nord), puis
    s'arrête et revient à 0 ;
  - **sauvegarde** après la grille, puis chargement : mêmes drapeaux, numéros et textures.
- Mesures des 4.4 et 4.5a relancées : inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02 et MAP05 jouées 900 tics, identiques au pixel à
  la 4.5a. MAP12 change de quelques milliers de pixels, mais deux lancements du même moteur en
  donnent déjà autant : cette capture n'est pas reproductible au pixel près.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen (classe du joueur tirée au hasard),
  Strife, Strife Veteran Edition, Unseen Evil, DOOM 64 CE sans erreur ; sélecteur ; `modcheck` ;
  aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 14/12/2026).

### Étape 4.6 — Analyse et découpage (14/12/2026)

Demandée par l'utilisateur (« Lancer la 4.6 »). Vérifiée dans les six sources (notes Kex,
« Séisme, ligne au hasard, menu et logo »).

- **Kex** :
  - caméras 200 / 201 (`1401540f0`, thinker `AimCamera` `140153eb0`) : la caméra du joueur devient
    le premier objet du tid ; le 200 la tourne vers le joueur d'au plus 5° par tic ;
  - caméra mobile 243 (`140154630`) : 164 tics par segment, 1° par tic d'angle et d'inclinaison ;
    s'arrête sans point suivant ; réussit toujours ;
  - pendant une vue de caméra, ni arme (`140191220`) ni flash d'écran (`140197240`, drapeau `0x10`
    du joueur) ;
  - séisme 225 (`140162330`, code machine relu), ligne au hasard 240, menu 253
    (`g_unlockfeatures`), logo 254 (fondu du fond du ciel).
- **DOOM64-RE** : mêmes caméras (mais le 200 saute directement vers le joueur : test toujours
  vrai), séisme ± 0,7° et ± 2 unités, 240 limité à 16 lignes et bloqué pendant une macro.
- **Doom64EX** : séisme et caméras comme Kex.
- **DZDoom** et **DOOM 64 CE** : séisme et caméras d'UZDoom par ACS (`QuakeEx`, `ChangeCamera`).
- **Unseen Evil** : aucune carte Doom 64.
- **Données** : 225 (50 fois, 18 cartes), 200 / 201 (4 cartes), 243 (MAP32, MAP33), 240 (4
  lignes), 253 (MAP32), 254 (MAP33). Les cartes rendent la vue au joueur par un 200 sur le tid de
  son départ.
- **Découpage** : 4.6a (225, 240, 253, 254), puis 4.6b (caméras 200, 201, 243).

### Étape 4.6a — Séisme, ligne au hasard, menu et logo (14/12/2026)

**Changements**
- **`d64_view.cpp` / `.h`** (nouveaux) : thinker `DDoom64Quake` (deux tirages par tic, valeurs de
  Kex, rangé avec les lumières pour tourner avant les objets comme dans la liste de Kex) ;
  décalages ajoutés à la vue (`r_utility.cpp`) et à l'arme d'un joueur au sol (`hw_weapon.cpp`),
  multipliés par le réglage `r_quakeintensity` d'UZDoom ; son 83 en boucle jusqu'à la fin ;
  `d64_debugquake`.
- **`d64_specials.cpp`** : 225, 240, 253 (`d64_unlockfeatures`), 254 (échoue ; le fondu du fond du
  ciel viendra en phase 5).
- **`filter/doom64/sndinfo.txt`** : son 83 (`doom64/misc/quake`, volume 0,741).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (`tests_46a.ps1`) :
  - **225** (10 tics, MAP01) : 9 secousses (tics 69 à 77), angle + 1,4062° ou presque 0, hauteur
    + 4 ou presque 0, puis retour de la vue au tic 78 ; son en boucle, arrêté à la fin ;
  - captures un tic après l'autre : la scène et l'arme bougent avec les valeurs du tic ;
  - **vraie macro** (MAP03, ligne 775) : le lot 60 lance un séisme de 15 tics au tic 130, le lot 65
    attend sa fin (tic 145) ;
  - **240** (MAP02, ligne 1304) : valeur 149 de la table, 149 % 4 = 1, la ligne 1466 est utilisée
    et lance la macro 10 ; la ligne 1304 perd son special ;
  - **253** : `d64_unlockfeatures` passe à vrai ; **254** : échoue ;
  - **sauvegarde** pendant un séisme de 30 tics, puis chargement : il reprend au même tic avec les
    secousses restantes.
- Mesures des 4.4, 4.5a et 4.5b relancées : inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02 et MAP05 jouées 900 tics, identiques au pixel à
  la 4.5b (MAP12 : écart de lancement à lancement, comme avant).
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; sélecteur ; `modcheck` ; aucune collision de noms fatale. Strife
  hésite entre deux positions d'un garde d'un lancement à l'autre (vérifié : deux relances du même
  moteur donnent l'une puis l'autre).
- Test de l'utilisateur : validé (« Test OK », 14/12/2026).

### Étape 4.6b — Caméras (15/12/2026)

Demandée par l'utilisateur (« Lancer la 4.6b »). Vérifiée à l'analyse de la 4.6 (notes Kex,
« Caméras »), avec en plus `P_SpawnPlayer` (`1401631e0`) : le joueur prend le tid de son départ.

**Changements**
- **`d64_view.cpp` / `.h`** : 200 et 201 (`D64_SetAimCamera`, thinker `DDoom64AimCamera`, 5° par
  tic), 243 (`D64_SetMovingCamera`, thinker `DDoom64MoveCamera`, 1° par tic, 164 tics par
  segment, pas en virgule fixe), sur la caméra du joueur d'UZDoom (`player_t::camera`) ;
  `D64_ViewFromCamera`.
- **`d64_colors.cpp`** : pas de flash d'écran pendant une caméra.
- **`doomdata.h`**, **`p_mobj.cpp`** : dans les cartes Doom 64, le joueur prend le tid de son
  départ (`FPlayerStart::tid`), comme Kex. UZDoom ne le faisait pas : le 200 qui rend la vue au
  joueur ne le trouvait pas.
- **`doom64markers.zs`** : `Doom64Camera` a `CameraHeight 0` (œil à la hauteur de la caméra,
  comme Kex ; UZDoom le met à mi-hauteur).
- **`d64_debug.cpp`** : `d64_player` affiche la caméra de la vue. **`d64_colors.h`**,
  **`d64_scroll.h`** : `player_t` déclaré `class`, comme dans UZDoom (sinon MSVC ne relie pas les
  fonctions qui le prennent).

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (`tests_46b.ps1`) :
  - **MAP01**, interrupteur 995 (macro 1) : la vue passe à la caméra 16 (couloir de la porte au
    visage bleu, sans arme), puis, 45 tics plus tard, le 200 sur le tid 6 la rend au joueur (avec
    son arme). Captures avant et après ;
  - **200 sur une caméra** : elle fait face au joueur (25,2°), puis le suit quand il bouge
    (29,1°, 30,5°) ; `201 6` rend la vue au joueur ;
  - **MAP33** (écran titre) : la vue passe à la caméra 50, puis vole avec la caméra 100 le long
    des caméras 101 à 111, tournée et inclinée vers son point de départ ; captures du combat
    survolé ;
  - **MAP32** : l'armure bleue lance le 243 : la vue part de la place et de l'angle du joueur
    (90°), se tourne vers le sud de 1° par tic, vole jusqu'à la caméra 102 en 164 tics, puis reste
    là ;
  - **sauvegardes** pendant le vol de l'écran titre et pendant la caméra de MAP01 : après le
    chargement, le vol reprend ; la macro de MAP01 rend ensuite la vue au joueur.
- Mesures des 4.4 à 4.6a relancées : inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02 et MAP05 jouées 900 tics, identiques au pixel à
  la 4.6a.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; sélecteur ; `modcheck` ; aucune collision de noms fatale. Un
  lancement de CE n'a laissé aucun journal ; relancé, il démarre MAP01 sans erreur.
- Test de l'utilisateur : validé (« Test OK », 15/12/2026).

### Étape 4.7 — Secrets, dégâts, 666 et écrasement (15/12/2026)

Demandée par l'utilisateur (« Lancer la 4.7 »).

**Vérifié dans les six sources** (notes Kex, « Secrets, dégâts, 666 et écrasement », avec le
tableau) :
- **Kex** : `P_PlayerInSpecialSector` (`14017dd30`, appelé dans `P_PlayerThink` avant le test de
  mort), total des secrets (`14017e3c0`), 666 dans `P_ChangeSector` (`1401557f0`, mode 2 :
  `0x7fffffff`), écrasement (`1401555f0` : tas de chair `A027` et son 23 pour un cadavre au repos,
  sang de Kex sinon).
- **DOOM64-RE** : mêmes règles ; dégâts au rythme du jeu (`gametic`) et non de la carte.
- **Doom64EX** : comme Kex (666 : 99 999).
- **DZDoom** et **DOOM 64 CE** : secrets et dégâts d'UZDoom ; CE remplace le 666 par un special
  d'UZDoom qui tue au sol.
- **Unseen Evil** : aucune carte Doom 64.

**Changements**
- **`d64_scroll.cpp`** : `D64_PlayerInSpecialSector` gère maintenant les secrets (compteurs
  d'UZDoom par `P_GiveSecret`, message de Doom64.kpf, sans son) et les dégâts 5 / 10 / 20, avec la
  combinaison et le tirage de Kex.
- **`d64_lights.cpp`** : les secteurs secrets comptent dans le total au chargement.
- **`d64_mobj.cpp` / `.h`**, **`p_map.cpp`** : `D64_Crunch`, appelé par `P_DoCrunch` dans les
  cartes Doom 64 : 666 (mort immédiate, même pour un mécanisme qui n'écrase pas) et sang de Kex
  (`Doom64Blood`, quatre tirages de Kex) au lieu du sang d'UZDoom.
- **`doom64base.zs`**, **`doom64player.zs`** : état `Crush` (`A027 A`, son 23) des monstres et du
  joueur Doom 64. Avant, un cadavre écrasé restait aplati avec son image de cadavre.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- Mesures (`tests_47.ps1`, santé du joueur tic par tic avec `d64pwatch`) :
  - **secret** (MAP01, salle de l'armure bleue) : secrets 0/4 puis 1/4 une seule fois, drapeau
    retiré, message « Vous avez trouvé une zone secrète ! » (langue du jeu) ;
  - **dégâts 5** (MAP04 secteur 32) : aux tics 32, 64, 96 ; **10** (MAP13 secteur 182) : aux tics
    32 et 64, plus rien après la combinaison ; **20** (MAP08 secteur 50) : aux tics 32 et 64, plus
    rien sur 260 tics avec la combinaison ;
  - **666** (MAP28 secteur 10) : le plafond (43, qui n'écrase pas) descend ; au tic 61 il coince le
    joueur, mort aussitôt (santé − 999 920) ; le cadavre devient un tas de chair (son 23) et le
    plafond finit sa course ;
  - **écraseur** hors 666 (25, MAP04) : du sang tous les 4 tics.
- Mesures des 4.4 à 4.6b relancées : inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02 et MAP05 jouées 900 tics, identiques au pixel à
  la 4.6b.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; sélecteur ; `modcheck` ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (« tout fonctionne correctement pour l'instant », 15/12/2026).

### Étape 4.8 — Contrôle des cartes et données inconnues (15/12/2026)

Demandée par l'utilisateur (« Lancer la 4.8 »).

**Vérifié dans les six sources** (notes Kex, « Données inconnues et contrôle des cartes », avec le
tableau) :
- **Kex** :
  - aiguillage de `P_UseSpecialLine` (`14017a910`) : 99 cas, 0 compris. UZDoom-64 les gère tous
    depuis la 4.7 (comparaison automatique des listes).
  - les autres numéros ne font rien et écrivent « Unknown Special » dans la console ;
  - specials de secteur (`14017dfb0`) : message « Unknown Sector Special » ;
  - objets inconnus (`140163410`, table `1403e9540`) : rien n'apparaît, sans message ;
  - macro absente : rien ;
  - cartes suivantes absentes : fin du jeu (`14013e5c0`).
- **DOOM64-RE** : specials inconnus sans message ; objet inconnu : erreur fatale ; macro absente :
  lecture hors du tableau.
- **Doom64EX** : avertissements dans la console comme Kex ; objet inconnu : erreur fatale.
- **DZDoom**, **DOOM 64 CE** : cartes converties, objet « Unknown » de GZDoom ou d'UZDoom.
- **Unseen Evil** : aucune carte Doom 64.

**Changements**
- **`d64_checkmaps.cpp`** (nouveau) : commande `d64_checkmaps [carte]`. Elle lit les cartes Doom 64
  des fichiers chargés sans les charger et liste :
  - « to do » : ce que Kex fait et pas encore UZDoom-64 ;
  - « unknown to the Kex engine » : ce que Kex ne connaît pas non plus ;
  - des notes : sorties de chaque carte, cartes absentes, carte sans sortie, verrou sans sa clé,
    numéros d'objets d'UZDoom.
- **`d64_specials.cpp` / `.h`** : `D64_IsKnownSpecial`, les 98 numéros de Kex. Les autres ne font
  rien, avec le message de Kex et le mot entier.
- **`d64_lights.cpp` / `.h`** : `D64_IsKnownSectorSpecial` et le message de Kex.
- **`p_mobj.cpp`** : dans une carte Doom 64, un numéro d'objet qu'aucun MAPINFO ne connaît ne fait
  plus rien apparaître (avant : l'objet « Unknown » d'UZDoom).
- **`d64_macros.cpp`** : le message de macro absente reste dans la console.
- Ces messages restent dans la console (`PRINT_NONOTIFY`), comme dans Kex qui n'en montre aucun à
  l'écran.
- **`d64_textures.h`** : `HasHash`.

**Résultats**
- Compilation : 0 erreur, 0 avertissement.
- `d64_checkmaps` sur les **40 cartes** :
  - 0 « to do » ;
  - inconnus de Kex : specials de secteur 13 (MAP07), 18 (MAP10) et 207 (MAP21) ;
  - notes : MAP28 et MAP39 sortent vers 99, MAP30 vers 70, MAP40 vers 41 (fins du jeu, phase 6).
    (Corrigé à l'étape 6.5a : la sortie de MAP30 mène à MAP13, la ligne de tag 70 n'est qu'un modèle.)
  - Le résultat est identique à un recensement indépendant en Python.
- **DOOM64RR** (61 cartes) : 0 « to do ». Inconnus de Kex : special 112, et 33 / 34 dans une macro.
  Notes :
  - départs deathmatch 11 et caméras de Doom Builder 32000 (numéros d'UZDoom) ;
  - un verrou bleu sans clé (MAP55) ;
  - arènes sans sortie (MAP52-59) ;
  - sorties vers 99 et 800.
- **WAD de test** (MAP01 avec un objet, un special de ligne, un special de secteur, une texture,
  une macro et un verrou inconnus, dans le scratchpad) : les 7 cas sont trouvés.
  - En jeu : l'objet n'apparaît pas (115 objets au lieu de 116).
  - Le special 112 écrit « P_UseSpecialLine: Unknown Special: 16496 » et la ligne garde son special.
  - Macro absente : rien. Verrou jaune : « Une clé jaune est nécessaire ».
  - Aucun de ces messages n'apparaît à l'écran (capture).
- **Sorties** : une sortie par carte, plus chaque sortie secrète (43, la carte du titre à part),
  déclenchée avec les clés :
  - 39 mènent à la bonne carte, macros comprises (MAP20, 21, 27) ;
  - 4 vont vers une carte absente : message « no map number », fin du jeu en phase 6.
  - Les plaques d'interrupteur ne s'utilisent qu'à la bonne hauteur, comme dans Kex. Le test
    place donc le joueur devant chacune. Celle de MAP09 (ligne 366) s'utilise depuis le sol bas du
    secteur 28.
- Mesures des 4.4 à 4.7 relancées : inchangées.
- 40 cartes ; 61 cartes de DOOM64RR ; MAP01, MAP02 et MAP05 jouées 900 tics, identiques au pixel à
  la 4.7.
- Non-régression : Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen
  Evil, DOOM 64 CE sans erreur ; sélecteur ; `modcheck` ; aucune collision de noms fatale.

**À noter pour plus tard**
- La triche `give keys` (et IDKFA) ne donne pas les clés Doom 64 : UZDoom ne donne que les clés de
  LOCKDEFS. À traiter avec le menu Features de Kex (« Security Keys », phase 6).
- Fin du jeu après MAP28, MAP30, MAP39 et MAP40, et retour de la carte du titre à la boucle de
  titre : phase 6.
- « 40 cartes finissables » est vérifié par les données (toute carte a une sortie, tout verrou a sa
  clé) et par le déclenchement de chaque sortie. Une partie complète jouée à la main reste le seul
  contrôle de bout en bout.
- Test de l'utilisateur : validé (« Test OK », 15/12/2026).

## Mise à jour depuis UZDoom après la phase 4 (15/12/2026)

- `trunk` avancé en rapide sur `UZDoom/UZDoom:trunk` (`e80264406d`), puis **fusionné** (sans rebase)
  dans `doom64`, au début de la phase 5, à la demande de l'utilisateur (« Mise à jour puis 5.1a »).
  Huit commits amont :
  - construction : avertissements de CMake, chemin d'installation sous Windows, autre éditeur de
    liens possible, option `COMPACT_DIAGNOSTICS`, construction sur Mac ;
  - ZMusic : dossier `gcem` de FluidSynth ajouté (construction hors ligne) ;
  - rapport de plantage plus complet (version, type de construction, système).

  Rien ne change dans le jeu ni dans le rendu.
- Aucun conflit. `src/CMakeLists.txt`, réécrit en partie par l'amont, garde nos 23 fichiers Doom 64.
- Compilation : 0 erreur ; aucun avertissement dans notre code. Les seuls avertissements viennent de
  bibliothèques tierces recompilées (FluidSynth, messages de CMake pour freetype et harfbuzz).
- Tests :
  - démarrage avec le mod de test ;
  - 40 cartes et 61 cartes de DOOM64RR chargées sans erreur ;
  - MAP01, MAP02 et MAP05 jouées 900 tics : captures identiques au pixel à celles de la 4.8 ; MAP12
    change, mais deux lancements du même moteur changent autant (déjà noté à la 4.5b) ;
  - Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran Edition, Unseen Evil et
    DOOM 64 CE sans erreur. Doom II `-fast` est identique au pixel ; ailleurs, seuls des monstres ou
    des personnages bougent autrement. Pour Strife, deux lancements du même moteur donnent le même
    écart ;
  - sélecteur sans fenêtre d'assertion ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 15/12/2026).

## Phase 5 — Ciels et effets

### Analyse et découpage (15/12/2026)

Demandée par l'utilisateur (« Lancer la phase 5 »). Analyse en lecture seule ; aucun code du moteur
modifié. Détail et tableau à six colonnes : notes Kex, « Ciels, brouillard et effets ».

**Vérifié dans les six sources**
- **Kex** :
  - lecteur SKYDEFS `140155910`, choix du ciel dans `P_LoadSectors` `1401772d0` ;
  - dessin `14018cc80` (image, nuages, feu, fond en fondu), éclairs `14018b9e0`, feu `14018b5f0` ;
  - brouillard `14018a830` : `proche = 2f / ((1000 − f) × (1000 + f))`, `loin = min(10 × proche, 1)`
    sur la profondeur / 3808 (985 : de 252 à 2 520 unités) ;
  - sols liquides `140186e40`, `cyclepalettes` (`14017d950`) ;
  - code machine relu pour les points douteux (éclairs, couleurs des nuages, feu).
- **DOOM64-RE** : 11 ciels écrits dans le code (`r_phase2.c`), nuages additifs, éclairs + 17,
  brouillard matériel de la N64, couches des liquides inversées, « melt » de fin de carte.
- **Doom64EX** : SKYDEFS, nuages comme Kex (alpha 0x60), brouillard d'OpenGL, option `r_wipe`.
- **DZDoom** (idées) : ciels « console » dessinés dans le portail de ciel (`gl_skydome.cpp`, BSD ;
  `gl_skynew.cpp` sans licence), liquides traités deux fois (`gl_flats.cpp`, LGPL), `Melt64`.
- **DOOM 64 CE** (indicatif) : shaders de matériau pour les ciels et les liquides, « melt »
  facultatif. **Unseen Evil** (indicatif) : ciels de GZDoom, feu en images précalculées.

**Constats**
- Le ciel de Kex n'est pas lié aux lettres `F_SKY…` : c'est le **dernier plafond dont la texture a
  une entrée SKYDEFS**, et seul ce numéro de texture est du ciel. DOOM64RR nomme ses 46 ciels
  librement (`INDUST`, `PANIC`…) : UZDoom-64, qui ne reconnaît que `F_SKY…`, ne les voit pas comme
  des ciels.
- Les éclairs de Kex ne changent que le rouge et le vert (± 8) ; RE ajoute 17 aux trois couleurs.
- Le flash d'écran est ajouté avant le brouillard ; le ciel n'a ni brouillard ni flash.
- Correction des notes de la 3.16 : le feu est `14018b5f0` et les éclairs `14018b9e0` (adresses
  inversées).
- **Pas de transition « melt » trouvée dans Kex** (ni code, ni variable `r_wipe`) : à confirmer en
  jeu par l'utilisateur, à traiter avec l'intermission (phase 6).
- Déjà faits : amplificateur de lumière (3.7b), flashs (3.7c, ordre à corriger avec le brouillard),
  réglages de luminosité (2.4 ; menu en phase 6).

**Mise à jour d'UZDoom disponible** : 8 commits amont (`e80264406d`) : construction (CMake,
éditeur de liens, ZMusic hors ligne), message de plantage. `src/CMakeLists.txt` change : conflit
possible avec nos fichiers `d64_*`.

**Découpage proposé** (chaque étape revérifiée dans les six sources, compilée, testée, validée et
commitée à part)
- **5.1 Ciels**, dessinés en fond dans le portail de ciel d'UZDoom (`HWSkyPortal`), dans un écran
  virtuel de 240 lignes comme Kex :
  - **5.1a** : lecture de SKYDEFS, choix du ciel comme Kex (noms libres, un seul numéro de ciel,
    sols de ciel), sauvegarde ; ciels vide, image et fond (SPACE, montagnes) ; fond en fondu de
    MAP33 lancé par le 254 ;
  - **5.1b** : nuages (dégradé, perspective 74°, défilement) et éclairs (`M_Random`, sons 81 / 82) ;
  - **5.1c** : feu (lump FIRE, propagation, dégradé).
- **5.2 Brouillard de Kex** dans les shaders (OpenGL, Vulkan, GLES) : couleur et `fogfactor` du
  ciel ; le flash passe dans le shader, avant le brouillard ; courbe N64 de RE en option.
- **5.3 Sols liquides** : deux couches, compteur + 0,5 par tic, sauvegarde.
- **5.4 `cyclepalettes`** : variantes de palette des textures 4 bits, animées comme Kex.
- **5.5 Filtre 3 points de la N64** (shader) : réglage ; Kex l'active par défaut, choix à faire par
  l'utilisateur.
- **5.6 (facultative) Sprites comme Kex** : objets au-dessus du plafond visibles (29 dans l'IWAD),
  sprites non coupés par les sols ; analyse à part au moment de l'étape.

### Étape 5.1a — SKYDEFS et premiers ciels (15/12/2026)

Choix de l'utilisateur : « Mise à jour puis 5.1a » ; plan approuvé (le panneau du plan s'était
refermé après l'approbation précédente : le plan est toujours dans le même fichier).

**Revérifié dans Kex** (décompilation et code machine) : lecteur `140155910` ; choix `1401772d0` ;
dessin `14018cc80`, image `14018bc80` / `14018be10` (écran de 240 lignes, `u` = −angle / 90°) ;
fond en fondu `14018d170` (voile noir puis EVIL à la hauteur de l'écran, centré : `1400a6730`
reçoit la taille de l'image) ; compteur dans `P_Ticker` `14017f4c0` (+ 8, seulement si le ciel
était visible), remis à 0 par `14018d260` ; 254 dans `14017a910` (lance le compteur, échoue).
Doom64EX : même dessin, logo dessiné à sa taille en (63, 25) et 254 qui réussit ; RE : 11 ciels
écrits dans le code ; DZDoom, CE, Unseen Evil : voir l'analyse de la phase 5.

**Fait**
- `src/gamedata/d64_skydefs.cpp` / `.h` : lecture de SKYDEFS comme Kex, commande `d64_skydefs`
  (ciels, ciel de la carte, fondu, visibilité).
- Choix du ciel au chargement (`doom64.cpp`) : dernier secteur dont le plafond a une entrée ; ce
  numéro seul reçoit la texture-repère `D64SKY` (copie de `F_SKYA` créée par la table des
  textures, `skyflatname` de `mapinfo/doom64.txt`), au plafond et au sol. Les autres `F_SKY…` sont
  des sols ordinaires ; la règle « tout `F_SKY…` est du ciel » des murs est retirée.
- `src/playsim/doom64/d64_sky.cpp` / `.h` : `D64_PlaneTexture`, `D64_SkyTicker` (fondu + 8 par
  tic), 254 ; numéro du ciel sauvegardé, fondu remis à 0 au chargement d'une partie.
- `src/rendering/hwrenderer/scene/hw_d64sky.cpp` / `.h` : dessin dans l'écran virtuel de Kex :
  vide, image (ligne 128), fond (ligne 170), fondu (image jusqu'à 240, voile noir, EVIL ajusté).
  Appelé en fond de toute la vue avant le monde si une surface de ciel était visible à l'image
  précédente (`hw_drawinfo.cpp`, indicateurs posés dans `hw_entrypoint.cpp`), et dans le portail
  de ciel d'UZDoom (`hw_skyportal.cpp`). Sans ce fond, le vide de MAP33 restait noir.
- **Correction d'une lecture de la 2.2** : un mur à une face en `BLANK` était peint en noir ; dans
  Kex, le décodeur ne rend jamais `BLANK` opaque (`140183ab0`), il reste invisible et laisse voir
  le ciel (RE ne dessine jamais `BLANK`). C'est le bord de MAP33 (24 murs), que la caméra du
  titre voit tout autour des lettres ; 16 cartes en ont. Specs et notes corrigées.
- Nuages, éclairs et feu ne sont pas encore dessinés : ces ciels restent noirs (5.1b, 5.1c).

**Tests** (`tests_51a.ps1` et commandes à part)
- IWAD : 11 ciels lus comme dans le lump ; les 40 cartes ont exactement le ciel attendu (MAP01 F,
  MAP02 K, MAP03, MAP06 et MAP21 sans ciel…, MAP33 G).
- DOOM64RR : 46 ciels lus, toutes leurs images trouvées ; 61 cartes, dont 60 avec un ciel, même
  répartition que le recensement des données (INDUST 9, PANIC 4…).
- Captures : étoiles de SPACE dans la fenêtre de MAP01, ciel vide bleu-vert de MAP25 et MAP31
  (sols de ciel compris), ciels à nuages noirs pour l'instant (MAP10, MAP12).
- MAP33 : le 254 vient de la macro 2 (ligne 999) vers le tic 1 450 ; compteur 0, 112, 232, 255
  (+ 8 par tic) ; captures : étoiles derrière les lettres DOOM, puis le logo EVIL en fondu ; même
  image en OpenGL, Vulkan et GLES (hors des lettres, qui bougent avec la caméra). Le rectangle
  noir autour des lettres est le sol opaque `SPACEAA` vu de dessus.
- 254 à la main : 0, puis 8 un tic plus tard, puis 255 ; échoue comme dans Kex.
- Sauvegarde sur MAP02 puis chargement : même ciel (`F_SKYK`, entrée 502), fondu à 0.
- Compilation : 0 erreur, 0 avertissement.
- Non-régression : `modcheck` ; 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP02 et MAP05
  jouées 900 tics identiques au pixel ; MAP01 ne change que dans la fenêtre de ciel ; MAP12 non
  reproductible (déjà noté). Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Strife Veteran
  Edition, Unseen Evil, DOOM 64 CE : sans erreur, écarts habituels (monstres, visage, classe de
  Hexen ; CE : 655 pixels comme à la fusion) ; sélecteur sans fenêtre d'assertion ; aucune
  collision de noms fatale.
- Incident de test : le lancement GLES (`+vid_preferbackend 2`) avait enregistré ce choix dans la
  configuration de test ; une première non-régression a donc tourné en GLES (ciel de CE absent,
  écarts partout). Configuration remise en Vulkan, non-régression refaite (résultats ci-dessus).

**À comparer dans Kex par l'utilisateur** : l'écran-titre (étoiles, logo EVIL qui apparaît derrière
les lettres DOOM), le ciel étoilé de MAP01, un ciel vide (MAP25).
- Test de l'utilisateur : validé (« Test OK », 15/12/2026).

### Étape 5.1a-bis — Sols et plafonds transparents (16/12/2026)

Demandée par l'utilisateur avant la 5.1b : sur l'écran-titre, un rectangle noir cachait le logo
EVIL autour des lettres DOOM, alors que Kex montre le logo entier (captures comparées). Il a trouvé
la cause dans Doom Builder 64 : la macro 3 copie par le 223 (« Sector_CopyTextures(12, 14) ») le
sol `BLANK` du secteur 45 sur le secteur 1 (`CASF104`).

**Vérifié dans Kex** : `140186e40` charge les textures des sols et plafonds en gardant leur
transparence (contrairement au milieu des murs) ; un sol `BLANK` est invisible.

**Fait** : `D64_PlaneTexture` donne « sans texture » à `BLANK` (UZDoom ne dessine pas le plan) ;
les sols transparents des cartes Doom 64 vont dans la liste masquée d'UZDoom (grilles `C88`,
`CASFL28`).

**Tests** : MAP33 : secteur 1 `CASF104` puis sans texture après la macro ; logo EVIL entier derrière
les lettres, sur les étoiles ; MAP37 : sols `BLANK` des secteurs 59 et 67 sans texture, plafond en
grille dessiné. Compilation sans avertissement. Non-régression (Vulkan) : 40 cartes, 61 cartes de
DOOM64RR sans erreur ; MAP01, MAP02, MAP05 identiques au pixel à la 5.1a, MAP12 non reproductible ;
Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, SVE, Unseen Evil, CE : écarts habituels ;
sélecteur et noms OK.

**Noté pour la 5.2** : les lettres du titre sont plus sombres dans Kex (brouillard probable).
- Test de l'utilisateur : validé (« Test OK », 16/12/2026).

### Étape 5.1b — Nuages et éclairs (16/12/2026)

Demandée par l'utilisateur (« Lancer la 5.1b »).

**Revérifié dans Kex** (décompilation, code machine, constantes lues dans l'exécutable) : dessin
`14018c0e0` / `14018c380`, rotations `14006ff80` / `14006fe70`, perspective `1400706d0`, éclairs
`14018b9e0`, tic `14017f4c0`, `viewsin` / `viewcos` (`140189330`), remise à zéro `14018d260`,
volume des sons 81 et 82 (table `1403ec9f0` : facteur 1). Détail dans les notes Kex, « Étape 5.1b
dans UZDoom-64 ». RE (dégradé additif, éclairs + 17 sur les trois couleurs), Doom64EX (comme Kex,
éclairs + 17), DZDoom, CE et Unseen Evil : voir l'analyse de la phase 5.

**Fait**
- `d64_sky.cpp` : défilement des nuages à chaque tic où le ciel était vu (jamais remis à 0, comme
  Kex), éclairs avec `M_Random` (sons `doom64/sky/thunder1` / `thunder2` = `SFX_113` / `SFX_114`,
  sans origine), couleurs de travail du dégradé dans le niveau, remises à celles du ciel au
  chargement d'une carte ou d'une partie.
- `hw_d64sky.cpp` : plan en perspective de Kex, dégradé (plans de dégradé du shader d'UZDoom,
  interpolés au sommet comme la couleur par sommet de Kex), puis CLOUD × base à l'alpha 0x60 ;
  les montagnes restent dessinées par-dessus.
- `d64_skydefs` affiche aussi le défilement, le compteur et l'éclair en cours, les couleurs de
  travail et l'index de `M_Random`.

**Tests**
- MAP12 (`F_SKYJ`), suivi tic par tic : compteur 180 − 2 par tic ; premier éclair au tic 90 avec
  `thunder1` (`M_Random` = 8, pair), index 3 après le premier éclair ; rouge et vert + 8 puis − 8 sur
  6 éclairs (`080800` / `080815` puis retour à `000000` / `000015`) ; puis 60 tics d'attente
  (index 9) ; défilement + 3 et + 5 par tic dans cette direction.
- MAP11 : ciel invisible au départ, rien ne bouge (règle de Kex).
- Captures : nuages violets de MAP12, nuages orangés de MAP10 par les ouvertures du plafond ;
  OpenGL, Vulkan et GLES montrent les mêmes nuages (configuration de test remise en Vulkan).
- Compilation : 0 erreur, 0 avertissement.
- Non-régression (Vulkan) : `modcheck` ; 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01,
  MAP02, MAP05 jouées 900 tics identiques au pixel à la 5.1a-bis ; MAP12 change (ses nuages) ;
  Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, SVE, Unseen Evil : écarts habituels ; CE
  identique au pixel ; sélecteur et noms OK.

**Comparaison de l'utilisateur** (captures MAP12, Kex et UZDoom-64) : nuages pixelisés chez nous,
lisses dans Kex, Doom64EX et sur la N64. **Vérifié dans Kex** : les images du ciel sont créées en
filtrage lissé (mode 2 de `1400a23e0`, par `140184280` / `140184340`), quel que soit `r_filtering`.
**Fait** : quatre modes d'échantillonnage `CLAMP_LINEAR…` (toujours lissés, sans mipmap) dans
`textures.h` et les échantillonneurs OpenGL, Vulkan et GLES, sur le modèle de `CLAMP_NOFILTER…` ;
le ciel Doom 64 les utilise (images, nuages, fond en fondu). **Tests** : MAP12 lissée avec
`gl_texture_filter` 6 et 0, en Vulkan, OpenGL et GLES ; étoiles de MAP01 et logo EVIL de MAP33
lissés ; configuration de test remise en Vulkan et filtrage 6. Compilation sans avertissement ; non-régression : 40 cartes,
DOOM64RR sans erreur ; MAP01 ne change que dans la fenêtre de ciel, MAP02 et MAP05 identiques au
pixel, MAP12 change (nuages lissés) ; autres jeux : écarts habituels, CE, SVE et Unseen Evil
identiques au pixel ; sélecteur et noms OK.
- Test de l'utilisateur : validé (« Test OK », 16/12/2026).

### Étape 5.1c — Ciel de feu (16/12/2026)

Demandée par l'utilisateur (« tu peux passer à l'étape 5.1c ciel de feu »).

**Revérifié dans Kex** (décompilation, constantes lues dans l'exécutable) : départ `14018b360`,
propagation `14018b5f0`, texture et palette dans `14018cc80`, dessin `14018c8d0`, tic `14017f4c0`
(temps de la carte remis à 0 par `14017eb30`). Détail dans les notes Kex, « Étape 5.1c dans
UZDoom-64 ». RE (feu 8 bits, deux tampons), Doom64EX (d'après RE), DZDoom, CE et Unseen Evil : voir
l'analyse de la phase 5. Non trouvé : la création de la texture du feu dans Kex (par un pointeur) ;
le feu est lissé comme les autres images du ciel, à confirmer en comparant avec Kex.

**Fait**
- `d64_sky.cpp` : feu de 64 × 64 (index bruts du PNG FIRE lus par `M_ReadIDAT`, décalés de 4 bits),
  remis au départ au chargement d'une carte ou d'une partie, propagé comme Kex aux tics impairs
  de la carte quand le ciel était vu (un tirage de `M_Random`, puis la table du hasard de 2 en 2).
- `d64_textures.cpp` : texture procédurale `D64FIRE` (gris niveau × 16), renvoyée à la carte
  graphique au début de chaque image où le feu a bougé (`D64_RefreshSkyTextures`).
- `hw_d64sky.cpp` : moitié haute de l'écran, 16 répétitions par tour, dégradé de la couleur haute à
  la couleur basse du ciel.

**Tests**
- MAP22 et MAP23 : l'index de `M_Random` avance d'un tous les deux tics quand le ciel est vu (29
  puis 30 après 60 tics) ; MAP32 : ciel invisible au départ, le feu ne bouge pas.
- Captures : feu vert de MAP23, qui bouge entre deux captures, en Vulkan, OpenGL et GLES
  (configuration de test remise en Vulkan).
- Compilation : 0 erreur, 0 avertissement.
- Non-régression (Vulkan) : `modcheck` ; 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01,
  MAP02, MAP05 jouées 900 tics identiques au pixel à la 5.1b ; MAP12 non reproductible (déjà noté) ;
  Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, CE : écarts habituels ; SVE et Unseen Evil
  identiques au pixel ; sélecteur et noms OK.

**À comparer dans Kex par l'utilisateur** : le feu de MAP23 (vert) et d'une carte à ciel `F_SKYD`
(rouge-orangé, MAP22, MAP24, MAP28), y compris son lissage.
- Test de l'utilisateur : validé (« Test OK », 16/12/2026).

### Étape 5.2 — Brouillard et flash : découpage (16/12/2026)

Demandée par l'utilisateur (« Lancer la 5.2 »). Découpée en deux : **5.2a** le brouillard de Kex
dans les shaders ; **5.2b** le flash d'écran déplacé dans le shader, avant le brouillard (il faut
un réglage de plus dans les trois rendus), et la courbe N64 en option.

### Étape 5.2a — Brouillard de Kex (16/12/2026)

**Revérifié dans Kex** : formule `14018a830` (notes Kex, « Brouillard ») et plan lointain 3 808
(`140189330`) ; `14018a6d0`, qui reçoit le drapeau `fadeinbackground`, ne règle que la taille de
l'image de rendu. RE (brouillard matériel de la N64), Doom64EX (brouillard d'OpenGL), DZDoom
(linéaire approché), CE et Unseen Evil (brouillards de GZDoom) : voir l'analyse de la phase 5.

**Fait**
- `d64_sky.cpp` : début du brouillard `2f / ((1000 − f)(1000 + f))` et couleur, tirés du ciel de la
  carte (985 et noir sans ciel), dans le niveau ; un `fogfactor` de 1 000 ou plus ne donne aucun
  brouillard.
- `hw_setcolor.cpp` : `SetFog` applique ce brouillard à tout ce que la scène dessine dans une carte
  Doom 64, même en pleine lumière (noir pour le rendu additif) ; le ciel reste sans brouillard.
- Shaders : mode de brouillard `-4` (`main.fp`, OpenGL et Vulkan) et variante `DEF_FOG_D64` (GLES),
  `smoothstep` de Kex sur `pixelpos.w / 3808`, réglé par `FRenderState::SetD64Fog` ; formule du
  shader de Kex (GPL v2+, Samuel Villarreal, attribution dans le code).
- `d64_skydefs` affiche le brouillard de la carte.

**Tests**
- Distances : MAP01 252 à 2 519 (noir), MAP17 et MAP25 150 à 1 504 (`301008`, `004040`), MAP33 760
  à 3 808 : comme le tableau des notes.
- Captures : fond du couloir de MAP25 dans le brouillard bleu-vert ; lettres DOOM du titre
  assombries comme sur la capture Kex de l'utilisateur ; même rendu en OpenGL, Vulkan et GLES
  (configuration de test remise en Vulkan).
- Compilation : 0 erreur, 0 avertissement.
- Non-régression (Vulkan) : `modcheck` ; 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01,
  MAP02, MAP05 et MAP12 jouées 900 tics changent (brouillard ; au plus 17 de différence de couleur
  sur MAP01) ; Strife, SVE et Unseen Evil identiques au pixel ; Doom, Doom II (+ `-fast`), Heretic,
  CE : écarts habituels ; Hexen : autre classe tirée au hasard et éclair au moment de la capture ;
  sélecteur et noms OK.

**À comparer dans Kex par l'utilisateur** : l'écran-titre (lettres), le brouillard d'une grande
salle de MAP01 et le brouillard coloré de MAP25 ou MAP17.
- Test de l'utilisateur : validé (« Test OK », 16/12/2026).

### Étape 5.2b — Flash dans le shader, courbe de brouillard N64 en option (16/12/2026)

**Demande de l'utilisateur** : « lance étape 5.2b », en comparant Kex, Doom64EX, DOOM64-RE, DZDoom,
DOOM 64 CE et Unseen Evil (ces deux derniers sont des mods, lus en mémoire seulement).

**Vérifié** (tableau à six colonnes : notes Kex, « Étape 5.2b dans UZDoom-64 ») :
- **Kex** : `doomSceneMain.shader` ajoute le flash après `× couleur` et avant le brouillard. Il est
  copié dans les sommets des plaques, murs, sols, sprites et de l'arme (`140184e10`, `1401854a0`,
  `140186e40`, `14018fe90`, `140191220`). Le laser de l'Unmaker (`14018e8d0`) le reçoit aussi. Le
  ciel (`14018cc80`, shader `doomSimpleNoAlpha`) et l'interface ne le reçoivent pas. Kex n'a pas
  de courbe de brouillard « N64 ».
- **RE** : même ordre (combinateur `× shade + ENVIRONMENT`, puis brouillard matériel). Mais le ciel
  reçoit aussi le flash, et le laser non. Brouillard de `FogNear` à 1 000 sur la profondeur de sa
  projection (8 à 3 808).
- **Doom64EX** : combinateur d'OpenGL avant le brouillard. Il touche le monde et l'arme, pas le
  ciel. L'option `st_flashoverlay` dessine une couche sur l'écran.
- **DZDoom** : flash dans le shader, lui-même atténué par le brouillard ; l'arme sans brouillard,
  le ciel sans flash (idées seulement).
- **CE, Unseen Evil** : couches d'UZDoom sur toute la vue, ciel compris (pour information).
- Écart RE / Kex (ciel avec flash sur la N64) : on suit Kex.

**Fait**
- État de rendu : `FRenderState::SetD64Flash` et `uD64Flash` (à la place d'un bloc de remplissage
  de `StreamData`, même taille), déclarés pour OpenGL, Vulkan et GLES.
- `main.fp` (OpenGL, Vulkan, GLES) : `frag.rgb += uD64Flash.rgb` après la lumière, avant le
  brouillard (ordre du shader de Kex, attribution dans le code).
- `d64_colors.cpp` : `D64_FlashColor`. La vue principale calcule le flash à chaque image
  (`RenderViewpoint`, `D64SceneFlash`). Ce flash est posé :
  - par `SetFog` sur tout ce que la scène dessine (sauf le rendu additif) ;
  - par `DrawPSprite` sur l'arme.
- Il est remis à 0 :
  - pour le ciel (`D64_DrawSky`) ;
  - pour le 2D (`Draw2D`) ;
  - après la vue principale, et pour les caméras-textures et l'image des sauvegardes.
- `D64_DrawFlash` (couche 2D de la 3.7c) ne sert plus qu'au rendu logiciel.
- Option `d64_n64fog` (non par défaut, gardée dans la configuration) : la courbe du brouillard de
  la N64 au lieu de celle de Kex, avec le même `fogfactor` et la même couleur (mode `-5`, variante
  `DEF_FOG_D64` 2 en GLES). `Level->Doom64FogFactor` garde le `fogfactor` du ciel, et
  `d64_skydefs` affiche les distances N64.

**Tests**
- Compilation : 0 erreur, 0 avertissement.
- Invulnérabilité sur MAP01 (`d64touch`, gris 128) : le monde et l'arme délavés, le ciel étoilé
  reste noir, l'interface n'est pas touchée. Même image en OpenGL, Vulkan et GLES : les écarts
  entre rendus (au plus 17) sont plus petits que ceux qui existent déjà sans flash (au plus 33).
- Dégâts sur MAP25 (`d64hurt` 40, sans monstres, flash rouge 79) :
  - les surfaces proches deviennent rouges (× 2 par la luminosité d'écran) ;
  - la salle lointaine, dans le brouillard bleu-vert, le perd ;
  - le plafond de ciel bleu-vert n'en reçoit pas ;
  - l'arme est rougie.
- Rendu logiciel : le flash reste une couche sur la vue (+ 120 environ partout).
- Courbe N64 : MAP01 de 469 à 3 808 unités (Kex 252 à 2 519), MAP17 et MAP25 de 296 à 3 808 (Kex
  150 à 1 504). Brouillard plus fort à mi-distance (fond du couloir de MAP25 : 22 → 58 de
  vert-bleu), même résultat en OpenGL, Vulkan et GLES.
- GLES compile ses variantes au premier usage : après avoir changé `d64_n64fog`, il faut quelques
  tics avant la capture.
- Configuration de test remise en Vulkan, rendu matériel, `d64_n64fog` à 0.
- Non-régression (Vulkan) :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - MAP01, MAP02 et MAP05 jouées 900 tics : identiques au pixel à la 5.2a ; MAP12 change (hasard,
    comme depuis la 4.5b) ;
  - Strife, SVE et Unseen Evil identiques au pixel ; Doom, Doom II (+ `-fast`), Heretic et CE :
    écarts habituels ; Hexen : éclair au moment de la capture ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision (`d64_n64fog` n'existe dans aucun mod).

**À comparer dans Kex par l'utilisateur** :
- un flash de dégâts ou d'invulnérabilité devant une zone de ciel (le ciel ne change pas) et
  devant une salle lointaine dans le brouillard (le flash s'y perd) ;
- l'arme, qui prend la couleur du flash ;
- facultatif : `d64_n64fog 1` dans la console, pour voir la courbe de la N64 (à remettre à 0).
- Test de l'utilisateur : validé (« Test OK », 16/12/2026).

### Correction avant la 5.3 — Le ciel ne cache plus la géométrie (16/12/2026)

**Signalé par l'utilisateur** (captures UZDoom-64 / Kex, avant de lancer la 5.3) :
- MAP01 : au départ, au-dessus des quatre plateformes volantes du trou du plafond, le ciel cache
  le rebord du trou ;
- MAP09 : les quatre piliers du centre s'arrêtent à mi-hauteur ;
- MAP31 : sur le pont de poutres, le mur grillagé du fond est coupé en haut et en bas.

Kex, Doom64EX et la N64 montrent toute cette géométrie. L'utilisateur pensait que la texture
`BLANK` était en cause. Ce n'est pas le cas : MAP01 n'a aucun côté `BLANK`.

**Vérifié** (tableau à six colonnes : notes Kex, « Correction avant la 5.3 ») :
- **Kex** :
  - le ciel n'est qu'un fond, dessiné si un sous-secteur parcouru a un sol ou un plafond de ciel
    (`R_Subsector` `140182090`) ;
  - sections haute et basse à pleine hauteur (`1401854a0`) ;
  - occlusion (`R_AddLine` `140181e30`) : aucune avec `0x200` / `0x400` ou si l'un des quatre plans
    est le ciel, sinon ligne fermée, sans regarder les textures.
- **Doom64EX** : même chose (`R_AddClipLine`, `R_Generate…SegPlane`, `bRenderSky`).
- **RE** : fond ; sections à pleine hauteur ; occlusion sans la règle du ciel.
- **DZDoom** : portails de ciel, aplatis par le drapeau de secteur `sky_hack_console`, et drapeau
  de ligne `no_occlusion` (idées seulement).
- **CE** : `drawfullheight` sur toutes les lignes, `noskywalls` posé ligne par ligne par son propre
  post-traitement. **Unseen Evil** : sans objet (cartes de Doom II).
- **Cause dans UZDoom-64** :
  - les murs de ciel d'UZDoom (`SkyNormal`, `SkyTop`, `SkyBottom`), dessinés comme des portails
    jusqu'à ± 32 768, masquaient tout ce qui était derrière eux. Exemple : MAP01, lignes 408 à
    417, au-dessus des plateformes ;
  - les sections étaient coupées au plafond ou au sol avant. Exemple : MAP09, piliers du
    secteur 24, hauts de 520, coupés à 256, le plafond de ciel de la cour ;
  - l'occlusion d'UZDoom ne suivait pas celle de Kex. Sur les 40 cartes : 611 lignes fermées
    touchent un ciel, et 95 lignes à une face portent `0x200` / `0x400`.

**Fait**
- `HWWall::SkyPlane` (`hw_sky.cpp`) : plus de portail de ciel dans une carte Doom 64. Le ciel
  n'est plus que le fond de la 5.1a.
- `HWDrawInfo::DoSubsector` (`hw_bsp.cpp`) : `Doom64SkyVisible` posé comme `140182090`. Le crochet
  de `HWSkyPortal::DrawContents` est retiré (`hw_skyportal.cpp` revient à l'amont), et
  `D64_DrawSky` n'a plus que le dessin du fond.
- `D64_TranslateLineFlags` : `ML_DRAWFULLHEIGHT` sur toutes les lignes.
- `D64_CheckClip` (`hw_fakeflat.cpp`) : règle d'occlusion de Kex, appelée par `hw_CheckClip` pour
  une carte Doom 64 et par les lignes à une face de `HWDrawInfo::AddLine`.

**Tests**
- Compilation : 0 erreur, 0 avertissement.
- Captures avant / après, aux vues de l'utilisateur (événement `d64place` du mod de test) :
  - MAP01 au départ : le rebord du trou se voit au-dessus des plateformes, comme dans Kex ;
  - MAP09 depuis la cour (nord-ouest et nord) : piliers entiers jusqu'en haut de l'écran ;
  - MAP31 sur le pont (secteur 149) : mur du fond entier, en haut et en bas.
- Même géométrie en OpenGL, Vulkan et GLES. Les écarts restants viennent des sprites animés et des
  nuages.
- Ciel vu (`d64_skydefs`) :
  - `visible 0` face à un mur de MAP01 (ligne 762), `1` face au trou ;
  - nuages de MAP12 qui défilent, éclairs (tirages `M_Random`) ;
  - fondu du titre MAP33 à 255 après 1 500 tics.
- Configuration de test : Vulkan, rendu matériel.
- Non-régression (Vulkan) :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP02 et MAP05 identiques au pixel à la 5.2b ; MAP01 ne change que dans le trou du
    plafond (la correction) ; MAP12 change (hasard, comme depuis la 4.5b) ;
  - Strife, SVE et Unseen Evil identiques au pixel. Doom, Doom II (+ `-fast`), Heretic et CE :
    écarts habituels. Hexen : éclair au moment de la capture ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À comparer dans Kex par l'utilisateur** : les trois vues de ses captures (MAP01, MAP09, MAP31).
- Test de l'utilisateur : validé (16/12/2026). MAP01, MAP09 et MAP31 rendent comme dans Kex.
  Il a aussi vu sur MAP31 que le ciel coupe le haut de deux poutres volantes. Sa capture de Kex au
  même endroit montre exactement le même défaut : c'est le rendu de Kex, gardé tel quel.

### Étape 5.3 — Sols liquides, textures des sols sur 64 unités (17/12/2026)

Demandée par l'utilisateur (« Lancer la 5.3 »).

**Vérifié** (tableau à six colonnes : notes Kex, « Étape 5.3 dans UZDoom-64 ») :
- **Kex** (`140186e40`) :
  - couche 1 : la texture du sol après animation, opaque, décalée en X d'un compteur ;
  - couche 2 : l'entrée suivante de la liste après l'image courante, alpha 0xA0, décalée en − Y ;
  - avec `0x800`, les décalages du secteur s'ajoutent aux deux ;
  - compteur : + 0,5 par tic, repli à 64 (`14017d950`), remis à 0 au début de la carte
    (`14017e3c0`), sauvegardé, lu sans interpolation ;
  - **une texture de sol ou de plafond couvre toujours 64 × 64 unités**, quelle que soit sa taille
    (`u = x / 64`, multiplié par la taille de la texture dans le shader).
- **RE** : couches inversées (texture + 1 opaque, sol à 160).
- **Doom64EX** : ordre de RE, car sa liste est triée par numéro de texture décroissant. Les notes
  de la phase 5 disaient « comme Kex » : corrigé.
- **DZDoom** (`gl_flats.cpp`, LGPL, idées) : ordre de RE, seconde couche relevée de 0,5.
- **CE** (indicatif) : shader de matériau par paire de textures, ordre de Kex.
- **Unseen Evil** (indicatif) : une seule texture qui défile (shader).
- Données :
  - IWAD : 283 secteurs liquides dans 25 cartes ; texture suivante toujours en 64 × 64, sauf C54
    (16 × 128) pour deux petits secteurs de MAP23 ; tous les autres plans en 64 × 64 ;
  - DOOM64RR : 876 secteurs liquides et environ 2 000 sols et plafonds en 128 × 128 ou 256 × 256.
- **Choix de l'utilisateur** : la règle des 64 unités vaut pour tous les sols et plafonds Doom 64.

**Fait**
- `D64_UpdateLiquids` (`d64_scroll.cpp`), appelée après `P_UpdateSpecials` ; compteur
  `Doom64LiquidScroll` remis à 0 dans `D64_SpawnScrollers`, sauvegardé ; commande `d64_liquid`.
- `HWFlat::ProcessSector` (`hw_flats.cpp`) : seconde couche dans la liste translucide des plans.
- `HWFlat::DrawFlat` : `D64_FlatTexturePlane` (une texture par 64 unités, défilement des deux
  couches) ; la seconde couche passe devant la première par un léger décalage de profondeur.
- `FDoom64Textures::IndexOf` : table au lieu d'une recherche (même résultat).

**Tests**
- Compilation : 0 erreur, 0 avertissement.
- Compteur : 29,5 au tic 59, 39 au tic 78 ; sauvegarde au tic 59 puis chargement : 31 trois tics
  plus tard (gardé).
- Captures avant / après (événement `d64place` du mod de test) :
  - MAP12 (boue, secteur 103) et MAP10 (eau) : deux couches qui bougent entre deux captures prises
    à 16 tics d'écart ; le changement ne touche que le sol ;
  - MAP17 (fleuve de sang, liquide et défilement `0x2805`) : décalages du secteur et compteur ;
  - DOOM64RR MAP24 : le sol en 128 × 128 a le grain plus fin de Kex.
- Même image en Vulkan, OpenGL et GLES (écarts de 0,05 % ; 2 % sur MAP17, lumières qui clignotent).
- Configuration de test remise en Vulkan.
- Non-régression (Vulkan) :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02 et MAP05 identiques au pixel à la correction précédente (aucun liquide) ;
    MAP12 change (hasard, et elle a des liquides) ;
  - SVE, Unseen Evil et Doom II `-fast` identiques au pixel ; Doom, Doom II, Heretic, CE : écarts
    habituels ; Hexen : éclair ; Strife : l'Acolyte qui marche est dans une autre image de son
    animation, décor identique ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : un liquide de MAP07, MAP10 ou
MAP12 (deux couches qui glissent en sens croisés), le fleuve de sang de MAP17, et un sol de
DOOM64RR en 128 × 128.
- Test de l'utilisateur : validé (« Test OK », 17/12/2026).

### Étape 5.4 — Palettes animées (`cyclepalettes`), animations en tics de jeu (18/12/2026)

Demandée par l'utilisateur (« tu peux lancer l'étape 5.4 cyclepalettes », en comparant Kex,
Doom64EX, RE, DZDoom, DOOM 64 CE et Unseen Evil).

**Vérifié** (tableau à six colonnes : notes Kex, « Étape 5.4 dans UZDoom-64 ») :
- **Kex** :
  - l'image n d'une animation `cyclepalettes` est la texture dessinée avec la palette n
    (`14017d950` remplit une table de palettes, lue au dessin par `140183d30`) ;
  - palette n d'un PNG 4 bits : entrées `16n` à `16n + 15` du PLTE à la place des 16 premières,
    rien si le PLTE est trop court ; d'un PNG 8 bits : lump `PAL` + 4 lettres + n, sinon entrées
    `16n` à `16n + 15`, noires au-delà du PLTE (`1401825d0`) ;
  - toutes les animations comptent les tics de la carte (`leveltime`) : départ à chaque chargement
    (`14017a470`, partie sauvegardée comprise), arrêt en pause ;
  - un seul ANIMDEFS est lu, le dernier ; une définition du même nom remplace la précédente
    (`140157c80`, `140158af0`).
- **RE** : `textures[pic] = (lump << 4) | palette`, palettes de la ROM ; rythme par masque du tic.
- **Doom64EX** : comme Kex (`GL_SetNewPalette`, `I_ReadImage`), mais les doublons de l'ANIMDEFS
  tournent tous les deux.
- **DZDoom** (idées) : images précalculées à part dans son `DOOM64.pk3`.
- **CE** (indicatif) : images précalculées à part (reprises de Retribution), durées à 35 Hz.
- **Unseen Evil** (indicatif) : textures fixes.
- Données :
  - IWAD : 8 animations en palettes (PNG 4 bits, autant de palettes que d'images), utilisées dans
    30 cartes ; SPORTA (téléporteurs) et STRAKB dès MAP01, CTEL dans 16 cartes ;
  - DOOM64RR : 7 de ces 8 animations sont redéfinies plus loin en animations d'images ; dans Kex,
    seul CASFL98 change encore de palette.
- L'étape 1.3b avait noté que les animations d'UZDoom suivent le temps réel et non les tics de
  Kex, « à revoir en phase 5 » : réglé ici pour toutes les animations Doom 64.

**Fait**
- `D64_PaletteImage` (`d64_sprites.cpp`) : la règle de palette de Kex pour tout PNG à palette,
  sur la source d'image des sprites recolorés (couleurs absentes du PLTE : noires, comme libpng).
- `animations.cpp` : chaque palette qui change une texture devient une texture à part au
  démarrage ; les animations Doom 64 sont menées par le jeu (`ResetDoom64Animations` au
  chargement de la carte, `TickDoom64Animations` à chaque tic, après `P_UpdateSpecials`) et non
  plus par le temps réel d'UZDoom ; dernier ANIMDEFS au format de Kex, même nom = remplacement ;
  précache de toutes les images ; `d64_animations` affiche l'état de chaque animation.
- `Doom64Textures.AddAlias` : ces textures gardent le numéro de leur entrée (sols liquides).

**Tests**
- Compilation : 0 erreur, 0 avertissement.
- États des 15 animations (`d64_animations`) comparés à une simulation du code de Kex, tic par tic
  (`check54.py`) : 90 états identiques (nouvelle carte et pause).
- Pause : 50 tics en pause, les animations ne bougent pas.
- Sauvegarde puis chargement : les animations repartent de l'image −1, puis l'image 0 au tic
  suivant, comme dans Kex.
- Captures : lumières STRAKB de MAP01, plafond SPORTA de MAP01, téléporteur CTEL de MAP13 (les
  points rouges tournent), écran SMONF de MAP06 ; en Vulkan, OpenGL et GLES. Configuration de
  test remise en Vulkan.
- DOOM64RR : 76 animations (83 blocs, 7 remplacés), CASFL98 en 5 palettes.
- Non-régression (Vulkan) :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01 et MAP02 identiques au pixel à la 5.3 ; MAP05 : seules les lumières STRAKB
    autour de la porte bleue changent (palette) ; MAP12 change (hasard, comme avant) ;
  - SVE, Unseen Evil, Doom II et CE identiques au pixel ; Doom et Doom II `-fast` : les yeux du
    visage de la barre d'état (hasard) ; Heretic, Hexen, Strife : écarts habituels ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- MAP01 : les lumières bleues STRAKB de la porte du téléporteur de sortie, et les téléporteurs
  SPORTA (lumières du plafond et du sol) ;
- un téléporteur CTEL (MAP10, MAP13, MAP15 : les points rouges qui tournent) ;
- l'écran SMONF de MAP06 ;
- en pause, les textures ne bougent plus.

- Test de l'utilisateur : validé (« Test OK », 18/12/2026).

### Correction avant la 5.5 — Les grilles des sections haute et basse (18/12/2026)

**Signalé par l'utilisateur** (avant de lancer la 5.5 ; captures UZDoom-64, Doom Builder 64 et
Kex) : dans MAP17, la porte à grille de la ligne 1101 (`C101`, entre deux `C97` en miroir ; porte
split 117, clé bleue) a des trous noirs dans UZDoom-64. Dans Kex, Doom64EX et sur la N64, on voit
la cage et son monstre à travers la grille.

**Vérifié** (tableau à six colonnes : notes Kex, « Correction avant la 5.5 ») :
- **Cause** : la grille est la section haute des lignes 698, 794 et 1100 à 1103 (secteur 63 /
  secteur 60, porte fermée). UZDoom dessine toujours les sections haute et basse dans la passe
  opaque, sans test alpha : les trous restaient noirs et cachaient ce qui est derrière.
  L'occlusion était déjà juste (DRAWMASKED : `D64_CheckClip` ne cache rien derrière).
- **Kex** (`1401854a0`) : ces sections sont opaques (`1400973d0` met l'alpha à 255 ; un trou garde
  la couleur de sa palette), sauf si la ligne a DRAWMASKED ou si le milieu du côté est `BLANK`
  (et pas `?`). L'alpha est mélangé, sans pixel rejeté (`doomSceneMain.shader`). Cette règle
  était notée dans les specs depuis la 2.2, mais elle n'avait pas été codée.
- **RE** et **Doom64EX** : toutes les sections gardent leurs trous (`G_RM_TEX_EDGE2`, test alpha
  pour tous les murs). **DZDoom** : `NoAlphaMask` dans son MAPINFO Doom 64 (idée seulement).
  **CE** : `user_enablealphatest` sur ses lignes, qu'UZDoom ne lit pas (non lancé).
  **Unseen Evil** : sans objet.
- **Données** : 21 sections hautes de l'IWAD gardent leurs trous dans Kex, toutes des grilles de
  porte (MAP10, MAP16, MAP17). 149 autres sections à trous restent opaques dans Kex (par exemple
  `C47` dans MAP09 et MAP14), alors que la N64 et Doom64EX montrent leurs trous : on suit Kex.
  DOOM64RR : 857 sections gardent leur transparence (dont 500 avec des pixels à moitié
  transparents), 39 restent opaques.

**Fait** :
- `D64_SectionKeepsAlpha` (`hw_walls.cpp`) : la règle de Kex. `HWWall::PutWall` pose
  `HWF_D64MASKED` (`hw_drawstructs.h`) sur une telle section haute ou basse.
- `HWDrawInfo::AddWall` (`hw_drawlistadd.cpp`) la range avec les murs masqués (test alpha), comme
  un milieu masqué. Une texture à moitié transparente (mods) va dans la passe translucide,
  mélangée comme dans Kex.
- Rien ne change pour les autres jeux ni pour les sections que Kex dessine opaques.
- Docs : notes Kex, specs § 12, provenance.

**Tests** :
- Compilation : 0 erreur, 0 avertissement.
- Captures avant / après, placées avec `d64_viewline` :
  - MAP17, ligne 1101 (vue de l'utilisateur) : la cage et son monstre se voient à travers la
    grille, en Vulkan, OpenGL et GLES ;
  - MAP10, ligne 1418 (`C88`) et MAP16, ligne 2124 (`C101`) : grilles ajourées ;
  - MAP09, lignes 0 et 12 (`C47`, opaques dans Kex) : identiques au pixel ;
  - DOOM64RR : grilles de MAP06 (ligne 1765) et de MAP34 (ligne 804) ajourées, section basse RVBA
    de MAP08 (ligne 3169) mélangée. Pas de capture « avant » pour ces trois vues.
- Non-régression :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02 et MAP05 identiques au pixel à la 5.4 ; MAP12 change (hasard, comme
    avant) ;
  - SVE et Doom II identiques au pixel à la 5.4 ; Doom, Doom II `-fast`, Heretic, Hexen, Strife,
    Unseen Evil et CE varient autant entre deux lancements du même build (monstres, visage de la
    barre d'état, hasard) : le code ne touche que les cartes Doom 64 ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- MAP17 : la porte à grille de la clé bleue (ligne 1101), au même endroit que sa capture ;
- MAP10 et MAP16 : les autres portes à grille ;
- si possible, des sections que Kex garde opaques : les quatre piliers du centre de MAP09
  (`C47`, secteur 24) doivent avoir des trous noirs dans les deux moteurs.

- Test de l'utilisateur : validé (« Test OK », 18/12/2026).

### Étape 5.5 — Filtre 3 points de la N64 (18/12/2026)

Demande de l'utilisateur : « vas-y lance étape 5.5 ».

**Vérifié** (tableau à six colonnes : notes Kex, « Étape 5.5 dans UZDoom-64 ») :
- **Kex** : le rappel de `r_filtering` (`140187f30`) choisit le shader de la scène,
  `doomSceneFilter` (filtre 3 points) ou `doomSceneNoFilter`. `r_filtering` vaut 1 par défaut. La
  scène (`140189cc0`) dessine avec lui les murs, sols, plafonds, plaques et sprites. L'arme
  (`140191d20`) est toujours dessinée sans filtre. Le lien entre le réglage et les shaders, déduit
  des noms à l'étape 0.6, est confirmé.
- **Shader de Kex** (GPL v2+) : recul de 0,75 texel, quatre texels lus au niveau 0, chacun replié
  en miroir, trois mélangés selon le triangle qui contient le point.
- **Texels transparents** : Kex mélange leur couleur de palette, noire pour les 18 textures à trous
  et 944 des 947 sprites de DOOM64.WAD, et pour 97 % des pixels transparents de DOOM64RR. UZDoom
  recolore ces texels avec leurs voisins (`SmoothEdges`).
- **RE** : filtre 3 points de la console (`G_TF_BILERP`), toujours. **Doom64EX** : bilinéaire
  d'OpenGL par défaut. **DZDoom** : filtres de GZDoom, bilinéaire dans son `doom64.ini`.
  **CE** : filtre 3 points en option (`ce_filter`), désactivé par défaut (idée seulement).
  **Unseen Evil** : pas de filtre 3 points.
- **Choix de l'utilisateur** pour le réglage par défaut : « Activé comme Kex ».

**Fait** :
- Réglage `d64_filtering` (défaut 1, enregistré), nommé d'après `r_filtering` ; à 0, le filtrage
  d'UZDoom (`gl_texture_filter`).
- Drapeau `TEXF_D64Filter` (`textures.h`), `FRenderState::SetD64Filter` : posé par `SetFog` pour
  chaque surface d'une carte Doom 64 ; retiré pour l'arme, le ciel, le 2D et à la fin de la scène.
- `d64Filter3Point` dans `getTexel` (`main.fp` pour OpenGL et Vulkan, copie GLES) : algorithme du
  shader de Kex, texels lus en leur centre au niveau 0 avec l'échantillonneur d'UZDoom, texel
  transparent lu noir. GLES en GLSL 1.00 : pas de filtre (ni `textureSize` ni `textureLod`).
- Docs : notes Kex (nouvelle section, § 7), notes des shaders de Kex, specs § 12, provenance.

**Tests** :
- Compilation : 0 erreur, 0 avertissement.
- **Problème de compilation trouvé et corrigé** : les premières captures montraient le monde net,
  filtre activé. Le drapeau était bien posé, mais `GetTextureModeAndFlags` le perdait. Ninja
  n'avait enregistré aucune dépendance d'en-tête pour `gles_renderstate.cpp` et `gles_shader.cpp`
  (compilés le 16/12, à la 5.2b). Ces deux objets n'étaient donc pas recompilés, et l'éditeur de
  liens gardait leur ancienne version de la fonction pour tous les rendus. Objets supprimés puis
  recompilés : le filtre agit. `hw_renderstate.h`, `textures.h` et les en-têtes GLES n'avaient pas
  changé entre la 5.2b et la 5.5 : les étapes déjà commitées ne sont pas touchées.
- `d64_filtering 0` : mêmes pixels que le build précédent (MAP16, MAP09, MAP17 ; seuls le texte de
  la console et l'eau de MAP10 varient, comme d'habitude).
- Filtre activé, captures placées avec `d64_viewline` (MAP01 : départ, porte 54 de près, grille
  1062, plaque 762 ; MAP09, MAP10, MAP16, MAP17 ; DOOM64RR MAP06 et MAP08) :
  - murs, sols et sprites lissés, avec les facettes en diagonale du filtre 3 points (porte de
    MAP01 de près) ;
  - l'arme et le HUD restent nets, comme dans Kex ;
  - OpenGL et GLES identiques à Vulkan à 1 / 255 près.
- Avec le filtre, `gl_texture_filter` 0 donne la même scène au pixel près que le réglage de test
  (6). Avec 4 (linéaire), la scène change de 1 ou 2 / 255 au plus (précision de la carte
  graphique), et l'arme suit ce réglage d'UZDoom.
- Non-régression (la première passe a été refaite : un essai avait laissé `gl_texture_filter` à 4
  dans la config de test) :
  - `modcheck` OK ; 40 cartes et 61 cartes de DOOM64RR sans erreur, filtre activé ;
  - 900 tics, filtre désactivé : MAP01, MAP02 et MAP05 identiques au pixel à la 5.4 ; MAP12 change
    (hasard, comme avant) ;
  - Strife et SVE identiques au pixel ; Doom, Doom II (+ `-fast`), Heretic, Hexen et Unseen Evil
    varient dans les mêmes zones qu'entre deux lancements du même build (monstres, visage de la
    barre d'état) ;
  - DOOM 64 CE : 826 pixels changent de 5 / 255 au plus, au bord de la lumière verte d'un objet
    sur le sol, et à l'identique d'un lancement à l'autre. Le filtre n'est pas actif hors des cartes
    Doom 64. La cause probable, non vérifiée : le shader principal, recompilé avec la nouvelle
    branche, arrondit autrement certains calculs. Invisible à l'œil ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex, filtrage activé) :
- MAP01 au départ, puis de près contre un mur et contre la porte de départ : textures lissées avec
  les facettes en diagonale du filtre 3 points ; l'arme reste nette ;
- les sprites (monstres, objets) : lissés ; leurs bords restent nets (test alpha d'UZDoom), alors
  que Kex les adoucit (étape facultative 5.6) ;
- MAP17, la porte à grille de la clé bleue : barreaux lissés, bordés de sombre comme dans Kex ;
- dans la console, `d64_filtering 0` : retour aux textures nettes (filtrage d'UZDoom), puis
  `d64_filtering 1`.

- Test de l'utilisateur : validé (« à œil on dirait que tout semble correct », 18/12/2026). Quatre
  captures au même endroit dans les deux moteurs : MAP01 au départ (porte, trou du plafond),
  la cage du terminal avec le zombie derrière la grille, un Demon dans un couloir, une porte à
  grille avec un monstre derrière. Murs, sols, grilles et sprites lissés de la même façon ; l'arme
  reste nette dans les deux. Seul le HUD diffère (phase 6).

### Étape 5.6 — Sprites mélangés comme Kex (facultative, 18/12/2026)

Demande de l'utilisateur : « Lancer la 5.6 ».

**Vérifié** (tableau à six colonnes : notes Kex, « Étape 5.6 dans UZDoom-64 ») :
- **Kex** : la scène (`140189cc0`) coupe le test et l'écriture de profondeur (`1400530d0`) et
  mélange tout avec `SRC_ALPHA` / `ONE_MINUS_SRC_ALPHA` ; la table des états GL
  (`kexRHIStateGL::vftable`) a été relue pour nommer chaque appel. Ordre : sous-secteurs de
  l'arrière vers l'avant (`140189950`), murs, sols, plafonds, puis sprites triés. Chaque sprite est
  découpé par les sous-secteurs qu'il traverse (`r_clipspritefragments`, `r_clipallspritetypes`,
  activés par défaut ; `14018dd80`, `14018eec0`), sauf par un mur à une face.
- **RE** : même ordre, sans tampon de profondeur, sprites mélangés ; sprite entier dans le plus
  proche de trois sous-secteurs. **Doom64EX** : tampon de profondeur, sprites mélangés (seuil 0,01).
  **DZDoom** : test alpha 0,5, `gl_spriteclip=0`. **CE**, **Unseen Evil** : réglages d'UZDoom et de
  GZDoom (indicatif).
- **Correction** : les 29 objets nés au-dessus du plafond (3.5a) ne restent pas visibles dans Kex.
  `P_ZMovement` (`140153bb0`) les ramène sous le plafond dès le premier tic, comme RE et comme
  UZDoom (lampes de MAP04 à z 202 sous un plafond à 256). La note de la 3.5a était fausse.
- **Choix de l'utilisateur** parmi trois effets possibles : seulement « Bords des sprites » (ni le
  mélange des grilles, ni les sprites non coupés par les murs voisins).

**Fait** :
- Réglage `d64_spriteblend` (défaut 1, enregistré). Kex n'a pas de réglage ; le nom suit
  `gl_sprite_blend` d'UZDoom.
- `HWSprite::Process` (`hw_sprites.cpp`) : sur une carte Doom 64, un sprite face à la caméra de
  style normal ou translucide est mélangé sans test alpha (`STYLEHW_NoAlphaTest`) et trié avec les
  objets translucides. Modèles, sprites plats ou muraux et autres styles : règles d'UZDoom. Aucun
  shader changé.
- Docs : notes Kex (nouvelle section, note des objets suspendus corrigée), notes des shaders, specs
  § 12, analyses, provenance.

**Tests** :
- Compilation : 0 erreur, 0 avertissement ; `modcheck` OK.
- Captures, monde figé (`freeze`), mélange activé puis désactivé :
  - MAP01 : un Demon et un Spectre posés devant le joueur, la cage du terminal ;
  - MAP10 : un Demon devant l'eau (seconde couche translucide) et la grille de la ligne 1418 ;
  - MAP17 : la porte à grille de l'utilisateur, monstre derrière ;
  - DOOM64RR MAP02 : sprites RVBA.
  - Bords des sprites fondus dans le décor avec la frange sombre, au lieu de l'escalier du test
    alpha ; le Spectre reste translucide ; le Demon reste devant l'eau et la grille, le monstre
    de MAP17 derrière les barreaux. L'eau ne change que de 1 / 255 (bruit d'un lancement à l'autre).
  - OpenGL identique à Vulkan à 1 / 255 près. GLES : écart de 1 à 4 / 255 sur tout l'écran, déjà
    présent sans le mélange ; activé ou non, le mélange ne change que le bord des sprites, comme en
    Vulkan.
  - Sans le filtre 3 points (`d64_filtering 0`) : 300 pixels au plus changent (9 / 255), là où le
    filtrage d'UZDoom adoucit déjà les bords.
  - DOOM64RR MAP02 avec `stat fps` : 500 images par seconde (maximum de la config de test), avec ou
    sans mélange.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur, mélange activé ;
  - 900 tics, mélange et filtre désactivés : MAP01, MAP02 et MAP05 identiques au pixel à la 5.5 ;
    MAP12 change (hasard, comme avant) ;
  - SVE identique au pixel ; Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife et Unseen Evil
    varient dans les zones habituelles (monstres, visage) ; Strife est identique à un lancement du
    build de la correction des grilles, dont deux lancements diffèrent déjà au même endroit ;
  - DOOM 64 CE : identique au pixel au build d'avant la 5.5 (correction des grilles). L'écart de
    5 / 255 relevé à la 5.5 a disparu ; sa cause n'est pas élucidée, et le mélange n'agit pas hors
    des cartes Doom 64 ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- MAP01 et une carte avec des monstres : bords des monstres et des objets adoucis, bordés de
  sombre comme dans Kex, au lieu de l'escalier net ; le Spectre reste translucide ;
- un monstre derrière une grille (MAP17) ou devant de l'eau (MAP10) : bien placé ;
- dans la console, `d64_spriteblend 0` : retour aux bords nets d'UZDoom, puis
  `d64_spriteblend 1`.

- Test de l'utilisateur : validé (« pour moi tout a l'air de fonctionner correctement »,
  18/12/2026). Captures dans les deux moteurs : un Demon dans un couloir, la porte à grille de
  MAP17 avec un monstre derrière, des monstres dans l'eau de MAP10. Bords des sprites adoucis comme
  dans Kex ; monstre de MAP17 caché par les barreaux pareil.
  - Dans une première série, Kex semblait couper le haut du Demon et le côté d'un monstre de MAP10
    par des lignes droites. L'utilisateur a refait les captures : le Demon y était sur une autre
    image de son animation, et les monstres de MAP10 à d'autres positions. Aux mêmes images, les
    bords droits (haut du Demon, côté du monstre) sont aussi dans UZDoom-64 : ce sont les bords des
    images des sprites, pas une découpe de Kex. Rien à changer.

### Question avant la phase 6 — Réutiliser tel quel le shader du filtre 3 points de Kex ? (18/12/2026)

Question de l'utilisateur : le shader du filtre 3 points de `Doom64.kpf` peut-il être chargé tel
quel par UZDoom ? Réponse (sans code) : non, il est écrit dans le dialecte à macros de Kex et attend
les entrées de Kex (pages de textures 1024 × 1024, données par sommet) ; les `.bin` sont compilés
pour Kex. Son algorithme, lui, a été repris à la 5.5 dans le shader d'UZDoom (`d64Filter3Point`),
avec seulement la lecture des texels adaptée ; licence GPL v2+, attribution à Samuel Villarreal.

### Correction avant la phase 6 — Grilles mélangées comme Kex (18/12/2026)

L'utilisateur a comparé la cage du zombie de MAP01 (deux captures) : dans Kex, les barreaux sont
plus épais, bordés d'un dégradé sombre et doux ; dans UZDoom-64, ils sont fins, aux bords nets.

**Vérifié** (tableau à six colonnes : notes Kex, « Correction avant la phase 6 ») :
- **Kex** : grilles dessinées comme toute la scène, sans test alpha (`1400530d0`, `140189cc0`) ;
  milieux masqués et sols gardent leur alpha (`140183d30`, `140186e40`). Leurs texels transparents
  sont noirs : le filtre mêle ce noir au bord des barreaux. C'était l'option « Bords des grilles »
  écartée à la 5.6.
- **RE** : couverture tirée de l'alpha (`G_RM_TEX_EDGE2`), bords nets. **Doom64EX** : test alpha à
  0,01, presque tout le bord gardé. **DZDoom** : 0,5 (`doom64.ini`). **CE**, **Unseen Evil** :
  réglages d'UZDoom et de GZDoom (0,5).

**Fait** :
- Réglage `d64_maskblend` (défaut 1, enregistré, `hw_walls.cpp`).
- `HWWall::PutWall` : milieu masqué ou section à trous (`HWF_D64MASKED`) d'une carte Doom 64 dont la
  texture a des trous → liste translucide, `STYLE_Translucent`, drapeau `HWF_D64BLEND` ;
  `RenderTranslucentWall` : sans test alpha.
- `HWDrawInfo::AddFlat` : sol ou plafond à trous d'une carte Doom 64 → liste translucide avec
  `HWFlat::d64blend` ; `DrawFlat` : sans test alpha.
- Docs : notes Kex, notes des shaders, specs § 12, analyses, provenance.

**Tests** :
- Compilation : 0 erreur, 0 avertissement (209 objets recompilés, en-tête changé ; les 7 objets sans
  dépendances d'en-tête n'incluent aucun en-tête du projet) ; `modcheck` OK.
- Captures, monde figé après le fondu d'entrée (au 30ᵉ tic, le fondu changeait la luminosité d'un
  lancement à l'autre), mélange activé puis désactivé :
  - MAP01, cage du zombie (ligne 359) : barreaux plus épais, plus sombres et plus doux, comme la
    capture Kex de l'utilisateur ; grille du fond 1062 ;
  - MAP17, porte 1101 : le monstre reste derrière les barreaux ;
  - MAP10, grille 1418 : le Demon reste devant la grille et l'eau ;
  - MAP37 : plafond grillagé `C88` adouci de même (le ciel rouge animé change entre deux lancements) ;
  - DOOM64RR MAP06 (grille 1765) ; MAP52 : 380 images par seconde avec le mélange, 362 sans.
  - OpenGL identique à Vulkan à 1 / 255 près hors du texte de la console ; GLES à 3 / 255 près sur
    la cage (écart habituel de GLES).
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur, mélange activé ;
  - 900 tics, mélanges et filtre désactivés : MAP01, MAP02 et MAP05 identiques au pixel à la 5.6 ;
    MAP12 change (hasard, comme avant) ;
  - Doom, Doom II (+ `-fast`) et SVE identiques au pixel ; Heretic, Hexen, Strife et Unseen Evil
    varient dans les zones habituelles ;
  - DOOM 64 CE : 1 241 pixels (8 / 255 au plus) au bord de la lumière verte d'un objet. Ce point
    varie d'un lancement à l'autre : les lancements de la 5.4 et de la 5.5 sont identiques entre
    eux, ceux de la correction des grilles et de la 5.6 aussi, et celui-ci diffère des deux. C'est
    donc du bruit, pas la recompilation du shader supposée à la 5.5 ; le mélange n'agit que sur les
    cartes au format Doom 64 ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- MAP01, la cage du zombie : barreaux plus épais, bordés d'un dégradé sombre, comme dans Kex ;
- MAP17 (porte à grille, monstre derrière) et MAP10 (grille, eau et monstres devant) : bon ordre ;
- dans la console, `d64_maskblend 0` : retour aux barreaux nets, puis `d64_maskblend 1`.

- Test de l'utilisateur : validé (« tout me semble correct à présent à l'œil », 18/12/2026).
  Captures dans les deux moteurs : la cage du zombie de MAP01 vue de face et de biais, la porte à
  grille de MAP17 avec le monstre derrière, la grille et l'eau de MAP10 avec les monstres devant.
  Barreaux de même épaisseur et bordés de sombre comme dans Kex ; ordre des monstres et des grilles
  conforme.

### Correction avant la phase 6 — Sons de douleur et de mort du joueur (18/12/2026)

Signalement de l'utilisateur (premier de deux bogues, corrigés un par un) : le joueur ne crie ni
quand il est blessé (monstres, sols qui blessent) ni quand il meurt ; il le fait dans Kex, sur la
N64 et dans Doom64EX.

**Vérifié** (tableau à six colonnes : notes Kex, « Correction avant la phase 6 : sons de douleur et
de mort du joueur ») :
- **Kex** : `P_DamageMobj` (`14015ec10`) et `P_KillMobj` (`14015ea20`) ne jouent aucun son pour le
  joueur (seulement la vibration `tactile/SFX_052`). Les sons viennent des états : `A_Pain` 4 tics
  après le coup (son 20, `SFX_052`) ; `A_Scream` 10 tics après la mort, quelle que soit la santé
  (son 39, `SFX_071`) ; `A_XScream` pour les gibs sous − 100 (son 23, `SFX_055`).
- **RE** joue en plus `sfx_plrpain` à chaque dégât et `sfx_plrdie` / `sfx_slop` dans
  `P_KillMobj` ; **Doom64EX** : `A_PlayerScream` joue toujours `sfx_plrdie` ; **DZDoom**, **CE**,
  **Unseen Evil** : sons de joueur `*pain…`, `*death`, `*gibbed`.
- **Cause** : le joueur Doom 64 cherche ses sons de joueur (`*pain100` à `*pain25`, `*death`,
  `*xdeath`, `*gibbed`) ; le SNDINFO de Doom, lu avant, les associe à des lumps absents de
  DOOM64.WAD. `d64_sound` avant la correction : lump « - » pour les sept.

**Fait** : `filter/doom64/sndinfo.txt` : `*pain100` → `SFX_052` (doublé pour `*pain75`, `*pain50`,
`*pain25`, volume 0,901), `*death` → `SFX_071` (doublé pour `*xdeath`), `*gibbed` → `SFX_055`.
Docs : notes Kex, specs § 13, provenance.

**Tests** (mod de test du scratchpad : gestionnaire qui blesse le joueur et lit son canal de voix) :
- Compilation sans avertissement ; `modcheck` OK ; `d64_sound` : `*pain100` et `*pain25` →
  `SFX_052` (0,901), `*death` et `*xdeath` → `SFX_071`, `*gibbed` → `SFX_055`.
- Deux coups espacés (10 puis 30) : cri de douleur 4 tics après chacun.
- Mort à − 25 : cri de mort 9 tics après (Kex retire aussi 0 ou 1 tic au hasard) ; mort à − 60
  (cas `*xdeath`) : même cri ; mort à − 150 : son des gibs (`A_XScream`).
- Sol `WATERA` de MAP04 (secteur 32, 5 points tous les 32 tics) : cri de douleur 4 tics après le
  premier coup ; aux coups suivants, la voix jouait encore au moment du coup (le test ne peut pas
  montrer la reprise du son).
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02 et MAP05 identiques au pixel à la correction des grilles ; MAP12 change
    (hasard, comme avant) ;
  - Doom, SVE et Unseen Evil identiques au pixel ; Doom II (+ `-fast`), Heretic, Hexen, Strife et
    DOOM 64 CE varient dans les zones habituelles (CE : le bord de la lumière verte, qui change d'un
    lancement à l'autre) ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- se faire toucher par un monstre : cri de douleur à chaque coup ;
- marcher sur un sol qui blesse (MAP04, eau `WATERA` ; MAP07) : cri de douleur ;
- mourir : cri de mort ; mourir déchiqueté (roquette, tonneau de près) : son des gibs.

- Test de l'utilisateur : validé (« tout semble fonctionner correctement jusqu'à présent »,
  18/12/2026) : cri de douleur quand le joueur est blessé par les monstres ou les sols liquides, cri
  de mort quand il meurt.

### Question avant la phase 6 — Lumières dynamiques, brightmaps et multijoueur ? (21/12/2026)

Question de l'utilisateur, avant son deuxième bogue : Doom 64 pourra-t-il utiliser les lumières
dynamiques, les brightmaps et le multijoueur d'UZDoom ? Vérifié dans le code et les données ; rien
n'a été lancé et aucun code n'a changé.

**Réponse : oui pour les trois, mais chacun demande encore du travail.** Rien de tel n'a été trouvé
dans Kex : ce seront des options d'UZDoom-64, désactivées par défaut.

- Lumières dynamiques : gérées par le moteur sur les cartes Doom 64, mais sans définition pour ce jeu,
  et trop faibles dans les secteurs sombres (couleur du secteur appliquée avant elles).
- Brightmaps : sans effet aujourd'hui, pour la même raison.
- Multijoueur : le réseau suit nos 30 Hz, mais les 40 cartes n'ont qu'un départ de joueur, et les
  monstres ne cherchent que le joueur 1.

Causes et étapes prévues (phase 8, 8.a à 8.d) : `analyses.md` § 9.

### Correction avant la phase 6 — Missiles entre monstres du même type (21/12/2026)

**Signalé par l'utilisateur** (deuxième de quatre bogues de portage, un à la fois) : sur MAP03, il a
filmé les Nightmare Imps dans les deux moteurs. Dans UZDoom-64, ceux qui se touchent avec leurs
boules de feu se blessent et se tuent (cadavres sans que le joueur tire). Dans Kex, les boules
explosent sur eux sans les blesser. Selon lui, c'est aussi le cas sur la N64 et dans Doom64EX.

**Vérifié** (six sources, tableau dans `kex/kex-notes.md`) : dans Kex (`140153430`, `140162d00`),
DOOM64-RE (`p_base.c`) et Doom64EX (`p_map.cc`), un missile qui touche un objet du type de son tireur
explose sans le blesser, sauf entre joueurs. Seul le type exact compte : un Nightmare Imp blesse un
Imp, un Baron un Hell Knight. Tirs instantanés, mêlée et charges des Lost Souls ne sont pas concernés.

**Cause** : deux défauts. Notre impact de fin de tic (étape 3.9b) blessait l'objet qui avait arrêté le
missile, même quand UZDoom l'avait reconnu intouchable. Et UZDoom donnait à tous les monstres Doom 64
la même espèce, `Doom64Monster` : corriger le seul impact aurait supprimé tous les combats entre
monstres par missiles.

**Fait** :
- `Doom64Monster.BeginPlay` (`doom64base.zs`) : chaque classe est sa propre espèce (si elle n'en
  déclare pas), comme chaque type de Kex ;
- `P_CanAttackHurt` (`p_map.cpp`, `p_local.h`) : accès à la règle d'UZDoom (`CanAttackHurt`) ;
- `D64_DeferMissileImpact` (`d64_mobj.cpp`) : l'objet que le tireur ne peut pas blesser n'est pas
  gardé ; le missile explose sans dégâts ni tirage de hasard, comme Kex. Les réglages de combats
  entre monstres d'UZDoom restent respectés.
- Docs : notes Kex, specs § 13, provenance. Les notes sur les lumières, les brightmaps et le
  multijoueur (question précédente) partent dans le même commit.

**Tests** (mod de test du scratchpad, jamais commité : un tireur attaque une cible immobile avec son
propre état d'attaque) :
- Compilation sans avertissement ; `modcheck` OK.
- Même type, avant → après : Nightmare Imp 15 → 0 dégât, Imp 15 → 0, Baron 8 → 0, Hell Knight
  56 → 0, Mancubus 24 → 0, Cacodemon 35 → 0 ; Arachnotron 0 → 0. Le missile explose au contact.
- Types différents, toujours blessés : Imp → Nightmare Imp (4 essais sur 4 ; un premier essai raté à
  cause de la visée faussée sur une cible en partie invisible), Nightmare Imp → Imp, Hell Knight ↔
  Baron, Cacodemon → Imp. Balles de Zombieman sur un Zombieman et roquette du joueur : inchangées.
- MAP03, couloir des Nightmare Imps de la vidéo (joueur dans leur secteur en mode dieu, tous les
  monstres réveillés, 1 200 tics) : avant, 3 Nightmare Imps tués par des Nightmare Imps ; après, 0,
  avec 24 boules de feu qui explosent sur un Nightmare Imp sans dégâts.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02 et MAP05 identiques au pixel à la correction des sons du joueur ;
    MAP12 change (hasard, comme avant) ;
  - SVE et Unseen Evil identiques au pixel ; Doom, Doom II (+ `-fast`), Heretic, Strife et
    DOOM 64 CE varient dans des zones de bruit (arme qui balance, flammes, monstre qui marche,
    lumière verte de CE) ; Hexen : classe du personnage différente d'un lancement à l'autre ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Outils du scratchpad : plusieurs scripts de test avaient disparu du dossier temporaire ; ils ont
  été reconstitués. Le contrôle sans fenêtre (`-errorlog`) ne doit pas recevoir `+logfile`, qui le
  désactive (`d_main.cpp`) : deux erreurs de mon mod de test ont ouvert une fenêtre chez
  l'utilisateur avant cette correction du script.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : MAP03, les Nightmare Imps qui se
touchent avec leurs boules de feu ne se blessent plus ; un Imp et un Nightmare Imp, ou un Hell Knight
et un Baron, se blessent toujours.

- Test de l'utilisateur : validé (« Test OK », 21/12/2026).

### Correction avant la phase 6 — Couleurs du ciel et du brouillard (21/12/2026)

**Signalé par l'utilisateur** (troisième bogue de portage), avec quatre captures :
- MAP10 : ciel marron et noir dans UZDoom-64, orange dans Kex ;
- MAP24 de DOOM64RR : brouillard orange dans UZDoom-64, vert très sombre dans Kex.

**Deux causes différentes** (détail et tableau des six sources dans `kex/kex-notes.md`) :
- **MAP10** : le dégradé derrière les nuages (étape 5.1b) était dessiné sans texture ; le shader
  d'UZDoom pour ce cas (`func_notexture.fp`) ne connaît que la première couleur. Le ciel n'avait que
  la couleur du haut (noir). L'erreur n'avait pas été vue à la 5.1b : le dégradé de MAP12, comparée
  alors avec Kex, est d'un bleu presque noir. En OpenGL et GLES, le feu de la 5.1c n'avait lui aussi
  qu'une couleur, car ces rendus n'envoient un dégradé qu'après `EnableGradient`.
- **MAP24 du mod** : `fogcolor = 5a 2a 00`. Kex coupe un nombre à la première lettre et lit donc
  `5`, `a`, `2` (code machine de `140068370`). Nous lisions (5a, 2a, 00), un orange.

**Fait** :
- `hw_d64sky.cpp` : dégradé dessiné par le shader avec texture (image des nuages en pochoir blanc,
  sans mélange), `EnableGradient` pour les nuages et le feu ; aucun shader modifié ;
- `d64_skydefs.cpp` : mots des couleurs coupés comme Kex (`NextKexWord`) ; message avec `developer 2`
  quand la couleur lue n'est pas celle qui est écrite ;
- notes Kex corrigées : `levelnum = 08` se lit 0 dans Kex et non 8 ; sans effet trouvé, car il cherche
  les cartes par leur nom. UZDoom-64 garde 8.

**Tests** :
- Compilation sans avertissement ; `modcheck` OK.
- `d64_skydefs` : les 11 ciels de l'IWAD inchangés ; dans DOOM64RR, les 15 couleurs égales à la
  simulation de la règle de Kex.
- MAP10, couleur la plus sombre entre les nuages à 29 % de la hauteur de l'écran : Kex (72, 20, 1),
  UZDoom-64 (68, 17, 0), mêmes valeurs en Vulkan, OpenGL et GLES (à 2 près). MAP17 orange elle aussi ;
  MAP12 garde ses nuages violets, avec un bleu très sombre vers l'horizon.
- MAP24 de DOOM64RR, au lieu des captures de l'utilisateur : lointain (10, 20, 4) ; Kex mesuré
  (10, 19, 2) ; avant (180, 84, 0).
- Feu de MAP23 : en OpenGL, entièrement vert avant ; du vert au jaune maintenant, comme en Vulkan et
  GLES (Vulkan inchangé au pixel).
- MAP01 (étoiles) identique au pixel ; MAP09 (deux couleurs égales) : écart de 1 au plus.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02 et MAP05 identiques au pixel à la correction des missiles ; MAP12 ne change
    que dans son ciel (27 au plus) ;
  - SVE identique au pixel ; Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Unseen Evil et
    DOOM 64 CE : bruit, mesuré en lançant deux fois le même moteur (mêmes zones) ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Outils du scratchpad : les tests lancés ensemble se gênaient, car UZDoom met en pause un jeu dont la
  fenêtre n'est pas au premier plan (`i_pauseinbackground`). Chaque test a maintenant sa copie de la
  configuration, sans cette pause : toute la série prend 2 minutes.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) :
- MAP10 : ciel orange ; MAP16, MAP17, MAP27 et MAP35 aussi ;
- MAP24 de DOOM64RR : brouillard vert sombre. Le brouillard change aussi sur d'autres cartes du mod,
  par exemple MAP33 (écran-titre) et MAP62, vert au lieu de rouge sombre.

- Test de l'utilisateur : validé (« Test OK », 22/12/2026).

### Correction avant la phase 6 — Textures en miroir vertical (22/12/2026)

**Signalé par l'utilisateur** (quatrième bogue de portage), avec huit captures de MAP03 et les lignes
relevées dans Doom Builder 64 : sous les deux écrans (lignes 53 et 55) et sous la petite trappe
(ligne 16), la texture basse n'est pas alignée avec les murs voisins ; elle l'est dans Kex, sur la N64 et
dans Doom64EX. Il pensait aux drapeaux « Upper / Lower Unpegged », et à d'autres cartes touchées.

**Il avait raison sur les deux points, avec un drapeau de plus** (détail et tableau des six sources dans
`kex/kex-notes.md`) : « Lower Unpegged » avec le miroir vertical. La texture commence alors dans sa
deuxième copie, que le miroir retourne. UZDoom ramène les coordonnées des murs près de zéro en retirant
un nombre entier de répétitions ; un nombre impair retournait la texture. 674 sections de mur sont
touchées dans 21 cartes de l'IWAD, 6 378 dans 54 cartes de DOOM64RR.

La 2.6b avait mis la bonne coordonnée avant cette réduction sans voir la réduction elle-même : ses
captures de MAP01 et MAP02 n'avaient aucun cas impair, et la ligne 65 de MAP03, qui en était un, n'avait
pas été comparée à Kex.

**Fait** : `HWWall::CheckTexturePosition` (`hw_walls.cpp`) retire un nombre pair de répétitions sur un mur
en miroir vertical, et borne ces murs en hauteur (utile seulement avec le filtrage d'UZDoom). DZDoom
avait déjà corrigé le même défaut de la même façon ; aucun code copié.

**Tests** :
- Compilation sans avertissement ; `modcheck` OK.
- MAP03, lignes 16, 53 et 55 : la bande claire continue celle des murs voisins, comme dans les captures
  de Kex de l'utilisateur. Ligne 65 : les bandes du milieu rejoignent celles des côtés.
- MAP05, MAP06 et MAP12 : murs voisins raccordés, qui ne l'étaient pas avant (par exemple MAP05 ligne
  117) ; porte de MAP12 (ligne 52) avec son cadre sur les bords. Pas encore comparées à Kex.
- MAP03 et MAP06 : mêmes images en Vulkan, OpenGL et GLES (à 1 ou 2 près). Six cartes de DOOM64RR regardées après la
  correction, sans défaut visible ; plusieurs vues étaient trop sombres pour bien juger.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics avec le filtrage d'UZDoom : MAP02 identique au pixel ; quelques pixels changent sur MAP01 (11
    au plus), MAP05 et MAP12. Un essai sans le bornage donne les quatre cartes identiques au pixel :
    il est seul en cause. Avec le filtre par défaut, le bornage ne change aucun pixel (MAP01, MAP12) ;
  - SVE identique au pixel ; Doom, Doom II (+ `-fast`), Heretic, Hexen, Strife, Unseen Evil et
    DOOM 64 CE : bruit, mesuré en lançant plusieurs fois le même moteur (mêmes zones ; Strife et CE
    identiques au pixel à un lancement d'avant) ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : MAP03 aux trois endroits de ses captures ;
MAP05, MAP06 et MAP12, les plus visibles.

- Test de l'utilisateur : validé (« Test OK », 22/12/2026).

### Correction avant la phase 6 — Grilles en miroir horizontal (22/12/2026)

**Dernier bogue de l'utilisateur** : la porte rouge de MAP12 (lignes 51 et 52), avec une barre au milieu. Déjà
corrigé par la correction précédente ; ses captures montrent la même porte dans les deux moteurs.

**Sa question** : nos drapeaux « Mirror Texture Horizontal » et « Vertical » font-ils exactement comme Kex,
Doom64EX et la N64 ? Le code n'est pas le même, la règle oui (tableau dans `kex/kex-notes.md`). La position
de toutes les sections de mur a été calculée avec les formules de Kex et avec les nôtres :
- vertical : aucun écart dans l'IWAD (66 786 sections), ni sur les sections en miroir de DOOM64RR ;
- horizontal : un écart, le milieu des lignes à deux faces. 35 grilles de l'IWAD (MAP02, MAP18, MAP25, MAP29,
  MAP37) et 9 222 milieux de DOOM64RR étaient retournés de gauche à droite ;
- la N64 diffère de Kex sur 29 sections hautes, surtout les portes de MAP07 (d'après DOOM64-RE, pas vérifié sur
  une console) ; Doom64EX fait comme Kex, et nous aussi.

**Cause** : la même que pour le miroir vertical. `HWWall::DoMidTexture` ramenait le décalage de la texture
dans la première copie en retirant un nombre entier de largeurs, parfois impair.

**Fait** : `DoMidTexture` retire un nombre pair de largeurs sur une ligne en miroir horizontal, et borne la
texture en largeur (utile seulement avec le filtrage d'UZDoom). DZDoom avait corrigé ce point de la même
façon ; aucun code copié.

**Tests** :
- Compilation sans avertissement ; `modcheck` OK.
- Avant et après : MAP18 (lignes 75, 82, 1683), l'arche sculptée des grilles est entière, elle était coupée au
  raccord ; MAP37 (1127, 1431) de même ; MAP02 (1113) et MAP29 (1044, 1047), l'ouverture du grillage est
  symétrique ; MAP25 (141) et DOOM64RR MAP19 changent aussi. Pas encore comparées à Kex.
- MAP18 et MAP29 : mêmes images en Vulkan, OpenGL et GLES (à 1 ou 2 près).
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel à la correction précédente ;
  - Strife, SVE et DOOM 64 CE identiques au pixel ; Doom, Doom II (+ `-fast`), Heretic, Hexen et Unseen
    Evil : bruit habituel (animations, visage du joueur, classe de joueur au hasard dans Hexen) ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Hexen s'est arrêté une fois 1,8 s après son lancement. Image mémoire lue : `abort` pendant la fermeture du
  programme, avant toute carte. Pas revu en 28 lancements ; le même code d'arrêt était déjà apparu le
  15/12/2026. Raison de cette fermeture : pas trouvée.
- Constat à part : le journal de Windows montre 338 erreurs de `ntdll.dll` à la fermeture d'UZDoom depuis le
  28/11/2026, premiers builds compris. Le jeu est déjà fini et rend le code 0 : sans effet connu, à part une
  fermeture plus lente. À étudier plus tard.


**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : MAP18, les grilles à arche ; MAP29 et MAP02, les
grillages.

- Test de l'utilisateur : validé (« Test OK », 22/12/2026).

## Mise à jour depuis UZDoom avant la phase 6 (22/12/2026)

- `trunk` avancé en rapide sur `UZDoom/UZDoom:trunk` (`eb6efb273a`), puis **fusionné** (sans rebase) dans
  `doom64`, à la demande de l'utilisateur (« met notre moteur uzdoom 64 à jour »). 39 commits amont :
  - nettoyage des avertissements dans tout le moteur, ZMusic, ZVulkan et ZWidget ;
  - compilation au niveau d'avertissement 4 ; la construction automatique d'UZDoom refuse maintenant tout
    nouvel avertissement hors d'une liste tolérée ;
  - construction possible avec Clang sous Windows ; sous-module `libvpx` pour ce cas seulement (notre
    compilateur garde la bibliothèque fournie, rien à télécharger) ;
  - fichiers tiers déplacés (`hqnx`, `xbr`, `simdutf`), `String.Filter` utilisable sur une constante en
    ZScript.

  D'après la lecture des changements, rien ne modifie le jeu ni le rendu.
- Aucun conflit. `src/CMakeLists.txt` garde nos fichiers Doom 64.
- **Notre code mis aux nouvelles règles**, sans changer son comportement : `override` ajouté aux fonctions
  `Serialize` et `Tick` de nos mécanismes (17 déclarations) ; une comparaison entre nombre signé et non signé
  corrigée (`d64_macros.cpp`). Il reste dans notre code seulement des avertissements de la liste tolérée,
  comme les paramètres inutilisés. Vérifié avec notre compilateur (MSVC) ; Clang et GCC pas essayés.
- Tests :
  - compilation complète : 0 erreur ; démarrage avec le mod de test ;
  - 40 cartes et 61 cartes de DOOM64RR chargées sans erreur ;
  - MAP01, MAP02, MAP05 et MAP12 jouées 900 tics : captures identiques au pixel à celles d'avant ;
  - MAP18 et MAP29 en Vulkan, OpenGL et GLES : captures comme avant (seul le texte de la console change) ;
  - Strife et Strife Veteran Edition identiques au pixel ; DOOM 64 CE aussi, à 284 pixels près sur un
    lancement (écart 2, déjà vu sans la mise à jour) ;
  - Doom, Doom II (+ `-fast`), Heretic, Hexen et Unseen Evil sans erreur nouvelle, avec le bruit habituel
    (animations, visage du joueur, classe au hasard dans Hexen) ;
  - sélecteur sans fenêtre d'assertion ; aucune collision de noms fatale.
- Test de l'utilisateur : validé (« Test OK », 22/12/2026).

## Phase 6 — Interface

### Analyse et découpage (22/12/2026)

**Demande de l'utilisateur** : « tu peut lancer la phase 6 et n'hésite surtout pas a utiliser ghidra ». Lecture
seule, aucun code modifié. Détail et tableau des six sources dans `kex/kex-notes.md`, « Interface ».

**Lu dans Kex** : les 16 états du jeu, l'affichage en jeu, les trois lignes de messages, les deux polices, la carte
automatique, les menus, les transitions, les statistiques, le mot de passe, les textes, le défilé, le démarrage
et le titre. Nouveau script Ghidra `DecompAt.java` (hors du dépôt) pour les fonctions absentes de l'export.

**Erreur corrigée** : la phase 5 disait que Kex n'avait aucune transition de fin de carte. Il en a deux, la
« fonte » rouge et le fondu de la N64.

**Découpage proposé** (une étape à la fois, chacune testée et validée) :

| Étape | Contenu | À tester |
|---|---|---|
| 6.1 | Polices de Doom 64 : grande (SYMBOLS) et petite (SFONT), avec accents et codes | textes des menus et des messages |
| 6.2a | Affichage en jeu : santé, munitions, armure, libellés dans la langue du jeu, clés qui clignotent | en jeu, porte à clé |
| 6.2b | Messages : trois lignes de couleur, durées et fondu de Kex | ramassages, secret, artefact |
| 6.3 | Carte automatique : texturée puis lignes, couleurs, titre, artefacts | touche Tab |
| 6.4a | Transitions : « fonte » rouge puis fondu | sortie de MAP01, mort |
| 6.4b | Statistiques de fin de carte | sortie de MAP01 |
| 6.5 | Textes de l'histoire, fin du jeu et défilé des monstres | MAP08 vers MAP09, MAP28 |
| 6.6a | Menus de Doom 64 : principal, pause, campagne, difficulté, sauvegardes, crâne, fondus | menus |
| 6.6b | « Features » (special 253) et sauvegarde rapide | menu de pause, F6 et F9 |
| 6.6c | Menus de réglages, réglettes | options |
| 6.6d | Touches : « Bindings », touches de départ de Kex, « Autorun » | Bindings |
| 6.7 | Mots de passe : affichage, saisie, mots secrets | reprise d'une partie |
| 6.8a | Démarrage et titre : avertissements, MAP33, image-titre, « Start », pointeur | lancement du jeu |
| 6.8b | Crédits | Options, au titre |

Les options modernes d'UZDoom restent accessibles depuis les menus de Doom 64. Les démos de la boucle de titre
dépendent de l'étape facultative « Démos N64 de Kex » : sans elle, MAP33 et le titre alternent.

La mise à jour d'UZDoom trouvée pendant cette analyse (39 commits) a été faite avant l'étape 6.1.

### Étape 6.1 — Polices de Doom 64 (22/12/2026)

**But** : les menus et les messages utilisaient les polices de secours d'UZDoom (celle des menus n'a que des
capitales et ressemble de loin à celle de Doom 64). Doom 64 a les siennes, dans deux images du WAD.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.1 »). Point propre à Kex : dans la
grande police, `É`, `À`, `Ô`… sont dessinés sans accent, alors que les minuscules gardent le leur.

**Fait** :
- `src/gamedata/textures/d64_fonts.cpp` / `.h` : grande police (SYMBOLS) et petite (SFONT), découpées au démarrage aux
  positions de Kex ; aucune image dans le dépôt.
- `src/gamedata/doomfont.cpp` : `BigFont` et `SmallFont` en viennent en mode Doom 64, sauf si un mod a les siennes ;
  `OriginalBigFont` et `OriginalSmallFont` aussi.
- Lettres absentes de SFONT (polonais, russe, grec…) : prises dans la police de console d'UZDoom.
- `src/gamedata/d64_strings.cpp` : codes `/r` `/l` `/u` `/d` isolés changés en flèches.
- `wadsrc/static/filter/doom64/textcolors.txt` : `Doom64Red`, `Doom64BrightRed`, `Doom64Yellow`.
- Commande `d64_fonts [texte]` : polices utilisées, largeur d'un texte, signes absents.

**Pas dans cette étape** : couleurs et places des menus, crâne (6.6a) ; nombres de l'affichage (6.2a) ; messages
(6.2b).

**Tests** :
- Compilation sans avertissement dans notre code ; `modcheck` OK.
- Mod de test (hors du dépôt) qui dessine toutes les lettres, comparées aux images du WAD : les 132 signes de la
  grande police et les 147 de la petite sont à leur place, aux mêmes couleurs (écart 0 ou 1 en blanc, 2 au plus
  en couleur), en Vulkan, OpenGL et GLES.
- Planche SYMBOLS de DOOM64RR prise à la place de celle du jeu : 132 signes identiques. Ses textes ont aussi leurs
  flèches (« ← options → »). Un mod qui apporte ses polices les garde.
- Menus en français, anglais, allemand, italien, espagnol, polonais et russe. Le russe est incomplet dans la grande
  police : il l'était déjà avec le build d'avant.
- Doom II : menus identiques au pixel, hors noms des captures affichés en haut.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Strife, SVE et Unseen Evil identiques au pixel ; DOOM 64 CE à 2 près ; Doom, Doom II (+ `-fast`), Heretic et
    Hexen : bruit habituel ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Une fenêtre « Erreur fatale » vue par l'utilisateur venait d'un script de test (deux chemins collés en un), pas du
  moteur. Le script vérifie maintenant les fichiers avant de lancer le jeu.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : les lettres des menus et des messages.

- Test de l'utilisateur : validé (« Test OK », 22/12/2026).

### Vidéo des menus de Kex, avant l'étape 6.2a (22/12/2026)

L'utilisateur a filmé tous les menus de Kex (6 min 55, en anglais) pour servir de référence. Vidéo regardée en entier,
places mesurées à l'image, puis comparées aux fiches des menus lues dans l'exécutable : elles concordent. Le son n'a pas
été analysé. La vidéo et ses images restent hors du dépôt.

Erreurs trouvées dans les notes du même jour, corrigées dans `kex/kex-notes.md` (« Menus ») :
- (130, 180) est la place de « Start », pas du menu principal, qui est en (115, 70) ;
- le fond est assombri de moitié sous tous les menus, aussi sur le titre, sauf sous « Start » ;
- seul « Features » utilise la petite police ; les autres réglages ont la grande, réduite par une échelle ;
- il manquait les lignes « More… » des longues listes et les six listes de la pause.

L'affichage en jeu (6.2a) et la transition du titre vers une carte (6.4a) sont conformes aux notes.

Pas repris dans UZDoom-64, sauf avis contraire de l'utilisateur à l'étape 6.6a : Bethesda.net, News, Achievements et le nom
du profil, des services en ligne de Bethesda.

### Étape 6.2a — Affichage en jeu (22/12/2026)

**But** : en jeu, UZDoom-64 montrait encore l'affichage plein écran de Doom II. Doom 64 a le sien : santé, munitions et
armure en rouge transparent, « Santé », « Armure » et les clés.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.2a ») et sur la vidéo de l'utilisateur.

**Fait** :
- `filter/doom64/zscript/ui/statusbar/doom64_sbar.zs` : `Doom64StatusBar`, écran virtuel de 320 × 240, places et couleurs de Kex.
- `filter/doom64/textures.txt` et `language.txt` : libellés et clés découpés au démarrage dans les images du WAD, dans la
  langue du jeu ; aucune image dans le dépôt.
- Clé refusée : `D64_CheckKeys` la signale (`PlayerPawn.D64KeyRefused`), l'affichage la fait clignoter trois fois avec le
  son 24. Crâne ou carte selon les clés de la carte jouée (`Level->Doom64KeySkulls`), sauvegardé.
- `DPSprite::GetYAdjust` : avec la taille d'écran « barre d'état », l'arme reste à sa place du plein écran, car cet affichage ne
  prend pas de place à la vue. UZDoom ne cherche plus la bordure de Doom, absente du WAD.

**Trouvé pendant les essais** : `DrawString` des barres d'état commence ses textes un pixel à droite ; compensé.

**Tests** :
- Compilation sans avertissement dans notre code ; `modcheck` OK.
- Affichage dessiné sur fond noir et comparé aux images du WAD, aux places de Kex : aucun pixel faux (écart 1,5 au plus, dû à
  l'arrondi) pour quatre états en français, et en allemand, italien, espagnol et polonais (libellés anglais, comme Kex).
- Même vue que la vidéo de l'utilisateur, en 1920 × 1080 : santé et munitions au même endroit à 2 pixels près. L'armure « 0 » est
  mesurée moins large dans la vidéo, où la compression efface ses bords.
- Vulkan, OpenGL et GLES : mêmes images, à 1 ou 2 près.
- Clé refusée : MAP01 ligne 131 (carte bleue) et MAP10 ligne 1149 (crâne jaune) ; visible des tics 8 à 15, 24 à 31 et 40 à 47.
  Partie sauvegardée puis chargée pendant le clignotement : il reprend au même tic.
- Changement d'arme, tronçonneuse et poing sans munitions, BFG, mort, écran 21:9, affichage réduit, affichage alternatif, carte
  automatique pleine ou par-dessus la vue.
- DOOM64RR : sa propre image `STATUS` est utilisée.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel, hors de la bande de l'affichage ;
  - Doom II et Strife identiques au pixel ; Unseen Evil et DOOM 64 CE à quelques pixels près ; Doom, Doom II `-fast`, Heretic et
    Hexen : bruit habituel ; SVE : un garde saisi à une autre image de sa marche, un essai sur trois identique au pixel ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Une erreur de script de la première version a ouvert plusieurs fenêtres chez l'utilisateur : le contrôle sans fenêtre l'avait
  vue, mais le script de test continuait. Il refuse maintenant de lancer le jeu sans ce contrôle réussi.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : santé, munitions et armure ; une porte à clé fermée ; les clés
ramassées ; le changement d'arme ; la carte automatique.

- Test de l'utilisateur : validé (« tout fonctionne correctement », 22/12/2026) : porte bleue de MAP01 refusée, trois clignotements
  avec le son ; clé affichée une fois ramassée ; dégâts, armure, changement d'arme, poing sans munitions ; affichage caché sous la
  carte automatique.

### Étape 6.2b — Messages en jeu, et deuxième vidéo de Kex (22/12/2026)

**But** : les messages (« You got the shotgun! ») s'affichaient encore comme dans Doom II, tout en haut à gauche, d'une seule couleur.

**Vidéo de l'utilisateur** (4 min 21, vue en entier) : ramassages, porte bleue refusée, deux secrets, carte automatique, artefacts,
menus, retour au menu principal. Elle confirme les notes sur les messages et en corrige une autre : quitter une partie vers le menu
principal fait aussi la « fonte » rouge. Vérifié dans Kex : c'est le cas chaque fois qu'on quitte une carte (pour l'étape 6.4a). La
vidéo et ses images restent hors du dépôt.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.2b »).

**Fait** :
- `Doom64StatusBar` reçoit les messages du jeu (`ProcessNotify`) et les dessine comme Kex : trois lignes (artefacts en rouge, secrets en
  jaune, le reste en blanc), 120 tics puis un fondu, 150 en tout, texte coupé avant x = 300, rien sous un menu.
- `PRINT_D64SECRET` et `PRINT_D64ARTIFACT` disent de quelle sorte est un message ; `Inventory.D64MessageFlags` pour les artefacts.
- **Objets secrets** (23 dans 9 cartes) : « You found a secret item! » en jaune, sans son. Avant, le message d'UZDoom s'affichait au
  centre de l'écran, avec un son.
- Les messages que seul UZDoom a (mort, triche, sauvegarde, discussion, console) viennent dessous, en blanc, de la même façon.

**Tests** :
- Compilation complète sans nouvel avertissement ; `modcheck` OK.
- Sur fond noir, les trois lignes comparées aux lettres du WAD, aux tics 0, 119, 120, 135 et 149 : aucun pixel faux (écart 2,2 au plus).
- Coupure : 61 textes dans chacune des cinq langues, identiques à un calcul de la règle de Kex (74 coupés, dont 28 en français).
- Durée relevée tic par tic ; un nouveau message repart pour toute la durée ; arrêtée sous un menu ; effacés au changement de carte et
  au chargement d'une partie.
- MAP01, secret et armure : même place que la vidéo de Kex à 1 pixel près, en 1920 × 1080, mêmes couleurs.
- MAP10 fusil double secret, MAP29 et MAP39 artefacts (français et anglais), phrase du joueur mort, carte automatique, `screenblocks` 10
  et 12, affichage alternatif, 21:9, texte centré, messages et secrets coupés dans les réglages.
- Vulkan, OpenGL et GLES : images identiques au pixel.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Strife identique au pixel ; Doom II à 1 près ; DOOM 64 CE et Unseen Evil : les mêmes quelques pixels que d'habitude ; SVE identique au
    pixel à la capture de l'étape 6.1 ; Doom, Doom II `-fast`, Heretic et Hexen : bruit habituel, pas plus grand qu'entre les captures des
    étapes 6.1 et 6.2a ;
  - objet ramassé dans Doom, Doom II, Heretic et Unseen Evil : leurs messages n'ont pas changé ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Un léger lissage des lettres vu en OpenGL et GLES pendant les essais venait des captures en taille forcée, plus grande que la fenêtre.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : un objet ramassé, un secret, une porte à clé, un artefact, la carte
automatique.

- Test de l'utilisateur : validé (« tout fonctionne correctement », 22/12/2026) : objets, armure secrète et porte bleue de MAP01 ; fusil
  double secret de MAP10 sans son ; carte automatique et menu pendant un message ; les trois artefacts, sur MAP29, MAP30 et MAP31, avec six
  captures comparées à Kex : mêmes textes (français chez nous, anglais dans Kex), même place, même rouge. Sur MAP29, les murs sont plus
  clairs dans une des images : la lumière de la pièce clignote (type 202), les deux captures ne sont pas prises au même moment.

### Étape 6.3 — Carte automatique, et troisième vidéo de Kex (23/12/2026)

**But** : la touche de la carte ouvrait encore celle d'UZDoom : fixe, vue de très haut, aux couleurs de Doom, avec le temps et le nombre de monstres.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.3 »). Question restée ouverte à l'étape 6.2b : les lignes entre deux
secteurs, plus claires dans la vidéo que dans les notes. Les notes étaient justes ; Kex double la luminosité de toute la carte, comme celle de la
vue 3D, et une ligne d'un pixel perd la moitié de sa couleur dans une vidéo.

**Vidéo de l'utilisateur** (1 min 25, vue en entier, donnée avant le code) : la carte au départ de MAP01, sa rotation, les trois artefacts, « Map
Everything ». Elle confirme le plan. Vidéo et images hors du dépôt (données de compte lisibles dans la console).

**Fait** :
- Deux vues (sols, puis lignes), tournées avec le joueur, à la hauteur, au zoom et aux couleurs de Kex ; triangle qui clignote ; déplacement avec
  « utiliser » ; titre dans la langue du jeu ; artefacts ; séisme ; ouverte à la mort.
- Sols dessinés avec les sous-secteurs du WAD (`LEAFS`), pas ceux qu'UZDoom reconstruit : c'est ce qui donne les mêmes morceaux que Kex.
- **Lignes découvertes comme Kex** : au premier essai, il manquait des sols sur les côtés. Kex parcourt le monde jusqu'à 65° de chaque côté, et
  compare un angle exact à un angle approché : jusqu'à 69° selon la direction. Repris tel quel.
- 56 lignes de l'IWAD (12 jaunes) qu'UZDoom ne notait jamais « vues ».
- `d64_automap 0` : la carte d'UZDoom, avec toutes ses options et les couleurs de Kex.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- MAP01 au départ, à côté de l'image de Kex : 0 point différent sur 228 723 pour les sols (hors compression) ; mêmes formes, même titre, mêmes
  artefacts ; mêmes triangles avec « Map Everything » en « Watch Me Die! ».
- Sols recalculés depuis le WAD (contours, texture, couleur, filtre) : MAP01 aux hauteurs 200, 850 et 3000, écart 0,6 au plus ; MAP10, MAP20, MAP28 et
  MAP36, seuls les triangles des objets les couvrent. Lignes de ces quatre cartes : 2 610 sur 2 613 entières, à leur place et de
  leur couleur ; les trois autres à 55 % (triangles de trois objets posés dessus) et 90 %.
- Zoom aux deux bornes ; déplacement mesuré 130,1 unités, calculé 130,3, sans que le joueur tourne ; retour au relâchement ; séisme 6 et 3
  pixels ; menu, message, mort (carte ouverte, triangle à 79), changement de carte, sauvegarde ; français, anglais, allemand ; 4:3, 16:9, 21:9 ;
  `am_overlay`, `d64_automap 0`, affichage alternatif, grille, suivi coupé.
- Vulkan, OpenGL et GLES : mêmes sols à 1 près ; les lignes en biais tombent parfois sur le pixel voisin.
- DOOM64RR MAP05 et MAP52 : 100 à 205 images par seconde sur la carte.
- Carte automatique de Doom, Doom II, Heretic, Hexen et Strife (six vues chacune) : pas plus de différences avec l'ancienne version qu'entre deux
  passages de la nouvelle ; Strife identique au pixel.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Doom II, SVE, DOOM 64 CE et Unseen Evil identiques au pixel ; Doom, Doom II `-fast`, Heretic et Hexen : bruit habituel ; Strife : un garde
    saisi à un autre moment de sa marche dans deux passages sur cinq, une image déjà vue à l'étape 5.6 ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Trouvé en relisant : la souris serait restée bloquée si on fermait la carte en tenant « utiliser ». Corrigé et testé.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : les deux vues, la rotation en marchant, le zoom, le déplacement en tenant « utiliser »,
un message pendant que la carte est ouverte, la mort carte ouverte, les artefacts.

- Test de l'utilisateur : validé (« tout semble fonctionner correctement », 23/12/2026) : tout essayé en jeu à côté de Kex, aucun bogue trouvé.

### Étape 6.4a — Transitions, et quatrième vidéo de Kex (23/12/2026)

**But** : en changeant d'écran, UZDoom-64 montrait encore la transition de Doom II, après avoir chargé la carte suivante et lancé sa musique.

**Vidéo de l'utilisateur** (1 min 31, donnée avant l'analyse) : il y voyait deux fondus, un noir au départ des cartes et un rouge quand on les quitte.
C'est exact, et il y en a un troisième, un fondu au noir simple. Le premier est la lumière de la carte qui monte, faite à l'étape 2.5e. Vidéo et images
hors du dépôt (données de compte lisibles dans la console).

**Vérifié d'abord** dans les six sources (tableau et formule dans `kex/kex-notes.md`, « Étape 6.4a »). Ma première lecture de la fonte de Kex était
incomplète : rejouée sur la vidéo, l'image coulait trop lentement. Le code machine a donné la réponse : Kex étire aussi l'image. Avec la formule
complète, l'écart est de 1,1 niveau sur 255 en moyenne sur trois fontes.

**Fait** :
- Fonte rouge puis fondu à la fin d'une carte, à la mort, au retour au titre, avec une nouvelle partie ou un changement de carte depuis une carte.
- Fondu simple du titre vers une partie, au chargement d'une sauvegarde, des statistiques vers un texte ou la carte suivante.
- L'effet passe avant le chargement, sans menu ni console dans l'image, musique arrêtée (sauf `continuemusiconexit`).
- `d64_wipe 0` : les transitions d'UZDoom. Commande `d64_transition melt|fade [tic]` pour les tests.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Chaque pixel comparé à la formule aux tics 0, 1, 20, 40, 79, 80, 90 et 104, sur MAP01, MAP02 et MAP24 : écart moyen de 0,75 niveau au plus en Vulkan
  et OpenGL, 0,4 en GLES ; fondu seul : 0,3. MAP24 au tic 1 seulement : 1 % des points un peu plus sombres, sans doute une lumière qui clignote (cause
  pas cherchée ; les tics suivants sont justes).
- Fenêtre filmée : fonte de 2,66 s et fondu de 0,87 s ; sortie du noir de 73 tics, comme dans Kex ; partie chargée qui reprend sa montée de lumière ;
  sortie de MAP01 avec la carte automatique ouverte ; console ouverte (nette par-dessus la fonte) ; chargement pendant les statistiques ;
  sauvegarde abîmée (aucun effet) ; `d64_wipe 0`.
- Retour au titre à côté de la vidéo de Kex, au même endroit et aux mêmes tics : mêmes images.
- Douze cartes à la suite avec la fonte, en Vulkan et OpenGL : mémoire stable. DOOM64RR MAP24 et MAP52 OK.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Strife, SVE, DOOM 64 CE et Unseen Evil : une image déjà vue avant l'étape ; Doom, Doom II, Heretic et Hexen : bruit habituel (le regard du marine
    dans la barre d'état, au hasard) ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- Trouvé pendant les tests et corrigé : la carte réapparaissait un instant avant le titre ; les statistiques passaient au texte avec la transition d'UZDoom.
- La musique n'a pas été écoutée : son arrêt et sa reprise viennent du code seul.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : finir une carte, mourir puis recommencer, revenir au titre, charger une partie, avec le son.

- Test de l'utilisateur (23/12/2026), avec le son, à côté de Kex : « tout fonctionne correctement », sauf un point. **La console ne s'ouvrait ni ne se
  fermait pendant la fonte.** Il l'a filmé dans Kex (15 s, hors du dépôt) : cinq ouvertures et fermetures pendant la fonte, qui garde son rythme.

**Correction (23/12/2026)** :
- Cause : la transition est une boucle fermée de 3,5 s, qui dessinait la console sans lire les touches. Les transitions d'UZDoom font pareil.
- La boucle lit maintenant les touches à chaque tic : la console s'ouvre, se ferme et se remplit. Les menus restent fermés, comme dans Kex. Une
  commande validée pendant l'effet attend sa fin, sinon elle serait perdue au milieu du changement de carte.
- La vidéo montre aussi que Kex ne met pas la partie en pause quand la console est ouverte ; UZDoom, si. Choix de l'utilisateur : comme Kex, avec le
  réglage `d64_consolepause` pour rendre la pause d'UZDoom.

**Tests de la correction** :
- `d64_transition melt console` (la touche de la console tous les 12 tics) filmée en Vulkan, OpenGL et GLES : la console glisse et se referme, la
  fonte garde son rythme. Les pixels de la fonte sont inchangés. (UZDoom ne ferme pas la console quand sa fenêtre n'est pas active.)
- Fin de MAP01 : Échap ferme la console en pleine fonte ; `map MAP05` tapé pendant l'effet s'exécute après ; console laissée ouverte jusqu'à MAP02, la
  lumière monte derrière.
- 60 tics avec la console ouverte : 60 tics de jeu avec DOOM 64, 0 avec `d64_consolepause 1`, 0 dans Doom II.
- Pas testé : l'ouverture avec une vraie touche pendant l'effet (une autre fenêtre était au premier plan).
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 identiques au pixel ; les autres jeux : bruit
  habituel, avec des images déjà vues ; sélecteur et noms des mods OK.

**À tester en jeu par l'utilisateur** : ouvrir et fermer la console pendant la fonte, et en pleine partie (le jeu continue derrière).

- Test de l'utilisateur : validé (« Test OK », 23/12/2026).

## Étape 6.4b — Écran des statistiques (23/12/2026)

**But** : à la fin d'une carte, UZDoom-64 montrait encore l'écran de Doom II, sur fond noir et sans musique, puis un second écran.

**Vidéo de l'utilisateur** (1 min 11, donnée avant l'analyse, à ma demande) : MAP01 finie avec des monstres tués et un secret, compteurs laissés jusqu'au
bout. Elle montre chaque ligne, les durées et un vrai mot de passe. Vidéo et images hors du dépôt (données de compte lisibles dans la console).

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.4b »). Le code de Kex et la vidéo concordent au tic près. Le mot de
passe de la vidéo, décodé avec la règle trouvée dans le code, passe ses deux contrôles et décrit la partie filmée. Les totaux de monstres, d'objets
et de secrets d'UZDoom-64 étaient déjà ceux de Kex (40 cartes, 4 difficultés).

**Fait** :
- Écran de Kex : un seul écran, le démon en fond, compteurs, temps, carte suivante et mot de passe, dans la langue du jeu, avec sa musique et ses sons.
- « Tirer » et « utiliser » seulement ; Échap n'ouvre pas le menu ; la console marche.
- Mots de passe de la N64 et de Kex, dans les deux sens (`d64_password.cpp`). Les taper dans un menu viendra à l'étape 6.7.
- Pas de statistiques vers MAP32 : le texte vient tout de suite, comme dans Kex.
- `d64_statscreen 0` : l'écran d'UZDoom.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- 25 écrans comparés tic par tic à la règle de Kex, écrite à part : 0 à 434 %, sans appui, appuis à chaque étape, deux touches au même tic, Lost Levels.
  Lignes, valeurs et sons identiques. Avec les nombres de la vidéo : lignes aux tics 8, 71, 138 et 199, comme dans Kex.
- Mot de passe : le même inventaire que dans la vidéo donne `CG5K ZBPS TTPT N1K8`. 3 000 parties tirées au hasard, écrites puis relues : aucune différence
  avec un second calcul. 300 mots avec un signe faux : 298 refusés ; les deux autres sont justes aussi pour le second calcul (limite du format).
- Image comparée à celle de la vidéo, en Vulkan, OpenGL et GLES : chaque texte au même endroit, écart moyen de 0,8 niveau sur 255.
- Français, anglais, allemand, italien, espagnol ; polonais (textes en anglais, Kex n'a pas cette langue) ; fenêtre presque carrée, 4:3, 16:9, très large.
- Fin du jeu (rien d'annoncé), MAP08 vers MAP09 (texte après l'écran), MAP31 vers MAP32 (texte sans statistiques), plus de 60 minutes, `wi_autoadvance`.
- Fenêtre filmée avec de vraies touches : fonte, statistiques, Échap et A sans effet, console ouverte puis fermée par Échap, « utiliser » deux fois, fondu,
  MAP02.
- DOOM64RR : son image de démon ; pas de mot de passe vers MAP42.
- Trouvé pendant les tests et corrigé : le son du compteur était joué à pleine force, car un nom de renvoi (`$alias`) ne prend pas le volume du son
  d'origine.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Doom II, Strife, DOOM 64 CE et Unseen Evil : images identiques à une série d'avant l'étape ; Doom, Heretic, Hexen et SVE : bruit habituel
    (visage du marine, flammes, garde) ;
  - écrans de fin de carte de Doom II, DOOM 64 CE et Unseen Evil : les leurs, sans erreur ; Hexen et Strife n'en montrent pas entre deux cartes du même lieu ;
  - sélecteur OK ; `check_mod_names.py` : aucune collision fatale.
- La musique et les sons n'ont pas été écoutés : la musique en cours est bien `MUSDONE`, et chaque son est lancé au bon tic.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : finir une carte et laisser les compteurs, appuyer pendant le compte, avec le son.

- Test de l'utilisateur : validé (« Test OK », 23/12/2026).

## Étape 6.5a — Textes de l'histoire et fin du jeu (23/12/2026)

**But** : entre certaines cartes, UZDoom-64 écrivait encore le texte lettre par lettre, en petit, en haut à gauche, comme Doom II. À la fin du jeu, la
sortie écrivait seulement « no map number » dans la console.

**Vidéo de l'utilisateur** (7 min 20, donnée avant l'analyse) : texte de MAP08 vers MAP09 sans appuyer puis en appuyant, fin de MAP28 deux fois, un tour
complet du défilé avec des rotations et un tir sur chaque personnage. Hors du dépôt (données de compte lisibles dans la console).

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.5a »). Le code de Kex et la vidéo concordent : 43,0 tics par ligne,
15,0 après un appui, silence pendant les textes sans musique. Étape découpée en 6.5a (textes et fin) et 6.5b (défilé).

**Erreur trouvée dans mes notes** (étape 4.8) : MAP30 ne sort pas vers la carte 70. Cette ligne est un modèle, qu'une macro copie sur l'interrupteur de tag
13. Le jeu a donc trois fins : MAP28 et MAP39 avec un texte, MAP40 sans.

**Fait** :
- Écran de texte de Kex : image du cluster sur toute la hauteur, lignes centrées en fondu, dans la langue du jeu.
- « Tirer » et « utiliser » accélèrent, puis continuent ; Échap n'ouvre pas le menu.
- Une sortie vers une carte absente termine le jeu : statistiques, texte de sortie qui monte, puis l'écran-titre. Le défilé viendra à l'étape 6.5b.
- `d64_storyscreen 0` : l'écran de texte d'UZDoom. `d64_checkmaps` suit les copies de special.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Sept écrans comparés tic par tic à la règle de Kex, écrite à part (sans appui, appuis à tous les moments, deux au même tic, avec et sans montée) :
  identiques.
- Images de MAP08 et de MAP28 comparées à la vidéo, en Vulkan, OpenGL et GLES : chaque ligne au même endroit, écart moyen de 2,4 niveaux sur 255 au plus.
- Les sept textes en anglais, français, allemand, italien et espagnol.
- Fin de MAP28 filmée avec de vraies touches, depuis la vraie sortie : fonte, statistiques, fondu, texte accéléré, montée, fondu, titre. Échap sans effet.
- MAP40 : statistiques puis titre, sans texte. MAP39, depuis sa vraie sortie : son texte. MAP30 : la macro 16, puis l'interrupteur, mènent à MAP13.
- Écrans 4:3, 16:9 et 21:9. `d64_storyscreen 0` : le texte d'UZDoom.
- Musique en cours : aucune pendant le texte de MAP08, `MUSFINAL` pendant celui de MAP28.
- DOOM64RR : six de ses textes, avec ses images (dont une ligne vide seule, et un texte de sortie sans montée).
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Doom II, Strife, SVE, DOOM 64 CE et Unseen Evil : images identiques à une série précédente ; Doom, Doom II rapide, Heretic et Hexen : bruit habituel ;
  - écran de texte et statistiques de Doom II, statistiques de DOOM 64 CE et d'Unseen Evil : les leurs, sans erreur ;
  - sélecteur de jeux sans erreur ; `check_mod_names.py` : aucune collision fatale.
- Les sons et la musique n'ont pas été écoutés.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : MAP08 vers MAP09, une carte secrète, et la fin de MAP28.

**Test de l'utilisateur** : validé (« Test OK », 23/12/2026).

## Étape 6.5b — Défilé des monstres (24/12/2026)

**But** : après le texte de fin de MAP28 et de MAP39, Kex montre ses monstres l'un après l'autre, puis « Our Hero ». UZDoom-64 revenait au titre.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.5b ») et sur la septième vidéo de l'utilisateur. La règle de Kex,
rejouée depuis ses tables, redonne les images de la vidéo à un tic près pour les 15 personnages.

**Erreur trouvée chez nous** : le joueur gardait les images de mort de Doom, qui en a une de plus. Son cadavre s'arrêtait sur la première image des
morceaux (`PLAY N` au lieu de `PLAY M`), et les morceaux finissaient sur une image qui n'existe pas. Visible à la troisième personne et dans le défilé.

**Fait** :
- `Doom64CastScreen` : 14 monstres et le joueur, en boucle ; cri, marche, attaques, rotation, mort au fusil ; nom dans la langue du jeu. Le menu l'arrête.
- Les images sont celles de nos classes : un mod qui remplace un monstre le voit dans le défilé.
- `Screen.D64DrawSprite` : sprite avec le filtre 3 points de Kex, sur un écran de 320 × 240.
- `d64_cast` : le défilé sans finir le jeu. La touche « fin de partie » ramène au titre, en attendant le menu de l'étape 6.6a.
- Mort du joueur : `HIJKL` puis `M`, morceaux `NOPQRSTU` puis `V`, comme Kex.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Deux défilés complets comparés tic par tic à la règle de Kex, écrite à part (14 796 tics, 367 sons, rotations et morts au hasard) : personnage, image,
  retournement, lumière, transparence, durée et sons, aucune différence.
- Les 15 personnages comparés à la vidéo, en Vulkan, OpenGL et GLES : même place, écart moyen d'environ 2 niveaux sur 255 autour du sprite.
- MAP28 et MAP39 : texte, montée, puis le défilé d'un coup. Menu ouvert : rien ne bouge ; fermé : il reprend. « Fin de partie » : titre.
- `d64_cast` depuis le titre et depuis une carte (carte automatique ouverte), puis une autre carte.
- Noms en anglais, français, allemand, italien et espagnol.
- Un mod qui remplace l'Imp : le sien, à sa taille.
- DOOM64RR : cluster 6 (texte qui monte), le défilé ; cluster 16 (texte de sortie qui ne monte pas), la carte suivante, comme Kex.
- Mort du joueur suivie image par image : 10 tics par image, 5 pour les morceaux.
- Écrans 4:3, 16:9 et 21:9 ; `d64_storyscreen 0` : texte d'UZDoom, sans défilé.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Doom II, Doom II rapide, Strife, SVE et DOOM 64 CE : images identiques à une série précédente ; Unseen Evil : 32 pixels d'écart ; Doom, Heretic et
    Hexen : bruit habituel ;
  - sélecteur de jeux sans erreur ; `check_mod_names.py` : aucune collision fatale.
- Pas essayé avec de vraies touches (voir le bogue ci-dessous). Les sons n'ont pas été écoutés.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : le défilé (fin de MAP28 ou `d64_cast`), rotation, tir, Échap.

**Bogue trouvé par l'utilisateur** (24/12/2026) : les flèches gauche et droite ne tournaient pas le monstre, alors qu'elles le font dans Kex et Doom64EX.
- Cause : le défilé tourne avec les touches liées à « tourner ». Kex y lie les flèches au départ (`default.cfg`), UZDoom ne les lie à rien. Mes tests
  faisaient tourner le monstre de l'intérieur, sans touche : ils ne pouvaient pas le voir.
- Correction : les flèches et la croix de la manette tournent toujours le personnage du défilé.
- Au choix de l'utilisateur, les flèches tournent aussi le joueur en jeu dans les touches de départ de Doom 64 (`filter/doom64/engine/defbinds.txt`).
  Les touches déjà enregistrées ne changent pas : `bind leftarrow +left` et `bind rightarrow +right`, une fois, dans la console.
- Tests, avec de **vraies touches** : 9 appuis sur les flèches dans le défilé, chacun un huitième de tour dans le bon sens ; « utiliser » tue ; en jeu,
  le joueur tourne, carte automatique ouverte aussi. Touches de départ : flèches liées pour Doom 64 seulement (Doom II, Heretic, Hexen, Strife
  inchangés), réglage « gaucher » inchangé. Les deux défilés complets : toujours aucune différence. Non-régression refaite : comme avant.
- Pas essayé avec de vraies touches : flèches liées au pas de côté (réglage « gaucher »), croix et stick de la manette.

**Test de l'utilisateur** : validé (« tout fonctionne correctement », 24/12/2026) ; les flèches tournent le monstre à gauche et à droite.

## Étape 6.6a — Menus de Kex (24/12/2026)

**But** : UZDoom-64 montrait encore le menu de Doom II, le même au titre et en pause, sans « Main Menu » ni « Restart Level ».

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.6a ») et sur trois vidéos de l'utilisateur. Les lignes, les places et les
actions de chaque menu viennent des fiches de l'exécutable.

**Choix de l'utilisateur** :
- pas de Bethesda.net, News, Achievements ni profil : ce sont des services de Bethesda ;
- « The Lost Levels » débloqués en finissant le jeu, comme Kex, avec un réglage pour les avoir tout de suite ;
- charger et sauvegarder : l'écran d'UZDoom.

**Erreur trouvée dans mes notes** (étape 6.5b) : la pause coupe aussi la musique, même pendant le défilé. Le son tombe à zéro dans les vidéos.

**Fait** :
- Menus principal, campagne, difficulté, pause, et trois questions Oui / Non (quitter, retour au titre, recommencer), avec les textes de `Doom64.kpf`.
- Crâne animé, fondus, fond assombri de moitié, « More… » pour les longues listes, échelle quand un texte est trop long, souris et lettres.
- La pause change selon le cas : pas de sauvegarde si le joueur est mort, ni « Restart Level » pendant le défilé.
- « Restart Level » : la carte repart du début, avec les armes de départ.
- Sons des menus de Kex, aussi dans les options d'UZDoom ; la pause coupe la musique (`pausemusicinmenus`).
- **Logo du titre** : celui de Kex (`gfx/Doom64_HiRes.png`), à sa place et à sa lumière. Prévu à la 6.8, avancé : l'image `TITLE` remplissait l'écran et rendait
  les menus peu lisibles.
- Réglages `d64_menus` (0 : menus d'UZDoom) et `d64_unlocklostlevels`.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Six menus comparés aux images de la vidéo, en Vulkan, OpenGL et GLES : textes au même endroit (moins d'un pixel), écart moyen de 3 à 5 niveaux sur 255.
- Fondu relevé tic par tic : 13 tics pour disparaître, 13 pour revenir. Liste de 11 lignes : elle avance et recule comme Kex.
- Parcours complets : nouvelle partie bloquée et débloquée, Lost Levels, difficulté, recommencer (inventaire de départ), retour au titre, quitter ; joueur mort ;
  défilé.
- Son enregistré dans un fichier : la pause coupe tout, musique comprise, sauf les sons du menu ; tout revient ensuite. Pareil pendant le défilé.
- Vrais messages de clavier et de souris envoyés à la fenêtre de test : flèches, Entrée, Échap, lettres, survol, clic.
- Cinq langues ; en français, la pause est un peu réduite, car « Sauvegarder la partie » est trop long (règle de Kex).
- Un mod avec trois classes et quatre épisodes ; un mod avec son propre `MainMenu`, gardé ; une ligne ajoutée à la pause par un mod.
- Écrans 4:3 et 16:9 ; `d64_menus 0` : menus d'UZDoom. Logo du titre comparé à la vidéo dans les trois rendus : 1 niveau d'écart sur 255.
- Non-régression :
  - 40 cartes et 61 cartes de DOOM64RR sans erreur ;
  - 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ;
  - Strife, SVE, DOOM 64 CE et Unseen Evil : images identiques à une série précédente ; Doom, Doom II, Heretic et Hexen : bruit habituel ;
  - menus de Doom, Doom II, Heretic, Hexen et Strife : les leurs ; Doom II garde sa musique dans les menus ;
  - sélecteur de jeux sans erreur ; `check_mod_names.py` : aucune collision fatale.
- Pas essayé : la touche Échap pressée pour de vrai en jeu (le menu a été ouvert par la console), la manette. Les sons n'ont pas été écoutés.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : les menus au titre et en pause, au clavier et à la souris, « Restart Level », « Main Menu ».

**Test de l'utilisateur** : validé (« tout semble fonctionne jusqu'a présent », 24/12/2026).

## Étape 6.6b — Menu « Features » et sauvegarde rapide (24/12/2026)

**But** : la pause de Kex a un menu de triche, « Features ». Il manquait. F6 et F9 posaient les questions d'UZDoom.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.6b ») et sur une vidéo de l'utilisateur (4 min 36) : les six lignes, avec leur
effet en jeu. L'ancienne étape 6.6b est coupée en deux : les menus de réglages deviennent la 6.6c.

**Question de l'utilisateur** : le mot de passe secret qui ouvre le menu caché « Development » de Kex. Lu dans l'exécutable : `K41S 3R?W 4S?H 3R3?` ou `???0 3?15 ?198 3???`.
Pas essayé dans Kex. À décider à l'étape 6.7.

**Fait** :
- « Features » dans la pause, une fois débloqué (special 253 de MAP32, ou `d64_unlockfeatures 1`) : carte au choix, invulnérabilité, santé, clés, armes, carte complète.
- `forcegodmode` (MAP33) et `clearcheats` (MAP32) de MAPINFO, lus depuis la 1.5b, ont maintenant leur effet.
- F6 sauve et F9 charge sans question, dans une place à part ; « Quick saved... » sur la ligne blanche. `d64_quicksave 0` : questions d'UZDoom.

**Erreurs trouvées en comparant** :
- 6.6a : dans la pause, les couleurs vives restaient trop claires (bleu 180 au lieu de 126). L'image est maintenant limitée au blanc avant d'être assombrie, comme dans Kex.
- Un joueur invulnérable n'était pas poussé par les coups.
- Les clés et les armes reçues faisaient l'éclair jaune d'un ramassage.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Menu comparé à la vidéo en Vulkan, OpenGL et GLES : même place (aucun décalage), écart moyen de 7,5 niveaux sur 255, surtout le fond et le curseur de la vidéo. Cinq langues ; 4:3, 16:9, 21:9.
- Chaque ligne relevée avant et après : 39 cartes proposées, MAP33 sautée, « Fun » et « Lost » comme Kex ; clés bleue, jaune, rouge dans MAP01 ; 200, 50, 300, 50 ; Unmaker demandé ;
  coup de 40 : santé 100 et poussée de 10 ; coup de 2 000 000 : toujours en vie ; changement de carte : armes de départ, triches effacées.
- MAP31 vers MAP32 : invulnérabilité retirée, carte complète gardée, invulnérabilité remise par le menu. MAP33 : donnée, puis retirée en sortant. Special 253 : la ligne apparaît.
- Triches gardées par une sauvegarde. Joueur mort : santé et armes sans effet. Pendant le défilé : la ligne y est, et « Warp » mène à la carte choisie.
- F6 et F9 : santé retrouvée, aussi après avoir relancé le jeu ; F9 sans sauvegarde rapide : rien ; `d64_quicksave 0` : écran d'UZDoom.
- Vrais messages de clavier et de souris dans le menu : flèches, Entrée, Échap, lettres, survol, clic.
- Couleurs derrière la pause égales à celles de Kex à 4 niveaux près, dans les trois rendus ; éclair gris de l'invulnérabilité regardé à l'œil.
- Mods : DOOM64RR (59 cartes proposées), mod avec son propre `MainMenu`, mod qui ajoute une ligne à la pause ; `d64_menus 0` ; carte d'UZDoom (`d64_automap 0`).
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; 900 tics : MAP01 et MAP12 identiques au pixel, MAP02 et MAP05 à 1 et 3 pixels près, d'un niveau (limite au blanc) ; Strife, SVE, CE et Unseen
  Evil : identiques à une série précédente ; Doom, Doom II, Heretic, Hexen : bruit habituel ; F6 de Doom II et Heretic inchangé ; sélecteur et noms des mods OK.
- Pas essayé : les touches F6 et F9 pressées pour de vrai (lancées par la console), la manette, finir MAP32 en jouant. Les sons n'ont pas été écoutés.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : les six lignes de « Features », F6 et F9.

**Test de l'utilisateur** (24/12/2026) : « Features » fonctionne. Un bogue trouvé dans la pause : la molette de la souris ne fait pas défiler le menu, alors qu'elle le fait dans Kex.
- **Cause** : oubli de la 6.6a. `Doom64ListMenu` ne lisait que le mouvement de la souris, le clic et les lettres.
- **Correction** : `Scroll` (`doom64_menus.zs`), règle de Kex (`140148400`). UZDoom ne donne pas la place du pointeur avec la molette : elle est retenue au dernier mouvement ou clic.
- **Tests**, avec de vrais messages de molette envoyés à la fenêtre de test : pause de 7 lignes en français (« Quitter la partie » et « ▲ Plus… » apparaissent, un cran de trop ne fait rien, le
  crâne reste visible, la ligne sous le pointeur est choisie, un clic ouvre la bonne ligne), liste de 11 lignes, clavier et molette mélangés, menus courts inchangés. MAP01 : identique au pixel ;
  Doom II et Heretic : bruit habituel.
- Pas essayé par moi : une vraie molette.

**Nouveau test de l'utilisateur** : validé (« la molette de ma souris fonctionne […] tout fonctionne correctement », 24/12/2026).

## Étape 6.6c — Les réglages de Kex (24/12/2026)

**But** : « Options » ouvrait encore les écrans d'UZDoom.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.6c ») et sur une vidéo de l'utilisateur (6 min 18) : les réglages de Display et Sound avec leur effet en jeu, une
touche changée, « Reset Binds ». L'ancienne étape 6.6c est coupée en deux : « Bindings » et les touches de départ deviennent la 6.6d.

**Choix de l'utilisateur** : touches de départ de Kex (à la 6.6d) ; une ligne « Toutes les options » en plus ; « Controller » et « Video » ouvrent les écrans d'UZDoom.

**Fait** :
- Options, Input, Sound, Display, Language, Mouse et « Reset to Defaults », avec les places, les réglettes et les sons de Kex, au clavier, à la manette et à la souris. F4 les ouvre.
- Sang vert, accélération et lissage de la souris de Kex, éteints au départ.
- Champ de vision de 74 à 140 comme Kex, visible tout de suite derrière le menu.
- Image réduite entourée de briques du jeu, au lieu du damier bleu des images absentes.

**Erreurs trouvées en comparant** :
- L'écart de 1 à 9 % de mes calculs sur la taille des menus : Kex compte 6 pixels de plus par texte. Les menus de la 6.6a oubliaient ces 6 pixels (visible seulement avec un texte juste sous la limite).
- Les images des menus (crâne, flèche, réglette) étaient une demi-unité trop bas : Kex les lit 0,775 pixel plus loin que leur bord (`1401962e0`).
- Lignes de la carte automatique trop sombres quand la luminosité globale dépasse 1 : × 3 au lieu de × 4 à fond.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Menus comparés à la vidéo, en 1920 × 1080 : textes, valeurs, réglettes et titres à 1 pixel près. Échelles et colonnes calculées et relevées égales dans les cinq langues (1,242 et 187 pour Display en
  anglais). Vulkan, OpenGL, GLES ; 4:3, 16:9, 21:9.
- Vrais messages de clavier et de souris envoyés à la fenêtre de test :
  - gauche et droite tenues : 31 pas en une seconde, arrêt aux bornes ; Entrée sur une réglette : rien ; valeurs en boucle ; lettres ; molette ;
  - réglette à la souris : appui, glissement, bout, arrêt dès que le pointeur sort, clic sur le texte ; clic sur une valeur ;
  - « Reset to Defaults » : « Cancel » ne change rien, « Continue » remet les valeurs du menu ;
  - langue changée menu ouvert (français, allemand, anglais) ; tous les sous-menus, aller et retour.
- Valeurs écrites dans la configuration à la sortie du jeu.
- Champ de vision à 140 : même image que Kex à 5 pixels près au bord de l'écran, derrière le menu et en jeu, aussi quand il est réglé à l'écran-titre.
- Sang vert : seules les gouttes changent, même déjà en l'air. Carte automatique à 0, 1, 1,5 et 2 : (138, 92, 48) devient × 1, × 2, × 3, × 4.
- Souris : le fichier du moteur, compilé à part, donne les angles de la règle de Kex dans 100 cas (cinq accélérations, quatre lissages, 35 à 1 000 images par seconde).
- `d64_menus 0` : options d'UZDoom. Mods : menu principal à lui, ligne ajoutée à la pause, barre d'état à lui (image réduite comprise).
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ; Strife, SVE, CE et Unseen Evil : identiques à une série précédente ;
  Doom, Doom II, Heretic, Hexen : bruit habituel ; sélecteur et noms des mods OK.
- Pas essayé : une vraie souris en jeu avec l'accélération et le lissage, une manette, les volumes à l'oreille.

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : les réglages de Display, Sound, Mouse et Language, au clavier et à la souris ; « Reset to Defaults » ; « Toutes les options ».

**Test de l'utilisateur : validé** (24/12/2026, « tout semble fonctionner correctement »), avec une vidéo d'UZDoom-64 (8 min 28, MAP01, hors du dépôt) regardée en entier :
- Luminosités, mesurées sur la même vue et comparées au réglage de départ : globale à 0 et à fond × 0,46 et × 2 (règle de Kex : 0,5 et 2) ; ambiante à 0 et à fond × 0,65 et × 1,35 (0,67 et 1,33). Les
  petits écarts viennent des arrondis dans les couleurs sombres.
- « Status Bar », « Messages », « Filtering » et les trois valeurs d'« Antialiasing » : changés puis remis. Champ de vision d'un bout à l'autre : effet immédiat derrière le menu, puis en jeu.
- Sang vert puis rouge, menu ouvert : les gouttes en l'air changent aussitôt.
- « Sound » : les deux volumes à 0 donnent un silence complet (relevé sur le son de la vidéo), puis le son revient.
- « Mouse » : une vraie souris en jeu, avec la sensibilité, l'accélération et les lissages 2x, 3x et 4x.
- « Reset to Defaults » dans Display et Mouse ; « Toutes les options », aller et retour.
- Pas montrés : « Language », les écrans « Controller » et « Video », « Max FPS » changé, une manette.

## Étape 6.6d — Les touches de Kex (24/12/2026)

**But** : « Bindings » ouvrait encore l'écran d'UZDoom, et les touches de départ étaient les siennes.

**Vérifié d'abord** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.6d ») et sur la vidéo de l'utilisateur de la 6.6c. Les trois points qui restaient à éclaircir :
- « Weapon 0 » est la tronçonneuse et « Weapon 4 » le super fusil, choisis directement ; Kex ne leur donne pas de touche au départ ;
- croix de la manette : gauche et droite tournent, haut et bas zooment la carte.

**Trouvé en vérifiant** :
- Arme suivante et précédente : Kex ne boucle pas et ignore les munitions ; UZDoom faisait le contraire.
- L'utilisateur a un clavier français : Kex montre la vraie lettre (Z, Q), UZDoom celle d'un clavier américain (W, A).

**Fait** :
- Menu « Bindings » : les 29 commandes, plusieurs touches l'une après l'autre, « Enter Input For », « Reset Binds » et sa confirmation. Retour arrière retire toutes les touches d'une commande (en plus).
- Noms des touches de `Doom64.kpf`, dans la langue du jeu, avec les lettres du clavier branché.
- Touches de départ de Kex, au choix de l'utilisateur : pour une nouvelle configuration ou après « Reset Binds » seulement. Les touches d'UZDoom que Kex n'utilise pas restent.
- « Autorun: On » ou « Off » sur la ligne blanche.
- Choix des armes de Kex (`Doom64Player`).

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Menu, « Enter Input For » et « Reset Bindings » comparés à la vidéo en 1920 × 1080 : même place au pixel près, mêmes couleurs, écran au quart. Vulkan, OpenGL, GLES ; 4:3, 16:9, 21:9 ; échelles et
  colonnes calculées et relevées égales dans les cinq langues.
- Capture : touche ajoutée, puis retirée, touche d'une autre commande, molette, clic, bouton de manette, Échap et Start qui annulent, touche trop rapide ignorée, repos de 10 tics.
- **Vraies touches**, avec les touches de départ : flèches et Entrée dans le menu, K ajoutée puis retirée, Échap, flèche droite et Entrée données à une commande.
- Vrais messages de souris : survol jusqu'à la touche, molette, clic sur une touche ; lettres.
- « Reset Binds » : touches changées exprès (jeu et carte), toutes remises. Une configuration existante garde ses touches ; Doom II et Heretic aussi.
- Armes : 240 cas tirés au hasard (armes possédées, arme en main, arme demandée, sans munitions), égaux à la règle de Kex écrite à part.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ; SVE et Unseen Evil identiques, CE identique à une série précédente ; Strife
  différent une fois, puis identique trois fois sur trois ; Doom, Doom II, Heretic, Hexen : bruit habituel ; sélecteur et noms des mods OK.
- Pas essayé : un vrai bouton de souris ou une vraie molette pendant « Enter Input For », une manette, la touche Verr. Maj pressée pour de vrai (la commande qu'elle lance a été essayée).

**À tester en jeu par l'utilisateur** (et à comparer avec Kex) : « Bindings » au clavier et à la souris, une touche changée puis retirée, « Reset Binds », Verr. Maj, la molette pour changer d'arme.

**Test de l'utilisateur : validé** (24/12/2026, « tout semble fonctionne correctement »), avec une vidéo d'UZDoom-64 (4 min 11, MAP01, hors du dépôt) regardée en entier :
- « Bindings » sur sa configuration existante : ses anciennes touches sont bien là, avec les lettres de son clavier français.
- Une touche ajoutée à « Forward », puis utilisée en jeu ; les deux touches s'affichent l'une après l'autre.
- « Reset Binds » : la touche ajoutée disparaît et celles de Kex arrivent (Espace pour courir, F5 pour la capture, croix de la manette, molette).
- Vraie touche Verr. Maj : « Autorun: On » et « Autorun: Off ».
- Vraie molette : toutes les armes jusqu'à l'Unmaker, sans boucler ; vers le bas, la tronçonneuse et le poing alternent, comme le veut la règle de Kex.
- Carte ouverte : zoom avec R et avec la touche A de son clavier, dans les deux vues.
- Pas montrés : une touche retirée en la pressant une seconde fois, un bouton de souris ou la molette pendant « Enter Input For », une manette.

## Étape 6.7a — Le menu « Password » (24/12/2026)

**But** : l'écran de fin de carte donne un mot de passe depuis la 6.4b, mais on ne pouvait le taper nulle part.

**Vidéo de l'utilisateur** (Kex, 1 min 42, hors du dépôt) : dans Options, puis « Password », il tape à la souris `NJTJ WKXX 866P KQ7B`, donné par quelqu'un qui joue sur Nintendo 64. La partie commence à MAP11.
Relu par un calcul écrit à part, le mot donne exactement ce que montre la vidéo : le format est le même sur la N64, dans Doom64EX, dans Kex et chez nous.

**Vérifié** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.7a »). Choix de l'utilisateur : le menu caché « Development » de Kex viendra dans une étape à part (6.7b), avec les lignes qui ont un
sens dans UZDoom.

**Fait** :
- Ligne « Password » dans « Options », et le menu : grille, cadre, clignotement, 16 places, « Invalid Password ».
- Clavier, souris et manette ; Retour arrière, Suppr ou X effacent. En plus : les chiffres sans Maj sur un clavier français.
- Le mot juste commence la partie par un fondu, aussi au milieu d'une autre : armes, munitions, santé, armure, sac et artefacts, avec le pistolet en main.
- Le mot de la carte finie reste dans le menu jusqu'à une nouvelle partie.
- Trois mots secrets, et les Lost Levels ou « Features » débloqués par un mot qui y mène. D'ici la 6.7b, les mots qui débloquent tout ramènent à « Options ».

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Menu comparé à la vidéo en 1920 × 1080 : titre, grille, cadre et places au même pixel. Clignotement de 4 tics sur 8. Vulkan, OpenGL, GLES ; 4:3, 16:9, 21:9 ; cinq langues.
- Le mot de l'utilisateur : MAP11, « I Own Doom! », 100 de santé, 350 balles, 75 cartouches, 75 cellules, 100 roquettes, armure 150, un artefact, toutes les armes sauf l'Unmaker ; image et carte comme dans la vidéo.
- 135 mots tirés au hasard par un calcul écrit à part : 135 parties avec exactement les bons objets ; totaux de monstres et d'objets inchangés.
- Fondu filmé : 26 tics, depuis le titre et au milieu d'une partie.
- Vrais messages de clavier et de souris : flèches aux bords, Entrée, lettres, chiffres de la rangée du haut et du pavé, touche tenue, Retour arrière, Suppr, Échap ; survol, clic sur un signe et à côté.
- Mot faux, mot vers une carte absente, trois mots secrets, MAP01, MAP33, MAP34, MAP39 ; joueur mort, défilé.
- Fin de MAP01 : le mot est dans le menu à MAP02 ; « Warp To Level » et une nouvelle partie l'effacent. Mort après un mot de passe : armes de départ. Sauvegarde puis chargement : même inventaire.
- `d64_menus 0`, un mod qui a son propre menu principal, DOOM64RR (son MAP11, et le mot de sa carte finie) ; Doom II : mort et nouvelle partie comme avant.
- **Vraies touches** sur le clavier français : lettres, 8 et 6 de la rangée du haut sans Maj, 3 et « ? » avec Maj, Retour arrière.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; 900 tics : MAP01, MAP02, MAP05 et MAP12 identiques au pixel ; Unseen Evil et CE identiques ; Strife
  identique à trois séries plus anciennes ; SVE identique une fois sur trois (une animation qui ne tombe pas toujours au même tic) ; Doom, Doom II, Heretic, Hexen : bruit habituel ; sélecteur et noms
  des mods OK.
- Pas essayé : une vraie manette.

**Constat à part** : pendant les tests, UZDoom s'est arrêté deux fois juste après le lancement, quand plusieurs démarraient ensemble (`0xc0000409`, avant l'ouverture du journal). Windows montre le même arrêt le 15 et le
22 décembre, avant cette étape ; 24 lancements de suite n'ont rien donné. Cause pas trouvée : à revoir avec les erreurs de `ntdll.dll` à la fermeture.

**À tester en jeu par l'utilisateur** : le mot `NJTJ WKXX 866P KQ7B`, à la souris puis au clavier ; un mot faux ; le mot d'une carte finie, retapé ; un mot secret.

**Test de l'utilisateur** (24/12/2026), avec deux vidéos d'UZDoom-64 (6 min 08 et 18 s, hors du dépôt) regardées en entier. Le menu « Password » est bon partout :
- le mot de la N64 à la souris (MAP11, tous les nombres), puis au clavier, au milieu d'une autre partie, avec le fondu ;
- l'écran de fin de MAP11 donne `M04M WKXJ F6WN 9X7B` (relu à part : MAP12, 400 balles, armure 150). Il est dans le menu à MAP12 ; dernier signe changé : « Invalid Password », puis remis : la carte repart ;
- signes effacés un par un ; mot secret tapé, retour à « Options » ; mots faux avec les chiffres du clavier ;
- « Restart Level » : armes de départ.

### Bogue de l'utilisateur : la console dans les menus
Dans Kex, la console s'ouvre aussi dans les menus. Chez nous, la touche n'y faisait rien.

**Cause** : UZDoom ne donne les touches à sa console que sans menu. Kex lui donne chaque touche avant les menus (détail et tableau dans `kex/kex-notes.md`, « La console et les menus dans UZDoom-64 »).

**Trouvé en plus** :
- sur la vidéo : la touche « ² », qui ouvre la console sur un clavier français, écrivait « ² » au lieu de la refermer. UZDoom n'attend pour cela que la touche qui écrit « ` » ;
- à l'écran-titre, la console d'UZDoom prend tout l'écran et remplace le titre et son menu. Celle de Kex descend par-dessus ;
- le titre d'UZDoom recommence toutes les quelques secondes et fermait la console à chaque fois.

**Fait**, pour DOOM 64 seulement : la touche de la console l'ouvre et la ferme partout, menus et titre compris ; le menu reste ouvert dessous. Une carte lancée depuis la console ferme les menus.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Vrais messages de clavier, avec la touche d'un clavier français, sur le menu du titre, la pause, « Password » et les options d'UZDoom : elle ouvre et ferme la console ; Échap la ferme aussi. Tenue, elle ne
  la fait pas clignoter, et n'écrit rien.
- Console ouverte : flèches et lettres vont à la console, la souris choisit toujours une ligne du menu. Fermée : le menu reprend où il en était, avec les signes déjà tapés.
- `map` tapé par-dessus la pause, et depuis le titre : la carte commence, sans menu.
- Console ouverte et fermée pendant le fondu du titre ; titre qui recommence : elle reste ouverte.
- Doom II : rien ne change (pas de console dans les menus, la même touche qu'avant pour la fermer).
- **Vraie touche** « ² » dans le menu du titre : ouverte et fermée deux fois, avec la flèche du bas entre les deux.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05, MAP12, Strife, Unseen Evil et CE identiques au pixel ; SVE, Doom, Doom II, Heretic, Hexen : bruit habituel ;
  sélecteur et noms des mods OK.

**À tester en jeu par l'utilisateur** : « ² » dans le menu du titre, la pause, Options et « Password » ; une commande tapée, puis « ² » pour refermer ; `map` depuis la pause.

**Test de l'utilisateur : validé** (24/12/2026, « tout semble fonctionne jusqu'a présent ») : la console s'ouvre dans les menus de DOOM 64.

## Étape 6.7b — Le menu caché « Development » (25/12/2026)

**But** : les deux mots secrets qui débloquent tout ouvrent, dans Kex, un menu caché de triches et d'essais. Depuis la 6.7a, ils ramenaient à « Options ».

**Vidéo de l'utilisateur** (Kex, 9 min 23, hors du dépôt), regardée en entier : `K41S 3R?W 4S?H 3R3?` tapé en jeu, puis chaque ligne du menu et son effet. Elle confirme tout ce qui était lu dans l'exécutable :
- Demigod : tonneau à bout portant, santé 10 ;
- Freeze Playloop (3 min 02 à 3 min 39) : un interrupteur utilisé, la porte ne bouge qu'après ; trousse et cartouches ramassées quand même ;
- Lock Monsters (3 min 57 à 4 min 31) : un Demon figé gueule ouverte, pendant qu'une porte s'ouvre ;
- Change Map et Warp to finale : fondu au noir, pas la « fonte » rouge ;
- taille du menu : 1,106, colonne des valeurs 153, comme le calcul.

**Vérifié** dans les six sources (tableau dans `kex/kex-notes.md`, « Étape 6.7b »). Choix de l'utilisateur (24/12/2026) : « Comme Kex, adapté », donc sans les lignes qui parlent du moteur Kex. « Enable Hectic
Demo » et « Test Demos » attendent les démos de la N64.

**Fait** :
- Le menu, 12 lignes, ouvert par les deux mots secrets ; « Return » et Échap ramènent à « Options ».
- Demigod : la santé revient à 10 au lieu de la mort, sans douleur.
- Freeze Playloop : règle de Kex. Le `freeze` d'UZDoom laisse bouger les portes et les lumières ; il n'a pas changé.
- Lock Monsters : gardé d'une carte à l'autre et dans les sauvegardes.
- Change Map : MAP33 comprise, départ par un fondu ; Warp to finale : fondu puis défilé, qui débloque les Lost Levels.
- En plus : la place du pointeur est gardée quand on revient au menu d'avant.

**Trouvé en filmant** : après « Warp to finale », la partie réapparaissait une image, puis la transition d'UZDoom commençait. Le défilé passe maintenant par une action de jeu (`ga_d64cast`) : l'écran reste noir,
comme dans Kex. La commande `d64_cast` en profite aussi.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Menu comparé à la vidéo, à la même taille : lignes, valeurs et flèche à 1 pixel près, titre à 2 pixels près. Vulkan, OpenGL et GLES ; 4:3, 16:9 et 21:9 ; cinq langues.
- Jeu figé, relevé tic par tic : 0 porte, 0 lumière, 0 défilement, 0 objet sur 117 ne change ; le joueur avance, tire, est blessé, et le temps passe. Une porte ouverte pendant ce temps ne bouge qu'après.
- Monstres figés : 0 monstre sur 24 ne change, alors que les portes, les lumières et 38 autres objets continuent. Un Demon tué ne tombe qu'une fois les monstres libérés.
- Demigod : 90 puis 10 000 de dégâts, santé 10 à chaque fois, sans animation de douleur ni tirage de hasard ; 9 de dégâts à 10 de santé : 1.
- Noclip : mur traversé, trousse non ramassée ; éteint : ramassée.
- Triches gardées à la carte suivante, effacées par « Change Map » et après une mort ; monstres figés gardés d'une carte à l'autre et dans une sauvegarde, jeu figé non.
- 40 cartes dans « Change Map », 39 dans « Features », 60 avec DOOM64RR ; départ vers MAP03, MAP11 et MAP33.
- Fondus filmés vers une carte et vers le défilé, en jeu et depuis le titre : environ 25 tics, puis l'écran suivant tout de suite.
- Vrais messages de clavier et de souris : les deux mots secrets, flèches, lettres, Entrée, survol, clic, molette, « Return ».
- Au titre, pendant le défilé, joueur mort, `d64_menus 0` : aucune erreur.
- Doom II : `buddha`, `noclip`, `freeze`, `god` et `kill` d'UZDoom comme avant.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, Unseen Evil et CE identiques au pixel ; SVE et Doom II identiques une fois sur deux ;
  Doom, Heretic, Hexen : bruit habituel ; sélecteur et noms des mods OK.

**À tester en jeu par l'utilisateur** : Options, « Password », puis `K41S 3R?W 4S?H 3R3?` ; chaque ligne du menu, et surtout Freeze Playloop avec une porte, Lock Monsters, Demigod avec un tonneau ; Change Map et
Warp to finale.

**Test de l'utilisateur : validé** (25/12/2026, « tout semble fonctionne correctement jusqu'a présent ») : tout le menu essayé en jeu, aucun bogue trouvé.

---

### Renommage — UZDoom-64 devient UCZDoom (25/12/2026)

**Demande de l'utilisateur** : le moteur s'appelle désormais **UCZDoom**, « Ultimate Console ZDoom ». Plus tard, il doit aussi prendre en charge PSX Doom et PSX Final Doom, une fois DOOM 64 stable ; rien n'est
codé pour eux. Choix : écriture « UCZDoom » ; son propre logo viendra plus tard, donc une bannière en texte seul et l'icône d'UZDoom en attendant.

**Fait** :
- Nom du programme (`src/version.h`), `uczdoom.exe`, `uczdoom.pk3`, propriétés du fichier, bannière du sélecteur, « À propos », `README.md`, fichiers de compilation de GitHub.
- UCZDoom a ses propres dossiers (`My Games\UCZDoom`, `Saved Games\UCZDoom`) : il ne partage plus ses réglages avec l'UZDoom officiel. Au premier lancement, il part des réglages d'UZDoom, sans les modifier.
- Les sauvegardes d'UZDoom et d'UZDoom-64 se chargent toujours ; les nouvelles sont marquées « UCZDOOM ».
- Notes de version du sélecteur : elles restent celles d'« UZDoom », le moteur de base. Banque MIDI : `uzdoom.sf2` garde son nom, car un réglage repris peut le citer.
- Mises à jour automatiques coupées aussi dans les fichiers de GitHub : elles auraient remplacé UCZDoom par UZDoom.
- `[UZDoom-64]` devient `[UCZDoom]` dans environ 210 fichiers. Comparaison du code sans ses commentaires, avant et après : seuls les fichiers du nom, des réglages et des sauvegardes diffèrent.

**Inchangé** : le mot « UZDoom » pour le moteur de base, les droits d'auteur, le numéro de version, les branches, le dossier de travail, et les paquets Linux et macOS, jamais essayés ici.

**Tests** :
- Compilation complète sans nouvel avertissement dans nos fichiers ; `modcheck` OK.
- Fenêtre, sélecteur, « À propos », notes de version et propriétés du fichier : UCZDoom partout ; « UZDoom » seulement pour le moteur de base.
- Premier lancement avec le vrai dossier de l'utilisateur : ses 2 989 réglages repris à l'identique, fichier d'UZDoom inchangé (empreinte et date) ; au second lancement, le nouveau fichier sert. Fichier d'essai retiré
  ensuite. Pas essayé : un ordinateur sans aucun réglage d'UZDoom (ce chemin du code n'a pas changé).
- Sauvegardes : la rapide et une manuelle d'UZDoom-64 se chargent et apparaissent dans la liste ; une nouvelle est marquée « UCZDOOM » ; celle d'un moteur inconnu est refusée et absente de la liste.
- DOOM II en musique : banque `uzdoom.sf2` trouvée.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, SVE, CE et Unseen Evil identiques au pixel aux captures d'avant (Strife, SVE et CE au second
  essai) ; Doom, Doom II, Heretic, Hexen : bruit habituel ; sélecteur et noms des mods OK.
- Les fichiers de GitHub et ceux de Linux sont adaptés, mais n'ont pas été essayés.

**Pour l'utilisateur** : ses parties ont été copiées dans `Saved Games\UCZDoom`, les originaux restent. Le programme est maintenant `build\uczdoom.exe` ; les anciens `uzdoom.exe`, `.pdb` et `.pk3` de `build` ont été retirés.

**Test de l'utilisateur : validé** (25/12/2026, « je vien de tester et tout fonctionne correctement »). Le dépôt GitHub est renommé aussi : https://github.com/Styd051/UCZDoom (l'ancienne adresse y renvoie).

---

### Étape 6.8 — Le démarrage, l'écran-titre et les crédits (25/12/2026)

**Demande de l'utilisateur** : une vidéo de Kex, du lancement aux crédits (20 min 35), avec la carte-titre et les quatre démos. La vidéo reste hors du dépôt : son bureau et son profil y sont visibles.
Choix : crédits écrits par nous, avec la présentation de Kex ; nom affiché : Styd051. Étape vérifiée dans les six sources, puis coupée en deux : **6.8a** (démarrage, titre, pointeur) et **6.8b** (crédits).

### Étape 6.8a — Démarrage, titre et pointeur (25/12/2026)

**Avant** : le moteur s'ouvrait sur le logo de Kex, sans avertissement, sans musique, sans carte-titre et sans « Start » ; le pointeur de la souris était celui d'UZDoom.

**Fait** (règle et tableau à six colonnes : notes Kex, « Étape 6.8a ») :
- Deux avertissements de 150 tics, qu'aucune touche ne passe (`Doom64WarningScreen`, `doom64_startup.zs`).
- MAP33 comme carte-titre (`d64_title.cpp`), toujours en « I Own Doom! » ; la difficulté du joueur lui est rendue. Elle finit par la fonte, sa musique continue pendant l'effet.
- « Start », seul sur l'image du titre (`Doom64StartMenu`) : toujours là, Échap n'y fait rien, le menu principal y revient. Musique MUSTITLE.
- 900 tics sans autre menu : fondu, puis MAP33 de nouveau. Pendant MAP33, une touche ou un bouton mène au titre.
- Pointeur blanc de Kex (`gfx/cursor.png`) ; caché pendant les avertissements et MAP33.
- Réglage `d64_titlemap` (0 : pas de MAP33). `cl_nointros 1` et `-nointro` d'UZDoom : le titre tout de suite.

**Trouvé en filmant** :
- un noir de 0,17 s entre les deux avertissements, et « Start » qui apparaissait d'un coup : les images de `Doom64.kpf` font jusqu'à 4 883 pixels de large et étaient lues au moment de les montrer. Elles sont lues
  avant, sans que l'horloge compte ce temps ;
- « TITLE », le nom de MAP33, s'affichait dans le titre de la fenêtre : il n'y a plus que le nom du jeu.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Lancement complet filmé à côté de la vidéo de Kex : mêmes images, mêmes durées (150 et 150 tics, fondu de 26, MAP33 de 1 512 tics, fonte, 900 tics de titre) ; MAP33 montre les mêmes plans et les mêmes combats au
  même moment.
- Avertissements, logo et « Start » au même endroit au pixel ; Vulkan, OpenGL et GLES ; 4:3, 16:9 et 21:9 ; cinq langues.
- Vraies touches, avec notre fenêtre devant : Échap et Entrée pendant les avertissements, rien ; Ctrl pendant MAP33, rien ; Espace, le titre ; Échap sur « Start », rien ; F3, charger, puis retour à « Start » ;
  console ouverte et fermée. Le clic de souris pendant MAP33 suit le même chemin, mais n'a pas pu être simulé.
- Attente : MAP33 après 900 tics exactement ; menu ouvert plus de 20 s, le compte repart de zéro ; console ouverte, il continue et la console reste ouverte pendant MAP33.
- Difficulté du joueur : 2 pendant MAP33, puis la sienne ; juste aussi avec `skill 3` et `map` tapés pendant MAP33, et avec une sauvegarde chargée à ce moment.
- Son enregistré dans un fichier : silence pendant les avertissements, MUSINTRO jusqu'au bout de la fonte, MUSTITLE au titre.
- Nouvelle partie depuis « Start », « Main Menu », sortie du défilé, `restart` : retour au titre avec « Start ».
- `d64_titlemap 0`, `d64_menus 0`, `cl_nointros 1`, `-nointro`, `d64_wipe 0` ; mod avec sa `TITLEMAP`, avec son image de titre, avec son menu principal ; DOOM64RR, avec sa propre MAP33.
- Doom, Doom II, Heretic, Hexen, Strife, Unseen Evil et CE : démarrage, titre et menu inchangés.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Doom II, Strife, SVE et Unseen Evil identiques au pixel ; Doom, Heretic, Hexen et CE : bruit habituel ;
  sélecteur et noms des mods OK.

**À tester en jeu par l'utilisateur** : le lancement complet sans rien toucher (avertissements, MAP33, titre, puis 30 s d'attente) ; une touche et un clic pendant MAP33 ; « Start » au clavier, à la souris et à la
manette ; le pointeur.

**Test de l'utilisateur : validé** (25/12/2026, « tout semble fonctionne correctement jusqu'a présent »).

---

### Le logo UCZDoom dans la bannière du sélecteur (26/12/2026)

**Demande de l'utilisateur** : mettre son logo dans la bannière du sélecteur, à la place du texte provisoire du renommage. Il en a dessiné deux, d'environ 5 700 pixels de large ; la bannière en fait 500 × 200.
L'icône viendra plus tard. **Choix** : garder les quatre lettres « DOOM » du logo officiel de Doom, en sachant que Bethesda peut demander le retrait de l'image.

**Fait** :
- Logo complet reconstitué : dans le fichier avec « Ultimate Console ZDoom », le « U » était coupé de 144 pixels à gauche ; l'autre fichier l'avait en entier. Les autres lettres sont identiques dans les deux.
  Enregistré à côté des originaux (`logoUCZDOOM2-complet.png`), hors du dépôt ; les originaux ne sont pas touchés.
- `banner-dark.png` et `banner-light.png` : ce logo réduit à 480 × 154, centré dans 500 × 200, fond transparent, la même image pour les deux thèmes. La hauteur de l'image fixe celle du bandeau, et un bandeau de plus de
  29 % de la fenêtre est caché : il faut donc garder cette taille.
- « À propos » et `README.md` : une phrase sur le logo et ses quatre lettres.

**Tests** : compilation et `modcheck` OK ; sélecteur en thème sombre, clair et contrasté, fenêtre de 552 × 772 et de 1100 × 900 : logo entier et centré. Dans la plus petite fenêtre (550 × 485), le bandeau est caché, comme
avant.

**Défaut trouvé pendant ces tests** : le sélecteur d'UZDoom agrandit ses images en répétant des pixels (`BitmapCanvas::drawTile`). Quand Windows affiche à 125 %, comme chez l'utilisateur, un pixel sur quatre était
doublé : bords du logo en escalier. La bannière d'UZDoom a le même défaut.

**Correction, à la demande de l'utilisateur** : `BitmapCanvas::drawTileResized` (`libraries/ZWidget/src/core/canvas.cpp`). Quand une image n'est pas dessinée à sa taille, chaque point de l'écran reçoit la moyenne de la
surface qu'il recouvre, couleurs pesées par leur transparence. À 100 %, le dessin d'avant sert toujours. Cela vaut pour toutes les images du sélecteur, y compris la bannière d'un mod ; rien ne change dans les jeux.

**Tests de la correction** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Sélecteur à 125 %, thèmes sombre, clair et contrasté, fenêtres de 552, 601 et 1100 de large : bannière égale au même calcul fait à part, à une nuance près sur 255. À 100 %, pas d'essai possible sur cet écran.
- MAP01 et MAP02 (900 tics), Doom II, Heretic, Strife et Unseen Evil : MAP01, MAP02, Strife et Unseen Evil identiques au pixel, Doom II et Heretic au bruit habituel près.

**Constat à part** : un sélecteur sur cinq lancés ensemble s'est arrêté au démarrage, comme les 15, 22 et 24 décembre (`0xc0000409`) ; six autres lancements OK. La trace gardée par Windows montre l'endroit : la préparation des
données propres à un fil d'exécution (`__dyn_tls_init`), avant tout dessin. Sans rapport avec ce changement ; pas corrigé.

**Accord de l'utilisateur** (26/12/2026) : commit et envoi demandés après avoir vu le résultat.

---

### Étape 6.8b — Les crédits (27/12/2026)

**Demande de l'utilisateur** : coder les crédits, après avoir relu avec Ghidra tout leur code dans le moteur Kex. Rappel de ses choix : des crédits écrits par nous, avec la présentation de Kex ; il y apparaît sous le nom
Styd051.

**Relevé dans Kex** (règle et tableau à six colonnes : notes Kex, « Étape 6.8b ») : départ, tic, dessin, menu et touches relus dans le code décompilé ; couleurs et repères des 1 477 lignes relevés dans le code machine,
sans leurs textes ; logos, fondus et durée mesurés dans la vidéo du 25/12.

**Fait** :
- `Doom64CreditsScreen` (`doom64_credits.zs`) : le texte monte d'un pixel par tic sur les logos, avec la musique MUSAMB01. À la fin, MAP33 ; une touche ou un bouton, sauf Ctrl et Alt : le titre.
- Ligne « Credits » dans « Options », à l'écran-titre seulement, juste avant « Return », dans la langue du jeu. Commande `d64_credits`.
- Notre texte, `d64creds.txt` : 170 lignes, 1 min 47. L'équipe de 1997 (noms lus dans les images de la N64), Nightdive, KEX, Bethesda, ZeniMax, UCZDoom, puis UZDoom, GZDoom, ZDoom, Doom64EX, DOOM64-RE et DZDoom. Le
  fichier explique ses quatre marques ; un mod le remplace par un lump `D64CREDS`.
- Le logo d'UCZDoom (celui du sélecteur) passe derrière la dernière partie. `WMSCRED1`, le logo de Midway, est dans le WAD, mais Kex ne le montre pas : il sert ici pour l'équipe de 1997.
- `D64_ShowScreens` (`d64_story.cpp`) : départ commun aux crédits et au défilé.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Les premières lignes de Kex, recopiées à la main dans un fichier d'essai resté hors du dépôt : au même tic, texte et logo au même endroit que dans la vidéo (écart du logo : 0,1 sur 255) ; Vulkan, OpenGL et GLES
  identiques entre eux.
- Sortie du noir : 1/15 par tic, comme mesuré dans Kex. Passage d'un logo à l'autre : mêmes valeurs que la vidéo, à deux nuances près.
- Défilement complet, 4:3, 16:9 et 21:9 ; ligne « Credits » dans les cinq langues, absente en jeu et pendant le défilé.
- Fondu de 26 tics à l'entrée et à la sortie ; silence pendant le fondu, puis la musique de l'écran suivant (son enregistré dans un fichier) ; fin vers MAP33, ou vers le titre avec `d64_titlemap 0`.
- Vraies touches, avec notre fenêtre devant : Ctrl et Alt, rien ; Échap, fondu puis le titre. Un clic, un bouton de manette et la molette suivent le même chemin, mais n'ont pas été essayés.
- Console ouverte pendant les crédits : ils continuent. Crédits lancés depuis une partie, depuis le défilé, deux fois de suite, puis `map` : OK. Fichier vide, image absente, marques collées au texte : pas d'erreur.
- Mod avec sa `TITLEMAP` : ligne « Credits » présente, crédits OK ; DOOM64RR : OK.
- Sélecteur : OK. L'affichage de Windows étant passé à 100 %, la bannière du 26/12 a pu être vérifiée dans ce cas aussi : égale à l'image du dépôt, à une nuance près.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, SVE et Unseen Evil identiques au pixel ; Doom, Doom II, Heretic, Hexen et CE : bruit habituel ;
  noms des mods OK.

**À tester en jeu par l'utilisateur** : au titre, « Start », « Options », « Crédits » ; relire le texte (noms, rôles, ordre) et dire ce qu'il faut ajouter ou changer ; une touche, un clic ou un bouton de manette pour
revenir au titre ; laisser aller jusqu'au bout pour voir MAP33.

**Relecture par l'utilisateur** (27/12/2026), deux changements demandés : le logo de la Team GEC derrière sa partie, et UCZDoom en dernier, avec son logo.
- Nouvel ordre, 194 lignes, 2 minutes : équipe de 1997, id Software, Nightdive, KEX, Bethesda, ZeniMax, « Built upon » (UZDoom, GZDoom, ZDoom, Doom64EX), « Team GEC », « Special thanks » sur fond noir, puis UCZDoom.
- **Choix de l'utilisateur** : le logo GEC va dans le dépôt, avec la mention qu'il appartient à la Team GEC (aucune licence trouvée ; à retirer si elle le demande). Derrière UZDoom : son ancienne bannière du sélecteur,
  sous licence CC BY-SA 4.0. Les deux images sont des copies exactes (`filter/doom64/ui`), citées dans « À propos » et `README.md`.
- Une ligne `@` seule retire l'image. Aucun code C++ dans ce changement.
- **Tests** : compilation et `modcheck` OK ; chaque partie avec son logo, logo GEC visible 8 secondes et demie, dernière ligne sur le logo d'UCZDoom ; Vulkan, OpenGL et GLES, 16:9 et 21:9 ; fin vers MAP33, touche vers
  le titre ; mentions présentes dans « À propos » ; MAP01 et Doom II identiques au pixel. Strife : identique, ou décalé d'une image de marche d'un garde, selon le lancement (un essai sur deux), sans rapport.

**Deuxième relecture par l'utilisateur** (27/12/2026) : remerciements tout à la fin, UCZDoom et Styd051 juste avant ; Bethesda et ZeniMax retirés ; Samuel « Kaiser » Villarreal mis en avant pour son travail sur le remaster.
- Ordre final, 165 lignes, 1 min 44 : équipe de 1997, id Software, Nightdive, « Samuel 'Kaiser' Villarreal » (KEX Engine, DOOM 64 Remaster, Doom64EX) sur le logo KEX, « Built upon » (UZDoom, GZDoom, ZDoom),
  « Team GEC », UCZDoom, « Special thanks ». Le logo d'UCZDoom reste jusqu'à la dernière ligne.
- La phrase du `README.md` qui dit qu'UCZDoom n'est lié ni à Bethesda ni à ZeniMax reste : ce n'est pas un remerciement.
- **Tests** : compilation et `modcheck` OK ; chaque partie avec son logo, logo KEX visible 8 secondes ; Vulkan, OpenGL et GLES ; fin vers MAP33, touche vers le titre ; MAP01 identique au pixel.

**Texte final, modifié par l'utilisateur lui-même** (27/12/2026) : premier titre « DOOM 64 », partie Nightdive retirée, « Samuel Villarreal » sans son surnom. 152 lignes, 1 min 37. Clic de souris essayé par
l'utilisateur : retour au titre, « tout fonctionne correctement ».
- **Tests** : compilation et `modcheck` OK ; fichier du pk3 identique au sien ; aucun signe absent de la police ; chaque partie avec son logo ; fin vers MAP33.
- Ajout demandé ensuite : « Level Design - Lost Levels » dans la partie de Samuel Villarreal, rôle que l'utilisateur a vu dans les crédits de Kex, et « DOOM 64 EX » en trois mots. 153 lignes, 1 min 38 ; compilé, partie vue
  en image, fin vers MAP33 OK.

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés ; les crédits restent ainsi pour l'instant, à revoir plus tard si besoin. **Phase 6 terminée.**

---

## Phase 7 — Son et musique : analyse et découpage (27/12/2026)

**Demande de l'utilisateur** : lancer la phase 7. Analyse seule, aucun code : Ghidra pour Kex, sources de RE et de Doom64EX, données de DZDoom, CE et Unseen Evil lues en mémoire, et le son des vidéos de l'utilisateur.
Détail et tableau à six colonnes : notes Kex, « Son et musique (phase 7) ».

**Trouvé** :
- UZDoom joue aujourd'hui nos musiques avec ses propres instruments, qui ne sont pas ceux de DOOM 64. FluidSynth, déjà dans le moteur, sait lire `DOOMSND.DLS` une fois son lecteur DLS activé : essai fait à part,
  très proche de Kex.
- La musique de Kex est mono (**faux**, corrigé à la 7.1b), et un filtre adoucit les 20 ambiances.
- Kex applique une réverbération dans 33 cartes, près de la moitié des secteurs. Nous n'en avons aucune.

**Choix de l'utilisateur** : musique mono comme Kex ; volumes propres à DOOM 64 (musique 50 %, sons 85 %) ; place des sons comme Kex. Un réglage rend chaque fois ce que fait UZDoom.

**Mise à jour d'UZDoom disponible** : 7 commits jusqu'à `8c5fe895cb`. L'un d'eux (`62d974f0ad`) corrige **notre arrêt rare au lancement** (`0xc0000409`, dans `__dyn_tls_init`) : la donnée par fil d'exécution en cause était
dans FluidSynth.

| Étape | Contenu |
|---|---|
| Mise à jour | fusion d'UZDoom, avec la correction de l'arrêt au lancement |
| 7.1a | instruments de `DOOMSND.DLS` et boucles des morceaux |
| 7.1b | mono et filtre des ambiances |
| 7.2 | volumes de Kex, réglettes propres à DOOM 64 |
| 7.3 | place des sons, distance à plat, sons qui ne se coupent plus |
| 7.4 | réverbération par secteur |

### Mise à jour d'UZDoom avant la 7.1a (27/12/2026)

**Fait** : fusion des 7 commits d'UZDoom jusqu'à `8c5fe895cb` (`trunk` avancé, puis fusionné dans `doom64`), sans conflit. SDL3 remplace SDL2 sous Linux et macOS ; sous Windows, une seule correction, dans FluidSynth
(`62d974f0ad`).

**L'arrêt rare au lancement ou à la fermeture** (15, 22, 24, 26 et 27/12 ; `0xc0000409` ou `0xc0000005`, dans `ntdll`) : les trois dernières traces gardées par Windows, relues avec les symboles, montrent toutes
`private_data`, une variable par fil d'exécution de FluidSynth, préparée avant que la mémoire du programme soit prête. C'est exactement ce que la mise à jour corrige : la variable n'est plus créée qu'à sa première
utilisation.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- 72 lancements par paquets de 8, puis 27 avec une fenêtre : tous réussis, aucune nouvelle trace. Avant la mise à jour : 1 trace pour 72 lancements.
- Musique MIDI de DOOM 64 et de Doom II enregistrée : elle joue.
- MAP01, MAP12 et les crédits en Vulkan, OpenGL et GLES ; sauvegarde et chargement.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Doom II, Strife, SVE et Unseen Evil identiques au pixel ; Doom, Heretic et CE : bruit habituel ; Hexen : la
  classe du joueur est tirée au hasard, donc deux images possibles ; sélecteur et noms des mods OK.

**Accord de l'utilisateur** (27/12/2026) : deux commits (la mise à jour, puis ces notes) et envoi demandés. **Mise à jour terminée.** Prochaine étape : 7.1a, sur son mot.

### Étape 7.1a — Instruments et boucles de la musique (27/12/2026)

**Demande de l'utilisateur** : « Lancer la 7.1a ».

**Avant / après** : la musique de DOOM 64 sortait avec les instruments d'UZDoom (`uzdoom.sf2`), et chaque morceau recommençait à la fin du fichier. Elle sort maintenant avec ceux du jeu (`DOOMSND.DLS`) et boucle comme
dans Kex.

**Revérifié avant de coder** (code machine de `140193cf0`, et vidéos de l'utilisateur) :
- MUSFINAL boucle bien sur ses marques : 53,329 s mesurées dans la vidéo du 23/12, exactement le calcul.
- **Erreur de l'analyse corrigée** : MUSTITLE a des marques, mais Kex ne les retrouve pas. Il recommence donc en entier : 118,227 s mesurées dans la vidéo du 22/12, au lieu de 115,556 s avec les marques. Kex lit les
  données d'éditeur de ce fichier comme des notes, et s'y perd. Nous faisons pareil.
- FMOD attend 85 ms avant de recommencer un morceau entier.

**Fait** :
- `src/sound/d64_music.cpp` / `.h` : banque du jeu, boucle de Kex, morceau réécrit en mémoire ; réglage `d64_musicdls` (1), commande `d64_songs`.
- `music.cpp`, `s_music.h`, `s_doomsound.cpp` : le jeu peut choisir le synthétiseur d'un morceau et le remplacer. `i_music.cpp` : un fichier DLS est pris tel quel. `d_iwad.cpp` : dossier de la banque.
- `libraries/ZMusic/thirdparty/CMakeLists.txt` : lecteur DLS de FluidSynth activé, avec les informations de type dont il a besoin.
- Le plan parlait de `midisource_smf.cpp` : le morceau est plutôt réécrit chez nous, ce qui laisse ZMusic, et donc les autres jeux, comme ils étaient.

**Problèmes rencontrés** :
- La compilation du lecteur DLS échouait : ZMusic coupe les informations de type (`/GR-`). Remises pour FluidSynth seulement.
- Au premier essai, les boucles étaient justes mais le son était celui d'UZDoom : son gestionnaire de banques, qui ne connaissait pas `DOOMSND.DLS`, prenait la sienne sans rien dire. Vu en comparant le son
  enregistré au rendu attendu, puis corrigé.

**Tests** :
- Les 24 morceaux du jeu et 55 de DOOM64RR : morceau réécrit identique, à l'octet près, à une seconde écriture faite à part.
- Son enregistré en jeu : mêmes instruments et même niveau que le rendu attendu ; retour de MUSFINAL après 53,329 s, de MUSDONE après 63,396 s, de MUSTITLE après 118,2 s. Le retour de MUSTITLE tombe au même endroit que dans
  la vidéo de Kex, à 50 ms près ; MUSAMB01 suit la vidéo pendant 60 s (corrélation 0,93 à 0,99).
- Autre synthétiseur choisi (OPL) : DOOM 64 garde sa banque. `$mididevice` d'un mod : respecté. `d64_musicdls` 0 puis 1. OGG de DOOM64RR. Dossier du jeu avec des accents et une apostrophe. Pause par le menu,
  changement de carte, sauvegarde et chargement.
- Sans `DOOMSND.DLS`, le jeu refuse de démarrer, comme avant (étape 1.7).
- Compilation sans avertissement dans notre code ; `modcheck` OK ; aucune trace de plantage.
- Non-régression : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, SVE et Unseen Evil identiques au pixel ; Doom, Doom II, Heretic, Hexen et CE : bruit habituel (deux
  lancements du même programme diffèrent autant). Musique de Doom II : la même onde qu'avant (corrélation 1,0000) ; Doom, Heretic, Hexen et Strife gardent la banque d'UZDoom. Sélecteur et noms des mods OK.

**Pas encore comme Kex, prévu ensuite** : mono et filtre des ambiances (7.1b), volumes (7.2).

**Test de l'utilisateur** (27/12/2026), à l'oreille : « Test OK ».

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés. **7.1a terminée.** Prochaine étape : 7.1b.

### Étape 7.1b — Place des instruments et filtre des ambiances (27/12/2026)

**Demande de l'utilisateur** : « Lancer la 7.1b ».

**Erreur de l'analyse, trouvée avant de coder** : Kex n'est pas mono. L'analyse n'avait mesuré que MUSAMB01 et MUSFINAL, où tout est au milieu. En suivant la gauche et la droite dans cinq vidéos :
- le titre, les ambiances et la musique de fin sont exactement au milieu ; MUSDONE penche à droite (− 0,07) ; MUSINTRO passe d'un côté à l'autre ;
- FMOD suit donc la position écrite dans les morceaux, mais pas celle que la banque donne à 37 instruments. C'est cette dernière qui rendait notre musique un peu décalée.

L'utilisateur avait choisi « mono, **comme Kex** ». La règle « Kex est la référence » l'emporte : la musique suit Kex, et n'est donc pas mono dans MUSDONE, MUSINTRO et MUSTITLE. Il en est prévenu à la fin de l'étape.

**Fait** :
- `d64_music.cpp` : positions des instruments lues dans `DOOMSND.DLS` et annulées ; courbe gauche-droite de FMOD ; filtre à 2 500 Hz ; numéro d'un morceau comme Kex, mods compris ; réglage `d64_musicfilter` (1).
- `music.cpp`, `s_music.h` : un jeu peut modifier le son d'un morceau pendant qu'il joue.
- Pas de réglage `d64_musicmono`, prévu dans le plan : il n'a plus de sens. `d64_musicdls 0` rend tout ce que fait UZDoom.

**Tests** :
- Les 24 morceaux du jeu et 55 de DOOM64RR : identiques, à l'octet près, à une seconde écriture faite à part ; numéros et morceaux filtrés comme Kex.
- Son enregistré en jeu et comparé aux vidéos : MUSAMB01 et MUSFINAL exactement au milieu ; MUSDONE à − 0,06 à − 0,07 (Kex : − 0,06 à − 0,08). Filtre : de 320 à 7 000 Hz, MUSAMB01 est à 2 dB près au niveau de Kex, comme
  MUSFINAL, que Kex ne filtre pas. Quatre autres formes de filtre essayées : aucune ne colle mieux.
- `d64_musicfilter` 0 puis 1 pendant un morceau : l'effet s'entend aussitôt, sans claquement.
- Dossier du jeu avec des accents, autre synthétiseur choisi, `$mididevice` d'un mod, OGG de DOOM64RR, changement de morceau et de carte, sauvegarde et chargement : OK.

**Défaut d'UZDoom trouvé par la non-régression** : avec le nouveau réglage, **toutes les images de tous les jeux** étaient 9 % plus claires. Cause : le point blanc de l'image (`vid_i_whitepoint`) valait 1,2 au lieu de 1. UZDoom
donne 1 au point noir au départ, et calcule le point blanc à partir de lui ; le résultat dépend donc de l'ordre où les réglages sont lus au démarrage, et cet ordre change avec leurs noms. `d64_musicfilter` l'avait changé.
Corrigé dans `hw_cvars.cpp` : le point noir part de 0, et l'ordre ne compte plus. Les programmes d'avant n'avaient pas ce défaut à l'écran (images de la 7.1a, de la mise à jour et des étapes précédentes : point blanc à 1).

**Non-régression** (après la correction) : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, SVE et Unseen Evil identiques au pixel à la 7.1a ; Doom, Doom II, Heretic et CE :
bruit habituel ; Hexen : classe tirée au hasard, et un éclair au moment de l'image. Musique de Doom II : la même onde qu'avant (corrélation 1,0000). Compilation sans avertissement, `modcheck` OK, sélecteur et noms des mods OK, aucune trace de plantage.

**Test de l'utilisateur** (27/12/2026), à l'oreille : « tout semble fonctionne correctement, j'ai remarqué aucun bug pour le moment ». Prévenu que la musique n'est pas mono dans trois morceaux, comme Kex ; aucun vrai mono n'a été demandé.

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés. **7.1b terminée.** Prochaine étape : 7.2 (volumes).

### Étape 7.2 — Volumes propres à DOOM 64 (27/12/2026)

**Demande de l'utilisateur** : « Lancer la 7.2 ». Son choix, fait avec le plan de la phase 7 : des volumes propres à DOOM 64, 50 % pour la musique et 85 % pour les sons, comme Kex.

**Erreur de l'analyse, trouvée avant de coder** : les vidéos ont été filmées avec les deux réglettes de Kex **à 100 %**, pas à leur valeur de départ. Trois preuves : le menu « Sound » de la vidéo du 22/12, le fichier de réglages de
son Kex, et le niveau mesuré des sons dans six vidéos. L'analyse croyait la musique à 50 % : elle se trompait d'un facteur 2.

**Ce que la mesure montre** : à réglages égaux, nos sons étaient deux fois plus forts que ceux de Kex, et notre musique juste. Ce facteur 2 est le « 0,5 » que Kex met sur tout ce qu'il joue ; c'est aussi le volume général de
départ d'UZDoom. Avec les réglages de départ, les deux moteurs ont donc maintenant le même niveau.

**Fait** :
- `d64_musicvolume` (0,5) et `d64_soundvolume` (0,85), gardés avec les réglages de DOOM 64 seulement ; `snd_musicvolume` et `snd_sfxvolume` restent aux autres jeux et ne font plus rien dans DOOM 64.
- Niveau des morceaux dans `d64_music.cpp` : celui de Kex pour les MIDI (× 1,88) et pour les OGG des mods (× 1,1).
- Menu « Sound », « Reset to Defaults » et options sonores d'UZDoom : dans DOOM 64, ils commandent ces deux réglages. `ifgame(doom64)` existe maintenant dans les listes de menus, aussi pour les mods.
- Sons des menus au niveau des autres, comme Kex : `snd_menuvolume` part de 1 dans DOOM 64 (`filter/doom64/defcvars.txt`).
- Écart de Kex avec la N64 (80 sur 100 pour les deux) gardé : Kex est la référence.

**Tests** :
- Sons enregistrés et comparés à cinq sons de Kex, dans ses vidéos : 0,1 à 0,2 dB d'écart. Les 113 volumes de notre SNDINFO comparés à la table de Kex : aucune différence.
- Musique comparée aux vidéos : MUSAMB01 0,0 dB ; MUSFINAL et MUSTITLE − 0,2 dB ; MUSDONE + 0,3 dB. OGG de DOOM64RR : 0,275 fois le fichier, comme le calcul.
- Réglettes et « Reset to Defaults » avec de vrais messages de clavier, dans les deux menus ; bornes (3 devient 1, − 2 devient 0) ; musique coupée à 0 puis relancée ; `$mididevice` d'un mod ; `d64_musicdls 0` ; gain automatique
  d'UZDoom ; redémarrage du moteur sonore ; sauvegarde, autre carte et chargement.
- Doom II : ses sons ne suivent que `snd_sfxvolume` ; sa musique est la même onde qu'avant, à l'échantillon près (corrélation 1,0000) ; volume de ses menus toujours à 0,6.
- Un oubli corrigé pendant les tests : la fonction qui reconnaît le jeu dans les menus n'est pas celle que j'avais complétée d'abord ; les options d'UZDoom montraient encore ses propres volumes.
- Compilation sans avertissement, `modcheck` OK, sélecteur et noms des mods OK, aucune nouvelle trace de plantage.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Doom II, Strife, SVE et Unseen Evil identiques au pixel à la 7.1b ; Doom, Doom II en mode rapide, Heretic et CE :
bruit habituel ; Hexen : classe tirée au hasard.

**À savoir pour le test à l'oreille** : le volume général de l'utilisateur est à 100 %, donc deux fois celui de départ. Pour entendre exactement la même chose que son Kex : volume général à 50 %, les deux réglettes de DOOM 64 à 100 %.

**Test de l'utilisateur** (27/12/2026), à l'oreille : « Test OK ».

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés. **7.2 terminée.** Prochaine étape : 7.3 (place des sons).

### Étape 7.3 — Place des sons (27/12/2026)

**Demande de l'utilisateur** : « lance la 7.3 », avec deux observations justes : le son du projectile de l'Arachnotron et les sons de la mort du Cyberdémon (cri et explosions) ne jouaient pas en entier ; peut-être aussi d'autres
monstres et les armes.

**Causes, chez nous** : deux règles d'UZDoom, absentes de Kex. Un monstre n'avait qu'une voix (un nouveau cri arrêtait le précédent), et le même son n'était joué que deux fois au plus dans un rayon de 256 unités. L'Arachnotron ne
faisait entendre que quatre tirs sur dix, et des six explosions du Cyberdémon, deux au plus à la fois.

**Trois corrections de l'analyse** : Kex laisse partir six fois le même son par tic, pas cinq ; un son sans origine n'est jamais recalculé ; le son d'un interrupteur n'a en général pas d'origine (au milieu, à plein volume).

**Fait** :
- `d64_soundplace` (1 : Kex ; 0 : UZDoom) : distance à plat, gauche et droite de Kex, un seul côté dès 53°, puissance constante ; un son trop loin ne part pas ; six départs par tic et 32 en même temps pour un même son.
- Un son n'en coupe plus un autre du même objet. Seule exception, comme Kex : un projectile qui explose arrête son bruit de départ. Prouvé dans une vidéo de l'utilisateur : une roquette tirée contre un mur proche s'entend 0,2 s,
  puis plus du tout.
- Interrupteurs comme Kex. Portes, sols et plateformes : déjà au centre de leur secteur chez nous.
- Deux portes ajoutées au moteur sonore commun (`SoundListener::Place`, `SoundEngine::CheckStart`), fermées pour les autres jeux. `d64_debugsounds` montre chaque son qui part, est refusé ou arrêté.

**Corrigé pendant les tests** : les places intermédiaires étaient trop écartées. OpenAL Soft élargit de moitié l'avant quand il n'y a que deux haut-parleurs ; c'est maintenant compensé.

**Tests** :
- 36 sons à des distances, angles et hauteurs tirés au hasard, enregistrés et comparés à un second calcul de la règle de Kex : 0 à 1,5 % d'écart, 3,3 % sur un son presque inaudible.
- Mort du Cyberdémon : le cri et les six explosions partent tous et jouent en entier (jusqu'à cinq explosions ensemble). Arachnotron : dix tirs sur dix, et tous les impacts.
- Combat contre huit monstres et deux boss (182 sons, 14 ensemble au plus), cartes MAP05, MAP10 et MAP12, DOOM64RR : les seuls sons arrêtés sont les départs de projectiles qui explosent. Toutes les armes du joueur : rien de coupé.
- Interrupteurs et portes de MAP01, son en boucle avec sauvegarde, chargement et changement de carte, réglage changé en jeu, mode casque (un son derrière reste derrière).
- Doom II, et `d64_soundplace 0` : exactement les directions d'UZDoom (0,596 devant, 0,404 derrière).
- Compilation sans avertissement, `modcheck` OK, sélecteur et noms des mods OK, aucune nouvelle trace de plantage.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), Strife, SVE et Unseen Evil identiques au pixel à la 7.2 ; Doom, Doom II, Heretic, Hexen et CE : bruit habituel.

**Test de l'utilisateur** (27/12/2026), à l'oreille : « tout me semble fonctionner à présent », aucune autre coupure de son rencontrée pour l'instant.

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés. **7.3 terminée.** Prochaine étape : 7.4 (réverbération).

### Étape 7.4 — L'écho des secteurs (27/12/2026)

**Demande de l'utilisateur** : « lance la 7.4 », avec une question : les « trois échos » annoncés sont-ils les drapeaux de DOOM 64 ? Dans Doom Builder 64 II, il n'en voit que deux, « Echo Sounds » et « Heavy Echo Sounds » (capture à
l'appui), et demande de vérifier comment les six moteurs et mods les programment.

**Réponse** : oui, ce sont ces deux drapeaux (`0x1` et `0x2`). Le troisième écho est ce que fait Kex quand un secteur a les deux ; aucune carte du jeu ne le fait, seulement MAP59 de DOOM64RR (15 secteurs).

**Ce que la vérification montre** (tableau dans les notes) :
- Kex, la N64 et Doom64EX regardent le secteur d'où part le son ; DZDoom et DOOM 64 CE, celui où est le joueur ; Unseen Evil n'a rien.
- « Heavy » résonne deux fois plus fort sur la N64 et dans Doom64EX ; dans Kex, il résonne plus longtemps (3 s au lieu de 1,75) à la même force. On suit Kex.
- Erreur des notes corrigée : la durée des aigus est de 55, 45 et 55 % de celle des graves, pas de 110, 90 et 110 %.

**Une mesure très propre** : les musiques de Kex sont exactement au milieu. La différence entre la gauche et la droite de la vidéo ne contient donc que l'écho. La première démo (MAP03) passe par une salle de chaque sorte.

**Fait** :
- `d64_reverb` (1 : Kex ; 0 : pas d'écho) ; le secteur sous la source choisit l'écho au départ du son. Rien pour les menus, les objets ramassés, le tonnerre et les cris de boss joués partout.
- Un son peut avoir son propre écho dans le moteur sonore commun ; aucun autre jeu n'en demande. Les trois échos sont dans `filter/doom64/reverbs.txt`, qu'un mod peut remplacer.
- `d64_debugsounds` montre l'écho choisi (0 à 3).

**Corrigé pendant les tests** :
- premier essai : bonnes durées, mais écho 6 dB trop faible, plus étroit que celui de Kex, et 40 ms en retard dans les graves ;
- OpenAL Soft rend un écho plus fort au milieu : il y en a maintenant un pour chaque côté ;
- douze réglages comparés à la vidéo, octave par octave.

**Tests** :
- Force : 0,0 dB d'écart avec Kex pour « Echo », + 0,2 dB pour « Heavy » ; largeur égale ; durées 1,8 s et 2,9 s ; les deux drapeaux : 3,9 s.
- L'écho baisse exactement comme le son avec la distance (100, 500 et 900 unités) ; monstre dans une salle, joueur dans l'autre : l'écho est celui de la salle du monstre.
- Aucun écho : MAP02 (aucun drapeau), menus, tonnerre, cri d'alerte du Cyberdémon ; ses pas, eux, résonnent.
- Macro : dans MAP11, le special 220 donne l'écho à une salle qui n'en avait pas.
- Sauvegarde et chargement avec le bourdonnement du fusil à plasma : même écho. `d64_reverb 0`, `snd_efx 0`, `d64_soundplace 0`.
- Environnement d'UZDoom (salle de concert donnée par un mod) : marche comme avant, seul dans Doom II, et avec l'écho dans MAP03.
- Objets ramassés et clé refusée dans une salle à écho : pas d'écho, comme dans Kex ; une ligne sans effet (cri du joueur) : écho.
- Redémarrage du moteur sonore et changement de carte pendant un écho, combat contre quatre gros monstres, menu ouvert, mode casque : aucune erreur.
- Doom II : ses sons ont la même force et les mêmes directions qu'avant (0,592 devant, 0,402 derrière, tout à gauche ou à droite sur le côté), sans aucun écho.
- Compilation sans avertissement, `modcheck` OK, sélecteur et noms des mods OK, aucune nouvelle trace de plantage.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), SVE, Unseen Evil et CE identiques au pixel à la 7.3 ; Doom, Doom II, Heretic, Hexen et Strife : bruit habituel.

**Test de l'utilisateur** (27/12/2026), à l'oreille, les deux drapeaux comparés à Kex : « tout me semble correct », aucun écart remarqué pour l'instant.

**Accord de l'utilisateur** (27/12/2026) : commit et envoi demandés. **7.4 terminée, phase 7 terminée.** Prochaine étape : phase 8 (lumières dynamiques, brightmaps, multijoueur, finitions).

## Les quatre démos du jeu d'origine (avant la phase 8)

### Demande, analyse et découpage (28/12/2026)

**Demande de l'utilisateur** : commencer par les quatre démos du jeu avant la phase 8, en sachant que les synchroniser sera le plus difficile ; analyser l'article de Kaiser et la façon dont Kex les fait marcher ; dire si un émulateur
Nintendo 64 aiderait, et lequel.

**Ce que l'analyse montre** (notes Kex, « Démos d'origine ») :
- Kex n'a pas d'astuce : il rejoue les touches dans le même code que les parties, qui calcule comme la console au bit près.
- Trois règles d'origine reviennent pendant une démo : le bruit du stick pour la vitesse de rotation, `p_fixlineskips` coupé, le missile contre un mur sous le ciel. Le premier mot est sauté.
- Les quatre démos n'utilisent que la croix et les boutons.
- Un écart d'ordre chez nous : le joueur passe avant le monde ; dans Kex et sur la console, après.
- De l'article de Kaiser, six corrections sur sept sont déjà faites dans UCZDoom ; reste la collision d'origine.

**Émulateur** : BizHawk 2.11.1, installé par l'utilisateur avec les deux éditions américaines de la cartouche. Comparées en mémoire : mêmes démos, mêmes cartes et mêmes règles que Kex ; les adresses de RE sont celles de la première
édition. La console servira de témoin de travail, Kex reste la référence. Rien des ROM n'entre dans le dépôt.

**Choix de l'utilisateur** : les calculs exacts de Kex vaudront dans tout DOOM 64, démos et parties, avec un réglage pour garder ceux d'UZDoom.

**Découpage** : D.1 lecteur ; D.2 témoins (relevés de la console, de Kex et de UCZDoom, tic par tic) ; D.3 joueur ; D.4 monstres et missiles ; D.5 vue et tirs ; D.6 le reste ; D.7 boucle du titre, seulement avec des démos justes
jusqu'au dernier tic.

### Étape D.1 — Le lecteur de démos (28/12/2026)

**Fait** :
- `d64_playdemo 1` à `4` joue une démo de `DOOM64.WAD` ; `d64_playdemo <lump> <carte>` en joue une autre, par exemple celle d'un mod. Les touches de la console sont converties comme dans Kex et données au joueur à la place du clavier.
- À l'écran comme Kex : « Demo » rouge en haut, ni santé, ni munitions, ni messages, champ de vision de départ.
- Fin : START, la fin des mots, la sortie de la carte ou la mort, avec la fonte ; une touche, avec le fondu. Puis le titre. La difficulté du joueur lui est rendue.
- Pendant une démo : pas de sauvegarde, pas de statistiques, rien de débloqué.
- `d64_debugdemo 1` écrit dans le journal ce que chaque tic donne au joueur, et où il est.

**Corrigé pendant les tests** : un lump qui n'est pas une démo était accepté ; la console restait ouverte par-dessus la démo. Sans la fonte (`d64_wipe 0`), une démo finie par START restait figée sur sa dernière image.

**Tests** :
- Les commandes des quatre démos comparées à un second décodage, écrit à part d'après le code de Kex : 2 003, 613, 2 088 et 1 404 tics, aucun écart.
- Démos désynchronisées, comme prévu : dans la 2 et la 4, le joueur meurt (tics 613 et 1 404) ; la 1 et la 3 vont au bout de leurs touches, mais plus au bon endroit.
- Une démo relancée quatre fois donne la même image au même tic.
- Lancée depuis une carte, le titre, une autre démo ou la console plein écran ; quittée par la sortie de la carte, la mort, `map`, `load`, `endgame` ; sauvegarde refusée ; difficulté rendue à chaque fois.
- Fin par START et par la fin des mots, avec et sans la fonte : retour au titre.
- Vraies touches : Ctrl ne fait rien, la flèche gauche et Échap ramènent au titre. Commande tapée dans la console : la console se ferme et la démo se voit.
- Refusées : numéro ou lump inconnu, carte absente, lump qui n'est pas une démo, Doom II.
- Compilation sans avertissement, `modcheck` OK, sélecteur OK.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; MAP01, MAP02, MAP05 et MAP12 (900 tics), SVE, Unseen Evil et CE identiques au pixel à la 7.4 ; Doom, Doom II, Heretic, Hexen et Strife : bruit habituel. Aucun nom
pris par un mod, aucune nouvelle trace de plantage.

**Test de l'utilisateur** (28/12/2026) : « Test OK ».

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.1 terminée.** Prochaine étape : D.2 (les témoins).

### Étape D.2 — Les témoins (28/12/2026)

**Fait** :
- **Console** : un script fait jouer les quatre démos à BizHawk, avec la première édition de la cartouche, et relève à chaque tic le hasard, le joueur, son arme, chaque chose et chaque secteur (2 005, 1 266, 2 090 et 3 155 mots).
- **UCZDoom** : `d64_demotrace <fichier>` écrit le même relevé (`d64_trace.cpp`) ; `d64_demofast 1` joue une démo sans image, en une ou deux secondes.
- **Kex** : un outil lit l'état de la partie dans sa mémoire, sans rien y écrire. Son relevé demande que l'utilisateur lance Kex une fois.
- Une comparaison dit, pour chaque sorte de nombre, le premier tic qui diffère. Les outils et les relevés restent hors du dépôt.

**Les témoins sont fiables** :
- deux relevés de la console sont identiques à l'octet près (démos 1 et 2) ; avec ou sans l'écran-titre, les mêmes 2 004 tics ;
- rien ne change entre les deux images d'un même tic ;
- le mode sans image donne le même relevé que la vitesse normale (démos 2 et 4), sauf l'animation du ciel, qui dépend de ce qui est à l'écran et ne sert pas au jeu.

**Point de départ**, en mots de la démo avant le premier écart avec la console :

| Démo | Mots | Hasard | Place exacte du joueur | À 1 unité près | À 16 unités près | Angle | Santé |
|---|---|---|---|---|---|---|---|
| 1 | 2 005 | 2 | 48 | 161 | 517 | 1 941 | 444 |
| 2 | 1 266 | 2 | 46 | 139 | 329 | 564 | 351 |
| 3 | 2 090 | 2 | 65 | 136 | 308 | 2 016 | 1 077 |
| 4 | 3 155 | 2 | 56 | 119 | 194 | 1 357 | 276 |

**Premiers écarts trouvés**, à corriger aux étapes suivantes :
- le hasard repart de 0 après le chargement de la carte ; chez nous avant, donc il commence entre 12 et 64 ;
- notre joueur commence avec 8 tics de réaction, pendant lesquels il ne peut pas bouger ; sur la console, 0 ;
- la vitesse du joueur diffère dès son premier pas (4,3277 et 4,3293 unités) : calculs à virgule ;
- la destination de téléport tombe sur le sol ; sur la console, elle reste à sa hauteur.

**Relevé de Kex** (lancé par l'utilisateur le 28/12/2026, 8 513 tics, aucun lu à moitié) :
- **Kex et la console font la même chose** à chaque tic des démos 1 à 3 : hasard, joueur, monstres, secteurs. Restent des détails sans effet (notes).
- **Démo 4** : pareil jusqu'au mot 1 996. Là, le joueur franchit deux lignes-pièges d'un coup : la console lance les fléchettes une fois, Kex deux. Kex ne vérifie pas leur place, ce qui, sur la console, efface par accident la liste des
  lignes franchies. La suite diffère, mais les deux arrivent à la sortie au même mot, 3 155. Kex décide.
- Mesuré contre Kex, le tableau ci-dessus est le même.

**À savoir** : dans les démos 1, 2 et 3, le joueur meurt vers la fin (mots 1 941, 1 190 et 2 016), sur la console comme dans Kex. La démo 4 finit par la sortie de MAP32.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; DOOM 64 (4 × 900 tics), SVE et Unseen Evil identiques au pixel à la 7.4 ; CE : 284 pixels à 2 niveaux près ; les autres jeux : bruit habituel ; sélecteur et noms des mods OK.

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.2 terminée.** Prochaine étape : D.3 (les mouvements du joueur).

### Étape D.3 — Les mouvements du joueur (28/12/2026)

**Vérifiée avant de coder** dans Kex, RE, Doom64EX et DZDoom, et à titre indicatif dans DOOM 64 CE et Unseen Evil (tableau dans les notes Kex, « Le mouvement du joueur, nombre par nombre »). La règle de Kex, réécrite à part et rejouée sur ses relevés, retrouve la place et la
vitesse exactes du joueur dans 8 488 tics sur 8 509 ; les 21 autres sont ceux où il est blessé.

**Fait** :
- **Départ** : hasard remis à 0 juste avant la ligne 999, joueur sans temps de réaction, destination de téléport à sa hauteur (`Doom64TeleportDest`).
- **Ordre du tic** : portes et lumières, vue, choses, actions, macros, mouvement du joueur (`p_tick.cpp`, `dthinker.cpp`). Le tic d'UZDoom commence toujours par les touches : la suite des calculs est celle de Kex, coupée à un autre endroit.
- **`d64_move.cpp`** : essai d'une place, glissement, mouvement vertical, sol ou plafond qui bouge, téléport, en entiers 16.16, avec les NODES, le BLOCKMAP et les SEGS du WAD (`LoadDoom64Blocks`) et les sinus de `Doom64.kpf`.
- **`doom64player.zs`** : poussée des touches en entiers ; tronçonneuse : avance de Kex (`0xC800`), elle tirait 4 fois trop fort ; recul des armes en entiers (`doom64shared.zs`).
- **Réglage `d64_kexmoves`** : 1 (Kex) ou 0 (mouvements et ordre d'UZDoom) ; toujours Kex pendant une démo.

**Les démos contre Kex**, premier mot qui diffère :

| Démo | Mots | Place exacte, avant | maintenant | Hasard, avant | maintenant | Première blessure dans Kex |
|---|---|---|---|---|---|---|
| 1 | 2 004 | 48 | 404 | 2 | 22 | 475 |
| 2 | 1 265 | 46 | 406 | 2 | 264 | 706 |
| 3 | 2 089 | 65 | 1 077 | 2 | 1 050 | 1 077 |
| 4 | 3 155 | 56 | 291 | 2 | 182 | 291 |

Le joueur garde donc sa place exacte jusqu'à ce qu'un coup le pousse, de Kex ou d'un monstre déjà ailleurs chez nous. Ce qui diffère d'abord : le pas d'un Nightmare Imp (démo 1), un tir (démo 2), une roquette (démo 4) : étapes D.4 et D.5.

**Vérifications** :
- nos relevés rejoués par la même règle : aucun tic faux dans nos quatre démos (5 251 tics) ;
- **touches au hasard** (démos fabriquées pour l'essai) : 40 cartes, 53 154 tics, et 18 cartes de DOOM64RR, 18 311 tics, tous justes, sauf quand le relevé ne dit pas tout : coup reçu (MAP33 : joueur invulnérable, mais poussé) ou ligne débloquée par une macro
  (MAP24 de DOOM64RR) ;
- un écart trouvé ainsi et corrigé (MAP18) : quand un secteur bouge, Kex revoit la hauteur de tout ce qui est dans les cases autour de lui, pas seulement de ce qui le touche ;
- `d64_kexmoves 0` : quatre cartes, 900 tics, identiques au pixel à avant ;
- partie normale : marche, course, murs, saut, accroupissement, vol, `noclip`, `noclip2`, mort et renaissance, sauvegarde et chargement, changement de carte, tronçonneuse, téléport ; ligne franchie à 32 et 45 unités par tic : lancée une demi-vitesse plus tôt, à 20 non,
  comme Kex.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR, sans erreur ni message nouveau ; MAP01, MAP02 et MAP05 (900 tics) identiques au pixel, MAP12 change : les lumières tirent maintenant leurs nombres avant les monstres, comme dans Kex. Strife, SVE et Unseen Evil
identiques ; Doom, Doom II, Heretic, Hexen et CE : bruit habituel. Sélecteur et noms des mods OK.

**Pas essayé** : le jeu en réseau, prévu à l'étape 8.c.

**Test de l'utilisateur** (28/12/2026), en jeu : « tout semble fonctionner correctement jusqu'à présent », à part les démos, encore désynchronisées : c'est attendu avant les étapes D.4 à D.6.

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.3 terminée.** Prochaine étape : D.4 (les monstres et les missiles).

### Étape D.4 — Les monstres et les missiles (28/12/2026)

**Vérifiée avant de coder** dans Kex, RE, Doom64EX et DZDoom, et à titre indicatif dans DOOM 64 CE et Unseen Evil (tableau dans les notes Kex, « Les monstres et les missiles, nombre par nombre »). La règle de Kex, réécrite à part et rejouée sur ses relevés, est juste pour les 11 458
mouvements de missiles, les 4 668 pas de monstres et les 189 041 mouvements de sang, de débris et de cadavres des quatre démos.

**Fait** :
- **`d64_fixed.cpp`** (nouveau) : nombres entiers et sinus de la D.3, table d'angles de Doom recalculée (2 049 valeurs égales à celles de Kex) ;
- **`d64_move.cpp`** : missiles, âmes en charge, cadavres, sang et monstres volants ; pas des monstres ; secteurs qui bougent pour toutes les choses, dans l'ordre des cases ; téléport des monstres ;
- **`d64_enemy.cpp`** : pas, angle vers la cible, départ des missiles, âmes, missiles guidés, feu et missiles de la Mother Demon, souffle des explosions, en entiers ;
- **poussée des dégâts** en entiers, avancée de la D.6 ;
- **oubli de la 4.3 réparé** : une fléchette laisse le sang de sa victime, ou une fumée et un bruit (son 84) là où elle touche. Ces tirages manquants décalaient tout le hasard de MAP32 ;
- **fléchettes dans l'ordre de la carte** : UZDoom les donnait dans l'ordre inverse (`D64_FindThings`, aussi pour les téléports, les fondus et les réveils) ;
- **feu de la Mother Demon** : disparaît sans tirer de nombre, comme dans Kex ;
- **sac à dos** haut de 16 au lieu de 26 ; missile vertical sans l'élan qu'UZDoom ajoute ; plus de décompte de l'image après un choc au sol.

**Les démos contre Kex**, premier mot qui diffère :

| Démo | Mots | Place exacte, avant | maintenant | Hasard, avant | maintenant |
|---|---|---|---|---|---|
| 1 | 2 004 | 404 | 718 | 22 | 610 |
| 2 | 1 265 | 406 | 405 | 264 | 264 |
| 3 | 2 089 | 1 077 | 1 077 | 1 050 | 1 050 |
| 4 | 3 155 | 291 | **jamais** | 182 | **jamais** |

**La quatrième démo est synchronisée du début à la fin** : hasard, place, angle et santé sont ceux de Kex jusqu'à la sortie de MAP32, avec ses 21 roquettes et ses 312 fléchettes. Les trois autres s'écartent à un coup de feu
qui ne touche pas exactement comme dans Kex : étape D.5.

**Vérifications** :
- nos relevés rejoués par la même règle : aucun mouvement faux dans nos quatre démos (7 577 tics) ;
- **touches au hasard** : 40 cartes, 22 322 tics ; puis un seul type de monstre par carte, réveillé, pour les seize types (Mother Demon, Cyberdemon et marines compris) sur trois cartes, 33 600 tics : 200 813 pas et 28 660 mouvements de missiles, tous justes ; seuls signalés :
  téléports, caméras de MAP33, et âmes touchées en pleine charge, poussées comme dans Kex ;
- **DOOM64RR** : 18 cartes, 10 653 tics, justes ; tous ses monstres réveillés sur 8 cartes : 70 778 pas justes, dont 53 sur des lignes que son auteur a retirées du BLOCKMAP et qu'UZDoom refusait (MAP14, MAP20) ;
- `d64_kexmoves 0` : quatre cartes, 900 tics, identiques au pixel à avant ;
- partie normale : missiles entre monstres du même type et d'autres types, roquette, sauvegarde et chargement en plein combat, les huit essais de la D.3, temps de calcul inchangé sur MAP52 de DOOM64RR.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR, sans erreur ni message nouveau. Strife, SVE, CE et Unseen Evil identiques au pixel ; Doom, Doom II, Heretic et Hexen : bruit habituel. Sélecteur et noms des mods OK.

**Pas essayé** : le jeu en réseau, prévu à l'étape 8.c.

**Test de l'utilisateur** (28/12/2026), en jeu : « Test OK ».

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.4 terminée.** Prochaine étape : D.5 (la vue des monstres et les tirs).

### Étape D.5 — La vue, les tirs, le bruit et « utiliser » (28/12/2026)

**Vérifiée avant de coder** dans Kex, RE, Doom64EX et DZDoom, et à titre indicatif dans DOOM 64 CE et Unseen Evil (tableau dans les notes Kex, « La vue, les tirs, le bruit et « utiliser », nombre par nombre »). La règle de Kex, réécrite à part et rejouée sur ses relevés, est juste pour les 8 709
regards des monstres, les 1 760 traces de sang et de fumée des 91 coups de feu, et les 13 pressions sur « utiliser » des quatre démos.

**Fait** :
- **`d64_blocks.cpp`** (nouveau) : cases et nœuds du WAD, trajet d'un vecteur ; repris de `d64_move.cpp`, qui s'en sert pour le glissement du joueur ;
- **`d64_shoot.cpp`** (nouveau) : vue des monstres (REJECT, NODES, SEGS), visée, tirs (repris de `d64_enemy.cpp`), bruit d'un tir, touche « utiliser » ;
- **chargement** : lignes de chaque sous-secteur du WAD ;
- **branchés dessus** : vue et souffle des explosions, zombies, sergents et marines, toutes les armes, visée des missiles du joueur, rayons du BFG, laser de l'Unmaker et ses morceaux, mur entre un Pain Elemental et son âme, `P_UseLines`, `FireWeapon` ;
- **poing et tronçonneuse** : le joueur se tourne avec les angles de Kex ;
- **plaques d'interrupteur** : hauteur comme Kex (elle suivait RE ; aucune carte du jeu ne change) ;
- `d64_kexmoves 0` rend tout ce que faisait UZDoom.

**Trouvé en codant, pas dans le plan** : dans Kex, le poing et la tronçonneuse du joueur ne frappent qu'à sa hauteur, 44 unités au-dessus de ses pieds ; sur la N64, ils visent un peu plus haut et plus bas. Kex fait foi. Un ennemi nettement plus bas ou plus haut que le joueur ne peut donc plus être frappé.

**Les démos contre Kex**, premier mot qui diffère :

| Démo | Mots | Place exacte, avant | maintenant | Hasard, avant | maintenant |
|---|---|---|---|---|---|
| 1 | 2 004 | 718 | **jamais** | 610 | **jamais** |
| 2 | 1 265 | 405 | **jamais** | 264 | **jamais** |
| 3 | 2 089 | 1 077 | **jamais** | 1 050 | **jamais** |
| 4 | 3 155 | jamais | jamais | jamais | jamais |

**Les quatre démos sont synchronisées jusqu'au dernier tic.** Pas seulement le joueur : à chaque tic, chaque monstre, missile, objet, goutte de sang et fumée a la place, la hauteur, la vitesse, la santé et l'état de Kex. Deux nombres du joueur diffèrent encore, sans effet : son compteur de cible
(90 dans Kex, 100 chez nous) et, une fois mort, l'angle de sa vue (démos 1, 2 et 3, dans les dernières secondes). C'est tout ce qui reste pour la D.6.

**Vérifications** :
- les quatre démos jouées à leur vitesse, avec l'image : même relevé que sans image, sauf le hasard des effets visuels (`M_Random`) dans la démo 4, qui ne compte pas pour la partie ;
- nos relevés rejoués par la même règle, avec des touches au hasard, toutes les armes et tous les monstres réveillés : 40 cartes et 8 cartes de DOOM64RR ; plus de 900 000 regards, 5 100 lasers, 930 coups de poing et de tronçonneuse, 750 coups d'armes à feu du joueur, 510 tirs de monstres, 270 missiles, 33 choses touchées par le
  souffle du BFG : tous justes ;
- « utiliser » : 146 lignes choisies et 3 700 pressions sans effet, comme la règle ; objet de mod qu'on peut utiliser : marche ;
- bruit : secteurs réveillés comparés à la règle dans trois cartes ; second tir sans changer de secteur : rien, même après une sauvegarde rechargée ;
- `d64_kexmoves 0` : quatre cartes, 900 tics, identiques au pixel à avant ;
- partie normale : sauvegardes et chargements en plein combat ; temps de calcul de MAP52 de DOOM64RR : pas plus long qu'avec `d64_kexmoves 0`.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR, sans erreur ni message nouveau ; quatre cartes de DOOM 64 (900 tics) identiques au pixel. Strife, SVE et Unseen Evil identiques ; Doom, Doom II, Heretic, Hexen et CE : bruit habituel. Sélecteur et noms des mods OK.

**Pas essayé** : le jeu en réseau, prévu à l'étape 8.c.

**Test de l'utilisateur** (28/12/2026), en jeu : « tout fonctionne correctement jusqu'à présent ».

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.5 terminée.** Prochaine étape : D.6 (le compteur de cible du joueur et l'angle de sa vue une fois mort).

### Étape D.6 — Le reste de la comparaison (28/12/2026)

**Vérifiée avant de coder** : tout ce que contiennent les relevés des quatre démos a été comparé avec Kex, et plus seulement les places et le hasard : hauteur des sols et plafonds, images, drapeaux et cibles des choses, yeux du joueur, arme et éclair à l'écran. Portes, ascenseurs, images et tics des
armes : aucun écart. Restaient trois écarts, invisibles en jeu, relus dans Kex, RE, Doom64EX et DZDoom, et à titre indicatif dans DOOM 64 CE et Unseen Evil (tableau dans les notes Kex, « Ce que la comparaison montrait encore »). Règle rejouée sur les relevés de Kex : 4 936 places de l'arme et 214 vues
du joueur mort, toutes justes ; 8 473 balancements sur 8 505, les autres étant suivis du recul d'une arme.

**Fait** :
- **balancement** de la vue et de l'arme en entiers, avec les sinus et les cosinus de `Doom64.kpf` (écart d'avant : 1 / 4 000 d'unité au plus) ; le réglage `movebob` marche toujours ;
- **vue du joueur mort** : 5° arrondis comme Kex, vers le tueur, avec la table d'angles (écart d'avant : 0,03° au plus) ;
- **compteur de cible** du joueur à 90 au lieu de 100 ;
- `d64_kexmoves 0` rend le balancement et la vue du mort d'avant.

**Les démos contre Kex** : **plus aucun écart**, du premier au dernier tic, dans les quatre démos : hasard, joueur vivant ou mort, chaque chose, sols et plafonds, yeux, arme. **Gardé d'UZDoom**, sans effet sur la partie : une fumée retient qui a tiré, pour les messages de mort des mods ; un joueur mort prend son
tueur pour cible ; son arme, déjà sous l'écran, est retirée. Kex, lui, garde en mémoire un moment ce qui vient de disparaître.

**Vérifications** : `movebob` à 0, 0,25 et 0,5 ; mort et renaissance, marche et course comme avant ; `d64_kexmoves 0` : quatre cartes, 900 tics, identiques au pixel.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur. MAP01, MAP02 et MAP05 (900 tics) identiques au pixel ; MAP12, où un monstre tue le joueur pendant l'essai, change de moins d'un pixel : c'est sa vue de mort, maintenant celle de Kex. Strife, SVE et Unseen Evil identiques ; Doom, Doom II,
Heretic, Hexen et CE : bruit habituel. Sélecteur et noms des mods OK.

**Test de l'utilisateur** (28/12/2026), en jeu : « tout semble fonctionner correctement pour moi jusqu'à présent », avec un bogue trouvé dans les démos, plus ancien que cette étape (la souris fait bouger la vue), corrigé à part, ci-dessous.

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés, après la correction de la souris. **D.6 terminée.** Prochaine étape : D.7 (les démos dans la boucle du titre).

### La souris bougeait la vue pendant une démo (bogue de l'utilisateur, 28/12/2026)

**Bogue trouvé par l'utilisateur** : pendant une démo, bouger la souris de gauche à droite tourne la vue. Ni la Nintendo 64 ni Kex ne le font.

**Cause** : UZDoom ajoute le mouvement de la souris à l'image sans attendre le tic suivant, sauf pendant ses propres démos ; il ne savait pas que les nôtres en étaient. La partie n'était pas touchée : les démos restaient synchronisées. En reproduisant le bogue, un second défaut est apparu, de même cause et
présent même sans toucher la souris : la vue d'une démo tournait par à-coups, 30 fois par seconde.

**Vérifié dans Kex** : il a la même idée qu'UZDoom (`g_pollinputbetweenframes`, `14013a760`), et la coupe pendant une démo ; le tic non plus ne lit ni touches, ni souris, ni stick. RE, Doom64EX et DZDoom : même résultat (tableau des démos, notes Kex). DOOM 64 CE et Unseen Evil n'ont pas de démo.

**Fait** : une démo de DOOM 64 compte comme une démo pour l'image (`P_NoInterpolation`, `r_utility.cpp`), et rien n'est retenu de la souris ni de la manette tant qu'elle dure (`G_AddViewAngle`, `G_AddViewPitch`, `g_game.cpp`).

**Vérifications** :
- mod de test qui remplit la même variable que la souris, démo 1, environ 400 images : avant, 406 images déplacées sur 406, et 33 tics de rotation sur 33 par à-coups ; après, 0 et 0 ;
- partie normale : la vue répond toujours tout de suite ; carte automatique déplacée avec « utiliser » tenu, comme avant ;
- les quatre démos : même relevé que celui de la D.6, octet pour octet, donc toujours aucun écart avec Kex ; démo 2 à sa vitesse, avec et sans mouvement : relevés identiques ;
- vraies touches pendant une démo : Ctrl ne fait rien, la flèche gauche ramène au titre.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; quatre cartes de DOOM 64 (900 tics) identiques au pixel. Unseen Evil et CE identiques ; Doom, Doom II, Heretic et Hexen : bruit habituel. Strife et SVE : le garde du départ n'est pas toujours au même pas de sa marche ; sur trois autres essais de
Strife, un est identique à avant. Sélecteur et noms des mods OK.

**Pas essayé par moi** : la vraie souris, que je ne bouge pas à la place de l'utilisateur, et la manette.

**Test de l'utilisateur** (28/12/2026), avec sa souris : « tout fonctionne correctement », la vue ne bouge plus pendant une démo.

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés.

### Étape D.7 — Les démos dans la boucle du titre (28/12/2026)

**Vérifiée avant de coder** : Kex (écrans, choix de la démo, fin d'une carte, joueur mort), vidéo de l'utilisateur du 25/12 (noirs mesurés), RE, Doom64EX, DZDoom, et à titre indicatif DOOM 64 CE et Unseen Evil (tableau dans les notes Kex, « La boucle du titre »).

**Trouvé en vérifiant** :
- **DOOM64RR se sert de cette boucle.** Sa MAP03 est une histoire filmée, faite pour venir après MAP33. Le joueur y meurt au premier tic, et la première touche de la démo fait repartir la carte : dans Kex, elle se joue alors seule jusqu'au bout. Chez nous, la démo s'arrêtait là ;
- **des réglages du joueur désynchronisent les démos** : compatibilité, monstres rapides, munitions infinies, gravité, « ne jamais changer d'arme ».

**Fait** :
- boucle de Kex : avertissements, MAP33, démos 1 à 3, la 4ᵉ si elle est débloquée, titre, puis de nouveau les démos après 30 secondes. START mène à la démo suivante par la fonte ; la sortie de la carte, au titre ; une touche, au titre par le fondu ;
- 26 tics de noir avant chaque démo, comme Kex ;
- joueur mort qui veut renaître : la carte repart seule, sans touches ni « Demo » ;
- réglages de la partie remis à leur valeur de départ pendant MAP33 et les démos, puis rendus ; ceux du joueur restent dans le fichier de configuration, même si le jeu est fermé en pleine démo ;
- menu « Development » : « Enable Hectic Demo » et « Test Demos » ;
- réglage `d64_titledemos` (1 : Kex ; 0 : MAP33 et titre seulement).

**Vérifications** :
- tours complets de la boucle, 4ᵉ démo bloquée puis débloquée, deux tours de suite : ordre de Kex, et chaque démo dans le même état que `d64_playdemo`, tous les 50 tics ; pareil avec les réglages changés avant la boucle ;
- les quatre démos : relevé égal à celui de la D.6 à chaque tic, donc toujours aucun écart avec Kex ;
- réglages rendus après la boucle, difficulté comprise ; jeu fermé pendant une démo : le fichier garde les réglages du joueur ;
- DOOM64RR : MAP33, histoire entière (5 261 tics), titre, 30 secondes, histoire de nouveau ;
- boucle filmée à vitesse réelle avec de courtes démos de test : 29 tics de noir entre deux démos, 41 avant le titre ; console laissée ouverte pendant les changements ; crédits, puis MAP33, puis démos ;
- vraie touche pendant une démo de la boucle : titre, puis démo 1 après l'attente ;
- menu « Development » : 14 lignes, comme Kex en montre à la fois dans la vidéo ; les deux lignes essayées au clavier ;
- `d64_titledemos 0`, `d64_titlemap 0`, `d64_wipe 0`, `-nointro`.

**Non-régression** : 40 cartes et 61 cartes de DOOM64RR sans erreur ; quatre cartes de DOOM 64 (900 tics) identiques au pixel. CE identique ; Doom, Doom II, Heretic, Hexen, Strife, SVE et Unseen Evil (32 pixels) : bruit habituel. Sélecteur et noms des mods OK.

**Pas essayé** : la manette ; la boucle entière à vitesse réelle avec les vraies démos (plus de 6 minutes), laissée au test de l'utilisateur.

**Test de l'utilisateur** (28/12/2026), en jeu : « tout semble fonctionner correctement jusqu'à présent ».

**Accord de l'utilisateur** (28/12/2026) : commit et envoi demandés. **D.7 terminée**, et avec elle les démos d'origine (D.1 à D.7). Prochaine étape : phase 8, à revérifier et à découper avant tout code.

### L'icône d'UCZDoom (29/12/2026)

**Demande de l'utilisateur**, avant la phase 8 : remplacer l'icône d'UZDoom, le « U », par la sienne, un « D » moitié gros pixels, moitié haute définition (610 × 1 278, fond transparent).

**Choix** : le « D » remplace aussi le « U » blanc de l'écran de chargement ; la fenêtre du sélecteur, qui n'avait pas d'icône, reçoit la sienne. La lettre vient du logo officiel de Doom : même risque que pour le logo
(Bethesda peut demander son retrait), dit à l'utilisateur dans le plan.

**Fait** :
- `src/win32/icon1.ico` : dix tailles, de 16 à 256, chacune réduite depuis l'original, couleurs pesées par leur transparence. La lettre est deux fois plus haute que large : elle reste entière, sans déformation, au milieu
  d'un carré vide.
- `wadsrc/static/graphics/bootlogo.png` : la même lettre, 192 × 400, sur fond noir. Elle sert à DOOM 64, Doom et Doom II ; Heretic, Hexen et Strife gardent leur propre écran.
- `LoadProgramIcon` (`libraries/ZWidget/src/window/win32/win32_display_window.cpp`) : UZDoom ne donne jamais d'icône à ses fenêtres ZWidget ; celles du sélecteur, des erreurs et du réseau prennent maintenant celle du programme.
- « À propos » et `README.md` : icône de Styd051, lettre du logo de Doom. L'icône d'UZDoom reste citée, car les fichiers Linux et macOS du dépôt s'en servent encore.
- À savoir : Ninja ne voit pas qu'une icône a changé ; il faut supprimer `build/src/CMakeFiles/zdoom.dir/win32/zdoom.rc.res` avant de compiler.

**Tests** :
- Compilation sans nouvel avertissement ; `modcheck` OK.
- Les dix tailles relues dans `uczdoom.exe` : égales au calcul, au point près. Pareil pour l'icône que Windows reçoit des fenêtres du sélecteur (thèmes sombre et clair), d'erreur et du jeu.
- Écran de chargement filmé : DOOM 64 en Vulkan et en OpenGL, Doom II ; Heretic montre bien le sien. Hexen et Strife : pas filmés.
- MAP01, 02, 05 et 12 (900 tics) et SVE identiques au pixel ; Doom, Doom II, Heretic, Hexen et Strife : bruit habituel. Sélecteur et noms des mods OK.

**Pas essayé** : la fenêtre d'attente du réseau ; l'affichage de Windows à plus de 100 %.

**Test de l'utilisateur** (29/12/2026) : « tout semble fonctionner correctement ».

**Accord de l'utilisateur** (29/12/2026) : commit et envoi demandés. Prochaine étape : phase 8, à revérifier et à découper avant tout code.

### Couleurs qui changeaient d'un coup (premier bogue de portage avant la phase 8, 29/12/2026)

**Décision de l'utilisateur** : avant la phase 8, corriger tous les bogues de portage trouvés en jouant, un à la fois.

**Son bogue** : dans MAP33, quand le logo DOOM descend, `Sector_CopyLightsAndInterpolate` (235) changeait les couleurs d'un coup au lieu de les changer peu à peu. Il a filmé la scène dans Kex et chez nous, et donné les macros
décompilées de la carte. Il demandait aussi de vérifier `Thing_Alert` (94).

**Cause** : erreur de l'étape 4.4. Les 42 secteurs de tag 13 partagent les mêmes entrées de la table des lumières, et le 235 lance un fondu par secteur et par couleur. Chez nous, le deuxième fondu d'une même entrée partait de la
couleur d'arrivée, déjà écrite par le premier. Kex garde trois couleurs par lumière (base, réglée, affichée), et tous les fondus partent de la couleur réglée. Nous n'en gardions qu'une. L'essai de la 4.4 avait un seul secteur par
couleur, et les relevés des démos ne contiennent pas les couleurs.

**Cartes touchées** [données] : 20 des 96 actions 235 du jeu (MAP04 : 12, MAP12, MAP18 : 2, MAP29 : 3, MAP31, MAP33), et 172 sur 237 dans 25 cartes de DOOM64RR.

**Correction** :
- `Doom64LightsSet` et `Doom64LightsShown` (`g_levellocals.h`), à côté de la base ; `D64_UpdateColors` calcule les deux, `D64_ApplyColors` les donne aux secteurs et aux murs (`d64_colors.cpp`) ;
- `DDoom64LightMorph` (`d64_lights.cpp`) part de la couleur réglée, écrit la couleur affichée, puis la couleur réglée à la fin ;
- la montée de lumière du début de carte passe avant les fondus, comme dans Kex.

**`Thing_Alert`** : fidèle à Kex, rien à corriger. Même code, mêmes 19 types réveillés dans la table de Kex. Dans les deux vidéos, les monstres sont aux mêmes endroits et tirent les mêmes coups jusqu'à la fin de la bataille,
26 secondes après l'action. Différence entre les moteurs : les cadavres, laissés par Kex, réveillés par la N64, ressuscités par Doom64EX ; il n'y en a pas dans ces scènes.

**Tests** :
- Toutes les actions 234 et 235 des 40 cartes, lancées une par une (64 différentes) : avant, 12 fausses dans les six cartes prévues ; après, aucune. MAP45 et MAP52 de DOOM64RR : 35 actions, aucune fausse. Couleurs finales égales à
  la règle de Kex, calculée à part depuis les données.
- Vraie macro de MAP33 : 138 couleurs de secteur, 64 tics, aucun écart avec la règle. Filmée et comparée à la vidéo de Kex : même changement tout du long, au même moment.
- Pendant la montée de lumière, avec la visière, avec le réglage de luminosité changé, sauvegarde puis chargement au milieu : le fondu suit la règle.
- `Thing_Alert` : image, durée, cible et seuil des 44 objets de MAP33 et des 48 de MAP28, relevés juste après l'action : égaux à la table d'états de Kex ; les objets sans état de réveil ne bougent pas.
- Les quatre démos : relevés identiques à ceux de la D.6 à chaque tic. MAP01, 02, 05 et 12 (900 tics) identiques au pixel. 40 cartes et 61 cartes de DOOM64RR sans erreur. Strife, SVE et Unseen Evil identiques ; Doom, Doom II,
  Heretic, Hexen et CE : bruit habituel. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (29/12/2026) : « tout semble fonctionner correctement », le logo change de couleur progressivement, comme dans Kex, sur la Nintendo 64 et dans Doom64EX.

**Accord de l'utilisateur** (29/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage qu'il trouvera ; la phase 8 attend son mot.

### Plafond qui écrase et ne remontait plus (deuxième bogue de portage avant la phase 8, 30/12/2026)

**Son bogue** : dans MAP02, chacun des quatre interrupteurs lance la macro 22, dont l'action 232 (`Ceiling_RaiseCrushFast(79)`) doit descendre le plafond, blesser le joueur, puis remonter. Chez nous, le plafond restait sur le joueur ;
`noclip` le libérait. Il a filmé la scène chez nous et dans Kex, et donné les macros décompilées de la carte.

**Cause** : erreur de l'étape D.4 (commit `c323af4`). Depuis, `P_ChangeSector` répond comme Kex : une chose qui n'a pas la place est signalée aussi quand le plafond monte. Mais nos mécanismes déplaçaient toujours leurs plans avec
`sector_t::MoveCeiling` d'UZDoom, qui annule chaque pas dès qu'une chose est signalée ; dans UZDoom, cela n'arrive jamais à un plafond qui monte. Kex ne regarde la réponse qu'au dernier pas. Les essais d'écraseurs dataient d'avant
la D.4, et aucune démo n'en contient.

**Cartes touchées** [données et relevés] : les écraseurs de 29 secteurs dans 7 cartes (MAP02 : 8, MAP05 : 6, MAP22 : 2, MAP23 : 3, MAP32 : 8, MAP34, MAP37) ; les 9 de MAP28 tuent d'un coup (special 666), donc rien ne les retenait.
DOOM64RR : 23 secteurs dans 8 cartes, sans compter MAP51.

**Trois autres écarts de la même fonction**, trouvés en la relisant et corrigés avec elle :
- dernier pas de la descente : Kex revient d'un pas et regarde la chose une seconde fois ; elle peut donc être blessée deux fois dans le même tic. Dans la vidéo de Kex, le joueur perd bien 15 points d'un côté et 10 de l'autre ;
- sol bloqué à son dernier pas : il était dit arrivé, donc un sol ou un ascenseur pouvait s'arrêter un pas trop tôt ;
- limite d'UZDoom qui empêche un sol de dépasser son plafond, et l'inverse : des macros de MAP06, 08, 21, 22, 23 et 29 finissaient à de mauvaises hauteurs (MAP06, macro 23 : deux sols à 256 au lieu de 384 ; MAP23, macro 1 : seize
  sols de 4 à 58 unités trop bas).
De plus, les séparations (214, 241) testaient la place entre les deux plans ; Kex bouge les deux, puis teste. Et `noclip` protégeait d'un écraseur ; pas dans Kex (la vidéo le montre : 65 à 25 points de vie en trois fois).

**Correction** : `DDoom64Mover::MoveFloorTo` et `MoveCeilingTo` suivent la règle de Kex (`14015cad0`), `DDoom64Split` et les portes aussi (`d64_movers.cpp`, `d64_doors.cpp`) ; `sector_t::MoveCeiling` ne retient plus un plafond qui
monte sur une carte DOOM 64, pour les actions d'UZDoom lancées par un mod ; `Grind` (`p_mobj.cpp`) ne protège plus un joueur `noclip` de DOOM 64. Les autres jeux ne changent pas.

**Tests** :
- Règle de Kex réécrite à part (hauteurs, dégâts, écraseurs voisins compris) et comparée à chaque tic, une chose sous chaque écraseur. Avant : juste jusqu'en bas, puis bloqué partout sauf MAP28. Après : les 38 secteurs identiques
  pendant environ 670 tics. DOOM64RR : 12 cartes sur 13 identiques ou, pour MAP52, hauteurs identiques et un coup d'écart sur des choses
  posées à cheval sur d'autres secteurs ; MAP47 : plafond trop bas pour bouger avec une chose dessous, comme le veut la règle ; MAP51 : pas essayée à part, seulement chargée.
- MAP02 : vrai interrupteur utilisé deux fois et filmé ; 3, 2, 2 ou 1 coups selon le tic de départ.
- Sol, plateforme, porte, ascenseur et ouverture en deux bloqués par une chose, puis libérés ; cadavre, objet lâché, tonneau, joueur tué ; `god` et `noclip` ; écraseur arrêté (57) puis relancé.
- Sauvegarde et chargement pendant que le plafond est sur le joueur (MAP02, MAP32) : la suite est la même, tic par tic.
- Macros aux hauteurs corrigées : six captures, aucune surface qui clignote ou manque.
- `d64_kexmoves 0` : le plafond remonte aussi ; le second coup du dernier pas n'y est pas, car UZDoom ne blesse pas quand un plafond recule.
- Quatre démos identiques aux relevés de la D.6 à chaque tic. MAP01, 02, 05 et 12 (900 tics) identiques au pixel. 40 cartes : mêmes objets ; 61 cartes de DOOM64RR sans erreur. SVE et Doom II `-fast` identiques ; Doom, Doom II, Heretic,
  Hexen, Strife, CE et Unseen Evil : bruit habituel. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (30/12/2026) : « tout semble fonctionner correctement » avec les actions d'écraseurs ; le bogue est corrigé, et il n'a pas remarqué d'autre bogue pour l'instant.

**Accord de l'utilisateur** (30/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage qu'il trouvera ; la phase 8 attend son mot.

### De la pierre visible derrière les vitres (troisième bogue de portage avant la phase 8, 30/12/2026)

**Son bogue** : dans MAP05 de DOOM64RR, on voyait une texture de pierre derrière les vitres `GLASS6`, au lieu de la pièce de l'autre côté. Il a filmé les mêmes endroits chez nous et dans Kex, et donné huit captures de Doom Builder 64 II
avec les lignes. Il a demandé de reproduire le bogue avant de le corriger : fait avec le programme d'avant, aux mêmes endroits.

**Cause** : une règle d'UZDoom, pas vue à l'étape 2.2. `GLASS6` est bien transparente. La vitre est la section haute d'un secteur très mince (2 unités d'épaisseur, 1 de haut), et la ligne opposée a de la pierre au milieu. Kex dessine
cette pierre du sol au plafond du secteur mince : 1 unité. UZDoom la dessinait jusqu'au plafond de la pièce voisine, 64 unités, et compte sur les plafonds pour cacher ce qui dépasse. Derrière une vitre, rien ne le cache.

**Deux autres défauts de la même règle**, trouvés en comparant les images et la fonction de Kex, et corrigés avec elle :
- le dégradé de couleur d'un mur est calculé à ses quatre coins : un milieu trop grand avait un dégradé étalé. 616 milieux de DOOM 64 (21 cartes) dépassaient, surtout des grilles ; leur partie en trop était cachée, mais leurs couleurs
  étaient un peu fausses en haut et en bas ;
- MAP37 de DOOM64RR : 40 grilles dont la section haute est `BLANK` avaient leur texture décalée (noté le 22/12/2026) ; dans Kex, le haut de ces grilles garde aussi la couleur du plafond arrière (46 milieux avec ceux de MAP19).

**Cartes touchées** [données] : DOOM64RR, 4 210 milieux dans 53 cartes, dont 629 visibles dans 17 cartes ; vitres de MAP02, 04, 05, 11, 12, 13, 14 et 52, clôtures de MAP50, murs de MAP60.

**Correction** : `D64_MiddleRange` (`d64_copies.cpp`), la règle de Kex (`1401854a0`), utilisée par `HWWall::DoMidTexture` sur les cartes DOOM 64 ; `D64_SetMiddleGradient` (`hw_walls.cpp`) ; `d64_line` affiche le bas et le haut du milieu.
Les autres jeux ne changent pas.

**Tests** :
- Règle de Kex réécrite à part et comparée à la nôtre pour tous les milieux : 1 736 sur 1 736 dans DOOM 64, 67 257 sur 67 257 dans DOOM64RR.
- MAP05 : dix vues avant et après, à côté de la vidéo de Kex ; Vulkan, OpenGL et GLES ; monstres devant et derrière les vitres ; secteur de la vitre levé de 80 unités, sauvegarde puis chargement ; textures copiées par l'action 219.
- MAP37 : le rouge du haut des grilles vaut 0,70 fois celui du bas ; calcul de Kex : 0,70 ; sans la règle : 0,17.
- Vues avant et après dans les 17 cartes de DOOM64RR et les 21 de DOOM 64 : seuls les milieux changent. Anciens endroits des grilles, des miroirs, des ciels et de l'écran-titre revus.
- Quatre démos identiques aux relevés de la D.6 à chaque tic. MAP01, 02 et 12 (900 tics) identiques au pixel, MAP05 à 9 pixels près (arrondi d'une texture dessinée moins haut). 40 cartes : mêmes objets ; 61 cartes de DOOM64RR sans erreur.
  SVE, CE et Unseen Evil identiques ; Doom, Doom II, Heretic, Hexen et Strife : bruit habituel. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (30/12/2026) : « Tout fonctionne correctement » ; les vitres de DOOM64RR sont transparentes chez nous, comme dans Kex.

**Accord de l'utilisateur** (30/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage qu'il trouvera ; la phase 8 attend son mot.

### Les monstres écrasés ne lançaient plus la macro 6 (quatrième bogue de portage avant la phase 8, 31/12/2026)

**Son bogue** : dans l'arène finale de MAP28, les trois interrupteurs à artefact ferment les trois portails sur 48 monstres de tag 14. À leur mort, la ligne 17 doit lancer la macro 6 : la Mother Demon arrive, sa cage et les marches se
lèvent. Chez nous, rien ne se passait, et la partie ne pouvait plus finir ainsi. Il a filmé la scène chez nous et dans Kex, et donné les macros décompilées de la carte.

**Cause** : erreur de l'étape 4.7. J'avais noté qu'UZDoom change un mort en tas de chair avant la fin de sa mort, et gardé cet écart en croyant qu'il ne changeait que l'image. Or le signal (`A_OnDeathTrigger`) part pendant l'animation de
mort, 15 à 85 tics après le coup selon le monstre, et un écraseur rapide atteint le corps après 12 à 34 tics. Kex (`1401555f0`), DOOM64-RE et Doom64EX attendent que le mort soit au repos. Se perdaient aussi : le cri, les trois âmes d'un Pain
Elemental, la mort du joueur. Un écraseur lent (action 25) laissait le temps de mourir ; il était déjà juste.

**Trouvé en testant la scène entière : la file des macros de Kex perd des signaux.** Pendant la macro du dernier portail, les signaux attendent dans une file de 4 places en anneau (`14015a450`, `140160cb0`, taille et masque relus dans
l'exécutable). Après exactement 4, 8, 12 ou 16 signaux, Kex la croit vide : tous sont perdus. Trois de nos essais, joués avec les mêmes délais, en donnaient 8, et la Mother Demon ne venait pas ; d'après ce code, Kex se bloquerait aussi, et la
Nintendo 64 de même (`p_macros.c` de DOOM64-RE). Aucune source trouvée sur le web n'en parle. **Choix de l'utilisateur** : protéger. Une file dont les 4 places sont prises compte comme pleine ; tous les autres cas restent ceux de Kex.

**Cartes touchées** [données et essais] : MAP28 ; dans MAP02, 23, 29, 34 et 37, seulement si un monstre qui doit lancer quelque chose passe sous un écraseur. MAP32 ne l'était pas : son écraseur ne part qu'après la mort des trois
Arachnotrons. DOOM64RR : 38 cartes ont des écraseurs et de tels monstres, dont MAP44 (la même arène), MAP45, 46 et 51.

**Correction** : `Grind` (`p_mobj.cpp`), sur une carte DOOM 64, laisse un mort finir sa mort ; `DDoom64Macros` (`d64_macros.cpp`) sait que sa file est pleine, aussi dans une sauvegarde. Les autres jeux ne changent pas.

**Tests** :
- Bogue reproduit avant, avec les vrais interrupteurs (les lignes 347, 348 et 413 ne sont que des modèles : la macro 1 copie leur action sur les lignes 387, 395 et 403) : 48 morts, 48 tas de chair, pas de macro 6.
- Après : la macro 6 part au tic où finit celle du troisième portail, dans 12 variantes (délais, ordre des interrupteurs) où le joueur tue ceux qui sortent (5 à 7 signaux), avec 8 et avec 16 signaux ; et à la mort du dernier, quand le joueur le tue
  plus tard. Sauvegarde et chargement pendant l'écrasement ou pendant que les signaux attendent : même suite.
- Délai entre le troisième interrupteur et les marches : 192 tics, soit 6,4 s ; environ 6,6 s dans la vidéo de Kex. Mother Demon tuée, fin de la carte et statistiques ; boucle de munitions `loop(9)` suivie jusqu'à son dixième passage.
- Règle de Kex rejouée à part avec sa table d'états : chaque image de la mort, tic du repos et tic du tas de chair, pour les 15 monstres, les trois bots, le joueur et le tonneau, sous un écraseur lent, un rapide et un 666 : 60 cas sur 60
  justes (23 sur 57 avant).
- MAP32 : les trois Arachnotrons lancent la macro 3 une fois. DOOM64RR : les huit signaux essayés partent (MAP44 : 48 monstres ; MAP45, 46, 51).
- Anciens tests des écraseurs : les secteurs des 8 cartes égaux à la règle de Kex à chaque tic ; DOOM64RR, 11 cartes sur 13, et les deux cas déjà connus de MAP47 et MAP52 ; hauteurs finales des macros identiques ; cas « bloqué puis libéré »
  identiques, sauf le joueur tué, qui joue maintenant sa mort.
- Quatre démos identiques aux relevés de la D.6 à chaque tic. MAP01, 02, 05 et 12 (900 tics) identiques au pixel. 40 cartes : mêmes objets ; 61 cartes de DOOM64RR sans erreur. Strife, CE et Unseen Evil identiques ; Doom, Doom II, Heretic,
  Hexen et SVE : bruit habituel. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (31/12/2026) : validé. La macro 6 part quand tous les monstres de tag 14 meurent sous les écraseurs, comme dans Kex.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage qu'il trouvera ; la phase 8 attend son mot.

### La caméra qui saute (cinquième bogue de portage avant la phase 8, 31/12/2026)
L'utilisateur a comparé l'écran-titre de DOOM64RR (MAP33) dans les deux moteurs, avec une vidéo de chacun. Au début, chez nous, la caméra monte d'un coup ; dans Kex, elle avance sans saut. Il a signalé en même temps une forme verte au loin : c'est le
sixième bogue, sans lien avec celui-ci.

**Cause** : erreur de l'étape 4.6b. La caméra vole de la hauteur 56 à 320, et son trajet passe dans une montagne haute de 500. Kex n'écrit que la place de la caméra : elle garde le sol de sa place de départ et traverse la montagne. Chez nous, `SetOrigin`
lui donnait le sol de sa nouvelle place, et elle y était posée au tic suivant : de 127 à 500 au 47ᵉ tic de la carte. UZDoom garde en plus toute vue 4 unités au-dessus du sol.

**Trouvé en comparant chaque vol à la règle de Kex** : dans huit cartes de DOOM64RR (MAP01, 03, 11, 21, 22, 24, 29 et 62), l'objet qui vole n'est pas une caméra, mais une armure, une clé, un lanceur de fléchettes ou un déclencheur. UZDoom mettait alors la vue
à mi-hauteur de l'objet, 8 unités trop haut. De plus, un joueur traversé par cet objet aurait pu le ramasser, et la vue aurait été perdue ; dans Kex, l'objet reste dans la case de sa place de départ. Le jeu d'origine n'a que des caméras.

**Correction** : `D64_PlaceCamera` (`d64_view.cpp`) garde le sol et le plafond de la place de départ, et sort l'objet des cases ; dans `R_SetupFrame` (`r_utility.cpp`), la vue d'un objet de DOOM 64 est à sa hauteur exacte, sans borne. Les autres jeux ne changent pas.

**Tests** :
- Bogue reproduit avant, aux mêmes tics que dans la vidéo ; après, mêmes images que Kex aux mêmes tics, avant et après l'endroit du saut.
- Les 19 vols de caméra (2 dans le jeu, 17 dans 10 cartes de DOOM64RR) comparés tic par tic à la règle de Kex, rejouée à part : place, angle et inclinaison justes, hauteur de la vue comprise. Dans MAP22, notre contrôle compte un tic faux : l'objet part d'un secteur fermé, et le
  contrôle simplifie ce premier tic.
- Sauvegarde et chargement pendant que la caméra est dans la montagne : 104 tics repris identiques. `d64_kexmoves 0` : pas de saut non plus. Joueur qui marche pendant que l'objet part de sa place (MAP01 de DOOM64RR) : le vol continue.
- Lancement normal jusqu'à l'écran-titre, pour le jeu et pour DOOM64RR.

**Test de l'utilisateur** (31/12/2026) : « tout semble fonctionn correctement » dans MAP33 de DOOM64RR ; la caméra ne saute plus.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés, avec le bogue suivant.

### Une forme verte au loin (sixième bogue de portage avant la phase 8, 31/12/2026)
Signalé avec le précédent : au loin, dans l'écran-titre de DOOM64RR (MAP33), une forme vert foncé chez nous, rien dans Kex.

**Ce que c'était** : ni un brouillard ni une texture, mais les montagnes à plus de 3 808 unités, entièrement peintes de la couleur du brouillard. Kex ne dessine rien au-delà de cette distance, la Nintendo 64 non plus : on y voit le ciel, noir dans cette carte.
Le vert vient de la façon dont Kex lit les couleurs : le mod écrit `0c 0 0`, sans doute pour un rouge sombre, et Kex lit `0`, `c`, `0`. Personne ne l'a vu dans Kex, car ce brouillard ne commence qu'à 3 806. Mesuré : (0, 23, 0) dans la vidéo, (0, 24, 0) calculé.

**Cause** : oubli de l'étape 5.2a. Mes notes disaient déjà que Kex ne dessine rien au-delà de 3 808 ; je n'avais repris que le brouillard, pas la limite.

**Preuve** : à 27 s de la vidéo, les deux caméras sont au même endroit. Les deux décors sont les mêmes, sauf la zone verte, noire dans Kex.

**Correction** : `D64_FarClip` (`hw_d64sky.cpp`) donne la limite à la vue, et un plan de coupe qui existait déjà pour les portails coupe à cette distance (`main.vp` ; `main.fp` en GLES). Les autres jeux n'ont pas de limite, comme avant.

**Tests** :
- Bogue reproduit avant ; après, plus de vert, et la même image que Kex aux mêmes tics.
- Quatre objets placés à 3 800, 3 807, 3 809 et 3 816 : les deux premiers se voient, pas les deux autres. Vue inclinée de 20° : la coupe suit la profondeur. Pareil avec Vulkan, OpenGL et GLES. Avec `r_distance_cull_type 2`, tout se voit.
- **Autres cartes** : 82 vues prises aux endroits d'où l'on voit le plus loin, dans 10 cartes du jeu et 26 de DOOM64RR, avant et après. Seule MAP33 de DOOM64RR change à l'œil (5 à 18 % de l'image) ; ailleurs, 0,3 % au plus, et rien dans le jeu
  (une vue de MAP13, tombée à l'intérieur d'un objet, ne compte pas).

**Non-régression des deux corrections** : quatre démos identiques aux relevés de la D.6 à chaque tic ; MAP01, 02, 05 et 12 (900 tics) identiques au pixel ; 40 cartes, mêmes objets ; 61 cartes de DOOM64RR sans erreur. Strife, CE et Unseen Evil identiques ; Doom, Doom II,
Heretic, Hexen et SVE : bruit habituel, mesuré avec trois passages du même programme. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (31/12/2026) : « tout semble fonctionn correctement » dans MAP33 de DOOM64RR ; plus de forme verte au loin.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage qu'il trouvera ; la phase 8 attend son mot.

### Le joueur bloqué dans la carte suivante (septième bogue de portage avant la phase 8, 31/12/2026)
L'utilisateur a joué MAP01 de DOOM64RR jusqu'au bout. Sa macro 1 bloque le joueur (`Player_Freeze`) pendant une scène de caméras, puis change de carte. Le texte du cluster 8 s'affiche, MAP02 commence, et chez nous le joueur ne peut plus bouger ; ses armes marchent. Dans
Kex, il bouge tout de suite. Une vidéo de chaque moteur le montre.

**Cause** : l'action est juste, c'est le changement de carte qui ne l'était pas. Oubli de l'étape 4.3. La macro demande 9 000 tics de blocage pour une scène d'environ 1 300 : il en reste environ 7 700, soit 4 min 17 s. Kex crée un nouvel objet pour le joueur à
chaque carte, et ce reste disparaît. UZDoom emmène le même objet d'une carte à l'autre, avec son blocage.

**Le même oubli touchait plus que ce blocage**, vu en relisant tout ce que Kex remet à neuf, puis vérifié en jeu avant de corriger :
- **Le tid du joueur** restait celui de sa première carte. Dans le jeu, les caméras de MAP07 (3 scènes) et de MAP08 (5) rendent la vue au joueur par ce tid : en venant de la carte d'avant, la vue restait sur la caméra. DOOM64RR : 14 cartes, dont MAP02.
- Pour la même raison, dans MAP23, un joueur mort une fois dans MAP07 empêchait la macro 22 de partir à la mort de ses Hell Knights ; dans MAP15, `Thing_Dissolve` effaçait le joueur lui-même.
- Le recul de l'arme, l'éclair vert du BFG et le compteur de cible passaient aussi à la carte suivante.
- **L'inverse** : la lumière de la visière, que nous coupions. Kex ne la remet à 0 que pour une nouvelle partie ou une mort : la carte suivante commence très claire. La Nintendo 64, elle, la coupe. On suit Kex.

**Correction** : `D64_PlayerArrives` (`d64_things.cpp`), appelée par `RemoveTravellingObjects` (`g_level.cpp`), rend le joueur comme neuf et lui donne le tid de son nouveau départ ; `Doom64Player.Travelled` arrête le recul et l'éclair, et garde la lumière de la visière. Les
autres jeux gardent la règle d'UZDoom.

**Tests** :
- Bogue reproduit avant, avec la scène entière : MAP01, le texte quitté avec une vraie touche, puis MAP02. Avant : 7 771 tics de blocage à l'arrivée, et pas un pas en 1 260 tics, touche « avancer » tenue. Après : plus de blocage, et le joueur marche dès l'arrivée jusqu'au mur d'en
  face (40 passages, plus 20 sans le texte).
- **Toutes les arrivées** : un joueur bloqué, blessé, avec du recul et l'éclair vert, emmené dans les 40 cartes puis dans les 61 de DOOM64RR. Avant : 96 arrivées fausses sur 96. Après : aucune ; tid du départ partout, et le joueur marche. Seules exceptions : MAP03 de DOOM64RR, l'histoire
  filmée où il est écrasé, et MAP35 (bogue suivant).
- Caméras de MAP07 et de MAP08 en venant de la carte d'avant, et macro 2 de MAP02 de DOOM64RR : la vue revient au joueur à la fin du blocage, comme en commençant dans la carte. MAP15 : `Thing_Dissolve` ne touche plus le joueur. MAP23 : la macro 22 part.
- Visière prise dans MAP02 : la lumière de MAP03 suit la règle de Kex à chaque tic (252, 248, 244 … puis 150 %). Sans visière, la montée depuis le noir ne change pas.
- `Player_Freeze` : 60 tics demandés, 60 tics sans commande ; même compte après une sauvegarde et un chargement au milieu ; une mort l'arrête ; un blocage demandé par la macro de départ de la nouvelle carte reste entier.

**Test complet des cinq autres jeux**, demandé par l'utilisateur. La référence est UZDoom d'origine, dans la version exacte dont nous partons (`8c5fe895cb`), compilé à part, hors du dépôt. Un petit programme de test joue la même chose dans les deux moteurs, avec le même hasard :
- **Chaque carte seule** : Doom 36, Doom II 32, Heretic 48, Hexen 46 et Strife 34, plus Deathkings 26 et la Veteran Edition 38, soit 260 cartes. Un joueur mené par le programme marche, saute, tire et change d'arme ; les monstres sont réveillés, les lignes à action déclenchées (sauf les
  sorties), puis tout est tué. À sept moments, empreinte de tous les objets, secteurs et lignes, et du joueur : 1 928 relevés, aucun écart, aucune erreur.
- **Les campagnes à la suite**, avec le même joueur et ses armes, aller et retour, dans les sept jeux et avec les trois classes de Hexen : 1 257 arrivées. Place, santé, armes, munitions, clés, blocage et tid à chaque arrivée, empreinte de la carte au départ : 1 411 relevés, aucun écart.
- **Une image de chaque carte** : les deux moteurs ne diffèrent pas plus entre eux que deux passages du même (textures animées).
- Le même test, avant la correction, donnait déjà zéro écart : nos changements pour DOOM 64 n'ont rien cassé dans ces jeux.

**Erreur de ma part pendant les tests** : un de mes programmes de test, modifié puis lancé sans contrôle, a ouvert une fenêtre d'erreur ZScript devant l'utilisateur. Rien à voir avec le moteur. Mes deux lanceurs refusent maintenant tout programme de test qui n'a pas passé le contrôle sans fenêtre.

**Test de l'utilisateur** (31/12/2026) : MAP01 de DOOM64RR jusqu'au bout, puis MAP02 : « le bug a été corrigé, je peux déplacer le joueur désormais ». Visière prise dans MAP02, puis sortie au plus vite : dans MAP03, sa lumière reste environ 2,5 secondes, puis l'éclairage redevient
normal, comme avec la règle de Kex.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés.

### La hauteur du départ (huitième bogue de portage avant la phase 8, 31/12/2026)
Trouvé en testant le précédent. Dans MAP35 de DOOM64RR, le joueur ne marchait pas, même en commençant par cette carte : il était 128 unités sous le sol. J'ai alors comparé la hauteur de tous les départs à la règle de Kex.

**Cause** : oubli de l'étape 2.3. Kex pose le joueur sur le sol du secteur, plus la hauteur (`z`) écrite dans le départ ; la Nintendo 64 et Doom64EX aussi. UZDoom ne regarde cette hauteur que si la carte le demande. De plus, il fait descendre un joueur dont la tête dépasse
un plafond voisin, « même dans le sol » : une règle écrite pour un départ d'exec.wad.

**Cartes touchées** [données et essais] : dans le jeu, MAP23, où le joueur doit tomber de 360 unités au départ, et MAP31, de 64. Dans DOOM64RR, MAP09, 14, 23, 30, 38 et 39 (chutes de 128 à 2 000 unités), MAP35 (coincé sous le sol) ; MAP45 et 56 sans effet visible.

**Correction** : `LoadDoom64Things` (`maploader/doom64.cpp`) demande la hauteur du départ. Les autres jeux ne changent pas.

**Tests** :
- Les 101 départs (40 cartes et 61 de DOOM64RR) comparés à la règle de Kex : place, angle et hauteur justes. Avant : 2 hauteurs fausses dans le jeu, 9 dans DOOM64RR. Quatre départs de DOOM64RR sont au-dessus de leur plafond : nous les ramenons dessous tout de suite, Kex au premier tic.
- Chutes de MAP23 et de MAP31 : même hauteur que la règle de Kex à chaque tic, sol touché aux tics 28 et 12 ; pareil en venant de MAP22.
- MAP35 : le joueur est sur le sol et sort en courant ; avant, il restait coincé même en courant. En marchant, il touche encore la porte fermée juste derrière lui : la règle de Kex donne la même chose.

**Non-régression des deux corrections** : test complet des cinq jeux refait avec le programme final, aucun écart avec UZDoom d'origine. Quatre démos identiques aux relevés de la D.6 à chaque tic ; MAP01, 02, 05 et 12 (900 tics) identiques au pixel ; 40 cartes, mêmes objets (7 834) ;
61 cartes de DOOM64RR sans nouveau message. Unseen Evil identique, CE : bruit habituel. Sélecteur et noms des mods OK ; compilation sans nouvel avertissement.

**Test de l'utilisateur** (31/12/2026) : le joueur tombe au départ de MAP23, « comme dans le moteur doom 64 original et le moteur doom 64 kex engine et le moteur doom 64 EX ». La règle, lue seulement dans le code jusque-là, est donc confirmée en jeu.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage trouvé en jouant ; la phase 8 attend son mot.

### La difficulté « Nightmare! » (demande de l'utilisateur, 31/12/2026)
L'utilisateur savait que Kex a une difficulté Nightmare dans son code, sans la proposer au menu, et l'a demandée dans le nôtre, juste sous « Watch Me Die! ».

**Trouvé dans Kex** : elle marche, mais seulement en lançant le jeu avec `-skill 5 -warp 1`. Kex l'appelle lui-même « Nightmare! », dans le nom des sauvegardes. Les cartes ont les objets de « Watch Me Die! », les munitions ramassées comptent double, et les monstres
attaquent de nouveau sans marcher d'abord. Ils ne sont ni plus rapides (c'est `-fast`), ni ressuscités. Son mot de passe est perdu : il ramène à « Be Gentle! ».

**Choix de l'utilisateur** (31/12/2026) : la difficulté exactement comme dans Kex ; le mot de passe la garde.

**Fait** : cinquième difficulté (`mapinfo/doom64.txt`), son nom (`language.txt`), attaques sans pause (`D64_AttacksAtOnce`, `d64_enemy.cpp`), une case libre du mot de passe (`d64_password.cpp`) : celle que la Team GEC a choisie dans DOOM64-RE. Tapé dans Kex ou sur la N64, un tel mot donne
« Watch Me Die! ». Aucun code partagé avec les autres jeux n'est touché.

**Tests** :
- **Attaques** : 17 sortes de monstres, chacune seule devant un joueur immobile, en « Watch Me Die! » et en « Nightmare! », avec et sans mode rapide. Les 6 966 décisions sont celles de la règle de Kex, écrite à part et rejouée avec les mêmes nombres au hasard. « Watch Me Die! » et le mode rapide :
  30 532 relevés identiques à ceux du programme d'avant. Avec des monstres blessés toutes les 3 secondes : 4 904 décisions de plus, dont 138 ripostes, toutes justes.
- **Dans de vraies cartes** : dix cartes, tous les monstres réveillés pendant 30 secondes : 584 attaques au lieu de 299, soit environ deux fois plus.
- **Cartes** : mêmes objets que « Watch Me Die! », un par un, dans les 40 cartes et les 61 de DOOM64RR (32 977 objets). Munitions : le double pour les 16 objets et armes. Dégâts reçus : normaux.
- **Menu** : cinq langues, trois formes d'écran, vraies touches (flèches, N), souris, les deux campagnes.
- **Elle reste la même** après la carte suivante, une mort, « Restart Level », « Warp To Level », une sauvegarde, une démo. `-skill 5 -warp 1` marche comme dans Kex, avec `-fast` aussi.
- **Mots de passe** : 4 500 comparés à un second calcul ; 20 000 de « Nightmare! » et des autres relus avec la règle de Kex : tous acceptés ; ceux de la Team GEC reconnus ; tapés dans le menu, ils lancent la bonne partie. Les deux mots des vidéos n'ont pas changé.
- **Non-régression** : quatre démos identiques à la D.6 à chaque tic ; MAP01, 02 et 05 (900 tics) identiques au pixel ; l'image de MAP12 change d'un passage à l'autre du même programme (son ciel), mais l'état du jeu est identique ; dix cartes en plein combat (600 tics, deux difficultés), même état avec les
  deux programmes ; 40 cartes, 61 de DOOM64RR ; Doom, Doom II, Heretic, Hexen, Strife, SVE, Unseen Evil, CE : écarts habituels ; sélecteur et noms des mods OK ; aucun nouvel avertissement.

**Erreurs de ma part** : les specs disaient que la difficulté cachée de Kex avait des monstres rapides qui réapparaissent ; c'est Doom64EX. Et mon premier calcul prenait les 15 pas de Doom au lieu des 7 de DOOM 64 : j'avais annoncé 2 à 4 fois plus de tirs ; c'est environ 2 fois.

**Test de l'utilisateur** (31/12/2026) : « tout semble fonctionne correctement », aucun bogue trouvé.

**Accord de l'utilisateur** (31/12/2026) : commit et envoi demandés. Suite : le prochain bogue de portage trouvé en jouant ; la phase 8 attend son mot.

### La vue un peu trop proche (neuvième bogue de portage avant la phase 8, 01/01/2027)
L'utilisateur a comparé le départ de MAP01 dans UCZDoom et dans Kex : chez nous, tout paraissait un tout petit peu plus proche. Son idée était la bonne : cela venait du champ de vision.

**Mesuré sur ses deux captures** : notre image était plus grande de 0,46 % en largeur et de 0,48 % en hauteur, autour du centre exact de l'écran. La place du joueur et les couleurs étaient les mêmes.

**Cause** : Kex voit 74° de haut en bas. Le 90 d'UZDoom se compte en largeur sur un écran 4:3 et fait 73,74° de haut en bas. À l'étape 2.4c, j'avais écrit que c'était la même chose. La réglette de
l'étape 6.6c était juste, sauf à 74, sa valeur de départ. D'après son code, la Nintendo 64 a l'angle que nous avions ; Doom64EX a celui de Kex.

**Trouvé en mesurant** : les caméras de DOOM 64 ignoraient le réglage du joueur ; un écran 5:4 montrait trop de hauteur ; une estimation d'UZDoom découvrait parfois des lignes de la carte automatique un peu
trop tôt. Corrigés ici. Le ciel et l'arme : entrée suivante.

**Fait** : `D64_FieldOfView` (`d64_view.cpp`) donne au réglage 90 la valeur exacte des 74° de Kex ; `D64_PictureAngle` donne le bord exact de l'image ; réglette accordée. Les réglages enregistrés ne changent pas.

**Tests** :
- **Contre la capture de Kex**, même vue en 1920 × 1080 : 0,001 % d'écart de taille, au lieu de 0,46 % et 0,51 % avec l'ancien programme. Vulkan, OpenGL et GLES.
- **Rien d'autre n'a bougé** : l'ancien programme réglé à 90,27 donne les mêmes pixels que le nouveau. Départ de 32 cartes sur 40 ; les 8 autres changent aussi d'un passage à l'autre du même programme (ciels
  animés, caméra de MAP33). MAP01, 02 et 05 après 900 tics.
- **Formes d'écran** : 4:3, 5:4, 16:9 et 21:9 montrent le même décor à la même taille.
- **Réglette** : 74 donne 90, 100 donne 115,4, 140 donne 149,3 ; à 100 et à 140, mêmes images qu'avant. Vraies touches, et retour à 90 par « Réinitialiser par défaut ».
- **Caméra de MAP01** avec le réglage à 100 : l'image rétrécit comme calculé (0,632) ; avant, elle ne changeait pas. Carte-titre et démo : même vue à 90 et à 120.
- **Carte automatique** : au départ des 40 cartes, seules 24 lignes changent, dans 5 cartes ; toutes sont au-delà de la limite de Kex. Vue tournée dans 16 directions, à 74 puis à 100, droite et
  penchée, dans six cartes : rien ne manque sur les bords de l'image.
- **Non-régression** : quatre démos identiques à la D.6 à chaque tic ; 40 cartes, 61 de DOOM64RR ; avec le même hasard, Doom, Doom II (et `-fast`), Heretic, Hexen et Strife identiques au pixel ; SVE et Unseen Evil
  aussi ; CE : bruit habituel. Sélecteur et noms des mods OK ; aucun nouvel avertissement.

**Test de l'utilisateur** (01/01/2027) : « tout semble fonctionne correctement », aucun bogue trouvé. Sa nouvelle capture du départ de MAP01, mesurée contre la sienne de Kex : 0,000 % d'écart de taille en largeur,
0,002 % en hauteur.

**Accord de l'utilisateur** (01/01/2027) : commit et envoi demandés.

### Le ciel et l'arme au pixel près (01/01/2027)
Trouvé en mesurant les deux captures du bogue précédent : dans Kex, le ciel était 2 pixels plus haut que chez nous, et l'arme 1 pixel plus à droite et plus bas.

**Cause** : Kex lit l'image du ciel à partir de 0,6 % de sa hauteur, et son shader recule d'un quart de point pour choisir les points de l'arme. Je ne l'avais pas vu pour le ciel à l'étape 5.1a ; pour l'arme, je
l'avais noté à l'étape 5.5 et laissé.

**Fait** : une constante dans `SkyPicture` (`hw_d64sky.cpp`) et un décalage dans `GetWeaponRect` (`hw_weapon.cpp`), sur les cartes DOOM 64 seulement.

**Tests** :
- **Contre la capture de Kex** : le ciel est à 0,03 pixel près, l'arme à 0 ; avec les deux corrections, 0,03 % des points restent très différents, au lieu de 2,4 % sur la capture de l'utilisateur.
- **Ciels** : étoiles et montagnes décalées comme calculé, à un dixième de pixel près. **Armes** : les dix, au repos et avec leurs éclairs, toutes décalées d'un pixel, sans vide en bas de l'écran.
- Après 900 tics de MAP01, 02 et 05, rien d'autre ne change que l'arme et le ciel. Non-régression : voir l'entrée précédente, faite avec le programme final.

**Écart restant** : le bord d'un objet tout proche est coupé net dans Kex, adouci chez nous.

**Test de l'utilisateur** (01/01/2027) : le même que pour l'entrée précédente. Sur sa nouvelle capture, l'arme est à 0 pixel de Kex et le ciel à moins d'un dixième ; 0,03 % des points restent très différents.

**Accord de l'utilisateur** (01/01/2027) : commit et envoi demandés. Suite : le prochain bogue de portage trouvé en jouant ; la phase 8 attend son mot.

### Un plafond flotte dans le ciel (dixième bogue de portage avant la phase 8, 01/01/2027)
Dans MAP17, l'utilisateur a vu une texture de plafond apparaître au loin dans le ciel, disparaître dès qu'il bougeait un peu, puis revenir. Kex, la Nintendo 64 et Doom64EX ne le font pas. Il a donné trois vidéos
(UCZDoom, Kex et Doom Builder 64 II).

**La forme** : 99 % de ses points tombent sur le plafond du secteur 22 (400 de haut), dans l'escalier du couloir nord, derrière le mur de la cour. Sa couleur est celle du brouillard de la carte.

**Cause** : Kex ne dessine que les morceaux de la carte que la vue atteint. UZDoom dessine le plafond entier dès qu'un seul de ses morceaux est atteint, et compte sur son ciel pour cacher ce qui dépasse. J'avais retiré ce ciel le
16/12/2026, pour qu'il ne coupe plus le décor (MAP01, 09 et 31), sans voir cette suite. Deux autres différences s'ajoutaient : UZDoom refaisait le découpage de la carte, et n'examinait pas la partie la plus proche.

**Fait** (cartes DOOM 64 seulement) :
- la carte est dessinée avec son propre découpage, celui du WAD (`LoadDoom64Nodes`) ;
- sols, plafonds, murs et objets : seulement ce que la vue atteint (`hw_bsp.cpp`, `hw_d64pieces.cpp`, `hw_walls.cpp`, `hw_sprites.cpp`) ;
- commande `d64_pieces`, qui écrit les morceaux atteints, pour comparer à la règle de Kex.

**Trouvé en codant** :
- au premier essai, MAP23 ne se chargeait plus et MAP02 plantait : les réparations qu'UZDoom fait après son propre découpage ne vont pas avec celui du WAD. Elles sont sautées ;
- des murs de 48 et 88 unités manquaient dans MAP23 et MAP31 : certains morceaux du WAD sont réduits à une ligne, avec un mur dessus. Ils sont gardés ;
- un secteur dont le sol dépasse le plafond était « fermé » d'office par UZDoom, et cachait la vue (DOOM64RR, MAP48 et 53). Kex ne le ferme pas ;
- la carte automatique d'UZDoom (`d64_automap 0`) remplissait l'écran de gris dans MAP35, à cause d'un morceau de moins de trois côtés. Corrigé ; celle de Kex n'était pas touchée.

**DOOM64RR y gagne des décors** : UZDoom ne dessine jamais une partie de carte séparée de celle du joueur. Chez nous, le château au loin de MAP25 (visible dès le départ), 26 et 27 manquait, comme des bâtiments de MAP02, 06, 19, 23, 31 et 40 et des
statues de MAP16 et 18. D'après la règle de Kex, ils doivent se voir ; ils se voient maintenant.

**Tests** :
- **Le bogue** : reproduit avec l'ancien programme aux deux places de la vidéo ; plus rien avec le nouveau, ni dans 41 vues de la cour. Le même bogue a été vu dans MAP37, au hasard d'une image : parti aussi.
- **`noclip`**, aux places de la vidéo de Kex : les mêmes morceaux que lui, le 765, puis les 764 et 765.
- **Règle de Kex**, rejouée à part : 10 000 vues au hasard des 40 cartes et 3 416 des 61 cartes de DOOM64RR, 3 034 405 bouts de murs, aucun écart.
- **Rien ne manque** : 400 places au hasard dans les 40 cartes, 288 vues tournantes, 48 vues lointaines, grilles, portes, interrupteurs, miroirs et vitres, avant et après. Seules changent les formes du bogue, et ce qui bouge tout seul
  (ciels, éclairs, monstres). Aucun point ouvert entre deux morceaux. OpenGL et GLES : 80 places chacun, pareil.
- **Objets** : monstres au bord du vide, derrière un mur bas, à moitié cachés par un coin (24 places), avec et sans ombres : comme avant.
- **Autres modes** : vues penchées ; marques et lumières sur des murs coupés ; découpage refait par UZDoom (`gennodes 1`) ; rendu logiciel (pareil, sauf au bord du vide, où il était déjà faux) ; les deux cartes automatiques ;
  sauvegardes de l'ancien programme et du nouveau.
- **Vitesse** : la même dans MAP36 et MAP37 (8 places, de 744 à 992 images par seconde) ; dans les trois plus grandes cartes de DOOM64RR (12 places), la même en général, et de 7 à 23 % de moins aux cinq endroits les plus chargés (au pire, 281 images par seconde
  au lieu de 306) : le découpage du WAD fait plus de bouts de murs.
- **Non-régression** : quatre démos identiques à la D.6 à chaque tic ; départ des 40 cartes, et MAP01, 02 et 05 après 900 tics ; 40 cartes : mêmes objets ; 61 de DOOM64RR sans erreur ; les 260 cartes des cinq autres jeux : 1 928 relevés identiques, et des images qui ne diffèrent
  pas plus entre les deux programmes qu'entre deux passages du même ; SVE identique au pixel ; Unseen Evil et CE : bruit habituel. Sélecteur et noms des mods OK ; aucun nouvel avertissement.

**Écart gardé, dit à l'utilisateur** : un monstre dont le centre est caché derrière un coin garde la partie qui dépasse ; Kex l'efface en entier.

**Erreur de ma part** : en retirant le ciel d'UZDoom le 16/12/2026, je n'avais pas cherché ce qu'il cachait d'autre. Quand une correction retire quelque chose d'UZDoom, il faut vérifier tout ce que cette chose cachait.

**Test de l'utilisateur** (01/01/2027) : dans MAP17, aux endroits où il apparaissait, le plafond ne flotte plus dans le ciel. Ses quatre captures (deux de chaque moteur) concordent : rien ne flotte dans MAP17 ; au départ de MAP25 de
DOOM64RR, la tour du château est aussi dans Kex, à la même place, et aucun de ses points n'est très différent. C'est la première preuve, dans Kex lui-même, que ces décors
retrouvés y sont : je ne les connaissais que par le calcul.

**Accord de l'utilisateur** (01/01/2027) : commit et envoi demandés. Suite : le prochain bogue de portage trouvé en jouant ; la phase 8 attend son mot.

### Mise à jour d'UZDoom après le dixième bogue (02/01/2027)

**Demande de l'utilisateur** : intégrer les 20 nouveaux commits d'UZDoom.

**Fait** : `trunk` avancé de `8c5fe895cb` à `356c0becec`, puis fusionné dans `doom64`, sans conflit. Une seule de nos lignes à adapter : UZDoom a retiré un paramètre d'une fonction appelée par notre reprise des réglages (`i_specialpaths.cpp`).

**Ce que la mise à jour apporte** :
- 11 commits sur les tirs et les trajets (`p_trace.cpp`, `p_maputl.cpp`) : sols 3D, liquides et portails mieux traités, plus d'informations pour les scripts ; un douzième règle les murs rendus transparents devant un objet (`r_dithertransparency`) ;
- un plantage possible évité dans les textures ;
- les projectiles des mods MBF21 décalés du bon côté ;
- les démos d'UZDoom mesurées par `-timedemo` marchent de nouveau. Celles enregistrées avant ne se relisent plus ; les quatre démos d'origine de DOOM 64 ne sont pas concernées ;
- des résolutions 3440 × 1440, 5120 × 2160 et 32:9 dans le menu.

**Deux défauts de cette mise à jour**, trouvés en la relisant et réparés chez nous, dans un commit à part :
- **Un trajet lancé pendant un autre.** UZDoom range les lignes et les objets traversés dans une seule liste, commune à tous les trajets. Depuis `6f3271970b`, un second trajet trie puis vide toute la liste, avec la partie du premier. UZDoom
  d'origine, mis à jour et compilé à part, le prouve : il s'arrête sur une erreur (`tarray.h`, « index <= Count ») dès que le joueur vise à travers deux pièces empilées, reliées par un portail, ou qu'un script lance un trajet pendant un autre.
  Derrière un portail de plafond, il peut aussi retrouver le mur d'avant au lieu du bon. Enfin, il écrit une valeur juste après la fin de la liste. Chaque trajet ne touche plus que sa partie (`p_maputl.cpp` et `.h`). Ces cas ne concernent
  que des mods : aucune carte de DOOM 64 n'a de portail.
- **Un texte manquant** : le titre « 32:9 » du menu des résolutions s'affichait sous son nom interne (`language.def`).

**Tests** (pour la première fois sur un bureau invisible : plus aucune fenêtre ne s'ouvre chez l'utilisateur) :
- **Trajets imbriqués** : deux pièces empilées, et 216 chemins dans MAP01 et MAP07 de Doom II, chacun avec un second trajet à chaque rencontre. L'UZDoom mis à jour s'arrête ; le nôtre donne les mêmes rencontres avec et sans second trajet, et
  trouve la cible à travers le portail, comme l'ancien UZDoom. Sans second trajet et sans portail, les deux moteurs mis à jour donnent la même chose. En DOOM 64 : pareil dans MAP01 et MAP07, et un objet de mod qui vise pendant qu'on l'utilise n'arrête
  plus le geste.
- **DOOM 64** : les quatre démos identiques à avant, à chaque tic ; 40 cartes et 61 de DOOM64RR sans erreur ; MAP01, 02 et 05 (900 tics) identiques au pixel, MAP12 : son ciel habituel ; OpenGL et GLES identiques aussi ; une sauvegarde
  d'avant donne la même image ; caméra hors de la carte avec les murs transparents, identique.
- **Les cinq autres jeux** : UZDoom d'origine, compilé à part avec les mêmes 20 commits, et le nôtre : 260 cartes, 1 928 relevés, puis 1 411 en campagne, aucune différence ; l'UZDoom d'avant donne encore les mêmes. Avec le même hasard, Doom, Doom II
  (et `-fast`), Heretic, Hexen et Strife sont identiques au pixel. SVE et Unseen Evil aussi ; CE : bruit habituel.
- Sélecteur et noms des mods OK ; aucun nouvel avertissement de compilation.

**Test de l'utilisateur** (02/01/2027) : « Test OK ».

**Accord de l'utilisateur** (02/01/2027) : deux commits (la mise à jour, puis la réparation) et envoi demandés. **Mise à jour terminée.** Suite : le prochain bogue de portage trouvé en jouant ; la phase 8 attend son mot.

## Bilan du portage (02/01/2027)

**Demande de l'utilisateur** : savoir ce qu'il reste à porter de DOOM 64, et si notre code a encore des bogues, des oublis ou des écarts par rapport au jeu d'origine (Nintendo 64), à Doom64EX et à Kex.

**Ce que j'ai comparé**, en lecture seule :
- les 989 fonctions de la partie « jeu » de Kex : 373 étudiées pendant le portage, les 616 autres passées en revue ;
- les tables de son programme : 131 objets et monstres, leurs 213 animations, les dix armes ;
- le code, côte à côte : attaques, déplacements, dégâts, objets ramassés, 98 actions de lignes, secteurs, macros, portes, sols, plafonds, plateformes, lumières, copies, caméras, séismes, laser, dessin des objets et de l'arme ;
- les cas rares, calculés dans les 40 cartes et les 61 de DOOM64RR.

**Limite** : pour les murs, les ciels, les menus et le son, je me suis appuyé sur les mesures des phases 5 à 7, sans tout relire.

**Ce qu'il reste à porter du jeu** : une seule chose, la vibration de la manette. Pour les mods, Kex lit aussi des archives `.kpf`, un dossier `mods/` et des fichiers `mapinfo.txt`, `skydefs.txt` et `animdefs.txt` (finitions). Jamais testé : une vraie
manette, le jeu à plusieurs, Windows réglé à plus de 100 %.

**Les écarts trouvés**. Presque tous ont la même origine : une règle d'UZDoom que nos objets reçoivent sans que je l'aie vu.
| N° | Quoi | Kex, N64 et Doom64EX | UCZDoom |
|---|---|---|---|
| 1 | Après la mort | la carte recommence avec les armes de départ | la dernière sauvegarde est rechargée, ou celle qu'UZDoom fait tout seul au début de chaque carte |
| 2 | Invincible sous un écraseur 666 (MAP28, MAP29) | le joueur survit | il meurt avec la sphère ou `god` ; « Invulnerable » de « Features » protégeait déjà |
| 3 | Munitions ramassées quand il n'y en a plus | arme choisie par une petite règle, seulement si une arme faible est en main | la « meilleure » arme d'UZDoom ; rien avec le sac à dos |
| 4 | Fin de l'invisibilité | l'arme clignote pendant les 2 dernières secondes | 2 secondes trop tôt |
| 5 | Mourir avec la visière, la combinaison ou la furie | l'effet reste jusqu'au nouveau départ | il s'arrête |
| 6 | Vibration de la manette (Kex seulement) | armes, blessure, chute, séisme | celles de Doom ; rien pour nos armes ni les séismes |
| 7 | Restes d'UZDoom et de Doom II | ni viseur, ni sang sur les murs, ni touche Pause, ni aide F1 | viseur et sang au départ ; Pause et F1 cherchent des images absentes |
| 8 | Très petits détails | repères invisibles de « Map Everything », explosion d'une âme perdue, brouillard de téléport en pleine vitesse, lignes au même secteur des deux côtés, angle des caméras | un peu différent |

**Fausses alertes levées** : boules du Baron et du Hell Knight (justes, noms inversés dans DOOM64-RE) ; réglages `snd_lowpass…` (jamais lus par Kex) ; poussée des sols défilants (la table de sinus est exacte à 0, 90, 180 et 270 degrés) ; objets dans une vue
penchée (Kex ne les tourne qu'autour de la verticale, comme nous) ; action 37 (même résultat dans toutes les cartes) ; plateformes 22, 66 et 67 bloquées (utilisées nulle part).

**Écarts voulus, gardés** : file des macros protégée et Nightmare! dans le mot de passe (choix de l'utilisateur) ; un interrupteur pressé juste avant un autre, qui reste enclenché dans Kex ; une porte 31 ou 118 utilisée des deux côtés, qui s'y ouvre deux fois plus
vite ; écrans d'UZDoom pour charger, sauvegarder, régler la manette et la vidéo ; messages de mort ; monstre à moitié caché par un coin ; bord adouci des objets tout proches ; écho refait avec OpenAL.

**Suite** : sept corrections, une à la fois, dans l'ordre : après la mort ; invincibilité ; munitions ; bonus à l'écran (n° 4 et 5) ; restes ; vibration ; détails. La phase 8 attend toujours le mot de l'utilisateur.

### Correction n° 1 du bilan — Après la mort, comme Kex (02/01/2027)

**L'écart** : après la mort, UZDoom recharge la dernière sauvegarde. Le plus souvent, c'est celle qu'il fait tout seul au début de chaque carte : le joueur retrouvait donc toutes ses armes. Dans Kex, sur la Nintendo 64 et dans Doom64EX, la carte
recommence avec le pistolet et 50 balles, et rien n'est jamais rechargé. Dans MAP01, sans sauvegarde, c'était déjà juste : c'est pour cela que je ne l'avais pas vu.

**Choix de l'utilisateur** (02/01/2027) : « Comme Kex ».

**Fait** :
- après la mort, la carte recommence du début, comme avec « Restart Level » (`D64_RestartsOnDeath` dans `d64_menus.cpp`, lue par `FLevelLocals::DoReborn`) ;
- réglage `d64_restartondeath` (1 : Kex ; 0 : UZDoom). Il prend la place de celui d'UZDoom dans « Toutes les options », « Options Annexes » : « Relancer le niveau comme une nouvelle partie après mort » ;
- les sauvegardes automatiques restent dans « Load Game ». Leur message, « Partie sauvegardée. », ne s'affiche plus au début de chaque carte : il va seulement dans la console. Une sauvegarde faite à la main l'affiche toujours.

**Tests** :
- **L'écart reproduit** avec l'ancien programme : 39 cartes sur 39, la sauvegarde est rechargée.
- **Après une mort, la carte est identique à une partie neuve** : joueur, armes, munitions, objets, monstres, secteurs et lignes, comparés à deux moments, dans les 39 cartes jouables du jeu et 57 des 61 de DOOM64RR. Les quatre autres ne peuvent pas
  être comparées : le joueur est invincible dans MAP01 et MAP62, il est écrasé dès le premier instant dans MAP03 (une histoire filmée), et MAP33 est l'écran-titre.
- **Situations** : mort après une sauvegarde à la main, après une sauvegarde rapide, après un chargement ; partie commencée par un mot de passe (pistolet ensuite, signes gardés dans le menu) ; les cinq difficultés ; mort pendant une caméra, pendant une
  macro et un blocage ; trois morts de suite ; carte suivante après une mort ; sans sauvegarde automatique ; « Restart Level ». Même fonte rouge qu'avant.
- **`d64_restartondeath 0`** : comme avant, message compris. **Doom II** : rien ne change, avec et sans son propre réglage.
- **Non-régression** : quatre démos identiques à chaque tic ; MAP01, 02, 05 et 12 après 900 tics, Doom, Doom II (et `-fast`), Heretic, Hexen, Strife et SVE identiques au pixel ; Unseen Evil et CE : bruit habituel. 40 cartes sans erreur ; sélecteur et noms des
  mods OK ; aucun nouvel avertissement.

**Test de l'utilisateur** (02/01/2027) : validé. En arrivant dans MAP02 avec les armes de MAP01, aucun message à l'écran, et la sauvegarde automatique est bien dans « Load Game ». Après sa mort, MAP02 recommence depuis le début, avec le pistolet seul, 50 munitions et
100 points de vie.

**Accord de l'utilisateur** (02/01/2027) : commit et envoi demandés. Suite : la correction n° 2 (invincibilité sous un écraseur 666).

### Correction n° 2 du bilan — Invincible sous un écraseur 666 (02/01/2027)

**L'écart** : les secteurs 666 tuent d'un coup tout ce que leur plafond ou leur sol coince (18 dans MAP28, 1 dans MAP29, 512 dans DOOM64RR). Chez nous, ils tuaient aussi un joueur protégé par la sphère d'invincibilité : je leur avais donné le
télé-écrasement d'UZDoom, que rien n'arrête. Dans Kex, sur la Nintendo 64 et dans Doom64EX, un joueur invincible ne subit rien, quel que soit le nombre de dégâts.

**Mes deux erreurs** :
- à l'étape 4.7, j'avais écrit dans les notes que ces secteurs tuaient « même invulnérable » : c'était faux, et le code suivait la note ;
- dans le bilan, j'ai dit à l'utilisateur que le joueur mourait même avec « Invulnerable » de « Features ». Vérifié en jeu : non, cette ligne protégeait déjà (`CF_GODMODE2`, étape 6.6b). L'écart concerne la sphère et la commande `god`.

**Fait** : `D64_Crunch` (`d64_mobj.cpp`) inflige 999 999, un de moins que le télé-écrasement d'UZDoom. Tout le reste meurt toujours d'un coup. Notes et spécifications corrigées.

**Tests** :
- **L'écart reproduit** avec l'ancien programme à quatre endroits : l'écraseur silencieux (141) et le plafond des portails (210, deux hauteurs) dans MAP28, la porte rapide (110) dans MAP29.
- **Joueur invincible**, avec la sphère, `god`, « Features », ou `god` et `noclip` : il garde ses 100 de santé, sans flash ni douleur. Le plafond silencieux passe à travers lui et continue ; celui d'un portail et la porte s'arrêtent à sa tête.
- **La sphère finit sous l'écraseur** : il meurt au tic suivant. **« Demigod Mode »** : 10 de santé, comme avant. **Sans protection**, avec ou sans armure : il meurt, comme avant.
- **Monstres et tonneau** : toutes les sortes, sous les écraseurs de MAP28 et MAP32, meurent comme avant et comme la règle de Kex. Scène finale de MAP28 : mêmes morts, même macro 6, même Mother Demon.
- **Mêmes cas ailleurs** : le télé-écrasement de Kex (10 000) ne vient que d'un joueur qui se téléporte ; seul, il ne peut donc pas toucher un joueur invincible.
- **Non-régression** : quatre démos identiques à chaque tic ; MAP01, 02 et 05 après 900 tics, Doom, Doom II (et `-fast`), Heretic, Hexen, Strife et SVE identiques au pixel ; MAP12, CE et Unseen Evil : bruit habituel. 40 cartes et 61 de DOOM64RR sans
  erreur ; sélecteur et noms des mods OK ; aucun nouvel avertissement.

**Test de l'utilisateur** (02/01/2027) : validé. Dans MAP28, sous l'écraseur qui tue d'un coup : avec la sphère d'invincibilité, le joueur n'est pas tué, et il meurt dès qu'elle s'arrête ; avec la commande `god`, il n'est pas tué non plus. Aucun
autre bogue trouvé pour l'instant.

**Accord de l'utilisateur** (02/01/2027) : commit et envoi demandés. **La correction n° 3 (arme choisie en ramassant des munitions) ne commence que sur son ordre.**
