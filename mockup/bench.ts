// The real world, thread and drawing with fixed seeds and scripted use, for timing.
import { createZen } from "../plugin/minigames/games/zen";
const q = new URLSearchParams(location.search), stats: unknown[] = [];
const zen = createZen(document.body, { seed: 5, world: q.get("world") ?? "meadow", onPage: q.has("page"), onStats: s => stats.push(s), onReady: () => { (window as any).ready = true; }, onFail: w => { (window as any).failed = w; } });
zen.run(true);
Object.assign(window, { zen, stats });
