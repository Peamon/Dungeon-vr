using System.Collections.Generic;
using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Générateur procédural de donjon déterministe, inspiré de Daggerfall :
    ///  - graine fixe -> layout reproductible
    ///  - marche aléatoire contrainte pour les couloirs
    ///  - placement de "blocs" de salles avec vérification de chevauchement
    ///  - taille maximale stricte (maxSize x maxSize)
    /// </summary>
    public class DungeonGenerator
    {
        private System.Random _rng;
        private DungeonGrid _grid;
        private int _maxSize;
        private int _targetRooms;
        private int _minCorridorLength;
        private int _maxCorridorLength;

        private const int MaxLevel = 3;
        private const float StairChance = 0.25f;

        public DungeonGenerator(int maxSize, int seed)
        {
            _maxSize = Mathf.Max(8, maxSize);
            _rng = new System.Random(seed);
            _grid = new DungeonGrid(_maxSize, seed);
        }

        public DungeonGrid Generate(int targetRooms = 8, int minCorridor = 5, int maxCorridor = 20,
                                    int caveRooms = 0)
        {
            _targetRooms = targetRooms;
            _minCorridorLength = minCorridor;
            _maxCorridorLength = maxCorridor;

            // 1. Entrée au centre
            int center = _maxSize / 2;
            _grid.EntryPoint = new Vector2Int(center, center);
            _grid.Stamp(center - 1, center - 1, 3, 3, CellType.Room);
            _grid.RoomsPlaced = 1;

            // 2. Marche aléatoire : on part de l'entrée et on creuse des couloirs
            //    en zigzag orthogonaux (comme le drunkard's walk de Daggerfall)
            var walkers = new List<Walker>();
            walkers.Add(new Walker(_grid.EntryPoint, RandomDir(), 0));

            int attempts = 0;
            while (_grid.RoomsPlaced < _targetRooms && attempts < _targetRooms * 40)
            {
                attempts++;
                // Choisir un point de départ existant
                var from = walkers[_rng.Next(walkers.Count)];
                int len = _rng.Next(_minCorridorLength, _maxCorridorLength + 1);
                Vector2Int dir = RandomDir();

                var newWalker = WalkCorridor(from.Position, dir, len, from.Level);
                if (newWalker != null)
                {
                    walkers.Add(newWalker);
                    // Tenter de placer une salle au bout du couloir, à son niveau
                    TryPlaceRoom(newWalker.Position, newWalker.Level);
                }
            }

            // 3. Grottes organiques (midpoint displacement), reliées au réseau
            if (caveRooms > 0)
            {
                var carver = new CaveCarver();
                carver.Carve(_grid, _rng, caveRooms);
            }

            // 4. Placement des portes sur les jonctions couloir/salle
            PlaceDoors();

            // 5. Sortie : la salle la plus éloignée de l'entrée
            _grid.ExitPoint = FindFurthestRoomCenter();

            return _grid;
        }

        /// <summary>
        /// Creuse un couloir en zigzag : segments orthogonaux de longueur variable,
        /// jamais en dehors de la grille. Retourne le walker à la position finale.
        /// </summary>
        private Walker WalkCorridor(Vector2Int start, Vector2Int initialDir, int totalLength, int startLevel)
        {
            var pos = start;
            var dir = initialDir;
            int walked = 0;
            int level = startLevel;
            bool stairsPending = false;
            int stairsBase = level;

            while (walked < totalLength)
            {
                int segment = Mathf.Min(_rng.Next(2, 6), totalLength - walked);
                for (int i = 0; i < segment; i++)
                {
                    var next = pos + dir;
                    if (!_grid.InBounds(next.x, next.y))
                    {
                        // On rebondit : on change de direction plutôt que de sortir
                        dir = RandomDir();
                        next = pos + dir;
                        if (!_grid.InBounds(next.x, next.y))
                            return walked > 0 ? new Walker(pos, dir, level) : null;
                    }
                    if (_grid.Cells[next.y, next.x] == CellType.Empty)
                    {
                        if (stairsPending)
                        {
                            _grid.Cells[next.y, next.x] = CellType.StairsDown;
                            _grid.Levels[next.y, next.x] = stairsBase;
                            stairsPending = false;
                        }
                        else
                        {
                            _grid.Cells[next.y, next.x] = CellType.Corridor;
                            _grid.Levels[next.y, next.x] = level;
                        }
                    }
                    pos = next;
                    walked++;
                }
                // Entre deux segments, le couloir peut changer de niveau :
                // la prochaine cellule creusée sera un escalier entre les deux paliers.
                if (_rng.NextDouble() < StairChance)
                {
                    int newLevel = Mathf.Clamp(level + (_rng.Next(2) == 0 ? 1 : -1), 0, MaxLevel);
                    if (newLevel != level)
                    {
                        stairsBase = Mathf.Min(level, newLevel);
                        level = newLevel;
                        stairsPending = true;
                    }
                }
                dir = RandomDir(); // zigzag
            }
            return new Walker(pos, dir, level);
        }

        private bool TryPlaceRoom(Vector2Int nearPos, int level)
        {
            int w = _rng.Next(4, 9);
            int h = _rng.Next(4, 9);
            // Ancrer la salle près du bout du couloir
            int x = Mathf.Clamp(nearPos.x - w / 2, 0, _maxSize - w);
            int y = Mathf.Clamp(nearPos.y - h / 2, 0, _maxSize - h);

            // Vérifier qu'il n'y a pas de chevauchement avec une autre salle
            for (int dy = -1; dy <= h; dy++)
                for (int dx = -1; dx <= w; dx++)
                {
                    int cx = x + dx, cy = y + dy;
                    if (_grid.InBounds(cx, cy) && _grid.Cells[cy, cx] == CellType.Room)
                        return false;
                }

            // Autorisé (le chevauchement de couloir est toléré) : on efface ce
            // qui était là et on tamponne la salle à son niveau
            _grid.Stamp(x, y, w, h, CellType.Room, level);
            _grid.RoomsPlaced++;
            return true;
        }

        private void PlaceDoors()
        {
            for (int y = 1; y < _grid.Height - 1; y++)
                for (int x = 1; x < _grid.Width - 1; x++)
                {
                    if (_grid.Cells[y, x] != CellType.Corridor) continue;
                    // Une porte : cellule de couloir accolée à une salle d'un côté
                    // et à du couloir de l'autre, le long d'un axe.
                    bool horizontal = (_grid.Cells[y, x - 1] == CellType.Room && _grid.Cells[y, x + 1] == CellType.Corridor) ||
                                      (_grid.Cells[y, x - 1] == CellType.Corridor && _grid.Cells[y, x + 1] == CellType.Room);
                    bool vertical = (_grid.Cells[y - 1, x] == CellType.Room && _grid.Cells[y + 1, x] == CellType.Corridor) ||
                                    (_grid.Cells[y - 1, x] == CellType.Corridor && _grid.Cells[y + 1, x] == CellType.Room);
                    if (horizontal != vertical && (horizontal || vertical))
                        _grid.Cells[y, x] = CellType.Door;
                }
        }

        private Vector2Int FindFurthestRoomCenter()
        {
            var rooms = _grid.GetCellsOfType(CellType.Room);
            if (rooms.Count == 0) return _grid.EntryPoint;

            Vector2Int best = _grid.EntryPoint;
            float bestDist = -1f;
            // Regrouper grossièrement par moyenne des salles
            var visited = new HashSet<Vector2Int>();
            foreach (var room in rooms)
            {
                if (visited.Contains(room)) continue;
                var cluster = new List<Vector2Int>();
                FloodFillRoom(room, cluster, visited);
                Vector2Int centroid = Vector2Int.zero;
                foreach (var c in cluster) centroid += c;
                centroid = new Vector2Int(centroid.x / cluster.Count, centroid.y / cluster.Count);
                float d = Vector2Int.Distance(centroid, _grid.EntryPoint);
                if (d > bestDist) { bestDist = d; best = centroid; }
            }
            return best;
        }

        private void FloodFillRoom(Vector2Int start, List<Vector2Int> cluster, HashSet<Vector2Int> visited)
        {
            var stack = new Stack<Vector2Int>();
            stack.Push(start);
            while (stack.Count > 0)
            {
                var cur = stack.Pop();
                if (visited.Contains(cur)) continue;
                if (!_grid.InBounds(cur.x, cur.y)) continue;
                if (_grid.Cells[cur.y, cur.x] != CellType.Room) continue;
                visited.Add(cur);
                cluster.Add(cur);
                stack.Push(new Vector2Int(cur.x + 1, cur.y));
                stack.Push(new Vector2Int(cur.x - 1, cur.y));
                stack.Push(new Vector2Int(cur.x, cur.y + 1));
                stack.Push(new Vector2Int(cur.x, cur.y - 1));
            }
        }

        private Vector2Int RandomDir()
        {
            switch (_rng.Next(4))
            {
                case 0: return Vector2Int.up;
                case 1: return Vector2Int.down;
                case 2: return Vector2Int.left;
                default: return Vector2Int.right;
            }
        }

        private class Walker
        {
            public Vector2Int Position;
            public Vector2Int Direction;
            public int Level;
            public Walker(Vector2Int p, Vector2Int d, int l) { Position = p; Direction = d; Level = l; }
        }
    }
}
