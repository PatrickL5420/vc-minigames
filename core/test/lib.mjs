// Runs the compiled core in Node, for tests.
import { readFileSync, writeFileSync } from "node:fs";
import { deflateSync, crc32 } from "node:zlib";
import { flowerNumbers, flowers, GREENS, greens, kindNumbers, trees } from "../../plugin/minigames/games/zen/life/index.ts";
import { byName, materials, numbers } from "../../plugin/minigames/games/zen/materials/index.ts";

const wasm = new WebAssembly.Module(readFileSync(new URL("../zen.wasm", import.meta.url)));
export const W = 640, H = 400;
export const id = n => byName(n).id;
export function load(seed = 7) {
    const imports = {};
    for (const i of WebAssembly.Module.imports(wasm)) (imports[i.module] ??= {})[i.name] = () => 0;
    const c = new WebAssembly.Instance(wasm, imports).exports;
    c._initialize?.();
    for (const m of materials) numbers(m).forEach((v, p) => c.set_mat(m.id, p, v));
    trees.forEach((k, i) => kindNumbers(k).forEach((v, p) => c.set_kind(i, p, v)));
    flowers.forEach((k, i) => flowerNumbers(k).forEach((v, p) => c.set_flower(i, p, v)));
    greens.forEach((k, i) => flowerNumbers(k).forEach((v, p) => c.set_flower(GREENS + i, p, v)));
    c.set_seed(seed);
    return c;
}
/** Starts a world: paint(put) with put(x0, y0, x1, y1, name) filling rectangles. */
export function world(paint, seed, weather = false) {
    const c = load(seed);
    if (weather) c.air_weather(1);
    const map = new Uint8Array(c.memory.buffer, c.map_ptr(), W * H);
    map.fill(0);
    paint((x0, y0, x1, y1, name) => { for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) map[y * W + x] = name ? id(name) : 0; });
    c.world_load();
    return c;
}
export function run(c, steps) { const t = []; for (let i = 0; i < steps; i++) { const s = performance.now(); c.world_step(); t.push(performance.now() - s); } return t; }
export const med = (a, q = .5) => [...a].sort((x, y) => x - y)[Math.floor(a.length * q)];
export const xy = (c, kind, n) => [new Float32Array(c.memory.buffer, c[`${kind}_x`](), n), new Float32Array(c.memory.buffer, c[`${kind}_y`](), n)];
export function png(c, file) {
    c.render();
    const w = W * 2, h = H * 2, a = new Uint8Array(c.memory.buffer, c.image_ptr(), w * h), q = new Uint8Array(c.memory.buffer, c.liquid_ptr(), W * H * 4), raw = Buffer.alloc((w * 3 + 1) * h);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        const i = ((y >> 1) * W + (x >> 1)) * 4, o = y * (w * 3 + 1) + 1 + x * 3, l = q[((y >> 1) * W + (x >> 1)) * 4], wet = 1 - .58 * (1 - (1 - q[((y >> 1) * W + (x >> 1)) * 4 + 3] / 255) ** 1.35), base = a[i + 3] ? [a[i] * wet, a[i + 1] * wet, a[i + 2] * wet] : [16, 18, 28], k = l > 110 ? .72 : l > 60 ? .4 : 0;
        for (let z = 0; z < 3; z++) raw[o + z] = base[z] * (1 - (a[i + 3] ? k * .5 : k)) + [58, 138, 190][z] * (a[i + 3] ? k * .5 : k);
    }
    const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), e = Buffer.alloc(4); l.writeUInt32BE(d.length); e.writeUInt32BE(crc32(b)); return Buffer.concat([l, b, e]); };
    const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2;
    writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}
