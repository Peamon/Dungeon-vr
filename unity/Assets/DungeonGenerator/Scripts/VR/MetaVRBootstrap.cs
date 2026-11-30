using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Construit le rig VR Meta (OVR) à l'exécution :
    ///  - OVRCameraRig : tracking casque + ancres mains/contrôleurs
    ///  - OVRManager : suivi des mains activé (ControllersAndHands)
    ///  - MetaTeleport : téléportation stick avant (contrôleurs) ou pincement
    ///    index-pouce (mains), avec arc de visée
    ///  - sol de téléportation couvrant le donjon
    /// Nécessite le plugin Oculus activé dans XR Plug-in Management.
    /// </summary>
    public static class MetaVRBootstrap
    {
        public static GameObject Create(Transform parent, DungeonGrid grid, int cellSize)
        {
            var rigGo = new GameObject("VR Rig");
            if (parent != null) rigGo.transform.SetParent(parent, false);

            var rig = rigGo.AddComponent<OVRCameraRig>();
            var manager = rigGo.AddComponent<OVRManager>();
            manager.handTrackingSupport = OVRManager.HandTrackingSupport.ControllersAndHands;

            var leftHand = rig.leftHandAnchor.gameObject.AddComponent<OVRHand>();
            leftHand.handType = OVRHand.Hand.HandLeft;
            var rightHand = rig.rightHandAnchor.gameObject.AddComponent<OVRHand>();
            rightHand.handType = OVRHand.Hand.HandRight;

            AddTeleportFloor(rigGo.transform, grid, cellSize);

            var teleport = rigGo.AddComponent<MetaTeleport>();
            teleport.cameraRig = rig;
            teleport.leftHand = leftHand;
            teleport.rightHand = rightHand;

            Debug.Log("[DungeonGen] Rig Meta VR créé : téléportation stick (contrôleurs) " +
                      "+ pincement index-pouce (mains).");
            return rigGo;
        }

        /// <summary>Surface plate sous tout le donjon, cible des arcs de téléportation.</summary>
        private static void AddTeleportFloor(Transform parent, DungeonGrid grid, int cellSize)
        {
            var floor = new GameObject("Teleport Floor");
            floor.transform.SetParent(parent, false);
            float extent = (grid.MaxSize - 1) * cellSize;
            floor.transform.position = new Vector3(extent / 2f, 0.01f, extent / 2f);

            var collider = floor.AddComponent<BoxCollider>();
            collider.size = new Vector3(extent + cellSize, 0.02f, extent + cellSize);
        }
    }
}
