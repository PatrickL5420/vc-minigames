/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Draws the clouds. A cloud has no surface: it's a volume that light passes through. The core says where there is cloud
// and which puffs it's made of; here the graphics card puts the puffs into a block of 2 px boxes, 16 deep, works out how
// much light reaches each part, and looks through it. The three jobs take turns, one a frame, so a picture of the
// sky is made 20 times a second.
//
// Light: what isn't scattered fades fast, and what is gets through thick cloud far better (Kokhanovsky and others, 2005).
// The way the garden lights the undersides follows Hillaire, Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite, 2016.

import { AIR } from "../core";
import { HEIGHT, WIDTH } from "../worlds";

/** The sky goes down to here, in pixels. Below it there's only mist. */
export const SKY = 320;
const VX = WIDTH / 2, VY = SKY / 2, VZ = 16, GROUPS = VZ / 4, LX = VX / 2, LY = VY / 2, DEEP = 4;

const HEAD = `#version 300 es
precision highp float; precision highp sampler3D;
const vec3 V = vec3(${VX}, ${VY}, ${VZ}); const float DEEP = ${DEEP.toFixed(1)};
`;
const FULL = `${HEAD}out vec2 uv; void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; uv = p; gl_Position = vec4(p * 2. - 1., 0, 1); }`;
// Whether any cloud or puff reaches a point. Everywhere else there's nothing to work out.
const NEAR = `bool near(vec2 uv) { return textureLod(air, uv * vec2(1, ${SKY / HEIGHT}), 0.).a > 0.; }`;
const FOUR = "layout(location = 0) out vec4 a; layout(location = 1) out vec4 b; layout(location = 2) out vec4 c; layout(location = 3) out vec4 d; uniform float first;\n";

// Each puff is a ball, ragged in its own way, and keeps its shape as it drifts.
const PUFF_V = `${HEAD}layout(location = 0) in vec4 ball; layout(location = 1) in vec2 more; uniform float first; flat out vec4 at; flat out vec4 own; out vec2 px;
void main() {
    float z = (V.z - 1.) * .5 + ball.w / DEEP, rz = max(ball.z / DEEP, 1.);
    px = (vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.) * (ball.z + 1.); at = vec4(ball.z, z, rz, more.x); own = vec4(more.y, more.y * .37, more.y * .71, 0);
    vec2 p = (ball.xy + px) / vec2(${WIDTH}, ${SKY}) * 2. - 1.;
    gl_Position = z + rz < first || z - rz > first + 3. ? vec4(2, 2, 2, 1) : vec4(p, 0, 1);
}`;
const PUFF_F = `${HEAD}flat in vec4 at; flat in vec4 own; in vec2 px; ${FOUR}uniform sampler3D rough;
float part(float k) {
    float z = first + k - at.y, e = 1. - dot(px, px) / (at.x * at.x) - z * z / (at.z * at.z); if (e <= 0.) return 0.;
    return max(e - 1.1 * (1.15 - e * .55) * texture(rough, (vec3(px, z * DEEP) + own.xyz) / 72.).r, 0.) * .75 * at.w;
}
void main() { if (dot(px, px) > at.x * at.x) discard; a = vec4(part(0.)); b = vec4(part(1.)); c = vec4(part(2.)); d = vec4(part(3.)); }`;

// Puffs, a little softened, and the body of the cloud behind them. Puffs may reach out over the top and sides of the cloud, but below it they fade: that keeps bases flat, without a cut.
const BODY_F = `${HEAD}in vec2 uv; ${FOUR}uniform sampler3D raw; uniform sampler2D air; vec4 s; float cut; ${NEAR}
float part(float k) {
    float z = first + k; vec3 p = vec3(uv, (z + .5) / V.z), o = vec3(.62 / V.xy, .3 / V.z);
    float t = (texture(raw, p + vec3(o.x, o.y, o.z)).r + texture(raw, p + vec3(-o.x, o.y, -o.z)).r + texture(raw, p + vec3(o.x, -o.y, -o.z)).r + texture(raw, p + vec3(-o.x, -o.y, o.z)).r) * .25;
    float far = abs(z - (V.z - 1.) * .5) * DEEP / (26. * s.g + 1.);
    return (t + clamp(1. - far * far, 0., 1.) * .11 * s.r) * cut;
}
void main() {
    if (!near(uv)) { a = b = c = d = vec4(0); return; } s = texture(air, uv * vec2(1, ${SKY / HEIGHT}));
    vec2 p = uv * vec2(1, ${SKY / HEIGHT}); const vec2 o = 1. / vec2(${WIDTH}, ${HEIGHT}); cut = s.r;
    for (float k = 1.; k < 4.; k++) cut = max(cut, max(texture(air, p + vec2(0, 5. * k) * o).r, max(texture(air, p + vec2(4. * k, 2. * k) * o).r, texture(air, p + vec2(-4. * k, 2. * k) * o).r)));
    cut = smoothstep(.10, .34, cut);
    a = vec4(part(0.)); b = vec4(part(1.)); c = vec4(part(2.)); d = vec4(part(3.));
}`;

// How much light gets to each part: from the sun, from the sky above, and from the ground below. The lines to a far-off sun
// all meet at its disc, as you see it, so each cloud is lit on the side that faces it.
const LIGHT_F = `${HEAD}in vec2 uv; ${FOUR}uniform sampler3D body; uniform sampler2D air; uniform vec2 disc; ${NEAR}
float at(vec3 p) { return texture(body, p).r * 2.; }
vec4 part(float k) {
    vec3 p = vec3(uv, (first + k + .5) / V.z), px = vec3(${WIDTH}, ${SKY}, ${VZ * DEEP}), to = normalize(vec3((disc - uv * px.xy) / 150., -.55)) / px;
    float t = 0., up = 0., down = 0., far = 1., wide = 2.;
    for (int m = 0; m < 10; m++) { t += at(p + to * far) * wide; far += wide * 1.15; wide *= 1.25; }
    for (float m = 1.; m < 6.; m++) up += at(p - vec3(0, m * 5. / px.y, 0)) * 9.;
    for (float m = 1.; m < 5.; m++) down += at(p + vec3(0, m * 5. / px.y, 0)) * 9.;
    return vec4(.52 * exp(-t * .26) + .48 * 1.07 / (1.07 + .18 * t), 1. / (1. + .054 * up), 1. / (1. + .054 * down), 1);
}
void main() { if (!near(uv)) { a = b = c = d = vec4(1); return; } a = part(0.); b = part(1.); c = part(2.); d = part(3.); }`;

// Looking through it, front to back. Then the edges: soft, on the pixel grid, in a few steps.
const LOOK_F = `${HEAD}in vec2 uv; out vec4 color; uniform sampler3D body, lights; uniform sampler2D air; uniform vec2 disc; uniform vec3 sun, sky, ground; uniform float wet; ${NEAR}
void main() {
    color = vec4(0); if (!near(uv)) return;
    vec2 px = floor(uv * vec2(${WIDTH}, ${SKY})) + .5; float through = 1.; vec3 c = vec3(0); const vec3 o = vec3(1.6 / ${LX}., 1.6 / ${LY}., 1. / ${VZ}.);
    for (float k = 0.; k < V.z; k++) {
        vec3 p = vec3(uv, (k + .5) / V.z); float d = texture(body, p).r * 2.; if (d < .004) continue;
        float stops = 1. - exp(-d * mix(.15, .22, wet) * DEEP); vec3 l = texture(lights, p).rgb;
        // It spreads sideways, from lit parts into shaded ones.
        l = l * .5 + (texture(lights, p + vec3(o.x, 0, -o.z)).rgb + texture(lights, p + vec3(-o.x, 0, o.z)).rgb + texture(lights, p + vec3(0, o.y, o.z)).rgb + texture(lights, p - vec3(0, o.y, o.z)).rgb) * .125;
        c += through * stops * (sun * l.r * 1.24 + sky * (l.g * .42 + l.b * .168) + ground * l.b * .525); through *= 1. - stops; if (through < .012) break;
    }
    // Drops send most light onwards, so thin edges near the sun glow.
    float far = length(px - disc), solid = 1. - through; if (solid < .02) return; c += sun * (.9 * exp(-far / 26.) + .35 * exp(-far / 80.)) * through * solid * 3.2;
    ivec2 g = ivec2(px) & 3; int q = g.x ^ g.y; float dots = (float(((q & 1) << 3) | ((g.y & 1) << 2) | (q & 2) | (g.y >> 1)) + .5) / 16. - .5;
    c /= solid * (1. + wet * .75); c = mix(c, .62 + .4 * (1. - exp(-(c - .62) / .4)), step(.62, c)); // keeps the brightest parts from burning out
    color = vec4(floor(pow(max(c, 0.), vec3(1. / 2.2)) * 42. + .5 + dots * .7) / 42., clamp(floor(solid * 24. + .5 + dots * .7) / 24., 0., 1.));
}`;

/** The raggedness of the puffs: two sizes of noise in one block that repeats. */
function noise() {
    const N = 64, out = new Uint8Array(N ** 3), one = (cells: number, seed: number) => {
        const grid = new Float32Array(cells ** 3); let h = seed; for (let i = 0; i < grid.length; i++) { h = Math.imul(h ^ h >>> 15, 0x2c1b3c6d) + i | 0; h = Math.imul(h ^ h >>> 12, 0x297a2d39); grid[i] = ((h ^ h >>> 15) >>> 0) / 2 ** 32; }
        const near = Array.from({ length: N }, (_, i) => { const x = i * cells / N, k = Math.floor(x), f = x - k; return [k, (k + 1) % cells, f * f * (3 - 2 * f)]; });
        return (x: number, y: number, z: number) => { const [a, b, f] = near[x], [c, d, g] = near[y], [e, i, j] = near[z], at = (z: number, y: number) => grid[(z * cells + y) * cells + a] * (1 - f) + grid[(z * cells + y) * cells + b] * f; return (at(e, c) * (1 - g) + at(e, d) * g) * (1 - j) + (at(i, c) * (1 - g) + at(i, d) * g) * j; };
    };
    const large = one(16, 7), small = one(32, 11);
    for (let z = 0, i = 0; z < N; z++) for (let y = 0; y < N; y++) for (let x = 0; x < N; x++, i++) out[i] = 255 * (.62 * large(x, y, z) + .38 * small(x, y, z));
    return out;
}

export interface Sky { mist: boolean; air: Uint8Array; puffs: Float32Array; count: number; }

/** Makes the picture of the clouds in a texture on unit `unit`; units above it are used here too. */
export function createClouds(gl: WebGL2RenderingContext, unit: number) {
    const program = (vertex: string, fragment: string, units: Record<string, number>) => {
        const p = gl.createProgram()!;
        for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]] as const) {
            const shader = gl.createShader(kind)!; gl.shaderSource(shader, source); gl.compileShader(shader); gl.attachShader(p, shader);
            if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(shader) ?? "shader");
        }
        gl.linkProgram(p); gl.useProgram(p); const at: Record<string, WebGLUniformLocation | null> = {};
        for (const name of ["first", "disc", "sun", "sky", "ground", "wet"]) at[name] = gl.getUniformLocation(p, name);
        for (const name in units) gl.uniform1i(gl.getUniformLocation(p, name), units[name]);
        return { p, at };
    };
    const [AIR_, NOISE, RAW, BODY, LIGHTS] = [1, 2, 3, 4, 5].map(k => unit + k);
    const block = (unit: number, w: number, h: number, d: number, kind: number, wrap: number) => {
        const t = gl.createTexture(); gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_3D, t); gl.texStorage3D(gl.TEXTURE_3D, 1, kind, w, h, d);
        for (const k of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_3D, k, gl.LINEAR);
        for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T, gl.TEXTURE_WRAP_R]) gl.texParameteri(gl.TEXTURE_3D, k, wrap); return t;
    };
    const flat = (unit: number, w: number, h: number, filter: number) => {
        const t = gl.createTexture(); gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, w, h);
        for (const k of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, k, filter); for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, k, gl.CLAMP_TO_EDGE); return t;
    };
    const picture = flat(unit, WIDTH, SKY, gl.NEAREST); flat(AIR_, WIDTH / AIR, HEIGHT / AIR, gl.LINEAR);
    block(NOISE, 64, 64, 64, gl.R8, gl.REPEAT); gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1); gl.texSubImage3D(gl.TEXTURE_3D, 0, 0, 0, 0, 64, 64, 64, gl.RED, gl.UNSIGNED_BYTE, noise());
    const raw = block(RAW, VX, VY, VZ, gl.R8, gl.CLAMP_TO_EDGE), body = block(BODY, VX, VY, VZ, gl.R8, gl.CLAMP_TO_EDGE), lights = block(LIGHTS, LX, LY, VZ, gl.RGBA8, gl.CLAMP_TO_EDGE);
    const four = [0, 1, 2, 3].map(k => gl.COLOR_ATTACHMENT0 + k);
    const into = (t: WebGLTexture | null) => Array.from({ length: GROUPS }, (_, g) => { const f = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, f); four.forEach((a, k) => gl.framebufferTextureLayer(gl.FRAMEBUFFER, a, t, 0, g * 4 + k)); gl.drawBuffers(four); return f; });
    const toRaw = into(raw), toBody = into(body), toLights = into(lights), toPicture = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, toPicture); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, picture, 0); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); gl.bindFramebuffer(gl.FRAMEBUFFER, null);

    const splat = program(PUFF_V, PUFF_F, { rough: NOISE }), fill = program(FULL, BODY_F, { raw: RAW, air: AIR_ }), shine = program(FULL, LIGHT_F, { body: BODY, air: AIR_ }), see = program(FULL, LOOK_F, { body: BODY, lights: LIGHTS, air: AIR_ });
    const none = gl.createVertexArray(), balls = gl.createVertexArray(), buffer = gl.createBuffer(); gl.bindVertexArray(balls); gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 24, 0); gl.vertexAttribDivisor(0, 1); gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 24, 16); gl.vertexAttribDivisor(1, 1); gl.bindVertexArray(null);
    let turn = 0, any = false, misty = false, clear = true, wait = 0;
    // Where there's no graphics card and the processor draws, the sky's picture is made less often.
    const info = gl.getExtension("WEBGL_debug_renderer_info"), rest = info && /swiftshader|llvmpipe|software|basic render/i.test(String(gl.getParameter(info.UNMASKED_RENDERER_WEBGL))) ? 3 : 0;

    /** Does one of the three jobs. `sky` is asked for only when it's needed. Leaves the screen as the target, and no program or vertex array it can count on. */
    return function clouds(sky: () => Sky, sun: number[]) {
        if (wait > 0) { wait--; return; }
        wait = clear ? 0 : rest;
        const now = turn; turn = (turn + 1) % 3;
        if (now === 0) {
            const { mist, air, puffs, count } = sky(); any = count > 0;
            if (mist || misty) { gl.activeTexture(gl.TEXTURE0 + AIR_); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH / AIR, HEIGHT / AIR, gl.RGBA, gl.UNSIGNED_BYTE, air); }
            misty = mist; if (!any && clear) return;
            gl.bindVertexArray(balls); gl.bindBuffer(gl.ARRAY_BUFFER, buffer); gl.bufferData(gl.ARRAY_BUFFER, puffs.subarray(0, count * 6), gl.STREAM_DRAW);
            gl.useProgram(splat.p); gl.viewport(0, 0, VX, VY); gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE); gl.clearColor(0, 0, 0, 0);
            for (let g = 0; g < GROUPS; g++) { gl.bindFramebuffer(gl.FRAMEBUFFER, toRaw[g]); gl.clear(gl.COLOR_BUFFER_BIT); gl.uniform1f(splat.at.first, g * 4); if (any) gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, count); }
            gl.disable(gl.BLEND);
        } else if (!any && clear) return;
        else if (now === 1) {
            gl.bindVertexArray(none); gl.useProgram(fill.p); gl.viewport(0, 0, VX, VY); for (let g = 0; g < GROUPS; g++) { gl.bindFramebuffer(gl.FRAMEBUFFER, toBody[g]); gl.uniform1f(fill.at.first, g * 4); gl.drawArrays(gl.TRIANGLES, 0, 3); }
            gl.useProgram(shine.p); gl.uniform2f(shine.at.disc, sun[0], sun[1]); gl.viewport(0, 0, LX, LY); for (let g = 0; g < GROUPS; g++) { gl.bindFramebuffer(gl.FRAMEBUFFER, toLights[g]); gl.uniform1f(shine.at.first, g * 4); gl.drawArrays(gl.TRIANGLES, 0, 3); }
        } else {
            gl.bindVertexArray(none); gl.useProgram(see.p); gl.bindFramebuffer(gl.FRAMEBUFFER, toPicture); gl.viewport(0, 0, WIDTH, SKY);
            gl.uniform2f(see.at.disc, sun[0], sun[1]); gl.uniform1f(see.at.wet, sun[17]); gl.uniform3f(see.at.sun, sun[8], sun[9], sun[10]); gl.uniform3f(see.at.sky, sun[11], sun[12], sun[13]); gl.uniform3f(see.at.ground, sun[14], sun[15], sun[16]);
            gl.drawArrays(gl.TRIANGLES, 0, 3); clear = !any;
        }
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    };
}
