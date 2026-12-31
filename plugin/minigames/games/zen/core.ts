/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Loads the compiled physics core and gives its calls names and types.

import { type Home, HOMES, kindNumbers, trees, wild, wildNumbers } from "./life";
import { byName, materials, numbers } from "./materials";
import type { Tool } from "./protocol";
import { CLEAR, HEIGHT, type Land, paintWorld, type Tint, WIDTH } from "./worlds";
import { paintDistance } from "./worlds/distance";

interface Exports {
    memory: WebAssembly.Memory;
    _initialize?(): void;
    set_seed(seed: number): void;
    set_mat(m: number, p: number, v: number): void;
    map_ptr(): number;
    world_load(): void;
    world_step(): void;
    world_stat(k: number): number;
    amount(m: number): number;
    count_poured(m: number): number;
    count_removed(m: number): number;
    render(): void;
    image_ptr(): number;
    liquid_ptr(): number;
    path_ptr(): number;
    tone_ptr(): number;
    froth_ptr(): number;
    froth_draw(): number;
    ripple_ptr(): number;
    ripple_draw(): number;
    sea_set(mid: number, range: number, a: number, b: number, side: number): void;
    sea_level(): number;
    wild_home(bit: number): void;
    sun_ptr(): number;
    sun_get(k: number): number;
    mist_draw(): number;
    warm_stat(k: number): number;
    sun_hold(on: number): void;
    air_weather(on: number): void;
    air_breeze(on: number): void;
    mist_ptr(): number;
    puffs_draw(): number;
    puffs_ptr(): number;
    sky_step(): void;
    sky_get(k: number): number;
    ice_draw(): number;
    ice_ptr(): number;
    rain_draw(): number;
    rain_ptr(): number;
    hand_set(x: number, y: number, down: number, inside: number): void;
    hand_tool(tool: number, m: number, size: number): void;
    hand_turn(angle: number): void;
    set_kind(k: number, p: number, v: number): void;
    set_wild(k: number, p: number, v: number): void;
    plant_stat(k: number): number;
    hand_holding(): number;
    hand_over(): number;
    liquid_speed(): number;
    shears_at(k: number): number;
    tip_at(q: number, k: number): number;
    place_log(x: number, y: number, a: number, len: number, m: number): number;
    place_seed(x: number, y: number, kind: number): number;
    spring_add(x: number, y: number, side: number, rate: number, warm: number): void;
    water_warm(a: number, b: number, heat: number): void;
    drain_add(x: number, sill: number): void;
    /** What water works. Each turns about x, y on a post down to `foot`, facing one side. */
    place_wheel(x: number, y: number, foot: number, side: number): number;
    place_tipper(x: number, y: number, foot: number, side: number): number;
    /** A pipe that the water of a spring comes up through. */
    place_pipe(x: number, foot: number, side: number, spring: number): number;
    /** Which pixels have sky behind them even under rock. The rest of the dark is caves. */
    sky_ptr(): number;
    /** Which fold of rock each pixel is in, and how far along and across it, in quarters of a pixel. */
    fold_ptr(): number;
    backdrop(material: number): void;
    far_kind(k: number): void;
    far_row(near: number, seeds: number, seed: number): void;
    far_tops(): number;
    far_soil(): number;
    far_show(): number;
    far_cover(): number;
    far_ptr(): number;
    far_mist(): number;
    far_draw(): number;
    far_get(k: number): number;
    lie_ptr(): number;
    /** How much paler or darker each pixel of rock is drawn. */
    wash_ptr(): number;
    firm_at(x: number, y: number): number;
    soil_at(x: number, y: number): number;
    place_block(x: number, y: number, a: number, hw: number, hh: number, m: number): number;
}

/** Unpacks the core from the generated file: base64 of gzip. */
export async function unpack(packed: string) {
    const bytes = Uint8Array.from(atob(packed), c => c.charCodeAt(0));
    const wasm = await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer();
    return WebAssembly.compile(wasm);
}

/** How many pixels across a box of air is. */
/** Rows of the map of ripples: where the surface is, its tilt and its height, a spare one, and the light at 30 depths. */
export const WAVE_ROWS = 34;
export const AIR = 4;
const PUFFS = 2400, DROPS = 1600, STRANDS = 90 * 26;

const TOOLS: Record<Tool, number> = { hand: 0, pour: 1, remove: 2, prune: 3, wire: 4, strip: 5 };

export class Core {
    readonly x: Exports;
    private views?: { buffer: ArrayBuffer; image: Uint8Array; liquid: Uint8Array; path: Uint8Array; tone: Uint8Array; froth: Uint8Array; waves: Uint8Array; sun: Uint8Array; air: Uint8Array; puffs: Float32Array; rain: Float32Array; ice: Float32Array; };

    constructor(module: WebAssembly.Module) {
        // Box2D's library code mentions files and never uses them.
        const imports: Record<string, Record<string, () => number>> = {};
        for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ??= {})[i.name] = () => 0;
        this.x = new WebAssembly.Instance(module, imports).exports as unknown as Exports;
        this.x._initialize?.();
        for (const m of materials) numbers(m).forEach((v, p) => this.x.set_mat(m.id, p, v));
        trees.forEach((k, i) => kindNumbers(k).forEach((v, p) => this.x.set_kind(i, p, v)));
        wild.forEach((k, i) => wildNumbers(k).forEach((v, p) => this.x.set_wild(i, p, v)));
    }

    /** The look of this garden's water. */
    tint: Tint = CLEAR;
    /** What stands far behind this garden. */
    distance = new Uint8Array(WIDTH * HEIGHT * 4);

    /**
     * A new garden from a seed: the same seed gives the same one. Only the land is laid out. What grows there starts as real seeds,
     * lying where they fell, and everything after that happens while you watch.
     */
    newWorld(name: string, seed: number) {
        const { x } = this, wood = byName("Wood").id, stone = byName("Stone").id, sown = byName("Wild seed").id;
        x.set_seed(seed);
        const stroke = (l: Land) => { new Uint8Array(x.memory.buffer, x.fold_ptr(), l.fold.length).set(l.fold); new Int16Array(x.memory.buffer, x.lie_ptr(), l.lie.length).set(l.lie); new Int8Array(x.memory.buffer, x.wash_ptr(), l.wash.length).set(l.wash); };
        const map = new Uint8Array(x.memory.buffer, x.map_ptr(), WIDTH * HEIGHT), land = paintWorld(name, seed, map);
        for (const c of land.seeds) map[c] = sown;
        // What's far behind is coloured by the same rock as the garden, before the garden's own strokes are laid.
        const far = paintDistance(name, seed, land.flip, l => { stroke(l); x.backdrop(byName(l.rock).id); return new Uint8Array(x.memory.buffer, x.image_ptr(), WIDTH * HEIGHT * 4).slice(); });
        this.distance = far.picture; const id = (k: string) => trees.findIndex(t => t.name === k);
        for (const k of new Set(land.trees.map(t => id(t.kind)))) x.far_kind(k);
        far.slopes.forEach((s, r) => { new Int16Array(x.memory.buffer, x.far_tops(), WIDTH * (r + 1)).set(s.top, WIDTH * r); for (const [at, a] of [[x.far_soil(), s.soil], [x.far_show(), s.show], [x.far_cover(), s.cover]] as const) new Uint8Array(x.memory.buffer, at, WIDTH * (r + 1)).set(a, WIDTH * r); x.far_row(s.near ? 1 : 0, s.seeds, seed * 31 + 7); });
        stroke(land);
        x.world_load();
        for (const s of land.stones) x.place_block(s.x, s.y, s.angle, s.w, s.h, s.of ? byName(s.of).id : stone);
        for (const g of land.logs) x.place_log(g.x, g.y, g.angle, g.length, wood);
        for (const s of land.springs) x.spring_add(s.x, s.y, s.side, s.rate, s.warm ?? 15);
        for (const w of land.works) w.kind === "pipe" ? x.place_pipe(w.x, w.foot, w.side, w.spring) : x[w.kind === "wheel" ? "place_wheel" : "place_tipper"](w.x, w.y, w.foot, w.side);
        if (land.warm) x.water_warm(land.warm.a, land.warm.b, land.warm.heat);
        x.wild_home(HOMES.indexOf(name as Home) + 1 && 1 << HOMES.indexOf(name as Home)); this.tint = land.tint; if (land.sea) x.sea_set(land.sea.mid, land.sea.range, land.sea.a, land.sea.b, land.sea.side);
        for (const d of land.drains) x.drain_add(d.x, d.sill);
        new Uint8Array(x.memory.buffer, x.sky_ptr(), land.sky.length).set(land.sky);
        for (const t of land.trees) {
            const kind = trees.findIndex(k => k.name === t.kind);
            // The nearest place that will have it.
            for (let e = 0; e < 90; e++) { const X = t.x + (e & 1 ? -1 : 1) * (e >> 1), y = this.ground(X, t.y); if (y > 0 && x.place_seed(X, y - 1, kind)) break; }
        }
    }

    /** The first firm ground down from the sky at x that a tree could stand on, or 0 if there's water over it or none. It looks down from `from`. */
    private ground(x: number, from = 1) { if (x < 3 || x > WIDTH - 4) return 0; let y = Math.round(from); if (from > 1 && this.x.firm_at(x, y)) return 0; while (y < HEIGHT - 1 && !this.x.firm_at(x, y)) y++; return y < HEIGHT - 9 && this.x.soil_at(x, y) ? y : 0; }

    tool(tool: Tool, material: number, size: number) { this.x.hand_tool(TOOLS[tool], material, size); }

    /** Draws the world and returns the picture and the liquid map, one dot per pixel. */
    draw() {
        const { x } = this;
        x.render();
        if (this.views?.buffer !== x.memory.buffer) this.views = {
            buffer: x.memory.buffer,
            image: new Uint8Array(x.memory.buffer, x.image_ptr(), WIDTH * HEIGHT * 4),
            liquid: new Uint8Array(x.memory.buffer, x.liquid_ptr(), WIDTH * HEIGHT * 4),
            path: new Uint8Array(x.memory.buffer, x.path_ptr(), WIDTH * HEIGHT * 4),
            tone: new Uint8Array(x.memory.buffer, x.tone_ptr(), WIDTH * HEIGHT),
            froth: new Uint8Array(x.memory.buffer, x.froth_ptr(), WIDTH * HEIGHT * 4),
            waves: new Uint8Array(x.memory.buffer, x.ripple_ptr(), WIDTH * WAVE_ROWS),
            sun: new Uint8Array(x.memory.buffer, x.sun_ptr(), WIDTH * HEIGHT * 2),
            air: new Uint8Array(x.memory.buffer, x.mist_ptr(), WIDTH * HEIGHT / AIR / AIR * 4),
            puffs: new Float32Array(x.memory.buffer, x.puffs_ptr(), PUFFS * 6),
            rain: new Float32Array(x.memory.buffer, x.rain_ptr(), DROPS * 4),
            ice: new Float32Array(x.memory.buffer, x.ice_ptr(), STRANDS * 10)
        };
        return this.views;
    }

    /** Pieces of the high streaks: two ends, how far each spreads to the side, and how thick each is. */
    ice() { return this.views!.ice.subarray(0, this.x.ice_draw() * 10); }

    /** What grows far behind the garden, when it has changed: the rows that did, from `from`. And the mist that lies there, in boxes of 8 by 8 pixels. */
    far() { const { x } = this; if (!x.far_draw()) return null; const from = x.far_get(0), rows = x.far_get(1) - from + 1; return { from, rows: Math.max(rows, 0), grown: new Uint8Array(x.memory.buffer, x.far_ptr() + from * WIDTH * 4, Math.max(rows, 0) * WIDTH * 4), mist: new Uint8Array(x.memory.buffer, x.far_mist(), WIDTH * HEIGHT / 64) }; }

    /** The froth, pixel by pixel, while there is any. */
    froth() { return this.x.froth_draw() ? this.views!.froth : null; }

    /** Ripples, and the light they gather below, while there is open water. */
    waves() { return this.x.ripple_draw() ? this.views!.waves : null; }

    /** Raindrops: x, y, length and how clear to see. */
    rain() { return this.views!.rain.subarray(0, this.x.rain_draw() * 4); }

    /** The air, box by box, and the puffs its clouds are made of. */
    sky() {
        const mist = this.x.mist_draw() > 0;
        return { mist, air: this.views!.air, puffs: this.views!.puffs, count: this.x.puffs_draw() };
    }

    /** Where the sun's disc is, its colour, the light of the sky, what falls on the clouds, and how hard it rains. */
    get sun() { return [...Array.from({ length: 17 }, (_, k) => this.x.sun_get(k)), this.x.sky_get(7)]; }

    /** Matter that is neither in the world nor accounted for. */
    lost() {
        return materials.reduce((t, m) => t + Math.abs(this.x.count_poured(m.id) - this.x.count_removed(m.id) - this.x.amount(m.id)), 0);
    }

    /** Whether anything is moving, or could be. */
    get busy() { return this.x.plant_stat(0) + this.x.plant_stat(1) > 0 || this.x.world_stat(1) + this.x.world_stat(4) > 0 || this.x.world_stat(2) > 0; }
}
