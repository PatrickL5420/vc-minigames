/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// What stands far behind a garden: two layers of land, built and coloured as the garden's own rock is, but darker, and paler the further off. As in Ma Yuan's
// and Xia Gui's paintings it's clear along the top and lost in mist at the foot, so the middle of the picture stays empty.
// It's scenery: too far off to touch. The air between, and the light, are added as it's drawn (render/gl.ts).

import { byName } from "../materials";
import { hew, type Mark } from "./hew";
import { type Brush, HEIGHT, Land, randoms, WIDTH } from "./index";

/** The top of one fold of land, from left to right. Later ones stand in front. `ink`: how clear it is, 0 to 1. `deep`: how far down the mist begins to close over it. `trees`: how many to a hundred pixels. */
interface Fold { top: Mark[]; ink?: number; deep?: number; trees?: number; soft?: boolean; }
/** `rock` and `brush` are the garden's own. Without a brush the rock lies in beds that dip by `dip`. */
interface Distance { rock: string; brush?: Brush; dip?: number; far: Fold[]; near: Fold[]; }

const places: Record<string, Distance> = {
    // The hill is the host, on the left; the range answers it on the right.
    meadow: {
        rock: "Slate", dip: -1.1,
        far: [{ top: [[250, 262], [320, 226], [372, 184], [408, 170, 1], [430, 178], [466, 146, 1], [492, 140, 1], [516, 168], [560, 196], [640, 214]], deep: 90 }, { top: [[180, 262], [260, 244], [330, 228, 1], [372, 232], [430, 262]], ink: .8, deep: 50 }],
        near: [{ top: [[380, 300], [440, 268], [500, 246], [560, 236], [640, 222]], trees: 9, soft: true, deep: 60 }, { top: [[170, 292], [250, 282], [330, 288], [420, 304]], trees: 7, soft: true, deep: 34 }]
    },
    // High distance: a peak looks down through the gap, off its middle.
    forest: {
        rock: "Slate", dip: 1.15,
        far: [{ top: [[150, 250], [212, 196], [238, 142], [262, 118, 1], [288, 112, 1], [300, 146], [322, 176, 1], [346, 170, 1], [368, 214], [420, 250]], deep: 120 }, { top: [[330, 240], [372, 184], [392, 172, 1], [410, 176, 1], [430, 220], [500, 250]], ink: .8, deep: 80 }],
        near: [{ top: [[140, 250], [190, 238], [232, 252, 1], [262, 292], [330, 318]], trees: 10, deep: 70 }, { top: [[270, 338], [330, 300], [368, 262], [410, 240, 1], [470, 226], [520, 220]], trees: 12, deep: 80 }]
    },
    // Towers of limestone, as they stand along the Li, seen through the arch.
    gorge: {
        rock: "Limestone", dip: .08,
        far: [{ top: [[130, 290], [150, 226], [166, 206, 1], [188, 204, 1], [202, 236], [216, 290]], ink: .8, deep: 80 }, { top: [[250, 300], [268, 196], [284, 164, 1], [312, 160, 1], [330, 190], [346, 300]], deep: 110 }, { top: [[334, 300], [352, 222], [366, 210, 1], [388, 212, 1], [404, 300]], ink: .85, deep: 80 }, { top: [[540, 260], [566, 180], [584, 160, 1], [614, 166, 1], [640, 210]], ink: .9, deep: 90 }],
        near: [{ top: [[372, 330], [398, 262], [416, 236, 1], [448, 232, 1], [468, 262], [486, 330]], trees: 8, deep: 90 }, { top: [[296, 340], [330, 306], [362, 298, 1], [402, 318], [440, 340]], trees: 12, deep: 40 }, { top: [[470, 330], [530, 262], [580, 238, 1], [640, 232]], trees: 9, deep: 70 }]
    },
    // Tables and a tower, level where the cliffs are steps.
    canyon: {
        rock: "Sandstone", dip: .05,
        far: [{ top: [[190, 240], [236, 232], [250, 180, 1], [268, 174, 1], [336, 176, 1], [348, 184, 1], [360, 226], [420, 244]], deep: 90 }, { top: [[366, 246], [384, 236], [390, 192, 1], [406, 188, 1], [412, 238], [440, 250]], ink: .85, deep: 60 }, { top: [[420, 240], [470, 232], [482, 206, 1], [560, 202, 1], [572, 230], [640, 238]], ink: .8, deep: 60 }],
        near: [{ top: [[270, 312], [316, 300], [330, 254, 1], [350, 248, 1], [420, 252, 1], [434, 296], [500, 308]], deep: 70 }, { top: [[180, 304], [250, 298], [300, 312], [380, 326]], ink: .8, deep: 40, trees: 5 }]
    },
    // One cone of ash and lava, whose sides sweep down like a fan.
    springs: {
        rock: "Basalt", dip: .12,
        far: [{ top: [[150, 262], [260, 232], [328, 188], [372, 136], [392, 112, 1], [404, 116, 1], [418, 111, 1], [440, 142], [482, 192], [550, 232], [640, 256]], deep: 130, soft: true }],
        near: [{ top: [[400, 290], [450, 262], [488, 238, 1], [520, 232], [560, 246], [640, 236]], trees: 9, deep: 60 }, { top: [[130, 206], [180, 212, 1], [220, 236], [290, 262], [350, 292]], trees: 9, deep: 50 }]
    },
    // Level distance over the pond, and a paler headland that leans the way the slabs do.
    downs: {
        rock: "Chalk", brush: "dry",
        far: [{ top: [[-10, 206], [60, 178], [120, 166, 1], [146, 176, 1], [170, 214], [230, 236], [330, 246], [420, 250]], deep: 80 }, { top: [[180, 262], [250, 226], [296, 200, 1], [330, 192], [400, 180]], ink: .8, deep: 70 }],
        near: [{ top: [[200, 306], [236, 276], [252, 240, 1], [280, 228, 1], [318, 232], [400, 220]], deep: 80, trees: 5 }, { top: [[-10, 270], [50, 262], [130, 268], [190, 290], [270, 312]], trees: 8, soft: true, deep: 44 }]
    },
    // Islands. The haze at their feet is the edge of the sea.
    shore: {
        rock: "Granite", dip: .3,
        far: [{ top: [[70, 300], [116, 262], [148, 224, 1], [178, 218, 1], [196, 238], [240, 256, 1], [270, 262], [310, 300]], deep: 60 }, { top: [[440, 304], [470, 288], [488, 262, 1], [512, 256, 1], [530, 276], [570, 290], [600, 304]], ink: .85, deep: 36 }],
        near: [{ top: [[214, 306], [240, 290], [254, 250, 1], [276, 244, 1], [292, 262], [306, 288], [322, 306]], deep: 50, trees: 6 }, { top: [[318, 306], [330, 280, 1], [346, 276, 1], [356, 306]], ink: .85, deep: 28 }, { top: [[584, 306], [600, 250], [612, 236, 1], [640, 230]], trees: 5, deep: 60 }]
    },
    // Low banks far across the water, as Ni Zan keeps them.
    steppe: {
        rock: "Loess rock", brush: "belt",
        far: [{ top: [[120, 252], [200, 238], [262, 214, 1], [330, 208], [372, 212, 1], [404, 232], [470, 238, 1], [560, 222], [640, 214]], deep: 60 }],
        near: [{ top: [[340, 306], [396, 290], [420, 270, 1], [474, 262], [540, 256], [640, 250]], deep: 44, trees: 3 }, { top: [[180, 288], [250, 284], [300, 292, 1], [350, 306], [400, 316]], deep: 28, trees: 5 }]
    },
    // Two pale spires beside the crown, and a ridge that slides down to nothing across the bog.
    moor: {
        rock: "Granite", brush: "axe",
        far: [{ top: [[258, 230], [274, 156], [286, 132, 1], [298, 130, 1], [310, 176], [318, 230]], ink: .8, deep: 80 }, { top: [[304, 230], [318, 128], [328, 92, 1], [344, 88, 1], [354, 118], [364, 150, 1], [376, 154, 1], [390, 230]], ink: .9, deep: 110 }, { top: [[440, 262], [520, 236], [576, 206, 1], [604, 200], [640, 186]], ink: .75, deep: 60 }],
        near: [{ top: [[360, 316], [430, 296], [480, 266, 1], [520, 258], [562, 226, 1], [596, 220], [640, 208]], trees: 5, deep: 74 }, { top: [[220, 288], [280, 284, 1], [310, 300], [380, 316]], trees: 6, deep: 30 }]
    },
    // Peak behind peak between host and guest, after Qu Ding.
    mountain: {
        rock: "Limestone", brush: "rain",
        far: [{ top: [[60, 190], [76, 118], [90, 92, 1], [108, 90, 1], [130, 150]], ink: .8, deep: 90 }, { top: [[300, 240], [330, 154], [348, 128, 1], [364, 126, 1], [380, 160], [394, 240]], ink: .8, deep: 100 }, { top: [[366, 250], [392, 132], [406, 100, 1], [428, 94, 1], [442, 124], [456, 142, 1], [472, 144, 1], [492, 230]], deep: 130 }, { top: [[540, 200], [576, 142], [592, 126, 1], [614, 128, 1], [640, 164]], ink: .85, deep: 80 }],
        near: [{ top: [[330, 300], [360, 236], [380, 208, 1], [404, 204, 1], [420, 236], [440, 268], [480, 300]], trees: 8, deep: 90 }, { top: [[400, 310], [432, 262], [452, 238, 1], [480, 232], [520, 250]], trees: 8, deep: 70 }, { top: [[560, 240], [600, 196], [618, 186, 1], [640, 190]], trees: 8, deep: 60 }]
    },
    // Borrowed scenery: a dry garden takes in the hills beyond its wall.
    dry: {
        rock: "Slate", dip: .9,
        far: [{ top: [[120, 232], [220, 206], [290, 160], [326, 134, 1], [352, 130, 1], [384, 162], [440, 190, 1], [470, 186], [540, 214], [640, 226]], deep: 100 }],
        near: [{ top: [[-10, 214], [70, 226], [150, 246], [240, 266], [330, 276]], trees: 10, soft: true, deep: 50 }, { top: [[270, 280], [360, 262], [450, 246], [540, 240], [650, 226]], trees: 10, soft: true, deep: 50 }]
    }
};

/**
 * The land behind a garden, four bytes to a pixel: the colour of the rock, and how much of it shows through the air in front of it. None is open sky.
 * `color` gives every pixel of a painted land the look its rock has.
 */
export function paintDistance(name: string, seed: number, flip: boolean, color: (land: Land) => Uint8Array) {
    const out = new Uint8Array(WIDTH * HEIGHT * 4), random = randoms(seed * 7 + 11), from = (a: number, b: number) => a + random() * (b - a), place = places[name]; for (let k = 0; k < 8; k++) random();
    if (!place) return out;
    const under = new Float32Array(WIDTH * HEIGHT * 4), [earth, turf, leaf] = ["Dirt", "Moss", "Grass"].map(m => byName(m).color);
    [place.far, place.near].forEach((folds, layer) => {
        const land = new Land(random), cover = new Float32Array(WIDTH * HEIGHT), shows = new Float32Array(WIDTH * HEIGHT), over = new Map<number, number[]>(), clear = layer ? .66 : .4; land.rock = place.rock;
        for (const { top, ink = 1, deep = 80, trees = 0, soft = false } of folds) {
            const dx = from(-7, 7), dy = from(-6, 6), marks = top.map(([x, y, k]) => [x + dx + (k ? from(-3, 3) : from(-6, 6)), y + dy + (k ? from(-3, 3) : from(-5, 5)), k] as Mark), n = marks.length - 1, before = land.fold.slice(); if (top[0][0] <= 0) marks[0][0] = -40; if (top[n][0] >= WIDTH) marks[n][0] = WIDTH + 40;
            const shut = (m: Mark[]): Mark[] => [[m[0][0], HEIGHT + 20], [m[0][0], m[0][1], 1], ...m.slice(1, -1), [m[m.length - 1][0], m[m.length - 1][1], 1], [m[m.length - 1][0], HEIGHT + 20]], peak = marks.reduce((a, b) => b[1] < a[1] ? b : a);
            if (place.brush) {
                land.boulder(shut(marks), place.brush, { cap: soft ? 5 : 0, turn: from(-.1, .1), dark: 6 });
                // A fold in front of it, lower down, as the big ones have.
                const lean = from(-.3, .3), x = peak[0] + from(-26, 26), y = peak[1] + deep * from(.3, .45), w = Math.min(60, (marks[n][0] - marks[0][0]) * .22);
                if (!soft && w > 14) land.boulder([[x - w * 1.5, HEIGHT + 20], [x - w, y + 60], [x - w * .4, y + 6, 1], [x + w * .2, y, 1], [x + w * .8, y + 50], [x + w * 1.4, HEIGHT + 20]], place.brush, { turn: lean });
            } else {
                land.crag(hew(shut(marks), random, 0, soft ? .8 : .7), place.dip ?? 0, 1.2);
                // Slabs before it, each a step lower.
                for (let k = 0; k < n; k++) if (marks[k][2] && marks[k + 1][2]) { const [a, y] = marks[k], [b, z] = marks[k + 1], w = b - a, s = random() < .5 ? -1 : 1, x = a + w * (.5 + s * .4), t = w * from(.3, .5) + 5, h = Math.max(y, z) + deep * from(.2, .4); land.crag([[x - t - 7, HEIGHT + 20], [x - t, h + 7], [x - t + 5, h], [x + t - 4, h + from(-3, 3)], [x + t, h + 8], [x + t + 7, HEIGHT + 20]], (place.dip ?? 0) + from(-.12, .12), 1.2); }
            }
            const crest = new Int16Array(WIDTH).fill(HEIGHT), even = new Float32Array(WIDTH), mine = (o: number) => land.fold[o] !== before[o]; for (let x = 0; x < WIDTH; x++) for (let y = 0; y < HEIGHT; y++) if (mine(y * WIDTH + x)) { crest[x] = y; break; }
            let first = 0, last = WIDTH - 1; while (first < last && crest[first] === HEIGHT) first++; while (last > first && crest[last] === HEIGHT) last--;
            for (let x = first; x <= last; x++) { let t = 0; for (let e = -22; e <= 22; e++) t += crest[Math.max(first, Math.min(last, x + e))]; even[x] = Math.min(crest[x], t / 45); }
            for (let x = first; x <= last; x++) {
                // Land that ends within the picture thins out there, as if the mist took it.
                const whole = Math.max(0, Math.min(1, first > 4 ? (x - first) / 46 : 1, last < WIDTH - 5 ? (last - x) / 46 : 1)) ** .8;
                for (let y = crest[x]; y < HEIGHT; y++) { const o = y * WIDTH + x, u = (y - even[x]) / (deep * 1.25), much = 1 - (1 - whole) * Math.min(1, .25 + Math.max(0, u) * 2); if (much <= 0) continue; over.delete(o); shows[o] += (Math.max(.09, ink * clear * Math.exp(-u * u * 1.4)) - shows[o]) * much; cover[o] += (1 - cover[o]) * much; }
                // Earth and turf where it's level enough, thinner than here, for it's far away.
                const a = crest[Math.max(first, x - 3)], b = crest[Math.min(last, x + 3)]; if (Math.abs(a - b) < 6) { const thick = 5 - Math.abs(a - b) * .6 + Math.sin(x * .7); for (let v = 0; v < thick; v++) over.set((crest[x] + v) * WIDTH + x, v < 2 ? turf.map(c => c * (.8 + .3 * random())) : earth.map(c => c * .8)); if (random() < .3) over.set((crest[x] - 1) * WIDTH + x, leaf); }
            }
            // Trees, a few pixels each: they say how far off it is.
            for (let k = (trees || 3) * (last - first) / 100; k > 0; k--) for (let e = 0, x = Math.round(from(first, last)), herd = 1 + Math.floor(random() * 4); e < herd; e++, x += Math.round(from(2, 5))) {
                if (x < 4 || x > WIDTH - 5 || x < first + 3 || x > last - 3 || Math.abs(crest[x + 2] - crest[x - 2]) > 5 || (first > 4 && x < first + 30) || (last < WIDTH - 5 && x > last - 30)) continue;
                const tall = Math.round(from(4, 9) * (layer ? 1.15 : .75)), pine = random() < .5, foot = crest[x] + 1, bright = from(.62, 1);
                for (let v = 0; v < tall; v++) { const t = v / tall, w = t < .25 ? 0 : pine ? Math.round((1 - t) * 2.4 + (v % 2) * .6) : Math.round(Math.sin(Math.PI * (t - .2) / .85) * 2.4 + from(-.4, .4)); for (let u = -w; u <= w; u++) { const y = foot - v, X = x + u, o = y * WIDTH + X; if (y < 0 || X < 0 || X >= WIDTH) continue; over.set(o, t < .25 ? earth.map(c => c * .6) : (pine ? turf.map(c => c * .72) : turf).map(c => c * bright * (u > 0 ? .8 : 1.05))); if (cover[o] < .9) { cover[o] = 1; shows[o] = ink * clear; } } }
            }
        }
        const rock = color(land), dark = layer ? .6 : .56;
        for (let o = 0; o < WIDTH * HEIGHT; o++) {
            const w = cover[o]; if (!w) continue; const c = over.get(o), s = w * shows[o], left = 1 - w;
            for (let q = 0; q < 3; q++) under[o * 4 + q] = under[o * 4 + q] * left + (c ? c[q] : rock[o * 4 + q]) * dark * s; under[o * 4 + 3] = under[o * 4 + 3] * left + s;
        }
    });
    for (let o = 0; o < WIDTH * HEIGHT * 4; o += 4) { const s = under[o + 3]; if (s > 0) { for (let q = 0; q < 3; q++) out[o + q] = Math.min(255, under[o + q] / s); out[o + 3] = Math.round(s * 255); } }
    if (flip) { const row = new Uint32Array(out.buffer); for (let y = 0; y < HEIGHT; y++) row.subarray(y * WIDTH, (y + 1) * WIDTH).reverse(); }
    return out;
}
