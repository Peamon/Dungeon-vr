/// Construction de la géométrie 3D dans PlayCanvas : portage du
/// DungeonBuilder C# (planchers/murs à hauteur variable, portes, piliers,
/// marches d'escalier, lumières de salles, marqueurs entrée/sortie).
import { EMPTY, ROOM, DOOR, STAIRS, LEVEL_STEP } from './dungeon.js';
import { roomClusters } from './dungeon.js';

export const CELL = 4.0;

export function makeMaterials() {
    const mat = (r, g, b) => {
        const m = new pc.StandardMaterial();
        m.diffuse = new pc.Color(r, g, b);
        m.specular = new pc.Color(0.05, 0.05, 0.05);
        m.shininess = 24;
        m.update();
        return m;
    };
    return {
        floor:  mat(0.35, 0.32, 0.26),
        wall:   mat(0.46, 0.43, 0.39),
        pillar: mat(0.30, 0.27, 0.24),
        door:   mat(0.55, 0.35, 0.15),
        stairs: mat(0.42, 0.33, 0.22),
        entry:  mat(0.10, 0.80, 0.20),
        exit:   mat(0.90, 0.15, 0.10),
    };
}

function box(parent, m, cx, cy, cz, sx, sy, sz) {
    const e = new pc.Entity();
    e.addComponent('render', { type: 'box' });
    e.render.material = m;
    e.setPosition(cx, cy, cz);
    e.setLocalScale(sx, sy, sz);
    parent.addChild(e);
    return e;
}

const fyOf = (g, x, y) => g.levels[y][x] * LEVEL_STEP;

/// Construit toute la scène du donjon sous une entité racine.
export function buildDungeon(app, g, seed, wallHeight = 4) {
    const root = new pc.Entity('Dungeon');
    app.root.addChild(root);
    const mats = makeMaterials();
    const clusters = roomClusters(g, seed);

    const clusterOf = new Map();
    for (const cl of clusters)
        for (const [x, y] of cl.cells) clusterOf.set(y * 100000 + x, cl);

    for (let y = 0; y < g.maxSize; y++) {
        for (let x = 0; x < g.maxSize; x++) {
            const t = g.cells[y][x];
            if (t === EMPTY) continue;
            const wx = x * CELL, wz = y * CELL;
            const fy = fyOf(g, x, y);

            if ([g.entry, g.exit].some(([ex, ey]) => ex === x && ey === y)) {
                const isEntry = g.entry[0] === x && g.entry[1] === y;
                box(root, isEntry ? mats.entry : mats.exit,
                    wx, fy + 0.02, wz, CELL * 0.9, 0.04, CELL * 0.9);
                // Pas de continue : construire aussi le sol et les murs.
            }

            if (t === DOOR) {
                box(root, mats.floor, wx, fy - 0.5, wz, CELL, 1, CELL);
                box(root, mats.door, wx, fy + 1.5, wz, CELL * 0.6, 3, CELL * 0.3);
                continue;
            }

            if (t === STAIRS) {
                const lvl = g.levels[y][x];
                let high = null;
                for (const [dx, dy] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) {
                    const nx = x + dx, ny = y + dy;
                    if (g.inBounds(nx, ny) && g.cells[ny][nx] !== EMPTY && g.levels[ny][nx] === lvl + 1) {
                        high = [dx, dy];
                        break;
                    }
                }
                if (high === null) {
                    box(root, mats.stairs, wx, fy - 0.5, wz, CELL, 1, CELL);
                } else {
                    const [dx, dy] = high;
                    for (let i = 0; i < 4; i++) {
                        const top = fy + LEVEL_STEP * (i + 1) / 4.0;
                        box(root, mats.stairs,
                            wx + dx * CELL * (i - 1.5) / 4.0, (fy + top) / 2.0,
                            wz + dy * CELL * (i - 1.5) / 4.0,
                            dy !== 0 ? CELL : CELL / 4.0, top - fy,
                            dx !== 0 ? CELL : CELL / 4.0);
                    }
                }
                box(root, mats.wall, wx, fy + wallHeight, wz, CELL, 1, CELL);
                for (const [dx, dy] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) {
                    const nx = x + dx, ny = y + dy;
                    const border = !g.inBounds(nx, ny);
                    if (border || g.cells[ny][nx] === EMPTY) {
                        const ox = dx * CELL / 2, oz = dy * CELL / 2;
                        box(root, mats.wall, wx + ox, fy + wallHeight / 2.0, wz + oz,
                            dx === 0 ? CELL : 0.5, wallHeight, dy === 0 ? CELL : 0.5);
                    }
                }
                continue;
            }

            const cl = t === ROOM ? clusterOf.get(y * 100000 + x) : null;
            const height = cl ? cl.height : wallHeight;
            const fy2 = fy;

            box(root, mats.floor, wx, fy2 - 0.5, wz, CELL, 1, CELL);
            box(root, mats.wall, wx, fy2 + height, wz, CELL, 1, CELL);

            if (cl && cl.hasPillars &&
                (x - cl.min[0]) % 2 === 1 && (y - cl.min[1]) % 2 === 1) {
                const inner = [[-1, 0], [1, 0], [0, -1], [0, 1]].every(([dx, dy]) => {
                    const nx = x + dx, ny = y + dy;
                    return g.inBounds(nx, ny) && g.cells[ny][nx] === ROOM;
                });
                if (inner)
                    box(root, mats.pillar, wx, fy2 + height / 2.0, wz, 0.7, height, 0.7);
            }

            for (const [dx, dy] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) {
                const nx = x + dx, ny = y + dy;
                const ox = dx * CELL / 2, oz = dy * CELL / 2;
                const border = !g.inBounds(nx, ny);
                if (border || g.cells[ny][nx] === EMPTY) {
                    box(root, mats.wall, wx + ox, fy2 + height / 2.0, wz + oz,
                        dx === 0 ? CELL : 0.5, height, dy === 0 ? CELL : 0.5);
                } else {
                    const fyNb = fyOf(g, nx, ny);
                    if (fyNb < fy2 - 0.01)
                        box(root, mats.wall, wx + ox, (fy2 + fyNb) / 2.0, wz + oz,
                            dx === 0 ? CELL : 0.5, fy2 - fyNb, dy === 0 ? CELL : 0.5);
                }
            }
        }
    }

    for (const cl of clusters) {
        if (!cl.isLit) continue;
        const cx = (cl.min[0] + cl.max[0]) / 2.0 * CELL;
        const cz = (cl.min[1] + cl.max[1]) / 2.0 * CELL;
        const lv = g.levels[cl.cells[0][1]][cl.cells[0][0]];
        const light = new pc.Entity('RoomLight');
        light.addComponent('light', {
            type: 'point',
            color: new pc.Color(1.0, 0.85, 0.6),
            intensity: 2.2,
            range: 18
        });
        light.setPosition(cx, lv * LEVEL_STEP + cl.height - 0.6, cz);
        root.addChild(light);
    }

    return { root, clusters };
}
