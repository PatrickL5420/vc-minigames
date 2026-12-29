/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Draws the core's picture with WebGL2: solids as they are, the liquid with a lit surface.

import { byName } from "../materials";
import { HEIGHT, WIDTH } from "../worlds";

const VERTEX = `#version 300 es
out vec2 uv;
void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; uv = p; gl_Position = vec4(p.x * 2. - 1., 1. - p.y * 2., 0, 1); }`;

const FRAGMENT = `#version 300 es
precision highp float;
in vec2 uv;
out vec4 color;
uniform sampler2D image, liquid;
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
    // Dusk behind the world, dithered so it doesn't band.
    float grain = fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
    vec3 back = mix(vec3(.105, .098, .155), vec3(.052, .06, .105), smoothstep(0., .9, up)) + (grain - .5) * .008;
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
            c = mix(back, body, wet * .88);
        }
    }
    if (hand.z > 0.) {
        float r = abs(length(uv * size - hand.xy) - hand.z);
        float bold = max(caught, down), middle = length(uv * size - hand.xy);
        c = mix(c, vec3(.03, .03, .06), (1. - smoothstep(.6, 1.2, r)) * .6 * bold);
        c = mix(c, vec3(1), (1. - smoothstep(.25, .75, r)) * mix(.34, .95, bold));
        // The shears have no other cursor: a dot, which fills the circle it catches on.
        float dot_ = mix(.75, 1.25, caught);
        c = mix(c, vec3(.03, .03, .06), (1. - smoothstep(dot_ + .4, dot_ + .8, middle)) * .7 * shears * (1. - caught));
        c = mix(c, vec3(1), (1. - smoothstep(dot_, dot_ + .35, middle)) * shears);
    }
    // A white circle with a dark edge, so that it stands out on blossom as well as on bark.
    for (int k = 0; k < 5; k++) if (marks[k].z > 0.) {
        float r = length(uv * size - marks[k].xy), soft = fwidth(uv.x * size.x) * .75, line = abs(r - 2.3);
        c = mix(c, vec3(.03, .03, .06), (1. - smoothstep(.95, .95 + soft, line)) * .8 * marks[k].z);
        c = mix(c, vec3(1), (1. - smoothstep(.45, .45 + soft, line)) * marks[k].z);
    }
    color = vec4(c, 1);
}`;

export interface HandLook { x: number; y: number; radius: number; down: boolean; marks: [x: number, y: number, shown: number][]; caught: number; shears: boolean; }

export function createRenderer(canvas: OffscreenCanvas | HTMLCanvasElement) {
    const gl = canvas.getContext("webgl2", { alpha: false, antialias: false, depth: false, powerPreference: "low-power" }) as WebGL2RenderingContext | null;
    if (!gl) throw new Error("WebGL2 isn't available");

    const program = gl.createProgram()!;
    for (const [kind, source] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]] as const) {
        const shader = gl.createShader(kind)!;
        gl.shaderSource(shader, source);
        gl.compileShader(shader);
        gl.attachShader(program, shader);
        if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(shader) ?? "shader");
    }
    gl.linkProgram(program);
    gl.useProgram(program);
    gl.bindVertexArray(gl.createVertexArray());

    const at = (name: string) => gl.getUniformLocation(program, name);
    const texture = (unit: number, w: number, h: number, filter: number) => {
        gl.activeTexture(gl.TEXTURE0 + unit);
        gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
        gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, w, h);
        for (const p of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, p, filter);
        for (const p of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, p, gl.CLAMP_TO_EDGE);
    };
    texture(0, WIDTH, HEIGHT, gl.NEAREST);
    texture(1, WIDTH, HEIGHT, gl.LINEAR);
    gl.uniform1i(at("image"), 0);
    gl.uniform1i(at("liquid"), 1);
    for (const [name, material] of [["water", "Water"], ["soil", "Dirt"]]) gl.uniform3fv(at(name), byName(material).color.map(c => c / 255));
    const hand = at("hand"), down = at("down"), shimmer = at("shimmer"), caught = at("caught"), shears = at("shears"), marks = at("marks"), spots = new Float32Array(15);

    return {
        draw(image: Uint8Array, liquid: Uint8Array, look: HandLook, calm: boolean) {
            gl.viewport(0, 0, canvas.width, canvas.height);
            gl.activeTexture(gl.TEXTURE0);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, image);
            gl.activeTexture(gl.TEXTURE1);
            gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGBA, gl.UNSIGNED_BYTE, liquid);
            gl.uniform3f(hand, look.x, look.y, look.radius);
            gl.uniform1f(down, look.down ? 1 : 0);
            gl.uniform1f(shears, look.shears ? 1 : 0);
            gl.uniform1f(caught, look.caught);
            spots.fill(0);
            look.marks.forEach((m, k) => spots.set(m, k * 3));
            gl.uniform3fv(marks, spots);
            gl.uniform1f(shimmer, calm ? 0 : 1);
            gl.drawArrays(gl.TRIANGLES, 0, 3);
        },
        destroy() { gl.getExtension("WEBGL_lose_context")?.loseContext(); }
    };
}
