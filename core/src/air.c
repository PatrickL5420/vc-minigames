// Moving air. The hand pushes it, and from there it's a fluid of its own: it can't be squeezed, so
// it curls round behind the hand, flows over hills and through gaps, and dies away. It carries leaves
// and petals, leans on trees, grass and water, and is slowed by the leaves it blows through.
#include "zen.h"
enum { A = 4, AW = W / A, AH = H / A }; // the size of a box of air, in pixels
static float u[AH][AW + 1], v[AH + 1][AW], leafy_[AH][AW];
static uint8_t open_[AH][AW];
static int tick, blowing;

void air_clear(void) { memset(u, 0, sizeof u); memset(v, 0, sizeof v); tick = blowing = 0; }
int air_moving(void) { return blowing; }
static inline float mixf(float a, float b2, float k) { return a + (b2 - a) * k; }
static float at_u(float x, float y) { x = clampf(x, 0, AW - .001f); y = clampf(y - .5f, 0, AH - 1.001f); int i = x, j = y; float a = x - i, e = y - j; return mixf(mixf(u[j][i], u[j][i + 1], a), mixf(u[j + 1][i], u[j + 1][i + 1], a), e); }
static float at_v(float x, float y) { x = clampf(x - .5f, 0, AW - 1.001f); y = clampf(y, 0, AH - .001f); int i = x, j = y; float a = x - i, e = y - j; return mixf(mixf(v[j][i], v[j][i + 1], a), mixf(v[j + 1][i], v[j + 1][i + 1], a), e); }
/** The wind at a point, px a second. */
void air_sample(float x, float y, float* a, float* e) { if (!blowing) { *a = *e = 0; return; } *a = at_u(x / A, y / A); *e = at_v(x / A, y / A); }

/** Something moving through the air drags it along. */
void air_push(float x, float y, float r, float vx, float vy, float k) {
    const float R = r / A, X = x / A, Y = y / A; blowing = 1;
    for (int j = clampi(Y - R - 1, 0, AH - 1); j <= clampi(Y + R + 1, 0, AH - 1); j++) for (int i = clampi(X - R - 1, 0, AW - 1); i <= clampi(X + R + 1, 0, AW - 1); i++) {
        float a = i - X, e = j + .5f - Y, q = 1 - (a * a + e * e) / (R * R); if (q > 0) u[j][i] += (vx - u[j][i]) * k * q;
        a = i + .5f - X; e = j - Y; q = 1 - (a * a + e * e) / (R * R); if (q > 0) v[j][i] += (vy - v[j][i]) * k * q;
    }
}

static void walls(void) {
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) {
        int full = 0; float leaves = 0;
        for (int y = 1; y < A; y += 2) for (int x = 0; x < A; x++) { int c = (j * A + y) * W + i * A + x; full += (rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !b[body_at[c] - 1].tree); leaves += veg[c] != 0 || own_tree[c]; }
        open_[j][i] = full < A && liquid_touch(i * A + A / 2, j * A + A / 2) < .5f; leafy_[j][i] = leaves / (2 * A);
    }
}
#define OPEN(i, j) ((i) < 0 || (i) >= AW || (j) < 0 || ((j) < AH && open_[j][i])) // the sky goes on past the window
void air_step(void) {
    if (!blowing) return; if (tick++ % 6 == 0) walls();
    const float d_ = DT / A, die = expf(-.45f * DT); float most = 0;
    // It carries its own movement along,
    static float nu[AH][AW + 1], nv[AH + 1][AW];
    for (int j = 0; j < AH; j++) for (int i = 0; i <= AW; i++) { float a = u[j][i], e = at_v(i, j + .5f); nu[j][i] = at_u(i - a * d_, j + .5f - e * d_) * die; }
    for (int j = 0; j <= AH; j++) for (int i = 0; i < AW; i++) { float a = at_u(i + .5f, j), e = v[j][i]; nv[j][i] = at_v(i + .5f - a * d_, j - e * d_) * die; }
    // stops at whatever is solid, and is slowed by leaves,
    for (int j = 0; j < AH; j++) for (int i = 0; i <= AW; i++) { float k = 1 - .05f * leafy_[j][clampi(i, 0, AW - 1)]; u[j][i] = OPEN(i - 1, j) && OPEN(i, j) ? nu[j][i] * k : 0; }
    for (int j = 0; j <= AH; j++) for (int i = 0; i < AW; i++) { float k = 1 - .05f * leafy_[clampi(j, 0, AH - 1)][i]; v[j][i] = OPEN(i, j - 1) && OPEN(i, j) ? nv[j][i] * k : 0; }
    // and as much flows out of every box as into it.
    for (int n = 0; n < 14; n++) for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) if (open_[j][i]) {
        int l = OPEN(i - 1, j), r = OPEN(i + 1, j), t = OPEN(i, j - 1), e = OPEN(i, j + 1), s = l + r + t + e; if (!s) continue;
        float p = -(u[j][i + 1] - u[j][i] + v[j + 1][i] - v[j][i]) / s * 1.75f;
        if (l) u[j][i] -= p; if (r) u[j][i + 1] += p; if (t) v[j][i] -= p; if (e) v[j + 1][i] += p;
    }
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) most = fmaxf(most, fabsf(u[j][i]) + fabsf(v[j][i]));
    if (most < 1.5f) { air_clear(); return; }
    // Fallen leaves and petals: a breeze slides them along, a gust picks them up.
    if (tick % 3 == 0) for (int i = 0; i < g.n; i++) if (mat[g.mat[i]][P_AIR] > 5 && !(g.fl[i] & G_HELD)) {
        const int c = g.cell[i]; if (c < W || !resting[c] || resting[c - W] || rock[c - W]) continue;
        float a, e; air_sample(g.x[i], g.y[i] - 5, &a, &e); float s = fabsf(a) + fabsf(e) * .5f; if (s < 14 + (g.shade[i] & 15) || liquid_touch(g.x[i], g.y[i] + 1) > .3f) continue;
        if (rndf() < .5f) { grain_wake(i); g.vx[i] = a * .8f; g.vy[i] = -fminf(15 + s * rndf(), 90); }
    }
    // Wind on open water starts a ripple: the surface follows it at a small part of its speed.
    for (int k = tick & 3; k < d.n; k += 4) { if (d.fl[k] & G_HELD) continue; float a, e; air_sample(d.x[k], d.y[k] - 5, &a, &e); if (fabsf(a) < 15 || liquid_touch(d.x[k], d.y[k] - 2.5f) > .05f) continue; d.vx[k] += (a * .12f - d.vx[k]) * .06f; }
}
