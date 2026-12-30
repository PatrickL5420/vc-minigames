// The plugin's own window on a page of its own, as large as fits.
import type { Stats } from "../plugin/minigames/games/zen";
import { HEIGHT, WIDTH } from "../plugin/minigames/games/zen/worlds";
import { isOpen, openWindow } from "../plugin/minigames/shell/window";

const q = new URLSearchParams(location.search);
const HEADER_AND_TOOLBAR = 100, line = document.getElementById("stats")!;
type Sized = { zen: { size(n: number, fill?: boolean): void; }; };
let game: Sized | undefined;

const onStats = (stats: object) => {
    const s = stats as Stats;
    line.textContent = `${s.fps} fps · step ${s.step.toFixed(1)} ms (slowest 5%: ${s.step95.toFixed(1)}) · draw ${s.draw.toFixed(1)} ms · ${s.grains} grains, ${s.awake} moving · ${s.drops} water · ${s.solids} solids`;
};

function fit() {
    if (!game || !isOpen()) return;
    // Whole screen dots per world pixel, rounded down so that it always fits.
    const dots = devicePixelRatio || 1, narrow = innerWidth < 700 ? 60 : 0;
    const most = Math.min((innerWidth - 4) / WIDTH, (innerHeight - HEADER_AND_TOOLBAR - narrow - 30) / HEIGHT);
    const whole = Math.floor(most * dots);
    if (whole > 1 || most >= 1) game.zen.size(Math.max(1, whole) / dots); else game.zen.size(most, true);
}

function open() {
    game = openWindow(document.body, { ...(q.has("stats") ? { onStats } : {}), ...(q.has("world") ? { world: q.get("world")!, seed: +(q.get("seed") ?? 1) } : {}) })?.game as Sized | undefined;
    fit();
    // The window centres itself for its first size; put it in the middle of this one.
    const w = document.querySelector<HTMLElement>(".mgames-window")!, r = w.getBoundingClientRect();
    w.style.translate = `${Math.max(0, Math.round((innerWidth - r.width) / 2))}px ${Math.max(0, Math.round((innerHeight - r.height) / 2))}px`;
}

document.getElementById("open")!.onclick = open;
// Before the window's own listener, which then keeps it on the screen.
addEventListener("resize", fit, { capture: true });
open();
