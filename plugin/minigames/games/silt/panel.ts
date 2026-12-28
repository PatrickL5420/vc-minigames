/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Silt's toolbar, and joining it to the world.

import { choice, el } from "../../shell/dom";
import type { Mounted } from "..";
import { createSilt, materials, type Stats, type Tool, worlds } from ".";

const ICONS = {
    hand: "M6.5 11V5.2a1.3 1.3 0 0 1 2.6 0V9m0-5a1.3 1.3 0 0 1 2.6 0v5m0-3.8a1.3 1.3 0 0 1 2.6 0V12c0 3.2-1.8 5-4.6 5-2.2 0-3.3-1-4.4-2.8L3.5 11a1.2 1.2 0 0 1 2-1.2L6.5 11",
    remove: "M4 6h12M8 6V4h4v2M5.500 6l.8 10h7.400l.8-10"
};
const SIZES = { small: 5, medium: 9, large: 15 };

export function mountSilt(stage: HTMLElement, toolbar: HTMLElement, header: HTMLElement, options: { calm: boolean; onStats?(s: Stats): void; onReady?(): void; seed?: number; world?: string; onPage?: boolean; }): Mounted & { silt: ReturnType<typeof createSilt>; } {
    // One choice covers everything: a material means pouring it.
    let using = "hand", size: keyof typeof SIZES = "medium";
    const silt = createSilt(stage, {
        ...options,
        onFail(why) { stage.replaceChildren(el("p", { className: "mgames-message" }, "Silt couldn't start here: it needs WebGL2, which this computer or its settings have turned off."), el("p", { className: "mgames-detail" }, why)); }
    });
    const apply = () => { const tool = using === "hand" || using === "remove"; silt.tool(tool ? using as Tool : "pour", tool ? null : using, SIZES[size]); };

    header.append(...Object.entries(worlds).map(([id, w]) => el("button", { type: "button", className: "mgames-button", title: `Start a new world: ${w.name}`, onclick: () => silt.newWorld(id) }, `New ${w.name.toLowerCase()}`)));
    toolbar.append(
        choice("Tool or material", [
            { value: "hand", text: "Hand", icon: ICONS.hand },
            { value: "remove", text: "Remove", icon: ICONS.remove },
            ...materials.filter(m => m.pour).map(m => ({ value: m.name, text: m.name, swatch: `rgb(${m.color})`, title: `Pour ${m.name.toLowerCase()}` }))
        ], using, v => { using = v; apply(); }),
        el("span", { className: "mgames-gap" }),
        choice("Size", [{ value: "small", text: "S", title: "Small" }, { value: "medium", text: "M", title: "Medium" }, { value: "large", text: "L", title: "Large" }], size, v => { size = v as keyof typeof SIZES; apply(); })
    );
    apply();
    return { run: silt.run, calm: silt.calm, silt, destroy() { silt.destroy(); toolbar.replaceChildren(); header.replaceChildren(); stage.replaceChildren(); } };
}
