// Makes dist/index.html, the page Vercel publishes: one file with everything in it.
// Uses the packed core from the repo, so it needs no compiler.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { build } from "esbuild";

const at = p => fileURLToPath(new URL(p, import.meta.url));
export async function page() {
    const { outputFiles: [js] } = await build({ entryPoints: [at("web.ts")], bundle: true, minify: true, write: false, format: "esm", target: "esnext" });
    return readFileSync(at("index.html"), "utf8")
        .replace("/* styles.css */", () => readFileSync(at("../plugin/minigames/styles.css"), "utf8"))
        .replace("/* web.js */", () => js.text.replaceAll("</script", "<\\/script"));
}
if (process.argv[1] === fileURLToPath(import.meta.url)) {
    const html = await page();
    mkdirSync(at("../dist"), { recursive: true });
    writeFileSync(at("../dist/index.html"), html);
    console.log(`dist/index.html: ${Math.round(html.length / 1024)} KB`);
}
