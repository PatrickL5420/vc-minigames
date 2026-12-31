// The air. It's a fluid that can't be squeezed: the hand pushes it, warm ground lifts it, and it curls, flows over
// hills and through gaps, and dies away. It carries warmth, vapour and mist along with it. Vapour comes from water,
// soil and leaves; where the air is cooled beyond what it can hold, that turns to mist, and gives off its heat.
// The steps are those of Harris, Real-Time Cloud Simulation and Rendering (2003).
//
// The sky is a miniature, all on one scale: a pixel of it stands for 6.7 m and a second for 97, as the sun's
// day does. So lift, cooling with height and warming from the ground have their real strengths. The water isn't to
// scale: the air holds far more of it than real air would, or a garden this small could never fill a sky.
//
// Speed: every field has a margin that repeats the other end of the sky, and what's solid is a 0 or 1 to multiply by. So
// the loops have no special cases, and the compiler works through them four boxes at a time.
#include "zen.h"
#include <wasm_simd128.h>
enum { A = 4, AW = W / A, AH = H / A, HIDDEN = 40, AN = AW + HIDDEN, AS = AN + 8 }; // the size of a box of air, in pixels; and the sky out of sight, where its two ends join
#define LIFT 47.f     // px/s2 for each degree warmer than the air beside it: 9.8 m/s2 / 293 K
#define COOLS (.0098f * 6.67f) // degrees lost for each px it rises
#define SWING 6.5f    // px/s: how hard the high waves push the air up and down
#define GIVES .15f    // degrees a second a damp layer loses to a clear sky: 5 or 6 an hour
#define RH 1.f        // how much of what it can hold the damp air up there comes in with
#define APART 150.f   // px between the crests of a wave behind a hill: 2 pi x the wind / how fast stable air bobs (Stull, 17.7), 1 km
#define HOP 20.f      // px the first of them lifts the air: 130 m
#define SLIDE 11.f    // px/s between two winds that slide over each other: 0.8 m/s
#define THICK .15f    // cloud over one spot, box upon box, before it rains: about 100 g over a square metre
#define LATENT 50.f   // degrees gained when all that air at 25 degrees can hold condenses: 2.5 MJ/kg x 0.020 / 1005
#define HOLDS .4f     // px of water that a box holds at 25 degrees
#define AWAY 3000.f   // px of water in the sky of the country round the garden, to begin with
#define FIELD(n) static float n##_all[(AH + 5) * AS] __attribute__((aligned(16))); static float (*const n)[AS] = (float (*)[AS])(n##_all + 2 * AS + 4)
FIELD(u); FIELD(v); FIELD(th); FIELD(q); FIELD(c_); FIELD(p_);  // movement; warmth, as it would be at the ground's height; vapour and mist, px; pressure
FIELD(o_); FIELD(fu); FIELD(fv); FIELD(is_); FIELD(slow);       // whether a box is open; whether air can pass between two; 1 / its open sides; what leaves let through
static float leafy_[AH][AW]; static uint8_t open_[AH][AN]; static short under[AH][AW]; // the surface under a box, where there is one
static uint8_t pond_[AW]; static int tick, blowing; static float ground_ = 275, due[AW]; double vapour, away; // vapour given off, on its way into the air; and the water in the sky of the country round about
#define WRAP(i) ((i) < 0 ? (i) + AN : (i) >= AN ? (i) - AN : (i))
#define OPEN(i, j) ((j) >= 0 && (j) < AH && open_[j][i])
#define EACH for (int i = 0; i < AN; i++)
#define FAST _Pragma("clang loop vectorize(assume_safety) interleave(disable)")
static inline float temp(int i, int j) { return th[j][i] - COOLS * (ground_ - (j * A + A / 2)); }
static inline float mixf(float a, float b2, float k) { return a + (b2 - a) * k; }
static void ends(float (*f)[AS], int from, int to) { for (int j = from; j < to; j++) { memcpy(&f[j][-4], &f[j][AN - 4], 16); memcpy(&f[j][AN], &f[j][0], 16); } }

/* The sky, by height. It has three parts: air that's stirred by the ground, up to where cloud forms; the air that clouds grow in, a little
 * warmer the higher it is; and a lid of warmer, dry air. How damp it is, how high the lid lies and how strongly the air rises all drift slowly: that's the weather. */
static struct { float dew, base, lid, rise, reach, wind, tall, wet, when, drift, layer, sheet, high, far_, waves, hill; int shape, turn, only; } sky; enum { FLAT, LENS, BREAK, ICE }; void puffs_clear(void), puffs_step(float dt); static uint32_t luck = 7; static float dice(void) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return (luck >> 8) * (1 / 16777216.f); } static float eth[AH], eq[AH], ew[AH], pace[AH]; // pace: the sky's own time. High up everything happens at a tenth of the speed it does near the ground, so clouds come and go gently
static int on_, fading; static float plain, room_, stock; // whether there's weather. Without it: how damp the air is, the room in it, and how much water it keeps
static void stir_things(void); static float free_[AH], more_[AH], extra_[AH][AN]; static int layered; // how much damper than usual the high damp layer is, at each height and in each box
static float wave(float x) { const float f = floorf(x); float a = x - f; const int k = f; a = a * a * (3 - 2 * a); uint32_t h = (k * 374761393u) ^ 0x5bf03635u, g_ = ((k + 1) * 374761393u) ^ 0x5bf03635u; h = (h ^ h >> 13) * 1274126177u; g_ = (g_ ^ g_ >> 13) * 1274126177u; return mixf((h >> 16) / 65535.f, (g_ >> 16) / 65535.f, a); }
static void weather(float dt) {
    sky.when += dt; const float before = sky.layer, t = sky.when, sun = fminf(sun_now(), 1), air = sun_air();
    sky.tall = clampf((wave(t / 160 + 40) - .55f) * 3.2f, 0, 1) * sun;
    sky.dew = 13.3f + .1f * (air - 17.5f) + 1.4f * (wave(t / 260) - .5f) + .8f * sky.tall - 1.3f * sun; // the country's air
    sky.base = clampf((air - sky.dew) * 18.7f - 6, 95, 165);  // 125 m for each degree between its warmth and its dew point
    sky.wet = clampf(sky.tall * 2.2f - 1, 0, 1); sky.lid = fminf(sky.base + 18 + 16 * sky.tall + 26 * sky.wet, 215); sky.reach = 16 + 10 * sky.tall + 14 * sky.wet; // the lid is low, so clouds stay small
    sky.rise = mixf(38, 46, sky.tall) * clampf((sun - .45f) * 2.4f, 0, 1) * clampf(wave(t / 200 + 9) * 2.6f - .35f + sky.tall, 0, 1.2f); sky.wind = 4 + 4 * wave(t / 300 + 20);
    // Now and then a thin layer of damp air drifts in above the other clouds. Lying still, it makes a flat sheet; rippled by waves, it makes rows. It keeps some sun off the ground, so less air rises under it.
    sky.layer = clampf((wave(t / 210 + 77) - .42f) * 4, 0, 1) * sun * (1 - sky.wet); sky.sheet = clampf((wave(t / 260 + 55) - .5f) * 6 + .5f, 0, 1); { const float to = clampf(sky.lid + 36, 185, ground_ - 60); sky.high += (to - sky.high) * (sky.layer > .01f && sky.high > 1 ? dt / 90 : 1); } if (before <= 0 && sky.layer > 0) { static const uint8_t next[8] = { FLAT, ICE, FLAT, LENS, ICE, FLAT, BREAK, LENS }; sky.shape = sky.only ? sky.only - 1 : next[sky.turn++ & 7]; sky.hill = 0; }
    sky.rise *= 1 - sky.layer * (sky.shape != FLAT) * .85f; if (sky.shape == FLAT) sky.rise *= 1 - sky.layer * mixf(.35f, .6f, sky.sheet);
    const float dewy = steam(sky.dew - 1.5f * sky.layer * (sky.shape != FLAT)); // steady air is dry lower down, and hardly any puffy clouds form in it
    for (int j = 0; j < AH; j++) {
        const float z = ground_ - (j * A + A / 2), up = fmaxf(z - sky.base, 0), k = clampf(up / (sky.lid - sky.base), 0, 1), dry = clampf((z - sky.lid) / 20, 0, 1);
        eth[j] = air + fminf(up, 45) * .006f + up * .025f + 3.5f * clampf((z - sky.lid) / 16, 0, 1) + (1 - sun) * clampf(z, 0, 60) * .04f; // on a clear night the coldest air lies at the bottom
        // Up there the air is as damp as it can be at that height, or a little less. Set any other way, high air would be cloud already.
        eq[j] = HOLDS * fminf(dewy, mixf(1, .67f, k) * (1 - .5f * dry) * (1 - .16f * clampf((z - 25) / 40, 0, 1) * (1 - clampf(sun * 1.5f, 0, 1))) * steam(eth[j] - COOLS * z)); // at night nothing sends air up, and cloud dries out
        pace[j] = mixf(1, .1f, clampf((z - 30) / 40, 0, 1)); ew[j] = sky.wind * (.4f + .6f * sun) * clampf(z / 150, .1f, 1.6f);
        const float over = z - sky.high; free_[j] = 0; // two winds, one over the other
        if (sky.shape == BREAK) { ew[j] += sky.layer * SLIDE * .5f * tanhf((over - 6) / 7); free_[j] = sky.layer * clampf(2 - fabsf(over - 6) / 22, 0, 1); } else if (sky.shape == ICE) ew[j] += sky.layer * 6 * tanhf((over + 20) / 16);
    }
}

static float gust_at(int n, float x, float y), breeze_at(int n, float x, float y); static int gusty, breezy;
int air_moving(void) { return blowing || gusty || breezy; }
static float at_(float (*f)[AS], float x, float y, int rows) { y = clampf(y, 0, rows - 1.001f); x = x < 0 ? x + AN : x >= AN ? x - AN : x; const int i = x, j = y; const float a = x - i, e = y - j; return mixf(mixf(f[j][i], f[j][i + 1], a), mixf(f[j + 1][i], f[j + 1][i + 1], a), e); }
static inline float at_u(float x, float y) { return at_(u, x, y - .5f, AH); }
static inline float at_v(float x, float y) { return at_(v, x - .5f, y, AH + 1); }
/** The wind at a point, px a second. */
void air_sample(float x, float y, float* a, float* e) { *a = *e = 0; x = clampf(x, 0, W - 1); if (blowing) { *a = at_u(x / A, y / A); *e = at_v(x / A, y / A); } if (gusty) { *a += gust_at(0, x, y); *e += gust_at(1, x, y); } if (breezy) { *a += breeze_at(0, x, y); *e += breeze_at(1, x, y); } }

/* The hand's gust. It's kept apart from the rest of the air: it sways, rustles and carries whatever it passes, and is gone a moment later,
 * so waving about doesn't tear up clouds and mist. Only a little of it, and only low down, moves the air itself. */
static float gust[2][AH][AW];
static float gust_at(int n, float x, float y) { x = clampf(x / A - .5f, 0, AW - 1.001f); y = clampf(y / A - .5f, 0, AH - 1.001f); const int i = x, j = y; const float a = x - i, e = y - j; return mixf(mixf(gust[n][j][i], gust[n][j][i + 1], a), mixf(gust[n][j + 1][i], gust[n][j + 1][i + 1], a), e); }
/** Something moving through the air drags it along. */
void air_push(float x, float y, float r, float vx, float vy, float k) {
    const float R = r / A, X = x / A, Y = y / A; gusty = 150;
    for (int j = clampi(Y - R - 1, 0, AH - 1); j <= clampi(Y + R + 1, 0, AH - 1); j++) for (int i = clampi(X - R - 1, 0, AW - 1); i <= clampi(X + R + 1, 0, AW - 1); i++) {
        const float a = i + .5f - X, e = j + .5f - Y, w = 1 - (a * a + e * e) / (R * R); if (w <= 0 || !open_[j][i]) continue;
        gust[0][j][i] += (vx * .5f - gust[0][j][i]) * k * w; gust[1][j][i] += (vy * .5f - gust[1][j][i]) * k * w;
        if (!on_) continue; const float low = clampf((90 - (ground_ - j * A)) / 50, 0, 1) * .05f * k * w; u[j][i] += (vx * .3f - u[j][i]) * low * fu[j][i]; v[j][i] += (vy * .3f - v[j][i]) * low * fv[j][i];
    }
}
static void gust_step(void) { if (!gusty) return; const float k = --gusty ? expf(-2.6f * DT) : 0; for (int n = 0; n < 2; n++) for (int j = 0; j < AH; j++) FAST for (int i = 0; i < AW; i++) gust[n][j][i] *= k; }

/* The garden's own wind: soft breezes that come and go, turn round and die down. It's laid over the hills rather than solved for, which costs
 * next to nothing: it follows the ground, runs faster where a hill leaves it less room, slows towards the ground as wind over short grass
 * does (the logarithmic profile), and is weak behind banks and trees. A gust is a stretch of faster air that travels with the wind, as
 * Taylor's hypothesis has it, so you see it cross: one tree, then the pond, then the next tree. */
#define BREEZE 46.f // px/s well above the ground: 1.7 m/s, and nearly twice that in a gust. That's Beaufort 2, a light breeze: leaves rustle, and small wavelets run over water
#define ROUGH .6f   // px: grass, 2 cm
#define SMOOTH .005f // px: open water, 0.2 mm, so the wind runs faster just above a pond
static float wind_[2][AH][AW], when_, run_, ease_; static int breeze_on = 1;
static float breeze_at(int n, float x, float y) { x = clampf(x / A - .5f, 0, AW - 1.001f); y = clampf(y / A - .5f, 0, AH - 1.001f); const int i = x, j = y; const float a = x - i, e = y - j; return mixf(mixf(wind_[n][j][i], wind_[n][j][i + 1], a), mixf(wind_[n][j + 1][i], wind_[n][j + 1][i + 1], a), e); }
/** The wind high over the garden, which is what blows far off. Your hand's is left out. */
float breeze_over(float x) { return breeze_at(0, x, 14); }
/** Switches the garden's own wind on or off, for anyone who has asked for less motion. It dies down over a few seconds. */
EXPORT void air_breeze(int on) { breeze_on = on; }
/** For tests: the wind at a point. */
EXPORT float air_at(int n, float x, float y) { float a, e; air_sample(x, y, &a, &e); return n ? e : a; }
static void breeze_step(void) {
    enum { SLOW = 4 }; static int turn; if (++turn % SLOW) return; const float dt = SLOW * DT; ease_ = clampf(ease_ + (breeze_on ? dt / 8 : -dt / 3), 0, 1); if (ease_ <= 0) { if (breezy) memset(wind_, 0, sizeof wind_); breezy = 0; return; }
    when_ += dt; const float way = clampf((wave(when_ / 80 + 300) - .5f) * 24, -1, 1), lull = .3f + .7f * clampf(wave(when_ / 19 + 500) * 1.7f - .3f, 0, 1), mean = BREEZE * way * lull * ease_; run_ += BREEZE * 1.2f * way * dt; breezy = 1;
    static float top[AW], prof[2][AH + 1]; static int begun; if (!begun) { begun = 1; for (int z = 0; z <= AH; z++) { prof[0][z] = logf((z + .5f) * A / ROUGH + 1) / logf(200 / ROUGH + 1); prof[1][z] = logf((z + .5f) * A / SMOOTH + 1) / logf(200 / SMOOTH + 1); } }
    static short first[AW]; float all = 0; for (int i = 0; i < AW; i++) { int j = 0; while (j < AH && open_[j][i]) j++; first[i] = j; top[i] = j; all += (float)j / AW; }
    for (int q = 0; q < 2; q++) { for (int i = 1; i < AW; i++) top[i] += (top[i - 1] - top[i]) * .7f; for (int i = AW - 2; i >= 0; i--) top[i] += (top[i + 1] - top[i]) * .7f; } // it glides over small bumps
    static float let[AH], gusts[AW]; for (int j = 0; j < AH; j++) let[j] = 1; for (int i = 0; i < AW; i++) gusts[i] = .15f + 1.25f * wave((i * A - run_) / 130) + .45f * wave((i * A - run_) / 43 + 70);
    for (int n = 0; n < AW; n++) {
        const int i = mean > 0 ? n : AW - 1 - n; const float slope = (top[i < AW - 1 ? i + 1 : i] - top[i ? i - 1 : 0]) * .5f, s = mean * gusts[i] * clampf(all / fmaxf(top[i], 1), .7f, 1.4f);
        for (int j = 0; j < AH; j++) {
            if (j >= first[i]) { let[j] = .2f; wind_[0][j][i] = wind_[1][j][i] = 0; continue; } // and it doesn't reach under a ledge
            let[j] += (1 - let[j]) * (A / 80.f); if (leafy_[j][i] > 0) let[j] *= 1 - .09f * fminf(leafy_[j][i], 1);
            const float z = first[i] - j - .5f, a = s * prof[pond_[i] != 0][(int)z] * let[j]; wind_[0][j][i] = a; wind_[1][j][i] = a * clampf(slope, -1, 1) * clampf(1 - z * A / 160, 0, 1);
        }
    }
}

/** The box of air at a pixel, or the nearest one above it. */
static float *const Q = &q_all[2 * AS + 4], *const C = &c__all[2 * AS + 4]; // the same, as one long row
static int box_at(int c) { const int i = c % W / A; for (int j = c / W / A; j >= 0; j--) if (open_[j][i]) return j * AS + i; return -1; }
/** Vapour given off at a pixel. */
void air_give(int c, float px) { if (!on_) { away += px; return; } const int k = c >= 0 && c < CELLS ? box_at(c) : -1; if (k < 0) vapour += px; else Q[k] += px; }
/** Vapour taken out of the air there: as much as there is, up to px. */
float air_take(int c, float px) { if (!on_) { px = fminf(px, away * .5f); away -= px; return px; } const int k = box_at(c); if (k < 0) return 0; px = fminf(px, Q[k] * .5f); Q[k] -= px; return px; }
/** How damp the air is there, as a share of what air at 25 degrees can hold. */
float air_damp(int c) { if (!on_) return plain; const int k = box_at(c); return k < 0 ? .6f : Q[k] / HOLDS; }
/** How much more the air there can still take up, 0 to 1. */
float air_room(int c) { if (!on_) return room_; const int k = box_at(c); return k < 0 ? 0 : clampf((1.02f - Q[k] / (HOLDS * steam(temp(k % AS, k / AS)))) * 4, 0, 1); }
/** How warm the air is there; inside the ground, what it is on the whole. */
float air_warm(int c) { if (!on_) return sun_air(); const int i = c % W / A, j = c / W / A; return open_[j][i] ? temp(i, j) : sun_air(); }
/** Dew and mist that have settled on the pond by this column: its surface takes them up. */
float* air_due(int x) { return &due[clampi(x / A, 0, AW - 1)]; }
static double held(void) { double t = 0; for (int j = 0; j < AH; j++) { float a = 0; EACH a += q[j][i] + c_[j][i]; t += a; } return t; }
static float brim[AW], next[AW]; // rain that has gathered over each place, as a share of the next drop
double air_water(void) { double t = vapour + away + held() + rain_water() + ice_water() + steam_water(); for (int i = 0; i < AW; i++) t += due[i]; return t; }

static void walls(void) {
    static int surface[AN];
    for (int i = 0; i < AW; i++) { surface[i] = AH; }
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) {
        int full = 0; float leaves = 0;
        for (int y = 1; y < A; y += 2) for (int x = 0; x < A; x++) { int c = (j * A + y) * W + i * A + x; full += (rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !b[body_at[c] - 1].tree); leaves += veg[c] != 0 || own_tree[c]; }
        const int is = full < A && liquid_touch(i * A + A / 2, j * A + A / 2) < .5f; leafy_[j][i] = leaves / (2 * A);
        if (is && !open_[j][i]) { // it has just opened: air like that beside it moves in
            float t = 0, damp = 0; int n = 0; const int at[3][2] = { { i, j - 1 }, { i - 1, j }, { i + 1, j } }; for (int k = 0; k < 3; k++) if (at[k][0] >= 0 && at[k][0] < AW && OPEN(at[k][0], at[k][1])) { t += th[at[k][1]][at[k][0]]; damp += q[at[k][1]][at[k][0]]; n++; }
            th[j][i] = n ? t / n : eth[j]; if (n) { q[j][i] = damp / n; vapour -= damp / n; }
        }
        open_[j][i] = is;
        // Filled by something: the air it held makes room by moving everything else a little, not by being squeezed into the next box.
        if (!is && q[j][i] + c_[j][i] != 0) { vapour += q[j][i] + c_[j][i]; q[j][i] = c_[j][i] = 0; }
        if (!is && surface[i] == AH) surface[i] = j; else if (is) surface[i] = AH;
    }
    // Out of sight, the ground runs from the height it has at one edge to the height at the other.
    for (int k = 0; k < HIDDEN; k++) { const int i = AW + k; surface[i] = clampi(surface[AW - 1] + (surface[0] - surface[AW - 1]) * (k + 1) / (HIDDEN + 1), 4, AH);
        for (int j = 0; j < AH; j++) { const int is = j < surface[i]; if (is && !open_[j][i]) th[j][i] = eth[j]; open_[j][i] = is; if (!is) { vapour += q[j][i] + c_[j][i]; q[j][i] = c_[j][i] = 0; } } }
    for (int j = 0; j < AH; j++) EACH o_[j][i] = open_[j][i]; ends(o_, 0, AH);
    for (int j = 0; j <= AH; j++) for (int i = 0; i <= AN; i++) { fu[j][i] = j < AH ? o_[j][i] * o_[j][i - 1] : 0; fv[j][i] = o_[j][i] * o_[j - 1][i]; if (!fv[j][i]) v[j][i] = 0; if (!fu[j][i]) u[j][i] = 0; }
    for (int j = 0; j < AH; j++) EACH { const float n = fu[j][i] + fu[j][i + 1] + fv[j][i] + fv[j + 1][i]; is_[j][i] = o_[j][i] && n ? 1 / n : 0; slow[j][i] = i < AW ? leafy_[j][i] : ground_ - j * A < 40 ? .33f : 0; } memcpy(slow[AH], slow[AH - 1], AN * sizeof(float));
    // The surface each box touches: the first thing below it, if that's near.
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) { under[j][i] = 0; if (!j) pond_[i] = 0; if (!open_[j][i] || OPEN(i, j + 1)) continue; for (int y = j * A + 1; y < (j + 2) * A && y < H; y++) { const int c = y * W + i * A + A / 2; if ((rock[c] && !own_tree[c]) || resting[c] || liquid_touch(i * A + A / 2, y) > .4f) { under[j][i] = y; pond_[i] = !rock[c] && !resting[c]; break; } } }
}

// Without weather there's no moving air but the hand's gusts, and all the sky's water is one amount. What dries off the garden goes there, and what's too much
// settles again as dew, as much on each stretch of ground as on each stretch of pond, so nothing dries up or is lost. Where there's next to no
// water at all, damp air still comes in from the country round about, and is counted.
static void sweep(void) { double t = 0; for (int j = 0; j < AH; j++) EACH { t += q[j][i] + c_[j][i]; q[j][i] = c_[j][i] = 0; } away += t; }
static void hush(void) { sweep(); away += ice_water(); ice_clear(); puffs_clear(); memset(u_all, 0, sizeof u_all); memset(v_all, 0, sizeof v_all); memset(p__all, 0, sizeof p__all); memset(brim, 0, sizeof brim); sky.wet = 0; blowing = fading = 0; }
static void calm_step(void) {
    enum { SLOW = 3 }; if (tick % 12 == 0) walls(); const int turn = tick++ % SLOW; away += vapour; vapour = 0;
    if (turn == 0) {
        const float air = sun_air(); plain = steam(13.3f + .1f * (air - 17.5f) - 1.3f * fminf(sun_now(), 1)); room_ = clampf((1.02f - plain / steam(air)) * 4, 0, 1);
        int n = 0; for (int i = 0; i < AW; i++) n += pond_[i] != 0; const double over = away - stock;
        // Open water gives up a little too, and ground that has dried takes it in. What the ground can't hold drains back underneath.
        if (n) { double took = 0; for (int i = 0; i < AW; i++) if (!pond_[i]) took += soak_in(i * A + (int)(rndf() * A), .16f * SLOW * DT); for (int i = 0; i < AW; i++) if (pond_[i]) due[i] -= took / n; }
        if (over > 0) { const float each = over * SLOW * DT / 10 / AW; for (int i = 0; i < AW; i++) if (pond_[i]) { due[i] += each; away -= each; } else away -= soak_in(i * A + (int)(rndf() * A), each); }
        if (away < 60) { const float t = .5f * SLOW * DT; away += t; poured[water] += t; abroad += t; }
    }
    if (fading && turn == 1) { // what was in the sky thins out over several seconds
        const float k = expf(-.45f * SLOW * DT); double t = 0; for (int j = 0; j < AH; j++) EACH { t += q[j][i] + c_[j][i] * (1 - k); q[j][i] = 0; c_[j][i] *= k; } away += t;
        puffs_step(SLOW * DT); ice_step(SLOW * DT, 0, sky.high); if ((fading > 1 || !rain_water()) && --fading == 0) hush();
    }
    gust_step(); breeze_step(); rain_step(); if (gusty || breezy) stir_things();
}
/** Switches the weather on or off. Clouds fade out, and form anew. */
EXPORT void air_weather(int on) {
    if (on == on_) return; on_ = on; if (!stock && !away) return; // no world yet
    if (!on) { stock = away + vapour + held() + ice_water(); blowing = 0; fading = 240; return; }
    away += vapour; vapour = 0; const int new_ = !fading; fading = 0; tick = 0; weather(0); walls();
    for (int j = 0; j < AH; j++) EACH { if (new_) { th[j][i] = eth[j]; u[j][i] = ew[j] * fu[j][i]; } const float t = open_[j][i] ? fmaxf(eq[j] * .98f - q[j][i], 0) : 0; q[j][i] += t; away -= t; } ends(u, 0, AH);
}

/** A new world's air. */
void air_start(void) {
    int top = 0; for (int x = 0; x < W; x += 8) { int y = 0; while (y < H - 1 && !solid_at(x, y)) y++; top += y; }
    ground_ = clampf(top / (W / 8), 160, 340); sky.when = (int)(rndf() * 4000); when_ = sky.when; run_ = ease_ = 0; weather(0); memset(open_, 0, sizeof open_); walls();
    for (int j = 0; j < AH; j++) EACH { th[j][i] = eth[j]; u[j][i] = ew[j] * fu[j][i]; if (open_[j][i]) { q[j][i] = eq[j] * .98f; poured[water] += q[j][i]; } } away = AWAY; poured[water] += AWAY; ends(u, 0, AH); if (!on_) { stock = AWAY + held(); hush(); }
}
void air_clear(void) {
    memset(u_all, 0, sizeof u_all); memset(v_all, 0, sizeof v_all); memset(q_all, 0, sizeof q_all); memset(c__all, 0, sizeof c__all); memset(p__all, 0, sizeof p__all); memset(o__all, 0, sizeof o__all); memset(open_, 0, sizeof open_); memset(due, 0, sizeof due);
    memset(&sky, 0, sizeof sky); vapour = away = 0; tick = blowing = gusty = breezy = 0; memset(gust, 0, sizeof gust); memset(wind_, 0, sizeof wind_); memset(more_, 0, sizeof more_); memset(extra_, 0, sizeof extra_); puffs_clear(); rain_clear(); ice_clear(); memset(brim, 0, sizeof brim); memset(next, 0, sizeof next); fading = 0; stock = 0;
}

/** What the air takes from what it touches, and gives back. */
static void touch(float dt) {
    // What rots, or was let go of all at once, passes into the air little by little, all along the ground.
    if (fabs(vapour) > 1e-6) { int n = 0; for (int j = 1; j < AH; j++) for (int i = 0; i < AW; i++) n += under[j][i] != 0; if (n) { const float each = vapour * fminf(dt / (vapour > 0 ? 15 : 3), 1) / n; double left = vapour; for (int j = 1; j < AH; j++) for (int i = 0; i < AW; i++) if (under[j][i]) { const float t = fmaxf(each, -q[j][i] * .5f); q[j][i] += t; left -= t; } vapour = left; } }
    float ground = 0; int n = 0;
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) if (open_[j][i]) {
        const int y = under[j][i], c = (y ? y : j * A + A / 2) * W + i * A + A / 2;
        if (y) { const float t = sun_warm(c); th[j][i] += (t - temp(i, j)) * (t > temp(i, j) ? .07f : .14f) * dt; ground += t; n++;
            // Mist that touches the ground wets it.
            if (c_[j][i] > 0) { float t = c_[j][i] * .12f * dt; const int g_ = g_head[c]; if (g_ >= 0) { const float room = fmaxf(mat[g.mat[g_]][P_PORES] - g.wet[g_], 0); t = fminf(t, room); g.wet[g_] += t; c_[j][i] -= t; } else if (!rock[c]) { due[i] += t; c_[j][i] -= t; } }
        }
        if (leafy_[j][i] > 0) { const int e = (j * A + A / 2) * W + i * A + A / 2; th[j][i] += (sun_warm(e) - temp(i, j)) * .03f * leafy_[j][i] * dt; }
    }
    if (n) for (int i = AW; i < AN; i++) for (int j = AH - 1; j >= 0; j--) if (open_[j][i]) { th[j][i] += (ground / n - temp(i, j)) * .05f * dt; break; }
}

/** The country round the garden. What the sky is like there is kept up by air from in front, behind and out of sight, and its water is counted: what the
 * garden's air takes in comes out of the country's sky, and what the country gets too much of runs back into the pond. */
static void beyond(float dt) {
    weather(dt); double got = 0; const float night = fmaxf(1 - sun_now(), .8f * clampf(1 - sky.rise / 35, 0, 1)); /* when nothing lifts the air, by night or in a quiet spell, stray plumes are soon worn away */ const float plenty = clampf(away / 300, 0, 1);
    for (int j = 0; j < AH; j++) {
        const float z = ground_ - (j * A + A / 2), high = clampf((z - 30) / 40, 0, 1); float n = 0, warm = 0, damp = 0, along = 0, in = 0;
        FAST EACH { n += o_[j][i]; warm += th[j][i] * o_[j][i]; damp += q[j][i] + c_[j][i]; along += u[j][i]; } if (!n) continue; warm /= n; damp /= n; along /= AN;
        // The sky as a whole is kept to the time of day, not each cloud.
        float more = (eq[j] + more_[j] - damp) * (high / 40 + 1 / 60.f) * dt; if (more > 0) more *= plenty; const float t = (eth[j] - warm) * dt / 30 * high, near = dt / 90, want = ew[j], w1 = (want - along) * dt / mixf(6, 2, free_[j]) * high, w2 = dt / mixf(12, 2.5f, high) * (1 - .96f * free_[j]), e = eth[j], damp_ = eq[j];
        // Air from in front and behind, which a flat sky hasn't got, mixes into whatever isn't rising: old cloud is worn away, and what feeds it is spared.
        const float up = fmaxf(z - sky.base, 0), side = (z < sky.base ? .35f * mixf(.12f, 1, fminf(sun_now(), 1)) * clampf((z - 12) / 20, 0, 1) : mixf(.06f, .1f, sky.tall) * clampf(up / 60, .5f, 2.2f) + .25f * high * night) * dt * pace[j], spare = z < sky.base ? 0 : .85f * (1 - night), hard = 1 / ((5 + .22f * up) * pace[j]);
        FAST EACH {
            const float is = o_[j][i], r = fminf(fmaxf(-.5f * (v[j][i] + v[j + 1][i]) * hard, 0), 1), k = side * (1 - spare * r) * is, had = q[j][i] + c_[j][i], a = fmaxf(q[j][i] + more * is, 0);
            const float d_ = damp_ + extra_[j][i]; q[j][i] = a + (d_ - a) * k * (d_ > a ? plenty : 1); c_[j][i] *= 1 - k; in += q[j][i] + c_[j][i] - had;
            th[j][i] += t + (e - th[j][i]) * (near + k); u[j][i] += (w1 + (want - u[j][i]) * w2) * fu[j][i];
        }
        got += in;
    }
    away -= got; const double over = away - AWAY; if (over > 0) { int n = 0; for (int i = 0; i < AW; i++) n += pond_[i]; if (n) { const float r = over * fminf(dt / 20, 1); for (int i = 0; i < AW; i++) if (pond_[i]) due[i] += r / n; away -= r; } }
    // Warm ground sends air up in gentle currents, which drift with the wind, grow and die. A small cloud forms at the top of each, and most of the sky stays clear.
    enum { CURRENTS = 8 }; static float way[AN]; sky.drift += sky.wind * (.4f + .6f * fminf(sun_now(), 1)) * clampf(sky.base / 150, .1f, 1.6f) * dt; const float R = AN / (float)CURRENTS;
    for (int i = 0; i < AN; i++) { float x = (i * A - sky.drift) / A; x -= floorf(x / AN) * AN; const int k = clampi(x / R, 0, CURRENTS - 1); const float size = clampf(-.3f + .4f * sky.wet + 1.3f * sinf(sky.when * (.017f + .004f * k) + k * 2.1f), 0, 1), y = (x / R - k - .5f - .22f * sinf(k * 5.3f + 1)) * (4.7f + 1.1f * sinf(k * 3.7f)) * (1 - .4f * sky.wet); way[i] = size * expf(-y * y * y * y); }
    if (sky.rise > 0) for (int j = 1; j < AH; j++) { const float z = ground_ - j * A, slow_ = pace[j < AH ? j : AH - 1], up = sky.rise * slow_ * 2.2f * clampf((z - 14) / 40, 0, 1) * clampf((sky.base + sky.reach - z) / 14, 0, 1), k = fminf(1, 1.2f * slow_ * dt); if (up > 0) FAST EACH v[j][i] += (-up * way[i] - v[j][i]) * way[i] * k * fv[j][i]; }
}

/* A damp layer high up. All that comes in from the country is vapour, never cloud: patches of air that hold almost all they can at their height.
 * What condenses is up to the air. The damp air slowly gives its heat off to the clear sky above until some of it condenses. What else happens there gives the cloud its shape:
 * FLAT: nothing, which makes an even sheet; or waves pass along it, so it cools and clouds over on each crest and clears in each trough: rows (altocumulus undulatus).
 * LENS: the wind goes over the garden's highest hill and bobs up and down behind it. The wave stands still and the air streams through: cloud forms on the way up and clears on the way down.
 * BREAK: a faster wind slides over a slower one. Nothing pushes the air into shape here: the two roll up by themselves (Kelvin and Helmholtz), 6 to 11 times as far apart as the layer between them is thick.
 * ICE: small damp heads, out of which crystals fall into slower wind (ice.c). */
static float hill(void) { // the middle of the highest ground
    float top = AH, at = 0; int n = 0; static short y[AW]; for (int i = 0; i < AW; i++) { y[i] = AH; for (int j = 0; j < AH; j++) if (under[j][i]) { y[i] = j; break; } top = fminf(top, y[i]); }
    for (int i = 0; i < AW; i++) if (y[i] <= top + 1) at += i, n++; return n ? at / n * A : 0;
}
static void layer(float dt) {
    if (layered) { memset(more_, 0, sizeof more_); memset(extra_, 0, sizeof extra_); layered = 0; }
    const int K = sky.shape, row = clampi((ground_ - sky.high) / A, 0, AH - 1); float wind = 0; FAST EACH wind += u[row][i]; wind /= AN; /* it rides the wind there is */ sky.far_ += wind * dt; sky.waves += (wind + 2.5f) * dt;
    if (sky.layer <= .01f) return; if (!sky.hill) sky.hill = hill();
    static float patch[AN], lift[AN], bend[AN]; const float once = 6.2832f / AN, slow_ = sky.when * .006f; double got = 0; const float plenty = clampf(away / 300, 0, 1); layered = 1;
    for (int i = 0; i < AN; i++) {
        const float x = (i - sky.far_ / A) * once, y = (i - sky.waves / A) * once; bend[i] = 3 * sinf(5 * x) + 2 * sinf(17 * x + 2); lift[i] = 0;
        if (K == FLAT) { patch[i] = clampf(mixf(.5f, .12f, sky.sheet) + sinf(2 * x + 1 + slow_) + .35f * sinf(5 * x + 2 - slow_) + .22f * sinf(13 * x) + .15f * sinf(29 * x + 1), 0, 1);
            lift[i] = SWING * (1 - .85f * sky.sheet) * cosf(20 * y + .9f * sinf(3 * y + 1) + .4f * sinf(7 * y)); } // a crest every 40 px or so, 270 m
        else if (K == LENS) { float e = i * A - sky.hill + 20; e -= floorf(e / (AN * A)) * AN * A; const float k = 6.2832f / APART; bend[i] = 0; // how far behind the hill
            patch[i] = clampf(e / 30, 0, 1) * clampf((2.6f * APART - e) / 60, 0, 1); lift[i] = -HOP * k * wind * expf(-e / (5 * APART)) * sinf(k * (e - .45f * APART)) * 1.5f; }
        else if (K == BREAK) { patch[i] = clampf(.5f + 1.5f * sinf(2 * x + 1) + .3f * sinf(5 * x), 0, 1); bend[i] = 7; }
        else patch[i] = clampf(2 * (sinf(5 * x + 1.5f * sinf(2 * x)) + .5f * sinf(3 * x + 1) + .3f * sinf(23 * x) - .5f), 0, 1);
        patch[i] *= sky.layer; if (K != LENS) lift[i] *= patch[i];
    }
    const float full = K == FLAT ? mixf(1.6f, 1.7f, sky.sheet) : K == LENS ? 1.5f : K == ICE ? 1.6f : 2.f, thin = K == FLAT ? mixf(1 / 8.f, 1 / 5.f, sky.sheet) : K == LENS ? 1 / 5.f : K == BREAK ? 1 / 8.f : 1 / 6.f, apart = K == LENS ? 10 : 0, rh = K == LENS ? 1.004f : RH, fills = K == BREAK ? 1.5f : 2.5f, gives = GIVES * (K == FLAT ? mixf(.5f, .8f, sky.sheet) : K == LENS ? 0 : K == ICE ? .3f : 1);
    for (int j = 1; j < AH; j++) {
        const float z = ground_ - (j * A + A / 2) - sky.high; if (fabsf(z) > 30) continue; float warm = 0; FAST EACH warm += th[j][i]; warm /= AN;
        const float near_ = 1 - z * z / 900, most = HOLDS * steam(warm - COOLS * (z + sky.high)), most_ = 1 / most, up = K == BREAK || K == ICE ? 0 : fminf(1, 1.2f * dt), cool = gives * dt; const float gap = fmaxf(most * rh - eq[j], 0); float in = 0, share = 0;
        FAST EACH {
            const float w = patch[i] * clampf(full - fabsf(fabsf(z + bend[i]) - apart) * thin, 0, 1) * o_[j][i], has = (q[j][i] + c_[j][i]) * most_, a = fmaxf((rh - has) * most * (.02f + fills * plenty * clampf((rh - has) * 60, 0, 1)) * dt * w, -q[j][i]); q[j][i] += a; in += a; share += w; extra_[j][i] = w * gap;
            th[j][i] -= (clampf(q[j][i] * most_ * 5 - 4, 0, 1) * cool + (th[j][i] - warm) * .02f * dt) * w;
            v[j][i] += (-lift[i] * near_ - v[j][i]) * patch[i] * near_ * up * fv[j][i];
        }
        got += in; more_[j] = share / AN * gap;
    }
    away -= got;
}

/** Warm and damp air is light, and mist and rain weigh it down. */
static void rise(float dt) {
    static float light[2][AN], load[AH][AN]; int now = 0; memset(load, 0, sizeof load); rain_load(load[0], A, AN);
    for (int j = 0; j < AH; j++, now ^= 1) { float *l = light[now], *above = light[now ^ 1], all = 0, n = 0; FAST EACH { l[i] = th[j][i] + (3.5f * q[j][i] - 6 * (c_[j][i] + load[j][i])) * (1 / HOLDS); all += l[i] * o_[j][i]; n += o_[j][i]; } all = n ? all / n : 0; FAST EACH l[i] -= all;
        const float lift = LIFT * dt * pace[j] * pace[j];
        if (j) FAST EACH v[j][i] -= fminf(fmaxf((l[i] + above[i]) * .5f, -6), 6) * lift * fv[j][i]; }
}

/** One row of a field, moved along: each place gets what was upstream of it. a and e are the wind there, times the time. */
static void upstream(float (*f)[AS], float* out, int j, const float* a, const float* e, int rows) {
    const v128_t top = wasm_f32x4_splat(rows - 1.001f), most = wasm_f32x4_splat(2.9f), least = wasm_f32x4_splat(-2.9f), wide = wasm_i32x4_splat(AS), four = wasm_f32x4_splat(4), row = wasm_f32x4_splat(j); const float* base = &f[0][-4];
    v128_t at = wasm_f32x4_make(4, 5, 6, 7);
    for (int i = 0; i < AN; i += 4, at = wasm_f32x4_add(at, four)) {
        const v128_t x = wasm_f32x4_sub(at, wasm_f32x4_pmax(least, wasm_f32x4_pmin(most, wasm_v128_load(a + i)))), y = wasm_f32x4_pmax(wasm_f32x4_splat(0), wasm_f32x4_pmin(top, wasm_f32x4_sub(row, wasm_v128_load(e + i))));
        const v128_t X = wasm_i32x4_trunc_sat_f32x4(x), Y = wasm_i32x4_trunc_sat_f32x4(y), k = wasm_i32x4_add(X, wasm_i32x4_mul(Y, wide)), s = wasm_f32x4_sub(x, wasm_f32x4_convert_i32x4(X)), t = wasm_f32x4_sub(y, wasm_f32x4_convert_i32x4(Y));
        const float *p0 = base + wasm_i32x4_extract_lane(k, 0), *p1 = base + wasm_i32x4_extract_lane(k, 1), *p2 = base + wasm_i32x4_extract_lane(k, 2), *p3 = base + wasm_i32x4_extract_lane(k, 3);
        const v128_t a0 = wasm_v128_load64_lane(p1, wasm_v128_load64_zero(p0), 1), a1 = wasm_v128_load64_lane(p3, wasm_v128_load64_zero(p2), 1), b0 = wasm_v128_load64_lane(p1 + AS, wasm_v128_load64_zero(p0 + AS), 1), b1 = wasm_v128_load64_lane(p3 + AS, wasm_v128_load64_zero(p2 + AS), 1);
        const v128_t l = wasm_i32x4_shuffle(a0, a1, 0, 2, 4, 6), r = wasm_i32x4_shuffle(a0, a1, 1, 3, 5, 7), bl = wasm_i32x4_shuffle(b0, b1, 0, 2, 4, 6), br = wasm_i32x4_shuffle(b0, b1, 1, 3, 5, 7);
        const v128_t m = wasm_f32x4_add(l, wasm_f32x4_mul(wasm_f32x4_sub(r, l), s)), n = wasm_f32x4_add(bl, wasm_f32x4_mul(wasm_f32x4_sub(br, bl), s));
        wasm_v128_store(out + i, wasm_f32x4_add(m, wasm_f32x4_mul(wasm_f32x4_sub(n, m), t)));
    }
}

static void flow(float dt) {
    const float d_ = dt / A; ends(u, 0, AH); ends(v, 0, AH + 1);
    // It carries its own movement along,
    static float nu[AH][AN] __attribute__((aligned(16))), nv[AH + 1][AN] __attribute__((aligned(16))), a[AN] __attribute__((aligned(16))), e[AN] __attribute__((aligned(16)));
    for (int j = 0; j < AH; j++) { FAST EACH { a[i] = u[j][i] * d_; e[i] = (v[j][i - 1] + v[j][i] + v[j + 1][i - 1] + v[j + 1][i]) * .25f * d_; } upstream(u, nu[j], j, a, e, AH); }
    for (int j = 0; j <= AH; j++) { const int t = j ? j - 1 : 0, b_ = j < AH ? j : AH - 1; FAST EACH { a[i] = (u[t][i] + u[t][i + 1] + u[b_][i] + u[b_][i + 1]) * .25f * d_; e[i] = v[j][i] * d_; } upstream(v, nv[j], j, a, e, AH + 1); }
    // stops at whatever is solid, is slowed by leaves, and dies away.
    for (int j = 0; j <= AH; j++) { const float high = clampf((ground_ - j * A - 30) / 40, 0, 1), die = expf(-mixf(.45f, .4f, high) * (1 - .96f * free_[j < AH ? j : AH - 1]) * dt), drag = 3 * dt, still = j < 7 ? 1 - 2 * dt : 1;
        if (j < AH) FAST EACH u[j][i] = nu[j][i] * fu[j][i] * die * (1 - drag * slow[j][i]); FAST EACH v[j][i] = nv[j][i] * fv[j][i] * die * still * (1 - drag * slow[j][i]); }
    // Small curls, which boxes this big smooth away, are put back (vorticity confinement).
    static float curl[3][AS]; float *w[3] = { curl[0] + 4, curl[1] + 4, curl[2] + 4 }; ends(u, 0, AH); ends(v, 0, AH + 1);
    const int low = clampi((ground_ - 45) / A, 4, AH - 2);
    for (int j = 0; j < low + 1; j++) { float* t = w[0]; w[0] = w[1]; w[1] = w[2]; w[2] = t; const int t_ = j ? j - 1 : 0;
        FAST EACH t[i] = .25f * (v[j][i + 1] + v[j + 1][i + 1] - v[j][i - 1] - v[j + 1][i - 1]) - .25f * (u[j + 1][i] + u[j + 1][i + 1] - u[t_][i] - u[t_][i + 1]); t[-1] = t[AN - 1]; t[AN] = t[0];
        if (j >= 2) { const float *up = w[0], *m = w[1], *b_ = w[2]; const int y = j - 1; const float k = dt * pace[y]; FAST EACH { const float gx = fabsf(m[i + 1]) - fabsf(m[i - 1]), gz = fabsf(b_[i]) - fabsf(up[i]), l = k * m[i] * (c_[y][i] > 4e-5f ? .5f : .15f) / sqrtf(gx * gx + gz * gz + 1e-6f); u[y][i] += gz * l * fu[y][i]; v[y][i] -= gx * l * fv[y][i]; } }
    }
    // Tumbling in the third direction, which a flat sky can't have: small eddies that come and go inside cloud, as strong as the air there moves. They only stir.
    { static float coarse[2][28][52], wide_[2][28][AN], ed[AH][AN], P[AH + 1][AS]; const float keep = expf(-dt / 1.2f), add = 1.4f * sqrtf(1 - keep * keep), k = mixf(.13f, .3f, sky.tall) * 8 * dt;
        for (int o = 0; o < 2; o++) { const int s_ = o ? 8 : 4, m = AN / s_, rows = AH / s_ + 2; for (int j = 0; j < rows; j++) { float* n = coarse[o][j]; for (int i = 0; i < m; i++) n[i] = n[i] * keep + (dice() + dice() + dice() - 1.5f) * add; n[m] = n[0]; for (int i = 0; i < AN; i++) { float t = (i % s_) / (float)s_; t = t * t * (3 - 2 * t); wide_[o][j][i] = mixf(n[i / s_], n[i / s_ + 1], t); } } }
        for (int j = 0; j <= low; j++) { FAST EACH { const float g_ = c_[j][i] > 2e-4f ? fminf(.5f * fabsf(v[j][i] + v[j + 1][i]), 60) : 0; ed[j][i] += (g_ - ed[j][i]) * dt; }
            float s4 = (j & 3) / 4.f, s8 = (j & 7) / 8.f; s4 = s4 * s4 * (3 - 2 * s4); s8 = s8 * s8 * (3 - 2 * s8); const float *a4 = wide_[0][j / 4], *b4 = wide_[0][j / 4 + 1], *a8 = wide_[1][j / 8], *b8 = wide_[1][j / 8 + 1]; float* p = &P[j][4];
            FAST EACH p[i] = (a4[i] + (b4[i] - a4[i]) * s4 + 1.5f * (a8[i] + (b8[i] - a8[i]) * s8)) * 2 * ed[j][i]; p[AN] = p[0]; }
        for (int j = 0; j < low; j++) { const float *p = &P[j][4], *n = &P[j + 1][4]; FAST EACH { u[j][i] += k * (n[i] - p[i]) * fu[j][i]; v[j][i] -= k * (p[i + 1] - p[i]) * fv[j][i]; } } }
    // As much flows out of every box as into it. The pressure that sees to that changes little from one time to the next, so it starts from the last one.
    static float div_[AH][AN] __attribute__((aligned(16))), even[2][AN]; if (!even[0][0]) EACH { even[0][i] = i & 1 ? 0 : 1.7f; even[1][i] = i & 1 ? 1.7f : 0; } static float last; const float keep = last ? fminf(dt / last, 1) * .96f : 0; last = dt;
    ends(u, 0, AH); for (int j = 0; j < AH; j++) FAST EACH { div_[j][i] = u[j][i + 1] - u[j][i] + v[j + 1][i] - v[j][i]; p_[j][i] *= keep * o_[j][i]; } ends(p_, 0, AH);
    for (int n = 0; n < 20; n++) for (int j = 0; j < AH; j++) { const float* k = even[(n + j) & 1]; float *p = p_[j], *t = p_[j - 1], *b_ = p_[j + 1];
        FAST EACH p[i] += k[i] * ((p[i - 1] * fu[j][i] + p[i + 1] * fu[j][i + 1] + t[i] * fv[j][i] + b_[i] * fv[j + 1][i] - div_[j][i]) * is_[j][i] - p[i]); p[-1] = p[AN - 1]; p[AN] = p[0]; }
    for (int j = 0; j < AH; j++) { FAST EACH u[j][i] -= (p_[j][i] - p_[j][i - 1]) * fu[j][i]; if (j) FAST EACH v[j][i] -= (p_[j][i] - p_[j - 1][i]) * fv[j][i]; }
    float most = 0; for (int j = clampi((ground_ - 70) / A, 0, AH); j < AH; j++) FAST for (int i = 0; i < AW; i++) most = fmaxf(most, fabsf(u[j][i]) + fabsf(v[j][i])); blowing = most > 1.5f;
}

/** What passes between two boxes: carried along (van Leer's scheme, which keeps edges without making ripples), and mixed. */
static inline float passes(float a, float ll, float l, float r, float rr, float mix) {
    const float m = r - l, x1 = l - ll, x2 = rr - r, s1 = x1 * m > 0 ? 2 * x1 * m / (x1 + m) : 0, s2 = m * x2 > 0 ? 2 * m * x2 / (m + x2) : 0;
    return (a > 0 ? a * (l + .5f * (1 - a) * s1) : a * (r - .5f * (1 + a) * s2)) - mix * m;
}
/** The same as steam() in sun.c, without looking it up. */
static inline float holds(float t) { const float x = (17.67f * t / (t + 243.5f) - 1.6452f) * .125f, y = 1 + x * (1 + x * (.5f + x * (1 / 6.f + x * (1 / 24.f + x / 120)))), a = y * y, b_ = a * a; return b_ * b_; }
/* The eddies too small for these boxes stir clear air well; at the edge of a cloud that would only blur it. */
static void carry_once(float dt, float d_) {
    static float fx[3][AS] __attribute__((aligned(16))), fy[2][3][AN] __attribute__((aligned(16))); float (*const f[3])[AS] = { th, q, c_ };
    for (int z = 0; z < 3; z++) ends(f[z], 0, AH); ends(u, 0, AH); ends(v, 0, AH + 1); memset(fy, 0, sizeof fy);
    // Row by row from the top: what comes in from above was worked out with the row above, before that row changed.
    static float was2[3][AN], was1[3][AN]; int now = 0; memset(was1, 0, sizeof was1); memset(was2, 0, sizeof was2);
    for (int j = 0; j < AH; j++, now ^= 1) {
        const float *o = o_[j], *U = u[j], *V = v[j + 1], *c = c_[j], *cb = c_[j + 1], *t0 = th[j], *t1 = th[j + 1]; static float mx[AS], my[AN]; const float M = 1.7f * dt * pace[j], N = .6f * dt * pace[j];
        FAST for (int i = 0; i <= AN; i++) mx[i] = c[i - 1] + c[i] > 1e-4f ? N : M;
        // Air that's warm underneath stirs itself; a cold layer under a warm one lies still.
        FAST EACH { const float up = t1[i] - t0[i], m = up > -.02f ? 2.2f : fmaxf(.5f + up * .8f, .06f); my[i] = c[i] + cb[i] > 1e-4f ? N : m * dt * pace[j]; }
        for (int z = 0; z < 3; z++) { const float *g_ = f[z][j], *b1 = f[z][j + 1], *b2 = f[z][j + 2], *t = was1[z]; float *X = fx[z], *Y = fy[now][z];
            FAST for (int i = 0; i <= AN; i++) { const float l = g_[i - 1], r = g_[i]; X[i] = passes(U[i] * d_, l + (g_[i - 2] - l) * o[i - 2], l, r, r + (g_[i + 1] - r) * o[i + 1], mx[i]) * fu[j][i]; }
            FAST EACH { const float l = g_[i], r = b1[i]; Y[i] = passes(V[i] * d_, l + (t[i] - l) * o_[j - 1][i], l, r, r + (b2[i] - r) * o_[j + 2][i], my[i]) * fv[j + 1][i]; } }
        static float out[AN]; FAST EACH out[i] = 1 + (U[i + 1] - U[i] + V[i] - v[j][i]) * d_; // warmth isn't an amount: a box that's squeezed a little is no hotter
        for (int z = 0; z < 3; z++) { float *g_ = f[z][j], *k = was1[z]; const float *X = fx[z], *Y = fy[now][z], *T = fy[now ^ 1][z]; if (z) FAST EACH { k[i] = g_[i]; g_[i] += X[i] - X[i + 1] + T[i] - Y[i]; } else FAST EACH { k[i] = g_[i]; g_[i] = o[i] > 0 ? g_[i] * out[i] + X[i] - X[i + 1] + T[i] - Y[i] : g_[i]; } }
        // More vapour than it can hold becomes mist, and where there's room mist turns back. Either way heat changes hands.
        float *T = th[j], *Q_ = q[j], *C_ = c_[j]; const float cool = COOLS * (ground_ - (j * A + A / 2));
        FAST EACH { const float t = T[i] - cool, most = HOLDS * holds(t), k = t + 243.5f, slope = most * 17.67f * 243.5f / (k * k), d = fmaxf((Q_[i] - most) / (1 + LATENT / HOLDS * slope), -C_[i]) * o[i]; Q_[i] -= d; C_[i] += d; T[i] += LATENT / HOLDS * d; }
    }
}

/** Fast air is carried in two moves, so that no box is emptied in one. In the strongest gusts it falls a little behind. */
static void carry_all(float dt) {
    float most = 0; for (int j = 0; j < AH; j++) FAST EACH most = fmaxf(most, fabsf(u[j][i]) + fabsf(v[j][i])); const double had = held();
    most *= dt / A; const int n = most > 1.1f ? 2 : 1; const float slow_ = fminf(1, .95f * n / fmaxf(most, 1e-6f));
    for (int k = 0; k < n; k++) carry_once(dt / n, dt / n / A * slow_);
    vapour += had - held(); // what rounding lost
}

/** Things lying about, and the pond, feel it. */
static void stir_things(void) {
    // Fallen leaves and petals: a breeze slides them along, a gust picks them up.
    if (tick % 3 == 0) for (int i = 0; i < g.n; i++) if (mat[g.mat[i]][P_AIR] > 5 && !(g.fl[i] & G_HELD)) {
        const int c = g.cell[i]; if (c < W || !resting[c] || resting[c - W] || rock[c - W]) continue;
        float a, e; air_sample(g.x[i], g.y[i] - 5, &a, &e); float s = fabsf(a) + fabsf(e) * .5f; if (s < 24 + (g.shade[i] & 7) || liquid_touch(g.x[i], g.y[i] + 1) > .3f) continue;
        if (rndf() < .5f) { grain_wake(i); g.vx[i] = a; g.vy[i] = -fminf(25 + 2.5f * s * rndf(), 90); }
    }
    // Wind on open water starts a ripple: the surface follows it at a small part of its speed.
    for (int k = tick & 3; k < d.n; k += 4) { if (d.fl[k] & G_HELD) continue; float a, e; air_sample(d.x[k], d.y[k] - 5, &a, &e); if (fabsf(a) < 24 || liquid_touch(d.x[k], d.y[k] - 2.5f) > .05f) continue; d.vx[k] += (a * .12f - d.vx[k]) * .06f; }
}
static int rows_(void);
/** Where there's more than about 100 g of cloud over a square metre, its droplets join into drops and fall: any cloud that thick rains, and no thinner one does.
 * A flat sky's cloud holds far too little for a shower, so most of the water comes from the country's damp air streaming into it, and is counted there. */
static void shed(float dt) {
    if (away < 600) return; const int rows = rows_(); static float over[AW + 2]; static short low[AW];
    for (int i = 0; i < AW; i++) { float all = 0; low[i] = 0; for (int j = 2; j < rows; j++) if (c_[j][i] > .003f * HOLDS) { all += c_[j][i]; low[i] = j; } over[i + 1] = fmaxf(all - THICK * HOLDS, 0); }
    over[0] = over[1]; over[AW + 1] = over[AW];
    for (int i = 0; i < AW; i++) {
        const float all = (over[i] + over[i + 1] * 2 + over[i + 2]) * .25f; if (all <= 0 || !low[i]) { brim[i] *= 1 - .2f * dt; continue; }
        brim[i] += all * 5 * dt; if (next[i] == 0) next[i] = rain_size(); if (brim[i] < next[i]) continue;
        const float m = next[i]; if (!rain_drop((i + dice()) * A, low[i] * A + 2, m)) { brim[i] = 0; continue; } brim[i] -= m; next[i] = rain_size();
        float have = 0; for (int j = 2; j < rows; j++) if (c_[j][i] > .003f * HOLDS) have += c_[j][i]; const float own = fminf(m * .2f, have * .3f); for (int j = 2; j < rows; j++) if (c_[j][i] > .003f * HOLDS) c_[j][i] *= 1 - own / have; away -= m - own;
    }
}
/** The weather changes slowly: it takes turns over three steps. */
void air_step(void) {
    if (!on_) { calm_step(); return; } enum { SLOW = 3 }; const int turn = tick % SLOW; if (tick % 6 == 0) walls(); tick++;
    if (turn == 0) { touch(SLOW * DT); rise(SLOW * DT); beyond(SLOW * DT); layer(SLOW * DT); }
    if (turn == 1) flow(SLOW * DT);
    gust_step(); breeze_step();
    if (turn == 2) { carry_all(SLOW * DT); puffs_step(SLOW * DT); shed(SLOW * DT); ice_step(SLOW * DT, sky.shape == ICE ? sky.layer : 0, sky.high); }
    rain_step();
    if (blowing || gusty || breezy) stir_things();
}

// Puffs. Boxes of air say where there's cloud and how much; puffs give it its shape. They're round lumps that drift with the air, born where there's cloud
// and too few of them, and they fade where it dries out. Big ones carry the body, small ones the edge. They're only for drawing.
enum { PUFFS = 2400 }; static struct { float x, y, r, z, on, thick, deep; int k; } pf[PUFFS]; static int npf; static float puff_out[PUFFS * 6]; static uint8_t sky_out[AW * AH * 4];
static const float SIZE[3] = { 11, 7, 4 }, NEED[3] = { .0035f * HOLDS, .0025f * HOLDS, .002f * HOLDS }, TAKES[3] = { 5, 4, 3 }; static float body_[AH][AN], round_[AH][AN];
void puffs_clear(void) { npf = 0; luck = 7; memset(body_, 0, sizeof body_); memset(round_, 0, sizeof round_); }
static void blur(float (*o)[AN], float (*in)[AS], int rx, int ry, int rows) {
    static float t[AH][AN]; const float kx = 1.f / (2 * rx + 1), ky = 1.f / (2 * ry + 1);
    for (int j = 0; j < rows; j++) { float m = 0; for (int i = -rx; i <= rx; i++) m += in[j][WRAP(i)]; EACH { t[j][i] = m * kx; m += in[j][WRAP(i + rx + 1)] - in[j][WRAP(i - rx)]; } }
    static float s[AN]; FAST EACH s[i] = t[0][i] * (ry + 1); for (int j = 1; j <= ry; j++) FAST EACH s[i] += t[j][i];
    for (int j = 0; j < rows; j++) { const float *a = t[j + ry + 1 < rows ? j + ry + 1 : rows - 1], *b_ = t[j - ry > 0 ? j - ry : 0]; FAST EACH { o[j][i] = s[i] * ky; s[i] += a[i] - b_[i]; } }
}
static int rows_(void) { return clampi((ground_ - 30) / A, 8, AH); } // the sky above the garden
static float at_box(float (*f)[AN], float x, float y, int rows) { x = x / A - .5f; y = clampf(y / A - .5f, 0, rows - 1.001f); const float g_ = floorf(x); const int i = WRAP((int)g_), k = WRAP(i + 1), j = y; const float a = x - g_, e = y - j; return mixf(mixf(f[j][i], f[j][k], a), mixf(f[j + 1][i], f[j + 1][k], a), e); }
void puffs_step(float dt) {
    const int rows = rows_(); blur(round_, c_, 2, 2, rows); blur(body_, c_, 1, 1, rows); float any = 0; for (int j = 0; j < rows; j++) FAST EACH any = fmaxf(any, c_[j][i]); if (any < 1e-4f && !npf) return; const float in = 1 / HOLDS, ease = fminf(dt / 1.2f, 1);
    static uint8_t many[3][96][256]; memset(many, 0, sizeof many);
    for (int n = 0; n < npf; n++) {
        const int k = pf[n].k, i = clampi(pf[n].x / A, 0, AN - 1), j = clampi(pf[n].y / A, 0, rows - 1); const float g_ = .9f * SIZE[k], here = k == 0 ? round_[j][i] : k == 1 ? body_[j][i] : c_[j][i]; uint8_t* m = &many[k][clampi(pf[n].y / g_, 0, 95)][clampi(pf[n].x / g_, 0, 255)];
        const int want = here > NEED[k] && *m < 3; if (want) ++*m; pf[n].on = fminf(pf[n].on + (want ? dt : -dt) / TAKES[k], 1); if (pf[n].on <= 0) { pf[n--] = pf[--npf]; continue; }
        const float X = pf[n].x / A, Y = pf[n].y / A; pf[n].x += at_u(X, Y) * dt; pf[n].y += at_v(X, Y) * dt; if (pf[n].x < 0) pf[n].x += AN * A; if (pf[n].x >= AN * A) pf[n].x -= AN * A;
        // How thick it is, and how far in front or behind the cloud reaches there, follow what the air says gradually.
        const float b_ = at_box(body_, pf[n].x, pf[n].y, rows) * in, r_ = at_box(round_, pf[n].x, pf[n].y, rows) * in, t = (k == 1 ? .62f : .42f) * fminf(b_ / .0286f, 1.1f) * clampf(r_ / .01f, .15f, 1) * clampf((ground_ - 45 - pf[n].y) / 35, 0, 1), d_ = 26 * powf(clampf(r_ / .022f, 0, 1), .8f) * clampf(b_ / .006f, 0, 1) + 1;
        if (pf[n].deep == 0) { pf[n].thick = t; pf[n].deep = d_; } else { pf[n].thick += (t - pf[n].thick) * ease; pf[n].deep += (d_ - pf[n].deep) * ease; }
    }
    for (int t = 0; t < 1500 && npf < PUFFS; t++) { const int i = dice() * AN, j = dice() * rows, e = dice() * 8, fine = sky.shape >= LENS && j * A < ground_ - sky.high + 26, k = e < 1 ? fine : e < 3 ? 1 : 2; /* lenses and breaking waves are too thin for big puffs */ const float here = k == 0 ? round_[j][i] : k == 1 ? body_[j][i] : c_[j][i]; if (here < NEED[k] * 1.3f) continue;
        if (k == 2) { const float e = NEED[2]; if (c_[j][WRAP(i + 2)] > e && c_[j][WRAP(i - 2)] > e && c_[j < 2 ? 0 : j - 2][i] > e && c_[clampi(j + 2, 0, AH - 1)][i] > e) continue; } // small ones are only seen at the edge
        const float g_ = .9f * SIZE[k]; uint8_t* m = &many[k][clampi(j * A / g_, 0, 95)][clampi(i * A / g_, 0, 255)]; if (*m) continue; ++*m; pf[npf].x = (i + dice()) * A; pf[npf].y = (j + dice()) * A; pf[npf].k = k; pf[npf].r = SIZE[k] * (.72f + .6f * dice()); pf[npf].z = dice() * 2 - 1; pf[npf].on = .01f; pf[npf].deep = 0; npf++; }
}
/** How much sunlight gets past the clouds, box by box: a thick one lets some through, scattered many times over (Kokhanovsky and others, 2005). sx and sy point at the sun. */
const float* air_shade(float sx, float sy) { if (!on_ && !fading) return 0;
    static float shade[AH][AW + 2], t[2][AS]; float any = 0; const int rows = rows_(); for (int j = 0; j < rows; j++) FAST EACH any = fmaxf(any, body_[j][i]); if (any < 1e-4f) return 0;
    const float ay = fmaxf(-sy, .2f), k = clampf(sx / ay, -3.9f, 3.9f), way = sqrtf(1 + k * k) * A; const int f = floorf(k); const float r = k - f; int now = 0; memset(t, 0, sizeof t);
    for (int j = 0; j < AH; j++) { float *a = t[now] + 4, *b_ = t[now ^= 1] + 4; if (j < rows) { const float* m = body_[j]; const float in = 1 / (HOLDS * .03f); FAST EACH b_[i] = a[i + f] + (a[i + f + 1] - a[i + f]) * r + fminf(m[i] * in, 1) * way; } else FAST EACH b_[i] = a[i + f] + (a[i + f + 1] - a[i + f]) * r;
        memcpy(b_ - 4, b_ + AN - 4, 16); memcpy(b_ + AN, b_, 16); float* o = &shade[j][1]; for (int i = -1; i <= AW; i++) { const float d_ = b_[i]; o[i] = .3f + .7f * (.52f / (1 + .144f * d_ + .0104f * d_ * d_) + .48f * 1.07f / (1.07f + .101f * d_)); } }
    return shade[0];
}
/** For the crystals of ice.c: the wind at a point of the sky, how damp it is there, the cloud there, and water passing to and fro. */
void sky_wind(float x, float y, float* a, float* e) { *a = at_u(x / A, y / A); *e = at_v(x / A, y / A); }
float sky_damp(float x, float y) { const int i = WRAP((int)(x / A)), j = clampi(y / A, 0, AH - 1); return q[j][i] / (HOLDS * steam(temp(i, j))); }
float sky_cloud(float x, float y) { const int i = WRAP((int)(x / A)), j = clampi(y / A, 0, AH - 1); return open_[j][i] ? c_[j][i] : 0; }
void sky_take(float x, float y, float m) { c_[clampi(y / A, 0, AH - 1)][WRAP((int)(x / A))] -= m; }
/** A drop dries: its water goes into the air, which it cools. */
void sky_dry(float x, float y, float m) { const int i = WRAP((int)(x / A)), j = clampi(y / A, 0, AH - 1); if (!open_[j][i]) { away += m; return; } q[j][i] += m; th[j][i] -= LATENT / HOLDS * m; }
void sky_give(float x, float y, float m) { const int i = WRAP((int)(x / A)), j = clampi(y / A, 0, AH - 1); if (open_[j][i]) q[j][i] += m; else away += m; }
float sky_floor(void) { return ground_; }
/** For drawing: x, y, size, depth, how thick, and a number of its own, for each puff in the picture. */
EXPORT float* puffs_ptr(void) { return puff_out; }
EXPORT int puffs_draw(void) {
    int n = 0;
    for (int k = 0; k < npf; k++) { const float r = pf[k].r * pf[k].on * (2 - pf[k].on) * (pf[k].k > 1 ? 1.6f : 1.25f); float x = pf[k].x; if (x > AN * A - 60) x -= AN * A; if (r < 1.2f || x - r > W) continue; if (pf[k].thick < .01f) continue;
        float* o = &puff_out[n++ * 6]; o[0] = x; o[1] = pf[k].y; o[2] = r; o[3] = pf[k].z * pf[k].deep * .8f; o[4] = pf[k].thick; o[5] = pf[k].z * 977; }
    return n;
}
/** For drawing, box by box: cloud, how deep it goes, mist by the ground, and whether any cloud or puff reaches there. */
EXPORT uint8_t* mist_ptr(void) { return sky_out; }
EXPORT int mist_draw(void) {
    static int had; if (!on_ && !fading) { if (had) memset(sky_out, 0, sizeof sky_out); return had = steam_draw(sky_out); }
    const int rows = rows_(); const float in = 1 / HOLDS;
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) {
        float m = c_[j][i]; if (!open_[j][i]) { float t = 0; int n = 0; if (OPEN(i, j - 1)) t += c_[j - 1][i], n++; if (i && open_[j][i - 1]) t += c_[j][i - 1], n++; if (i < AW - 1 && open_[j][i + 1]) t += c_[j][i + 1], n++; m = n ? t / n : 0; }
        uint8_t* o = &sky_out[(j * AW + i) * 4]; const int up = j < rows; const float b_ = up ? body_[j][i] * in : 0, z = ground_ - (j * A + 2);
        o[0] = clampf(b_ / .03f, 0, 1) * 255; o[1] = up && b_ > 0 ? 255 * powf(clampf(round_[j][i] * in / .022f, 0, 1), .8f) * clampf(b_ / .006f, 0, 1) : 0; o[2] = clampf(m * in * 2550 * clampf((80 - z) / 35, 0, 1), 0, 255); o[3] = b_ > 1e-4f ? 255 : 0;
    }
    for (int k = 0; k < npf; k++) { // one box further than the puff goes, as the picture is read between boxes
        const float R = pf[k].r * 1.6f + 6, x = pf[k].x > AN * A - 60 ? pf[k].x - AN * A : pf[k].x; if (x - R > W || pf[k].thick < .01f) continue;
        for (int j = clampi((pf[k].y - R) / A, 0, AH - 1); j <= clampi((pf[k].y + R) / A, 0, AH - 1); j++) for (int i = clampi((x - R) / A, 0, AW - 1); i <= clampi((x + R) / A, 0, AW - 1); i++) sky_out[(j * AW + i) * 4 + 3] = 255;
    }
    steam_draw(sky_out); return had = 1;
}
/** For tests. 0: degrees; 1: how damp, against what it can hold; 2: mist; 3, 4: wind; 5: whether it's open; 6: warmth as at the floor. */
EXPORT float air_get(int k, int x, int y) { const int i = x / A, j = y / A; if (!in_world(x, y)) return 0; return k == 0 ? temp(i, j) : k == 1 ? q[j][i] / (HOLDS * steam(temp(i, j))) : k == 2 ? c_[j][i] / HOLDS : k == 3 ? u[j][i] : k == 4 ? v[j][i] : k == 5 ? open_[j][i] : th[j][i]; }
EXPORT float air_moisture(void) { double t = 0; int n = 0; for (int j = 0; j < AH; j++) EACH if (open_[j][i]) { t += q[j][i] / (HOLDS * steam(temp(i, j))); n++; } return n ? t / n : 0; }
/** For tests: the weather. 0: the dew point; 1: height of the clouds' base; 2: of the lid; 3: how strongly air rises; 4: how tall clouds can grow; 5: puffs; 6: the height of the ground; 7: how hard it rains; 8: how much of a high layer there is; 9: how much of a sheet that is, rather than rows. Set k to 4 or more to try a moment. */
EXPORT float sky_get(int k) { return k == 0 ? sky.dew : k == 1 ? sky.base : k == 2 ? sky.lid : k == 3 ? sky.rise : k == 4 ? sky.tall : k == 5 ? npf : k == 7 ? sky.wet : k == 8 ? sky.layer : k == 9 ? sky.sheet : ground_; }
EXPORT void sky_set(float when) { sky.when = when; }
/** For tests: what the high layer makes from now on. 1: sheets and rows; 2: lenses; 3: breaking waves; 4: streaks; 0: each in turn. */
EXPORT void sky_shape(int k) { sky.only = k; if (k) sky.shape = k - 1; sky.hill = 0; }
/** For tests: the next time, from now, that there are rows high up (0), or a sheet (1). */
EXPORT float sky_flat(int sheet) { float t = sky.when; for (int k = 0; k < 9000; k++, t += 5) { const float s = wave(t / 260 + 55); if (wave(t / 210 + 77) > .7f && wave(t / 160 + 40) < .55f && (sheet ? s > .64f : s < .36f)) break; } return t; }
/** For tests: the next time, from now, that it rains. */
EXPORT float sky_rain(void) { float t = sky.when; for (int k = 0; k < 4000 && wave(t / 160 + 40) < .9f; k++) t += 5; return t; }
