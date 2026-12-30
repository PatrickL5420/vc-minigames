// Warm water and what it does. Springs that rise from deep down come up hot. The water loses its warmth from the surface, mostly by drying, and
// passes it on to the water round it. Vapour from it is far more than the cool air above can hold (Magnus: twice as much for every 11 degrees or
// so), so it turns to steam at once: small drops that rise with the warm air, spread, go wherever the air goes and dry again. And where water
// that has come through limestone splashes, it loses its gas and leaves some of its stone behind: tufa.
#include "zen.h"
enum { S = 8, SW = W / S, SH = H / S, MOST = 420, EVERY = 6 };
static struct { float x, y, u, v, m, r, age, own; } st[MOST]; static int nst, tick;
static float holds_(float t) { return .6112f * expf(17.62f * t / (243.12f + t)); } // kPa of vapour that air of t degrees can hold
void warm_clear(void) { nst = tick = 0; }
double steam_water(void) { double t = 0; for (int k = 0; k < nst; k++) t += st[k].m; return t; }
static int solid_(float x, float y) { const int X = x, Y = y; return x < 0 || y < 0 || !in_world(X, Y) || (rock[Y * W + X] && !own_tree[Y * W + X]) || resting[Y * W + X]; }

static void cool(void) {
    static float heat[SW * SH], much[SW * SH]; int any = 0; for (int i = 0; i < d.n; i++) if (d.temp[i] > 16) { any = 1; break; } if (!any) return;
    memset(heat, 0, sizeof heat); memset(much, 0, sizeof much); const float dt = EVERY * DT;
    for (int i = 0; i < d.n; i++) { const int c = clampi(d.y[i] / S, 0, SH - 1) * SW + clampi(d.x[i] / S, 0, SW - 1); heat[c] += d.temp[i] * d.mass[i]; much[c] += d.mass[i]; }
    for (int i = tick / EVERY & 3; i < d.n; i += 4) {
        const int X = clampi(d.x[i], 0, W - 1), Y = clampi(d.y[i], 0, H - 1), c = Y / S * SW + X / S; if (much[c] > 0) d.temp[i] += (heat[c] / much[c] - d.temp[i]) * .3f;
        const float air = air_warm(Y * W + X); if (d.temp[i] < air + .5f || (d.fl[i] & G_HELD) || liquid_touch(d.x[i], d.y[i] - 2.5f) > .05f) continue;
        // At the surface: some goes straight to the air, and far more with the vapour.
        const float over = holds_(d.temp[i]) - holds_(air) * .8f; d.temp[i] -= ((d.temp[i] - air) * .0012f + fmaxf(over, 0) * .003f) * 4 * dt;
        if (over < 1.2f || nst >= MOST || rndf() > over * .006f || solid_(d.x[i], d.y[i] - 3)) continue;
        const float m = fminf(.012f, d.mass[i] * .2f); d.mass[i] -= m; st[nst].x = d.x[i]; st[nst].y = d.y[i] - 2; st[nst].u = d.vx[i] * .2f; st[nst].v = -5; st[nst].m = m; st[nst].r = 2.5f + rndf() * 2; st[nst].age = 0; st[nst++].own = rndf() * 6.28f;
    }
}
static void rise(void) {
    const float dt = 2 * DT;
    for (int k = nst - 1; k >= 0; k--) {
        float a, e; air_sample(st[k].x, st[k].y, &a, &e); st[k].age += dt; const float t = st[k].age, up = -8 * expf(-t / 4) - 1.6f; // it mixes with cool air as it goes, and slows
        a = clampf(a, -40, 40) * .55f; e = clampf(e, -40, 40) * .55f; st[k].own += (rndf() - .5f) * .9f; /* much of it lingers in the still air by the water */ const float g_ = fminf(1, dt * 2.2f);
        st[k].u += (a + 8 * sinf(st[k].own + st[k].y * .11f) - st[k].u) * g_; st[k].v += (e + up + 2.5f * cosf(st[k].own * 1.7f + st[k].x * .13f) - st[k].v) * g_;
        const float x = st[k].x + st[k].u * dt, y = st[k].y + st[k].v * dt; if (!solid_(x, st[k].y)) st[k].x = x; else st[k].u *= -.3f; if (!solid_(st[k].x, y)) st[k].y = y; else st[k].v = 0, st[k].u += st[k].u >= 0 ? 2 : -2; // under a roof it creeps along it
        st[k].r = fminf(st[k].r + dt * 1.5f, 13);
        // Drier air and more of it: the drops waste away.
        const int c = clampi(st[k].y, 0, H - 1) * W + clampi(st[k].x, 0, W - 1); const float gone = st[k].m * fminf(1, dt / 4.5f * (.6f + t * .12f)); st[k].m -= gone; air_give(c, gone);
        if (st[k].m < .0009f || t > 24 || st[k].x < 1 || st[k].x > W - 2 || st[k].y < 2) { air_give(c, st[k].m); st[k] = st[--nst]; }
    }
}
/** Tufa grows 5.6 to 13.5 mm a year on the falls at Plitvice, which is .15 to .36 px here. It takes splashing: still water leaves none. */
static int row, grown_, tufa;
static float splash(int X, int Y) { float v = 0; for (int i = 0; i < d.n; i++) if (fabsf(d.x[i] - X - .5f) < 1 && fabsf(d.y[i] - Y - .5f) < 1) v = fmaxf(v, fabsf(d.vx[i]) + fabsf(d.vy[i])); return v; }
static void stones(void) {
    if (!tufa) { for (int m = 1; m < MAX_MATS; m++) if (mat[m][P_FABRIC] == FAB_TUFA) tufa = m; if (!tufa) return; } row = (row + 1) % (H - 2); const int y = row + 1;
    for (int x = 2; x < W - 2; x++) {
        const int c = y * W + x; if (rock[c] != tufa || rnd() % 320) continue; static const int N[3] = { -W, -1, 1 }; const int e = c + N[rnd() % 3], X = e % W, Y = e / W;
        if (rock[e] || g_head[e] >= 0 || body_at[e] || near_spring(X, Y) || liquid_touch(X + .5f, Y + .5f) < .04f || splash(X, Y) < 9) continue;
        rock[e] = tufa; rock_r[e] = rock_d[e] = 0; rock_shade[e] = rock_tone(X, Y, rock_seed, mat[tufa][P_FABRIC]); rock_worn[e] = rock_lich[e] = 0; rock_moss[e] = rock_mud[e] = rock_damp[e] = 0; poured[tufa]++; grown_++; ground_changed(X, Y);
    }
}
void warm_step(void) { if (tick % EVERY == 0) cool(); if (nst && (tick & 1)) rise(); stones(); tick++; }
/** For drawing: adds the steam to the picture of the mist, box by box. Returns whether there is any. */
int steam_draw(uint8_t* sky_out) {
    enum { A = 4, AW = W / A, AH = H / A }; static float f[AW * AH]; if (!nst) return 0; memset(f, 0, sizeof f);
    for (int k = 0; k < nst; k++) { const float r = st[k].r / A + .7f, x = st[k].x / A - .5f, y = st[k].y / A - .5f, much = st[k].m / .012f * fminf(st[k].age * .9f, 1) * 1.4f / (r + .4f); for (int j = clampi(ceilf(y - r), 0, AH - 1); j <= clampi(floorf(y + r), 0, AH - 1); j++) for (int i = clampi(ceilf(x - r), 0, AW - 1); i <= clampi(floorf(x + r), 0, AW - 1); i++) { const float q = 1 - ((i - x) * (i - x) + (j - y) * (j - y)) / (r * r); if (q > 0) f[j * AW + i] += much * q * q; } }
    for (int c = 0; c < AW * AH; c++) if (f[c] > 0) sky_out[c * 4 + 2] = clampf(sky_out[c * 4 + 2] + f[c] * 105, 0, 190); return 1;
}
/** For tests. 0: puffs of steam; 1: pixels of tufa grown; 2: the warmest water. */
EXPORT float warm_stat(int k) { float t = 0; if (k == 0) return nst; if (k == 1) return grown_; for (int i = 0; i < d.n; i++) t = fmaxf(t, d.temp[i]); return t; }
