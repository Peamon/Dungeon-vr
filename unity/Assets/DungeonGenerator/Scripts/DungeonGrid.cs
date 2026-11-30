using System.Collections.Generic;
using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Contient la grille 2D du donjon (vue de dessus), la graine et les limites.
    /// Le donjon ne peut JAMAIS dépasser MaxSize x MaxSize cellules,
    /// comme les limites imposées par le format de blocs de Daggerfall.
    /// </summary>
    public class DungeonGrid
    {
        public int MaxSize;
        public CellType[,] Cells;
        public int[,] Levels;
        public int Seed;
        public int RoomsPlaced;
        public int CorridorLength;
        public Vector2Int EntryPoint;
        public Vector2Int ExitPoint;

        public int Width { get { return MaxSize; } }
        public int Height { get { return MaxSize; } }

        public DungeonGrid(int maxSize, int seed)
        {
            MaxSize = maxSize;
            Seed = seed;
            Cells = new CellType[maxSize, maxSize];
            Levels = new int[maxSize, maxSize];
        }

        public bool InBounds(int x, int y)
        {
            return x >= 0 && y >= 0 && x < MaxSize && y < MaxSize;
        }

        public bool IsFree(int x, int y, int w, int h, CellType[,] scratch = null)
        {
            for (int dy = 0; dy < h; dy++)
                for (int dx = 0; dx < w; dx++)
                {
                    int cx = x + dx, cy = y + dy;
                    if (!InBounds(cx, cy)) return false;
                    if (Cells[cy, cx] != CellType.Empty) return false;
                }
            return true;
        }

        public void Stamp(int x, int y, int w, int h, CellType type)
        {
            Stamp(x, y, w, h, type, 0);
        }

        public void Stamp(int x, int y, int w, int h, CellType type, int level)
        {
            for (int dy = 0; dy < h; dy++)
                for (int dx = 0; dx < w; dx++)
                {
                    int cx = x + dx, cy = y + dy;
                    if (InBounds(cx, cy))
                    {
                        Cells[cy, cx] = type;
                        Levels[cy, cx] = level;
                    }
                }
        }

        public int CountType(CellType type)
        {
            int n = 0;
            for (int y = 0; y < Height; y++)
                for (int x = 0; x < Width; x++)
                    if (Cells[y, x] == type) n++;
            return n;
        }

        public List<Vector2Int> GetCellsOfType(CellType type)
        {
            var list = new List<Vector2Int>();
            for (int y = 0; y < Height; y++)
                for (int x = 0; x < Width; x++)
                    if (Cells[y, x] == type) list.Add(new Vector2Int(x, y));
            return list;
        }
    }
}
