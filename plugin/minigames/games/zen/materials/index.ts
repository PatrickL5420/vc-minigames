/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Materials are only numbers: how they move comes from these, not from code. To add one, give
// it the next free id and describe it. Ids are saved in worlds, so never reuse or change them.

/** Where it's found in the toolbar: one list for each, in this order. The first in a list is on top to start with. */
export const groups = ["Ground", "Water", "Building", "Plants"] as const;
export type Group = typeof groups[number];
export type Kind = "grain" | "liquid" | "rock" | "solid" | "film";
/** The parts plants are made of. The core has one material for each. */
export type Life = "grass seed" | "tree seed" | "leaf" | "grass" | "moss" | "flower seed" | "petal" | "mushroom" | "frond" | "fern spore" | "water seed";

export interface Material {
    id: number;
    name: string;
    kind: Kind;
    /** Mass of one pixel, where water is 1. */
    density: number;
    /** 0 is ice, 1 is very rough: decides how steep piles get. */
    friction: number;
    /** How well its grains hold together: the speed (pixels a second) one needs to break away. */
    cohesion?: number;
    /** Speed kept when a grain bounces off another, 0 to 1. */
    bounce?: number;
    /** Room between its grains for water, for each pixel of it. None if water can't get in. */
    pores?: number;
    /** How fast water sinks through it when it's full, in centimetres an hour. */
    flow?: number;
    /** How the pull of its pores fades as they fill: van Genuchten's alpha (for each centimetre) and n.
     * Coarse, even grains have large ones and let go of water easily. */
    airEntry?: number;
    even?: number;
    /** How much friction it loses when it's full of water, 0 to 1. */
    soft?: number;
    /** Whether fast water can take it apart and carry it off as cloudiness. One material can. */
    clouds?: boolean;
    /** How strongly moving water carries it. */
    drag?: number;
    /** Solids: how much a joint takes before it breaks (wood is 1). */
    strength?: number;
    /** What it takes to crack it: energy for each pixel of crack. Solids and rock need it. */
    tough?: number;
    /** How much easier it is to split along its length than across, 0 to 1. For wood. */
    splits?: number;
    /** Solids that bend: how springy, in cycles per second. Rigid without it. */
    bend?: number;
    /** How much the air holds it up as it falls. For light, flat things. */
    air?: number;
    life?: Life;
    color: [number, number, number];
    /** Its colour once it has withered. */
    dry?: [number, number, number];
    /** How different its grains look from each other, 0 to 1. */
    vary: number;
    /** What it's called in the toolbar, if you can add it. Wood comes two ways. */
    pour?: { name: string; hint: string; group: Group; upright?: boolean; }[];
}

// Sand and dirt take water as measured sand and loam do (Carsel and Parrish 1988; `pores` is the
// water that can move, without the last film that never leaves). Gravel and litter are estimates.
export const materials: Material[] = [
    { id: 1, name: "Sand", kind: "grain", density: 1.6, friction: 0.6, cohesion: 4, bounce: 0.3, pores: 0.385, flow: 29.7, airEntry: 0.145, even: 2.68, soft: 0.1, drag: 6, color: [214, 176, 112], vary: 0.34, pour: [{ name: "Sand", group: "Ground", hint: "Hold to pour sand" }] },
    { id: 2, name: "Dirt", kind: "grain", density: 1.4, friction: 0.85, cohesion: 38, bounce: 0.08, pores: 0.352, flow: 1.04, airEntry: 0.036, even: 1.56, soft: 0.8, clouds: true, drag: 7, color: [112, 78, 54], vary: 0.42, pour: [{ name: "Dirt", group: "Ground", hint: "Hold to pour dirt" }] },
    { id: 3, name: "Bedrock", kind: "rock", density: 2.6, friction: 0.7, cohesion: 6, bounce: 0.3, drag: 3, tough: 2.2, color: [68, 71, 85], vary: 0.55 },
    { id: 4, name: "Water", kind: "liquid", density: 1, friction: 0, color: [58, 138, 190], vary: 0, pour: [{ name: "Water", group: "Water", hint: "Hold to pour water" }] },
    { id: 5, name: "Wood", kind: "solid", density: 0.6, friction: 0.6, strength: 1, bend: 50, tough: 1.6, splits: 0.3, bounce: 0.25, drag: 9, color: [156, 108, 66], vary: 1.1, pour: [{ name: "Beam", group: "Building", hint: "Drag out a piece of wood that lies level" }, { name: "Post", group: "Building", hint: "Drag out a piece of wood that stands upright, if you balance it", upright: true }] },
    { id: 6, name: "Stone", kind: "solid", density: 2.4, friction: 0.65, strength: 4, tough: 1.2, bounce: 0.35, drag: 4, color: [128, 132, 146], vary: 0.42, pour: [{ name: "Stone", group: "Building", hint: "Hold to drop stones" }] },
    { id: 7, name: "Gravel", kind: "grain", density: 1.9, friction: 0.78, cohesion: 6, bounce: 0.25, pores: 0.4, flow: 300, airEntry: 0.3, even: 3, drag: 3, color: [134, 132, 130], vary: 0.6, pour: [{ name: "Gravel", group: "Ground", hint: "Hold to pour gravel" }] },
    { id: 8, name: "Grass seed", kind: "grain", density: 0.3, friction: 1.8, cohesion: 30, bounce: 0.1, drag: 9, air: 3, life: "grass seed", color: [178, 164, 108], vary: 0.3, pour: [{ name: "Grass", group: "Plants", hint: "Sow grass. It needs damp soil and light" }] },
    { id: 9, name: "Tree seed", kind: "grain", density: 0.5, friction: 1.8, cohesion: 30, bounce: 0.15, drag: 8, life: "tree seed", color: [142, 92, 62], vary: 0.2, pour: [{ name: "Tree", group: "Plants", hint: "Plant a tree. It needs damp soil and light" }] },
    { id: 10, name: "Leaf", kind: "grain", density: 0.25, friction: 0.45, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "leaf", color: [104, 138, 74], dry: [158, 112, 62], vary: 0.85 },
    { id: 11, name: "Grass", kind: "grain", density: 0.2, friction: 0.8, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "grass", color: [112, 142, 72], dry: [182, 164, 104], vary: 0.45 },
    { id: 12, name: "Moss", kind: "film", density: 0, friction: 0, life: "moss", color: [92, 122, 58], vary: 0.5 },
    { id: 13, name: "Flower seed", kind: "grain", density: 0.3, friction: 1.8, cohesion: 30, bounce: 0.1, drag: 9, air: 3, life: "flower seed", color: [120, 86, 104], vary: 0.3, pour: [{ name: "Flowers", group: "Plants", hint: "Sow a patch of wild flowers. They need damp soil and light" }] },
    { id: 14, name: "Petal", kind: "grain", density: 0.15, friction: 0.45, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 9, life: "petal", color: [214, 196, 204], dry: [150, 122, 100], vary: 0.3 },
    { id: 15, name: "Mushroom", kind: "grain", density: 0.3, friction: 0.7, cohesion: 8, bounce: 0.05, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 11, air: 3, life: "mushroom", color: [190, 154, 116], dry: [120, 92, 70], vary: 0.75 },
    { id: 16, name: "Frond", kind: "grain", density: 0.2, friction: 0.7, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "frond", color: [78, 116, 66], dry: [150, 118, 72], vary: 0.4 },
    { id: 17, name: "Fern spore", kind: "grain", density: 0.3, friction: 1.8, cohesion: 30, bounce: 0.1, drag: 9, air: 3, life: "fern spore", color: [96, 104, 66], vary: 0.3, pour: [{ name: "Fern", group: "Plants", hint: "Sow ferns. They need damp soil, and don't mind shade" }] },
    { id: 18, name: "Water seed", kind: "grain", density: 1.3, friction: 1.8, cohesion: 30, bounce: 0.1, drag: 9, life: "water seed", color: [122, 112, 78], vary: 0.3, pour: [{ name: "Water plant", group: "Plants", hint: "Sow in water: reeds at the edge, lilies further out, waterweed where it's deep" }] },
];

export const byName = (name: string) => materials.find(m => m.name === name)!;

/** The numbers in the order the core expects (the P_ list in core/src/zen.h). */
export function numbers(m: Material) {
    const kind = { grain: 1, liquid: 2, rock: 3, solid: 4, film: 0 }[m.kind], life = m.life ? ["grass seed", "tree seed", "leaf", "grass", "moss", "flower seed", "petal", "mushroom", "frond", "fern spore", "water seed"].indexOf(m.life) + 1 : 0;
    return [kind, m.density, m.friction, m.cohesion ?? 0, m.drag ?? 0, m.strength ?? 0, m.bend ?? 0, ...m.color, m.vary, m.bounce ?? 0, m.pores ?? 0, m.flow ?? 0, m.soft ?? 0, m.clouds ? 1 : 0, m.tough ?? 0, m.splits ?? 1, m.air ?? 0, life, ...(m.dry ?? m.color), m.airEntry ?? 0.1, m.even ?? 1.5];
}
