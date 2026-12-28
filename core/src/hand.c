// The hand: the pointer as something that is really there. Tools are small functions, so more
// can be added to the table at the bottom.
#include "silt.h"
enum { T_HAND, T_POUR, T_REMOVE };
static struct { float x, y, px, py, vx, vy, size; int tool, mat, upright, down, was, inside; float t; } h = { .size = 9 };
enum { MAX_HELD = 900 };
static struct { int i; float dx, dy; } held_g[MAX_HELD], held_d[MAX_HELD];
static int ng, nd;

EXPORT void hand_set(float x, float y, int down, int inside) { h.x = clampf(x, 0, W); h.y = clampf(y, 0, H); h.down = down; h.inside = inside; }
EXPORT void hand_tool(int tool, int m, float size, int upright) { h.tool = tool; h.mat = m; h.upright = upright; h.size = clampf(size, 3, 24); }
EXPORT int hand_holding(void) { return grabbed >= 0 ? 2 : ng + nd > 0; }
/** What the pointer is over: 1 loose matter, 2 a solid. */
EXPORT int hand_over(void) {
    if (body_pick(h.x, h.y, 2) >= 0) return 2;
    int cx = h.x, cy = h.y;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if (in_world(cx + x, cy + y) && g_head[(cy + y) * W + cx + x] >= 0) return 1;
    float u, v, f; liquid_sample(h.x, h.y, &u, &v, &f);
    return f > .3f;
}

static void let_go(void) {
    for (int k = 0; k < ng; k++) if (held_g[k].i < g.n) g.fl[held_g[k].i] &= ~G_HELD;
    for (int k = 0; k < nd; k++) if (held_d[k].i < d.n) d.fl[held_d[k].i] &= ~G_HELD;
    ng = nd = 0;
    body_release();
}
void hand_clear(void) { ng = nd = 0; h.was = h.down = 0; h.px = h.x; h.py = h.y; }

static void scoop(void) {
    float r2 = h.size * h.size;
    for (int i = 0; i < g.n && ng < MAX_HELD; i++) { float dx = g.x[i] - h.x, dy = g.y[i] - h.y; if (dx * dx + dy * dy < r2) { grains_wake_near(g.x[i], g.y[i], 1.2f); grain_wake(i); g.fl[i] |= G_HELD; held_g[ng].i = i; held_g[ng].dx = dx; held_g[ng++].dy = dy; } }
    for (int i = 0; i < d.n && nd < MAX_HELD; i++) { float dx = d.x[i] - h.x, dy = d.y[i] - h.y; if (dx * dx + dy * dy < r2) { d.fl[i] |= G_HELD; held_d[nd].i = i; held_d[nd].dx = dx; held_d[nd++].dy = dy; } }
}
/** Pulls held matter along with limited strength; what gets caught on something slips out. */
static int follow(float x, float y, float dx, float dy, float* vx, float* vy) {
    float tx = h.x + dx * .92f - x, ty = h.y + dy * .92f - y;
    if (tx * tx + ty * ty > (h.size * 2 + 26) * (h.size * 2 + 26)) return 0;
    float wx = tx * 16, wy = ty * 16, s = sqrtf(wx * wx + wy * wy); if (s > 400) { wx *= 400 / s; wy *= 400 / s; }
    *vx += (wx - *vx) * .45f; *vy += (wy - *vy) * .45f;
    return 1;
}

static void tool_hand(void) {
    if (h.down && !h.was) { int i = body_pick(h.x, h.y, 2.5f); if (i >= 0) body_grab(i, h.x, h.y); else scoop(); }
    if (grabbed >= 0) body_drag(h.x, h.y);
    for (int k = 0; k < ng;) { int i = held_g[k].i; if (follow(g.x[i], g.y[i], held_g[k].dx, held_g[k].dy, &g.vx[i], &g.vy[i])) k++; else { g.fl[i] &= ~G_HELD; held_g[k] = held_g[--ng]; } }
    for (int k = 0; k < nd;) { int i = held_d[k].i; if (follow(d.x[i], d.y[i], held_d[k].dx, held_d[k].dy, &d.vx[i], &d.vy[i])) k++; else { d.fl[i] &= ~G_HELD; held_d[k] = held_d[--nd]; } }
}

static void tool_pour(void) {
    if (!h.down) { if (grabbed >= 0) body_release(); return; }
    int k = (int)mat[h.mat][P_KIND]; float r = h.size * .55f;
    if (k == KIND_BODY) {
        if (mat[h.mat][P_BEND_HZ] > 0) { // wood arrives in your hand, one log per press
            if (!h.was) {
                // On wood that's already there, it picks that up instead.
                int i = body_pick(h.x, h.y, 0);
                if (i >= 0) body_grab(i, h.x, h.y);
                else {
                    float len = h.size < 7 ? 22 : h.size < 12 ? 44 : 66, e = len / 2 + 2, hx = h.upright ? clampf(h.x, 5, W - 5) : clampf(h.x, e, W - e), hy = h.upright ? clampf(h.y, e, H - e) : clampf(h.y, 5, H - 5);
                    i = log_add(hx, hy, h.upright ? -B2_PI / 2 : 0, len, h.mat);
                    if (i >= 0) body_grab(i, hx, hy);
                }
            }
            body_drag(h.x, h.y);
        } else if ((h.t -= DT) <= 0 || !h.was) {
            float hw = 4 + rndf() * 3, hh = 3.5f + rndf() * 2;
            if (body_pick(h.x, h.y, 6) < 0 && !solid_at(h.x, h.y)) { body_add(clampf(h.x, 8, W - 8), clampf(h.y, 8, H - 8), rndf() * 3, hw, hh, h.mat, 0); h.t = .22f; } else h.t = .05f;
        }
        return;
    }
    int n = 2 + (int)(h.size * .8f);
    for (int q = 0; q < n; q++) {
        float a = rndf() * 6.283f, e = sqrtf(rndf()) * r, x = h.x + cosf(a) * e, y = h.y + sinf(a) * e; int cx = floorf(x), cy = floorf(y);
        if (solid_at(cx, cy) || body_at[cy * W + cx] || g_head[cy * W + cx] >= 0) continue;
        if (k == KIND_GRAIN) { int i = grain_add(x, y, h.mat); if (i >= 0) { g.vx[i] = clampf(h.vx * .4f, -150, 150) + (rndf() - .5f) * 8; g.vy[i] = 50 + clampf(h.vy * .4f, -120, 120); } }
        else if (k == KIND_LIQUID) { int i = drop_add(x, y, h.mat); if (i >= 0) { d.vx[i] = clampf(h.vx * .4f, -150, 150); d.vy[i] = 60 + clampf(h.vy * .4f, -120, 120); } }
        else if (k == KIND_ROCK) { rock[cy * W + cx] = h.mat; rock_shade[cy * W + cx] = rnd() & 255; poured[h.mat]++; ground_changed(cx, cy); }
    }
}

static void tool_remove(void) {
    if (!h.down) return;
    float r = h.size, r2 = r * r; int left = 6 + (int)r;
    for (int i = g.n - 1; i >= 0; i--) { float dx = h.x - g.x[i], dy = h.y - g.y[i], q = dx * dx + dy * dy; if (q > r2) continue; grain_wake(i); float l = sqrtf(q) + .1f; g.vx[i] += dx / l * 26; g.vy[i] += dy / l * 26 - 4; if (q < 9 && left > 0) { grain_remove(i); left--; } }
    left = 8 + (int)r;
    for (int i = d.n - 1; i >= 0; i--) { float dx = h.x - d.x[i], dy = h.y - d.y[i], q = dx * dx + dy * dy; if (q > r2) continue; float l = sqrtf(q) + .1f; d.vx[i] += dx / l * 30; d.vy[i] += dy / l * 30 - 4; if (q < 12 && left > 0) { drop_remove(i); left--; } }
    int o = body_pick(h.x, h.y, 0); if (o >= 0) b[o].removing = 1;
    for (int q = 0; q < 5; q++) { float a = rndf() * 6.283f, e = rndf() * r * .6f; int x = floorf(h.x + cosf(a) * e), y = floorf(h.y + sinf(a) * e); if (in_world(x, y) && rock[y * W + x]) { removed[rock[y * W + x]]++; rock[y * W + x] = 0; ground_changed(x, y); grains_wake_near(x + .5f, y + .5f, 1.6f); } }
}

static void stir(void) {
    // Just moving: the hand pushes water and loose grains along with it.
    float s = sqrtf(h.vx * h.vx + h.vy * h.vy); if (s < 15) return;
    float r = h.size + 4, k = clampf(s / 900, .04f, .35f), vx = clampf(h.vx, -320, 320), vy = clampf(h.vy, -320, 320);
    for (int i = 0; i < d.n; i++) { float dx = d.x[i] - h.x, dy = d.y[i] - h.y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q > 0) { d.vx[i] += (vx - d.vx[i]) * k * q; d.vy[i] += (vy - d.vy[i]) * k * q; } }
    for (int i = 0; i < g.n; i++) if (g.fl[i] & G_AWAKE) { float dx = g.x[i] - h.x, dy = g.y[i] - h.y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q > 0) { g.vx[i] += (vx - g.vx[i]) * k * q * .4f; g.vy[i] += (vy - g.vy[i]) * k * q * .4f; } }
}

static void (*const tools[])(void) = { tool_hand, tool_pour, tool_remove };
void hand_step(void) {
    float vx = (h.x - h.px) / DT, vy = (h.y - h.py) / DT; h.vx += (vx - h.vx) * .5f; h.vy += (vy - h.vy) * .5f; h.px = h.x; h.py = h.y;
    if (!h.down && h.was) let_go();
    if (h.inside || h.down) { tools[clampi(h.tool, 0, 2)](); if (!h.down) stir(); }
    h.was = h.down;
}
