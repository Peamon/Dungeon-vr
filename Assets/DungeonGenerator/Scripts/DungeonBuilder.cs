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
        private bool _variations;
        private List<RoomCluster> _roomClusters;
        private Dictionary<Vector2Int, RoomCluster> _roomMap;

        public DungeonBuilder(DungeonGrid grid, int cellSize = 4, int wallHeight = 4,
                              DungeonBlockLibrary library = null, int seed = 0, bool variations = true)
        {
            _grid = grid;
            _cellSize = cellSize;
            _wallHeight = wallHeight;
            _library = library;
            _variations = variations;
            _rng = new System.Random(seed ^ 0x5EED);
        }

        public GameObject Build(Transform parent = null)
        {
            var root = new GameObject("Dungeon_" + _grid.Seed);
            if (parent != null) root.transform.SetParent(parent, false);

            BuildRoomClusters();

            bool useLib = _library != null;
            var matFloor = MakeMat(new Color(0.25f, 0.22f, 0.18f));
            var matWall = MakeMat(new Color(0.4f, 0.38f, 0.34f));
            var matDoor = MakeMat(new Color(0.55f, 0.35f, 0.15f));
            var matPillar = MakeMat(new Color(0.3f, 0.27f, 0.24f));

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

                    RoomCluster cluster = null;
                    if (cell == CellType.Room)
                        _roomMap.TryGetValue(new Vector2Int(x, y), out cluster);
                    int ceiling = cluster != null ? cluster.Height : _wallHeight;

                    CreateBox(root.transform, pos + Vector3.down * 0.5f,
                        new Vector3(_cellSize, 1, _cellSize), matFloor);
                    CreateBox(root.transform, pos + Vector3.up * ceiling,
                        new Vector3(_cellSize, 1, _cellSize), matWall);

                    if (cluster != null && cluster.HasPillars &&
                        (x - cluster.Min.x) % 2 == 1 && (y - cluster.Min.y) % 2 == 1 &&
                        IsInteriorRoomCell(x, y))
                        CreateBox(root.transform, pos + Vector3.up * (ceiling / 2f),
                            new Vector3(0.7f, ceiling, 0.7f), matPillar);

                    if (_grid.InBounds(x, y - 1) && _grid.Cells[y - 1, x] == CellType.Empty || y == 0)
                        CreateBox(root.transform, pos + Vector3.forward * (_cellSize / 2f) + Vector3.up * ceiling / 2f,
                            new Vector3(_cellSize, ceiling, 0.5f), matWall);
                    if (_grid.InBounds(x, y + 1) && _grid.Cells[y + 1, x] == CellType.Empty || y == _grid.Height - 1)
                        CreateBox(root.transform, pos + Vector3.back * (_cellSize / 2f) + Vector3.up * ceiling / 2f,
                            new Vector3(_cellSize, ceiling, 0.5f), matWall);
                    if (_grid.InBounds(x - 1, y) && _grid.Cells[y, x - 1] == CellType.Empty || x == 0)
                        CreateBox(root.transform, pos + Vector3.right * (_cellSize / 2f) + Vector3.up * ceiling / 2f,
                            new Vector3(0.5f, ceiling, _cellSize), matWall);
                    if (_grid.InBounds(x + 1, y) && _grid.Cells[y, x + 1] == CellType.Empty || x == _grid.Width - 1)
                        CreateBox(root.transform, pos + Vector3.left * (_cellSize / 2f) + Vector3.up * ceiling / 2f,
                            new Vector3(0.5f, ceiling, _cellSize), matWall);
                }
            }

            if (_roomClusters != null)
                foreach (var cluster in _roomClusters)
                    if (cluster.IsLit)
                        AddRoomLight(root.transform, cluster);

            Mark(root.transform, _grid.EntryPoint, Color.green, "Entry");
            Mark(root.transform, _grid.ExitPoint, Color.red, "Exit");

            return root;
        }

        /// <summary>
        /// Regroupe les cellules Room en salles connexes et tire, pour chacune,
        /// une variation déterministe : hauteur de plafond, piliers, lumière.
        /// </summary>
        private void BuildRoomClusters()
        {
            _roomClusters = new List<RoomCluster>();
            _roomMap = new Dictionary<Vector2Int, RoomCluster>();
            if (!_variations) return;

            var visited = new HashSet<Vector2Int>();
            foreach (var cell in _grid.GetCellsOfType(CellType.Room))
            {
                if (visited.Contains(cell)) continue;
                var cluster = new RoomCluster();
                FloodFillRoom(cell, cluster.Cells, visited);

                cluster.Min = cluster.Max = cluster.Cells[0];
                foreach (var c in cluster.Cells)
                {
                    cluster.Min = Vector2Int.Min(cluster.Min, c);
                    cluster.Max = Vector2Int.Max(cluster.Max, c);
                }
                int w = cluster.Max.x - cluster.Min.x + 1;
                int h = cluster.Max.y - cluster.Min.y + 1;

                cluster.Height = _wallHeight + _rng.Next(0, 3);
                cluster.HasPillars = w >= 5 && h >= 5 && cluster.Cells.Count >= 12 && _rng.NextDouble() < 0.6;
                cluster.IsLit = _rng.NextDouble() < 0.65;

                foreach (var c in cluster.Cells) _roomMap[c] = cluster;
                _roomClusters.Add(cluster);
            }
        }

        private void FloodFillRoom(Vector2Int start, List<Vector2Int> cells, HashSet<Vector2Int> visited)
        {
            var stack = new Stack<Vector2Int>();
            stack.Push(start);
            while (stack.Count > 0)
            {
                var cur = stack.Pop();
                if (!visited.Add(cur)) continue;
                if (!_grid.InBounds(cur.x, cur.y) || _grid.Cells[cur.y, cur.x] != CellType.Room) continue;
                cells.Add(cur);
                stack.Push(new Vector2Int(cur.x + 1, cur.y));
                stack.Push(new Vector2Int(cur.x - 1, cur.y));
                stack.Push(new Vector2Int(cur.x, cur.y + 1));
                stack.Push(new Vector2Int(cur.x, cur.y - 1));
            }
        }

        /// <summary>Piliers uniquement au milieu des salles, jamais dans une ouverture.</summary>
        private bool IsInteriorRoomCell(int x, int y)
        {
            return _grid.InBounds(x - 1, y) && _grid.InBounds(x + 1, y) &&
                   _grid.InBounds(x, y - 1) && _grid.InBounds(x, y + 1) &&
                   _grid.Cells[y - 1, x] == CellType.Room && _grid.Cells[y + 1, x] == CellType.Room &&
                   _grid.Cells[y, x - 1] == CellType.Room && _grid.Cells[y, x + 1] == CellType.Room;
        }

        private void AddRoomLight(Transform parent, RoomCluster cluster)
        {
            var sum = Vector2Int.zero;
            foreach (var c in cluster.Cells) sum += c;
            var center = new Vector2Int(sum.x / cluster.Cells.Count, sum.y / cluster.Cells.Count);

            var go = new GameObject("RoomLight");
            go.transform.SetParent(parent, false);
            go.transform.position = new Vector3(center.x * _cellSize, cluster.Height - 0.6f, center.y * _cellSize);
            var light = go.AddComponent<Light>();
            light.type = LightType.Point;
            light.color = new Color(1f, 0.85f, 0.6f);
            light.range = _cellSize * 3f;
            light.intensity = 1.2f;
        }

        private class RoomCluster
        {
            public readonly List<Vector2Int> Cells = new List<Vector2Int>();
            public Vector2Int Min;
            public Vector2Int Max;
            public int Height;
            public bool HasPillars;
            public bool IsLit;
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
