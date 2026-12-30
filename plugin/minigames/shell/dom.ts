/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

type Child = Node | string | null | undefined | false;

/** Makes an element: el("button", { className: "x", onclick }, "Text"). */
export function el<K extends keyof HTMLElementTagNameMap>(tag: K, props: Partial<HTMLElementTagNameMap[K]> & { attrs?: Record<string, string>; } = {}, ...children: Child[]) {
    const { attrs, ...rest } = props, node = document.createElement(tag);
    Object.assign(node, rest);
    for (const [k, v] of Object.entries(attrs ?? {})) node.setAttribute(k, v);
    node.append(...children.filter((c): c is Node | string => !!c));
    return node;
}

/** A 20 px line icon from SVG path data. */
export function icon(path: string) {
    const ns = "http://www.w3.org/2000/svg", svg = document.createElementNS(ns, "svg"), p = document.createElementNS(ns, "path");
    for (const [k, v] of Object.entries({ viewBox: "0 0 20 20", width: "18", height: "18", fill: "none", stroke: "currentColor", "stroke-width": "1.7", "stroke-linecap": "round", "stroke-linejoin": "round", "aria-hidden": "true" })) svg.setAttribute(k, v);
    p.setAttribute("d", path);
    svg.append(p);
    return svg;
}

export interface Option<T extends string> { value: T; text: string; title?: string; icon?: string; swatch?: string; /** Only its icon where there's little room. */ brief?: boolean; }

/** What a button for an option shows. */
function face(o: { text: string; icon?: string; swatch?: string; brief?: boolean; }) {
    const swatch = o.swatch ? el("span", { className: "mgames-swatch" }) : null;
    if (swatch) swatch.style.background = o.swatch!;
    return [o.icon ? icon(o.icon) : null, swatch, o.brief ? el("span", { className: "mgames-brief" }, o.text) : o.text].filter(c => c !== null);
}

/** A button that's on or off. */
export function toggle(o: { text: string; icon?: string; title?: string; brief?: boolean; }, on: boolean, change: (on: boolean) => void) {
    const button = el("button", { type: "button", className: "mgames-button", title: o.title ?? "", attrs: { "aria-label": o.text }, onclick: () => { button.setAttribute("aria-pressed", String(on = !on)); change(on); } }, ...face(o));
    button.setAttribute("aria-pressed", String(on));
    return button;
}

/** A row of buttons where one is chosen. */
export function choice<T extends string>(label: string, options: Option<T>[], value: T, pick: (v: T) => void) {
    const buttons = options.map(o => el("button", { type: "button", className: "mgames-button", title: o.title ?? "", onclick: () => { set(o.value); pick(o.value); } }, ...face(o)));
    const set = (v: T) => buttons.forEach((b, i) => b.setAttribute("aria-pressed", String(options[i].value === v)));
    set(value);
    return Object.assign(el("div", { className: "mgames-choice", attrs: { role: "group", "aria-label": label } }, ...buttons), { set });
}

/** A row like that, in groups. A group of several shows the one last used, with an arrow that opens a list of the others above it. */
export function picker<T extends string>(label: string, groups: { name: string; options: Option<T>[]; }[], value: T, pick: (v: T) => void) {
    let shut: (() => void) | undefined;
    const close = () => shut?.(), marks: ((v: T) => void)[] = [];
    const choose = (v: T) => { close(); marks.forEach(m => m(v)); pick(v); };
    const parts = groups.map(({ name, options }) => {
        let top = options[0];
        const main = el("button", { type: "button", className: "mgames-button", onclick: () => choose(top.value) });
        const show = () => { main.replaceChildren(...face(top)); main.title = top.title ?? ""; };
        show();
        if (top.brief) main.setAttribute("aria-label", top.text);
        marks.push(v => { const o = options.find(o => o.value === v); if (o && o !== top) { top = o; show(); } main.setAttribute("aria-pressed", String(!!o)); });
        if (options.length < 2) return main;

        const items = options.map(o => el("button", { type: "button", className: "mgames-button", title: o.title ?? "", onclick: () => choose(o.value) }, ...face(o)));
        marks.push(v => items.forEach((b, i) => b.setAttribute("aria-pressed", String(options[i].value === v))));
        const list = el("div", { className: "mgames-list", hidden: true, attrs: { role: "group", "aria-label": name } }, ...items);
        const arrow = el("button", { type: "button", className: "mgames-button mgames-arrow", title: `More: ${name.toLowerCase()}`, attrs: { "aria-label": `More: ${name.toLowerCase()}`, "aria-expanded": "false" }, onclick: () => list.hidden ? open() : close() }, icon("M6 12l4-4 4 4"));
        const both = el("div", { className: "mgames-split" }, main, arrow, list);
        function open() {
            close();
            list.hidden = false;
            arrow.setAttribute("aria-expanded", "true");
            // It must stay inside the window, which cuts off what sticks out.
            const over = list.getBoundingClientRect().right - (both.closest(".mgames-window")?.getBoundingClientRect().right ?? innerWidth) + 8;
            list.style.translate = over > 0 ? `${-Math.ceil(over)}px` : "";
            const outside = (e: Event) => { if (!both.contains(e.target as Node)) close(); };
            document.addEventListener("pointerdown", outside, true);
            shut = () => { shut = undefined; document.removeEventListener("pointerdown", outside, true); list.hidden = true; arrow.setAttribute("aria-expanded", "false"); };
        }
        return both;
    });
    marks.forEach(m => m(value));
    return Object.assign(el("div", { className: "mgames-choice", attrs: { role: "group", "aria-label": label } }, ...parts), { close });
}
