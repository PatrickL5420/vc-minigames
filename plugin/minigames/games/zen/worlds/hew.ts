/*
 * Minigames, a Vencord plugin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/** A point of an outline. With a third number it's a corner. */
export type Mark = [x: number, y: number, corner?: number];
type Point = [x: number, y: number];

/**
 * An outline as rock breaks and as ink painters draw it: straight cuts of uneven length that meet at corners, with small steps between them. The cuts run
 * along the rock and across it, so `turn`, how far it leans, turns them too. The marks say where it goes, on a curve between corners. `fine` makes the cuts shorter.
 */
export function hew(points: Mark[], random: () => number, turn = 0, fine = 1): Point[] {
    const from = (a: number, b: number) => a + random() * (b - a), out: Point[] = [[points[0][0], points[0][1]]], c = Math.cos(turn), d = Math.sin(turn);
    const cut = (q: Point) => {
        const p = out[out.length - 1], u = q[0] - p[0], v = q[1] - p[1], across = u * c + v * d, along = v * c - u * d;
        if (Math.min(Math.abs(across), Math.abs(along)) > 1.6 && Math.hypot(u, v) > 6) {
            // One long cut, then a short one round the corner. Mostly the corner stands out; sometimes it's a bite.
            const steep = Math.abs(along) > Math.abs(across), first = (f: number, g: number): Point => [p[0] + across * g * c - along * f * d, p[1] + across * g * d + along * f * c];
            const [a, b] = steep ? [first(from(.72, .95), from(0, .22)), first(from(.05, .28), from(.78, 1))] : [first(from(.78, 1), from(.05, .28)), first(from(0, .22), from(.72, .95))];
            const bulge = ([x, y]: Point) => (x - p[0]) * (q[1] - y) - (y - p[1]) * (q[0] - x); out.push((bulge(a) > bulge(b)) === random() < .78 ? a : b);
        }
        out.push(q);
    };
    const next = () => (random() < .3 ? from(5, 10) : from(14, 40)) * fine; let far = next(), gone = 0;
    for (let i = 0; i < points.length - 1; i++) {
        const a = points[i], b = points[i + 1], before = a[2] || !i ? a : points[i - 1], after = b[2] || i + 2 >= points.length ? b : points[i + 2]; let [x, y] = a;
        for (let k = 1; k <= 24; k++) {
            const t = k / 24, [X, Y] = [0, 1].map(e => { const u = .4 * (b[e]! - before[e]!), v = .4 * (after[e]! - a[e]!), g = b[e]! - a[e]!; return a[e]! + u * t + (3 * g - 2 * u - v) * t * t + (u + v - 2 * g) * t ** 3; });
            gone += Math.hypot(X - x, Y - y); x = X; y = Y; if (gone > far && k < 22) { cut([x, y]); gone = 0; far = next(); }
        }
        if (b[2] || i === points.length - 2 || gone > far * .7) { cut([b[0], b[1]]); gone = 0; far = next(); }
    }
    return out;
}
