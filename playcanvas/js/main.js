/// Bootstrap PlayCanvas : scène, caméra avec contrôles (souris + clavier sur
/// desktop, tactile sur mobile), téléportation vers la zone visée, et
/// régénération à la volée depuis l'interface.
import { DungeonGenerator, EMPTY, LEVEL_STEP } from './dungeon.js';
import { buildDungeon, CELL } from './builder.js';

const canvas = document.getElementById('app-canvas');
const statsEl = document.getElementById('stats');
const helpEl = document.getElementById('help');

// Toute erreur JS s'affiche dans l'interface au lieu d'un écran noir muet.
window.addEventListener('error', (e) => {
    if (String(e.message).includes('WebGL non disponible')) return;
    const stack = (e.error && e.error.stack) ? e.error.stack.split('\n').slice(0, 4).join(' | ') : '';
    statsEl.textContent = `Erreur : ${e.message} @ ${e.filename}:${e.lineno} ${stack}`;
    statsEl.style.color = '#f88';
});
window.addEventListener('unhandledrejection', (e) => {
    statsEl.textContent = `Erreur : ${e.reason}`;
    statsEl.style.color = '#f88';
});

if (typeof pc === 'undefined') {
    statsEl.textContent = 'Erreur : moteur PlayCanvas non chargé (réseau ?)';
    statsEl.style.color = '#f88';
}
const graphicsDeviceOptions = { antialias: false, alpha: false };
if (typeof pc !== 'undefined' && !(canvas.getContext('webgl2', graphicsDeviceOptions) || canvas.getContext('webgl', graphicsDeviceOptions))) {
    statsEl.textContent = 'Erreur : WebGL non disponible sur ce navigateur';
    statsEl.style.color = '#f88';
    throw new Error('WebGL non disponible');
}

const isTouch = matchMedia('(pointer: coarse)').matches || 'ontouchstart' in window;
if (isTouch) {
    document.body.classList.add('touch');
    helpEl.textContent = 'Glisse pour regarder autour — tape pour te téléporter — boutons pour avancer/reculer.';
} else {
    helpEl.textContent = 'Clic dans la scène : souris capturée (regarder) — ZQSD/WASD : se déplacer — ' +
                         'clic gauche : téléportation vers la zone visée — Échap : libérer la souris.';
}

const app = new pc.Application(canvas, {
    graphicsDeviceOptions,
    keyboard: new pc.Keyboard(window),
    mouse: new pc.Mouse(canvas),
    touch: new pc.TouchDevice(canvas)
});
app.setCanvasFillMode(pc.FILLMODE_WINDOW);
app.setCanvasResolution(pc.RESOLUTION_AUTO);
app.graphicsDevice.maxPixelRatio = Math.min(2, window.devicePixelRatio || 1);
window.addEventListener('resize', () => app.resizeCanvas());
window.addEventListener('orientationchange', () => setTimeout(() => app.resizeCanvas(), 250));
app.start();

app.scene.ambientLight = new pc.Color(0.25, 0.25, 0.3);
app.scene.fog = pc.FOG_LINEAR;
app.scene.fogStart = 60;
app.scene.fogEnd = 220;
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

function look(dx, dy) {
    yaw -= dx * 0.3;
    pitch = Math.max(-89, Math.min(89, pitch - dy * 0.3));
    camera.setEulerAngles(pitch, yaw, 0);
}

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
    statsEl.style.color = '#8fd';
    statsEl.textContent = `graine ${seed} — salles=${grid.roomsPlaced} couloir=${s[0]} portes=${s[2]} escaliers=${s[3]} — sortie en [${grid.exit}]`;
}
document.getElementById('generate').addEventListener('click', generate);
generate();

// --- Souris capturée : regarder autour (desktop uniquement) ----------------------------
const canPointerLock = 'requestPointerLock' in canvas && !isTouch;
if (canPointerLock) {
    canvas.addEventListener('click', () => canvas.requestPointerLock());
    document.addEventListener('pointerlockchange', () => { locked = document.pointerLockElement === canvas; });
    document.addEventListener('mousemove', (e) => {
        if (!locked) return;
        look(e.movementX * 0.5, e.movementY * 0.5);
    });
}

// --- Tactile : glisser pour regarder, tap pour se téléporter ---------------------------
let touchState = null;
canvas.addEventListener('touchstart', (e) => {
    const t = e.changedTouches[0];
    touchState = { id: t.identifier, x: t.clientX, y: t.clientY, t0: performance.now(), moved: false };
}, { passive: true });
canvas.addEventListener('touchmove', (e) => {
    if (!touchState) return;
    for (const t of e.changedTouches) {
        if (t.identifier !== touchState.id) continue;
        const dx = t.clientX - touchState.x, dy = t.clientY - touchState.y;
        if (Math.abs(dx) + Math.abs(dy) > 8) touchState.moved = true;
        touchState.x = t.clientX;
        touchState.y = t.clientY;
        look(dx * 2.2, dy * 2.2);
    }
}, { passive: true });
canvas.addEventListener('touchend', (e) => {
    if (!touchState) return;
    const dt = performance.now() - touchState.t0;
    if (!touchState.moved && dt < 350) {
        for (const t of e.changedTouches)
            if (t.identifier === touchState.id) teleportFromScreen(t.clientX, t.clientY);
    }
    touchState = null;
});

// --- Déplacement : ZQSD/WASD (desktop), boutons tactiles, espace/ctrl ------------------
const keys = app.keyboard;
const eyeHeight = 1.6;
const touchMove = { forward: false, backward: false };
function bindTouchButton(id, prop) {
    const el = document.getElementById(id);
    el.addEventListener('touchstart', (e) => { e.preventDefault(); touchMove[prop] = true; });
    el.addEventListener('touchend', (e) => { e.preventDefault(); touchMove[prop] = false; });
    el.addEventListener('touchcancel', () => { touchMove[prop] = false; });
}
bindTouchButton('btn-forward', 'forward');
bindTouchButton('btn-back', 'backward');

const debugEl = document.createElement('div');
debugEl.style.cssText = 'margin-top:4px;color:#777;font-size:11px;white-space:pre-wrap;';
statsEl.parentElement.appendChild(debugEl);
let frames = 0;
setInterval(() => {
    const p = camera.getPosition();
    const gd = app.graphicsDevice;
    debugEl.textContent =
        `webgl=${gd.webgl2 ? '2' : '1'} canvas=${canvas.width}x${canvas.height} ` +
        `css=${canvas.clientWidth}x${canvas.clientHeight} dpr=${window.devicePixelRatio}\n` +
        `frames=${frames} cam=(${p.x.toFixed(1)}, ${p.y.toFixed(1)}, ${p.z.toFixed(1)})`;
}, 500);

app.on('update', (dt) => {
    frames++;
    if (!grid) return;
    const speed = (keys.isPressed(pc.KEY_SHIFT) ? 14 : 7) * dt;
    const fwd = camera.forward, right = camera.right;
    const move = new pc.Vec3();
    if (keys.isPressed(pc.KEY_W) || keys.isPressed(pc.KEY_Z) || touchMove.forward)
        move.add(fwd.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_S) || touchMove.backward)
        move.sub(fwd.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_A) || keys.isPressed(pc.KEY_Q)) move.sub(right.clone().mulScalar(speed));
    if (keys.isPressed(pc.KEY_D)) move.add(right.clone().mulScalar(speed));
    // Marche horizontale : on annule la composante verticale du regard
    move.y = 0;
    if (move.lengthSq() > 0) {
        const p = camera.getPosition().add(move);
        camera.setPosition(p.x, camera.getPosition().y, p.z);
    }
    // Espace/Ctrl : vol vertical libre ; sinon on se cale sur le plancher
    // de la cellule parcourue (les paliers et escaliers sont pris en compte)
    const vIn = (keys.isPressed(pc.KEY_SPACE) ? 1 : 0) - (keys.isPressed(pc.KEY_CONTROL) ? 1 : 0);
    const p = camera.getPosition();
    const gx = Math.floor(p.x / CELL), gy = Math.floor(p.z / CELL);
    const inside = gx >= 0 && gy >= 0 && gx < grid.maxSize && gy < grid.maxSize &&
                   grid.cells[gy][gx] !== EMPTY;
    if (vIn !== 0) {
        camera.setPosition(p.x, p.y + vIn * speed, p.z);
    } else if (inside) {
        camera.setPosition(p.x, grid.levels[gy][gx] * LEVEL_STEP + eyeHeight, p.z);
    }
});

// --- Téléportation : rayon dans la grille depuis un point d'écran, pose sur ------------
// --- le plancher de la dernière cellule vide avant le mur visé (comme l'arc VR) --------
function teleportFromScreen(px, py) {
    if (!grid) return;
    const from = camera.getPosition();
    // Rayon à travers le point d'écran, calculé à la main : forward + écart
    // dans le plan image (évite les conventions d'axes propres à screenToWorld)
    const w = canvas.clientWidth || window.innerWidth, h = canvas.clientHeight || window.innerHeight;
    const ndcX = (px / w) * 2 - 1, ndcY = 1 - (py / h) * 2;
    const halfH = Math.tan(camera.camera.fov * Math.PI / 360);
    const halfW = halfH * camera.camera.aspect;
    const fwd = camera.forward, right = camera.right, up = camera.up;
    const dir = new pc.Vec3()
        .add(fwd.clone().mulScalar(1))
        .add(right.clone().mulScalar(ndcX * halfW))
        .add(up.clone().mulScalar(ndcY * halfH))
        .normalize();
    let lastFree = null;
    for (let d = 0.5; d < 250; d += 0.25) {
        const py2 = from.y + dir.y * d;
        if (py2 < -5) break;
        const gx = Math.floor((from.x + dir.x * d) / CELL);
        const gy = Math.floor((from.z + dir.z * d) / CELL);
        if (!Number.isFinite(gx) || !Number.isFinite(gy)) break;
        if (gx < 0 || gy < 0 || gx >= grid.maxSize || gy >= grid.maxSize) continue;
        if (grid.cells[gy][gx] !== EMPTY) break;
        lastFree = [gx, gy];
    }
    if (!lastFree) return;
    const [tx, ty] = lastFree;
    camera.setPosition(tx * CELL, grid.levels[ty][tx] * LEVEL_STEP + eyeHeight, ty * CELL);
}

// --- Téléportation par clic souris (desktop) -------------------------------------------
document.addEventListener('mousedown', (e) => {
    if (!canPointerLock || !locked || e.button !== 0) return;
    teleportFromScreen(e.clientX, e.clientY);
});
