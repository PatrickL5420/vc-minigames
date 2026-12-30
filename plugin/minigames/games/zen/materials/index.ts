/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Materials are only numbers: how they move comes from these, not from code. To add one, give
// it the next free id (33) and describe it. Ids are saved in worlds, so never reuse or change them; 13, 17 and 18 were
// seeds of their own once.

/** Where it's found in the toolbar: one list for each, in this order. The first in a list is on top to start with. */
export const groups = ["Ground", "Rock", "Water", "Wood", "Plants"] as const;
export type Group = typeof groups[number];
export type Kind = "grain" | "liquid" | "rock" | "solid" | "film";
/** The parts plants are made of. The core has one material for each. */
export type Life = "wild seed" | "tree seed" | "leaf" | "grass" | "moss" | "petal" | "mushroom" | "frond";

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
    /** Ground that anything can root in: how much plant food is in it to begin with, 0 to 1. */
    earth?: number;
    /** Rock: how it's put together, which is how it breaks and what it looks like. */
    beds?: "limestone" | "sandstone" | "slate" | "basalt" | "tufa" | "chalk" | "granite" | "loess";
    /** Above 0: sour ground, where only plants of bogs and moors root. Below 0: what loess falls apart into when it's soaked. */
    sour?: number;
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
    /** Its colour once it has withered. On rock, the colour of its darker beds. */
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
    { id: 2, name: "Dirt", kind: "grain", density: 1.4, friction: 0.85, cohesion: 38, bounce: 0.08, pores: 0.352, flow: 1.04, airEntry: 0.036, even: 1.56, soft: 0.8, clouds: true, earth: .3, drag: 7, color: [112, 78, 54], vary: 0.42, pour: [{ name: "Dirt", group: "Ground", hint: "Hold to pour dirt" }] },
    { id: 3, name: "Bedrock", kind: "rock", density: 2.6, friction: 0.7, cohesion: 6, bounce: 0.3, drag: 3, tough: 2.2, color: [68, 71, 85], vary: 0.55 },
    { id: 4, name: "Water", kind: "liquid", density: 1, friction: 0, color: [58, 138, 190], vary: 0, pour: [{ name: "Water", group: "Water", hint: "Hold to pour water" }] },
    { id: 5, name: "Wood", kind: "solid", density: 0.6, friction: 0.6, strength: 1, bend: 50, tough: 1.6, splits: 0.3, bounce: 0.25, drag: 9, color: [156, 108, 66], vary: 1.1, pour: [{ name: "Beam", group: "Wood", hint: "Drag out a piece of wood that lies level" }, { name: "Post", group: "Wood", hint: "Drag out a piece of wood that stands upright, if you balance it", upright: true }] },
    { id: 6, name: "Stone", kind: "solid", density: 2.4, friction: 0.65, strength: 4, tough: 1.2, bounce: 0.35, drag: 4, color: [128, 132, 146], vary: 0.42, pour: [{ name: "Stone", group: "Rock", hint: "Hold to drop stones" }] },
    { id: 7, name: "Gravel", kind: "grain", density: 1.9, friction: 0.78, cohesion: 6, bounce: 0.25, pores: 0.4, flow: 300, airEntry: 0.3, even: 3, drag: 3, color: [134, 132, 130], vary: 0.6, pour: [{ name: "Gravel", group: "Ground", hint: "Hold to pour gravel" }] },
    { id: 8, name: "Wild seed", kind: "grain", density: 0.4, friction: 1.8, cohesion: 30, bounce: 0.1, drag: 9, air: 3, life: "wild seed", color: [132, 108, 74], vary: 0.3, pour: [{ name: "Seeds", group: "Plants", hint: "Sow wild seed, on land or in water. What suits the spot comes up" }] },
    { id: 9, name: "Tree seed", kind: "grain", density: 0.5, friction: 1.8, cohesion: 30, bounce: 0.15, drag: 8, life: "tree seed", color: [142, 92, 62], vary: 0.2, pour: [{ name: "Tree", group: "Plants", hint: "Plant a tree. It needs damp soil and light" }] },
    { id: 10, name: "Leaf", kind: "grain", density: 0.25, friction: 0.45, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "leaf", color: [104, 138, 74], dry: [158, 112, 62], vary: 0.85 },
    { id: 11, name: "Grass", kind: "grain", density: 0.2, friction: 0.8, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "grass", color: [112, 142, 72], dry: [182, 164, 104], vary: 0.45 },
    { id: 12, name: "Moss", kind: "film", density: 0, friction: 0, life: "moss", color: [92, 122, 58], vary: 0.5 },
    { id: 14, name: "Petal", kind: "grain", density: 0.15, friction: 0.45, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 9, life: "petal", color: [214, 196, 204], dry: [150, 122, 100], vary: 0.3 },
    { id: 15, name: "Mushroom", kind: "grain", density: 0.3, friction: 0.7, cohesion: 8, bounce: 0.05, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 11, air: 3, life: "mushroom", color: [190, 154, 116], dry: [120, 92, 70], vary: 0.75 },
    { id: 16, name: "Frond", kind: "grain", density: 0.2, friction: 0.7, cohesion: 8, bounce: 0, pores: 0.2, flow: 10, airEntry: 0.08, even: 1.8, drag: 12, air: 7, life: "frond", color: [78, 116, 66], dry: [150, 118, 72], vary: 0.4 },
    // More ground. Clay takes water as measured clay does, so slowly that it holds up a pond; black earth as loam. Pebbles and black sand are estimates.
    { id: 19, name: "Clay", kind: "grain", density: 1.6, friction: 0.7, cohesion: 60, bounce: 0.03, pores: 0.312, flow: 0.2, airEntry: 0.008, even: 1.09, soft: 0.9, earth: .15, drag: 5, color: [176, 152, 138], vary: 0.18, pour: [{ name: "Clay", group: "Ground", hint: "Hold to pour clay. Water hardly gets through it, so it can line a pond" }] },
    { id: 20, name: "Black earth", kind: "grain", density: 1.2, friction: 0.85, cohesion: 34, bounce: 0.05, pores: 0.4, flow: 1.04, airEntry: 0.036, even: 1.56, soft: 0.8, earth: .75, drag: 8, color: [66, 50, 40], vary: 0.42, pour: [{ name: "Black earth", group: "Ground", hint: "Hold to pour black earth, the richest ground there is" }] },
    { id: 21, name: "Pebbles", kind: "grain", density: 2, friction: 0.42, cohesion: 0, bounce: 0.4, pores: 0.4, flow: 900, airEntry: 0.5, even: 3.5, drag: 2, color: [158, 150, 138], vary: 0.75, pour: [{ name: "Pebbles", group: "Ground", hint: "Hold to pour pebbles. They're round, so they roll" }] },
    { id: 22, name: "Black sand", kind: "grain", density: 1.8, friction: 0.62, cohesion: 4, bounce: 0.3, pores: 0.385, flow: 29.7, airEntry: 0.145, even: 2.68, soft: 0.1, drag: 5, color: [66, 64, 70], vary: 0.5, pour: [{ name: "Black sand", group: "Ground", hint: "Hold to pour black sand, which is worn-down basalt" }] },
    // Rock. Each parts along its own beds and joints. How hard each is to crack is judged, from softer to harder.
    { id: 23, name: "Limestone", kind: "rock", beds: "limestone", density: 2.5, friction: 0.7, cohesion: 6, bounce: 0.3, drag: 3, tough: 1.7, color: [204, 198, 178], dry: [128, 126, 118], vary: 0.12, pour: [{ name: "Limestone", group: "Rock", hint: "Hold to drop blocks of limestone" }] },
    { id: 24, name: "Sandstone", kind: "rock", beds: "sandstone", density: 2.2, friction: 0.8, cohesion: 5, bounce: 0.25, drag: 4, tough: 1.1, color: [226, 176, 126], dry: [170, 98, 66], vary: 0.1, pour: [{ name: "Sandstone", group: "Rock", hint: "Hold to drop blocks of sandstone, which is soft and splits in slabs" }] },
    { id: 25, name: "Slate", kind: "rock", beds: "slate", density: 2.7, friction: 0.55, cohesion: 6, bounce: 0.3, drag: 3, tough: 1.8, color: [122, 130, 142], dry: [66, 72, 86], vary: 0.14, pour: [{ name: "Slate", group: "Rock", hint: "Hold to drop pieces of slate, which splits in thin plates" }] },
    { id: 26, name: "Basalt", kind: "rock", beds: "basalt", density: 2.9, friction: 0.7, cohesion: 6, bounce: 0.35, drag: 3, tough: 2.6, color: [96, 94, 104], dry: [40, 40, 50], vary: 0.14, pour: [{ name: "Basalt", group: "Rock", hint: "Hold to drop pieces of basalt, the hardest rock here" }] },
    { id: 27, name: "Tufa", kind: "rock", beds: "tufa", density: 1.5, friction: 0.8, cohesion: 8, bounce: 0.15, drag: 5, tough: 0.8, color: [220, 200, 158], dry: [142, 122, 88], vary: 0.14 },
    // Chalk with lines of flint, granite whose crystals you can see, and loess: wind-blown dust that stands in cliffs while it's dry.
    { id: 28, name: "Chalk", kind: "rock", beds: "chalk", density: 1.9, friction: 0.7, cohesion: 8, bounce: 0.15, drag: 5, tough: 0.9, color: [250, 247, 236], dry: [52, 52, 60], vary: 0.1, pour: [{ name: "Chalk", group: "Rock", hint: "Hold to drop blocks of chalk, which is soft and has flints in it" }] },
    { id: 29, name: "Granite", kind: "rock", beds: "granite", density: 2.7, friction: 0.75, cohesion: 6, bounce: 0.35, drag: 3, tough: 2.8, color: [226, 196, 180], dry: [96, 86, 92], vary: 0.14, pour: [{ name: "Granite", group: "Rock", hint: "Hold to drop blocks of granite, which is hard and speckled" }] },
    { id: 30, name: "Loess rock", kind: "rock", beds: "loess", density: 1.4, friction: 0.8, cohesion: 20, bounce: 0.05, drag: 7, tough: 0.5, color: [234, 200, 144], dry: [146, 102, 66], vary: 0.1 },
    // Loess takes water as silt loam does. Peat is the middle of what was measured in a Welsh bog, .36 to 360 cm an hour; the pull of its pores is from the range for bog-moss peat.
    { id: 31, name: "Loess", kind: "grain", density: 1.4, friction: 0.85, cohesion: 42, bounce: 0.04, pores: 0.383, flow: 0.45, airEntry: 0.02, even: 1.41, soft: 0.95, earth: .4, sour: -1, drag: 8, color: [204, 166, 112], vary: 0.26, pour: [{ name: "Loess", group: "Ground", hint: "Hold to pour loess, dust the wind brought. It stands steep when dry and slides when soaked" }] },
    { id: 32, name: "Peat", kind: "grain", density: 0.4, friction: 0.9, cohesion: 40, bounce: 0.02, pores: 0.55, flow: 11, airEntry: 0.1, even: 1.3, soft: 0.6, earth: .2, sour: 1, drag: 11, color: [74, 48, 34], vary: 0.5, pour: [{ name: "Peat", group: "Ground", hint: "Hold to pour peat. It's light and spongy, and only plants of the moor grow on it" }] },
];

export const byName = (name: string) => materials.find(m => m.name === name)!;

/** The numbers in the order the core expects (the P_ list in core/src/zen.h). */
export function numbers(m: Material) {
    const kind = { grain: 1, liquid: 2, rock: 3, solid: 4, film: 0 }[m.kind], life = m.life ? ["wild seed", "tree seed", "leaf", "grass", "moss", "petal", "mushroom", "frond"].indexOf(m.life) + 1 : 0;
    return [kind, m.density, m.friction, m.cohesion ?? 0, m.drag ?? 0, m.strength ?? 0, m.bend ?? 0, ...m.color, m.vary, m.bounce ?? 0, m.pores ?? 0, m.flow ?? 0, m.soft ?? 0, m.clouds ? 1 : 0, m.tough ?? 0, m.splits ?? 1, m.air ?? 0, life, ...(m.dry ?? m.color), m.airEntry ?? 0.1, m.even ?? 1.5, m.earth ?? 0, m.beds ? 4 + ["limestone", "sandstone", "slate", "basalt", "tufa", "chalk", "granite", "loess"].indexOf(m.beds) : 0, m.sour ?? 0];
}
