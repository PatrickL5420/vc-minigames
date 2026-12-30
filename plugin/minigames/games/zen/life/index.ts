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
    /** How it lives in a wood. The share of full light at which it does half as well as it can: low for kinds that bear shade. How well its
     * seed comes up through litter and turf, 0 to 1: big seeds do better. And how seedlings do near a grown tree of their own kind, 1 is the same as
     * anywhere. Last, how fast its fallen leaves rot: tough needles slower than soft leaves. */
    wood: [halfLight: number, throughLitter: number, nearKin: number, leavesRot: number];
    /** Its bark. The thickness, in pixels, at which it starts to give; how readily a split runs along the stem and round it; how many pixels apart
     * splits stay; how deep they get, 0 to 1; and how often it comes off in scales, 0 for never. */
    bark: [gives: number, along: number, round: number, apart: number, deep: number, scales: number];
    /** Its flowers and fruit. A tree's year is 540 seconds and starts as it flowers. */
    flowers: Flowers;
}
type Colour = [number, number, number];
export interface Flowers {
    /** Bare before it flowers, as a cherry is: its leaves turn this colour and fall. */
    turns?: Colour;
    /** How many of its leafy pixels flower, or whether whole twigs do. */
    share: number;
    crowded?: boolean;
    /** The part of its year in which flowers open, and how many seconds each one lasts. */
    bloom: number;
    keeps: number;
    /** Seconds until its fruit is ripe, and about how long ripe fruit hangs. */
    ripens: number;
    hangs: number;
    /** How fast its winged seed comes down, in pixels a second. None: it just drops. */
    falls?: number;
    /** How much of its pollen insects carry; the wind takes the rest. */
    bees: number;
    /** How well its own pollen does. */
    self: number;
    /** 0 whole flowers, 1 male and female ones on each tree, 2 on separate trees, 3 whole flowers in two types of tree that suit each other. */
    sexes: 0 | 1 | 2 | 3;
    /** The most fruit it can carry. */
    most: number;
    /** Birds eat it, and carry the seed. */
    birds?: boolean;
    /** Colours: the flower, the flower where it's lit (or a male one), young fruit and ripe. */
    color: [Colour, Colour];
    fruit: [Colour, Colour];
}

// The set is species that are really grown as bonsai.
export const trees: TreeKind[] = [
    // Buds in pairs; a light, spreading crown in layers.
    { name: "Japanese maple", height: 80, lead: .54, leadOld: .45, vigour: 1.9, angle: 1, twigAngle: .8, light: .4, wander: .3, up: [.24, .04, .04], shade: 0.18, cone: 0, bare: .2, shed: .25, pairs: true, shoot: 3, leafSize: 2.6, leafFill: 13, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, sun: 0.18, lean: 0.25, wood: [.16, .5, .55, .9], bark: [3.4, .7, 0, 3, .4, 0], color: [164, 74, 56], second: [188, 100, 62],
        // Small red and cream flowers; nearly always bees and hoverflies. Keys spin down at about 1 m/s.
        flowers: { share: .1, bloom: .07, keeps: 30, ripens: 220, hangs: 45, falls: 27, bees: .95, self: .3, sexes: 3, most: 36, color: [[196, 84, 92], [232, 206, 160]], fruit: [[196, 188, 112], [232, 200, 138]] } },
    // Crooked trunk, level branches, separate pads of needles. No buds on bare wood.
    { name: "Japanese black pine", height: 89, lead: .6, leadOld: .52, vigour: 1.7, angle: 1.4, twigAngle: .75, light: .16, wander: .34, up: [.3, .01, .08], shade: 0.17, cone: .62, bare: .2, shed: .16, pairs: false, shoot: 3, leafSize: 2.5, leafFill: 15, leafDeep: 4, twig: 0.32, pipe: 2.2, backBuds: false, sun: 0.28, lean: 0.45, wood: [.55, .15, 1.4, .45], bark: [1.9, 1, .6, 2, 1, 0], color: [58, 92, 66], second: [74, 108, 70],
        // Pollen cones and seed cones on one tree, and just under two years to ripen.
        flowers: { share: .07, bloom: .06, keeps: 22, ripens: 950, hangs: 60, falls: 27, bees: 0, self: .1, sexes: 1, most: 12, color: [[172, 84, 104], [206, 176, 104]], fruit: [[122, 138, 78], [176, 128, 82]] } },
    // Slow, dense and twisting, with cloudy foliage. No buds on bare wood either.
    { name: "Juniper", height: 66, lead: .56, leadOld: .48, vigour: 1.6, angle: 1.1, twigAngle: .9, light: .3, wander: .5, up: [.18, .06, .1], shade: 0.22, cone: 0, bare: .24, shed: .22, pairs: false, shoot: 2, leafSize: 2.5, leafFill: 15, leafDeep: 4, twig: 0.34, pipe: 2.15, backBuds: false, sun: 0.12, lean: 0.4, wood: [.48, .3, .6, .5], bark: [1.5, 1.6, 0, 1, .75, 0], color: [88, 122, 100], second: [108, 140, 116],
        // Male and female trees; berries take about 18 months.
        flowers: { share: .1, bloom: .06, keeps: 22, ripens: 810, hangs: 200, bees: 0, self: 0, sexes: 2, most: 34, birds: true, color: [[142, 160, 104], [198, 172, 88]], fruit: [[150, 176, 150], [84, 100, 172]] } },
    // Very fine twigs and tiny leaves in a round crown. Buds back almost anywhere.
    { name: "Chinese elm", height: 75, lead: .53, leadOld: .45, vigour: 2.2, angle: .85, twigAngle: .75, light: .45, wander: .26, up: [.24, .1, .04], shade: 0.17, cone: 0, bare: .22, shed: .2, pairs: false, shoot: 3, leafSize: 2.1, leafFill: 10, leafDeep: 4, twig: 0.27, pipe: 2.15, backBuds: true, sun: 0.2, lean: 0.28, wood: [.33, .25, .6, 1.2], bark: [1.2, 0, 0, 1, 0, 3], color: [112, 144, 76], second: [132, 158, 84],
        // Tiny flowers, wind and some bees; papery wings ripe within weeks.
        flowers: { share: .13, bloom: .06, keeps: 20, ripens: 50, hangs: 28, falls: 27, bees: .3, self: .3, sexes: 0, most: 60, color: [[150, 124, 92], [178, 132, 98]], fruit: [[196, 214, 128], [226, 204, 146]] } },
    // After the Japanese mountain cherry: a wide, open crown, pink-white before the leaves are out, then green.
    { name: "Cherry blossom", height: 82, lead: .54, leadOld: .45, vigour: 2, angle: .95, twigAngle: .8, light: .38, wander: .28, up: [.24, .06, .04], shade: 0.18, cone: 0, bare: .24, shed: .24, pairs: false, shoot: 3, leafSize: 2.7, leafFill: 14, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, sun: 0.25, lean: 0.35, wood: [.36, .8, .45, 1.3], bark: [1.4, 0, 1.2, 2, .65, 0], color: [98, 132, 70], second: [126, 156, 80],
        // Can't pollinate itself; ripe 50 to 66 days after flowering, which is 74 to 98 seconds here. Blossom is stretched to about two minutes.
        flowers: { turns: [198, 104, 62], share: 1, crowded: true, bloom: .13, keeps: 42, ripens: 86, hangs: 90, bees: 1, self: 0, sexes: 0, most: 60, birds: true, color: [[226, 166, 182], [246, 220, 226]], fruit: [[186, 176, 84], [158, 26, 46]] } },
];

/** The numbers in the order the core expects (the K_ list in core/src/plants.c). */
export const kindNumbers = (k: TreeKind) => [k.height, k.lead, k.leadOld, k.vigour, k.angle, k.twigAngle, k.light, k.wander, ...k.up, k.shade, k.cone, k.bare, k.shed, k.pairs ? 1 : 0, k.shoot, k.leafSize, k.leafFill, k.leafDeep, k.twig, k.pipe, k.backBuds ? 1 : 0, k.fall ?? 0.0002, k.sun, k.lean, ...k.color, ...(k.second ?? k.color), ...flowerNumbers(k.flowers, k.color), ...k.wood, ...k.bark];
const flowerNumbers = (f: Flowers, leaf: Colour) => [f.turns ? 1 : 0, f.share, f.crowded ? 1 : 0, f.bloom, f.keeps, f.ripens, f.hangs, f.falls ?? 0, f.bees, f.self, f.sexes, f.most, f.birds ? 1 : 0, ...f.color[0], ...f.color[1], ...f.fruit[0], ...f.fruit[1], ...(f.turns ?? leaf)];

// Wild plants. One kind of seed holds them all: what comes up is what suits the spot. Each kind is only numbers: how it's
// built, and where it likes to live. To add one, add an entry (31 at most; the first is the turf).
//
// `likes` is what ecologists use to say where a plant lives, Ellenberg's indicator values, here as worked out for Britain
// (Hill and others 1999): light from 1 (deep shade) to 9 (full sun), damp from 1 (parched) to 12 (always under water), and
// richness from 1 to 9. Lavender, allium and water moss aren't in that table; theirs are judged.

/** How a plant is built. A clump has leaves and flowering stems from one foot; fronds uncoil, with leaflets; a creeper runs
 * along whatever it's on; pads float; ribbons stand in the water. */
export const habits = ["turf", "clump", "frond", "creep", "pad", "ribbon"] as const;
/** The shape of a flower head. */
export const shapes = ["round", "cup", "bell", "club"] as const;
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
    /** Leaves from the foot: how many, how long, how far the outer ones lean out and how much they bow, in radians. For a
     * creeper, how far it runs to each side; for pads, how wide they are. */
    leaves?: [many: number, long: number, out?: number, bow?: number];
    /** Flowering stems: how many, how tall, and how far they lean out. */
    stems?: [many: number, tall: number, out?: number];
    /** Leaves up the stem: how many, and how long. On a creeper, how many to each pixel it runs. */
    up?: [many: number, long: number];
    /** How the flowers are set out, by the rule in core/src/plants.c: steps until the tip flowers and until a side shoot does,
     * the distance between steps, and the length and angle of the stalks. [0, 0] is a single flower, [4, 0] a spike, [0, 1] a
     * forked spray, [2, 1] an open plume, and a gap of 0 makes a flat head. */
    bloom?: [tip: number, side: number, gap?: number, stalk?: number, spread?: number];
    /** Size of a head from its middle, and its shape. */
    size?: number;
    shape?: typeof shapes[number];
    /** On a creeper: how many flowers, and whether it climbs. */
    heads?: number;
    climbs?: boolean;
    /** Room it needs, in pixels across. */
    room: number;
    /** About how long it lives, in seconds. A year here is nine minutes. */
    life: number;
    /** How its seed leaves: it drops, blows away on a plume (at how many pixels a second it falls), floats, is flung, or is shaken from a pod by the wind.
     * Without this it spreads by the root, or by spores too fine to see. */
    seeds?: "drops" | "blows" | "floats" | "flings" | "shakes";
    falls?: number;
    /** How well its own pollen does, 0 to 1. Kinds that use the wind don't wait for a bee. */
    self?: number;
    wind?: boolean;
    /** It seeds once and dies; or it also spreads by the root. */
    once?: boolean;
    runs?: boolean;
    /** It makes its own food from the air, and enriches the ground, as clover does. */
    fixes?: boolean;
    /** Quick to come up on bare ground, and soon crowded out. */
    first?: boolean;
    leaf: Color;
    petals: Color;
    middle?: Color;
}

const G1: Color = [108, 138, 72], G2: Color = [92, 126, 70], G3: Color = [122, 142, 76];
export const wild: WildKind[] = [
    { name: "Meadow grass", habit: "turf", likes: [7, 5, 5], ground: SOIL, room: 1, life: 540, leaf: G1, petals: G1 },
    // Dry sand and stone.
    { name: "Thyme", habit: "creep", likes: [8, 4, 2], ground: SOIL | SAND | GRAVEL | ROCK, leaves: [2, 5], up: [.2, 1], heads: 5, room: 8, life: 1500, seeds: "drops", leaf: [96, 118, 82], petals: [184, 122, 168] },
    { name: "Stonecrop", habit: "creep", likes: [8, 2, 1], ground: SOIL | SAND | GRAVEL | ROCK, leaves: [2, 4], up: [.4, 1], heads: 4, room: 7, life: 1500, first: true, seeds: "drops", leaf: [138, 150, 84], petals: [226, 196, 88] },
    { name: "Sheep's fescue", habit: "clump", likes: [7, 5, 2], ground: SAND | GRAVEL, leaves: [6, 5, 1.1, .5], stems: [1, 7, .3], bloom: [1, 0, 1, 1, .5], room: 6, life: 1500, first: true, seeds: "drops", wind: true, leaf: [126, 148, 116], petals: [186, 172, 126] },
    { name: "Wall-rue", habit: "frond", likes: [7, 3, 2], ground: GRAVEL | ROCK, leaves: [4, 4.5, .9, .7], room: 7, life: 1500, leaf: [92, 122, 82], petals: [92, 122, 82] },
    { name: "Thrift", habit: "clump", likes: [8, 7, 5], ground: SAND | GRAVEL, leaves: [5, 3, 1, .3], stems: [2, 5, .35], bloom: [0, 0], size: .8, room: 6, life: 1300, seeds: "blows", falls: 20, self: .1, leaf: [112, 138, 92], petals: [214, 142, 168] },
    // Bare soil.
    { name: "Poppy", habit: "clump", likes: [7, 5, 6], ground: SOIL | GRAVEL, leaves: [3, 2, 1.2, .3], stems: [2, 5, .6], up: [1, 1.5], bloom: [0, 0], size: .8, shape: "cup", room: 3, life: 200, first: true, seeds: "shakes", self: 0, once: true, leaf: G3, petals: [204, 84, 66], middle: [60, 44, 48] },
    { name: "Daisy", habit: "clump", likes: [8, 5, 4], ground: SOIL, leaves: [3, 1.6, 1.4], stems: [1, 2.6, .2], bloom: [0, 0], size: .85, room: 3, life: 400, first: true, seeds: "drops", leaf: G1, petals: [230, 228, 214], middle: [218, 176, 76] },
    // Sunny meadow.
    { name: "Buttercup", habit: "clump", likes: [7, 6, 4], ground: SOIL, leaves: [2, 2, 1.2, .3], stems: [1, 4, .3], up: [1, 1.5], bloom: [0, 1, 1, 2, .6], room: 3, life: 500, seeds: "drops", self: .1, leaf: G2, petals: [226, 190, 72] },
    { name: "Cow parsley", habit: "clump", likes: [6, 5, 7], ground: SOIL, leaves: [2, 2.5, 1.2, .5], stems: [1, 6, .2], up: [2, 2], bloom: [5, 0, 0, 3, 1.15], room: 5, life: 400, seeds: "drops", once: true, leaf: G2, petals: [226, 226, 206] },
    { name: "Knapweed", habit: "clump", likes: [7, 5, 5], ground: SOIL, leaves: [2, 2, 1.1, .3], stems: [1, 5, .25], up: [2, 1.5], bloom: [0, 1, 1, 2.4, .6], size: .6, shape: "cup", room: 4, life: 600, seeds: "drops", self: .1, leaf: [98, 122, 78], petals: [168, 92, 150], middle: [84, 70, 58] },
    { name: "Lavender", habit: "clump", likes: [8, 3, 2], ground: SOIL | SAND | GRAVEL, leaves: [4, 2.6, .9, .2], stems: [3, 6.5, .4], bloom: [3, 0, 1], room: 7, life: 1500, seeds: "drops", leaf: [132, 148, 122], petals: [146, 124, 186] },
    { name: "Allium", habit: "clump", likes: [8, 4, 5], ground: SOIL, leaves: [2, 3.5, .9, .7], stems: [1, 7.5, .15], bloom: [0, 0], size: 1, room: 4, life: 600, seeds: "shakes", leaf: G2, petals: [170, 116, 168], middle: [186, 140, 184] },
    { name: "White clover", habit: "creep", likes: [7, 5, 6], ground: SOIL, leaves: [2, 6], up: [.35, 1], bloom: [0, 0, 1, 1], heads: 3, room: 7, life: 500, seeds: "drops", self: .05, fixes: true, leaf: [88, 130, 72], petals: [224, 214, 204] },
    { name: "Oat grass", habit: "clump", likes: [7, 5, 7], ground: SOIL, leaves: [3, 5, .8, .9], stems: [2, 9, .3], bloom: [2, 1, 1.6, 2, .7], room: 5, life: 700, seeds: "blows", falls: 30, wind: true, leaf: [128, 148, 82], petals: [198, 184, 132] },
    // Shade.
    { name: "Male fern", habit: "frond", likes: [5, 6, 5], ground: SOIL, leaves: [5, 13, .75, 1.1], room: 12, life: 1800, leaf: [84, 128, 70], petals: [84, 128, 70] },
    { name: "Bluebell", habit: "clump", likes: [5, 5, 6], ground: SOIL, leaves: [3, 3, 1, .6], stems: [1, 5, .3], bloom: [3, 0, 1.3, 1], shape: "bell", room: 3, life: 700, seeds: "shakes", leaf: G2, petals: [104, 118, 190] },
    { name: "Wood anemone", habit: "clump", likes: [5, 6, 4], ground: SOIL, leaves: [2, 1.6, 1.3], stems: [1, 3, .3], up: [2, 1.4], bloom: [0, 0], size: .7, room: 3, life: 700, seeds: "drops", runs: true, leaf: [90, 128, 78], petals: [232, 228, 226], middle: [222, 200, 110] },
    { name: "Wood sorrel", habit: "creep", likes: [4, 6, 4], ground: SOIL, leaves: [2, 4], up: [.5, 1], bloom: [0, 0, 1, 1], heads: 2, room: 6, life: 800, seeds: "flings", self: .8, leaf: [118, 154, 82], petals: [228, 218, 222] },
    { name: "Ivy", habit: "creep", likes: [4, 5, 6], ground: SOIL | GRAVEL | ROCK, leaves: [2, 24], up: [.6, 1], climbs: true, room: 9, life: 1800, leaf: [66, 96, 62], petals: [66, 96, 62] },
    // Damp ground and the pond's edge.
    { name: "Soft rush", habit: "clump", likes: [7, 7, 4], ground: SOIL | SAND, deep: [0, 1], leaves: [4, 8.5, .35, .2], stems: [2, 9, .2], bloom: [1, 0, 1.2, 1, .8], room: 6, life: 1400, seeds: "drops", wind: true, runs: true, leaf: [86, 124, 68], petals: [132, 98, 62] },
    { name: "Marsh marigold", habit: "clump", likes: [7, 9, 4], ground: SOIL | SAND, deep: [0, 2], leaves: [4, 2.4, 1.2, .3], stems: [2, 3.6, .5], bloom: [0, 1, 1, 2, .7], room: 5, life: 900, seeds: "floats", leaf: [72, 118, 62], petals: [236, 190, 56] },
    { name: "Yellow iris", habit: "clump", likes: [7, 9, 6], ground: SOIL | SAND, deep: [0, 4], leaves: [4, 10, .2, .2], stems: [1, 11, .15], bloom: [1, 0, 3, 1.6, .7], size: .8, room: 7, life: 1500, seeds: "floats", runs: true, leaf: [96, 136, 86], petals: [232, 200, 78] },
    { name: "Purple loosestrife", habit: "clump", likes: [7, 9, 5], ground: SOIL | SAND, deep: [0, 2], leaves: [1, 2, 1], stems: [2, 11, .12], up: [3, 1.5], bloom: [5, 0, 1], room: 5, life: 1200, seeds: "shakes", leaf: G2, petals: [176, 84, 146] },
    { name: "Reed", habit: "clump", likes: [7, 10, 6], ground: SOIL | SAND | GRAVEL, deep: [0, 14], leaves: [1, 7, .2, .5], stems: [3, 18, .1], up: [3, 4.5], bloom: [2, 1, 1, 2, .45], room: 7, life: 1800, seeds: "blows", falls: 7, wind: true, runs: true, leaf: [120, 142, 78], petals: [134, 104, 92] },
    { name: "Bulrush", habit: "clump", likes: [8, 10, 7], ground: SOIL | SAND | GRAVEL, deep: [0, 10], leaves: [4, 14, .16, .3], stems: [1, 16, .1], bloom: [0, 0], shape: "club", room: 7, life: 1800, seeds: "blows", falls: 7, wind: true, runs: true, leaf: [104, 134, 80], petals: [112, 74, 46] },
    // Under and on the water.
    { name: "Water lily", habit: "pad", likes: [7, 11, 4], ground: SOIL | SAND | GRAVEL, deep: [8, 60], leaves: [3, 7], stems: [1, 1.2], bloom: [0, 0], size: 1, shape: "cup", room: 17, life: 1800, seeds: "floats", runs: true, leaf: [82, 132, 84], petals: [236, 208, 216], middle: [240, 214, 130] },
    { name: "Pondweed", habit: "pad", likes: [7, 11, 4], ground: SOIL | SAND | GRAVEL, deep: [5, 45], leaves: [5, 3], stems: [1, 1.6], bloom: [0, 0], room: 12, life: 1200, seeds: "floats", wind: true, runs: true, leaf: [108, 124, 70], petals: [150, 140, 98] },
    { name: "Waterweed", habit: "ribbon", likes: [7, 12, 6], ground: SOIL | SAND | GRAVEL, deep: [9, 400], leaves: [3, 18, .25], room: 8, life: 1200, leaf: [70, 112, 74], petals: [70, 112, 74] },
    { name: "Water moss", habit: "ribbon", likes: [6, 12, 4], ground: GRAVEL | ROCK, deep: [1, 400], leaves: [6, 6, .7], room: 6, life: 1800, leaf: [58, 92, 60], petals: [58, 92, 60] },
];

const leaving = ["drops", "blows", "floats", "flings", "shakes"];
/** The numbers in the order the core expects (the F_ list in core/src/plants.c). */
export const wildNumbers = (k: WildKind) => {
    const [n, long, out, bow] = k.leaves ?? [0, 0], [stems, tall, lean] = k.stems ?? [0, 0], [up, upLong] = k.up ?? [0, 0], [tip, side, gap, stalk, spread] = k.bloom ?? [0, 0];
    return [habits.indexOf(k.habit), n, long, out ?? 0, bow ?? 0, stems, tall, lean ?? 0, up, upLong, tip, side, gap ?? 1, stalk ?? 0, spread ?? .8, k.size ?? 0, shapes.indexOf(k.shape ?? "round"), k.heads ?? 0, k.climbs ? 1 : 0, ...k.likes, k.ground, ...(k.deep ?? [0, 0]), k.room, k.life, k.first ? 1 : 0, ...k.leaf, ...k.petals, ...(k.middle ?? k.petals),
        k.seeds ? 1 + leaving.indexOf(k.seeds) : 0, k.falls ?? 0, k.self ?? .3, k.wind ? 1 : 0, k.once ? 1 : 0, k.runs ? 1 : 0, k.fixes ? 1 : 0];
};
