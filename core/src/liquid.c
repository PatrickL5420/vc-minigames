// Liquid: drops carry the matter and its momentum; a pressure grid keeps them from being
// squeezed (FLIP). Levelling, waves, jets and swirls all come out of that pressure.
#include "zen.h"
#include <wasm_simd128.h>
enum { ITERS = 45 };
#define SETTLED .012f // px a second
#define VMAX 420.f
#define HOLDS_ON 60.f // px/s2 for each px apart
#define ROOFED 12.f // the same, for a cell under something afloat
#define CLOSES 5.f // px a second, for a cell with nothing in it

Drops d;
static uint8_t shut_[CELLS]; // for each pixel near the liquid, this step: 1 where the ground is, 2 where a solid is
static inline int blocked(int x, int y) { return !in_world(x, y) || (shut_[y * W + x] & 1); }
static int lo_, hi_; // the rows the drops are in
float liq_u[GN], liq_v[GN], liq_fill[GN], liq_fx[GN], liq_fy[GN];
static float pu[GN], pv[GN], wu[GN], wv[GN], cnt[GN], extra[GN], open_[GN], press[GN], rhs[GN], near_[GN], dens[GN];
static uint8_t wall[GN], wet[GN];
static int cells[GN], ncell;
static int first[CELLS + 1], ids[MAX_DROPS], top_ = 0, foot = 0; // only the rows from top_ to foot hold any, and only they are kept up to date
/* Only the part of the grid that has liquid, or had some a moment ago, is worked on. */
static int J0, J1 = -1, I0, I1 = -1, at_[4] = { 0, -1, 0, -1 };
static void where(float x0, float x1, float y0, float y1) {
    int now[4] = { clampi(y0 / HC - 4, 0, GH - 1), clampi(y1 / HC + 4, 0, GH - 1), clampi(x0 / HC - 4, 0, GW - 1), clampi(x1 / HC + 4, 0, GW - 1) }, was = at_[1] >= 0;
    J0 = was && at_[0] < now[0] ? at_[0] : now[0]; J1 = was && at_[1] > now[1] ? at_[1] : now[1]; I0 = was && at_[2] < now[2] ? at_[2] : now[2]; I1 = was && at_[3] > now[3] ? at_[3] : now[3]; memcpy(at_, now, sizeof now);
}
#define CLEAR(f) memset((f) + J0 * GW, 0, sizeof(*(f)) * GW * (J1 - J0 + 1))
#define GRID for (int j = J0; j <= J1; j++) for (int c = j * GW + I0; c <= j * GW + I1; c++)

int liquid_ticks; // steps since the world was made
void liquid_clear(void) { liquid_ticks = 0; d.n = 0; memset(press, 0, sizeof press); memset(liq_u, 0, sizeof liq_u); memset(liq_v, 0, sizeof liq_v); memset(liq_fill, 0, sizeof liq_fill); memset(liq_fx, 0, sizeof liq_fx); memset(liq_fy, 0, sizeof liq_fy); }
int drop_new(float x, float y, int m) {
    if (d.n >= MAX_DROPS) return -1;
    int i = d.n++;
    d.x[i] = x; d.y[i] = y; d.vx[i] = d.vy[i] = 0; d.mass[i] = 1; d.temp[i] = 15; d.silt[i] = d.spare[i] = d.tone[i] = d.under[i] = d.bed[i] = 0; d.mat[i] = m; d.fl[i] = 0;
    return i;
}
int drop_add(float x, float y, int m) { int i = drop_new(x, y, m); if (i >= 0) poured[m]++; return i; }
void drop_remove(int i) { removed[d.mat[i]] += d.mass[i]; removed[soil] += d.silt[i]; drop_drop(i); }
void drop_drop(int i) {
    int e = --d.n;
    d.x[i] = d.x[e]; d.y[i] = d.y[e]; d.vx[i] = d.vx[e]; d.vy[i] = d.vy[e]; d.mass[i] = d.mass[e]; d.temp[i] = d.temp[e]; d.spare[i] = d.spare[e]; d.silt[i] = d.silt[e]; d.tone[i] = d.tone[e]; d.under[i] = d.under[e]; d.bed[i] = d.bed[e]; d.mat[i] = d.mat[e]; d.fl[i] = d.fl[e];
}
static inline float lerp4(const float* f, float gx, float gy) {
    gx = clampf(gx, 0, GW - 1.001f); gy = clampf(gy, 0, GH - 1.001f);
    int i = gx, j = gy; float a = gx - i, q = gy - j; const float* p = f + j * GW + i;
    return (p[0] * (1 - a) + p[1] * a) * (1 - q) + (p[GW] * (1 - a) + p[GW + 1] * a) * q;
}
void liquid_sample(float x, float y, float* u, float* v, float* fill) {
    float gx = x / HC, gy = y / HC;
    *fill = lerp4(liq_fill, gx - .5f, gy - .5f);
    if (*fill < .02f) { *u = *v = 0; return; }
    *u = lerp4(liq_u, gx, gy - .5f); *v = lerp4(liq_v, gx - .5f, gy);
}
void liquid_push(float x, float y, float du, float dv) {
    int c = clampi(y / HC, 0, GH - 1) * GW + clampi(x / HC, 0, GW - 1);
    float m = cnt[c] > 1 ? cnt[c] : 1;
    liq_fx[c] += du / m; liq_fy[c] += dv / m;
}

/** Drops around a point, as they stood when they were last sorted. */
int drops_near(float x, float y, int r, int* out, int most) {
    int n = 0, cx = x, cy = y;
    for (int j = clampi(cy - r, top_, H - 1); j <= clampi(cy + r, 0, foot - 1); j++) for (int m = first[j * W + clampi(cx - r, 0, W - 1)], e = first[j * W + clampi(cx + r, 0, W - 1) + 1]; m < e && n < most; m++) if (ids[m] < d.n) out[n++] = ids[m];
    return n;
}

/* Drops are worked on in the order they lie in the world, so that neighbours in the pond are neighbours in memory. Copies of what's needed are
 * laid out that way each step, and now and then the drops themselves are, all of them. */
static float px[MAX_DROPS + 4], py[MAX_DROPS + 4], pvx[MAX_DROPS], pvy[MAX_DROPS], pm[MAX_DROPS], ps[MAX_DROPS]; static uint8_t pf[MAX_DROPS]; static int pc[MAX_DROPS], key[MAX_DROPS];
static void sort(void) {
    top_ = H; foot = 0;
    for (int k = 0; k < d.n; k++) { const int y = clampi((int)d.y[k], 0, H - 1); if (y < top_) top_ = y; if (y >= foot) foot = y + 1; key[k] = y * W + clampi((int)d.x[k], 0, W - 1); }
    memset(first + top_ * W, 0, sizeof(int) * ((foot - top_) * W + 1));
    for (int k = 0; k < d.n; k++) first[key[k]]++;
    int acc = 0; for (int i = top_ * W; i < foot * W; i++) { acc += first[i]; first[i] = acc; } first[foot * W] = acc;
    for (int k = d.n - 1; k >= 0; k--) ids[--first[key[k]]] = k;
    if (liquid_ticks % 8 == 0) {
        static float t[MAX_DROPS]; static uint8_t q[MAX_DROPS]; float* f[] = { d.x, d.y, d.vx, d.vy, d.mass, d.temp, d.spare, d.silt, d.tone, d.under, d.bed }; uint8_t* e[] = { d.mat, d.fl };
        for (int a = 0; a < 11; a++) { for (int k = 0; k < d.n; k++) t[k] = f[a][ids[k]]; memcpy(f[a], t, sizeof(float) * d.n); }
        for (int a = 0; a < 2; a++) { for (int k = 0; k < d.n; k++) q[k] = e[a][ids[k]]; memcpy(e[a], q, d.n); }
        for (int k = 0; k < d.n; k++) t[k] = 0, pc[k] = key[ids[k]], ids[k] = k;
    } else for (int k = 0; k < d.n; k++) pc[k] = key[ids[k]];
    for (int a = 0; a < d.n; a++) { const int k = ids[a]; px[a] = d.x[k]; py[a] = d.y[k]; pvx[a] = d.vx[k]; pvy[a] = d.vy[k]; pm[a] = d.mass[k]; ps[a] = d.silt[k]; pf[a] = d.fl[k]; }
}
static inline int LC(int a) { return clampi(py[a] / HC, 0, GH - 1) * GW + clampi(px[a] / HC, 0, GW - 1); }

/** Fine soil in the water: it spreads between drops that move, and sinks through ones that don't. How fast a speck sinks goes with its
 * size squared (Stokes), so the coarse part of a cloud is gone in seconds, and what's left of it, the finest, hangs on: the thinner, the slower. */
static inline void mix(int k, int o, float dy, float times) {
    float a = ps[k], q = ps[o]; if (a + q < 1e-4f) return;
    float fast = clampf((fabsf(pvx[k]) + fabsf(pvy[k]) + fabsf(pvx[o]) + fabsf(pvy[o])) * .012f, .02f, 1), t = (a - q) * .06f * fast;
    int low = dy > 0; float from = low ? a : q, room = 1.3f - (low ? q : a);
    float sink = fabsf(dy) > .3f && room > 0 ? fminf(from * (.0035f + .045f * fminf(from * 2.5f, 1)) * (1 - fast), room) : 0;
    t = (t + (low ? sink : -sink)) * times;
    ps[k] = a - t; ps[o] = q + t;
}
static int joined;
/** Two drops near each other. Returns whether the first has moved or gone. */
static inline int meet(int k, int o, int loose, int stir, float fast) {
    float dx = px[o] - px[k], dy = py[o] - py[k], d2 = dx * dx + dy * dy, both = pm[k] + pm[o]; const int real = pm[k] > 0 && pm[o] > 0;
    if (!real) return 0;
    if (stir && d2 < 1.7f && ps[k] + ps[o] > 1e-4f) mix(k, o, dy, fast < 6 ? stir : stir * .5f);
    // Part-used drops take up less room, and join into whole ones.
    if (d2 < 1 && both <= 1 && !((pf[k] | pf[o]) & G_HELD) && d.mat[ids[k]] == d.mat[ids[o]]) {
        const float a = pm[o] / both;
        if (a > .5f) { px[k] = px[o]; py[k] = py[o]; }
        pvx[k] += (pvx[o] - pvx[k]) * a; pvy[k] += (pvy[o] - pvy[k]) * a;
        pm[k] = both; ps[k] += ps[o]; pm[o] = ps[o] = 0; joined = 1;
        return 1;
    }
    const float md = both >= 2 ? .92f : .46f * (sqrtf(pm[k]) + sqrtf(pm[o]));
    if (d2 >= md * md) {
        // Falling water holds together: neighbours pull on each other a little and take on each other's speed. That's surface tension, and it keeps a stream in one piece until it's fast and thin.
        if (loose && d2 < 3.2f && !((pf[k] | pf[o]) & G_HELD) && press[LC(o)] <= 0) {
            const float pull = HOLDS_ON * DT, du = (pvx[o] - pvx[k]) * .06f + dx * pull, dv = (pvy[o] - pvy[k]) * .03f; const float mk = 2 * pm[o] / both, mo = 2 * pm[k] / both; pvx[k] += du * mk; pvx[o] -= du * mo; pvy[k] += dv * mk; pvy[o] -= dv * mo;
        }
        return 0;
    }
    if (d2 < 1e-8f) { dx = .01f; dy = (k & 1) ? .01f : -.01f; d2 = 2e-4f; }
    const float l = sqrtf(d2), f = .5f * (md - l) / l; dx *= f; dy *= f;
    const float ax = px[k] - dx, ay = py[k] - dy, bx = px[o] + dx, by = py[o] + dy;
    if (!(pf[k] & G_HELD) && !blocked((int)floorf(ax), (int)floorf(ay))) { px[k] = ax; py[k] = ay; }
    if (!(pf[o] & G_HELD) && !blocked((int)floorf(bx), (int)floorf(by))) { px[o] = bx; py[o] = by; }
    return 1;
}
/** Keeps drops from bunching up inside a cell. Each looks at those after it in its own row and at those in the row below, four at a time. */
static void separate(void) {
    sort(); joined = 0;
    const int stir = liquid_ticks & 2 ? 0 : 4; // calm drops take turns like the squares of a chessboard, and soil spreads once in each four steps
    for (int q = top_; q < foot; q++) {
        const int j = liquid_ticks & 1 ? foot - 1 - (q - top_) : q, *row = first + j * W, low = j < foot - 1; // up one time and down the next
        for (int a = row[0]; a < row[W]; a++) {
            const float fast = fabsf(pvx[a]) + fabsf(pvy[a]); if (fast < 3 && ((pc[a] + j + liquid_ticks) & 1)) continue;
            const int loose = fast > 20 && press[LC(a)] <= 0, cx = pc[a] - j * W, l = cx ? cx - 1 : 0, z = cx < W - 1 ? cx + 2 : W;
            const v128_t lim = wasm_f32x4_splat(loose ? 3.2f : stir ? 1.7f : .92f * .92f); v128_t x = wasm_f32x4_splat(px[a]), y = wasm_f32x4_splat(py[a]);
            const int from[2] = { a + 1, low ? row[W + l] : 0 }, to[2] = { row[z], low ? row[W + z] : 0 };
            for (int part = 0; part < 2; part++) for (int m = from[part], e = to[part]; m < e; m += 4) {
                const v128_t dx = wasm_f32x4_sub(wasm_v128_load(px + m), x), dy = wasm_f32x4_sub(wasm_v128_load(py + m), y);
                int hits = wasm_i32x4_bitmask(wasm_f32x4_lt(wasm_f32x4_add(wasm_f32x4_mul(dx, dx), wasm_f32x4_mul(dy, dy)), lim)); if (e - m < 4) hits &= (1 << (e - m)) - 1;
                for (; hits; hits &= hits - 1) if (meet(a, m + __builtin_ctz(hits), loose, stir, fast)) { x = wasm_f32x4_splat(px[a]); y = wasm_f32x4_splat(py[a]); }
            }
        }
    }
    for (int a = 0; a < d.n; a++) { const int k = ids[a]; d.x[k] = px[a]; d.y[k] = py[a]; d.vx[k] = pvx[a]; d.vy[k] = pvy[a]; d.mass[k] = pm[a]; d.silt[k] = ps[a]; }
    if (joined) for (int k = d.n - 1; k >= 0; k--) if (d.mass[k] <= 0) drop_drop(k);
}

/** A lone drop on stone or wood is held by its own edge: it hangs there until it's heavy enough, and then runs, the faster the bigger it is
 * (Podgorski, Flesselles and Limat, 2001). Water that comes in any quantity has nothing to hold it. */
static inline int firm(int x, int y) { if (!in_world(x, y)) return 0; const int c = y * W + x; return (rock[c] && !own_tree[c]) || (shut_[c] & 2 && !limb_at(c)); }
static inline void cling(int k) {
    const int x = floorf(d.x[k]), y = floorf(d.y[k]), c = clampi(y / HC, 0, GH - 1) * GW + clampi(x / HC, 0, GW - 1); if (press[c] > 0 || cnt[c] > 1.4f || !in_world(x, y)) return;
    const float m = d.mass[k], speed = fabsf(d.vx[k]) + fabsf(d.vy[k]); if (speed > 70) return;
    const int l = firm(x - 1, y), r = firm(x + 1, y);
    if (l || r) { const float runs = m < .3f ? 0 : 55 * (m - .3f); d.vy[k] += (runs - d.vy[k]) * .35f; d.vx[k] += ((l && r ? 0 : l ? -3 : 3) - d.vx[k]) * .35f; }
    else if (m < .5f && speed < 25 && firm(x, y - 1) && !firm(x, y + 1)) d.vx[k] = d.vy[k] = 0; // under a ledge it hangs, until more joins it
}
static void unstick(int k) {
    // The ground settled around it: move to the nearest gap, upwards first.
    int cx = d.x[k], cy = d.y[k];
    for (int r = 1; r < 14; r++) for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
        if (dx > -r && dx < r && dy > -r && dy < r) continue;
        if (!blocked(cx + dx, cy + dy)) { d.x[k] = cx + dx + .5f; d.y[k] = cy + dy + .5f; d.vx[k] = d.vy[k] = 0; return; }
    }
}

static void advect(void) {
    lo_ = H; hi_ = 0; for (int k = 0; k < d.n; k++) { const int y = d.y[k]; if (y < lo_) lo_ = y; if (y > hi_) hi_ = y; }
    for (int c = clampi(lo_ - 30, 0, H) * W, e = clampi(hi_ + 31, 0, H) * W; c < e; c++) shut_[c] = (resting[c] != 0) | ((rock[c] != 0) & (own_tree[c] == 0)) | (body_at[c] != 0) << 1;
    float x0 = W, x1 = 0, y0 = H, y1 = 0;
#define SPAN x0 = fminf(x0, d.x[k]); x1 = fmaxf(x1, d.x[k]); y0 = fminf(y0, d.y[k]); y1 = fmaxf(y1, d.y[k])
    for (int k = 0; k < d.n; k++) {
        if (d.fl[k] & G_HELD) { SPAN; continue; } // goes where the hand does
        d.vy[k] += GRAVITY * DT; if (d.vy[k] < 75) cling(k);
        float sp = sqrtf(d.vx[k] * d.vx[k] + d.vy[k] * d.vy[k]);
        if (sp > VMAX) { d.vx[k] *= VMAX / sp; d.vy[k] *= VMAX / sp; sp = VMAX; }
        if (blocked((int)floorf(d.x[k]), (int)floorf(d.y[k]))) unstick(k);
        { // most drops go less than a pixel, through open water
            const float nx = d.x[k] + d.vx[k] * DT, ny = d.y[k] + d.vy[k] * DT; const int jx = floorf(nx), jy = floorf(ny);
            if (sp * DT < 1 && in_world(jx, jy) && (!shut_[jy * W + jx] || (shut_[jy * W + jx] == 2 && (d.fl[k] & D_IN)))) { d.x[k] = nx; d.y[k] = ny; SPAN; continue; }
        }
        int steps = 1 + (int)(sp * DT);
        float dt = DT / steps;
        for (int s = 0; s < steps; s++) {
            const float was_x = d.x[k], was_y = d.y[k];
            float nx = d.x[k] + d.vx[k] * dt, ny = d.y[k] + d.vy[k] * dt;
            int ix = floorf(d.x[k]), iy = floorf(d.y[k]), jx = floorf(nx), jy = floorf(ny);
            if (blocked(jx, jy)) {
                if (!blocked(jx, iy)) {
                    d.x[k] = nx; d.vy[k] *= -.05f;
                    // On a slope with no water around to hold it, a drop runs downhill.
                    if (jy > iy && press[clampi(iy / HC, 0, GH - 1) * GW + clampi(ix / HC, 0, GW - 1)] < 1) {
                        int l = !blocked(jx - 1, iy) && !blocked(jx - 1, jy), r = !blocked(jx + 1, iy) && !blocked(jx + 1, jy);
                        if (l != r) d.vx[k] += (r - l) * GRAVITY * dt * .5f;
                    }
                }
                else if (!blocked(ix, jy)) { d.y[k] = ny; d.vx[k] *= -.05f; }
                else { d.vx[k] *= -.05f; d.vy[k] *= -.05f; break; }
            } else { d.x[k] = nx; d.y[k] = ny; }
            int c = clampi((int)d.y[k], 0, H - 1) * W + clampi((int)d.x[k], 0, W - 1);
            if ((shut_[c] & 2) && !limb_at(c) && !((d.fl[k] & D_IN) && b[body_at[c] - 1].cup)) {
                int o = body_at[c] - 1; float x = d.x[k], y = d.y[k], bx, by;
                // The walls of tubes and buckets are thin: what comes up against one stays on its own side.
                if (b[o].hung && body_at[clampi((int)was_y, 0, H - 1) * W + clampi((int)was_x, 0, W - 1)] != o + 1) {
                    const float px = x, py = y; float a, q; body_vel(&b[o], was_x, was_y, &a, &q); if (body_push_out(o, &x, &y, .1f, &bx, &by)) { if ((was_x - px) * bx + (was_y - py) * by < 0) { bx = -bx; by = -by; } const float vn = (d.vx[k] - a) * bx + (d.vy[k] - q) * by; if (vn < 0) { d.vx[k] -= vn * bx; d.vy[k] -= vn * by; } }
                    // It slides along if it can.
                    if (body_at[(int)was_y * W + clampi((int)px, 0, W - 1)] != o + 1 && !blocked((int)floorf(px), (int)was_y)) { d.x[k] = px; d.y[k] = was_y; } else if (body_at[clampi((int)py, 0, H - 1) * W + (int)was_x] != o + 1 && !blocked((int)was_x, (int)floorf(py))) { d.x[k] = was_x; d.y[k] = py; } else { d.x[k] = was_x; d.y[k] = was_y; }
                    continue;
                }
                if (body_push_out(o, &x, &y, .1f, &bx, &by) && !blocked((int)floorf(x), (int)floorf(y))) {
                    float u, v; body_vel(&b[o], x, y, &u, &v);
                    d.x[k] = x; d.y[k] = y;
                    float vn = (d.vx[k] - u) * bx + (d.vy[k] - v) * by;
                    if (vn < 0) { d.vx[k] -= vn * bx; d.vy[k] -= vn * by; }
                }
            }
        }
        SPAN;
    }
    where(x0, x1, y0, y1);
}

/* Between drops and grid. Each drop shares what it has among the four cells or faces around it, by how near they are. A cell's sum and its weight lie
 * side by side, so that a pair of neighbours is one sum of four numbers. */
static float gu[GN][2], gv[GN][2], fu[GN][4], fv[GN][4]; // sums and weights; and for the way back: the new speed, the old one, and whether there is any
#define AT(ox, oy) const float gx = clampf(d.x[k] / HC - ox, 0, GW - 1.001f), gy = clampf(d.y[k] / HC - oy, 0, GH - 1.001f); const int i = gx, j = gy, a = j * GW + i; const float x = gx - i, y = gy - j
static inline void give(float (*f)[2], int a, float x, float y, float m, float q) {
    const v128_t w = wasm_f32x4_mul(wasm_f32x4_make(1 - x, 1 - x, x, x), wasm_f32x4_make(m * q, m, m * q, m)); float *p = f[a], *n = f[a + GW];
    wasm_v128_store(p, wasm_f32x4_add(wasm_v128_load(p), wasm_f32x4_mul(w, wasm_f32x4_splat(1 - y)))); wasm_v128_store(n, wasm_f32x4_add(wasm_v128_load(n), wasm_f32x4_mul(w, wasm_f32x4_splat(y))));
}
static void to_grid(void) {
    CLEAR(gu); CLEAR(gv); CLEAR(near_); CLEAR(cnt);
    for (int k = 0; k < d.n; k++) {
        const float m = d.mass[k];
        { AT(0, .5f); give(gu, a, x, y, m, d.vx[k]); }
        { AT(.5f, 0); give(gv, a, x, y, m, d.vy[k]); }
        { AT(.5f, .5f); const float l = m * (1 - x), r = m * x; near_[a] += l * (1 - y); near_[a + 1] += r * (1 - y); near_[a + GW] += l * y; near_[a + GW + 1] += r * y; } // counted smoothly: a drop that crosses into the next cell doesn't make either of them jump, so still water is left alone
        cnt[clampi(d.y[k] / HC, 0, GH - 1) * GW + clampi(d.x[k] / HC, 0, GW - 1)] += m;
    }
    GRID { const float a = gu[c][1], q = gv[c][1]; wu[c] = a; wv[c] = q; pu[c] = liq_u[c] = a > 0 ? gu[c][0] / a : 0; pv[c] = liq_v[c] = q > 0 ? gv[c][0] / q : 0; }
}
static inline float take(float (*f)[4], int a, float x, float y, float v, float keep) {
    const float *p = f[a], *n = f[a + GW];
    const v128_t s = wasm_f32x4_add(wasm_f32x4_mul(wasm_f32x4_add(wasm_f32x4_mul(wasm_v128_load(p), wasm_f32x4_splat(1 - x)), wasm_f32x4_mul(wasm_v128_load(p + 4), wasm_f32x4_splat(x))), wasm_f32x4_splat(1 - y)),
        wasm_f32x4_mul(wasm_f32x4_add(wasm_f32x4_mul(wasm_v128_load(n), wasm_f32x4_splat(1 - x)), wasm_f32x4_mul(wasm_v128_load(n + 4), wasm_f32x4_splat(x))), wasm_f32x4_splat(y)));
    const float w = wasm_f32x4_extract_lane(s, 2); if (w <= 0) return v;
    const float now = wasm_f32x4_extract_lane(s, 0) / w, was = wasm_f32x4_extract_lane(s, 1) / w;
    return (1 - keep) * now + keep * (v + now - was);
}
static void from_grid(void) {
    GRID { const float a = wu[c] > 0, q = wv[c] > 0; fu[c][0] = liq_u[c] * a; fu[c][1] = pu[c] * a; fu[c][2] = a; fv[c][0] = liq_v[c] * q; fv[c][1] = pv[c] * q; fv[c][2] = q; }
    for (int k = 0; k < d.n; k++) {
        // Slow water loses its last ripples sooner; fast water keeps its swirls.
        const float sp = fabsf(d.vx[k]) + fabsf(d.vy[k]), u = d.vx[k], v = d.vy[k];
        { AT(0, .5f); d.vx[k] = take(fu, a, x, y, u, sp > 25 ? .965f : .8f); }
        { AT(.5f, 0); d.vy[k] = take(fv, a, x, y, v, fabsf(d.vx[k]) + fabsf(v) > 25 ? .965f : .8f); }
    }
}

static uint16_t solid_in[GN]; // the solid taking up most of this cell (index + 1), if any
static float share[GN];       // how much of the cell solids take up
static uint16_t whose[GN];    // and whose most of that is
static void walls(void) {
    // Cells mostly taken by ground are walls. Cells taken by solids are not: they're part of the
    // flow, moving as the solid does, so water and solids push on each other in one calculation.
    CLEAR(extra);
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i, p = j * HC * W + i * HC, s = 0;
        const int o[4] = { p, p + 1, p + W, p + W + 1 };
        for (int k = 0; k < 4; k++) if ((rock[o[k]] && !own_tree[o[k]]) || resting[o[k]]) s++;
        wall[c] = s >= 3; open_[c] = 1 - s * .25f; share[c] = 0; whose[c] = 0;
    }
    // How much of each cell a solid fills, worked out from where it really is and not from its
    // pixels, so that lift changes smoothly as it bobs and tilts.
    static float top[GN]; CLEAR(top);
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].tree && !b[i].back) {
        const Body* o = &b[i]; float ex = fabsf(o->c) * o->hw + fabsf(o->s) * o->hh + HC, ey = fabsf(o->s) * o->hw + fabsf(o->c) * o->hh + HC;
        for (int y = clampi((o->y - ey) / HC, 0, GH - 1); y <= clampi((o->y + ey) / HC, 0, GH - 1); y++) for (int x = clampi((o->x - ex) / HC, 0, GW - 1); x <= clampi((o->x + ex) / HC, 0, GW - 1); x++) {
            int c = y * GW + x; if (wall[c]) continue;
            float f = body_cover(o, (x + .5f) * HC, (y + .5f) * HC);
            if (f <= 0) continue;
            share[c] += f; if (f > top[c]) { top[c] = f; whose[c] = i + 1; }
        }
    }
    GRID { if (share[c] > open_[c]) share[c] = open_[c]; open_[c] -= share[c]; solid_in[c] = share[c] >= .5f ? whose[c] : 0; }
    for (int i = 0; i < g.n; i++) if (g.fl[i] & G_AWAKE) extra[clampi(g.y[i] / HC, 0, GH - 1) * GW + clampi(g.x[i] / HC, 0, GW - 1)]++;
}
static void apply_walls(void) {
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i, o; float a, q;
        if (i == 0 || wall[c] || wall[c - 1]) liq_u[c] = 0;
        else if ((o = share[c] > share[c - 1] ? whose[c] : whose[c - 1])) { float f = wu[c] > 0 ? fmaxf(share[c], share[c - 1]) : 1; body_vel(&b[o - 1], i * HC, (j + .5f) * HC, &a, &q); liq_u[c] += (a - liq_u[c]) * f; }
        if (j == 0 || wall[c] || wall[c - GW]) liq_v[c] = 0;
        else if ((o = share[c] > share[c - GW] ? whose[c] : whose[c - GW])) { float f = wv[c] > 0 ? fmaxf(share[c], share[c - GW]) : 1; body_vel(&b[o - 1], (i + .5f) * HC, j * HC, &a, &q); liq_v[c] += (q + GRAVITY * DT - liq_v[c]) * f; }
    }
}
/** What the pressure did to the flow inside a solid, it did to the solid. */
static void push_solids(void) {
    for (int q = 0; q < ncell; q++) {
        int c = cells[q], i = c % GW, j = c / GW; if (!whose[c] || b[whose[c] - 1].cup) continue;
        float l = i > 0 && !wall[c - 1] ? press[c - 1] : press[c], r = i < GW - 1 && !wall[c + 1] ? press[c + 1] : press[c], up = j > 0 && !wall[c - GW] ? press[c - GW] : press[c], dn = j < GH - 1 && !wall[c + GW] ? press[c + GW] : press[c];
        float m = HC * HC * share[c];
        body_impulse(whose[c] - 1, (i + .5f) * HC, (j + .5f) * HC, (l - r) * .5f * m, (up - dn) * .5f * m);
    }
}

/* The pressure that makes the flow in and out of every wet cell add up to rhs. The cells are split like a chessboard: every red one depends only on black
 * ones and the other way round, so four of a colour can be worked out at once (red-black over-relaxation). Each colour is kept by itself, in rows. */
enum { ROW = GW / 2 + 8 };
static float P_[2][(GH + 2) * ROW], K_[2][(GH + 2) * ROW], B_[2][(GH + 2) * ROW];
static const float inv[16] = { 0, 1, 1, .5f, 1, .5f, .5f, 1 / 3.f, 1, .5f, .5f, 1 / 3.f, .5f, 1 / 3.f, 1 / 3.f, .25f };
static int rounds; // how many the last one took
static void pressure(float* p, int iters, int solids) {
    const float om = 1.85f; static short from[GH], to[GH];
    for (int j = J0; j <= J1; j++) {
        int l = GW, r = -1;
        for (int q = 0; q < 2; q++) { const int e = (j + 1) * ROW; memset(P_[q] + e, 0, sizeof(float) * ROW); memset(K_[q] + e, 0, sizeof(float) * ROW); memset(B_[q] + e, 0, sizeof(float) * ROW); }
        for (int i = I0; i <= I1; i++) {
            const int c = j * GW + i; if (!wet[c]) continue;
#define SHUT(n) (wall[n] || (solids && solid_in[n]))
            if (solids && solid_in[c]) continue;
            const int nb = (i > 0 && !SHUT(c - 1)) | (i < GW - 1 && !SHUT(c + 1)) << 1 | (j > 0 && !SHUT(c - GW)) << 2 | (j < GH - 1 && !SHUT(c + GW)) << 3; if (!nb) continue;
            const int q = (i + j) & 1, e = (j + 1) * ROW + 4 + (i >> 1); P_[q][e] = p[c]; K_[q][e] = om * inv[nb]; B_[q][e] = om * inv[nb] * rhs[c]; if (i < l) l = i; r = i;
        }
        from[j] = (l >> 1) & ~3; to[j] = r >> 1;
    }
    for (int q = 0; q < 2; q++) { memset(P_[q] + J0 * ROW, 0, sizeof(float) * ROW); memset(P_[q] + (J1 + 2) * ROW, 0, sizeof(float) * ROW); }
    const v128_t keeps = wasm_f32x4_splat(1 - om), none = wasm_f32x4_splat(0);
    // It stops once there's nothing left to change: calm water needs far fewer rounds than a splash.
    for (rounds = 1; rounds <= iters; rounds++) {
        v128_t most = none;
        for (int q = 0; q < 2; q++) for (int j = J0; j <= J1; j++) {
            const int e = (j + 1) * ROW + 4, side = (j + q) & 1 ? 1 : -1; float* a = P_[q] + e; const float *o = P_[!q] + e, *k_ = K_[q] + e, *b_ = B_[q] + e;
            for (int k = from[j]; k <= to[j]; k += 4) {
                const v128_t was = wasm_v128_load(a + k), s = wasm_f32x4_add(wasm_f32x4_add(wasm_v128_load(o + k), wasm_v128_load(o + k + side)), wasm_f32x4_add(wasm_v128_load(o + k - ROW), wasm_v128_load(o + k + ROW)));
                const v128_t now = wasm_f32x4_pmax(none, wasm_f32x4_add(wasm_f32x4_add(wasm_f32x4_mul(was, keeps), wasm_v128_load(b_ + k)), wasm_f32x4_mul(s, wasm_v128_load(k_ + k)))); // it can push but not pull, so drops can break away
                wasm_v128_store(a + k, now); most = wasm_f32x4_pmax(most, wasm_f32x4_abs(wasm_f32x4_sub(now, was)));
            }
        }
        if (rounds > 7 && !wasm_i32x4_bitmask(wasm_f32x4_gt(most, wasm_f32x4_splat(SETTLED)))) break;
    }
    GRID if (wet[c]) p[c] = P_[(c - j * GW + j) & 1][(j + 1) * ROW + 4 + ((c - j * GW) >> 1)];
}
static void solve(void) {
    for (int q = 0; q < ncell; q++) {
        int c = cells[q], i = c % GW, j = c / GW;
        float r = i < GW - 1 ? liq_u[c + 1] : 0, dn = j < GH - 1 ? liq_v[c + GW] : 0;
        rhs[c] = -(r - liq_u[c] + dn - liq_v[c]);
        // Water that isn't packed full doesn't hold itself up: it closes ranks under its own weight. Without this a layer of scattered drops would lie on every pool.
        const float o = open_[c]; if (o <= .2f) continue;
        // Under something afloat no air can get in, so the water around presses it right up against it.
        const int roof = !wall[c] && j > 0 && j < GH - 1 && (whose[c] || whose[c - GW]) && press[c + GW] > 0;
        if (roof) { const float under = .6f - cnt[c] / (4 * o); if (under > 0) rhs[c] -= under * ROOFED; }
        else if (press[c] > 0) { const float under = 1 - dens[c] / (4 * o) - .10f; if (under > 0) rhs[c] -= under * CLOSES; }
    }
    // Pressure from last step is the starting guess, so deep, still water stays supported.
    pressure(press, ITERS, 0);
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i;
        if (wall[c]) continue;
        if (i > 0 && !wall[c - 1] && (wet[c] || wet[c - 1])) liq_u[c] -= press[c] - press[c - 1];
        if (j > 0 && !wall[c - GW] && (wet[c] || wet[c - GW])) liq_v[c] -= press[c] - press[c - GW];
    }
}

/** How full of liquid each cell is, for the room there is around it. */
static void crowding(void) {
    static float row[GN];
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) { int c = j * GW + i; row[c] = open_[c] * .75f + ((i ? open_[c - 1] : 0) + (i < GW - 1 ? open_[c + 1] : 0)) * .125f; }
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i; float room = row[c] * .75f + ((j ? row[c - GW] : 0) + (j < GH - 1 ? row[c + GW] : 0)) * .125f;
        dens[c] = room > .05f ? (near_[c] + fminf(froth_gas[c], 1.6f)) / room * open_[c] : 0;
    }
}
/** How full of liquid it is around a point, 0 to 1, and how hard it's pressed there: nothing for water that's falling. */
float liquid_full(float x, float y) { return clampf(lerp4(near_, x / HC - .5f, y / HC - .5f) * .25f, 0, 1); }
float liquid_held(float x, float y) { return press[clampi(y / HC, 0, GH - 1) * GW + clampi(x / HC, 0, GW - 1)]; }
/** Where the open surface of a pool is in each column of the grid, or -1. Returns how many have one. */
int liquid_tops(short* top) {
    int n = 0; for (int i = 0; i < GW; i++) top[i] = -1; if (!d.n) return 0;
    for (int j = J0; j < J1 && j < GH - 2; j++) for (int i = I0; i <= I1; i++) {
        const int c = j * GW + i; if (top[i] != -1) continue;
        if (whose[c] && share[c] > .3f && press[c + GW] > 0) top[i] = -2; // something floats on it
        else if (press[c] > 0 && press[c + GW] > press[c] && dens[c] > 1.4f && !wall[c]) { top[i] = j; n++; }
    }
    return n;
}
/** How much liquid touches a point, 0 to 1. */
float liquid_touch(float x, float y) { return d.n ? clampf(lerp4(near_, x / HC - .5f, y / HC - .5f) * .6f - .15f, 0, 1) : 0; }

/** Spreads out cells holding more than fits. Only moves drops: giving them speed for it would
 * add energy from nothing. */
static void spread(void) {
    const int solids = 1;
    static float p[GN], mu[GN], mv[GN]; float most = 0;
    CLEAR(p); CLEAR(mu); CLEAR(mv);
    for (int q = 0; q < ncell; q++) {
        int c = cells[q]; float o = open_[c] > .25f ? open_[c] : .25f, over = (dens[c] + extra[c]) / (4 * o) - 1.f;
        rhs[c] = over > 0 && !solid_in[c] ? (over > 1 ? 1 : over) * HC * (over > .4f ? .3f : .06f) : 0; if (rhs[c] > most) most = rhs[c];
    }
    static int rest; if (most <= 0 || (most < .12f && (rest ^= 1))) return; // when little is wrong, every other time will do
    pressure(p, 24, 1);
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i;
        if (wall[c]) continue;
        if (solid_in[c]) continue;
        if (i > 0 && !SHUT(c - 1)) mu[c] = p[c - 1] - p[c];
        if (j > 0 && !SHUT(c - GW)) mv[c] = p[c - GW] - p[c];
    }
    for (int k = 0; k < d.n; k++) {
        if (d.fl[k] & G_HELD) continue;
        float gx = d.x[k] / HC, gy = d.y[k] / HC, x = d.x[k] + clampf(lerp4(mu, gx, gy - .5f), -.8f, .8f), y = d.y[k] + clampf(lerp4(mv, gx - .5f, gy), -.8f, .8f);
        int ix = (int)floorf(x), iy = (int)floorf(y);
        if (in_world(ix, iy) && (!shut_[iy * W + ix] || (shut_[iy * W + ix] == 2 && limb_at(iy * W + ix)))) { d.x[k] = x; d.y[k] = y; }
    }
}

/* The inside of a tube, exactly: water that has come in at its mouth stays between its two sides and this side of its joint, until it leaves by the mouth. */
static void cups_hold(void) {
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].cup) {
        const Body* o = &b[i]; const float side = o->cup == 1 ? 1 : -1;
        for (int k = 0; k < d.n; k++) {
            const float dx = d.x[k] - o->ox, dy = d.y[k] - o->oy; if (fabsf(dx) > 26 || fabsf(dy) > 26 || (d.fl[k] & G_HELD)) { d.fl[k] &= ~D_IN; continue; }
            float u = (dx * o->c + dy * o->s) * side, v = -dx * o->s + dy * o->c; const int open = u > CUP_LONG - CUP_CUT;
            if (!(d.fl[k] & D_IN)) { if (u > 0 && u < CUP_LONG && fabsf(v) < CUP_HALF) d.fl[k] |= D_IN; continue; }
            if (u > CUP_LONG || (open && v < -CUP_HALF)) { d.fl[k] &= ~D_IN; continue; }
            float bu, bv, nx = 0, ny = 0; if (v > CUP_HALF - .05f) { v = CUP_HALF - .05f; ny = -1; } else if (v < .05f - CUP_HALF && !open) { v = .05f - CUP_HALF; ny = 1; } if (u < .05f) { u = .05f; nx = 1; } if (nx == 0 && ny == 0) continue;
            d.x[k] = o->ox + u * side * o->c - v * o->s; d.y[k] = o->oy + u * side * o->s + v * o->c; body_vel(o, d.x[k], d.y[k], &bu, &bv);
            for (int q = 0; q < 2; q++) { const float ax = q ? -ny * o->s : nx * side * o->c, ay = q ? ny * o->c : nx * side * o->s, vn = (d.vx[k] - bu) * ax + (d.vy[k] - bv) * ay; if (vn < 0) { d.vx[k] -= vn * ax; d.vy[k] -= vn * ay; } }
        }
    }
}
/* What's in a tube has its whole weight on it. The walls are no thicker than a cell of the grid, too thin for the pressure on them to be read there, so it's
 * worked out from the water: whatever kept it from falling freely was the tube, and the tube is pushed as hard the other way. */
enum { MOST_IN = 400 }; static struct { int k, i; float u, v; } in_[MOST_IN]; static int nin;
static void cups_before(float fall) {
    nin = 0; for (int i = 0; i < body_top; i++) if (b[i].used && b[i].cup) {
        const Body* o = &b[i]; for (int k = 0; k < d.n && nin < MOST_IN; k++) {
            const float dx = d.x[k] - o->x, dy = d.y[k] - o->y; if (fabsf(dx) > 22 || fabsf(dy) > 22 || (d.fl[k] & G_HELD)) continue;
            const float lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c; if (fabsf(lx) > o->hw || fabsf(ly) > o->hh) continue;
            in_[nin].k = k; in_[nin].i = i; in_[nin].u = d.vx[k]; in_[nin++].v = d.vy[k] + fall;
        }
    }
}
static void cups_after(void) { for (int q = 0; q < nin; q++) { const int k = in_[q].k; if (k < d.n) body_impulse(in_[q].i, d.x[k], d.y[k], d.mass[k] * (in_[q].u - d.vx[k]), d.mass[k] * (in_[q].v - d.vy[k])); } }
void liquid_step(void) {
    liquid_ticks++;
    if (!d.n) { at_[1] = -1; memset(press, 0, sizeof press); memset(liq_fill, 0, sizeof liq_fill); memset(cnt, 0, sizeof cnt); memset(near_, 0, sizeof near_); return; }
    cups_before(GRAVITY * DT);
    advect();
    cups_hold();
    cups_after();
    separate(); // drops that meet become one, so the list is new after this
    cups_hold(); cups_before(0);
    walls();
    to_grid();
    ncell = 0;
    GRID { wet[c] = (cnt[c] > 0 || (solid_in[c] && liq_fill[c] > .15f)) && !wall[c]; if (wet[c]) cells[ncell++] = c; else press[c] = 0; }
    // Pushes from grains, solids and the hand since the last step.
    GRID if (liq_fx[c] != 0 || liq_fy[c] != 0) {
        float x = clampf(liq_fx[c], -60, 60) * .5f, y = clampf(liq_fy[c], -60, 60) * .5f; int i = c % GW;
        liq_u[c] += x; if (i < GW - 1) liq_u[c + 1] += x; liq_v[c] += y; if (j < GH - 1) liq_v[c + GW] += y;
    }
    memset(liq_fx, 0, sizeof liq_fx); memset(liq_fy, 0, sizeof liq_fy);
    // A body of water rubs against itself and its bed, so waves die down. Falling water doesn't.
    GRID if (press[c] > 0) { const float q = 1 - (.5f + 2 * clampf(1 - (fabsf(liq_u[c]) + fabsf(liq_v[c])) / 12, 0, 1)) * DT; liq_u[c] *= q; liq_v[c] *= q; }
    apply_walls();
    solve();
    push_solids();
    from_grid();
    cups_hold(); cups_after();
    // How full each cell is. Inside solids and ground it's taken from what's around them, so
    // a floating log knows how deep it sits.
    GRID { float f = cnt[c] / (4 * (open_[c] > .25f ? open_[c] : .25f)); liq_fill[c] = wall[c] || solid_in[c] ? -1 : f > 1 ? 1 : f; }
    for (int q = 0; q < 4; q++) {
        static float was[GN]; memcpy(was + J0 * GW, liq_fill + J0 * GW, sizeof(float) * GW * (J1 - J0 + 1));
        for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
            int c = j * GW + i; if (!(wall[c] || solid_in[c]) || (q > 1 && !solid_in[c])) continue;
            float t = 0, n = 0;
            if (i > 0 && was[c - 1] >= 0) { t += was[c - 1]; n++; } if (i < GW - 1 && was[c + 1] >= 0) { t += was[c + 1]; n++; }
            if (j > 0 && was[c - GW] >= 0) { t += was[c - GW]; n++; } if (j < GH - 1 && was[c + GW] >= 0) { t += was[c + GW]; n++; }
            if (n > 0) liq_fill[c] = t / n;
        }
    }
    GRID if (liq_fill[c] < 0) liq_fill[c] = 0;
    crowding();
    spread();
    // Fast water loosens resting grains it runs over.
    for (int q = 0; q < ncell; q++) {
        int c = cells[q]; float s = fabsf(liq_u[c]) + .5f * fabsf(liq_v[c]);
        if (s > 45 && (rnd() & 31) < (uint32_t)(s * .06f)) grains_wake_near((c % GW + .5f) * HC, (c / GW + 1.2f) * HC, 1.4f);
    }
}
