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
type Point = [x: number, y: number];
/** A point of a brush stroke, and how thick it is there. */
type Touch = [x: number, y: number, r: number];
/** A cave: how high its roof is and how low its floor, from a to b. */
export interface Cave { a: number; b: number; roof: Float32Array; floor: Float32Array; }

/** The land, from side to side: how high the ground is, and what it's made of. */
export class Land {
    readonly top = new Float32Array(WIDTH).fill(280);
    /** The tops of what's drawn over the ground. */
    private readonly crown = new Float32Array(WIDTH).fill(HEIGHT);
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
    /** Whole layers under the surface, from the top down, instead of the soil, sand and gravel above. */
    readonly layers: { material: string; deep: Float32Array; }[] = [];
    /** What lies on level rock, wherever there's air over it, and how deep at most. It thins out towards edges and slopes. */
    skin?: (x: number, y: number) => [material: string, deep: number][];
    /** Where you see through to the sky, but for caves. */
    readonly sky = new Uint8Array(WIDTH * HEIGHT);
    /** The insides of caves. */
    readonly dark = new Uint8Array(WIDTH * HEIGHT);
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
    /** Water in caves: it fills what's open from its level down. */
    readonly lakes: { a: number; b: number; y: number; deep: number; }[] = [];
    /** Which stretch of the water starts out warm, and how warm it is. */
    warm?: { a: number; b: number; heat: number; };
    constructor(readonly random: Random) { }

    /** A number from a to b. */
    from(a: number, b: number) { return a + (b - a) * this.random(); }
    each(f: (x: number) => void) { for (let x = 0; x < WIDTH; x++) f(x); }
    height(x: number) { const c = Math.max(0, Math.min(WIDTH - 1, Math.round(x))); return Math.min(this.top[c], this.crown[c]); }
    /** What's there once it's painted. */
    lie(x: number, y: number) { this.top[x] = y; this.crown[x] = HEIGHT; }
    /** The highest ground near x. */
    crest(x: number, far: number) { let y = HEIGHT; for (let e = -far; e <= far; e++) y = Math.min(y, this.height(x + e)); return y; }

    /** The ground's height through some points, in one flowing curve that never overshoots them. */
    path(points: Point[], rough: (x: number) => number, soft = 5) {
        const n = points.length, d = points.slice(1).map((p, i) => (p[1] - points[i][1]) / (p[0] - points[i][0])), m = points.map((_, i) => !i ? d[0] : i === n - 1 ? d[n - 2] : d[i - 1] * d[i] <= 0 ? 0 : 2 * d[i - 1] * d[i] / (d[i - 1] + d[i])), raw = new Float32Array(WIDTH); let k = 0;
        this.each(x => { while (k < n - 2 && x > points[k + 1][0]) k++; const [a, b] = points[k], [c, e] = points[k + 1], w = c - a, t = Math.max(0, Math.min(1, (x - a) / w)), u = 1 - t; raw[x] = b * (1 + 2 * t) * u * u + e * (3 - 2 * t) * t * t + m[k] * w * t * u * u - m[k + 1] * w * t * t * u; });
        const out = blur(raw, soft); this.each(x => { this.top[x] = out[x] + rough(x); });
    }
    layer(material: string, deep: (x: number) => number, soft = 7) { const to = new Float32Array(WIDTH); this.each(x => { to[x] = Math.max(0, deep(x)); }); this.layers.push({ material, deep: soft ? blur(to, soft) : to }); }
    /** A hollow from a to b that holds water up to y, with a rim at the end of it that stands a little higher. */
    pool(a: number, b: number, y: number, deep: number, rim = 8) {
        for (let x = a; x <= b; x++) { this.top[x] = y + 1 + deep * Math.sin(Math.PI * (x - a + .5) / (b - a + 1)) ** .7; this.water[x] = y; }
        for (let e = 1; e <= rim; e++) if (b + e < WIDTH) this.top[b + e] = y - 1;
        for (let e = 1; e <= 3; e++) if (a - e >= 0) this.top[a - e] = Math.min(this.top[a - e], y - 2);
    }
    shape(material: string | null, in_: Shape, only?: (string | null)[], box?: Box) { this.shapes.push({ material, in: in_, only, box }); }
    /** Everything inside a flowing line through some points, as a shape. */
    private inside(points: Point[]) {
        const n = points.length, line: Point[] = [], mask = new Uint8Array(WIDTH * HEIGHT);
        for (let i = 0; i < n; i++) for (let k = 0; k < 16; k++) line.push(along([-1, 0, 1, 2].map(e => points[(i + e + n) % n]), k / 16) as Point);
        for (let y = 0; y < HEIGHT; y++) {
            const over: number[] = []; line.forEach(([a, b], i) => { const [c, d] = line[(i + 1) % line.length]; if ((b <= y) !== (d <= y)) over.push(a + (c - a) * (y - b) / (d - b)); }); over.sort((a, b) => a - b);
            for (let k = 0; k + 1 < over.length; k += 2) for (let x = Math.max(0, Math.ceil(over[k])); x <= Math.min(WIDTH - 1, over[k + 1]); x++) mask[y * WIDTH + x] = 1;
        }
        return this.found(mask);
    }
    /** Everything under a brush stroke through some points. */
    private under(points: Touch[]) {
        const mask = new Uint8Array(WIDTH * HEIGHT), n = points.length;
        for (let i = 0; i < n - 1; i++) for (let k = 0; k <= 60; k++) { const [a, b, r] = along([-1, 0, 1, 2].map(e => points[Math.max(0, Math.min(n - 1, i + e))]), k / 60); for (let y = Math.max(0, Math.ceil(b - r)); y <= Math.min(HEIGHT - 1, b + r); y++) { const w = Math.sqrt(r * r - (y - b) ** 2); for (let x = Math.max(0, Math.ceil(a - w)); x <= Math.min(WIDTH - 1, a + w); x++) mask[y * WIDTH + x] = 1; } }
        return this.found(mask);
    }
    private found(mask: Uint8Array): { in: Shape; box: Box; cave: Cave; mask: Uint8Array; } {
        const cave: Cave = { a: WIDTH, b: 0, roof: new Float32Array(WIDTH).fill(HEIGHT), floor: new Float32Array(WIDTH) };
        for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) if (mask[y * WIDTH + x]) { cave.a = Math.min(cave.a, x); cave.b = Math.max(cave.b, x); cave.roof[x] = Math.min(cave.roof[x], y); cave.floor[x] = Math.max(cave.floor[x], y); }
        return { in: (x, y) => mask[y * WIDTH + x] > 0, box: [cave.a, 0, cave.b + 1, HEIGHT], cave, mask };
    }
    private hollow(s: { in: Shape; box: Box; cave: Cave; mask: Uint8Array; }, from: number) { this.shape(null, s.in, undefined, s.box); s.mask.forEach((v, c) => { if (v && c % WIDTH < from) this.dark[c] = 1; }); return s.cave; }
    /** Hollows out what's inside a flowing line. */
    carve(points: Point[]) { return this.hollow(this.inside(points), WIDTH); }
    /** Hollows out what's under a brush stroke. It's dark inside, but for what lies to the right of `mouth`: there you see out to the sky. */
    sweep(points: Touch[], mouth = WIDTH) { return this.hollow(this.under(points), mouth); }
    /** Adds rock inside a flowing line. */
    build(points: Point[], only: (string | null)[] = [null]) { const s = this.inside(points); this.shape(this.rock, s.in, only, s.box); return s.cave; }
    /** Rock drawn with a brush, thick and thin. */
    draw(points: Touch[]) { const s = this.under(points); this.shape(this.rock, s.in, [null, "Black sand", "Pebbles", "Dirt", "Black earth", "Sand", "Gravel"], s.box); this.each(x => { this.crown[x] = Math.min(this.crown[x], s.cave.roof[x]); }); return s.cave; }
    /** Dams of tufa at the ends of pools: it builds outwards where water runs over, into round lips and skirts. */
    dams(pools: { a: number; b: number; y: number; }[], foot: (k: number) => number, over: string) {
        const lobe = this.line([[41, .9], [19, .5]]); pools.forEach((p, k) => { const down = foot(k), wide = this.from(10, 12);
            this.shape("Tufa", (x, y) => x > p.b - 3 - lobe(y + k * 50) && x <= p.b + 10 && y > p.y - 6 && y < down + 5 + lobe(x * 2), [over]);
            this.shape("Tufa", (x, y) => { const u = (y - p.y) / (down - p.y + 6); return x > p.b && y >= p.y - 1 && u < 1.05 && x <= p.b + 4 + wide * Math.sqrt(Math.max(0, 1 - (1 - Math.min(1, u * 1.6)) ** 2)) * (.62 + .38 * u) + lobe(y + k * 90); }, [null]); });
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

/** A curve through the middle two of four points. */
const along = ([p, a, b, q]: number[][], t: number) => a.map((_, o) => .5 * (2 * a[o] + (b[o] - p[o]) * t + (2 * p[o] - 5 * a[o] + 4 * b[o] - q[o]) * t * t + (3 * a[o] - p[o] - 3 * b[o] + q[o]) * t * t * t));
/** Each number, evened out with those near it. */
function blur(a: Float32Array, far: number) { let from = a; for (let k = 0; k < 2; k++) { const to = new Float32Array(WIDTH); for (let x = 0; x < WIDTH; x++) { let t = 0; for (let e = -far; e <= far; e++) t += from[Math.max(0, Math.min(WIDTH - 1, x + e))]; to[x] = t / (2 * far + 1); } from = to; } return from; }
const smooth = (t: number) => { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); };

/* How they're composed. One thing leads: an old tree with stones at its foot, about a third of the way across and never in the middle.
 * Behind it the land rises, with the tallest part to the side. Across open ground or water something smaller answers it. No two things are
 * the same size or evenly spaced, and stones come in uneven numbers. The rock is drawn as if with a brush: sweeping, thick
 * and then thin, tall beside low. Hollows are few and large. Whatever hangs in the air is joined to the land at one end. */

/** A sandy bank over clay, with a spring where the two meet, running down to a pond in a wet meadow. */
function meadow(l: Land) {
    const low = l.line([[230, 3], [110, 1.6]]), level = Math.round(l.from(320, 328)), a = Math.round(l.from(284, 296)), b = Math.round(l.from(480, 494)), high = l.from(92, 102), seam = (x: number) => 200 + x * .16 + low(x * .6 + 300) * .8;
    // One long sweep down from the hill, under the water and up again on the other side.
    l.path([[0, high + 34], [36, high + 10], [74, high], [108, high + 12], [150, 160], [198, 226], [240, 276], [a - 4, level - 7], [a + 4, level - 3], [b + 3, level - 4], [b + 40, level - 20], [578, 268], [612, 224], [639, 208]], low, 6);
    for (let x = a - 14; x < a; x++) l.top[x] = Math.min(l.top[x], level - 3);
    l.pool(a, b, level, l.from(48, 58), 3); for (let x = b + 1; x < b + 26; x++) l.top[x] = Math.min(l.top[x], level - 3 - (x - b) * .18);
    const mouth = Math.round((() => { let x = 150; while (x < 260 && l.top[x] < seam(x) + 1) x++; return x; })()), wet = (x: number) => smooth((x - mouth + 4) / 8) * smooth((a + 6 - x) / 10), inside = (x: number) => x > a && x < b ? 1 : 0; l.rock = "Slate";
    l.layer("Pebbles", x => 2.4 * wet(x) + (inside(x) ? 2 * smooth((40 - (x - a)) / 30) : 0), 3);
    l.layer("Black earth", x => (6 + 3 * smooth((x - 480) / 60) + low(x * 2) * .3) * (1 - wet(x)) * (1 - inside(x) * .7));
    l.layer("Dirt", x => (12 + 2 * Math.sin(x / 26)) * smooth((mouth - 20 - x) / 24)); // enough for the birches on the bank
    l.layer("Sand", x => Math.max(0, seam(x) - l.top[x] - 6) * (x < mouth + 4 ? 1 : 0), 2);
    l.layer("Dirt", x => x > b - 20 ? 18 * smooth((x - b + 20) / 50) + low(x + 50) : 0);
    // An older valley lies under this one: clay, the bed of its stream, and its soil, in long bands that swell and thin.
    const old = l.line([[330, 8], [170, 3]]), even = blur(l.top, 16); l.layer("Clay", x => Math.max(8, 26 + low(x + 80) + even[x] - l.top[x]), 2); l.layer("Pebbles", x => Math.max(0, 5 + old(x) * .8)); l.layer("Dirt", x => 9 + old(x + 90) * .6); l.layer("Clay", x => 10 - old(x) * .7); l.layer("Gravel", x => 6 + low(x) * .5);
    const vein = l.line([[190, 9], [90, 2]]), at = l.from(140, 152); l.shape("Pebbles", (x, y) => Math.abs(y - at - vein(x)) < 2.8 * smooth((150 - x) / 60), ["Sand"]); l.shape("Clay", (x, y) => Math.abs(y - at - 24 - vein(x + 60) * .7) < 2 * smooth((x - 10) / 50) * smooth((168 - x) / 40), ["Sand"]);
    // The spring comes out under a brow of rock.
    const y = Math.round(l.top[mouth]); l.build([[mouth - 46, y + 8], [mouth - 24, y - 9], [mouth - 5, y - 13], [mouth + 3, y - 8], [mouth + 5, y + 8], [mouth - 2, y + 34], [mouth - 24, y + 32]], [null, "Sand", "Clay", "Black earth", "Pebbles", "Dirt"]); l.carve([[mouth - 13, y - 4], [mouth - 4, y - 7], [mouth + 9, y - 6], [mouth + 9, y], [mouth - 2, y + 1], [mouth - 12, y]]);
    // A ring of slate stands on the far bank, half in the ground.
    const X = b + l.from(34, 42), Y = level - 62; l.draw([[X - 16, level + 30, 15], [X - 34, level - 14, 10], [X - 36, Y - 4, 7], [X - 14, Y - 34, 6], [X + 20, Y - 32, 6], [X + 40, Y, 8], [X + 38, level - 30, 12], [X + 26, level + 20, 16]]);
    l.springs.push({ x: mouth - 9, y: y - 1, side: 1, rate: 26 }); l.drains.push({ x: b - 8, sill: level });
    l.trees.push({ x: l.from(38, 52), kind: "Silver birch" }, { x: l.from(84, 98), kind: "Silver birch" }, { x: a - l.from(26, 34), kind: "Alder" }, { x: X + l.from(62, 70), kind: l.random() < .5 ? "Cherry blossom" : "Japanese maple" }, { x: 628, kind: "Hornbeam" });
    l.group(a + 12, [9, 6], .8); l.stones.push({ x: b - l.from(50, 70), y: level + l.from(4, 8), angle: l.from(-.2, .2), w: 11, h: 8 });
    l.logs.push({ x: 250, y: 0, angle: 0, length: l.from(36, 44) }); l.flip = l.random() < .5;
}

/** A deep, narrow valley of slate, with woods on its shelves and a thin fall into the stream at the bottom. */
function forest(l: Land) {
    const low = l.line([[150, 2.5], [70, 1.2]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(364, 370)), crest = l.from(112, 122), tip = 296 + j(), a = 270, b = 384; l.rock = "Slate";
    l.path([[0, 262], [50, 272], [110, 306], [170, level - 22], [a - 8, level - 5], [b + 8, level - 5], [470, level - 14], [560, level - 26], [639, level - 40]], low);
    l.pool(a, b, level, l.from(15, 20), 3);
    // The hill rears up and curls over the valley like a wave about to break. Water runs down its back and off the end.
    l.draw([[-50, 330, 80], [-22, 226, 84], [34, crest + 58, 56], [104, crest + 24, 27], [172, crest + 10, 17], [232, crest + 22, 12], [276, crest + 52, 9], [tip, crest + 90, 7], [tip - 8, crest + 112, 6]]);
    l.springs.push({ x: 206, y: Math.round(l.height(206)) - 2, side: 1, rate: 40 }); l.drains.push({ x: b - 4, sill: level });
    // Two stacks of rock with narrow waists and broad tops, and a bridge between them.
    const p = 446 + j(5), q = 548 + j(5), t = l.from(222, 236), u = l.from(134, 146);
    l.draw([[p + 14, 420, 40], [p + 4, 344, 20], [p - 4, 296, 11], [p + 2, t + 28, 14], [p, t + 12, 19]]); l.draw([[p - 34, t + 4, 6], [p - 12, t + 6, 13], [p + 14, t + 5, 13], [p + 36, t + 1, 7]]);
    l.draw([[q + 6, 420, 56], [q + 8, 330, 27], [q - 4, 250, 14], [q + 4, u + 46, 15], [q, u + 16, 22]]); l.draw([[q - 44, u + 2, 6], [q - 16, u + 7, 14], [q + 16, u + 6, 14], [q + 46, u - 2, 7]]);
    l.draw([[p + 30, t + 4, 6], [p + 52, t - 14, 5], [p + 76, t - 12, 5], [q + 2, t + 14, 9]]);
    l.draw([[680, 420, 80], [660, 300, 48], [650, 240, 34], [634, 214, 20], [606, 206, 8]]);
    l.skin = (x, y) => { const k = y < 300 && x < tip + 20 ? smooth((198 - x) / 26) : 1; return l.water[x] && y > level ? [["Pebbles", 3]] : [["Black earth", 8 * k], ["Dirt", 17 * k]]; };
    l.trees.push({ x: 22, kind: "Beech" }, { x: 62, kind: "Hornbeam" }, { x: l.from(116, 130), kind: "Larch" }, { x: 172, kind: "Beech" }, { x: p - 4, kind: "Japanese maple" }, { x: q - 14, kind: "Larch" }, { x: q + 20, kind: "Hornbeam" }, { x: 630, kind: "Beech" }, { x: 500, y: 300, kind: "Japanese maple" });
    l.stones.push({ x: a + l.from(34, 48), y: level + 4, angle: j(.3), w: 11, h: 8, of: "Slate" }); l.stones.push({ x: b + 18, y: level - 9, angle: j(.2), w: 9, h: 7, of: "Slate" });
    l.logs.push({ x: 90, y: 0, angle: 0, length: 34 }); l.flip = l.random() < .5;
}

/** Limestone: a high cave with a spring in it, pools stepping down behind dams of tufa, and across the valley a round pit with a lake at the bottom. */
function gorge(l: Land) {
    const low = l.line([[170, 2.4], [80, 1]]), j = (n = 4) => Math.round(l.from(-n, n)), first = Math.round(l.from(206, 214)), last = Math.round(l.from(362, 368)), wall = 490 + j(), top = l.from(112, 122); l.rock = "Limestone";
    l.path([[0, first - 10], [156, first - 9], [162, first - 10], [wall - 14, last - 8], [wall + 4, last - 14], [560, last - 24], [639, last - 34]], low, 3);
    // Each pool is longer and lower than the last.
    const at = [166, 210 + j(), 258 + j(), 312 + j(), 384 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, at[4] - 10, wall - 16], step = (last - first) / 4, pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + step * k + (k && k < 4 ? j() : 0)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 11 + k * 1.6, k < 4 ? 8 : 2); if (k < 4) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    // One great arch leaps from the cliff over all the pools, thinner and thinner, and comes down on the other side.
    l.draw([[-40, first + 10, 90], [-10, 190, 70], [40, top + 44, 40], [100, top + 20, 22], [180, top - 8, 13], [272, top - 20, 9], [364, top - 8, 8], [444, top + 34, 10], [504, top + 104, 14], [540, top + 180, 22], [556, 340, 36], [560, 420, 50]]);
    l.draw([[690, 420, 80], [668, 300, 44], [650, 236, 30], [634, 204, 20], [606, 192, 9]]);
    // The spring's cave, and a deep one that curls up under the terraces with a lake in it.
    l.sweep([[176, first - 36, 42], [122, first - 30, 35], [80, first - 20, 27], [48, first - 9, 16], [34, first - 3, 8]], 104);
    l.sweep([[pools[4].a + 2, last - 2, 13], [330, last + 2, 12], [268, last - 7, 23], [206, last - 28, 39], [142, last - 48, 47], [84, last - 60, 36], [48, last - 86, 20], [44, last - 106, 9]]);
    l.dams(pools.slice(0, 4), k => pools[k + 1].y, "Limestone");
    l.springs.push({ x: 44, y: first - 6, side: 1, rate: 46 }); l.drains.push({ x: wall - 20, sill: last }); l.lakes.push({ a: 24, b: 164, y: first - 1, deep: 24 }, { a: 28, b: pools[4].a + 8, y: last, deep: 34 });
    l.skin = (x, y) => l.water[x] && y > l.water[x] - 4 ? [["Pebbles", 2]] : x > 150 && x < wall && y > first - 30 ? [] : [["Black earth", 6], ["Dirt", 15]];
    l.trees.push({ x: l.from(18, 30), kind: "Japanese black pine" }, { x: l.from(76, 90), kind: "Chinese elm" }, { x: l.from(158, 172), kind: "Juniper" }, { x: l.from(270, 290), kind: "Chinese elm" }, { x: 626, kind: "Hornbeam" }, { x: 604, y: 300, kind: "Japanese maple" });
    l.group(54, [9, 6], .9, "Limestone"); l.stones.push({ x: l.from(420, 440), y: last + 3, angle: l.from(-.3, .3), w: 12, h: 8, of: "Limestone" }); l.flip = l.random() < .5;
}

/** Dry red walls in ledges, and at the bottom a green hollow where water comes out above a seam of clay. */
function canyon(l: Land) {
    const low = l.line([[160, 2.6], [80, 1.2]]), j = (n = 6) => l.from(-n, n), high = l.from(106, 116), level = Math.round(l.from(364, 370)), a = Math.round(270 + j()), b = Math.round(352 + j()); l.rock = "Sandstone";
    l.path([[0, high + 8], [52, high], [104, high + 10], [128, high + 26], [150, 210], [186, 276], [214, 322], [a - 8, level - 9], [b + 8, level - 8], [430, level - 20], [540, level - 34], [600, level - 52], [639, level - 74]], low, 4);
    l.pool(a, b, level, l.from(13, 17), 3); const wave = l.line([[260, 6], [130, 3]]); for (const [y, w] of [[214, 2.4], [306, 3]]) l.shape("Clay", (x, Y) => Math.abs(Y - y - wave(x + y)) < w + wave(x) * .2, ["Sandstone"]);
    // The rim leans out over a great scoop that floods and wind have worn, which curls away into the cliff. Water drips from its roof, along the clay.
    l.draw([[60, high + 60, 44], [118, high + 41, 22], [168, high + 44, 14], [206, high + 62, 9], [226, high + 80, 6]]);
    const alcove = l.sweep([[246, 230, 60], [164, 231, 65], [112, 266, 43], [70, 280, 28], [38, 260, 17], [32, 230, 10], [46, 208, 6]], 150);
    for (let k = 0; k < 4; k++) { const x = Math.round(128 + k * 17 + j(3)); l.springs.push({ x, y: Math.round(alcove.roof[x]) + 2, side: 0, rate: 12 }); } l.drains.push({ x: b - 6, sill: level });
    // A balanced rock on a thin neck.
    const p = 408 + j(5), t = l.from(238, 250); l.draw([[p + 8, 420, 44], [p + 2, 346, 19], [p - 4, 300, 9], [p, t + 28, 7]]); l.draw([[p - 26, t + 10, 8], [p - 8, t + 8, 17], [p + 14, t + 6, 16], [p + 32, t + 2, 8]]);
    // A tall, slender arch, a little crooked.
    const m = 536 + j(5), c = l.from(118, 128); l.draw([[m - 74, 420, 38], [m - 62, 330, 19], [m - 66, 250, 11], [m - 56, 180, 10], [m - 20, c + 14, 12], [m + 24, c + 10, 14], [m + 58, c + 52, 11], [m + 62, 240, 13], [m + 54, 310, 21], [m + 60, 420, 48]]); l.draw([[m - 34, c + 14, 8], [m, c + 6, 14], [m + 36, c + 14, 11]]);
    const bare = (x: number) => l.trees.some(t => Math.abs(t.x - x) < 16) ? 0 : 1; // sand has blown clear of the spots where trees caught
    l.skin = (x, y) => l.water[x] ? [["Sand", 5], ["Dirt", 5]] : y > 330 && x < b + 30 ? [["Black earth", 6], ["Dirt", 12]] : y > 280 ? [["Sand", 7 * bare(x)], ["Dirt", 18 - 7 * bare(x)]] : [["Sand", 2 * bare(x)], ["Dirt", 20 - 2 * bare(x)]];
    l.trees.push({ x: l.from(18, 34), kind: "Japanese black pine" }, { x: l.from(76, 90), kind: "Juniper" }, { x: l.from(146, 162), kind: "Chinese elm" }, { x: p, kind: "Juniper" }, { x: m, kind: "Japanese black pine" }, { x: 624, kind: "Juniper" }, { x: b + 18, kind: "Alder" }, { x: m - 6, y: 290, kind: "Chinese elm" });
    l.group(50, [9, 6], .9, "Sandstone"); l.stones.push({ x: a + 30, y: level + 2, angle: j(.4), w: 11, h: 8, of: "Sandstone" }); l.flip = l.random() < .5;
}

/** Dark columns of basalt, and warm water running down over terraces to a shore of black sand. */
function springs(l: Land) {
    const low = l.line([[190, 2.6], [80, 1.1]]), j = (n = 4) => Math.round(l.from(-n, n)), first = Math.round(l.from(216, 224)), level = Math.round(l.from(364, 370)), edge = 128 + j(), top = l.from(112, 122); l.rock = "Basalt";
    l.path([[0, first - 10], [edge - 4, first - 9], [edge + 4, first - 8], [400, 330], [420, level - 12], [446, level - 5], [450, level], [639, level + 2]], low, 3);
    const at = [edge + 10, edge + 62 + j(), edge + 124 + j(), edge + 196 + j()], ends = [at[1] - 10, at[2] - 10, at[3] - 10, 392], pools = at.map((a, k) => ({ a, b: ends[k], y: Math.round(first + k * l.from(28, 31)) }));
    for (const [k, p] of pools.entries()) { l.pool(p.a, p.b, p.y, 9 + k, 8); if (k < 3) for (let x = p.b + 9; x < pools[k + 1].a; x++) l.top[x] = pools[k + 1].y - 2; }
    for (let x = pools[3].b + 9; x < 424; x++) l.top[x] = pools[3].y + 8 + (level - 16 - pools[3].y) * smooth((x - pools[3].b - 9) / 18);
    // The shore: a shallow lake of black sand.
    for (let x = 424; x < WIDTH; x++) { const far = smooth((x - 548) / 80); l.top[x] = level - 12 + 12 * smooth((x - 424) / 30) + 13 * smooth((x - 440) / 24) * (1 - far) - 40 * far + low(x); if (l.top[x] > level + 1 && x > 436) l.water[x] = level; }
    const bed = l.line([[110, 3], [60, 1.5]]); l.layer("Black sand", x => (x > 416 ? 1 : 0) * smooth((580 - x) / 24) * (17 + bed(x))); l.layer("Pebbles", x => (x > 416 ? 1 : 0) * smooth((580 - x) / 24) * (5 + bed(x + 70) * .6));
    l.shape("Tufa", (x, y) => pools.some(p => x > p.a - 3 && x <= p.b && y < l.top[x] + 3 + bed(x) * .4), ["Basalt"]);
    // A horn of basalt bends over the first pool. On the shore a crooked stack stands in the water, and another horn leans out from the far side to meet it.
    l.draw([[-50, 330, 80], [-20, 214, 76], [26, top + 48, 46], [84, top + 16, 25], [144, top + 8, 14], [194, top + 28, 9], [220, top + 60, 6]]);
    const q = 494 + j(), t = l.from(236, 250); l.draw([[q + 6, 420, 32], [q - 2, 350, 14], [q + 8, 304, 9], [q, t + 26, 11], [q - 2, t + 12, 16]]); l.draw([[q - 28, t + 6, 6], [q - 8, t + 6, 12], [q + 14, t + 3, 12], [q + 32, t - 2, 6]]);
    l.draw([[700, 420, 90], [672, 300, 62], [636, 214, 40], [596, 168, 22], [558, 156, 12], [530, 168, 7], [518, 186, 5]]);
    // The chamber the water comes from, and a tube that lava once ran through: it curls up inside the hill, and a warm stream runs out of it to the shore.
    l.sweep([[edge + 24, first - 34, 40], [edge - 16, first - 28, 33], [74, first - 18, 25], [46, first - 9, 16], [32, first - 3, 8]], 92); l.lakes.push({ a: 24, b: edge + 10, y: first - 1, deep: 24 });
    const tube = l.sweep([[446, level - 22, 13], [350, level - 23, 10], [256, level - 35, 16], [174, level - 55, 28], [108, level - 66, 34], [60, level - 82, 23], [44, level - 104, 13], [56, level - 122, 7]]);
    l.dams(pools, k => pools[k + 1]?.y ?? pools[3].y + 14, "Basalt");
    l.springs.push({ x: 42, y: first - 5, side: 1, rate: 46, warm: 44 }, { x: 74, y: Math.round(tube.floor[74]) - 6, side: 1, rate: 15, warm: 40 }); l.warm = { a: 0, b: 398, heat: 40 }; l.drains.push({ x: 462, sill: level });
    l.skin = (x, y) => y > first - 30 && x < 440 ? y > pools[3].y + 10 ? [["Black sand", 4]] : [] : [["Black earth", 7], ["Dirt", 17]];
    l.trees.push({ x: l.from(16, 28), kind: "Japanese black pine" }, { x: l.from(74, 88), kind: "Japanese maple" }, { x: l.from(138, 150), kind: "Juniper" }, { x: q, kind: "Japanese black pine" }, { x: 590, kind: "Cherry blossom" }, { x: 626, kind: "Hornbeam" });
    l.group(438, [9, 6, 4], .9, "Basalt"); l.stones.push({ x: 540, y: level + 1, angle: .1, w: 10, h: 8, of: "Basalt" }); l.flip = l.random() < .5;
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
        l.layers.forEach((k, i) => { for (let n = Math.round(k.deep[x]); n > 0 && y < HEIGHT - 2; n--) map[y++ * WIDTH + x] = sands.includes(names[i]) && clear(x, y - top) ? soil : names[i]; });
        for (; y < HEIGHT; y++) map[y * WIDTH + x] = rock;
    }
    for (const s of l.shapes) { const to = id(s.material), only = s.only?.map(id), [x0, y0, x1, y1] = s.box ?? [0, 0, WIDTH, HEIGHT]; for (let y = Math.max(0, Math.floor(y0)); y < Math.min(HEIGHT, y1); y++) for (let x = Math.max(0, Math.floor(x0)); x < Math.min(WIDTH, x1); x++) { const c = y * WIDTH + x; if ((only ? only.includes(map[c]) : map[c] !== 0) && s.in(x, y)) map[c] = to; } }
    // Where a hollow meets a face the edge is worn round. Pools keep their rims.
    const solid = new Float32Array(WIDTH * HEIGHT), tmp = new Float32Array(WIDTH * HEIGHT), R = 2; for (let c = 0; c < solid.length; c++) solid[c] = map[c] ? 1 : 0;
    for (let k = 0; k < 2; k++) { for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { let t = 0; for (let e = -R; e <= R; e++) t += solid[y * WIDTH + Math.max(0, Math.min(WIDTH - 1, x + e))]; tmp[y * WIDTH + x] = t / (2 * R + 1); } for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { let t = 0; for (let e = -R; e <= R; e++) t += tmp[Math.max(0, Math.min(HEIGHT - 1, y + e)) * WIDTH + x]; solid[y * WIDTH + x] = t / (2 * R + 1); } }
    const rims = new Uint8Array(WIDTH * HEIGHT); for (let x = 0; x < WIDTH; x++) if (l.water[x]) for (let X = Math.max(0, x - 16); X <= Math.min(WIDTH - 1, x + 16); X++) for (let y = Math.max(0, l.water[x] - 8 | 0); y < Math.min(HEIGHT, l.water[x] + 26); y++) rims[y * WIDTH + X] = 1;
    for (let y = HEIGHT - 1; y >= 0; y--) for (let x = 0; x < WIDTH; x++) { const c = y * WIDTH + x; if (rims[c]) continue; if (map[c] && solid[c] < .5) map[c] = 0; else if (!map[c] && solid[c] > .5) map[c] = map[c + WIDTH] || rock; }
    for (let c = 0; c < map.length; c++) l.sky[c] = !map[c] && !l.dark[c] ? 1 : 0;
    // Slivers that were worn off the walls of caves aren't windows.
    const seen = new Uint8Array(map.length); for (let c = 0; c < map.length; c++) if (l.sky[c] && !seen[c]) { const all = [c]; seen[c] = 1; for (let k = 0; k < all.length; k++) for (const n of [all[k] - WIDTH, all[k] + WIDTH, all[k] % WIDTH ? all[k] - 1 : -1, all[k] % WIDTH < WIDTH - 1 ? all[k] + 1 : -1]) if (l.sky[n] && !seen[n]) { seen[n] = 1; all.push(n); } if (all.length < 300) for (const n of all) l.sky[n] = 0; }
    for (const k of l.lakes) for (let x = Math.round(k.a); x <= k.b; x++) for (let y = k.y; y < k.y + k.deep; y++) if (!map[y * WIDTH + x]) map[y * WIDTH + x] = water;
    for (let x = 0; x < WIDTH; x++) if (l.water[x]) for (let y = l.water[x] | 0; y < HEIGHT && !map[y * WIDTH + x]; y++) map[y * WIDTH + x] = water;
    if (l.skin) {
        // Every level stretch of rock with air over it gathers earth, in the shape of a lens.
        const tops = new Int16Array(WIDTH * HEIGHT), free = (x: number, y: number) => x >= 0 && x < WIDTH && y > 0 && y < HEIGHT - 8 && map[y * WIDTH + x] === rock && !map[(y - 1) * WIDTH + x], next = (x: number, y: number, by: number) => { for (const e of [0, -1, 1, -2, 2]) if (free(x + by, y + e)) return y + e; return -1; };
        for (let y = 1; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { if (!free(x, y)) continue; let far = 26; for (const by of [-1, 1]) { let Y = y, e = 0; while (e < far) { if (x + by * (e + 1) < 0 || x + by * (e + 1) >= WIDTH) { e = 99; break; } const to = next(x + by * e, Y, by); if (to < 0 || Math.abs(to - y) > (e + 7) * .6) break; Y = to; e++; } far = Math.min(far, e); } tops[y * WIDTH + x] = far; }
        for (let y = HEIGHT - 1; y > 0; y--) for (let x = 0; x < WIDTH; x++) {
            if (tops[y * WIDTH + x] < 3) continue; let sum = tops[y * WIDTH + x], n = 1; for (const by of [-1, 1]) for (let e = 0, Y = y; e < 5; e++) { if (x + by * (e + 1) < 0 || x + by * (e + 1) >= WIDTH) { sum += tops[y * WIDTH + x]; n++; continue; } let to = -1; for (const d of [0, -1, 1, -2, 2]) if (tops[(Y + d) * WIDTH + x + by * (e + 1)]) { to = Y + d; break; } n++; if (to < 0) { n += 4 - e; break; } sum += tops[to * WIDTH + x + by * (e + 1)]; Y = to; }
            const far = sum / n; let under = 0; while (under < 60 && y + under < HEIGHT - 1 && map[(y + under) * WIDTH + x]) under++; let left = under - 5, Y = y; const u = Math.min(1, far / 26), k = Math.sin(u * 1.571);
            for (const [m, deep] of l.skin(x, y)) for (let n = Math.round(deep * k); n > 0 && left > 0 && Y < HEIGHT - 2; n--, left--) map[Y++ * WIDTH + x] = id(m);
        }
    }
    for (let x = 0; x < WIDTH; x++) { let y = 0; while (y < HEIGHT - 1 && (!map[y * WIDTH + x] || map[y * WIDTH + x] === water)) y++; l.lie(x, y); }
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
    for (let y = 0; y < HEIGHT; y++) for (const m of [map, l.sky]) m.subarray(y * WIDTH, (y + 1) * WIDTH).reverse();
    for (const a of [l.top, l.soil, l.sand, l.gravel, l.water]) a.reverse();
    for (const o of [...l.stones, ...l.logs]) { o.x = WIDTH - o.x; o.angle = -o.angle; }
    for (const o of l.trees) o.x = WIDTH - 1 - o.x;
    for (const o of l.springs) { o.x = WIDTH - 1 - o.x; o.side = -o.side; }
    if (l.warm) l.warm = { a: WIDTH - l.warm.b, b: WIDTH - l.warm.a, heat: l.warm.heat };
    for (const o of l.drains) o.x = WIDTH - 1 - o.x;
}

/** Lays out a world and paints it into the core's map, one material to a pixel. */
export function paintWorld(name: string, seed: number, map: Uint8Array) {
    const l = new Land(randoms(seed)), Water = byName("Water").id; for (let k = 0; k < 8; k++) l.random();
    (worlds[name] ?? worlds.meadow).lay(l);
    if (l.rock !== "Bedrock") { paintLayers(l, map); if (l.flip) turn(l, map); } else paintPlain(l, map);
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
