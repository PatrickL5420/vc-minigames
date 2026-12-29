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
    /** Whether it can bud again on old wood that has no leaves left. Most conifers can't. */
    backBuds: boolean;
    /** How readily it lets go of its leaves or blossom, as a chance each quarter second. */
    fall?: number;
    /** How strongly new shoots turn to where most of the day's light comes from. Three real trees measured by Pirk and
     * others (2012) had 0.03 to 0.45. */
    sun: number;
    /** How far the trunk can lean, sideways for each pixel up. */
    lean: number;
    color: [number, number, number];
    /** The colour of about a quarter of its leaves. */
    second?: [number, number, number];
}

// The set is species that are really grown as bonsai.
export const trees: TreeKind[] = [
    // Buds in pairs; a light, spreading crown in layers.
    { name: "Japanese maple", height: 80, lead: .54, leadOld: .45, vigour: 1.9, angle: 1, twigAngle: .8, light: .4, wander: .3, up: [.24, .04, .04], shade: 0.18, cone: 0, bare: .2, shed: .25, pairs: true, shoot: 3, leafSize: 2.6, leafFill: 13, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, sun: 0.18, lean: 0.25, color: [164, 74, 56], second: [188, 100, 62] },
    // Crooked trunk, level branches, separate pads of needles. No buds on bare wood.
    { name: "Japanese black pine", height: 89, lead: .6, leadOld: .52, vigour: 1.7, angle: 1.4, twigAngle: .75, light: .16, wander: .34, up: [.3, .01, .08], shade: 0.17, cone: .62, bare: .2, shed: .16, pairs: false, shoot: 3, leafSize: 2.5, leafFill: 15, leafDeep: 4, twig: 0.32, pipe: 2.2, backBuds: false, sun: 0.28, lean: 0.45, color: [58, 92, 66], second: [74, 108, 70] },
    // Slow, dense and twisting, with cloudy foliage. No buds on bare wood either.
    { name: "Juniper", height: 66, lead: .56, leadOld: .48, vigour: 1.6, angle: 1.1, twigAngle: .9, light: .3, wander: .5, up: [.18, .06, .1], shade: 0.22, cone: 0, bare: .24, shed: .22, pairs: false, shoot: 2, leafSize: 2.5, leafFill: 15, leafDeep: 4, twig: 0.34, pipe: 2.15, backBuds: false, sun: 0.12, lean: 0.4, color: [88, 122, 100], second: [108, 140, 116] },
    // Very fine twigs and tiny leaves in a round crown. Buds back almost anywhere.
    { name: "Chinese elm", height: 75, lead: .53, leadOld: .45, vigour: 2.2, angle: .85, twigAngle: .75, light: .45, wander: .26, up: [.24, .1, .04], shade: 0.17, cone: 0, bare: .22, shed: .2, pairs: false, shoot: 3, leafSize: 2.1, leafFill: 10, leafDeep: 4, twig: 0.27, pipe: 2.15, backBuds: true, sun: 0.2, lean: 0.28, color: [112, 144, 76], second: [132, 158, 84] },
    // A wide, open crown of blossom that keeps letting petals go.
    { name: "Cherry blossom", height: 82, lead: .54, leadOld: .45, vigour: 2, angle: .95, twigAngle: .8, light: .38, wander: .28, up: [.24, .06, .04], shade: 0.18, cone: 0, bare: .24, shed: .24, pairs: false, shoot: 3, leafSize: 2.7, leafFill: 14, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, fall: .0007, sun: 0.25, lean: 0.35, color: [226, 166, 182], second: [244, 212, 218] },
];

/** The numbers in the order the core expects (the K_ list in core/src/plants.c). */
export const kindNumbers = (k: TreeKind) => [k.height, k.lead, k.leadOld, k.vigour, k.angle, k.twigAngle, k.light, k.wander, ...k.up, k.shade, k.cone, k.bare, k.shed, k.pairs ? 1 : 0, k.shoot, k.leafSize, k.leafFill, k.leafDeep, k.twig, k.pipe, k.backBuds ? 1 : 0, k.fall ?? 0.0002, k.sun, k.lean, ...k.color, ...(k.second ?? k.color)];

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
    { name: "Daisy", stem: 2, arch: 0, heads: 1, size: .85, leaves: 1, petals: [230, 228, 214], middle: [218, 176, 76] },
    { name: "Poppy", stem: 4, arch: 1, heads: 1, size: .8, cup: true, leaves: 1, petals: [204, 84, 66], middle: [60, 44, 48] },
    { name: "Lavender", stem: 5, arch: .5, heads: 3, gap: 1, size: 0, leaves: 1, petals: [146, 124, 186], middle: [146, 124, 186] },
    { name: "Cow parsley", stem: 5, arch: .5, heads: 3, fan: 2, size: 0, leaves: 1, petals: [226, 226, 206], middle: [226, 226, 206] },
    { name: "Bluebell", stem: 4, arch: 2, heads: 3, gap: 1.3, size: 0, bell: true, leaves: 1, petals: [104, 118, 190], middle: [104, 118, 190] },
    { name: "Buttercup", stem: 2, arch: 0, heads: 1, size: 0, leaves: 1, petals: [226, 190, 72], middle: [226, 190, 72] },
    { name: "Allium", stem: 6, arch: .5, heads: 1, size: .9, leaves: 1, petals: [170, 116, 168], middle: [186, 140, 184] },
];

// Ferns and water plants. Where their pixels go is a rule for each in core/src/plants.c (`green`); these are its sizes
// and colours. `heads` is how many fronds, stems, ribbons or pads. They come after the meadow flowers, from number 8.
export const GREENS = 8;
export const greens: FlowerKind[] = [
    { name: "Fern", stem: 9, arch: 0, heads: 5, size: 0, leaves: 0, petals: [84, 128, 70], middle: [84, 128, 70] },
    { name: "Reed", stem: 17, arch: 0, heads: 5, size: 0, leaves: 0, petals: [120, 142, 78], middle: [112, 74, 46] },
    { name: "Water lily", stem: 0, arch: 0, heads: 2, size: 3, leaves: 0, petals: [82, 132, 84], middle: [236, 208, 216] },
    { name: "Waterweed", stem: 18, arch: 0, heads: 3, size: 0, leaves: 0, petals: [70, 112, 74], middle: [70, 112, 74] },
];

/** The numbers in the order the core expects (the F_ list in core/src/plants.c). */
export const flowerNumbers = (k: FlowerKind) => [k.stem, k.arch, k.heads, k.gap ?? 1, k.fan ?? 0, k.size, k.cup ? 1 : 0, k.bell ? 1 : 0, k.leaves, ...k.petals, ...k.middle];
