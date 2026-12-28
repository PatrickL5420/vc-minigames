/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Materials are only numbers: how they move comes from these, not from code. To add one, give
// it the next free id and describe it. Ids are saved in worlds, so never reuse or change them.

export type Kind = "grain" | "liquid" | "rock" | "solid";

export interface Material {
    id: number;
    name: string;
    kind: Kind;
    /** Mass of one pixel, where water is 1. */
    density: number;
    /** 0 is ice, 1 is very rough: decides how steep piles get. */
    friction: number;
    /** How strongly moving water carries it. */
    drag?: number;
    /** Solids: how much a joint takes before it breaks (wood is 1). */
    strength?: number;
    /** Solids that bend: how springy, in cycles per second. Rigid without it. */
    bend?: number;
    color: [number, number, number];
    /** How different its grains look from each other, 0 to 1. */
    vary: number;
    /** Whether it's in the Pour menu. */
    pour?: boolean;
}

export const materials: Material[] = [
    { id: 1, name: "Sand", kind: "grain", density: 1.6, friction: 0.6, drag: 6, color: [214, 176, 112], vary: 0.34, pour: true },
    { id: 2, name: "Dirt", kind: "grain", density: 1.4, friction: 0.85, drag: 7, color: [112, 78, 54], vary: 0.42, pour: true },
    { id: 3, name: "Bedrock", kind: "rock", density: 2.6, friction: 0.7, color: [62, 66, 82], vary: 0.2 },
    { id: 4, name: "Water", kind: "liquid", density: 1, friction: 0, color: [58, 138, 190], vary: 0, pour: true },
    { id: 5, name: "Wood", kind: "solid", density: 0.6, friction: 0.6, strength: 1, bend: 50, color: [156, 108, 66], vary: 0.2, pour: true },
    { id: 6, name: "Stone", kind: "solid", density: 2.4, friction: 0.65, strength: 4, color: [128, 132, 146], vary: 0.2, pour: true },
];

export const byName = (name: string) => materials.find(m => m.name === name)!;

/** The numbers in the order the core expects (the P_ list in core/src/silt.h). */
export function numbers(m: Material) {
    const kind = { grain: 1, liquid: 2, rock: 3, solid: 4 }[m.kind];
    return [kind, m.density, m.friction, 0, m.drag ?? 0, m.strength ?? 0, m.bend ?? 0, ...m.color, m.vary];
}
