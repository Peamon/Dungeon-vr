using System.Collections.Generic;
using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Bibliothèque de prefabs par type de cellule, dans l'esprit des "RDB blocks"
    /// de Daggerfall. Si un prefab existe pour un type, le builder l'utilise ;
    /// sinon il retombe sur les primitives.
    /// </summary>
    [CreateAssetMenu(fileName = "DungeonBlockLibrary", menuName = "DungeonGen/Block Library")]
    public class DungeonBlockLibrary : ScriptableObject
    {
        [System.Serializable]
        public class PrefabVariant
        {
            public GameObject prefab;
            [Range(0f, 1f)] public float weight = 1f;
            [Tooltip("Rotation en degrés, choisie aléatoirement (déterministe via la graine)")]
            public float[] yawChoices = { 0f, 90f, 180f, 270f };
        }

        [Header("Salles (variantes tirées au sort, pondérées)")]
        public List<PrefabVariant> rooms = new List<PrefabVariant>();

        [Header("Couloirs")]
        public List<PrefabVariant> corridors = new List<PrefabVariant>();

        [Header("Portes")]
        public List<PrefabVariant> doors = new List<PrefabVariant>();

        [Header("Props de décor (placés au hasard dans les salles)")]
        public List<PrefabVariant> props = new List<PrefabVariant>();

        [Header("Nombre moyen de props par salle")]
        [Range(0f, 5f)] public float propsPerRoom = 1.5f;

        [Header("Échelle : taille d'une cellule en mètres")]
        public float cellSize = 4f;

        public GameObject Pick(System.Random rng, List<PrefabVariant> list)
        {
            if (list == null || list.Count == 0) return null;
            float total = 0f;
            foreach (var v in list) total += Mathf.Max(0.0001f, v.weight);
            float r = (float)rng.NextDouble() * total;
            foreach (var v in list)
            {
                r -= Mathf.Max(0.0001f, v.weight);
                if (r <= 0f) return v.prefab;
            }
            return list[list.Count - 1].prefab;
        }

        public float PickYaw(System.Random rng, PrefabVariant v)
        {
            if (v == null || v.yawChoices == null || v.yawChoices.Length == 0) return 0f;
            return v.yawChoices[rng.Next(v.yawChoices.Length)];
        }
    }
}
