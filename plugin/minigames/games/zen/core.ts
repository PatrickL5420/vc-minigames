/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Loads the compiled physics core and gives its calls names and types.

import { kindNumbers, trees, wild, wildNumbers } from "./life";
import { byName, materials, numbers } from "./materials";
import type { Tool } from "./protocol";
import { HEIGHT, paintWorld, WIDTH, worlds } from "./worlds";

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
    sun_ptr(): number;
    sun_get(k: number): number;
    mist_draw(): number;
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
    hand_tool(tool: number, m: number, size: number, upright: number): void;
    hand_turn(angle: number): void;
    set_kind(k: number, p: number, v: number): void;
    set_wild(k: number, p: number, v: number): void;
    plant_stat(k: number): number;
    hand_holding(): number;
    hand_over(): number;
    liquid_speed(): number;
    shears_at(k: number): number;
    tip_at(q: number, k: number): number;
    place_old(x: number, y: number, a: number, len: number, m: number, rot: number): number;
    place_kind(x: number, y: number, kind: number): number;
    stream_set(x: number, y: number, side: number, rate: number, to: number, sill: number): void;
    firm_at(x: number, y: number): number;
    soil_at(x: number, y: number): number;
    garden_grow(seconds: number, last: number): void;
    garden_sow(least: number, most: number): void;
    age_by(seconds: number): void;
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

    /**
     * A new garden from a seed: the same seed gives the same one. The land is laid out first, then the garden's own rules
     * raise it: trees grow, oldest first and in each other's shade, everything else is sown where it suits, stone and
     * bark weather, and it runs a moment to settle. The planting gets a second or two; growing it all in real time would take hours.
     */
    newWorld(name: string, seed: number) {
        const { x } = this, wood = byName("Wood").id, stone = byName("Stone").id;
        x.set_seed(seed);
        const land = paintWorld(name, seed, new Uint8Array(x.memory.buffer, x.map_ptr(), WIDTH * HEIGHT));
        x.world_load();
        for (const s of land.stones) x.place_block(s.x, s.y, s.angle, s.w, s.h, stone);
        for (const g of land.logs) x.place_old(g.x, g.y, g.angle, g.length, wood, g.rot);
        if (land.stream) { const { x: at, y, side, rate, to, sill } = land.stream; x.stream_set(at, y, side, rate, to, sill); }
        if (!(worlds[name] ?? worlds.valley).grown) return;
        for (let i = 0; i < 60; i++) x.world_step(); // the ground takes the weight first
        const all = [...land.trees].sort((a, b) => b.grown - a.grown);
        all.forEach((t, i) => {
            const kind = trees.findIndex(k => k.name === t.kind);
            // The nearest place that will have it.
            for (let e = 0; e < 90; e++) { const X = t.x + (e & 1 ? -1 : 1) * (e >> 1), y = this.ground(X); if (y > 0 && x.place_kind(X, y - 1, kind)) break; }
            const next = all[i + 1]?.grown ?? 0, last = Math.min(20, t.grown - next); // the leaves of the last weeks still lie there
            if (next) x.garden_grow(t.grown - next, 0); else { x.garden_grow(t.grown - last, 0); x.garden_grow(last, 1); }
        });
        x.garden_sow(10, 80);
        x.age_by(1200);
        for (let i = 0; i < 90; i++) x.world_step();
    }

    /** The first firm ground down from the sky at x that a tree could stand on, or 0 if there's water over it or none. */
    private ground(x: number) { if (x < 3 || x > WIDTH - 4) return 0; let y = 1; while (y < HEIGHT - 1 && !this.x.firm_at(x, y)) y++; return y < HEIGHT - 9 && this.x.soil_at(x, y) ? y : 0; }

    tool(tool: Tool, material: number, size: number, upright: boolean) { this.x.hand_tool(TOOLS[tool], material, size, upright ? 1 : 0); }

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
