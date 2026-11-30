# DungeonGenUnity — Générateur de donjons style Daggerfall

Génération procédurale **déterministe** de donjons dans Unity, sur le même principe que
*Daggerfall* (1996) : graine fixe, assemblage de blocs, marche aléatoire contrainte pour les
couloirs, et **taille maximale stricte**.

> **Compatibilité** : projet configuré pour **Unity 6.3** (6000.3) avec URP 17.x.

## Principe (hérité de Daggerfall)

| Étape Daggerfall | Ici |
|---|---|
| Graine dérivée de l'ID du donjon → layout reproductible | `seed` (int) → `System.Random(seed)` |
| Marche "drunkard" en zigzag orthogonaux pour les couloirs | `DungeonGenerator.WalkCorridor` |
| Bibliothèque de blocs RDB (salles, cryptes, grottes) assemblés | `CellType` + `DungeonBuilder` (primitives, remplaçable par des prefabs) |
| Vérification de connexion vers l'objectif de quête | `FindFurthestRoomCenter` → point de sortie garanti |
| Taille limitée par le format | `maxSize x maxSize` cellules, jamais dépassée |

## Installation

1. Ouvre le projet avec **Unity 6.3** (6000.3.x), ou copie le dossier `Assets/DungeonGenerator`
   dans un projet Unity 6 existant.
2. Dans une scène, crée un GameObject vide et ajoute le composant **DungeonSpawner**.

## Utilisation

- **Via l'Inspector** (script `DungeonSpawnerEditor`) : bouton *Générer le donjon*,
  *Nouvelle graine + Générer*, et un **aperçu 2D** de la grille (salles en jaune,
  couloirs en gris, portes en magenta, entrée verte, sortie rouge).
- **Via le code** :

```csharp
var gen = new DungeonGen.DungeonGenerator(maxSize: 64, seed: 1996);
var grid = gen.Generate(targetRooms: 10, caveRooms: 3);
var builder = new DungeonGen.DungeonBuilder(grid, cellSize: 4, wallHeight: 4, variations: true);
var dungeon = builder.Build();
```

## Aperçus

Simulation sandbox de l'algorithme (portage Python fidèle, graine 1996,
`targetRooms: 10`, `maxSize: 64`) :

| | |
|---|---|
| ![Grille seed 1996](../docs/previews/apres_grottes.png) | ![Rendu 3D](../docs/previews/rendu_3d.png) |
| Grille + 3 grottes (salles jaunes, grottes organiques, portes magenta, escaliers orange, entrée verte, sortie rouge) | Rendu 3D des blocs (murs, piliers, portes, paliers en gradins reliés par des escaliers) |

## Grottes organiques

`caveRooms > 0` sculpte des grottes supplémentaires par **midpoint displacement**
(`CaveCarver`) : le rayon de chaque grotte est une courbe fractale 1D échantillonnée
sur 16 angles, d'où des parois irrégulières façon grottes de Daggerfall. Chaque grotte
est ancrée sur une salle existante, reliée par un couloir, comptée comme une salle, et
peut donc devenir le point de sortie. Tout reste déterministe via la graine.

## Niveaux et escaliers

Comme dans Daggerfall, le placement reste une **grille 2D**, mais chaque cellule porte
un **niveau de plancher** (`DungeonGrid.Levels`, 0 à 3, un niveau = 2 m). Le couloir
de la marche "drunkard" peut changer de niveau entre deux segments (25 % de chance,
±1 niveau) : la cellule de transition devient une `CellType.StairsDown` et le
`DungeonBuilder` y pose quatre marches vers la cellule voisine située un niveau
plus haut. Les murs s'adaptent automatiquement (ressaut vertical quand la cellule
voisine est plus basse), les salles et grottes héritent du niveau de leur ancre, et
la téléportation VR (`MetaTeleport`) suit la hauteur du sol visé. Tout reste
déterministe via la graine.

## Garanties

- **Déterminisme** : même `seed` + mêmes paramètres ⇒ donjon identique, sur toute machine.
- **Taille bornée** : la grille ne dépasse jamais `maxSize × maxSize` cellules
  (ex. 64 × 64 cellules × 4 m = 256 m × 256 m). Le walker rebondit au bord au lieu de sortir.
- **Connectivité** : la sortie est la salle la plus éloignée de l'entrée ; les portes sont
  posées aux jonctions couloir/salle ; chaque grotte est reliée au réseau existant.
- **Connectivité verticale** : chaque changement de niveau se fait par une cellule
  d'escalier, donc tous les paliers restent accessibles à pied (et en téléportation).
  Si une salle estampée plus tard absorbe le palier voisin, l'escalier se replie
  en plancher plat et le ressaut mural bouche la marche.

## Structure

```
Assets/DungeonGenerator/
├── Scripts/
│   ├── BlockTemplate.cs     — types de cellules & gabarits de blocs
│   ├── DungeonGrid.cs       — grille 2D + niveaux de plancher + contrainte de taille
│   ├── DungeonGenerator.cs  — algorithme (seed, marche, salles, portes)
│   ├── CaveCarver.cs        — grottes organiques (midpoint displacement)
│   ├── DungeonBuilder.cs    — géométrie 3D (primitives ou prefabs)
│   ├── DungeonBlockLibrary.cs — bibliothèque de prefabs par type de cellule
│   ├── DungeonSpawner.cs    — composant MonoBehaviour d'entrée
│   └── VR/
│       ├── MetaVRBootstrap.cs — rig Meta VR (OVRCameraRig, OVRManager, mains)
│       └── MetaTeleport.cs    — téléportation stick / pincement avec arc
└── Editor/
    ├── DungeonSpawnerEditor.cs   — aperçu 2D + boutons dans l'Inspector
    └── DungeonAssetDownloader.cs — téléchargement d'assets CC0 (menu éditeur)
```

## VR Meta Quest (téléportation)

Le rig VR est créé au lancement par `MetaVRBootstrap` quand **Add VR Rig** est coché
sur le `DungeonSpawner` (mode Play uniquement) :

- **OVRCameraRig + OVRManager** (stack Meta officielle : Meta XR Core SDK via le
  registre `npm.developer.oculus.com`, plugin Oculus), suivi des mains activé
  (`ControllersAndHands`).
- **Téléportation façon Meta** (`MetaTeleport`) : pousser le **stick avant** (gauche
  ou droit) fait apparaître un arc balistique depuis la main, **relâcher** téléporte
  vers le point visé (sol uniquement) ; sans contrôleurs, **pincer index-pouce**
  et relâcher fait la même chose depuis la main.

Configuration éditeur (une seule fois, non scriptable) :

1. *Project Settings > XR Plug-in Management* : activer le plugin **Oculus**
   (onglets PC et/ou Android).
2. Pour un build Quest : plateforme **Android**, scripting backend **IL2CPP**,
   architecture **ARM64**.
3. Optionnel : importer les samples *Meta XR Interaction SDK* pour des mains
   rendues plus joliment (le gameplay de téléportation n'en dépend pas).

## Notes Unity 6.3

- TextMeshPro fait désormais partie de `com.unity.ugui` : la dépendance dédiée a été retirée.
- Le builder utilise le shader URP Lit (`Shader.Find("Universal Render Pipeline/Lit")`)
  avec repli sur Standard si le projet est en Built-in.

## Variations de salles

Avec `roomVariations` (DungeonSpawner, actif par défaut), chaque salle reçoit une
variation **déterministe** tirée de la graine : hauteur de plafond entre 4 et 6,
piliers dans les grandes salles (positions intérieures, jamais dans une ouverture),
et une lumière ponctuelle chaude dans environ deux salles sur trois. Les grottes
suivent les mêmes règles. Ça matérialise au niveau du `DungeonBuilder` les champs
prévus par `BlockTemplate` (`height`, `hasPillars`, `isLit`).
