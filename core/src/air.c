// The air. It's a fluid that can't be squeezed: the hand pushes it, warm ground lifts it, and it curls, flows over
// hills and through gaps, and dies away. It carries warmth, vapour and mist along with it. Vapour comes from water,
// soil and leaves; where the air is cooled beyond what it can hold, that turns to mist, and gives off its heat.
// The steps are those of Harris, Real-Time Cloud Simulation and Rendering (2003).
//
// The sky is a miniature, all on one scale: a pixel of it stands for 6.7 m and a second for 97, as the sun's
// day does. So lift, cooling with height and warming from the ground have their real strengths. The water isn't to
// scale: the air holds far more of it than real air would, or a garden this small could never fill a sky.
#include "zen.h"
enum { A = 4, AW = W / A, AH = H / A, HIDDEN = 40, AN = AW + HIDDEN }; // the size of a box of air, in pixels; and the sky out of sight, where its two ends join
#define LIFT 47.f     // px/s2 for each degree warmer than the air beside it: 9.8 m/s2 / 293 K
#define COOLS (.0098f * 6.67f) // degrees lost for each px it rises
#define LATENT 50.f   // degrees gained when all that air at 25 degrees can hold condenses: 2.5 MJ/kg x 0.020 / 1005
#define HOLDS .4f    // px of water that a box holds at 25 degrees
#define DRIFT 9.f     // px/s at the lid: a light breeze of 0.6 m/s, on the sky's scale
#define DEWPOINT 9.f // degrees: how damp the country's air is. It stays the same all day while warmth comes and goes, so dawn is misty and noon is clear
#define FLOOR 300     // the height that warmth is measured from
static float u[AH][AN], v[AH + 1][AN], leafy_[AH][AW], th[AH][AN], q[AH][AN], c_[AH][AN]; // movement; warmth, as it would be at the FLOOR; vapour and mist, px
static uint8_t open_[AH][AN], seen_[AW * AH]; static short under[AH][AW]; // the surface under a box, where there is one
static uint8_t pond_[AW]; static int tick, blowing, fast; static float lid = 120, due[AW]; double vapour; // vapour given off, on its way into the air
#define WRAP(i) ((i) < 0 ? (i) + AN : (i) >= AN ? (i) - AN : (i))
#define OPEN(i, j) ((j) >= 0 && (j) < AH && open_[j][i])
static inline float temp(int i, int j) { return th[j][i] - COOLS * (FLOOR - (j * A + A / 2)); }
/** What the rest of the sky, out of the picture, is like: well mixed below the lid, warmer above it. */
static float usual(int j) { const float y = j * A + A / 2; return sun_air() + (y > lid ? 0 : fminf((lid - y) / 24, 1) * 5 + fmaxf(lid - 24 - y, 0) * .022f); }

int air_moving(void) { return blowing; }
static inline float mixf(float a, float b2, float k) { return a + (b2 - a) * k; }
static float at_u(float x, float y) { x = x < 0 ? x + AN : x >= AN ? x - AN : x; y = clampf(y - .5f, 0, AH - 1.001f); int i = clampi(x, 0, AN - 1), j = y, k = WRAP(i + 1); float a = x - i, e = y - j; return mixf(mixf(u[j][i], u[j][k], a), mixf(u[j + 1][i], u[j + 1][k], a), e); }
static float at_v(float x, float y) { x -= .5f; x = x < 0 ? x + AN : x >= AN ? x - AN : x; y = clampf(y, 0, AH - .001f); int i = clampi(x, 0, AN - 1), j = y, k = WRAP(i + 1); float a = x - i, e = y - j; return mixf(mixf(v[j][i], v[j][k], a), mixf(v[j + 1][i], v[j + 1][k], a), e); }
/** The wind at a point, px a second. */
void air_sample(float x, float y, float* a, float* e) { if (!blowing) { *a = *e = 0; return; } x = clampf(x, 0, W - 1); *a = at_u(x / A, y / A); *e = at_v(x / A, y / A); }

/** Something moving through the air drags it along. */
void air_push(float x, float y, float r, float vx, float vy, float k) {
    const float R = r / A, X = x / A, Y = y / A; blowing = 1; fast = 30;
    for (int j = clampi(Y - R - 1, 0, AH - 1); j <= clampi(Y + R + 1, 0, AH - 1); j++) for (int i = clampi(X - R - 1, 0, AW - 1); i <= clampi(X + R + 1, 0, AW - 1); i++) {
        float a = i - X, e = j + .5f - Y, w = 1 - (a * a + e * e) / (R * R); if (w > 0) u[j][i] += (vx - u[j][i]) * k * w;
        a = i + .5f - X; e = j - Y; w = 1 - (a * a + e * e) / (R * R); if (w > 0) v[j][i] += (vy - v[j][i]) * k * w;
    }
}

/** The box of air at a pixel, or the nearest one above it. */
static int box_at(int c) { const int i = c % W / A; for (int j = c / W / A; j >= 0; j--) if (open_[j][i]) return j * AN + i; return -1; }
/** Vapour given off at a pixel. */
void air_give(int c, float px) { const int k = c >= 0 && c < CELLS ? box_at(c) : -1; if (k < 0) vapour += px; else (*q)[k] += px; }
/** Vapour taken out of the air there: as much as there is, up to px. */
float air_take(int c, float px) { const int k = box_at(c); if (k < 0) return 0; px = fminf(px, (*q)[k] * .5f); (*q)[k] -= px; return px; }
/** How damp the air is there, as a share of what air at 25 degrees can hold. */
float air_damp(int c) { const int k = box_at(c); return k < 0 ? .6f : (*q)[k] / HOLDS; }
/** How much more the air there can still take up, 0 to 1. */
float air_room(int c) { const int k = box_at(c); return k < 0 ? 0 : clampf((1.02f - (*q)[k] / (HOLDS * steam(temp(k % AN, k / AN)))) * 4, 0, 1); }
/** How warm the air is there; inside the ground, what it is on the whole. */
float air_warm(int c) { const int i = c % W / A, j = c / W / A; return open_[j][i] ? temp(i, j) : sun_air(); }
/** Dew and mist that have settled on the pond by this column: its surface takes them up. */
float* air_due(int x) { return &due[clampi(x / A, 0, AW - 1)]; }
double air_water(void) { double t = vapour; for (int k = 0; k < AN * AH; k++) t += (*q)[k] + (*c_)[k]; for (int i = 0; i < AW; i++) t += due[i]; return t; }

static void walls(void) {
    static int surface[AN];
    for (int i = 0; i < AW; i++) { surface[i] = AH; }
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) {
        int full = 0; float leaves = 0;
        for (int y = 1; y < A; y += 2) for (int x = 0; x < A; x++) { int c = (j * A + y) * W + i * A + x; full += (rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !b[body_at[c] - 1].tree); leaves += veg[c] != 0 || own_tree[c]; }
        const int is = full < A && liquid_touch(i * A + A / 2, j * A + A / 2) < .5f; leafy_[j][i] = leaves / (2 * A);
        if (is && !open_[j][i]) { // it has just opened: air like that beside it moves in
            float t = 0, damp = 0; int n = 0; const int at[3][2] = { { i, j - 1 }, { i - 1, j }, { i + 1, j } }; for (int k = 0; k < 3; k++) if (at[k][0] >= 0 && at[k][0] < AW && OPEN(at[k][0], at[k][1])) { t += th[at[k][1]][at[k][0]]; damp += q[at[k][1]][at[k][0]]; n++; }
            th[j][i] = n ? t / n : usual(j); if (n) { q[j][i] = damp / n; vapour -= damp / n; }
        }
        open_[j][i] = is;
        // Filled by something: the air it held makes room by moving everything else a little, not by being squeezed into the next box.
        if (!is && q[j][i] + c_[j][i] != 0) { vapour += q[j][i] + c_[j][i]; q[j][i] = c_[j][i] = 0; }
        if (!is && surface[i] == AH) surface[i] = j; else if (is) surface[i] = AH;
    }
    // Out of sight, the ground runs from the height it has at one edge to the height at the other.
    for (int k = 0; k < HIDDEN; k++) { const int i = AW + k; surface[i] = clampi(surface[AW - 1] + (surface[0] - surface[AW - 1]) * (k + 1) / (HIDDEN + 1), 4, AH);
        for (int j = 0; j < AH; j++) { const int is = j < surface[i]; if (is && !open_[j][i]) th[j][i] = usual(j); open_[j][i] = is; if (!is) { vapour += q[j][i] + c_[j][i]; q[j][i] = c_[j][i] = 0; } } }
    // The surface each box touches: the first thing below it, if that's near.
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) { under[j][i] = 0; if (!j) pond_[i] = 0; if (!open_[j][i] || OPEN(i, j + 1)) continue; for (int y = j * A + 1; y < (j + 2) * A && y < H; y++) { const int c = y * W + i * A + A / 2; if ((rock[c] && !own_tree[c]) || resting[c] || liquid_touch(i * A + A / 2, y) > .4f) { under[j][i] = y; pond_[i] = !rock[c] && !resting[c]; break; } } }
}

/** A new world's air: well mixed under the lid, and dry above it. */
void air_start(void) {
    int top = 0; for (int x = 0; x < W; x += 8) { int y = 0; while (y < H - 1 && !solid_at(x, y)) y++; top += y; }
    lid = clampf(top / (W / 8) - 135.f, 40, 260); memset(open_, 0, sizeof open_); walls();
    for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) { th[j][i] = usual(j); if (open_[j][i]) { q[j][i] = HOLDS * steam(DEWPOINT) * (j * A > lid ? 1 : .4f); poured[water] += q[j][i]; } }
}
void air_clear(void) { memset(u, 0, sizeof u); memset(v, 0, sizeof v); memset(q, 0, sizeof q); memset(c_, 0, sizeof c_); memset(open_, 0, sizeof open_); memset(due, 0, sizeof due); vapour = 0; tick = blowing = fast = 0; }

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
    // The rest of the sky keeps it, slowly, to the time of day.
    for (int j = 0; j < AH; j++) { const float t = usual(j); for (int i = 0; i < AN; i++) if (open_[j][i]) th[j][i] += (t - th[j][i]) * dt / 90; }
}

/** The country round the garden. Air drifts through, faster higher up. Out of sight, and high up where the picture ends, what's damper than usual rains out over the
 * hills, and that water comes back through the ground into the pond; so the air that arrives is as dry as the air of the day. */
static void beyond(float dt) {
    for (int j = 0; j < AH; j++) { const float want = DRIFT * (.4f + .6f * fminf(sun_now(), 1)) * clampf((lid + 150 - j * A) / 150, 0, 1.3f), k = dt / 12 * clampf((lid + 110 - j * A) / 60, 0, 1); for (int i = 0; i < AN; i++) if (open_[j][i] && open_[j][WRAP(i - 1)]) u[j][i] += (want - u[j][i]) * k; }
    if (d.n < 60) return; float rain = 0; const float most = HOLDS * steam(DEWPOINT), k = dt / 14;
    for (int j = 0; j < AH; j++) for (int i = j < 14 ? 0 : AW + 4; i < (j < 14 ? AN : AN - 4); i++) if (open_[j][i]) { const float t = fmaxf(q[j][i] + c_[j][i] - most * (j * A > lid ? 1 : .4f), 0) * k, m = fminf(t, c_[j][i]); c_[j][i] -= m; q[j][i] -= t - m; rain += t; }
    int n = 0; for (int i = 0; i < AW; i++) n += pond_[i]; if (!n) vapour += rain; else for (int i = 0; i < AW; i++) if (pond_[i]) due[i] += rain / n;
}

/** Warm and damp air is light, and mist weighs it down. */
static void rise(float dt) {
    static float light[AH][AN];
    for (int j = 0; j < AH; j++) { float all = 0; int n = 0; for (int i = 0; i < AN; i++) if (open_[j][i]) { light[j][i] = th[j][i] + (3.5f * q[j][i] - 6 * c_[j][i]) / HOLDS; all += light[j][i]; n++; } if (n) all /= n; for (int i = 0; i < AN; i++) light[j][i] -= all; }
    for (int j = 1; j < AH; j++) for (int i = 0; i < AN; i++) if (open_[j][i] && open_[j - 1][i]) v[j][i] -= clampf((light[j][i] + light[j - 1][i]) * .5f, -4, 4) * LIFT * dt;
}

static void flow(float dt) {
    const float d_ = dt / A, die = expf(-.45f * dt); float most = 0;
    // It carries its own movement along,
    static float nu[AH][AN], nv[AH + 1][AN];
    for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) { float a = u[j][i], e = at_v(i, j + .5f); nu[j][i] = at_u(i - a * d_, j + .5f - e * d_) * die; }
    for (int j = 0; j <= AH; j++) for (int i = 0; i < AN; i++) { float a = at_u(i + .5f, j), e = v[j][i]; nv[j][i] = at_v(i + .5f - a * d_, j - e * d_) * die; }
    // stops at whatever is solid, and is slowed by leaves,
    const float drag = 3 * dt; for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) { float k = i < AW ? 1 - drag * leafy_[j][i] : 1 - dt; u[j][i] = OPEN(WRAP(i - 1), j) && OPEN(i, j) ? nu[j][i] * k : 0; }
    for (int j = 0; j <= AH; j++) for (int i = 0; i < AN; i++) { float k = i < AW ? 1 - drag * leafy_[clampi(j, 0, AH - 1)][i] : 1 - dt; v[j][i] = OPEN(i, j - 1) && OPEN(i, j) ? nv[j][i] * k : 0; }
    // and as much flows out of every box as into it.
    for (int n = 0; n < 14; n++) for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) if (open_[j][i]) {
        const int R = WRAP(i + 1), l = OPEN(WRAP(i - 1), j), r = OPEN(R, j), t = OPEN(i, j - 1), e = OPEN(i, j + 1), s = l + r + t + e; if (!s) continue;
        float p = -(u[j][R] - u[j][i] + v[j + 1][i] - v[j][i]) / s * 1.75f;
        if (l) u[j][i] -= p; if (r) u[j][R] += p; if (t) v[j][i] -= p; if (e) v[j + 1][i] += p;
    }
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) most = fmaxf(most, fabsf(u[j][i]) + fabsf(v[j][i]));
    blowing = most > 1.5f;
}

/** What passes between two boxes: carried along (van Leer's scheme, which keeps edges without making ripples), and mixed. */
static inline float passes(float a, float ll, float l, float r, float rr, float mix) {
    float s, f; if (a > 0) { const float x = l - ll, y = r - l; s = x * y > 0 ? 2 * x * y / (x + y) : 0; f = a * (l + .5f * (1 - a) * s); } else { const float x = r - l, y = rr - r; s = x * y > 0 ? 2 * x * y / (x + y) : 0; f = a * (r - .5f * (1 + a) * s); }
    return f + mix * (l - r);
}
/* The eddies too small for these boxes stir clear air well; at the edge of a cloud that would only blur it. */
static void carry_once(float dt, float d_) {
    static float fx[3][AH][AN], fy[3][AH + 1][AN]; float (*const f[3])[AN] = { th, q, c_ };
#define NEAR(z, i_, j_, own) (OPEN(i_, j_) ? f[z][j_][i_] : own)
    for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) {
        const int L = WRAP(i - 1); if (!open_[j][i] || !open_[j][L]) { fx[0][j][i] = fx[1][j][i] = fx[2][j][i] = 0; continue; }
        const float a = u[j][i] * d_; const int LL = WRAP(i - 2), R = WRAP(i + 1); for (int z = 0; z < 3; z++) { const float l = f[z][j][L], r = f[z][j][i]; fx[z][j][i] = passes(a, NEAR(z, LL, j, l), l, r, NEAR(z, R, j, r), (c_[j][L] + c_[j][i] > 1e-4f ? .3f : 2.2f) * dt); }
    }
    for (int j = 0; j <= AH; j++) for (int i = 0; i < AN; i++) {
        if (!OPEN(i, j) || !OPEN(i, j - 1)) { fy[0][j][i] = fy[1][j][i] = fy[2][j][i] = 0; continue; }
        // Air that's warm underneath stirs itself; a cold layer under a warm one lies still.
        const float up = th[j][i] - th[j - 1][i], mix = (c_[j][i] + c_[j - 1][i] > 1e-4f ? .3f : up > -.02f ? 2.4f : fmaxf(.5f + up * .8f, .06f)) * dt, a = v[j][i] * d_;
        for (int z = 0; z < 3; z++) { const float l = f[z][j - 1][i], r = f[z][j][i]; fy[z][j][i] = passes(a, NEAR(z, i, j - 2, l), l, r, NEAR(z, i, j + 1, r), mix); }
    }
    double had = 0; for (int k = 0; k < AN * AH; k++) had += (*q)[k] + (*c_)[k];
    for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) if (open_[j][i]) {
        const int R = WRAP(i + 1); const float out = u[j][R] * d_ * (open_[j][R]) - u[j][i] * d_ * (open_[j][WRAP(i - 1)]) + v[j + 1][i] * d_ * OPEN(i, j + 1) - v[j][i] * d_ * OPEN(i, j - 1), was = th[j][i];
        for (int z = 0; z < 3; z++) f[z][j][i] += fx[z][j][i] - fx[z][j][R] + fy[z][j][i] - fy[z][j + 1][i];
        th[j][i] += was * out; // warmth isn't an amount: a box that's squeezed a little is no hotter
        // More vapour than it can hold becomes mist, and where there's room mist turns back. Either way heat changes hands.
        const float t = temp(i, j), most = HOLDS * steam(t), slope = most * 17.67f * 243.5f / ((t + 243.5f) * (t + 243.5f)); float d = (q[j][i] - most) / (1 + LATENT / HOLDS * slope); if (d < -c_[j][i]) d = -c_[j][i];
        if (d != 0) { q[j][i] -= d; c_[j][i] += d; th[j][i] += LATENT / HOLDS * d; }
    }
    for (int k = 0; k < AN * AH; k++) had -= (*q)[k] + (*c_)[k]; vapour += had; // what rounding lost
}

/** Fast air is carried in several short moves, so that no box is emptied in one. In the strongest gusts it falls a little behind. */
static void carry_all(float dt) {
    float most = 0; for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) { const float s = fabsf(u[j][i]) + fabsf(v[j][i]); if (s > most) most = s; }
    most *= dt / A; const int n = clampi(ceilf(most / .7f), 1, 4); const float slow = fminf(1, .7f * n / fmaxf(most, 1e-6f));
    for (int k = 0; k < n; k++) carry_once(dt / n, dt / n / A * slow);
}

/** Things lying about, and the pond, feel it. */
static void stir_things(void) {
    // Fallen leaves and petals: a breeze slides them along, a gust picks them up.
    if (tick % 3 == 0) for (int i = 0; i < g.n; i++) if (mat[g.mat[i]][P_AIR] > 5 && !(g.fl[i] & G_HELD)) {
        const int c = g.cell[i]; if (c < W || !resting[c] || resting[c - W] || rock[c - W]) continue;
        float a, e; air_sample(g.x[i], g.y[i] - 5, &a, &e); float s = fabsf(a) + fabsf(e) * .5f; if (s < 12 + (g.shade[i] & 7) || liquid_touch(g.x[i], g.y[i] + 1) > .3f) continue;
        if (rndf() < .5f) { grain_wake(i); g.vx[i] = a; g.vy[i] = -fminf(25 + 2.5f * s * rndf(), 90); }
    }
    // Wind on open water starts a ripple: the surface follows it at a small part of its speed.
    for (int k = tick & 3; k < d.n; k += 4) { if (d.fl[k] & G_HELD) continue; float a, e; air_sample(d.x[k], d.y[k] - 5, &a, &e); if (fabsf(a) < 15 || liquid_touch(d.x[k], d.y[k] - 2.5f) > .05f) continue; d.vx[k] += (a * .12f - d.vx[k]) * .06f; }
}
/** A gust from the hand is worked out at every step. The weather changes slowly: it takes turns over three. */
void air_step(void) {
    enum { SLOW = 3 }; const int turn = tick % SLOW; if (tick % 6 == 0) walls(); tick++;
    if (turn == 0) { touch(SLOW * DT); rise(SLOW * DT); beyond(SLOW * DT); }
    if (fast) { fast--; flow(DT); carry_all(DT); } else if (turn == 1) flow(SLOW * DT); else if (turn == 2) carry_all(SLOW * DT);
    if (blowing) stir_things();
}

/** For drawing: how thick the mist is in each box, 0 to 255. Beside the ground it goes on into it, so that it doesn't fade out there. */
EXPORT uint8_t* mist_ptr(void) { return seen_; }
EXPORT void mist_draw(void) {
    for (int j = 0; j < AH; j++) for (int i = 0; i < AW; i++) { float m = c_[j][i]; if (!open_[j][i]) { float t = 0; int n = 0; if (OPEN(i, j - 1)) t += c_[j - 1][i], n++; if (i && open_[j][i - 1]) t += c_[j][i - 1], n++; if (i < AW - 1 && open_[j][i + 1]) t += c_[j][i + 1], n++; m = n ? t / n : 0; } seen_[j * AW + i] = clampf(m / HOLDS * 2550, 0, 255); }
}
/** For tests. 0: degrees; 1: how damp, against what it can hold; 2: mist; 3, 4: wind; 5: whether it's open; 6: warmth as at the floor. */
EXPORT float air_get(int k, int x, int y) { const int i = x / A, j = y / A; if (!in_world(x, y)) return 0; return k == 0 ? temp(i, j) : k == 1 ? q[j][i] / (HOLDS * steam(temp(i, j))) : k == 2 ? c_[j][i] / HOLDS : k == 3 ? u[j][i] : k == 4 ? v[j][i] : k == 5 ? open_[j][i] : th[j][i]; }
EXPORT float air_moisture(void) { double t = 0; int n = 0; for (int j = 0; j < AH; j++) for (int i = 0; i < AN; i++) if (open_[j][i]) { t += q[j][i] / (HOLDS * steam(temp(i, j))); n++; } return n ? t / n : 0; }
