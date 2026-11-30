using UnityEditor;
using UnityEngine;

namespace DungeonGen.EditorTools
{
    /// <summary>
    /// Affiche un aperçu 2D de la grille générée directement dans l'Inspector,
    /// et des boutons pour générer / régénérer / changer de graine.
    /// </summary>
    [CustomEditor(typeof(DungeonSpawner))]
    public class DungeonSpawnerEditor : Editor
    {
        private Texture2D _preview;
        private int _lastSeed = int.MinValue;
        private int _lastMaxSize = -1;
        private int _lastCaveRooms = -1;

        public override void OnInspectorGUI()
        {
            DrawDefaultInspector();

            var spawner = (DungeonSpawner)target;
            GUILayout.Space(10);

            if (GUILayout.Button("Générer le donjon", GUILayout.Height(30)))
            {
                spawner.Generate();
                _lastSeed = spawner.seed;
                _lastMaxSize = spawner.maxSize;
                _lastCaveRooms = spawner.caveRooms;
                _preview = null; // force le recalcul
            }

            if (GUILayout.Button("Nouvelle graine + Générer"))
            {
                spawner.RerollSeed();
                _lastSeed = spawner.seed;
                _lastMaxSize = spawner.maxSize;
                _lastCaveRooms = spawner.caveRooms;
                _preview = null;
            }

            if (GUILayout.Button("Effacer")) spawner.Clear();

            // Aperçu 2D
            if (spawner.seed != _lastSeed || spawner.maxSize != _lastMaxSize ||
                spawner.caveRooms != _lastCaveRooms)
                _preview = null;

            if (_preview == null && spawner.maxSize >= 8)
                _preview = RenderPreview(spawner.maxSize, spawner.seed,
                    spawner.targetRooms, spawner.minCorridorLength, spawner.maxCorridorLength,
                    spawner.caveRooms);

            if (_preview != null)
            {
                GUILayout.Space(10);
                GUILayout.Label("Aperçu de la grille :");
                Rect r = GUILayoutUtility.GetRect(256, 256, GUILayout.ExpandWidth(false));
                GUI.DrawTexture(r, _preview, ScaleMode.ScaleToFit, false);
            }
        }

        private Texture2D RenderPreview(int maxSize, int seed, int rooms, int minCorr, int maxCorr,
                                        int caveRooms)
        {
            var gen = new DungeonGen.DungeonGenerator(maxSize, seed);
            var grid = gen.Generate(rooms, minCorr, maxCorr, caveRooms);

            var tex = new Texture2D(maxSize, maxSize, TextureFormat.RGBA32, false);
            tex.filterMode = FilterMode.Point;
            var pixels = new Color[maxSize * maxSize];

            for (int y = 0; y < maxSize; y++)
                for (int x = 0; x < maxSize; x++)
                {
                    Color c;
                    switch (grid.Cells[y, x])
                    {
                        case DungeonGen.CellType.Room: c = new Color(0.9f, 0.85f, 0.6f); break;
                        case DungeonGen.CellType.Corridor: c = new Color(0.45f, 0.45f, 0.5f); break;
                        case DungeonGen.CellType.Door: c = Color.magenta; break;
                        case DungeonGen.CellType.StairsDown: c = new Color(1f, 0.55f, 0.1f); break;
                        default: c = new Color(0.08f, 0.08f, 0.1f); break;
                    }
                    pixels[y * maxSize + x] = c;
                }

            // Marquer entrée (vert) et sortie (rouge)
            SetPixel(pixels, maxSize, grid.EntryPoint, Color.green);
            SetPixel(pixels, maxSize, grid.ExitPoint, Color.red);

            tex.SetPixels(pixels);
            tex.Apply();
            return tex;
        }

        private void SetPixel(Color[] px, int size, Vector2Int p, Color c)
        {
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int x = p.x + dx, y = p.y + dy;
                    if (x >= 0 && y >= 0 && x < size && y < size)
                        px[y * size + x] = c;
                }
        }
    }
}
