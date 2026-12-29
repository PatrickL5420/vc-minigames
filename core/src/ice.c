// Streaks. High up, crystals grow in small heads of cloud and fall out of them. The air below is slower, so they're left behind in long curved
// trails (mares' tails), and it's dry, so they waste away: the smaller they get the slower they fall, and the flatter the trail lies. The water they're made of
// is taken from the head and given back to the air they pass through. The garden's sky isn't cold enough for ice; it's a small model of one that is.
//
// Following every crystal would be far too much. Each strand is a line of up to LONG clumps, let go of one after another by the same bit of cloud.
#include "zen.h"
enum { WIDE = 800, STRANDS = 90, LONG = 26 };
#define EVERY .75f  // seconds from one clump to the next
#define FALLS 5.5f  // px/s for the biggest crystals. They fall at about 0.75 m/s (11 px/s on the sky's scale); half that is calmer
#define WASTES .27f // how fast they waste away in air with no water in it, as a share of their surface a second
typedef struct { float x, y, mass, whole, size; } Clump; // size: of its surface, against when it was let go
static struct { Clump at[LONG]; int n; float x, y, wait, heavy; int on; } st[STRANDS]; static float lines_[STRANDS * LONG * 10]; static uint32_t luck = 23;
static float dice(void) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return (luck >> 8) * (1 / 16777216.f); }
static float round_(float x) { return x < 0 ? x + WIDE : x >= WIDE ? x - WIDE : x; }
void ice_clear(void) { memset(st, 0, sizeof st); luck = 23; }
double ice_water(void) { double t = 0; for (int k = 0; k < STRANDS; k++) for (int i = 0; i < st[k].n; i++) t += st[k].at[i].mass; return t; }
void ice_step(float dt, float much, float high) {
    const float top = sky_floor() - high; float a, e;
    for (int k = 0; k < STRANDS; k++) {
        if (!st[k].on && !st[k].n) { // a new strand starts wherever there's cloud
            if (much < .3f || dice() > .1f) continue; const float x = dice() * WIDE, y = top + (dice() - .5f) * 10; if (sky_cloud(x, y) < .0004f) continue;
            st[k].on = 1; st[k].x = x; st[k].y = y; st[k].wait = 0; st[k].heavy = .6f + .7f * dice();
        }
        if (st[k].on) { // the place it hangs from drifts along with the cloud
            sky_wind(st[k].x, st[k].y, &a, &e); st[k].x = round_(st[k].x + a * dt); st[k].y += e * dt; const float c = sky_cloud(st[k].x, st[k].y); if (c < .0001f || much < .1f) st[k].on = 0;
            else if ((st[k].wait -= dt) <= 0) {
                if (st[k].n == LONG) { Clump* o = &st[k].at[LONG - 1]; sky_give(o->x, o->y, o->mass); st[k].n--; }
                const float m = fminf(c * .08f, .0002f); sky_take(st[k].x, st[k].y, m); memmove(st[k].at + 1, st[k].at, st[k].n * sizeof(Clump)); st[k].at[0] = (Clump){ st[k].x, st[k].y, m, m, 1 }; st[k].n++; st[k].wait += EVERY;
            }
        }
        for (int i = 0; i < st[k].n; i++) {
            Clump* o = &st[k].at[i]; sky_wind(o->x, o->y, &a, &e); o->x = round_(o->x + a * dt); o->y += (e * .5f + FALLS * st[k].heavy * sqrtf(o->size)) * dt;
            o->size = fmaxf(o->size - fmaxf(1 - sky_damp(o->x, o->y), 0) * WASTES * dt, 0); const float m = o->whole * o->size * sqrtf(o->size), gone = fmaxf(o->mass - m, 0); o->mass -= gone; sky_give(o->x, o->y, gone);
        }
        while (st[k].n && st[k].at[st[k].n - 1].size <= 0) { const Clump* o = &st[k].at[--st[k].n]; sky_give(o->x, o->y, o->mass); }
    }
}
/** For drawing: pieces of strand. Two ends, how far each spreads to the side, and how thick each is. */
EXPORT float* ice_ptr(void) { return lines_; }
EXPORT int ice_draw(void) {
    int n = 0;
    for (int k = 0; k < STRANDS; k++) {
        Clump p[LONG + 1]; int m = 0; if (st[k].n < 2) continue; const float full = st[k].on ? fminf((EVERY - st[k].wait) / EVERY, 1) : 1;
        for (int i = 0; i < st[k].n; i++) { p[m] = st[k].at[i]; if (m) { while (p[m].x - p[m - 1].x > WIDE / 2) p[m].x -= WIDE; while (p[m].x - p[m - 1].x < -WIDE / 2) p[m].x += WIDE; } m++; }
        if (p[0].x > W + 60) for (int i = 0; i < m; i++) p[i].x -= WIDE;
        float ox = 0, oy = 0, oa = 0;
        for (int i = 0; i < m; i++) {
            const Clump *l = &p[i ? i - 1 : 0], *r = &p[i < m - 1 ? i + 1 : i]; float dx = r->x - l->x, dy = r->y - l->y; const float s = 1 / sqrtf(dx * dx + dy * dy + 1e-6f), old = i / (float)LONG, w = 1.8f + 4 * old, nx = -dy * s * w, ny = dx * s * w;
            const float t = clampf(p[i].whole / .00009f, 0, 1) * p[i].size * (i ? 1 : full) * clampf((LONG - 1 - i + full) / 8, 0, 1) * .27f * (1 - .4f * old);
            if (i) { float* o = &lines_[n++ * 10]; o[0] = p[i - 1].x; o[1] = p[i - 1].y; o[2] = p[i].x; o[3] = p[i].y; o[4] = ox; o[5] = oy; o[6] = nx; o[7] = ny; o[8] = oa; o[9] = t; } ox = nx; oy = ny; oa = t;
        }
    }
    return n;
}
