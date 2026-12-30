// Liquid: drops carry the matter and its momentum; a pressure grid keeps them from being
// squeezed (FLIP). Levelling, waves, jets and swirls all come out of that pressure.
#include "zen.h"
enum { ITERS = 45 };
#define SETTLED .012f // px a second
#define VMAX 420.f
#define HOLDS_ON 60.f // px/s2 for each px apart
#define ROOFED 12.f // the same, for a cell under something afloat
#define CLOSES 5.f // px a second, for a cell with nothing in it

Drops d;
static inline int blocked(int x, int y) { if (!in_world(x, y)) return 1; const int c = y * W + x; return resting[c] || (rock[c] && !own_tree[c]); }
float liq_u[GN], liq_v[GN], liq_fill[GN], liq_fx[GN], liq_fy[GN];
static float pu[GN], pv[GN], wu[GN], wv[GN], cnt[GN], extra[GN], open_[GN], press[GN], rhs[GN];
static uint8_t wall[GN], wet[GN];
static int cells[GN], ncell;
static uint8_t open_sides[GN]; // which neighbours aren't walls: left, right, up, down
static const float inv[16] = { 0, 1, 1, .5f, 1, .5f, .5f, 1 / 3.f, 1, .5f, .5f, 1 / 3.f, .5f, 1 / 3.f, 1 / 3.f, .25f };
static int first[CELLS + 1], ids[MAX_DROPS], top_ = 0, foot = 0; // only the rows from top_ to foot hold any, and only they are kept up to date
/* Only the part of the grid that has liquid, or had some a moment ago, is worked on. */
static int J0, J1 = -1, I0, I1 = -1, at_[4] = { 0, -1, 0, -1 };
static void where(void) {
    float x0 = W, x1 = 0, y0 = H, y1 = 0;
    for (int k = 0; k < d.n; k++) { x0 = fminf(x0, d.x[k]); x1 = fmaxf(x1, d.x[k]); y0 = fminf(y0, d.y[k]); y1 = fmaxf(y1, d.y[k]); }
    int now[4] = { clampi(y0 / HC - 4, 0, GH - 1), clampi(y1 / HC + 4, 0, GH - 1), clampi(x0 / HC - 4, 0, GW - 1), clampi(x1 / HC + 4, 0, GW - 1) }, was = at_[1] >= 0;
    J0 = was && at_[0] < now[0] ? at_[0] : now[0]; J1 = was && at_[1] > now[1] ? at_[1] : now[1]; I0 = was && at_[2] < now[2] ? at_[2] : now[2]; I1 = was && at_[3] > now[3] ? at_[3] : now[3]; memcpy(at_, now, sizeof now);
}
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

/** Fine soil in the water: it spreads between drops that move, and sinks through ones that don't. How fast a speck sinks goes with its
 * size squared (Stokes), so the coarse part of a cloud is gone in seconds, and what's left of it, the finest, hangs on: the thinner, the slower. */
static inline void mix(int k, int o, float dy, float times) {
    float a = d.silt[k], q = d.silt[o]; if (a + q < 1e-4f) return;
    float fast = clampf((fabsf(d.vx[k]) + fabsf(d.vy[k]) + fabsf(d.vx[o]) + fabsf(d.vy[o])) * .012f, .02f, 1), t = (a - q) * .06f * fast;
    int low = dy > 0; float from = low ? a : q, room = 1.3f - (low ? q : a);
    float sink = fabsf(dy) > .3f && room > 0 ? fminf(from * (.0035f + .045f * fminf(from * 2.5f, 1)) * (1 - fast), room) : 0;
    t = (t + (low ? sink : -sink)) * times;
    d.silt[k] = a - t; d.silt[o] = q + t;
}
/** Drops around a point, as they stood when they were last sorted. */
int drops_near(float x, float y, int r, int* out, int most) {
    int n = 0, cx = x, cy = y;
    for (int j = clampi(cy - r, top_, H - 1); j <= clampi(cy + r, 0, foot - 1); j++) for (int m = first[j * W + clampi(cx - r, 0, W - 1)], e = first[j * W + clampi(cx + r, 0, W - 1) + 1]; m < e && n < most; m++) if (ids[m] < d.n) out[n++] = ids[m];
    return n;
}

static void separate(void) {
    // Keeps drops from bunching up inside a cell.
    int joined = 0;
    top_ = H; foot = 0; for (int k = 0; k < d.n; k++) { const int y = clampi((int)d.y[k], 0, H - 1); if (y < top_) top_ = y; if (y >= foot) foot = y + 1; }
    memset(first + top_ * W, 0, sizeof(int) * ((foot - top_) * W + 1));
#define CELL(k) (clampi((int)d.y[k], 0, H - 1) * W + clampi((int)d.x[k], 0, W - 1))
    for (int k = 0; k < d.n; k++) first[CELL(k)]++;
    int acc = 0; for (int i = top_ * W; i < foot * W; i++) { acc += first[i]; first[i] = acc; } first[foot * W] = acc;
    for (int k = 0; k < d.n; k++) ids[--first[CELL(k)]] = k;
#define LC(k) (clampi(d.y[k] / HC, 0, GH - 1) * GW + clampi(d.x[k] / HC, 0, GW - 1))
    static int turn; turn ^= 1;
    for (int k = 0; k < d.n; k++) {
        const float fast = fabsf(d.vx[k]) + fabsf(d.vy[k]); if (fast < 6 && ((k ^ turn) & 1)) continue; // calm drops need it only every other time
        const int loose = fast > 20 && press[LC(k)] <= 0;
        int cx = clampi((int)d.x[k], 0, W - 1), cy = clampi((int)d.y[k], 0, H - 1), a = cx ? cx - 1 : 0, z = cx < W - 1 ? cx + 1 : cx;
        for (int j = cy > top_ ? cy - 1 : cy; j <= (cy < foot - 1 ? cy + 1 : cy); j++) for (int m = first[j * W + a], e = first[j * W + z + 1]; m < e; m++) {
            int o = ids[m]; if (o <= k) continue;
            float dx = d.x[o] - d.x[k], dy = d.y[o] - d.y[k], d2 = dx * dx + dy * dy, both = d.mass[k] + d.mass[o];
            // Part-used drops take up less room, and join into whole ones.
            float md = both >= 2 ? .92f : .46f * (sqrtf(d.mass[k]) + sqrtf(d.mass[o]));
            if (d2 < 1.7f && d.silt[k] + d.silt[o] > 1e-4f && d.mass[k] > 0 && d.mass[o] > 0) mix(k, o, dy, fast < 6 ? 2 : 1);
            if (d2 < 1 && both <= 1 && d.mass[k] > 0 && d.mass[o] > 0 && d.mat[k] == d.mat[o] && !((d.fl[k] | d.fl[o]) & G_HELD)) {
                float a = d.mass[o] / both;
                if (a > .5f) { d.x[k] = d.x[o]; d.y[k] = d.y[o]; }
                d.vx[k] += (d.vx[o] - d.vx[k]) * a; d.vy[k] += (d.vy[o] - d.vy[k]) * a;
                d.mass[k] = both; d.silt[k] += d.silt[o]; d.mass[o] = d.silt[o] = 0; joined = 1;
                continue;
            }
            if (d2 >= md * md || d.mass[k] <= 0 || d.mass[o] <= 0) {
                // Falling water holds together: neighbours pull on each other a little and take on each other's speed. That's surface tension, and it keeps a stream in one piece until it's fast and thin.
                if (loose && d2 < 3.2f && d.mass[k] > 0 && d.mass[o] > 0 && press[LC(o)] <= 0 && !((d.fl[k] | d.fl[o]) & G_HELD)) {
                    const float pull = HOLDS_ON * DT, du = (d.vx[o] - d.vx[k]) * .06f + dx * pull, dv = (d.vy[o] - d.vy[k]) * .03f; const float mk = 2 * d.mass[o] / both, mo = 2 * d.mass[k] / both; d.vx[k] += du * mk; d.vx[o] -= du * mo; d.vy[k] += dv * mk; d.vy[o] -= dv * mo;
                }
                continue;
            }
            if (d2 < 1e-8f) { dx = .01f; dy = (k & 1) ? .01f : -.01f; d2 = 2e-4f; }
            float l = sqrtf(d2), f = .4f * (md - l) / l; dx *= f; dy *= f;
            float ax = d.x[k] - dx, ay = d.y[k] - dy, bx = d.x[o] + dx, by = d.y[o] + dy;
            if (!(d.fl[k] & G_HELD) && !blocked((int)floorf(ax), (int)floorf(ay))) { d.x[k] = ax; d.y[k] = ay; }
            if (!(d.fl[o] & G_HELD) && !blocked((int)floorf(bx), (int)floorf(by))) { d.x[o] = bx; d.y[o] = by; }
        }
    }
    if (joined) for (int k = d.n - 1; k >= 0; k--) if (d.mass[k] <= 0) drop_drop(k);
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
    for (int k = 0; k < d.n; k++) {
        if (d.fl[k] & G_HELD) continue; // goes where the hand does
        d.vy[k] += GRAVITY * DT;
        float sp = sqrtf(d.vx[k] * d.vx[k] + d.vy[k] * d.vy[k]);
        if (sp > VMAX) { d.vx[k] *= VMAX / sp; d.vy[k] *= VMAX / sp; sp = VMAX; }
        if (blocked((int)floorf(d.x[k]), (int)floorf(d.y[k]))) unstick(k);
        int steps = 1 + (int)(sp * DT);
        float dt = DT / steps;
        for (int s = 0; s < steps; s++) {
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
            if (body_at[c] && !limb_at(c)) {
                int o = body_at[c] - 1; float x = d.x[k], y = d.y[k], bx, by;
                if (body_push_out(o, &x, &y, .1f, &bx, &by) && !blocked((int)floorf(x), (int)floorf(y))) {
                    float u, v; body_vel(&b[o], x, y, &u, &v);
                    d.x[k] = x; d.y[k] = y;
                    float vn = (d.vx[k] - u) * bx + (d.vy[k] - v) * by;
                    if (vn < 0) { d.vx[k] -= vn * bx; d.vy[k] -= vn * by; }
                }
            }
        }
    }
}

static void to_grid(const float* q, float* f, float* w, float ox, float oy) {
    for (int k = 0; k < d.n; k++) {
        float gx = clampf(d.x[k] / HC - ox, 0, GW - 1.001f), gy = clampf(d.y[k] / HC - oy, 0, GH - 1.001f);
        int i = gx, j = gy, a = j * GW + i; float fx = gx - i, fy = gy - j, p = q[k], m = d.mass[k];
        float w0 = m * (1 - fx) * (1 - fy), w1 = m * fx * (1 - fy), w2 = m * (1 - fx) * fy, w3 = m * fx * fy;
        f[a] += p * w0; f[a + 1] += p * w1; f[a + GW] += p * w2; f[a + GW + 1] += p * w3;
        w[a] += w0; w[a + 1] += w1; w[a + GW] += w2; w[a + GW + 1] += w3;
    }
}
static void from_grid(float* q, const float* f, const float* old, const float* w, float ox, float oy) {
    for (int k = 0; k < d.n; k++) {
        float gx = clampf(d.x[k] / HC - ox, 0, GW - 1.001f), gy = clampf(d.y[k] / HC - oy, 0, GH - 1.001f);
        int i = gx, j = gy, a = j * GW + i; float fx = gx - i, fy = gy - j;
        float w0 = w[a] > 0 ? (1 - fx) * (1 - fy) : 0, w1 = w[a + 1] > 0 ? fx * (1 - fy) : 0, w2 = w[a + GW] > 0 ? (1 - fx) * fy : 0, w3 = w[a + GW + 1] > 0 ? fx * fy : 0, s = w0 + w1 + w2 + w3;
        if (s <= 0) continue;
        float n = (f[a] * w0 + f[a + 1] * w1 + f[a + GW] * w2 + f[a + GW + 1] * w3) / s, o = (old[a] * w0 + old[a + 1] * w1 + old[a + GW] * w2 + old[a + GW + 1] * w3) / s;
        // Slow water loses its last ripples sooner; fast water keeps its swirls.
        float keep = fabsf(d.vx[k]) + fabsf(d.vy[k]) > 25 ? .965f : .8f;
        q[k] = (1 - keep) * n + keep * (q[k] + n - o);
    }
}

static uint16_t solid_in[GN]; // the solid taking up most of this cell (index + 1), if any
static float share[GN];       // how much of the cell solids take up
static uint16_t whose[GN];    // and whose most of that is
static void walls(void) {
    // Cells mostly taken by ground are walls. Cells taken by solids are not: they're part of the
    // flow, moving as the solid does, so water and solids push on each other in one calculation.
    memset(extra, 0, sizeof extra);
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i, p = j * HC * W + i * HC, s = 0;
        const int o[4] = { p, p + 1, p + W, p + W + 1 };
        for (int k = 0; k < 4; k++) if ((rock[o[k]] && !own_tree[o[k]]) || resting[o[k]]) s++;
        wall[c] = s >= 3; open_[c] = 1 - s * .25f; share[c] = 0; whose[c] = 0;
    }
    // How much of each cell a solid fills, worked out from where it really is and not from its
    // pixels, so that lift changes smoothly as it bobs and tilts.
    static float top[GN]; memset(top, 0, sizeof top);
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].tree) {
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
        int c = cells[q], i = c % GW, j = c / GW; if (!whose[c]) continue;
        float l = i > 0 && !wall[c - 1] ? press[c - 1] : press[c], r = i < GW - 1 && !wall[c + 1] ? press[c + 1] : press[c], up = j > 0 && !wall[c - GW] ? press[c - GW] : press[c], dn = j < GH - 1 && !wall[c + GW] ? press[c + GW] : press[c];
        float m = HC * HC * share[c];
        body_impulse(whose[c] - 1, (i + .5f) * HC, (j + .5f) * HC, (l - r) * .5f * m, (up - dn) * .5f * m);
    }
}

/** Solves for the pressure that makes the flow in and out of every wet cell add up to rhs. */
static void pressure(float* p, int iters) {
    const float om = 1.85f;
    // It stops once there's nothing left to change: calm water needs far fewer rounds than a splash.
    for (int it = 0; it < iters; it++) {
        float most = 0;
        for (int z = 0; z < ncell; z++) {
            int c = cells[it & 1 ? ncell - 1 - z : z]; const uint8_t nb = open_sides[c]; float s = 0;
            if (nb & 1) s += p[c - 1];
            if (nb & 2) s += p[c + 1];
            if (nb & 4) s += p[c - GW];
            if (nb & 8) s += p[c + GW];
            if (!nb) { p[c] = 0; continue; }
            float q = p[c] + om * ((s + rhs[c]) * inv[nb] - p[c]);
            if (q < 0) q = 0; // it can push but not pull, so drops can break away
            const float e = fabsf(q - p[c]); if (e > most) most = e; p[c] = q;
        }
        if (it > 7 && most < SETTLED) return;
    }
}
static void sides(int solids) {
    for (int q = 0; q < ncell; q++) {
        int c = cells[q], i = c % GW, j = c / GW;
#define SHUT(n) (wall[n] || (solids && solid_in[n]))
        open_sides[c] = (i > 0 && !SHUT(c - 1)) | (i < GW - 1 && !SHUT(c + 1)) << 1 | (j > 0 && !SHUT(c - GW)) << 2 | (j < GH - 1 && !SHUT(c + GW)) << 3;
    }
}
static float near_[GN], dens[GN];
static void solve(void) {
    sides(0);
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
    pressure(press, ITERS);
    for (int j = J0; j <= J1; j++) for (int i = I0; i <= I1; i++) {
        int c = j * GW + i;
        if (wall[c]) continue;
        if (i > 0 && !wall[c - 1] && (wet[c] || wet[c - 1])) liq_u[c] -= press[c] - press[c - 1];
        if (j > 0 && !wall[c - GW] && (wet[c] || wet[c - GW])) liq_v[c] -= press[c] - press[c - GW];
    }
}

/** How much liquid is about, counted smoothly: a drop that crosses into the next cell doesn't
 * make either of them jump, so still water is left alone. */
static void crowding(void) {
    memset(near_, 0, sizeof near_);
    for (int k = 0; k < d.n; k++) {
        float gx = clampf(d.x[k] / HC - .5f, 0, GW - 1.001f), gy = clampf(d.y[k] / HC - .5f, 0, GH - 1.001f), m = d.mass[k]; int i = gx, j = gy, c = j * GW + i; float x = gx - i, y = gy - j;
        near_[c] += m * (1 - x) * (1 - y); near_[c + 1] += m * x * (1 - y); near_[c + GW] += m * (1 - x) * y; near_[c + GW + 1] += m * x * y;
    }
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
/** How much liquid touches a point, 0 to 1. */
float liquid_touch(float x, float y) { return d.n ? clampf(lerp4(near_, x / HC - .5f, y / HC - .5f) * .6f - .15f, 0, 1) : 0; }

/** Spreads out cells holding more than fits. Only moves drops: giving them speed for it would
 * add energy from nothing. */
static void spread(void) {
    const int solids = 1;
    static float p[GN], mu[GN], mv[GN]; float most = 0;
    memset(p, 0, sizeof p); memset(mu, 0, sizeof mu); memset(mv, 0, sizeof mv);
    for (int q = 0; q < ncell; q++) {
        int c = cells[q]; float o = open_[c] > .25f ? open_[c] : .25f, over = (dens[c] + extra[c]) / (4 * o) - 1.f;
        rhs[c] = over > 0 && !solid_in[c] ? (over > 1 ? 1 : over) * HC * (over > .4f ? .3f : .15f) : 0; if (rhs[c] > most) most = rhs[c];
    }
    static int rest; if (most <= 0 || (most < .12f && (rest ^= 1))) return; // when little is wrong, every other time will do
    sides(1);
    pressure(p, 24);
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
        if (!blocked(ix, iy) && (!body_at[iy * W + ix] || limb_at(iy * W + ix))) { d.x[k] = x; d.y[k] = y; }
    }
}

void liquid_step(void) {
    liquid_ticks++;
    if (!d.n) { at_[1] = -1; memset(press, 0, sizeof press); memset(liq_fill, 0, sizeof liq_fill); memset(cnt, 0, sizeof cnt); return; }
    advect();
    where();
    separate();
    walls();
    memset(liq_u, 0, sizeof liq_u); memset(liq_v, 0, sizeof liq_v); memset(wu, 0, sizeof wu); memset(wv, 0, sizeof wv); memset(cnt, 0, sizeof cnt);
    for (int k = 0; k < d.n; k++) cnt[clampi(d.y[k] / HC, 0, GH - 1) * GW + clampi(d.x[k] / HC, 0, GW - 1)] += d.mass[k];
    ncell = 0;
    GRID { wet[c] = (cnt[c] > 0 || (solid_in[c] && liq_fill[c] > .15f)) && !wall[c]; if (wet[c]) cells[ncell++] = c; else press[c] = 0; }
    to_grid(d.vx, liq_u, wu, 0, .5f); to_grid(d.vy, liq_v, wv, .5f, 0);
    GRID { if (wu[c] > 0) liq_u[c] /= wu[c]; if (wv[c] > 0) liq_v[c] /= wv[c]; }
    memcpy(pu, liq_u, sizeof pu); memcpy(pv, liq_v, sizeof pv);
    // Pushes from grains, solids and the hand since the last step.
    GRID if (liq_fx[c] != 0 || liq_fy[c] != 0) {
        float x = clampf(liq_fx[c], -60, 60) * .5f, y = clampf(liq_fy[c], -60, 60) * .5f; int i = c % GW;
        liq_u[c] += x; if (i < GW - 1) liq_u[c + 1] += x; liq_v[c] += y; if (j < GH - 1) liq_v[c + GW] += y;
    }
    memset(liq_fx, 0, sizeof liq_fx); memset(liq_fy, 0, sizeof liq_fy);
    // A body of water rubs against itself and its bed, so waves die down. Falling water doesn't.
    GRID if (press[c] > 0) { liq_u[c] *= 1 - .5f * DT; liq_v[c] *= 1 - .5f * DT; }
    apply_walls();
    solve();
    push_solids();
    from_grid(d.vx, liq_u, pu, wu, 0, .5f); from_grid(d.vy, liq_v, pv, wv, .5f, 0);
    // How full each cell is. Inside solids and ground it's taken from what's around them, so
    // a floating log knows how deep it sits.
    GRID { float f = cnt[c] / (4 * (open_[c] > .25f ? open_[c] : .25f)); liq_fill[c] = wall[c] || solid_in[c] ? -1 : f > 1 ? 1 : f; }
    for (int q = 0; q < 4; q++) {
        static float was[GN]; memcpy(was, liq_fill, sizeof was);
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
