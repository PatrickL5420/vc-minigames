/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// The floating window. It decides when the game may run: only while it can be seen and
// Discord is the window in use. Everything it adds to the page is undone by close().

import { games, type Mounted, type MountOptions } from "../games";
import { el, icon } from "./dom";

let current: { close(): void; } | undefined;
let place: { x: number; y: number; } | undefined;

export const isOpen = () => !!current;
export const closeWindow = () => current?.close();
export const toggleWindow = () => current ? current.close() : void openWindow();

export function openWindow(host: HTMLElement = document.body, options: Omit<MountOptions, "calm"> = {}) {
    if (current) return;
    const gone = new AbortController(), { signal } = gone, game = games[0];
    const toolbar = el("div", { className: "mgames-toolbar" }), stage = el("div", { className: "mgames-stage" }), extra = el("div", { className: "mgames-choice" }), note = el("div", { className: "mgames-paused", hidden: true }, "Paused. Click to carry on.");
    const bar = el("header", { className: "mgames-header" }, el("span", { className: "mgames-title" }, game.name), extra,
        el("button", { type: "button", className: "mgames-button mgames-close", title: "Close", attrs: { "aria-label": "Close" }, onclick: () => close() }, icon("M5 5l10 10M15 5L5 15")));
    const root = el("section", { className: "mgames-window", attrs: { "aria-label": `Minigames: ${game.name}` } }, bar, el("div", { className: "mgames-frame" }, stage, note), toolbar);
    // Clicking in here must not take the keyboard away from the message box.
    root.addEventListener("mousedown", e => e.preventDefault(), { signal });
    host.append(root);

    const less = matchMedia("(prefers-reduced-motion: reduce)");
    let mounted: Mounted | undefined = game.mount(stage, toolbar, extra, { ...options, calm: less.matches });
    less.addEventListener("change", () => mounted?.calm(less.matches), { signal });

    // Running or not.
    let seen = true, timer: ReturnType<typeof setTimeout> | undefined;
    const update = () => {
        clearTimeout(timer);
        const on = seen && !document.hidden && document.hasFocus();
        note.hidden = on;
        // A moment's delay on the way back, so the click that brings Discord to the front only
        // wakes the world and doesn't also touch it.
        if (on) timer = setTimeout(() => mounted?.run(true), 120);
        else mounted?.run(false);
    };
    window.addEventListener("focus", update, { signal });
    window.addEventListener("blur", update, { signal });
    document.addEventListener("visibilitychange", update, { signal });
    const watch = new IntersectionObserver(([e]) => { seen = e.isIntersecting; update(); });
    watch.observe(stage);

    // Where it is, and dragging it by its header.
    const put = (x: number, y: number) => {
        const { width, height } = root.getBoundingClientRect();
        place = { x: Math.max(0, Math.min(x, innerWidth - width)), y: Math.max(0, Math.min(y, innerHeight - height)) };
        root.style.translate = `${Math.round(place.x)}px ${Math.round(place.y)}px`;
    };
    const { width, height } = root.getBoundingClientRect();
    put(place?.x ?? (innerWidth - width) / 2, place?.y ?? (innerHeight - height) / 2);
    window.addEventListener("resize", () => put(place!.x, place!.y), { signal });
    bar.onpointerdown = e => {
        if (e.button || (e.target as Element).closest("button")) return;
        const dx = e.clientX - place!.x, dy = e.clientY - place!.y;
        bar.setPointerCapture(e.pointerId);
        bar.onpointermove = m => put(m.clientX - dx, m.clientY - dy);
        bar.onpointerup = bar.onpointercancel = () => { bar.onpointermove = null; };
    };

    function close() {
        clearTimeout(timer);
        gone.abort();
        watch.disconnect();
        mounted?.destroy();
        mounted = undefined;
        root.remove();
        current = undefined;
    }
    current = { close };
    return { root, game: mounted };
}
