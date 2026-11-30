/// Bootstrap PlayCanvas : scène, caméra avec contrôles type "se balader dans
/// le donjon" (souris + clavier), téléportation vers la zone visée, et
/// régénération à la volée depuis l'interface.
import { DungeonGenerator, EMPTY, LEVEL_STEP } from './dungeon.js';
import { buildDungeon, CELL } from './builder.js';

const canvas = document.getElementById('app-canvas');
const app = new pc.Application(canvas, {
    keyboard: new pc.Keyboard(window),
    mouse: new pc.Mouse(canvas)
});
app.setCanvasFillMode(pc.FILLMODE_WINDOW);
app.setCanvasResolution(pc.RESOLUTION_AUTO);
window.addEventListener('resize', () => app.resizeCanvas());
app.start();

app.scene.ambientLight = new pc.Color(0.25, 0.25, 0.3);
app.scene.fog = new pc.Fog(pc.FOG_LINEAR, 60, 220);
app.scene.fogColor = new pc.Color(0.04, 0.04, 0.06);

const sun = new pc.Entity('Sun');
sun.addComponent('light', { type: 'directional', color: new pc.Color(1, 0.95, 0.85), intensity: 0.6 });
sun.setEulerAngles(-50, 35, 0);
app.root.addChild(sun);

const camera = new pc.Entity('Camera');
camera.addComponent('camera', {
    clearColor: new pc.Color(0.04, 0.04, 0.06),
    farClip: 400,
    fov: 75
});
app.root.addChild(camera);

let dungeonRoot = null;
let grid = null;
let yaw = 0, pitch = -20;
let locked = false;

const statsEl = document.getElementById('stats');

function generate() {
    const seed = parseInt(document.getElementById('seed').value, 10) || 1996;
    const rooms = parseInt(document.getElementById('rooms').value, 10) || 10;
    const caves = parseInt(document.getElementById('caves').value, 10) || 0;

    if (dungeonRoot) dungeonRoot.destroy();
    const gen = new DungeonGenerator(64, seed);
    grid = gen.generate(rooms, 5, 20, caves, true);
    const built = buildDungeon(app, grid, seed);
    dungeonRoot = built.root;

    const [ex, ey] = grid.entry;
    camera.setPosition(ex * CELL, grid.levels[ey][ex] * LEVEL_STEP + 1.6, ey * CELL);
    yaw = 0; pitch = -20;
    camera.setEulerAngles(pitch, yaw, 0);

    const s = [];
    for (const t of [1, 2, 3, 4]) s.push(grid.cells.flat().filter(c => c === t).length);
    statsEl.textContent = `graine ${seed} — salles=${grid.roomsPlaced} couloir=${s[0]} portes=${s[2]} escaliers=${s[3]} — sortie en [${grid.exit}]`;
}
document.getElementById('generate').addEventListener('click', generate);
generate();

// --- Souris capturée : regarder autour -------------------------------------------------
canvas.addEventListener('click', () => canvas.requestPointerLock());
document.addEventListener('pointerlockchange', () => { locked = document.pointerLockElement === canvas; });
document.addEventListener('mousemove', (e) => {
    if (!locked) return;
    yaw -= e.movementX * 0.15;
    pitch = Math.max(-89, Math.min(89, pitch - e.movementY * 0.15));
    camera.setEulerAngles(pitch, yaw, 0);
});

// --- Déplacement : ZQSD/WASD + espace/ctrl, simple survol sans collision ---------------
const keys = app.keyboard;
const eyeHeight = 1.6;
app.on('update', (dt) => {
    if (!locked || !grid) return;
    const speed = (keys.isPressed(pc.KEY_SHIFT) ? 14 : 7) * dt;
    const fwd = camera.getForward(), right = camera.getRight();
    const move = new pc.Vec3();
    if (keys.isPressed(pc.KEY_W) || keys.isPressed(pc.KEY_Z)) move.add(fwd.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_S)) move.sub(fwd.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_A) || keys.isPressed(pc.KEY_Q)) move.sub(right.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_D)) move.add(right.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_SPACE)) move.add(pc.Vec3.UP.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_CONTROL)) move.sub(pc.Vec3.UP.clone().mulScalar(speed));
    if (move.lengthSq() > 0) camera.setPosition(camera.getPosition().add(move));
});

// --- Téléportation (clic gauche) : lance un rayon dans la grille et se pose ------------
// --- sur le plancher de la dernière cellule vide avant le mur visé (comme l'arc VR) ----
document.addEventListener('mousedown', (e) => {
    if (!locked || e.button !== 0 || !grid) return;
    const from = camera.getPosition();
    const dir = camera.getForward().clone().normalize();
    let lastFree = null;
    for (let d = 0.5; d < 250; d += 0.25) {
        const px = from.x + dir.x * d, py = from.y + dir.y * d, pz = from.z + dir.z * d;
        if (py < -5) break;
        const gx = Math.floor(px / CELL), gy = Math.floor(pz / CELL);
        if (gx < 0 || gy < 0 || gx >= grid.maxSize || gy >= grid.maxSize) continue;
        if (grid.cells[gy][gx] !== EMPTY) break;
        lastFree = [gx, gy];
    }
    if (!lastFree) return;
    const [tx, ty] = lastFree;
    camera.setPosition(tx * CELL, grid.levels[ty][tx] * LEVEL_STEP + eyeHeight, ty * CELL);
});
