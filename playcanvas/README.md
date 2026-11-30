# Portage PlayCanvas

Portage web du concept : le même générateur déterministe que le C# Unity,
en JavaScript pur (aucune dépendance côté algorithme), rendu avec le moteur
[PlayCanvas](https://playcanvas.com) chargé depuis le CDN officiel.

## Lancer

Aucun build : ouvre `index.html` via un petit serveur statique (les modules ES
ne se chargent pas en `file://`) :

```bash
cd playcanvas
python3 -m http.server 8080
# puis http://localhost:8080
```

## Utilisation

- **Générer** : graine, nombre de salles et de grottes réglables dans le panneau ;
  tout est déterministe (même graine ⇒ même donjon).
- **Se balader** : clic dans la scène pour capturer la souris, **ZQSD/WASD** pour
  marcher (horizontal, collé au plancher — paliers compris), **Maj** pour
  accélérer, **Espace/Ctrl** pour voler en vertical, **Échap** pour libérer la souris.
- **Téléportation** (équivalent de l'arc VR) : **clic gauche** lance un rayon
  dans la grille et pose la caméra sur le plancher visé, hauteur comprise
  (les paliers en gradins sont pris en compte).
- **Mobile / tactile** : glisser pour regarder autour, **tap** pour se
  téléporter, boutons ▲/↩ pour avancer/reculer. Le moteur est épinglé à
  `playcanvas@1.77.0` sur jsDelivr ; les erreurs JS s'affichent dans le
  panneau au lieu d'un écran noir.

## Fichiers

```
playcanvas/
├── index.html       — page + moteur PlayCanvas (CDN) + interface
├── js/
│   ├── rng.js       — System.Random legacy .NET porté bit-à-bit (NetRandom)
│   ├── dungeon.js   — générateur : grille, marche, salles, portes, niveaux,
│   │                  escaliers, grottes (portage de DungeonGenerator + CaveCarver)
│   ├── builder.js   — géométrie 3D PlayCanvas : planchers, murs à ressaut,
│   │                  marches, piliers, portes, lumières (portage du DungeonBuilder)
│   └── main.js      — bootstrap app, contrôles clavier/souris, téléportation
├── test/test.js     — validation Node (npm test)
└── package.json
```

## Validation

```bash
npm test   # ou node test/test.js
```

Vérifie plusieurs graines : connectivité entrée→sortie, bornes des niveaux
(0–3), repli en plancher plat pour les escaliers dont le palier supérieur a été
absorbé par une salle ultérieure, déterminisme, et **régression exacte** contre
la simulation de référence (seed 1996 : `salles=13 couloir=114 portes=48
escaliers=10 niveaux=[0..3] sortie=(53,58)`) — le portage JS reproduit le C#
bit-à-bit sur la grille.

## Différences avec le portage Unity

- Pas de VR : la navigation est clavier/souris + téléportation par rayon dans
  la grille (pas de rig OVR dans le navigateur).
- Les materials sont des `StandardMaterial` PlayCanvas simples ; pas de block
  library de prefabs (le builder pourrait en accepter, comme le C#).
- Performance : une entité par bloc (~1500 entités pour la seed 1996), très
  raisonnable pour du web ; un merging de meshes serait l'optimisation suivante.
