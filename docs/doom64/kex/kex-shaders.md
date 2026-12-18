# Shaders de DOOM 64 Kex (`Doom64.kpf`, dossier `progs`)

`Doom64.kpf` contient le **code source des shaders** du moteur Kex. Contrairement à l'exécutable
(propriétaire), ces sources sont sous **GPL v2 ou ultérieure** : leurs algorithmes peuvent être
portés dans UZDoom-64 (GPL v3), avec attribution (voir [../legal/provenance.md](../legal/provenance.md)).
Les fichiers ne sont pas copiés dans le dépôt : ils sont décrits ici, et UZDoom-64 en écrit ses
propres adaptations dans le GLSL d'UZDoom.

Toutes les informations de ce document viennent de la lecture des fichiers **[données]**, sauf la
section « Choix du shader dans Kex » **[Ghidra]**.

## Fichiers et licences

38 fichiers : 36 sources texte et 2 binaires.

| Fichiers | Rôle | Licence (en-têtes) |
|---|---|---|
| `doomSceneMain.shader` | rendu du monde : murs, sols, plafonds, sprites | GPL v2+, Samuel Villarreal (2015-2019) |
| `doomSceneFilter.shader`, `doomSceneNoFilter.shader` | variantes du précédent : `#define USE_FILTERING 1` puis inclusion, ou inclusion seule | idem |
| `doomSimpleNoAlpha.shader` | image opaque × couleur (images plein écran) | GPL v2+, Samuel Villarreal (2016-2017) |
| `doomDisplayTexArray.shader` | affichage d'une page de textures (débogage) | idem |
| `common.inc`, `common_glsl.inc`, `common_hlsl.inc` | macros du dialecte Kex, traduites en GLSL ou HLSL | GPL v2+, Samuel Villarreal |
| `globals_structs.inc`, `globals_vertex.inc`, `globals_fragment.inc` | variables communes : matrices, taille de la vue, `uZNear`, `uZFar`… | GPL v2+, Samuel Villarreal et Night Dive Studios |
| FXAA, SMAA, SAO, flous (bilatéral, simple, de mouvement), profondeur, vélocité, `colorPicker`, `distanceField`, `bnetDisplayGrayscale`, `yuvMovieDisplay`, `default`, `deinterleave`, `copyDepthMip` | effets génériques du moteur Kex | GPL v2+, Samuel Villarreal, souvent avec Night Dive Studios ; `sao.shader` porte en plus la licence BSD de NVIDIA (algorithme SAO de McGuire et Mara) |
| `dxShaders.bin` (332 376 o), `vkShaders.bin` (394 408 o) | les mêmes shaders, compilés pour DirectX et Vulkan (SPIR-V) | aucun en-tête ; non utilisés |

Les 36 sources portent toutes la mention « either version 2 of the License, or (at your option) any
later version ». Seuls les cinq fichiers `doom*` et les `.inc` concernent Doom 64 ; le reste sert aux
effets génériques de Kex, inutiles pour UZDoom-64, qui a les siens.

## Le dialecte des shaders Kex

Les shaders ne sont pas écrits directement en GLSL : ils utilisent des macros (`begin_input`,
`def_var_out`, `shader_main`, `inVar`, `loadArray`…) que `common_glsl.inc` ou `common_hlsl.inc`
traduisent selon la plateforme (par exemple `loadArray` → `texelFetch` sur un tableau de textures).
`common.inc` prévoit aussi une variante PS4 (`__ORBIS__`). Les `.bin` sont les versions précompilées.

## `doomSceneMain` : rendu du monde

### Données transmises par sommet

| Attribut | Contenu |
|---|---|
| 0 | position (vec3) |
| 1 | coordonnées de texture (vec2) |
| 2 | couleur du sommet RGBA (couleur de secteur, alpha de l'objet) |
| 3 | position de la texture dans sa page, en texels |
| 4 | dimensions de la texture : `largeur << 16 \| hauteur` |
| 5 | options : bit 0 = miroir en Y, bit 1 = miroir en X, bits 3 à 10 = luminosité du secteur (0-255) |
| 6 | flash d'écran (RGB) ; l'alpha porte le numéro de page (`page / 255`) |

### Textures rangées en pages

Kex range toutes les textures, texel après texel, dans des **pages de 1024 × 1024** d'un tableau de
textures. Le texel `(x, y)` d'une texture `l × h` placée à la position `p` est à l'index linéaire
`p + (y mod h) × l + (x mod l)`, soit `(index mod 1024, index / 1024)` dans sa page. La répétition est
donc calculée par le shader, et les texels sont lus un par un (`texelFetch`), sans le filtrage de la
carte graphique.

### Répétition et miroirs

Pour chaque axe, avec `flip` = 0 ou 1 (attribut 5) :
`uv += ((1 − |fract(uv / 2) × 2 − 1|) − uv) × flip`.
Avec `flip = 1`, la coordonnée devient une dent de scie symétrique 0 → 1 → 0 de période 2 : c'est une
répétition en miroir, équivalente à `GL_MIRRORED_REPEAT`. La même formule est appliquée à chacun des
texels voisins lus par le filtre.

### Filtre 3 points de la N64 (`USE_FILTERING = 1`)

1. Point de départ : `uv − 0,75 texel` avec le filtre (un quart de texel de plus que le décalage
   habituel d'un filtre bilinéaire, d'après le commentaire, pour éviter des joints) ; `uv − 0,25 texel`
   sans filtre.
2. Lecture de quatre texels : `P00` au point de départ, `P10` un texel à droite, `P01` un texel plus
   bas, `P11` en diagonale.
3. `fx`, `fy` = parties fractionnaires de la position en texels (pour une coordonnée négative,
   `1 +` la fraction négative).
4. Interpolation sur un **triangle de trois texels**, comme le RDP de la N64 :
   - si `fx + fy < 1` : `P00 + fx × (P10 − P00) + fy × (P01 − P00)` ;
   - sinon : `P11 + (1 − fx) × (P01 − P11) + (1 − fy) × (P10 − P11)`.

Une variante bilinéaire, plus rapide, est présente dans le source mais désactivée (`#if 1`).

### Couleur, flash et brouillard

Dans l'ordre :
1. `c.rgb = texel.rgb + luminosité / 255` ;
2. `c = c × couleur_du_sommet` (RGB et alpha) ;
3. `c.rgb += flash.rgb` (flash additif) ;
4. brouillard : `profondeur = −z_vue / uZFar` (profondeur linéaire plane, normalisée, pas une distance
   radiale), `f = smoothstep(uFogNear, uFogFar, profondeur)`, `c = mix(c, couleur_brouillard, f)` ;
5. l'alpha écrit est celui d'avant le brouillard.

Le shader ne rejette aucun pixel : l'exécutable dessine la scène avec le mélange `SRC_ALPHA`,
`ONE_MINUS_SRC_ALPHA`, sans test ni écriture de profondeur (`1400530d0`, étape 5.6). Dans
UZDoom-64, les sprites des cartes Doom 64 sont mélangés de la même façon (`d64_spriteblend`), et les
grilles aussi depuis la correction avant la phase 6 (`d64_maskblend`).

Le shader ne sature pas `texel + luminosité` avant la multiplication : une somme supérieure à 1 reste
possible jusqu'à l'écriture finale. RE décrit une saturation à cette étape (voir
[../specs.md](../specs.md) § 12) : écart à vérifier par comparaison de captures (étape 2.4).

`uFogColor`, `uFogNear` et `uFogFar` sont dans le bloc de constantes `PostProcess_DoomFog`
(registre 15), rempli par l'exécutable (structure enregistrée par les fonctions `14018b0a0` et
`14018b260`). La couleur vient de la clé `fogcolor` des SKYDEFS. **Kex** [Ghidra] (`14018a830`, vu
à l'analyse de la phase 5) : `uFogNear = 2f / ((1000 − f) × (1000 + f))` et
`uFogFar = min(10 × uFogNear, 1)`, avec `f` = `fogfactor` (985 sans ciel) et `uZFar` = 3808. Pour 985,
le brouillard va de 252 à 2 520 unités (détail dans [kex-notes.md](kex-notes.md), « Ciels, brouillard
et effets »). Rappel : `smoothstep(a, b, x) = t² × (3 − 2t)` avec `t = clamp((x − a) / (b − a), 0, 1)`.

**Portage (étape 5.2a)** : mode de brouillard `-4` du shader principal (`main.fp`, OpenGL et Vulkan ;
`DEF_FOG_D64` pour GLES), réglé par `FRenderState::SetD64Fog` (`mFogEnabled` = 3) : `uFogDensity`
porte `uFogNear`, `uFogFar = min(10 × uFogNear, 1)` est calculé dans le shader, la profondeur est
`pixelpos.w / 3808` et le mélange va vers `uFogColor` après la lumière.

**Portage (étape 5.2b)** : le flash (étape 3 du shader) est une couleur par dessin, `uD64Flash`
(`FRenderState::SetD64Flash`, à la place d'un bloc de remplissage de `StreamData`), ajoutée à
`frag.rgb` après la lumière et avant le brouillard, comme `final.rgb += out_flash.rgb`. Elle vaut 0
pour tout ce qui n'est pas la scène d'une carte Doom 64 (ciel, 2D). Le mode de brouillard `-5`
(`DEF_FOG_D64` 2 pour GLES) donne en option la courbe du brouillard de la N64 (DOOM64-RE), qui
n'est pas dans Kex.

Avec `HAS_MRT`, le shader écrit aussi la profondeur et la vélocité de chaque pixel (pour le flou de
mouvement de Kex) ; sans intérêt pour UZDoom-64.

## Autres shaders de Doom 64

- `doomSimpleNoAlpha` : texture (niveau de mipmap 0) × couleur, alpha forcé à 1 (images plein écran).
- `doomDisplayTexArray` : affiche une page du tableau de textures (débogage).

## Choix du shader dans Kex [Ghidra]

| Variable | Défaut | Rôle |
|---|---|---|
| `r_filtering` | **1** | « If disabled, then nearest filtering will be used » ; option de menu `m_filtering` (« Filtrage : ») |
| `st_hudlinearfilter` | 0 | « Applies linear filter to HUD graphics » |

`r_filtering` est enregistrée en `140032e20` ; `progs/doomSceneFilter` et `progs/doomSceneNoFilter`
sont chargés en `140032580` et `140032660`, `progs/doomSimpleNoAlpha` en `140033950`. Le rappel de
la variable, `140187f30`, choisit le shader de la scène (vérifié à l'étape 5.5). L'arme est toujours
dessinée avec `doomSceneNoFilter` (`140191d20`). **Par défaut, Kex dessine donc le monde avec le
filtre 3 points de la N64**, l'arme et le HUD sans filtrage.

## Compatibilité avec UZDoom

**Les shaders de Kex ne peuvent pas être chargés tels quels dans UZDoom** :
- leur dialecte à macros n'est pas du GLSL d'UZDoom ;
- ils attendent les données préparées par Kex (pages de textures, informations par sommet) alors
  qu'UZDoom lie une texture par surface et passe couleurs et luminosité dans ses propres variables
  (`uObjectColor`, `uObjectColor2`, `uAddColor`…) ;
- les `.bin` sont compilés pour l'organisation interne de Kex (et UZDoom n'a pas de rendu DirectX).

**Leurs algorithmes se portent dans le shader principal d'UZDoom** :
`wadsrc/static/shaders/glsl/main.fp`, compilé par UZDoom pour OpenGL et pour Vulkan. Le rendu GLES a
sa propre copie (`wadsrc/static/shaders_gles/glsl/main.fp`), qui peut tourner en GLSL ES 1.00
(GLES 2, sans `texelFetch` ni entiers) : chaque effet y est ajouté à part, en version simplifiée si
nécessaire.

| Effet Kex | État dans UZDoom | Portage (étape) |
|---|---|---|
| Couleur (étapes 1-2) | déjà présente dans `getTexel()` : `texel.rgb += uAddColor.rgb`, puis `× uObjectColor` ou dégradé vers `uObjectColor2` | réglages Doom 64 seulement (2.4) |
| Flash additif (étape 3) | absent : les flashs d'UZDoom sont un voile sur tout l'écran | nouvelle variable du shader (5) |
| Brouillard Kex | brouillard exponentiel seulement (`exp2(uFogDensity × distance)`) ; profondeur plane déjà disponible (`pixelpos.w`) | mode Doom 64 : `smoothstep` de Kex par défaut, courbe N64 de RE en option (5) |
| Miroirs | aucun échantillonneur en miroir | **fait (2.6b)** : formule de Kex dans `getTexel` (`mirrorTexCoord`, bits `TEXF_MirrorS` / `TEXF_MirrorT` de `uTextureMode`, variantes GLES par `DEF_TEXTURE_FLAGS`), murs Doom 64 seulement |
| Filtre 3 points | filtres classiques (net, bilinéaire, trilinéaire…) | **fait (5.5)** : `d64Filter3Point` dans `getTexel` (bit `TEXF_D64Filter`, réglage `d64_filtering`), quatre texels lus en leur centre au niveau 0 (`textureSize`, `textureLod`) avec l'échantillonneur d'UZDoom pour la répétition, miroir de Kex sur chaque texel, texel transparent lu noir ; murs, sols, plafonds et sprites des cartes Doom 64, pas l'arme ; GLES en GLSL 1.00 : pas de filtre |

## Comparaison avec DZDoom

DZDoom (2018) n'utilise pas les shaders de Kex (2020) et n'a pas de shaders séparés pour PSX Doom ou
Doom 64 : il modifie `main.fp`, `main.vp` et `func_brightmap.fp` de GZDoom 1.9.1 (réglages `[GEC]`) :
- `uLight64` : luminosité du secteur ajoutée à la texture (comme Kex) ;
- `uBlendMode` : flashs mélangés (PSX) ou additifs (Doom 64, avec un mode pour l'arme) ;
- `uFadeLinear` : brouillard Doom 64 **approché** (FogNear 985 écrit en dur), ni la courbe N64 ni
  celle de Kex ;
- `uSoftLightPsx`, `uSetLightMode`, `uPsxBrightLevel`, `uPalLightLevels` : éclairage de PSX Doom ;
- `uPsxColor` : couleurs réduites à 15 bits comme sur PlayStation (`gl_psxcolor`) ;
- `uWrapS`, `uWrapT` : miroir des brightmaps, avec la même formule que Kex ; les murs utilisent
  `GL_MIRRORED_REPEAT` (`gl_walls_draw.cpp`).

Pour les cartes graphiques sans shaders, DZDoom a un second chemin en OpenGL à pipeline fixe
(`gl_combiners.cpp` : `glTexEnv` avec addition, brouillard linéaire d'OpenGL). Il n'a **pas de filtre
3 points**. Tous les rendus d'UZDoom passent par des shaders (OpenGL, Vulkan, GLES) : ce chemin ne
sert pas.
Les shaders modifiés de DZDoom n'ont pas d'en-tête de licence : seules leurs idées sont reprises.

## Points ouverts

- Saturation de `texel + luminosité` : Kex (pas de saturation) ou RE (saturation) ? (étape 2.4).
- Filtrage par défaut en mode Doom 64 : activé comme Kex (choix de l'utilisateur, étape 5.5,
  réglage `d64_filtering`).
- Mélange des grilles (milieux masqués, sections et sols à trous) : écarté à l'étape 5.6, fait
  par la correction avant la phase 6 après la comparaison de captures de l'utilisateur
  (`d64_maskblend`, activé par défaut).
