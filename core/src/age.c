// Growing old. Every pixel of rock, stone and wood remembers what time has done to it, and takes that along when it moves.
//
// `worn` is how far that has gone. On rock and stone it's a weathered skin: darker, and thicker with time. On a tree it's what its bark
// is doing (see BARK in zen.h), and on a beam how deep it has cracked along the grain. `lich` is lichen: which of three kinds, and how much.
//
// All of it is a film or a change of colour, too thin to weigh anything, but for the corners of stones, which come off as real grains.
#include "zen.h"
uint8_t rock_worn[CELLS], rock_lich[CELLS];
enum { BANDS = 8, ROWS = H / BANDS, EVERY = 8 }; // the world is gone over a band at a time, once a second or so
#define PASS (BANDS * EVERY * DT)
static uint8_t deep_[CELLS]; // how far in from the open air, up to 7
static int tick;
void age_clear(void) { memset(rock_worn, 0, sizeof rock_worn); memset(rock_lich, 0, sizeof rock_lich); memset(deep_, 7, sizeof deep_); tick = 0; }
static inline int chance(float p) { return rndf() < p; }

/* The skin of a stone. Water carries minerals out through it, and has further to go the thicker it gets, so it
 * thickens with the square root of time (as rinds measured in Costa Rica and Guadeloupe do, by one of the two laws
 * tried): each pixel changes more slowly the deeper it is, and not before the one outside it. Where it's wet it goes faster
 * and further, which is what draws a stain below a drip. */
static inline void skin(uint8_t* w, int deep, int outer, float damp, int tone) { // some of its beds and crystals hold out better than others
    const int most = (damp > .25f ? 215 : 150) - (deep - 1) * 14 + (tone - 128) * -.45f; const int top = most < outer || deep == 1 ? most : outer + 40;
    if (*w < top && chance((damp > .25f ? .9f : .32f) / deep)) ++*w;
}

/* Lichen, after Desbenoit, Galin and Akkouche (2004): a pixel joins a patch with a chance that depends on how much of the patch is
 * near it, a + (1 - a) e^(-s (n - t)^2), times the least of how well the shade, the sun and the damp suit it. Crusts
 * bear more sun; leafy kinds want wood or damp. Two kinds that meet both stop. Old middles die and are taken again. */
static const float SUN_[4] = { 0, .85f, .5f, .35f }, WOOD_[4] = { 0, 1, .75f, .25f }, STONE_[4] = { 0, .45f, .6f, 1 }; // 1 leafy grey-green, 2 orange, 3 pale crust
static void lichen(uint8_t* at, int stride, int u, int v, int wide, int high, float sun, float sky, float damp, float moss, int wood) {
    // Two bits of kind, three of how much further it can spread, three of how thick it is.
    const int k = *at >> 6, much = *at & 7;
    if (moss > .3f || damp > .9f) { if (much > 1) --*at; else *at = 0; return; } // moss grows over it, and few kinds live under water
    if (k) { if (much < 7) { if (chance(PASS / 5)) ++*at; } else if (chance(PASS / 4000)) *at = 0; return; }
    int n[4] = { 0 }, touch = 0, by = 0, reach_ = 0;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (i * i + j * j < 7 && u + i >= 0 && v + j >= 0 && u + i < wide && v + j < high) { const int e = at[j * stride + i]; if ((e & 7) > 3) { n[e >> 6]++; if (abs(i) + abs(j) == 1) { touch++; by |= 1 << (e >> 6); if ((e >> 3 & 7) > reach_) reach_ = e >> 3 & 7; } } }
    int q = 0; if (touch) { q = by == 2 ? 1 : by == 4 ? 2 : by == 8 ? 3 : 0; if (!q) return; for (int o = 1; o < 4; o++) if (o != q && n[o]) return; } else if (n[1] + n[2] + n[3]) return;
    const int near_ = q ? n[q] : 0; if (!q) { const float a = rndf() * 3; q = 1 + (int)a % 3; }
    const float shade = clampf(sky * 2.2f, 0, 1), light = 1 - SUN_[q] * clampf(sun, 0, 1), wet = clampf(.55f + damp, 0, 1), E = fminf(shade, fminf(light, wet)) * (wood ? WOOD_ : STONE_)[q];
    if (near_) { if (!reach_ && touch < 3) return; const float d = near_ - 4; if (chance(PASS * .03f * E * (touch > 2 ? 1 : .05f + .95f * expf(-.3f * d * d)))) *at = q << 6 | (reach_ > 0 && (touch < 2 || chance(.4f)) ? reach_ - 1 : reach_) << 3 | 1; } // no patch goes on for ever: each has so much growth in it
    else if (chance(PASS * 2.4e-5f * E)) *at = q << 6 | (4 + rnd() % 4) << 3 | 1;
}

static inline int open_at(int c) { return !rock[c] && !resting[c] && !body_at[c]; }
/** Light on a face comes from the open air beside it. */
static void lit_by(int x, int y, int r, float* sun, float* sky) {
    *sun = *sky = 0; static const int X[4] = { 1, -1, 0, 0 }, Y[4] = { 0, 0, 1, -1 };
    for (int q = 0; q < 4; q++) { const int a = x + X[q] * r, e = y + Y[q] * r; if (!in_world(a, e)) continue; const int c = e * W + a; if (!open_at(c)) continue; *sun = fmaxf(*sun, sun_on(c)); *sky = fmaxf(*sky, sun_round(c)); }
}
static void band(int k) {
    for (int y = k * ROWS > 1 ? k * ROWS : 1; y < (k + 1) * ROWS && y < H - 1; y++) for (int x = 1; x < W - 1; x++) {
        const int c = y * W + x; if (!(x & 7)) { uint64_t any; memcpy(&any, rock + c, 8); if (!any) { x += 7; continue; } } if (!rock[c]) continue;
        if (own_tree[c]) { bark_age(c, PASS); if (!bark_bears(c)) { if (rock_lich[c]) rock_lich[c] = 0; continue; } float sun, sky; lit_by(x, y, 7, &sun, &sky); lichen(&rock_lich[c], W, x, y, W, H, sun, sky, rock_damp[c], rock_moss[c], 1); continue; }
        int d = open_at(c - 1) || open_at(c + 1) || open_at(c - W) || open_at(c + W) ? 1 : 7, outer = 0;
        if (d > 1) { static const int N[4] = { 1, -1, W, -W }; for (int q = 0; q < 4; q++) { const int e = c + N[q]; if (rock[e] && !own_tree[e] && deep_[e] < d - 1 + (d == 7)) { d = deep_[e] + 1 < 7 ? deep_[e] + 1 : 7; outer = rock_worn[e]; } } }
        deep_[c] = d; if (d > 5) continue;
        skin(&rock_worn[c], d, outer, rock_damp[c], rock_shade[c]);
        // A stain runs down from where it's wet.
        if (rock_damp[c] > .3f && rock[c - W] && !own_tree[c - W] && rock_worn[c] + 6 < rock_worn[c - W]) rock_worn[c]++;
        if (d < 5 && rock_mud[c] < .1f) { float sun, sky; lit_by(x, y, d, &sun, &sky); lichen(&rock_lich[c], W, x, y, W, H, sun, sky, rock_damp[c], rock_moss[c], 0); }
    }
}

/** A stone or a piece of wood lying or built somewhere. You see its face, so lichen can be anywhere on that. */
static void solid(int i) {
    Body* o = &b[i]; const int wood = mat[o->mat][P_BEND_HZ] > 0, built = wood && !o->lying; static uint8_t d[LN][LN]; float sun[4], sky[4];
    // Light on each side of it: right, left, below and above, as it lies.
    static const int X[4] = { 1, -1, 0, 0 }, Y[4] = { 0, 0, 1, -1 }; const float ex = fabsf(o->c) * o->hw + fabsf(o->s) * o->hh + 2, ey = fabsf(o->s) * o->hw + fabsf(o->c) * o->hh + 2;
    for (int q = 0; q < 4; q++) { const int x = o->x + X[q] * ex, y = o->y + Y[q] * ey, c = y * W + x; const int ok = in_world(x, y) && open_at(c); sun[q] = ok ? sun_on(c) : 0; sky[q] = ok ? sun_round(c) : 0; }
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) d[v][u] = !o->k.px[v][u] ? 0 : 7;
    for (int pass = 0; pass < 6; pass++) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (d[v][u] == 7 && (!u || !v || u == LN - 1 || v == LN - 1 || d[v][u - 1] == pass || d[v][u + 1] == pass || d[v - 1][u] == pass || d[v + 1][u] == pass)) d[v][u] = pass + 1;
    const float r = 1 / fmaxf(fmaxf(o->hw, o->hh), 1); int corner = -1, seen = 0;
    for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) if (d[v][u]) {
        const float lx = u + .5f - LN / 2 - o->bx, ly = v + .5f - LN / 2 - o->by, wx = (lx * o->c - ly * o->s) * r, wy = (lx * o->s + ly * o->c) * r, damp = o->damp[v][u];
        const float a[4] = { fmaxf(wx, 0) + .1f, fmaxf(-wx, 0) + .1f, fmaxf(wy, 0) + .1f, fmaxf(-wy, 0) + .1f }, all = 1 / (a[0] + a[1] + a[2] + a[3]);
        const float S = (sun[0] * a[0] + sun[1] * a[1] + sun[2] * a[2] + sun[3] * a[3]) * all, K = (sky[0] * a[0] + sky[1] * a[1] + sky[2] * a[2] + sky[3] * a[3]) * all;
        if (o->mud[v][u] < .1f && (!wood || o->n > 40)) lichen(&o->lich[v][u], LN, u, v, LN, LN, S, K, damp, o->moss[v][u], wood);
        if (!wood) {
            const int e = d[v][u]; if (e < 8) { int outer = 0; if (e > 1) { static const int N[4] = { 1, -1, LN, -LN }; for (int q = 0; q < 4; q++) { const int at = v * LN + u + N[q]; if (d[0][at] == e - 1 && o->worn[0][at] > outer) outer = o->worn[0][at]; } } skin(&o->worn[v][u], e, outer, damp, o->toned ? o->tone[v][u] : (u * 7 ^ v * 13) * 9 & 255); }
            // A corner is open to the weather on more sides than a face is, so that's where a stone wears. A round one has none left.
            if (e == 1 && o->worn[v][u] > 110) { int n = 0; for (int j = -2; j <= 2; j++) for (int q = -2; q <= 2; q++) n += u + q >= 0 && v + j >= 0 && u + q < LN && v + j < LN && o->k.px[v + j][u + q]; if (n <= 10 && rnd() % ++seen == 0) corner = v * LN + u; }
        } else if (!built) { if (o->worn[v][u] > BARK_CUT && o->worn[v][u] < BARK_HOLLOW && chance(PASS * .25f)) o->worn[v][u]--; // a broken end greys
        } else {
            // Light breaks down what's between a wood's fibres, rain washes it out, and what's left is silver: within months, outdoors.
            const float lit = clampf(S + K, 0, 1); if (o->jin[v][u] < 190 && chance(PASS * .8f * lit)) o->jin[v][u]++;
            /* It shrinks as it dries, most at its surface, so it cracks, and across the grain it's weakest: a crack runs along the fibres,
             * and takes the strain off those beside it. They're shallow, and it stays sound. */
            uint8_t* w = &o->worn[v][u]; const int up = o->grown, along = up ? LN : 1, by = up ? 1 : LN, e = v * LN + u; if (o->jin[v][u] < 70 || e < 2 * LN || e >= LN * (LN - 2) || d[v][u] < 2) continue; const uint8_t* W_ = o->worn[0];
            if (*w) { if (*w < 78 && chance(PASS * .06f)) ++*w; continue; }
            if (W_[e + by] || W_[e - by] || W_[e + 2 * by > LN * LN - 1 ? e : e + 2 * by] || W_[e - 2 * by]) continue;
            if (W_[e + along] > 14 || W_[e - along] > 14) { const uint32_t h = ((up ? u : v) * 73856093u ^ ((up ? v : u) + (up ? u : v) * 5) / 11 * 19349663u ^ o->seed * 83492791u) * 2654435761u; if ((h >> 28) > 3 && chance(PASS * .03f)) *w = 4; }
            else if (chance(PASS * 1.2e-4f)) *w = 4;
        }
    }
    if (corner >= 0 && !o->held && o->n > 24 && chance(PASS * (o->touch > .2f ? .03f : .01f))) { static uint8_t gone[LN][LN]; memset(gone, 0, sizeof gone); gone[0][corner] = 1; body_lose(i, gone); }
}
static void turn(void) {
    if (tick % EVERY == 3) band(tick / EVERY % BANDS);
    for (int i = tick % (BANDS * EVERY); i < body_top; i += BANDS * EVERY) if (b[i].used && !b[i].tree && !b[i].held) solid(i);
    tick++;
}
void age_step(void) { turn(); }
/** Lets things weather for this many seconds with nothing else moving on: for tests, and for a world that starts out old. */
EXPORT void age_by(float s) { for (int n = s / DT; n > 0; n--) turn(); }
/** For tests: how many pixels are 0 weathered rock, 1 split bark, 2 closing cuts, 3 open cuts, 4 hollow, 5 lichen, 6 weathered stone, 7 cracked beams, 8 silvered beams, 9 flaked bark. */
EXPORT int age_stat(int k) {
    int n = 0; for (int c = 0; c < CELLS; c++) if (rock[c]) { const int w = rock_worn[c]; n += k == 5 ? rock_lich[c] > 0 : own_tree[c] ? (k == 1 && w && w < BARK_FLAKED) || (k == 9 && w >= BARK_FLAKED && w < BARK_CALLUS) || (k == 2 && w >= BARK_CALLUS && w < BARK_CUT) || (k == 3 && w >= BARK_CUT && w < BARK_HOLLOW) || (k == 4 && w >= BARK_HOLLOW) : k == 0 && w > 40; }
    if (k > 4 && k < 9) for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].tree) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (b[i].k.px[v][u]) { const int wood = mat[b[i].mat][P_BEND_HZ] > 0; n += k == 5 ? b[i].lich[v][u] > 0 : k == 6 ? !wood && b[i].worn[v][u] > 40 : k == 7 ? wood && !b[i].lying && b[i].worn[v][u] > 0 : wood && !b[i].lying && b[i].jin[v][u] > 60; }
    return n;
}
