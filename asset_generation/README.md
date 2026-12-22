# Génération d’assets 3D C++

Bibliothèque C++17 sans dépendance externe pour générer un kit modulaire de donjon
compatible avec l’algorithme Daggerfall du portage `playcanvas/`.

Les assets sont exportés en **GLB 2.0**, avec des textures PNG procedurales embarquées.
Le triplanar est baké en UV par triangle : chaque face utilise la projection sur son axe
dominant, ce qui reste lisible par PlayCanvas et les chargeurs glTF standards.

## Compilation

```bash
cmake -S asset_generation -B /tmp/dungeon-asset-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/dungeon-asset-build -j
ctest --test-dir /tmp/dungeon-asset-build --output-on-failure
```

## Génération

```bash
/tmp/dungeon-asset-build/dungeon_asset_generator \
  --output asset_generation/generated \
  --seed 1996 \
  --texture-size 256
```

Le dossier de sortie contient :

- un `.glb` par module ;
- `manifest.json` avec les footprints, ports, niveaux et conventions de placement ;
- `textures/rock.png`, `floor.png`, `wood.png` et `stairs.png`.

## Modules générés

| Asset | Footprint | Ports initiaux |
|---|---:|---|
| `corridor_straight` | 1 × 1 | nord, sud |
| `corridor_corner` | 1 × 1 | nord, est |
| `corridor_t` | 1 × 1 | nord, est, ouest |
| `corridor_cross` | 1 × 1 | les quatre directions |
| `cave_corridor_straight` | 1 × 4 | nord, sud |
| `cave_corridor_corner` | 3 × 3 | nord, est |
| `cave_corridor_t` | 3 × 3 | nord, est, ouest |
| `cave_corridor_cross` | 3 × 3 | les quatre directions |
| `cave_corridor_straight_2x1` | 1 × 2 | nord, sud |
| `cave_corridor_straight_3x1` | 1 × 3 | nord, sud |
| `room_4x4` | 4 × 4 | les quatre directions |
| `room_6x6_pillared` | 6 × 6 | les quatre directions |
| `cave_6x6` | 6 × 6 | nord, sud |
| `mine_shaft` | 1 × 1 | nord, sud |
| `stairs_up` | 1 × 1 | nord bas, sud haut |

La grotte est une cavité ellipsoïdale irrégulière avec deux galeries elliptiques
vers les ports.
Elle est générée par **champ de distance signé et marching tetrahedra**, avec des
vertices partagés, des unions adoucies et du bruit cohérent 3D jusqu’aux ouvertures.
Le générateur vérifie automatiquement qu’il n’y a ni arêtes non manifold, ni triangles
dégénérés, ni orientation incohérente ; seules les ouvertures des ports sont frontières.
Les modules `cave_corridor_*` s'étendent sur plusieurs cellules (2 à 4 pour les
droits, 3 × 3 pour les jonctions). Ils utilisent le même générateur SDF avec un
bruit multi-échelles. Les ports logiques de référence restent de 3,2 × 3,2 m pour
l’assemblage, mais leur contour maillé est arrondi et irrégulier ; les parois non
connectées restent fermées.
Le boyau de mine reprend un couloir rocheux avec des charpentes en bois.

## Aperçus du kit généré

Le dossier `generated/` contient le kit complet généré avec la graine 1996 et des
textures de 256 × 256 pixels. Les aperçus ci-dessous sont des rendus PNG texturés en vue intérieure.

| Module | Aperçu | GLB |
|---|---|---|
| Couloir droit | ![Couloir droit](../docs/previews/asset_generation/corridor_straight.png) | [Télécharger](generated/corridor_straight.glb) |
| Couloir en angle | ![Couloir en angle](../docs/previews/asset_generation/corridor_corner.png) | [Télécharger](generated/corridor_corner.glb) |
| Couloir en T | ![Couloir en T](../docs/previews/asset_generation/corridor_t.png) | [Télécharger](generated/corridor_t.glb) |
| Couloir en croix | ![Couloir en croix](../docs/previews/asset_generation/corridor_cross.png) | [Télécharger](generated/corridor_cross.glb) |
| Couloir cave droit (4 cellules) | ![Couloir cave droit](../docs/previews/asset_generation/cave_corridor_straight.png) | [Télécharger](generated/cave_corridor_straight.glb) |
| Couloir cave en angle (3 × 3) | ![Couloir cave en angle](../docs/previews/asset_generation/cave_corridor_corner.png) | [Télécharger](generated/cave_corridor_corner.glb) |
| Couloir cave en T (3 × 3) | ![Couloir cave en T](../docs/previews/asset_generation/cave_corridor_t.png) | [Télécharger](generated/cave_corridor_t.glb) |
| Couloir cave en croix (3 × 3) | ![Couloir cave en croix](../docs/previews/asset_generation/cave_corridor_cross.png) | [Télécharger](generated/cave_corridor_cross.glb) |
| Couloir cave droit (2 cellules) | ![Couloir cave droit 2 cellules](../docs/previews/asset_generation/cave_corridor_straight_2x1.png) | [Télécharger](generated/cave_corridor_straight_2x1.glb) |
| Couloir cave droit (3 cellules) | ![Couloir cave droit 3 cellules](../docs/previews/asset_generation/cave_corridor_straight_3x1.png) | [Télécharger](generated/cave_corridor_straight_3x1.glb) |
| Salle 4 × 4 | ![Salle 4 × 4](../docs/previews/asset_generation/room_4x4.png) | [Télécharger](generated/room_4x4.glb) |
| Salle 6 × 6 avec piliers | ![Salle 6 × 6 avec piliers](../docs/previews/asset_generation/room_6x6_pillared.png) | [Télécharger](generated/room_6x6_pillared.glb) |
| Grotte 6 × 6 (vue extérieure) | ![Grotte 6 × 6 en vue extérieure](../docs/previews/asset_generation/cave_6x6.png) | [Télécharger](generated/cave_6x6.glb) |
| Grotte 6 × 6 (intérieur) | ![Grotte 6 × 6 en vue intérieure](../docs/previews/asset_generation/cave_6x6_interior.png) | [Télécharger](generated/cave_6x6.glb) |
| Boyau de mine | ![Boyau de mine](../docs/previews/asset_generation/mine_shaft.png) | [Télécharger](generated/mine_shaft.glb) |
| Escalier | ![Escalier](../docs/previews/asset_generation/stairs_up.png) | [Télécharger](generated/stairs_up.glb) |

## Vues à 360° de l’intérieur

Huit vues intérieures générées à **45° d’intervalle** depuis le centre de la grotte.

![Planche contact des huit vues à 360°](../docs/previews/asset_generation/cave_6x6_360_contact.png)

| 0° | 45° | 90° | 135° |
|---|---|---|---|
| ![Vue 0°](../docs/previews/asset_generation/cave_6x6_view_000.png) | ![Vue 45°](../docs/previews/asset_generation/cave_6x6_view_045.png) | ![Vue 90°](../docs/previews/asset_generation/cave_6x6_view_090.png) | ![Vue 135°](../docs/previews/asset_generation/cave_6x6_view_135.png) |
| 180° | 225° | 270° | 315° |
| ![Vue 180°](../docs/previews/asset_generation/cave_6x6_view_180.png) | ![Vue 225°](../docs/previews/asset_generation/cave_6x6_view_225.png) | ![Vue 270°](../docs/previews/asset_generation/cave_6x6_view_270.png) | ![Vue 315°](../docs/previews/asset_generation/cave_6x6_view_315.png) |

## Conventions PlayCanvas

Ces valeurs reprennent `playcanvas/js/builder.js` :

- une cellule fait **4 m** ;
- le centre d’une cellule de grille `(x, y)` est `(x * 4, level * 2, y * 4)` ;
- l’axe grille `x` correspond à `+X`, l’axe grille `y` à `+Z`, et `+Y` est vertical ;
- le sol fini est à `y = 0` dans le repère local d’un asset ;
- un niveau vaut **2 m** ;
- les murs font **0,5 m** d’épaisseur ;
- les planchers et plafonds font **1 m** d’épaisseur ;
- les ports logiques font **3,2 m × 3,2 m** de référence ; leur contour rocheux
  peut varier autour de cette enveloppe ;
- les rotations d’assemblage sont de **0°, 90°, 180° et 270°** autour de `+Y`.

L’origine d’un asset est le centre de son footprint au niveau du plancher bas.
`min_cell_offset` dans le manifeste donne la cellule minimale relative à cette origine.
Pour les footprints pairs, `edge_cell` et `position` garantissent que le port est aligné
sur le centre d’une cellule plutôt que sur le milieu d’une arête entre deux cellules.

Pour `stairs_up`, le port `north` est au niveau 0 et le port `south` au niveau 1.
Les quatre marches montent vers `+Z` ; faire tourner l’asset fait également tourner
ses ports et son sens de montage.

## Assemblage de type Daggerfall

Le manifeste expose pour chaque port :

- `grid_delta` : déplacement de grille attendu vers le voisin ;
- `outer_normal` : normale locale sortante ;
- `position` : point de seuil local ;
- `level_offset` : différence de niveau entre les deux paliers ;
- `edge_cell` : index de la cellule du bord utilisée pour le port.

Un assembleur peut tourner les ports de 90° autour de `Y`, apparier deux ports opposés
ayant le même `grid_delta` inversé et le même niveau monde, puis positionner l’origine
du bloc à mi-distance des deux centres de cellules. Les dimensions et les seuils restent
ainsi compatibles avec le builder PlayCanvas actuel.

## Tests

```bash
ctest --test-dir /tmp/dungeon-asset-build --output-on-failure
```

Les tests couvrent le déterminisme du bruit, la tuilage des textures, les projections
triplanaires, les footprints, les ports, les niveaux d’escalier, les contours organiques
et la structure GLB/PNG. La topologie des grottes est également validée sur
plusieurs graines.
