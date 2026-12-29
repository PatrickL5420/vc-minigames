/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Starting worlds: each is a function that paints materials and places solids.

import { byName } from "../materials";

export const WIDTH = 640;
export const HEIGHT = 400;

export interface Painter {
    /** Random number from 0 to 1, the same for the same seed. */
    random(): number;
    /** Fills a pixel. */
    set(x: number, y: number, material: string | null): void;
    /** Lays a seed on the ground. */
    sow(x: number, seed: string): void;
    /** Lays a seed on the bed, under any water. */
    sink(x: number, seed: string): void;
    log(x: number, y: number, angle: number, length: number): void;
    stone(x: number, y: number, angle: number, halfWidth: number, halfHeight: number): void;
}

/** A smooth, wandering line: a few waves of random phase. */
function line(random: () => number, waves: [length: number, height: number][]) {
    const w = waves.map(([l, h]) => [2 * Math.PI / l, h, random() * 6.283]);
    return (x: number) => w.reduce((y, [f, h, p]) => y + Math.sin(x * f + p) * h, 0);
}

/** Hills with a pond between them and a sandy shore. */
function valley(p: Painter) {
    const hills = line(p.random, [[380, 11], [166, 6], [62, 2]]), rock = line(p.random, [[280, 12], [94, 6]]);
    const middle = 290 + p.random() * 60, wide = 118 + p.random() * 22, level = 288;
    const tops: number[] = [];
    for (let x = 0; x < WIDTH; x++) {
        const d = Math.abs(x - middle) / wide, dip = d < 1.7 ? Math.min((Math.cos(Math.min(d / 1.7, 1) * Math.PI) + 1) * .56, 1) : 0;
        const ground = tops[x] = Math.round(258 + hills(x) + dip * 66), bed = Math.max(ground + 9, Math.round(334 + rock(x) + dip * 16));
        const sandy = d < 1.25 ? Math.round((6 + 8 * (1 - Math.abs(d - .8))) * Math.min((1.25 - d) * 4, 1)) : 0;
        for (let y = 0; y < HEIGHT; y++) {
            if (y >= bed || y >= HEIGHT - 8) p.set(x, y, "Bedrock");
            else if (y >= ground) p.set(x, y, y < ground + sandy ? "Sand" : "Dirt");
            else if (y >= level && d < 1.7) p.set(x, y, "Water");
        }
    }
    // Something to start with: seeds, which grow while you watch. Ferns keep to the shade of the trees, and water plants to their own depths.
    const spots = [-1, 1].flatMap(side => { const shore = middle + side * wide * 1.42, edge = side < 0 ? 24 : WIDTH - 24; const n = Math.max(1, Math.round(Math.abs(edge - shore) / 62)); return Array.from({ length: n }, (_, k) => Math.round(shore + (edge - shore) * (k + .5 + (p.random() - .5) * .4) / n)); });
    for (const x of spots) p.sow(x, "Tree seed");
    for (const x of spots) for (const by of [-9, 10]) if (p.random() < .6) p.sow(x + by, "Fern spore");
    for (let x = 4; x < WIDTH - 4; x++) if (Math.abs(x - middle) / wide > 1.3 && p.random() < .7) p.sow(x, "Grass seed");
    for (const side of [-1, 1]) { const patch = middle + side * wide * (1.6 + p.random() * .3); for (let k = 0; k < 10; k++) p.sow(Math.round(patch + (p.random() - .5) * 56), "Flower seed"); }
    for (const at of [-1.05, -1, -.8, -.62, -.4, -.1, .2, .5, .7, .97, 1.03]) for (const by of [-4, 3]) p.sink(Math.round(middle + wide * at + by + (p.random() - .5) * 6), "Water seed");
    p.log(middle - 14, level - 8, .05, 56);
    // Stones start just above the ground, wherever that is.
    const stone = (at: number, up: number, angle: number, w: number, h: number) => { const x = Math.round(middle + wide * at); p.stone(x, Math.min(...tops.slice(x - 10, x + 11)) - up, angle, w, h); };
    stone(1.28, 11, .4, 8, 6);
    stone(1.46, 11, 1.1, 6, 5);
    stone(-1.25, 11, .8, 7, 6);
}

/** Flat ground and nothing else. */
function empty(p: Painter) {
    for (let x = 0; x < WIDTH; x++) for (let y = HEIGHT - 60; y < HEIGHT; y++) p.set(x, y, y < HEIGHT - 16 ? "Dirt" : "Bedrock");
}

export const worlds: Record<string, { name: string; paint(p: Painter): void; }> = {
    valley: { name: "Valley", paint: valley },
    empty: { name: "Empty", paint: empty },
};

export function paintWorld(name: string, seed: number, map: Uint8Array, load: () => void, solids: Pick<Painter, "log" | "stone">) {
    let s = seed >>> 0 || 1;
    const random = () => { s = Math.imul(s ^ s >>> 15, s | 1); s ^= s + Math.imul(s ^ s >>> 7, s | 61); s = s + 0x6d2b79f5 >>> 0; return ((s ^ s >>> 14) >>> 0) / 4294967296; };
    const later: (() => void)[] = [], seeds = new Set(["Grass seed", "Flower seed", "Tree seed", "Fern spore", "Water seed"].map(n => byName(n).id)); // one to a spot
    map.fill(0);
    (worlds[name] ?? worlds.valley).paint({
        random,
        set: (x, y, m) => { map[y * WIDTH + x] = m ? byName(m).id : 0; },
        sow: (x, seed) => { if (x < 0 || x >= WIDTH) return; let y = 0; while (y < HEIGHT && !map[y * WIDTH + x]) y++; if (y > 0 && y < HEIGHT && !seeds.has(map[y * WIDTH + x])) map[(y - 1) * WIDTH + x] = byName(seed).id; },
        sink: (x, seed) => { if (x < 0 || x >= WIDTH) return; const water = byName("Water").id; let y = 0; while (y < HEIGHT && (!map[y * WIDTH + x] || map[y * WIDTH + x] === water)) y++; if (y > 0 && y < HEIGHT) map[(y - 1) * WIDTH + x] = byName(seed).id; },
        log: (...a) => later.push(() => solids.log(...a)),
        stone: (...a) => later.push(() => solids.stone(...a))
    });
    load();
    later.forEach(f => f());
}
