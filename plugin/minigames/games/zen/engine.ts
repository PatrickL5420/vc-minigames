/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Runs the world: steps the core 60 times a second and draws it. The same code runs in a
// background thread, or on the page if a thread can't be started.

import { Core, unpack } from "./core";
import type { FromEngine, Stats, ToEngine, Tool } from "./protocol";
import { createRenderer, type HandLook } from "./render/gl";
import { HEIGHT, WIDTH } from "./worlds";

const STEP = 1000 / 60;

export function createEngine(send: (m: FromEngine) => void) {
    let module: WebAssembly.Module | undefined, core: Core | undefined, renderer: ReturnType<typeof createRenderer> | undefined, canvas: OffscreenCanvas | HTMLCanvasElement | undefined;
    let running = false, stopped = false, calm = false, frame = 0, last = 0, owed = 0, quiet = 0, redraw = true, weather = false, days = true;
    let tool: { tool: Tool; material: number; size: number; upright: boolean; } = { tool: "hand", material: 0, size: 9, upright: false };
    const hand = { x: WIDTH / 2, y: HEIGHT / 2, down: false, inside: false }, seen = { x: hand.x, y: hand.y };
    let cursor = "";
    // Presses and releases that come within one step must both be seen.
    const presses: boolean[] = [];

    let statsOn = false, statsAt = 0;
    const steps: number[] = [], draws: number[] = [];
    const at = (list: number[], q: number) => list.length ? [...list].sort((a, b) => a - b)[Math.floor(list.length * q)] : 0;

    const TIPS = 5;
    function handLook(core: Core): HandLook {
        const shown = hand.inside || hand.down, look: HandLook = { x: hand.x, y: hand.y, radius: shown ? tool.size * (tool.tool === "pour" ? .55 : 1) : 0, down: hand.down, marks: [], caught: 0, shears: ["prune", "wire", "strip"].includes(tool.tool) };
        if (look.shears && shown) look.radius = 2.5 + tool.size * .1;
        if ((tool.tool !== "prune" && tool.tool !== "strip") || !shown) return look;
        // These are where the world says: it draws them on to a suggested branch and holds them there.
        const { shears_at, tip_at } = core.x, caught = shears_at(2);
        Object.assign(look, { x: shears_at(0), y: shears_at(1), caught, radius: 1.5 + tool.size * .12 });
        for (let q = 0; q < TIPS; q++) if (tip_at(q, 2) > 0) look.marks.push([tip_at(q, 0), tip_at(q, 1), tip_at(q, 2)]);
        return look;
    }

    function setScale(scale: number) {
        if (!canvas) return;
        canvas.width = WIDTH * scale;
        canvas.height = HEIGHT * scale;
        redraw = true;
    }

    /** Every garden starts with a core of its own, so nothing of the last one can change it. */
    function begin(world: string, seed: number) {
        const made = new Core(module!);
        made.x.air_weather(weather ? 1 : 0);
        made.x.air_breeze(calm ? 0 : 1);
        made.x.sun_hold(days ? 0 : 1);
        made.newWorld(world, seed);
        made.tool(tool.tool, tool.material, tool.size, tool.upright);
        core = made; quiet = last = owed = 0; redraw = true;
    }

    function tick(now: number) {
        frame = 0;
        if (!running || stopped || !core || !renderer) return;
        frame = requestAnimationFrame(tick);
        let passed = last ? now - last : STEP;
        last = now;
        // Screens that refresh "about" 60 times a second get exactly one step per frame.
        if (Math.abs(passed - STEP) < 2.5) passed = STEP;
        // If the computer can't keep up, the world slows down instead of skipping.
        owed = Math.min(owed + passed, STEP * 2);

        // Two steps in one frame share the pointer's way between them.
        let stepped = false;
        const from_ = { ...seen }, all = Math.floor((owed + .01) / STEP);
        let nth = 0;
        while (owed >= STEP - .01) {
            owed -= STEP;
            const down = presses.length ? presses.shift()! : hand.down;
            // A world where nothing moves and nobody is touching it costs nothing.
            quiet = core.busy || down || hand.inside ? 0 : quiet + 1;
            if (quiet > 30) { core.x.sky_step(); redraw ||= quiet % 2 === 0; continue; } // only the sky moves
            const from = performance.now();
            const part = down && all > 1 ? Math.min(1, ++nth / all) : 1;
            seen.x = from_.x + (hand.x - from_.x) * part; seen.y = from_.y + (hand.y - from_.y) * part;
            core.x.hand_set(seen.x, seen.y, down ? 1 : 0, hand.inside ? 1 : 0);
            core.x.world_step();
            if (statsOn) steps.push(performance.now() - from);
            stepped = true;
        }
        if (stepped || redraw) {
            const from = performance.now(), { image, liquid, path, tone, sun } = core.draw();
            renderer.draw(image, liquid, path, tone, core.froth(), core.waves(), sun, () => core!.sky(), core.ice(), core.rain(), core.sun, handLook(core), calm);
            if (statsOn) draws.push(performance.now() - from);
            redraw = false;
        }
        const over = hand.inside ? core.x.hand_over() : 0, holding = core.x.hand_holding();
        if (cursor !== (cursor = `${over}${holding}`)) send({ type: "cursor", over, holding });
        if (statsOn && now - statsAt > 1000) {
            const s = (k: number) => core!.x.world_stat(k);
            const stats: Stats = { step: at(steps, .5), step95: at(steps, .95), draw: at(draws, .5), fps: Math.round(draws.length * 1000 / (now - statsAt)), grains: s(0), awake: s(1), drops: s(2), solids: s(3), lost: core.lost() };
            if (statsAt) send({ type: "stats", stats });
            statsAt = now; steps.length = draws.length = 0;
        }
    }

    const wake = () => { if (running && !stopped && !frame && core) { last = 0; owed = 0; frame = requestAnimationFrame(tick); } };

    return async function receive(m: ToEngine) {
        switch (m.type) {
            case "start":
                try {
                    canvas = m.canvas;
                    calm = m.calm;
                    setScale(m.scale);
                    renderer = createRenderer(canvas);
                    module = await unpack(m.core);
                    if (stopped) return;
                    begin(m.world, m.seed);
                    send({ type: "ready" });
                    wake();
                } catch (e) {
                    send({ type: "failed", why: String(e) });
                }
                break;
            case "pointer":
                hand.x = m.x; hand.y = m.y; hand.inside = m.inside;
                if (m.down !== hand.down) { hand.down = m.down; presses.push(m.down); }
                break;
            case "tool":
                tool = m;
                core?.tool(m.tool, m.material, m.size, m.upright);
                break;
            case "turn": core?.x.hand_turn(m.angle); break;
            case "scale": setScale(m.scale); break;
            case "calm": calm = m.calm; core?.x.air_breeze(calm ? 0 : 1); redraw = true; break;
            case "days": days = m.on; core?.x.sun_hold(days ? 0 : 1); break;
            case "weather": weather = m.on; core?.x.air_weather(weather ? 1 : 0); break;
            case "run":
                running = m.running;
                if (running) wake();
                else { cancelAnimationFrame(frame); frame = 0; }
                break;
            case "world": if (module) { begin(m.world, m.seed); send({ type: "ready" }); } break;
            case "stats": statsOn = m.on; statsAt = 0; break;
            case "stop":
                stopped = true;
                cancelAnimationFrame(frame);
                renderer?.destroy();
                core = module = renderer = canvas = undefined;
                break;
        }
    };
}
