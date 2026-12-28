// Soaking: where water goes when it isn't a drop. Ground holds it in its pores and passes it on;
// fast water picks up fine soil and lays it down where it slows; the air takes up moisture and
// gives it back. Every bit of it moves from one place to another and is never made or lost.
#include "zen.h"
#define EVERY 2
enum { AIR = 250 };   // how much the air can hold, px of water
double vapour;
static int tick;

static inline int open_at(int x, int y) { return in_world(x, y) && g_head[y * W + x] < 0 && !rock[y * W + x] && !body_at[y * W + x]; }
/** What stays in the pores when the rest has drained away. */
static inline float keeps(int m) { return .12f + .28f * (1 - mat[m][P_SEEP]); }

void soak_start(int level) {
    tick = 0; vapour = AIR * .4; poured[water] += vapour;
    // Ground below open water is already full, and wicks some of it up; the rest is as it drains.
    for (int i = 0; i < g.n; i++) {
        int m = g.mat[i]; float above = level - g.y[i], fringe = 5 + 14 * (1 - mat[m][P_SEEP]);
        float s = level >= H ? keeps(m) * .4f : above <= 0 ? 1 : fmaxf(keeps(m), .9f * (1 - above / fringe));
        g.wet[i] = s * mat[m][P_PORES]; g.seen[i] = s; poured[water] += g.wet[i];
    }
}

/** Water passes from pore to pore: down by its weight, and any way from wetter to drier, because
 * fine pores pull it in (Darcy's law, with less and less let through as the pores empty). */
static void pass(int i, int j, int down) {
    float a = grain_full(i), q = grain_full(j), wetter = a > q ? a : q; if (wetter < .02f) return;
    const float *A = mat[g.mat[i]], *B = mat[g.mat[j]];
    float lets = fminf(A[P_SEEP], B[P_SEEP]), pores = fminf(A[P_PORES], B[P_PORES]); if (pores <= 0) return;
    float flow = (a - q) * wetter * (.12f + .5f * lets);
    if (down) { float loose = a - keeps(g.mat[i]); if (loose > 0) flow += .3f * lets * loose; }
    flow *= pores;
    if (flow > 0) flow = fminf(flow, fminf(g.wet[i] * .4f, fmaxf(B[P_PORES] - g.wet[j], 0) * .5f)); else flow = -fminf(-flow, fminf(g.wet[j] * .4f, fmaxf(A[P_PORES] - g.wet[i], 0) * .5f));
    g.wet[i] -= flow; g.wet[j] += flow;
}

static void ground(void) {
    const float moist = vapour / AIR;
    // Forwards, then backwards, so that water has no favourite direction.
    for (int n = 0; n < 2 * g.n; n++) {
        int i = n < g.n ? n : 2 * g.n - 1 - n, c = g.cell[i], x = c % W, y = c / W, m = g.mat[i], j; const float pores = mat[m][P_PORES]; if (pores <= 0) continue;
        if (y < H - 1 && (j = g_head[c + W]) >= 0) pass(i, j, 1);
        if (x < W - 1 && (j = g_head[c + 1]) >= 0) pass(i, j, 0);
        if (n < g.n) continue;
        // The rest is only for grains at a surface.
        int up = open_at(x, y - 1), dn = open_at(x, y + 1), l = open_at(x - 1, y), r = open_at(x + 1, y); if (!(up | dn | l | r)) continue;
        float s = g.wet[i] / pores;
        // Full pores drip out into the open: downwards if they can, else out of the side.
        if (s > .93f && (dn | l | r) && !(g.fl[i] & G_HELD)) {
            int side = dn ? 0 : l && r ? ((rnd() & 1) ? 1 : -1) : l ? -1 : 1, ox = x + side, oy = dn ? y + 1 : y;
            float out = g.wet[i] - pores * .6f;
            if (liquid_touch(ox + .5f, oy + .5f) < .15f && (rnd() & 7) == 0) { int k = drop_new(ox + .5f, oy + .5f, water); if (k >= 0) { d.mass[k] = out; g.wet[i] -= out; d.vx[k] = side * 6; } }
        }
        // Drying, or taking up dew when the air is the damper of the two.
        if (liquid_touch(x + .5f, y - .5f) < .1f) {
            float t = (fminf(1, s * 2) - moist) * .0004f;
            t = t > 0 ? fminf(t, g.wet[i]) : -fminf(fminf(-t, vapour), fmaxf(pores - g.wet[i], 0));
            g.wet[i] -= t; vapour += t;
        }
        // Wetter or drier ground may no longer stand as it did.
        s = g.wet[i] / pores;
        if (resting[c] && fabsf(s - g.seen[i]) > .12f) { g.seen[i] = s; grain_wake(i); }
    }
}

static void drops(void) {
    for (int k = d.n - 1; k >= 0; k--) {
        if (d.fl[k] & G_HELD || d.mat[k] != water) continue;
        int x = clampi(d.x[k], 0, W - 1), y = clampi(d.y[k], 0, H - 1), last = -1;
        static const int nx[5] = { 0, 0, -1, 1, 0 }, ny[5] = { 0, 1, 0, 0, -1 };
        for (int q = 0; q < 5; q++) {
            int xx = x + nx[q], yy = y + ny[q], i; if (!in_world(xx, yy) || (i = g_head[yy * W + xx]) < 0) continue;
            const float* m = mat[g.mat[i]]; float room = m[P_PORES] - g.wet[i]; if (room <= 1e-5f) continue;
            float t = fminf(fminf(room * .25f, .06f) * (.15f + m[P_SEEP]), d.mass[k]);
            d.mass[k] -= t; g.wet[i] += t; last = i;
        }
        // The last trace goes in whole, with whatever it carried.
        if (last >= 0 && d.mass[k] < .03f) { g.wet[last] += d.mass[k]; g.silt[last] += d.silt[k]; drop_drop(k); continue; }
        // Open water dries from its surface.
        if ((k & 7) == (tick & 7) && liquid_touch(d.x[k], d.y[k] - 2.5f) < .05f) {
            float t = fminf((1 - vapour / AIR) * .004f, d.mass[k] * .5f); if (t > 0) { d.mass[k] -= t; vapour += t; }
        }
        // Fine soil that has gathered at the bottom of still water is ground again.
        if (d.silt[k] >= 1 && fabsf(d.vx[k]) + fabsf(d.vy[k]) < 40 && (y == H - 1 || !open_at(x, y + 1)) && open_at(x, y)) {
            int i = grain_new(x, y, soil); if (i >= 0) d.silt[k] -= 1;
        }
    }
}

/** Fast water takes loose soil apart and carries it as cloudiness. */
static void cloud(void) {
    for (int k = awake_grains; k > 0; k--) {
        int i = rnd() % (g.n ? g.n : 1); if (!g.n || !(g.fl[i] & G_AWAKE) || (g.fl[i] & G_HELD) || g.mat[i] != soil) continue;
        float u, v, f; liquid_sample(g.x[i], g.y[i], &u, &v, &f); if (f < .4f) continue;
        float rub = fabsf(u - g.vx[i]) + fabsf(v - g.vy[i]); if (rub < 20 || rndf() > rub * .0025f) continue;
        int near_[40], n = drops_near(g.x[i], g.y[i], 3, near_, 40), ok = 0; float load = 1 + g.silt[i];
        for (int q = 0; q < n; q++) if (d.silt[near_[q]] < .3f && !(d.fl[near_[q]] & G_HELD)) near_[ok++] = near_[q];
        if (ok < 8) continue;
        for (int q = 0; q < ok; q++) d.silt[near_[q]] += load / ok;
        d.mass[near_[0]] += g.wet[i]; // the water it held is water again
        grain_drop(i);
    }
}

void soak_step(void) {
    if (++tick % EVERY) return;
    ground(); drops(); cloud();
}

/** For tests: how full the ground's pores are at a pixel, or -1 where there is none; how much soil the water carries. */
EXPORT float ground_full(int x, int y) { int i = in_world(x, y) ? g_head[y * W + x] : -1; return i < 0 ? -1 : grain_full(i); }
EXPORT float cloudiness(void) { double t = 0; for (int k = 0; k < d.n; k++) t += d.silt[k]; return t; }
EXPORT float air_moisture(void) { return vapour / AIR; }
