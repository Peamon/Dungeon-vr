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
var grid = gen.Generate(targetRooms: 10);
var builder = new DungeonGen.DungeonBuilder(grid, cellSize: 4, wallHeight: 4);
var dungeon = builder.Build();
```

## Garanties

- **Déterminisme** : même `seed` + mêmes paramètres ⇒ donjon identique, sur toute machine.
- **Taille bornée** : la grille ne dépasse jamais `maxSize × maxSize` cellules
  (ex. 64 × 64 cellules × 4 m = 256 m × 256 m). Le walker rebondit au bord au lieu de sortir.
- **Connectivité** : la sortie est la salle la plus éloignée de l'entrée ; les portes sont
  posées aux jonctions couloir/salle.

## Structure

```
Assets/DungeonGenerator/
├── Scripts/
│   ├── BlockTemplate.cs     — types de cellules & gabarits de blocs
│   ├── DungeonGrid.cs       — grille 2D + contrainte de taille
│   ├── DungeonGenerator.cs  — algorithme (seed, marche, salles, portes)
│   ├── DungeonBuilder.cs    — géométrie 3D (primitives, remplaçable)
│   └── DungeonSpawner.cs    — composant MonoBehaviour d'entrée
└── Editor/
    └── DungeonSpawnerEditor.cs — aperçu 2D + boutons dans l'Inspector
```

## Notes Unity 6.3

- TextMeshPro fait désormais partie de `com.unity.ugui` : la dépendance dédiée a été retirée.
- Le builder utilise le shader URP Lit (`Shader.Find("Universal Render Pipeline/Lit")`)
  avec repli sur Standard si le projet est en Built-in.

## Pour aller plus loin

- Remplacer les primitives de `DungeonBuilder` par une bibliothèque de **prefabs de blocs**
  (façon RDB : crypte, grotte, château...) avec variations (piliers, hauteur, éclairage).
- Ajouter les paramètres de quête : placement du NPC / de l'objet cible *après* la génération,
  à des positions logiques (comme Daggerfall), puis un pathfinding de validation.
- Générer les grottes avec du *midpoint displacement* pour les surfaces organiques.
