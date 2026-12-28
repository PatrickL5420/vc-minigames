// The real world, thread and drawing with fixed seeds and scripted use, for timing.
import { createSilt } from "../plugin/minigames/games/silt";
const q = new URLSearchParams(location.search), stats: unknown[] = [];
const silt = createSilt(document.body, { seed: 5, world: q.get("world") ?? "valley", onPage: q.has("page"), onStats: s => stats.push(s), onReady: () => { (window as any).ready = true; }, onFail: w => { (window as any).failed = w; } });
silt.run(true);
Object.assign(window, { silt, stats });
