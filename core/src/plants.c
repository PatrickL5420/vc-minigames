// Living things. A plant is matter like any other: it's made from water its roots draw out of
// the soil and carbon from the air, one pixel at a time, and gives both back when it rots.
//
// A standing tree is fixed wood on the pixel grid. Pull it, knock it or dig it out and it wakes
// into jointed solids that bend, strain and snap; if it settles back where it was, it's the same
// pixels again. Grass is single blades. Moss is a living film, like the film of water in damp.c.
//
// Kinds of tree are only numbers, sent from life/index.ts.
#include "zen.h"
#include <stdlib.h>
enum { EVERY = 8, MAX_TREES = 24, MAX_NODES = 420, MAX_ROOTS = 220, MAX_BLADES = 1400, MAX_KINDS = 8, MAX_SEGS = 128 };
enum { K_HEIGHT, K_LEAD, K_ANGLE, K_REACH, K_CONE, K_LIGHT, K_DROOP, K_WANDER, K_BARE, K_GAP, K_GIRTH, K_LEAF_SIZE, K_LEAF_FILL, K_LEAF_DEEP, K_R, K_G, K_B, K_COUNT };
#define STEP_PX 2.5f

int timber, leafy, straw, grass_seed, tree_seed, mossy;
uint8_t veg[CELLS], veg_tone[CELLS], veg_dry[CELLS], root_at[CELLS], own_tree[CELLS];
static uint8_t veg_tree[CELLS];
static uint16_t veg_node[CELLS], own[CELLS];
float rock_moss[CELLS];
double carbon;                 // in the air, px of water by mass
static float light[CELLS];
static float kinds[MAX_KINDS][K_COUNT]; static int nkinds, tick;

typedef struct { float x, y, dx, dy, r, want; short parent, leaves; uint8_t order, left, gap, tip, dead, cut, made, kids, side, inner; } Node; // inner: how many nodes to its furthest twig
typedef struct {
    int used, kind, awake, n, group, base, nroots, still, dirty, wood, leaves;
    float p[K_COUNT], sugar, sap, lit, age;
    float hx, hy, hnx, hny, hit;   // a knock it hasn't felt yet
    int roots[MAX_ROOTS];
    Node node[MAX_NODES];
} Tree;
static Tree trees[MAX_TREES];
typedef struct { short x, y; uint8_t h, goal, tone; signed char lean; float sap, dry, next; } Blade;
static Blade blades[MAX_BLADES]; static int nblades;

EXPORT void set_kind(int k, int p, float v) { if (k >= 0 && k < MAX_KINDS && p >= 0 && p < K_COUNT) { kinds[k][p] = v; if (k >= nkinds) nkinds = k + 1; } }
void plants_clear(void) {
    memset(trees, 0, sizeof trees); nblades = 0; tick = 0; carbon = 4000;
    memset(veg, 0, sizeof veg); memset(veg_tree, 0, sizeof veg_tree); memset(root_at, 0, sizeof root_at); memset(own_tree, 0, sizeof own_tree); memset(rock_moss, 0, sizeof rock_moss);
    for (int c = 0; c < CELLS; c++) light[c] = 1;
}

/* Growing and rotting: matter changing form. A quarter of a plant's weight is water. */
#define WATERY .25f
static int pay(float* sap, int m) {
    float w = mat[m][P_DENSITY] * WATERY, k = mat[m][P_DENSITY] - w; if (*sap < w || carbon < k) return 0;
    *sap -= w; carbon -= k; removed[water] += w; poured[m]++; return 1;
}
static void unmake(int m, float* sap) { float w = mat[m][P_DENSITY] * WATERY; removed[m]++; poured[water] += w; if (sap) *sap += w; else vapour += w; carbon += mat[m][P_DENSITY] - w; }

static inline int bare(int c) { return !rock[c] && !body_at[c] && g_head[c] < 0; }
/** Somewhere a plant can put a new pixel. */
static int roomy(int x, int y) { if (!in_world(x, y)) return 0; int c = y * W + x; return bare(c) && liquid_touch(x + .5f, y + .5f) < .15f; }
static inline float lit_at(float x, float y) { return light[clampi(y, 0, H - 1) * W + clampi(x, 0, W - 1)]; }
/** A pixel of a plant that has come loose: a grain, looking just as it did. */
static void fall(int x, int y, int m, int tone, float dry, float vx, float vy) {
    int i = in_world(x, y) && bare(y * W + x) ? grain_new(x + .5f, y + .5f, m) : -1;
    if (i < 0) { chip(clampf(x + .5f, 0, W - 1), clampf(y + .5f, 0, H - 1), vx, vy, m); return; }
    g.shade[i] = tone; g.spare[i] = dry; g.vx[i] = vx; g.vy[i] = vy;
}
uint32_t plant_shade(int m, int tone, float dry) {
    const float* k = m == leafy ? &kinds[(tone >> 5) % (nkinds ? nkinds : 1)][K_R] : &mat[m][P_R]; const float* e = &mat[m][P_DRY_R];
    float v = 1 + ((tone & 31) / 31.f - .5f) * mat[m][P_VARY], a = clampf(dry, 0, 1), rot = clampf(dry - 1, 0, 1); uint32_t out = 0xff000000u;
    for (int q = 0; q < 3; q++) { float c = k[q] + (e[q] - k[q]) * a; c += (mat[soil][P_R + q] - c) * rot; out |= (uint32_t)clampf(c * v, 0, 255) << (8 * q); }
    return out;
}

// ---- Light: straight down, spreading a little, and dimmed by what's in the way.
static void shine(void) {
    static float row[W + 2]; for (int x = 0; x < W + 2; x++) row[x] = 1;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            int c = y * W + x; float s = row[x] * .22f + row[x + 1] * .56f + row[x + 2] * .22f;
            light[c] = s;
        }
        for (int x = 0; x < W; x++) {
            int c = y * W + x; float k = 1; if (rock[c]) k = rock[c] == timber ? .8f : 0; else if (resting[c]) k = 0; else if (body_at[c]) k = b[body_at[c] - 1].mat == timber ? .8f : 0; else if (veg[c] == leafy) k = .93f;
            row[x + 1] = light[c] * k;
        }
        row[0] = row[1]; row[W + 1] = row[W];
    }
}

// ---- Grass.
static inline int blade_x(const Blade* l, int k) { return l->x + (int)roundf(l->lean * k * k / 90.f); }
static void blade_shorten(Blade* l, int h, float vx, float vy) {
    while (l->h > h) { int k = --l->h, x = blade_x(l, k), y = l->y - k; if (!in_world(x, y)) continue; veg[y * W + x] = 0; fall(x, y, straw, l->tone, l->dry, vx, vy); }
}
static void blade_end(int i) {
    Blade* l = &blades[i]; blade_shorten(l, 0, 0, 0);
    for (int k = 1; k <= 3 && l->y + k < H; k++) if (root_at[(l->y + k) * W + l->x] == 255) root_at[(l->y + k) * W + l->x] = 0;
    vapour += l->sap; blades[i] = blades[--nblades];
}
static int blade_at(int x, int y) { for (int i = 0; i < nblades; i++) if (blades[i].x == x && abs(blades[i].y - y) < 4) return i; return -1; }
static int blade_new(int x, int y, float sap) {
    if (nblades >= MAX_BLADES || blade_at(x, y) >= 0) return 0;
    blades[nblades++] = (Blade){ .x = x, .y = y, .goal = 3 + (int)(rndf() * rndf() * 6), .tone = rnd() & 31, .lean = (int)(rnd() % 121) - 60, .sap = sap, .next = rndf() * 2 };
    for (int k = 1; k <= 3 && y + k < H; k++) { int c = (y + k) * W + x; if (g_head[c] >= 0 && !root_at[c]) root_at[c] = 255; }
    return 1;
}
static void grass(void) {
    const float dt = 2 * EVERY * DT;
    for (int i = nblades - 1; i >= 0; i--) {
        Blade* l = &blades[i]; int c = l->y * W + l->x, j = l->y + 1 < H ? g_head[c + W] : -1;
        // Dug up, or washed out.
        if (j < 0 || (g.fl[j] & G_HELD)) { blade_end(i); continue; }
        float full = grain_full(j); int top = clampi(l->y - (l->h > 1 ? l->h - 1 : 0), 0, H - 1) * W + clampi(blade_x(l, l->h > 1 ? l->h - 1 : 0), 0, W - 1), buried = rock[top] || resting[top];
        for (int k = 1; k <= 3 && l->sap < .25f && l->y + k < H; k++) { int q = g_head[c + k * W]; if (q < 0) break; float t = fminf(fmaxf(g.wet[q] - .15f * mat[g.mat[q]][P_PORES], 0) * .12f, .03f); g.wet[q] -= t; l->sap += t; }
        float breath = fminf(l->sap, .0007f * l->h * dt); l->sap -= breath; vapour += breath;
        // Thirst, shade and burial dry it out; water brings it back if it isn't too late.
        int bad = l->sap < .012f || buried || light[c] < .05f || (full > .97f && liquid_touch(l->x + .5f, l->y - 4) > .5f);
        l->dry = clampf(l->dry + (bad ? dt / 28 : l->dry < .75f ? -dt / 12 : dt / 28), 0, 1);
        if (l->dry >= 1) { blade_end(i); continue; }
        if (bad || (l->next -= dt) > 0) continue;
        l->next = 1.6f + rndf() * 2.4f;
        if (l->h < l->goal) { int x = blade_x(l, l->h), y = l->y - l->h; if (roomy(x, y) && !veg[y * W + x] && pay(&l->sap, straw)) { veg[y * W + x] = straw; l->h++; } }
        else if (l->dry < .05f && (rnd() & 3) == 0) { // a runner
            int x = l->x + ((rnd() & 1) ? 1 : -1) * (1 + (int)(rnd() % 3));
            for (int y = l->y - 3; y <= l->y + 3; y++) if (in_world(x, y) && y + 1 < H && resting[(y + 1) * W + x] && roomy(x, y)) { int q = g_head[(y + 1) * W + x]; float f = grain_full(q); if (g.mat[q] == soil && f > .18f && f < .95f && light[y * W + x] > .25f) blade_new(x, y, 0); break; }
        }
    }
    for (int i = 0; i < nblades; i++) for (int k = 0; k < blades[i].h; k++) { int x = blade_x(&blades[i], k), y = blades[i].y - k; if (in_world(x, y)) { veg_dry[y * W + x] = blades[i].dry * 255; veg_tone[y * W + x] = blades[i].tone; } }
}
/** Something needs the pixel a blade is in. */
static void blade_cut(int x, int y) { for (int i = 0; i < nblades; i++) for (int k = 0; k < blades[i].h; k++) if (blades[i].y - k == y && blade_x(&blades[i], k) == x) { blade_shorten(&blades[i], k, 0, 0); return; } }

// ---- Trees.
static void leaf_off(int c, int drop) {
    Tree* t = &trees[veg_tree[c] - 1]; if (t->node[veg_node[c]].leaves > 0) t->node[veg_node[c]].leaves--; t->leaves--;
    int m = veg[c]; veg[c] = 0; veg_tree[c] = 0;
    if (drop) fall(c % W, c / W, m, veg_tone[c], veg_dry[c] / 255.f, (rndf() - .5f) * 20, 0); else unmake(m, &t->sap);
}
static int node_new(Tree* t, int parent, float dx, float dy, int order, int left) {
    if (t->n >= MAX_NODES || left <= 0) return -1;
    float l = sqrtf(dx * dx + dy * dy); if (l < 1e-3f) return -1;
    const Node* p = &t->node[parent]; Node* o = &t->node[t->n]; memset(o, 0, sizeof *o);
    o->dx = dx / l; o->dy = dy / l; o->x = p->x + o->dx * STEP_PX; o->y = p->y + o->dy * STEP_PX; o->parent = parent; o->order = order; o->left = left; o->tip = 1; o->r = .5f; o->gap = p->gap + 1; o->side = p->side;
    if (o->x < 4 || o->x > W - 4 || o->y < 5) return -1;
    t->node[parent].kids++; return t->n++;
}
static int tree_new(int x, int y, float sap) {
    int i = 0; while (i < MAX_TREES && trees[i].used) i++;
    if (i == MAX_TREES || !nkinds || y + 1 >= H) return 0;
    for (int k = 0; k < MAX_TREES; k++) if (trees[k].used && abs(trees[k].base % W - x) < 14) return 0;
    Tree* t = &trees[i]; memset(t, 0, sizeof *t); t->used = 1; t->kind = rnd() % nkinds; t->base = y * W + x; t->sugar = 16; t->sap = sap;
    // Parameters, each a little different in every tree.
    for (int k = 0; k < K_COUNT; k++) t->p[k] = kinds[t->kind][k] * (k < K_LEAF_SIZE ? .82f + rndf() * .36f : 1);
    Node* o = &t->node[0]; o->x = x + .5f; o->y = y + 1; o->dy = -1; o->parent = -1; o->r = .5f; o->made = 1; o->side = rnd() & 1; t->n = 1;
    node_new(t, 0, (rndf() - .5f) * .3f, -1, 0, clampi(t->p[K_HEIGHT] / STEP_PX, 4, 60));
    t->roots[t->nroots++] = (y + 1) * W + x; root_at[(y + 1) * W + x] = i + 1;
    return 1;
}
/** The pixels along a node's middle, each touching the last by a side. */
static int spine(const Tree* t, int k, int* out) {
    const Node *o = &t->node[k], *p = &t->node[o->parent]; int n = 0, lx = floorf(p->x), ly = floorf(p->y - (o->parent ? 0 : .5f)); out[n++] = ly * W + lx;
    for (int s = 1; s <= 6; s++) { int x = floorf(p->x + (o->x - p->x) * s / 6), y = floorf(p->y - (o->parent ? 0 : .5f) + (o->y - p->y + (o->parent ? 0 : .5f)) * s / 6); if (x == lx && y == ly) continue; if (x != lx && y != ly) out[n++] = ly * W + x; out[n++] = y * W + x; lx = x; ly = y; }
    return n;
}
static int wood_at(int ti, int c) { return own_tree[c] == ti + 1 && rock[c]; }
/** Puts one pixel of wood in place: 1 if it did, 0 if it can't be paid for, -1 if something's there. */
static int lay(int ti, int k, int c) {
    Tree* t = &trees[ti]; int x = c % W, y = c / W;
    if (!bare(c) && g_head[c] >= 0 && !(g.fl[g_head[c]] & G_HELD)) grain_shove(g_head[c], x + .5f > t->node[k].x ? 1 : -1, -.3f, 0, 0);
    if (!roomy(x, y) || body_at[c]) return -1;
    if (t->sugar < 1 || !pay(&t->sap, timber)) return 0;
    if (veg[c] == straw) blade_cut(x, y); else if (veg[c]) leaf_off(c, 0);
    if (g_head[c] >= 0) grain_shove(g_head[c], 0, -1, 0, 0);
    if (g_head[c] >= 0) { unmake(timber, &t->sap); return -1; }
    t->sugar -= 1; rock[c] = timber; rock_shade[c] = 70 + ((x * 7 + (y >> 2) * 13) % 5) * 22 + (rnd() & 31); rock_r[c] = rock_d[c] = 0; if (x) rock_r[c - 1] = 0; if (y) rock_d[c - W] = 0; rock_damp[c] = rock_moss[c] = 0;
    own_tree[c] = ti + 1; own[c] = k; t->wood++; ground_changed(x, y); return 1;
}
/** Grows the end of a branch by one node, towards light and space, and sets buds as it goes. */
static void extend(Tree* t, int k) {
    Node* o = &t->node[k]; const float* p = t->p; float x = o->x, y = o->y;
    float gx = lit_at(x + 5, y - 2) - lit_at(x - 5, y - 2), up = o->order ? .12f : .3f, side = (rndf() - .5f) * p[K_WANDER];
    float dx = o->dx + gx * p[K_LIGHT] - o->dy * side, dy = o->dy - up * (o->order ? p[K_LIGHT] : 1) + o->dx * side + (o->order ? p[K_DROOP] * (1.2f - lit_at(x, y) * .2f) : 0);
    if (x < 14) dx += .3f; if (x > W - 14) dx -= .3f;
    float f = clampf((t->base / W - y) / p[K_HEIGHT], 0, 1); int order = o->order, left = o->left, gap = o->gap, sd = o->side; o->tip = 0;
    int m = node_new(t, k, dx, dy, order, left - 1); if (m < 0) return;
    int full = clampi(p[K_HEIGHT] / STEP_PX, 4, 60), split = order == 0 && left - 1 <= 1;
    if (order < 3 && ((order == 0 ? f > p[K_BARE] : 1) && gap >= p[K_GAP] * (order ? .7f : 1) || split)) {
        // How far a branch may go: long near the bottom for a cone, longest in the middle for a round crown.
        float cone = 1 - f * .85f, round_ = .45f + .55f * sinf(3.14f * clampf(f * 1.05f - .08f, 0, 1)), s = order ? .5f : p[K_CONE] * cone + (1 - p[K_CONE]) * round_;
        int far_ = (int)((order ? left : full * p[K_REACH]) * s * (.8f + rndf() * .4f));
        for (int q = 0; q <= split; q++) {
            float a = p[K_ANGLE] * (.8f + rndf() * .4f) * (sd ^ q ? 1 : -1), c = cosf(a), s1 = sinf(a); const Node* e = &t->node[m];
            int z = node_new(t, m, e->dx * c - e->dy * s1, e->dx * s1 + e->dy * c, order + 1, far_ < 2 ? 2 : far_); if (z >= 0) t->node[z].gap = 0;
        }
        t->node[m].gap = 0; t->node[m].side = !sd;
    }
}
/** Thickness: a branch carries what all its twigs need (the pipe model). */
static void girth(Tree* t) {
    static float sum[MAX_NODES]; for (int k = 0; k < t->n; k++) { sum[k] = 0; t->node[k].inner = 0; }
    for (int k = t->n - 1; k >= 0; k--) { Node* o = &t->node[k]; if (o->dead) continue; sum[k] += sum[k] < .3f ? .3f : .012f; o->want = clampf(sqrtf(sum[k]) * t->p[K_GIRTH], .5f, 4.4f); if (o->parent >= 0) { Node* p = &t->node[o->parent]; sum[o->parent] += sum[k]; if (o->inner + 1 > p->inner) p->inner = o->inner < 250 ? o->inner + 1 : 251; } }
}
static int thicken(int ti, int k) {
    Tree* t = &trees[ti]; Node* o = &t->node[k]; if (o->parent < 0 || o->want < .75f) return 0;
    const Node* p = &t->node[o->parent]; float bx = o->x - p->x, by = o->y - p->y, l2 = bx * bx + by * by, bd = o->want; int best = -1, e = (int)o->want + 1;
    for (int y = (int)fminf(o->y, p->y) - e; y <= (int)fmaxf(o->y, p->y) + e; y++) for (int x = (int)fminf(o->x, p->x) - e; x <= (int)fmaxf(o->x, p->x) + e; x++) {
        if (!in_world(x, y) || x < 1 || x > W - 2 || y < 1 || y >= t->base / W + 1) continue; int c = y * W + x; if (rock[c] || body_at[c]) continue;
        float ax = x + .5f - p->x, ay = y + .5f - p->y, q = clampf((ax * bx + ay * by) / l2, 0, 1), dx = ax - bx * q, dy = ay - by * q, dd = sqrtf(dx * dx + dy * dy);
        if (dd < bd && (wood_at(ti, c - 1) || wood_at(ti, c + 1) || wood_at(ti, c - W) || (y + 1 < H && wood_at(ti, c + W)))) { bd = dd; best = c; }
    }
    return best >= 0 ? lay(ti, k, best) == 1 : 0;
}
static int leaf_out(int ti, int k) {
    Tree* t = &trees[ti]; Node* o = &t->node[k]; if (o->dead || !o->made || o->inner > t->p[K_LEAF_DEEP] || o->leaves >= t->p[K_LEAF_FILL] * (1 - o->inner * .5f / t->p[K_LEAF_DEEP]) || k < 3) return 0;
    float a = rndf() * 6.283f, e = sqrtf(rndf()) * t->p[K_LEAF_SIZE]; int x = floorf(o->x + cosf(a) * e), y = floorf(o->y + sinf(a) * e * .75f); if (x < 1 || x > W - 2 || y < 1 || y > H - 2) return 0;
    int c = y * W + x; if (veg[c] || !roomy(x, y) || light[c] < .12f) return 0;
    int near_ = 0; static const int N[4] = { 1, -1, W, -W }; for (int q = 0; q < 4; q++) near_ |= wood_at(ti, c + N[q]) || (veg_tree[c + N[q]] == ti + 1 && veg[c + N[q]]);
    if (!near_ || t->sugar < .5f || !pay(&t->sap, leafy)) return 0;
    t->sugar -= .5f; veg[c] = leafy; veg_tree[c] = ti + 1; veg_node[c] = k; veg_dry[c] = 0;
    // Clumps: leaves of one twig are alike, lighter towards the top.
    veg_tone[c] = (t->kind << 5) | clampi(9 + (k * 5) % 9 + (int)((o->y - y) * 1.6f) + (int)(rnd() % 7), 0, 31); o->leaves++; t->leaves++; return 1;
}
static void roots(int ti) {
    Tree* t = &trees[ti]; float cap = 3 + t->wood * .03f + t->leaves * .02f;
    for (int k = t->nroots - 1; k >= 0; k--) {
        int c = t->roots[k], i = g_head[c];
        if (i < 0 || (g.fl[i] & G_HELD) || fabsf(g.vx[i]) + fabsf(g.vy[i]) > 40) { root_at[c] = 0; t->roots[k] = t->roots[--t->nroots]; continue; }
        float have = g.wet[i] - .06f * mat[g.mat[i]][P_PORES]; if (have <= 0 || t->sap >= cap) continue;
        float s = fminf(have * .06f, cap - t->sap); g.wet[i] -= s; t->sap += s;
    }
    if (t->nroots >= MAX_ROOTS || t->nroots > 5 + t->wood / 3 || !t->nroots || t->sugar < .2f) return;
    // Towards water and downwards, through anything loose enough.
    int c = t->roots[(rnd() & 1) ? t->nroots - 1 : rnd() % t->nroots], best = -1; float bs = -1; static const int N[7] = { W, W - 1, W + 1, -1, 1, W, W };
    for (int q = 0; q < 5; q++) { int e = c + N[q], x = e % W; if (e >= CELLS || abs(x - c % W) > 1 || root_at[e] || !resting[e]) continue; int i = g_head[e]; if (mat[g.mat[i]][P_PORES] <= 0 || mat[g.mat[i]][P_LIFE] > 0) continue; float s = grain_full(i) + rndf() * .8f + (q < 3 ? .2f : 0) - (e / W <= t->base / W + 1 ? .5f : 0); if (s > bs) { bs = s; best = e; } }
    if (best >= 0) { root_at[best] = ti + 1; t->roots[t->nroots++] = best; t->sugar -= .2f; }
}
static void tree_end(int ti) {
    Tree* t = &trees[ti]; vapour += t->sap; t->used = 0;
    for (int c = 0; c < CELLS; c++) { if (root_at[c] == ti + 1) root_at[c] = 0; if (veg_tree[c] == ti + 1) { t->leaves++; leaf_off(c, 1); } if (own_tree[c] == ti + 1) own_tree[c] = 0; }
}

/** Turns a standing tree into jointed solids. `held` says whether its roots still hold it. */
static void wake(int ti, int held) {
    Tree* t = &trees[ti]; if (t->awake) return;
    static Lump lumps[MAX_SEGS]; static struct { int up, body, node; float x, y, thick, len, x0, y0, x1, y1; int ox, oy, linked, n; } s[MAX_SEGS]; static short seg[MAX_NODES]; static float far_[MAX_NODES]; int ns = 0;
    // A few nodes to each piece, never more than fit in one lump, with their leaves.
    const float m = t->p[K_LEAF_SIZE] + 1;
    for (int k = 0; k < t->n; k++) {
        Node* o = &t->node[k]; seg[k] = -1; if (o->dead) continue;
        int p = o->parent < 0 ? -1 : seg[o->parent]; float e = fmaxf(o->inner > t->p[K_LEAF_DEEP] ? o->want : m, 1.5f), x0 = o->x - e, x1 = o->x + e, y0 = o->y - e, y1 = o->y + e;
        int join = p >= 0 && !o->cut && far_[o->parent] < 11; if (join) { float a = fminf(x0, s[p].x0), c = fmaxf(x1, s[p].x1), f = fminf(y0, s[p].y0), h = fmaxf(y1, s[p].y1); join = c - a < LN - 3 && h - f < LN - 3; if (join || ns == MAX_SEGS) { s[p].x0 = a; s[p].x1 = c; s[p].y0 = f; s[p].y1 = h; join = 1; } }
        if (join) { seg[k] = p; far_[k] = far_[o->parent] + STEP_PX; continue; }
        if (ns == MAX_SEGS) continue;
        seg[k] = ns; far_[k] = 0; const Node* q = o->parent >= 0 ? &t->node[o->parent] : o;
        s[ns].up = p; s[ns].linked = p >= 0 && !o->cut; s[ns].node = k; s[ns].x = q->x; s[ns].y = q->y; s[ns].thick = o->want; s[ns].n = 0; s[ns].body = -1;
        s[ns].x0 = fminf(x0, q->x - 1); s[ns].x1 = fmaxf(x1, q->x + 1); s[ns].y0 = fminf(y0, q->y - 1); s[ns].y1 = fmaxf(y1, q->y + 1); ns++;
    }
    for (int k = 0; k < ns; k++) { s[k].ox = floorf((s[k].x0 + s[k].x1) / 2); s[k].oy = floorf((s[k].y0 + s[k].y1) / 2); memset(&lumps[k], 0, sizeof(Lump)); }
#define IN(k, c, u, v) (u = (c) % W - s[k].ox + LN / 2, v = (c) / W - s[k].oy + LN / 2, u >= 0 && v >= 0 && u < LN && v < LN)
    int u, v;
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && rock[c]) {
        int k = seg[own[c]]; rock[c] = 0; ground_changed(c % W, c / W);
        if (k >= 0 && IN(k, c, u, v)) { lumps[k].px[v][u] = 1; lumps[k].r[v][u] = rock_r[c]; lumps[k].d[v][u] = rock_d[c]; s[k].n++; } else { chip(c % W + .5f, c / W + .5f, 0, 0, timber); own_tree[c] = 0; }
    }
    t->group = group_new();
    for (int k = 0; k < ns; k++) {
        int up = s[k].up >= 0 ? s[s[k].up].body : -1;
        if (s[k].n) s[k].body = body_new(s[k].ox, s[k].oy, 0, &lumps[k], timber, t->group); else if (s[k].linked) s[k].body = up;
        int i = s[k].body; if (i < 0 || !s[k].n) { if (i < 0) for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (lumps[k].px[y][x]) chip(s[k].ox + x - LN / 2, s[k].oy + y - LN / 2, 0, 0, timber); continue; }
        b[i].tree = ti + 1; b[i].hx = s[k].ox; b[i].hy = s[k].oy; b[i].toned = 1; b[i].rooted = held && k == 0; body_borne(i, held); // a branch grew holding its own weight: only what's extra strains it
        if (s[k].linked && up >= 0 && up != i) limb_link(up, i, s[k].x, s[k].y, s[k].thick / 3);
    }
    if (held && ns && s[0].body >= 0) limb_root(s[0].body, t->node[0].x, t->node[0].y, 1 + t->nroots * .05f, t->node[1].want / 3);
    for (int c = 0; c < CELLS; c++) {
        if (own_tree[c] == ti + 1) { int k = seg[own[c]], i = k >= 0 ? s[k].body : -1; if (i >= 0 && s[k].n && IN(k, c, u, v)) { b[i].tone[v][u] = rock_shade[c]; b[i].damp[v][u] = rock_damp[c]; b[i].moss[v][u] = rock_moss[c]; } }
        if (veg_tree[c] == ti + 1 && veg[c]) {
            int k = seg[veg_node[c]], i = k >= 0 && s[k].n ? s[k].body : -1;
            if (i >= 0 && IN(k, c, u, v)) { b[i].leaf[v][u] = 1; b[i].leaf_tone[v][u] = veg_tone[c]; b[i].leaf_dry[v][u] = veg_dry[c]; b[i].leaves++; veg[c] = 0; veg_tree[c] = 0; } else leaf_off(c, 1);
        }
    }
    for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0;
    for (int k = 0; k < ns; k++) if (s[k].body >= 0 && s[k].n) body_reweigh(s[k].body);
    for (int k = 0; k < t->n; k++) if (seg[k] >= 0) t->node[k].leaves = -1 - (s[seg[k]].n ? s[seg[k]].body : -1); // which body it's in, until it stands again
    t->awake = 1; t->still = 0; t->dirty = 0;
    solids_raster();
    if (t->hit > 0) { int i = body_pick(t->hx, t->hy, 8); if (i >= 0 && b[i].tree == ti + 1) { float w = b[i].n * mat[timber][P_DENSITY], sp = fminf(sqrtf(2 * t->hit / (w * 1.2e-6f)) * .3f, 160); body_impulse(i, t->hx, t->hy, t->hnx * w * sp, t->hny * w * sp); } }
    t->hit = 0;
}
/** Settled back exactly where it grew: it's fixed wood again, pixel for pixel. */
static int stand(int ti, const int* in, int n) {
    Tree* t = &trees[ti];
    for (int q = 0; q < n; q++) { const Body* o = &b[in[q]]; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) { int x = o->hx + u - LN / 2, y = o->hy + v - LN / 2, c = y * W + x; if (!in_world(x, y) || rock[c] || own_tree[c] != ti + 1) return 0; if (g_head[c] >= 0 && !grain_shove(g_head[c], 0, -1, 0, 0)) return 0; } }
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1) rock[c] = 0;
    t->wood = 0; for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0;
    static uint8_t kept[CELLS]; memset(kept, 0, sizeof kept);
    for (int q = 0; q < n; q++) {
        Body* o = &b[in[q]];
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) { int x = o->hx + u - LN / 2, y = o->hy + v - LN / 2, c = y * W + x; if (o->k.px[v][u]) { rock[c] = timber; rock_shade[c] = o->tone[v][u]; rock_r[c] = o->k.r[v][u]; rock_d[c] = o->k.d[v][u]; rock_damp[c] = o->damp[v][u]; rock_moss[c] = o->moss[v][u]; kept[c] = 1; t->wood++; ground_changed(x, y); } }
    }
    for (int q = 0; q < n; q++) {
        Body* o = &b[in[q]];
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->leaf[v][u]) {
            int x = o->hx + u - LN / 2, y = o->hy + v - LN / 2, c = y * W + x, k = -1; float bd = 1e9f; if (!in_world(x, y) || veg[c]) continue;
            for (int z = 1; z < t->n; z++) if (!t->node[z].dead) { float dx = t->node[z].x - x - .5f, dy = t->node[z].y - y - .5f, e = dx * dx + dy * dy; if (e < bd) { bd = e; k = z; } }
            if (k < 0) continue; veg[c] = leafy; veg_tree[c] = ti + 1; veg_node[c] = k; veg_tone[c] = o->leaf_tone[v][u]; veg_dry[c] = o->leaf_dry[v][u]; t->node[k].leaves++; t->leaves++; o->leaf[v][u] = 0; o->leaves--;
        }
        body_drop(in[q]);
    }
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && !kept[c]) own_tree[c] = 0;
    t->awake = 0; solids_raster(); return 1;
}
/** A branch has gone: what's left of the twig it came from can bud again. */
static void bury(Tree* t, int k) { // k and everything beyond it
    for (int q = k; q < t->n; q++) if (!t->node[q].dead && (q == k || (t->node[q].parent >= 0 && t->node[t->node[q].parent].dead && t->node[q].parent >= k))) { t->node[q].dead = 1; t->node[q].tip = 0; }
    int p = t->node[k].parent; if (p > 0 && !t->node[p].dead) { Node* o = &t->node[p]; if (o->kids) o->kids--; if (!o->kids) { o->tip = 1; o->left = clampi(t->node[k].left * .8f, 2, 60); } }
}
static void tidy(Tree* t) { // forget dead nodes, keeping parents before children
    static short to[MAX_NODES]; int n = 0, ti = t - trees; for (int k = 0; k < t->n; k++) { if (t->node[k].dead) { to[k] = -1; continue; } to[k] = n; Node o = t->node[k]; if (o.parent >= 0) o.parent = to[o.parent]; t->node[n++] = o; }
    if (n == t->n) return; t->n = n;
    for (int c = 0; c < CELLS; c++) { if (own_tree[c] == ti + 1) { int k = to[own[c]]; own[c] = k < 0 ? 0 : k; } if (veg_tree[c] == ti + 1 && veg[c]) { int k = to[veg_node[c]]; veg_node[c] = k < 0 ? 0 : k; if (k < 0) leaf_off(c, 1); } }
}
static void loosen(int i) { b[i].tree = 0; body_borne(i, 0); if (b[i].rooted) { b[i].rooted = 0; body_reweigh(i); } }
static void sway(int ti) {
    Tree* t = &trees[ti]; static int in[MAX_BODIES]; static uint8_t is[MAX_BODIES]; int n = 0, ground = 0, base = -1;
    for (int k = 0; k < t->n && base < 0; k++) if (!t->node[k].dead && t->node[k].leaves < 0) base = -t->node[k].leaves - 1;
    if (base >= 0 && base < MAX_BODIES && b[base].used && b[base].tree == ti + 1) n = limbs(base, in, &ground); else n = 0;
    memset(is, 0, sizeof is); if (ground) for (int q = 0; q < n; q++) is[in[q]] = 1;
    int lost = 0; for (int i = 0; i < body_top; i++) if (b[i].used && b[i].tree == ti + 1 && !is[i]) { loosen(i); lost = 1; }
    if (!ground) { for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0; tree_end(ti); return; }
    if (lost) for (int k = 1; k < t->n; k++) { int i = -t->node[k].leaves - 1; if (!t->node[k].dead && (i < 0 || i >= MAX_BODIES || !is[i])) bury(t, k); }
    int home = 1; for (int q = 0; q < n && home; q++) { const Body* o = &b[in[q]]; home = !o->held && fabsf(o->ox - o->hx) < .45f && fabsf(o->oy - o->hy) < .45f && fabsf(o->s) < .035f && o->c > 0 && fabsf(o->vx) + fabsf(o->vy) < 6; }
    // Springs do the last of the way back slowly: don't let it doze off just before it's there.
    for (int q = 0; q < n && !home; q++) { const Body* o = &b[in[q]]; if (!o->held && fabsf(o->ox - o->hx) < 2 && fabsf(o->oy - o->hy) < 2) body_borne(in[q], 1); }
    t->still = home ? t->still + 1 : 0;
    if (t->still > 4 && stand(ti, in, n)) tidy(t);
}
static void grow(int ti) {
    Tree* t = &trees[ti]; const float dt = EVERY * DT; t->age += dt;
    roots(ti);
    if (t->age > 30 && t->wood < 3) { tree_end(ti); return; } // it never found room
    // Dug out or washed out: nothing holds it up any more.
    int under = t->base + W, held = under >= CELLS || rock[under] || g_head[under] >= 0, need = 1 + t->wood / 28;
    if (!held || t->nroots < (need > 14 ? 14 : need)) { wake(ti, 0); return; }
    if (t->dirty || t->hit > 0) { wake(ti, 1); return; }
    float breath = fminf(t->sap, t->leaves * .00012f * dt); t->sap -= breath; vapour += breath;
    int fed = t->sap > .2f; if (fed) t->sugar = fminf(t->sugar + (t->lit * .05f + .25f) * dt, 30);
    // Unfinished wood first, then new growth, thicker branches and leaves.
    if (!(rnd() & 3)) girth(t);
    int todo = 1 + (t->sugar > 6) + (t->sugar > 14) + (t->sugar > 22);
    for (int k = 1; k < t->n && todo > 0; k++) if (!t->node[k].made && !t->node[k].dead && t->node[t->node[k].parent].made) {
        int c[16], n = spine(t, k, c), all = 1;
        for (int q = 0; q < n; q++) if (!wood_at(ti, c[q])) { int r = in_world(c[q] % W, c[q] / W) ? lay(ti, k, c[q]) : -1; todo--; all = 0; if (r < 0) { Node* o = &t->node[k]; o->dead = 1; o->tip = 0; if (t->node[o->parent].kids) t->node[o->parent].kids--; } break; }
        if (all) t->node[k].made = 1;
    }
    for (int q = 0; q < 8 && todo > 0; q++) {
        int k = rnd() % t->n; Node* o = &t->node[k];
        if (o->dead) continue;
        if (thicken(ti, k)) todo--;
    }
    int tips = 0; for (int k = 1; k < t->n; k++) tips += t->node[k].tip && !t->node[k].dead;
    for (int again = 0; todo > 0 && t->sugar > 3 && again < 1 + tips / 8; again++) {
        if (rnd() & 1) continue;
        int best = -1; float bs = 0;
        for (int k = 1; k < t->n; k++) { Node* o = &t->node[k]; if (!o->tip || !o->made || o->dead || o->left <= 1) continue; float l = lit_at(o->x, o->y); if (l < .1f && o->order) { if (!(rnd() & 31)) o->tip = 0; continue; } float s = l * (o->order ? 1 : t->p[K_LEAD]) * rndf(); if (s > bs) { bs = s; best = k; } }
        if (best >= 0) extend(t, best);
    }
    for (int q = 0, made = 0; q < 24 && made < 1 + (t->sugar > 10) * 2; q++) made += leaf_out(ti, rnd() % t->n);
}

/** For the hand: wakes the tree at a point. Returns 1 if there's one. */
int tree_take(float x, float y) {
    int best = 0; float bd = 5;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { int X = (int)x + i, Y = (int)y + j, c = Y * W + X; if (!in_world(X, Y)) continue; int t = own_tree[c] && rock[c] ? own_tree[c] : veg[c] ? veg_tree[c] : 0; float e = i * i + j * j; if (t && e < bd) { bd = e; best = t; } }
    if (!best) return 0; wake(best - 1, 1); return 1;
}
int tree_near(float x, float y) { int X = x, Y = y; return in_world(X, Y) && (veg_tree[Y * W + X] || (own_tree[Y * W + X] && rock[Y * W + X])); }
void tree_knock(int c, float x, float y, float nx, float ny, float e) { if (!own_tree[c]) return; Tree* t = &trees[own_tree[c] - 1]; if (t->used && !t->awake && e > t->hit) { t->hit = e; t->hx = x; t->hy = y; t->hnx = nx; t->hny = ny; } }
/** A pixel of fixed wood is about to be taken away. */
void tree_cut(int c) {
    if (!own_tree[c] || !rock[c]) return; Tree* t = &trees[own_tree[c] - 1]; int k = own[c], s[16]; own_tree[c] = 0; t->wood--;
    for (int q = 1; q < t->n; q++) if (abs((int)t->node[q].x - c % W) < 6 && abs((int)t->node[q].y - c / W) < 6 && !t->node[q].dead) { int n = spine(t, q, s); for (int z = 0; z < n; z++) if (s[z] == c) { t->node[q].cut = 1; t->dirty = 1; } }
    (void)k;
}
/** Loose plants in reach of the hand come along with a handful. */
void plants_pick(float x, float y, float r) { for (int i = nblades - 1; i >= 0; i--) for (int k = 0; k < blades[i].h; k++) { float dx = blade_x(&blades[i], k) + .5f - x, dy = blades[i].y - k + .5f - y; if (dx * dx + dy * dy < r * r) { blade_shorten(&blades[i], k, 0, 0); break; } } }
void plants_remove(float x, float y, float r, int most) {
    for (int i = nblades - 1; i >= 0 && most > 0; i--) if (fabsf(blades[i].x - x) < r + 4) { Blade* l = &blades[i]; int k = l->h - 1; if (k < 0) { float dx = l->x + .5f - x, dy = l->y - y; if (dx * dx + dy * dy < r * r) { removed[water] += l->sap; l->sap = 0; blade_end(i); } continue; } int bx = blade_x(l, k), by = l->y - k; if ((bx - x) * (bx - x) + (by - y) * (by - y) < r * r && in_world(bx, by)) { veg[by * W + bx] = 0; l->h--; l->next = 6; removed[straw]++; most--; } }
    for (int q = 0; q < most * 3; q++) { float a = rndf() * 6.283f, e = sqrtf(rndf()) * r; int X = floorf(x + cosf(a) * e), Y = floorf(y + sinf(a) * e); if (!in_world(X, Y)) continue; int c = Y * W + X; if (veg[c] && veg_tree[c]) { Tree* t = &trees[veg_tree[c] - 1]; if (t->node[veg_node[c]].leaves > 0) t->node[veg_node[c]].leaves--; t->leaves--; veg[c] = 0; veg_tree[c] = 0; removed[leafy]++; } }
}

/** Leaves on a solid piece that lose their hold. */
void leaves_drop(int i, int all) {
    Body* o = &b[i]; if (!o->leaves) return; float sp = fabsf(o->vx) + fabsf(o->vy);
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->leaf[v][u]) {
        if (!all && !o->tree) o->leaf_dry[v][u] = clampi(o->leaf_dry[v][u] + (int)(rnd() % 5), 0, 255);
        if (!all && o->leaf_dry[v][u] < 255 && !(sp > 120 && rndf() < sp * .00006f * (1 + o->leaf_dry[v][u] / 40.f))) continue;
        float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2, c = o->shown ? o->dc : o->c, s = o->shown ? o->ds : o->s, x = (o->shown ? o->dx : o->ox) + lx * c - ly * s, y = (o->shown ? o->dy : o->oy) + lx * s + ly * c;
        o->leaf[v][u] = 0; o->leaves--; fall(floorf(x), floorf(y), leafy, o->leaf_tone[v][u], o->leaf_dry[v][u] / 255.f, clampf(o->vx * .5f, -80, 80), clampf(o->vy * .5f, -80, 80));
    }
}

/** Leaves on trees: feeding them, withering, and falling when they're done. */
static void foliage(void) {
    for (int i = 0; i < MAX_TREES; i++) trees[i].lit = 0;
    for (int c = 0; c < CELLS; c++) if (veg[c] && veg_tree[c]) {
        Tree* t = &trees[veg_tree[c] - 1]; t->lit += light[c]; int d0 = veg_dry[c];
        int bad = t->sap < .1f || light[c] < .05f || rock[c] || resting[c];
        const Node* o = &t->node[veg_node[c]];
        if (d0 > 110) d0 += 2; else if (o->inner > t->p[K_LEAF_DEEP] + 1 && (rnd() & 31) == 0) d0 = 111; else if (bad) d0 += rnd() & 3; else if (d0) d0--; else if (rndf() < .0002f) d0 = 111; // old age
        if (d0 >= 255) { veg_dry[c] = 255; leaf_off(c, 1); } else veg_dry[c] = d0;
    }
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].leaves) leaves_drop(i, 0);
}
/** Seeds wait for damp soil and light; what has fallen rots where it's damp. */
static void litter(void) {
    const float dt = 2 * EVERY * DT;
    for (int i = g.n - 1; i >= 0; i--) {
        int m = g.mat[i]; if (m != leafy && m != straw && m != grass_seed && m != tree_seed) continue;
        if (g.fl[i] & (G_HELD | G_AWAKE)) continue;
        int c = g.cell[i], x = c % W, y = c / W, j = y + 1 < H ? g_head[c + W] : -1; float full = j >= 0 ? grain_full(j) : 0, wet = liquid_touch(x + .5f, y + .5f);
        if ((m == grass_seed || m == tree_seed) && g.spare[i] < 1.5f) {
            int good = j >= 0 && g.mat[j] == soil && resting[c + W] && full > .15f && wet < .2f && (y == 0 || (!resting[c - W] && !rock[c - W])) && light[c] > .2f;
            if (good) g.spare[i] += dt / (m == tree_seed ? 5 : 3);
            if (!good || g.spare[i] < 1) continue;
            // It opens: the seed's own matter is the first the plant has.
            float w = mat[m][P_DENSITY] * WATERY; int tone = g.shade[i]; float held = g.wet[i], fine = g.silt[i]; grain_drop(i);
            if (m == grass_seed ? blade_new(x, y, w + held) : tree_new(x, y, w + held + 1.2f)) { removed[m]++; poured[water] += w; carbon += mat[m][P_DENSITY] - w; if (m == tree_seed) { float take = 1.2f, got = 0; for (int e = 0; e < 60 && got < take; e++) { int z = g_head[clampi(y + 1 + e / 7, 0, H - 1) * W + clampi(x + e % 7 - 3, 0, W - 1)]; if (z >= 0) { float q = fminf(g.wet[z], take - got); g.wet[z] -= q; got += q; } } for (int e = 0; e < MAX_TREES; e++) if (trees[e].used && trees[e].base == c) trees[e].sap -= take - got; } if (fine > 0) { int z = g_head[c + W]; if (z >= 0) g.silt[z] += fine; else carbon += 0; } }
            else { int z = grain_new(x + .5f, y + .5f, m); if (z >= 0) { g.shade[z] = tone; g.wet[z] = held; g.silt[z] = fine; g.spare[z] = 1.5f; } }
            continue;
        }
        float damp = fmaxf(grain_full(i), wet); if (g.spare[i] < 1) { g.spare[i] = fminf(g.spare[i] + dt / 25, 1); continue; }
        if (damp < .12f) continue;
        if ((g.spare[i] += dt * damp / 14) < 2) continue;
        // Gone: its water and carbon go back, and a little stays as soil.
        const float s = .1f; if (j < 0) { g.spare[i] = 1.9f; continue; }
        float w = mat[m][P_DENSITY] * WATERY; removed[m]++; poured[water] += w; vapour += w + g.wet[i]; carbon += mat[m][P_DENSITY] - w - s * mat[soil][P_DENSITY]; poured[soil] += s;
        float fine = g.silt[i] + s + g.silt[j]; g.silt[j] = 0; grain_drop(i); j = g_head[c + W];
        if (fine >= 1 && bare(c)) { int z = grain_new(x + .5f, y + .5f, soil); if (z >= 0) fine -= 1; }
        g.silt[j] += fine;
    }
}

/** Moss: a film that takes hold on wood and stone where it stays damp, and spreads from there. */
static void moss_at(float* m, float damp, float beside, int surface) {
    if (!surface && beside < .6f) damp = 0;
    if (damp > .3f) { if (*m <= 0) { if (rndf() < .0006f + (beside > .35f ? .03f : 0)) *m = .06f; } else *m += (surface ? 1 - *m : .5f - *m) * .02f; }
    else if (*m > 0) { *m -= .0025f; if (*m < 0) *m = 0; }
}
static float soaked(int x, int y) { float s = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (in_world(x + i, y + j)) { int q = g_head[(y + j) * W + x + i]; if (q >= 0) s = fmaxf(s, grain_full(q)); } return s; }
static void moss(void) {
    if (!mossy) return;
    for (int y = 1; y < H - 1; y++) for (int x = 1; x < W - 1; x++) {
        int c = y * W + x; if (!rock[c]) continue; int s = bare(c - 1) || bare(c + 1) || bare(c - W) || bare(c + W); if (!s && rock_moss[c] <= 0 && rock_moss[c - W] < .6f) continue;
        if (light[c] < .03f && rock_moss[c] <= 0) continue;
        moss_at(&rock_moss[c], fmaxf(rock_damp[c], s ? soaked(x, y) : rock_moss[c - W]), fmaxf(fmaxf(rock_moss[c - 1], rock_moss[c + 1]), fmaxf(rock_moss[c - W], rock_moss[c + W])), s);
    }
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].held) {
        Body* o = &b[i];
        for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) if (o->k.px[v][u]) {
            int s = !o->k.px[v][u - 1] || !o->k.px[v][u + 1] || !o->k.px[v - 1][u] || !o->k.px[v + 1][u]; float near_ = fmaxf(fmaxf(o->moss[v][u - 1], o->moss[v][u + 1]), fmaxf(o->moss[v - 1][u], o->moss[v + 1][u]));
            if (!s && near_ < .6f && o->moss[v][u] <= 0) continue;
            float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; int x = floorf(o->ox + lx * o->c - ly * o->s), y = floorf(o->oy + lx * o->s + ly * o->c); if (!in_world(x, y)) continue;
            moss_at(&o->moss[v][u], fmaxf(o->damp[v][u], s ? soaked(x, y) : near_), near_, s);
        }
    }
}

void plants_step(void) {
    tick++;
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && (tick + i) % EVERY == 0) { if (trees[i].awake) sway(i); else grow(i); }
    switch (tick % (2 * EVERY)) { case 1: shine(); break; case 4: grass(); break; case 9: foliage(); break; case 12: litter(); break; }
    if (tick % 32 == 15) moss();
}
/** Matter held by plants, for the books. */
double plants_hold(int m) {
    double t = 0;
    if (m == water) { for (int i = 0; i < nblades; i++) t += blades[i].sap; for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) t += trees[i].sap; }
    if (m == leafy || m == straw) for (int c = 0; c < CELLS; c++) t += veg[c] == m;
    if (m == leafy) for (int i = 0; i < body_top; i++) if (b[i].used) t += b[i].leaves;
    return t;
}
EXPORT double carbon_left(void) { return carbon; }
/** For tests: 0 blades, 1 trees, 2 leaves on trees, 3 standing wood, 4 trees that are moving, 5 roots, 6 height of the tallest, 7 mossy pixels. */
EXPORT int plant_stat(int k) {
    int n = 0; if (k == 0) return nblades;
    if (k == 7) { for (int c = 0; c < CELLS; c++) n += rock_moss[c] > .3f; for (int i = 0; i < body_top; i++) if (b[i].used) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) n += b[i].k.px[v][u] && b[i].moss[v][u] > .3f; return n; }
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) { const Tree* t = &trees[i]; if (k == 6) { for (int q = 0; q < t->n; q++) if (!t->node[q].dead && t->node[q].made) n = clampi(t->base / W - t->node[q].y, n, H); } else n += k == 1 ? 1 : k == 2 ? t->leaves : k == 3 ? t->wood : k == 4 ? t->awake : t->nroots; }
    return n;
}
EXPORT int tree_x(int i) { return i < MAX_TREES && trees[i].used ? trees[i].base % W : -1; }
/** For worlds: a tree of some kind from the start, still to grow. */
EXPORT int place_tree(int x, int y) { return tree_new(x, y, 0); }
