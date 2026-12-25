# Outils Doom 64 (UCZDoom)

Scripts Python (bibliothèque standard uniquement) utilisés pour préparer le support de DOOM 64.
Ils lisent les données de l'utilisateur sans rien copier dans le dépôt : **ne pas commiter les
rapports générés à partir de `DOOM64.WAD`**. Lancer Python avec `-I` (mode isolé).

| Script | Rôle | Sortie |
|---|---|---|
| `d64wad.py` | module commun : lecture des WAD, des cartes Doom 64 (WAD imbriqués, MACROS…) et hachage des textures | — |
| `inventory.py` | inventaire de ce qu'utilisent les 40 cartes : types d'objets, specials de ligne et de secteur, macros, flags, textures | rapport Markdown (+ JSON) |
| `gen_palette.py` | génère une palette `PLAYPAL` (14 × 768) et une `COLORMAP` (34 × 256) neutres, propres au projet ; référence de la palette que le moteur construit lui-même en mode Doom 64 depuis l'étape 1.2 (la COLORMAP n'est utile qu'aux outils externes) | `playpal.lmp`, `colormap.lmp` |
| `ex_info_to_zscript.py` | convertit les tables d'objets et d'états de Doom64EX (`info.cc`) en brouillon ZScript, et liste les fonctions d'action absentes d'UZDoom | `doom64_actors_draft.zs`, `doomednums_draft.txt`, `report.txt` |

## Exemples

```
python -I tools/doom64/inventory.py "D:\UZDOOM64\DOOM64 Kex Engine\DOOM64.WAD" -o inventaire.md --json inventaire.json
python -I tools/doom64/gen_palette.py sortie_palette
python -I tools/doom64/ex_info_to_zscript.py "D:\UZDOOM64\Doom64EX-master\src\engine\common\info.cc" sortie_zs --uzdoom-zscript wadsrc/static/zscript
```

## Résultats de référence (étape 0.5, DOOM64.WAD Kex)

- Inventaire : 40 cartes, 105 types d'objets, options d'objets `0x03EF`, 37 specials de ligne
  directs, 56 macros appelées, flags de ligne `0xC7FFFFFF`, 17 specials de secteur, flags de secteur
  `0xFFFF`, 473 textures utilisées, aucun hachage inconnu.
- Palette : 256 couleurs uniques (index 0 noir, 215 blanc), COLORMAP niveau 0 = identité, niveau 33
  entièrement noir ; sortie identique d'une exécution à l'autre.
- Conversion Doom64EX : 797 états, 131 types d'objets, 107 DoomEdNums ; 19 fonctions d'action propres
  à Doom 64 à créer dans UZDoom (phase 3).
