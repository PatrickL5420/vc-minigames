// Froth. Water that falls into water faster than about a metre a second drags air down with it, up to its own volume and never more than about
// two fifths of the mix (Kiger and Duncan, 2012). Each bubble has a skin of real water, a third of its size at first, so froth takes up several times
// the room of the water in it. Bubbles rise at 0.2 to 0.4 m/s, crowd together and heap up on the surface, and the water between them drains away, down
// to a twentieth. Then they join, burst from the top, and give back what they held. Soil in the water makes them last.
#include "zen.h"
enum { MOST = 2400, NONE_ = 0xffff };
#define METRES (GRAVITY / 9.8f) // px in a metre, going by how fast things fall
#define RISE (.35f * METRES)
#define ONSET (1.f * METRES)
static struct { float x, y, vx, vy, air, film, dirt, sinks; int sunk, top, near, held; } f_[MOST]; static int n_, age_; static uint32_t luck = 5;
static uint16_t head_[CELLS], next_[MOST]; static uint8_t map_[CELLS * 4], used_[H]; static float amount_[CELLS], wetness_[CELLS], under_[CELLS], deep_[CELLS];
float froth_gas[GN]; // air in the water, px in each cell of the flow
static float dice(void) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return (luck >> 8) * (1 / 16777216.f); }
void froth_clear(void) { n_ = age_ = 0; luck = 5; memset(froth_gas, 0, sizeof froth_gas); memset(head_, 0xff, sizeof head_); memset(map_, 0, sizeof map_); memset(used_, 0, sizeof used_); }
double froth_water(void) { double t = 0; for (int k = 0; k < n_; k++) t += f_[k].film; return t; }
static float size_(int k) { return .564f * sqrtf(f_[k].air + f_[k].film); } // its radius
static int shut(float x, float y) { const int cx = floorf(x), cy = floorf(y); if (!in_world(cx, cy)) return 1; const int c = cy * W + cx; return solid_at(cx, cy) || (body_at[c] && !limb_at(c)); }

/** Water from a bubble's skin goes back to the drops beside it. */
static void back(int k_, float m) {
    const float x = f_[k_].x, y = f_[k_].y;
    if (m <= 0) return; int near_[24]; const int n = drops_near(x, y + 1, 3, near_, 24);
    for (int q = 0; q < n && m > 0; q++) { const int k = near_[q]; if ((d.fl[k] & G_HELD) || d.mat[k] != water || d.mass[k] >= 1.2f) continue; const float t = fminf(m, 1.2f - d.mass[k]); d.mass[k] += t; m -= t; }
    if (m > 0) { const int e = drop_new(x, y, water); if (e >= 0) { d.mass[e] = m; d.vx[e] = f_[k_].vx; d.vy[e] = f_[k_].vy; } else vapour += m; }
}
static void lose(int k) { f_[k] = f_[--n_]; }

/** Where falling water goes into a pool, air goes with it: the faster, the more. */
static void gulp(void) {
    for (int k = d.n - 1; k >= 0; k--) {
        const float sp = fabsf(d.vx[k]) + fabsf(d.vy[k]); if ((sp < ONSET && d.spare[k] <= 0) || (d.fl[k] & G_HELD) || d.mat[k] != water) { d.spare[k] = 0; continue; }
        const float held = liquid_held(d.x[k], d.y[k]);
        if (held <= 0) { d.spare[k] = sp; continue; }
        if (d.spare[k] > 60) ripple_hit(d.x[k], d.mass[k], d.spare[k] - 40); // it has fallen seven pixels or more
        if (held < 3 || d.spare[k] <= 0 || liquid_full(d.x[k], d.y[k] + 4) < .6f) continue; // it takes a pool to trap air, not two splashes meeting
        const float share = clampf((d.spare[k] - ONSET) / (6.5f * METRES), 0, 1); d.spare[k] = 0;
        const int c = clampi(d.y[k] / HC, 0, GH - 1) * GW + clampi(d.x[k] / HC, 0, GW - 1);
        if (n_ >= MOST || froth_gas[c] > 1.f || dice() > share * .5f) continue;
        const float air = d.mass[k] * (.6f + .9f * dice()), film = fminf(air * .5f, d.mass[k] * .6f); d.mass[k] -= film;
        f_[n_].x = d.x[k]; f_[n_].y = d.y[k]; f_[n_].vx = d.vx[k] * .5f; f_[n_].vy = d.vy[k] * .5f; f_[n_].air = air; f_[n_].film = film; f_[n_].dirt = d.silt[k]; f_[n_].sunk = 1; f_[n_].held = 0; f_[n_].sinks = 0; f_[n_++].top = 0;
    }
}
void froth_step(void) {
    memset(froth_gas, 0, sizeof froth_gas); // what was here is counted again below
    for (int k = 0; k < n_; k++) if (f_[k].sunk) froth_gas[clampi(f_[k].y / HC, 0, GH - 1) * GW + clampi(f_[k].x / HC, 0, GW - 1)] += f_[k].air;
    if (age_ > 180) gulp(); else age_++; // not while a new world settles
    if (!n_) return;
#define AT(k) (clampi((int)f_[k].y, 0, H - 1) * W + clampi((int)f_[k].x, 0, W - 1))
    for (int k = 0; k < n_; k++) {
        float w = liquid_full(f_[k].x, f_[k].y), u, v, full; const float over = fminf(liquid_full(f_[k].x, f_[k].y - 5), liquid_full(f_[k].x, f_[k].y - 9)); if (over > .6f && w < 1 && liquid_held(f_[k].x, f_[k].y - 5) > 0) w = 1; f_[k].sunk = w > .55f; // with water over it, it's under water, however much air is about
        if (w > .3f) { // carried by the water, and rising through it
            liquid_sample(f_[k].x, f_[k].y, &u, &v, &full); const float q = .25f; f_[k].vx += (u - f_[k].vx) * q; f_[k].vy += (v - RISE * clampf((w - .42f) * 6, -1, 2.2f) - f_[k].vy) * q;
        } else if (f_[k].held > 30) { // nothing under it: it falls, and the air holds back what's small and dry (drag on a ball, Cd .45)
            air_sample(f_[k].x, f_[k].y, &u, &v); const float du = u - f_[k].vx, dv = v - f_[k].vy, sp_ = sqrtf(du * du + dv * dv), q = 1 - 1 / (1 + 2.3e-4f / (f_[k].film / (f_[k].air + f_[k].film) * size_(k) + 1e-3f) * sp_ * DT);
            f_[k].vx += du * q; f_[k].vy += dv * q + GRAVITY * DT;
        } else { // in a heap it settles as the froth under it gives way, falls if what bears it falls, and the wind takes it along a little
            air_sample(f_[k].x, f_[k].y, &u, &v); f_[k].vx += (u * .12f - f_[k].vx) * .06f; f_[k].vy += (RISE * (f_[k].near > 1 ? .35f + 1.5f * f_[k].film / f_[k].air : 2.2f) + f_[k].sinks - f_[k].vy) * (f_[k].sinks > 20 ? .5f : .12f);
        }
        const float sp = fabsf(f_[k].vx) + fabsf(f_[k].vy); const int steps = 1 + (int)(sp * DT);
        for (int s = 0; s < steps; s++) { const float x = f_[k].x + f_[k].vx * DT / steps, y = f_[k].y + f_[k].vy * DT / steps; if (!shut(x, f_[k].y)) f_[k].x = x; else f_[k].vx = 0; if (!shut(f_[k].x, y)) f_[k].y = y; else f_[k].vy = 0; }
        f_[k].top = 1; f_[k].near = 0;
        // What bears it: water, the ground, or froth that is itself borne, counted in bubbles from there.
        const int stands = shut(f_[k].x, f_[k].y + 1.2f); f_[k].held = w > .1f || liquid_full(f_[k].x, f_[k].y + 2) > .3f || stands ? 0 : f_[k].held < 90 ? f_[k].held + 6 : 90; // (with nothing there any more, it's falling within a tenth of a second)
        if (stands) f_[k].sinks = 0; else if (!f_[k].held) { liquid_sample(f_[k].x, f_[k].y + 2, &u, &v, &full); f_[k].sinks = v > 0 ? v : 0; }
        if (stands && w < .1f) for (int s = -1; s < 2; s += 2) if (!shut(f_[k].x + s, f_[k].y) && !shut(f_[k].x + s, f_[k].y + 1.5f)) { f_[k].x += s * .5f; break; } // and off a slope it slides
    }
    static uint16_t dry_[MOST]; int nd = 0, was[MOST]; for (int k = 0; k < n_; k++) if (!f_[k].sunk) { const int c = was[nd] = AT(k); next_[k] = head_[c]; head_[c] = k; dry_[nd++] = k; }
    // They keep each other at arm's length, and so heap up. Under water there's room for all.
    for (int round = 0; round < 2; round++) for (int q = 0; q < nd; q++) {
        const int k = dry_[q];        const int cx = (int)f_[k].x, cy = (int)f_[k].y; const float r = size_(k);
        for (int y = clampi(cy - 2, 0, H - 1); y <= clampi(cy + 2, 0, H - 1); y++) for (int x = clampi(cx - 2, 0, W - 1); x <= clampi(cx + 2, 0, W - 1); x++) for (int o = head_[y * W + x]; o != NONE_; o = next_[o]) {
            if (o <= k) continue; float dx = f_[o].x - f_[k].x, dy = f_[o].y - f_[k].y; const float far = r + size_(o), d2 = dx * dx + dy * dy; if (d2 > far * far * 2.6f) continue;
            if (fabsf(dx) < far) f_[dy > 0 ? o : k].top = 0; // something lies on it
            f_[k].near++; f_[o].near++; if (fabsf(dy) > far * .2f) { const int a = dy > 0 ? k : o, e = dy > 0 ? o : k; if (f_[a].held > f_[e].held + 1) { f_[a].held = f_[e].held + 1; f_[a].sinks = f_[e].sinks; } }
            if (d2 >= far * far) { const float pull = DT * 5; f_[k].vx += dx * pull; f_[o].vx -= dx * pull; f_[k].vy += dy * pull; f_[o].vy -= dy * pull; continue; } // floating bubbles draw each other in
            if (d2 < 1e-5f) { dx = .01f * ((k & 1) * 2 - 1); dy = -.01f; } const float l = sqrtf(dx * dx + dy * dy), push = (far - l) / l * .22f;
            const float ax = f_[k].x - dx * push, ay = f_[k].y - dy * push, bx = f_[o].x + dx * push, by = f_[o].y + dy * push;
            if (!shut(ax, ay)) { f_[k].x = ax; f_[k].y = ay; } if (!shut(bx, by)) { f_[o].x = bx; f_[o].y = by; }
            const float du = (f_[o].vx - f_[k].vx) * .1f, dv = (f_[o].vy - f_[k].vy) * .1f; f_[k].vx += du; f_[o].vx -= du; f_[k].vy += dv; f_[o].vy -= dv;
            // Dry froth coarsens: two become one.
            if (!round && f_[k].film < .1f * f_[k].air && f_[o].film < .1f * f_[o].air && f_[k].air + f_[o].air < 3 && dice() < .25f * DT) { f_[k].air += f_[o].air; f_[k].film += f_[o].film; f_[o].air = 0; f_[o].film = 0; }
        }
    }
    for (int q = 0; q < nd; q++) head_[was[q]] = NONE_;
    for (int k = n_ - 1; k >= 0; k--) {
        if (f_[k].air <= 0) { lose(k); continue; } if (f_[k].sunk) continue;
        // The water in it runs down and out; once it's thin it bursts, those on top first.
        const float runs = (f_[k].film - .053f * f_[k].air) * DT * .5f; if (runs > 0 && dice() < .2f) { f_[k].film -= runs * 5; back(k, runs * 5); }
        // Alone in the air, or on a film too thin to feed it, it doesn't last.
        if (shut(f_[k].x, f_[k].y - 1.3f) && dice() < 1.5f * DT) { back(k, f_[k].film); lose(k); continue; } // caught under something
        if (f_[k].top && liquid_full(f_[k].x, f_[k].y + 2.5f) < .5f && dice() < 2.5f * DT) { back(k, f_[k].film); lose(k); continue; }
        const float thin = f_[k].near < 2 ? 1 : clampf(1.5f - f_[k].film / f_[k].air * 5, 0, 1); if (dice() < DT * thin * (f_[k].near < 2 ? 1.2f : f_[k].top ? .28f : .06f) / (1 + 14 * f_[k].dirt)) { back(k, f_[k].film); lose(k); }
    }
}

/** For drawing: how much froth there is at each pixel, how far into it from where the light comes, how wet it is, and bubbles still under water. */
EXPORT uint8_t* froth_ptr(void) { return map_; }
EXPORT int froth_draw(void) {
    static int had; if (!n_ && !had) return 0; had = n_ > 0; uint8_t rows[H]; memset(rows, 0, sizeof rows);
    for (int k = 0; k < n_; k++) { const int y = (int)f_[k].y; for (int j = -3; j <= 3; j++) if (y + j >= 0 && y + j < H) rows[y + j] = 1; }
    for (int y = 0; y < H; y++) if (rows[y] || used_[y]) { memset(amount_ + y * W, 0, W * 4); memset(wetness_ + y * W, 0, W * 4); memset(under_ + y * W, 0, W * 4); memset(deep_ + y * W, 0, W * 4); memset(map_ + y * W * 4, 0, W * 4); }
    for (int k = 0; k < n_; k++) {
        const float r = size_(k) + (f_[k].sunk ? .9f : .45f), wet = f_[k].film / (f_[k].air + f_[k].film); const int cx = f_[k].x, cy = f_[k].y;
        for (int y = clampi(cy - 2, 0, H - 1); y <= clampi(cy + 2, 0, H - 1); y++) for (int x = clampi(cx - 2, 0, W - 1); x <= clampi(cx + 2, 0, W - 1); x++) {
            const float dx = x + .5f - f_[k].x, dy = y + .5f - f_[k].y, w = clampf((r - sqrtf(dx * dx + dy * dy)) * 1.25f, 0, 1); if (w <= 0) continue; const int c = y * W + x;
            if (f_[k].sunk) under_[c] += w * .45f; else { amount_[c] += w; wetness_[c] += w * wet; }
        }
    }
    const float lean = clampf((sun_get(0) - W / 2) / 285.f, -.8f, .8f);
    for (int y = 0; y < H; y++) {
        if (rows[y]) for (int x = 0; x < W; x++) {
            const int c = y * W + x; const float a = fminf(amount_[c], 1); if (a > .1f && y) { const float from = clampf(x + lean, 0, W - 1.01f); const int i = from; const float q = from - i; deep_[c] = deep_[c - W + i - x] * (1 - q) + deep_[c - W + i - x + 1] * q + a; }
            map_[c * 4] = a * 255; map_[c * 4 + 1] = fminf(deep_[c] * 16, 255); map_[c * 4 + 2] = amount_[c] > 0 ? fminf(wetness_[c] / amount_[c] * 500, 255) : 0; map_[c * 4 + 3] = (1 - expf(-under_[c])) * 255;
        }
        used_[y] = rows[y];
    }
    return 1;
}
/** For tests: how many bubbles, how much air they hold, and how much water; how many are falling, and how fast; how many hang slowly over nothing. */
EXPORT float froth_get(int k) { float a = 0;
    if (k == 5) { froth_draw(); for (int i = 0; i < n_; i++) { int clear = fabsf(f_[i].vy) < 40 && !f_[i].sunk; for (int j = 3; clear && j < 12; j++) clear = !shut(f_[i].x, f_[i].y + j) && liquid_full(f_[i].x, f_[i].y + j) < .1f && !map_[(clampi((int)f_[i].y + j, 0, H - 1) * W + clampi((int)f_[i].x, 0, W - 1)) * 4]; a += clear; } return a; }
    if (k > 2) { int n = 0; for (int i = 0; i < n_; i++) if (f_[i].held > 30 && !f_[i].sunk) { n++; a += f_[i].vy; } return k == 3 ? n : n ? a / n : 0; } for (int i = 0; i < n_; i++) a += k == 1 ? f_[i].air : f_[i].film; return k ? a : n_; }
