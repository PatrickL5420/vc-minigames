/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// The background thread. scripts/pack.mjs bundles this into generated/worker.ts, because a
// Vencord plugin is a single file and has nowhere to load a second one from.

import { createEngine } from "./engine";
import type { ToEngine } from "./protocol";

const thread = globalThis as unknown as { onmessage: (e: MessageEvent<ToEngine>) => void; postMessage(m: unknown): void; };
const receive = createEngine(m => thread.postMessage(m));
thread.onmessage = e => void receive(e.data);
