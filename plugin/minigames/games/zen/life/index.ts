/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Kinds of tree. Each is only numbers: a tree grows by rules from these, the light, the water and
// the space it has, and every tree varies them a little. To add a kind, add an entry.

export interface TreeKind {
    name: string;
    /** How tall it can get, in pixels. */
    height: number;
    /** How much the main stem comes first. Low makes a spreading tree. */
    lead: number;
    /** Angle between a branch and what it grows from, in radians. */
    angle: number;
    /** Longest branches, compared with the height. */
    reach: number;
    /** 0 is a round crown, 1 a cone. */
    cone: number;
    /** How strongly it bends towards light. */
    light: number;
    /** How much its branches hang. */
    droop: number;
    /** How crooked it grows. */
    wander: number;
    /** How much of the trunk stays bare, 0 to 1. */
    bare: number;
    /** Steps of growth between branches. */
    gap: number;
    /** How thick it gets. */
    girth: number;
    /** Size of a clump of leaves, and how many are in it. */
    leafSize: number;
    leafFill: number;
    /** How far back along a twig its leaves go, in steps of growth. */
    leafDeep: number;
    color: [number, number, number];
}

export const trees: TreeKind[] = [
    { name: "Maple", height: 56, lead: 1.3, angle: .8, reach: .5, cone: .1, light: .5, droop: 0, wander: .55, bare: .3, gap: 2, girth: .45, leafSize: 5.5, leafFill: 24, leafDeep: 4, color: [104, 138, 74] },
    { name: "Pine", height: 76, lead: 2.2, angle: 1.4, reach: .32, cone: 1, light: .12, droop: .05, wander: .2, bare: .14, gap: 1, girth: .34, leafSize: 3.2, leafFill: 12, leafDeep: 9, color: [62, 98, 74] },
    { name: "Willow", height: 46, lead: 1.2, angle: .75, reach: .7, cone: 0, light: .15, droop: .34, wander: .4, bare: .38, gap: 2, girth: .45, leafSize: 2.8, leafFill: 12, leafDeep: 8, color: [134, 154, 86] },
];

/** The numbers in the order the core expects (the K_ list in core/src/plants.c). */
export const kindNumbers = (k: TreeKind) => [k.height, k.lead, k.angle, k.reach, k.cone, k.light, k.droop, k.wander, k.bare, k.gap, k.girth, k.leafSize, k.leafFill, k.leafDeep, ...k.color];
