// Dampness: water that touches something wets it at once, and it dries slowly. Each grain, and each
// pixel of rock and solids, has its own. For now it's only a film on the surface and takes no
// water away; soaking in comes with the next stage.
#include "silt.h"
#define EVERY 4
float rock_damp[CELLS];
static int tick;

void damp_clear(void) { memset(rock_damp, 0, sizeof rock_damp); tick = 0; }
static inline void soak(float* w, float touch) {
    const float in = 1 - expf(-5.f * EVERY * DT), out = 1 - expf(-EVERY * DT / 12);
    *w += (touch - *w) * (touch > *w ? in : out);
}
void damp_step(void) {
    if (++tick % EVERY) return;
    for (int i = 0; i < g.n; i++) soak(&g.wet[i], liquid_touch(g.x[i], g.y[i]));
    for (int c = 0; c < CELLS; c++) if (rock[c] && (rock_damp[c] > .001f || (c >= W && !rock[c - W]) || (c >= 2 * W && !rock[c - 2 * W]))) soak(&rock_damp[c], liquid_touch(c % W + .5f, c / W + .5f));
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        for (int v = 0; v < 16; v++) for (int u = 0; u < 16; u++) {
            float lx = u - 7.5f, ly = v - 7.5f; if (fabsf(lx) > o->hw + 1 || fabsf(ly) > o->hh + 1) continue;
            soak(&o->damp[v][u], liquid_touch(o->x + lx * o->c - ly * o->s, o->y + lx * o->s + ly * o->c));
        }
    }
}
