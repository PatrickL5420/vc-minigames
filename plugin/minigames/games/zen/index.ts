/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Zen: a small living world. This file is what the window around it uses.

import { createEngine } from "./engine";
import { core } from "./generated/core";
import { workerSource } from "./generated/worker";
import { byName } from "./materials";
import type { FromEngine, Stats, ToEngine, Tool } from "./protocol";
import { HEIGHT, WIDTH } from "./worlds";

export { groups, materials } from "./materials";
export type { Stats, Tool } from "./protocol";
export { HEIGHT, WIDTH, worlds } from "./worlds";

export interface ZenOptions {
    world?: string;
    seed?: number;
    /** Fewer decorative effects, for people who ask their system for less motion. */
    calm?: boolean;
    /** Called when it can't run at all. */
    onFail?(why: string): void;
    onReady?(): void;
    onStats?(s: Stats): void;
    /** The wheel was turned over the world: make the tool this many times bigger. */
    onResize?(times: number): void;
    /** Run on the page instead of a background thread. Only for testing. */
    onPage?: boolean;
}

export type Zen = ReturnType<typeof createZen>;

/** Puts a world into `host`. Nothing runs until run(true). */
export function createZen(host: HTMLElement, options: ZenOptions = {}) {
    const doc = host.ownerDocument, view = doc.defaultView!;
    let canvas: HTMLCanvasElement, send: (m: ToEngine, transfer?: Transferable[]) => void, end = () => { }, url = "";
    let running = false, weather = false, days = true, dead = false, down = false, carrying = false, wheel = 0, scale = 0, pixels = 1, exact = false;
    let tool: ToEngine & { type: "tool"; } = { type: "tool", tool: "hand", material: 0, size: 9, upright: false };

    // Shown while it loads, if that takes long enough to notice.
    const growing = doc.createElement("div");
    growing.className = "mgames-wait";
    growing.textContent = "Laying out a garden…";
    growing.setAttribute("role", "status");
    const wait = () => { growing.hidden = false; canvas.classList.add("mgames-growing"); };

    function hear(m: FromEngine) {
        if (dead) return;
        switch (m.type) {
            case "ready": growing.hidden = true; canvas.classList.remove("mgames-growing"); options.onReady?.(); break;
            case "failed": if (threaded) begin(false); else options.onFail?.(m.why); break;
            case "cursor": carrying = m.holding === 2; pointer(m.over, m.holding); break;
            case "stats": options.onStats?.(m.stats); break;
        }
    }

    const pointer = (over: number, holding: number) => { canvas.style.cursor = holding ? "grabbing" : over && tool.tool === "hand" ? "grab" : ["prune", "wire", "strip"].includes(tool.tool) ? "none" : "crosshair"; };

    let threaded = false;
    function begin(inThread: boolean) {
        end();
        canvas?.remove();
        canvas = doc.createElement("canvas");
        canvas.className = "mgames-zen-canvas";
        canvas.setAttribute("role", "img");
        canvas.setAttribute("aria-label", "Zen, a small garden of soil, water, stone and plants to tend using the mouse");
        host.append(canvas, growing);
        wait();
        listen(canvas);
        threaded = inThread;
        if (inThread) {
            const worker = new Worker(url = URL.createObjectURL(new Blob([workerSource], { type: "text/javascript" })));
            worker.onmessage = e => hear(e.data);
            worker.onerror = e => { e.preventDefault(); hear({ type: "failed", why: e.message }); };
            send = (m, t) => worker.postMessage(m, t ?? []);
            end = () => { worker.terminate(); URL.revokeObjectURL(url); };
        } else {
            const engine = createEngine(hear);
            send = m => void engine(m);
            end = () => void engine({ type: "stop" });
        }
        const surface = inThread ? canvas.transferControlToOffscreen() : canvas;
        fit(true);
        send({ type: "start", canvas: surface, core, scale, seed: options.seed ?? Math.floor(Math.random() * 2 ** 31), world: options.world ?? "valley", calm: !!options.calm }, inThread ? [surface as OffscreenCanvas] : undefined);
        send(tool);
        if (!days) send({ type: "days", on: false });
        if (weather) send({ type: "weather", on: true });
        if (options.onStats) send({ type: "stats", on: true });
        send({ type: "run", running });
    }

    /** Whole screen dots per pixel, so nothing is blurred whatever the display's scaling. */
    function fit(quiet = false) {
        const ratio = view.devicePixelRatio || 1, s = Math.max(1, Math.round(pixels * ratio));
        canvas.style.width = `${WIDTH * (exact ? pixels : s / ratio)}px`;
        canvas.style.height = `${HEIGHT * (exact ? pixels : s / ratio)}px`;
        if (s !== scale) { scale = s; if (!quiet) send({ type: "scale", scale }); }
    }

    function listen(c: HTMLCanvasElement) {
        const tell = (e: PointerEvent, inside: boolean) => {
            const r = c.getBoundingClientRect();
            send({ type: "pointer", x: (e.clientX - r.left) / r.width * WIDTH, y: (e.clientY - r.top) / r.height * HEIGHT, down, inside });
        };
        c.onpointerdown = e => {
            if (e.button || !running) return;
            down = true;
            c.setPointerCapture(e.pointerId);
            tell(e, true);
        };
        c.onpointermove = e => { if (running) tell(e, true); };
        c.onpointerup = c.onpointercancel = e => { if (e.button <= 0 && down) { down = false; tell(e, true); } };
        c.addEventListener("wheel", e => {
            e.preventDefault(); // nothing behind the window scrolls
            if (!running) return;
            // While you carry something solid, the wheel turns it: 15 degrees a notch, so it can come out level.
            if (carrying && down) {
                wheel += e.deltaY * (e.deltaMode ? 33 : 1);
                const notches = Math.trunc(wheel / 100); wheel -= notches * 100;
                if (notches) send({ type: "turn", angle: notches * Math.PI / 12 });
                return;
            }
            options.onResize?.(Math.exp(-Math.max(-150, Math.min(150, e.deltaY * (e.deltaMode ? 33 : 1))) * .0015));
        }, { passive: false });
        c.onpointerleave = e => { if (!down) tell(e, false); };
    }

    try { begin(!options.onPage && typeof OffscreenCanvas !== "undefined"); } catch { begin(false); }
    const resized = () => fit();
    view.addEventListener("resize", resized);

    return {
        run(on: boolean) {
            if (running === on || dead) return;
            running = on;
            if (!on && down) { down = false; send({ type: "pointer", x: 0, y: 0, down: false, inside: false }); }
            send({ type: "run", running });
        },
        tool(kind: Tool, material: string | null, size: number, upright = false) { send(tool = { type: "tool", tool: kind, material: material ? byName(material).id : 0, size, upright }); pointer(0, 0); },
        /** Screen pixels per world pixel. `fill` keeps to it exactly, even if that means a softer picture: for small screens. */
        size(n: number, fill = false) { pixels = n; exact = fill; fit(); },
        newWorld(world: string, seed = Math.floor(Math.random() * 2 ** 31)) {
            wait();
            // On the page itself, the notice has to be drawn before the work starts.
            if (threaded) send({ type: "world", world, seed }); else setTimeout(() => { if (!dead) send({ type: "world", world, seed }); }, 50);
        },
        calm(on: boolean) { send({ type: "calm", calm: on }); },
        /** Whether day turns to night. If not, the sun stays where it is in the middle of the morning. */
        days(on: boolean) { send({ type: "days", on: days = on }); },
        /** Clouds, humidity and rain. Off to start with: it takes a good part of the work. */
        weather(on: boolean) { send({ type: "weather", on: weather = on }); },
        get threaded() { return threaded; },
        destroy() {
            if (dead) return;
            dead = true;
            view.removeEventListener("resize", resized);
            end();
            canvas.remove();
            growing.remove();
        }
    };
}
