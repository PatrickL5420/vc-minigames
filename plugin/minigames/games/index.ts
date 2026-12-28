/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Every game the window can show. A game is a module of its own that mounts into an element;
// the window knows nothing else about it.

import { mountSilt } from "./silt/panel";

export interface Mounted {
    /** Runs or freezes it. While frozen it must do no work at all. */
    run(on: boolean): void;
    calm(on: boolean): void;
    /** Removes everything it made: elements, listeners, loops and threads. */
    destroy(): void;
}

export interface MountOptions {
    calm: boolean;
    /** Asks the game to report how it's running, once a second. */
    onStats?(stats: object): void;
}

export interface Game {
    id: string;
    name: string;
    mount(stage: HTMLElement, toolbar: HTMLElement, header: HTMLElement, options: MountOptions): Mounted;
}

export const games: Game[] = [
    { id: "silt", name: "Silt", mount: mountSilt },
];
