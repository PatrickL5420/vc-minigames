// The film of water on rock and solids: water that touches them wets them at once, and it dries
// slowly. Each pixel has its own. It's far too thin to weigh anything, so it isn't in the books;
// ground is different, and holds real water (soak.c).
#include "zen.h"
#define EVERY 4
float rock_damp[CELLS];
static int tick;

void damp_clear(void) { memset(rock_damp, 0, sizeof rock_damp); tick = 0; }
static inline void film(float* w, float touch) {
    const float in = 1 - expf(-5.f * EVERY * DT), out = 1 - expf(-EVERY * DT / 12);
    *w += (touch - *w) * (touch > *w ? in : out);
}
void damp_step(void) {
    if (++tick % EVERY) return;
    for (int c = 0; c < CELLS; c++) if (rock[c] && (rock_damp[c] > .001f || (c >= W && !rock[c - W]) || (c >= 2 * W && !rock[c - 2 * W]))) film(&rock_damp[c], liquid_touch(c % W + .5f, c / W + .5f));
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) {
            float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2;
            film(&o->damp[v][u], liquid_touch(o->ox + lx * o->c - ly * o->s, o->oy + lx * o->s + ly * o->c));
        }
    }
}
