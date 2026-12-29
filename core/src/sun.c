// The sun, and the light of the sky. The sun goes round as it does in late spring at 35 degrees north, seen looking a
// little east of south, so it climbs on one side and sets on the other. Its light is swept across the grid
// one row (or column) at a time: each pixel gets what the one before it, towards the sun, let through. The same light
// is what you see, and what warms and dries things.
#include "zen.h"
enum { NONE, GROUND_, WOOD_, TREE_, LEAF_, WATER_, KINDS_, EVERY = 6 };
#define DAY 480.f  // seconds from sunrise to sunset
#define NIGHT 110.f
static const float LAT = .611f, DECL = .175f, FACING = -.42f; // radians
static float pond, hour, sx, sy, up_, power, tint[3], skylight, warm_air; static int tick;
static uint8_t kind_[CELLS], out[CELLS * 2]; static float direct[CELLS], around[CELLS], seen_d[CELLS], seen_a[CELLS], heat[CELLS];
/** How hard warm water tries to leave, against water at 25 degrees (the saturation vapour pressure of water). */
static float steam_[112];
float steam(float t) { t = clampf(t + 40, 0, 110); const int k = t; return steam_[k] + (steam_[k + 1] - steam_[k]) * (t - k); }
float dries(int c) { return steam(heat[c]); }
float sun_air(void) { return warm_air; }
float sun_warm(int c) { return heat[c]; }

static void place(void) {
    const float a = (hour - 12) * .2618f, e = asinf(clampf(sinf(LAT) * sinf(DECL) + cosf(LAT) * cosf(DECL) * cosf(a), -1, 1));
    const float az = atan2f(sinf(a) * cosf(DECL), cosf(a) * cosf(DECL) * sinf(LAT) - sinf(DECL) * cosf(LAT)); // from south, west is positive
    up_ = sinf(e); sx = cosf(e) * sinf(az - FACING); sy = -up_;
    // The lower it is, the more air its light comes through: that takes strength from it, and blue before red.
    const float deg = fmaxf(e * 57.3f, 0), air = 1 / (sinf(fmaxf(e, 0)) + .50572f * powf(deg + 6.07995f, -1.6364f)); static const float thick_[3] = { .05f, .1f, .23f };
    power = powf(.7f, powf(air, .678f)) / .7f * clampf(up_ * 14 + .5f, 0, 1); for (int k = 0; k < 3; k++) tint[k] = power * expf(-thick_[k] * (air - 1));
    skylight = clampf((e * 57.3f + 9) / 24, 0, 1); skylight *= skylight * (3 - 2 * skylight); warm_air = 16 + 6 * cosf((hour - 15) * .2618f);
}
/** How much of a whole day's light comes from each of n directions, given as angles from straight up; adds up to 1. A clear
 * sky is brightest round the sun, and fades from there as the square of the cosine (Pirk and others, Plastic Trees, 2012). */
void sun_day(int n, const float* way, float* share) {
    const float was = hour; float all = 0; for (int k = 0; k < n; k++) share[k] = 0;
    for (hour = 5; hour < 19; hour += .1f) { place(); if (up_ <= 0) continue; const float a = atan2f(sx, up_), s = power * sqrtf(sx * sx + up_ * up_); for (int k = 0; k < n; k++) { const float c = cosf(way[k] - a); share[k] += c > 0 ? s * c * c : 0; } }
    hour = was; place(); for (int k = 0; k < n; k++) all += share[k]; for (int k = 0; k < n; k++) share[k] /= all;
}
/** Daylight now, against its average over day and night together. */
float sun_now(void) { return skylight * 1.23f; }
void sun_clear(void) {
    for (int k = 0; k < 112; k++) { const float t = k - 40; steam_[k] = expf(17.67f * t / (t + 243.5f)) / expf(17.67f * 25 / 268.5f); }
    hour = 8.6f; tick = 0; place(); pond = 17; for (int c = 0; c < CELLS; c++) { seen_d[c] = seen_a[c] = 1; heat[c] = warm_air; } memset(out, 255, sizeof out);
}
static void look_(void) {
    for (int c = 0; c < CELLS; c++) {
        int k = NONE;
        if (rock[c]) k = own_tree[c] ? TREE_ : GROUND_; else if (body_at[c]) k = b[body_at[c] - 1].tree ? TREE_ : mat[b[body_at[c] - 1].mat][P_BEND_HZ] > 0 ? WOOD_ : GROUND_; else if (g_head[c] >= 0) k = light_grain(g_head[c]) ? LEAF_ : GROUND_; else if (veg[c]) k = LEAF_;
        kind_[c] = k;
    }
    for (int k = 0; k < d.n; k++) { const int c = clampi(d.y[k], 0, H - 1) * W + clampi(d.x[k], 0, W - 1); if (kind_[c] == NONE) kind_[c] = WATER_; }
}
/** What each kind of thing lets through for one pixel of the way. A cut through the ground shows some light going into it. */
static const float P_SEEN[KINDS_] = { 1, .86f, .8f, .93f, .9f, .988f };
static void passes(float* t, const float* P, int n, float far_) { for (int k = 0; k < n; k++) t[k] = powf(P[k], far_); }
/** Light from one direction: sx and sy point at where it comes from. P is what each kind of pixel lets through. */
void light_sweep(float sx, float sy, const uint8_t* kind_, const float* P, int n, float* direct) {
    float t[8]; const float ax = fabsf(sx), ay = fmaxf(-sy, .02f), l = sqrtf(ax * ax + ay * ay);
    if (ay >= ax) { // down from the top, row by row
        const float k = sx / ay; const int i = floorf(k); const float f = k - i; passes(t, P, n, l / ay); static float row[W + 8];
        for (int x = 0; x < W + 8; x++) row[x] = 1;
        for (int y = 0; y < H; y++) { float* o = &direct[y * W]; const uint8_t* q = &kind_[y * W]; for (int x = 0; x < W; x++) { const float a = row[x + 4 + i], e = row[x + 5 + i]; o[x] = a + (e - a) * f; } for (int x = 0; x < W; x++) row[x + 4] = o[x] * t[q[x]]; for (int x = 0; x < 4; x++) row[x] = row[4], row[W + 4 + x] = row[W + 3]; /* the ground goes on past the edges */ }
    } else { // in from the side the sun is on, column by column
        const float k = ay / ax; passes(t, P, n, l / ax); static float col[H + 1], next[H + 1]; const int from = sx > 0 ? W - 1 : 0; col[0] = 1; for (int y = 0; y < H; y++) col[y + 1] = col[y] * t[kind_[y * W + from]]; const int by = sx > 0 ? -1 : 1;
        for (int m = 0, x = from; m < W; m++, x += by) { for (int y = 0; y < H; y++) { const float a = col[y + 1], e = col[y], v = a + (e - a) * k; const int c = y * W + x; direct[c] = v; next[y + 1] = v * t[kind_[c]]; } memcpy(&col[1], &next[1], sizeof(float) * H); col[0] = 1; }
    }
}
/** The sky is bright all over: its light spreads as it comes down. */
static void sky_sweep(void) {
    float t[KINDS_]; passes(t, P_SEEN, KINDS_, 1.15f); static float row[W + 2]; for (int x = 0; x < W + 2; x++) row[x] = 1;
    for (int y = 0; y < H; y++) { float* o = &around[y * W]; const uint8_t* q = &kind_[y * W]; for (int x = 0; x < W; x++) o[x] = row[x] * .3f + row[x + 1] * .4f + row[x + 2] * .3f; for (int x = 0; x < W; x++) row[x + 1] = o[x] * t[q[x]]; row[0] = row[1]; row[W + 1] = row[W]; }
}
/** What you see follows in a few moments, and the ground warms and cools slowly. */
static void settle_(void) {
    pond += (warm_air + 3 * power - 2 * (1 - skylight) - pond) * EVERY * DT / 300; // deep water hardly notices day and night: cooler than the air at noon, warmer at dawn
    const float dt = EVERY * DT, warm = dt / 25; static const float gains[KINDS_] = { 0, 15, 14, 9, 7, 4 }; // degrees above the air in full sun
    for (int c = 0; c < CELLS; c++) {
        const float a = seen_d[c] += (direct[c] - seen_d[c]) * .35f, e = seen_a[c] += (around[c] - seen_a[c]) * .35f; out[c * 2] = a * 255; out[c * 2 + 1] = e * 255;
        // At night what lies open to the sky loses its warmth to it, and ends up colder than the air.
        const float air = air_warm(c); if (kind_[c] == NONE) heat[c] = air; else if (kind_[c] == WATER_) heat[c] = pond + 1.5f * power * a; else heat[c] += (air + gains[kind_[c]] * power * a - 10 * (1 - skylight) * e - heat[c]) * warm;
    }
}
EXPORT void sun_step(void) {
    hour += DT * (up_ > 0 ? 13.f / DAY : 11.f / NIGHT); if (hour >= 24) hour -= 24; if (tick % EVERY == 0) place();
    switch (tick++ % EVERY) { case 0: look_(); break; case 1: light_sweep(sx, sy, kind_, P_SEEN, KINDS_, direct); break; case 3: sky_sweep(); break; case 4: settle_(); break; }
}
EXPORT uint8_t* sun_ptr(void) { return out; }
/** For drawing: 0 and 1 where its disc is, 2 to 4 its colour and strength, 5 the light of the sky, 6 the time of day; for tests, 7 its height. */
EXPORT float sun_get(int k) { return k == 0 ? W / 2 + sx * 285 : k == 1 ? 285 + sy * 285 : k < 5 ? tint[k - 2] : k == 5 ? skylight : k == 6 ? hour : up_; }
EXPORT void sun_set(float h) { hour = h; place(); }
/** For tests: how warm a pixel is, and how much sun reaches it. */
EXPORT float warmth(int x, int y) { return in_world(x, y) ? heat[y * W + x] : 0; }
EXPORT float sunlit(int x, int y) { return in_world(x, y) ? direct[y * W + x] : 0; }
