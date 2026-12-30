/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// What the page and the engine say to each other.

export type Tool = "hand" | "pour" | "remove" | "prune" | "wire" | "strip";

export type ToEngine =
    | { type: "start"; canvas: OffscreenCanvas | HTMLCanvasElement; core: string; scale: number; seed: number; world: string; calm: boolean; }
    | { type: "pointer"; x: number; y: number; down: boolean; inside: boolean; }
    | { type: "tool"; tool: Tool; material: number; size: number; upright: boolean; }
    | { type: "turn"; angle: number; }
    | { type: "scale"; scale: number; }
    | { type: "run"; running: boolean; }
    | { type: "calm"; calm: boolean; }
    | { type: "weather"; on: boolean; }
    | { type: "days"; on: boolean; }
    | { type: "world"; world: string; seed: number; }
    | { type: "stats"; on: boolean; }
    | { type: "stop"; };

export interface Stats {
    /** Time to work out one step, and to draw one frame, in ms: typical and slowest 5%. */
    step: number;
    step95: number;
    draw: number;
    /** Frames shown in the last second. */
    fps: number;
    grains: number;
    awake: number;
    drops: number;
    solids: number;
    /** Matter unaccounted for, in px. Always 0 unless something is wrong. */
    lost: number;
}

export type FromEngine =
    | { type: "ready"; }
    | { type: "failed"; why: string; }
    | { type: "cursor"; over: number; holding: number; }
    | { type: "stats"; stats: Stats; };
