// Ripples: waves on a pool too small for the flow's own grid, and the light they bend. They ride on the surface that the flow makes, and
// everything that starts one is something that really moves there: the water itself, pushed by whatever goes into it, rain, and the wind.
//
// How they travel is the theory of small waves on deep water: a wave of wavenumber k swings at sqrt(g k), so long ones outrun short ones and a
// splash spreads into a train. The operator behind that is a sum over neighbours, as in Tessendorf's Interactive Water Surfaces (2004); along a
// line its weights are exact: pi / 2 for a point itself, -2 / (pi n^2) for those an odd n away, and nothing for the even ones.
// They bend light by Snell's law. Where neighbouring rays come together on the bed it's bright, and where they spread it's dim.
#include "zen.h"
#include <wasm_simd128.h>
enum { REACH = 31, DEEP = 30, HEAD = 4, ROWS = HEAD + DEEP, STEP = 3 }; // rows of the picture: the surface, its tilt, its height, one spare; then the light at every third pixel down
static short top_[GW + 2]; static float h_[W], v_[W], calm_[GW], weight[REACH + 1]; static uint8_t map[ROWS * W]; static int live, tick_; static uint32_t luck = 9; static float gale;
static float dice(void) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return (luck >> 8) * (1 / 16777216.f); }
void ripple_clear(void) { memset(h_, 0, sizeof h_); memset(v_, 0, sizeof v_); memset(calm_, 0, sizeof calm_); memset(map, 0, sizeof map); live = tick_ = 0; luck = 9; for (int n = 0; n <= REACH; n++) weight[n] = n ? n & 1 ? -.63662f / (n * n) : 0 : 1.5708f; }
/** Something small strikes the water: mass, and how fast it was going down. */
void ripple_hit(float x, float mass, float speed) { const int c = x; if (c > 1 && c < W - 2) { const float p = clampf(mass * speed * .12f, 0, 11) * clampf(1 + v_[c] / 14, 0, 1); v_[c] -= p; v_[c - 1] -= p * .6f; v_[c + 1] -= p * .6f; } }

/** How high the ripples stand in a column. */
float ripple_at(float x) { const int c = clampi(x, 0, W - 1); return top_[c / HC] >= 0 ? h_[c] : 0; }
static void waves(int a, int e) { // one pool, from column a up to e
    static float line[W + 2 * REACH + 8], pull[W + 4]; const int n = e - a; float* m = line + REACH; memcpy(m, h_ + a, sizeof(float) * n);
    for (int k = 1; k <= REACH; k++) { const int i = (k - 1) % (2 * n), l = i < n ? i : 2 * n - 1 - i; m[-k] = m[l]; m[n - 1 + k] = m[n - 1 - l]; } // the banks send them back
    for (int k = 0; k < n; k += 4) {
        v128_t s = wasm_f32x4_mul(wasm_v128_load(m + k), wasm_f32x4_splat(weight[0]));
        for (int q = 1; q <= REACH; q += 2) s = wasm_f32x4_add(s, wasm_f32x4_mul(wasm_f32x4_add(wasm_v128_load(m + k - q), wasm_v128_load(m + k + q)), wasm_f32x4_splat(weight[q])));
        wasm_v128_store(pull + k, s);
    }
    // Waves longer than some 30 px are the flow's own business, so they fade from here.
    static float lh[W], lv[W]; float a_ = h_[a], b_ = v_[a]; for (int k = 0; k < n; k++) { a_ += (h_[a + k] - a_) * .16f; b_ += (v_[a + k] - b_) * .16f; lh[k] = a_; lv[k] = b_; } for (int k = n - 1; k >= 0; k--) { a_ += (lh[k] - a_) * .16f; b_ += (lv[k] - b_) * .16f; lh[k] = a_; lv[k] = b_; }
    static float was[W]; memcpy(was, v_ + a, sizeof(float) * n);
    for (int k = 0; k < n; k++) {
        const float l = was[k ? k - 1 : 0], r = was[k < n - 1 ? k + 1 : k], tilt = fabsf(m[k + 1] - m[k - 1]) * .5f;
        // Friction takes the short ones first; a wave too steep to stand breaks, and loses more.
        v_[a + k] = (was[k] - GRAVITY * DT * pull[k] + (l + r - 2 * was[k]) * (.018f + clampf(tilt - .14f, 0, .4f) * 1.1f)) * (1 - .45f * DT - clampf(tilt - .15f, 0, .3f) * .4f);
        v_[a + k] -= lv[k] * .1f; h_[a + k] = clampf(h_[a + k] - lh[k] * .1f + v_[a + k] * DT, -2, 2);
    }
}
void ripple_step(void) {
    tick_++; if (!d.n) { if (live) ripple_clear(); return; }
    int any = liquid_tops(top_); if (!any && !live) return; live = any; gale = 0;
    // The flow's own rise and fall at the surface, beyond what still water does, starts waves too fine for it to carry.
    float puff = 0; for (int i = 0; i < GW; i++) if (top_[i] >= 0) {
        const float x = i * HC + 1, y = top_[i] * HC + 2; float u, v, f, a, e; liquid_sample(x, y, &u, &v, &f); calm_[i] += (v - calm_[i]) * .08f; const float q = v - calm_[i], s = clampf((fabsf(q) > 7 ? q - copysignf(7, q) : 0) * -.07f, -.8f, .8f);
        // Wind leans on the side of each wave it meets, and shelters the other (Jeffreys, 1925). Its own unsteadiness makes the first wrinkles.
        air_sample(x, y - 5, &a, &e); gale = fmaxf(gale, fabsf(a)); const float over = fabsf(a) - 9, w = over > 0 ? fminf(over, 60) / 36 : 0; if (!(i & 1)) puff = (dice() - .5f) * w * 7;
        for (int k = i * HC; k < i * HC + HC; k++) { v_[k] += s * clampf(1 - copysignf(v_[k], v_[k] * s) / 12, 0, 1); if (w > 0) { const float tilt = (h_[k < W - 1 ? k + 1 : k] - h_[k ? k - 1 : 0]) * .5f; v_[k] -= clampf(tilt, -.2f, .2f) * copysignf(w * w * 260 * DT, a) - puff; } }
    } else { calm_[i] = 0; for (int k = i * HC; k < i * HC + HC; k++) h_[k] = v_[k] = 0; }
    for (int i = 0; i < GW;) { int e = i; if (top_[i] >= 0) { while (e + 1 < GW && top_[e + 1] >= 0 && abs(top_[e + 1] - top_[e]) < 3) e++; if (e - i > 2) waves(i * HC, (e + 1) * HC); } i = e + 1; }
}
/** For drawing, one column for each of the world's: where the surface is, its tilt and height; and below, how much light its waves send to each depth. */
EXPORT uint8_t* ripple_ptr(void) { return map; }
EXPORT int ripple_draw(void) {
    static int had; if (!live && !had) return 0; had = live; memset(map, 0, sizeof map); if (!live) return 1;
    static float to[W + 8], soft[W + 8]; static float at[W], lean[W], strong[W];
    // The sun goes into the water bent towards straight down (Snell), and each wave turns it by a quarter of its own tilt.
    const float up = clampf(sun_get(7), 0, 1), across = (sun_get(0) - W / 2) / 285.f, in = -across / 1.333f, turn = in / sqrtf(fmaxf(1 - in * in, .1f)); int a = W, e = 0;
    for (int x = 0; x < W; x++) {
        const int j = top_[x / HC]; if (j < 0) { strong[x] = 0; map[x] = 255; map[W + x] = map[2 * W + x] = 128; continue; }
        const float l = x && top_[(x - 1) / HC] >= 0 ? h_[x - 1] : h_[x], r = x < W - 1 && top_[(x + 1) / HC] >= 0 ? h_[x + 1] : h_[x], tilt = (r - l) * .5f;
        map[x] = j; map[W + x] = clampf(tilt * 320 + 128, 0, 255); map[2 * W + x] = clampf(h_[x] * 60 + 128, 0, 255); at[x] = x; lean[x] = turn + .25f * clampf(tilt, -.5f, .5f) * (1 + turn * turn); strong[x] = 1; if (x < a) a = x; if (x + 1 > e) e = x + 1;
    }
    if (up <= .02f) { memset(map + HEAD * W, 64, DEEP * W); return 1; }
    for (int q = 0; q < DEEP; q++) {
        memset(to, 0, sizeof to); const float deep = q * STEP;
        for (int x = a; x < e; x++) if (strong[x] > 0) { const float t = clampf(at[x] + lean[x] * deep, 0, W - 1.01f); const int i = t; const float f = t - i; to[i] += 1 - f; to[i + 1] += f; }
        // Water scatters a little, so it softens with depth.
        uint8_t* o = map + (HEAD + q) * W; for (int x = 1; x < W - 1; x++) soft[x] = to[x - 1] * .25f + to[x] * .5f + to[x + 1] * .25f; soft[0] = to[0]; soft[W - 1] = to[W - 1];
        for (int x = 0; x < W; x++) o[x] = fminf(soft[x] * 64, 255);
    }
    return 1;
}
/** For tests: how high the ripples stand, on average, and the strongest wind on them. */
EXPORT float ripple_get(int k) { if (k) return gale; float s = 0; int n = 0; for (int x = 0; x < W; x++) if (top_[x / HC] >= 0) { s += h_[x] * h_[x]; n++; } return n ? sqrtf(s / n) : 0; }
