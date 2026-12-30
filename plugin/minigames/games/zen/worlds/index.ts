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
/** Where a seed of a tree lies: on the first ground down from the sky, or from y. */
export interface Planted { x: number; kind: string; y?: number; }
/** Water that comes from a cleft at x, y, looking to one side. `rate` is in pixels a second, and `warm` in degrees. */
export interface Spring { x: number; y: number; side: number; rate: number; warm?: number; }
type Shape = (x: number, y: number) => boolean;
type Box = [left: number, top: number, right: number, bottom: number];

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
    readonly shapes: { material: string | null; in: Shape; only?: (string | null)[]; box?: Box; }[] = [];
    /** The caves among them, which cracks keep clear of, so that no soil runs out through a roof. */
    private readonly caves: Shape[] = [];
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
    readonly drains: { x: number; sill: number; }[] = [];
    /** Openings in the top of the land. No soil lies at their edges, or it would pour in. */
    readonly gaps: { x: number; w: number; }[] = [];
    /** Openings right through the rock, with sky behind them. */
    readonly arches: { x: number; y: number; w: number; h: number; }[] = [];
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
    shape(material: string | null, in_: Shape, only?: (string | null)[], box?: Box) { this.shapes.push({ material, in: in_, only, box }); }
    /** Cuts a cave with a rough roof and floor. Its ends close in a curve, but for the side it opens to: -1, 1, or 0 for neither. */
    hollow(a: number, b: number, roof: (x: number) => number, floor: (x: number) => number, opens = 0) {
        const r1 = this.line([[31, 2.2], [13, 1.4], [5, .7]]), f1 = this.line([[37, 1.6], [15, .8]]), bend = Math.min(34, (b - a) * .4), shut = (x: number) => { const e = Math.min(opens < 0 ? 99 : (x - a) / bend, opens > 0 ? 99 : (b - x) / bend); return e >= 1 ? 0 : 1 - Math.sqrt(Math.max(0, 1 - (1 - e) ** 2)); };
        const cut: Shape = (x, y) => { if (x < a || x > b) return false; const top = roof(x) + r1(x), low = floor(x) + f1(x), k = shut(x) * (low - top); return y > top + k * .62 && y < low - k * .38; }; this.caves.push(cut); this.shape(null, cut);
    }
    /** A passage through points, each with how wide it is there. It has a rough roof and a level floor of `floor`, or of bare rock. */
    tunnel(points: [x: number, y: number, r: number][], floor?: string, depth = 5) {
        const rough = this.line([[53, .1], [23, .06], [9, .025]]), box: Box = [WIDTH, HEIGHT, 0, 0]; for (const [x, y, r] of points) { box[0] = Math.min(box[0], x - r * 1.5); box[1] = Math.min(box[1], y - r * 1.5); box[2] = Math.max(box[2], x + r * 1.5); box[3] = Math.max(box[3], y + r * 1.5); }
        const at = (x: number, y: number): [far: number, down: number] => {
            let best = 9, down = 0;
            for (let k = 0; k < Math.max(1, points.length - 1); k++) {
                const [a, b, p] = points[k], [c, d, q] = points[Math.min(k + 1, points.length - 1)], l = (c - a) ** 2 + (d - b) ** 2 || 1; const t = Math.max(0, Math.min(1, ((x - a) * (c - a) + (y - b) * (d - b)) / l));
                const r = p + (q - p) * t, u = x - a - (c - a) * t, v = y - b - (d - b) * t, far = Math.hypot(u, v) / r; if (far < best) { best = far; down = v / r; }
            }
            return [best + rough(x + y * .7) + (down < 0 ? rough(x * 1.7 + 90) : 0), down];
        };
        this.caves.push((x, y) => x > box[0] && x < box[2] && y > box[1] && y < box[3] && at(x, y)[0] < 1.05); this.shape(null, (x, y) => { const [far, down] = at(x, y); return far < 1 && down < .5; }, undefined, box);
        if (floor) { const f = this.line([[23, 1.2], [9, .6]]); this.shape(floor, (x, y) => { const [far, down] = at(x, y); return down >= .5 && far < 1.05 + (depth + f(x)) / 24; }, [this.rock], box); }
    }
    private hollowed(x: number, y: number, near: number) { return this.caves.some(c => { for (let e = 0; e < 8; e++) for (const r of [near / 2, near]) if (c(x + Math.cos(e * .785) * r, y + Math.sin(e * .785) * r)) return true; return c(x, y); }); }
    /** A crack in the rock, from a point and mostly downwards. Earth has washed into it, which roots follow, but for its top when it's `open`. Here and there it widens to a pocket. */
    crack(x: number, y: number, long: number, lean: number, wide = 2.4, open = 0, forks = 1) {
        const way: [number, number, number][] = [[x, y, wide]]; let X = x, Y = y, go = lean;
        for (let far = 0; far < long;) { const step = this.from(9, 17); go += (lean - go) * .4 + this.from(-.5, .5); far += step; X += Math.sin(go) * step; Y += Math.cos(go) * step; if (X < 2 || X > WIDTH - 3 || Y > HEIGHT - 4 || this.hollowed(X, Y, 14)) break; way.push([X, Y, wide * (1 - .55 * far / long)]); }
        if (way.length < 2 || way[way.length - 1][1] - y < Math.min(24, long * .6)) return;
        const rag = this.line([[17, .5], [6, .5]]), near = (a: number, b: number) => { let best = 99; for (let k = 0; k < way.length - 1; k++) { const [p, q, r] = way[k], [c, d, e] = way[k + 1], t = Math.max(0, Math.min(1, ((a - p) * (c - p) + (b - q) * (d - q)) / ((c - p) ** 2 + (d - q) ** 2))); best = Math.min(best, Math.hypot(a - p - (c - p) * t, b - q - (d - q) * t) - r - (e - r) * t); } return best + rag(a + b); };
        const box: Box = [Math.min(...way.map(w => w[0])) - 6, y - 3, Math.max(...way.map(w => w[0])) + 6, Math.max(...way.map(w => w[1])) + 6], earth = y + long * open; this.shape(null, (a, b) => b < earth && near(a, b) < 0, [this.rock], box); this.shape("Black earth", (a, b) => b >= earth && near(a, b) < 0, [this.rock], box);
        // A pocket, half full of earth, with room over it.
        if (way.length > 3 && this.random() < .6) { const [p, q] = way[1 + Math.floor(this.random() * (way.length - 2))], r = this.from(5, 8.5), h = r * .7, lump = this.line([[11, .12], [5, .08]]), in_ = (a: number, b: number) => ((a - p) / r) ** 2 + ((b - q) / h) ** 2 < 1 + lump(a + b); this.shape(null, (a, b) => in_(a, b) && b < q - 1, [this.rock, "Black earth"], [p - 10, q - 8, p + 10, q + 8]); this.shape("Black earth", (a, b) => in_(a, b) && b >= q - 1, [this.rock], [p - 10, q - 8, p + 10, q + 8]); }
        if (forks > 0 && way.length > 2) { const k = 1 + Math.floor(this.random() * (way.length - 2)); this.crack(way[k][0], way[k][1], long * this.from(.35, .55), lean + (this.random() < .5 ? -1 : 1) * this.from(.6, 1), wide * .7, 0, forks - 1); }
    }
    /** A shelf of rock that juts from a face at x, with earth on it behind a lip. */
    ledge(x: number, y: number, w: number, side: number, soil = 7) {
        const under = this.line([[17, 1.6], [7, .9]]), out = (a: number) => (a - x) * side / w, box: Box = [x - w - 9, y - 12, x + w + 9, y + 30];
        this.shape(this.rock, (a, b) => { const u = out(a); return u > -.35 && u < 1 && b >= y - (u > .82 ? 4 : 0) && b < y + 5 + 17 * Math.max(0, 1 - u) ** .8 + under(a); }, [null], box);
        this.shape("Dirt", (a, b) => { const u = out(a); return u > -.35 && u <= .82 && b < y && b >= y - soil * smooth((1 - u) * 3.4) + under(a) * .4; }, [null], box);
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
    const low = l.line([[190, 4], [70, 2.4], [29, .8]]), level = Math.round(l.from(316, 324)), a = Math.round(l.from(292, 304)), b = Math.round(l.from(486, 506)), high = l.from(100, 116), seam = (x: number) => 206 + x * .13 + low(x * .6 + 300) * .8;
    l.path([[0, high + 6], [45, high], [95, high + 13], [150, 164], [200, 212], [246, 262], [a - 6, level - 9], [a, level - 3], [b + 3, level - 4], [b + 40, level - 16], [585, 272], [639, 254]], 16, low);
    for (let x = a - 14; x < a; x++) l.top[x] = Math.min(l.top[x], level - 3);
    l.pool(a, b, level, l.from(44, 54), 3); for (let x = b + 1; x < b + 26; x++) l.top[x] = Math.min(l.top[x], level - 3 - (x - b) * .18);
    const mouth = Math.round((() => { let x = 160; while (x < 260 && l.top[x] < seam(x) + 1) x++; return x; })()), wet = (x: number) => smooth((x - mouth + 4) / 8) * smooth((a + 6 - x) / 10), inside = (x: number) => x > a && x < b ? 1 : 0;
    l.layer("Pebbles", x => 2.4 * wet(x) + (inside(x) ? 2 * smooth((40 - (x - a)) / 30) : 0));
    l.layer("Black earth", x => (6 + 3 * smooth((x - 480) / 60) + low(x * 2) * .4) * (1 - wet(x)) * (1 - inside(x) * .7));
    l.layer("Dirt", x => (12 + 4 * Math.sin(x / 9)) * smooth((mouth - 20 - x) / 24)); // enough for the birches on the bank
    l.layer("Sand", x => Math.max(0, seam(x) - l.top[x] - 6) * (x < mouth + 4 ? 1 : 0));
    l.layer("Dirt", x => x > b - 20 ? 16 * smooth((x - b + 20) / 50) + low(x + 50) : 0);
    l.layer("Clay", x => 21 + low(x * .7 + 80) * 1.8 + (x < mouth ? 6 : 0) - 6 * inside(x));
    // An older valley lies under this one: the bed of its stream, its soil, and what the ice left.
    const old = l.line([[210, 6], [80, 3]]); l.layer("Pebbles", x => Math.max(0, 5 + old(x))); l.layer("Dirt", x => 8 + old(x + 90) * .5); l.layer("Clay", x => Math.max(2, 7 - old(x) * .7)); l.layer("Gravel", x => 6 + low(x * 1.3) * 1.2); l.rock = "Slate";
    // Burrows in the far bank, and cracks in the slate.
    const den = b + l.from(62, 72); l.tunnel([[den, l.height(den) - 3, 4.5], [den + 14, l.height(den) + 13, 4], [den + 34, l.height(den) + 18, 6.5], [den + 52, l.height(den) + 15, 4]]);
    // A bed of old pebbles in the sand, and one of clay.
    const vein = l.line([[130, 7], [47, 2]]), at = l.from(142, 156); l.shape("Pebbles", (x, y) => Math.abs(y - at - vein(x)) < 2.2 * smooth((150 - x) / 60), ["Sand"]); l.shape("Clay", (x, y) => Math.abs(y - at - 22 - vein(x + 60) * .6) < 1.6 * smooth((x - 20) / 50), ["Sand"]);
    l.shape(null, (x, y) => x > mouth - 13 && x < mouth + 3 && y > l.top[mouth] - 6 && y < l.top[mouth] + 1); l.shape("Slate", (x, y) => x > mouth - 17 - 34 * smooth((y - l.top[mouth] + 3) / 3) && x < mouth && y > l.top[mouth] - 11 && y <= l.top[mouth] + 7 + 26 * smooth((x - mouth + 30) / 16), ["Sand", "Clay", "Black earth", "Pebbles"]);
    l.springs.push({ x: mouth - 9, y: Math.round(l.top[mouth]) - 1, side: 1, rate: 26 }); l.drains.push({ x: b - 8, sill: level });
    for (const x of [30, 92, 180, 560, 616]) l.crack(x, HEIGHT - l.from(64, 78), 60, l.from(-.3, .3), 2.2);
    l.trees.push({ x: l.from(40, 58), kind: "Silver birch" }, { x: l.from(88, 108), kind: "Silver birch" }, { x: a - l.from(26, 34), kind: "Alder" }, { x: b + l.from(22, 32), kind: "Alder" }, { x: l.from(566, 590), kind: l.random() < .5 ? "Cherry blossom" : "Japanese maple" }, { x: 626, kind: "Hornbeam" });
    l.group(a + 12, [9, 6], .8); l.group(l.from(536, 548), [12, 7, 5]); l.stones.push({ x: b - l.from(50, 70), y: level + l.from(4, 8), angle: l.from(-.2, .2), w: 11, h: 8 });
    l.logs.push({ x: l.from(545, 560), y: 0, angle: 0, length: l.from(40, 54) }); l.flip = l.random() < .5;
}

/** A deep, narrow valley of slate, with woods on its shelves and a thin fall into the stream at the bottom. */
function forest(l: Land) {
    const low = l.line([[90, 2.4], [31, 1.2], [11, .5]]), j = () => l.from(-7, 7), level = Math.round(l.from(366, 372)), sh = [l.from(106, 116), l.from(166, 178), l.from(232, 244)], r = [l.from(98, 108), l.from(158, 170), l.from(226, 240), l.from(292, 304)];
    const x1 = 82 + j(), x2 = 160 + j(), x3 = 246 + j(), y1 = 390 + j(), y2 = 448 + j(), y3 = 520 + j(), y4 = 584 + j();
    l.path([[0, sh[0] - 6], [x1 - 6, sh[0]], [x1, sh[1] - 6], [x1 + 8, sh[1]], [x2 - 6, sh[1] + 9], [x2, sh[2] - 8], [x2 + 8, sh[2] - 4], [x3 - 4, sh[2] + 5], [x3 + 8, level - 4], [y1 - 8, level - 6], [y1, r[3] + 6], [y1 + 8, r[3] + 3], [y2 - 6, r[3] - 6], [y2, r[2] + 6], [y2 + 8, r[2] + 2], [y3 - 6, r[2] - 10], [y3, r[1] + 8], [y3 + 8, r[1] + 3], [y4 - 6, r[1] - 6], [y4, r[0] + 6], [639, r[0]]], 2, low);
    const a = Math.round(x3 + 12), b = Math.round(y1 - 12), flat = l.level(), light = Math.round(y3 + 37); l.gaps.push({ x: light, w: 4 }); l.pool(a, b, level, l.from(13, 17), 3);
    const bank = (x: number) => x > a - 4 && x < b + 6 ? 0 : 1, deep = (x: number) => flat(x) * bank(x);
    l.layer("Pebbles", x => bank(x) ? 0 : 3); l.layer("Black earth", x => 7 * deep(x)); l.layer("Dirt", x => (15 + low(x * 1.7) * 2) * deep(x) ** 1.5); l.rock = "Slate";

    // A stream runs through the hill, and comes out under the fall. Another cave goes into the far bank, and a room over it has a shaft up to the light. No slab is cut off all round: each hangs on to the hill at one end.
    l.tunnel([[17, 326, 9], [44, 328, 17], [104, 336, 25], [168, 342, 17], [x3 + 6, 350, 16]], "Pebbles", 3); l.springs.push({ x: 15, y: 327, side: 1, rate: 16 });
    l.tunnel([[y1 - 4, level - 14, 13], [446, 350, 19], [528, 344, 25], [584, 350, 14], [614, 346, 15]], "Black earth"); l.tunnel([[light, r[1] - 4, 4.5], [light + 4, r[1] + 26, 4], [light, r[2] - 14, 7]]); l.lakes.push({ a: b, b: 625, y: level, deep: 20 });
    // Dry caves higher up.
    l.tunnel([[x2 + 3, sh[2] - 22, 12], [x2 - 44, sh[2] - 14, 14], [48, sh[2] - 24, 10], [16, sh[2] - 12, 12]], "Black earth"); l.tunnel([[y3 + 16, r[2] + 2, 8], [y3 + 44, r[2] + 4, 17], [616, r[2] - 6, 11]], "Black earth");
    // Shelves that jut from the faces.
    const s1 = l.from(296, 306), s2 = l.from(268, 276); l.ledge(x3 + 5, s1, 24, 1); l.ledge(y1 + 1, s1 + 32, 20, -1); l.ledge(y3 + 2, s2 - 78, 20, -1); l.ledge(x1 + 2, sh[0] + 34, 17, 1, 6);
    // The spring comes out under the lip of a shelf and falls clear of the rock. The stream goes away under the other side.
    const mouth = Math.round(x3 + 1), y = Math.round(sh[2] + 34), worn = l.line([[27, 1.3], [9, .8]]); l.shape(null, (X, Y) => X > mouth - 13 && X < mouth + 24 && Y > y - 7 - worn(X) * .5 && Y <= y); l.shape("Slate", (X, Y) => X > mouth - 20 && X < mouth + 10 && Y > y && Y < y + 9 - Math.max(0, X - mouth) * .5, [null]);
    l.springs.push({ x: mouth - 11, y: y - 1, side: 1, rate: 40 }); l.drains.push({ x: b + 2, sill: level });
    for (const [x, long, lean] of [[l.from(14, 28), 130, .15], [l.from(52, 66), 96, .3], [x1 + 34, 90, -.2], [x2 + 44, 66, .1], [y1 + 34, 40, .2], [y2 + 24, 74, .35], [y3 + 16, 40, -.1], [y4 + 24, 110, -.15]]) l.crack(x, l.height(x) + 14, long, lean, 2.6);
    l.trees.push({ x: 26, kind: "Beech" }, { x: 62, kind: "Hornbeam" }, { x: l.from(112, 134), kind: "Beech" }, { x: x2 + l.from(30, 44), kind: "Hornbeam" }, { x: y1 + l.from(26, 36), kind: "Japanese maple" }, { x: y2 + l.from(26, 38), kind: "Larch" }, { x: y3 + l.from(30, 40), kind: "Beech" }, { x: y4 + 18, kind: "Larch" }, { x: 624, kind: "Beech" }, { x: y1 - 10, y: s1 + 14, kind: "Japanese maple" });
    l.group(x1 + 56, [11, 7], .9, "Slate"); l.group(y2 + 52, [12, 8, 5], .9, "Slate"); l.group(y1 + 14, [8, 5], .9, "Slate"); l.stones.push({ x: a + l.from(50, 74), y: level + 3, angle: l.from(-.3, .3), w: 10, h: 7, of: "Slate" });
    l.logs.push({ x: x2 + 56, y: 0, angle: 0, length: 40 }, { x: y3 + 36, y: 0, angle: 0, length: 30 }); l.flip = l.random() < .5;
}

/** Limestone: a bare pavement split by deep cracks, a cave with a spring in it, and pools stepping down behind dams of tufa. */
function gorge(l: Land) {
    const low = l.line([[120, 2.2], [37, 1], [9, .5]]), j = () => Math.round(l.from(-4, 4)), high = l.from(80, 92), far = l.from(98, 112), first = Math.round(l.from(172, 180)), last = Math.round(l.from(364, 370)), wall = 492 + j();
    l.path([[0, high], [146, high + 5], [152, high + 10], [160, first - 6], [wall - 12, last - 8], [wall - 6, last - 66], [wall, last - 70], [wall + 6, far + 58], [wall + 12, far + 54], [wall + 18, far + 6], [wall + 30, far], [639, far - 14]], 1, low);
    // Each pool is longer and lower than the last.
    const at = [166, 210 + j(), 258 + j(), 312 + j(), 384 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, at[4] - 10, wall - 16], step = (last - first) / 4, pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + step * k + (k && k < 4 ? j() : 0)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 11 + k * 1.6, k < 4 ? 8 : 2); if (k < 4) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    l.gaps.push({ x: wall + 60, w: 5 }); const flat = l.level(.35, 12), plot = (m: number, w: number) => (x: number) => smooth(1.6 - 1.6 * Math.abs(x - m) / w), plots = [plot(l.from(112, 124), 26), plot(l.from(34, 46), 20), plot(wall + 48, 26), plot(618, 24)], soil = (x: number) => (l.water[x] ? 0 : Math.max(...plots.map(p => p(x)))) * flat(x);
    l.layer("Pebbles", x => l.water[x] ? 2 : 0); l.layer("Black earth", x => 6 * soil(x)); l.layer("Dirt", x => 13 * soil(x)); l.rock = "Limestone";
    // Water has opened the joints of the pavement. A little earth has washed into them.
    for (const [from, to] of [[8, 146], [wall + 78, 634]]) for (let x = from + l.from(4, 12); x < to; x += l.from(17, 29)) { if (soil(Math.round(x)) > .05 || Math.abs(x - wall - 92) < 20 || Math.abs(x - wall - 60) < 12) continue; const deep = l.from(20, 46), w = l.from(1.6, 3), lean = l.from(-.08, .08), y0 = l.height(x), wob = l.line([[23, 1.2], [9, .6]]), in_ = (X: number, y: number) => y < y0 + deep && Math.abs(X - x - (y - y0) * lean - wob(y)) < w * (1.15 - (y - y0) / deep * .5); l.shape(null, in_); l.shape("Black earth", (X, y) => y > y0 + deep * .62 && y < y0 + deep + 1 && Math.abs(X - x - (y - y0) * lean - wob(y)) < w * .85 + .5, [null]); }

    // The cave, with stone hanging from its roof, and a lake under the terraces.
    const drip = l.line([[14, 4], [7.3, 5], [3.1, 2]]), roof = (x: number) => first - 40 + 26 * Math.max(0, (52 - x) / 30) ** 2 + Math.max(0, drip(x) - 2) * 1.6 - 8 * smooth((x - 130) / 30); l.hollow(26, 168, roof, x => first + 5 - 9 * smooth((x - 150) / 8), 1);
    const drip2 = l.line([[17, 4], [8.1, 5], [3.7, 2]]); l.hollow(48, pools[4].a - 10, x => Math.max(last - 34 + 34 * Math.max(0, (92 - x) / 44) ** 2 + Math.max(0, drip2(x) - 2) * 1.5, l.height(x) + 21), x => last + 22 - 12 * smooth((x - pools[4].a + 40) / 34));
    // Between them a stream has cut its own way.
    const mid = Math.round((first + last) / 2) - 2; l.tunnel([[17, mid - 4, 9], [50, mid, 17], [112, mid + 1, 24], [160, mid + 9, 15], [186, mid + 12, 10]], "Pebbles", 2); l.springs.push({ x: 14, y: mid - 2, side: 1, rate: 14 }); l.drains.push({ x: 150, sill: last }, { x: 176, sill: mid + 13 });
    // The far wall: caves one over the other, a shaft of light into the highest, and shelves with a little earth.
    const shaft = wall + 26, h = [far + 52, far + 122, last - 62], up = l.from(-4, 4); l.tunnel([[wall + 42, h[0] + 24, 8], [566, h[0] + 16 + up, 18], [614, h[0] + 24, 10]], "Black earth"); l.tunnel([[wall, h[1] + 30, 11], [548, h[1] + 34, 18], [590, h[1] + 28, 13], [612, h[1] + 32, 9]], "Black earth"); l.tunnel([[wall - 8, last - 14, 13], [544, last - 20, 20], [592, last - 14, 16], [616, last - 18, 10]], "Pebbles", 4);
    l.tunnel([[shaft + 34, far - 6, 5], [shaft + 40, h[0] - 14, 4.5], [shaft + 36, h[0] + 12, 7]]);
    l.ledge(wall + 9, h[0] + 58, 26, -1); l.ledge(wall, h[2] + 4, 22, -1);
    l.dams(pools.slice(0, 4), k => pools[k + 1].y, "Limestone");
    l.springs.push({ x: 40, y: first - 3, side: 1, rate: 46 }); l.drains.push({ x: wall - 20, sill: last }); l.lakes.push({ a: 27, b: 159, y: first - 1, deep: 20 }, { a: 48, b: pools[4].a - 8, y: last, deep: 32 });
    for (const [x, y, long, lean] of [[18, high + 70, 60, .2], [136, first + 22, 40, -.3], [30, first + 34, 40, .1], [wall + 90, far + 24, 40, .1], [wall + 128, far + 100, 40, -.2], [wall + 40, far + 176, 50, .2], [wall + 116, far + 186, 50, -.1], [24, last - 74, 44, .2], [86, last - 74, 30, -.1]]) l.crack(x, y, long, lean, 2.4);
    l.trees.push({ x: l.from(114, 124), kind: "Chinese elm" }, { x: l.from(34, 46), kind: "Juniper" }, { x: wall + 46, kind: "Japanese black pine" }, { x: 618, kind: "Hornbeam" }, { x: wall - 12, y: far + 78, kind: "Juniper" });
    l.group(wall + 92, [8, 5], .9, "Limestone"); l.stones.push({ x: l.from(420, 440), y: last + 3, angle: l.from(-.3, .3), w: 12, h: 8, of: "Limestone" }); l.flip = l.random() < .5;
}

/** Dry red walls in ledges, and at the bottom a green hollow where water comes out above a seam of clay. */
function canyon(l: Land) {
    const low = l.line([[110, 2], [33, 1.2], [9, .6]]), j = () => l.from(-6, 6), high = l.from(84, 94), other = l.from(78, 88), level = Math.round(l.from(366, 372)), a = Math.round(294 + j()), b = Math.round(372 + j()), wall = Math.round(402 + j()), slot = Math.round(l.from(56, 66)), fin = 472 + j() * .5, gully = [other + 116, 548 + j() * .5, 582];
    l.path([[0, high], [112 + j(), high + 4], [120, 152], [128, 156], [168 + j(), 162], [176, 226], [182, 230], [212 + j(), 234], [220, 312], [228, 326], [a - 8, level - 12], [b + 8, level - 8], [wall, level - 18], [wall + 6, 256], [wall + 12, 250], [wall + 32, 246], [wall + 38, 182], [fin - 6, 178], [fin, other + 8], [fin + 5, other], [gully[1] - 6, other + 3], [gully[1], gully[0] - 6], [gully[1] + 6, gully[0]], [gully[2] - 6, gully[0] - 3], [gully[2], other + 2], [gully[2] + 6, other - 4], [639, other - 8]], 1, low);
    l.gaps.push({ x: slot, w: 7 }); l.pool(a, b, level, l.from(11, 15), 3); const flat = l.level(.5, 10), floor = (x: number) => x > 224 && x < wall ? 1 : 0, rim = (x: number) => x < 112 || x > gully[2] ? 1 : 0;
    l.layer("Black earth", x => floor(x) ? 4 * smooth((x - b - 2) / 8) : 0); l.layer("Sand", x => floor(x) ? 13 + low(x) - (l.water[x] ? 8 : 0) : (rim(x) ? 5 : 3) * flat(x)); l.layer("Dirt", x => floor(x) ? 7 : (rim(x) ? 14 : 6) * flat(x) ** 1.5); l.rock = "Sandstone";
    // The hollow. Rain sinks through the sandstone until it meets clay, and comes out along the top of it.
    const seam = Math.round(l.from(284, 290)), back = wall + l.from(58, 66), roof = (x: number) => seam + 6 * ((x - wall) / 60) ** 2 - 1; l.hollow(wall - 6, back, roof, x => level - 11 - 5 * smooth((x - wall) / 40), -1);
    l.shape("Black earth", (x, y) => x > wall - 4 && x < back && y > level - 13 - 5 * smooth((x - wall) / 40) && y < level - 4 - 13 * smooth((x - back + 30) / 30) + low(x * 3), ["Sandstone"]);
    const bed = l.line([[140, 3], [50, 1.2]]); for (const [y, w] of [[seam - 3, 3], [l.from(196, 206), 2]] as const) l.shape("Clay", (x, Y) => Math.abs(Y - y - bed(x) * .5 - (x < 200 ? 4 : 0)) < w && (x < 190 || x > wall + 14), ["Sandstone"]);
    for (let k = 0; k < 4; k++) { const x = Math.round(wall + 9 + k * 13 + l.from(-3, 3)), y = Math.round(roof(x)) + 2; l.shape(null, (X, Y) => Math.abs(X - x) < 2 && Y > y - 7 && Y < y + 6); l.springs.push({ x, y: y - 1, side: 0, rate: 12 }); }
    l.drains.push({ x: b - 6, sill: level });
    // A slot, worn by floods: narrow and winding, with light only at its top, and a room at its foot. Another cave comes to meet it from the valley.
    l.tunnel([[slot, high - 12, 7], [slot + 7, 140, 5.5], [slot - 5, 196, 7.5], [slot + 6, 250, 5.5], [slot, 300, 11], [slot + 4, 344, 26]]); l.tunnel([[126, 350, 9], [152, 350, 17], [196, 344, 21], [236, 344, 13]], "Sand", 4); l.tunnel([[slot - 2, 338, 15], [22, 332, 10]], "Sand", 4);
    // An arch, where a softer bed has gone from the wall of rock between the valley and a gully.
    const ay = other + l.from(44, 50); const ax = (fin + gully[1]) / 2, rough = l.line([[19, 1.6], [7, .8]]); l.shape(null, (x, y) => ((x - ax) / 23) ** 2 + ((y - ay + rough(x)) / 18) ** 2 < 1 && y < ay + 11); l.arches.push({ x: ax, y: ay, w: 28, h: 23 });
    // Further in there's a room that a chimney lets light down to from the gully.
    const lit = (gully[1] + gully[2]) / 2 + 3; l.gaps.push({ x: lit, w: 5 }); l.tunnel([[back + 18, 322, 10], [522, 320, 15], [lit, 318, 26], [614, 326, 12]], "Sand", 5); l.tunnel([[lit, gully[0] - 8, 4.5], [lit - 5, 240, 4.5], [lit, 306, 6]]);
    // Shelves, an alcove with a floor of sand, and cracks behind them.
    l.ledge(224, l.from(284, 290), 22, 1, 6); l.ledge(wall + 3, 270 + j() * .5, 18, -1, 6); l.ledge(170, 196, 15, 1, 6); l.tunnel([[122, 146, 11], [100, 146, 12]], "Sand", 3); l.tunnel([[216, 262, 11], [184, 262, 13], [150, 268, 8]], "Sand", 3); l.tunnel([[626, 206, 8], [606, 210, 12]], "Sand", 4);

    // Gravel from an older river, high in the wall.
    l.shape("Pebbles", (x, y) => Math.abs(y - 214 - bed(x + 200)) < 4 * smooth((50 - Math.abs(x - 112)) / 24), ["Sandstone"]);
    for (const [x, y, long, lean] of [[22, high + 18, 110, .1], [92, high + 18, 60, .25], [146, 176, 70, -.15], [200, 250, 60, .1], [wall + 24, 262, 0, 0], [fin - 20, 194, 80, .1], [602, other + 14, 70, .1], [622, 236, 60, -.1], [28, 230, 60, .15], [110, 270, 50, -.2]]) if (long) l.crack(x, y, long, lean, 2.3);
    l.trees.push({ x: l.from(86, 98), kind: "Juniper" }, { x: l.from(20, 34), kind: "Japanese black pine" }, { x: fin - 18, kind: "Juniper" }, { x: 598, kind: "Juniper" }, { x: 622, kind: "Japanese black pine" }, { x: a - l.from(18, 26), kind: "Chinese elm" }, { x: b + 16, kind: "Alder" }, { x: 146, kind: "Juniper" }, { x: gully[1] + 10, kind: "Chinese elm" });
    l.group(l.from(238, 250), [13, 8, 5], .9, "Sandstone"); l.group(200, [7, 4], .9, "Sandstone"); l.group(wall + 24, [8, 5], .9, "Sandstone"); l.flip = l.random() < .5;
}

/** Dark columns of basalt, and warm water running down over terraces to a shore of black sand. */
function springs(l: Land) {
    const low = l.line([[150, 2.4], [41, 1.1], [13, .5]]), j = () => Math.round(l.from(-4, 4)), high = l.from(96, 108), first = Math.round(l.from(198, 206)), level = Math.round(l.from(366, 372)), edge = 124 + j();
    l.path([[0, high - 4], [edge - 6, high + 4], [edge, high + 24], [edge + 4, first - 8], [400, 330], [420, level - 12], [446, level - 5], [450, level], [639, level + 2]], 1, low);
    const at = [edge + 10, edge + 62 + j(), edge + 124 + j(), edge + 196 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, 392], pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + k * l.from(33, 37)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 9 + k, 8); if (k < 3) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    for (let x = pools[3].b + 9; x < 424; x++) l.top[x] = pools[3].y + 8 + (level - 16 - pools[3].y) * smooth((x - pools[3].b - 9) / 18);
    // The shore: a shallow lake, an island, and rising ground.
    for (let x = 424; x < WIDTH; x++) { const far = smooth((x - 566) / 36), isle = smooth(1.4 - Math.abs(x - 512) / 22); l.top[x] = level - 12 + 12 * smooth((x - 424) / 30) + 13 * smooth((x - 440) / 24) * (1 - isle) * (1 - far) - 9 * isle - 96 * far + low(x); if (l.top[x] > level + 1 && x > 436) l.water[x] = level; }
    const sand = (x: number) => x > 416 ? smooth((592 - x) / 14) : 0, bed = l.line([[90, 3], [35, 1.5]]);
    l.layer("Black earth", x => x < edge - 2 ? 7 * smooth((edge - x) / 14) : x > 590 ? 6 * smooth((x - 596) / 12) : 0); l.layer("Dirt", x => x < edge - 2 ? 14 * smooth((edge - x) / 20) + low(x) : 14 * smooth((x - 598) / 14)); l.layer("Black sand", x => sand(x) * (18 + bed(x))); l.layer("Pebbles", x => sand(x) * (5 + bed(x + 70) * .6)); l.rock = "Basalt";
    l.shape("Tufa", (x, y) => pools.some(p => x > p.a - 3 && x <= p.b && y < l.height(x) + 3 + bed(x) * .4), ["Basalt"]); l.dams(pools, k => pools[k + 1]?.y ?? pools[3].y + 14, "Basalt");
    // A tube that lava once ran through, open at the shore, with its own warm stream.
    l.tunnel([[18, level - 48, 9], [60, level - 42, 19], [140, level - 34, 15], [232, level - 28, 19], [330, level - 22, 14], [432, level - 12, 14]], "Black sand", 3); l.springs.push({ x: 16, y: level - 47, side: 1, rate: 15, warm: 40 });
    // A vent: warm water stands in a room under the cliff's top, and its steam goes up a shaft.
    const vent = Math.round(l.from(58, 64)); l.gaps.push({ x: vent, w: 4 }); l.tunnel([[vent, high - 6, 3.6], [vent + 3, high + 18, 3], [vent, high + 36, 8]]); l.hollow(vent - 32, vent + 26, () => high + 31, () => high + 49); l.lakes.push({ a: vent - 32, b: vent + 26, y: Math.round(high) + 43, deep: 12 }); l.springs.push({ x: vent - 27, y: Math.round(high) + 41, side: 1, rate: 6, warm: 45 }); l.drains.push({ x: vent + 14, sill: Math.round(high) + 43 });
    l.tunnel([[574, level - 32, 12], [602, level - 30, 16], [620, level - 32, 9]], "Black sand", 3); l.tunnel([[24, 268, 8], [60, 268, 15], [108, 276, 10]], "Black sand", 3);
    l.ledge(586, level - 58, 17, -1, 6);

    // The chamber it comes from, under the cliff.
    const drip = l.line([[15, 3], [6.7, 4]]), roof = (x: number) => first - 34 + 24 * Math.max(0, (60 - x) / 34) ** 2 + Math.max(0, drip(x) - 2) - 4 * smooth((x - edge + 20) / 20); l.hollow(28, edge + 13, roof, x => first + 9 - 13 * smooth((x - edge + 6) / 7), 1); l.lakes.push({ a: 28, b: edge + 10, y: first - 1, deep: 24 });
    l.springs.push({ x: 44, y: first - 3, side: 1, rate: 46, warm: 44 }); l.warm = { a: 0, b: 398, heat: 40 }; l.drains.push({ x: 480, sill: level });
    for (const [x, y, long, lean] of [[14, high + 22, 60, .1], [96, high + 20, 24, -.1], [140, first + 30, 70, -.1], [204, first + 58, 60, .15], [268, first + 92, 40, -.1], [340, first + 124, 30, .1], [622, level - 78, 40, 0], [98, 296, 30, .3]]) l.crack(x, y, long, lean, 2.2);
    l.trees.push({ x: l.from(30, 44), kind: "Japanese black pine" }, { x: l.from(84, 98), kind: "Japanese maple" }, { x: 512, kind: "Japanese black pine" }, { x: 628, kind: "Cherry blossom" }, { x: 608, kind: "Juniper" });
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
    const clear = (x: number, deep: number) => !l.water[x] && l.trees.some(t => t.y === undefined && ((t.x - x) / 17) ** 2 + (deep / (10 + 1.5 * Math.sin(x * .8))) ** 2 < 1);
    for (let x = 0; x < WIDTH; x++) {
        let y = 0; const top = Math.max(1, Math.round(l.top[x])); for (; y < top; y++) map[y * WIDTH + x] = 0;
        const edge = l.gaps.reduce((t, g) => Math.min(t, smooth((Math.abs(x - g.x) - g.w - 3) / 12)), 1);
        l.layers.forEach((k, i) => { for (let n = Math.round(k.deep[x] * edge); n > 0 && y < HEIGHT - 2; n--) map[y++ * WIDTH + x] = sands.includes(names[i]) && clear(x, y - top) ? soil : names[i]; });
        for (; y < HEIGHT; y++) map[y * WIDTH + x] = rock;
    }
    for (const s of l.shapes) { const to = id(s.material), only = s.only?.map(id), [x0, y0, x1, y1] = s.box ?? [0, 0, WIDTH, HEIGHT]; for (let y = Math.max(0, Math.floor(y0)); y < Math.min(HEIGHT, y1); y++) for (let x = Math.max(0, Math.floor(x0)); x < Math.min(WIDTH, x1); x++) { const c = y * WIDTH + x; if ((only ? only.includes(map[c]) : map[c] !== 0) && s.in(x, y)) map[c] = to; } }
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
    for (const o of [...l.drains, ...l.arches]) o.x = WIDTH - 1 - o.x;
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
