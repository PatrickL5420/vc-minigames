/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Draws the core's picture with WebGL2: solids as they are, the liquid with a lit surface.

import { byName } from "../materials";
import { WAVE_ROWS } from "../core";
import { CLEAR, HEIGHT, WIDTH } from "../worlds";
import { createClouds, SKY, type Sky } from "./clouds";

const VERTEX = `#version 300 es
out vec2 uv;
void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; uv = p; gl_Position = vec4(p.x * 2. - 1., 1. - p.y * 2., 0, 1); }`;

const FRAGMENT = `#version 300 es
precision highp float;
in vec2 uv;
out vec4 color;
uniform sampler2D hills, grown, haze, waves, tone, froth, path, image, liquid, lit, mist, clouds;
uniform vec3 disc, sun;           // where the sun is, and the light of the sky; its colour and strength
uniform vec3 water, soil, hand;   // hand: x, y, radius (px), 0 = hidden
uniform vec4 tint;                // what's dissolved, how much it sends back, how bright, how much it mirrors
uniform float down, shimmer, caught, shears;
uniform vec3 marks[5];            // suggested cuts: x, y, how far they've faded in
const float edge = .23; // how thick the liquid is at its surface
const float METRE = .13;      // for light, a pixel of water counts as this many metres
const vec3 PURE = vec3(.2644, .0565, .0100), STAIN = vec3(.078, .192, .687); // at 610, 550 and 465 nm. Water: Pope and Fry 1997. Dissolved matter: for each 1/m at 440 nm, falling by 1.5% a nanometre
const vec2 size = vec2(${WIDTH}, ${HEIGHT});

// The liquid's thickness here. Ground and solids hold no liquid, so they are left out of the
// average; without that, water would look thin along every wall.
vec2 depth(vec2 p) {
    vec2 t = vec2(0); float open = 0.;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        vec4 s = texture(liquid, (p + vec2(i, j) * .9) / size); float w = (i == 0 ? 2. : 1.) * (j == 0 ? 2. : 1.);
        t += s.rg * w; open += w * (1. - s.b * .85);
    }
    return t / max(open, 3.);
}

// The same, quicker and rougher: enough to tell which way the surface faces.
float rough(vec2 p) {
    vec4 a = texture(liquid, (p + vec2(.7, .7)) / size), b = texture(liquid, (p + vec2(-.7, .7)) / size), c = texture(liquid, (p + vec2(.7, -.7)) / size), d = texture(liquid, (p + vec2(-.7, -.7)) / size);
    return (a.r + b.r + c.r + d.r) / max(4. - (a.b + b.b + c.b + d.b) * .85, .8);
}

// How the ripples above gather the sun's light at a point under water, or spread it: 1 is even light.
float beam(vec2 p) {
    float top = texelFetch(waves, ivec2(p.x, 0), 0).r * 255., deep = p.y - top * 2. - 1.;
    return top > 254. || deep <= 0. || deep > 86. ? 1. : min(texture(waves, vec2(p.x / size.x, (4.5 + deep / 3.) / ${WAVE_ROWS}.)).r * 3.984, 2.6);
}

// Land far behind the garden. The air between takes some of its light and adds its own, more of it the further off (Koschmieder 1924): what's left is in the picture's alpha.
vec4 hill(vec2 p, vec3 air, float day) {
    ivec2 at = ivec2(clamp(p, vec2(0), size - 1.)); vec4 h = texelFetch(hills, at, 0), g = texelFetch(grown, at, 0); if (g.a > 0.) h = g; // what grows there stands before the rock
    float covers = min(h.a * 12., 1.); h.a *= exp(-texture(haze, p / size).r * 1.6 * 1.15); vec3 lit = mix(vec3(.24, .26, .35), vec3(.74, .74, .75), day) + sun * .46;
    return vec4(mix(air * vec3(1.05, 1.04, 1.02), h.rgb * lit, h.a), covers);
}

// The sky as still water shows it.
vec3 sky(vec2 p, float day, float low) {
    float up = 1. - p.y / size.y; vec3 back = mix(mix(vec3(.105, .098, .155), vec3(.052, .06, .105), smoothstep(0., .9, up)), mix(vec3(.50, .56, .58), vec3(.27, .37, .48), smoothstep(.05, 1., up)), day);
    back = mix(back, vec3(.78, .43, .25), low * .8 * exp(-length(p - disc.xy) / 260.) * (1. - up * .5));
    if (p.y > 0. && p.y < ${SKY}.) { vec4 cloud = texelFetch(clouds, ivec2(p), 0); back = mix(back, cloud.rgb, cloud.a * .94); }
    vec4 h = hill(p, back, day); return mix(back, h.rgb, h.a);
}

// Water. What reaches your eye is the bank behind it, lit through the water above and seen through the water in
// front, and light that the water itself sends back on the way. Each colour is lost at its own rate.
vec3 pool(vec2 p, vec2 d, vec3 back, vec3 shine, vec2 light, float grain, float day, float low) {
    vec4 way = texture(path, p / size); if (way.b == 0.) way = texture(path, (p + vec2(0, 1)) / size); // the topmost, half-full row goes with what's under it
    if (way.b == 0.) way = texture(path, (p + vec2(p.x < disc.x ? 1 : -1, 0)) / size);
    way *= vec4(127.5, 127.5, 63.75, 1.); float down = way.r;
    // How much of a pool's colour the water shows, and how deep it lies, follow slowly, and are carried along with the water.
    vec4 own = texture(tone, p / size); if (own.a < .02) own = texture(tone, (p + vec2(0, 2)) / size); own.rgb /= max(own.a, .02); float under = own.r * 127.5, wide = own.b, thin = 1. - wide;
    float cloudy = texture(liquid, p / size).a;
    // Per metre, for red, green and blue: taken in by pure water, by what's dissolved in it, and by soil; and sent back.
    vec3 gives = vec3(tint.y) + vec3(.0006, .0010, .0021) + cloudy * vec3(5., 3.6, 2.1), takes = PURE + tint.x * STAIN + cloudy * vec3(.8, 1.5, 3.4), all = takes + gives, dims = max(PURE + tint.x * STAIN + tint.y * .35 + cloudy * .2 - .09, 0.); // the light map has already taken the .09 all colours share
    float through = mix(min(way.b, 8.) * .5, own.g * 127.5 * 1.15 + 3., wide) * METRE;           // the pond is a bowl: the bank behind is nearer in the shallows
    vec3 lit = pow(shine, vec3(2.2)), sunk = lit * exp(-dims * under * METRE), clear = exp(-all * through);
    float speck = fract(sin(dot(floor(p), vec2(41.3, 17.7))) * 9371.3);
    // Behind it is the open garden, as behind everything here, with a hint of the far bank low down.
    vec3 bank = mix(pow(back, vec3(2.2)) * mix(vec3(1), exp(-dims * under * METRE), wide * .8), pow(vec3(.59, .52, .41) * (.95 + .08 * speck), vec3(2.2)) * sunk, wide * .22);
    vec3 body = bank * clear + mix(lit, sunk, wide) * mix(vec3(tint.z), vec3(.34), min(cloudy * 12., 1.)) * gives / all * (1. - clear);
    body = pow(body, vec3(1. / 2.2));
    // The surface: it mirrors the sky and what stands over it, most at the very top, where you see along it.
    float still = 1. - smoothstep(.03, .3, d.y);
    // Ripples tilt it. Seen a little from above, the rows below the edge are the surface further off.
    int col = int(clamp(p.x + (down - 1.) * 2., 0., size.x - 1.)); float ripple = (texelFetch(waves, ivec2(col, 1), 0).r * 255. - 128.) / 320., high = (texelFetch(waves, ivec2(col, 2), 0).r * 255. - 128.) / 60.;
    vec2 m = vec2(p.x + ripple * 40. + (rough(p + vec2(1.5, 0)) - rough(p - vec2(1.5, 0))) * 6., p.y - 2. * down - 1.);
    vec4 stands = m.y > 0. ? texture(image, m / size) : vec4(0); vec3 seen = sky(vec2(clamp(p.x + ripple * 160., 0., size.x), max(p.y - down * 5. - 8., 1.)), day, low); if (stands.a > .5 && down > 1.2) seen = stands.rgb * shine * .8;
    seen = mix(seen, vec3(.17, .125, .09) * shine, way.a); // the underside of what floats
    float mirror = (tint.w * exp(-down / (8. + 34. * tint.w)) * mix(.35, 1., still) + .30 * smoothstep(2.2, .6, down) * (1. - way.a)) * wide;
    body = mix(body, seen * mix(vec3(1), vec3(1.12), smoothstep(2., .6, down)), clamp(mirror, 0., .92));
    // The side of a ripple that faces the sun is brighter, and where its tilt is right to send the sun to your eye, it glints.
    float near = smoothstep(4.5, 1., down) * wide * (1. - way.a), stirred = smoothstep(.012, .06, abs(ripple) + abs(high) * .08), aim = clamp((320. - disc.x) / max(585. - disc.y, 60.), -.6, .6) * .22;
    body += shine * clamp(ripple * sign(p.x - disc.x) * .9, -.07, .14) * near;
    body += sun * light.r * exp(-pow((ripple - aim) / .035, 2.)) * stirred * near * near * mix(.2, .5, shimmer);
    float fast = smoothstep(.16, .8, d.y);
    vec2 tilt = vec2(rough(p + vec2(1, 0)) - rough(p - vec2(1, 0)), rough(p + vec2(0, 1)) - rough(p - vec2(0, 1))); vec2 to = normalize(vec2(disc.x - p.x, min(disc.y - p.y, -60.)));
    if (thin > 0.) {
        // A stream or a drop is a round lens of clear water. Straight through the middle you see what's behind it; towards the edge the light is bent
        // more and more, by 2 (asin b - asin b / 1.33), so what you see there comes from the other side. Only the very rim mirrors, and the sun glints in it.
        float b = min(length(tilt) * 1.9, .97), turn = 2. * (asin(b) - asin(b / 1.333)), rim = .02 + .98 * pow(1. - sqrt(1. - b * b), 5.); vec2 out_ = -tilt / max(length(tilt), 1e-4);
        vec2 seen_ = clamp(p - out_ * min(tan(turn), 2.5) * 190., vec2(1.), size - 1.);
        vec3 lens = back + sky(seen_, day, low) - sky(p, day, low); lens = mix(lens, sky(clamp(p + out_ * 120., vec2(1.), size - 1.), day, low) * 1.12, rim);
        lens += (vec3(.022, .032, .034) + vec3(.15, .17, .17) * smoothstep(.55, .95, b) + sun * .9 * light.r * pow(max(dot(out_, to), 0.), 14.) * smoothstep(.4, .8, b) * (1. - .75 * smoothstep(8., 30., way.b))) * mix(.4, 1., day);
        body = mix(body, lens, thin);
    }
    // On a pool, the side of a wave that faces the sun catches it.
    body += vec3(.30, .34, .33) * clamp(dot(-tilt, to) * 1.8, 0., .6) * shine * .5 * smoothstep(3., 1., down) * (1. - way.a) * fast * (1. - thin);
    // Broken water is white with trapped air.
    body = mix(body, vec3(.84, .92, .94) * shine, fast * (1. - smoothstep(3., 14., down) * wide) * mix(.14, .22, shimmer) * (.7 + .3 * speck) * (1. - thin * .75));
    return body;
}

void main() {
    // Everything is on the world's pixel grid, water included.
    vec2 p = floor(uv * size) + .5;
    float up = 1. - uv.y;
    // The sky, from night to day, warm towards a low sun, and dithered so it doesn't band.
    float grain = fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
    vec3 back = mix(vec3(.105, .098, .155), vec3(.052, .06, .105), smoothstep(0., .9, up));
    vec2 light = texture(lit, uv).rg;          // of the sun, and of the sky
    float day = disc.z, far = length(p - disc.xy), low = smoothstep(150., 285., disc.y) * smoothstep(-.02, .5, day);
    back = mix(back, mix(vec3(.50, .56, .58), vec3(.27, .37, .48), smoothstep(.05, 1., up)), day);
    back = mix(back, vec3(.78, .43, .25), low * .8 * exp(-far / 260.) * (1. - up * .5));
    back += sun * (.10 * exp(-far / 70.) + .065 * light.r * (.35 + .65 * exp(-far / 330.)));   // lit air, so shade shows in it
    vec3 air = back;
    back = mix(back, mix(vec3(1., .62, .34), vec3(1., .94, .8), smoothstep(.1, .75, sun.b)), step(far, 9.) * smoothstep(300., 285., disc.y));
    back += (grain - .5) * .008;
    // Clouds stand behind the garden and in front of the sun, with a little haze between them and us.
    if (p.y < ${SKY}.) { vec4 cloud = texelFetch(clouds, ivec2(p), 0); back = mix(back, mix(cloud.rgb, back, .06), cloud.a); }
    vec4 land = hill(p, air, day); back = mix(back, land.rgb + (grain - .5) * .012, land.a);
    // What falls on things: from the sun, from the sky, and enough from in front to see a cut through the ground by.
    vec3 shine = mix(vec3(.42, .45, .58), vec3(.74, .74, .75), day) + mix(vec3(.05, .06, .10), vec3(.06, .08, .11), day) * light.g + sun * .52 * light.r;
    vec4 s = texture(image, uv);
    if (s.a > 0. && s.a < .5) back = mix(back, s.rgb * shine * .3, s.a * 2.3 * .93); // the back of a cave
    vec3 c = back;
    if (s.a > .5) {
        // Matter is never covered by the water beside it. It shows how damp it is itself, which
        // only changes gradually: darker, and a little cooler.
        float damp = texture(liquid, p / size).a;
        // Wet ground is darker because water passes light deeper into it: measured, about half
        // as bright, most of it from the first of the water. Full to the brim, its face shines.
        c = s.rgb * mix(vec3(1), vec3(.43, .4, .42), 1. - pow(1. - damp, 1.35)) + water * .03 * damp;
        float above = texture(image, (p - vec2(0, 1)) / size).a; c += vec3(.10, .11, .12) * smoothstep(.8, 1., damp) * (1. - step(.5, above));
        shine += sun * .52 * light.r * (beam(p) - 1.); // on the bed, the light the ripples above have gathered
        c *= shine;
        // Under water, what lights it has lost some of its colour on the way down.
        float down = texture(path, p / size).r * 127.5; if (down > 1.) c *= pow(exp(-max(PURE + tint.x * STAIN + tint.y * .35 - .09, 0.) * down * METRE), vec3(1. / 2.2));
    } else {
        // Most of the rest is dry, and is done here.
        vec2 d = depth(p);
        float wet = smoothstep(edge - .05, edge + .05, d.x);
        if (wet > 0.) {
            // Water scatters light, so shadows in it soften with depth.
            float blur = texture(path, p / size).r * 127.5 * .28; vec2 soft = light * .28;
            for (int k = 1; k < 4; k++) for (int q = -1; q < 2; q += 2) { vec2 at = texture(lit, (p + vec2(float(q) * (float(k) - .5 + grain * .6) * blur * .5, 0)) / size).rg; soft += at * (k == 1 ? .16 : k == 2 ? .125 : .075); }
            soft = mix(light, soft, min(blur, 1.)); shine += vec3(.06, .08, .11) * day * (soft.g - light.g) + sun * .52 * (soft.r - light.r);
            shine += sun * .52 * soft.r * (beam(p) - 1.) * mix(.22, .8, min(texture(liquid, p / size).a * 6., 1.)); // and in the water, as far as there's something in it to catch it
            c = mix(back, pool(p, d, back, shine, light, grain, day, low), wet);
        }
    }
    // Froth. Light wanders through it, from bubble to bubble, and comes back out white. It gets as far as the bubbles are big, and further the
    // drier they are: l = 2R (0.14 / wet + 1.5) (Vera, Saint-Jalmes and Durian, 2001). So it glows from inside, softest in its shade.
    vec4 foam = texture(froth, p / size);
    if (s.a < .5 && foam.r + foam.a > 0.) {
        float under = foam.a * .42; c = mix(c, c * .6 + vec3(.40, .47, .46) * shine, under); // bubbles still in the water
        float reach = .55 * (.14 / max(foam.b * .51, .05) + 1.5), into = max(foam.g * 15.9 - .5, 0.) / reach;
        float faces = texture(froth, (p + vec2(0, 1)) / size).r - texture(froth, (p - vec2(0, 1)) / size).r + (texture(froth, (p + vec2(sign(p.x - disc.x), 0)) / size).r - texture(froth, (p - vec2(sign(p.x - disc.x), 0)) / size).r) * .6;
        vec3 glow = (mix(vec3(.60, .66, .80), vec3(.80, .85, .87), day) + sun * .30 * light.r) * mix(.80, 1.06, 1. / (1. + .55 * into)) * exp(-into * vec3(.055, .022, .018)) * (1. + .07 * clamp(faces, -1., 1.));
        c = mix(c, min(glow, vec3(1)), smoothstep(.2, .7, foam.r) * .97);
    }
    // Mist by the ground, in a few soft steps. In front of things it's thinner than against the sky, as they stand in the middle of it.
    float thick = texture(mist, p / size).b;
    if (thick > .004) {
        float veil = (1. - exp(-thick * 2.6)) * (s.a > .5 ? .5 : 1.);
        veil = floor(veil * 9. + grain * .7 + .15) / 9.;
        c = mix(c, mix(vec3(.17, .18, .25), vec3(.66, .71, .75), day) + sun * .26 * light.r, veil * .85);
    }
    if (hand.z > 0. && shears < .5) {
        float r = abs(length(uv * size - hand.xy) - hand.z);
        c = mix(c, vec3(1), (1. - smoothstep(.25, .75, r)) * mix(.34, .7, down));
    }
    // Suggested cuts and the shears are see-through, and on the pixel grid like everything else.
    // A thin shadow round them keeps them readable on blossom.
    float white = 0., dark = 0.;
    for (int k = 0; k < 5; k++) if (marks[k].z > 0.) {
        float r = length(p - floor(marks[k].xy) - .5);
        // The one the shears have caught on turns solid.
        float on = caught * (1. - smoothstep(1.5, 4., length(marks[k].xy - hand.xy)));
        white = max(white, step(abs(r - 2.2), .5) * mix(.5, .95, on) * marks[k].z); dark = max(dark, step(abs(r - 3.2), .5) * .22 * marks[k].z);
    }
    if (hand.z > 0. && shears > .5) {
        float r = length(p - floor(hand.xy) - .5);
        white = max(white, max(step(r, .5) * .85, step(abs(r - floor(hand.z + .5)), .5) * mix(.28, .6, down)));
    }
    c = mix(c, vec3(.03, .03, .06), dark * (1. - step(.01, white)));
    c = mix(c, vec3(1), white);
    color = vec4(c, 1);
}`;

// Raindrops: see-through streaks, one pixel wide, on the pixel grid like everything else.
const RAIN_V = `#version 300 es
layout(location = 0) in vec4 drop; flat out float clear;
void main() { vec2 p = floor(drop.xy) + vec2(gl_VertexID & 1, (gl_VertexID >> 1) == 0 ? 1. - floor(drop.z + .5) : 1.); clear = drop.w; gl_Position = vec4(p.x / ${WIDTH / 2}. - 1., 1. - p.y / ${HEIGHT / 2}., 0, 1); }`;
const RAIN_F = `#version 300 es
precision mediump float; flat in float clear; uniform vec3 shine; out vec4 color; void main() { color = vec4(shine, clear); }`;

// High streaks: soft strands, lit like the clouds, on the pixel grid and in a few steps.
const ICE_V = `#version 300 es
layout(location = 0) in vec4 ends; layout(location = 1) in vec4 sides; layout(location = 2) in vec2 thick; out float across; out float dense;
void main() { bool far = (gl_VertexID >> 1) == 1; across = float(gl_VertexID & 1) * 2. - 1.; dense = far ? thick.y : thick.x; vec2 p = far ? ends.zw + sides.zw * across : ends.xy + sides.xy * across;
    gl_Position = vec4(p.x / ${WIDTH / 2}. - 1., 1. - p.y / ${HEIGHT / 2}., 0, 1); }`;
const ICE_F = `#version 300 es
precision highp float; in float across; in float dense; uniform vec3 shine; out vec4 color;
void main() { float e = 1. - across * across; ivec2 g = ivec2(gl_FragCoord.xy) & 3; int q = g.x ^ g.y; float dots = (float(((q & 1) << 3) | ((g.y & 1) << 2) | (q & 2) | (g.y >> 1)) + .5) / 16. - .5;
    color = vec4(shine, clamp(floor(dense * e * 60. + .5 + dots * .7) / 60., 0., 1.)); }`;

export interface HandLook { x: number; y: number; radius: number; down: boolean; marks: [x: number, y: number, shown: number][]; caught: number; shears: boolean; }

export function createRenderer(canvas: OffscreenCanvas | HTMLCanvasElement) {
    const gl = canvas.getContext("webgl2", { alpha: false, antialias: false, depth: false, powerPreference: "low-power" }) as WebGL2RenderingContext | null;
    if (!gl) throw new Error("WebGL2 isn't available");

    const make = (vertex: string, fragment: string) => {
        const program = gl.createProgram()!;
        for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]] as const) {
            const shader = gl.createShader(kind)!;
            gl.shaderSource(shader, source);
            gl.compileShader(shader);
            gl.attachShader(program, shader);
            if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(shader) ?? "shader");
        }
        gl.linkProgram(program);
        return program;
    };
    const falling = make(RAIN_V, RAIN_F), shine = gl.getUniformLocation(falling, "shine"), strands = make(ICE_V, ICE_F), white = gl.getUniformLocation(strands, "shine"), program = make(VERTEX, FRAGMENT);
    gl.useProgram(program);

    const at = (name: string) => gl.getUniformLocation(program, name);
    const texture = (unit: number, w: number, h: number, filter: number, kind: number = gl.RGBA8) => {
        gl.activeTexture(gl.TEXTURE0 + unit);
        gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
        gl.texStorage2D(gl.TEXTURE_2D, 1, kind, w, h);
        for (const p of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, p, filter);
        for (const p of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, p, gl.CLAMP_TO_EDGE);
    };
    texture(0, WIDTH, HEIGHT, gl.NEAREST);
    texture(1, WIDTH, HEIGHT, gl.LINEAR);
    texture(2, WIDTH, HEIGHT, gl.NEAREST, gl.RG8);
    texture(9, WIDTH, HEIGHT, gl.LINEAR);
    gl.uniform1i(at("path"), 9);
    texture(10, WIDTH, HEIGHT, gl.NEAREST);
    gl.uniform1i(at("froth"), 10);
    texture(11, WIDTH / 2, HEIGHT / 2, gl.LINEAR); // how much of a pool's colour the water shows, and how deep it lies
    gl.uniform1i(at("tone"), 11);
    const tintAt = at("tint"); gl.uniform4f(tintAt, ...CLEAR);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    texture(12, WIDTH, WAVE_ROWS, gl.LINEAR, gl.R8); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, WAVE_ROWS, gl.RED, gl.UNSIGNED_BYTE, new Uint8Array(WIDTH * WAVE_ROWS).fill(255));
    gl.uniform1i(at("waves"), 12);
    texture(13, WIDTH, HEIGHT, gl.NEAREST); gl.uniform1i(at("hills"), 13);
    texture(14, WIDTH, HEIGHT, gl.NEAREST); gl.uniform1i(at("grown"), 14); texture(15, WIDTH / 8, HEIGHT / 8, gl.LINEAR, gl.R8); gl.uniform1i(at("haze"), 15);
    gl.uniform1i(at("mist"), 4);
    gl.uniform1i(at("clouds"), 3);
    gl.uniform1i(at("lit"), 2);
    gl.uniform1i(at("image"), 0);
    gl.uniform1i(at("liquid"), 1);
    for (const [name, material] of [["water", "Water"], ["soil", "Dirt"]]) gl.uniform3fv(at(name), byName(material).color.map(c => c / 255));
    const disc = at("disc"), sunColour = at("sun"), hand = at("hand"), down = at("down"), shimmer = at("shimmer"), caught = at("caught"), shears = at("shears"), marks = at("marks"), spots = new Float32Array(15);
    const drops = gl.createVertexArray(), dropData = gl.createBuffer(); gl.bindVertexArray(drops); gl.bindBuffer(gl.ARRAY_BUFFER, dropData); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 0, 0); gl.vertexAttribDivisor(0, 1);
    const lines = gl.createVertexArray(), lineData = gl.createBuffer(); gl.bindVertexArray(lines); gl.bindBuffer(gl.ARRAY_BUFFER, lineData);
    [4, 4, 2].forEach((n, k) => { gl.enableVertexAttribArray(k); gl.vertexAttribPointer(k, n, gl.FLOAT, false, 40, k * 16); gl.vertexAttribDivisor(k, 1); });
    const plain = gl.createVertexArray(), clouds = createClouds(gl, 3); // on units 3 to 8; 4 is the air as the core gives it

    return {
        /** What's dissolved in this garden's water, how much light it sends back, how bright that is, and how much it mirrors. */
        tint(dissolved: number, back: number, bright: number, mirror: number) { gl.useProgram(program); gl.uniform4f(tintAt, dissolved, back, bright, mirror); },
        /** What stands behind this garden (worlds/distance.ts). */
        distance(land: Uint8Array) { gl.activeTexture(gl.TEXTURE13); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, land); },
        draw(image: Uint8Array, liquid: Uint8Array, path: Uint8Array, tone: Uint8Array, froth: Uint8Array | null, ripples: Uint8Array | null, far: { from: number; rows: number; grown: Uint8Array; mist: Uint8Array; } | null, light: Uint8Array, sky: () => Sky, ice: Float32Array, rain: Float32Array, sun: number[], look: HandLook, calm: boolean) {
            clouds(sky, sun);
            gl.useProgram(program);
            gl.bindVertexArray(plain);
            gl.viewport(0, 0, canvas.width, canvas.height);
            gl.activeTexture(gl.TEXTURE0);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, image);
            gl.activeTexture(gl.TEXTURE1);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, liquid);
            if (froth) { gl.activeTexture(gl.TEXTURE10); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, froth); }
            if (ripples) { gl.activeTexture(gl.TEXTURE12); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, WAVE_ROWS, gl.RED, gl.UNSIGNED_BYTE, ripples); }
            if (far) { if (far.rows) { gl.activeTexture(gl.TEXTURE14); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, far.from, WIDTH, far.rows, gl.RGBA, gl.UNSIGNED_BYTE, far.grown); } gl.activeTexture(gl.TEXTURE15); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH / 8, HEIGHT / 8, gl.RED, gl.UNSIGNED_BYTE, far.mist); }
            gl.activeTexture(gl.TEXTURE11);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH / 2, HEIGHT / 2, gl.RGBA, gl.UNSIGNED_BYTE, tone);
            gl.activeTexture(gl.TEXTURE9);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, path);
            gl.activeTexture(gl.TEXTURE2);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RG, gl.UNSIGNED_BYTE, light);
            gl.uniform3f(disc, sun[0], sun[1], sun[5]);
            gl.uniform3f(sunColour, sun[2], sun[3], sun[4]);
            gl.uniform3f(hand, look.x, look.y, look.radius);
            gl.uniform1f(down, look.down ? 1 : 0);
            gl.uniform1f(shears, look.shears ? 1 : 0);
            gl.uniform1f(caught, look.caught);
            spots.fill(0);
            look.marks.forEach((m, k) => spots.set(m, k * 3));
            gl.uniform3fv(marks, spots);
            gl.uniform1f(shimmer, calm ? 0 : 1);
            gl.drawArrays(gl.TRIANGLES, 0, 3);
            if (ice.length) {
                gl.useProgram(strands); gl.bindVertexArray(lines); gl.bindBuffer(gl.ARRAY_BUFFER, lineData); gl.bufferData(gl.ARRAY_BUFFER, ice, gl.STREAM_DRAW);
                const [r, g, b] = [0, 1, 2].map(k => Math.min(Math.pow(sun[8 + k] * .8 + sun[11 + k] * .35, 1 / 2.2), .97)); gl.uniform3f(white, r, g, b);
                gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, ice.length / 10); gl.disable(gl.BLEND);
            }
            if (rain.length) {
                const day = sun[5]; gl.useProgram(falling); gl.bindVertexArray(drops); gl.bindBuffer(gl.ARRAY_BUFFER, dropData); gl.bufferData(gl.ARRAY_BUFFER, rain, gl.STREAM_DRAW);
                gl.uniform3f(shine, .22 + .52 * day + .12 * sun[2], .27 + .56 * day + .08 * sun[3], .38 + .54 * day + .05 * sun[4]);
                gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, rain.length / 4); gl.disable(gl.BLEND);
            }
        },
        destroy() { gl.getExtension("WEBGL_lose_context")?.loseContext(); }
    };
}
