// The film of water on rock and solids: water that touches them wets them at once, and it dries
// slowly. Each pixel has its own. It's far too thin to weigh anything, so it isn't in the books;
// ground is different, and holds real water (soak.c).
#include "zen.h"
#define EVERY 4
float rock_damp[CELLS], rock_mud[CELLS];
static int tick;

void damp_clear(void) { memset(rock_damp, 0, sizeof rock_damp); memset(rock_mud, 0, sizeof rock_mud); tick = 0; }
static inline int bare_beside(int c) { int x = c % W, y = c / W; return x && y && x < W - 1 && y < H - 1 && (!rock[c - 1] || !rock[c + 1] || !rock[c - W] || !rock[c + W]); }
static inline void film(float* w, float touch, float warm) {
    const float in = 1 - expf(-5.f * EVERY * DT), out = 1 - expf(-EVERY * DT / 20 * warm);
    *w += (touch - *w) * (touch > *w ? in : out);
}
/** Mud smears what it touches. Running water washes that off again, and what dries on flakes away. */
static void smear(float* m, int x, int y, float touch) {
    float near_ = 0; static const int N[4] = { 1, -1, W, -W };
    if (x > 0 && y > 0 && x < W - 1 && y < H - 1) for (int q = 0; q < 4; q++) { int i = g_head[y * W + x + N[q]]; if (i >= 0 && EARTH(g.mat[i])) near_ = fmaxf(near_, grain_mud(i)); }
    if (near_ > .2f) *m += (fminf(near_ * 1.2f, .85f) - *m) * .2f; else if (*m > 0) { *m -= touch > .4f ? .012f : .0006f; if (*m < 0) *m = 0; }
}
static void loosen(int c) {
    static int dust; for (int m = 1; m < MAX_MATS && !dust; m++) if (mat[m][P_KIND] == KIND_GRAIN && mat[m][P_EARTH] > 0 && mat[m][P_ACID] < 0) dust = m;
    if (!dust || body_at[c] || g_head[c] >= 0) return; const int m = rock[c], i = grain_new(c % W + .5f, c / W + .5f, dust); if (i < 0) return;
    rock[c] = 0; rock_r[c] = rock_d[c] = 0; rock_damp[c] = rock_mud[c] = rock_moss[c] = 0; rock_worn[c] = rock_lich[c] = 0; removed[m]++; poured[dust]++; g.wet[i] = 0; ground_changed(c % W, c / W); grains_wake_near(c % W, c / W, 3);
}
void damp_step(void) {
    if (++tick % EVERY) return;
    for (int c = 0; c < CELLS; c++) if (rock[c] && (rock_damp[c] > .001f || (c >= W && !rock[c - W]) || (c >= 2 * W && !rock[c - 2 * W]) || rock_mud[c] > 0 || bare_beside(c))) { float t = liquid_touch(c % W + .5f, c / W + .5f); film(&rock_damp[c], t, dries(c)); if (rock_mud[c] > 0 || bare_beside(c)) smear(&rock_mud[c], c % W, c / W, t);
        // Loess stands in cliffs while it's dry. Soaked, it falls apart into the dust it was made of, and slides.
        if (rock_damp[c] > .8f && mat[rock[c]][P_FABRIC] == FAB_LOESS && t > .3f && bare_beside(c) && rnd() % 24 == 0) loosen(c);
        // Rock wears where it's cracked and wet: the next knock goes further.
        if (rock_damp[c] > .3f && (rock_r[c] > 30 || rock_d[c] > 30) && (rnd() & 63) == 0) { uint8_t* e = rock_r[c] > rock_d[c] ? &rock_r[c] : &rock_d[c]; if (*e < 250) ++*e; } }
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i]; float in_ = 0; const float warm = dries(clampi(o->oy, 0, H - 1) * W + clampi(o->ox, 0, W - 1));
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) {
            float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2;
            float x = o->ox + lx * o->c - ly * o->s, y = o->oy + lx * o->s + ly * o->c, t = liquid_touch(x, y); film(&o->damp[v][u], t, warm); in_ += t;
            // Stone wears where it's cracked and wet.
            if (t > .3f && (rnd() & 63) == 0) { uint8_t* e = rnd() & 1 ? &o->k.r[v][u] : &o->k.d[v][u]; if (*e > 30 && *e < 250) ++*e; }
            if (o->mud[v][u] > 0 || !u || !v || u == LN - 1 || v == LN - 1 || !o->k.px[v][u - 1] || !o->k.px[v][u + 1] || !o->k.px[v - 1][u] || !o->k.px[v + 1][u]) smear(&o->mud[v][u], floorf(x), floorf(y), t);
        }
        if (o->n) o->touch = in_ / o->n;
    }
}
