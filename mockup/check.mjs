// Uses the mock-up like a person would, in a real browser, and checks that it behaves:
// it pauses, cleans up after itself, leaves the keyboard alone, and keeps up.
// Usage: node mockup/check.mjs [behaviour|web|speed|fallback]   (all of them without a name)
import assert from "node:assert/strict";
import { mkdirSync } from "node:fs";
import { createRequire } from "node:module";
import { serve } from "./serve.mjs";

const { chromium } = createRequire(import.meta.url)("playwright");
const shots = new URL("./shots/", import.meta.url).pathname;
mkdirSync(shots, { recursive: true });
const wait = ms => new Promise(r => setTimeout(r, ms));

const parts = {
    async behaviour(open) {
        const p = await open("/", { width: 1000, height: 600 }, () => {
            // Counts listeners on the page itself, of the kinds the plugin uses (the browser driver
            // adds others), and lets the check decide who has focus.
            const w = window; w.live = 0; w.focused = true; const mine = ['focus', 'blur', 'resize', 'visibilitychange'];
            for (const t of [window, document]) {
                const add = t.addEventListener.bind(t);
                t.addEventListener = (type, f, o) => { if (mine.includes(type)) { w.live++; w.added = (w.added ?? 0) + 1; o?.signal?.addEventListener("abort", () => w.live--); } add(type, f, o); };
                const remove = t.removeEventListener.bind(t);
                t.removeEventListener = (type, f, o) => { if (mine.includes(type)) w.live--; remove(type, f, o); };
            }
            document.hasFocus = () => w.focused;
        });
        await wait(1500);
        assert.equal(p.workers().length, 1, "it should run in a background thread");
        await p.evaluate(() => { const i = document.body.appendChild(document.createElement("input")); i.id = "chat"; i.focus(); });
        const c = await p.locator("canvas").boundingBox(), at = (x, y) => [c.x + x * 2, c.y + y * 2];
        const pick = async (name, list) => { if (list) await p.getByRole("button", { name: `More: ${list}` }).click(); await (list ? p.locator(".mgames-list:not([hidden])") : p).getByRole("button", { name, exact: true }).click(); };
        // A list closes when something in it is chosen, or by a click anywhere else.
        const lists = () => p.locator(".mgames-list:not([hidden])").count();
        await pick("Wire", "tree tools"); assert.equal(await lists(), 0); assert.equal(await p.getByRole("button", { name: "Wire", exact: true }).getAttribute("aria-pressed"), "true");
        await p.getByRole("button", { name: "More: plants" }).click(); assert.equal(await lists(), 1); await p.screenshot({ path: shots + "list.png" }); await pick("Weather"); assert.equal(await lists(), 0);
        await pick("Water"); await p.mouse.move(...at(150, 40)); await p.mouse.down(); await wait(900); await p.mouse.up();
        await pick("Hand"); await p.mouse.move(...at(40, 190)); await p.mouse.down(); await p.waitForFunction(() => document.querySelector("canvas").style.cursor === "grabbing", null, { timeout: 10000 }); await p.mouse.move(...at(44, 186), { steps: 10 });
        await p.screenshot({ path: shots + "play.png" });
        // While you carry something solid, the wheel turns it and leaves the size alone.
        await p.mouse.wheel(0, 100); await wait(150); assert.equal(await p.locator(".mgames-choice[aria-label=Size] [aria-pressed=true]").count(), 1, "turning a rock changed the size"); await p.mouse.up(); await wait(100);
        // The wheel changes the size, away from the three buttons' sizes.
        const chosen = () => p.locator(".mgames-choice[aria-label=Size] [aria-pressed=true]").count();
        assert.equal(await chosen(), 1); await p.mouse.wheel(0, -300); await wait(100); assert.equal(await chosen(), 0, "scrolling didn't change the size");
        assert.equal(await p.evaluate(() => document.activeElement.id), "chat", "clicking took the keyboard away from the message box");

        // Out of focus: the picture must stop changing, and the click that brings it back only wakes it.
        const picture = () => p.locator("canvas").screenshot().then(b => b.toString("base64"));
        await p.evaluate(() => { focused = false; window.dispatchEvent(new Event("blur")); });
        await wait(300);
        const a = await picture(); await wait(600);
        assert.equal(await picture(), a, "it kept running without focus");
        assert.ok(await p.locator(".mgames-paused").isVisible());
        await p.evaluate(() => { focused = true; window.dispatchEvent(new Event("focus")); });
        await wait(700);
        assert.notEqual(await picture(), a, "it didn't wake up again");

        // Closing removes everything, however often it's opened.
        for (let i = 0; i < 5; i++) { await p.locator(".mgames-close").click(); await wait(80); if (i < 4) { await p.locator("#launch").click(); await wait(250); } }
        await wait(200);
        assert.equal(await p.locator("[class^=mgames-]:not(#launch)").count(), 0, "elements left behind");
        // A busy computer takes a moment to end a thread that was only just starting.
        const from = Date.now(); while (p.workers().length && Date.now() - from < 5000) await wait(50);
        assert.equal(p.workers().length, 0, "threads left behind");
        assert.ok(await p.evaluate(() => added >= 20), "the listener count isn't counting");
        assert.equal(await p.evaluate(() => live), 0, "listeners left behind");
        await p.locator("#launch").click(); await wait(600);
        await p.evaluate(() => document.documentElement.classList.add("light"));
        await p.screenshot({ path: shots + "light.png" });
        console.log("behaviour: thread, pausing, keyboard and clean-up are right");
    },

    async speed(open) {
        const p = await open("/bench", { width: 700, height: 420 });
        await p.waitForFunction(() => window.ready || window.failed);
        const read = async label => { await p.evaluate(() => { stats.length = 0; }); await p.waitForFunction(() => stats.length >= 4, null, { timeout: 20000 }); const s = await p.evaluate(() => stats); const m = k => [...s].map(x => x[k]).sort((a, b) => a - b)[Math.floor(s.length / 2)]; console.log(`speed, ${label}: step ${m("step").toFixed(1)} ms (slowest 5%: ${m("step95").toFixed(1)}), draw ${m("draw").toFixed(1)} ms, ${m("fps")} fps; ${m("grains")} grains (${m("awake")} moving), ${m("drops")} water, ${m("solids")} solids, lost ${m("lost")}`); return { step: m("step"), lost: m("lost") }; };
        const calm = await read("untouched world");
        for (const [m, x] of [["Sand", 60], ["Water", 170], ["Dirt", 250], ["Stone", 200]]) { await p.evaluate(m => zen.tool("pour", m, 24), m); await p.mouse.move(x * 2, 60); await p.mouse.down(); for (let i = 0; i < 12; i++) { await p.mouse.move(x * 2 + (i % 2 ? 40 : -40), 60); await wait(120); } await p.mouse.up(); }
        await p.evaluate(() => zen.tool("pour", "Sand", 24)); await p.mouse.move(320, 40); await p.mouse.down();
        const busy = await read("pouring into a full world"); await p.mouse.up();
        await p.screenshot({ path: shots + "busy.png" });
        assert.ok(Math.abs(busy.lost) + Math.abs(calm.lost) < .5, "matter was made or lost");
        assert.ok(busy.step < 16, "a step takes longer than a frame");
    },

    async web(open) {
        // What Vercel publishes, on a desktop and a phone.
        for (const [name, viewport] of [["desktop", { width: 1440, height: 900 }], ["phone", { width: 390, height: 780 }]]) {
            const p = await open("/web/?stats", viewport);
            await p.waitForFunction(() => /fps/.test(document.getElementById("stats").textContent), null, { timeout: 20000 });
            const r = await p.locator(".mgames-window").boundingBox();
            assert.ok(r.x >= 0 && r.y >= 0 && r.x + r.width <= viewport.width && r.y + r.height <= viewport.height, `it doesn't fit on a ${name}: ${JSON.stringify(r)}`);
            const cut = await p.locator(".mgames-window button").evaluateAll((all, right) => all.filter(b => b.getBoundingClientRect().right > right).map(b => b.textContent), r.x + r.width);
            assert.deepEqual(cut, [], `buttons cut off on a ${name}`);
            await p.screenshot({ path: shots + `web-${name}.png` });
            await p.locator(".mgames-close").click();
            await p.locator("#open").click();
            assert.equal(await p.locator("canvas").count(), 1);
        }
        console.log("web: it fits, runs and opens again");
    },

    async fallback(open) {
        const p = await open("/bench?page", { width: 700, height: 420 });
        await p.waitForFunction(() => window.ready || window.failed);
        await p.waitForFunction(() => stats.length >= 2, null, { timeout: 20000 });
        assert.equal(p.workers().length, 0);
        console.log("fallback: it also runs without a background thread");
    }
};

const chosen = process.argv[2] ? [process.argv[2]] : Object.keys(parts);
const server = await serve(0), port = server.address().port, browser = await chromium.launch();
try {
    for (const name of chosen) {
        const errors = [], pages = [];
        await parts[name](async (path, viewport, init) => {
            const p = await browser.newPage({ viewport, deviceScaleFactor: 1 }); pages.push(p);
            p.on("pageerror", e => errors.push(e.message));
            if (init) await p.addInitScript(init);
            await p.goto(`http://127.0.0.1:${port}${path}`);
            return p;
        });
        assert.deepEqual(errors, []);
        for (const p of pages) await p.close();
    }
} finally { await browser.close(); server.close(); }
