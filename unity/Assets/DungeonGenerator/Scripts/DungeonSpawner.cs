using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Point d'entrée runtime : attache ce script à un GameObject vide
    /// et appelle Generate() (ou laisse Start le faire).
    /// </summary>
    public class DungeonSpawner : MonoBehaviour
    {
        [Header("Taille maximale du donjon (grille)")]
        [Min(8)] public int maxSize = 64;          // 64x64 cellules = 256m x 256m

        [Header("Graine : même graine = même donjon")]
        public int seed = 1996;                    // année de sortie de Daggerfall :)

        [Header("Paramètres de génération")]
        public int targetRooms = 10;
        public int minCorridorLength = 5;
        public int maxCorridorLength = 20;
        public int cellSize = 4;
        public int wallHeight = 4;

        [Header("Grottes organiques (midpoint displacement)")]
        [Min(0)] public int caveRooms = 0;

        [Header("Variations de salles : hauteur, piliers, lumières")]
        public bool roomVariations = true;

        [Header("VR Meta Quest (rig + téléportation au lancement)")]
        public bool addVrRig = false;

        [Header("Assets 3D (optionnel)")]
        [Tooltip("Bibliothèque de prefabs. Vide = primitives Unity. " +
                 "Menu DungeonGen > Télécharger assets CC0 puis Setup Block Library.")]
        public DungeonBlockLibrary blockLibrary;

        [Header("Si coché, génère au Start (utile pour tester)")]
        public bool generateOnStart = true;

        private GameObject _dungeonRoot;

        void Start()
        {
            if (generateOnStart) Generate();
        }

        [ContextMenu("Generate")]
        public void Generate()
        {
            Clear();

            var gen = new DungeonGenerator(maxSize, seed);
            var grid = gen.Generate(targetRooms, minCorridorLength, maxCorridorLength, caveRooms);

            var builder = new DungeonBuilder(grid, cellSize, wallHeight, blockLibrary, seed, roomVariations);
            _dungeonRoot = builder.Build(transform);

            if (addVrRig && Application.isPlaying)
                MetaVRBootstrap.Create(transform, grid, cellSize);

            Debug.Log($"[DungeonGen] Graine={seed} | Salles={grid.RoomsPlaced} " +
                      $"| Grille={maxSize}x{maxSize} | Entrée={grid.EntryPoint} | Sortie={grid.ExitPoint}");
        }

        [ContextMenu("Clear")]
        public void Clear()
        {
            if (_dungeonRoot != null)
            {
                if (Application.isPlaying) Destroy(_dungeonRoot);
                else DestroyImmediate(_dungeonRoot);
                _dungeonRoot = null;
            }
            for (int i = transform.childCount - 1; i >= 0; i--)
            {
                var child = transform.GetChild(i);
                if (child.name.StartsWith("Dungeon_"))
                {
                    if (Application.isPlaying) Destroy(child.gameObject);
                    else DestroyImmediate(child.gameObject);
                }
            }
        }

        [ContextMenu("Reroll Seed")]
        public void RerollSeed()
        {
            seed = Random.Range(int.MinValue, int.MaxValue);
            Generate();
        }
    }
}
