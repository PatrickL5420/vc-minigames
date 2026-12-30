// A stream: water that rises from a cleft in the rock, and goes away down another. It comes as long as there's room for it: dam it and it
// backs up, and once the mouth is drowned no more comes. Whatever stands above the sill at the far end runs off, with what floats on it.
// Nothing else drives it but its own weight.
#include "zen.h"
static struct { int on, x, y, side, to; float sill, rate, owed; } s;
void stream_clear(void) { memset(&s, 0, sizeof s); }
/** The mouth it comes from and which way that looks, its flow in px a second, and where it goes away and how high the sill is there. */
EXPORT void stream_set(int x, int y, int side, float rate, int to, float sill) { s.on = 1; s.x = x; s.y = y; s.side = side; s.rate = rate; s.to = to; s.sill = sill; s.owed = 0; }
void stream_step(void) {
    if (!s.on) return;
    if (liquid_touch(s.x + .5f, s.y - 5) < .5f) s.owed = fminf(s.owed + s.rate * DT, 4);
    for (; s.owed >= 1; s.owed--) {
        const int y = s.y - rnd() % 3, c = y * W + s.x; if (rock[c] || g_head[c] >= 0 || body_at[c]) continue;
        const int i = drop_add(s.x + rndf(), y + rndf(), water); if (i >= 0) d.vx[i] = s.side * 22;
    }
    for (int i = d.n - 1; i >= 0; i--) if (fabsf(d.x[i] - s.to) < 4 && d.y[i] < s.sill && d.y[i] > s.sill - 12) drop_remove(i);
    for (int y = s.sill - 6; y <= s.sill + 1; y++) for (int e = -2; e <= 2; e++) { const int i = in_world(s.to + e, y) ? g_head[y * W + s.to + e] : -1; if (i >= 0 && !resting[y * W + s.to + e] && mat[g.mat[i]][P_DENSITY] < 1 && liquid_touch(s.to + e, y + 1.5f) > .3f) grain_remove(i); }
}
