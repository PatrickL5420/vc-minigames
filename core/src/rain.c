// Rain. Drops of 0.6 to 4 mm, small ones by far the most common (Marshall and Palmer, 1948), fall at the speeds measured for
// their size (Atlas and others, 1973), on the sky's own scale: 6.7 m to a pixel and 97 s to a second. Each carries real water.
// On the way down they dry in air that isn't damp, small ones fastest, so light rain may never land. That cools and dampens the air, and the weight of the rain
// pulls it down: a shower brings its own cool breath of wind.
// Where one lands it becomes ordinary liquid, and the ground drinks it. Leaves catch some, sag a little under it, and let it drip.
#include "zen.h"
enum { MOST = 1600, FALLING, SPRAY, ON_LEAF };
static struct { float x, y, vx, vy, mass, top, wait, mm; int is; } r_[MOST]; static int n_; static float seen[MOST * 4]; static uint32_t luck = 11;
static float dice(void) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return (luck >> 8) * (1 / 16777216.f); }
void rain_clear(void) { n_ = 0; luck = 11; }
double rain_water(void) { double t = 0; for (int k = 0; k < n_; k++) t += r_[k].mass; return t; }
static float speed(float mm) { return fmaxf(9.65f - 10.3f * expf(-.6f * mm), .6f) * 14.5f; }
static int add(float x, float y, float vx, float vy, float mass, int is) { if (n_ >= MOST) return 0; const float mm = clampf(sqrtf(fmaxf(mass - .02f, .004f) / .016f), .5f, 4); r_[n_].x = x; r_[n_].y = y; r_[n_].vx = vx; r_[n_].vy = vy; r_[n_].mass = mass; r_[n_].is = is; r_[n_].wait = 0; r_[n_].mm = mm; r_[n_++].top = speed(mm); return 1; }
/** The water of the next drop to fall. */
float rain_size(void) { const float mm = fminf(.6f - .5f * logf(dice() + 1e-6f), 4); return .02f + .016f * mm * mm; }
int rain_drop(float x, float y, float mass) { return add(x, y, 0, 40, mass, FALLING); }
static int solid_(int x, int y) { if (!in_world(x, y)) return y >= 0; const int c = y * W + x; return (rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !b[body_at[c] - 1].tree); }
/** It lands: the water is liquid now, and a good drop throws a little of itself back up. */
static int land(int k) {
    const float x = clampf(r_[k].x, .5f, W - .5f), y = clampf(r_[k].y, 0, H - 1); float m = r_[k].mass;
    if (r_[k].is == FALLING && m > .045f && r_[k].vy > 45) for (int s = -1; s < 2; s += 2) { const float part = m * (.06f + .08f * dice()); if (add(x, y - 1, s * (8 + 22 * dice()), -(28 + 34 * dice()), part, SPRAY)) r_[k].mass -= part; }
    const int e = drop_new(x, y, water); if (e < 0) return 0; d.mass[e] = r_[k].mass; d.vx[e] = r_[k].vx * .3f; const int wet = liquid_touch(x, y + 1) > .3f; d.vy[e] = wet ? r_[k].vy : 0; if (wet) ripple_hit(x, r_[k].mass * 3, r_[k].vy); return 1;
}
/** A drop dries at 8 G (1 - damp) x wind square mm a second, however big it is, where G is 1e-10 m2/s in mild air and the wind of its own fall
 * speeds it up (Pruppacher and Rasmussen, 1979; the numbers are in arxiv.org/abs/2102.09570). All of it 97 times faster here, like the rest of the sky. */
static int shrinks(int k) {
    const float dry = 1 - sky_damp(r_[k].x, r_[k].y); if (dry <= 0) return 0; const float was = r_[k].mm, wind = .78f + .071f * sqrtf(fabsf(r_[k].vy) * (1000 / 14.5f) * was), now = was * was - 8e-4f * 97 * dry * wind * 3 * DT;
    const float mm = now > .01f ? sqrtf(now) : 0, left = r_[k].mass * (mm / was) * (mm / was) * (mm / was); sky_dry(r_[k].x, r_[k].y, r_[k].mass - left); r_[k].mass = left; r_[k].mm = mm; r_[k].top = speed(mm); return mm < .15f;
}
void rain_step(void) {
    static int turn; turn = n_ ? (turn + 1) % 3 : 0;
    for (int k = 0; k < n_; k++) {
        if (r_[k].is != ON_LEAF && k % 3 == turn && r_[k].y > 0 && shrinks(k)) { sky_give(r_[k].x, r_[k].y, r_[k].mass); r_[k--] = r_[--n_]; continue; }
        if (r_[k].is == ON_LEAF) {
            const int c = (int)r_[k].y * W + (int)r_[k].x; r_[k].wait -= DT; if (veg[c]) tree_weigh(c, 0, r_[k].mass * GRAVITY);
            if (r_[k].wait > 0 && veg[c]) continue; r_[k].is = FALLING; r_[k].vx = r_[k].vy = 0; r_[k].y += 1;
        }
        float a, e; air_sample(r_[k].x, r_[k].y, &a, &e); const float g_ = GRAVITY / r_[k].top; r_[k].vx += (a - r_[k].vx) * fminf(g_ * DT, 1) * (r_[k].is == SPRAY ? .3f : 1); r_[k].vy += (r_[k].is == SPRAY ? 260 : GRAVITY - g_ * (r_[k].vy - e)) * DT; if (r_[k].vy > 160) r_[k].vy = 160;
        const int steps = 1 + (int)(fabsf(r_[k].vy) * DT + fabsf(r_[k].vx) * DT); int gone = 0;
        for (int s = 0; s < steps && !gone; s++) {
            const float ox = r_[k].x, oy = r_[k].y; r_[k].x += r_[k].vx * DT / steps; r_[k].y += r_[k].vy * DT / steps; const int x = r_[k].x, y = r_[k].y;
            if (r_[k].x < 0 || r_[k].x >= W) { r_[k].x = clampf(r_[k].x, .5f, W - .5f); r_[k].vx = 0; continue; }
            if (y < 0) continue;
            if (solid_(x, y)) { r_[k].x = ox; r_[k].y = oy; gone = land(k); if (!gone) break; continue; }
            if (r_[k].vy > 0 && liquid_touch(r_[k].x, r_[k].y) > .35f) { gone = land(k); if (!gone) break; continue; }
            const int c = y * W + x; if (r_[k].is == FALLING && (int)oy != y && veg[c]) { if (dice() < .10f) { tree_weigh(c, 0, r_[k].mass * r_[k].vy / DT); r_[k].is = ON_LEAF; r_[k].wait = .4f + 3.5f * dice() * dice(); r_[k].vx = r_[k].vy = 0; break; } }
        }
        if (gone) r_[k--] = r_[--n_];
    }
}
/** How much rain hangs in each box of the air, for its weight. */
void rain_load(float* to, int a, int wide) { for (int k = 0; k < n_; k++) if (r_[k].is == FALLING && r_[k].y > 0) to[(int)(r_[k].y / a) * wide + (int)(r_[k].x / a)] += r_[k].mass; }
/** For drawing: x, y, length, and how clear to see, for each drop. */
EXPORT float* rain_ptr(void) { return seen; }
EXPORT int rain_draw(void) { for (int k = 0; k < n_; k++) { float* o = &seen[k * 4]; o[0] = r_[k].x; o[1] = r_[k].y; o[2] = r_[k].is == FALLING ? clampf(r_[k].vy * .055f, 1, 7) : 1; o[3] = r_[k].is == FALLING ? .3f + 1.6f * r_[k].mass : r_[k].is == SPRAY ? .4f : .5f; if (o[3] > .6f) o[3] = .6f; } return n_; }
