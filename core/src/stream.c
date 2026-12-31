// Springs, and where their water goes. A spring rises from a cleft in the rock, and comes as long as there's room for it: dam it and it backs up,
// and once the mouth is drowned no more comes. Whatever stands above the sill of the drain runs off, with what floats on it. Nothing else drives
// it but its own weight.
#include "zen.h"
enum { MOST = 24, WAYS = 6 };
static struct { int x, y, side; float rate, owed, warm; int pipe; float lx, ly, foot_x, foot; } s_[MOST]; static int n_, nto_; static struct { int x; float sill; } to_[WAYS];
void stream_clear(void) { n_ = nto_ = 0; }
/** A mouth, which way it looks, its flow in px a second, and how warm its water is. */
EXPORT void spring_add(int x, int y, int side, float rate, float warm) { if (n_ < MOST) { s_[n_].x = x; s_[n_].y = y; s_[n_].side = side; s_[n_].rate = rate; s_[n_].warm = warm; s_[n_].pipe = 0; s_[n_++].owed = 0; } }
/** It comes up through a pipe, and out at a point of that. */
void pipe_set(int k, int body, float lx, float ly, float x, float foot) { if (k < 0 || k >= n_) return; s_[k].pipe = body + 1; s_[k].lx = lx; s_[k].ly = ly; s_[k].foot_x = x; s_[k].foot = foot; }
static void piped(int k) {
    const int i = s_[k].pipe - 1; const Body* o = &b[i];
    if (o->used && body_stands(i)) { s_[k].x = o->ox + s_[k].lx * o->c - s_[k].ly * o->s; s_[k].y = o->oy + s_[k].lx * o->s + s_[k].ly * o->c + 1; return; }
    s_[k].pipe = 0; int y = s_[k].foot; const int x = s_[k].foot_x; while (y > 9 && (rock[y * W + x] || g_head[y * W + x] >= 0)) y--; s_[k].x = x; s_[k].y = y; // it wells up out of the ground instead
}
/** Where water goes away, and how high the sill is there. */
EXPORT void drain_add(int x, float sill) { if (nto_ < WAYS) { to_[nto_].x = x; to_[nto_++].sill = sill; } }
EXPORT void water_warm(float a, float e, float heat) { for (int i = 0; i < d.n; i++) if (d.x[i] >= a && d.x[i] < e) d.temp[i] = heat; }
int near_spring(int x, int y) { for (int k = 0; k < n_; k++) if (abs(s_[k].x - x) < 16 && abs(s_[k].y - y) < 12) return 1; return 0; }
void stream_step(void) {
    for (int k = 0; k < n_; k++) {
        if (s_[k].pipe) piped(k);
        if (liquid_touch(s_[k].x + .5f, s_[k].y - 5) < .5f) s_[k].owed = fminf(s_[k].owed + s_[k].rate * DT, 4);
        for (; s_[k].owed >= 1; s_[k].owed--) {
            const int y = s_[k].y - (s_[k].pipe ? 0 : rnd() % 3), c = y * W + s_[k].x; if (rock[c] || g_head[c] >= 0 || body_at[c]) continue;
            const int i = drop_add(s_[k].x + rndf(), y + rndf(), water); if (i >= 0) { d.vx[i] = s_[k].side * (s_[k].pipe ? 8 : 22); d.temp[i] = s_[k].warm; }
        }
    }
    for (int k = 0; k < nto_; k++) { const int to = to_[k].x; const float sill = to_[k].sill;
    // It sinks away through the gravel over a good width, fastest in the middle, so nothing shows at the surface.
    for (int i = d.n - 1; i >= 0; i--) { const float e = fabsf(d.x[i] - to) / 34; if (e < 1 && !(d.fl[i] & D_IN) && d.vy[i] < 30 && d.y[i] < sill && d.y[i] > sill - 5 && rndf() < .25f * (1 - e) * (1 - e)) drop_remove(i); }
    for (int y = sill - 6; y <= sill + 1; y++) for (int e = -2; e <= 2; e++) { const int i = in_world(to + e, y) ? g_head[y * W + to + e] : -1; if (i >= 0 && !resting[y * W + to + e] && mat[g.mat[i]][P_DENSITY] < 1 && liquid_touch(to + e, y + 1.5f) > .3f) grain_remove(i); }
    }
}
