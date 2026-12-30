// The sea at one side of a garden: a tide that comes in and goes out twice a day, small waves, and salt. The sea
// goes on in front of the picture and behind it, round the foot of every stack, so water comes and goes along the whole of its stretch. From
// there it moves by its own weight, so pools fill as it reaches them and keep what they hold.
#include "zen.h"
#define TIDE 295.f // seconds from one low water to the next
static int on, a_, e_, side_, tick; static float mid, range, level; static uint8_t pool_[CELLS];
void sea_clear(void) { on = tick = 0; memset(pool_, 0, sizeof pool_); }
/** The middle of the tide, how far it goes up and down from there, and the stretch of open sea. It starts at low water. */
EXPORT void sea_set(float mid__, float range_, int a, int e, int side) { on = 1; mid = mid__; range = range_; a_ = a; e_ = e; side_ = side; tick = 0; level = mid + range; }
EXPORT float sea_level(void) { return on ? level : 0; }
int sea_here(void) { return on; }
int sea_salt(int y) { return on && y > mid - range - 3; }
/** How much of the time a place is under water, 0 to 1. A pool keeps its water while the tide is out. */
float sea_covers(int x, int y) { return pool_[y * W + x] ? 1 : acosf(clampf((mid - y) / range, -1, 1)) / 3.14159f; }
void sea_step(void) {
    if (!on) return; const float t = tick++ * DT; level = mid + range * cosf(t * 6.28319f / TIDE);
    if (tick % 240 == 30 && level > mid + range * .7f) for (int y = mid - range; y < H; y++) for (int x = 0; x < W; x++) { const int c = y * W + x; if (y < level - 4) pool_[c] = liquid_touch(x + .5f, y + .5f) > .35f; }
    for (int k = 0; k < 10; k++) { const float x = a_ + rndf() * (e_ - a_), y = level + 1 + rndf() * 5; const int c = (int)y * W + (int)x; if (y < H && !rock[c] && g_head[c] < 0 && !body_at[c] && liquid_touch(x, y) < .4f) drop_add(x, y, water); }
    for (int i = d.n - 1; i >= 0; i--) if (d.x[i] >= a_ && d.x[i] < e_ && d.y[i] < level - .5f && !(d.fl[i] & G_HELD) && fabsf(d.vy[i]) < 20 && rndf() < .03f && liquid_touch(d.x[i], d.y[i] + 2) > .5f) drop_remove(i);
    // What floats out to sea is gone, sooner or later.
    if (tick % 60 == 0) for (int i = g.n - 1; i >= 0; i--) if (g.x[i] >= a_ && g.x[i] < e_ && fabsf(g.y[i] - level) < 6 && !(g.fl[i] & G_HELD) && mat[g.mat[i]][P_DENSITY] < 1 && liquid_touch(g.x[i], g.y[i] + 2) > .4f && rndf() < .12f) grain_remove(i);
    // Swell from outside: a long one with a shorter one on it, gentle enough to stay a lapping.
    const float push = (sinf(t * 1.35f) + .5f * sinf(t * 2.17f + 1)) * 34 * DT * -side_; for (int x = a_; x < e_ + 50 && x < W; x += 4) { const int X = side_ > 0 ? W - 1 - (x - a_) : x; for (int q = 0; q < 14; q += 4) liquid_push(X, level + 1 + q, push * (1 - q / 18.f), 0); }
}
