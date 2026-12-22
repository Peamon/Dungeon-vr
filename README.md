# DungeonGenUnity — Générateur de donjons style Daggerfall

Génération procédurale **déterministe** de donjons sur le principe de *Daggerfall*
(1996) : graine fixe, grille 2D de placement, assemblage de blocs 3D, marche
aléatoire contrainte pour les couloirs, **taille maximale stricte**, et
**élévation à la Daggerfall** (niveaux de plancher reliés par des escaliers).

Le même concept est porté sur deux moteurs, avec un kit d’assets C++ dédié :

| Portage | Contenu |
|---|---|
| [`unity/`](unity/) | Projet **Unity 6.3** (URP 17) : générateur C#, builder, grottes, variations de salles, **VR Meta Quest** (OVRCameraRig + téléportation stick/pincement) |
| [`playcanvas/`](playcanvas/) | Portage **PlayCanvas** (web) : même algorithme en JavaScript fidèle au bit près, visionneuse 3D navigateur avec téléportation à la souris |
| [`asset_generation/`](asset_generation/) | Kit modulaire **C++17** : assets GLB, textures PNG procedurales, triplanar baké en UV et métadonnées de ports pour l’assemblage |

## Aperçus

Simulation de référence (graine 1996, 10 salles, 3 grottes) :

| | |
|---|---|
| ![Grille seed 1996](docs/previews/apres_grottes.png) | ![Rendu 3D](docs/previews/rendu_3d.png) |
| Grille + grottes (salles jaunes, portes magenta, escaliers orange, entrée verte, sortie rouge) | Rendu 3D : paliers en gradins reliés par des escaliers |

### Kit d’assets C++

| Couloir droit | Salle 4 × 4 |
|---|---|
| ![Couloir droit](docs/previews/asset_generation/corridor_straight.png) | ![Salle 4 × 4](docs/previews/asset_generation/room_4x4.png) |
| Grotte 6 × 6 (vue extérieure) | Boyau de mine |
| ![Grotte 6 × 6 en vue extérieure](docs/previews/asset_generation/cave_6x6.png) | ![Boyau de mine](docs/previews/asset_generation/mine_shaft.png) |

Les treize GLB et les textures sont versionnés dans [`asset_generation/generated/`](asset_generation/generated/).
Voir les [aperçus et téléchargements du kit](asset_generation/README.md).

### Grotte en 360°

![Huit vues intérieures de la grotte à 45° d’intervalle](docs/previews/asset_generation/cave_6x6_360_contact.png)

## Algorithmique (commun aux deux portages)

- **Graine** → `System.Random(seed)` (portage `NetRandom` bit-à-bit en JS).
- **Entrée** au centre, marche *drunkard* en zigzag orthogonaux, salles 4–8 au
  bout des couloirs, portes posées aux jonctions couloir/salle (XOR
  horizontal/vertical), **sortie** = centroïde de la salle la plus éloignée.
- **Élévation** : chaque cellule porte un niveau de plancher (0–3, 2 m par
  niveau) ; le couloir change de niveau entre segments (25 %) via des cellules
  d'escalier à 4 marches ; murs à ressaut entre paliers.
- **Grottes** : par *midpoint displacement* radial (16 angles), reliées par
  couloir en L, au niveau de leur ancre.
- **Variations de salles** : hauteur de plafond 4–6, piliers (~60 % des grandes
  salles), lumière ponctuelle (~65 %) — flux RNG séparé (`seed ^ 0x5EED`).

## Validation

- `playcanvas/` : `npm test` (ou `node test/test.js`) — plusieurs graines,
  connectivité entrée→sortie, bornes des niveaux, repli des escaliers,
  déterminisme, et **régression exacte** contre la simulation de référence
  (seed 1996 : 13 salles, 114 couloir, 48 portes, 10 escaliers, sortie (53, 58)).
- `asset_generation/` : `ctest --test-dir /tmp/dungeon-asset-build --output-on-failure`
  après compilation CMake — déterminisme, triplanar, ports, niveaux et structure GLB/PNG.

## Licence / assets

Les assets CC0 éventuels sont téléchargeables via le menu éditeur Unity
(`unity/Assets/DungeonGenerator/Editor/DungeonAssetDownloader.cs`).
