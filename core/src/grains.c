// Grains: every one is a disc that touches, pushes and rubs against its neighbours (position-
// based dynamics with Coulomb friction). Grains that have settled rest where they lie and cost
// nothing until something disturbs them.
#include "silt.h"
enum { SUB = 5, ITER = 2 };
#define VMAX 300.f
#define R .5f

Grains g;
int g_head[CELLS];
static int list[MAX_GRAINS], list_pos[MAX_GRAINS];
int awake_grains;
static int inited;
static float hit[MAX_GRAINS]; // fastest thing (speed squared) each grain has touched this substep

static inline int cell_of(float x, float y) { return clampi((int)y, 0, H - 1) * W + clampi((int)x, 0, W - 1); }
static void link(int i) { int c = cell_of(g.x[i], g.y[i]); g.cell[i] = c; g.next[i] = g_head[c]; g_head[c] = i; }
static void unlink_(int i) {
    int* p = &g_head[g.cell[i]];
    while (*p != i) p = &g.next[*p];
    *p = g.next[i];
}

void grains_clear(void) { g.n = 0; awake_grains = 0; for (int i = 0; i < CELLS; i++) g_head[i] = -1; inited = 1; }

int grain_add(float x, float y, int m) {
    if (!inited) grains_clear();
    if (g.n >= MAX_GRAINS) return -1;
    int i = g.n++;
    g.x[i] = g.ox[i] = g.sx[i] = x; g.y[i] = g.oy[i] = g.sy[i] = y;
    g.vx[i] = g.vy[i] = 0; g.temp[i] = 15; g.wet[i] = g.spare[i] = 0;
    g.mat[i] = m; g.fl[i] = G_AWAKE; g.still[i] = 0; g.shade[i] = rnd() & 255; g.touch[i] = 0;
    list_pos[i] = awake_grains; list[awake_grains++] = i;
    link(i);
    poured[m]++;
    return i;
}

void grain_rest(int i) {
    g.fl[i] &= ~G_AWAKE; g.vx[i] = g.vy[i] = 0;
    int last = list[--awake_grains]; list[list_pos[i]] = last; list_pos[last] = list_pos[i];
    resting[g.cell[i]]++;
    ground_changed(g.cell[i] % W, g.cell[i] / W);
}

void grain_wake(int i) {
    if (g.fl[i] & G_AWAKE) { g.still[i] = 0; return; }
    g.fl[i] |= G_AWAKE; g.still[i] = 0; g.sx[i] = g.ox[i] = g.x[i]; g.sy[i] = g.oy[i] = g.y[i];
    list_pos[i] = awake_grains; list[awake_grains++] = i;
    resting[g.cell[i]]--;
    ground_changed(g.cell[i] % W, g.cell[i] / W);
}

void grains_wake_near(float x, float y, float r) {
    int x0 = clampi(x - r, 0, W - 1), x1 = clampi(x + r, 0, W - 1), y0 = clampi(y - r, 0, H - 1), y1 = clampi(y + r, 0, H - 1);
    for (int cy = y0; cy <= y1; cy++) for (int cx = x0; cx <= x1; cx++) {
        if (!resting[cy * W + cx]) continue;
        for (int i = g_head[cy * W + cx]; i >= 0; i = g.next[i]) if (!(g.fl[i] & G_AWAKE)) grain_wake(i);
    }
}

void grain_remove(int i) {
    grains_wake_near(g.x[i], g.y[i], 1.6f);
    grain_wake(i);
    removed[g.mat[i]]++;
    unlink_(i);
    int last = list[--awake_grains]; list[list_pos[i]] = last; list_pos[last] = list_pos[i];
    int e = --g.n;
    if (i == e) return;
    // Move the last grain into the gap.
    unlink_(e);
#define MV(f) g.f[i] = g.f[e]
    MV(x); MV(y); MV(ox); MV(oy); MV(vx); MV(vy); MV(sx); MV(sy); MV(temp); MV(wet); MV(spare);
    MV(mat); MV(fl); MV(still); MV(shade); MV(touch);
#undef MV
    if (g.fl[i] & G_AWAKE) { list_pos[i] = list_pos[e]; list[list_pos[i]] = i; }
    link(i);
}

/** How much of a slide friction stops. Rough grains also interlock and roll badly, which discs
 * don't, so contacts lose a little of any slide on top of plain Coulomb friction. */
static inline float grip(float mu, float pen, float t) { float k = mu * pen * 2.5f / t + .06f * mu; return k > 1 ? 1 : k; }

/** Pushes grain i out of something fixed (or moving at mx, my this substep), with friction. */
static inline void against(int i, float nx, float ny, float pen, float mu, float mx, float my) {
    if (pen > .4f) pen = .4f;
    g.x[i] += nx * pen; g.y[i] += ny * pen;
    float rx = g.x[i] - g.ox[i] - mx, ry = g.y[i] - g.oy[i] - my, rn = rx * nx + ry * ny;
    rx -= rn * nx; ry -= rn * ny;
    float t = sqrtf(rx * rx + ry * ry);
    if (t > 1e-6f) { float k = grip(mu, pen, t); g.x[i] -= rx * k; g.y[i] -= ry * k; }
}

static inline float speed2(int i) { return g.vx[i] * g.vx[i] + g.vy[i] * g.vy[i]; }

static void collide(int i, float dt) {
    int cx = clampi((int)g.x[i], 0, W - 1), cy = clampi((int)g.y[i], 0, H - 1);
    float mu = mat[g.mat[i]][P_FRICTION];
    int x0 = cx ? cx - 1 : 0, x1 = cx < W - 1 ? cx + 1 : cx, y0 = cy ? cy - 1 : 0, y1 = cy < H - 1 ? cy + 1 : cy;
    int touching = 0;
    for (int yy = y0; yy <= y1; yy++) for (int xx = x0; xx <= x1; xx++) {
        int c = yy * W + xx;
        for (int j = g_head[c]; j >= 0; j = g.next[j]) {
            int ja = g.fl[j] & G_AWAKE;
            if (j == i || (ja && j < i)) continue;
            float dx = g.x[i] - g.x[j], dy = g.y[i] - g.y[j], d2 = dx * dx + dy * dy;
            if (d2 >= 1) continue;
            float len = sqrtf(d2), nx, ny;
            if (len < 1e-4f) { nx = (i & 1) ? .7f : -.7f; ny = -.7f; } else { nx = dx / len; ny = dy / len; }
            float pen = 1 - len, m = .5f * (mu + mat[g.mat[j]][P_FRICTION]);
            if (!ja) {
                // A hard enough knock wakes a resting grain.
                float vn = ((g.x[i] - g.ox[i]) * nx + (g.y[i] - g.oy[i]) * ny) / dt;
                if (vn < -70 && !(g.fl[i] & G_HELD)) grain_wake(j);
                against(i, nx, ny, pen, m, 0, 0);
                g.touch[i] |= 9; touching++;
            } else {
                // In a pile the lower one is held up by the ground, so the upper one gives way
                // more. This carries a tall pile's weight down in far fewer passes.
                float hi = .5f;
                if (ny < 0 && (g.touch[j] & 8)) { hi = .5f - .38f * ny; g.touch[i] |= 8; } else if (ny > 0 && (g.touch[i] & 8)) { hi = .5f - .38f * ny; g.touch[j] |= 8; }
                float h = pen > .4f ? .4f : pen, hj = h * (1 - hi); hi *= h;
                g.x[i] += nx * hi; g.y[i] += ny * hi; g.x[j] -= nx * hj; g.y[j] -= ny * hj;
                float rx = (g.x[i] - g.ox[i]) - (g.x[j] - g.ox[j]), ry = (g.y[i] - g.oy[i]) - (g.y[j] - g.oy[j]), rn = rx * nx + ry * ny;
                rx -= rn * nx; ry -= rn * ny;
                float t = sqrtf(rx * rx + ry * ry);
                if (t > 1e-6f) { float k = .5f * grip(m, pen, t); g.x[i] -= rx * k; g.y[i] -= ry * k; g.x[j] += rx * k; g.y[j] += ry * k; }
                g.touch[i] |= 2; g.touch[j] |= 2; touching++;
                float a = speed2(i), z = speed2(j); if (z > hit[i]) hit[i] = z; if (a > hit[j]) hit[j] = a;
            }
        }
        if (rock[c]) {
            float dx = g.x[i] - (xx + .5f), dy = g.y[i] - (yy + .5f), d2 = dx * dx + dy * dy;
            if (d2 < 1) {
                float len = sqrtf(d2); if (len < 1e-4f) { dx = 0; dy = -1; len = 1; d2 = 0; }
                against(i, dx / len, dy / len, 1 - sqrtf(d2), mu, 0, 0); g.touch[i] |= 9; touching++;
            }
        }
        if (body_at[c]) {
            int k = body_at[c] - 1;
            float nx, ny, x = g.x[i], y = g.y[i];
            if (body_push_out(k, &x, &y, R, &nx, &ny)) {
                float u, v; body_vel(&b[k], x, y, &u, &v);
                float pen = (x - g.x[i]) * nx + (y - g.y[i]) * ny, bx = g.x[i], by = g.y[i];
                against(i, nx, ny, pen, .5f, u * dt, v * dt);
                if (u * u + v * v > hit[i]) hit[i] = u * u + v * v;
                // What the grain was pushed by, the solid is pushed back by: its momentum and the
                // weight it carries, but not the grain merely being squeezed out of a tight spot.
                float jx = (g.x[i] - bx) / dt, jy = (g.y[i] - by) / dt, j = sqrtf(jx * jx + jy * jy), ru = g.vx[i] - u, rv = g.vy[i] - v;
                float most = 18 + sqrtf(ru * ru + rv * rv), m = mat[g.mat[i]][P_DENSITY] * (j > most ? most / j : 1);
                body_impulse(k, x, y, -jx * m, -jy * m);
                g.touch[i] |= b[k].awake ? 4 : 1; touching++;
            }
        }
    }
    if (g.x[i] < R) against(i, 1, 0, R - g.x[i], mu, 0, 0);
    if (g.x[i] > W - R) against(i, -1, 0, g.x[i] - (W - R), mu, 0, 0);
    if (g.y[i] < R) against(i, 0, 1, R - g.y[i], mu, 0, 0);
    if (g.y[i] > H - R) { against(i, 0, -1, g.y[i] - (H - R), mu, 0, 0); g.touch[i] |= 9; }
    (void)touching;
}

void grains_step(void) {
    const float dt = DT / SUB;
    for (int k = 0; k < awake_grains; k++) {
        int i = list[k];
        g.touch[i] = 0;
        // The liquid carries it, and it carries the liquid.
        float u, v, f; liquid_sample(g.x[i], g.y[i], &u, &v, &f);
        if (f > .05f) {
            float rho = mat[g.mat[i]][P_DENSITY], q = 1 - expf(-mat[g.mat[i]][P_DRAG] * f * DT);
            float ax = (u - g.vx[i]) * q, ay = (v - g.vy[i]) * q;
            g.vx[i] += ax; g.vy[i] += ay - GRAVITY * DT * f / rho;
            liquid_push(g.x[i], g.y[i], -ax * rho, -ay * rho);
        }
    }
    for (int s = 0; s < SUB; s++) {
        for (int k = 0; k < awake_grains; k++) {
            int i = list[k];
            if (!(g.fl[i] & G_HELD)) g.vy[i] += GRAVITY * dt;
            float sp = g.vx[i] * g.vx[i] + g.vy[i] * g.vy[i];
            if (sp > VMAX * VMAX) { float q = VMAX / sqrtf(sp); g.vx[i] *= q; g.vy[i] *= q; }
            g.ox[i] = g.x[i]; g.oy[i] = g.y[i]; hit[i] = speed2(i);
            g.x[i] += g.vx[i] * dt; g.y[i] += g.vy[i] * dt;
            int c = cell_of(g.x[i], g.y[i]);
            if (c != g.cell[i]) { unlink_(i); link(i); }
        }
        for (int it = 0; it < ITER; it++) for (int k = 0; k < awake_grains; k++) collide(list[k], dt);
        for (int k = 0; k < awake_grains; k++) {
            int i = list[k];
            g.x[i] = clampf(g.x[i], .01f, W - .01f); g.y[i] = clampf(g.y[i], .01f, H - .01f);
            // Never end inside rock, whatever pushed it there.
            if (rock[cell_of(g.x[i], g.y[i])] && !rock[cell_of(g.ox[i], g.oy[i])]) { g.x[i] = g.ox[i]; g.y[i] = g.oy[i]; }
            g.vx[i] = (g.x[i] - g.ox[i]) / dt; g.vy[i] = (g.y[i] - g.oy[i]) / dt;
            // Being squeezed apart mustn't make it faster than anything that hit it.
            float now = speed2(i), cap = hit[i] > 225 ? hit[i] : 225;
            if (now > cap) { float q = sqrtf(cap / now); g.vx[i] *= q; g.vy[i] *= q; }
            int c = cell_of(g.x[i], g.y[i]);
            if (c != g.cell[i]) { unlink_(i); link(i); }
        }
    }
    // Settle, or disturb what leaned on it.
    for (int k = awake_grains - 1; k >= 0; k--) {
        int i = list[k];
        float dx = g.x[i] - g.sx[i], dy = g.y[i] - g.sy[i];
        if (dx * dx + dy * dy > .09f || (g.fl[i] & G_HELD)) {
            if (g.still[i] < 200) grains_wake_near(g.sx[i], g.sy[i] - .6f, 1.f);
            g.sx[i] = g.x[i]; g.sy[i] = g.y[i]; g.still[i] = 0;
        } else if ((g.touch[i] & 3) && !(g.touch[i] & 4)) {
            if (++g.still[i] > 20 && ((g.touch[i] & 1) || g.still[i] > 60)) grain_rest(i);
        } else if (g.still[i] < 19) g.still[i]++;
    }
}
