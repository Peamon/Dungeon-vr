using System.Collections.Generic;
using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Construit la géométrie 3D du donjon à partir de la grille.
    /// Dans l'esprit Daggerfall : chaque cellule est un "bloc" instancié.
    /// Si une DungeonBlockLibrary avec des prefabs est fournie (ex. assets CC0
    /// de Kenney), les prefabs sont utilisés ; sinon, primitives Unity.
    /// </summary>
    public class DungeonBuilder
    {
        private DungeonGrid _grid;
        private int _cellSize = 4;
        private int _wallHeight = 4;
        private DungeonBlockLibrary _library;
        private System.Random _rng;

        public DungeonBuilder(DungeonGrid grid, int cellSize = 4, int wallHeight = 4,
                              DungeonBlockLibrary library = null, int seed = 0)
        {
            _grid = grid;
            _cellSize = cellSize;
            _wallHeight = wallHeight;
            _library = library;
            _rng = new System.Random(seed ^ 0x5EED);
        }

        public GameObject Build(Transform parent = null)
        {
            var root = new GameObject("Dungeon_" + _grid.Seed);
            if (parent != null) root.transform.SetParent(parent, false);

            bool useLib = _library != null;
            var matFloor = MakeMat(new Color(0.25f, 0.22f, 0.18f));
            var matWall = MakeMat(new Color(0.4f, 0.38f, 0.34f));
            var matDoor = MakeMat(new Color(0.55f, 0.35f, 0.15f));

            for (int y = 0; y < _grid.Height; y++)
            {
                for (int x = 0; x < _grid.Width; x++)
                {
                    var cell = _grid.Cells[y, x];
                    if (cell == CellType.Empty) continue;

                    Vector3 pos = new Vector3(x * _cellSize, 0, y * _cellSize);

                    if (useLib)
                    {
                        List<DungeonBlockLibrary.PrefabVariant> list = null;
                        if (cell == CellType.Room) list = _library.rooms;
                        else if (cell == CellType.Corridor) list = _library.corridors;
                        else if (cell == CellType.Door) list = _library.doors;

                        var prefab = _library.Pick(_rng, list);
                        if (prefab != null)
                        {
                            var go = (GameObject)Object.Instantiate(prefab, root.transform);
                            go.transform.position = pos;
                            go.transform.rotation = Quaternion.Euler(0f, _library.PickYaw(_rng, FindVariant(list, prefab)), 0f);
                            continue;
                        }
                    }

                    // Fallback : primitives (comportement d'origine)
                    if (cell == CellType.Door)
                    {
                        CreateBox(root.transform, pos + Vector3.up * 1.5f,
                            new Vector3(_cellSize * 0.6f, 3, _cellSize * 0.3f), matDoor);
                        continue;
                    }

                    CreateBox(root.transform, pos + Vector3.down * 0.5f,
                        new Vector3(_cellSize, 1, _cellSize), matFloor);
                    CreateBox(root.transform, pos + Vector3.up * _wallHeight,
                        new Vector3(_cellSize, 1, _cellSize), matWall);

                    if (_grid.InBounds(x, y - 1) && _grid.Cells[y - 1, x] == CellType.Empty || y == 0)
                        CreateBox(root.transform, pos + Vector3.forward * (_cellSize / 2f) + Vector3.up * _wallHeight / 2f,
                            new Vector3(_cellSize, _wallHeight, 0.5f), matWall);
                    if (_grid.InBounds(x, y + 1) && _grid.Cells[y + 1, x] == CellType.Empty || y == _grid.Height - 1)
                        CreateBox(root.transform, pos + Vector3.back * (_cellSize / 2f) + Vector3.up * _wallHeight / 2f,
                            new Vector3(_cellSize, _wallHeight, 0.5f), matWall);
                    if (_grid.InBounds(x - 1, y) && _grid.Cells[y, x - 1] == CellType.Empty || x == 0)
                        CreateBox(root.transform, pos + Vector3.right * (_cellSize / 2f) + Vector3.up * _wallHeight / 2f,
                            new Vector3(0.5f, _wallHeight, _cellSize), matWall);
                    if (_grid.InBounds(x + 1, y) && _grid.Cells[y, x + 1] == CellType.Empty || x == _grid.Width - 1)
                        CreateBox(root.transform, pos + Vector3.left * (_cellSize / 2f) + Vector3.up * _wallHeight / 2f,
                            new Vector3(0.5f, _wallHeight, _cellSize), matWall);
                }
            }

            Mark(root.transform, _grid.EntryPoint, Color.green, "Entry");
            Mark(root.transform, _grid.ExitPoint, Color.red, "Exit");

            return root;
        }

        private DungeonBlockLibrary.PrefabVariant FindVariant(List<DungeonBlockLibrary.PrefabVariant> list, GameObject prefab)
        {
            if (list == null) return null;
            foreach (var v in list) if (v.prefab == prefab) return v;
            return null;
        }

        private void Mark(Transform parent, Vector2Int cell, Color color, string label)
        {
            var go = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            go.name = label;
            go.transform.SetParent(parent, false);
            go.transform.position = new Vector3(cell.x * _cellSize, 1.5f, cell.y * _cellSize);
            go.transform.localScale = Vector3.one * 1.2f;
            var r = go.GetComponent<Renderer>();
            r.sharedMaterial = MakeMat(color);
        }

        private void CreateBox(Transform parent, Vector3 pos, Vector3 size, Material mat)
        {
            var go = GameObject.CreatePrimitive(PrimitiveType.Cube);
            go.transform.SetParent(parent, false);
            go.transform.position = pos;
            go.transform.localScale = size;
            go.GetComponent<Renderer>().sharedMaterial = mat;
        }

        private Material MakeMat(Color c)
        {
            var m = new Material(Shader.Find("Universal Render Pipeline/Lit")
                                 ?? Shader.Find("Standard"));
            if (m.HasProperty("_BaseColor")) m.SetColor("_BaseColor", c);
            else m.color = c;
            return m;
        }
    }
}
