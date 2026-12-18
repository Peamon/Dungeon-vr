/// Construction de la géométrie 3D dans PlayCanvas : portage du
/// DungeonBuilder C# (planchers/murs à hauteur variable, portes, piliers,
/// marches d'escalier, lumières de salles, marqueurs entrée/sortie).
import { EMPTY, ROOM, STAIRS, LEVEL_STEP } from './dungeon.js';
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
    const wall = mat(0.46, 0.43, 0.39);
    // Un léger recouvrement visuel entre les blocs évite les fentes subpixel
    // aux jonctions, notamment aux coins et au-dessus des portes.
    wall.seamOverlap = 0.02;
    return {
        floor:  mat(0.35, 0.32, 0.26),
        wall,
        pillar: mat(0.30, 0.27, 0.24),
        door:   mat(0.55, 0.35, 0.15),
        doorFrame: mat(0.28, 0.18, 0.10),
        stairs: mat(0.42, 0.33, 0.22),
        entry:  mat(0.10, 0.80, 0.20),
        exit:   mat(0.90, 0.15, 0.10),
    };
}

function box(parent, m, cx, cy, cz, sx, sy, sz, collisionBoxes = null) {
    const e = new pc.Entity();
    e.addComponent('render', { type: 'box' });
    e.render.material = m;
    e.setPosition(cx, cy, cz);
    const overlap = m.seamOverlap || 0;
    e.setLocalScale(sx + overlap, sy + overlap, sz + overlap);
    parent.addChild(e);
    // Le contrôleur utilise les volumes PlayCanvas calculés depuis la même
    // géométrie que le rendu, pour garder collision et murs parfaitement alignés.
    if (collisionBoxes) {
        collisionBoxes.push(new pc.BoundingBox(
            new pc.Vec3(cx, cy, cz),
            new pc.Vec3(sx / 2, sy / 2, sz / 2)
        ));
    }
    return e;
}

const fyOf = (g, x, y) => g.levels[y][x] * LEVEL_STEP;

function buildDoor(root, mats, x, z, floorY, horizontal, wallHeight, ceilingTop, collisionBoxes) {
    const openingWidth = CELL * 0.80;
    const openingHeight = Math.min(3.2, wallHeight - 0.5);
    const frameDepth = 0.30;
    const postThickness = 0.22;
    const headerHeight = 0.24;
    const leafThickness = 0.30;
    const leafHeight = openingHeight - headerHeight;
    // Les vantaux couvrent toute la largeur intérieure du cadre, sans fente
    // visible entre le battant et les montants.
    const leafWidth = openingWidth;
    const halfLeafWidth = leafWidth / 2;
    const sideOffset = openingWidth / 2 + postThickness / 2;
    const frameHeight = openingHeight;
    const lateralX = horizontal ? 0 : 1;
    const lateralZ = horizontal ? 1 : 0;
    const postScaleX = horizontal ? frameDepth : postThickness;
    const postScaleZ = horizontal ? postThickness : frameDepth;
    const leafScaleX = horizontal ? leafThickness : halfLeafWidth;
    const leafScaleZ = horizontal ? halfLeafWidth : leafThickness;
    const headerScaleX = horizontal ? frameDepth : openingWidth + postThickness;
    const headerScaleZ = horizontal ? openingWidth + postThickness : frameDepth;

    // Deux montants et un linteau définissent une ouverture de porte nette.
    for (const side of [-1, 1]) {
        box(root, mats.doorFrame,
            x + lateralX * side * sideOffset,
            floorY + frameHeight / 2,
            z + lateralZ * side * sideOffset,
            postScaleX, frameHeight, postScaleZ, collisionBoxes);
    }
    box(root, mats.doorFrame, x, floorY + openingHeight - headerHeight / 2, z,
        headerScaleX, headerHeight, headerScaleZ, collisionBoxes);

    const ceilingBottom = ceilingTop - 0.5;
    const capHeight = ceilingBottom - openingHeight;
    if (capHeight > 0.01) {
        box(root, mats.wall, x, floorY + openingHeight + capHeight / 2, z,
            horizontal ? 0.5 : openingWidth + postThickness,
            capHeight,
            horizontal ? openingWidth + postThickness : 0.5,
            collisionBoxes);
    }

    // Les murs de salle sautent toute l'arête pour créer le passage de porte.
    // Ces petites joues ferment l'espace restant entre cadre et coins du mur.
    const sideStripWidth = CELL / 2 - (sideOffset + postThickness / 2);
    if (sideStripWidth > 0.01) {
        const sideStripOffset = CELL / 2 - sideStripWidth / 2;
        const sideStripHeight = ceilingBottom - floorY;
        for (const side of [-1, 1]) {
            box(root, mats.wall,
                x + lateralX * side * sideStripOffset,
                floorY + sideStripHeight / 2,
                z + lateralZ * side * sideStripOffset,
                horizontal ? 0.5 : sideStripWidth,
                sideStripHeight,
                horizontal ? sideStripWidth : 0.5,
                collisionBoxes);
        }
    }

    // Deux vantaux montés sur des pivots permettent une ouverture réelle.
    const hinges = [];
    const leafCollisionBoxes = [];
    for (const side of [-1, 1]) {
        const hinge = new pc.Entity('DoorHinge');
        hinge.setPosition(
            x + lateralX * side * halfLeafWidth,
            floorY,
            z + lateralZ * side * halfLeafWidth
        );
        root.addChild(hinge);

        const leaf = new pc.Entity('DoorLeaf');
        leaf.addComponent('render', { type: 'box' });
        leaf.render.material = mats.door;
        const offsetX = -lateralX * side * halfLeafWidth / 2;
        const offsetZ = -lateralZ * side * halfLeafWidth / 2;
        leaf.setLocalPosition(offsetX, leafHeight / 2, offsetZ);
        leaf.setLocalScale(leafScaleX, leafHeight, leafScaleZ);
        hinge.addChild(leaf);

        leafCollisionBoxes.push(new pc.BoundingBox(
            new pc.Vec3(x + lateralX * side * halfLeafWidth / 2,
                floorY + leafHeight / 2,
                z + lateralZ * side * halfLeafWidth / 2),
            new pc.Vec3(leafScaleX / 2, leafHeight / 2, leafScaleZ / 2)
        ));
        hinges.push({ entity: hinge, side });
    }

    return { x, z, hinges, leafCollisionBoxes, openAngle: 0, targetOpen: false };
}

/// Construit toute la scène du donjon sous une entité racine.
export function buildDungeon(app, g, seed, wallHeight = 4) {
    const root = new pc.Entity('Dungeon');
    app.root.addChild(root);
    const collisionBoxes = [];
    const doors = [];
    const mats = makeMaterials();
    const clusters = roomClusters(g, seed);

    const clusterOf = new Map();
    for (const cl of clusters)
        for (const [x, y] of cl.cells) clusterOf.set(y * 100000 + x, cl);

    // Chaque escalier n'ouvre que sur son palier bas et son palier haut.
    // Les autres cellules voisines sont des côtés de cage d'escalier à fermer.
    const stairLinks = new Map();
    const directions = [[0, -1], [0, 1], [-1, 0], [1, 0]];
    for (let y = 0; y < g.maxSize; y++) {
        for (let x = 0; x < g.maxSize; x++) {
            if (g.cells[y][x] !== STAIRS) continue;
            const level = g.levels[y][x];
            const highOptions = directions.filter(([dx, dy]) =>
                g.inBounds(x + dx, y + dy) && g.cells[y + dy][x + dx] !== EMPTY &&
                g.levels[y + dy][x + dx] === level + 1);
            const high = highOptions.find(([dx, dy]) =>
                g.inBounds(x - dx, y - dy) && g.cells[y - dy][x - dx] !== EMPTY &&
                g.levels[y - dy][x - dx] === level) || highOptions[0] || null;
            let low = null;
            if (high) {
                const opposite = [-high[0], -high[1]];
                const ox = x + opposite[0], oy = y + opposite[1];
                if (g.inBounds(ox, oy) && g.cells[oy][ox] !== EMPTY && g.levels[oy][ox] === level) {
                    low = opposite;
                }
            }
            if (!low) {
                low = directions.find(([dx, dy]) => {
                    const nx = x + dx, ny = y + dy;
                    return g.inBounds(nx, ny) && g.cells[ny][nx] !== EMPTY &&
                        g.levels[ny][nx] === level && (!high || dx !== high[0] || dy !== high[1]);
                }) || null;
            }
            stairLinks.set(y * 100000 + x, { high, low });
        }
    }

    const doorEdgeKey = (x, y, dx, dy) => `${x},${y},${dx},${dy}`;
    const doorwayKeys = new Set((g.doorways || []).map(({ roomX, roomY, dx, dy }) =>
        doorEdgeKey(roomX, roomY, dx, dy)));
    for (const doorway of g.doorways || []) {
        const { roomX, roomY, dx, dy } = doorway;
        // Les cellules sont centrées sur x * CELL et y * CELL.
        // Le seuil se place donc exactement à mi-distance des deux centres.
        const wx = (roomX + dx * 0.5) * CELL;
        const wz = (roomY + dy * 0.5) * CELL;
        const roomFloor = fyOf(g, roomX, roomY);
        const roomHeight = clusterOf.get(roomY * 100000 + roomX)?.height ?? wallHeight;
        const corridorX = roomX + dx, corridorY = roomY + dy;
        const corridorTop = fyOf(g, corridorX, corridorY) + wallHeight;
        const thresholdCeilingTop = Math.max(roomFloor + roomHeight, corridorTop);
        doors.push(buildDoor(root, mats, wx, wz, fyOf(g, roomX, roomY), dx !== 0,
            wallHeight, thresholdCeilingTop, collisionBoxes));
    }

    const heightAtCell = (x, y) => {
        if (g.cells[y][x] !== ROOM) return wallHeight;
        return clusterOf.get(y * 100000 + x)?.height ?? wallHeight;
    };
    const ceilingTopAtCell = (x, y) => {
        const floorY = fyOf(g, x, y);
        if (g.cells[y][x] === STAIRS && stairLinks.get(y * 100000 + x)?.high)
            return floorY + wallHeight + LEVEL_STEP;
        return floorY + heightAtCell(x, y);
    };
    const wallBetweenCells = (x, y, dx, dy, nx, ny) => {
        const floorA = fyOf(g, x, y), floorB = fyOf(g, nx, ny);
        const bottom = Math.min(floorA, floorB);
        // Les cloisons contre une cage d'escalier montent jusqu'à son plafond
        // relevé. Sinon une fente reste ouverte au-dessus du mur latéral.
        const top = Math.max(ceilingTopAtCell(x, y), ceilingTopAtCell(nx, ny));
        const cx = (x + dx * 0.5) * CELL, cz = (y + dy * 0.5) * CELL;
        box(root, mats.wall, cx, (bottom + top) / 2, cz,
            dx === 0 ? CELL : 0.5, top - bottom, dy === 0 ? CELL : 0.5, collisionBoxes);
    };
    const ownsSharedEdge = (dx, dy) => dx > 0 || (dx === 0 && dy > 0);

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

            if (t === STAIRS) {
                const link = stairLinks.get(y * 100000 + x);
                const high = link?.high || null;
                const low = link?.low || null;
                const lvl = g.levels[y][x];
                const ceilingOffset = high === null ? 0 : LEVEL_STEP;
                const stairWallHeight = wallHeight + ceilingOffset;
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
                // Le plafond suit la hauteur du palier haut : sinon il reste
                // au niveau bas et réduit le passage à environ 2 m en haut.
                box(root, mats.wall, wx, fy + ceilingOffset + wallHeight, wz, CELL, 1, CELL, collisionBoxes);
                for (const [dx, dy] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) {
                    const nx = x + dx, ny = y + dy;
                    const border = !g.inBounds(nx, ny);
                    if (border || g.cells[ny][nx] === EMPTY) {
                        const ox = dx * CELL / 2, oz = dy * CELL / 2;
                        box(root, mats.wall, wx + ox, fy + stairWallHeight / 2.0, wz + oz,
                            dx === 0 ? CELL : 0.5, stairWallHeight, dy === 0 ? CELL : 0.5, collisionBoxes);
                    } else if ((high && dx === high[0] && dy === high[1]) ||
                               (low && dx === low[0] && dy === low[1])) {
                        // Le passage reste ouvert sous le linteau. Les plafonds
                        // bas et haut n'étant pas à la même cote, on remplit
                        // l'interstice au-dessus du seuil pour éviter de voir
                        // le vide noir par-dessus la cloison.
                        const stairCeiling = ceilingTopAtCell(x, y);
                        const landingCeiling = ceilingTopAtCell(nx, ny);
                        const bottom = Math.min(stairCeiling, landingCeiling) + 0.5;
                        const top = Math.max(stairCeiling, landingCeiling) - 0.5;
                        if (top > bottom + 0.01) {
                            const cx = (x + dx * 0.5) * CELL;
                            const cz = (y + dy * 0.5) * CELL;
                            box(root, mats.wall, cx, (bottom + top) / 2, cz,
                                dx === 0 ? CELL : 0.5, top - bottom,
                                dy === 0 ? CELL : 0.5, collisionBoxes);
                        }
                    } else {
                        wallBetweenCells(x, y, dx, dy, nx, ny);
                    }
                }
                continue;
            }

            const cl = t === ROOM ? clusterOf.get(y * 100000 + x) : null;
            const height = cl ? cl.height : wallHeight;
            const fy2 = fy;

            box(root, mats.floor, wx, fy2 - 0.5, wz, CELL, 1, CELL);
            box(root, mats.wall, wx, fy2 + height, wz, CELL, 1, CELL, collisionBoxes);

            if (cl && cl.hasPillars &&
                (x - cl.min[0]) % 2 === 1 && (y - cl.min[1]) % 2 === 1) {
                const inner = [[-1, 0], [1, 0], [0, -1], [0, 1]].every(([dx, dy]) => {
                    const nx = x + dx, ny = y + dy;
                    return g.inBounds(nx, ny) && g.cells[ny][nx] === ROOM;
                });
                if (inner)
                    box(root, mats.pillar, wx, fy2 + height / 2.0, wz, 0.7, height, 0.7, collisionBoxes);
            }

            for (const [dx, dy] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) {
                const nx = x + dx, ny = y + dy;
                const ox = dx * CELL / 2, oz = dy * CELL / 2;
                const border = !g.inBounds(nx, ny);
                if (border || g.cells[ny][nx] === EMPTY) {
                    box(root, mats.wall, wx + ox, fy2 + height / 2.0, wz + oz,
                        dx === 0 ? CELL : 0.5, height, dy === 0 ? CELL : 0.5, collisionBoxes);
                } else if (g.cells[ny][nx] === STAIRS) {
                    // La cellule escalier construit elle-même ses murs latéraux.
                    continue;
                } else if (t === ROOM && g.cells[ny][nx] !== ROOM) {
                    const sameFloor = Math.abs(fyOf(g, nx, ny) - fy2) <= 0.01;
                    if (sameFloor && doorwayKeys.has(doorEdgeKey(x, y, dx, dy))) continue;
                    // Une cloison au raccord de niveaux doit monter jusqu'au
                    // plafond le plus haut : le simple dénivelé laissait voir
                    // par-dessus le mur depuis le palier supérieur.
                    wallBetweenCells(x, y, dx, dy, nx, ny);
                } else if (t === ROOM && g.cells[ny][nx] === ROOM &&
                           clusterOf.get(y * 100000 + x) !== clusterOf.get(ny * 100000 + nx)) {
                    if (ownsSharedEdge(dx, dy)) wallBetweenCells(x, y, dx, dy, nx, ny);
                } else if (t !== ROOM && g.cells[ny][nx] === ROOM) {
                    // Le mur partagé est construit depuis la salle, une seule fois.
                    continue;
                } else {
                    const fyNb = fyOf(g, nx, ny);
                    if (Math.abs(fyNb - fy2) > 0.01) {
                        if (ownsSharedEdge(dx, dy)) wallBetweenCells(x, y, dx, dy, nx, ny);
                    }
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

    return { root, clusters, collisionBoxes, doors };
}
