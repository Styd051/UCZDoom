# UCZDoom — documentation du support DOOM 64

Objectif du projet : ajouter à UZDoom le support natif de **DOOM 64**, en chargeant directement le
`DOOM64.WAD` du remaster Kex (Nightdive, 2020), avec un rendu et un gameplay fidèles à Kex/N64 et les
options modernes d'UZDoom en plus. Le travail se fait sur la branche `doom64`.

UCZDoom veut dire « Ultimate Console ZDoom ». Le projet s'appelait UZDoom-64 jusqu'au 25/12/2026 : le journal garde
l'ancien nom pour le passé. « UZDoom » désigne le moteur de base.

## Installation : les fichiers du jeu

UCZDoom ne fournit aucune donnée du jeu. Comme le moteur Kex, il a besoin des trois fichiers de
la version de DOOM 64 vendue par Nightdive (Steam, GOG ou autre boutique PC), **dans un même
dossier** :

| Fichier | Rôle |
|---|---|
| `DOOM64.WAD` | cartes, textures, sprites, sons, musiques (MIDI), définitions |
| `Doom64.kpf` | textes du jeu en cinq langues (et ressources de l'interface Kex) |
| `DOOMSND.DLS` | banque d'instruments de la musique |

S'il en manque un, le jeu refuse de démarrer et indique le fichier manquant.

**Où UCZDoom cherche** : les installations Steam (dossier « Doom 64 ») et GOG (produit
1456611261) sont trouvées automatiquement. Pour une autre boutique, ou pour une copie, il suffit
de mettre les trois fichiers dans un des dossiers de recherche du moteur (par exemple à côté de
`uczdoom.exe`) ou d'ajouter leur dossier sous `[IWADSearch.Directories]` dans `uczdoom.ini`, puis de
choisir « DOOM 64 (Kex) » dans le sélecteur (ou de lancer `uczdoom -iwad <dossier>/DOOM64.WAD`).

**Sons** : les sons de `DOOM64.WAD` sont des fichiers WAV, décodés par la bibliothèque libsndfile
(`sndfile.dll` sous Windows), livrée avec les versions officielles d'UZDoom. Pour une compilation
locale, copier `bin/sndfile.dll` de l'archive `libsndfile-1.2.2-win64.zip` (publication officielle
de libsndfile, celle de la CI d'UZDoom) à côté de `uczdoom.exe`, comme `soft_oal.dll` (OpenAL Soft).
Sans elle, le jeu tourne mais reste muet.

## Documents

| Document | Contenu |
|---|---|
| [journal.md](journal.md) | Journal du projet, étape par étape (ce qui a été fait, testé, validé) |
| [specs.md](specs.md) | Spécifications techniques de Doom 64 : formats de carte, specials, macros, rendu, objets, audio |
| [analyses.md](analyses.md) | Analyses des moteurs (UZDoom, Doom64EX, DOOM64-RE, DZDoom) et des données Kex |
| [kex/kex-notes.md](kex/kex-notes.md) | Notes de comportement tirées de l'analyse Ghidra de `DOOM64_x64.exe` |
| [kex/kex-shaders.md](kex/kex-shaders.md) | Shaders de Kex (`Doom64.kpf`, GPL v2+) : couleur, brouillard, filtre 3 points, miroirs ; compatibilité avec UZDoom ; comparaison avec DZDoom |
| [legal/provenance.md](legal/provenance.md) | Provenance et licences de tout code ou algorithme repris |

## Règles du projet

- **Aucune donnée du jeu dans le dépôt** : `DOOM64.WAD`, `Doom64.kpf` et `DOOMSND.DLS` sont lus à
  l'exécution depuis l'installation de l'utilisateur.
- **Aucun code de Kex** : l'exécutable est analysé pour en décrire le comportement, jamais copié.
  Exception : les sources des shaders de `Doom64.kpf` sont sous GPL v2+ ; leurs algorithmes peuvent
  être portés, avec attribution.
- **Licences** : seul du code compatible GPLv3 entre dans UCZDoom (voir `legal/provenance.md`).
- **Méthode** : une petite étape à la fois. Le moteur est compilé puis testé après chaque
  modification (lancement automatique, test de l'utilisateur, non-régression sur Doom, Doom II,
  Heretic, Hexen et Strife), et rien n'avance sans validation.
- **Mises à jour d'UZDoom** : entre deux étapes, `trunk` ← `upstream/trunk` en avance rapide, puis
  fusion de `trunk` dans `doom64`, suivie de la recompilation et des tests.

## Légende de fiabilité (utilisée dans `specs.md`)

| Marque | Signification |
|---|---|
| **[données]** | vérifié directement dans `DOOM64.WAD` / `Doom64.kpf` (Kex) |
| **[Ghidra]** | vérifié dans `DOOM64_x64.exe` (voir `kex/kex-notes.md`) |
| **[RE]** / **[EX]** | d'après le code de DOOM64-RE / Doom64EX ; à revérifier au moment d'implémenter |
