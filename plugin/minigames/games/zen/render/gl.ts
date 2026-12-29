/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Draws the core's picture with WebGL2: solids as they are, the liquid with a lit surface.

import { byName } from "../materials";
import { HEIGHT, WIDTH } from "../worlds";
import { createClouds, SKY, type Sky } from "./clouds";

const VERTEX = `#version 300 es
out vec2 uv;
void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; uv = p; gl_Position = vec4(p.x * 2. - 1., 1. - p.y * 2., 0, 1); }`;

const FRAGMENT = `#version 300 es
precision highp float;
in vec2 uv;
out vec4 color;
uniform sampler2D image, liquid, lit, mist, clouds;
uniform vec3 disc, sun;           // where the sun is, and the light of the sky; its colour and strength
uniform vec3 water, soil, hand;   // hand: x, y, radius (px), 0 = hidden
uniform float down, shimmer, caught, shears;
uniform vec3 marks[5];            // suggested cuts: x, y, how far they've faded in
const float edge = .23; // how thick the liquid is at its surface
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
    back = mix(back, mix(vec3(1., .62, .34), vec3(1., .94, .8), smoothstep(.1, .75, sun.b)), step(far, 9.) * smoothstep(300., 285., disc.y));
    back += (grain - .5) * .008;
    // Clouds stand behind the garden and in front of the sun, with a little haze between them and us.
    if (p.y < ${SKY}.) { vec4 cloud = texelFetch(clouds, ivec2(p), 0); back = mix(back, mix(cloud.rgb, back, .06), cloud.a); }
    // What falls on things: from the sun, from the sky, and enough from in front to see a cut through the ground by.
    vec3 shine = mix(vec3(.42, .45, .58), vec3(.74, .74, .75), day) + mix(vec3(.05, .06, .10), vec3(.06, .08, .11), day) * light.g + sun * .52 * light.r;
    vec4 s = texture(image, uv);
    vec3 c = back;
    if (s.a > .5) {
        // Matter is never covered by the water beside it. It shows how damp it is itself, which
        // only changes gradually: darker, and a little cooler.
        float damp = texture(liquid, p / size).a;
        // Wet ground is darker because water passes light deeper into it: measured, about half
        // as bright, most of it from the first of the water. Full to the brim, its face shines.
        c = s.rgb * mix(vec3(1), vec3(.43, .4, .42), 1. - pow(1. - damp, 1.35)) + water * .03 * damp;
        float above = texture(image, (p - vec2(0, 1)) / size).a; c += vec3(.10, .11, .12) * smoothstep(.8, 1., damp) * (1. - step(.5, above));
        c *= shine;
    } else {
        // Most of the rest is dry, and is done here.
        vec2 d = depth(p);
        float wet = smoothstep(edge - .05, edge + .05, d.x);
        if (wet > 0.) {
            float slope = rough(p + vec2(0, 1.5)) - rough(p - vec2(0, 1.5));
            // Deeper water is darker: look up through it.
            float deep = 0.;
            // Two paths that spread apart, and the clearer one counts, so a thin stream casts no shadow.
            for (int k = 0; k < 9; k++) { float r = (float(k) + .3 + grain) * 5.3; vec4 a = texture(liquid, (p - vec2(r * .6, r)) / size), b = texture(liquid, (p - vec2(-r * .6, r)) / size); deep += min(step(edge, a.r + a.b * .3), step(edge, b.r + b.b * .3)); }
            deep /= 9.;
            // Soil in the water clouds it.
            float cloudy = texture(liquid, p / size).a;
            vec3 body = mix(mix(water, soil * 1.35, cloudy * .75) * 1.12, mix(water, soil, cloudy * .75) * .42, deep);
            float foam = smoothstep(.35, .95, d.y) * (1. - deep);
            body = mix(body, vec3(.78, .9, .96), foam * mix(.2, .45, shimmer));
            // Light catches the top of the surface, unless something lies on it.
            float open = 1. - max(texture(liquid, (p - vec2(0, 1)) / size).b, texture(liquid, (p - vec2(0, 2)) / size).b);
            float lit = smoothstep(.16, .5, slope) * (1. - smoothstep(edge, edge + .22, rough(p - vec2(0, 1.6))));
            body += vec3(.34, .42, .44) * lit * open;
            c = mix(back, body * shine, wet * .88);
        }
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
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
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
        draw(image: Uint8Array, liquid: Uint8Array, light: Uint8Array, sky: () => Sky, ice: Float32Array, rain: Float32Array, sun: number[], look: HandLook, calm: boolean) {
            clouds(sky, sun);
            gl.useProgram(program);
            gl.bindVertexArray(plain);
            gl.viewport(0, 0, canvas.width, canvas.height);
            gl.activeTexture(gl.TEXTURE0);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, image);
            gl.activeTexture(gl.TEXTURE1);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, liquid);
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
