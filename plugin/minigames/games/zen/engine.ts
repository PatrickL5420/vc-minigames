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
    let tool: { tool: Tool; material: number; size: number; } = { tool: "hand", material: 0, size: 9 };
    const hand = { x: WIDTH / 2, y: HEIGHT / 2, down: false, inside: false }, seen = { x: hand.x, y: hand.y };
    let cursor = "";
    // Presses and releases that come within one step must both be seen.
    const presses: boolean[] = [];

    let statsOn = false, statsAt = 0;
    // How the screen refreshes, and what a step and a picture cost, both in ms.
    const gaps: number[] = []; let beat = 0, waited = 0, stepCost = 0, drawCost = 0;
    /** How many refreshes each step lasts, or 0 if no whole number comes close to 60 steps a second. */
    const every = () => { const n = Math.max(1, Math.round(STEP / (beat || 1))); return beat && Math.abs(n * beat / STEP - 1) < .26 ? n : 0; };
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
        renderer?.tint(...made.tint); renderer?.distance(made.distance);
        made.tool(tool.tool, tool.material, tool.size);
        core = made; quiet = last = owed = 0; redraw = true;
    }

    function tick(now: number) {
        frame = 0;
        if (!running || stopped || !core || !renderer) return;
        frame = requestAnimationFrame(tick);
        let passed = last ? now - last : STEP;
        last = now;
        gaps.push(passed);
        if (gaps.length >= 30) { beat = gaps.sort((a, b) => a - b)[15]; gaps.length = 0; }
        const n = every();
        // Every step lasts the same number of refreshes, so movement is even. The world may run up to a quarter faster or slower for it.
        // A late picture is followed by one step and not two: catching up would make the next one late as well.
        if (n) { if (++waited >= n || passed > beat * 1.5) { waited = 0; owed = STEP; } else owed = 0; }
        // Other screens get as many steps as time has passed for, while there's time to work them out. If not, the world slows down.
        else owed = Math.min(owed + passed, STEP * (stepCost * 2 + drawCost < Math.max(beat, STEP) * .8 ? 2 : 1));

        // Two steps in one frame share the pointer's way between them.
        let stepped = false;
        const from_ = { ...seen }, all = Math.floor((owed + .01) / STEP);
        let nth = 0;
        while (owed >= STEP - .01) {
            owed -= STEP;
            const pressed = presses[0] === true, down = presses.length ? presses.shift()! : hand.down;
            if (pressed) { from_.x = hand.x; from_.y = hand.y; } // a press lands where you click, not on the way there
            // A world where nothing moves and nobody is touching it costs nothing.
            quiet = core.busy || down || hand.inside ? 0 : quiet + 1;
            if (quiet > 30) { core.x.sky_step(); redraw ||= quiet % 2 === 0; continue; } // only the sky moves
            const from = performance.now();
            const part = down && all > 1 ? Math.min(1, ++nth / all) : 1;
            seen.x = from_.x + (hand.x - from_.x) * part; seen.y = from_.y + (hand.y - from_.y) * part;
            core.x.hand_set(seen.x, seen.y, down ? 1 : 0, hand.inside ? 1 : 0);
            core.x.world_step();
            const took = performance.now() - from; stepCost += (took - stepCost) * .1;
            if (statsOn) steps.push(took);
            stepped = true;
        }
        if (stepped || redraw) {
            const from = performance.now(), { image, liquid, path, tone, sun } = core.draw();
            renderer.draw(image, liquid, path, tone, core.froth(), core.waves(), core.far(), sun, () => core!.sky(), core.ice(), core.rain(), core.sun, handLook(core), calm);
            const took = performance.now() - from; drawCost += (took - drawCost) * .1;
            if (statsOn) draws.push(took);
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

    const wake = () => { if (running && !stopped && !frame && core) { last = owed = gaps.length = 0; frame = requestAnimationFrame(tick); } };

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
                core?.tool(m.tool, m.material, m.size);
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
