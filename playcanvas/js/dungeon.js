/// Générateur de donjons style Daggerfall : portage fidèle du C#
/// (DungeonGenerator + CaveCarver). Grille 2D de placement, niveaux de
/// plancher par cellule (élévation à la Daggerfall), tout déterministe.
import { NetRandom } from './rng.js';

export const EMPTY = 0;
export const CORRIDOR = 1;
export const ROOM = 2;
export const DOOR = 3;
export const STAIRS = 4;

export const MAX_LEVEL = 3;
export const STAIR_CHANCE = 0.25;
export const LEVEL_STEP = 2.0;

const DIRS = [[0, 1], [0, -1], [-1, 0], [1, 0]]; // up, down, left, right (comme le C#)

export class Grid {
    constructor(maxSize, seed) {
        this.maxSize = maxSize;
        this.seed = seed;
        this.cells = Array.from({ length: maxSize }, () => new Array(maxSize).fill(EMPTY));
        this.levels = Array.from({ length: maxSize }, () => new Array(maxSize).fill(0));
        this.roomsPlaced = 0;
        this.entry = [0, 0];
        this.exit = [0, 0];
    }

    inBounds(x, y) {
        return x >= 0 && x < this.maxSize && y >= 0 && y < this.maxSize;
    }

    isFree(x, y, w, h) {
        for (let dy = 0; dy < h; dy++)
            for (let dx = 0; dx < w; dx++) {
                if (!this.inBounds(x + dx, y + dy)) return false;
                if (this.cells[y + dy][x + dx] !== EMPTY) return false;
            }
        return true;
    }

    stamp(x, y, w, h, type, level = 0) {
        for (let dy = 0; dy < h; dy++)
            for (let dx = 0; dx < w; dx++) {
                const cx = x + dx, cy = y + dy;
                if (this.inBounds(cx, cy)) {
                    this.cells[cy][cx] = type;
                    this.levels[cy][cx] = level;
                }
            }
    }

    cellsOfType(type) {
        const out = [];
        for (let y = 0; y < this.maxSize; y++)
            for (let x = 0; x < this.maxSize; x++)
                if (this.cells[y][x] === type) out.push([x, y]);
        return out;
    }
}

export class DungeonGenerator {
    constructor(maxSize, seed) {
        this.maxSize = Math.max(8, maxSize);
        this.rng = new NetRandom(seed);
        this.grid = new Grid(this.maxSize, seed);
    }

    randomDir() {
        return DIRS[this.rng.next(4)];
    }

    generate(targetRooms = 8, minCorridor = 5, maxCorridor = 20, caveRooms = 0, fixed = true) {
        const rng = this.rng, g = this.grid;
        const center = this.maxSize >> 1;
        g.entry = [center, center];
        g.stamp(center - 1, center - 1, 3, 3, ROOM);
        g.roomsPlaced = 1;

        const walkers = [[g.entry, this.randomDir(), 0]];
        let attempts = 0;
        while (g.roomsPlaced < targetRooms && attempts < targetRooms * 40) {
            attempts++;
            const [start, , startLevel] = walkers[rng.next(walkers.length)];
            const length = rng.next(minCorridor, maxCorridor + 1);
            const walker = this.walkCorridor(start, this.randomDir(), length, startLevel);
            if (walker !== null) {
                walkers.push(walker);
                this.tryPlaceRoom(walker[0], walker[2], fixed);
            }
        }

        if (caveRooms > 0) new CaveCarver().carve(g, rng, caveRooms);

        this.placeDoors();
        g.exit = this.findFurthestRoomCenter();
        return g;
    }

    walkCorridor(start, initialDir, totalLength, startLevel) {
        const rng = this.rng, g = this.grid;
        let pos = start, d = initialDir, walked = 0;
        let level = startLevel, stairsPending = false, stairsBase = startLevel;

        while (walked < totalLength) {
            const segment = Math.min(rng.next(2, 6), totalLength - walked);
            for (let s = 0; s < segment; s++) {
                let next = [pos[0] + d[0], pos[1] + d[1]];
                if (!g.inBounds(next[0], next[1])) {
                    d = this.randomDir();
                    next = [pos[0] + d[0], pos[1] + d[1]];
                    if (!g.inBounds(next[0], next[1]))
                        return walked > 0 ? [pos, d, level] : null;
                }
                if (g.cells[next[1]][next[0]] === EMPTY) {
                    if (stairsPending) {
                        g.cells[next[1]][next[0]] = STAIRS;
                        g.levels[next[1]][next[0]] = stairsBase;
                        stairsPending = false;
                    } else {
                        g.cells[next[1]][next[0]] = CORRIDOR;
                        g.levels[next[1]][next[0]] = level;
                    }
                }
                pos = next;
                walked++;
            }
            // Entre deux segments, le couloir peut changer de niveau :
            // la prochaine cellule creusée sera un escalier entre les deux paliers.
            if (rng.nextDouble() < STAIR_CHANCE) {
                const newLevel = Math.min(Math.max(level + (rng.next(2) === 0 ? 1 : -1), 0), MAX_LEVEL);
                if (newLevel !== level) {
                    stairsBase = Math.min(level, newLevel);
                    level = newLevel;
                    stairsPending = true;
                }
            }
            d = this.randomDir();
        }
        return [pos, d, level];
    }

    tryPlaceRoom(nearPos, level, fixed) {
        const rng = this.rng, g = this.grid;
        const w = rng.next(4, 9), h = rng.next(4, 9);
        const x = Math.min(Math.max(nearPos[0] - (w >> 1), 0), this.maxSize - w);
        const y = Math.min(Math.max(nearPos[1] - (h >> 1), 0), this.maxSize - h);

        for (let dy = -1; dy <= h; dy++)
            for (let dx = -1; dx <= w; dx++) {
                const cx = x + dx, cy = y + dy;
                if (g.inBounds(cx, cy) && g.cells[cy][cx] === ROOM) return false;
            }

        if (!fixed && !g.isFree(x, y, w, h)) return false;

        g.stamp(x, y, w, h, ROOM, level);
        g.roomsPlaced++;
        return true;
    }

    placeDoors() {
        const g = this.grid;
        for (let y = 1; y < g.maxSize - 1; y++)
            for (let x = 1; x < g.maxSize - 1; x++) {
                if (g.cells[y][x] !== CORRIDOR) continue;
                const c = g.cells;
                const horizontal = (c[y][x - 1] === ROOM && c[y][x + 1] === CORRIDOR) ||
                                   (c[y][x - 1] === CORRIDOR && c[y][x + 1] === ROOM);
                const vertical = (c[y - 1][x] === ROOM && c[y + 1][x] === CORRIDOR) ||
                                 (c[y - 1][x] === CORRIDOR && c[y + 1][x] === ROOM);
                if (horizontal !== vertical && (horizontal || vertical)) g.cells[y][x] = DOOR;
            }
    }

    findFurthestRoomCenter() {
        const g = this.grid;
        const rooms = g.cellsOfType(ROOM);
        if (rooms.length === 0) return g.entry;
        let best = g.entry, bestD = -1.0;
        const visited = new Set();
        for (const room of rooms) {
            if (visited.has(roomKey(room))) continue;
            const cluster = [];
            this.floodFillRoom(room, cluster, visited);
            const sx = cluster.reduce((s, c) => s + c[0], 0);
            const sy = cluster.reduce((s, c) => s + c[1], 0);
            const centroid = [Math.floor(sx / cluster.length), Math.floor(sy / cluster.length)];
            const d = Math.hypot(centroid[0] - g.entry[0], centroid[1] - g.entry[1]);
            if (d > bestD) { bestD = d; best = centroid; }
        }
        return best;
    }

    floodFillRoom(start, cluster, visited) {
        const g = this.grid;
        const stack = [start];
        while (stack.length > 0) {
            const cur = stack.pop();
            const key = roomKey(cur);
            if (visited.has(key)) continue;
            if (!g.inBounds(cur[0], cur[1]) || g.cells[cur[1]][cur[0]] !== ROOM) continue;
            visited.add(key);
            cluster.push(cur);
            stack.push([cur[0] + 1, cur[1]], [cur[0] - 1, cur[1]],
                       [cur[0], cur[1] + 1], [cur[0], cur[1] - 1]);
        }
    }
}

function roomKey([x, y]) { return y * 100000 + x; }

export class CaveCarver {
    static STEPS = 16;

    carve(g, rng, count, minRadius = 3, maxRadius = 7) {
        let placed = 0;
        const anchors = g.cellsOfType(ROOM);
        if (anchors.length === 0) return 0;
        let attempts = 0;
        while (placed < count && attempts < count * 30) {
            attempts++;
            const anchor = anchors[rng.next(anchors.length)];
            const anchorLevel = g.levels[anchor[1]][anchor[0]];
            const d = this.randomDir(rng);
            const dist = rng.next(4, 10);
            const center = [anchor[0] + d[0] * dist, anchor[1] + d[1] * dist];
            const radius = rng.next(minRadius, maxRadius + 1);
            if (this.tryStampCave(g, center, radius, rng, anchorLevel)) {
                this.connect(g, anchor, center, anchorLevel);
                anchors.push(center);
                placed++;
            }
        }
        return placed;
    }

    randomDir(rng) {
        return DIRS[rng.next(4)];
    }

    tryStampCave(g, center, radius, rng, level) {
        const margin = radius + 1;
        if (!g.inBounds(center[0] - margin, center[1] - margin)) return false;
        if (!g.inBounds(center[0] + margin, center[1] + margin)) return false;
        for (let dy = -margin; dy <= margin; dy++)
            for (let dx = -margin; dx <= margin; dx++)
                if (g.cells[center[1] + dy][center[0] + dx] === ROOM) return false;

        const profile = this.midpointDisplacement(rng);
        for (let dy = -radius; dy <= radius; dy++)
            for (let dx = -radius; dx <= radius; dx++) {
                const d = Math.sqrt(dx * dx + dy * dy);
                if (d > radius) continue;
                if (d <= this.radiusAt(profile, dx, dy, radius)) {
                    g.cells[center[1] + dy][center[0] + dx] = ROOM;
                    g.levels[center[1] + dy][center[0] + dx] = level;
                }
            }
        g.roomsPlaced++;
        return true;
    }

    radiusAt(profile, dx, dy, radius) {
        let angle = Math.atan2(dy, dx);
        if (angle < 0) angle += Math.PI * 2;
        const t = angle / (Math.PI * 2) * CaveCarver.STEPS;
        const i0 = Math.floor(t) % CaveCarver.STEPS;
        const i1 = (i0 + 1) % CaveCarver.STEPS;
        const f = t - Math.floor(t);
        const lo = profile[i0], hi = profile[i1];
        return (lo + (hi - lo) * f) * radius;
    }

    midpointDisplacement(rng) {
        const S = CaveCarver.STEPS;
        const samples = new Array(S + 1).fill(0.0);
        samples[0] = rng.nextDouble();
        samples[S] = samples[0];
        let scale = 0.7, step = S;
        while (step > 1) {
            const half = step >> 1;
            for (let i = half; i < S; i += step)
                samples[i] = (samples[i - half] + samples[i + half]) * 0.5
                           + (rng.nextDouble() - 0.5) * scale;
            step = half;
            scale *= 0.55;
        }
        const res = samples.slice(0, S);
        const mn = Math.min(...res), mx = Math.max(...res);
        const span = Math.max(1e-4, mx - mn);
        return res.map(v => 0.45 + (1.0 - 0.45) * ((v - mn) / span));
    }

    connect(g, from, to, level) {
        const pos = [from[0], from[1]];
        while (pos[0] !== to[0]) {
            pos[0] += pos[0] < to[0] ? 1 : -1;
            this.stampCorridor(g, pos, level);
        }
        while (pos[1] !== to[1]) {
            pos[1] += pos[1] < to[1] ? 1 : -1;
            this.stampCorridor(g, pos, level);
        }
    }

    stampCorridor(g, pos, level) {
        if (g.inBounds(pos[0], pos[1]) && g.cells[pos[1]][pos[0]] === EMPTY) {
            g.cells[pos[1]][pos[0]] = CORRIDOR;
            g.levels[pos[1]][pos[0]] = level;
        }
    }
}

/// Regroupe les cellules Room en salles connexes et tire, pour chacune, une
/// variation déterministe : hauteur de plafond, piliers, lumière.
/// (Portage de DungeonBuilder.BuildRoomClusters, même flux RNG.)
export function roomClusters(g, seed) {
    const rng = new NetRandom(seed ^ 0x5EED);
    const seen = new Set();
    const clusters = [];
    for (const cell of g.cellsOfType(ROOM)) {
        const key = roomKey(cell);
        if (seen.has(key)) continue;
        const stack = [cell], cl = [];
        while (stack.length > 0) {
            const cur = stack.pop();
            const k = roomKey(cur);
            if (seen.has(k)) continue;
            if (!g.inBounds(cur[0], cur[1]) || g.cells[cur[1]][cur[0]] !== ROOM) continue;
            seen.add(k);
            cl.push(cur);
            stack.push([cur[0] + 1, cur[1]], [cur[0] - 1, cur[1]],
                       [cur[0], cur[1] + 1], [cur[0], cur[1] - 1]);
        }
        const xs = cl.map(c => c[0]), ys = cl.map(c => c[1]);
        const w = Math.max(...xs) - Math.min(...xs) + 1;
        const h = Math.max(...ys) - Math.min(...ys) + 1;
        const height = 4 + rng.next(3);
        const hasPillars = w >= 5 && h >= 5 && cl.length >= 12 && rng.nextDouble() < 0.6;
        const isLit = rng.nextDouble() < 0.65;
        clusters.push({ cells: cl, min: [Math.min(...xs), Math.min(...ys)],
                        max: [Math.max(...xs), Math.max(...ys)], height, hasPillars, isLit });
    }
    return clusters;
}

export function stats(g) {
    const count = t => g.cells.flat().filter(c => c === t).length;
    const lvls = [];
    for (let y = 0; y < g.maxSize; y++)
        for (let x = 0; x < g.maxSize; x++)
            if (g.cells[y][x] !== EMPTY) lvls.push(g.levels[y][x]);
    return `salles=${g.roomsPlaced} couloir=${count(CORRIDOR)} portes=${count(DOOR)} ` +
           `escaliers=${count(STAIRS)} niveaux=[${Math.min(...lvls)}..${Math.max(...lvls)}] ` +
           `entree=[${g.entry}] sortie=[${g.exit}] (niv ${g.levels[g.exit[1]][g.exit[0]]})`;
}
