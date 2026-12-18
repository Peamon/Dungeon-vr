import { DungeonGenerator, EMPTY, STAIRS, LEVEL_STEP } from '../js/dungeon.js';
import { buildDungeon, CELL } from '../js/builder.js';

const canvas = document.getElementById('scan-canvas');
const status = document.getElementById('status');
const MAGENTA = [255, 0, 255];

const app = new pc.Application(canvas, {
    graphicsDeviceOptions: {
        antialias: false,
        alpha: false,
        preserveDrawingBuffer: true,
        powerPreference: 'low-power'
    }
});
app.setCanvasResolution(pc.RESOLUTION_FIXED, canvas.width, canvas.height);
app.scene.ambientLight = new pc.Color(0.25, 0.25, 0.3);
app.scene.fog = pc.FOG_NONE;

const sun = new pc.Entity('ScanSun');
sun.addComponent('light', {
    type: 'directional', color: new pc.Color(1, 0.95, 0.85), intensity: 0.6
});
sun.setEulerAngles(-50, 35, 0);
app.root.addChild(sun);

const camera = new pc.Entity('ScanCamera');
camera.addComponent('camera', {
    clearColor: new pc.Color(1, 0, 1),
    farClip: 400,
    fov: 75
});
app.root.addChild(camera);
app.start();

function mulberry32(seed) {
    let t = seed >>> 0;
    return () => {
        t += 0x6D2B79F5;
        let x = t;
        x = Math.imul(x ^ (x >>> 15), x | 1);
        x ^= x + Math.imul(x ^ (x >>> 7), x | 61);
        return ((x ^ (x >>> 14)) >>> 0) / 4294967296;
    };
}

function waitFrames(count = 2) {
    return new Promise((resolve) => {
        const tick = () => count-- <= 0 ? resolve() : requestAnimationFrame(tick);
        requestAnimationFrame(tick);
    });
}

function floorAtSample(grid, x, y, random) {
    const level = grid.levels[y][x];
    if (grid.cells[y][x] !== STAIRS) return level * LEVEL_STEP;
    const high = [[0, -1], [0, 1], [-1, 0], [1, 0]].find(([dx, dy]) => {
        const nx = x + dx, ny = y + dy;
        return nx >= 0 && ny >= 0 && nx < grid.maxSize && ny < grid.maxSize &&
            grid.cells[ny][nx] !== EMPTY && grid.levels[ny][nx] === level + 1;
    });
    // Le milieu de la rampe teste aussi les raccords vus depuis l'escalier.
    return level * LEVEL_STEP + (high ? (0.65 + random() * 0.7) * LEVEL_STEP : 0);
}

function randomWalkableCells(grid) {
    const cells = [];
    for (let y = 1; y < grid.maxSize - 1; y++) {
        for (let x = 1; x < grid.maxSize - 1; x++) {
            if (grid.cells[y][x] !== EMPTY) cells.push([x, y]);
        }
    }
    return cells;
}

function scanView(gl, pixels) {
    gl.finish();
    gl.readPixels(0, 0, canvas.width, canvas.height, gl.RGBA, gl.UNSIGNED_BYTE, pixels);
    let count = 0;
    let minX = canvas.width, minY = canvas.height, maxX = -1, maxY = -1;
    for (let i = 0; i < pixels.length; i += 4) {
        // La couleur de fond est absente des matériaux : un pixel de cette
        // teinte indique qu'un rayon de caméra atteint le vide/ciel.
        if (pixels[i] < 245 || pixels[i + 1] > 8 || pixels[i + 2] < 245) continue;
        count++;
        const px = (i / 4) % canvas.width;
        const py = Math.floor(i / 4 / canvas.width);
        minX = Math.min(minX, px); minY = Math.min(minY, py);
        maxX = Math.max(maxX, px); maxY = Math.max(maxY, py);
    }
    return { count, bounds: count ? [minX, minY, maxX, maxY] : null };
}

window.runHoleScan = async ({ dungeonCount = 200, viewsPerDungeon = 16, firstSeed = 1996 } = {}) => {
    const gd = app.graphicsDevice;
    const gl = gd.gl;
    const pixels = new Uint8Array(canvas.width * canvas.height * 4);
    const holes = [];
    let previousRoot = null;
    let viewsScanned = 0;

    for (let dungeonIndex = 0; dungeonIndex < dungeonCount; dungeonIndex++) {
        if (previousRoot) previousRoot.destroy();

        const seed = dungeonIndex === 0 ? firstSeed : firstSeed + dungeonIndex * 7919;
        const random = mulberry32(seed ^ 0xA341316C);
        const rooms = 7 + Math.floor(random() * 8);
        const caves = Math.floor(random() * 5);
        const generator = new DungeonGenerator(64, seed);
        const grid = generator.generate(rooms, 5, 20, caves, true);
        previousRoot = buildDungeon(app, grid, seed).root;
        const cells = randomWalkableCells(grid);

        for (let viewIndex = 0; viewIndex < viewsPerDungeon && cells.length; viewIndex++) {
            const [x, y] = cells[Math.floor(random() * cells.length)];
            const worldX = x * CELL + (random() - 0.5) * 0.8;
            const worldZ = y * CELL + (random() - 0.5) * 0.8;
            const floorY = floorAtSample(grid, x, y, random);
            const pitchSet = [0, 25, -25, 48, -48, 68, -68];
            const pitch = pitchSet[Math.floor(random() * pitchSet.length)];
            const yaw = random() * 360;

            camera.setPosition(worldX, floorY + 1.6, worldZ);
            camera.setEulerAngles(pitch, yaw, 0);
            await waitFrames(2);

            const result = scanView(gl, pixels);
            viewsScanned++;
            if (result.count > 0) {
                holes.push({
                    seed, rooms, caves, x, y, type: grid.cells[y][x],
                    level: grid.levels[y][x],
                    camera: [Number(worldX.toFixed(2)), Number((floorY + 1.6).toFixed(2)), Number(worldZ.toFixed(2))],
                    yaw: Number(yaw.toFixed(1)), pitch,
                    magentaPixels: result.count,
                    bounds: result.bounds
                });
            }
        }

        if ((dungeonIndex + 1) % 10 === 0) {
            status.textContent = `Donjons ${dungeonIndex + 1}/${dungeonCount} — vues ${viewsScanned} — fuites ${holes.length}`;
            console.log(status.textContent);
            await waitFrames(1);
        }
    }

    const report = {
        color: '#ff00ff',
        dungeonCount,
        viewsPerDungeon,
        viewsScanned,
        holes,
        uniqueSeeds: [...new Set(holes.map((hole) => hole.seed))]
    };
    status.textContent = JSON.stringify(report);
    window.__holeScanReport = report;
    return report;
};

window.renderHoleCase = async (sample) => {
    const root = new DungeonGenerator(64, sample.seed)
        .generate(sample.rooms, 5, 20, sample.caves, true);
    const built = buildDungeon(app, root, sample.seed);
    camera.setPosition(...sample.camera);
    camera.setEulerAngles(sample.pitch, sample.yaw, 0);
    await waitFrames(3);
    app.graphicsDevice.gl.finish();
    const enlarged = document.createElement('canvas');
    enlarged.width = canvas.width * 4;
    enlarged.height = canvas.height * 4;
    const context = enlarged.getContext('2d');
    context.imageSmoothingEnabled = false;
    context.drawImage(canvas, 0, 0, enlarged.width, enlarged.height);
    return enlarged.toDataURL('image/png');
};

status.textContent = 'ready';
