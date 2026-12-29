// The physics, checked without a screen. Each test is a small experiment.
import assert from "node:assert/strict";
import { test } from "node:test";
import { id, run, world, xy, med } from "./lib.mjs";

const floor = put => put(0, 190, 320, 200, "Bedrock");
const wood = id("Wood");
const all = ["Sand", "Dirt", "Bedrock", "Water", "Wood", "Stone", "Gravel", "Grass seed", "Tree seed", "Leaf", "Grass", "Flower seed", "Petal"];
const kept = c => { for (const m of all) { const off = c.amount(id(m)) - c.count_poured(id(m)) + c.count_removed(id(m)); assert.ok(Math.abs(off) < .5, `${m} was made or lost: ${off}`); } assert.equal(c.count_bad(), 0); };
const drag = (c, x0, y0, x1, y1, n) => { for (let i = 1; i <= n; i++) { c.hand_set(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 1, 1); run(c, 1); } };
const drop = (c, x, y) => { c.hand_tool(1, wood, 9, 0); c.hand_set(x, 60, 1, 1); run(c, 20); drag(c, x, 60, x, y, 50); run(c, 20); c.hand_set(x, y, 0, 1); run(c, 90); };
const post = (c, x, ground) => { c.hand_tool(1, wood, 9, 1); c.hand_set(x, 60, 1, 1); run(c, 20); drag(c, x, 60, x, ground - 22, 50); run(c, 20); c.hand_set(x, ground - 22, 0, 1); run(c, 90); };

for (const [m, low, high] of [["Sand", 24, 36], ["Dirt", 32, 42]]) test(`${m.toLowerCase()} makes a pile of a believable slope, then rests`, () => {
    const c = world(floor);
    c.hand_tool(1, id(m), 4, 0);
    for (let i = 0; i < 1700; i++) { c.hand_set(160, 60, i < 700 ? 1 : 0, 1); run(c, 1); }
    const n = c.world_stat(0), [x, y] = xy(c, "grains", n), top = new Float32Array(320).fill(190);
    for (let i = 0; i < n; i++) top[x[i] | 0] = Math.min(top[x[i] | 0], y[i]);
    const peak = Math.min(...top.slice(150, 170)), at = (part, l = 160) => { while (l > 0 && top[l] < 190 - (190 - peak) * part) l--; return l; };
    const slope = Math.atan((top[at(.2)] - top[at(.8)]) / (at(.8) - at(.2))) * 180 / Math.PI;
    assert.ok(slope > low && slope < high, `slope ${slope.toFixed(0)}°`);
    assert.equal(c.world_stat(1), 0, "still awake");
    kept(c);
});

test("a resting pile wakes when it's dug into, and only near the hole", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Sand"); });
    run(c, 120);
    assert.ok(c.world_stat(1) < 200, `${c.world_stat(1)} awake before`);
    c.hand_tool(2, 0, 9, 0);
    for (let i = 0; i < 40; i++) { c.hand_set(160, 155, 1, 1); run(c, 1); }
    const awake = c.world_stat(1);
    assert.ok(awake > 10 && awake < 4000, `${awake} awake`);
    c.hand_set(160, 155, 0, 0); run(c, 300);
    assert.ok(c.world_stat(1) < 100, `${c.world_stat(1)} awake after`);
    kept(c);
});

test("water finds its level through a tunnel", () => {
    const c = world(put => { put(0, 0, 320, 200, "Bedrock"); put(40, 20, 100, 180, null); put(220, 20, 280, 180, null); put(40, 165, 280, 180, null); put(40, 60, 100, 180, "Water"); put(100, 165, 280, 180, "Water"); });
    run(c, 600);
    // It sloshes, so take the average over a while.
    let left = 0, right = 0;
    for (let k = 0; k < 90; k++) { run(c, 10); const [x] = xy(c, "drops", c.world_stat(2)); for (const v of x) if (v < 100) left++; else if (v > 220) right++; }
    assert.ok(Math.abs(left - right) / (left + right) < .12, `${left} against ${right}`);
    kept(c);
});

test("grains stay on the grid: whole cells, one grain in each", () => {
    const c = world(put => { floor(put); put(60, 40, 140, 120, "Sand"); put(200, 150, 320, 190, "Water"); });
    c.place_block(100, 20, .4, 7, 5, id("Stone")); c.place_log(180, 150, .3, 44, wood);
    for (let k = 0; k < 40; k++) {
        if (k === 15) c.hand_tool(0, 0, 15, 0);
        if (k >= 15 && k < 25) drag(c, 100 + k, 170 - k, 101 + k, 169 - k, 10); else { c.hand_set(125, 145, 0, 0); run(c, 10); }
        const n = c.world_stat(0), [x, y] = xy(c, "grains", n), seen = new Set();
        for (let i = 0; i < n; i++) { assert.equal(x[i] % 1, .5); assert.equal(y[i] % 1, .5); seen.add(Math.floor(y[i]) * 320 + Math.floor(x[i])); }
        assert.equal(seen.size, n, "two grains in one cell");
    }
    kept(c);
});

test("dirt dropped from high up lands in a heap; sand splashes further", () => {
    const spread = (m, top) => {
        const c = world(put => { floor(put); put(0, 170, 320, 190, m); for (let y = -12; y <= 12; y++) { const w = Math.floor(Math.sqrt(144 - y * y)); put(160 - w, top + y, 161 + w, top + y + 1, m); } });
        const n = c.world_stat(0), mine = Array.from(xy(c, "grains", n)[1]).flatMap((y, i) => y < 168 ? [i] : []);
        run(c, 260); kept(c);
        const x = xy(c, "grains", n)[0]; return med(mine.map(i => Math.abs(x[i] - 160)), .9);
    };
    const low = spread("Dirt", 150), high = spread("Dirt", 30), sand = spread("Sand", 30);
    assert.ok(high < low * 1.3, `dirt: ${low} from low down, ${high} from high up`);
    assert.ok(sand > high * 1.2, `sand ${sand}, dirt ${high}`);
});

test("a handful of sand comes away whole", () => {
    const c = world(put => { floor(put); put(0, 140, 320, 190, "Sand"); });
    const near = (px, py) => { const [x, y] = xy(c, "grains", c.world_stat(0)); let n = 0; for (let i = 0; i < x.length; i++) if (Math.hypot(x[i] - px, y[i] - py) < 11) n++; return n; };
    run(c, 20); c.hand_tool(0, 0, 12, 0); c.hand_set(120, 152, 1, 1); run(c, 1);
    const took = near(120, 152);
    drag(c, 120, 152, 120, 82, 30); run(c, 40);
    assert.ok(near(120, 82) >= took, `${near(120, 82)} of ${took}`);
    kept(c);
});

test("a handful keeps its shape while it's carried, through air, ground and water", () => {
    const c = world(put => { floor(put); put(0, 140, 160, 190, "Sand"); put(160, 150, 320, 190, "Water"); });
    c.place_block(200, 140, 0, 7, 5, id("Stone"));
    run(c, 30); c.hand_tool(0, 0, 14, 0); c.hand_set(100, 146, 1, 1); run(c, 1);
    const n = c.world_stat(0), place = () => xy(c, "grains", n).map(a => Array.from(a)), [x0, y0] = place();
    const mine = x0.map((x, i) => i).filter(i => Math.hypot(x0[i] - 100, y0[i] - 146) < 13);
    assert.ok(mine.length > 200);
    for (const [x, y, t] of [[100, 60, 20], [40, 90, 8], [60, 160, 20], [130, 100, 10], [230, 175, 25], [300, 60, 6], [180, 40, 12]]) {
        for (let k = 0; k < t + 20; k++) {
            c.hand_set(x, y, 1, 1); run(c, 1);
            const [x1, y1] = place(), dx = x1[mine[0]] - x0[mine[0]], dy = y1[mine[0]] - y0[mine[0]];
            for (const i of mine) assert.ok(x1[i] - x0[i] === dx && y1[i] - y0[i] === dy, "a grain shifted in the hand");
        }
    }
    const [x1] = place(); assert.ok(Math.abs(x1[mine[0]] - x0[mine[0]] - 80) <= 2, "it didn't arrive");
    c.hand_set(180, 40, 0, 1); run(c, 200);
    kept(c);
});

/** Everything drawn above y = 150, as a picture that doesn't depend on where it is. */
const picture = c => {
    c.render();
    const a = new Uint32Array(c.memory.buffer, c.image_ptr(), 320 * 200), p = [];
    for (let i = 0; i < 320 * 150; i++) if (a[i]) p.push([i % 320, Math.floor(i / 320), a[i]]);
    const x0 = Math.min(...p.map(q => q[0])), y0 = Math.min(...p.map(q => q[1]));
    return p.map(([x, y, v]) => `${x - x0},${y - y0},${v}`).join(" ");
};
for (const [what, make] of [["level log", c => c.place_log(100, 60, 0, 66, wood)], ["slanted log", c => c.place_log(100, 60, .4, 66, wood)], ["upright log", c => c.place_log(100, 60, -Math.PI / 2, 66, wood)], ["stone", c => c.place_block(100, 60, .5, 7, 5, id("Stone"))]])
    test(`a ${what} looks exactly the same while it's carried`, () => {
        const c = world(floor), i = make(c); c.hand_tool(0, 0, 9, 0);
        c.hand_set(c.body_get(i, 0), c.body_get(i, 1), 1, 1); run(c, 1);
        const was = picture(c); assert.ok(was.length > 500);
        let [x, y] = [c.body_get(i, 0), c.body_get(i, 1)];
        const turned = c.body_get(i, 2);
        for (const [tx, ty, n] of [[180.3, 90.7, 60], [60.5, 60.2, 12], [250, 70, 8], [140.1, 100.9, 90], [140.1, 100.9, 20]]) {
            for (let k = 1; k <= n; k++) { c.hand_set(x + (tx - x) * k / n, y + (ty - y) * k / n, 1, 1); run(c, 1); assert.ok(picture(c) === was, `changed on the way to ${tx},${ty}, step ${k}`); }
            [x, y] = [tx, ty];
        }
        assert.ok(Math.hypot(c.body_get(i, 0) - 140.1, c.body_get(i, 1) - 100.9) < 1, "it isn't where the hand is");
        assert.ok(Math.abs(c.body_get(i, 2) - turned) < .02);
        c.hand_set(140.1, 100.9, 0, 1); run(c, 120); assert.ok(c.body_get(i, 1) > 130, "it didn't fall when let go");
        kept(c);
    });

test("a carried log stops at rock, and a fixed one stays put", () => {
    const c = world(floor), i = c.place_log(100, 100, 0, 44, wood); c.hand_tool(0, 0, 9, 0);
    drag(c, 100, 100, 100, 199, 40); run(c, 60);
    assert.ok(c.body_get(i, 1) < 189, `it went into the rock: ${c.body_get(i, 1)}`);
    c.hand_set(100, 199, 0, 1); run(c, 120);
    const [x] = [c.body_get(i, 0)];
    drag(c, x, c.body_get(i, 1), x + 6, 170, 20); run(c, 30); c.hand_set(x, 100, 0, 1); run(c, 60);
    assert.ok(Math.abs(c.body_get(i, 0) - x) < 1.5, "it came off the ground");
    kept(c);
});

const pool = put => { floor(put); put(0, 140, 60, 190, "Bedrock"); put(260, 140, 320, 190, "Bedrock"); put(60, 155, 260, 190, "Water"); };
test("water left alone calms down, instead of sloshing for ever", () => {
    const c = world(pool); run(c, 1500);
    assert.ok(c.liquid_speed() < 2.5, `${c.liquid_speed().toFixed(1)} px/s`);
});
test("a log floats at rest, and doesn't flicker", () => {
    const c = world(pool), i = c.place_log(150, 149, 0, 44, wood); run(c, 900);
    const frame = () => { c.render(); return new Uint32Array(c.memory.buffer, c.image_ptr(), 320 * 200).slice(); };
    let a = frame(), b = a, back = 0, low = 1e9, high = -1e9;
    for (let k = 0; k < 300; k++) {
        run(c, 1); const now = frame(), y = c.body_get(i, 1); low = Math.min(low, y); high = Math.max(high, y);
        for (let q = 0; q < now.length; q++) if (now[q] !== b[q] && now[q] === a[q]) back++;
        a = b; b = now;
    }
    assert.ok(high - low < 1.5, `it bobs by ${(high - low).toFixed(1)}`);
    assert.ok(low > 148 && high < 162, "it isn't afloat");
    assert.equal(back, 0, "pixels flip back and forth");
});
test("ground below a pond is full, damp just above it, and the pond keeps its level", () => {
    const c = world(put => { floor(put); put(0, 110, 100, 190, "Dirt"); put(220, 110, 320, 190, "Dirt"); put(100, 170, 220, 190, "Sand"); put(100, 150, 220, 170, "Water"); });
    run(c, 1500); // the banks drink a little first
    const before = c.world_stat(2); run(c, 1500);
    assert.ok(before > 2000 && c.world_stat(2) > before * .97, `${before} drops to ${c.world_stat(2)}`);
    const [low, mid, high] = [170, 147, 116].map(y => c.ground_full(30, y));
    assert.ok(low > .97 && mid > high && high < .45, `${low} ${mid} ${high}`);
    kept(c);
});
test("damp soil stands steeper than dry soil, and soaked soil slumps", () => {
    const width = wet => {
        const c = world(put => { floor(put); put(110, 150, 210, 190, "Dirt"); });
        c.hand_tool(1, id("Water"), 14, 0);
        for (let k = 0; k < wet; k++) { c.hand_set(130 + (k * 37) % 60, 120, 1, 1); run(c, 1); }
        c.hand_set(1, 1, 0, 0); run(c, 1200); kept(c);
        const x = Array.from(xy(c, "grains", c.world_stat(0))[0]); return med(x, .99) - med(x, .01);
    };
    const dry = width(0), damp = width(40), soaked = width(400);
    assert.ok(damp < dry - 3 && soaked > dry + 6, `damp ${damp}, dry ${dry}, soaked ${soaked}`);
});
test("water seeps through a bank of sand and comes out of the other side", () => {
    const c = world(put => { floor(put); for (let x = 0; x < 50; x++) put(135 + x, 190 - Math.max(0, 28 - Math.abs(x - 25)), 136 + x, 190, "Sand"); });
    c.hand_tool(1, id("Water"), 14, 0);
    for (let k = 0; k < 150; k++) { c.hand_set(50, 110, 1, 1); run(c, 1); }
    c.hand_set(50, 40, 0, 0); run(c, 60);
    const across = () => Array.from(xy(c, "drops", c.world_stat(2))[0]).filter(x => x > 170).length, early = across();
    run(c, 2400); assert.ok(across() > early + 3, `${early} to ${across()}`); kept(c);
});
test("stirring soil clouds the water, and it settles again", () => {
    const c = world(put => { floor(put); put(0, 120, 60, 190, "Bedrock"); put(260, 120, 320, 190, "Bedrock"); put(60, 180, 260, 190, "Dirt"); put(60, 155, 260, 180, "Water"); });
    run(c, 100); const clear = c.cloudiness(); c.hand_tool(0, 0, 14, 0);
    for (let k = 0; k < 250; k++) { c.hand_set(160 + 70 * Math.sin(k * .12), 174 + 6 * Math.sin(k * .31), 0, 1); run(c, 1); }
    c.hand_set(1, 1, 0, 0); const murky = c.cloudiness(); run(c, 1800);
    assert.ok(murky > clear + 40, `${clear} to ${murky}`); assert.ok(c.cloudiness() < murky * .6, `${murky} to ${c.cloudiness()}`); kept(c);
});
test("the air and wet ground come to a balance", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(120, 150, 200, 160, "Water"); });
    const was = c.air_moisture(); let most = 0, last = was;
    for (let k = 0; k < 60; k++) { run(c, 40); const now = c.air_moisture(); most = Math.max(most, Math.abs(now - last)); last = now; }
    assert.ok(last > was && last <= 1, `${was} to ${last}`); assert.ok(most < .05, "it jumped"); kept(c);
});
test("water that has run off leaves things damp for a while", () => {
    // Water poured over a peak of rock runs off both sides.
    const c = world(put => { floor(put); for (let k = 0; k < 50; k++) put(160 - k, 140 + k, 161 + k, 141 + k, "Bedrock"); });
    const damp = () => { c.render(); return new Uint8Array(c.memory.buffer, c.liquid_ptr(), 320 * 200 * 4)[(140 * 320 + 160) * 4 + 3]; };
    c.hand_tool(1, id("Water"), 9, 0);
    for (let k = 0; k < 120; k++) { c.hand_set(160, 120, 1, 1); run(c, 1); }
    c.hand_set(160, 60, 0, 0);
    let was = damp(), most = 0, peak = was;
    for (let k = 0; k < 900; k++) { run(c, 1); const now = damp(); most = Math.max(most, was - now); peak = Math.max(peak, now); was = now; }
    const n = c.world_stat(2), [x, y] = xy(c, "drops", n); assert.ok(!Array.from(x).some((v, i) => Math.abs(v - 160) < 4 && y[i] < 141), "it's still wet");
    assert.ok(peak > 120, `it only got ${peak}`); assert.ok(most <= 8, `it dried by ${most} at once`); assert.ok(was > peak * .15 && was < peak * .8, `${peak} to ${was}`);
});

test("still water stays still", () => {
    const c = world(put => { floor(put); put(0, 120, 20, 190, "Bedrock"); put(300, 120, 320, 190, "Bedrock"); put(20, 140, 300, 190, "Water"); });
    run(c, 900);
    assert.ok(c.liquid_speed() < 12, `${c.liquid_speed().toFixed(1)} px/s`);
});

test("wood floats, stone sinks, and nothing is lost in a dam break", () => {
    const c = world(put => { floor(put); put(0, 90, 120, 190, "Water"); });
    const log = c.place_log(200, 180, 0, 44, wood), stone = c.place_block(260, 180, 0, 6, 5, id("Stone"));
    run(c, 1200);
    assert.ok(c.body_get(log, 1) < 168, `log at ${c.body_get(log, 1).toFixed(0)}`);
    assert.ok(c.body_get(stone, 1) > 180, `stone at ${c.body_get(stone, 1).toFixed(0)}`);
    kept(c);
});

test("a plank bridge bends under sand, then snaps", () => {
    const c = world(put => { floor(put); put(0, 120, 110, 190, "Bedrock"); put(200, 120, 320, 190, "Bedrock"); });
    c.place_log(155, 115, 0, 120, wood);
    run(c, 100);
    const level = c.body_get(5, 1), whole = c.link_count(0);
    c.hand_tool(1, id("Sand"), 8, 0);
    let sag = 0, broke = 0;
    for (let i = 0; i < 900 && !broke; i++) { c.hand_set(155, 40, 1, 1); run(c, 1); if (c.link_count(0) < whole) broke = c.world_stat(0); else sag = c.body_get(5, 1) - level; }
    assert.ok(sag > 5, `sagged ${sag.toFixed(1)} px`);
    assert.ok(broke > 400, `broke under ${broke} grains`);
    kept(c);
});

for (const ground of ["Bedrock", "Sand", "Dirt"]) test(`wood dropped on ${ground.toLowerCase()} sticks, and builds into one object`, () => {
    const c = world(put => { floor(put); put(0, 170, 320, 190, ground); });
    run(c, 60);
    post(c, 120, 170); post(c, 156, 170);
    assert.ok(c.link_count(2) >= 2, "posts aren't fixed to the ground");
    for (const i of [0, 4]) assert.ok(Math.abs(Math.abs(c.body_get(i, 2)) - Math.PI / 2) < .25, "a post isn't upright");
    drop(c, 138, 118);
    assert.ok(c.link_count(1) >= 2, "the roof isn't joined to both posts");
    const top = c.body_get(9, 1);
    run(c, 1200);
    assert.ok(top < 140 && Math.abs(c.body_get(9, 1) - top) < 6, `roof moved from ${top.toFixed(0)} to ${c.body_get(9, 1).toFixed(0)}`);
    // Pulled hard, it tears loose.
    c.hand_tool(0, 0, 9, 0);
    const x = c.body_get(9, 0), y = c.body_get(9, 1), fixed = c.link_count(2);
    c.hand_set(x, y, 1, 1); run(c, 2); drag(c, x, y, 280, 40, 50); run(c, 60);
    assert.ok(c.link_count(2) < fixed, "nothing tore loose");
    kept(c);
});

test("wood nobody put down doesn't stick", () => {
    const c = world(floor);
    c.place_log(160, 150, .2, 44, wood);
    run(c, 300);
    assert.equal(c.link_count(2), 0);
});

for (const luck of [99, 7]) test(`random use for two minutes (${luck}): nothing lost, nothing out of place`, () => {
    const c = world(put => { floor(put); put(0, 150, 140, 190, "Dirt"); put(140, 160, 260, 190, "Water"); put(260, 140, 320, 190, "Sand"); for (let x = 4; x < 130; x += 3) put(x, 149, x + 1, 150, "Grass seed"); put(30, 148, 31, 149, "Tree seed"); put(90, 148, 91, 149, "Tree seed"); });
    run(c, 4800); // trees and grass to play with
    let s = luck; const r = () => (s = Math.imul(s, 48271) % 2147483647, Math.abs(s) / 2147483647), pour = ["Sand", "Dirt", "Water", "Wood", "Stone", "Gravel", "Grass seed", "Tree seed", "Flower seed"].map(id);
    for (let k = 0; k < 240; k++) {
        const t = r(), x = r() * 320, y = r() * 200; c.hand_tool(t < .45 ? 0 : t < .75 ? 1 : t < .9 ? 2 : 3, pour[Math.floor(r() * 9)], 2 + r() * (k % 4 ? 14 : 38), 0);
        const dx = (r() - .5) * 200, dy = (r() - .5) * 200, n = 5 + Math.floor(r() * 20); if (r() < .3) c.hand_turn((r() - .5) * 3); drag(c, x, y, x + dx, y + dy, n); c.hand_set(x + dx, y + dy, 0, r() < .8 ? 1 : 0); run(c, 30 - n);
        const m = c.world_stat(0), [gx, gy] = xy(c, "grains", m), cells = new Set();
        for (let i = 0; i < m; i++) cells.add(Math.floor(gy[i]) * 320 + Math.floor(gx[i]));
        assert.equal(cells.size, m, `two grains in one cell after ${k}`);
    }
    kept(c);
});

test("the same seed and the same use give the same world", () => {
    const go = () => { const c = world(put => { floor(put); put(40, 60, 120, 120, "Sand"); put(150, 100, 250, 190, "Water"); }, 3); c.place_log(200, 60, .3, 44, wood); run(c, 200); return [c.body_get(0, 0), c.liquid_speed(), ...xy(c, "grains", 50)[0]]; };
    assert.deepEqual(go(), go());
});

const pieces = c => { const out = []; for (let i = 0; i < 80; i++) { const n = c.body_get(i, 5); if (n === n) out.push(n); } return out; };
test("a small knock leaves a stone whole; a long fall onto rock breaks it", () => {
    for (const [fall, breaks] of [[12, false], [160, true]]) {
        const c = world(floor, 160); c.place_block(150, 190 - fall - 13, .4, 13, 10, id("Stone")); run(c, 260);
        assert.equal(pieces(c).length > 1, breaks, `fell ${fall}: ${pieces(c)}`); kept(c);
    }
});
test("soft ground saves a stone that rock would break", () => {
    const c = world(put => { floor(put); put(0, 160, 320, 190, "Sand"); }, 160); c.place_block(150, 160 - 130 - 13, .4, 13, 10, id("Stone")); run(c, 260);
    assert.equal(pieces(c).length, 1); kept(c);
});
test("rock resists being pulled, cracks, then a piece comes away", () => {
    const c = world(put => put(0, 150, 320, 200, "Bedrock")); c.hand_tool(0, 0, 11, 0); c.hand_set(100, 153, 1, 1); run(c, 1);
    c.hand_set(100, 120, 1, 1); run(c, 20); assert.equal(pieces(c).length, 0, "it came away at once");
    run(c, 400); assert.equal(pieces(c).length, 1); const big = pieces(c)[0]; assert.ok(big > 60, `${big}`);
    const at = [c.body_get(0, 0), c.body_get(0, 1)]; assert.ok(Math.hypot(at[0] - 100, at[1] - 120) < 25, `it's at ${at}`);
    c.hand_set(100, 120, 0, 1); run(c, 100); kept(c);
});
test("a post pulled hard enough snaps or comes loose, and no wood is lost", () => {
    const c = world(put => put(0, 150, 320, 200, "Dirt"), 4); c.hand_tool(0, 0, 9, 0); c.place_log(160, 130, 1.5708, 60, wood);
    c.hand_set(160, 130, 1, 1); run(c, 2); for (let y = 130; y < 136; y++) { c.hand_set(160, y, 1, 1); run(c, 4); } c.hand_set(160, 136, 0, 1); run(c, 120);
    assert.ok(c.link_count(2) > 0, "it didn't stick"); const was = c.link_count(0) + c.link_count(2);
    c.hand_set(160, 112, 1, 1); run(c, 2); for (let k = 0; k < 600; k++) { c.hand_set(160 + Math.min(60, k * .4), 112, 1, 1); run(c, 1); }
    assert.ok(c.link_count(0) + c.link_count(2) < was); kept(c);
});
test("removing part of a stone takes its pixels a few at a time", () => {
    const c = world(floor, 2); const i = c.place_block(150, 178, 0, 13, 10, id("Stone")), was = c.body_get(i, 5); c.hand_tool(2, 0, 5, 0); c.hand_set(140, 176, 1, 1); run(c, 2);
    const left = pieces(c).reduce((a, b) => a + b, 0); assert.ok(left < was && left > was * .7, `${was} to ${left}`); c.hand_set(140, 176, 0, 1); run(c, 30); kept(c);
});

// A garden with a pond, two trees and grass, left to grow.
const garden = (secs, seed = 3, grass = false) => { const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(130, 150, 180, 162, "Water"); put(100, 149, 101, 150, "Tree seed"); put(210, 149, 211, 150, "Tree seed"); if (grass) for (let x = 4; x < 316; x += 5) if (x < 98 || x > 212) put(x, 149, x + 1, 150, "Grass seed"); }, seed); run(c, secs * 60); return c; };
const [BLADES, TREES, LEAVES, STANDING, MOVING, , TALL, MOSSY] = [0, 1, 2, 3, 4, 5, 6, 7];
const look = c => { c.render(); return new Uint32Array(c.memory.buffer, c.image_ptr(), 320 * 200).slice(); };
const bark = (c, x0, y0, x1, y1) => { for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) if (c.tree_at(x, y)) return [x + .5, y + .5]; };

test("plants grow from water and carbon: the world weighs the same after", () => {
    const c = garden(1, 3, true), before = c.mass(), carbon = c.carbon_left(); let last = 0, jump = 0;
    for (let k = 0; k < 4800; k++) { run(c, 1); const w = c.plant_stat(STANDING) + c.plant_stat(LEAVES); jump = Math.max(jump, w - last); last = w; }
    assert.ok(Math.abs(c.mass() - before) < .1, `${before} to ${c.mass()}`); assert.ok(c.carbon_left() < carbon - 50);
    assert.equal(c.plant_stat(TREES), 2); assert.ok(c.plant_stat(BLADES) > 40 && last > 300, `${c.plant_stat(BLADES)} blades, ${last} px of tree`);
    assert.ok(jump <= 16, `${jump} px appeared in one step`); kept(c);
});
test("no two trees are alike", () => {
    const shape = seed => { const c = garden(70, seed); return [c.plant_stat(TALL), c.plant_stat(STANDING), c.plant_stat(LEAVES)].join(); };
    assert.equal(new Set([1, 2, 3, 4].map(shape)).size, 4);
});
test("seeds need damp soil: none come up in dry sand", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Sand"); for (let x = 4; x < 316; x += 5) put(x, 149, x + 1, 150, "Grass seed"); put(100, 148, 101, 149, "Tree seed"); }); run(c, 1800);
    assert.equal(c.plant_stat(BLADES) + c.plant_stat(TREES), 0); kept(c);
});
test("grass withers without water, and becomes soil and air again", () => {
    // A thin layer of soil on rock, away from any water.
    const c = world(put => { put(0, 153, 320, 200, "Bedrock"); put(0, 150, 320, 153, "Dirt"); for (let x = 4; x < 316; x += 4) put(x, 149, x + 1, 150, "Grass seed"); });
    let most = 0; for (let k = 0; k < 150; k++) { run(c, 60); most = Math.max(most, c.plant_stat(BLADES)); }
    assert.ok(most > 30 && c.plant_stat(BLADES) < most * .75, `${most} to ${c.plant_stat(BLADES)}`); kept(c);
});
test("a tree looks the same when you take hold of it, springs back, and stands as before", () => {
    const c = garden(110), at = bark(c, 80, 100, 125, 140), still = [look(c)]; for (let k = 0; k < 8; k++) { run(c, 1); still.push(look(c)); } const before = still[8], wood0 = c.plant_stat(STANDING);
    c.hand_tool(0, 0, 9, 0); c.hand_set(...at, 1, 1); run(c, 1); assert.equal(c.plant_stat(MOVING), 1);
    const held = look(c); const far = (a, b) => [0, 8, 16].some(s => Math.abs((a >> s & 255) - (b >> s & 255)) > 6);
    // Leaves that are falling anyway don't count.
    const count = (a, b) => a.reduce((n, v, i) => n + far(v, b[i]), 0), usual = Math.max(...still.slice(1).map((v, i) => count(v, still[i]))), changed = count(held, before); assert.ok(changed <= usual * 1.5 + 12, `${changed} pixels changed, and ${usual} when nothing is held`);
    for (let k = 0; k < 20; k++) { c.hand_set(at[0] + k * .05, at[1], 1, 1); run(c, 1); }
    c.hand_set(...at, 0, 1); run(c, 400); assert.equal(c.plant_stat(MOVING), 0, "it's still moving"); assert.ok(c.plant_stat(STANDING) >= wood0); kept(c);
});
test("pulling a tree breaks off wood, and what's left lives on", () => {
    const c = garden(110), at = bark(c, 80, 90, 98, 135) ?? bark(c, 80, 90, 125, 140), all = c.mass(); c.hand_tool(0, 0, 9, 0); c.hand_set(...at, 1, 1); run(c, 2);
    for (let k = 0; k < 160; k++) { c.hand_set(at[0] - Math.min(60, k * .5), at[1] - 10, 1, 1); run(c, 1); }
    c.hand_set(20, 60, 0, 1); run(c, 500);
    assert.ok(c.world_stat(3) > 0, "nothing came off"); assert.ok(Math.abs(c.mass() - all) < .1); kept(c);
});
test("a tree falls when the ground is dug from under it", () => {
    const c = garden(90, 4), tall = c.plant_stat(TALL); c.hand_tool(2, 0, 9, 0);
    for (let k = 0; k < 200 && c.plant_stat(TREES) > 1; k++) { c.hand_set(206 + k % 10, 156 + (k >> 5), 1, 1); run(c, 1); } c.hand_set(20, 20, 0, 0); run(c, 300);
    assert.equal(c.plant_stat(TREES), 1); assert.ok(tall > 20 && c.world_stat(3) > 0); kept(c);
});
test("a pruned tree stands again and grows new twigs", () => {
    const c = garden(110, 4); c.hand_tool(2, 0, 4, 0); for (let k = 0; k < 80; k++) { c.hand_set(206 + k % 9, 116, 1, 1); run(c, 1); } c.hand_set(20, 20, 0, 0); run(c, 700);
    assert.equal(c.plant_stat(TREES), 2); assert.equal(c.plant_stat(MOVING), 0, "it's still moving"); const cut = c.plant_stat(STANDING); run(c, 3000); assert.ok(c.plant_stat(STANDING) > cut + 40, `${cut} to ${c.plant_stat(STANDING)}`); kept(c);
});
test("roots hold a bank that would slump without them", () => {
    const bank = trees => { const c = world(put => { floor(put); put(0, 140, 200, 190, "Dirt"); put(20, 136, 60, 140, "Water"); if (trees) put(170, 139, 171, 140, "Tree seed"); }, 5); return c; };
    const right = c => med(xy(c, "grains", c.world_stat(0))[0], .995);
    // The same bank, dug away steeply beside the tree and without one.
    const dig = c => { run(c, 5400); c.hand_tool(2, 0, 6, 0); for (let k = 0; k < 160; k++) { c.hand_set(182, 146 + (k % 40), 1, 1); run(c, 1); } c.hand_set(20, 20, 0, 0); run(c, 600); kept(c); const [x, y] = xy(c, "grains", c.world_stat(0)); let n = 0; for (let i = 0; i < x.length; i++) n += x[i] > 160 && x[i] < 177 && y[i] < 152; return n; };
    const withTree = dig(bank(true)), without = dig(bank(false)); assert.ok(withTree > without, `${withTree} grains left with roots, ${without} without`); assert.ok(right(bank(true)) > 0);
});
test("raking draws even ridges that stay, and moves only what's there", () => {
    const c = world(put => { floor(put); put(0, 160, 320, 190, "Sand"); }); c.hand_tool(3, 0, 14, 0);
    for (let r = 0; r < 3; r++) for (let k = 0; k < 160; k++) { c.hand_set(60 + (r & 1 ? 160 - k : k), 160, 1, 1); run(c, 1); }
    c.hand_set(20, 20, 0, 0); run(c, 1200);
    const top = new Array(320).fill(200), [x, y] = xy(c, "grains", c.world_stat(0)); for (let i = 0; i < x.length; i++) top[x[i] | 0] = Math.min(top[x[i] | 0], y[i] | 0);
    let good = 0; for (let k = 10; k < 25; k++) { const line = top.slice(k * 8, k * 8 + 8); good += line[4] <= line[0] - 2; } assert.ok(good >= 13, `${good} of 15 ridges`); assert.equal(c.world_stat(1), 0); kept(c);
});
test("a log turned in the hand ends up exactly upright", () => {
    const c = world(floor), i = c.place_log(150, 90, 0, 44, wood); c.hand_tool(0, 0, 9, 0); c.hand_set(150, 90, 1, 1); run(c, 5);
    for (let k = 0; k < 6; k++) { c.hand_turn(Math.PI / 12); run(c, 5); } run(c, 60); assert.ok(Math.abs(c.body_get(i, 2) - Math.PI / 2) < .01); assert.ok(Math.hypot(c.body_get(i, 0) - 150, c.body_get(i, 1) - 90) < 9); kept(c);
});
test("moss takes hold on stone that stays damp, not on dry stone", () => {
    const grow = damp => { const c = world(put => { floor(put); if (damp) { put(0, 150, 100, 190, "Bedrock"); put(200, 150, 320, 190, "Bedrock"); put(100, 178, 200, 190, "Water"); } }, 2); c.place_block(150, 178, 0, 13, 11, id("Stone")); run(c, 6000); return c.plant_stat(MOSSY); };
    assert.equal(grow(false), 0); assert.ok(grow(true) > 5);
});
const FLOWERS = 8, stone = id("Stone");
test("grass and moss cover open soil in a close layer, with only a few taller blades", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(130, 150, 180, 158, "Water"); for (let x = 4; x < 316; x += 9) if (x < 128 || x > 184) put(x, 149, x + 1, 150, "Grass seed"); }); run(c, 4200);
    const p = look(c), green = i => { const r = p[i] & 255, g = p[i] >> 8 & 255; return p[i] && g > r * 1.02; }; let covered = 0, soil = 0, tall = 0;
    for (let x = 4; x < 316; x++) { if (x > 124 && x < 188) continue; soil++; let y = 100; while (y < 190 && !p[y * 320 + x]) y++; let n = 0; while (green((y + n) * 320 + x)) n++; covered += n > 0; tall += y < 145; }
    assert.ok(covered > soil * .93, `${covered} of ${soil} columns are green`); assert.ok(tall < soil * .2, `${tall} tall ones`); kept(c);
});
test("wild flowers grow in fields of one kind, and different kinds differ", () => {
    const shape = seed => { const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(130, 150, 180, 158, "Water"); for (let x = 60; x < 100; x += 5) put(x, 149, x + 1, 150, "Flower seed"); }, seed); run(c, 2400); assert.ok(c.plant_stat(FLOWERS) >= 5, `${c.plant_stat(FLOWERS)} flowers`); assert.ok(c.amount(id("Petal")) > 0); kept(c); return (c.amount(id("Petal")) / c.plant_stat(FLOWERS)).toFixed(1); };
    assert.ok(new Set([1, 2, 3, 4, 5, 6].map(shape)).size >= 3);
});
test("a tree starts thin and thickens as it branches", () => {
    const c = garden(20), wide = () => { let most = 0; for (let y = 135; y < 148; y++) { let n = 0; for (let x = 80; x < 120; x++) n += c.tree_at(x, y) > 0; most = Math.max(most, n); } return most; }, first = wide(); run(c, 90 * 60);
    assert.ok(first <= 3 && wide() >= first + 2, `${first} to ${wide()} px`); kept(c);
});
test("fallen wood rots into soil, but not wood you've handled or built with", () => {
    const c = garden(90, 4), beam = c.place_log(40, 140, 0, 33, wood), n = c.body_get(beam, 5); c.hand_tool(2, 0, 9, 0);
    for (let k = 0; k < 200 && c.plant_stat(TREES) > 1; k++) { c.hand_set(206 + k % 10, 156 + (k >> 5), 1, 1); run(c, 1); } c.hand_set(20, 20, 0, 0); run(c, 200);
    const lying = () => { let t = 0; for (let i = 0; i < 600; i++) { const [x, m] = [c.body_get(i, 0), c.body_get(i, 5)]; if (x > 150) t += m; } return t; }, before = lying(), soil = c.amount(id("Dirt")), all = c.mass(); run(c, 7200);
    assert.ok(before > 30 && lying() < before * .4, `${before} to ${lying()} px of fallen wood`); assert.ok(c.amount(id("Dirt")) > soil + 5, `${soil} to ${c.amount(id("Dirt"))} px of soil`); assert.equal(c.body_get(beam, 5), n); assert.ok(Math.abs(c.mass() - all) < .1); kept(c);
});
test("rock breaks along its layers and joints, not in the same shape everywhere", () => {
    const c = world(put => put(0, 120, 320, 200, "Bedrock"), 3), sizes = [];
    for (const x of [40, 100, 160, 220, 280]) { c.hand_tool(0, 0, 13, 0); const was = c.world_stat(3); for (let k = 0; k < 500 && c.world_stat(3) === was; k++) { c.hand_set(x, 123 - Math.min(50, k * .5), 1, 1); run(c, 1); } let i = 599; while (i >= 0 && !(c.body_get(i, 5) > 0)) i--; sizes.push(c.body_get(i, 5)); c.hand_set(x, 73, 0, 1); run(c, 90); }
    assert.ok(new Set(sizes).size >= 4 && Math.min(...sizes) >= 8, sizes.join()); kept(c);
});
