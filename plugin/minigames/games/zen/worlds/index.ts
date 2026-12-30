/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Starting worlds. Each lays out the land and says where seeds lie. What grows from them is up to the garden.

import { trees } from "../life";
import { byName } from "../materials";

export const WIDTH = 640;
export const HEIGHT = 400;

export type Random = () => number;
export interface Stone { x: number; y: number; angle: number; w: number; h: number; }
export interface Log { x: number; y: number; angle: number; length: number; }
/** Where a seed of a tree lies. */
export interface Planted { x: number; kind: string; }
/** Water that comes from a cleft at x, y, looking to one side, and leaves by another, over a sill. `rate` is in pixels a second. */
export interface Stream { x: number; y: number; side: number; rate: number; to: number; sill: number; }

/** The land, from side to side: how high the ground is, and what it's made of. */
export class Land {
    readonly top = new Float32Array(WIDTH).fill(280);
    /** How deep the soil goes before there's rock. */
    readonly soil = new Float32Array(WIDTH).fill(50);
    /** How deep the sand is, on top of the soil. */
    readonly sand = new Float32Array(WIDTH);
    /** How much gravel there is, on top as well. */
    readonly gravel = new Float32Array(WIDTH);
    /** How high open water stands, or 0. */
    readonly water = new Float32Array(WIDTH);
    /** Shapes cut out of the rock, or added to it. */
    readonly shapes: { material: string | null; in(x: number, y: number): boolean; }[] = [];
    readonly stones: Stone[] = [];
    readonly logs: Log[] = [];
    readonly trees: Planted[] = [];
    /** Where wild seed lies, as pixels of the map. */
    readonly seeds: number[] = [];
    stream?: Stream;
    constructor(readonly random: Random) { }

    /** A number from a to b. */
    from(a: number, b: number) { return a + (b - a) * this.random(); }
    each(f: (x: number) => void) { for (let x = 0; x < WIDTH; x++) f(x); }
    height(x: number) { return this.top[Math.max(0, Math.min(WIDTH - 1, Math.round(x)))]; }
    /** The highest ground near x. */
    crest(x: number, far: number) { let y = HEIGHT; for (let e = -far; e <= far; e++) y = Math.min(y, this.height(x + e)); return y; }

    /** A smooth, wandering line: a few waves of random phase. */
    line(waves: [length: number, height: number][]) {
        const w = waves.map(([l, h]) => [2 * Math.PI / (l * this.from(.85, 1.15)), h, this.random() * 6.283]);
        return (x: number) => w.reduce((y, [f, h, p]) => y + Math.sin(x * f + p) * h, 0);
    }

    /** Stones in a group: the largest first, the others lower and to either side, none the same size or evenly spaced. They sit in the ground, not on it. */
    group(x: number, sizes: number[], spread = 1) {
        let side = this.random() < .5 ? -1 : 1, left = 0, right = 0;
        sizes.forEach((w, i) => {
            const at = !i ? 0 : side > 0 ? right + w * spread * this.from(1, 1.5) : -(left + w * spread * this.from(1, 1.5)), h = w * this.from(i ? .5 : .75, i ? .8 : 1.05), X = x + at;
            if (at >= 0) right = at + w * spread; if (at <= 0) left = w * spread - at;
            if (X < 12 || X > WIDTH - 12) return; const lean = Math.atan2(this.height(X + 8) - this.height(X - 8), 16);
            this.stones.push({ x: X, y: this.height(X) - h * this.from(.25, .5), angle: lean * .7 + this.from(-.18, .18), w, h });
            side = -side;
        });
    }

    /** A crag: beds of rock one on another, each set back from the one below, with soil on its top. `side` is the way its face looks. */
    crag(x: number, wide: number, high: number, side: number, soil: number) {
        const beds = Math.max(2, Math.round(high / 13)), backs = Array.from({ length: beds + 1 }, () => this.random()), rough = this.line([[37, 2.4], [13, 1.2]]);
        const foot = this.height(x + side * wide);
        for (let e = -wide * 1.5; e <= wide; e++) {
            const X = Math.round(x + side * e); if (X < 0 || X >= WIDTH) continue;
            const u = e < 0 ? 1 - (e / (wide * 1.5)) ** 2 : 1, step = e > 0 ? Math.floor((1 - e / wide) * beds * 1.7 + backs[Math.min(beds, Math.floor((1 - e / wide) * beds))] * .7) / beds : 1;
            const up = Math.min(step, 1) * high * u, y = foot - up + rough(X); if (y >= this.top[X]) continue;
            this.top[X] = y; const flat = e < wide * .35 ? Math.min(1, (wide * .35 - e) / 12, u * 3) : 0; this.soil[X] = up > 5 ? soil * flat + (flat ? 1 : 0) : this.soil[X]; this.sand[X] = this.gravel[X] = 0;
        }
    }

    /** A hollow under a ledge, wide open at the front and low at the back. */
    cave(x: number, floor: number, deep: number, high: number, side: number) {
        const roof = this.line([[29, 1.6], [11, .9]]), sill = this.line([[40, 1.2], [17, .7]]);
        this.shapes.push({ material: null, in: (X, y) => { const e = (x - X) * side / deep; if (e > 1 || e < -1.2) return false; const h = e < 0 ? high : high * Math.sqrt(1 - e * e); return y < floor + sill(X) && y > floor - h + roof(X); } });
    }
}

const smooth = (t: number) => { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); };
/** 1 in the middle of a hollow, 0 outside, with its deepest place off to one side. */
const bowl = (x: number, middle: number, wide: number, skew: number) => { const u = (x - middle) / wide; return Math.abs(u) >= 1 ? 0 : (Math.cos(Math.PI * (u < skew ? (u - skew) / (1 + skew) : (u - skew) / (1 - skew))) + 1) / 2; };

/* How they're composed. One thing leads: an old tree with stones at its foot, about a third of the way across and never in the middle.
 * Behind it the land rises, with the tallest part to the side. Across open ground or water something smaller answers it. No two things are
 * the same size or evenly spaced, and stones come in uneven numbers. */

/** A pond between a crag and a meadow. */
function valley(l: Land) {
    const s = l.random() < .5 ? 1 : -1, at = (u: number) => s > 0 ? u * WIDTH : (1 - u) * WIDTH, level = 290;
    const middle = at(l.from(.52, .57)), wide = l.from(118, 142), lead = at(l.from(.3, .335)), hill = l.from(26, 44), low = l.line([[300, 5], [120, 3.5], [47, 1.2]]), deep = l.from(38, 52), beachy = l.from(66, 92);
    l.each(x => {
        const u = s > 0 ? x / WIDTH : 1 - x / WIDTH, in_ = bowl(x, middle, wide, s * -.18);
        l.top[x] = 279 - hill * smooth((.34 - u) / .3) - 13 * smooth((u - .78) / .22) + low(x) * (1 - in_);
        // Outside the pond the ground always stands clear of it.
        l.top[x] = Math.min(l.top[x], level - 4) * (1 - in_) + (level + deep) * in_; l.water[x] = Math.abs(x - middle) < wide ? level : 0;
        // On the far side it runs out into a low beach.
        const out = (x - middle) * s - wide * .8, beach = smooth((out + 16) / 36) * smooth((beachy - out) / 24); if (l.top[x] < level - 5) l.top[x] += (level - 5 - l.top[x]) * beach * .85;
        l.soil[x] = 46 + low(x * 1.7 + 90) * 1.6 - 22 * in_;
        const shore = smooth(1 - Math.abs(in_ - .22) / .2) * (((x - middle) * s > 0) ? 1 : .3); l.sand[x] = Math.max(shore, beach) * 9 + in_ * 3; l.gravel[x] = smooth((in_ - .5) * 3) * 3;
    });
    const crag = at(l.from(.1, .15)), size = l.from(62, 84), high = l.from(48, 72);
    l.crag(crag, size, high, s, 13);
    const face = Math.round(crag + s * size * .72); l.cave(face, l.height(crag + s * (size + 3)) - 1, l.from(32, 44), l.from(16, 23), s);
    // The lead, and what answers it.
    const many = l.random();
    l.trees.push({ x: lead, kind: many < .45 ? "Japanese maple" : many < .8 ? "Cherry blossom" : "Chinese elm" }, { x: crag - s * l.from(4, 18), kind: l.random() < .6 ? "Japanese black pine" : "Juniper" });
    const far = at(l.from(.85, .9)); l.trees.push({ x: far, kind: many < .45 ? "Cherry blossom" : "Japanese maple" }, { x: far + s * l.from(28, 38), kind: "Chinese elm" }, { x: far - s * l.from(34, 46), kind: "Japanese maple" }, { x: lead - s * l.from(40, 52), kind: "Juniper" });
    l.group(lead + s * l.from(26, 34), [13, 8, 5]); l.group(at(l.from(.79, .81)), l.random() < .5 ? [9, 5, 6] : [10, 6]); l.stones.push({ x: middle - s * wide * l.from(.2, .4), y: 0, angle: l.from(-.3, .3), w: 12, h: 9 }); { const o = l.stones[l.stones.length - 1]; o.y = l.height(o.x) - 5; }
    l.logs.push({ x: at(l.from(.84, .88)), y: 0, angle: 0, length: l.from(38, 54) });
}

/** A spring under a high bank, running down over sills of rock from pool to pool. */
function stream(l: Land) {
    const s = l.random() < .5 ? 1 : -1, at = (u: number) => s > 0 ? u * WIDTH : (1 - u) * WIDTH, low = l.line([[240, 4], [80, 2.2], [31, .8]]), pools = l.random() < .5 ? 3 : 4;
    const mouth = l.from(.35, .39), shore = l.from(.8, .83), high = l.from(196, 208), spring = high + l.from(34, 40), last = l.from(294, 300);
    // Each pool is a hollow behind a sill, and each sill stands lower than the last. They get longer as the land flattens out.
    const ends = [mouth], long = Array.from({ length: pools }, (_, k) => (1 + k * .55) * l.from(.8, 1.2)), all = long.reduce((a, e) => a + e); for (const e of long) ends.push(ends[ends.length - 1] + e / all * (shore - mouth));
    const levels = Array.from({ length: pools }, (_, k) => k ? spring + 6 + (last - spring - 6) * ((k + (k < pools - 1 ? l.from(-.15, .15) : 0)) / (pools - 1)) : spring + 6);
    l.each(x => {
        const u = s > 0 ? x / WIDTH : 1 - x / WIDTH;
        if (u < mouth) { l.top[x] = high + 16 * smooth((u - .16) / .14) + low(x); l.soil[x] = 34 * smooth((mouth - u - .045) / .05) + 5; return; }
        if (u > shore) { l.top[x] = last - 9 - 26 * smooth((u - shore) / .12) + low(x) * smooth((u - shore) / .05); l.soil[x] = 5 + 42 * smooth((u - shore - .035) / .06); return; }
        let k = 0; while (k < pools - 1 && u > ends[k + 1]) k++;
        const w = (u - ends[k]) / (ends[k + 1] - ends[k]), end = k === pools - 1, lip = end ? 0 : smooth((w - .87) / .06), deep = 13 + k * 5;
        l.top[x] = levels[k] + 2 + deep * Math.sin(Math.PI * Math.min(1, w * (end ? .97 : 1.08))) ** .7 * (1 - lip); if (k && w < .16) { const v = w / .16; l.top[x] += (levels[k - 1] + 2 - l.top[x]) * (1 - smooth(Math.round(v * 3) / 3 * .7 + v * .3)); } l.water[x] = levels[k] + 1;
        l.soil[x] = 0; l.gravel[x] = lip > .1 ? 0 : 2 + 3 * Math.sin(w * 3); l.sand[x] = end ? 3 : 0;
    });
    const face = Math.round(at(mouth)), away = Math.round(at(shore));
    l.cave(face, spring + 4, l.from(24, 32), l.from(15, 20), s); l.cave(away, last + 5, 14, 13, -s);
    l.stream = { x: face - s * 16, y: Math.round(spring + 1), side: s, rate: 55, to: away + s * 6, sill: last + 1 };
    const lead = at(mouth - l.from(.1, .12)), many = l.random();
    l.trees.push({ x: lead, kind: many < .5 ? "Japanese maple" : "Cherry blossom" }, { x: at(l.from(.07, .1)), kind: "Japanese black pine" }, { x: at(.04), kind: "Juniper" });
    l.trees.push({ x: at(l.from(.9, .93)), kind: many < .5 ? "Cherry blossom" : "Japanese maple" }, { x: at(.975), kind: "Chinese elm" });
    // A stone or two in the way of the water, at the foot of a fall.
    for (let k = 1; k < pools; k++) { const x = at(ends[k] + .036), w = l.from(7, 11); l.stones.push({ x, y: l.height(x) - w * .5, angle: l.from(-.4, .4), w, h: w * .75 }); }
    l.group(at(shore + .085), [9, 6, 4], .8); l.group(at(.2), [11, 7]); l.logs.push({ x: at(l.from(.12, .15)), y: 0, angle: 0, length: 38 });
}

/** Sand and stones, with a mound at one side. */
function dry(l: Land) {
    const s = l.random() < .5 ? 1 : -1, at = (u: number) => s > 0 ? u * WIDTH : (1 - u) * WIDTH, low = l.line([[260, 4], [90, 2]]), hill = l.from(38, 54), bank = l.from(.36, .42), far = l.from(.86, .9);
    const isles = [at(l.from(.57, .61)), at(l.from(.75, .78))], wide = [l.from(34, 42), l.from(17, 22)];
    l.each(x => {
        const u = s > 0 ? x / WIDTH : 1 - x / WIDTH, mound = smooth((bank - u) / .3), back = smooth((u - far) / .1); let isle = 0; isles.forEach((m, i) => { isle = Math.max(isle, smooth((1 - Math.abs(x - m) / wide[i]) * 1.8) * (i ? .6 : 1)); });
        l.top[x] = 296 + low(x) * (.25 + mound) - hill * mound - 14 * back - 8 * isle; l.soil[x] = 58 + low(x + 77) * 2;
        const open = Math.max(0, 1 - Math.max(mound * 4, back * 4, isle * 1.7)); l.sand[x] = open * 13; l.gravel[x] = open < .9 && open > 0 ? 3 : 0;
    });
    const crag = at(l.from(.05, .09)); l.crag(crag, l.from(56, 70), l.from(40, 58), s, 12);
    const lead = at(bank - l.from(.12, .15));
    l.trees.push({ x: lead, kind: "Japanese black pine" }, { x: crag - s * 4, kind: "Juniper" }, { x: at(.95), kind: l.random() < .5 ? "Japanese maple" : "Cherry blossom" }, { x: at(.21), kind: "Japanese maple" }, { x: isles[0] - s * 25, kind: "Juniper" });
    l.group(isles[0] + s * 6, [15, 9, 6]); l.group(isles[1], [9, 5]); l.group(at(bank - .02), [10, 6, 5]);
    l.logs.push({ x: at(.17), y: 0, angle: 0, length: 36 });
}

/** Flat ground and nothing else. */
function empty(l: Land) { l.each(x => { l.top[x] = HEIGHT - 60; l.soil[x] = 44; }); }

export const worlds: Record<string, { name: string; lay(l: Land): void; /** Whether seed lies on it to start with. */ sown: boolean; }> = {
    valley: { name: "Valley", lay: valley, sown: true },
    stream: { name: "Stream", lay: stream, sown: true },
    dry: { name: "Dry garden", lay: dry, sown: true },
    empty: { name: "Empty", lay: empty, sown: false },
};

/** Numbers from 0 to 1, the same for the same seed. */
export function randoms(seed: number): Random {
    let s = seed >>> 0 || 1;
    return () => { s = Math.imul(s ^ s >>> 15, s | 1); s ^= s + Math.imul(s ^ s >>> 7, s | 61); s = s + 0x6d2b79f5 >>> 0; return ((s ^ s >>> 14) >>> 0) / 4294967296; };
}

/** Lays out a world and paints it into the core's map, one material to a pixel. */
export function paintWorld(name: string, seed: number, map: Uint8Array) {
    const l = new Land(randoms(seed)), id = (m: string | null) => m ? byName(m).id : 0; for (let k = 0; k < 8; k++) l.random();
    (worlds[name] ?? worlds.valley).lay(l);
    const [Rock, Dirt, Sand, Gravel, Water] = ["Bedrock", "Dirt", "Sand", "Gravel", "Water"].map(id), vein = l.line([[210, 5], [70, 3]]);
    // Where the rock comes up it does so on a slope.
    const rocks = Float32Array.from(l.top, (y, x) => Math.min(HEIGHT - 8, y + l.soil[x] + l.sand[x] * .5 + l.gravel[x])), steep = l.line([[60, .7], [23, .5]]);
    for (let x = 1; x < WIDTH; x++) rocks[x] = Math.min(rocks[x], Math.max(rocks[x - 1] + 1.5 + steep(x), l.top[x] + Math.min(l.soil[x], 5)));
    for (let x = WIDTH - 2; x >= 0; x--) rocks[x] = Math.min(rocks[x], Math.max(rocks[x + 1] + 1.5 + steep(x), l.top[x] + Math.min(l.soil[x], 5)));
    for (let x = 0; x < WIDTH; x++) {
        const top = Math.round(l.top[x]), rock = Math.round(rocks[x]), sand = top + Math.round(l.sand[x]), gravel = sand + Math.round(l.gravel[x]);
        // Between soil and rock lies what the rock has crumbled to, and here and there a bed of sand.
        const crumbs = l.soil[x] > 24 ? rock - Math.round(4 + vein(x) * .5) : rock, bed = l.soil[x] > 34 ? top + Math.round(l.soil[x] * .55 + vein(x)) : HEIGHT, thick = Math.max(0, Math.round(vein(x * 1.3 + 200) * .7));
        for (let y = 0; y < HEIGHT; y++) map[y * WIDTH + x] = y >= rock ? Rock : y >= top ? y < sand ? Sand : y < gravel || y >= crumbs ? Gravel : y >= bed && y < bed + thick ? Sand : Dirt : l.water[x] && y >= l.water[x] ? Water : 0;
        for (const s of l.shapes) for (let y = 0; y < HEIGHT; y++) if (s.in(x, y) && (s.material || map[y * WIDTH + x] !== Water)) map[y * WIDTH + x] = id(s.material);
    }
    // Stones lie in the ground: it makes room for them.
    for (const { x, y, angle, w, h } of l.stones) {
        const c = Math.cos(angle), s = Math.sin(angle), r = Math.ceil(Math.hypot(w, h)) + 1;
        for (let Y = Math.floor(y - r); Y <= y + r; Y++) for (let X = Math.floor(x - r); X <= x + r; X++) { const u = (X + .5 - x) * c + (Y + .5 - y) * s, v = (Y + .5 - y) * c - (X + .5 - x) * s; if (X >= 0 && X < WIDTH && Y >= 0 && Y < HEIGHT && Math.abs(u) < w + .8 && Math.abs(v) < h + .8) map[Y * WIDTH + X] = 0; }
    }
    // Wild seed lies here and there on every surface open to the sky, and on the beds of ponds.
    if ((worlds[name] ?? worlds.valley).sown) for (let x = 3; x < WIDTH - 3; x++) { if (l.random() > .5) continue; let y = 0; while (y < HEIGHT && (!map[y * WIDTH + x] || map[y * WIDTH + x] === Water)) y++; if (y > 1 && y < HEIGHT && (!l.water[x] || l.random() < .4)) l.seeds.push((y - 1) * WIDTH + x); }
    // Logs lie on it, along its slope, on the most level ground there is close by.
    for (const g of l.logs) {
        let best = 1e9, at = g.x; for (let e = -110; e <= 110; e += 2) { const x = g.x + e, far = g.length / 2 + 2; if (x < far + 4 || x > WIDTH - far - 4 || l.water[Math.round(x)]) continue; let bend = Math.abs(l.height(x - far) - l.height(x + far)) * .7 + Math.abs(e) * .1; const mid = (l.height(x - far) + l.height(x + far)) / 2; for (let q = -1; q <= 1; q += .2) bend += Math.abs(l.height(x + q * far) - mid - (l.height(x + far) - l.height(x - far)) / 2 * q) * .9; for (const o of l.stones) if (Math.abs(o.x - x) < o.w + far) bend += 40; for (const t of l.trees) if (Math.abs(t.x - x) < far + 4) bend += 25; if (bend < best) { best = bend; at = x; } } g.x = at; const half = g.length / 2, a = l.crest(g.x - half * .7, 5), e = l.crest(g.x + half * .7, 5); g.angle = Math.atan2(e - a, half * 1.4); g.y = Math.min((a + e) / 2, l.crest(g.x, 6)) - 5;
    }
    for (const t of l.trees) { t.x = Math.round(Math.max(6, Math.min(WIDTH - 7, t.x))); if (!trees.some(k => k.name === t.kind)) throw Error(t.kind); }
    return l;
}
