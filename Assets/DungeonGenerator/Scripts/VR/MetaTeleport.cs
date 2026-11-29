using UnityEngine;

namespace DungeonGen
{
    /// <summary>
    /// Téléportation façon Meta : pousser le stick avant (gauche ou droit) ou
    /// pincer index-pouce fait apparaître un arc balistique depuis la main ;
    /// relâcher téléporte vers le point visé (sol uniquement). Une seule visée
    /// à la fois, les contrôleurs ayant priorité sur les mains.
    /// </summary>
    public class MetaTeleport : MonoBehaviour
    {
        [Header("Liaison (remplies par MetaVRBootstrap)")]
        public OVRCameraRig cameraRig;
        public OVRHand leftHand;
        public OVRHand rightHand;

        [Header("Réglages")]
        [Tooltip("Inclinaison du stick déclenchant la visée (0..1).")]
        [Range(0.1f, 1f)] public float stickThreshold = 0.6f;

        [Tooltip("Vitesse initiale de l'arc (m/s).")]
        [Min(1f)] public float launchSpeed = 8f;

        [Tooltip("Portée maximale de l'arc (m).")]
        [Min(1f)] public float maxDistance = 60f;

        [Tooltip("Normale minimale (composante Y) pour considérer un sol téléportable.")]
        [Range(0f, 1f)] public float minFloorNormalY = 0.6f;

        [Tooltip("Nombre de points affichés de l'arc.")]
        [Min(4)] public int arcPoints = 48;

        [Tooltip("Pas de temps de simulation de l'arc (s).")]
        [Min(0.01f)] public float arcTimeStep = 0.06f;

        private LineRenderer _arc;
        private Transform _aimSource;
        private Vector3 _target;
        private bool _targetValid;
        private bool _aiming;

        void Awake()
        {
            var go = new GameObject("Teleport Arc");
            go.transform.SetParent(transform, false);
            _arc = go.AddComponent<LineRenderer>();
            _arc.positionCount = arcPoints;
            _arc.startWidth = 0.02f;
            _arc.endWidth = 0.02f;
            _arc.sharedMaterial = MakeArcMaterial();
            _arc.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            _arc.enabled = false;
        }

        void Update()
        {
            var source = PickAimSource();
            if (source != null)
            {
                _aiming = true;
                _aimSource = source;
                UpdateArc(source);
            }
            else if (_aiming)
            {
                _aiming = false;
                _arc.enabled = false;
                if (_targetValid) TeleportTo(_target);
                _targetValid = false;
            }
        }

        /// <summary>Contrôleurs (stick avant) d'abord, puis mains (pincement index).</summary>
        private Transform PickAimSource()
        {
            var stickRight = OVRInput.Get(OVRInput.Axis2D.PrimaryThumbstick, OVRInput.Controller.RTouch);
            var stickLeft = OVRInput.Get(OVRInput.Axis2D.PrimaryThumbstick, OVRInput.Controller.LTouch);
            if (stickRight.y > stickThreshold) return cameraRig.rightHandAnchor;
            if (stickLeft.y > stickThreshold) return cameraRig.leftHandAnchor;

            if (IsPinching(rightHand)) return cameraRig.rightHandAnchor;
            if (IsPinching(leftHand)) return cameraRig.leftHandAnchor;
            return null;
        }

        private static bool IsPinching(OVRHand hand)
        {
            return hand != null && hand.IsTracked && !hand.IsSystemGestureInProgress &&
                   hand.IsFingerPinching(OVRHand.HandFinger.Index);
        }

        private void UpdateArc(Transform source)
        {
            var origin = source.position;
            var velocity = source.forward * launchSpeed;
            var prev = origin;

            _arc.enabled = true;
            _arc.positionCount = arcPoints;
            _arc.SetPosition(0, origin);

            _targetValid = false;
            for (int i = 1; i < arcPoints; i++)
            {
                float t = i * arcTimeStep;
                var point = origin + velocity * t + 0.5f * Physics.gravity * (t * t);
                RaycastHit hit;
                bool hitSomething = Physics.Linecast(prev, point, out hit);

                if (!hitSomething && launchSpeed * t <= maxDistance)
                {
                    _arc.SetPosition(i, point);
                    prev = point;
                    continue;
                }

                if (hitSomething && hit.normal.y > minFloorNormalY)
                {
                    _target = hit.point;
                    _targetValid = true;
                }
                _arc.positionCount = i + 1;
                _arc.SetPosition(i, _targetValid ? _target : point);
                return;
            }
        }

        /// <summary>Replace le rig sur le palier visé, orientation inchangée.</summary>
        private void TeleportTo(Vector3 target)
        {
            var eye = cameraRig.centerEyeAnchor.position;
            var rig = cameraRig.transform;
            rig.position += new Vector3(target.x - eye.x, target.y - rig.position.y, target.z - eye.z);
        }

        private static Material MakeArcMaterial()
        {
            var color = new Color(0.3f, 0.8f, 1f);
            var m = new Material(Shader.Find("Universal Render Pipeline/Unlit")
                                 ?? Shader.Find("Sprites/Default"));
            if (m.HasProperty("_BaseColor")) m.SetColor("_BaseColor", color);
            else m.color = color;
            return m;
        }
    }
}
