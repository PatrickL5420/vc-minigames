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

// Wild plants. One kind of seed holds them all: what comes up is what suits the spot. Each kind is only numbers: how it's
// built, and where it likes to live. To add one, add an entry (31 at most; the first is the turf).
//
// `likes` is what ecologists use to say where a plant lives, Ellenberg's indicator values, here as worked out for Britain
// (Hill and others 1999): light from 1 (deep shade) to 9 (full sun), damp from 1 (parched) to 12 (always under water), and
// richness from 1 to 9. Lavender, allium and water moss aren't in that table; theirs are judged.

/** How a plant is built. A stem carries heads; a mat creeps; a tuft is a sheaf of blades, with or without heads. */
export const habits = ["turf", "stem", "mat", "tuft", "frond", "reed", "pad", "ribbon"] as const;
/** What it can root in, added together. */
const SOIL = 1, SAND = 2, GRAVEL = 4, ROCK = 8;
type Color = [number, number, number];

export interface WildKind {
    name: string;
    habit: typeof habits[number];
    likes: [light: number, damp: number, richness: number];
    ground: number;
    /** How deep the water over it may be, in pixels. On land if it isn't given. */
    deep?: [from: number, to: number];
    /** Height in pixels, and how far it leans or bows at the top. */
    stem: number;
    arch?: number;
    /** How many heads, stems, fronds, ribbons or pads. On a stem, more than one go down it `gap` pixels apart, or out in a
     * fan `fan` wide. `fan` is also half the width of a mat. */
    heads: number;
    gap?: number;
    fan?: number;
    /** Size of a head from its middle. A cup opens upwards; a bell hangs from the stem. */
    size?: number;
    cup?: boolean;
    bell?: boolean;
    /** Leaves at its foot, or blades in a tuft. */
    leaves?: number;
    /** Room it needs, in pixels across. */
    room: number;
    /** About how long it lives, in seconds. A year here is nine minutes. */
    life: number;
    /** Quick to come up on bare ground, and soon crowded out. */
    first?: boolean;
    leaf: Color;
    petals: Color;
    middle?: Color;
}

const G1: Color = [108, 138, 72], G2: Color = [92, 126, 70], G3: Color = [122, 142, 76];
export const wild: WildKind[] = [
    { name: "Meadow grass", habit: "turf", likes: [7, 5, 5], ground: SOIL, stem: 2, heads: 0, room: 1, life: 540, leaf: G1, petals: G1 },
    // Dry sand and stone.
    { name: "Thyme", habit: "mat", likes: [8, 4, 2], ground: SOIL | SAND | GRAVEL | ROCK, stem: 1, fan: 4, heads: 4, room: 8, life: 1500, leaf: [96, 118, 82], petals: [184, 122, 168] },
    { name: "Stonecrop", habit: "mat", likes: [8, 2, 1], ground: SOIL | SAND | GRAVEL | ROCK, stem: 1, fan: 3, heads: 3, room: 7, life: 1500, first: true, leaf: [138, 150, 84], petals: [226, 196, 88] },
    { name: "Sheep's fescue", habit: "tuft", likes: [7, 5, 2], ground: SAND | GRAVEL, stem: 5, arch: 2, heads: 1, gap: 2, leaves: 5, room: 6, life: 1500, first: true, leaf: [126, 148, 116], petals: [186, 172, 126] },
    { name: "Wall-rue", habit: "frond", likes: [7, 3, 2], ground: GRAVEL | ROCK, stem: 3, heads: 4, room: 7, life: 1500, leaf: [92, 122, 82], petals: [92, 122, 82] },
    { name: "Thrift", habit: "tuft", likes: [8, 7, 5], ground: SAND | GRAVEL, stem: 4, arch: 1, heads: 2, size: .8, leaves: 4, room: 6, life: 1300, leaf: [112, 138, 92], petals: [214, 142, 168] },
    // Bare soil.
    { name: "Poppy", habit: "stem", likes: [7, 5, 6], ground: SOIL | GRAVEL, stem: 4, arch: 1, heads: 1, size: .8, cup: true, leaves: 1, room: 3, life: 200, first: true, leaf: G3, petals: [204, 84, 66], middle: [60, 44, 48] },
    { name: "Daisy", habit: "stem", likes: [8, 5, 4], ground: SOIL, stem: 2, heads: 1, size: .85, leaves: 1, room: 3, life: 400, first: true, leaf: G1, petals: [230, 228, 214], middle: [218, 176, 76] },
    // Sunny meadow.
    { name: "Buttercup", habit: "stem", likes: [7, 6, 4], ground: SOIL, stem: 3, heads: 2, gap: 1.4, size: 0, leaves: 1, room: 3, life: 500, leaf: G2, petals: [226, 190, 72] },
    { name: "Cow parsley", habit: "stem", likes: [6, 5, 7], ground: SOIL, stem: 6, arch: .5, heads: 3, fan: 2, size: 0, leaves: 1, room: 5, life: 400, leaf: G2, petals: [226, 226, 206] },
    { name: "Knapweed", habit: "stem", likes: [7, 5, 5], ground: SOIL, stem: 5, arch: .8, heads: 1, size: .6, cup: true, leaves: 2, room: 4, life: 600, leaf: [98, 122, 78], petals: [168, 92, 150], middle: [84, 70, 58] },
    { name: "Lavender", habit: "tuft", likes: [8, 3, 2], ground: SOIL | SAND | GRAVEL, stem: 6, arch: 1.5, heads: 4, gap: 2, leaves: 4, room: 7, life: 1500, leaf: [132, 148, 122], petals: [146, 124, 186] },
    { name: "Allium", habit: "stem", likes: [8, 4, 5], ground: SOIL, stem: 7, arch: .5, heads: 1, size: 1, leaves: 1, room: 4, life: 600, leaf: G2, petals: [170, 116, 168], middle: [186, 140, 184] },
    { name: "White clover", habit: "mat", likes: [7, 5, 6], ground: SOIL, stem: 1, fan: 4, heads: 3, room: 7, life: 500, leaf: [88, 130, 72], petals: [224, 214, 204] },
    { name: "Oat grass", habit: "tuft", likes: [7, 5, 7], ground: SOIL, stem: 9, arch: 3, heads: 3, gap: 3, leaves: 3, room: 5, life: 700, leaf: [128, 148, 82], petals: [198, 184, 132] },
    // Shade.
    { name: "Male fern", habit: "frond", likes: [5, 6, 5], ground: SOIL, stem: 9, heads: 5, room: 12, life: 1800, leaf: [84, 128, 70], petals: [84, 128, 70] },
    { name: "Bluebell", habit: "stem", likes: [5, 5, 6], ground: SOIL, stem: 4, arch: 2, heads: 3, gap: 1.3, size: 0, bell: true, leaves: 1, room: 3, life: 700, leaf: G2, petals: [104, 118, 190] },
    { name: "Wood anemone", habit: "stem", likes: [5, 6, 4], ground: SOIL, stem: 2, heads: 1, size: .7, leaves: 2, room: 3, life: 700, leaf: [90, 128, 78], petals: [232, 228, 226], middle: [222, 200, 110] },
    { name: "Wood sorrel", habit: "mat", likes: [4, 6, 4], ground: SOIL, stem: 1, fan: 3, heads: 2, room: 6, life: 800, leaf: [118, 154, 82], petals: [228, 218, 222] },
    { name: "Ivy", habit: "mat", likes: [4, 5, 6], ground: SOIL | GRAVEL | ROCK, stem: 2, fan: 5, heads: 0, room: 9, life: 1800, leaf: [66, 96, 62], petals: [66, 96, 62] },
    // Damp ground and the pond's edge.
    { name: "Soft rush", habit: "tuft", likes: [7, 7, 4], ground: SOIL | SAND, deep: [0, 1], stem: 9, arch: 1.5, heads: 3, gap: 1, leaves: 4, room: 6, life: 1400, leaf: [86, 124, 68], petals: [132, 98, 62] },
    { name: "Marsh marigold", habit: "stem", likes: [7, 9, 4], ground: SOIL | SAND, deep: [0, 2], stem: 3, heads: 3, fan: 2, size: 0, leaves: 2, room: 5, life: 900, leaf: [72, 118, 62], petals: [236, 190, 56] },
    { name: "Yellow iris", habit: "tuft", likes: [7, 9, 6], ground: SOIL | SAND, deep: [0, 4], stem: 10, arch: .6, heads: 2, size: .9, leaves: 4, room: 7, life: 1500, leaf: [96, 136, 86], petals: [232, 200, 78] },
    { name: "Purple loosestrife", habit: "stem", likes: [7, 9, 5], ground: SOIL | SAND, deep: [0, 2], stem: 10, arch: .5, heads: 5, gap: 1, size: 0, leaves: 2, room: 5, life: 1200, leaf: G2, petals: [176, 84, 146] },
    { name: "Reed", habit: "reed", likes: [7, 10, 6], ground: SOIL | SAND | GRAVEL, deep: [0, 14], stem: 17, heads: 5, room: 7, life: 1800, leaf: [120, 142, 78], petals: [134, 104, 92] },
    { name: "Bulrush", habit: "reed", likes: [8, 10, 7], ground: SOIL | SAND | GRAVEL, deep: [0, 10], stem: 16, heads: 4, size: 1, room: 7, life: 1800, leaf: [104, 134, 80], petals: [112, 74, 46] },
    // Under and on the water.
    { name: "Water lily", habit: "pad", likes: [7, 11, 4], ground: SOIL | SAND | GRAVEL, deep: [8, 60], stem: 0, heads: 2, size: 3, room: 17, life: 1800, leaf: [82, 132, 84], petals: [236, 208, 216], middle: [240, 214, 130] },
    { name: "Pondweed", habit: "pad", likes: [7, 11, 4], ground: SOIL | SAND | GRAVEL, deep: [5, 45], stem: 0, heads: 4, size: 1, room: 12, life: 1200, leaf: [108, 124, 70], petals: [150, 140, 98] },
    { name: "Waterweed", habit: "ribbon", likes: [7, 12, 6], ground: SOIL | SAND | GRAVEL, deep: [9, 400], stem: 18, heads: 3, room: 8, life: 1200, leaf: [70, 112, 74], petals: [70, 112, 74] },
    { name: "Water moss", habit: "ribbon", likes: [6, 12, 4], ground: GRAVEL | ROCK, deep: [1, 400], stem: 6, heads: 5, room: 6, life: 1800, leaf: [58, 92, 60], petals: [58, 92, 60] },
];

/** The numbers in the order the core expects (the F_ list in core/src/plants.c). */
export const wildNumbers = (k: WildKind) => [habits.indexOf(k.habit), k.stem, k.arch ?? 0, k.heads, k.gap ?? 1, k.fan ?? 0, k.size ?? 0, k.cup ? 1 : 0, k.bell ? 1 : 0, k.leaves ?? 0, ...k.likes, k.ground, ...(k.deep ?? [0, 0]), k.room, k.life, k.first ? 1 : 0, ...k.leaf, ...k.petals, ...(k.middle ?? k.petals)];
