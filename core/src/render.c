// What you see, worked out from the matter itself: a picture of grains, rock and solids, one
// dot per pixel, and a map of the liquid that the shader turns into a smooth surface, with how damp matter is.
#include "zen.h"
#include <wasm_simd128.h>
enum { INK = 88 }; // rock darker than this is a line of ink, and the light on its edge doesn't wash it out
#define ADD(p, v) wasm_v128_store(p, wasm_f32x4_add(wasm_v128_load(p), v))
static uint32_t img[CELLS];
static float thick[CELLS], rough[CELLS], shown[CELLS], damp[CELLS], silt[CELLS], cloudy[CELLS];
static uint8_t liquid[CELLS * 4];
float body_damage(int i);
EXPORT uint32_t* image_ptr(void) { return img; }
EXPORT uint8_t* liquid_ptr(void) { return liquid; }

static inline uint32_t shade(int m, float k) {
    float r = clampf(mat[m][P_R] * k, 0, 255), gg = clampf(mat[m][P_G] * k, 0, 255), bb = clampf(mat[m][P_B] * k, 0, 255);
    return 0xff000000u | (uint32_t)bb << 16 | (uint32_t)gg << 8 | (uint32_t)r;
}
/** Rock and stone run from one colour to another through their beds. */
static inline uint32_t tint(int m, int s, float k) { const float t = s / 255.f; float o[3]; for (int q = 0; q < 3; q++) o[q] = clampf((mat[m][P_DRY_R + q] + (mat[m][P_R + q] - mat[m][P_DRY_R + q]) * t) * k, 0, 255); return 0xff000000u | (uint32_t)o[2] << 16 | (uint32_t)o[1] << 8 | (uint32_t)o[0]; }
static inline float vary(int m, int s) { return 1 + (s / 255.f - .5f) * mat[m][P_VARY]; }
/** Colours land that isn't there to touch, wherever a stroke has been laid, as this rock is coloured. It's drawn before the garden's own strokes replace it. */
EXPORT void backdrop(int m) { for (int c = 0; c < CELLS; c++) { const int s = fold_[c] ? rock_tone(c % W, c / W, rock_seed, mat[m][P_FABRIC]) : 0; img[c] = fold_[c] ? tint(m, s, vary(m, s)) : 0; } }

/** A crack is dark where the bond beside a pixel has gone. */
static inline float cracked(int a, int b2, int c, int e) { int m = a > b2 ? a : b2; if (c > m) m = c; if (e > m) m = e; return 1 - .5f * m / 255.f; }

static inline uint32_t mix(uint32_t a, uint32_t c, float k) { uint32_t o = 0xff000000u; for (int s = 0; s < 24; s += 8) o |= (uint32_t)(((a >> s) & 255) * (1 - k) + ((c >> s) & 255) * k) << s; return o; }
static inline uint32_t mossed(uint32_t c, float m, int s, float lit) { return m > .02f ? mix(c, shade(mossy, vary(mossy, s) * lit), clampf(m * 1.1f, 0, .92f)) : c; }

/** Bare wood that sun has bleached: silver, with its grain still showing. */
static inline uint32_t silvered(uint32_t c, int jin, float k) { return jin ? mix(c, 0xff000000u | (uint32_t)clampf(150 * k, 0, 255) << 16 | (uint32_t)clampf(148 * k, 0, 255) << 8 | (uint32_t)clampf(144 * k, 0, 255), jin / 255.f * .95f) : c; } // sawn wood goes greyer than wood that was stripped
static inline uint32_t bleached(uint32_t c, int jin, float k) { return jin ? mix(c, 0xff000000u | (uint32_t)clampf(168 * k, 0, 255) << 16 | (uint32_t)clampf(186 * k, 0, 255) << 8 | (uint32_t)clampf(196 * k, 0, 255), jin / 255.f * .92f) : c; }

/** Bamboo: smooth and a little green, with a pale ring and a dark one at each joint. */
static inline uint32_t cane_(int along, int edge, int top, float k) { const int q = (along + 3) % 9; const float s = clampf(.55f + k * .4f, .6f, 1.25f) * (q == 0 ? .62f : q == 1 ? 1.16f : 1) * (top ? 1.12f : edge ? .86f : 1); return 0xff000000u | (uint32_t)clampf(96 * s, 0, 255) << 16 | (uint32_t)clampf(164 * s, 0, 255) << 8 | (uint32_t)clampf(172 * s, 0, 255); }
static inline uint32_t wood_(uint32_t c, float k) { return c ? c : shade(timber, k); }
/** What time has done to it: rock darkens and warms, bark splits, a cut closes over, and lichen grows on all of them. */
static inline uint32_t rgb_(float r, float gg, float bb) { return 0xff000000u | (uint32_t)clampf(bb, 0, 255) << 16 | (uint32_t)clampf(gg, 0, 255) << 8 | (uint32_t)clampf(r, 0, 255); }
static inline uint32_t aged(uint32_t c, int m, int w, int lich, float k, int s) {
    if (w) {
        if (m != timber) { const float g_ = (mat[m][P_R] + mat[m][P_G] + mat[m][P_B]) / 3, d_ = mat[m][P_FABRIC] > 0 ? .3f : 0; c = mix(c, rgb_((74 + (g_ - 74) * d_) * k, (69 + (g_ - 69) * d_) * k, (62 + (g_ - 66) * d_) * k), w / 255.f * (d_ > 0 ? .42f : .62f)); }
        else if (w < BARK_FLAKED) c = mix(c, rgb_(52, 38, 30), w / 79.f * .62f);
        else if (w < BARK_CALLUS) c = mix(c, rgb_(186 * k, 122 * k, 76 * k), (w - BARK_FLAKED + 1) / 20.f * .6f);
        else if (w < BARK_CUT) c = mix(c, rgb_(178 * k, 134 * k, 96 * k), (w - BARK_CALLUS + 1) / 50.f * .8f);
        else if (w < BARK_HOLLOW) c = mix(rgb_(150, 132, 110), rgb_(222, 188, 138), (w - BARK_CUT) / 49.f);
        else c = mix(rgb_(96, 72, 52), rgb_(38, 29, 25), (w - BARK_HOLLOW) / 55.f);
    }
    if (lich & 7) { static const float C[4][3] = { { 0 }, { 148, 162, 134 }, { 190, 150, 72 }, { 182, 184, 172 } }; const float* l = C[lich >> 6]; const float v = .9f + (s & 63) / 63.f * .2f; c = mix(c, rgb_(l[0] * v, l[1] * v, l[2] * v), (lich & 7) / 7.f * (.5f + (lich >> 3 & 7) * .035f) * (m == timber ? .62f : 1)); }
    return c;
}
/** A smear of mud, unevenly thick. */
static inline uint32_t muddy(uint32_t c, float m, int s) { return m > .02f ? mix(c, shade(soil, vary(soil, s) * .8f), clampf(m * (1.25f - (s & 63) / 63.f * .6f), 0, .95f)) : c; }

/** Roots show only as richer ground: how many there are around each spot, spread softly. */
static float rooty[CELLS], woody_[CELLS];
static void rootiness(void) {
    static float t[CELLS]; static int turn; if (turn++ % 12) return; enum { R = 5 };
    for (int c = 0; c < CELLS; c++) t[c] = root_at[c] && root_at[c] != 255;
    for (int pass = 0; pass < 2; pass++) { // a box each way, twice over, is near enough to a soft round brush
        static float u[CELLS];
        for (int y = 0; y < H; y++) { float s = 0; for (int x = -R; x < W; x++) { if (x + R < W) s += t[y * W + x + R]; if (x - R - 1 >= 0) s -= t[y * W + x - R - 1]; if (x >= 0) u[y * W + x] = s / (2 * R + 1); } }
        for (int x = 0; x < W; x++) { float s = 0; for (int y = -R; y < H; y++) { if (y + R < H) s += u[(y + R) * W + x]; if (y - R - 1 >= 0) s -= u[(y - R - 1) * W + x]; if (y >= 0) t[y * W + x] = s / (2 * R + 1); } }
    }
    for (int c = 0; c < CELLS; c++) rooty[c] += (t[c] - rooty[c]) * .25f, woody_[c] += (root_show[c] / 255.f - woody_[c]) * .25f; // it comes and goes slowly
}

/* Standing trees, each pixel where its own branch has moved to. Nearer branches cover those behind,
 * and leaves cover wood. Where a branch bends enough to open a crack along itself, it's filled. */
static float near_[CELLS]; enum { LEAF = 1000 };
static uint32_t bark[CELLS];
/* Most of what you see hasn't changed since the last frame, so its colour is kept with a key of what it was
 * worked out from. Each is worked out afresh every half second or so all the same. */
static uint32_t key_[CELLS], kept_[CELLS]; static int turn_;
static inline int some8(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v != 0; }
static void draw_trees(void) {
    // Only the pixels that trees have: the rest of the world isn't looked at.
    static int tx[CELLS], ty[CELLS], who[CELLS], list[CELLS], used[CELLS * 3], nused; static float tz[CELLS]; static int begun;
    if (!begun) { begun = 1; for (int c = 0; c < CELLS; c++) { near_[c] = -1e9f; who[c] = -1; } }
    for (int k = 0; k < nused; k++) near_[used[k]] = -1e9f; nused = 0; shears_show();
    for (int leaf = 0; leaf < 2; leaf++) {
        int n = 0; const uint8_t* from = leaf ? veg : own_tree;
        for (int w = 0; w < CELLS; w += 8) if (some8(from + w)) for (int c = w; c < w + 8; c++) if (leaf ? veg[c] && (veg[c] == leafy || veg[c] == tree_seed) : tree_wood(c)) { who[c] = tree_moved(c, leaf, &tx[c], &ty[c], &tz[c]); if (leaf) tz[c] += LEAF; if (who[c] >= 0) list[n++] = c; }
        for (int a = 0; a < n; a++) {
            const int c = list[a];
            uint32_t col = leaf ? plant_shade(veg[c], veg_tone[c], veg_dry[c] / 255.f) : bark[c]; if (shears_lit(who[c])) col = mix(col, 0xffbee8ffu, .42f); if (!leaf && tree_wired(who[c], c)) col = 0xff5a8ed2u;
            for (int q = 0; q < 3; q++) { // itself, then the cracks to its right and below
                int x = tx[c], y = ty[c]; float z = tz[c];
                if (q) { const int o = c + (q == 1 ? 1 : W); if (o >= CELLS || (q == 1 && c % W == W - 1) || who[o] < 0) continue; const int dx = tx[o] - x, dy = ty[o] - y; if ((abs(dx) != 2 && abs(dy) != 2) || abs(dx) > 2 || abs(dy) > 2 || !tree_joined(who[c], who[o])) continue; x += dx / 2; y += dy / 2; z -= 30; }
                if (!in_world(x, y)) continue; const int e = y * W + x; if (z <= near_[e]) continue;
                // It goes behind solid things and the ground, but not behind what's falling past it.
                if (near_[e] < -1e8f && img[e] && !(body_at[e] ? b[body_at[e] - 1].lying && b[body_at[e] - 1].mat == timber : g_head[e] >= 0 && light_grain(g_head[e]))) continue;
                if (near_[e] < -1e8f) used[nused++] = e; near_[e] = z; img[e] = col; damp[e] = leaf ? 0 : rock_damp[c];
            }
        }
        for (int a = 0; a < n; a++) who[list[a]] = -1;
    }
}

/** For the water's colour: how much of it lies above each pixel, how far down the bed is, and how wide the water is there, and whether something floats on it. */
static uint8_t path[CELLS * 4];
EXPORT uint8_t* path_ptr(void) { return path; }
static void reach(void) {
    enum { AIR_, WET, IN_, BED }; static uint8_t is[CELLS], used[H]; static float up[W + 2], on[W + 2]; static uint8_t firm[W + 2];
    // Only the rows and columns that have water in or beside them.
    uint8_t rows[H]; memset(rows, 0, sizeof rows); int x0 = W, x1 = 0;
    for (int k = 0; k < d.n; k++) { const int x = d.x[k], y = clampi((int)d.y[k], 0, H - 1); rows[y] = 1; if (x < x0) x0 = x; if (x > x1) x1 = x; }
    x0 = clampi(x0 - 5, 0, W); x1 = clampi(x1 + 6, 0, W); uint8_t live[H]; for (int y = 0; y < H; y++) { live[y] = 0; for (int k = -3; k <= 3; k++) if (y + k >= 0 && y + k < H && rows[y + k]) live[y] = 1; }
    for (int y = 0; y < H; y++) { if (used[y]) memset(path + y * W * 4, 0, W * 4); used[y] = live[y]; if (!live[y]) memset(is + y * W, 0, W); }
#define ROWS for (int y = 0; y < H; y++) if (live[y])
    ROWS for (int c = y * W + x0; c < y * W + x1; c++) is[c] = (rock[c] && !own_tree[c]) || resting[c] ? BED : shown[c] > .5f ? WET : body_at[c] && !limb_at(c) ? IN_ : shown[c] > .1f && (img[c] || (y && is[c - W] == IN_)) ? WET : img[c] && y && is[c - W] == IN_ ? IN_ : AIR_; // it's thinner where things float in it
    // A gap less than a pixel high, under something afloat or between grains on the bed, is full of water too.
    ROWS if (y && y < H - 1) for (int c = y * W + (x0 ? x0 : 1); c < y * W + (x1 < W ? x1 : W - 1); c++) if (is[c] == AIR_ && !img[c] && is[c - W] != AIR_ && is[c + W] != AIR_ && (is[c - W] == WET || is[c + W] == WET || is[c - 1] == WET || is[c + 1] == WET)) { is[c] = WET; liquid[c * 4] = 255; }
    ROWS for (int x = x0; x < x1;) {
        int e = x; while (e < x1 && (is[y * W + e] == WET || is[y * W + e] == IN_)) e++;
        const int wide = e - x > 63 ? 252 : (e - x) * 4; for (int q = x; q < e; q++) { // near the floor a pool narrows, but it's still the same pool
            const int over = y ? path[((y - 1) * W + q) * 4 + 2] - 1 : 0; path[(y * W + q) * 4 + 2] = over > wide ? over : wide;
        }
        x = e == x ? e + 1 : e;
    }
    // Down from the surface, then up from the bed, spreading a little to the sides. What floats is passed through. Water that rests on nothing has no bed: it's flying.
    for (int way = 0; way < 2; way++) {
        memset(up, 0, sizeof up); memset(on, 0, sizeof on); memset(firm, 0, sizeof firm);
        for (int j = 0; j < H; j++) {
            const int y = way ? H - 1 - j : j, e = y * W, back = way ? e + W : e - W; if (!live[y]) { memset(up, 0, sizeof up); memset(firm, 0, sizeof firm); continue; }
            if (way) { // does it rest on anything, itself or through the water beside it?
                static uint8_t now[W + 2]; for (int x = x0; x < x1; x++) { const int c = e + x; now[x + 1] = (is[c] == WET || is[c] == IN_) && (y > H - 3 || firm[x] || firm[x + 1] || firm[x + 2] || is[c + W] == BED || (img[c + W] && g_head[c + W] >= 0)); }
                for (int x = x0 + 1; x < x1; x++) now[x + 1] |= now[x] && is[e + x] == WET; for (int x = x1 - 2; x >= x0; x--) now[x + 1] |= now[x + 2] && is[e + x] == WET; memcpy(firm, now, sizeof firm);
            }
            for (int x = x0; x < x1; x++) {
                const uint8_t k = is[e + x]; if (k == AIR_ || k == BED || !j) { on[x + 1] = 0; continue; }
                float t = 2 * up[x + 1], n = 2; if (x && (way || is[back + x - 1] != BED)) { t += up[x]; n++; } if (x < W - 1 && (way || is[back + x + 1] != BED)) { t += up[x + 2]; n++; }
                const float v = on[x + 1] = way && !firm[x + 1] ? 100 : t / n + (k == WET); path[(e + x) * 4 + way] = v > 127 ? 254 : v * 2;
                if (!way) { const int b_ = back + x, o = is[b_] == AIR_ ? 0 : ((path[b_ * 4 + 3] * 2 + (x ? path[b_ * 4 - 1] : 0) + (x < W - 1 ? path[b_ * 4 + 7] : 0)) >> 2) - 18; path[(e + x) * 4 + 3] = k == IN_ ? 255 : o > 0 ? o : 0; }
            }
            memcpy(up, on, sizeof up);
        }
    }
#undef ROWS
}

/** A pool's colour comes from how far light goes through it, so a little water in the air has none. Each drop keeps its own, which follows where it is
 * over about a second: lifted water clears as you hold it, and poured water takes on the pool's colour as it mixes in. */
static uint8_t tone_[GN * 4];
EXPORT uint8_t* tone_ptr(void) { return tone_; }
static float bend(float a, float e, float x) { x = clampf((x - a) / (e - a), 0, 1); return x * x * (3 - 2 * x); }
static void tones(void) {
    static float sum[GN][4]; static int last, had; const int new_ = liquid_ticks < 120 || liquid_ticks - last > 60; const float t = clampf((liquid_ticks - last) * DT, 0, .5f); last = liquid_ticks;
    if (!d.n && !had) return; had = d.n > 0; memset(sum, 0, sizeof sum); memset(tone_, 0, sizeof tone_);
    const float in = new_ ? 1 : 1 - expf(-t / .9f), deep = new_ ? 1 : 1 - expf(-t / .5f), slow = 1 - expf(-t / 1.2f), fast = 1 - expf(-t / .4f);
    for (int k = 0; k < d.n; k++) {
        const int x = clampi((int)d.x[k], 0, W - 1), y = clampi((int)d.y[k], 0, H - 1); int c = y * W + x; if (!path[c * 4 + 2] && y < H - 1) c += W;
        const float under = path[c * 4] * .5f, bed = path[c * 4 + 1] * .5f, wide = path[c * 4 + 2] * .25f; float is = 0;
        if (wide > 0 && bed < 95) { // resting on something
            const float sp = fabsf(d.vx[k]) + fabsf(d.vy[k]), pool = bend(10, 40, wide), still = 1 - bend(6, 30, sp); is = (pool > still ? pool : still) * bend(1, 4, under + bed);
            const float e = d.tone[k] < .02f ? 1 : deep; d.under[k] += (under - d.under[k]) * e; d.bed[k] += (bed - d.bed[k]) * e;
        }
        d.tone[k] += (is - d.tone[k]) * (is > d.tone[k] ? in : new_ ? 1 : fast + (slow - fast) * bend(6, 24, wide)); // thin water clears sooner
        const float gx = clampf(d.x[k] / HC - .5f, 0, GW - 1.01f), gy = clampf(d.y[k] / HC - .5f, 0, GH - 1.01f); const int i = gx, j = gy; const float a = gx - i, b_ = gy - j, m = d.mass[k] + 1e-4f;
        const v128_t all = wasm_f32x4_make(m * d.under[k], m * d.bed[k], m * d.tone[k], m), l = wasm_f32x4_mul(all, wasm_f32x4_splat(1 - a)), r = wasm_f32x4_mul(all, wasm_f32x4_splat(a)), hi = wasm_f32x4_splat(1 - b_), lo = wasm_f32x4_splat(b_); float *s = sum[j * GW + i], *z = s + GW * 4;
        ADD(s, wasm_f32x4_mul(l, hi)); ADD(s + 4, wasm_f32x4_mul(r, hi)); ADD(z, wasm_f32x4_mul(l, lo)); ADD(z + 4, wasm_f32x4_mul(r, lo));
    }
    for (int c = 0; c < GN; c++) if (sum[c][3] > 0) { const float n = 1 / sum[c][3]; tone_[c * 4] = fminf(sum[c][0] * n * 2 + .5f, 255); tone_[c * 4 + 1] = fminf(sum[c][1] * n * 2 + .5f, 255); tone_[c * 4 + 2] = sum[c][2] * n * 255 + .5f; tone_[c * 4 + 3] = 255; }
}
/* Caves are hollows, not holes: behind them the rock goes on. How dark it gets follows how far a spot is from open sky, going round the rock. */
static uint32_t wall_[CELLS]; static uint8_t far_[CELLS]; static float shut[CELLS];
uint8_t sky_[CELLS]; // where you see through to the sky, under arches and overhangs
EXPORT uint8_t* sky_ptr(void) { return sky_; }
void render_walls(void) {
    memset(sky_, 0, sizeof sky_);
    int m = 0; for (int x = 0; x < W && !m; x++) m = rock[(H - 1) * W + x];
    for (int c = 0; c < CELLS; c++) { wall_[c] = m ? tint(m, rock_tone(c % W, c / W, rock_seed, mat[m][P_FABRIC]), 1) & 0xffffff : 0; far_[c] = 0; shut[c] = -1; }
}
static inline int walled(int c) { return (rock[c] && !own_tree[c]) || resting[c]; }
static void hollows(void) {
    static int turn; static uint8_t t[CELLS]; const int part = turn++ % 12; // a piece of it each time
    if (part == 0) { // row by row, as it lies in memory: column by column this took a hundred times as long
        static uint8_t open_[W]; memset(open_, 1, sizeof open_);
        for (int y = 0, c = 0; y < H; y++) for (int x = 0; x < W; x++, c++) { const int solid = walled(c); if (solid) open_[x] = 0; t[c] = open_[x] || (sky_[c] && !solid) ? 0 : 255; }
    }
#define NEAR(e) if (t[e] + 1 < v) v = t[e] + 1;
    else if (part < 9) { if (part & 1) for (int y = 1; y < H; y++) for (int x = 1; x < W - 1; x++) { const int c = y * W + x; if (!t[c] || walled(c)) continue; int v = t[c]; NEAR(c - 1) NEAR(c - W) if (v < t[c]) t[c] = v; }
        else for (int y = H - 2; y >= 0; y--) for (int x = W - 2; x > 0; x--) { const int c = y * W + x; if (!t[c] || walled(c)) continue; int v = t[c]; NEAR(c + 1) NEAR(c + W) if (v < t[c]) t[c] = v; } }
    else if (part == 9) memcpy(far_, t, sizeof t);
#undef NEAR
    for (int c = 0; c < CELLS; c++) if (!(img[c] >> 31)) {
        const float k = clampf((far_[c] - 2) / 40.f, 0, 1), to = k * (2 - k); if (shut[c] < 0) { if (turn > 12) shut[c] = to; } else shut[c] += (to - shut[c]) * .08f;
        if (shut[c] > .01f) img[c] = wall_[c] | (uint32_t)(shut[c] * 110) << 24;
    }
}
EXPORT void render(void) {
    memset(img, 0, sizeof img); memset(damp, 0, sizeof damp);
    turn_++;
    // Rock, lighter where it meets the open.
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        if (!(x & 7) && !some8(rock + y * W + x)) { x += 7; continue; }
        const int c = y * W + x; if (!rock[c]) continue;
        const int in = x && x < W - 1 && y && y < H - 1, right = in && rock[c + 1] ? rock_r[c] : 0, down = in && rock[c + W] ? rock_d[c] : 0, left = in && rock[c - 1] ? rock_r[c - 1] : 0, up = in && rock[c - W] ? rock_d[c - W] : 0, top = y && !rock[c - W] ? 2 : y > 1 && !rock[c - 2 * W] ? 1 : 0;
        uint32_t* to = &(own_tree[c] ? bark : img)[c]; if (!own_tree[c]) damp[c] = rock_damp[c];
        const int jin = own_tree[c] ? tree_jin(c) : 0; const uint32_t key = (1 | (rock[c] & 31) << 1 | rock_shade[c] << 6 | top << 14 | (uint32_t)(rock_moss[c] * 31) << 16 | (uint32_t)(rock_mud[c] * 31) << 21 | (uint32_t)((right + down * 3 + left * 5 + up * 7) & 63) << 26) ^ (rock[c] >> 5) * 0x9e3779b1u ^ ((jin >> 3) | rock_worn[c] << 6 | rock_lich[c] << 15) * 2654435761u ^ (own_tree[c] && root_wood(c) && y && resting[c - W] ? 0x5a5a5a : 0);
        if (key == key_[c] && ((c * 7 + turn_) & 31)) { *to = kept_[c]; continue; }
        float k = vary(rock[c], rock_shade[c]);
        // Bark has no lit edge: a tree is the same to look at whether it's standing or in pieces.
        if (rock[c] != timber && rock_shade[c] >= INK) k *= top == 2 ? 1.3f : top ? 1.12f : 1;
        k *= cracked(right, down, left, up);
        key_[c] = key; *to = kept_[c] = muddy(mossed(aged(bleached(rock[c] == timber ? wood_(own_tree[c] ? bark_at(c, k) : 0, k) : tint(rock[c], rock_shade[c], k), jin, k), rock[c], rock_worn[c], rock_lich[c], k, rock_shade[c]), rock_moss[c], rock_shade[c], 1.1f), rock_mud[c], (c * 37) & 255);
        if (own_tree[c] && root_wood(c) && y && resting[c - W] && g_head[c - W] >= 0 && !light_grain(g_head[c - W])) *to = kept_[c] = mix(*to, shade(soil, .86f), .72f); // under the ground a root hardly shows
    }
    rootiness(); const uint32_t humus = mix(shade(soil, .62f), shade(timber, .5f), .35f);
    for (int i = 0; i < g.n; i++) {
        const int c = g.cell[i], m = g.mat[i]; if (tree_wood(c)) continue; damp[c] = grain_full(i);
        const uint32_t key = (m & 31) << 1 | g.shade[i] << 6 | (uint32_t)(clampf(g.spare[i], 0, 2) * 60 + .5f) << 17 ^ (uint32_t)(fminf(g.silt[i], 1) * 15) << 27 ^ (uint32_t)(fminf(g.rich[i], 1.2f) * 40) * 2654435761u ^ (uint32_t)(m >> 5) * 0x9e3779b1u; if (key == key_[c] && ((c * 7 + turn_) & 31)) { img[c] = kept_[c]; continue; }
        uint32_t col = m == leafy || m == straw || m == petal || m == mushroom || m == frond || (m == tree_seed && g.shade[i] >> 12) ? plant_shade(m, g.shade[i], g.spare[i]) : shade(m, vary(m, m == wild_seed ? g.shade[i] & 255 : g.shade[i]));
        if (g.silt[i] > .05f && !EARTH(m)) col = mix(col, shade(soil, vary(soil, g.shade[i]) * 1.15f), fminf(g.silt[i], 1) * .55f); // a skin of settled silt
        if (g.rich[i] > .2f && !light_grain(i)) col = mix(col, humus, clampf((g.rich[i] - .2f) * (EARTH(m) ? .55f : .7f), 0, .55f)); // rich earth is dark
        if (m == timber && g.spare[i] > 0) col = mix(col, shade(soil, vary(soil, g.shade[i])), clampf(g.spare[i] * .5f, 0, 1)); if (EARTH(m) && g.spare[i] > 0) col = mossed(col, g.spare[i], g.shade[i], 1); if (rooty[c] > .01f && EARTH(m)) col = mix(col, humus, clampf(rooty[c] * 1.1f, 0, .4f)); if (woody_[c] > .02f && !light_grain(i)) col = mix(col, shade(timber, .86f + (g.shade[i] & 31) / 160.f), woody_[c] * .5f);
        key_[c] = key; img[c] = kept_[c] = col;
    }
    // Solids: the pattern belongs to the piece and turns with it.
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < body_top; i++) if (b[i].used && b[i].back == pass) { // what stands at the back comes last, and fills in
        Body* o = &b[i]; const Lump* l = &o->k; float ex = fabsf(o->dc) * o->hw + fabsf(o->ds) * o->hh, ey = fabsf(o->ds) * o->hw + fabsf(o->dc) * o->hh, dmg = body_damage(i); int wood = mat[o->mat][P_BEND_HZ] > 0, u, v;
        float cx = o->dx + o->bx * o->dc - o->by * o->ds, cy = o->dy + o->bx * o->ds + o->by * o->dc;
        for (int y = clampi(cy - ey, 0, H - 1); y <= clampi(cy + ey, 0, H - 1); y++) for (int x = clampi(cx - ex, 0, W - 1); x <= clampi(cx + ex, 0, W - 1); x++) {
            float dx = x + .5f - o->dx, dy = y + .5f - o->dy, lx = dx * o->dc + dy * o->ds, ly = -dx * o->ds + dy * o->dc;
            if ((pass ? img[y * W + x] != 0 : body_at[y * W + x] != i + 1) || !body_px(o, lx, ly, &u, &v)) continue;
            uint32_t hsh = (u * 73856093u) ^ (v * 19349663u) ^ (o->seed * 83492791u); hsh ^= hsh >> 15; hsh *= 2246822519u; hsh ^= hsh >> 13;
            // Which sides of the pixel are open, so edges can be lit from above whichever way up it is.
            int L = !u || !l->px[v][u - 1], R = u == LN - 1 || !l->px[v][u + 1], T = !v || !l->px[v - 1][u], B = v == LN - 1 || !l->px[v + 1][u];
            float k, up = wood ? (T - B) * o->dc : (T - B) * o->dc + (L - R) * o->ds;
            if (wood) { uint32_t row = (v * 2654435761u) ^ (o->mat * 40503u); k = .86f + ((row >> 12) & 63) / 200.f + ((hsh >> 5) & 31) / 260.f; if (T || B) k *= .66f; if (dmg > .05f && fabsf(fabsf(lx - o->bx) - o->hw) < 1.5f && (hsh & 3) < 2) k *= 1 - dmg * .8f; }
            else k = .84f + ((hsh >> 5) & 63) / 190.f;
            if (o->toned) { // cut from something fixed: it keeps the look it had there
                float top = wood ? 0 : clampf(T * o->dc + L * o->ds, 0, 1); int T2 = v > 1 && !T && !l->px[v - 2][u];
                k = vary(o->mat, o->tone[v][u]) * (o->tone[v][u] < INK && !wood ? 1 : 1 + .3f * top + (T2 && !T && !wood ? .12f * clampf(o->dc, 0, 1) * (top <= 0) : 0));
            } else k *= 1 + .28f * clampf(up, -1, 1);
            k *= cracked(l->r[v][u] * !R, l->d[v][u] * !B, L ? 0 : l->r[v][u - 1], T ? 0 : l->d[v - 1][u]);
            img[y * W + x] = muddy(mossed(aged((o->lying || o->tree ? bleached : silvered)(o->rot > 0 ? mix(o->of ? wood_(bark_color(o->of - 1, o->girth[v][u], k), k) : shade(o->mat, k), shade(soil, k), clampf(o->rot * .55f, 0, .55f)) : o->cane ? cane_(o->grown && u < LN / 2 + 14 ? v : u, L || R || T || B, T, k) : wood ? wood_(o->of ? bark_color(o->of - 1, o->girth[v][u], k) : 0, k) : tint(o->mat, o->toned ? o->tone[v][u] : 128, k), o->jin[v][u], k), o->mat, o->worn[v][u], o->lich[v][u], k, o->toned ? o->tone[v][u] : hsh & 255), o->moss[v][u], o->toned ? o->tone[v][u] : hsh & 255, 1.1f), o->mud[v][u], hsh & 255); damp[y * W + x] = fmaxf(o->damp[v][u], .8f * body_full(o));
        }
    }
    // Leaves and grass, behind anything solid.
    draw_trees();
    for (int w = 0; w < CELLS; w += 8) if (some8(veg + w)) for (int c = w; c < w + 8; c++) if (veg[c] && veg[c] != leafy && veg[c] != tree_seed) { int x, y; blown(c, &x, &y); if (!in_world(x, y)) continue; const int e = y * W + x; if (!img[e] || (g_head[e] >= 0 && g.mat[g_head[e]] != soil && !body_at[e]) || (near_[e] > -1e8f && near_[e] < LEAF - 100)) { img[e] = plant_shade(veg[c], veg_tone[c], veg_dry[c] / 255.f); if (veg[c] == frond && shown[e] > .3f && c >= 2 * W && shown[c - 2 * W] > .3f) damp[e] = .35f; } }
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].leaves) {
        const Body* o = &b[i]; int e = 24, u, v;
        for (int y = clampi(o->dy - e, 0, H - 1); y <= clampi(o->dy + e, 0, H - 1); y++) for (int x = clampi(o->dx - e, 0, W - 1); x <= clampi(o->dx + e, 0, W - 1); x++) {
            int at = body_at[y * W + x]; if (img[y * W + x] && !(!at && o->tree && g_head[y * W + x] >= 0 && light_grain(g_head[y * W + x])) && !(at && (at == i + 1 || (o->tree && b[at - 1].tree == o->tree)))) continue; float dx = x + .5f - o->dx, dy = y + .5f - o->dy; u = floorf(dx * o->dc + dy * o->ds + LN / 2 + .002f); v = floorf(-dx * o->ds + dy * o->dc + LN / 2 + .002f);
            if (u >= 0 && v >= 0 && u < LN && v < LN && o->leaf[v][u]) img[y * W + x] = plant_shade(leafy, o->leaf_tone[v][u], o->leaf_dry[v][u] / 255.f);
        }
    }
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].nfungus) {
        const Body* o = &b[i]; int u, v; for (int y = clampi(o->dy - 24, 0, H - 1); y <= clampi(o->dy + 24, 0, H - 1); y++) for (int x = clampi(o->dx - 24, 0, W - 1); x <= clampi(o->dx + 24, 0, W - 1); x++) {
            const int e = y * W + x; if (img[e] && (rock[e] || resting[e] || body_at[e])) continue; float dx = x + .5f - o->dx, dy = y + .5f - o->dy; u = floorf(dx * o->dc + dy * o->ds + LN / 2 + .002f); v = floorf(-dx * o->ds + dy * o->dc + LN / 2 + .002f);
            if (u >= 0 && v >= 0 && u < LN && v < LN && o->fungus[v][u]) img[e] = plant_shade(mushroom, o->fungus[v][u] & 31, 0);
        }
    }
    // A winged seed turns as it comes down, its wing now on one side and now on the other. A real one turns every couple of pixels, too fast to see, so this is slower.
    for (int i = 0; i < g.n; i++) if (g.mat[i] == tree_seed && g.fl[i] & G_AWAKE && !(g.fl[i] & G_HELD) && g.vy[i] > 8 && seed_air(i) > 0) { const int c = g.cell[i], q = (c / W + i) % 6, x = c % W + (q < 2 ? 1 : q == 3 || q == 4 ? -1 : 0), e = c / W * W + x; if (x != c % W && x >= 0 && x < W && !img[e]) img[e] = plant_shade(tree_seed, g.shade[i] & ~31 | 28, 0); }
    visitors_draw(img);
    // The liquid's thickness and how rough it is: each drop spreads over the four by four pixels around it.
    static uint8_t had[H]; uint8_t rows[H]; memset(rows, 0, sizeof rows); // only rows with liquid in them, or that had some, are cleared
    for (int k = 0; k < d.n; k++) rows[clampi((int)d.y[k], 0, H - 1)] = 1;
    for (int y = 0, near = 0; y < H; y++) { near = 0; for (int q = -3; q <= 3; q++) if (y + q >= 0 && y + q < H && rows[y + q]) near = 1; if (near || had[y]) { memset(thick + y * W, 0, W * 4); memset(rough + y * W, 0, W * 4); memset(silt + y * W, 0, W * 4); } had[y] = near; }
    const v128_t one = wasm_f32x4_splat(1), none = wasm_f32x4_splat(0), wide = wasm_f32x4_splat(1 / 3.6f);
    for (int k = 0; k < d.n; k++) {
        const float x = d.x[k] - .5f, y = d.y[k] - .5f, s = sqrtf(d.vx[k] * d.vx[k] + d.vy[k] * d.vy[k]); const int cx = clampi(floorf(x), 1, W - 3) - 1, cy = clampi(floorf(y), 1, H - 3) - 1;
        const v128_t dx = wasm_f32x4_sub(wasm_f32x4_add(wasm_f32x4_splat(cx), wasm_f32x4_const(0, 1, 2, 3)), wasm_f32x4_splat(x)), dx2 = wasm_f32x4_mul(dx, dx), m = wasm_f32x4_splat(d.mass[k]), sp = wasm_f32x4_splat(s), dirt = wasm_f32x4_splat(d.silt[k]);
        for (int j = 0; j < 4; j++) {
            const float dy = cy + j - y; const int c = (cy + j) * W + cx; v128_t w = wasm_f32x4_pmax(none, wasm_f32x4_sub(one, wasm_f32x4_mul(wasm_f32x4_add(dx2, wasm_f32x4_splat(dy * dy)), wide))); w = wasm_f32x4_mul(wasm_f32x4_mul(w, w), m);
            ADD(thick + c, w); ADD(rough + c, wasm_f32x4_mul(w, sp)); ADD(silt + c, wasm_f32x4_mul(w, dirt));
        }
    }
#define LIM(v, hi) wasm_f32x4_pmin(wasm_f32x4_splat(hi), wasm_f32x4_pmax(none, v))
#define F(v) wasm_f32x4_splat(v)
    for (int c = 0; c < CELLS; c += 4) {
        // Small changes are eased in, so drops shuffling at the surface don't make it twitch. Big
        // ones, like a splash, show at once.
        const v128_t t = wasm_v128_load(thick + c), was = wasm_v128_load(shown + c), pic = wasm_v128_load(img + c);
        if (!wasm_v128_any_true(wasm_v128_or(wasm_v128_or(t, pic), wasm_f32x4_gt(was, F(.004f))))) { wasm_v128_store(shown + c, none); wasm_v128_store(cloudy + c, none); wasm_v128_store(liquid + c * 4, none); continue; }
        const v128_t e = wasm_f32x4_sub(t, was), quick = LIM(wasm_f32x4_mul(wasm_f32x4_sub(wasm_f32x4_abs(e), F(.35f)), F(1.6f)), 1), now = wasm_f32x4_add(was, wasm_f32x4_mul(e, wasm_f32x4_add(F(.12f), wasm_f32x4_mul(F(.88f), quick)))), any = wasm_f32x4_gt(t, none), n = wasm_f32x4_div(one, wasm_f32x4_pmax(t, F(1e-6f)));
        wasm_v128_store(shown + c, now);
        // Matter shows how damp it is here, and open water how much soil it carries.
        const v128_t full = wasm_v128_and(any, LIM(wasm_f32x4_mul(wasm_f32x4_mul(wasm_v128_load(silt + c), n), F(3)), 1)), old = wasm_v128_load(cloudy + c), soil_ = wasm_f32x4_add(old, wasm_f32x4_mul(wasm_f32x4_sub(full, old), F(.15f))); wasm_v128_store(cloudy + c, soil_);
        const v128_t R = LIM(wasm_f32x4_mul(now, F(105)), 255), G = wasm_v128_and(any, LIM(wasm_f32x4_mul(wasm_f32x4_mul(wasm_v128_load(rough + c), n), F(.9f)), 255)), A = wasm_f32x4_mul(LIM(wasm_v128_bitselect(wasm_v128_load(damp + c), soil_, wasm_i32x4_ne(pic, none)), 1), F(255));
        wasm_v128_store(liquid + c * 4, wasm_v128_or(wasm_v128_or(wasm_i32x4_trunc_sat_f32x4(R), wasm_i32x4_shl(wasm_i32x4_trunc_sat_f32x4(G), 8)), wasm_i32x4_shl(wasm_i32x4_trunc_sat_f32x4(A), 24)));
    }
    for (int c = 0; c < CELLS; c++) { if (!(c & 7) && !some8(rock + c) && !some8(resting + c) && !some8((const uint8_t*)(body_at + c)) && !some8((const uint8_t*)(body_at + c + 4))) { c += 7; continue; } if ((rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !limb_at(c))) liquid[c * 4 + 2] = 255; }
    reach(); if (turn_ & 1 || liquid_ticks < 120) tones(); // colours change over a second or so: every other picture will do
    hollows();
}
