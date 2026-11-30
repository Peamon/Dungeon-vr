using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Sculpte des grottes organiques dans la grille par midpoint displacement :
    /// le rayon de chaque grotte est une courbe fractale 1D échantillonnée sur
    /// les angles, d'où des parois irrégulières (façon grottes de Daggerfall).
    /// Les grottes sont des cellules Room, reliées au réseau existant par un couloir.
    /// </summary>
    public class CaveCarver
    {
        private const int AngularSteps = 16;

        /// <summary>
        /// Creuse jusqu'à 'count' grottes ancrées sur les salles existantes.
        /// Retourne le nombre de grottes réellement posées.
        /// </summary>
        public int Carve(DungeonGrid grid, System.Random rng, int count, int minRadius = 3, int maxRadius = 7)
        {
            int placed = 0;
            var anchors = grid.GetCellsOfType(CellType.Room);
            if (anchors.Count == 0) return 0;

            int attempts = 0;
            while (placed < count && attempts < count * 30)
            {
                attempts++;
                var anchor = anchors[rng.Next(anchors.Count)];
                int anchorLevel = grid.Levels[anchor.y, anchor.x];
                var center = anchor + RandomDir(rng) * rng.Next(4, 10);
                int radius = rng.Next(minRadius, maxRadius + 1);

                if (TryStampCave(grid, center, radius, rng, anchorLevel))
                {
                    Connect(grid, anchor, center, anchorLevel);
                    anchors.Add(center);
                    placed++;
                }
            }
            return placed;
        }

        /// <summary>
        /// Rasterise un polygone organique (rayon fractal par angle) en cellules Room.
        /// Refuse de déborder de la grille ou de chevaucher une salle existante.
        /// </summary>
        private bool TryStampCave(DungeonGrid grid, Vector2Int center, int radius, System.Random rng, int level)
        {
            int margin = radius + 1;
            if (!grid.InBounds(center.x - margin, center.y - margin) ||
                !grid.InBounds(center.x + margin, center.y + margin))
                return false;

            for (int dy = -margin; dy <= margin; dy++)
                for (int dx = -margin; dx <= margin; dx++)
                    if (grid.Cells[center.y + dy, center.x + dx] == CellType.Room)
                        return false;

            var profile = MidpointDisplacement(rng);

            for (int dy = -radius; dy <= radius; dy++)
                for (int dx = -radius; dx <= radius; dx++)
                {
                    float d = Mathf.Sqrt(dx * dx + dy * dy);
                    if (d > radius) continue;
                    if (d <= RadiusAt(profile, dx, dy, radius))
                    {
                        grid.Cells[center.y + dy, center.x + dx] = CellType.Room;
                        grid.Levels[center.y + dy, center.x + dx] = level;
                    }
                }

            grid.RoomsPlaced++;
            return true;
        }

        private float RadiusAt(float[] profile, int dx, int dy, int radius)
        {
            float angle = Mathf.Atan2(dy, dx);
            float t = (angle < 0f ? angle + Mathf.PI * 2f : angle) / (Mathf.PI * 2f) * AngularSteps;
            int i0 = Mathf.FloorToInt(t) % AngularSteps;
            int i1 = (i0 + 1) % AngularSteps;
            float f = t - Mathf.Floor(t);
            return Mathf.Lerp(profile[i0], profile[i1], f) * radius;
        }

        /// <summary>
        /// Courbe fractale circulaire 1D fermée par subdivision récursive
        /// (displacement du point milieu), normalisée entre 0.45 et 1.
        /// </summary>
        private float[] MidpointDisplacement(System.Random rng)
        {
            var samples = new float[AngularSteps + 1];
            samples[0] = (float)rng.NextDouble();
            samples[AngularSteps] = samples[0];

            float scale = 0.7f;
            int step = AngularSteps;
            while (step > 1)
            {
                int half = step / 2;
                for (int i = half; i < AngularSteps; i += step)
                    samples[i] = (samples[i - half] + samples[i + half]) * 0.5f
                                 + ((float)rng.NextDouble() - 0.5f) * scale;
                step = half;
                scale *= 0.55f;
            }

            var result = new float[AngularSteps];
            float min = float.MaxValue, max = float.MinValue;
            for (int i = 0; i < AngularSteps; i++)
            {
                result[i] = samples[i];
                if (result[i] < min) min = result[i];
                if (result[i] > max) max = result[i];
            }
            float range = Mathf.Max(0.0001f, max - min);
            for (int i = 0; i < AngularSteps; i++)
                result[i] = Mathf.Lerp(0.45f, 1f, (result[i] - min) / range);
            return result;
        }

        /// <summary>Relie deux cellules par un couloir en L, sans rien écraser.</summary>
        private void Connect(DungeonGrid grid, Vector2Int from, Vector2Int to, int level)
        {
            var pos = from;
            while (pos.x != to.x)
            {
                pos += new Vector2Int(pos.x < to.x ? 1 : -1, 0);
                StampCorridor(grid, pos, level);
            }
            while (pos.y != to.y)
            {
                pos += new Vector2Int(0, pos.y < to.y ? 1 : -1);
                StampCorridor(grid, pos, level);
            }
        }

        private void StampCorridor(DungeonGrid grid, Vector2Int pos, int level)
        {
            if (grid.InBounds(pos.x, pos.y) && grid.Cells[pos.y, pos.x] == CellType.Empty)
            {
                grid.Cells[pos.y, pos.x] = CellType.Corridor;
                grid.Levels[pos.y, pos.x] = level;
            }
        }

        private Vector2Int RandomDir(System.Random rng)
        {
            switch (rng.Next(4))
            {
                case 0: return Vector2Int.up;
                case 1: return Vector2Int.down;
                case 2: return Vector2Int.left;
                default: return Vector2Int.right;
            }
        }
    }
}
