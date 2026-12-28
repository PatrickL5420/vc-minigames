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

/** A row of buttons where one is chosen. */
export function choice<T extends string>(label: string, options: { value: T; text: string; title?: string; icon?: string; swatch?: string; }[], value: T, pick: (v: T) => void) {
    const buttons = options.map(o => {
        const swatch = o.swatch && el("span", { className: "mgames-swatch" });
        if (swatch) swatch.style.background = o.swatch!;
        return el("button", { type: "button", className: "mgames-button", title: o.title ?? "", onclick: () => { set(o.value); pick(o.value); } }, o.icon ? icon(o.icon) : null, swatch || null, o.text);
    });
    const set = (v: T) => buttons.forEach((b, i) => b.setAttribute("aria-pressed", String(options[i].value === v)));
    set(value);
    return Object.assign(el("div", { className: "mgames-choice", attrs: { role: "group", "aria-label": label } }, ...buttons), { set });
}
