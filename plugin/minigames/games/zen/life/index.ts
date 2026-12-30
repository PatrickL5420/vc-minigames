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
    /** The colour of its bark, on thin branches and on thick ones. None: the plain colour of wood. */
    skin?: [Colour, Colour];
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
    // For the next five, how well they bear shade is from Niinemets and Valladares (2006), and how fast their seed falls from Heydel's measurements (Frankfurt, 2016).
    // Broad and dense, with smooth silver-grey bark. The best of them all at living in shade.
    { name: "Beech", height: 92, lead: .53, leadOld: .45, vigour: 1.9, angle: .85, twigAngle: .8, light: .3, wander: .2, up: [.26, .08, .02], shade: 0.24, cone: 0, bare: .26, shed: .14, pairs: false, shoot: 3, leafSize: 2.7, leafFill: 15, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, sun: 0.15, lean: 0.22, wood: [.14, .7, .7, .5], bark: [6, .3, 0, 5, .1, 0], skin: [[112, 98, 88], [158, 156, 150]], color: [86, 126, 62], second: [116, 152, 72],
        // Tassels in spring; three-sided nuts, two to a husk that opens in autumn. Leaves turn copper.
        flowers: { turns: [190, 112, 54], share: .06, crowded: true, bloom: .08, keeps: 18, ripens: 244, hangs: 60, bees: 0, self: .05, sexes: 1, most: 30, color: [[142, 150, 92], [196, 186, 116]], fruit: [[138, 150, 84], [134, 88, 54]] } },
    // A fluted grey trunk and a crown of many rising branches.
    { name: "Hornbeam", height: 78, lead: .52, leadOld: .44, vigour: 2, angle: .75, twigAngle: .75, light: .38, wander: .3, up: [.24, .12, .05], shade: 0.21, cone: 0, bare: .2, shed: .17, pairs: false, shoot: 3, leafSize: 2.4, leafFill: 13, leafDeep: 4, twig: 0.28, pipe: 2.15, backBuds: true, sun: 0.18, lean: 0.3, wood: [.18, .4, .6, 1], bark: [3, .9, 0, 3, .35, 0], skin: [[104, 86, 74], [132, 130, 124]], color: [94, 134, 66], second: [122, 156, 76],
        // Catkins with the first leaves; each nut hangs from a three-lobed wing.
        flowers: { turns: [206, 164, 70], share: .1, crowded: true, bloom: .08, keeps: 20, ripens: 266, hangs: 80, falls: 33, bees: 0, self: .05, sexes: 1, most: 40, color: [[150, 158, 92], [194, 178, 104]], fruit: [[156, 182, 98], [186, 150, 88]] } },
    // A slim white stem with dark cracks, a light crown and hanging twigs. First on bare ground, and it needs the sun.
    { name: "Silver birch", height: 88, lead: .56, leadOld: .48, vigour: 2.2, angle: 1, twigAngle: .8, light: .3, wander: .22, up: [.3, .04, -.05], shade: 0.11, cone: .55, bare: .26, shed: .2, pairs: false, shoot: 3, leafSize: 2.3, leafFill: 10, leafDeep: 5, twig: 0.29, pipe: 2.2, backBuds: false, sun: 0.22, lean: 0.25, wood: [.41, .12, .7, 1.1], bark: [1.6, 0, 1.5, 3, .8, 0], skin: [[120, 82, 62], [226, 220, 206]], color: [116, 148, 74], second: [146, 170, 88],
        // Catkins as the leaves come; seed so light it goes far, ripe in late summer.
        flowers: { turns: [222, 182, 72], share: .12, crowded: true, bloom: .08, keeps: 20, ripens: 178, hangs: 60, falls: 11, bees: 0, self: .05, sexes: 1, most: 40, color: [[158, 160, 86], [198, 164, 84]], fruit: [[150, 166, 90], [156, 122, 78]] } },
    // Dark bark, an upright young crown, and roots that stand in water.
    { name: "Alder", height: 80, lead: .57, leadOld: .47, vigour: 2.2, angle: 1, twigAngle: .8, light: .32, wander: .3, up: [.28, .05, .04], shade: 0.18, cone: .7, bare: .22, shed: .26, pairs: false, shoot: 3, leafSize: 2.6, leafFill: 12, leafDeep: 4, twig: 0.3, pipe: 2.2, backBuds: true, sun: 0.2, lean: 0.3, wood: [.3, .15, .7, 1.4], bark: [1.8, 1.2, .3, 2, .85, 0], skin: [[98, 88, 66], [92, 82, 74]], color: [70, 112, 58], second: [92, 134, 66],
        // Purple-brown catkins before the leaves. Woody little cones hold the seed into winter, and the leaves fall green.
        flowers: { turns: [96, 118, 62], share: .16, crowded: true, bloom: .09, keeps: 24, ripens: 310, hangs: 150, falls: 73, bees: 0, self: .05, sexes: 1, most: 44, color: [[142, 74, 76], [168, 112, 74]], fruit: [[108, 134, 74], [82, 62, 50]] } },
    // Level branches in open tiers. The one conifer here that turns gold and drops its needles.
    { name: "Larch", height: 95, lead: .63, leadOld: .54, vigour: 1.9, angle: 1.35, twigAngle: .8, light: .16, wander: .2, up: [.36, .04, -.05], shade: 0.11, cone: .42, bare: .18, shed: .24, pairs: false, shoot: 3, leafSize: 2.2, leafFill: 10, leafDeep: 5, twig: 0.28, pipe: 2.2, backBuds: true, sun: 0.2, lean: 0.25, wood: [.52, .15, .9, .45], bark: [2, 1, .5, 2, .8, 0], skin: [[176, 138, 94], [138, 98, 76]], color: [124, 158, 84], second: [150, 180, 100],
        // Small rose-red cones before the needles are full, brown by autumn, and kept for years.
        flowers: { turns: [224, 172, 62], share: .1, crowded: true, bloom: .08, keeps: 20, ripens: 222, hangs: 260, falls: 27, bees: 0, self: .1, sexes: 1, most: 34, color: [[198, 92, 112], [206, 186, 104]], fruit: [[150, 146, 90], [132, 96, 70]] } },
    // Four for the second five gardens. How well the first three bear shade is from the same table: 1.72, 1.93 and 2.73. The almond's is judged.
    // Low, dense and wide, with stems that sweep along the ground before they rise: it bends under snow instead of breaking.
    { name: "Mountain pine", height: 48, lead: .5, leadOld: .43, vigour: 1.5, angle: 1.25, twigAngle: .8, light: .24, wander: .4, up: [.12, .12, .1], shade: 0.2, cone: 0, bare: .12, shed: .15, pairs: false, shoot: 2, leafSize: 2.4, leafFill: 15, leafDeep: 4, twig: 0.33, pipe: 2.2, backBuds: false, sun: 0.22, lean: 0.75, wood: [.47, .2, 1.1, .45], bark: [1.9, .8, .8, 2, .8, 0], skin: [[128, 104, 86], [92, 78, 72]], color: [54, 88, 58], second: [76, 112, 70],
        flowers: { share: .08, bloom: .06, keeps: 22, ripens: 900, hangs: 80, falls: 27, bees: 0, self: .1, sexes: 1, most: 14, color: [[178, 88, 112], [214, 186, 104]], fruit: [[124, 122, 84], [142, 100, 68]] } },
    // A small, thorny tree with a dense crown, leaning away from the wind. White with blossom, then red with haws.
    { name: "Hawthorn", height: 56, lead: .5, leadOld: .43, vigour: 1.9, angle: 1, twigAngle: .9, light: .34, wander: .46, up: [.16, .06, .04], shade: 0.18, cone: 0, bare: .22, shed: .2, pairs: false, shoot: 2, leafSize: 2.2, leafFill: 12, leafDeep: 4, twig: 0.31, pipe: 2.15, backBuds: true, sun: 0.2, lean: 0.6, wood: [.43, .5, .7, 1.2], bark: [1.4, 1, .6, 2, .6, 0], skin: [[110, 92, 78], [112, 104, 94]], color: [88, 126, 60], second: [116, 150, 72],
        flowers: { turns: [198, 122, 58], share: .7, crowded: true, bloom: .1, keeps: 34, ripens: 230, hangs: 170, bees: 1, self: .05, sexes: 0, most: 60, birds: true, color: [[238, 232, 226], [250, 246, 240]], fruit: [[134, 144, 70], [176, 32, 38]] } },
    // Slender and open, with feathery leaves, cream flowers, and bunches of scarlet berries into the autumn.
    { name: "Rowan", height: 72, lead: .55, leadOld: .47, vigour: 2, angle: .85, twigAngle: .8, light: .36, wander: .28, up: [.26, .1, .02], shade: 0.14, cone: 0, bare: .24, shed: .22, pairs: false, shoot: 3, leafSize: 2.5, leafFill: 11, leafDeep: 5, twig: 0.29, pipe: 2.2, backBuds: true, sun: 0.22, lean: 0.35, wood: [.3, .4, .7, 1.3], bark: [4, .4, .6, 4, .25, 0], skin: [[122, 104, 90], [146, 140, 130]], color: [96, 138, 68], second: [126, 160, 80],
        flowers: { turns: [214, 92, 52], share: .4, crowded: true, bloom: .09, keeps: 28, ripens: 170, hangs: 200, birds: true, bees: 1, self: .05, sexes: 0, most: 60, color: [[232, 226, 196], [246, 240, 218]], fruit: [[200, 166, 70], [220, 60, 34]] } },
    // Hardly more than a bush, with many stems: pink all over before its leaves are out.
    { name: "Dwarf almond", height: 34, lead: .47, leadOld: .42, vigour: 2, angle: .7, twigAngle: .7, light: .36, wander: .3, up: [.18, .14, .06], shade: 0.13, cone: 0, bare: .06, shed: .2, pairs: false, shoot: 2, leafSize: 2, leafFill: 10, leafDeep: 4, twig: 0.3, pipe: 2.15, backBuds: true, sun: 0.2, lean: 0.4, wood: [.5, .6, .8, 1.2], bark: [2.4, .3, .5, 3, .3, 0], skin: [[136, 104, 86], [120, 104, 94]], color: [120, 152, 82], second: [146, 172, 96],
        flowers: { turns: [212, 150, 64], share: 1, crowded: true, bloom: .12, keeps: 40, ripens: 190, hangs: 90, bees: 1, self: 0, sexes: 0, most: 24, color: [[232, 116, 156], [248, 168, 192]], fruit: [[162, 170, 104], [170, 132, 88]] } },
];

/** The numbers in the order the core expects (the K_ list in core/src/plants.c). */
export const kindNumbers = (k: TreeKind) => [k.height, k.lead, k.leadOld, k.vigour, k.angle, k.twigAngle, k.light, k.wander, ...k.up, k.shade, k.cone, k.bare, k.shed, k.pairs ? 1 : 0, k.shoot, k.leafSize, k.leafFill, k.leafDeep, k.twig, k.pipe, k.backBuds ? 1 : 0, k.fall ?? 0.0002, k.sun, k.lean, ...k.color, ...(k.second ?? k.color), ...flowerNumbers(k.flowers, k.color), ...k.wood, ...k.bark, ...(k.skin ?? [[0, 0, 0], [0, 0, 0]]).flat()];
const flowerNumbers = (f: Flowers, leaf: Colour) => [f.turns ? 1 : 0, f.share, f.crowded ? 1 : 0, f.bloom, f.keeps, f.ripens, f.hangs, f.falls ?? 0, f.bees, f.self, f.sexes, f.most, f.birds ? 1 : 0, ...f.color[0], ...f.color[1], ...f.fruit[0], ...f.fruit[1], ...(f.turns ?? leaf)];

// Wild plants. One kind of seed holds them all: what comes up is what suits the spot. Each kind is only numbers: how it's
// built, and where it likes to live. To add one, add an entry (96 at most; the first is the turf).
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
/** Gardens with plants of their own. */
export const HOMES = ["downs", "steppe", "mountain"] as const;
export type Home = typeof HOMES[number];

const SOIL = 1, SAND = 2, GRAVEL = 4, ROCK = 8, PEAT = 16;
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
    /** Only in the sea, where `likes` gives the share of its time under water, out of 12, in place of damp. Or on land, but only by the sea. */
    salt?: "sea" | "coast";
    /** The garden it belongs to, if it isn't found everywhere. */
    home?: Home;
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
    // For the first new gardens. Water meadow and stream side.
    { name: "Meadowsweet", habit: "clump", likes: [7, 8, 5], ground: SOIL, deep: [0, 1], leaves: [2, 3, 1.1, .4], stems: [2, 9, .2], up: [2, 2.4], bloom: [2, 1, .6, 1.4, .8], room: 6, life: 1200, seeds: "floats", self: .2, leaf: [84, 120, 70], petals: [236, 226, 196] },
    { name: "Ragged robin", habit: "clump", likes: [7, 9, 4], ground: SOIL, deep: [0, 1], leaves: [3, 2, 1.1, .3], stems: [2, 6, .25], up: [1, 1.4], bloom: [0, 1, 1, 1.8, .8], room: 4, life: 700, seeds: "shakes", self: .2, leaf: [94, 126, 84], petals: [214, 112, 152] },
    { name: "Water forget-me-not", habit: "clump", likes: [7, 9, 6], ground: SOIL | SAND | GRAVEL, deep: [0, 3], leaves: [2, 1.6, 1.3, .4], stems: [3, 3.6, .7], up: [1, 1.2], bloom: [1, 0, 1, 1, .6], room: 5, life: 800, seeds: "floats", self: .5, runs: true, leaf: [96, 138, 80], petals: [118, 158, 214], middle: [236, 208, 104] },
    { name: "Great horsetail", habit: "clump", likes: [6, 8, 6], ground: SOIL | GRAVEL, deep: [0, 1], stems: [2, 10, .08], up: [6, 1.8], bloom: [0, 0], size: .4, shape: "club", room: 5, life: 1500, runs: true, wind: true, leaf: [122, 154, 96], petals: [178, 150, 106] },
    { name: "Pendulous sedge", habit: "clump", likes: [5, 8, 6], ground: SOIL, leaves: [6, 8, .8, 1.1], stems: [2, 10, .5], bloom: [1, 0, 1.6, 1.6, 1.4], room: 9, life: 1700, seeds: "drops", self: .6, wind: true, leaf: [82, 122, 62], petals: [146, 120, 70] },
    // Woodland and its edges.
    { name: "Foxglove", habit: "clump", likes: [6, 6, 5], ground: SOIL | GRAVEL, leaves: [4, 3, 1.1, .5], stems: [1, 13, .08], up: [2, 1.8], bloom: [4, 0, 1.1, .6], size: .5, shape: "bell", room: 5, life: 520, first: true, seeds: "shakes", self: .3, once: true, leaf: [104, 134, 88], petals: [196, 98, 156], middle: [236, 206, 222] },
    { name: "Ramsons", habit: "clump", likes: [4, 6, 7], ground: SOIL, leaves: [3, 4, .8, .7], stems: [1, 5, .2], bloom: [0, 0], size: .95, room: 4, life: 800, seeds: "drops", self: .4, runs: true, leaf: [96, 146, 74], petals: [238, 238, 226] },
    { name: "Primrose", habit: "clump", likes: [5, 5, 4], ground: SOIL, leaves: [5, 2, 1.2, .4], stems: [3, 2, .5], bloom: [0, 0], size: .7, room: 4, life: 1200, seeds: "drops", self: .02, leaf: [112, 146, 78], petals: [240, 230, 154], middle: [226, 188, 74] },
    { name: "Columbine", habit: "clump", likes: [6, 4, 5], ground: SOIL | GRAVEL, leaves: [3, 2.4, 1, .4], stems: [2, 7, .2], up: [1, 1.6], bloom: [0, 1, 1.2, 2, .6], shape: "bell", room: 4, life: 800, seeds: "shakes", self: .4, leaf: [104, 134, 106], petals: [112, 98, 176] },
    // Rock, cracks and the mouths of caves.
    { name: "Hart's-tongue", habit: "clump", likes: [4, 5, 5], ground: SOIL | GRAVEL | ROCK, leaves: [5, 6.5, .9, .8], room: 7, life: 1700, leaf: [78, 138, 66], petals: [78, 138, 66] },
    { name: "Maidenhair spleenwort", habit: "frond", likes: [5, 3, 2], ground: GRAVEL | ROCK, leaves: [5, 3.6, 1.1, .5], room: 5, life: 1500, leaf: [86, 126, 74], petals: [86, 126, 74] },
    { name: "Maidenhair fern", habit: "frond", likes: [4, 7, 3], ground: SAND | GRAVEL | ROCK, leaves: [4, 5.5, 1.2, 1.4], room: 7, life: 1700, leaf: [122, 168, 92], petals: [122, 168, 92] },
    { name: "Herb robert", habit: "clump", likes: [5, 6, 6], ground: SOIL | GRAVEL | ROCK, leaves: [3, 1.8, 1.2, .3], stems: [2, 3.6, .6], up: [1, 1.4], bloom: [0, 1, 1, 1.6, .8], room: 4, life: 300, first: true, seeds: "flings", self: .9, leaf: [122, 118, 70], petals: [222, 128, 164] },
    // Dry, open ground.
    { name: "Common rock-rose", habit: "creep", likes: [7, 4, 2], ground: SOIL | SAND | GRAVEL, leaves: [2, 6], up: [.35, 1], bloom: [0, 0, 1, 1], heads: 4, room: 8, life: 1500, seeds: "drops", self: .1, leaf: [94, 118, 76], petals: [240, 206, 78] },
    { name: "Harebell", habit: "clump", likes: [7, 4, 2], ground: SOIL | SAND | GRAVEL, leaves: [2, 1.6, 1.2], stems: [2, 5.5, .35], bloom: [0, 1, 1.2, 1.6, .7], shape: "bell", room: 3, life: 800, seeds: "shakes", self: .1, leaf: [112, 138, 90], petals: [136, 146, 212] },
    { name: "Field wormwood", habit: "clump", likes: [8, 3, 5], ground: SOIL | SAND | GRAVEL, leaves: [4, 3, .9, .3], stems: [3, 7, .4], up: [3, 1.6], bloom: [2, 1, .8, 1, .5], room: 7, life: 1500, seeds: "drops", self: .5, wind: true, leaf: [146, 156, 126], petals: [176, 154, 100] },
    { name: "Crested hair-grass", habit: "clump", likes: [8, 4, 2], ground: SOIL | SAND | GRAVEL, leaves: [6, 4, 1, .4], stems: [3, 6.5, .3], bloom: [3, 0, .8, .6], room: 5, life: 1200, seeds: "drops", self: .1, wind: true, leaf: [136, 154, 110], petals: [208, 196, 150] },
    { name: "Blue moor grass", habit: "clump", likes: [7, 6, 2], ground: GRAVEL | ROCK, leaves: [5, 4, .9, .7], stems: [2, 5.5, .3], bloom: [0, 0], size: .5, shape: "club", room: 5, life: 1500, first: true, seeds: "drops", self: .1, wind: true, leaf: [112, 142, 116], petals: [128, 118, 158] },
    // For the second five gardens. Chalk, moor and shore are from the same table; the steppe, gentian and edelweiss from its Austrian counterpart (Karrer and others, 2024).
    // Thin turf over chalk.
    { name: "Horseshoe vetch", home: "downs", habit: "creep", likes: [8, 3, 2], ground: SOIL | GRAVEL | ROCK, leaves: [2, 6], up: [.4, 1], bloom: [0, 0, 1, 1], heads: 6, room: 7, life: 1300, seeds: "drops", self: .05, fixes: true, leaf: [98, 128, 78], petals: [242, 204, 62] },
    { name: "Pyramidal orchid", home: "downs", habit: "clump", likes: [8, 4, 3], ground: SOIL, leaves: [3, 2.6, .8, .5], stems: [1, 6.5, .1], bloom: [3, 0, .5, .8, .9], size: .5, room: 4, life: 800, seeds: "blows", falls: 6, self: .05, leaf: [106, 140, 84], petals: [214, 84, 150] },
    { name: "Pasqueflower", home: "downs", habit: "clump", likes: [7, 3, 3], ground: SOIL | GRAVEL, leaves: [4, 2.2, 1.1, .5], stems: [2, 3.6, .35], bloom: [0, 0], size: 1, shape: "cup", room: 5, life: 1500, seeds: "blows", falls: 14, self: .3, leaf: [126, 146, 106], petals: [132, 92, 176], middle: [236, 198, 74] },
    // Moor and bog.
    { name: "Heather", habit: "clump", likes: [7, 6, 2], ground: PEAT | SAND, leaves: [2, 2, 1, .2], stems: [6, 5, .85], up: [3, 1.1], bloom: [3, 0, .8], room: 5, life: 1800, seeds: "drops", self: .2, leaf: [92, 104, 66], petals: [178, 104, 164] },
    { name: "Cotton grass", habit: "clump", likes: [8, 9, 1], ground: PEAT, deep: [0, 4], leaves: [3, 6, .3, .3], stems: [3, 8.5, .22], bloom: [0, 0], size: 1, room: 5, life: 1300, seeds: "blows", falls: 7, self: .3, wind: true, runs: true, leaf: [116, 134, 84], petals: [244, 242, 232] },
    { name: "Round-leaved sundew", habit: "clump", likes: [8, 9, 1], ground: PEAT, leaves: [6, 1.6, 1.25, .1], stems: [1, 3.6, .1], bloom: [3, 0, .8, .4], size: .3, room: 3, life: 700, seeds: "drops", self: .9, first: true, leaf: [206, 84, 66], petals: [240, 232, 226] },
    { name: "Bog asphodel", habit: "clump", likes: [8, 9, 1], ground: PEAT, deep: [0, 1], leaves: [3, 3.4, .6, .4], stems: [1, 6, .1], bloom: [4, 0, .8, .7], size: .5, room: 3, life: 1200, seeds: "shakes", self: .4, runs: true, leaf: [146, 148, 72], petals: [240, 186, 62] },
    { name: "Bog moss", habit: "creep", likes: [7, 9, 1], ground: PEAT, deep: [0, 3], leaves: [2, 9], up: [.95, 1.4], room: 6, life: 1800, leaf: [148, 160, 74], petals: [148, 160, 74] },
    { name: "Red bog moss", habit: "creep", likes: [8, 8, 1], ground: PEAT, leaves: [2, 7], up: [.95, 1.4], room: 6, life: 1800, leaf: [168, 78, 66], petals: [168, 78, 66] },
    // High mountain turf, scree and cracks.
    { name: "Trumpet gentian", home: "mountain", habit: "clump", likes: [8, 4, 3], ground: SOIL | GRAVEL, leaves: [5, 1.5, 1.2, .1], stems: [2, 1.8, .4], bloom: [0, 0], size: 1, shape: "cup", room: 4, life: 1500, seeds: "shakes", self: .1, leaf: [90, 128, 74], petals: [48, 72, 190] },
    { name: "Edelweiss", home: "mountain", habit: "clump", likes: [9, 4, 2], ground: SOIL | GRAVEL | ROCK, leaves: [4, 1.6, 1.1, .3], stems: [2, 3, .4], up: [1, 1], bloom: [0, 0], size: 1, room: 4, life: 1100, seeds: "blows", falls: 14, self: .5, leaf: [150, 162, 136], petals: [240, 240, 226], middle: [222, 206, 132] },
    { name: "Moss campion", home: "mountain", habit: "creep", likes: [9, 5, 1], ground: GRAVEL | ROCK | SOIL, leaves: [2, 4], up: [.9, 1], bloom: [0, 0, 1, 1], heads: 7, room: 6, life: 1800, seeds: "shakes", self: .2, first: true, leaf: [104, 140, 74], petals: [232, 122, 168] },
    { name: "Purple saxifrage", home: "mountain", habit: "creep", likes: [8, 6, 2], ground: GRAVEL | ROCK, leaves: [2, 7], up: [.6, 1], bloom: [0, 0, 1, 1], heads: 6, room: 7, life: 1800, seeds: "shakes", self: .4, leaf: [96, 116, 84], petals: [178, 92, 172] },
    // Steppe.
    { name: "Feather grass", home: "steppe", habit: "clump", likes: [8, 2, 2], ground: SOIL | SAND | GRAVEL, leaves: [5, 7, .45, .7], stems: [4, 11, .5], bloom: [2, 0, 1.6, 2.6, .5], room: 7, life: 1700, seeds: "blows", falls: 12, self: .8, wind: true, leaf: [158, 162, 112], petals: [236, 228, 204] },
    { name: "Spring adonis", home: "steppe", habit: "clump", likes: [7, 3, 2], ground: SOIL, leaves: [2, 1.8, 1, .3], stems: [3, 3.4, .5], up: [3, 1.4], bloom: [0, 0], size: 1.1, room: 5, life: 1500, seeds: "drops", self: .1, leaf: [112, 142, 72], petals: [246, 208, 54], middle: [212, 162, 44] },
    { name: "Wild tulip", home: "steppe", habit: "clump", likes: [7, 4, 5], ground: SOIL, leaves: [3, 3.4, .7, .5], stems: [1, 5, .12], bloom: [0, 0], size: 1.1, shape: "cup", room: 4, life: 900, seeds: "shakes", self: .2, runs: true, leaf: [116, 142, 108], petals: [214, 62, 50], middle: [240, 200, 70] },
    { name: "Dwarf iris", home: "steppe", habit: "clump", likes: [9, 2, 2], ground: SOIL | GRAVEL | ROCK, leaves: [5, 3, .6, .2], stems: [2, 2.8, .3], bloom: [0, 0], size: 1, room: 5, life: 1500, seeds: "drops", self: .1, runs: true, leaf: [124, 148, 112], petals: [118, 78, 168], middle: [238, 206, 92] },
    { name: "Steppe sage", home: "steppe", habit: "clump", likes: [8, 3, 4], ground: SOIL, leaves: [4, 2.4, 1.1, .3], stems: [4, 6.5, .4], up: [1, 1.4], bloom: [4, 0, .8], room: 6, life: 1300, seeds: "drops", self: .3, leaf: [112, 134, 94], petals: [110, 84, 184] },
    // The shore. How much of its time each spends under water follows the order they always grow in; channelled wrack is in the air for up to 90% of it (Fish and Fish, 1996). The rest is judged.
    { name: "Rock samphire", habit: "clump", likes: [8, 6, 5], ground: SOIL | GRAVEL | ROCK, leaves: [5, 2.6, 1, .2], stems: [2, 4, .4], up: [2, 1.4], bloom: [5, 0, 0, 1.6, 1.1], room: 5, life: 1500, seeds: "floats", self: .5, salt: "coast", leaf: [120, 158, 116], petals: [222, 220, 142] },
    { name: "Channelled wrack", habit: "ribbon", likes: [8, 1.6, 5], ground: GRAVEL | ROCK, leaves: [6, 4, 1.1], room: 4, life: 1500, salt: "sea", leaf: [150, 128, 56], petals: [150, 128, 56] },
    { name: "Bladder wrack", habit: "ribbon", likes: [7, 5, 5], ground: GRAVEL | ROCK, leaves: [6, 8, .9], room: 5, life: 1500, salt: "sea", leaf: [122, 112, 48], petals: [122, 112, 48] },
    { name: "Serrated wrack", habit: "ribbon", likes: [6, 9, 5], ground: GRAVEL | ROCK, leaves: [5, 11, .7], room: 6, life: 1500, salt: "sea", leaf: [96, 88, 44], petals: [96, 88, 44] },
    { name: "Oarweed", habit: "ribbon", likes: [6, 12, 5], ground: GRAVEL | ROCK, leaves: [4, 24, .35], room: 9, life: 1800, salt: "sea", leaf: [128, 92, 40], petals: [128, 92, 40] },
    { name: "Sea lettuce", habit: "ribbon", likes: [8, 11, 5], ground: GRAVEL | ROCK, leaves: [5, 5, 1], room: 5, life: 500, first: true, salt: "sea", leaf: [126, 184, 74], petals: [126, 184, 74] },
    { name: "Coral weed", habit: "creep", likes: [6, 12, 5], ground: GRAVEL | ROCK, leaves: [2, 12], up: [.8, 1.3], room: 6, life: 1800, salt: "sea", leaf: [222, 132, 156], petals: [222, 132, 156] },
];

const leaving = ["drops", "blows", "floats", "flings", "shakes"];
/** The numbers in the order the core expects (the F_ list in core/src/plants.c). */
export const wildNumbers = (k: WildKind) => {
    const [n, long, out, bow] = k.leaves ?? [0, 0], [stems, tall, lean] = k.stems ?? [0, 0], [up, upLong] = k.up ?? [0, 0], [tip, side, gap, stalk, spread] = k.bloom ?? [0, 0];
    return [habits.indexOf(k.habit), n, long, out ?? 0, bow ?? 0, stems, tall, lean ?? 0, up, upLong, tip, side, gap ?? 1, stalk ?? 0, spread ?? .8, k.size ?? 0, shapes.indexOf(k.shape ?? "round"), k.heads ?? 0, k.climbs ? 1 : 0, ...k.likes, k.ground, ...(k.deep ?? [0, 0]), k.room, k.life, k.first ? 1 : 0, ...k.leaf, ...k.petals, ...(k.middle ?? k.petals),
        k.seeds ? 1 + leaving.indexOf(k.seeds) : 0, k.falls ?? 0, k.self ?? .3, k.wind ? 1 : 0, k.once ? 1 : 0, k.runs ? 1 : 0, k.fixes ? 1 : 0, k.salt ? k.salt === "sea" ? 1 : 2 : 0, k.home ? 1 << HOMES.indexOf(k.home) : 0];
};
