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
export interface Stone { x: number; y: number; angle: number; w: number; h: number; /** Of ordinary stone if it isn't given. */ of?: string; }
export interface Log { x: number; y: number; angle: number; length: number; }
/** Where a seed of a tree lies. */
export interface Planted { x: number; kind: string; }
/** Water that comes from a cleft at x, y, looking to one side. `rate` is in pixels a second, and `warm` in degrees. */
export interface Spring { x: number; y: number; side: number; rate: number; warm?: number; }
type Shape = (x: number, y: number) => boolean;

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
    readonly shapes: { material: string | null; in: Shape; only?: (string | null)[]; }[] = [];
    /** Whole layers under the surface, from the top down, instead of the soil, sand and gravel above. */
    readonly layers: { material: string; deep: Float32Array; }[] = [];
    rock = "Bedrock";
    /** Laid out from left to right, and then turned round. */
    flip = false;
    readonly stones: Stone[] = [];
    readonly logs: Log[] = [];
    readonly trees: Planted[] = [];
    /** Where wild seed lies, as pixels of the map. */
    readonly seeds: number[] = [];
    readonly springs: Spring[] = [];
    /** Where water leaves, and how high the sill is there. */
    drain?: { x: number; sill: number; };
    /** Water in caves: it fills what's open from its level down. */
    readonly lakes: { a: number; b: number; y: number; deep: number; }[] = [];
    /** Which stretch of the water starts out warm, and how warm it is. */
    warm?: { a: number; b: number; heat: number; };
    constructor(readonly random: Random) { }

    /** A number from a to b. */
    from(a: number, b: number) { return a + (b - a) * this.random(); }
    each(f: (x: number) => void) { for (let x = 0; x < WIDTH; x++) f(x); }
    height(x: number) { return this.top[Math.max(0, Math.min(WIDTH - 1, Math.round(x)))]; }
    /** The highest ground near x. */
    crest(x: number, far: number) { let y = HEIGHT; for (let e = -far; e <= far; e++) y = Math.min(y, this.height(x + e)); return y; }

    /** The ground's height through some points, x and y. Sharp corners stay sharp if `soft` is 0. */
    path(points: [number, number][], soft: number, rough: (x: number) => number) {
        const raw = new Float32Array(WIDTH); let k = 0;
        this.each(x => { while (k < points.length - 2 && x > points[k + 1][0]) k++; const [a, b] = points[k], [c, e] = points[k + 1]; raw[x] = b + (e - b) * Math.max(0, Math.min(1, (x - a) / (c - a))); });
        this.each(x => { let t = 0, n = 0; for (let e = -soft; e <= soft; e++) { const w = soft + 1 - Math.abs(e); t += raw[Math.max(0, Math.min(WIDTH - 1, x + e))] * w; n += w; } this.top[x] = t / n + rough(x); });
    }
    /** How level the ground is, and how far from any edge: 1 on a broad shelf, 0 on a face. */
    level(steep = .6, reach = 9) {
        const h = (x: number) => (this.height(x - 1) + this.height(x) + this.height(x + 1)) / 3, flat = new Float32Array(WIDTH), far = new Float32Array(WIDTH); this.each(x => { flat[x] = Math.abs(h(x + 4) - h(x - 4)) / 8 < steep ? 1 : 0; });
        this.each(x => { let e = 0; while (e < reach && flat[Math.max(0, x - e)] && flat[Math.min(WIDTH - 1, x + e)]) e++; far[x] = e / reach; });
        return (x: number) => { let t = 0; for (let e = -4; e <= 4; e++) t += far[Math.max(0, Math.min(WIDTH - 1, x + e))]; return Math.min(1, t / 9 * 1.25) ** .7 * far[x] ** .3; };
    }
    layer(material: string, deep: (x: number) => number) { const to = new Float32Array(WIDTH); this.each(x => { to[x] = Math.max(0, deep(x)); }); this.layers.push({ material, deep: to }); }
    /** A hollow from a to b that holds water up to y, with a rim at the end of it that stands a little higher. */
    pool(a: number, b: number, y: number, deep: number, rim = 8) {
        for (let x = a; x <= b; x++) { this.top[x] = y + 1 + deep * Math.sin(Math.PI * (x - a + .5) / (b - a + 1)) ** .7; this.water[x] = y; }
        for (let e = 1; e <= rim; e++) if (b + e < WIDTH) this.top[b + e] = y - 1;
        for (let e = 1; e <= 3; e++) if (a - e >= 0) this.top[a - e] = Math.min(this.top[a - e], y - 2);
    }
    shape(material: string | null, in_: Shape, only?: (string | null)[]) { this.shapes.push({ material, in: in_, only }); }
    /** Cuts a cave with a rough roof and floor. Its ends close in a curve, but for the side it opens to: -1, 1, or 0 for neither. */
    hollow(a: number, b: number, roof: (x: number) => number, floor: (x: number) => number, opens = 0) {
        const r1 = this.line([[31, 2.2], [13, 1.4], [5, .7]]), f1 = this.line([[37, 1.6], [15, .8]]), bend = Math.min(34, (b - a) * .4), shut = (x: number) => { const e = Math.min(opens < 0 ? 99 : (x - a) / bend, opens > 0 ? 99 : (b - x) / bend); return e >= 1 ? 0 : 1 - Math.sqrt(Math.max(0, 1 - (1 - e) ** 2)); };
        this.shape(null, (x, y) => { if (x < a || x > b) return false; const top = roof(x) + r1(x), low = floor(x) + f1(x), k = shut(x) * (low - top); return y > top + k * .62 && y < low - k * .38; });
    }
    /** Dams of tufa at the ends of pools: it builds outwards where water runs over, in lobes. */
    dams(pools: { a: number; b: number; y: number; }[], foot: (k: number) => number, over: string) {
        const lobes = this.line([[23, 1], [9, .8]]); pools.forEach((p, k) => { const down = foot(k), wide = this.from(8, 11);
            this.shape("Tufa", (x, y) => x > p.b - 3 - lobes(y * 1.3 + k * 50) && x <= p.b + wide && y < down + 5 + lobes(x * 2), [over]);
            this.shape("Tufa", (x, y) => { const u = (y - p.y) / (down - p.y + 6); return x > p.b && y >= p.y - 1 && u < 1.05 && x <= p.b + 5 + 7 * Math.sqrt(Math.max(0, u)) + 1.7 * lobes(y * 1.7 + k * 90); }, [null]); });
    }

    /** A smooth, wandering line: a few waves of random phase. */
    line(waves: [length: number, height: number][]) {
        const w = waves.map(([l, h]) => [2 * Math.PI / (l * this.from(.85, 1.15)), h, this.random() * 6.283]);
        return (x: number) => w.reduce((y, [f, h, p]) => y + Math.sin(x * f + p) * h, 0);
    }

    /** Stones in a group: the largest first, the others lower and to either side, none the same size or evenly spaced. They sit in the ground, not on it. */
    group(x: number, sizes: number[], spread = 1, of?: string) {
        let side = this.random() < .5 ? -1 : 1, left = 0, right = 0;
        sizes.forEach((w, i) => {
            const at = !i ? 0 : side > 0 ? right + w * spread * this.from(1, 1.5) : -(left + w * spread * this.from(1, 1.5)), h = w * this.from(i ? .5 : .75, i ? .8 : 1.05), X = x + at;
            if (at >= 0) right = at + w * spread; if (at <= 0) left = w * spread - at;
            if (X < 12 || X > WIDTH - 12) return; const lean = Math.atan2(this.height(X + 8) - this.height(X - 8), 16);
            this.stones.push({ x: X, y: this.height(X) - h * this.from(.25, .5), angle: lean * .7 + this.from(-.18, .18), w, h, of });
            side = -side;
        });
    }
}

const smooth = (t: number) => { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); };

/* How they're composed. One thing leads: an old tree with stones at its foot, about a third of the way across and never in the middle.
 * Behind it the land rises, with the tallest part to the side. Across open ground or water something smaller answers it. No two things are
 * the same size or evenly spaced, and stones come in uneven numbers. */

/** A sandy bank over clay, with a spring where the two meet, running down to a pond in a wet meadow. */
function meadow(l: Land) {
    const low = l.line([[190, 4], [70, 2.4], [29, .8]]), level = Math.round(l.from(278, 286)), a = Math.round(l.from(292, 304)), b = Math.round(l.from(486, 506)), high = l.from(100, 116), seam = (x: number) => 196 + x * .055 + low(x * .6 + 300) * .8;
    l.path([[0, high + 6], [45, high], [95, high + 13], [150, 158], [200, 194], [246, 230], [a - 6, level - 9], [a, level - 3], [b + 3, level - 4], [b + 40, level - 16], [585, 252], [639, 238]], 16, low);
    for (let x = a - 14; x < a; x++) l.top[x] = Math.min(l.top[x], level - 3);
    l.pool(a, b, level, l.from(44, 54), 3); for (let x = b + 1; x < b + 26; x++) l.top[x] = Math.min(l.top[x], level - 3 - (x - b) * .18);
    const mouth = Math.round((() => { let x = 160; while (x < 260 && l.top[x] < seam(x) + 1) x++; return x; })()), wet = (x: number) => smooth((x - mouth + 4) / 8) * smooth((a + 6 - x) / 10), inside = (x: number) => x > a && x < b ? 1 : 0;
    l.layer("Pebbles", x => 2.4 * wet(x) + (inside(x) ? 2 * smooth((40 - (x - a)) / 30) : 0));
    l.layer("Black earth", x => (6 + 3 * smooth((x - 480) / 60) + low(x * 2) * .4) * (1 - wet(x)) * (1 - inside(x) * .7));
    l.layer("Dirt", x => (12 + 4 * Math.sin(x / 9)) * smooth((mouth - 20 - x) / 24)); // enough for the birches on the bank
    l.layer("Sand", x => Math.max(0, seam(x) - l.top[x] - 6) * (x < mouth + 4 ? 1 : 0));
    l.layer("Dirt", x => x > b - 20 ? 16 * smooth((x - b + 20) / 50) + low(x + 50) : 0);
    l.layer("Clay", x => 36 + low(x * .7 + 80) * 1.8 + (x < mouth ? 14 : 0) - 14 * inside(x)); l.layer("Gravel", x => 9 + low(x * 1.3) * 1.2); l.rock = "Slate";
    // A bed of old pebbles in the sand, and one of clay.
    const vein = l.line([[130, 7], [47, 2]]), at = l.from(142, 156); l.shape("Pebbles", (x, y) => Math.abs(y - at - vein(x)) < 2.2 * smooth((150 - x) / 60), ["Sand"]); l.shape("Clay", (x, y) => Math.abs(y - at - 22 - vein(x + 60) * .6) < 1.6 * smooth((x - 20) / 50), ["Sand"]);
    l.shape(null, (x, y) => x > mouth - 13 && x < mouth + 3 && y > l.top[mouth] - 6 && y < l.top[mouth] + 1); l.shape("Slate", (x, y) => x > mouth - 17 && x < mouth && y > l.top[mouth] - 11 && y <= l.top[mouth] + 3, ["Sand", "Clay", "Black earth", "Pebbles"]);
    l.springs.push({ x: mouth - 9, y: Math.round(l.top[mouth]) - 1, side: 1, rate: 26 }); l.drain = { x: b - 8, sill: level };
    l.trees.push({ x: l.from(40, 58), kind: "Silver birch" }, { x: l.from(88, 108), kind: "Silver birch" }, { x: a - l.from(26, 34), kind: "Alder" }, { x: b + l.from(22, 32), kind: "Alder" }, { x: l.from(566, 590), kind: l.random() < .5 ? "Cherry blossom" : "Japanese maple" }, { x: 626, kind: "Hornbeam" });
    l.group(a + 12, [9, 6], .8); l.group(l.from(536, 548), [12, 7, 5]); l.stones.push({ x: b - l.from(50, 70), y: level + l.from(4, 8), angle: l.from(-.2, .2), w: 11, h: 8 });
    l.logs.push({ x: l.from(545, 560), y: 0, angle: 0, length: l.from(40, 54) }); l.flip = l.random() < .5;
}

/** A deep, narrow valley of slate, with woods on its shelves and a thin fall into the stream at the bottom. */
function forest(l: Land) {
    const low = l.line([[90, 2.4], [31, 1.2], [11, .5]]), j = () => l.from(-7, 7), level = Math.round(l.from(328, 336)), sh = [l.from(108, 118), l.from(150, 162), l.from(204, 214)], r = [l.from(98, 106), l.from(140, 152), l.from(190, 202), l.from(250, 262)];
    const x1 = 88 + j(), x2 = 168 + j(), x3 = 258 + j(), y1 = 366 + j(), y2 = 432 + j(), y3 = 512 + j();
    l.path([[0, sh[0] - 6], [x1 - 6, sh[0]], [x1, sh[1] - 6], [x1 + 8, sh[1]], [x2 - 6, sh[1] + 9], [x2, sh[2] - 8], [x2 + 8, sh[2] - 4], [x3 - 4, sh[2] + 5], [x3 + 10, level - 4], [y1 - 8, level - 6], [y1, r[3] + 6], [y1 + 8, r[3] + 3], [y2 - 6, r[3] - 8], [y2, r[2] + 6], [y2 + 8, r[2] + 2], [y3 - 6, r[2] - 10], [y3, r[1] + 8], [y3 + 8, r[1] + 3], [580, r[1] - 8], [588, r[0] + 6], [639, r[0]]], 2, low);
    const a = Math.round(x3 + 12), b = Math.round(y1 - 12), flat = l.level(); l.pool(a, b, level, l.from(12, 17), 3);
    const bank = (x: number) => x > a - 4 && x < b + 6 ? 0 : 1, deep = (x: number) => flat(x) * bank(x);
    l.layer("Pebbles", x => bank(x) ? 0 : 3); l.layer("Black earth", x => 7 * deep(x)); l.layer("Dirt", x => (15 + low(x * 1.7) * 2) * deep(x) ** 1.5); l.rock = "Slate";
    // The spring comes out under the lip of a shelf and falls clear of the rock. The stream goes away under the other side.
    const mouth = Math.round(x3 + 1), y = Math.round(l.from(244, 250)), worn = l.line([[27, 1.3], [9, .8]]); l.shape(null, (X, Y) => X > mouth - 13 && X < mouth + 24 && Y > y - 7 - worn(X) * .5 && Y <= y); l.shape(null, (X, Y) => X >= x3 + 3 + worn(Y) && X < x3 + 14 && Y > y - 8 && Y < level);
    l.hollow(b - 2, b + 46, x => level - 15 + (x - b) * .12, () => level + 9, -1); l.lakes.push({ a: b, b: b + 46, y: level, deep: 14 });
    l.springs.push({ x: mouth - 11, y: y - 1, side: 1, rate: 42 }); l.drain = { x: b - 4, sill: level };
    // A crack that water has opened, deep in the slate.
    const cx = l.from(110, 150); l.hollow(cx - 44, cx + 40, x => 286 + Math.abs(x - cx) * .3, x => 318 - Math.abs(x - cx) * .3); l.lakes.push({ a: cx - 44, b: cx + 40, y: 308, deep: 40 });
    l.trees.push({ x: 26, kind: "Beech" }, { x: 66, kind: "Hornbeam" }, { x: l.from(118, 140), kind: "Beech" }, { x: x2 + l.from(34, 50), kind: "Hornbeam" }, { x: y1 + l.from(28, 40), kind: "Japanese maple" }, { x: y2 + l.from(28, 40), kind: "Larch" }, { x: y3 + l.from(16, 24), kind: "Beech" }, { x: 562, kind: "Larch" }, { x: 618, kind: "Beech" });
    l.group(x1 + 62, [11, 7], .9, "Slate"); l.group(y2 + 58, [12, 8, 5], .9, "Slate"); l.group(y1 + 18, [8, 5], .9, "Slate"); l.stones.push({ x: a + l.from(44, 60), y: level + 3, angle: l.from(-.3, .3), w: 10, h: 7, of: "Slate" });
    l.logs.push({ x: x2 + 60, y: 0, angle: 0, length: 44 }, { x: y3 + 40, y: 0, angle: 0, length: 36 }); l.flip = l.random() < .5;
}

/** Limestone: a bare pavement split by deep cracks, a cave with a spring in it, and pools stepping down behind dams of tufa. */
function gorge(l: Land) {
    const low = l.line([[120, 2.2], [37, 1], [9, .5]]), j = () => Math.round(l.from(-4, 4)), high = l.from(80, 92), far = l.from(98, 112), first = Math.round(l.from(172, 180)), last = Math.round(l.from(316, 324)), wall = 492 + j();
    l.path([[0, high], [146, high + 5], [152, high + 10], [160, first - 6], [wall - 12, last - 8], [wall - 6, last - 66], [wall, last - 70], [wall + 6, far + 58], [wall + 12, far + 54], [wall + 18, far + 6], [wall + 30, far], [639, far - 14]], 1, low);
    // Each pool is longer and lower than the last.
    const at = [166, 210 + j(), 258 + j(), 312 + j(), 384 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, at[4] - 10, wall - 16], step = (last - first) / 4, pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + step * k + (k && k < 4 ? j() : 0)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 11 + k * 1.6, k < 4 ? 8 : 2); if (k < 4) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    const flat = l.level(.35, 12), plot = (m: number, w: number) => (x: number) => smooth(1.6 - 1.6 * Math.abs(x - m) / w), plots = [plot(l.from(112, 124), 26), plot(l.from(34, 46), 20), plot(wall + 48, 26), plot(618, 24)], soil = (x: number) => (l.water[x] ? 0 : Math.max(...plots.map(p => p(x)))) * flat(x);
    l.layer("Pebbles", x => l.water[x] ? 2 : 0); l.layer("Black earth", x => 6 * soil(x)); l.layer("Dirt", x => 13 * soil(x)); l.rock = "Limestone";
    // Water has opened the joints of the pavement. A little earth has washed into them.
    for (const [from, to] of [[8, 146], [wall + 78, 634]]) for (let x = from + l.from(4, 12); x < to; x += l.from(17, 29)) { if (soil(Math.round(x)) > .05 || Math.abs(x - wall - 92) < 20) continue; const deep = l.from(20, 46), w = l.from(1.6, 3), lean = l.from(-.08, .08), y0 = l.height(x), wob = l.line([[23, 1.2], [9, .6]]), in_ = (X: number, y: number) => y < y0 + deep && Math.abs(X - x - (y - y0) * lean - wob(y)) < w * (1.15 - (y - y0) / deep * .5); l.shape(null, in_); l.shape("Black earth", (X, y) => y > y0 + deep * .62 && y < y0 + deep + 1 && Math.abs(X - x - (y - y0) * lean - wob(y)) < w * .85 + .5, [null]); }
    // The cave, with stone hanging from its roof, and a lake under the terraces.
    const drip = l.line([[14, 4], [7.3, 5], [3.1, 2]]), roof = (x: number) => first - 40 + 26 * Math.max(0, (52 - x) / 30) ** 2 + Math.max(0, drip(x) - 2) * 1.6 - 8 * smooth((x - 130) / 30); l.hollow(26, 168, roof, x => first + 5 - 9 * smooth((x - 150) / 8), 1);
    const drip2 = l.line([[17, 4], [8.1, 5], [3.7, 2]]); l.hollow(48, pools[4].a + 4, x => Math.max(last - 30 + 34 * Math.max(0, (92 - x) / 44) ** 2 + Math.max(0, drip2(x) - 2) * 1.5, l.height(x) + 21), x => last + 34 - 22 * smooth((x - pools[4].a + 40) / 34), 1);
    l.dams(pools.slice(0, 4), k => pools[k + 1].y, "Limestone");
    l.springs.push({ x: 40, y: first - 3, side: 1, rate: 46 }); l.drain = { x: wall - 20, sill: last }; l.lakes.push({ a: 27, b: 159, y: first - 1, deep: 20 }, { a: 48, b: pools[4].a + 6, y: last, deep: 50 });
    l.trees.push({ x: l.from(114, 124), kind: "Chinese elm" }, { x: l.from(34, 46), kind: "Juniper" }, { x: wall + 46, kind: "Japanese black pine" }, { x: 618, kind: "Hornbeam" });
    l.group(wall + 92, [8, 5], .9, "Limestone"); l.stones.push({ x: l.from(420, 440), y: last + 3, angle: l.from(-.3, .3), w: 12, h: 8, of: "Limestone" }); l.flip = l.random() < .5;
}

/** Dry red walls in ledges, and at the bottom a green hollow where water comes out above a seam of clay. */
function canyon(l: Land) {
    const low = l.line([[110, 2], [33, 1.2], [9, .6]]), j = () => l.from(-6, 6), high = l.from(80, 92), other = l.from(74, 86), level = Math.round(l.from(334, 342)), a = Math.round(294 + j()), b = Math.round(372 + j()), wall = Math.round(402 + j());
    l.path([[0, high], [112 + j(), high + 4], [120, 146], [128, 150], [168 + j(), 156], [176, 208], [182, 212], [212 + j(), 216], [220, 284], [228, 296], [a - 8, level - 12], [b + 8, level - 8], [wall, level - 18], [wall + 6, 236], [wall + 12, 230], [wall + 36, 226], [wall + 42, 146], [wall + 48, 140], [500 + j(), 136], [508, other + 8], [516, other], [639, other - 6]], 1, low);
    l.pool(a, b, level, l.from(10, 14), 3); const flat = l.level(.5, 10), floor = (x: number) => x > 224 && x < wall ? 1 : 0;
    l.layer("Black earth", x => floor(x) ? 4 * smooth((x - b - 2) / 8) : 0); l.layer("Sand", x => floor(x) ? 13 + low(x) - (l.water[x] ? 8 : 0) : (x < 112 || x > 516 ? 5 : 3) * flat(x)); l.layer("Dirt", x => floor(x) ? 7 : (x < 112 || x > 516 ? 14 : 5) * flat(x) ** 1.5); l.rock = "Sandstone";
    // The hollow. Rain sinks through the sandstone until it meets clay, and comes out along the top of it.
    const seam = Math.round(l.from(252, 258)), back = wall + l.from(58, 66), roof = (x: number) => seam + 6 * ((x - wall) / 60) ** 2 - 1; l.hollow(wall - 6, back, roof, x => level - 11 - 5 * smooth((x - wall) / 40), -1);
    l.shape("Black earth", (x, y) => x > wall - 4 && x < back && y > level - 13 - 5 * smooth((x - wall) / 40) && y < level - 4 - 13 * smooth((x - back + 30) / 30) + low(x * 3), ["Sandstone"]);
    const bed = l.line([[140, 3], [50, 1.2]]); for (const [y, w] of [[seam - 3, 3], [l.from(176, 190), 2]] as const) l.shape("Clay", (x, Y) => Math.abs(Y - y - bed(x) * .5 - (x < 200 ? 4 : 0)) < w && (x < 190 || x > wall + 14), ["Sandstone"]);
    for (let k = 0; k < 4; k++) { const x = Math.round(wall + 9 + k * 13 + l.from(-3, 3)), y = Math.round(roof(x)) + 2; l.shape(null, (X, Y) => Math.abs(X - x) < 2 && Y > y - 7 && Y < y + 6); l.springs.push({ x, y: y - 1, side: 0, rate: 12 }); }
    l.drain = { x: b - 6, sill: level };
    // An arch, where a softer bed has gone.
    const ax = l.from(560, 584), ay = other + l.from(40, 48), aw = l.from(26, 34), ah = l.from(16, 21), rough = l.line([[19, 1.6], [7, .8]]); l.shape(null, (x, y) => ((x - ax) / aw) ** 2 + ((y - ay + rough(x)) / ah) ** 2 < 1 && y < ay + ah * .6); l.shape("Sand", (x, y) => ((x - ax) / aw) ** 2 + ((y - ay) / ah) ** 2 < 1.3 && y >= ay + ah * .6 && y < ay + ah * .6 + 5, ["Sandstone"]);
    // Gravel from an older river, high in the wall, and a cave with a dry floor.
    const cx = l.from(60, 90); l.hollow(cx - 40, cx + 46, x => 292 + ((x - cx) / 14) ** 2, x => 330 + low(x)); l.shape("Pebbles", (x, y) => Math.abs(y - 240 - bed(x + 200)) < 4 * smooth((90 - Math.abs(x - 80)) / 40), ["Sandstone"]);
    l.trees.push({ x: l.from(82, 98), kind: "Juniper" }, { x: l.from(24, 40), kind: "Japanese black pine" }, { x: 534, kind: "Juniper" }, { x: 618, kind: "Japanese black pine" }, { x: a - l.from(18, 26), kind: "Chinese elm" }, { x: b + 16, kind: "Alder" }, { x: 146, kind: "Juniper" });
    l.group(l.from(238, 250), [13, 8, 5], .9, "Sandstone"); l.group(200, [7, 4], .9, "Sandstone"); l.group(l.from(470, 480), [9, 6], .9, "Sandstone"); l.flip = l.random() < .5;
}

/** Dark columns of basalt, and warm water running down over terraces to a shore of black sand. */
function springs(l: Land) {
    const low = l.line([[150, 2.4], [41, 1.1], [13, .5]]), j = () => Math.round(l.from(-4, 4)), high = l.from(96, 108), first = Math.round(l.from(198, 206)), level = Math.round(l.from(326, 332)), edge = 124 + j();
    l.path([[0, high - 4], [edge - 6, high + 4], [edge, high + 24], [edge + 4, first - 8], [400, 296], [420, level - 12], [446, level - 5], [450, level], [639, level + 2]], 1, low);
    const at = [edge + 10, edge + 62 + j(), edge + 124 + j(), edge + 196 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, 392], pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + k * l.from(24, 28)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 9 + k, 8); if (k < 3) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    for (let x = pools[3].b + 9; x < 424; x++) l.top[x] = pools[3].y + 8 + (level - 16 - pools[3].y) * smooth((x - pools[3].b - 9) / 18);
    // The shore: a shallow lake, an island, and rising ground.
    for (let x = 424; x < WIDTH; x++) { const far = smooth((x - 566) / 50), isle = smooth(1.4 - Math.abs(x - 512) / 22); l.top[x] = level - 12 + 12 * smooth((x - 424) / 30) + 13 * smooth((x - 440) / 24) * (1 - isle) * (1 - far) - 9 * isle - 46 * far + low(x); if (l.top[x] > level + 1 && x > 436) l.water[x] = level; }
    const sand = (x: number) => x > 416 ? 1 : 0, bed = l.line([[90, 3], [35, 1.5]]);
    l.layer("Black earth", x => x < edge - 2 ? 7 * smooth((edge - x) / 14) : x > 590 ? 6 * smooth((x - 590) / 20) : 0); l.layer("Dirt", x => x < edge - 2 ? 14 * smooth((edge - x) / 20) + low(x) : Math.max(0, x - 575) * .3); l.layer("Black sand", x => sand(x) * (18 + bed(x))); l.layer("Pebbles", x => sand(x) * (5 + bed(x + 70) * .6)); l.rock = "Basalt";
    l.shape("Tufa", (x, y) => pools.some(p => x > p.a - 3 && x <= p.b && y < l.height(x) + 3 + bed(x) * .4), ["Basalt"]); l.dams(pools, k => pools[k + 1]?.y ?? pools[3].y + 14, "Basalt");
    // A tube that lava once ran through, with water standing in it now.
    const tx = l.from(170, 200); l.hollow(tx - 66, tx + 62, x => 304 + ((x - tx) / 40) ** 2, x => 348 + low(x)); l.lakes.push({ a: tx - 66, b: tx + 62, y: 337, deep: 30 });
    // The chamber it comes from, under the cliff.
    const drip = l.line([[15, 3], [6.7, 4]]), roof = (x: number) => first - 34 + 24 * Math.max(0, (60 - x) / 34) ** 2 + Math.max(0, drip(x) - 2) - 4 * smooth((x - edge + 20) / 20); l.hollow(28, edge + 13, roof, x => first + 9 - 13 * smooth((x - edge + 6) / 7), 1); l.lakes.push({ a: 28, b: edge + 10, y: first - 1, deep: 24 });
    l.springs.push({ x: 44, y: first - 3, side: 1, rate: 46, warm: 44 }); l.warm = { a: 0, b: 398, heat: 40 }; l.drain = { x: 480, sill: level };
    l.trees.push({ x: l.from(30, 44), kind: "Japanese black pine" }, { x: l.from(84, 98), kind: "Japanese maple" }, { x: 512, kind: "Japanese black pine" }, { x: 616, kind: "Cherry blossom" }, { x: 588, kind: "Juniper" });
    l.group(438, [9, 6, 4], .9, "Basalt"); l.group(500, [6, 4], .9, "Basalt"); l.stones.push({ x: 548, y: level + 1, angle: .1, w: 10, h: 8, of: "Basalt" }); l.flip = l.random() < .5;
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
    const crag = at(l.from(.05, .09));
    const lead = at(bank - l.from(.12, .15));
    l.trees.push({ x: lead, kind: "Japanese black pine" }, { x: crag - s * 4, kind: "Juniper" }, { x: at(.95), kind: l.random() < .5 ? "Japanese maple" : "Cherry blossom" }, { x: at(.21), kind: "Japanese maple" }, { x: isles[0] - s * 25, kind: "Juniper" });
    l.group(isles[0] + s * 6, [15, 9, 6]); l.group(isles[1], [9, 5]); l.group(at(bank - .02), [10, 6, 5]);
    l.logs.push({ x: at(.17), y: 0, angle: 0, length: 36 });
}

/** Flat ground and nothing else. */
function empty(l: Land) { l.each(x => { l.top[x] = HEIGHT - 60; l.soil[x] = 44; }); }

export const worlds: Record<string, { name: string; lay(l: Land): void; /** Whether seed lies on it to start with. */ sown: boolean; }> = {
    meadow: { name: "Pond and meadow", lay: meadow, sown: true },
    forest: { name: "Forest ravine", lay: forest, sown: true },
    gorge: { name: "Limestone gorge", lay: gorge, sown: true },
    canyon: { name: "Sandstone canyon", lay: canyon, sown: true },
    springs: { name: "Hot springs", lay: springs, sown: true },
    dry: { name: "Dry garden", lay: dry, sown: true },
    empty: { name: "Empty", lay: empty, sown: false },
};

/** Numbers from 0 to 1, the same for the same seed. */
export function randoms(seed: number): Random {
    let s = seed >>> 0 || 1;
    return () => { s = Math.imul(s ^ s >>> 15, s | 1); s ^= s + Math.imul(s ^ s >>> 7, s | 61); s = s + 0x6d2b79f5 >>> 0; return ((s ^ s >>> 14) >>> 0) / 4294967296; };
}

/** Layers over rock, and what's cut out of them or let into them. */
function paintLayers(l: Land, map: Uint8Array) {
    const id = (m: string | null) => m ? byName(m).id : 0, rock = id(l.rock), water = id("Water"), names = l.layers.map(k => id(k.material)), sands = [id("Sand"), id("Black sand")], soil = id("Dirt");
    // Trees need soil to start in, so sand has blown clear of the spots where their seeds caught.
    const clear = (x: number, deep: number) => !l.water[x] && l.trees.some(t => ((t.x - x) / 17) ** 2 + (deep / (10 + 1.5 * Math.sin(x * .8))) ** 2 < 1);
    for (let x = 0; x < WIDTH; x++) {
        let y = 0; const top = Math.max(1, Math.round(l.top[x])); for (; y < top; y++) map[y * WIDTH + x] = 0;
        l.layers.forEach((k, i) => { for (let n = Math.round(k.deep[x]); n > 0 && y < HEIGHT - 2; n--) map[y++ * WIDTH + x] = sands.includes(names[i]) && clear(x, y - top) ? soil : names[i]; });
        for (; y < HEIGHT; y++) map[y * WIDTH + x] = rock;
    }
    for (const s of l.shapes) { const to = id(s.material), only = s.only?.map(id); for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { const c = y * WIDTH + x; if ((only ? only.includes(map[c]) : map[c] !== 0) && s.in(x, y)) map[c] = to; } }
    for (const k of l.lakes) for (let x = Math.round(k.a); x <= k.b; x++) for (let y = k.y; y < k.y + k.deep; y++) if (!map[y * WIDTH + x]) map[y * WIDTH + x] = water;
    for (let x = 0; x < WIDTH; x++) if (l.water[x]) for (let y = l.water[x] | 0; y < HEIGHT && !map[y * WIDTH + x]; y++) map[y * WIDTH + x] = water;
}
/** Soil over bedrock, with sand and gravel on it. */
function paintPlain(l: Land, map: Uint8Array) {
    const [Rock, Dirt, Sand, Gravel, Water] = ["Bedrock", "Dirt", "Sand", "Gravel", "Water"].map(m => byName(m).id), vein = l.line([[210, 5], [70, 3]]);
    // Where the rock comes up it does so on a slope.
    const rocks = Float32Array.from(l.top, (y, x) => Math.min(HEIGHT - 8, y + l.soil[x] + l.sand[x] * .5 + l.gravel[x])), steep = l.line([[60, .7], [23, .5]]);
    for (let x = 1; x < WIDTH; x++) rocks[x] = Math.min(rocks[x], Math.max(rocks[x - 1] + 1.5 + steep(x), l.top[x] + Math.min(l.soil[x], 5)));
    for (let x = WIDTH - 2; x >= 0; x--) rocks[x] = Math.min(rocks[x], Math.max(rocks[x + 1] + 1.5 + steep(x), l.top[x] + Math.min(l.soil[x], 5)));
    for (let x = 0; x < WIDTH; x++) {
        const top = Math.round(l.top[x]), rock = Math.round(rocks[x]), sand = top + Math.round(l.sand[x]), gravel = sand + Math.round(l.gravel[x]);
        // Between soil and rock lies what the rock has crumbled to, and here and there a bed of sand.
        const crumbs = l.soil[x] > 24 ? rock - Math.round(4 + vein(x) * .5) : rock, bed = l.soil[x] > 34 ? top + Math.round(l.soil[x] * .55 + vein(x)) : HEIGHT, thick = Math.max(0, Math.round(vein(x * 1.3 + 200) * .7));
        for (let y = 0; y < HEIGHT; y++) map[y * WIDTH + x] = y >= rock ? Rock : y >= top ? y < sand ? Sand : y < gravel || y >= crumbs ? Gravel : y >= bed && y < bed + thick ? Sand : Dirt : l.water[x] && y >= l.water[x] ? Water : 0;
    }
}
/** Turns a world round, so that it faces the other way. */
function turn(l: Land, map: Uint8Array) {
    for (let y = 0; y < HEIGHT; y++) map.subarray(y * WIDTH, (y + 1) * WIDTH).reverse();
    for (const a of [l.top, l.soil, l.sand, l.gravel, l.water]) a.reverse();
    for (const o of [...l.stones, ...l.logs]) { o.x = WIDTH - o.x; o.angle = -o.angle; }
    for (const o of l.trees) o.x = WIDTH - 1 - o.x;
    for (const o of l.springs) { o.x = WIDTH - 1 - o.x; o.side = -o.side; }
    if (l.warm) l.warm = { a: WIDTH - l.warm.b, b: WIDTH - l.warm.a, heat: l.warm.heat };
    if (l.drain) l.drain.x = WIDTH - 1 - l.drain.x;
}

/** Lays out a world and paints it into the core's map, one material to a pixel. */
export function paintWorld(name: string, seed: number, map: Uint8Array) {
    const l = new Land(randoms(seed)), Water = byName("Water").id; for (let k = 0; k < 8; k++) l.random();
    (worlds[name] ?? worlds.meadow).lay(l);
    if (l.layers.length) { paintLayers(l, map); if (l.flip) turn(l, map); } else paintPlain(l, map);
    // Stones lie in the ground: it makes room for them.
    for (const { x, y, angle, w, h } of l.stones) {
        const c = Math.cos(angle), s = Math.sin(angle), r = Math.ceil(Math.hypot(w, h)) + 1;
        for (let Y = Math.floor(y - r); Y <= y + r; Y++) for (let X = Math.floor(x - r); X <= x + r; X++) { const u = (X + .5 - x) * c + (Y + .5 - y) * s, v = (Y + .5 - y) * c - (X + .5 - x) * s; if (X >= 0 && X < WIDTH && Y >= 0 && Y < HEIGHT && Math.abs(u) < w + .8 && Math.abs(v) < h + .8) map[Y * WIDTH + X] = 0; }
    }
    // Wild seed lies here and there wherever there's room over the ground, in the mouths of caves too, and on the beds of ponds.
    const open = (c: number) => !map[c] || map[c] === Water;
    if ((worlds[name] ?? worlds.meadow).sown) for (let x = 3; x < WIDTH - 3; x++) for (let y = 4; y < HEIGHT; y++) { const c = (y - 1) * WIDTH + x; if (!open(c) || open(c + WIDTH) || !open(c - WIDTH) || !open(c - 3 * WIDTH)) continue; if (l.random() < (map[c] === Water ? .2 : .5)) l.seeds.push(c); }
    // Logs lie on it, along its slope, on the most level ground there is close by.
    for (const g of l.logs) {
        let best = 1e9, at = g.x; for (let e = -110; e <= 110; e += 2) { const x = g.x + e, far = g.length / 2 + 2; if (x < far + 4 || x > WIDTH - far - 4 || l.water[Math.round(x)]) continue; let bend = Math.abs(l.height(x - far) - l.height(x + far)) * .7 + Math.abs(e) * .1; const mid = (l.height(x - far) + l.height(x + far)) / 2; for (let q = -1; q <= 1; q += .2) bend += Math.abs(l.height(x + q * far) - mid - (l.height(x + far) - l.height(x - far)) / 2 * q) * .9; for (const o of l.stones) if (Math.abs(o.x - x) < o.w + far) bend += 40; for (const t of l.trees) if (Math.abs(t.x - x) < far + 4) bend += 25; if (bend < best) { best = bend; at = x; } } g.x = at; const half = g.length / 2, a = l.crest(g.x - half * .7, 5), e = l.crest(g.x + half * .7, 5); g.angle = Math.atan2(e - a, half * 1.4); g.y = Math.min((a + e) / 2, l.crest(g.x, 6)) - 5;
    }
    for (const t of l.trees) { t.x = Math.round(Math.max(6, Math.min(WIDTH - 7, t.x))); if (!trees.some(k => k.name === t.kind)) throw Error(t.kind); }
    return l;
}
