// Soaking: where water goes when it isn't a drop. Ground holds it in its pores and passes it on;
// fast water picks up fine soil and lays it down where it slows; the air takes up moisture and
// gives it back. Every bit of it moves from one place to another and is never made or lost.
#include "zen.h"
#define EVERY 2
static int tick;

static inline int open_at(int x, int y) { return in_world(x, y) && g_head[y * W + x] < 0 && !rock[y * W + x] && !body_at[y * W + x]; }
/* How water moves through ground: Richards' equation, with the soil curves of van Genuchten and
 * Mualem and measured numbers for each material. Fine pores pull water in from every side, and hold on
 * to what's left when the rest has drained; how much gets through falls steeply as they empty,
 * which is why a wet patch has an edge you can watch moving down.
 * One second here is sixteen hours there, for every kind of ground alike. */
enum { BINS = 256 };
static const float HOURS = 16, CM = 10; // hours in a second, and centimetres in a pixel
static float K_[MAX_MATS][BINS + 1], pull_[MAX_MATS][BINS + 1]; // px a second: let through by its weight, and drawn by the pores
static inline float look(const float* t, float s) { s = clampf(s, 0, 1) * BINS; int k = (int)s; return k >= BINS ? t[BINS] : t[k] + (t[k + 1] - t[k]) * (s - k); }
/** How hard its pores pull, in px of water, and how full they are at a given pull. */
static float suction(int m, float s) { const float n = mat[m][P_EVEN], q = 1 - 1 / n; return powf(powf(clampf(s, .01f, 1), -1 / q) - 1, 1 / n) / (mat[m][P_AIR_ENTRY] * CM); }
static float drained[MAX_MATS]; // how full its pores are once it has drained
static float holds(int m, float pull) { const float n = mat[m][P_EVEN]; return powf(1 + powf(pull * mat[m][P_AIR_ENTRY] * CM, n), 1 / n - 1); }
static void curves(void) {
    for (int m = 1; m < MAX_MATS; m++) if (mat[m][P_PORES] > 0) {
        const float q = 1 - 1 / mat[m][P_EVEN], most = mat[m][P_FLOW] * HOURS / CM; float before = 0;
        for (int k = 0; k <= BINS; k++) {
            float s = (float)k / BINS, e = 1 - powf(1 - powf(s, 1 / q), q), here = k ? suction(m, s) : 0; K_[m][k] = most * sqrtf(s) * e * e;
            pull_[m][k] = k > 1 ? pull_[m][k - 1] + (K_[m][k] + K_[m][k - 1]) * .5f * (before - here) : 0; before = here;
        }
    }
}

float soak_in(int x, float px) {
    for (int y = 0; y < H; y++) { const int c = y * W + x, i = g_head[c]; if (body_at[c] || (rock[c] && !own_tree[c]) || liquid_touch(x + .5f, y + .5f) > .35f) return 0;
        if (i < 0 || !resting[c] || light_grain(i) || mat[g.mat[i]][P_PORES] <= 0) continue; const float t = clampf(mat[g.mat[i]][P_PORES] * .28f - g.wet[i], 0, px); g.wet[i] += t; return t; }
    return 0;
}
void soak_start(int level) {
    curves(); tick = 0; air_start(); for (int m = 0; m < MAX_MATS; m++) if (mat[m][P_PORES] > 0) drained[m] = holds(m, 27); // 10 kPa of suction
    // It starts at rest: ground below open water is full, and above it holds what its pores can lift.
    for (int i = 0; i < g.n; i++) {
        int m = g.mat[i]; if (mat[m][P_PORES] <= 0) continue; float above = level >= H ? 60 : fminf(level - g.y[i], 60); /* drained ground stops giving up water at 10 to 33 kPa of suction, its field capacity; 60 px is 22 kPa */ const float s = above <= 0 ? 1 : holds(m, above);
        g.wet[i] = s * mat[m][P_PORES]; g.seen[i] = s; poured[water] += g.wet[i];
        // Ponds have a little fine soil on their beds already.
        const int up = g.cell[i] - W; if (above < 0 && up >= 0 && g_head[up] < 0 && !rock[up]) poured[soil] += g.silt[i] = .1f + .25f * rndf();
    }
}

/** Water passes from pore to pore for one moment. */
static void pass(int i, int j, int down) {
    int m = g.mat[i], o = g.mat[j]; float a = grain_full(i), e = grain_full(j); if ((a < .02f && e < .02f) || mat[o][P_PORES] <= 0) return;
    float flow;
    if (m == o) flow = look(pull_[m], a) - look(pull_[m], e) + (down ? (look(K_[m], a) + look(K_[m], e)) * .5f : 0);
    else { // where two kinds of ground meet, the one that lets less through decides
        float A = holds(m, suction(o, e)), E = holds(o, suction(m, a)), f1 = look(pull_[m], a) - look(pull_[m], A) + (down ? look(K_[m], a) : 0), f2 = look(pull_[o], E) - look(pull_[o], e) + (down ? look(K_[o], E) : 0);
        flow = f1 * f2 <= 0 ? 0 : fabsf(f1) < fabsf(f2) ? f1 : f2;
    }
    flow *= EVERY * DT; const float p = mat[m][P_PORES], r = mat[o][P_PORES];
    if (flow > 0) flow = fminf(flow, fminf(g.wet[i] * .3f, fmaxf(r - g.wet[j], 0) * .6f)); else flow = -fminf(-flow, fminf(g.wet[j] * .3f, fmaxf(p - g.wet[i], 0) * .6f));
    g.wet[i] -= flow; g.wet[j] += flow;
}

static void ground(void) {
    // Forwards one time and backwards the next, so that water has no favourite direction.
    // Half of it each step, so that no step is much longer than the next.
    const int back = tick / EVERY & 1, half = g.n / 2, late = tick % EVERY;
    for (int n = late ? half : 0; n < (late ? g.n : half); n++) {
        int i = back ? g.n - 1 - n : n, c = g.cell[i], x = c % W, y = c / W, m = g.mat[i], j; const float pores = mat[m][P_PORES]; if (pores <= 0) continue;
        if (y < H - 1 && (j = g_head[c + W]) >= 0) pass(i, j, 1);
        if (x < W - 1 && (j = g_head[c + 1]) >= 0) pass(i, j, 0);
        if (resting[c]) { const float soft = grain_mud(i); if (soft <= 0) g.fl[i] &= ~G_CHURNED; if (mire[c] ? soft < .2f : soft > .4f) { mire[c] ^= 1; ground_changed(x, y); } }
        // Cracked rock holds water of its own, up to 27% of a year's rain at one site, and trees on thin soil live on it through droughts (Rempe
        // and Dietrich, 2018). Soil that lies on rock takes it up slowly, until it's as damp as drained ground.
        if (resting[c] && y < H - 1 && rock[c + W] && !own_tree[c + W] && EARTH(m) && g.wet[i] < drained[m] * pores) { const float t = fminf(.004f * EVERY * DT, drained[m] * pores - g.wet[i]); g.wet[i] += t; poured[water] += t; }
        // The rest is only for grains at a surface.
        int up = open_at(x, y - 1), dn = open_at(x, y + 1), l = open_at(x - 1, y), r = open_at(x + 1, y); if (!(up | dn | l | r)) continue;
        float s = g.wet[i] / pores;
        // Full pores drip out into the open: downwards if they can, else out of the side.
        if (s > .985f && (dn | l | r) && !(g.fl[i] & G_HELD) && rndf() < mat[m][P_FLOW] * HOURS / CM * EVERY * DT / (pores * .3f)) {
            int side = dn ? 0 : l && r ? ((rnd() & 1) ? 1 : -1) : l ? -1 : 1, ox = x + side, oy = dn ? y + 1 : y;
            float out = pores * .3f;
            if (liquid_touch(ox + .5f, oy + .5f) < .15f) { int k = drop_new(ox + .5f, oy + .5f, water); if (k >= 0) { d.mass[k] = out; g.wet[i] -= out; d.vx[k] = side * 6; } }
        }
        // Drying, or taking up dew when the air is the damper of the two. Sun-warmed ground dries faster (Dalton's law).
        if (liquid_touch(x + .5f, y - .5f) < .1f) {
            float t = (fminf(1, s * 2) * dries(c) - air_damp(c)) * .00016f;
            // Dew needs air damper than the surface can hold, however dry the ground is.
            const float dew = (air_damp(c) - dries(c)) * .00003f;
            if (t > 0) { t = fminf(t * air_room(c), g.wet[i]); air_give(c, t); } else t = dew > 0 ? -air_take(c, fminf(dew, fmaxf(pores - g.wet[i], 0))) : 0;
            g.wet[i] -= t;
        }
        // Wetter or drier ground may no longer stand as it did.
        s = g.wet[i] / pores;
        if (resting[c] && fabsf(s - g.seen[i]) > .12f) { g.seen[i] = s; grain_wake(i); }
    }
}

static void drops(void) {
    static float drank[CELLS]; memset(drank, 0, sizeof drank); // what each grain has taken in this time
    for (int k = d.n - 1; k >= 0; k--) {
        if (d.fl[k] & G_HELD || d.mat[k] != water) continue;
        int x = clampi(d.x[k], 0, W - 1), y = clampi(d.y[k], 0, H - 1), last = -1;
        static const int nx[5] = { 0, 0, -1, 1, 0 }, ny[5] = { 0, 1, 0, 0, -1 };
        for (int q = 0; q < 5; q++) {
            int xx = x + nx[q], yy = y + ny[q], i; if (!in_world(xx, yy) || (i = g_head[yy * W + xx]) < 0) continue;
            const float* m = mat[g.mat[i]]; float room = m[P_PORES] - g.wet[i]; if (room <= 1e-5f) continue;
            // Dry pores draw it in fast at first; then it goes no faster than the wet ground below lets it through.
            int k_ = g.mat[i], at = yy * W + xx; float most = (2 * (pull_[k_][BINS] - look(pull_[k_], grain_full(i))) + (q < 2 ? K_[k_][BINS] : 0)) * EVERY * DT - drank[at]; if (most <= 0) continue;
            float t = fminf(fminf(room * .5f, most), d.mass[k]); drank[at] += t;
            d.mass[k] -= t; g.wet[i] += t; last = i;
        }
        // The last trace goes in whole, with whatever it carried.
        if (last >= 0 && d.mass[k] < .03f) { g.wet[last] += d.mass[k]; g.silt[last] += d.silt[k]; drop_drop(k); continue; }
        // Open water dries from its surface.
        if ((k & 7) == (tick & 7) && liquid_touch(d.x[k], d.y[k] - 2.5f) < .05f) {
            // Water does as the soil does: it gives off vapour where the air has room, and takes it back as dew.
            const int c = y * W + x; float t = (dries(c) - air_damp(c)) * (d.mass[k] < .5f ? .006f : .001f); if (t > 0) { t = fminf(t, d.mass[k] * .5f); d.mass[k] -= t; air_give(c, t); }
            else *air_due(x) += air_take(c, -t);
            // What settles on it fills up drops that have shrunk, or adds one.
            float* due = air_due(x); if (*due < 0) { const float a = fminf(-*due, d.mass[k] * .3f); d.mass[k] -= a; *due += a; } else if (*due > 0 && d.mass[k] < 1) { const float a = fminf(*due, 1 - d.mass[k]); d.mass[k] += a; *due -= a; }
            else if (*due >= 1 && open_at(x, y - 1)) { const int e = drop_new(d.x[k], y - .5f, water); if (e >= 0) *due -= d.mass[e] = 1; }
        }
        // Fine soil settles on the ground below as a thin layer, which is ground again once there's a whole pixel of it. Fast water stirs it up.
        const int bed = y < H - 1 ? g_head[(y + 1) * W + x] : -1; const float speed = fabsf(d.vx[k]) + fabsf(d.vy[k]);
        if (bed >= 0 && !(g.fl[bed] & G_HELD)) {
            if (speed < 18) { const float t = d.silt[k] * .06f; d.silt[k] -= t; g.silt[bed] += t; }
            else if (speed > 26 && g.silt[bed] > 0 && d.silt[k] < .5f) { const float t = g.silt[bed] * fminf((speed - 26) * .004f, .25f); g.silt[bed] -= t; d.silt[k] += t; }
            if (g.silt[bed] >= 1 && open_at(x, y) && grain_new(x + .5f, y + .5f, soil) >= 0) g.silt[bed] -= 1;
        }
        if (d.silt[k] >= 1 && speed < 40 && (y == H - 1 || !open_at(x, y + 1)) && open_at(x, y)) {
            int i = grain_new(x, y, soil); if (i >= 0) d.silt[k] -= 1;
        }
    }
}

/** Water takes loose soil apart and carries it as cloudiness. Over half of loam is silt and clay, which come away as it moves through water; the sandier crumbs need a strong flow. */
static void cloud(void) {
    if (!d.n) return;
    for (int i = g.n - 1; i >= 0; i--) {
        if (!(g.fl[i] & G_AWAKE) || (g.fl[i] & G_HELD) || !EARTH(g.mat[i])) continue;
        float u, v, f; liquid_sample(g.x[i], g.y[i], &u, &v, &f); if (f < .4f) continue;
        float rub = fabsf(u - g.vx[i]) + fabsf(v - g.vy[i]); const int crumb = (g.shade[i] * 157 & 255) > 140; if (rub < (crumb ? 60 : 6) || rndf() > rub * .0014f) continue;
        int near_[40], n = drops_near(g.x[i], g.y[i], 3, near_, 40), ok = 0; const int m = g.mat[i]; const float fine = m == soil ? 1 : mat[m][P_DENSITY] / mat[soil][P_DENSITY]; float load = fine + g.silt[i];
        for (int q = 0; q < n; q++) if (d.silt[near_[q]] < .3f && !(d.fl[near_[q]] & G_HELD)) near_[ok++] = near_[q];
        if (ok < 8) continue;
        for (int q = 0; q < ok; q++) d.silt[near_[q]] += load / ok;
        d.mass[near_[0]] += g.wet[i]; // the water it held is water again
        if (m != soil) { removed[m]++; poured[soil] += fine; } // carried far enough, all fine soil is much alike
        grain_drop(i);
    }
}

/** Wood drinks: quickly into the walls of its fibres, then slowly into the hollows between them. Out of
 * the water, it dries by the air. So a log floats lower the longer it lies in a pond. */
static void timbers(void) {
    const float dt = 8 * DT;
    for (int i = 0; i < body_top; i++) if (b[i].used && mat[b[i].mat][P_BEND_HZ] > 0) {
        Body* o = &b[i]; const float tight = o->cane ? .3f : 1, walls = o->n * FIBRES * tight, most = o->n * SODDEN * tight; // the skin of bamboo is waxy
        if (o->touch > .04f) {
            float want = fminf(o->touch * 1.6f, 1) * dt * (fmaxf(walls - o->wet, 0) / 22 + fmaxf(most - o->wet, 0) / 110); int near_[48], n = drops_near(o->x, o->y, 12, near_, 48);
            for (int q = 0; q < 6 && n && want > 0; q++) { int k = near_[rnd() % n]; if ((d.fl[k] & G_HELD) || d.mat[k] != water) continue; float t = fminf(want, d.mass[k] * .25f); d.mass[k] -= t; o->wet += t; want -= t; }
        } else { const int c = clampi(o->y, 0, H - 1) * W + clampi(o->x, 0, W - 1); const float t = o->wet * fmaxf(dries(c) - air_damp(c), 0) * dt / 80; o->wet -= t; air_give(c, t); }
        if (fabsf(o->wet - o->weighed) > .012f * o->n) body_weigh(i);
    }
}
void soak_step(void) {
    if (++tick % 8 == 3) timbers();
    ground(); if (tick % EVERY == 0) { drops(); cloud(); }
}

/** For tests: how full the ground's pores are at a pixel, or -1 where there is none; how much soil the water carries. */
EXPORT float ground_full(int x, int y) { int i = in_world(x, y) ? g_head[y * W + x] : -1; return i < 0 ? -1 : grain_full(i); }
EXPORT float cloudiness(void) { double t = 0; for (int k = 0; k < d.n; k++) t += d.silt[k]; return t; }
