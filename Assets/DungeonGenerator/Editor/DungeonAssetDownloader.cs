using System.IO;
using System.IO.Compression;
using UnityEditor;
using UnityEngine;
using UnityEngine.Networking;

namespace DungeonGen.EditorTools
{
    /// <summary>
    /// Télécharge et importe des packs d'assets 3D CC0 pour les blocs du donjon.
    /// Deux packs supportés :
    ///  - Kenney Modular Dungeon Kit (40 modèles, CC0) : téléchargement direct.
    ///  - Quaternius Modular Dungeons Pack (27+ modèles, CC0) : import d'un zip local
    ///    (téléchargeable sur https://quaternius.itch.io/lowpoly-modular-dungeon-pack
    ///     ou https://poly.pizza/bundle/Modular-Dungeons-Pack-HaFPqhAp3w).
    /// </summary>
    public static class DungeonAssetDownloader
    {
        private const string TargetFolder = "Assets/DungeonAssets";
        private const string KenneyZipUrl =
            "https://kenney.nl/media/pages/assets/modular-dungeon-kit/fe4b7d1cba-1771926047/kenney_modular-dungeon-kit.zip";

        [MenuItem("DungeonGen/Télécharger assets CC0 (Kenney Dungeon Kit)")]
        public static void DownloadKenneyKit()
        {
            var request = UnityWebRequest.Get(KenneyZipUrl);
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
                    "(CC0) puis utilise DungeonGen > Importer un zip local.");
                return;
            }

            string zipPath = "Temp/kenney_modular-dungeon-kit.zip";
            File.WriteAllBytes(zipPath, request.downloadHandler.data);
            ImportZip(zipPath);
        }

        [MenuItem("DungeonGen/Importer un zip local (CC0)...")]
        public static void ImportLocalZip()
        {
            string zip = EditorUtility.OpenFilePanelWithFilters(
                "Importer un pack d'assets CC0", "", new[] { "Archives", "zip" });
            if (string.IsNullOrEmpty(zip)) return;
            ImportZip(zip);
        }

        private static void ImportZip(string zipPath)
        {
            Directory.CreateDirectory(TargetFolder);
            using (var archive = ZipFile.OpenRead(zipPath))
            {
                foreach (var entry in archive.Entries)
                {
                    if (string.IsNullOrEmpty(entry.Name)) continue;
                    string ext = Path.GetExtension(entry.Name).ToLowerInvariant();
                    if (ext != ".fbx" && ext != ".obj" && ext != ".glb" && ext != ".gltf" &&
                        ext != ".png" && ext != ".jpg" && ext != ".txt" && ext != ".md") continue;

                    string destPath = (TargetFolder + "/" + entry.Name).Replace('\\', '/');
                    Directory.CreateDirectory(Path.GetDirectoryName(destPath));
                    using (var stream = entry.Open())
                    using (var file = File.Create(destPath))
                        stream.CopyTo(file);
                }
            }
            AssetDatabase.Refresh();
            Debug.Log("[DungeonGen] Pack importé dans " + TargetFolder +
                      ". Lance maintenant DungeonGen > Setup Block Library.");
        }

        [MenuItem("DungeonGen/Setup Block Library")]
        public static void SetupLibrary()
        {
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
            lib.props.Clear();

            // Classification par mots-clés, compatible Kenney ET Quaternius.
            foreach (var guid in AssetDatabase.FindAssets("t:GameObject", new[] { TargetFolder }))
            {
                var path = AssetDatabase.GUIDToAssetPath(guid);
                var go = AssetDatabase.LoadAssetAtPath<GameObject>(path);
                if (go == null) continue;

                var n = go.name.ToLowerInvariant().Replace('_', ' ').Replace('-', ' ');
                var variant = new DungeonBlockLibrary.PrefabVariant { prefab = go, weight = 1f };

                if (n.Contains("door") || n.Contains("gate"))
                    lib.doors.Add(variant);
                else if (n.Contains("corridor") || n.Contains("hall") || n.Contains("passage") ||
                         n.Contains("stair") || n.Contains("arch"))
                    lib.corridors.Add(variant);
                else if (n.Contains("wall") || n.Contains("floor") || n.Contains("room") ||
                         n.Contains("chamber") || n.Contains("brick") || n.Contains("tile") ||
                         n.Contains("column") || n.Contains("pillar"))
                    lib.rooms.Add(variant);
                else
                    // Le reste : props de décor (torche, coffre, tonneau, crâne...)
                    lib.props.Add(variant);
            }

            EditorUtility.SetDirty(lib);
            AssetDatabase.SaveAssets();
            Debug.Log($"[DungeonGen] Bibliothèque : {lib.rooms.Count} salles, {lib.corridors.Count} couloirs, " +
                      $"{lib.doors.Count} portes, {lib.props.Count} props. " +
                      "Assigne-la au champ Block Library du DungeonSpawner.");
        }
    }
}
