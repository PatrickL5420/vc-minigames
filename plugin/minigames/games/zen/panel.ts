/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Zen's toolbar, and joining it to the world.

import { choice, el, picker, toggle } from "../../shell/dom";
import type { Mounted } from "..";
import { createZen, groups, materials, type Stats, type Tool, worlds } from ".";

const ICONS = {
    hand: "M6.5 11V5.2a1.3 1.3 0 0 1 2.6 0V9m0-5a1.3 1.3 0 0 1 2.6 0v5m0-3.8a1.3 1.3 0 0 1 2.6 0V12c0 3.2-1.8 5-4.6 5-2.2 0-3.3-1-4.4-2.8L3.5 11a1.2 1.2 0 0 1 2-1.2L6.5 11",
    prune: "M5 3l7.500 10.500M15 3L7.500 13.500M7.700 15.200a2 2 0 1 1-4 0a2 2 0 1 1 4 0M16.300 15.200a2 2 0 1 1-4 0a2 2 0 1 1 4 0",
    wire: "M3 16C6 16 6 5 10 5s4 7 7 7M5.500 12.500l3 1.500M6.500 8.500l3 1.500M9 4l1.500 3M13 6l-1 3",
    strip: "M10 17V8M10 11L6 7M10 9l4-4M6 7V4M6 7H3.500M14 5V2.500M14 5h2.500",
    days: "M10 6.500a3.500 3.500 0 1 0 0 7a3.500 3.500 0 0 0 0-7M10 2v1.500M10 16.500V18M2 10h1.500M16.500 10H18M4.300 4.300l1.100 1.100M14.600 14.600l1.100 1.100M4.300 15.700l1.100-1.100M14.600 5.400l1.100-1.100",
    weather: "M6 15.500a3.500 3.500 0 0 1-.3-7A4.500 4.500 0 0 1 14.300 8a3.800 3.800 0 0 1-.3 7.500H6",
    fresh: "M10 17V9M10 11C10 8 7.500 6 4 6c0 3.500 2.500 5 6 5M10 9c0-3 2-5 6-5c0 3.500-2.500 5-6 5",
    remove: "M4 6h12M8 6V4h4v2M5.500 6l.8 10h7.400l.8-10"
};
const SIZES = { small: 7, medium: 13, large: 22 }, SMALLEST = 2, LARGEST = 60;

export function mountZen(stage: HTMLElement, toolbar: HTMLElement, header: HTMLElement, options: { calm: boolean; onStats?(s: Stats): void; onReady?(): void; seed?: number; world?: string; onPage?: boolean; }): Mounted & { zen: ReturnType<typeof createZen>; } {
    // One choice covers everything: a material means pouring it.
    let using = "hand", size = SIZES.medium;
    const zen = createZen(stage, {
        ...options,
        onResize(times) {
            size = Math.max(SMALLEST, Math.min(LARGEST, size * times));
            sizes.set(""); // none of the three
            apply();
        },
        onFail(why) { stage.replaceChildren(el("p", { className: "mgames-message" }, "Zen couldn't start here: it needs WebGL2, which this computer or its settings have turned off."), el("p", { className: "mgames-detail" }, why)); }
    });
    const pours = materials.flatMap(m => (m.pour ?? []).map(p => ({ ...p, material: m })));
    const apply = () => { const p = pours.find(p => p.name === using); zen.tool(p ? "pour" : using as Tool, p?.material.name ?? null, size, p?.upright); };

    const sizes = choice<string>("Size", [{ value: "small", text: "S", title: "Small. Scroll over the world for any size" }, { value: "medium", text: "M", title: "Medium. Scroll over the world for any size" }, { value: "large", text: "L", title: "Large. Scroll over the world for any size" }], "medium", v => { size = SIZES[v as keyof typeof SIZES]; apply(); });
    const gardens = picker("New garden", [{ name: "New garden", options: Object.entries(worlds).map(([value, w]) => ({ value, text: w.name, icon: ICONS.fresh, title: `Start a new garden: ${w.name.toLowerCase()}` })) }], options.world ?? "meadow", id => zen.newWorld(id));
    gardens.classList.add("mgames-down");
    header.append(sizes, el("span", { className: "mgames-divider" }), gardens);
    const tools = picker("Tool or material", [
        { name: "Hand", options: [{ value: "hand", text: "Hand", icon: ICONS.hand }] },
        { name: "Tree tools", options: [
            { value: "prune", text: "Prune", icon: ICONS.prune, title: "Click a branch to cut it; what will go lights up. Drag to trim twigs. New shoots grow from below each cut" },
            { value: "wire", text: "Wire", icon: ICONS.wire, title: "Drag a branch to bend it. The wire holds it until it has set in its new shape" },
            { value: "strip", text: "Strip", icon: ICONS.strip, title: "Click a branch to strip it bare: it stays as bleached deadwood. White circles mark good ones" }
        ] },
        ...groups.map(name => ({ name, options: pours.filter(p => p.group === name).map(p => ({ value: p.name, text: p.name, swatch: `rgb(${p.material.color})`, title: p.hint })) })),
        { name: "Remove", options: [{ value: "remove", text: "Remove", icon: ICONS.remove, title: "Remove", brief: true }] }
    ], using, v => { using = v; apply(); });
    const weather = toggle({ text: "Weather", icon: ICONS.weather, brief: true, title: "Weather: clouds, humidity and rain. Off to start with, as it takes more of your computer" }, false, on => zen.weather(on));
    const days = toggle({ text: "Day and night", icon: ICONS.days, brief: true, title: "Day and night. Switched off, the sun stays in the middle of the morning" }, true, on => zen.days(on));
    days.classList.add("mgames-end");
    toolbar.append(tools, days, weather);
    apply();
    return { run: zen.run, calm: zen.calm, zen, destroy() { tools.close(); gardens.close(); zen.destroy(); toolbar.replaceChildren(); header.replaceChildren(); stage.replaceChildren(); } };
}
