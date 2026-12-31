// A few quick checks of the physics, without a screen: the ones that catch real breakage. They take
// seconds. How the garden looks and feels is judged by playing it.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { build } from "esbuild";
import { test } from "node:test";
import { H, id, run, W, world as whole, xy } from "./lib.mjs";

// These use a corner of the world, 320 by 200: the bottom left, walled off.
const UP = 200;
const world = (paint, seed, weather) => {
    const c = whole(put => paint((x0, y0, x1, y1, m) => put(x0, y0 + UP, x1, y1 + UP, m)), seed, weather), at = f => (x, y, ...more) => c[f](x, y + UP, ...more);
    return { ...c, hand_set: at("hand_set"), ground_full: at("ground_full"), place_log: at("place_log"), tip_at: (q, k) => c.tip_at(q, k) - (k === 1 ? UP : 0) };
};
const floor = put => { put(0, 190, W, 200, "Bedrock"); put(320, 40, 326, 190, "Bedrock"); };
const wood = id("Wood");
/** Where the grains are, but for the seeds that drift in. */
const ground = c => { const n = c.world_stat(0), m = new Uint8Array(c.memory.buffer, c.grains_mat(), n), not = (_, i) => m[i] !== id("Wild seed") && m[i] !== id("Tree seed"); return xy(c, "grains", n).map(a => a.filter(not)); };
const all = ["Sand", "Dirt", "Bedrock", "Water", "Wood", "Stone", "Gravel", "Wild seed", "Tree seed", "Leaf", "Grass", "Petal", "Mushroom", "Frond"];
const kept = c => { assert.ok(Math.abs(c.food_off()) < .05, `plant food was made or lost: ${c.food_off()}`); for (const m of all) { const off = c.amount(id(m)) - c.count_poured(id(m)) + c.count_removed(id(m)); assert.ok(Math.abs(off) < .5, `${m} was made or lost: ${off}`); } assert.equal(c.count_bad(), 0); };
const drag = (c, x0, y0, x1, y1, n) => { for (let i = 1; i <= n; i++) { c.hand_set(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 1, 1); run(c, 1); } };

test("random use of every tool: nothing lost, nothing out of place", () => {
    const c = world(put => { floor(put); put(0, 150, 140, 190, "Dirt"); put(140, 160, 260, 190, "Water"); put(260, 140, 320, 190, "Sand"); for (let x = 4; x < 130; x += 3) put(x, 149, x + 1, 150, "Wild seed"); put(30, 148, 31, 149, "Tree seed"); put(90, 148, 91, 149, "Tree seed"); for (const x of [160, 190, 220]) put(x, 189, x + 1, 190, "Wild seed"); });
    run(c, 1800); // trees and grass to play with
    let s = 99; const r = () => (s = Math.imul(s, 48271) % 2147483647, Math.abs(s) / 2147483647), pour = ["Sand", "Dirt", "Water", "Stone", "Gravel", "Wild seed", "Tree seed"].map(id);
    for (let k = 0; k < 100; k++) {
        const t = r(), x = r() * 320, y = r() * 200; c.hand_tool(t < .4 ? 0 : t < .68 ? 1 : t < .78 ? 2 : t < .84 ? 3 : t < .93 ? 4 : 5, pour[Math.floor(r() * pour.length)], 2 + r() * (k % 4 ? 14 : 38));
        const dx = (r() - .5) * 200, dy = (r() - .5) * 200, n = 5 + Math.floor(r() * 20); if (r() < .3) c.hand_turn((r() - .5) * 3); drag(c, x, y, x + dx, y + dy, n); c.hand_set(x + dx, y + dy, 0, r() < .8 ? 1 : 0); run(c, 30 - n);
        const m = c.world_stat(0), [gx, gy] = xy(c, "grains", m), cells = new Set();
        for (let i = 0; i < m; i++) cells.add(Math.floor(gy[i]) * W + Math.floor(gx[i]));
        assert.equal(cells.size, m, `two grains in one cell after ${k}`);
    }
    kept(c); for (let k = 0; k < 4; k++) { c.age_by(300); run(c, 20); } kept(c); // and after it has all weathered: stones lose their corners as real grains
});


test("the same seed and the same use give the same world", () => {
    const go = () => { const c = world(put => { floor(put); put(40, 60, 120, 120, "Sand"); put(150, 100, 250, 190, "Water"); }, 3); c.place_log(200, 60, .3, 44, wood); run(c, 200); return [c.body_get(0, 0), c.liquid_speed(), ...xy(c, "grains", 50)[0]]; };
    assert.deepEqual(go(), go());
});

test("water sinks through dirt slowly, behind a clear edge, and through sand fast", () => {
    const c = world(put => { floor(put); put(0, 130, 160, 190, "Dirt"); put(160, 130, 320, 190, "Sand"); }), depth = x => { let n = 0; while (c.ground_full(x, 131 + n) > .25) n++; return n; };
    c.hand_tool(1, id("Water"), 9); for (const x of [80, 240]) { c.hand_set(x, 110, 0, 1); run(c, 20); c.hand_set(x, 110, 1, 1); run(c, 100); } c.hand_set(240, 110, 0, 1); run(c, 400);
    let sand = 0; for (let y = 131; y < 190; y++) if (c.ground_full(240, y) > .1) sand = y - 130;
    assert.ok(depth(80) > 3 && depth(80) < 25 && sand > depth(80) * 1.5, `dirt ${depth(80)}, sand ${sand}`); kept(c);
});

test("mud is carried and thrown in one piece", () => {
    const c = world(put => { floor(put); put(0, 170, 150, 190, "Dirt"); put(0, 160, 150, 170, "Water"); put(150, 150, 154, 190, "Bedrock"); }); run(c, 60);
    c.hand_tool(0, 0, 8); c.hand_set(60, 180, 1, 1); run(c, 3); drag(c, 60, 180, 60, 80, 60); drag(c, 60, 80, 230, 80, 60); run(c, 30); c.hand_set(230, 80, 0, 1); run(c, 20);
    const [x, y] = ground(c); let n = 0, x0 = 999, x1 = 0; for (let i = 0; i < x.length; i++) if (y[i] < 130 + UP && x[i] > 190) { n++; x0 = Math.min(x0, x[i]); x1 = Math.max(x1, x[i]); }
    assert.ok(n > 90 && x1 - x0 < 26, `${n} px over ${x1 - x0}`); kept(c);
});

test("a stone settles into mud without going under, and lifts out", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(0, 147, 320, 150, "Water"); }); run(c, 300);
    c.place_block(160, 110 + UP, 0, 10, 9, id("Stone")); run(c, 300); const y = c.body_get(0, 1) - UP; assert.ok(y > 144 && y < 157, `it lies at ${y}`);
    c.hand_tool(0, 0, 9); c.hand_set(160, y, 0, 1); run(c, 1); drag(c, 160, y, 160, 90, 50); assert.ok(c.body_get(0, 1) - UP < 100, "it's stuck"); kept(c);
});
test("a mixed handful of wet and dry ground falls freely, with nothing left in the air", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(0, 140, 150, 150, "Water"); for (let x = 0; x < 150; x += 6) put(x, 154, x + 3, 168, "Sand"); }); run(c, 90);
    for (const x of [40, 70, 100]) {
        c.hand_tool(0, 0, 12); c.hand_set(x, 160, 1, 1); run(c, 2); drag(c, x, 160, x, 40, 30); drag(c, x, 40, x + 120, 30, 20); run(c, 20); c.hand_set(x + 120, 30, 0, 1); run(c, 90); c.hand_set(5, 5, 0, 0);
        const [, y] = ground(c); let up = 0; for (const v of y) up += v < 105 + UP; assert.ok(up < 3, `${up} px are still in the air`);
    }
    kept(c);
});
test("a handful pulled up from below keeps to the pointer's line and heaps nothing up", () => {
    const c = world(put => { floor(put); put(0, 110, 320, 190, "Dirt"); }); run(c, 30); const top = () => ground(c);
    c.hand_tool(0, 0, 10); c.hand_set(100, 160, 1, 1); run(c, 2); drag(c, 100, 160, 106, 60, 30); run(c, 10); let up = 0, [x, y] = top();
    for (let i = 0; i < x.length; i++) up += y[i] < 106 + UP && Math.hypot(x[i] - 106, y[i] - 60 - UP) > 16; assert.ok(up < 12, `${up} px were pushed up`);
    drag(c, 106, 60, 286, 20, 15); [x, y] = top(); let n = 0, X = 0, Y = 0; for (let i = 0; i < x.length; i++) if (y[i] < 90 + UP && x[i] > 150) { n++; X += x[i]; Y += y[i] - UP; } X /= n; Y /= n;
    assert.ok(n > 200 && Math.hypot(X - 286, Y - 20) < 14 && Math.abs(Y - (60 - (X - 106) * 40 / 180)) < 3, `${n} px at ${X}, ${Y}`); kept(c);
});
test("a pruned tree buds again below the cut, and weighs what it should", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(280, 150, 320, 160, "Water"); for (const x of [40, 90, 140, 190, 240]) put(x, 149, x + 1, 150, "Tree seed"); }, 4), m = c.mass(); run(c, 4200);
    const trees = c.plant_stat(1), before = c.plant_stat(3); assert.ok(trees >= 4 && before > 200, `${trees} trees, ${before} px`);
    let cuts = 0; c.hand_tool(3, 0, 5); for (const x of [40, 90, 140, 190, 240]) { c.hand_set(x + 15, 115, 0, 1); run(c, 2); const a = c.tip_at(0, 0), b = c.tip_at(0, 1); if (a < 0) continue; c.hand_set(a, b, 0, 1); run(c, 1); c.hand_set(a, b, 1, 1); run(c, 1); c.hand_set(x, 20, 0, 1); run(c, 1); cuts++; }
    const cut = c.plant_stat(3); run(c, 1500); assert.ok(cuts > 1 && cut < before, `${cuts} cuts, ${before} to ${cut}`);
    assert.ok(c.plant_stat(1) === trees && c.plant_stat(3) > cut * .8, `${cut} to ${c.plant_stat(3)}`); assert.ok(Math.abs(c.mass() - m) < .1); kept(c);
    // Wiring and stripping change its shape and its bark, and none of its weight.
    for (const tool of [4, 5]) { c.hand_tool(tool, 0, 30); for (const x of [40, 90, 140]) { let X = x + 6, Y = 125; for (let k = 0; k < 900; k++) { const a = x - 15 + k % 30, b = 108 + (k / 30 | 0); if (Math.abs(a - x) > 4 && c.tree_at(a, b + UP)) { X = a; Y = b; break; } } drag(c, X, Y, X, Y, 1); drag(c, X, Y, X + 18, Y + 15, 40); c.hand_set(x, 20, 0, 1); run(c, 100); } }
    assert.ok(c.plant_stat(14) > 0, "nothing was stripped"); assert.ok(Math.abs(c.mass() - m) < .1); kept(c);
});

test("a clear night brings mist, a sunny day clears it, and no water is lost", () => {
    const c = world(put => { floor(put); put(0, 150, 320, 190, "Dirt"); put(90, 150, 230, 175, "Water"); }, 7, true), mist = () => { let t = 0; for (let x = 2; x < W; x += 4) for (let y = 100; y < 180; y += 4) t += c.air_get(2, x, y + UP); return t; };
    const colder = () => c.air_get(6, 42, 100 + UP) - c.air_get(6, 42, 146 + UP); // the air by the ground, against the air above it
    c.sun_set(1); run(c, 60 * 25); const night = mist(), cold = colder(); assert.ok(night > .02 && cold > 1, `mist ${night}, colder by ${cold}`); kept(c);
    c.sun_set(11); run(c, 60 * 40); assert.ok(mist() < night * .3, `mist ${night} to ${mist()}`); kept(c);
    for (const on of [0, 1]) { c.air_weather(on); run(c, 60 * 12); kept(c); } // switched off and on again
});
test("shade keeps the ground cooler and damper than the sun does", () => {
    const c = whole(put => { put(0, 330, W, 400, "Bedrock"); put(0, 300, W, 330, "Dirt"); put(290, 270, 360, 282, "Bedrock"); put(350, 270, 360, 340, "Bedrock"); }, 3, true);
    const damp = x => { let t = 0; for (let e = -12; e <= 12; e++) for (let y = 300; y < 303; y++) t += c.ground_full(x + e, y) / 25; return t; }; // one column alone is mostly luck
    const sun = () => [60, 105, 150, 195, 450, 495, 540, 585].reduce((t, x) => t + damp(x) / 8, 0); // and so is one patch: they differ more than sun and shade do
    let open = 0, shade = 0; c.sun_set(11.5); for (let k = 0; k < 50; k++) { run(c, 60); open += c.sunlit(150, 299) / 50; shade += c.sunlit(320, 299) / 50; } // clouds come and go
    assert.ok(open > shade * 2, `${open} ${shade}`);
    assert.ok(c.warmth(150, 300) > c.warmth(320, 300) + 3 && damp(320) >= sun(), `${c.warmth(150, 300)} ${c.warmth(320, 300)}, ${sun()} ${damp(320)}`);
});
test("whatever is left of the garden, life comes back to it", () => {
    // Bare rock, dry sand, dug soil and drowned rock, with no plant, no seed and nothing sown.
    const c = whole(put => { put(0, 330, W, 400, "Bedrock"); put(160, 310, 320, 330, "Sand"); put(320, 300, 480, 330, "Dirt"); put(480, 290, 484, 330, "Bedrock"); put(484, 300, W, 330, "Water"); }, 5), m = c.mass(); run(c, 3600);
    const kinds = Array.from({ length: 31 }, (_, k) => c.wild_count(k)); assert.ok(c.life_cover() < 30, `${c.life_cover()}% is still bare`); assert.ok(kinds.filter(n => n).length > 5, `${kinds}`);
    assert.ok(Math.abs(c.mass() - m) < .1); kept(c);
});
test("water works: a wheel turns under a fall, and bamboo fills, tips and falls back", () => {
    const c = whole(put => { put(0, 300, W, 400, "Slate"); put(203, 300, 223, 308, null); put(203, 301, 223, 308, "Water"); put(188, 296, 196, 300, "Slate"); put(300, 212, 430, 400, "Slate"); }, 3);
    c.spring_add(230, 270, -1, 6, 15); c.spring_add(400, 208, 1, 40, 15); c.drain_add(213, 301); c.drain_add(560, 299);
    const tube = c.place_tipper(200, 288, 304, 1), wheel = c.place_wheel(449, 278, 304, -1); c.place_pipe(226, 303, -1, 0); let tips = 0, up = true, turned = 0, last = 0;
    for (let s = 0; s < 35 * 60; s++) { run(c, 1); const a = c.body_get(tube, 2), w = c.body_get(wheel, 2); if (up && a > .1) { tips++; up = false; } if (a < -.25) up = true; turned += Math.atan2(Math.sin(w - last), Math.cos(w - last)); last = w; }
    assert.ok(tips >= 2 && tips <= 5 && turned < -6, `${tips} tips, turned ${turned}`); kept(c);
});
test("a new garden starts from seeds that come up, and the same seed gives the same one", async () => {
    const { outputFiles } = await build({ entryPoints: [new URL("../../plugin/minigames/games/zen/core.ts", import.meta.url).pathname], bundle: true, format: "esm", write: false, logLevel: "error" });
    const { Core } = await import("data:text/javascript;base64," + Buffer.from(outputFiles[0].contents).toString("base64")), wasm = new WebAssembly.Module(readFileSync(new URL("../zen.wasm", import.meta.url)));
    const grow = (name, seed) => { const c = new Core(wasm); c.newWorld(name, seed); return c.x; }, look = c => { c.render(); return Buffer.from(c.memory.buffer, c.image_ptr(), W * H * 4).toString("base64"); };
    const a = grow("meadow", 4); assert.ok(look(a) === look(grow("meadow", 4)), "the same seed gave two gardens");
    for (const c of [a, grow("gorge", 2), grow("canyon", 1)]) { assert.equal(c.plant_stat(1), 0, "it started with trees"); run(c, 1500); assert.ok(c.plant_stat(1) > 1 && c.life_cover() < 60, `${c.plant_stat(1)} trees, ${c.life_cover()}% bare`); kept(c); }
    // The land far behind it starts bare too, and is never bare for good.
    assert.equal(grow("moor", 3).far_get(2), 0); const far = grow("moor", 3); far.far_run(400, -1); assert.ok(far.far_get(2) > 15 && far.far_get(3) > 70, `far off: ${far.far_get(2)} trees, ${far.far_get(3)}% green`); far.far_run(1500, -1); assert.ok(far.far_get(2) > 15);
});
