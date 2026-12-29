// Grains live on the pixel grid: one grain, one cell, never two in the same place. Each still
// has real speed, weight and friction. It moves cell by cell along its path, pushes what's in
// the way, and slides off slopes that are too steep for it. A grain that can't move rests and
// costs nothing until something beside or under it changes.
#include "zen.h"
#include <stdlib.h>
#define VMAX 300.f

Grains g;
int g_head[CELLS]; // the grain in each cell, or -1
uint8_t on_solid[CELLS];
static int list[MAX_GRAINS], list_pos[MAX_GRAINS], order[MAX_GRAINS * 2], norder;
static uint32_t moved_at[MAX_GRAINS], now;
static int stepping, depth_;
int awake_grains;
static int inited;

void grains_clear(void) { g.n = 0; awake_grains = 0; stepping = 0; now = 0; memset(moved_at, 0, sizeof moved_at); memset(on_solid, 0, sizeof on_solid); for (int i = 0; i < CELLS; i++) g_head[i] = -1; inited = 1; }

static int past; // whether the grain being moved is one that falls past branches
static inline int empty(int x, int y) { if (!in_world(x, y)) return 0; int c = y * W + x; return g_head[c] < 0 && (past ? (!rock[c] || own_tree[c]) && (!body_at[c] || limb_at(c)) : !rock[c] && !body_at[c]); }
static inline void place(int i, int c) { g.cell[i] = c; g_head[c] = i; g.x[i] = c % W + .5f; g.y[i] = c / W + .5f; }
/* What water does to a heap. A little of it bridges the gaps between grains and pulls them
 * together; when the gaps are full there's nothing left to pull, and soil turns soft. */
static inline float bond(int i) { float s = grain_full(i); return s <= .06f || s >= 1 ? 0 : s < .3f ? (s - .06f) / .24f : s < .6f ? 1 : (1 - s) / .4f; }
static inline float mud(int i) { return clampf((grain_full(i) - .7f) / .28f, 0, 1) * mat[g.mat[i]][P_SOFT]; }
float grain_mud(int i) { return mud(i); }
/** Mud that has dried is hard, and comes up in the plates it cracked into. */
static inline float set_(int i) { return g.crust[i] * (1 - g.split[i]) * clampf((.7f - grain_full(i)) / .3f, 0, 1); }
/** Damp ground comes away in lumps, and mud in blobs: how much a grain moves as one with its neighbours. */
float grain_cling(int i) { int m = g.mat[i]; return mat[m][P_PORES] <= 0 || mat[m][P_LIFE] > 0 ? 0 : fmaxf(set_(i), fmaxf(mud(i) * 1.1f, bond(i) * (m == soil ? .75f * clod(g.x[i], g.y[i]) : .1f * mat[m][P_COHESION]))); }
static inline float friction(int i) { return mat[g.mat[i]][P_FRICTION] * (1 + bond(i)) * (1 - mud(i)); }
/** Roots hold on to the ground they've grown through. */
static inline int rooted(int i) { return root_at[g.cell[i]] != 0; }

/* Mud isn't held by friction but by its own strength, which falls about 4.5 times for every step of
 * water the size of its liquid limit (Chengdu clay: 4.8 kPa at 67% water, 275 Pa at 101%). It gives
 * way where its weight, its depth times its slope, is more than that: so thin mud clings to a
 * steep side while thick mud slumps, and a heap of it settles into a low, round mound. */
static float mud_slope(int i, int x, int y) {
    float s = grain_full(i), deep = 1; while (deep < 14 && y + deep < H) { int j = g_head[(y + (int)deep) * W + x]; if (j < 0 || mud(j) <= 0) break; deep++; }
    return fminf(1.5f * expf(3.6f * (1 - s)) / deep, 2.2f); // px of depth it can carry on its own strength
}
enum { RUN = 8 };
/** Whether friction fails to hold it: the ground drops away more steeply than tan(angle) = friction.
 * The slope is measured over a few cells, and how well a grain sits varies a little by spot. */
static int slips(int i, int x, int y, int d) {
    int drop = 1; // counting the grain itself as part of the slope
    while (drop < 2 * RUN && empty(x + RUN * d, y + drop)) drop++;
    uint32_t spot = (x * 73856093u) ^ (y * 19349663u) ^ (g.shade[i] * 83492791u); spot ^= spot >> 13;
    // What's already moving is held less well than what's still.
    float hold = (fabsf(g.vx[i]) > 6 || fabsf(g.vy[i]) > 30 ? .85f : 1) * (.9f + (spot & 255) * (.25f / 255));
    float tan_ = friction(i), wetmud = clampf((grain_full(i) - .7f) / .15f, 0, 1); if (wetmud > 0 && mat[g.mat[i]][P_SOFT] > .5f) tan_ += (mud_slope(i, x, y) - tan_) * wetmud;
    return drop > RUN * tan_ * hold * (rooted(i) ? 2 : 1);
}
/** Damp ground can stand as a small cliff, up to a height set by how well it holds together. */
static int stands(int i, int x, int y, int d) {
    int tall = bond(i) * (g.mat[i] == soil ? clod(x, y) : 1) * (4 + mat[g.mat[i]][P_COHESION] * .16f) + set_(i) * 8 + 9 * rooted(i) + 2.4f * mud(i), n = 1;
    if (tall < 2 || fabsf(g.vx[i]) > 20 || empty(x, y + 1)) return 0;
    // A thin sliver has nothing behind it to lean on.
    int thick = 1; while (thick < 8 && !empty(x - thick * d, y)) thick++;
    if (tall > thick) tall = thick;
    while (n <= tall && empty(x + d, y + n)) n++;
    return n <= tall;
}

int grain_new(float x, float y, int m) {
    if (!inited) grains_clear();
    int cx = floorf(x), cy = floorf(y);
    if (g.n >= MAX_GRAINS || !in_world(cx, cy) || g_head[cy * W + cx] >= 0) return -1;
    int i = g.n++;
    g.ox[i] = g.oy[i] = g.vx[i] = g.vy[i] = 0; g.temp[i] = 15; g.wet[i] = g.silt[i] = g.seen[i] = g.spare[i] = g.crust[i] = g.split[i] = 0;
    g.mat[i] = m; g.fl[i] = G_AWAKE; g.still[i] = 0; g.shade[i] = rnd() & 255; moved_at[i] = 0;
    place(i, cy * W + cx);
    list_pos[i] = awake_grains; list[awake_grains++] = i;
    return i;
}
int grain_add(float x, float y, int m) { int i = grain_new(x, y, m); if (i >= 0) poured[m]++; return i; }

void grain_rest(int i) {
    if (!(g.fl[i] & G_AWAKE)) return;
    g.fl[i] &= ~G_AWAKE; g.vx[i] = g.vy[i] = g.ox[i] = g.oy[i] = 0;
    int last = list[--awake_grains]; list[list_pos[i]] = last; list_pos[last] = list_pos[i];
    int c = g.cell[i], under = c + W;
    resting[c] = 1;
    // Sand lying on a log is a load on it, not ground that would hold it in place.
    on_solid[c] = under < CELLS && (body_at[under] || on_solid[under] || (rock[under] && own_tree[under])); // nor are leaves caught on a tree
    ground_changed(c % W, c / W);
}

void grain_wake(int i) {
    g.still[i] = 0;
    if (g.fl[i] & G_AWAKE) return;
    g.fl[i] |= G_AWAKE;
    list_pos[i] = awake_grains; list[awake_grains++] = i;
    int c = g.cell[i];
    resting[c] = on_solid[c] = 0;
    ground_changed(c % W, c / W);
    if (stepping && norder < MAX_GRAINS * 2) order[norder++] = i;
}

void grains_wake_near(float x, float y, float r) {
    int x0 = clampi(x - r, 0, W - 1), x1 = clampi(x + r, 0, W - 1), y0 = clampi(y - r, 0, H - 1), y1 = clampi(y + r, 0, H - 1);
    for (int cy = y0; cy <= y1; cy++) for (int cx = x0; cx <= x1; cx++) if (resting[cy * W + cx]) grain_wake(g_head[cy * W + cx]);
}

/** A cell has emptied: what leaned on it may move, and what lay on it follows it down. */
void grains_cell_freed(int c, float vy) {
    int x = c % W, y = c / W;
    for (int yy = y - 1; yy <= y; yy++) for (int xx = x - 2; xx <= x + 2; xx++) if (in_world(xx, yy) && resting[yy * W + xx]) {
        int j = g_head[yy * W + xx];
        grain_wake(j);
        if (xx == x && vy > 0) { g.vy[j] = vy * .9f; g.oy[j] = .9f; }
    }
}

static void go(int i, int x, int y) {
    int old = g.cell[i]; g.split[i] = 0; if (mud(i) > .5f) g.crust[i] = fminf(g.crust[i] + .02f, 1); else if (g.crust[i] > 0 && mud(i) < .2f) g.crust[i] = fmaxf(g.crust[i] - .04f, 0);
    g_head[old] = -1;
    place(i, y * W + x);
    g.still[i] = 0;
    grains_cell_freed(old, g.vy[i]);
}

void grain_remove(int i) { removed[g.mat[i]]++; removed[water] += g.wet[i]; removed[soil] += g.silt[i]; grain_drop(i); }
void grain_drop(int i) {
    int c = g.cell[i], e = --g.n;
    grain_wake(i);
    g_head[c] = -1;
    int last = list[--awake_grains]; list[list_pos[i]] = last; list_pos[last] = list_pos[i];
    if (i != e) { // the last grain takes its number
#define MV(f) g.f[i] = g.f[e]
        MV(ox); MV(oy); MV(vx); MV(vy); MV(temp); MV(wet); MV(seen); MV(silt); MV(spare); MV(crust); MV(split); MV(mat); MV(fl); MV(still); MV(shade);
#undef MV
        moved_at[i] = moved_at[e];
        place(i, g.cell[e]);
        if (g.fl[i] & G_AWAKE) { list_pos[i] = list_pos[e]; list[list_pos[i]] = i; }
    }
    grains_cell_freed(c, 0);
}

/** The surface has dropped here, so the slope above it is steeper: its grains look again. */
static void undercut(int x, int y) {
    for (int d = -1; d <= 1; d += 2) for (int k = 4; k <= RUN; k += 2) {
        int xx = x + d * k; if (xx < 0 || xx >= W) break;
        for (int yy = y - k - 1 < 0 ? 0 : y - k - 1; yy <= y - k / 2; yy++) if (g_head[yy * W + xx] >= 0) { if (resting[yy * W + xx]) grain_wake(g_head[yy * W + xx]); break; }
    }
}

/** Which way it can slide off what it lies on: -1, 1, or 0 for neither. */
static int slope(int i, int x, int y) {
    int first = g.vx[i] > 1 ? 1 : g.vx[i] < -1 ? -1 : ((g.shade[i] ^ now) & 1) ? 1 : -1;
    for (int k = 0, d = first; k < 2; k++, d = -d) if (empty(x + d, y) && empty(x + d, y + 1) && !stands(i, x, y, d)) return d;
    for (int k = 0, d = first; k < 2; k++, d = -d) if (empty(x + d, y) && empty(x + 2 * d, y) && empty(x + 2 * d, y + 1) && slips(i, x, y, d)) return d;
    return 0;
}

static void move(int i);
/** Whether a cell is free, after giving a moving grain in it the chance to get out of the way. */
static int clear_way(int x, int y) {
    if (empty(x, y)) return 1;
    if (!in_world(x, y)) return 0;
    int j = g_head[y * W + x];
    if (j < 0 || !(g.fl[j] & G_AWAKE) || moved_at[j] == now || depth_ > 80) return 0;
    depth_++; move(j); depth_--;
    return empty(x, y);
}

/** Hits something at (x, y): passes its push on to a solid, or takes the speed of a grain. */
static float hit(int i, int x, int y, float v, int vertical) {
    if (!in_world(x, y)) return 0;
    int c = y * W + x, j = g_head[c];
    if (body_at[c]) {
        int k = body_at[c] - 1; float bu, bv; body_vel(&b[k], x + .5f, y + .5f, &bu, &bv);
        float bw = vertical ? bv : bu, m = grain_mass(i) * (v - bw);
        // Resting weight is counted in solids.c; this is only the knock.
        if (fabsf(v - bw) > 12) body_impulse(k, x + .5f, y + .5f, vertical ? 0 : m, vertical ? m : 0);
        return bw;
    }
    if (j < 0) return 0;
    if (g.fl[j] & G_AWAKE) {
        float* w = vertical ? &g.vy[j] : &g.vx[j], mean = (v + *w) * .5f;
        if (!vertical) { *w = mean; return mean; }
        return fabsf(*w) < fabsf(v) ? *w : v;
    }
    return 0;
}

/** What's left of a speed once it has broken the material's hold on a grain. */
static float break_away(int i, float speed) { float c = (mat[g.mat[i]][P_COHESION] + 50 * bond(i)) * (g.mat[i] == soil ? clod(g.x[i], g.y[i]) : 1) + 30 * mud(i) + 60 * rooted(i); return speed > c ? sqrtf(speed * speed - c * c) : 0; }

/** A grain landing on other grains at speed v. Two round things meet at an angle that depends on
 * how far off centre they are, and on a bed of grains that's down to chance. Along the line
 * between them it bounces; across it, friction (Coulomb's law) takes its share. */
static void land(int i, int x, int y, float v) {
    int m = g.mat[i], j = g_head[(y + 1) * W + x];
    float e = mat[m][P_BOUNCE], mu = mat[m][P_FRICTION], off = rndf() * 2 - 1, straight = sqrtf(1 - off * off);
    float into = v * straight, across = v * fabsf(off) - mu * (1 + e) * into; if (across < 0) across = 0;
    float side = off < 0 ? -1 : 1, u = side * (across * straight + e * into * fabsf(off)), w = across * fabsf(off) - e * into * straight;
    if (w > 0) w = 0; // further down is where the bed is
    float speed = sqrtf(u * u + w * w), k = speed > 0 ? break_away(i, speed) / speed : 0;
    g.vx[i] += u * k; g.vy[i] = w * k;
    // The bed takes the rest, and hands a little back: a grain at the surface may be thrown up.
    if (j < 0 || (g.fl[j] & G_AWAKE)) return;
    float thrown = break_away(j, mat[g.mat[j]][P_BOUNCE] * into * rndf());
    if (thrown < 6 || (!empty(x - 1, y) && !empty(x + 1, y))) return;
    float a = (rndf() - .5f) * 2.f;
    grain_wake(j); g.vx[j] = sinf(a) * thrown; g.vy[j] = -cosf(a) * thrown;
}

static inline int firm_at(int x, int y) { return !in_world(x, y) || rock[y * W + x] || resting[y * W + x] || body_at[y * W + x]; }
/** Whether it's held out over a gap by what it's stuck to at one side. */
static int overhang(int i, int x, int y) {
    int reach = (int)(bond(i) * (g.mat[i] == soil ? clod(x, y) : .1f * mat[g.mat[i]][P_COHESION]) * 2.6f + mud(i) * 2.6f + 1.5f * rooted(i));
    for (int d = -1; d <= 1; d += 2) for (int k = 1; k <= reach; k++) { if (!firm_at(x + k * d, y)) break; if (firm_at(x + k * d, y + 1)) return 1; }
    return 0;
}
/** Shares its movement with what it's stuck to, so that they travel together. */
static void together(int i, int x, int y, float cling) {
    static const int nx[4] = { 0, 0, -1, 1 }, ny[4] = { -1, 1, 0, 0 }; float u = 0, v = 0, ox = 0, oy = 0; int n = 0;
    for (int q = 0; q < 4; q++) { int X = x + nx[q], Y = y + ny[q], j; if (!in_world(X, Y) || (j = g_head[Y * W + X]) < 0 || !(g.fl[j] & G_AWAKE)) continue; float c = grain_cling(j); if (c < .15f) continue; u += g.vx[j]; v += g.vy[j]; ox += g.ox[j]; oy += g.oy[j]; n++; }
    if (!n) return; const float k = clampf(cling, 0, .8f); u /= n; v /= n; g.vx[i] += (u - g.vx[i]) * k; g.vy[i] += (v - g.vy[i]) * k; g.ox[i] += (ox / n - g.ox[i]) * k * .7f; g.oy[i] += (oy / n - g.oy[i]) * k * .7f;
}

static void move_one(int i);
static void move(int i) { const int was = past; past = light_grain(i); move_one(i); past = was; }
static void move_one(int i) {
    if (moved_at[i] == now || (g.fl[i] & G_HELD)) return; // held ones go where the hand does
    moved_at[i] = now;
    int x = g.cell[i] % W, y = g.cell[i] / W;
    float weight = 1, rho = grain_mass(i);
    // The liquid carries it, and it carries the liquid.
    float u, v, f; liquid_sample(g.x[i], g.y[i], &u, &v, &f);
    if (f > .05f) {
        float q = 1 - expf(-mat[g.mat[i]][P_DRAG] * f * DT), ax = (u - g.vx[i]) * q, ay = (v - g.vy[i]) * q;
        weight -= f / rho;
        g.vx[i] += ax; g.vy[i] += ay;
        liquid_push(g.x[i], g.y[i], -ax * rho, -ay * rho);
    }
    // Light, flat things are held up by the air, which tips them this way and that.
    float air = mat[g.mat[i]][P_AIR];
    if (air > 0 && f < .05f) { float a, e; air_sample(g.x[i], g.y[i], &a, &e); const int falling = empty(x, y + 1); if (falling || fabsf(a) > 15) { float q = expf(-air * (falling ? 1 : .6f) * DT); g.vx[i] = a + (g.vx[i] - a) * q + (falling ? (rndf() - .5f) * air * 5 : 0); if (falling) g.vy[i] = e + (g.vy[i] - e) * q; } }
    int supported = !empty(x, y + 1);
    g.vy[i] += GRAVITY * DT * weight;
    const float cling = grain_cling(i), wetmud = mud(i);
    if (cling > .15f && f < .3f) {
        if (!supported && overhang(i, x, y)) {
            // Damp ground holds; mud sags out of its place a little at a time, and draws out into drips.
            if (wetmud < .1f && fabsf(g.vx[i]) < 30 && g.vy[i] < 40) { g.vx[i] = g.vy[i] = g.ox[i] = g.oy[i] = 0; if (++g.still[i] > 3) { g.seen[i] = grain_full(i); grain_rest(i); } return; }
            if (g.vy[i] < 60) g.vy[i] = fminf(g.vy[i], 5 + 10 * (1 - wetmud));
        } else if (!supported || !firm_at(x, y + 1)) together(i, x, y, cling);
        // It sticks to the side of whatever it slides down.
        if (wetmud > .15f && fabsf(g.vy[i]) < 140) { int side = 0; for (int e = -1; e <= 1; e += 2) side |= !in_world(x + e, y) || rock[y * W + x + e] || body_at[y * W + x + e]; if (side) g.vy[i] *= 1 - .25f * wetmud; }
    }
    if (supported) { // friction with what it lies on
        float s = friction(i) * GRAVITY * DT * (weight > 0 ? weight : 0), a = fabsf(g.vx[i]);
        g.vx[i] = a <= s ? 0 : g.vx[i] * (1 - s / a);
    }
    float sp = g.vx[i] * g.vx[i] + g.vy[i] * g.vy[i];
    if (sp > VMAX * VMAX) { float q = VMAX / sqrtf(sp); g.vx[i] *= q; g.vy[i] *= q; }
    g.ox[i] += g.vx[i] * DT; g.oy[i] += g.vy[i] * DT;
    for (int n = 0; n < 12; n++) {
        float ax = fabsf(g.ox[i]), ay = fabsf(g.oy[i]);
        if (ax < 1 && ay < 1) break;
        x = g.cell[i] % W; y = g.cell[i] / W;
        if (ay >= ax) {
            int s = g.oy[i] > 0 ? 1 : -1, d;
            if (clear_way(x, y + s)) { go(i, x, y + s); g.oy[i] -= s; }
            else if (s > 0 && (d = slope(i, x, y))) {
                // Down the slope: the part of its fall that points that way, less friction.
                int steep = empty(x + d, y + 1);
                go(i, x + d, steep ? y + 1 : y);
                undercut(x, y);
                g.vx[i] = d * fmaxf(fabsf(g.vx[i]) * .8f, clampf(g.vy[i] * .5f * (1 - mat[g.mat[i]][P_FRICTION]), 14 - 12 * wetmud, 60 - 48 * wetmud));
                g.vy[i] *= .75f; g.ox[i] = 0; g.oy[i] -= 1;
            } else {
                float was = g.vy[i];
                g.vy[i] = hit(i, x, y + s, was, 1); g.oy[i] = 0;
                // Mud doesn't bounce: it splats, giving up its fall by spreading.
                if (s > 0 && was > 60 && wetmud > .2f) { int l = empty(x - 1, y), r = empty(x + 1, y); if (l | r) g.vx[i] += (l && r ? (rnd() & 1 ? 1 : -1) : l ? -1 : 1) * was * (.2f + .5f * rndf()) * wetmud; continue; }
                int below = in_world(x, y + 1) ? g_head[(y + 1) * W + x] : -1;
                // Only on something it stops against: grains falling together don't collide.
                if (s > 0 && was > 40 && !(below >= 0 && (g.fl[below] & G_AWAKE) && g.vy[below] > 20) && y + 1 < H && !body_at[(y + 1) * W + x]) land(i, x, y, was);
            }
        } else {
            int s = g.ox[i] > 0 ? 1 : -1;
            if (clear_way(x + s, y)) { go(i, x + s, y); g.ox[i] -= s; }
            else if (fabsf(g.vx[i]) > 40 && empty(x, y - 1) && empty(x + s, y - 1)) { go(i, x + s, y - 1); g.ox[i] -= s; g.vx[i] *= .8f; }
            else { g.vx[i] = hit(i, x + s, y, g.vx[i], 0); g.ox[i] = 0; }
        }
    }
    // Rest once there is nowhere to go.
    x = g.cell[i] % W; y = g.cell[i] / W;
    if (empty(x, y + 1) || fabsf(g.vx[i]) > 4 || g.vy[i] < -4 || slope(i, x, y)) { g.still[i] = 0; return; }
    int j = y + 1 < H ? g_head[(y + 1) * W + x] : -1;
    if (j >= 0 && (g.fl[j] & G_AWAKE) && g.still[i] < 12) { g.still[i]++; return; } // wait for what's under it
    g.vy[i] = 0;
    if (++g.still[i] > 3) { g.seen[i] = grain_full(i); grain_rest(i); }
}

/** Lumps of damp ground and blobs of mud fly in one piece, until they touch something. */
static void lumps(void) {
    static uint32_t seen[MAX_GRAINS]; static uint32_t mark; static int in[MAX_GRAINS], was[MAX_GRAINS]; static const int nx[4] = { 0, -1, 1, 0 }, ny[4] = { 1, 0, 0, -1 }; mark++;
    for (int a = 0; a < awake_grains; a++) {
        int s = list[a], n = 0, held = 0; if (seen[s] == mark || (g.fl[s] & G_HELD) || grain_cling(s) < .15f) continue;
        seen[s] = mark; in[n++] = s;
        for (int k = 0; k < n; k++) {
            int i = in[k], x = g.cell[i] % W, y = g.cell[i] / W; if (liquid_touch(g.x[i], g.y[i]) > .3f) held = 1;
            for (int q = 0; q < 4; q++) {
                int X = x + nx[q], Y = y + ny[q]; if (!in_world(X, Y)) { held = 1; continue; } int c = Y * W + X, j = g_head[c];
                if (rock[c] || body_at[c]) { held = 1; continue; } if (j < 0 || seen[j] == mark) continue;
                if (resting[c]) { if (q == 0 || grain_cling(j) > .15f) held = 1; continue; } if (g.fl[j] & G_HELD) { held = 1; continue; }
                if (grain_cling(j) > .15f) { seen[j] = mark; in[n++] = j; }
            }
        }
        if (held || n < 2) continue;
        float vx = 0, vy = 0, ox = 0, oy = 0; for (int k = 0; k < n; k++) { int i = in[k]; vx += g.vx[i]; vy += g.vy[i]; ox += g.ox[i]; oy += g.oy[i]; } vx /= n; vy = vy / n + GRAVITY * DT; ox = ox / n + vx * DT; oy = oy / n + vy * DT;
        for (int t = 0; t < 12 && (fabsf(ox) >= 1 || fabsf(oy) >= 1); t++) {
            int up = fabsf(oy) >= fabsf(ox), dx = up ? 0 : ox > 0 ? 1 : -1, dy = up ? oy > 0 ? 1 : -1 : 0, free_ = 1;
            for (int k = 0; k < n && free_; k++) { int x = g.cell[in[k]] % W + dx, y = g.cell[in[k]] / W + dy; if (!in_world(x, y) || rock[y * W + x] || body_at[y * W + x]) free_ = 0; else { int j = g_head[y * W + x]; if (j >= 0) { int own = 0; own = seen[j] == mark && !(g.fl[j] & G_HELD); if (!own) free_ = 0; } } }
            if (!free_) { if (up) oy = 0; else ox = 0; break; }
            for (int k = 0; k < n; k++) { was[k] = g.cell[in[k]]; g_head[was[k]] = -1; }
            int clash = 0; for (int k = 0; k < n; k++) clash |= g_head[was[k] + dy * W + dx] >= 0; // another lump, already counted
            for (int k = 0; k < n; k++) place(in[k], clash ? was[k] : was[k] + dy * W + dx);
            if (clash) { ox = oy = 0; break; }
            for (int k = 0; k < n; k++) if (g_head[was[k]] < 0) grains_cell_freed(was[k], 0);
            if (up) oy -= dy; else ox -= dx;
        }
        float sp = sqrtf(vx * vx + vy * vy); if (sp > VMAX) { vx *= VMAX / sp; vy *= VMAX / sp; }
        for (int k = 0; k < n; k++) { int i = in[k]; g.vx[i] = vx; g.vy[i] = vy; g.ox[i] = ox; g.oy[i] = oy; g.still[i] = 0; moved_at[i] = now; }
    }
}

void grains_step(void) {
    // From the bottom up, so a falling heap falls together.
    static int count[H + 1];
    memset(count, 0, sizeof count);
    now++; lumps();
    for (int k = 0; k < awake_grains; k++) count[H - 1 - g.cell[list[k]] / W]++;
    for (int r = 0, a = 0; r <= H; r++) { int n = count[r]; count[r] = a; a += n; }
    norder = awake_grains;
    for (int k = 0; k < awake_grains; k++) order[count[H - 1 - g.cell[list[k]] / W]++] = list[k];
    stepping = 1;
    for (int k = 0; k < norder; k++) if (g.fl[order[k]] & G_AWAKE) move(order[k]);
    stepping = 0;
}

/** Moves a set of held grains one cell, all together, or not at all. Loose ground in the way is
 * pushed aside. (dx, dy) is one cell along one axis. */
int grains_carry(const int* held, int n, int dx, int dy, float vx, float vy) {
    static int from[MAX_GRAINS];
    for (int k = 0; k < n; k++) {
        int x = g.cell[held[k]] % W + dx, y = g.cell[held[k]] / W + dy, c = y * W + x;
        if (!in_world(x, y) || rock[c]) return 0;
        if (body_at[c]) { // leans on it
            float m = grain_mass(held[k]); body_impulse(body_at[c] - 1, x + .5f, y + .5f, dx * 25 * m, dy * 25 * m);
            return 0;
        }
    }
    // A grain pushed aside can land where another held one is going, so look again until it's clear.
    static int by[MAX_GRAINS], to[MAX_GRAINS]; static uint8_t slips_by[MAX_GRAINS]; int nby = 0;
    for (int again = 1, tries = 0; again;) {
        if (tries++ == 4) { for (int k = 0; k < nby; k++) slips_by[by[k]] = 0; return 0; }
        again = 0;
        for (int k = 0; k < n; k++) {
            int c = g.cell[held[k]] + dy * W + dx, j = g_head[c];
            if (j < 0 || (g.fl[j] & G_HELD) || slips_by[j]) continue;
            again = 1;
            if (!grain_shove(j, dx, dy, vx * .5f, vy * .5f) && !grain_shove(j, 0, -1, vx * .5f, vy * .5f) && !grain_shove(j, dx, -1, vx * .5f, vy * .5f)) {
                // Nowhere to push it: the handful parts round it, and it ends up behind.
                int z = g.cell[held[k]]; for (;;) { int e = z - dy * W - dx, q; if (abs(e % W - z % W) > 1 || e < 0 || e >= CELLS || (q = g_head[e]) < 0 || !(g.fl[q] & G_HELD)) break; z = e; }
                slips_by[j] = 1; by[nby] = j; to[nby++] = z;
            }
        }
    }
    for (int k = 0; k < nby; k++) { grain_wake(by[k]); g_head[g.cell[by[k]]] = -1; }
    for (int k = 0; k < n; k++) { from[k] = g.cell[held[k]]; g_head[from[k]] = -1; }
    for (int k = 0; k < n; k++) place(held[k], from[k] + dy * W + dx);
    for (int k = 0; k < nby; k++) { slips_by[by[k]] = 0; g.ox[by[k]] = g.oy[by[k]] = 0; place(by[k], to[k]); }
    for (int k = 0; k < n; k++) if (g_head[from[k]] < 0) grains_cell_freed(from[k], 0);
    return 1;
}

/** A solid now covers this grain's cell: shift it, and any grains in line behind it, out of the
 * way. Returns how many moved, or 0 if there's no room. */
int grain_shove(int i, float nx, float ny, float vx, float vy) {
    float big = fmaxf(fabsf(nx), fabsf(ny));
    if (big < 1e-3f || (g.fl[i] & G_HELD)) return 0;
    nx /= big; ny /= big;
    enum { FAR = 64 };
    int cells[FAR + 1], n = 0, room = 0; float x = g.x[i], y = g.y[i];
    cells[n++] = g.cell[i];
    for (int k = 0; k < FAR && !room; k++) {
        x += nx; y += ny;
        int cx = floorf(x), cy = floorf(y), c = cy * W + cx;
        if (!in_world(cx, cy) || rock[c]) return 0;
        if (body_at[c]) continue;
        cells[n++] = c;
        room = g_head[c] < 0;
        if (!room && (g.fl[g_head[c]] & G_HELD)) return 0;
    }
    if (!room) return 0;
    for (int k = n - 2; k >= 0; k--) {
        int j = g_head[cells[k]];
        grain_wake(j);
        g_head[cells[k]] = -1; place(j, cells[k + 1]);
        g.ox[j] = g.oy[j] = 0;
        g.vx[j] += (vx - g.vx[j]) * .6f; g.vy[j] += (vy - g.vy[j]) * .6f;
        grains_cell_freed(cells[k], 0);
    }
    return n - 1;
}
