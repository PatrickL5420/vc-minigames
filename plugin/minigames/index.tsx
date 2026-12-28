/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

import { addServerListElement, removeServerListElement, ServerListRenderPosition } from "@api/ServerList";
import definePlugin from "@utils/types";

import { closeWindow, toggleWindow } from "./shell/window";
import managedStyle from "./styles.css?managed";

/** The button above the server list. */
const Launch = () => (
    <button type="button" className="mgames-launch" aria-label="Minigames" title="Minigames" onMouseDown={e => e.preventDefault()} onClick={() => toggleWindow()}>
        <svg viewBox="0 0 20 20" width="22" height="22" fill="none" stroke="currentColor" strokeWidth="1.700" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
            <path d="M2.500 14.500c2.200-4 3.800-6 5.300-6s2.500 2 4 2 2.700-2.500 5.700-2.500M2.500 17h15M12 3.200l1.300 2a1.600 1.600 0 1 1-2.600 0Z" />
        </svg>
    </button>
);

export default definePlugin({
    name: "Minigames",
    description: "Little physics toys to play with while you're in voice. Open them from the button above your servers.",
    authors: [{ name: "PatrickL5420", id: 0n }],
    dependencies: ["ServerListAPI"],
    managedStyle,
    toolboxActions: { "Open or Close Minigames": () => toggleWindow() },

    start() { addServerListElement(ServerListRenderPosition.Above, Launch); },
    stop() {
        removeServerListElement(ServerListRenderPosition.Above, Launch);
        closeWindow();
    },
});
