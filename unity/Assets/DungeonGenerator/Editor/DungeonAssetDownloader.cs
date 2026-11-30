using System.IO;
using System.IO.Compression;
using UnityEditor;
using UnityEngine;
using UnityEngine.Networking;

namespace DungeonGen.EditorTools
{
    /// <summary>
    /// Télécharge et importe un pack d'assets 3D CC0 pour les blocs du donjon.
    /// Pack par défaut : Modular Dungeon Kit de Kenney (40 modèles, licence CC0).
    /// </summary>
    public static class DungeonAssetDownloader
    {
        private const string TargetFolder = "Assets/DungeonAssets";
        private const string ZipPath = "Temp/kenney_modular-dungeon-kit.zip";

        // URL directe du zip CC0 sur kenney.nl.
        // Si l'URL change, télécharge manuellement depuis https://kenney.nl/assets/modular-dungeon-kit
        private const string DownloadUrl =
            "https://kenney.nl/media/pages/assets/modular-dungeon-kit/fe4b7d1cba-1771926047/kenney_modular-dungeon-kit.zip";

        [MenuItem("DungeonGen/Télécharger assets CC0 (Kenney Dungeon Kit)")]
        public static async void DownloadKenneyKit()
        {
            Directory.CreateDirectory(TargetFolder);

            var request = UnityWebRequest.Get(DownloadUrl);
            var op = request.SendWebRequest();
            while (!op.isDone) System.Threading.Tasks.Task.Delay(100).Wait();

#if UNITY_2020_1_OR_NEWER
            if (request.result != UnityWebRequest.Result.Success)
#else
            if (request.isNetworkError || request.isHttpError)
#endif
            {
                Debug.LogError($"[DungeonGen] Téléchargement échoué : {request.error}. " +
                    "Télécharge le zip manuellement sur https://kenney.nl/assets/modular-dungeon-kit " +
                    "(CC0) puis décompresse-le dans " + TargetFolder + ".");
                return;
            }

            File.WriteAllBytes(ZipPath, request.downloadHandler.data);
            ExtractZip(ZipPath, TargetFolder);
            AssetDatabase.Refresh();
            Debug.Log("[DungeonGen] Pack Kenney Modular Dungeon Kit importé dans " + TargetFolder +
                      ". Ouvre DungeonGen > Setup Block Library pour créer la bibliothèque de prefabs.");
        }

        [MenuItem("DungeonGen/Setup Block Library")]
        public static void SetupLibrary()
        {
            // Crée (ou charge) la bibliothèque et la remplit automatiquement
            // avec les modèles trouvés dans Assets/DungeonAssets.
            const string libPath = "Assets/DungeonGenerator/DungeonBlockLibrary.asset";
            var lib = AssetDatabase.LoadAssetAtPath<DungeonBlockLibrary>(libPath);
            if (lib == null)
            {
                lib = ScriptableObject.CreateInstance<DungeonBlockLibrary>();
                AssetDatabase.CreateAsset(lib, libPath);
            }

            lib.rooms.Clear();
            lib.corridors.Clear();
            lib.doors.Clear();

            // Heuristique : tout modèle du pack dont le nom contient un mot-clé
            // est classé par type de cellule. Adapte les mots-clés à ton pack.
            foreach (var guid in AssetDatabase.FindAssets("t:GameObject", new[] { TargetFolder }))
            {
                var path = AssetDatabase.GUIDToAssetPath(guid);
                var go = AssetDatabase.LoadAssetAtPath<GameObject>(path);
                if (go == null) continue;

                var n = go.name.ToLowerInvariant();
                var variant = new DungeonBlockLibrary.PrefabVariant { prefab = go, weight = 1f };

                if (n.Contains("door") || n.Contains("gate")) lib.doors.Add(variant);
                else if (n.Contains("corridor") || n.Contains("hall") || n.Contains("passage") || n.Contains("stair")) lib.corridors.Add(variant);
                else if (n.Contains("room") || n.Contains("chamber") || n.Contains("floor") || n.Contains("wall")) lib.rooms.Add(variant);
            }

            EditorUtility.SetDirty(lib);
            AssetDatabase.SaveAssets();
            Debug.Log($"[DungeonGen] Bibliothèque : {lib.rooms.Count} salles, {lib.corridors.Count} couloirs, {lib.doors.Count} portes. " +
                      "Assigne-la au champ Block Library du DungeonSpawner.");
        }

        private static void ExtractZip(string zipPath, string destFolder)
        {
            using (var archive = ZipFile.OpenRead(zipPath))
            {
                foreach (var entry in archive.Entries)
                {
                    if (string.IsNullOrEmpty(entry.Name)) continue; // dossiers
                    // On n'importe que les modèles + textures + licence
                    string ext = Path.GetExtension(entry.Name).ToLowerInvariant();
                    if (ext != ".fbx" && ext != ".obj" && ext != ".glb" && ext != ".gltf" &&
                        ext != ".png" && ext != ".jpg" && ext != ".txt" && ext != ".md") continue;

                    string destPath = Path.Combine(destFolder, entry.Name);
                    destPath = destPath.Replace('\\', '/');
                    Directory.CreateDirectory(Path.GetDirectoryName(destPath));
                    using (var stream = entry.Open())
                    using (var file = File.Create(destPath))
                        stream.CopyTo(file);
                }
            }
        }
    }
}
