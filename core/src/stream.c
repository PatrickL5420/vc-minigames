// Springs, and where their water goes. A spring rises from a cleft in the rock, and comes as long as there's room for it: dam it and it backs up,
// and once the mouth is drowned no more comes. Whatever stands above the sill of the drain runs off, with what floats on it. Nothing else drives
// it but its own weight.
#include "zen.h"
enum { MOST = 24, WAYS = 6 };
static struct { int x, y, side; float rate, owed, warm; } s_[MOST]; static int n_, nto_; static struct { int x; float sill; } to_[WAYS];
void stream_clear(void) { n_ = nto_ = 0; }
/** A mouth, which way it looks, its flow in px a second, and how warm its water is. */
EXPORT void spring_add(int x, int y, int side, float rate, float warm) { if (n_ < MOST) { s_[n_].x = x; s_[n_].y = y; s_[n_].side = side; s_[n_].rate = rate; s_[n_].warm = warm; s_[n_++].owed = 0; } }
/** Where water goes away, and how high the sill is there. */
EXPORT void drain_add(int x, float sill) { if (nto_ < WAYS) { to_[nto_].x = x; to_[nto_++].sill = sill; } }
EXPORT void water_warm(float a, float e, float heat) { for (int i = 0; i < d.n; i++) if (d.x[i] >= a && d.x[i] < e) d.temp[i] = heat; }
int near_spring(int x, int y) { for (int k = 0; k < n_; k++) if (abs(s_[k].x - x) < 16 && abs(s_[k].y - y) < 12) return 1; return 0; }
void stream_step(void) {
    for (int k = 0; k < n_; k++) {
        if (liquid_touch(s_[k].x + .5f, s_[k].y - 5) < .5f) s_[k].owed = fminf(s_[k].owed + s_[k].rate * DT, 4);
        for (; s_[k].owed >= 1; s_[k].owed--) {
            const int y = s_[k].y - rnd() % 3, c = y * W + s_[k].x; if (rock[c] || g_head[c] >= 0 || body_at[c]) continue;
            const int i = drop_add(s_[k].x + rndf(), y + rndf(), water); if (i >= 0) { d.vx[i] = s_[k].side * 22; d.temp[i] = s_[k].warm; }
        }
    }
    for (int k = 0; k < nto_; k++) { const int to = to_[k].x; const float sill = to_[k].sill;
    // It sinks away through the gravel over a good width, fastest in the middle, so nothing shows at the surface.
    for (int i = d.n - 1; i >= 0; i--) { const float e = fabsf(d.x[i] - to) / 34; if (e < 1 && d.y[i] < sill && d.y[i] > sill - 12 && rndf() < .25f * (1 - e) * (1 - e)) drop_remove(i); }
    for (int y = sill - 6; y <= sill + 1; y++) for (int e = -2; e <= 2; e++) { const int i = in_world(to + e, y) ? g_head[y * W + to + e] : -1; if (i >= 0 && !resting[y * W + to + e] && mat[g.mat[i]][P_DENSITY] < 1 && liquid_touch(to + e, y + 1.5f) > .3f) grain_remove(i); }
    }
}
