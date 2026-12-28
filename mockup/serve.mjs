// Serves the mock-up at http://localhost:4173 (add ?light for the light theme).
import { createServer } from "node:http";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { build } from "esbuild";
import { page } from "../web/build.mjs";

const at = p => fileURLToPath(new URL(p, import.meta.url));
export async function serve(port = 4173) {
    const { outputFiles } = await build({ entryPoints: [at("mockup.ts"), at("bench.ts")], bundle: true, write: false, format: "esm", target: "esnext", outdir: "/" });
    const js = Object.fromEntries(outputFiles.map(f => ["/" + f.path.split(/[\\/]/).pop(), f.text]));
    const web = await page();
    const server = createServer((q, r) => {
        const path = new URL(q.url, "http://x").pathname;
        const [type, body] = js[path] ? ["text/javascript", js[path]] : path === "/styles.css" ? ["text/css", readFileSync(at("../plugin/minigames/styles.css"))]
            : path === "/web/" ? ["text/html; charset=utf-8", web] : path === "/bench" ? ["text/html", "<!doctype html><body style='margin:0;background:#000'><script type=module src=/bench.js></script>"] : path === "/" ? ["text/html; charset=utf-8", readFileSync(at("index.html"))] : [];
        r.writeHead(type ? 200 : 404, { "content-type": type ?? "text/plain" }).end(body ?? "");
    });
    await new Promise(done => server.listen(port, "127.0.0.1", done));
    return server;
}
if (process.argv[1] === fileURLToPath(import.meta.url)) { await serve(); console.log("http://localhost:4173"); }
