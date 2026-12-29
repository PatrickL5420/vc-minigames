/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Starting worlds: each is a function that paints materials and places solids.

import { byName } from "../materials";

export const WIDTH = 320;
export const HEIGHT = 200;

export interface Painter {
    /** Random number from 0 to 1, the same for the same seed. */
    random(): number;
    /** Fills a pixel. */
    set(x: number, y: number, material: string | null): void;
    /** Lays a seed on the ground. */
    sow(x: number, seed: string): void;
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
    const hills = line(p.random, [[190, 5], [83, 3], [31, 1]]), rock = line(p.random, [[140, 6], [47, 3]]);
    const middle = 150 + p.random() * 40, wide = 58 + p.random() * 14, level = 142;
    for (let x = 0; x < WIDTH; x++) {
        const d = Math.abs(x - middle) / wide, dip = d < 1.7 ? (Math.cos(Math.min(d / 1.7, 1) * Math.PI) + 1) / 2 : 0;
        const ground = Math.round(126 + hills(x) + dip * 46), bed = Math.max(ground + 5, Math.round(164 + rock(x) + dip * 10));
        const sandy = d < 1.25 ? Math.round(4 + 5 * (1 - Math.abs(d - .8))) : 0;
        for (let y = 0; y < HEIGHT; y++) {
            if (y >= bed || y >= HEIGHT - 6) p.set(x, y, "Bedrock");
            else if (y >= ground) p.set(x, y, y < ground + sandy ? "Sand" : "Dirt");
            else if (y >= level && d < 1.7) p.set(x, y, "Water");
        }
    }
    // Something to start with: seeds, which grow while you watch.
    p.sow(Math.max(58, Math.round(middle - wide * 1.42)), "Tree seed"); // clear of the log
    p.sow(Math.round(middle + wide * 1.62), "Tree seed");
    p.sow(Math.round(middle + wide * 2.05), "Tree seed");
    for (let x = 4; x < WIDTH - 4; x++) if (Math.abs(x - middle) / wide > 1.3 && p.random() < .7) p.sow(x, "Grass seed");
    const patch = middle + (p.random() < .5 ? -1 : 1) * wide * 1.6;
    for (let k = 0; k < 9; k++) p.sow(Math.round(patch + (p.random() - .5) * 44), "Flower seed");
    p.log(middle - 10, level - 8, .05, 44);
    p.log(28, 92, -.1, 44);
    p.stone(middle + wide + 26, 96, .4, 6, 5);
    p.stone(middle + wide + 38, 88, 1.1, 5, 4);
}

/** Flat ground and nothing else. */
function empty(p: Painter) {
    for (let x = 0; x < WIDTH; x++) for (let y = 176; y < HEIGHT; y++) p.set(x, y, y < 184 ? "Dirt" : "Bedrock");
}

export const worlds: Record<string, { name: string; paint(p: Painter): void; }> = {
    valley: { name: "Valley", paint: valley },
    empty: { name: "Empty", paint: empty },
};

export function paintWorld(name: string, seed: number, map: Uint8Array, load: () => void, solids: Pick<Painter, "log" | "stone">) {
    let s = seed >>> 0 || 1;
    const random = () => { s = Math.imul(s ^ s >>> 15, s | 1); s ^= s + Math.imul(s ^ s >>> 7, s | 61); s = s + 0x6d2b79f5 >>> 0; return ((s ^ s >>> 14) >>> 0) / 4294967296; };
    const later: (() => void)[] = [], seeds = new Set(["Grass seed", "Flower seed", "Tree seed"].map(n => byName(n).id)); // one to a spot
    map.fill(0);
    (worlds[name] ?? worlds.valley).paint({
        random,
        set: (x, y, m) => { map[y * WIDTH + x] = m ? byName(m).id : 0; },
        sow: (x, seed) => { if (x < 0 || x >= WIDTH) return; let y = 0; while (y < HEIGHT && !map[y * WIDTH + x]) y++; if (y > 0 && y < HEIGHT && !seeds.has(map[y * WIDTH + x])) map[(y - 1) * WIDTH + x] = byName(seed).id; },
        log: (...a) => later.push(() => solids.log(...a)),
        stone: (...a) => later.push(() => solids.stone(...a))
    });
    load();
    later.forEach(f => f());
}
