/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Kinds of tree. Each is only numbers. A tree grows by the self-organising model of Palubicki and
// others (2009): buds compete for light, and its shape is what comes of that. Every tree varies
// them a little. To add a kind, add an entry.

export interface TreeKind {
    name: string;
    /** About how tall it can get, in pixels. */
    height: number;
    /** How the light it gathers is shared between a stem and its side branches, when it's young and
     * when it's old. Above 0.5 the stem comes first, which makes a spire; below, a spreading crown. */
    lead: number;
    leadOld: number;
    /** How much growth comes from the light it gathers. */
    vigour: number;
    /** Angle of a branch from the trunk, and of a twig from its branch, in radians. */
    angle: number;
    twigAngle: number;
    /** How strongly it turns towards light. */
    light: number;
    /** How crooked it grows. */
    wander: number;
    /** How the trunk, the branches and the twigs turn as they grow: up, or down if below 0. */
    up: [trunk: number, branches: number, twigs: number];
    /** How much shade its leaves throw on what's below. */
    shade: number;
    /** How far branches may reach, compared with how far they are below the top. 0 is no limit. */
    cone: number;
    /** How much of the trunk never branches, 0 to 1. */
    bare: number;
    /** A branch that gathers less light than this for its size is dropped. */
    shed: number;
    /** Whether the trunk branches on both sides at once. */
    pairs: boolean;
    /** The longest shoot in one season, in steps. */
    shoot: number;
    /** Size of a twig's clump of leaves, how many are in it, and how far back along a twig they go. */
    leafSize: number;
    leafFill: number;
    leafDeep: number;
    /** Thickness of a twig, and the power by which twigs add up into branches (2 to 3 in real trees). */
    twig: number;
    pipe: number;
    color: [number, number, number];
}

export const trees: TreeKind[] = [
    { name: "Maple", height: 84, lead: .56, leadOld: .49, vigour: 1.9, angle: .85, twigAngle: .85, light: .45, wander: .22, up: [.35, .13, .13], shade: .2, cone: 0, bare: .22, shed: .27, pairs: false, shoot: 3, leafSize: 4.2, leafFill: 26, leafDeep: 3, twig: .36, pipe: 2.35, color: [104, 138, 74] },
    { name: "Pine", height: 98, lead: .66, leadOld: .64, vigour: 1.7, angle: 1.25, twigAngle: .8, light: .12, wander: .07, up: [.6, -.045, -.045], shade: .09, cone: .42, bare: .08, shed: .12, pairs: true, shoot: 3, leafSize: 2.4, leafFill: 13, leafDeep: 5, twig: .33, pipe: 2.5, color: [62, 98, 74] },
    { name: "Willow", height: 72, lead: .53, leadOld: .47, vigour: 2.3, angle: .8, twigAngle: .8, light: .1, wander: .16, up: [.3, .05, -.7], shade: .09, cone: 0, bare: .24, shed: .08, pairs: false, shoot: 5, leafSize: 1.9, leafFill: 11, leafDeep: 9, twig: .36, pipe: 2.35, color: [134, 154, 86] },
];

/** The numbers in the order the core expects (the K_ list in core/src/plants.c). */
export const kindNumbers = (k: TreeKind) => [k.height, k.lead, k.leadOld, k.vigour, k.angle, k.twigAngle, k.light, k.wander, ...k.up, k.shade, k.cone, k.bare, k.shed, k.pairs ? 1 : 0, k.shoot, k.leafSize, k.leafFill, k.leafDeep, k.twig, k.pipe, ...k.color];

// Kinds of wild flower: how the stem stands, and how its heads sit on it.
export interface FlowerKind {
    name: string;
    /** Height of the stem in pixels, and how far it leans over at the top. */
    stem: number;
    arch: number;
    /** How many heads. More than one go down the stem, `gap` pixels apart, or out in a fan `fan` wide. */
    heads: number;
    gap?: number;
    fan?: number;
    /** Size of a head from its middle. A cup opens upwards; a bell hangs from the stem. */
    size: number;
    cup?: boolean;
    bell?: boolean;
    /** Length of the leaves at its foot. */
    leaves: number;
    petals: [number, number, number];
    middle: [number, number, number];
}

export const flowers: FlowerKind[] = [
    { name: "Daisy", stem: 5, arch: 1, heads: 1, size: 1, leaves: 2, petals: [230, 228, 214], middle: [218, 176, 76] },
    { name: "Poppy", stem: 8, arch: 2, heads: 1, size: 1.6, cup: true, leaves: 2, petals: [204, 84, 66], middle: [60, 44, 48] },
    { name: "Lavender", stem: 9, arch: 1, heads: 6, gap: 1, size: 0, leaves: 3, petals: [146, 124, 186], middle: [146, 124, 186] },
    { name: "Cow parsley", stem: 9, arch: 1, heads: 5, fan: 4, size: .5, leaves: 3, petals: [226, 226, 206], middle: [226, 226, 206] },
    { name: "Bluebell", stem: 8, arch: 4, heads: 4, gap: 1.5, size: .5, bell: true, leaves: 3, petals: [104, 118, 190], middle: [104, 118, 190] },
    { name: "Buttercup", stem: 4, arch: 1, heads: 1, size: .5, leaves: 1, petals: [226, 190, 72], middle: [226, 190, 72] },
    { name: "Allium", stem: 11, arch: 1, heads: 1, size: 2, leaves: 3, petals: [170, 116, 168], middle: [186, 140, 184] },
];

/** The numbers in the order the core expects (the F_ list in core/src/plants.c). */
export const flowerNumbers = (k: FlowerKind) => [k.stem, k.arch, k.heads, k.gap ?? 1, k.fan ?? 0, k.size, k.cup ? 1 : 0, k.bell ? 1 : 0, k.leaves, ...k.petals, ...k.middle];
