/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Starting worlds. Each lays out the land and says where seeds lie. What grows from them is up to the garden.

import { trees } from "../life";
import { byName } from "../materials";
import { hew, type Mark } from "./hew";

export const WIDTH = 640;
export const HEIGHT = 400;

/** What water looks like: what's dissolved in it, how much light it sends back, how bright that is, and how much it mirrors. */
export type Tint = [dissolved: number, back: number, bright: number, mirror: number];
export const CLEAR: Tint = [.06, .05, .6, .2];

export type Random = () => number;
/** The marks that texture a slab. */
export type Brush = "axe" | "rain" | "hemp" | "dry" | "belt";
export interface Stone { x: number; y: number; angle: number; w: number; h: number; /** Of ordinary stone if it isn't given. */ of?: string; }
export interface Log { x: number; y: number; angle: number; length: number; }
/** Where a seed of a tree lies: on the first ground down from the sky, or from y. */
export interface Planted { x: number; kind: string; y?: number; }
/** Water that comes from a cleft at x, y, looking to one side. `rate` is in pixels a second, and `warm` in degrees. */
export interface Spring { x: number; y: number; side: number; rate: number; warm?: number; }
/** Something that water works: a wheel, a tube of bamboo that tips, or a pipe with a spring in it. It turns about x, y and stands at `foot`. */
export interface Work { kind: "wheel" | "tube" | "pipe"; x: number; y: number; foot: number; side: number; spring: number; }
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
    /** Which stroke each pixel was drawn with last, and how far along and across it lies: beds of rock follow the strokes. */
    readonly fold = new Uint8Array(WIDTH * HEIGHT);
    readonly lie = new Int16Array(WIDTH * HEIGHT * 2);
    /** How much lighter or darker each pixel is drawn: every stroke is pale along its upper edge and darkens away from it, so one stands out from the next. */
    readonly wash = new Int8Array(WIDTH * HEIGHT);
    private strokes = 1;
    /** The insides of caves. */
    readonly dark = new Uint8Array(WIDTH * HEIGHT);
    /** A hollowed rock in plain ground: what's at each pixel of it, or undefined outside. */
    basin?: (x: number, y: number) => string | null | undefined;
    rock = "Bedrock";
    /** Laid out from left to right, and then turned round. */
    flip = false;
    /** Hewn rock keeps its corners, and only loses slivers. */
    hewn = false;
    readonly stones: Stone[] = [];
    readonly logs: Log[] = [];
    readonly trees: Planted[] = [];
    /** Where wild seed lies, as pixels of the map. */
    readonly seeds: number[] = [];
    readonly springs: Spring[] = [];
    readonly works: Work[] = [];
    /** Where water leaves, and how high the sill is there. */
    readonly drains: { x: number; sill: number; }[] = [];
    /** Water in caves: it fills what's open from its level down. */
    readonly lakes: { a: number; b: number; y: number; deep: number; }[] = [];
    /** Which stretch of the water starts out warm, and how warm it is. */
    warm?: { a: number; b: number; heat: number; };
    tint = CLEAR;
    /** The sea: the middle of its tide, how far that goes up and down, and the stretch at the edge where it comes and goes. */
    sea?: { mid: number; range: number; a: number; b: number; side: number; };
    constructor(readonly random: Random) { }

    /** A number from a to b. */
    from(a: number, b: number) { return a + (b - a) * this.random(); }
    each(f: (x: number) => void) { for (let x = 0; x < WIDTH; x++) f(x); }
    height(x: number) { const c = Math.max(0, Math.min(WIDTH - 1, Math.round(x))); return Math.min(this.top[c], this.crown[c]); }
    /** What's there once it's painted. */
    settle(x: number, y: number) { this.top[x] = y; this.crown[x] = HEIGHT; }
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
    private inside(points: Point[], straight = false) {
        const n = points.length, line: Point[] = [], mask = new Uint8Array(WIDTH * HEIGHT);
        if (straight) line.push(...points); else for (let i = 0; i < n; i++) for (let k = 0; k < 16; k++) line.push(along([-1, 0, 1, 2].map(e => points[(i + e + n) % n]), k / 16) as Point);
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
    /** A line through some points, broken along the way into short flat faces. */
    private broken(points: Point[], rough: number) { return points.flatMap((p, i) => { const line = [p], q = points[i + 1]; if (!q) return line; const [u, v] = [q[0] - p[0], q[1] - p[1]], l = Math.hypot(u, v), n = Math.floor(l / this.from(13, 21)); for (let k = 1; k < n; k++) { const t = (k + this.from(-.3, .3)) / n, e = this.from(-1, 1) * rough * (Math.abs(v) > Math.abs(u) ? 1 : .45); line.push([p[0] + u * t - v / l * e, p[1] + v * t + u / l * e]); } return line; }); }
    /** A crag that stands on the ground: its top from left to right, broken along the way into flat faces and corners. Its beds dip by `dip`. Later ones stand in front. */
    crag(points: Point[], dip: number, rough = 3.2) {
        const line = this.broken(points, rough);
        const s = this.inside([...line, [points[points.length - 1][0], HEIGHT + 9], [points[0][0], HEIGHT + 9]], true), id = ++this.strokes, c = Math.cos(dip), d = Math.sin(dip), [ox, oy] = points[0];
        s.mask.forEach((m, o) => { if (!m) return; const x = o % WIDTH - ox, y = Math.floor(o / WIDTH) - oy; this.fold[o] = id; this.lie[o * 2] = 4 * (x * c + y * d); this.lie[o * 2 + 1] = 4 * (y * c - x * d + 200); this.wash[o] = wash(Math.floor(o / WIDTH) - s.cave.roof[o % WIDTH]); });
        this.shape(this.rock, s.in, [null, "Black sand", "Pebbles", "Dirt", "Black earth", "Sand", "Gravel"], s.box); this.each(x => { this.crown[x] = Math.min(this.crown[x], s.cave.roof[x]); }); return s.cave;
    }
    /**
     * A rock as ink painters build them, from its outline. `turn` is how far it leans to the right: what's drawn on it runs along it and fans out
     * with its sides. Faces open partway down, one behind the other, lit on one side and in shade on the other, each with joints of its own.
     * `sheet` builds it of flat sheets instead, tilted by so much, as granite and bedded rock come apart (about half a metre thick, with upright joints a metre or two apart on
     * Dartmoor): each ends where it broke, so the sides are steps and the top is level. `cap` gives it a top you look down on. A dark line runs round it, thicker in the shade, and what lies behind it is darker along that line.
     */
    boulder(points: Mark[], brush: Brush, { turn = 0, cap = 0, light = -1, dark = 0, sheet }: { turn?: number; cap?: number; light?: number; dark?: number; sheet?: number } = {}) {
        this.hewn = true; const line = hew(points, this.random, turn), drawn = this.inside(line, true), beds = sheet === undefined ? undefined : this.beds(drawn.mask, sheet, brush === "rain" || brush === "dry" ? .8 : 1), s = beds ? this.found(beds.mask) : drawn, c = Math.cos(turn), d = Math.sin(turn), frame = line.map(([x, y]) => [x * c + y * d, y * c - x * d]), low = Math.floor(Math.min(...frame.map(p => p[1]))), high = Math.ceil(Math.max(...frame.map(p => p[1]))), n = high - low + 1;
        const from = new Float32Array(n).fill(1e9), to = new Float32Array(n).fill(-1e9); for (let k = 0; k < n; k++) frame.forEach(([a, b], i) => { const [e, g] = frame[(i + 1) % frame.length], p = low + k; if ((b <= p) !== (g <= p)) { const q = a + (e - a) * (p - b) / (g - b); from[k] = Math.min(from[k], q); to[k] = Math.max(to[k], q); } });
        for (let k = 1; k < n; k++) if (from[k] > 1e8) { from[k] = from[k - 1]; to[k] = to[k - 1]; } for (let k = n - 2; k >= 0; k--) if (from[k] > 1e8) { from[k] = from[k + 1]; to[k] = to[k + 1]; }
        const even = (a: Float32Array) => a.map((_, k) => { let t = 0; for (let e = -9; e <= 9; e++) t += a[Math.max(0, Math.min(n - 1, k + e))]; return t / 19; }), left = even(from), right = even(to), cells: number[] = []; s.mask.forEach((m, o) => { if (m) cells.push(o); }); if (!cells.length) return s.cave;
        const wide = cells.length / n * 1.1, tall = Math.min(n, 330), count = Math.max(2, Math.min(6, Math.round(wide / 30))), faces = Array.from({ length: count }, (_, k) => { const at = (k + 1) / (count + 1) + this.from(-.06, .06), way: Point[] = []; let u = 0; for (let p = 0; p < n + 60; p += this.from(16, 46)) { way.push([at + u, p]); if (this.random() < .6 && p) p += this.from(1, 4); u = Math.max(-.16, Math.min(.16, u + this.from(-1, 1) * Math.min(.12, 9 / wide))); } return { way, start: k % 2 ? this.from(.12, .5) : this.from(-.1, .12), slope: this.from(-.7, .9) }; });
        const cut = (way: Point[], p: number) => { let k = 1; while (k < way.length - 1 && way[k][1] < p) k++; const [a, b] = way[k - 1], [e, g] = way[k]; return a + (e - a) * (p - b) / (g - b); }, base = this.strokes + 1; this.strokes += beds ? 4 : count + 2;
        const tones = Array.from({ length: count + 1 }, (_, k) => 40 - 92 * k / count + (k % 2 ? -16 : 10) + this.from(-8, 8)), face = new Uint8Array(WIDTH * HEIGHT), tone = new Float32Array(WIDTH * HEIGHT), fat = this.line([[47, .8], [17, .7], [8, .4]]), brow = this.steps(4), level = brush === "dry" || brush === "belt", tip = this.from(-.06, .06);
        const put = (x: number, y: number) => { const p = y * c - x * d - low, k = Math.max(0, Math.min(n - 1, Math.round(p))), q = x * c + y * d, w = Math.max(4, right[k] - left[k]); return { p, q, k, u: Math.max(0, Math.min(1, (q - left[k]) / w)) }; };
        for (const o of cells) {
            const x = o % WIDTH, y = Math.floor(o / WIDTH), { p, q, k, u } = put(x, y), U = light < 0 ? u : 1 - u, deep = y - s.cave.roof[x], down = p / tall; let at = 0; faces.forEach((g, i) => { const e = cut(g.way, p); if (U > e && down > g.start + g.slope * (U - e)) at = i + 1; });
            if (cap && deep < cap + brow(x) - Math.max(0, .5 - U) * 6) at = count + 1; face[o] = at + 1; this.fold[o] = base + (beds ? beds.bed[o] % 4 : at);
            this.lie[o * 2] = 4 * (level ? .85 * (x + y * tip) : p * .5); this.lie[o * 2 + 1] = 4 * (level ? .85 * (y - x * tip) + at * 7 : u * wide * .5 + 100 + at * 50);
            if (beds) { this.lie[o * 2] = 4 * beds.along(x, y); this.lie[o * 2 + 1] = 4 * beds.across(x, y); }
            const lit = light < 0 ? q - from[k] : to[k] - q, shade = light < 0 ? to[k] - q : q - from[k];
            tone[o] = (at > count ? 46 : tones[at]) - dark - 6 * Math.exp(-deep / 26) + 10 * smooth((deep - 70) / 120) ;
            if (beds) { tone[o] += beds.tone[o]; const open = (e: number) => x + e >= 0 && x + e < WIDTH && !s.mask[o + e]; if (open(light) || open(-light) || (fat(y) > -.3 && open(-2 * light)) || deep < 1.2 + fat(x) * .6) tone[o] = Math.min(tone[o] - 40, -66); } else if (shade < 2.1 + fat(y) || lit < 1.5 + fat(y + 90) * .7 || deep < 1.5 + fat(x) * .6) tone[o] = Math.min(tone[o] - 50, -66);
        }
        // The brush slows and presses where it turns.
        line.forEach(([x, y], i) => { const a = line[(i + line.length - 1) % line.length], b = line[(i + 1) % line.length], bend = Math.abs(Math.atan2((x - a[0]) * (b[1] - y) - (y - a[1]) * (b[0] - x), (x - a[0]) * (b[0] - x) + (y - a[1]) * (b[1] - y))); if (bend < .55) return; const w = 1.2 + 1.5 * Math.min(1, bend / 1.5); for (let v = -3; v <= 3; v++) for (let u = -3; u <= 3; u++) { const X = Math.round(x) + u, Y = Math.round(y) + v, o = Y * WIDTH + X; if (X >= 0 && X < WIDTH && Y >= 0 && Y < HEIGHT && face[o] && u * u + v * v < w * w) tone[o] = Math.min(tone[o], -72); } });
        // Between faces the line comes and goes, as a brush runs dry.
        for (const o of cells) { const x = o % WIDTH, y = Math.floor(o / WIDTH); if (x && y && ((face[o - 1] && face[o - 1] !== face[o] && fat(y * 1.7 + 40) > -.5) || (face[o - WIDTH] && face[o - WIDTH] !== face[o] && fat(x * 1.7) > -.3))) tone[o] -= 50; }
        // Brush marks, after Way and Shih (2001). Each starts from a knot, and knots keep a distance from each other: close together in the shade, far apart in
        // the light. They gather in drifts and leave other parts bare. They run on a mesh stretched between the sides, so they bend with the form. Ink multiplies where marks cross.
        const [apart, long, wideness, ink] = { axe: [5, 19, 6, .6], rain: [2.6, 8, 1.8, .62], hemp: [5, 34, 1, .66], dry: [5.5, 40, 1.3, .62], belt: [4.5, 24, 1.4, .72] }[brush], taken = new Uint8Array(WIDTH * HEIGHT);
        const soak = (X: number, Y: number, own: number, by: number) => { const g = Y * WIDTH + X; if (X >= 0 && X < WIDTH && Y >= 0 && Y < HEIGHT && face[g] === own && tone[g] > -88) tone[g] = (tone[g] + 128) * by - 128; };
        const run = (x: number, y: number) => { const { k, u } = put(x, y), b = Math.min(n - 1, k + 4), a = Math.max(0, k - 4), m = Math.max(-1.6, Math.min(1.6, ((1 - u) * (left[b] - left[a]) + u * (right[b] - right[a])) / Math.max(1, b - a))); return Math.atan2(m, 1) - turn; }; // which way is down the slope here, turned from straight down
        const drift = this.line([[71, .5], [29, .4]]), drift2 = this.line([[83, .5], [34, .4]]);
        for (let k = cells.length / 6; k > 0; k--) {
            const o = cells[Math.floor(this.random() * cells.length)], own = face[o], top = own > count + 1, shade = top ? 46 : tones[own - 1], X = o % WIDTH, Y = Math.floor(o / WIDTH), far = apart * (shade < -10 ? 1 : 1.5) * this.from(.6, 1.5), e = Math.ceil(far); if (taken[o] || drift(X + Y * .3) + drift2(Y - X * .4) < (shade < -30 ? -.9 : shade < -5 ? -.15 : shade > 24 ? .75 : .3) + this.from(-.3, .3)) continue;
            for (let v = -e; v <= e; v++) for (let u = -e; u <= e; u++) if (u * u + v * v < far * far && X + u >= 0 && X + u < WIDTH && Y + v >= 0 && Y + v < HEIGHT) taken[o + v * WIDTH + u] = 1;
            const l = long * this.from(.6, 1.4) * (shade > 24 ? .7 : 1);
            if (beds ? this.random() < .72 : false) { let x = X, y = Y; const l = this.from(7, 30), low = 1 - (1 - ink) * this.from(.5, 1); for (let t = 0; t < l; t++) { if (Math.sin(t * .37 + k) > -.8) soak(Math.round(x), Math.round(y), own, low); x -= light * Math.cos(sheet!); y -= light * Math.sin(sheet!); if (this.random() < .07) y += this.random() < .5 ? 1 : -1; } continue; }
            if (brush === "axe" && !top) {
                // One slanted cut of a flat brush: it lands hard, lifts away, and some hairs run dry.
                const lean = run(X, Y) - light * this.from(.05, .4), w = Math.round(wideness * this.from(.7, 1.3)), hairs = Array.from({ length: w }, () => this.from(.35, 1.1)); let x = X, y = Y;
                for (let t = 0; t < l; t++) { const u = (t + .5) / l, press = Math.min(1, 7 * u * (1 - u) * ((1 - u) ** 2 + .35 * (1 - u) + .12) + (u < .12 ? .5 : 0)); for (let h = 0; h < w; h++) if (u < hairs[h] * (.55 + .5 * press)) soak(Math.round(x + h * Math.cos(lean)), Math.round(y - h * Math.sin(lean) * .5 + h * .35), own, 1 - (1 - ink) * press); x += Math.sin(lean); y += Math.cos(lean); }
                continue;
            }
            const forks = brush === "hemp" || brush === "dry" ? this.random() < .3 ? 2 : 1 : 1, alpha = this.from(-.12, .12), beta = this.from(.16, .34);
            for (let f = 0; f < forks; f++) {
                let x = X, y = Y; const sway = this.from(-.02, .02);
                for (let t = 0; t < l; t++) {
                    const u = t / l, press = Math.min(1, 4.6 * u * (1 - u) + .3), w = Math.max(1, wideness * press), way = brush === "belt" ? Math.PI / 2 * -light + .22 * Math.sin(k + t * .12) : top ? Math.PI / 2 * -light : run(x, y) + alpha + sway * t + f * beta * (1 - u);
                    if (brush !== "dry" || Math.sin(t * .31 + k) + Math.sin(t * .83 + k * 3) > -1.2) for (let h = 0; h < w; h++) soak(Math.round(x) + (brush === "belt" ? 0 : h), Math.round(y) + (brush === "belt" ? h : 0), own, 1 - (1 - ink) * press);
                    x += Math.sin(way); y += Math.cos(way);
                }
            }
        }

        // Short ledges, where a sheet has come away: a dark break with light along its lip, going down in steps.
        if (!beds) for (let k = Math.round(cells.length / 1100); k > 0; k--) { const o = cells[Math.floor(this.random() * cells.length)], own = face[o], tilt = this.from(-.16, .16) + turn * .35; let x = o % WIDTH, y = Math.floor(o / WIDTH); for (let n = this.from(8, 30), t = 0; t < n; t++) { const X = Math.round(x), Y = Math.round(y), g = Y * WIDTH + X; if (X < 1 || X >= WIDTH || Y < 2 || Y >= HEIGHT - 1 || face[g] !== own) break; tone[g] = Math.min(tone[g], -62); if (face[g + WIDTH] === own) tone[g + WIDTH] -= 22; tone[g - WIDTH] += 20; x -= light; y -= light * Math.tan(tilt); if (this.random() < .1) y += this.from(1, 4); } }
        const near = new Float32Array(WIDTH * HEIGHT); for (const o of cells) { const x = o % WIDTH, y = Math.floor(o / WIDTH); if (!x || !y || x > WIDTH - 2 || (face[o - 1] && face[o + 1] && face[o - WIDTH])) continue; for (let v = -5; v <= 1; v++) for (let u = -5; u <= 5; u++) { const X = x + u, Y = y + v, g = Y * WIDTH + X; if (X >= 0 && X < WIDTH && Y >= 0 && !face[g] && this.fold[g]) near[g] = Math.max(near[g], Math.hypot(u, v) < 2.3 ? 1 : 1 - Math.hypot(u, v) / 6); } }
        near.forEach((e, g) => { if (e > 0) this.wash[g] = Math.max(-118, this.wash[g] - 44 * e); });
        for (const o of cells) this.wash[o] = Math.max(-118, Math.min(92, tone[o] * (this.rock === "Limestone" ? 1.5 : 1)));
        this.shape(this.rock, s.in, [null, "Black sand", "Pebbles", "Dirt", "Black earth", "Sand", "Gravel", "Peat"], s.box); this.each(x => { this.crown[x] = Math.min(this.crown[x], s.cave.roof[x]); }); return s.cave;
    }
    /** Cuts a rock into sheets that lie one on another. Each is there or not along its whole thickness, and its ends stick out or fall short on their own, so the outline goes in steps. */
    private beds(rock: Uint8Array, tilt: number, size: number) {
        const c = Math.cos(tilt), d = Math.sin(tilt), edges: number[] = [-900], out = new Uint8Array(rock.length), bed = new Uint8Array(rock.length), tone = new Float32Array(rock.length), reach = new Uint8Array(rock.length), bend = this.line([[130, 2.2], [47, .8]]);
        const across = (x: number, y: number) => y * c - x * d + bend(x), along = (x: number, y: number) => x * c + y * d; while (edges[edges.length - 1] < 900) edges.push(edges[edges.length - 1] + size * (this.random() < .34 ? this.from(3, 6) : this.from(8, 18)));
        // Joints cut each sheet into blocks; at the ends of a sheet some of those are gone.
        const own = edges.map(() => ({ left: this.from(-4, 5), right: this.from(-4, 5), shade: this.from(-13, 13), wide: this.from(26, 53), at: this.from(0, 50) })), at = Int16Array.from({ length: 1802 }, () => 0); for (let v = 0, k = 0; v < 1802; v++) { while (k < edges.length - 2 && edges[k + 1] <= v - 901) k++; at[v] = k; }
        const spans = new Map<number, [number, number]>(); for (let o = 0; o < rock.length; o++) if (rock[o]) { const y = Math.floor(o / WIDTH), x = o - y * WIDTH, q = spans.get(y); if (q) q[1] = x; else spans.set(y, [x, x]); }
        for (let y = 1; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) {
            const v = across(x, y), k = at[Math.floor(v) + 901], b = own[k], span = spans.get(y) ?? spans.get(y + 9); if (!span || x < span[0] - 8 || x > span[1] + 8) continue;
            // A block is there if the rock is, halfway up its sheet.
            const mid = (edges[k] + Math.min(edges[k + 1], edges[k] + 18)) / 2 - v, side = x < (span[0] + span[1]) / 2, X = Math.round(x - mid * d + (side ? -b.left : b.right)), Y = Math.round(y + mid * c), near = Math.max(0, Math.min(WIDTH - 1, X)); if (Y < 0) continue;
            if (!(Y >= HEIGHT ? rock[(HEIGHT - 1) * WIDTH + near] : rock[Y * WIDTH + near])) continue; const o = y * WIDTH + x, up = v - edges[k], down = edges[k + 1] - v, u = along(x, y) + b.at, thin = edges[k + 1] - edges[k] < 7 * size, dry = Math.sin(u * .19 + k * 5) + Math.sin(u * .071 + k * 2);
            out[o] = 1; bed[o] = k; tone[o] = b.shade + (up < 1.6 && !thin ? 24 : up < 3.4 && !thin ? 9 : 0) - (down < 1.1 && dry > -1.1 ? 58 : down < 2.6 && dry > .1 ? 30 : 0) - (!thin && (u % b.wide + b.wide) % b.wide < 1 && dry > -.9 ? 40 : 0);
        }
        // A sheet reaches no more than three pixels past what holds it up, and nothing thin is left standing on top.
        for (let y = HEIGHT - 2; y > 0; y--) for (const by of [1, -1]) for (let k = 0, x = by > 0 ? 0 : WIDTH - 1, far = 99; k < WIDTH; k++, x += by) { const o = y * WIDTH + x; if (!out[o]) { far = 99; continue; } far = out[o + WIDTH] ? 0 : far + 1; reach[o] = by > 0 ? far : Math.min(reach[o], far); if (by < 0 && reach[o] > 3) { out[o] = 0; } }
        for (let y = 1; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { let n = 0, free = true; while (x + n < WIDTH && out[y * WIDTH + x + n]) { if (out[(y - 1) * WIDTH + x + n]) free = false; n++; } if (n && n < 9 && free && x && x + n < WIDTH) out.fill(0, y * WIDTH + x, y * WIDTH + x + n); x += n; }
        return { mask: out, bed, tone, along, across };
    }
    /** A line of flats and slants with corners between them, up to `high` either way. */
    private steps(high: number) { const at: Point[] = [[0, this.from(-high, high)]]; while (at[at.length - 1][0] < WIDTH) { const [x, y] = at[at.length - 1], w = this.from(9, 30), to = Math.max(-high, Math.min(high, y + this.from(-high, high))); at.push([x + w, y + this.from(-.6, .6)], [x + w + this.from(2, 7), to]); } return (x: number) => { const k = Math.max(1, at.findIndex(p => p[0] >= x)), [a, b] = at[k - 1], [c, d] = at[k]; return b + (d - b) * (x - a) / (c - a || 1); }; }
    /** Small square rocks, tucked in where big ones meet, each leaning its own way. They reach down behind what's drawn in front of them next. */
    tuck(x: number, y: number, sizes: number[], brush: Brush) { let at = x; for (const w of sizes) { const h = w * this.from(.8, 1.5), t = this.from(-.4, .4), a = at - w / 2, b = at + w / 2, k = -h * Math.sin(t); this.boulder([[a - 5, y + 80], [a + k, y - h * this.from(.7, 1), 1], [at + k, y - h - this.from(0, 3)], [b + k, y - h * this.from(.8, 1.05), 1], [b + 5, y + 80]], brush, { turn: -t, dark: 26 }); at += w * this.from(.62, .95); } }
    /** Beds along a stroke, counted from its upper side. */
    private grain(points: Touch[]) {
        const n = points.length, best = new Float32Array(WIDTH * HEIGHT).fill(1e9), id = ++this.strokes, at = (i: number, t: number) => along([-1, 0, 1, 2].map(e => points[Math.max(0, Math.min(n - 1, i + e))]), t); let gone = 0, [px, py] = at(0, 0);
        for (let i = 0; i < n - 1; i++) for (let k = 0; k <= 60; k++) {
            const [a, b, r] = at(i, k / 60), [c, d] = at(i, Math.min(1, k / 60 + .02)), [e, f] = at(i, Math.max(0, k / 60 - .02)), l = Math.hypot(c - e, d - f) || 1, tx = (c - e) / l, ty = (d - f) / l; gone += Math.hypot(a - px, b - py); px = a; py = b;
            for (let y = Math.max(0, Math.ceil(b - r)); y <= Math.min(HEIGHT - 1, b + r); y++) for (let x = Math.max(0, Math.ceil(a - r)); x <= Math.min(WIDTH - 1, a + r); x++) { const u = x - a, v = y - b, far = u * u + v * v, o = y * WIDTH + x; if (far > r * r || far >= best[o]) continue; best[o] = far; this.fold[o] = id; this.lie[o * 2] = 4 * (gone + u * tx + v * ty); this.lie[o * 2 + 1] = 4 * (r + v * tx - u * ty); this.wash[o] = wash(r + v * tx - u * ty); }
        }
    }
    /** Rock drawn with a brush, thick and thin. A later stroke lies over an earlier one. */
    draw(points: Touch[]) { const s = this.under(points); this.grain(points); this.shape(this.rock, s.in, [null, "Black sand", "Pebbles", "Dirt", "Black earth", "Sand", "Gravel"], s.box); this.each(x => { this.crown[x] = Math.min(this.crown[x], s.cave.roof[x]); }); return s.cave; }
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
const wash = (deep: number) => 40 * Math.exp(-Math.max(0, deep) / 26) - 18 * smooth(deep / 120);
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
    // An outcrop of slate on the far bank, in slabs that lean together.
    const X = b + l.from(34, 42), slab = (x: number, tall: number, w: number) => l.crag([[x, level + 30], [x + 6, level - tall * .6], [x + 14, level - tall], [x + 14 + w, level - tall - 7], [x + 26 + w, level - tall * .55], [x + 36 + w, level + 30]], -1.25, 2);
    slab(X + 14, l.from(92, 100), 34); slab(X + 44, l.from(66, 74), 24); slab(X - 8, l.from(54, 62), 26);
    l.springs.push({ x: mouth - 9, y: y - 1, side: 1, rate: 26 }); l.drains.push({ x: b - 8, sill: level });
    l.trees.push({ x: l.from(38, 52), kind: "Silver birch" }, { x: l.from(84, 98), kind: "Silver birch" }, { x: a - l.from(26, 34), kind: "Alder" }, { x: X + l.from(62, 70), kind: l.random() < .5 ? "Cherry blossom" : "Japanese maple" }, { x: 628, kind: "Hornbeam" });
    l.group(a + 12, [9, 6], .8); l.stones.push({ x: b - l.from(50, 70), y: level + l.from(4, 8), angle: l.from(-.2, .2), w: 11, h: 8 });
    l.logs.push({ x: 70, y: 0, angle: 0, length: l.from(30, 36) }); l.flip = l.random() < .5;
}

/** A deep valley of slate: tall slabs lean over it on one side and draw back on the other, with woods on their shelves and a thin fall into the stream at the bottom. */
function forest(l: Land) {
    const low = l.line([[150, 2.5], [70, 1.2]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(366, 371)), crest = l.from(110, 118), a = 262, b = 380; l.rock = "Slate";
    l.path([[0, level - 14], [60, level - 13], [130, level - 10], [a - 8, level - 6], [b + 8, level - 5], [470, level - 14], [560, level - 26], [639, level - 40]], low);
    l.pool(a, b, level, l.from(14, 18), 3);
    // The high side is a tall slab that leans over the valley, with lower ones in front; the other side is half as high and leans back from it. Water comes off a bare shelf and falls to a second.
    const edge = Math.round(200 + j(3)), h = Math.round(l.from(234, 242)), B = 420;
    l.boulder([[-20, B], [-20, 136], [6, 112 + j()], [36, 104, 1], [54, 126], [66, 210], [92, B]], "hemp", { turn: -.14, dark: 10 });
    l.boulder([[20, B], [34, 280], [46, 176], [66, 98 + j(), 1], [96, 64 + j()], [130, 58, 1], [140, 96], [142, 170], [158, 270], [184, B]], "hemp", { turn: .2 });
    l.boulder([[108, B], [122, 330], [130, h + 5, 1], [160, h], [edge, h, 1], [edge + 7, h + 50], [edge + 16, B]], "hemp", { sheet: .03, dark: 6 });
    l.tuck(112, 296, [18, 24, 16], "hemp");
    l.boulder([[-20, B], [-20, 254], [18, 226 + j()], [52, 232, 1], [82, 282], [116, 340], [150, B]], "hemp", { turn: -.5 });
    l.boulder([[edge - 52, B], [edge - 40, 340], [edge - 26, 306, 1], [edge + 8, 303], [edge + 42, 308, 1], [edge + 48, 340], [edge + 58, B]], "hemp", { sheet: .05, turn: .1, dark: 4 });
    l.boulder([[-20, B], [-20, 346], [30, 334 + j(3), 1], [84, 338], [112, 350, 1], [128, 376], [150, B]], "hemp", { sheet: -.1, turn: -.2, cap: 9 });
    l.boulder([[566, B], [576, 280], [586, 198], [604, 168 + j(), 1], [632, 156], [660, 160], [660, B]], "hemp", { turn: .12, dark: 8 });
    l.boulder([[468, B], [484, 316], [496, 246], [514, 200 + j(), 1], [548, 188], [570, 204, 1], [578, 270], [604, B]], "hemp", { turn: .16 });
    l.boulder([[398, B], [408, 340], [420, 292 + j(3), 1], [452, 284], [482, 290, 1], [494, 330], [512, B]], "hemp", { sheet: -.1, turn: -.12 });
    l.tuck(500, 330, [20, 16, 24], "hemp");
    l.boulder([[506, B], [534, 366], [566, 318], [600, 292 + j(), 1], [634, 286], [660, 296], [660, B]], "hemp", { sheet: .5, turn: .6, cap: 8 });
    l.boulder([[386, B], [394, 368], [408, 352, 1], [444, 348], [470, 360, 1], [482, 384], [500, B]], "hemp", { sheet: -.06, turn: -.3, cap: 8, dark: 8 });
    l.shape(null, (x, y) => x > 142 && x < edge + 12 && y < h + (x - 150) * .04 && y > h - 24 + Math.max(0, 160 - x), ["Slate"]);
    l.springs.push({ x: edge - 34, y: h - 2, side: 1, rate: 40 }); l.drains.push({ x: b - 4, sill: level });
    // On the second shelf the fall turns a wheel.
    const wx = edge + 22, wy = 282; l.shape(null, (x, y) => (x + .5 - wx) ** 2 + (y + .5 - wy) ** 2 < 19 ** 2, ["Slate"], [wx - 20, wy - 20, wx + 20, wy + 20]); l.works.push({ kind: "wheel", x: wx, y: wy, foot: 308, side: -1, spring: 0 });
    l.skin = (x, y) => { const k = x > edge - 62 && x < edge + 62 && y > h - 30 && y < 350 ? 0 : 1; return l.water[x] && y > level ? [["Pebbles", 3]] : [["Black earth", 8 * k], ["Dirt", 17 * k]]; };
    l.trees.push({ x: 102, kind: "Larch" }, { x: 18, kind: "Beech" }, { x: 30, y: 210, kind: "Hornbeam" }, { x: 60, y: 320, kind: "Japanese maple" }, { x: 446, kind: "Japanese maple" }, { x: 536, kind: "Hornbeam" }, { x: 626, kind: "Larch" }, { x: 618, y: 270, kind: "Beech" });
    l.stones.push({ x: a + l.from(34, 48), y: level + 4, angle: j(.3), w: 11, h: 8, of: "Slate" });
    l.flip = l.random() < .5;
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
    // It touches the ground and leaps again, lower, like a stone over water.
    l.draw([[536, 420, 40], [552, 340, 20], [572, 282, 11], [604, 246, 8], [644, 238, 10], [700, 262, 18]]);
    // The spring's cave, and a deep one closed in under the terraces, with a lake in it.
    l.sweep([[176, first - 36, 42], [122, first - 30, 35], [80, first - 20, 27], [48, first - 9, 16], [34, first - 3, 8]], 104);
    l.sweep([[346, last + 3, 5], [318, last + 1, 11], [268, last - 7, 23], [206, last - 28, 39], [142, last - 48, 47], [84, last - 60, 36], [48, last - 86, 20], [44, last - 106, 9]]);
    l.dams(pools.slice(0, 4), k => pools[k + 1].y, "Limestone");
    l.springs.push({ x: 44, y: first - 6, side: 1, rate: 46 }); l.drains.push({ x: wall - 20, sill: last }); l.lakes.push({ a: 24, b: 164, y: first - 1, deep: 24 }, { a: 28, b: 352, y: last, deep: 34 });
    l.skin = (x, y) => l.water[x] && y > l.water[x] - 4 ? [["Pebbles", 2]] : x > 150 && x < wall && y > first - 30 ? [] : [["Black earth", 6], ["Dirt", 15]];
    l.trees.push({ x: l.from(18, 30), kind: "Japanese black pine" }, { x: l.from(76, 90), kind: "Chinese elm" }, { x: l.from(158, 172), kind: "Juniper" }, { x: l.from(270, 290), kind: "Chinese elm" }, { x: 618, kind: "Japanese maple" }, { x: 612, y: 300, kind: "Hornbeam" });
    l.group(54, [9, 6], .9, "Limestone"); l.stones.push({ x: l.from(420, 440), y: last + 3, angle: l.from(-.3, .3), w: 12, h: 8, of: "Limestone" }); l.flip = l.random() < .5;
}

/** Dry red walls in ledges, and at the bottom a green hollow where water comes out above a seam of clay. */
function canyon(l: Land) {
    const low = l.line([[160, 2.6], [80, 1.2]]), j = (n = 6) => l.from(-n, n), high = l.from(106, 116), level = Math.round(l.from(364, 370)), a = Math.round(270 + j()), b = Math.round(352 + j()); l.rock = "Sandstone";
    l.path([[0, level - 20], [90, level - 18], [180, level - 13], [a - 8, level - 9], [b + 8, level - 8], [430, level - 20], [540, level - 34], [600, level - 52], [639, level - 74]], low, 4);
    l.pool(a, b, level, l.from(13, 17), 3); const wave = l.line([[260, 6], [130, 3]]);
    // Red walls in great steps, one block before the other. Rain sinks through them until it meets clay, and comes out of the face along it.
    const seam = Math.round(l.from(268, 274)), B = 420;
    l.boulder([[-20, B], [-20, high], [26, high - 8], [70, high, 1], [78, 190], [92, B]], "belt", { sheet: .03 });
    l.boulder([[46, B], [56, 250], [68, 178, 1], [100, 170], [130, 176, 1], [138, 260], [152, B]], "belt", { sheet: .05, dark: 8 });
    l.boulder([[-20, B], [-20, 208], [14, 196 + j()], [36, 210, 1], [46, 300], [66, B]], "belt", { turn: -.2 });
    l.boulder([[108, B], [116, 310], [126, 244, 1], [160, 238], [188, 243, 1], [194, 330], [208, B]], "belt", { sheet: -.03 });
    l.boulder([[6, B], [24, 340], [44, 300 + j(3)], [84, 288, 1], [100, 330], [122, B]], "belt", { sheet: .24, turn: .4, cap: 6 });
    l.boulder([[170, B], [182, 340], [192, 311, 1], [214, 308], [236, 313, 1], [242, 350], [254, B]], "belt", { sheet: .04, dark: 6 });
    l.boulder([[-20, B], [-20, 362], [30, 350 + j(3), 1], [92, 346], [124, 358, 1], [136, 384], [156, B]], "belt", { sheet: -.06, cap: 9 });
    l.shape("Clay", (x, y) => x > 112 && x < 206 && Math.abs(y - seam - wave(x) * .45) < 2.7 * smooth((x - 108) / 50) + wave(x * 3 + 90) * .12, ["Sandstone"]); for (let k = 0; k < 3; k++) { const y = seam - 4, x = 188; l.springs.push({ x: x + k, y: y - k * 2, side: 1, rate: 12 }); } l.shape(null, (x, y) => x > 181 && x < 206 && y > seam - 9 && y < seam - 2);
    l.drains.push({ x: b - 6, sill: level });
    // One great leap of rock over the right of the valley, leaning into the wind: broken faces outside and in.
    const m = 516 + j(5), c = l.from(122, 132); l.boulder([[m - 148, B], [m - 130, 340], [m - 118, 262, 1], [m - 104, 200], [m - 72, c + 16, 1], [m - 34, c - 6], [m + 14, c - 10, 1], [m + 56, c + 18], [m + 92, 210, 1], [m + 118, 290], [m + 160, 330], [m + 160, B],
        [m + 66, B], [m + 72, 330], [m + 62, 252, 1], [m + 36, c + 62], [m + 8, c + 30, 1], [m - 30, c + 24], [m - 62, c + 48, 1], [m - 82, c + 100], [m - 92, 290, 1], [m - 88, 350], [m - 70, B]], "belt", { turn: .06 });
    // Blocks that have come down from it lean together under it.
    l.boulder([[m - 40, B], [m - 24, 340], [m - 10, 308, 1], [m + 24, 298, 1], [m + 38, 330], [m + 54, B]], "belt", { sheet: .3, turn: .3, cap: 5 }); l.boulder([[m + 10, B], [m + 24, 310], [m + 36, 272, 1], [m + 60, 264], [m + 88, 268, 1], [m + 108, 320], [m + 140, B]], "belt", { sheet: .08, turn: .1 });
    const bare = (x: number) => l.trees.reduce((k, t) => Math.min(k, smooth((Math.abs(t.x - x) - 10) / 16)), 1); // sand has blown clear of the spots where trees caught
    l.skin = (x, y) => l.water[x] ? [["Sand", 5], ["Dirt", 5]] : y > 330 && x < b + 30 ? [["Black earth", 6], ["Dirt", 12]] : y > 280 ? [["Sand", 7 * bare(x)], ["Dirt", 18 - 7 * bare(x)]] : [["Sand", 2 * bare(x)], ["Dirt", 20 - 2 * bare(x)]];
    l.trees.push({ x: l.from(18, 40), kind: "Japanese black pine" }, { x: l.from(92, 104), kind: "Juniper" }, { x: 156, kind: "Chinese elm" }, { x: 624, kind: "Juniper" }, { x: b + 18, kind: "Alder" }, { x: m - 8, kind: "Japanese black pine" }, { x: m + 8, y: 262, kind: "Juniper" }, { x: 212, y: 292, kind: "Chinese elm" });
    l.group(50, [7, 5], .9, "Sandstone"); l.stones.push({ x: a + 30, y: level + 2, angle: j(.4), w: 11, h: 8, of: "Sandstone" }); l.flip = l.random() < .5;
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
    // A cliff of basalt stands over the first pool. The far shore climbs in columns, broken off at every height.
    l.crag([[-9, top], [84, top - 4], [94, top + 8], [118, top + 10], [128, first - 40], [edge + 8, first - 34], [edge + 12, first + 20], [edge + 14, 400]], 0, 2); const q = 500 + j();
    const columns = (x0: number, x1: number, y0: number, y1: number) => { const line: Point[] = [[x0, HEIGHT]]; for (let x = x0, k = 0; x < x1;) { const w = this_(11, 19), y = y0 + (y1 - y0) * smooth((x - x0) / (x1 - x0)) + (k++ % 3 - 1) * l.from(6, 15); line.push([x, y], [x + w - .5, y + l.from(-2, 2)]); x += w; } line.push([649, line[line.length - 1][1]]); l.crag(line, 0, .6); }, this_ = (a: number, b: number) => Math.round(l.from(a, b));
    columns(588, 636, 196, 146); columns(560, 626, 300, 214); columns(538, 640, 356, 296);
    // A low island, in the same line.
    l.draw([[q - 60, level + 34, 22], [q - 26, level + 17, 25], [q + 4, level + 12, 25], [q + 34, level + 22, 21], [q + 58, level + 36, 18]]);
    // The water comes out at the foot of the cliff. Under the terraces lies a tube that lava once ran through, shut in now, with warm water in it.
    l.carve([[edge - 8, first - 10], [edge + 4, first - 13], [edge + 18, first - 11], [edge + 18, first - 1], [edge + 2, first - 1], [edge - 7, first - 3]]);
    const tube = l.sweep([[330, level - 14, 6], [296, level - 18, 12], [240, level - 30, 21], [174, level - 48, 32], [108, level - 60, 36], [60, level - 80, 23], [44, level - 104, 12]]); l.lakes.push({ a: 40, b: 336, y: level - 22, deep: 30 });
    l.dams(pools, k => pools[k + 1]?.y ?? pools[3].y + 14, "Basalt");
    l.springs.push({ x: edge - 4, y: first - 5, side: 1, rate: 46, warm: 44 }, { x: 80, y: Math.round(tube.floor[80]) - 6, side: 1, rate: 8, warm: 44 }); l.warm = { a: 0, b: 398, heat: 40 }; l.drains.push({ x: 462, sill: level }, { x: 200, sill: level - 22 });
    l.skin = (x, y) => y > first - 30 && x < 440 ? y > pools[3].y + 10 ? [["Black sand", 4]] : [] : [["Black earth", 7], ["Dirt", 17]];
    l.trees.push({ x: l.from(16, 28), kind: "Japanese black pine" }, { x: l.from(56, 70), kind: "Japanese maple" }, { x: 112, kind: "Juniper" }, { x: q, kind: "Japanese black pine" }, { x: 630, kind: "Cherry blossom" }, { x: 600, kind: "Juniper" }, { x: 634, y: 260, kind: "Hornbeam" });
    l.group(438, [9, 6, 4], .9, "Basalt"); l.stones.push({ x: 540, y: level + 1, angle: .1, w: 10, h: 8, of: "Basalt" }); l.flip = l.random() < .5;
}

/** Long tapering slabs of chalk leaning one on another, and a pale ridge that sweeps up across them from the water. Blocks across the pond answer it. After the Dragon Pine. */
function downs(l: Land) {
    const low = l.line([[180, 2.4], [80, 1]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(354, 359)), a = 178, b = 292, B = 420; l.rock = "Chalk";
    l.path([[0, level - 34], [60, level - 22], [110, level - 10], [a - 8, level - 6], [b + 8, level - 5], [420, level - 12], [639, level - 40]], low, 6); l.pool(a, b, level, l.from(18, 23), 3);
    l.boulder([[500, B], [524, 260], [534, 206], [566, 178 + j()], [606, 168], [660, 172], [660, B]], "dry", { turn: .1 });
    l.boulder([[378, B], [384, 250], [394, 168], [414, 120 + j(), 1], [440, 98 + j()], [476, 104, 1], [490, 140], [500, 220], [530, B]], "dry", { turn: .08 });
    l.boulder([[484, B], [486, 210], [494, 158, 1], [510, 144 + j(3), 1], [534, 152, 1], [542, 196], [560, B]], "dry", { sheet: .05, turn: -.12, dark: 14 });
    l.boulder([[308, B], [318, 344], [326, 282], [346, 214], [368, 176 + j(), 1], [392, 168 + j()], [414, 196], [428, 258], [452, B]], "dry", { turn: .2 });
    l.tuck(452, 262, [22, 26, 18, 24, 20], "dry");
    l.boulder([[330, B], [366, 368], [408, 322], [444, 268], [474, 232 + j()], [500, 224], [528, 244, 1], [552, 292], [592, 322], [660, 344], [660, B]], "dry", { turn: .5, cap: 9 });
    l.boulder([[430, B], [470, 384], [520, 352], [574, 326 + j(), 1], [612, 330], [660, 352], [660, B]], "dry", { sheet: .34, turn: .95, dark: 8 });
    l.boulder([[288, B], [298, 366], [308, 340 + j(3), 1], [330, 332], [352, 346, 1], [372, 376], [400, B]], "dry", { sheet: -.12, turn: -.3, cap: 6, dark: 12 });
    l.boulder([[44, B], [58, 330], [66, 270 + j()], [84, 240 + j(), 1], [104, 232], [124, 250, 1], [130, 300], [146, B]], "dry", { turn: .16 });
    l.boulder([[100, B], [112, 344], [122, 304 + j(3), 1], [146, 298], [158, 316, 1], [162, 350], [176, B]], "dry", { sheet: -.06, turn: -.14, dark: 14 }); l.boulder([[14, B], [34, 350], [56, 322, 1], [82, 326], [98, 354], [116, B]], "dry", { turn: .5, cap: 6 });
    l.springs.push({ x: a + 6, y: level - 2, side: 1, rate: 6 }); l.drains.push({ x: b - 12, sill: level });
    l.skin = (x, y) => l.water[x] && y > level ? [["Clay", 3], ["Pebbles", 2]] : [["Black earth", 4], ["Dirt", 10]];
    l.trees.push({ x: 622, kind: "Beech" }, { x: 580, kind: "Beech" }, { x: 448, kind: "Hawthorn" }, { x: 388, kind: "Juniper" }, { x: 98, kind: "Juniper" }, { x: 20, kind: "Hawthorn" }, { x: 516, kind: "Mountain pine" }, { x: 146, kind: "Rowan" }, { x: 334, kind: "Juniper" });
    l.stones.push({ x: a + 48, y: level + 5, angle: j(.3), w: 11, h: 8, of: "Chalk" }); l.flip = l.random() < .5;
}

/** A granite shore: a great arch from the cliff into the sea, pools in the rock at every height of the tide, and a stack. */
function shore(l: Land) {
    const low = l.line([[150, 2], [60, 1]]), j = (n = 5) => Math.round(l.from(-n, n)), mid = 324, range = 15, high = mid - range, out = mid + range, top = l.from(112, 122); l.rock = "Granite";
    const pools = [{ a: 168, b: 214 + j(), y: high + 4 }, { a: 228 + j(4), b: 284 + j(), y: high + 11 }, { a: 300 + j(4), b: 372 + j(), y: high + 19 }];
    l.path([[0, high - 12], [120, high - 9], [160, high - 4], [380, high + 24], [404, out + 4], [426, 358], [470, 362], [639, 364]], low, 3);
    pools.forEach((p, k) => { l.pool(p.a, p.b, p.y, 13 + k * 3, 9); for (let x = p.b + 7; x < (pools[k + 1]?.a ?? 392) - 3; x++) l.top[x] = p.y + 1; });
    for (let x = 388; x < WIDTH; x++) if (l.top[x] > out) l.water[x] = out;
    l.draw([[-50, 330, 140], [-6, 216, 88], [50, top + 42, 48], [120, top + 14, 27], [206, top, 15], [292, top + 12, 11], [366, top + 50, 11], [420, top + 112, 14], [450, 296, 21], [464, 360, 33], [468, 430, 46]]);
    l.draw([[-60, 460, 150], [10, 350, 84], [62, 312, 40], [106, 316, 24], [140, 340, 22]]);
    // The stack stands alone, a broad one with turf on it.
    const n = 556 + j(4); l.draw([[n - 2, 440, 44], [n, 350, 29], [n + 4, 280, 23], [n + 8, 226, 20]]);
    l.sea = { mid, range, a: 392, b: 638, side: 1 };
    l.skin = (x, y) => y > out + 8 ? [["Sand", 3]] : y > high - 8 ? l.water[x] ? [["Pebbles", 1]] : [] : [["Black earth", 5], ["Dirt", 13]];
    l.trees.push({ x: 20, kind: "Mountain pine" }, { x: l.from(62, 76), kind: "Japanese black pine" }, { x: l.from(132, 146), kind: "Hawthorn" }, { x: l.from(230, 250), kind: "Juniper" }, { x: n + 8, kind: "Mountain pine" }, { x: 84, y: 270, kind: "Rowan" });
    l.group(400, [8, 6], .9, "Granite"); l.stones.push({ x: 424, y: 350, angle: .2, w: 11, h: 8, of: "Granite" }); l.tint = [.03, .07, .62, .24]; l.flip = l.random() < .5;
}

/** Level distance: long low banks of wind-blown dust that fold down to a wide shallow lake, higher on one side and answered on the other. It has no way out but the air. After Ni Zan. */
function steppe(l: Land) {
    const low = l.line([[210, 2.6], [90, 1.1]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(356, 361)), a = 296, b = 444, B = 420; l.rock = "Loess rock";
    l.path([[0, level - 30], [160, level - 12], [a - 10, level - 6], [b + 10, level - 5], [520, level - 24], [639, level - 40]], low, 6); l.pool(a, b, level, l.from(11, 14), 3);
    l.boulder([[-20, B], [-20, 188], [24, 164 + j()], [74, 152 + j()], [112, 166, 1], [126, 206], [158, 244], [186, B]], "belt", { cap: 12 });
    l.boulder([[60, B], [84, 280], [108, 232, 1], [150, 214 + j()], [188, 222, 1], [200, 256], [222, 292], [248, B]], "belt", { turn: -.24, cap: 9 });
    l.boulder([[-20, B], [-20, 262], [28, 236 + j()], [72, 242, 1], [88, 276], [124, 312], [150, B]], "belt", { sheet: -.03, turn: -.35, cap: 10 });
    l.boulder([[120, B], [150, 338], [178, 296 + j(), 1], [220, 286], [250, 300, 1], [262, 330], [284, 352], [298, B]], "belt", { sheet: .08, turn: -.2, cap: 8 });
    l.boulder([[-20, B], [-20, 336], [50, 312 + j(3)], [120, 318, 1], [150, 340], [212, 354], [250, B]], "belt", { sheet: .05, turn: -.7, cap: 9 });
    l.boulder([[484, B], [500, 330], [520, 282, 1], [560, 256 + j()], [612, 240 + j()], [660, 236], [660, B]], "belt", { turn: .2, cap: 12 });
    l.boulder([[446, B], [462, 352], [482, 322 + j(3), 1], [524, 310], [556, 320, 1], [576, 350], [612, B]], "belt", { sheet: -.05, turn: .3, cap: 8 }); l.boulder([[556, B], [580, 348], [612, 316, 1], [660, 306], [660, B]], "belt", { turn: .5, cap: 9 });
    l.skin = (x, y) => l.water[x] && y > level ? [["Clay", 4], ["Sand", 2]] : [["Black earth", 11], ["Loess", 5]];
    l.trees.push({ x: 60, kind: "Chinese elm" }, { x: l.from(92, 104), kind: "Dwarf almond" }, { x: 164, kind: "Chinese elm" }, { x: 228, kind: "Dwarf almond" }, { x: 596, kind: "Chinese elm" }, { x: 632, kind: "Hawthorn" }, { x: 552, kind: "Dwarf almond" }, { x: 512, kind: "Dwarf almond" }, { x: 40, y: 200, kind: "Dwarf almond" }, { x: 24, kind: "Dwarf almond" });
    l.stones.push({ x: 362, y: level + 3, angle: j(.3), w: 9, h: 6, of: "Sandstone" }); l.tint = [.1, .1, .6, .24]; l.flip = l.random() < .5;
}

/** Everything stands in one corner. A crown of upright rocks sits on a shoulder that slides down to a blunt nose; a great tilted block leans on it, and a flat one juts out over the bog. The rest is empty but for a low outcrop, far across. After Xia Gui. */
function moor(l: Land) {
    const low = l.line([[140, 2.2], [60, 1.2]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(350, 355)), B = 420; l.rock = "Granite";
    l.path([[0, 330], [200, level - 12], [260, level - 9], [520, level - 9], [580, level - 20], [639, level - 30]], low, 6);
    const pools = [{ a: 284, b: 326, d: 16 }, { a: 360, b: 420, d: 21 }, { a: 454, b: 494, d: 14 }].map(p => ({ a: Math.round(p.a + j(4)), b: Math.round(p.b + j(4)), d: p.d }));
    // The crown: one leans away, one stands, one leans out.
    l.boulder([[-20, B], [-20, 110], [-6, 76 + j(), 1], [14, 66], [30, 84, 1], [34, 140], [44, B]], "axe", { turn: -.16 }); l.boulder([[84, B], [90, 160], [98, 118 + j(), 1], [118, 108], [130, 128, 1], [138, 180], [160, B]], "axe", { turn: .1, dark: 12 });
    l.boulder([[22, B], [28, 130], [38, 78], [54, 44 + j(), 1], [74, 36 + j()], [94, 60, 1], [102, 100], [98, 150], [116, B]], "axe", { sheet: .07, turn: .14 });
    // The shoulder, and its nose.
    l.boulder([[-20, B], [-20, 178], [22, 166], [62, 156 + j()], [104, 172], [150, 206], [190, 222 + j()], [218, 212, 1], [236, 236, 1], [234, 276], [246, 330], [262, B]], "axe", { turn: -.5, cap: 7 });
    l.tuck(98, 300, [22, 18, 26, 16], "axe");
    l.boulder([[60, B], [84, 350], [120, 294], [160, 254 + j()], [194, 238, 1], [214, 254, 1], [206, 290], [186, 340], [176, B]], "axe", { sheet: -.62, turn: .62, cap: 8 });
    l.boulder([[-20, B], [-20, 262], [10, 240 + j()], [40, 250, 1], [62, 292], [92, 330], [120, B]], "axe", { turn: -.42 });
    l.boulder([[-20, B], [-20, 330], [40, 312 + j(3)], [110, 318], [156, 310, 1], [186, 322], [212, 330, 1], [216, 354], [234, B]], "axe", { sheet: -.04, turn: -.08, cap: 15 }); l.boulder([[176, B], [182, 352], [190, 334, 1], [222, 328], [240, 342, 1], [246, 366], [262, B]], "axe", { turn: .22, dark: 22 });
    // The answer.
    l.boulder([[560, B], [576, 340], [598, 292 + j(), 1], [622, 276], [660, 284], [660, B]], "axe", { sheet: .06, turn: .34, cap: 7 }); l.boulder([[522, B], [534, 362], [550, 330 + j(3), 1], [580, 322], [602, 340, 1], [618, 370], [632, B]], "axe", { sheet: -.2, turn: -.36, cap: 6, dark: 10 });
    for (const p of pools) l.shape(null, (x, y) => { const u = (x - p.a) / (p.b - p.a); return u > 0 && u < 1 && y >= level - 26 && y < level + p.d * Math.sin(Math.PI * u) ** .6; }, ["Granite"]);
    for (const p of pools) { for (let x = p.a; x <= p.b; x++) l.water[x] = level; l.springs.push({ x: p.a + 6, y: level - 2, side: 1, rate: 14 }); l.drains.push({ x: p.b - 10, sill: level }); }
    l.skin = (x, y) => l.water[x] && y > level ? [["Peat", 5]] : y > 330 && x > 262 ? [["Peat", 20]] : [["Peat", 11], ["Sand", 2]];
    l.trees.push({ x: 72, kind: "Mountain pine" }, { x: 208, kind: "Mountain pine" }, { x: 12, kind: "Rowan" }, { x: 158, kind: "Silver birch" }, { x: 342, kind: "Silver birch" }, { x: 618, kind: "Rowan" }, { x: 438, kind: "Silver birch" }, { x: 96, y: 280, kind: "Rowan" });
    l.stones.push({ x: 390, y: level + 8, angle: j(.3), w: 12, h: 8, of: "Granite" }); l.tint = [1.5, .02, .5, .3]; l.flip = l.random() < .5;
}

/** A host and its guests. The great peak leans a little, and fold after fold of it comes forward and spreads at the foot; a lower peak bows to it across the gap where the water falls. After Qu Ding and Fan Kuan. */
function mountain(l: Land) {
    const low = l.line([[150, 2.2], [70, 1.1]]), j = (n = 6) => l.from(-n, n), level = Math.round(l.from(362, 367)), a = 372, b = 446, h = Math.round(192 + j(5)), B = 420; l.rock = "Limestone";
    l.path([[0, 330], [240, 350], [a - 8, level - 6], [b + 8, level - 6], [639, level - 26]], low, 3); l.pool(a, b, level, 17, 3);
    l.boulder([[-20, B], [-20, 210], [4, 162 + j()], [26, 134 + j()], [46, 146, 1], [58, 206], [78, 280], [112, B]], "rain", { turn: -.12, dark: 10 });
    l.boulder([[24, B], [62, 336], [88, 252], [96, 182], [118, 132 + j(), 1], [160, 106], [190, 62 + j(), 1], [222, 46 + j()], [254, 56, 1], [264, 110], [272, 186], [292, 264], [326, B]], "rain", { turn: .12 });
    l.boulder([[256, B], [268, 320], [276, 232], [290, h + 4, 1], [318, h], [344, h, 1], [352, h + 34], [354, 300], [364, B]], "rain", { sheet: .03, dark: 6 });
    l.boulder([[60, B], [92, 336], [108, 246], [132, 184], [168, 148 + j()], [200, 142, 1], [222, 182], [234, 262], [258, 334], [292, B]], "rain", { sheet: -.1, turn: -.1 });
    l.tuck(206, 268, [16, 22, 18, 24], "rain");
    l.boulder([[96, B], [126, 356], [146, 286], [176, 242 + j()], [202, 232], [222, 268], [240, 330], [276, B]], "rain", { turn: .22 }); l.boulder([[-20, B], [-20, 286], [18, 252 + j()], [50, 262, 1], [74, 306], [104, 350], [140, B]], "rain", { turn: -.5 });
    l.boulder([[454, B], [462, 334], [474, 262], [496, 206], [518, 176 + j(), 1], [546, 170], [562, 196, 1], [576, 238], [612, 268], [660, 284], [660, B]], "rain", { turn: -.16 });
    l.boulder([[476, B], [498, 346], [520, 300, 1], [548, 268 + j(), 1], [578, 276], [606, 316, 1], [660, 334], [660, B]], "rain", { sheet: .28, turn: .3 });
    l.tuck(286, 344, [20, 14, 24], "rain"); l.boulder([[-20, B], [-20, 352], [30, 344 + j(3), 1], [92, 338], [116, 350, 1], [134, 346, 1], [176, 356, 1], [188, 384], [206, B]], "rain", { sheet: -.05, turn: -.2, cap: 12 });
    l.boulder([[172, B], [186, 388], [214, 366, 1], [258, 372], [290, 356 + j(3), 1], [330, 352], [352, 360, 1], [358, 380], [368, B]], "rain", { sheet: .09, turn: .5, cap: 9, dark: 8 }); l.boulder([[450, B], [456, 366], [466, 348 + j(3), 1], [512, 344], [530, 358, 1], [570, 364, 1], [586, 390], [606, B]], "rain", { sheet: -.08, turn: -.3, cap: 9 });
    // The fall runs off a bare shelf.
    l.shape(null, (x, y) => x > 300 && x < 366 && y < h + (x - 300) * .05 && y > h - 24, ["Limestone"]);
    l.springs.push({ x: 320, y: h - 2, side: 1, rate: 34 }); l.drains.push({ x: b - 10, sill: level });
    l.skin = (x, y) => l.water[x] && y > level - 2 ? [["Pebbles", 2]] : x > 292 && x < 368 && y < 336 ? [] : Math.sin(x / 11) + Math.sin(x / 4.3) > 1.2 ? [["Gravel", 3], ["Dirt", 9]] : [["Black earth", 3], ["Dirt", 11]];
    l.trees.push({ x: 220, kind: "Mountain pine" }, { x: 150, kind: "Mountain pine" }, { x: 30, kind: "Mountain pine" }, { x: 544, kind: "Mountain pine" }, { x: 600, kind: "Larch" }, { x: 632, kind: "Larch" }, { x: 188, y: 160, kind: "Rowan" }, { x: 26, y: 262, kind: "Larch" }, { x: 502, y: 320, kind: "Rowan" }, { x: 300, y: 320, kind: "Rowan" });
    l.stones.push({ x: a + 48, y: level + 6, angle: j(.3), w: 11, h: 8, of: "Limestone" }); l.flip = l.random() < .5;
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
    // Off to the side, a rock with a hollow in it that holds water, and over that a tube of bamboo that fills from a pipe, tips, empties, and knocks on the rock as it falls back.
    const mid = Math.round(at(.85)), to = (e: number) => mid + s * e, y = Math.round(l.top[mid]), foot = y + l.soil[mid] + 30;
    l.each(x => { const e = Math.abs(x - mid); if (e < 40) l.top[x] += (y - l.top[x]) * smooth((40 - e) / 14); });
    l.basin = (x, Y) => { const e = (x + .5 - mid) * s, v = Y - y; if (v >= 0 && e > -23 - v * .12 && e < 24 + v * .2 && Y < foot) return e > -5 && e < 15 && v < 8 ? v ? "Water" : null : "Slate"; return e > -20 && e < -12 && v >= -4 && v < 0 ? "Slate" : undefined; };
    l.springs.push({ x: to(22), y: y - 28, side: -s, rate: 6 }); l.drains.push({ x: to(5), sill: y + 1 });
    l.works.push({ kind: "tube", x: to(-8), y: y - 12, foot: y + 4, side: s, spring: 0 }, { kind: "pipe", x: to(18), y: 0, foot: y + 3, side: -s, spring: 0 });
}

/** Flat ground and nothing else. */
function empty(l: Land) { l.each(x => { l.top[x] = HEIGHT - 60; l.soil[x] = 44; }); }

export const worlds: Record<string, { name: string; lay(l: Land): void; /** Whether seed lies on it to start with. */ sown: boolean; }> = {
    meadow: { name: "Pond and meadow", lay: meadow, sown: true },
    forest: { name: "Forest ravine", lay: forest, sown: true },
    gorge: { name: "Limestone gorge", lay: gorge, sown: true },
    canyon: { name: "Sandstone canyon", lay: canyon, sown: true },
    springs: { name: "Hot springs", lay: springs, sown: true },
    downs: { name: "Chalk downs", lay: downs, sown: true },
    shore: { name: "Rock pools", lay: shore, sown: true },
    steppe: { name: "Steppe", lay: steppe, sown: true },
    moor: { name: "Moor and bog", lay: moor, sown: true },
    mountain: { name: "Mountain", lay: mountain, sown: true },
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
    // Beds of the ground itself follow its lie.
    const even = blur(l.top, 22); for (let x = 0; x < WIDTH; x++) for (let y = 0; y < HEIGHT; y++) { const c = y * WIDTH + x; if (!l.fold[c]) { l.fold[c] = 1; l.lie[c * 2] = 4 * x; l.lie[c * 2 + 1] = 4 * (y - even[x] * .8); l.wash[c] = wash(y - even[x]) * .6; } }
    for (const s of l.shapes) { const to = id(s.material), only = s.only?.map(id), [x0, y0, x1, y1] = s.box ?? [0, 0, WIDTH, HEIGHT]; for (let y = Math.max(0, Math.floor(y0)); y < Math.min(HEIGHT, y1); y++) for (let x = Math.max(0, Math.floor(x0)); x < Math.min(WIDTH, x1); x++) { const c = y * WIDTH + x; if ((only ? only.includes(map[c]) : map[c] !== 0) && s.in(x, y)) map[c] = to; } }
    // Where a hollow meets a face the edge is worn round. Pools keep their rims.
    const solid = new Float32Array(WIDTH * HEIGHT), tmp = new Float32Array(WIDTH * HEIGHT), R = 1; for (let c = 0; c < solid.length; c++) solid[c] = map[c] ? 1 : 0;
    for (let k = 0; k < 2; k++) { for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { let t = 0; for (let e = -R; e <= R; e++) t += solid[y * WIDTH + Math.max(0, Math.min(WIDTH - 1, x + e))]; tmp[y * WIDTH + x] = t / (2 * R + 1); } for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { let t = 0; for (let e = -R; e <= R; e++) t += tmp[Math.max(0, Math.min(HEIGHT - 1, y + e)) * WIDTH + x]; solid[y * WIDTH + x] = t / (2 * R + 1); } }
    const rims = new Uint8Array(WIDTH * HEIGHT); for (let x = 0; x < WIDTH; x++) if (l.water[x]) for (let X = Math.max(0, x - 16); X <= Math.min(WIDTH - 1, x + 16); X++) for (let y = Math.max(0, l.water[x] - 8 | 0); y < Math.min(HEIGHT, l.water[x] + 26); y++) rims[y * WIDTH + X] = 1;
    for (let y = HEIGHT - 1; y >= 0; y--) for (let x = 0; x < WIDTH; x++) { const c = y * WIDTH + x; if (rims[c]) continue; if (map[c] && solid[c] < (l.hewn ? .42 : .5)) map[c] = 0; else if (!l.hewn && !map[c] && solid[c] > .5) map[c] = map[c + WIDTH] || rock; }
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
            const far = sum / n; let under = 0; while (under < 60 && y + under < HEIGHT - 1 && map[(y + under) * WIDTH + x]) under++; let left = under - 5, Y = y; const lies = l.skin(x, y), k = Math.min(1, (1 + far * 1.15) / Math.max(1, lies.reduce((t, q) => t + q[1], 0)));
            for (const [m, deep] of lies) for (let n = Math.round(deep * k); n > 0 && left > 0 && Y < HEIGHT - 2; n--, left--) map[Y++ * WIDTH + x] = id(m);
        }
    }
    for (let x = 0; x < WIDTH; x++) { let y = 0; while (y < HEIGHT - 1 && (!map[y * WIDTH + x] || map[y * WIDTH + x] === water)) y++; l.settle(x, y); }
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
    if (l.basin) for (let y = 0; y < HEIGHT; y++) for (let x = 0; x < WIDTH; x++) { const m = l.basin(x, y); if (m !== undefined && map[y * WIDTH + x] !== Rock) map[y * WIDTH + x] = m ? byName(m).id : 0; }
}
/** Turns a world round, so that it faces the other way. */
function turn(l: Land, map: Uint8Array) {
    for (let y = 0; y < HEIGHT; y++) for (const m of [map, l.sky]) m.subarray(y * WIDTH, (y + 1) * WIDTH).reverse();
    for (let y = 0; y < HEIGHT; y++) { for (const m of [l.fold, l.wash]) m.subarray(y * WIDTH, (y + 1) * WIDTH).reverse(); const row = new Int32Array(l.lie.buffer, y * WIDTH * 4, WIDTH); row.reverse(); }
    for (const a of [l.top, l.soil, l.sand, l.gravel, l.water]) a.reverse();
    for (const o of [...l.stones, ...l.logs]) { o.x = WIDTH - o.x; o.angle = -o.angle; }
    for (const o of l.trees) o.x = WIDTH - 1 - o.x;
    for (const o of l.springs) { o.x = WIDTH - 1 - o.x; o.side = -o.side; }
    for (const o of l.works) { o.x = WIDTH - o.x; o.side = -o.side; }
    if (l.warm) l.warm = { a: WIDTH - l.warm.b, b: WIDTH - l.warm.a, heat: l.warm.heat };
    for (const o of l.drains) o.x = WIDTH - 1 - o.x;
    if (l.sea) l.sea = { ...l.sea, a: WIDTH - l.sea.b, b: WIDTH - l.sea.a, side: -l.sea.side };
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
    if (l.basin) for (let k = l.seeds.length - 1; k >= 0; k--) if (l.basin(l.seeds[k] % WIDTH, (l.seeds[k] / WIDTH | 0) + 1) !== undefined) l.seeds.splice(k, 1);
    // Logs lie on it, along its slope, on the most level ground there is close by.
    for (const g of l.logs) {
        let best = 1e9, at = g.x; for (let e = -110; e <= 110; e += 2) { const x = g.x + e, far = g.length / 2 + 2; if (x < far + 4 || x > WIDTH - far - 4 || l.water[Math.round(x)]) continue; let bend = Math.abs(l.height(x - far) - l.height(x + far)) * .7 + Math.abs(e) * .1; const mid = (l.height(x - far) + l.height(x + far)) / 2; for (let q = -1; q <= 1; q += .2) bend += Math.abs(l.height(x + q * far) - mid - (l.height(x + far) - l.height(x - far)) / 2 * q) * .9; for (const o of l.stones) if (Math.abs(o.x - x) < o.w + far) bend += 40; for (const t of l.trees) if (Math.abs(t.x - x) < far + 4) bend += 25; if (bend < best) { best = bend; at = x; } } g.x = at; const half = g.length / 2, a = l.crest(g.x - half * .7, 5), e = l.crest(g.x + half * .7, 5); g.angle = Math.atan2(e - a, half * 1.4); g.y = Math.min((a + e) / 2, l.crest(g.x, 6)) - 5;
    }
    for (const t of l.trees) { t.x = Math.round(Math.max(6, Math.min(WIDTH - 7, t.x))); if (!trees.some(k => k.name === t.kind)) throw Error(t.kind); }
    return l;
}
