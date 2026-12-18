/// Validation du générateur PlayCanvas (sans navigateur) : déroule plusieurs
/// graines, vérifie la connectivité, les bornes, le repli des escaliers et
/// le déterminisme.
import { DungeonGenerator, roomClusters, stats,
         EMPTY, CORRIDOR, ROOM, DOOR, STAIRS } from '../js/dungeon.js';

function neighbors(x, y, s) {
    return [[x + 1, y], [x - 1, y], [x, y + 1], [x, y - 1]]
        .filter(([a, b]) => a >= 0 && b >= 0 && a < s && b < s);
}

function checkSeed(seed, rooms, caves) {
    const g = new DungeonGenerator(64, seed).generate(rooms, 5, 20, caves, true);

    if (g.roomsPlaced < 2) throw new Error('trop peu de salles');
    for (const row of g.levels)
        for (const l of row)
            if (l < 0 || l > 3) throw new Error('niveau hors bornes');

    // Entrée et sortie praticables
    if (g.cells[g.entry[1]][g.entry[0]] === EMPTY) throw new Error('entrée dans le vide');
    if (g.cells[g.exit[1]][g.exit[0]] === EMPTY) throw new Error('sortie dans le vide');

    // Connectivité : depuis l'entrée, on atteint la sortie en parcourant
    // toutes les cellules praticables (les niveaux ne bloquent pas le passage,
    // les ressauts muraux et le repli des escaliers restent franchissables).
    const seen = new Set([`${g.entry[0]},${g.entry[1]}`]);
    const stack = [[g.entry[0], g.entry[1]]];
    while (stack.length > 0) {
        const [x, y] = stack.pop();
        for (const [a, b] of neighbors(x, y, g.maxSize)) {
            if (g.cells[b][a] === EMPTY) continue;
            const k = `${a},${b}`;
            if (seen.has(k)) continue;
            seen.add(k);
            stack.push([a, b]);
        }
    }
    if (!seen.has(`${g.exit[0]},${g.exit[1]}`))
        throw new Error('sortie non connectée à l\'entrée');

    // Variations de salles : le flux RNG de variations doit exister
    const clusters = roomClusters(g, seed);
    if (clusters.length === 0) throw new Error('aucun cluster de salle');

    // Chaque escalier doit réellement rejoindre un palier supérieur.
    const orphans = orphanStairs(g);
    if (orphans > 0) throw new Error(`${orphans} escalier(s) sans palier raccordé`);

    const doorCells = g.cellsOfType(DOOR);
    if (doorCells.length !== g.doorways.length) throw new Error('porte sans seuil explicite');
    const thresholds = new Set();
    for (const doorway of g.doorways) {
        const { roomX, roomY, corridorX, corridorY, dx, dy } = doorway;
        const key = `${corridorX},${corridorY}`;
        if (thresholds.has(key)) throw new Error('seuil partagé par plusieurs portes');
        thresholds.add(key);
        if (g.cells[roomY][roomX] !== ROOM || g.cells[corridorY][corridorX] !== DOOR ||
            Math.abs(dx) + Math.abs(dy) !== 1 ||
            g.cells[roomY + dy][roomX + dx] !== DOOR ||
            g.levels[roomY][roomX] !== g.levels[corridorY][corridorX])
            throw new Error('porte hors d’une jonction salle/couloir');
    }

    // Déterminisme : deux générations identiques cellule par cellule
    const g2 = new DungeonGenerator(64, seed).generate(rooms, 5, 20, caves, true);
    for (let y = 0; y < 64; y++) {
        for (let x = 0; x < 64; x++) {
            if (g.cells[y][x] !== g2.cells[y][x]) throw new Error('non déterministe');
            if (g.levels[y][x] !== g2.levels[y][x]) throw new Error('niveaux non déterministes');
        }
    }
    return g;
}

function orphanStairs(g) {
    let n = 0;
    for (let y = 0; y < g.maxSize; y++)
        for (let x = 0; x < g.maxSize; x++) {
            if (g.cells[y][x] !== STAIRS) continue;
            const lvl = g.levels[y][x];
            const ok = neighbors(x, y, g.maxSize).some(([a, b]) =>
                g.cells[b][a] !== EMPTY && g.levels[b][a] === lvl + 1);
            if (!ok) n++;
        }
    return n;
}

let failures = 0;
for (const [seed, rooms, caves] of [[1996, 10, 3], [42, 8, 0], [7, 12, 2], [123456, 10, 4], [1, 5, 0]]) {
    try {
        const g = checkSeed(seed, rooms, caves);
        console.log(`OK seed ${seed} : ${stats(g)} clusters=${roomClusters(g, seed).length} orphelins=${orphanStairs(g)}`);
    } catch (err) {
        failures++;
        console.error(`ÉCHEC seed ${seed} : ${err.message}`);
    }
}

// Régression seed 1996 : doit reproduire exactement la simulation de référence
const ref = checkSeed(1996, 10, 3);
const s = stats(ref);
const expected = /salles=11 couloir=349 portes=15 escaliers=18 niveaux=\[0\.\.3\] entree=\[32,32\] sortie=\[56,57\]/;
if (!expected.test(s)) {
    failures++;
    console.error(`ÉCHEC régression 1996 : "${s}"`);
} else {
    console.log('OK régression seed 1996 : identique à la simulation de référence');
}

if (failures > 0) {
    console.error(`${failures} échec(s)`);
    process.exit(1);
}
console.log('Tous les tests passent.');
