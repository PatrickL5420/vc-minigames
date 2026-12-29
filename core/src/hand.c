// The hand: the pointer as something that is really there. Tools are small functions, so more
// can be added to the table at the bottom.
#include "zen.h"
#include <stdlib.h>
enum { T_HAND, T_POUR, T_REMOVE, T_RAKE, T_PRUNE, T_WIRE, T_STRIP };
static struct { float x, y, px, py, vx, vy, size; int tool, mat, upright, down, was, inside; float t; } h = { .size = 9 };
// What you hold is one rigid handful: every grain and drop keeps its place in it.
enum { MAX_HELD = 12000 };
static int held_g[MAX_HELD], held_d[MAX_HELD], ng, nd;
static int at_x, at_y;       // the cell the handful was taken by, wherever it is now
static float go_x, go_y;     // the point it's following: a smooth version of the pointer
static float held_vx, held_vy;

EXPORT void hand_set(float x, float y, int down, int inside) { h.x = clampf(x, 0, W); h.y = clampf(y, 0, H); h.down = down; h.inside = inside; }
static void let_go(void);
EXPORT void hand_tool(int tool, int m, float size, int upright) { if (tool != h.tool) let_go(); h.tool = tool; h.mat = m; h.upright = upright; h.size = clampf(size, 2, 60); }
EXPORT int hand_holding(void) { return grabbed >= 0 || rock_held() ? 2 : wire_held() ? 1 : ng + nd > 0; }
/** Turns what you're carrying. */
EXPORT void hand_turn(float angle) { body_turn(angle); }
/** What the pointer is over: 1 loose matter, 2 a solid. */
EXPORT int hand_over(void) {
    if (body_pick(h.x, h.y, 2) >= 0) return 2;
    int cx = h.x, cy = h.y;
    if ((in_world(cx, cy) && rock[cy * W + cx]) || tree_near(h.x, h.y)) return 2;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if (in_world(cx + x, cy + y) && g_head[(cy + y) * W + cx + x] >= 0) return 1;
    float u, v, f; liquid_sample(h.x, h.y, &u, &v, &f);
    return f > .3f;
}

static void still_held(void);
static void let_go(void) {
    if (ng + nd) still_held();
    float vx = clampf(held_vx, -300, 300), vy = clampf(held_vy, -300, 300);
    for (int k = 0; k < ng; k++) { int i = held_g[k]; if (i < g.n) { g.fl[i] &= ~G_HELD; g.vx[i] = vx; g.vy[i] = vy; g.ox[i] = g.oy[i] = 0; } }
    for (int k = 0; k < nd; k++) { int i = held_d[k]; if (i < d.n) { d.fl[i] &= ~G_HELD; d.vx[i] = vx; d.vy[i] = vy; } }
    ng = nd = 0; held_vx = held_vy = 0;
    body_release(); rock_let_go(); wire_drop();
}
void hand_clear(void) { ng = nd = 0; held_vx = held_vy = 0; h.was = h.down = 0; h.px = h.x; h.py = h.y; }

static void scoop(void) {
    plants_pick(h.x, h.y, h.size);
    float r2 = h.size * h.size; const int lumps = rnd() & 255;
    at_x = go_x = h.x; at_y = go_y = h.y; held_vx = held_vy = 0;
    for (int i = 0; i < g.n && ng < MAX_HELD; i++) { float dx = g.x[i] - h.x, dy = g.y[i] - h.y; float k = 1; if (h.size > 3 && grain_cling(i) > .2f) { float t = atan2f(dy, dx); k = .92f + .2f * sinf(2 * t + lumps) + .1f * sinf(3 * t + lumps * 2); } /* damp ground comes up in an uneven lump */ if (dx * dx + dy * dy < r2 * k) { grain_wake(i); g.fl[i] |= G_HELD; g.vx[i] = g.vy[i] = 0; g.still[i] = 0; g.hx[i] = g.cell[i] % W - at_x; g.hy[i] = g.cell[i] / W - at_y; held_g[ng++] = i; } }
    for (int i = 0; i < d.n && nd < MAX_HELD; i++) { float dx = d.x[i] - h.x, dy = d.y[i] - h.y; if (dx * dx + dy * dy < r2) { d.fl[i] |= G_HELD; held_d[nd++] = i; } }
}
static void carry_water(int dx, int dy) {
    for (int k = 0; k < nd;) {
        int i = held_d[k], x = floorf(d.x[i]) + dx, y = floorf(d.y[i]) + dy;
        // Water caught on something runs out of your hand.
        if ((solid_at(x, y) && !(in_world(x, y) && tree_wood(y * W + x))) || (body_at[y * W + x] && !limb_at(y * W + x))) { d.fl[i] &= ~G_HELD; held_d[k] = held_d[--nd]; } else { d.x[i] += dx; d.y[i] += dy; k++; }
    }
}
static void still_held(void) {
    // Drops join and grains come apart while you hold them, so look up which ones you have.
    ng = nd = 0;
    for (int i = 0; i < g.n && ng < MAX_HELD; i++) if (g.fl[i] & G_HELD) held_g[ng++] = i;
    for (int i = 0; i < d.n && nd < MAX_HELD; i++) if (d.fl[i] & G_HELD) held_d[nd++] = i;
}
static void follow(void) {
    still_held();
    // A point glides after the pointer, and the handful goes with it, in a straight line whatever the direction.
    const float was_x = go_x, was_y = go_y; go_x += (h.x - go_x) * .62f; go_y += (h.y - go_y) * .62f;
    if (fabsf(h.x - go_x) < .3f) go_x = h.x; if (fabsf(h.y - go_y) < .3f) go_y = h.y;
    enum { MOST = 160 }; static int wx[MOST], wy[MOST]; int X = clampi(go_x, 0, W - 1) - at_x, Y = clampi(go_y, 0, H - 1) - at_y, sx = X < 0 ? -1 : 1, sy = Y < 0 ? -1 : 1, nx = abs(X), ny = abs(Y), n = 0;
    for (int a = 0, e = 0; (a < nx || e < ny) && n < MOST; n++) { if (e >= ny || (a < nx && (2 * a + 1) * ny < (2 * e + 1) * nx)) a++; else e++; wx[n] = a * sx; wy[n] = e * sy; }
    if (n && grains_leap(held_g, ng, wx, wy, n)) { at_x += wx[n - 1]; at_y += wy[n - 1]; for (int s = 0; s < n; s++) carry_water(wx[s] - (s ? wx[s - 1] : 0), wy[s] - (s ? wy[s - 1] : 0)); }
    else {
        // Through ground and past solids it goes a cell at a time; a big handful is slower there.
        const int most = clampi(24000 / (ng + 1), 10, 40); if (n > most) { n = most; go_x = at_x + wx[n - 1] + .5f; go_y = at_y + wy[n - 1] + .5f; }
        for (int s = 0; s < n; s++) { const int dx = wx[s] - (s ? wx[s - 1] : 0), dy = wy[s] - (s ? wy[s - 1] : 0); grains_follow(held_g, &ng, &at_x, &at_y, dx, dy, held_vx, held_vy); carry_water(dx, dy); }
    }
    grains_gather(held_g, &ng, at_x, at_y, h.size + 16);
    held_vx += ((go_x - was_x) / DT - held_vx) * .4f; held_vy += ((go_y - was_y) / DT - held_vy) * .4f;
    // Mud draws out what it's stuck to, and leaves some of itself on what it's dragged across.
    const float sp = fabsf(held_vx) + fabsf(held_vy);
    for (int k = 0; k < ng; k++) {
        int i = held_g[k], c = g.cell[i], x = c % W, y = c / W; g.vx[i] = held_vx * .6f; g.vy[i] = held_vy * .6f; if (sp < 12 || grain_mud(i) < .25f || rndf() > .05f || x < 1 || y < 1 || x > W - 2 || y > H - 2) continue;
        const int on = resting[c + W] || (rock[c + W] && !own_tree[c + W]); // only on top of things
        if (on) { g.fl[i] &= ~G_HELD; g.vx[i] *= .2f; g.vy[i] = 0; g.ox[i] = g.oy[i] = 0; }
    }
    for (int k = 0; k < nd; k++) { d.vx[held_d[k]] = held_vx; d.vy[held_d[k]] = held_vy; }
    // It pushes the water it's dragged through.
    if (ng) for (int i = 0; i < d.n; i++) if (!(d.fl[i] & G_HELD)) { int j = g_head[clampi(d.y[i], 0, H - 1) * W + clampi(d.x[i], 0, W - 1)]; if (j >= 0 && (g.fl[j] & G_HELD)) { d.vx[i] += (held_vx - d.vx[i]) * .4f; d.vy[i] += (held_vy - d.vy[i]) * .4f; } }
}

static void tool_hand(void) {
    if (h.down && !h.was) { int i = body_pick(h.x, h.y, 2.5f); if (i < 0 && tree_take(h.x, h.y)) i = body_pick(h.x, h.y, 7); if (i >= 0) body_grab(i, h.x, h.y); else if (!in_world(h.x, h.y) || !rock[(int)h.y * W + (int)h.x] || !rock_grab(h.x, h.y, h.size)) scoop(); }
    if (rock_held()) { int i = rock_drag(h.x, h.y); if (i >= 0) { float x, y; rock_point(&x, &y); body_grab(i, x, y); } }
    if (grabbed >= 0) body_drag(h.x, h.y);
    if (ng + nd) follow();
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
                    float len = clampf(roundf(h.size * 4.9f), 12, 150), e = len / 2 + 2, hx = h.upright ? clampf(h.x, 5, W - 5) : clampf(h.x, e, W - e), hy = h.upright ? clampf(h.y, e, H - e) : clampf(h.y, 5, H - 5);
                    i = log_add(hx, hy, h.upright ? -B2_PI / 2 : 0, len, h.mat);
                    if (i >= 0) body_grab(i, hx, hy);
                }
            }
            body_drag(h.x, h.y);
        } else if ((h.t -= DT) <= 0 || !h.was) {
            float hw = clampf(h.size * (.6f + rndf() * .25f), 2, 15.5f), hh = fmaxf(hw * (.62f + rndf() * .3f), 2);
            if (body_pick(h.x, h.y, hw) < 0 && !solid_at(h.x, h.y)) { body_add(clampf(h.x, hw + 2, W - hw - 2), clampf(h.y, hw + 2, H - hw - 2), rndf() * 3, hw, hh, h.mat, 0); h.t = .22f; } else h.t = .05f;
        }
        return;
    }
    int n = 2 + (int)(h.size * .8f), life = (int)mat[h.mat][P_LIFE];
    // Seeds are sown, not heaped.
    const int few = life == LIFE_TREE_SEED || life == LIFE_FERN_SPORE || life == LIFE_WATER_SEED;
    if (life == LIFE_GRASS_SEED || few) { if ((h.t -= DT) > 0 && h.was) return; h.t = few ? .6f : .5f / h.size; n = 1; if (life == LIFE_TREE_SEED) r = 0; }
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
    plants_remove(h.x, h.y, r * .7f, 1 + (int)(r * .25f));
    int o = body_pick(h.x, h.y, 0); if (o < 0) o = body_pick(h.x, h.y, r * .5f); if (o >= 0) body_gnaw(o, h.x, h.y, r * .6f + 1, 2 + (int)(r * .3f));
    for (int q = 0; q < 5; q++) { float a = rndf() * 6.283f, e = rndf() * r * .6f; int x = floorf(h.x + cosf(a) * e), y = floorf(h.y + sinf(a) * e); if (in_world(x, y) && rock[y * W + x]) { tree_cut(y * W + x); removed[rock[y * W + x]]++; rock[y * W + x] = 0; ground_changed(x, y); grains_wake_near(x + .5f, y + .5f, 1.6f); } }
}

/** Tines every few pixels push grains out of the furrow and up on to the ridge beside it. They're
 * the same grains, moved one pixel over, so the lines last exactly as long as the ground lets them. */
static int top_at(int x) { int from = clampi(h.y - 12 - h.size * .3f, 1, H - 1), to = clampi(h.y + 12 + h.size * .3f, 0, H - 1); for (int y = from; y <= to; y++) { int c = y * W + x; if (rock[c] || body_at[c]) return -1; if (g_head[c] >= 0) return y == from || !resting[c] ? -1 : y; } return -1; }
static void tool_rake(void) {
    if (!h.down) return; float s = sqrtf(h.vx * h.vx + h.vy * h.vy); if (s < 12) return;
    enum { GAP = 8 }; static const signed char want[GAP] = { -1, -1, 0, 1, 2, 1, 0, -1 }; // pixels above the average, near enough
    int x0 = clampi(h.x - h.size, 3, W - 4), x1 = clampi(h.x + h.size, 3, W - 4);
    for (int i = 0; i < g.n; i++) if (mat[g.mat[i]][P_AIR] > 0 && fabsf(g.x[i] - h.x) < h.size && fabsf(g.y[i] - h.y) < 8) { grain_wake(i); g.vx[i] += (clampf(h.vx, -120, 120) - g.vx[i]) * .5f; g.vy[i] = -12; }
    for (int x = x0; x <= x1; x++) {
        int p = x % GAP, dx = p < 4 ? 1 : -1, y = top_at(x), z = top_at(x + dx); if (y < 0 || z < 0 || p == 4) continue;
        // It moves one over while this side stands further above its line than the other does.
        if ((z - y) - (want[p] - want[p + dx]) < 1 || z < y - 1) continue;
        int i = g_head[y * W + x]; if (mat[g.mat[i]][P_LIFE] > 0 || root_at[y * W + x]) continue;
        grain_wake(i); g.vx[i] = g.vy[i] = 0; if (z <= y && !grains_carry(&i, 1, 0, -1, 0, 0)) continue; if (z < y && !grains_carry(&i, 1, 0, -1, 0, 0)) continue; grains_carry(&i, 1, dx, 0, 0, 0);
    }
}

/** The hand leads the wind: air that sets off just behind it, gathers speed, and eases off as it arrives.
 * A slow hand makes a breeze and a fast one a strong gust, up to a limit. The shears are held
 * steady, so branches stay still to be cut. */
static void fan(void) {
    static float x, y, u, v; static int on; const float quick = 7, top = 300;
    if (h.tool >= T_PRUNE || (!on && !h.inside && !h.down)) { on = 0; return; }
    if (!on) { on = 1; x = h.x; y = h.y; u = v = 0; }
    u += (quick * quick * (h.x - x) - 2 * quick * u) * DT; v += (quick * quick * (h.y - y) - 2 * quick * v) * DT;
    float s = sqrtf(u * u + v * v); if (s > top) { u *= top / s; v *= top / s; s = top; } x += u * DT; y += v * DT;
    if (s > 3) air_push(x, y, h.size * .5f + 24, u, v, .25f);
}
static void stir(void) {
    // Just moving: the hand pushes water and loose grains along with it. (Leaves go with the air.)
    float s = sqrtf(h.vx * h.vx + h.vy * h.vy); if (s < 15) return;
    float r = h.size + 4, k = clampf(s / 900, .04f, .35f), vx = clampf(h.vx, -320, 320), vy = clampf(h.vy, -320, 320);
    for (int i = 0; i < d.n; i++) { float dx = d.x[i] - h.x, dy = d.y[i] - h.y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q > 0) { d.vx[i] += (vx - d.vx[i]) * k * q; d.vy[i] += (vy - d.vy[i]) * k * q; } }
    for (int i = 0; i < g.n; i++) if ((g.fl[i] & G_AWAKE) && !light_grain(i)) { float dx = g.x[i] - h.x, dy = g.y[i] - h.y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q > 0) { g.vx[i] += (vx - g.vx[i]) * k * q * .4f; g.vy[i] += (vy - g.vy[i]) * k * q * .4f; } }
}

/** Shears: a click takes off the branch it's on, however thick. Dragging trims only twigs, so a slip
 * of the hand never costs a limb. */
static void tool_prune(void) {
    static float lx, ly; const float reach = 1.5f + h.size * .12f;
    if (!h.down) { shears_aim(h.x, h.y, reach, 0); return; }
    if (h.was) shears_hold(h.x, h.y);
    if (!h.was) { shears_cut(h.x, h.y, reach, 99); lx = h.x; ly = h.y; }
    else if (hypotf(h.x - lx, h.y - ly) > 2.5f) { shears_cut(h.x, h.y, reach, .75f); lx = h.x; ly = h.y; }
}

/** Wire: take hold of a branch and lead it where you want it. */
static void tool_wire(void) {
    const float reach = 2.5f + h.size * .1f;
    if (!h.down) { branch_aim(h.x, h.y, reach); return; }
    if (!h.was) wire_take(h.x, h.y, reach); wire_pull(h.x, h.y);
}
/** Strip: a click takes the bark and leaves off a branch, and leaves it standing as deadwood. */
static void tool_strip(void) { const float reach = 2 + h.size * .1f; if (!h.down) shears_aim(h.x, h.y, reach, 1); else { if (!h.was) branch_strip(h.x, h.y, reach); shears_hold(h.x, h.y); } }

static void (*const tools[])(void) = { tool_hand, tool_pour, tool_remove, tool_rake, tool_prune, tool_wire, tool_strip };
void hand_step(void) {
    float vx = (h.x - h.px) / DT, vy = (h.y - h.py) / DT; h.vx += (vx - h.vx) * .5f; h.vy += (vy - h.vy) * .5f; h.px = h.x; h.py = h.y;
    if (!h.down && h.was) let_go();
    shears_away(); if ((h.tool != T_PRUNE && h.tool != 6) || !(h.inside || h.down)) shears_down();
    if (h.inside || h.down) { tools[clampi(h.tool, 0, 6)](); if (!h.down) stir(); }
    fan();
    h.was = h.down;
}
