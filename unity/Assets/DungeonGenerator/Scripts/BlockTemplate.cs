using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Types de cellules dans la grille du donjon.
    /// </summary>
    public enum CellType
    {
        Empty = 0,
        Corridor = 1,
        Room = 2,
        Door = 3,
        StairsDown = 4
    }

    /// <summary>
    /// Une "bloc" abstrait à instancier (dans l'esprit des RDB blocks de Daggerfall).
    /// Ici, les blocs sont générés procéduralement avec des primitives, mais
    /// la structure est prête à être remplacée par de vrais prefabs.
    /// </summary>
    [System.Serializable]
    public class BlockTemplate
    {
        public string name;
        public CellType type;
        public Vector2Int size = Vector2Int.one;
        [Range(0f, 1f)] public float weight = 1f;

        // Paramètres pour les salles
        public int height = 4;
        public bool hasPillars;
        public bool isLit = true;
    }
}
