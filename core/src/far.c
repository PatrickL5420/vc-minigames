// What lives on the land far behind the garden. It's the same life, worked out more simply and less often: a tree is a stem and a crown here, not a skeleton of
// buds, and turf is one number for each column. Nothing in the garden touches it, and nor does your hand.
//
// Trees grow, shade each other and die as they do in forest gap models (JABOWA and FORET: Botkin, Janak and Wallis 1972, Shugart 1984). What a tree makes in a year goes with
// its leaf area, less what its size costs it: d(D^2 H)/dt = R LA (1 - D H / Dmax Hmax), with H = 137 + b2 D - b3 D^2 (cm), and light falls off through the leaves above.
// One or two in a hundred live to their greatest age, and one that hardly grows has a chance of one in a hundred to last ten years.
#include "zen.h"
enum { ROWS_ = 8, TREES_ = 180, LEAVES_ = 64, MW = W / 8, MH = H / 8 };
#define YEAR_ 5.f     // seconds. A tree's life goes by faster than its seasons, here as in the garden
#define SEASONS_ 540.f // a round of the seasons, as for the garden's own trees
#define DMAX_ 60.f    // cm
#define HMAX_ 2000.f  // cm
#define OLDEST 150.f  // years
typedef struct { uint8_t used, row, kind, dead; short x; float d, h, year, base, lean, lit, off, leaf, gone; uint32_t seed; } Far;
typedef struct { float x, y, vx; uint32_t col; uint8_t on, row; } Leaf;
static short top_[ROWS_][W]; static uint8_t soil_[ROWS_][W], show_[ROWS_][W], cover_[ROWS_][W], near__[ROWS_]; static float turf_[ROWS_][W], wet_[ROWS_][W], rich_[ROWS_][W];
static Far t_[TREES_]; static Leaf l_[LEAVES_]; static FarKind kind_[8]; static int nk, rows_, ticks, y0_, y1_, was0, was1, fresh = 1; static uint32_t out_[CELLS], r_ = 1; static float round_ = .3f, wind_, blow_[W / 16 + 2];
static float mist_[MH][MW], next_[MH][MW]; static uint8_t mist8[MH * MW];
static inline float mixf(float a, float e, float k) { return a + (e - a) * k; }
static uint32_t roll(void) { r_ ^= r_ << 13; r_ ^= r_ >> 17; return r_ ^= r_ << 5; }
static float rf(void) { return (roll() >> 8) / 16777216.f; }
EXPORT int16_t* far_tops(void) { return &top_[0][0]; }
EXPORT uint8_t* far_soil(void) { return &soil_[0][0]; }
EXPORT uint8_t* far_show(void) { return &show_[0][0]; }
EXPORT uint8_t* far_cover(void) { return &cover_[0][0]; }
EXPORT uint32_t* far_ptr(void) { return out_; }
EXPORT uint8_t* far_mist(void) { return mist8; }
/** Whether a tree could stand at x: earth, and not too steep. */
static int stand(int r, int x) { return x > 4 && x < W - 5 && soil_[r][x] > 1 && cover_[r][x] > 150 && show_[r][x] > 30 && abs(top_[r][x + 2] - top_[r][x - 2]) < 6; }
static int sprout(int r, int x, int kind, float wait) {
    if (!stand(r, x)) return 0; int k = -1; for (int i = 0; i < TREES_; i++) { if (!t_[i].used) { if (k < 0) k = i; } else if (t_[i].row == r && abs(t_[i].x - x) < 3) return 0; }
    if (k < 0) return 0; t_[k] = (Far){ .used = 1, .row = r, .kind = kind, .x = x, .d = .6f, .year = -wait / YEAR_, .lit = 1, .off = (rf() - .5f) * .05f, .seed = roll() | 1, .leaf = 1 }; return 1;
}
/** Which kinds grow here: the garden's own. */
EXPORT void far_kind(int k) { if (nk < 8) { kind_look(k, &kind_[nk++]); } }
/** Another slope, from back to front, once its top, earth and air are set: how many seeds of trees lie on it. */
EXPORT void far_row(int near, int seeds, uint32_t seed) {
    const int r = rows_++; near__[r] = near; if (!r) r_ = seed | 1; for (int x = 0; x < W; x++) { wet_[r][x] = .5f; turf_[r][x] = soil_[r][x] && rf() < .05f ? .25f : 0; }
    for (int n = 0, q = 0; nk && n < seeds && q < seeds * 8; q++) { const int at = 5 + rf() * (W - 10), herd = 1 + rf() * 4, k = roll() % nk; for (int e = 0; e < herd; e++) n += sprout(r, at + (rf() - .5f) * 16, k, rf() * 45); }
    if (!r) for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) mist_[j][i] = .3f * clampf((j - MH * .4f) / 14, 0, 1);
}
static float tall_(const Far* t) { return kind_[t->kind].height * (near__[t->row] ? .27f : .16f); }
static float round_of(const Far* t) { float a = round_ + t->off; return a - floorf(a); }
static float slow(float v, uint32_t s) { const int i = floorf(v); const float f = v - i, k = f * f * (3 - 2 * f); return hashf(i, 3, s) * (1 - k) + hashf(i + 1, 3, s) * k; }
static void grow_(float dt) {
    const float years = dt / YEAR_, b2 = 2 * (HMAX_ - 137) / DMAX_, b3 = (HMAX_ - 137) / (DMAX_ * DMAX_);
    for (int i = 0; i < TREES_; i++) {
        Far* t = &t_[i]; if (!t->used) continue; const FarKind* k = &kind_[t->kind]; t->year += years; if (t->year < 0) continue;
        if (t->dead) { t->gone += years; if (t->gone > 9) { t->used = 0; for (int e = -3; e <= 3; e++) rich_[t->row][clampi(t->x + e, 0, W - 1)] += .3f; } continue; } // a dead tree stands for a while, and then feeds the ground
        const float full = tall_(t), wide = 1.2f + t->h * k->wide; float over = 0, left = 0, right = 0;
        for (int j = 0; j < TREES_; j++) { const Far* o = &t_[j]; if (j == i || !o->used || o->dead || o->row != t->row || o->h < t->h * .8f) continue; const float far = o->x - t->x, w = 1.2f + o->h * kind_[o->kind].wide, lap = clampf((wide + w - fabsf(far)) / (2 * wide), 0, 1) * clampf((o->h - t->h * .8f) / (o->h * .3f + .5f), 0, 1) * 3; over += lap; if (far < 0) left += lap; else right += lap; }
        t->lit = expf(-.5f * over); const float good = t->lit / (t->lit + k->half) * (1 + k->half) * (.45f + .55f * clampf(wet_[t->row][t->x] * 2, 0, 1)) * (1 + .4f * clampf(rich_[t->row][t->x], 0, 1));
        const float hh = 137 + b2 * t->d - b3 * t->d * t->d, best = 190 * t->d * (1 - t->d * hh / (DMAX_ * HMAX_)) / (274 + 3 * b2 * t->d - 4 * b3 * t->d * t->d), did = fmaxf(best * good, 0); t->d = fminf(t->d + did * years, DMAX_ * .995f);
        t->h = (137 + b2 * t->d - b3 * t->d * t->d - 137 * expf(-t->d * .4f)) / HMAX_ * full; t->base += ((1 - t->lit) * .5f + (k->shape == 2 ? .34f : .2f) - t->base) * fminf(years * .06f, 1); t->lean = clampf(t->lean + (left - right) * .004f * years, -.3f, .3f);
        rich_[t->row][t->x] *= 1 - .01f * years; const int weak = t->year > 4 && good < .16f; if (rf() < (1 - expf(-4.605f / OLDEST * years)) * (t->year > 30) + (weak ? .368f * years : 0)) { t->dead = 1; t->gone = 0; continue; }
        // Seed goes with the wind. Few find room, light and earth.
        if (t->h > full * .5f && rf() < .5f * years) { const float go = -logf(rf() + 1e-3f) * 9 * (rf() < .5f ? -1 : 1) + wind_ * .5f * rf(); const int x = t->x + go; float dark = 0; for (int j = 0; j < TREES_; j++) if (t_[j].used && t_[j].row == t->row && abs(t_[j].x - x) < 4) dark += t_[j].h; if (x > 4 && x < W - 5 && rf() < .5f / (1 + dark * .25f)) sprout(t->row, x, t->kind, 6 + rf() * 20); }
    }
    for (int r = 0; r < rows_; r++) if (nk && rf() < dt / 22) { int n = 0; for (int i = 0; i < TREES_; i++) n += t_[i].used && t_[i].row == r; if (n < 12) sprout(r, 5 + rf() * (W - 10), roll() % nk, 2); } // and some comes from further off, so nothing stays bare
}
static void turf_step(int r, float dt) {
    const float rain = sky_get(7), sun = clampf(sun_get(7), 0, 1); static float a[W]; memcpy(a, turf_[r], sizeof a);
    for (int x = 0; x < W; x++) {
        if (!soil_[r][x]) { turf_[r][x] = 0; continue; } float* w = &wet_[r][x]; *w = clampf(*w + dt * (rain * .05f + (.55f - *w) * .02f - .012f * sun * *w), 0, 1); // springs and dew keep it up
        for (int e = -1; e <= 1; e += 2) { const int n = x + e; if (n >= 0 && n < W && soil_[r][n] && top_[r][n] > top_[r][x]) { const float go = *w * .06f * dt; *w -= go; wet_[r][n] = fminf(wet_[r][n] + go, 1); } }
        const float beside = ((x ? a[x - 1] : 0) + (x < W - 1 ? a[x + 1] : 0)) * .5f, g_ = a[x], fine = clampf(*w * 2.2f, 0, 1); turf_[r][x] = clampf(g_ + dt * (.05f * g_ * (1 - g_) * fine + .035f * beside * (1 - g_) * fine - .012f * (1 - fine) * g_) + (rf() < dt * .002f ? .1f : 0), 0, 1);
    }
}
/** Mist lies in the low places. It gathers in cool, still air, thins in the sun, and drifts. */
static void mist_step(float dt) {
    const float sun = clampf(sun_get(7), 0, 1), when = ticks * DT;
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) {
        const float turn_ = slow(i * .13f + when * .011f, 5) - .5f, u = (wind_ * .22f + (slow(j * .21f - when * .017f, 9) - .5f) * 5) * dt / 8, v = (turn_ * 3.2f + .35f) * dt / 8; float x = i - u, y = clampf(j - v, 0, MH - 1.001f); x -= floorf(x / MW) * MW;
        const int X = (int)x % MW, Y = y, X2 = (X + 1) % MW; const float a = x - (int)x, e = y - Y, m = mixf(mixf(mist_[Y][X], mist_[Y][X2], a), mixf(mist_[Y + 1][X], mist_[Y + 1][X2], a), e);
        const float low = clampf((j - MH * .42f) / 16, 0, 1), born = slow(i * .22f + when * .02f, 21) * slow(j * .35f + i * .1f - when * .013f, 33); next_[j][i] = clampf(m + dt * (.16f * low * born * (1.25f - .7f * sun) - m * (.028f + .03f * sun) - (1 - low) * m * .05f), 0, 1.6f);
    }
    memcpy(mist_, next_, sizeof mist_); for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) mist8[j * MW + i] = clampf(mist_[j][i] * 159, 0, 255);
}
void far_step(void) {
    if (!rows_) return; const float slice = 24 * DT; const int at = ticks++ % 24; round_ += DT / SEASONS_; if (round_ >= 1) round_ -= 1;
    if (at < rows_) turf_step(at, slice); else if (at == 9) grow_(slice); else if (at == 11 || at == 23) mist_step(12 * DT); if (at % 4 == 0) { float s = 0; for (int i = 0; i <= W / 16; i++) s += blow_[i] = breeze_over(i * 16); wind_ = s / (W / 16 + 1); }
    for (int i = 0; i < LEAVES_; i++) if (l_[i].on) { Leaf* l = &l_[i]; const float w = blow_[clampi(l->x / 16, 0, W / 16)] * .5f; l->vx += (w - l->vx) * .05f; l->x += l->vx * DT; l->y += (5 + 2 * sinf(ticks * .07f + i)) * DT; if (l->x < 1 || l->x > W - 2 || l->y >= top_[l->row][(int)l->x]) l->on = 0; }
}
static inline uint32_t tone_(const float* c, float k, int near) { const float d = k * (near ? .62f : .58f); return (uint32_t)clampf(c[0] * d, 0, 255) | (uint32_t)clampf(c[1] * d, 0, 255) << 8 | (uint32_t)clampf(c[2] * d, 0, 255) << 16; }
static inline void dot(int r, int x, int y, int from, uint32_t col) { // `from`: the column it stands on, whose air it's seen through
    if (x < 0 || x >= W || y < 0 || y >= H) return; for (int q = r + 1; q < rows_; q++) if (top_[q][x] <= y && cover_[q][x] > 140) return;
    out_[y * W + x] = col | (uint32_t)show_[r][from] << 24; if (y < y0_) y0_ = y; if (y > y1_) y1_ = y;
}
/** Draws what grows, a few times a second. Returns whether it changed; far_get says which rows did. */
EXPORT int far_draw(void) {
    static int was = -9; if (!rows_ || (ticks - was < 3 && !fresh)) return 0; was = ticks; if (was1 >= was0) memset(&out_[was0 * W], 0, (was1 - was0 + 1) * W * 4); y0_ = H; y1_ = -1;
    static const float GRASS[3] = { 104, 140, 66 }, STRAW[3] = { 168, 150, 92 }, BARK_[3] = { 92, 74, 58 }, BLOOMS[4][3] = { { 236, 232, 220 }, { 232, 204, 92 }, { 220, 150, 178 }, { 158, 132, 200 } }; const float sun = sun_get(0) - W / 2; float c[3];
    for (int r = 0; r < rows_; r++) {
        const int near = near__[r];
        for (int x = 0; x < W; x++) {
            if (!soil_[r][x] || cover_[r][x] < 60) continue; const float g_ = turf_[r][x], old = clampf((.42f - wet_[r][x]) * 4 + (round_ > .8f || round_ < .06f ? .45f : 0), 0, 1); for (int q = 0; q < 3; q++) c[q] = mixf(GRASS[q], STRAW[q], old);
            for (int v = 0; v < 2; v++) if (hashf(x, v + 70, r) < g_ * 1.3f - v * .15f) dot(r, x, top_[r][x] + v, x, tone_(c, .78f + .35f * hashf(x, v, r), near));
            if (g_ > .5f && hashf(x, 77, r) < g_ * .5f) { const float open = clampf(1 - fabsf(round_ - .18f - hashf(x / 23, 5, r) * .25f) * 9, 0, 1); const int way = blow_[x / 16] > 34 && hashf(x, 80, r) < .5f; dot(r, x + way, top_[r][x] - 1, x, open > hashf(x, 78, r) + .35f && hashf(x / 23, 6, r) < .6f ? tone_(BLOOMS[(int)(hashf(x / 23, 7, r) * 3.99f)], 1, near) : tone_(c, 1.05f, near)); }
        }
        for (int i = 0; i < TREES_; i++) {
            Far* t = &t_[i]; if (!t->used || t->row != r || t->year < 0) continue; const FarKind* k = &kind_[t->kind]; const float a = round_of(t); const int n = fmaxf(t->h + .5f, 1), foot = top_[r][t->x];
            const float turn = k->decid ? clampf((a - .76f) / .1f, 0, 1) : 0, leaf = t->dead ? 0 : !k->decid ? 1 : a > .88f ? clampf((.98f - a) / .1f, 0, 1) : clampf((a - .03f) / .09f, 0, 1), flower = !t->dead && t->h > tall_(t) * .45f && k->showy ? clampf(1 - fabsf(a - k->bloom * .5f - .03f) / (k->bloom * .5f + .035f), 0, 1) * 2.5f : 0;
            const float b_ = blow_[clampi(t->x / 16, 0, W / 16)], bend = b_ * (1 + .25f * sinf(ticks * (.11f + .02f * (t->seed & 3)) + t->seed % 7)) * .0011f * n; // it bows as a beam does, most at the top
            const float bottom = t->base * n; const int stem = n > 13 ? 2 : 1;
            for (int v = 0; v < n; v++) {
                const float s = (float)v / n, off = t->lean * v + bend * s * s * n * .5f; const int X = t->x + (int)floorf(off + .5f); for (int e = 0; e < (v < n * .3f ? stem : 1); e++) if (s < .92f || leaf < .3f) dot(r, X + e, foot - v, t->x, tone_(BARK_, t->dead ? 1.15f : .8f, near));
                if (v < bottom && n > 3) continue; const float in = (v - bottom) / fmaxf(n - bottom, 1); // from the foot of the crown to its top
                const float wide = 1.2f + n * k->wide; float w = k->shape == 1 ? wide * (1 - in) * (.75f + .5f * (v % 3 == 0)) : k->shape == 2 ? wide * sqrtf(1 - in * .8f) * ((v + (t->seed >> 4 & 3)) % 4 < 2 ? 1 : .35f) : wide * sqrtf(fmaxf(1 - (in * 2 - 1.02f) * (in * 2 - 1.02f) * .9f, 0)); w += (hashf(v, t->seed & 1023, 3) - .5f) * wide * .45f;
                for (int u = -(int)(w + .5f); u <= (int)(w + .5f); u++) {
                    const float h_ = hashf(u + 40, v, t->seed); if (n > 6 && h_ < .1f) continue; if (hashf(u + 40, v, t->seed + 5) > leaf) { if (leaf < .5f && !t->dead + (h_ < .5f) > 0 && ((u + v) % 4 == 0 || (v - u) % 4 == 0) && abs(u) < w * .8f) dot(r, X + u, foot - v, t->x, tone_(BARK_, .95f, near)); if (hashf(u + 40, v, t->seed + 6) >= flower * .6f) continue; }
                    const float lit = clampf(.5f + .45f * in + (u * sun > 0 ? .2f : -.2f) * (float)abs(u) / (wide + .1f) + (h_ - .5f) * .5f, 0, 1.2f); const int blossom = hashf(u + 40, v, t->seed + 6) < flower * .6f;
                    for (int q = 0; q < 3; q++) c[q] = blossom ? k->petal[q] : mixf(mixf(k->leaf[q], k->light[q], clampf(lit - .5f, 0, 1)), k->turns[q], turn * clampf(.5f + h_, 0, 1)); dot(r, X + u, foot - v, t->x, tone_(c, .5f + .55f * lit, near));
                }
            }
            if ((turn > .7f && leaf > .02f && leaf < .98f && n > 4 && rf() < .03f) || (flower > .5f && n > 4 && rf() < .004f)) for (int q = 0; q < LEAVES_; q++) if (!l_[q].on) { l_[q] = (Leaf){ t->x + (rf() - .5f) * n * .6f, foot - n * (.4f + .5f * rf()), 0, tone_(turn > .7f ? k->turns : k->petal, 1, near), 1, r }; break; }
        }
        for (int i = 0; i < LEAVES_; i++) if (l_[i].on && l_[i].row == r) dot(r, l_[i].x, l_[i].y, clampi(l_[i].x, 0, W - 1), l_[i].col);
    }
    int a = was0, e = was1; was0 = y0_; was1 = y1_; if (y0_ < a || e < a) a = y0_; if (y1_ > e) e = y1_; if (fresh) { a = 0; e = H - 1; fresh = 0; } y0_ = a; y1_ = e; return 1;
}
/** 0 and 1: the rows that changed. For tests: 2 how many trees stand, 3 how much of the earth is green, in hundredths, 4 the height of them all, 5 how many are dead, 6 how thick the mist is, in hundredths. */
EXPORT int far_get(int k) { float n = 0, h = 0, dead = 0, on = 0, green = 0, m = 0; if (k == 0) return y0_; if (k == 1) return y1_; for (int i = 0; i < TREES_; i++) if (t_[i].used && t_[i].year >= 0) { n++; h += t_[i].h; dead += t_[i].dead; } for (int r = 0; r < rows_; r++) for (int x = 0; x < W; x++) if (soil_[r][x]) { on++; green += turf_[r][x]; } for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) m += mist_[j][i]; return k == 2 ? n : k == 3 ? green / fmaxf(on, 1) * 100 : k == 4 ? h : k == 5 ? dead : m / (MW * MH) * 100; }
/** For pictures: goes on for so many seconds, and to a time of its year. */
EXPORT void far_run(float seconds, float to) { for (int k = seconds / DT; k > 0; k--) far_step(); if (to >= 0) round_ = to; }
