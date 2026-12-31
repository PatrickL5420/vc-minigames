// Living things. A plant is matter like any other: it's made from water its roots draw out of
// the soil and carbon from the air, one pixel at a time, and gives both back when it rots.
//
// A standing tree is fixed wood on the pixel grid. Pull it, knock it or dig it out and it wakes
// into jointed solids that bend, strain and snap; if it settles back where it was, it's the same
// pixels again. Grass is single blades. Moss is a living film, like the film of water in damp.c.
//
// Trees grow by the self-organising model of Palubicki, Horel, Longay, Runions, Lane, Mech and
// Prusinkiewicz (2009): every bud competes for light, the light a branch gathers decides how much
// it may grow, shaded branches are shed, and thickness follows from the twigs it feeds. Nothing
// says what shape a tree should be. Kinds of tree are only numbers, sent from life/index.ts.
#include "zen.h"
#include <stdlib.h>
enum { EVERY = 8, MAX_TREES = 40, MAX_NODES = 5000, MAX_ROOTS = 900, MAX_BLADES = 3000, MAX_KINDS = 16, MAX_SEGS = 420, MAX_WOODY = 420 };
enum { K_HEIGHT, K_LEAD, K_LEAD_OLD, K_VIGOUR, K_ANGLE, K_ANGLE_2, K_LIGHT, K_WANDER, K_UP, K_UP_1, K_UP_2, K_SHADE, K_CONE, K_BARE, K_SHED, K_PAIRS, K_SHOOT, K_LEAF_SIZE, K_LEAF_FILL, K_LEAF_DEEP, K_TWIG, K_PIPE, K_BACK, K_FALL, K_SUN, K_LEAN, K_R, K_G, K_B, K_R2, K_G2, K_B2,
    K_DECID, K_FLOWER, K_CROWD, K_BLOOM, K_KEEPS, K_RIPEN, K_HANG, K_FALLS, K_BEES, K_SELF, K_SEX, K_FRUITS, K_BIRDS, K_FR, K_FR2 = K_FR + 3, K_GR = K_FR2 + 3, K_RI = K_GR + 3, K_TU = K_RI + 3, K_HALF = K_TU + 3, K_GRIT, K_KIN, K_ROTS, K_SPLITS, K_ALONG, K_ROUND, K_APART, K_DEEP, K_FLAKES, K_SKIN, K_SKIN2 = K_SKIN + 3, K_COUNT = K_SKIN2 + 3 }; // flowers and fruit: see TreeKind in life/index.ts
enum { OF_LEAF, OF_BLOOM, OF_FRUIT }; // what a pixel in a crown is
/* Its tone: 5 bits of shade, 3 of kind, 4 of how far on it is, 2 of what it is, one for a male flower and one for a flower
 * that has been pollinated (on a seed: one with a wing; on a hanging cone: still full). */
enum { T_ON = 8, T_WHAT = 12, T_MALE = 1 << 14, T_SET = 1 << 15 };
#define GIRTH(o) (uint8_t)clampf(fmaxf((o).want, .5f) * 32, 1, 255)
#define ON(t) ((t) >> T_ON & 15)
#define WHAT(t) ((t) >> T_WHAT & 3)
#define KIND(t) (((t) >> 5 & 7) | ((t) >> 13 & 0x38)) // bits 5 to 7, and 16 to 18
#define WILD(t) (((t) >> 6 & 31) | ((t) >> 11 & 96)) // for small plants: bits 6 to 10, 16 and 17; what's between is their tint
#define OF_WILD(k) (((k) & 31) << 6 | ((k) & 96) << 11)
#define OF_KIND(k) (((k) & 7) << 5 | ((k) & 0x38) << 13)
enum { ITS_OWN = 0x700ff, NO_MARKS = 0x73fff }; // its kind and shade; and everything but T_MALE and T_SET
enum { WHOLE, BOTH_SEXES, SEPARATE, TWO_TYPES }; // K_SEX: whole flowers; male and female ones on each tree; on separate trees; whole, in two types of tree that suit each other
#define STEP_PX 2.f
#define U (STEP_PX / 2.5f) // the distances below were found with steps of 2.5 pixels
enum { SW = W / 2, SH = H / 2, SD = 52, SHADOW = 5 }; // the grid of shade: one box to each node's length

int timber, leafy, straw, wild_seed, tree_seed, mossy, petal, mushroom, frond;
uint32_t veg_tone[CELLS]; uint8_t veg[CELLS], veg_dry[CELLS], root_at[CELLS], own_tree[CELLS];
static uint8_t veg_tree[CELLS];
static uint16_t veg_node[CELLS], own[CELLS];
float rock_moss[CELLS];
double carbon;                 // in the air, px of water by mass
static float light[CELLS]; static int shone; static void ways(void);
static float kinds[MAX_KINDS][K_COUNT]; static int nkinds, tick;
// Wild plants: kinds are only numbers too, in the order of `wildNumbers` in life/index.ts. The first is the turf.
enum { F_HABIT, F_LEAVES, F_LONG, F_WIDE, F_BOW, F_STEMS, F_TALL, F_OUT, F_CAULINE, F_CAULINE_LONG, F_TIP, F_SIDE, F_GAP, F_STALK, F_SPREAD, F_SIZE, F_SHAPE, F_HEADS, F_CLIMBS, F_LIGHT, F_DAMP, F_RICH, F_GROUND, F_FROM, F_TO, F_ROOM, F_LIFE, F_FIRST, F_LEAF, F_PETAL = F_LEAF + 3, F_MIDDLE = F_PETAL + 3, F_SEED = F_MIDDLE + 3, F_FALLS, F_SELF, F_WIND, F_ONCE, F_RUNS, F_FIXES, F_SALT, F_HOME, F_COUNT };
enum { TURF, CLUMP, FROND, CREEP, PAD, RIBBON, MAX_WILD = 96 }; // the habits
enum { ROUND, CUP, BELL, CLUB }; // the shapes of a head
enum { LEAFY, PETALS, HEART, SEEDY }; // what a pixel of one is. Its tone is that, its kind and one of 16 shades
static int cut_tree, tip_tree, ntip;
static struct { int tree, node; } wire_ = { -1, 0 }; void wire_drop(void);
static float wild[MAX_WILD][F_COUNT]; static int nwild;
EXPORT void set_wild(int k, int p, float v) { if (k >= 0 && k < MAX_WILD && p >= 0 && p < F_COUNT) { wild[k][p] = v; if (k >= nwild) nwild = k + 1; } }
double abroad; // matter that has come in from the country round about, less what it started with

enum { SEEDS = 96 }; static float bank[SEEDS][K_COUNT]; static int bank_kind[SEEDS], bank_at; static const float* heir; // what seeds that have fallen took after their parents
typedef struct {
    float x, y, z, dx, dy, dz, want;    // (z is depth: a tree grows in three dimensions, and you see it from the front) where it is, which way it grew, and its thickness
    float q, qm, ql, lb, v, vl;         // light: all of it, from the stem beyond, from side branches, from its own side bud; what it's given to grow with
    float fx, fy;                       // where the main branch it's on leaves the trunk
    short parent, main, leaves, inner, size; // inner: how many nodes to its furthest twig
    float path; uint8_t knock; // how far its water has come from the ground, and how much it's been knocking against another tree
    uint8_t order, dead, cut, made, kids, used, age, fine, wake, blunt; float set, wired; uint8_t jin; float ang, spin, lean, bx, by, bear, firm, hx, hy; float turn; // which way round its stem its side bud faces
} Node;
/* Pruning, as bonsai growers use it. The tip of a shoot holds back the buds behind it; cut it off and
 * at least two of them open instead. `wake` counts the seasons a bud stays woken, `blunt` marks a cut
 * end, which can't grow on itself, and `fine` is how often this part has been cut back: each time,
 * its new shoots come shorter, with smaller leaves closer together. New wood starts thin and old
 * wood stays thick, so cutting back is also what gives a branch its taper. */
typedef struct { float x, y, dx, dy, goal, slant, r, stout; short parent, inner; uint8_t kids, deep, stop; } Root; // goal: how deep it likes to run; slant: which way it goes down
typedef struct {
    int used, kind, awake, n, group, base, nroots, still, dirty, wood, leaves;
    float p[K_COUNT], food, sugar, sap, lit, age, rest; float shock, bald, ripe, swing; int cutx[6], ncut; float bent, stuck, seed; int seasons, shed, eased, hurt; // hurt: seasons left in which it makes up for what it lost
    float crowd, over, starve, dying, rested; int tended; float clock, purse, dust; int sex, bloomed, nmale, nopen, nfruit, grown; float mate[K_COUNT]; // its own time of year, from 0 to 1, starting as it flowers; what it has saved to flower with; pollen on the wind; and who fathered its last seed
    float hx, hy, hnx, hny, hit;   // a knock it hasn't felt yet
    int roots[MAX_ROOTS], nwoody; Root woody[MAX_WOODY];
    Node node[MAX_NODES];
} Tree;
static void die(int ti, float dt); static int branch_off(int ti, int k); static int in_leaf(const Tree* t), let_fall(const Tree* t, int c, int tone, int sound); static void flower(int ti, float dt), crown_gone(Tree* t, int c);
static Tree trees[MAX_TREES]; static double food_dead; static float dead_bulk = 1; // food in what's dead, and how much of that there is
typedef struct { short x, y; uint8_t h, goal, tone; signed char lean; float sap, dry, next, food; } Blade;
static Blade blades[MAX_BLADES]; static int nblades, nfl;

EXPORT void set_kind(int k, int p, float v) { if (k >= 0 && k < MAX_KINDS && p >= 0 && p < K_COUNT) { kinds[k][p] = v; if (k >= nkinds) nkinds = k + 1; } }
/** How a kind looks from far off (far.c). */
void kind_look(int k, FarKind* to) { const float* p = kinds[k]; to->height = p[K_HEIGHT]; to->half = p[K_HALF]; to->decid = p[K_DECID] > 0; to->showy = p[K_FLOWER] >= .3f; to->bloom = p[K_BLOOM]; to->shape = !to->decid ? 2 : p[K_CONE] > .4f ? 1 : 0; to->wide = to->shape == 1 ? .24f : .32f; for (int q = 0; q < 3; q++) { to->leaf[q] = p[K_R + q] * .86f; to->light[q] = p[K_R2 + q]; to->turns[q] = p[K_TU + q]; to->petal[q] = p[K_FR + q]; } }
enum { MOST_OPEN = 96 }; static int open_[MOST_OPEN], nopen, seen_open, ripe_[MOST_OPEN], nripe, seen_ripe; // some of the flowers that are open, and of the fruit that's ripe, for whoever comes to look
static int small[MOST_OPEN], nsmall, seen_small, sown, come_up; enum { S_BLOWS = 1 << 14, S_FLOATS = 1 << 15 }; // the same for small plants: CELLS + 48 x which plant + which part. A seed's own marks: whether it's on a plume, and whether it floats
static uint8_t lies[W]; // where a seed is waiting
static void plants_wet_clear(void);
void plants_clear(void) {
    memset(trees, 0, sizeof trees); food_dead = 0; visitors_clear(); nopen = nripe = 0; nsmall = sown = come_up = 0; wire_.tree = -1; cut_tree = tip_tree = -1; ntip = 0; nblades = nfl = 0; plants_wet_clear(); tick = 0; carbon = 40000; abroad = 0; memset(lies, 0, sizeof lies);
    memset(veg, 0, sizeof veg); memset(veg_tree, 0, sizeof veg_tree); memset(root_at, 0, sizeof root_at); memset(root_show, 0, sizeof root_show); memset(own_tree, 0, sizeof own_tree); memset(rock_moss, 0, sizeof rock_moss);
    for (int c = 0; c < CELLS; c++) light[c] = 1; ways(); shone = 0;
}

/* Growing and rotting: matter changing form. A quarter of a plant's weight is water. */
#define WATERY .25f
static int pay(float* sap, int m) {
    float w = mat[m][P_DENSITY] * WATERY, k = mat[m][P_DENSITY] - w; if (*sap < w || carbon < k) return 0;
    *sap -= w; carbon -= k; removed[water] += w; poured[m]++; return 1;
}
static void unmake(int m, float* sap) { float w = mat[m][P_DENSITY] * WATERY; removed[m]++; poured[water] += w; if (sap) *sap += w; else vapour += w; carbon += mat[m][P_DENSITY] - w; }

/* Food goes round: from the ground into plants, from what they shed into the pool of dead matter, and back to the ground wherever that
 * rots. What a plant holds goes by its size, so whatever it loses takes its food along. Nothing is made or lost but what comes with
 * poured soil and clover, and goes with what you take away. */
static void feed(float* has, float needs, int cell) { // from the ground at a pixel
    if (*has > needs) { food_dead += *has - needs; *has = needs; return; }
    const int i = cell < CELLS ? g_head[cell] : -1; if (i < 0 || g.rich[i] <= 0) return; const float t = fminf(g.rich[i] * .02f, needs - *has); g.rich[i] -= t; *has += t;
}
static inline int bare(int c) { return !rock[c] && !body_at[c] && g_head[c] < 0; }
/** Fallen leaves, straw and twigs lie among the grass and don't stop it growing. */
static inline int litter_at(int c) { int i = g_head[c]; if (i < 0) return 0; int m = g.mat[i]; return m == leafy || m == straw || m == timber || m == petal || m == mushroom || m == frond; }
static int grassy(int x, int y) { if (!in_world(x, y)) return 0; int c = y * W + x; return !rock[c] && !body_at[c] && (g_head[c] < 0 || litter_at(c)) && liquid_touch(x + .5f, y + .5f) < .15f; }
static inline int firm(int c) { return resting[c] && !litter_at(c); }
/** Somewhere a plant can put a new pixel. */
static int roomy(int x, int y) { if (!in_world(x, y)) return 0; int c = y * W + x; return bare(c) && liquid_touch(x + .5f, y + .5f) < .15f; }
static inline float lit_at(float x, float y) { return light[clampi(y, 0, H - 1) * W + clampi(x, 0, W - 1)]; }
/** A pixel of a plant that has come loose: a grain, looking just as it did. */
static void fall(int x, int y, int m, int tone, float dry, float vx, float vy) {
    int i = in_world(x, y) && bare(y * W + x) ? grain_new(x + .5f, y + .5f, m) : -1;
    if (i < 0) { chip(clampf(x + .5f, 0, W - 1), clampf(y + .5f, 0, H - 1), vx, vy, m); chip_look(tone, dry); return; }
    g.shade[i] = tone; g.spare[i] = dry; g.vx[i] = vx; g.vy[i] = vy;
}
uint32_t plant_shade(int m, int tone, float dry) {
    if (m == petal || m == frond) { // the colours of its kind
        const int what = tone >> 4 & 3; const float *w_ = wild[WILD(tone)], *f = &w_[what == PETALS ? F_PETAL : what == HEART ? F_MIDDLE : F_LEAF]; static const float ripe[3] = { 158, 124, 80 }; const float tint = what == PETALS && tone >> 11 ? (tone >> 11 & 15) - 8 : 0, by[3] = { tint * 2.6f, tint * 1.2f, tint * -3 }; float a = clampf(dry, 0, 1), rot = clampf(dry - 1, 0, 1), v = .86f + (tone & 15) / 15.f * .26f; uint32_t out = 0xff000000u;
        for (int q = 0; q < 3; q++) { const float own_ = what == SEEDY ? f[q] * .3f + ripe[q] * .7f : clampf(f[q] + by[q], 0, 255); float c = own_ + (mat[m][P_DRY_R + q] - own_) * a * .7f; c += (mat[soil][P_R + q] - c) * rot; out |= (uint32_t)clampf(c * v, 0, 255) << (8 * q); }
        return out;
    }
    if (m == tree_seed && WHAT(tone) != OF_FRUIT) return 0; // one you've planted: any seed
    // A kind of tree has two colours of leaf and of blossom: one for where it's lit. Everything changes colour as it goes on.
    const int crown_ = m == leafy || m == tree_seed, what = crown_ ? WHAT(tone) : 0; const float* k0 = crown_ ? kinds[KIND(tone) % (nkinds ? nkinds : 1)] : 0; const float* k = k0 ? k0 + K_R : &mat[m][P_R]; const float* e = &mat[m][P_DRY_R]; const float sun = k0 ? clampf(((tone & 31) - 14) / 14.f, 0, 1) : 0, on = ON(tone) / 15.f;
    float v = !k0 ? 1 + ((tone & 31) / 31.f - .5f) * mat[m][P_VARY] : what == OF_FRUIT ? .8f + (tone & 31) / 31.f * .4f : what == OF_BLOOM ? .62f + (tone & 31) / 31.f * .5f : .42f + (tone & 31) / 31.f * .78f, a = clampf(dry, 0, 1), rot = clampf(dry - 1, 0, 1); uint32_t out = 0xff000000u;
    for (int q = 0; q < 3; q++) {
        float c = k[q] + (k0 ? k[q + 3] - k[q] : 0) * sun;
        if (what == OF_BLOOM) { const float to = tone & T_MALE ? k0[K_FR2 + q] : k0[K_FR + q] + (k0[K_SEX] == BOTH_SEXES || k0[K_SEX] == SEPARATE ? 0 : k0[K_FR2 + q] - k0[K_FR + q]) * sun; c += (to - c) * clampf(on * 2, 0, 1); }
        else if (what == OF_FRUIT) c = k0[K_GR + q] + (k0[K_RI + q] - k0[K_GR + q]) * on * on;
        else if (k0 && on > 0) c += (k0[K_TU + q] - c) * on;
        c += (e[q] - c) * a * (what == OF_BLOOM ? .6f : 1); c += (mat[soil][P_R + q] - c) * rot; out |= (uint32_t)clampf(c * v, 0, 255) << (8 * q);
    }
    return out;
}

// ---- Light: what a pixel gets over a whole day, not at the moment, so nothing swings about after the sun. It comes from
// seven directions, each with its share of the day, less what's in the way. One of them is brought up to date at a time.
enum { WAYS = 7 }; static float way_x[WAYS], way_y[WAYS], way_w[WAYS], open_x, open_y;
static void ways(void) { float a[WAYS]; for (int k = 0; k < WAYS; k++) { a[k] = (k - WAYS / 2) * .42f; way_x[k] = sinf(a[k]); way_y[k] = cosf(a[k]); } sun_day(WAYS, a, way_w); open_x = open_y = 0; for (int k = 0; k < WAYS; k++) { open_x += way_w[k] * way_x[k]; open_y += way_w[k] * way_y[k]; } const float l = hypotf(open_x, open_y); open_x /= l; open_y /= l; }
static void shine(void) {
    enum { AIR, SOLID, LITTER, STEM, LEAVES }; static const float P[] = { 1, 0, .8f, .985f, .982f }; // light passes in front of a crown and behind it too
    static uint8_t what[CELLS]; static float one[CELLS], sum[CELLS];
    for (int c = 0; c < CELLS; c++) what[c] = rock[c] ? own_tree[c] ? STEM : SOLID : resting[c] ? litter_at(c) || g.mat[g_head[c]] == wild_seed || g.mat[g_head[c]] == tree_seed ? LITTER : SOLID : body_at[c] ? b[body_at[c] - 1].tree ? STEM : SOLID : veg_tree[c] && veg[c] ? LEAVES : AIR;
    light_sweep(way_x[shone], -way_y[shone], what, P, 5, one); const float w = way_w[shone]; if (!shone) memset(sum, 0, sizeof sum);
    for (int c = 0; c < CELLS; c++) sum[c] += one[c] * w;
    if (++shone == WAYS) { shone = 0; for (int c = 0; c < CELLS; c++) light[c] = sky_[c] && what[c] != SOLID ? sum[c] + (1 - sum[c]) * .3f : sum[c]; } // under an arch it's lit by the sky you see behind it, too. How much is judged
}

/** How fast leaves give off water: by how much more the air around them could hold (Dalton again). */
static inline float thirst(int c) { return clampf((dries(c) - air_damp(c)) * 2, 0, 2) * air_room(c); }
// ---- Grass.
static int stale; // whether the picture of small plants needs painting again
static inline int blade_x(const Blade* l, int k) { return l->x + (int)roundf(l->lean * k * k / 90.f); }
static void blade_shorten(Blade* l, int h, float vx, float vy) {
    while (l->h > h) { int k = --l->h, x = blade_x(l, k), y = l->y - k; stale = 1; fall(x, y, straw, l->tone, l->dry, vx, vy); }
}
static void blade_end(int i) {
    Blade* l = &blades[i]; blade_shorten(l, 0, 0, 0);
    for (int k = 1; k <= 3 && l->y + k < H; k++) if (root_at[(l->y + k) * W + l->x] == 255) root_at[(l->y + k) * W + l->x] = 0;
    vapour += l->sap; food_dead += l->food; blades[i] = blades[--nblades];
}
static int blade_at(int x, int y) { for (int i = 0; i < nblades; i++) if (blades[i].x == x && abs(blades[i].y - y) < 4) return i; return -1; }
static int blade_new(int x, int y, float sap) {
    if (nblades >= MAX_BLADES || blade_at(x, y) >= 0) return 0;
    blades[nblades++] = (Blade){ .x = x, .y = y, /* a close turf, with a few taller blades */ .goal = 1 + (rnd() % 3 != 0) + (rnd() % 14 == 0), .tone = rnd() & 31, .lean = (int)(rnd() % 121) - 60, .sap = sap, .next = rndf() * 2 };
    for (int k = 1; k <= 3 && y + k < H; k++) { int c = (y + k) * W + x; if (g_head[c] >= 0 && !root_at[c]) root_at[c] = 255; }
    return 1;
}
static uint8_t veg_up[CELLS]; static short ground_at[W];
static void grass(void) {
    const float dt = 2 * EVERY * DT;
    for (int i = nblades - 1; i >= 0; i--) {
        Blade* l = &blades[i]; int c = l->y * W + l->x, j = l->y + 1 < H ? g_head[c + W] : -1;
        // The ground rises as litter turns to soil, and settles: it goes along.
        { const int by = firm(c) && c >= W && !firm(c - W) && !rock[c - W] ? -1 : j < 0 && !rock[c + W] && l->y + 2 < H && firm(c + 2 * W) ? 1 : 0;
          if (by) { l->y += by; c = l->y * W + l->x; j = l->y + 1 < H ? g_head[c + W] : -1; } }
        // Dug up, or washed out.
        if (j < 0 || (g.fl[j] & G_HELD)) { blade_end(i); continue; }
        float full = grain_full(j); int top = clampi(l->y - (l->h > 1 ? l->h - 1 : 0), 0, H - 1) * W + clampi(blade_x(l, l->h > 1 ? l->h - 1 : 0), 0, W - 1), buried = rock[top] || firm(top);
        for (int k = 1; k <= 3 && l->sap < .25f && l->y + k < H; k++) { int q = g_head[c + k * W]; if (q < 0) break; float t = fminf(fmaxf(g.wet[q] - .125f * mat[g.mat[q]][P_PORES], 0) * .12f, .03f); g.wet[q] -= t; l->sap += t; }
        feed(&l->food, l->h * .012f, c + (1 + rnd() % 3) * W); float breath = fminf(l->sap, (.001f + .0008f * l->h) * thirst(c) * dt); l->sap -= breath; air_give(c, breath);
        // Thirst, shade and burial dry it out; water brings it back if it isn't too late.
        int bad = l->sap < .012f || buried || light[c] < .03f || (full > .97f && liquid_touch(l->x + .5f, l->y - 4) > .5f);
        l->dry = clampf(l->dry + (bad ? dt / 28 : l->dry < .75f ? -dt / 12 : dt / 28), 0, 1);
        if (l->dry >= 1) { blade_end(i); continue; }
        if (bad || (l->next -= dt) > 0) continue;
        l->next = 1 + rndf() * 1.6f;
        if (l->h < l->goal) { int x = blade_x(l, l->h), y = l->y - l->h; if (grassy(x, y) && pay(&l->sap, straw)) l->h++; }
        if (l->h >= 1 && l->dry < .05f && (rnd() & 1)) { // a runner
            int x = l->x + ((rnd() & 1) ? 1 : -1) * (1 + (rnd() % 4 == 0));
            for (int y = l->y - 3; y <= l->y + 3; y++) if (in_world(x, y) && y + 1 < H && firm((y + 1) * W + x)) { if (!grassy(x, y)) break; int q = g_head[(y + 1) * W + x]; float f = grain_full(q); if (EARTH(g.mat[q]) && f > .1f && f < .97f && light[y * W + x] > .12f) blade_new(x, y, 0); break; }
        }
    }
}

// ---- Wild plants. One kind of seed holds them all. What comes up depends on the spot, by how ecologists describe where
// plants live: each kind has a light, a damp and a richness it likes best (Ellenberg's values), and does worse the further
// a place is from that. Nothing says what grows where.
enum { MAX_FLOWERS = 700, MAX_PARTS = 300, MAX_ORGANS = 48, MAX_PATH = 48 };
enum { GONE, STALK, BLADE, HEAD, RUNNER, FLOAT }; // a part: a stem, a leaf, a flower head, a creeping stem or a floating pad
typedef struct { uint8_t what, made, tone, set, seeds, htall, htint; float ripe; signed char up, side; float at, full, takes, age, ang, curl, dry; } Organ; // made: its pixels so far; up: what it grew from, and how far along (99 is the tip); full: its length when grown, and how long that takes
typedef struct {
    float food; short x, y, np; uint8_t kind, n, bolts, turn, fits, strand, tint, ripening, seeded; Organ org[MAX_ORGANS];
    float sap, sugar, dry, next, rest, age, life, tall, worth, reach, pull, lit, deep; // worth: how well it does here; reach: how much its stems stretch; pull: which way the light is
    signed char rx[MAX_PATH], ry[MAX_PATH]; uint8_t ra[MAX_PATH]; // where it has crept
    signed char px[MAX_PARTS]; short py[MAX_PARTS]; uint8_t of[MAX_PARTS], look[MAX_PARTS]; // where each pixel is now, which part it belongs to, and what it looks like
} Flower;
static Flower fl[MAX_FLOWERS];

/** How deep the water is over a spot on the ground. */
static int depth(int x, int y) { int n = 0; while (n < 90 && y - n >= 0 && liquid_touch(x + .5f, y - n + .5f) > .35f) n++; return n; }
/** What the ground at a pixel is, for roots: 1 soil, 2 sand, 4 anything coarser, 8 rock, 16 peat, as `ground` in life/index.ts. 0 if nothing can hold there. */
static int footing(int c) {
    if (c >= CELLS) return 0; if (rock[c]) return own_tree[c] ? 0 : 8; if (!firm(c)) return 0; const int j = g_head[c]; if (j < 0 || (g.fl[j] & G_HELD)) return 0;
    const float* m = mat[g.mat[j]]; return EARTH(g.mat[j]) ? m[P_ACID] > 0 ? 16 : 1 : m[P_PORES] <= 0 ? 0 : m[P_FLOW] < 100 ? 2 : 4;
}
typedef struct { float light, damp, rich, crowd; int ground, deep, salt; } Site;
/** What it's like to live at a pixel, on the same scales as the published values. */
static int site(int x, int y, Site* s) {
    if (!in_world(x, y) || y + 1 >= H) return 0; const int c = y * W + x, e = c + W; if ((rock[c] && !own_tree[c]) || body_at[c] || (firm(c) && g.mat[g_head[c]] != wild_seed) || !(s->ground = footing(e))) return 0;
    // His light scale goes by the share of full light: 3 is mostly under 5%, 5 over 10%, 7 well lit, 9 the open.
    s->light = clampf(7 + 1.26f * log2f(fmaxf(light[c], 1e-3f) / .3f), 1, 9); s->deep = depth(x, y);
    float full = 0; int n = 0; for (int q = 0; q < 5 && e + q * W < CELLS; q++) { const int j = g_head[e + q * W]; if (j < 0 || mat[g.mat[j]][P_PORES] <= 0) break; full += grain_full(j); n++; } full = n ? full / n : rock_damp[e] * .3f;
    s->damp = s->deep > 0 ? 10 + fminf(s->deep / 15.f, 2) : 1 + 8.5f * sqrtf(clampf(full, 0, 1));
    { float r = 0; for (int q = 0; q < 5 && e + q * W < CELLS; q++) { const int j = g_head[e + q * W]; if (j >= 0) r = fmaxf(r, g.rich[j]); } s->rich = clampf((s->ground == 1 ? 3.8f : s->ground == 8 ? 1.5f : 2) + (s->ground == 1 ? 3.6f : 5.f) * r + (s->deep > 2 ? 1 : 0), 1, 9); }
    // On the shore, how much of the time a place is under water sorts what lives there. It takes the place of how damp it is.
    s->salt = sea_salt(y); if (s->salt) { s->damp = 12 * sea_covers(x, y); s->rich = 5; }
    int near_ = 0; for (int k = 0; k < nblades; k++) near_ += abs(blades[k].x - x) < 8 && abs(blades[k].y - y) < 12; for (int k = 0; k < nfl; k++) near_ += 2 * (abs(fl[k].x - x) < 10 && abs(fl[k].y - y) < 12); s->crowd = fminf(near_ / 10.f, 1);
    return 1;
}
#define LEAST .06f // the poorest match a kind can start from. Once up, it holds on to a worse one
/** How well a kind does there, 0 to 1. Too much light is easier to bear than too little. The table gives only best values: how fast things get worse is judged. */
static float match(int k, const Site* s, int up) {
    const float* f = wild[k]; const int salty = f[F_SALT]; if (!((int)f[F_GROUND] & s->ground) || (salty != 1) == s->salt || (salty == 2 && !sea_here())) return 0;
    if (salty != 1 && ( s->deep < f[F_FROM] - 4 * up || s->deep > f[F_TO] + 4 * up)) return 0;
    const float l = (s->light - f[F_LIGHT]) / (s->light > f[F_LIGHT] ? 3.2f : 1.5f), w = s->deep > 0 && f[F_TO] > 0 && !s->salt ? 0 : (s->damp - f[F_DAMP]) / (s->damp > f[F_DAMP] ? 2 : 1.6f), n = (s->rich - f[F_RICH]) / 3.5f;
    return expf(-.5f * (l * l + w * w + n * n));
}
static float hash2(int a, int e) { uint32_t h = a * 73856093u ^ e * 19349663u; h ^= h >> 13; h *= 2654435761u; return (h >> 12) / 1048576.f; }
/** Seed doesn't lie evenly. Each kind has stretches where there's plenty of it, so flowers come up in drifts and fields, and these wander over the hours. */
static float drift(int k, int x) { const float u = x / 52.f + tick * DT / 2400 + k * 7.3f, i = floorf(u), f = u - i, t = f * f * (3 - 2 * f), v = hash2(i, k) * (1 - t) + hash2(i + 1, k) * t; return clampf((v - .6f) * 3.5f, 0, 1); }
static int spaced(int x, int y, int kind) { for (int k = 0; k < nfl; k++) if (abs(fl[k].x - x) * 2 < wild[kind][F_ROOM] + wild[fl[k].kind][F_ROOM] && abs(fl[k].y - y) < 9) return 0; return 1; }
/** Which kind a pinch of mixed seed comes up as, or -1 if there's nothing in it for this place. */
static int home;
/** Which land this is. A plant that belongs to some other kind of land is only a rare stray here, whatever the ground is like: its seed has a long way to come. */
EXPORT void wild_home(int bit) { home = bit; }
static int choose(int x, int y) {
    Site s; if (!site(x, y, &s)) return -1; float w[MAX_WILD], all = 0; const int turf = blade_at(x, y) < 0;
    for (int k = 0; k < nwild; k++) {
        const float m = match(k, &s, 0); w[k] = 0; if (m < LEAST) continue;
        if (wild[k][F_HABIT] == TURF) w[k] = turf ? m * 1.1f : 0; // grass is most of any meadow
        else if (spaced(x, y, k)) { int kin = 0; for (int q = 0; q < nfl; q++) kin += fl[q].kind == k && abs(fl[q].x - x) < 24; w[k] = m * m * (.02f + drift(k, x)) * (1 + fminf(kin, 3)) * (wild[k][F_FIRST] > 0 ? .4f + 1.6f * (1 - s.crowd) : 1) * (wild[k][F_HOME] <= 0 ? 1 : (int)wild[k][F_HOME] & home ? 2 : .04f); }
        all += w[k];
    }
    if (all <= 0) return turf ? -1 : 0; /* full: it's lost in the grass */ float r = rndf() * all; for (int k = 0; k < nwild; k++) if (w[k] > 0 && (r -= w[k]) <= 0) return k; return 0;
}

/* A plant is a small structure that builds itself from parts: stems, leaves, runners and heads, each joined to the one it
 * grew from. Nothing holds a picture of the whole. What it earns from light decides how much of it there is:
 *  - each part lengthens along the beta growth function (Yin and others 2003): slowly, fast, then to a stop;
 *  - heads are set out by one rule (Prusinkiewicz and others 2007). A growing tip becomes a flower after a while: TA steps for the tip of a
 *    shoot, TB for a side one that has only just formed. A side tip that isn't ready by then becomes a shoot itself. TB first gives a spike or
 *    raceme, TA first a cyme, both together a panicle; no distance between the steps gives a flat head;
 *  - stems turn upright and to the light, and straighten as they do (Bastien and others 2013): curving changes by how far the
 *    tip is from where it wants to point, and less the more it's curved already.
 * Each pixel is paid for and stays with its part, so however a stem bends, it weighs the same. */
static float grown_part(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : (3 - 2 * t) * t * t; } // the beta function, fastest halfway: (1 + (te - t) / (te - tm)) (t / te)^(te / (te - tm))

typedef struct { signed char dx, dy; uint8_t what, tone; } Bloom; enum { BLOOM = 14 }; static Bloom bloom_[MAX_WILD][BLOOM]; static uint8_t nbloom[MAX_WILD];
/** The pixels of a head of each kind, from the middle outwards. */
static int bloom_of(int kind) {
    if (nbloom[kind]) return nbloom[kind]; const float* f = wild[kind]; const float r = f[F_SIZE]; Bloom* e = bloom_[kind]; int n = 0;
#define PUT(X, Y, WHAT, T) if (n < BLOOM) e[n++] = (Bloom){ X, Y, WHAT, clampi(T, 0, 15) }
    switch ((int)f[F_SHAPE]) {
    case CLUB: for (int k = 0; k < 4; k++) PUT(0, -k, PETALS, 5 + k * 2); break;
    case CUP: PUT(0, 0, r < .7f ? HEART : PETALS, 7); if (r < 1) { PUT(0, -1, PETALS, 11); if (r >= .7f) { PUT(1, -1, PETALS, 7); } } else { PUT(1, 0, PETALS, 8); PUT(-1, 0, PETALS, 10); PUT(0, -1, HEART, 12); PUT(2, -1, PETALS, 11); PUT(-2, -1, PETALS, 13); PUT(1, -1, PETALS, 13); PUT(-1, -1, PETALS, 14); } break;
    default: PUT(0, 0, r >= .7f ? HEART : PETALS, 9); if (r >= .7f) { PUT(0, -1, PETALS, 12); PUT(-1, 0, PETALS, 10); PUT(1, 0, PETALS, 8); if (r >= .8f) PUT(0, 1, PETALS, 5); if (r >= 1.2f) { PUT(-1, -1, PETALS, 12); PUT(1, -1, PETALS, 10); PUT(-1, 1, PETALS, 7); PUT(1, 1, PETALS, 5); } }
    }
#undef PUT
    return nbloom[kind] = n;
}
static int organ_new(Flower* o, int what, int up, float at, float full, float ang, float takes, float wait) {
    int i = 0; while (i < o->n && !(o->org[i].what == GONE && i > up)) i++; if (i == MAX_ORGANS || full < .5f) return -1; if (i == o->n) o->n++;
    Organ* e = &o->org[i]; memset(e, 0, sizeof *e); e->what = what; e->up = up; e->at = at; e->full = clampf(full, 1, 120); e->ang = ang; e->takes = takes * (.85f + rndf() * .3f); e->age = -wait; e->tone = rnd() & 3; return i;
}
/** The flowers on a shoot, from the time its tip starts to make them. `t` counts the steps since then. */
static void flowering(Flower* o, int axis, float at, int t, float wait, int side, int depth_) {
    const float* f = wild[o->kind]; const int TA = f[F_TIP], TB = f[F_SIDE]; const float ang = o->org[axis].ang, each = 2.2f;
    for (;; t++, wait += each) {
        side = -side; const int branch = t < TB && depth_ < 3, flower = !branch && t < TA; const float way = f[F_SHAPE] == BELL ? (ang < 0 ? -1 : 1) : f[F_GAP] < .1f && TA > 1 ? (t / (TA - 1.f) - .5f) * 2 : side; // bells hang to one side; a flat head spreads evenly
        int foot = axis; float a = at;
        if ((branch || flower) && f[F_STALK] >= .5f) { const float turn = f[F_SHAPE] == BELL ? 1.7f : f[F_SPREAD]; foot = organ_new(o, STALK, axis, at, f[F_STALK] * (branch ? 1 : f[F_GAP] < .1f ? 1 - .25f * fabsf(way) : .7f), ang + way * turn, 5, wait); a = 99; if (foot < 0) return; }
        if (branch) flowering(o, foot, a, t + 1, wait + each, side, depth_ + 1);
        else if (flower) { const int h = organ_new(o, HEAD, foot, a, bloom_of(o->kind), 0, 5, wait + 4); if (h >= 0) o->org[h].side = f[F_STALK] < .5f ? (int)way : 0; }
        if (t >= TA) { organ_new(o, HEAD, axis, 99, bloom_of(o->kind), 0, 5, wait + 4); return; }
        at += f[F_GAP];
    }
}
/** A flowering stem: bare or leafy below, then its flowers. */
static void bolt(Flower* o, float size, float deep) {
    const float* f = wild[o->kind]; const float tall = f[F_TALL] * size * o->tall * o->reach * (.85f + rndf() * .3f) + deep, spike = f[F_GAP] * f[F_TIP]; const int many = f[F_STEMS]; const int side = (o->bolts++ & 1) ? 1 : -1, way = rnd() & 1 ? 1 : -1;
    const float out = many > 1 ? side * f[F_OUT] * (.35f + .65f * rndf()) : way * f[F_OUT] * rndf(); const int s = organ_new(o, STALK, -1, many > 1 ? side * (o->bolts / 2) * (many > 2 ? .8f : .5f) : 0, tall, out, 7 + tall * .45f, 0); if (s < 0) return;
    const int leafy_ = f[F_CAULINE]; for (int k = 0; k < leafy_; k++) organ_new(o, BLADE, s, deep + (tall - deep) * (.25f + .5f * k / leafy_), f[F_CAULINE_LONG] * size * (1 - .3f * k / leafy_), out + (k & 1 ? -1 : 1) * way * clampf(1.15f - .15f * f[F_CAULINE_LONG], .4f, 1), 7, 3 + k * 2.5f);
    flowering(o, s, fmaxf(tall - spike, 1), 0, (7 + tall * .45f) * .6f, way, 0);
}

// ---- Where a plant's pixels are.
static void strand_fit(Flower* o, const short* first, const short* last);
static float part_x[MAX_PARTS], part_y[MAX_PARTS], part_a[MAX_PARTS];
static void put_part(Flower* o, int organ, float x, float y, float a, int what, int tone) { if (o->np >= MAX_PARTS) return; const int k = o->np++; part_x[k] = x; part_y[k] = y; part_a[k] = a; o->px[k] = clampi(roundf(x), -120, 120); o->py[k] = roundf(y); o->of[k] = organ; o->look[k] = what << 4 | clampi(tone, 0, 15); }
static void layout(Flower* o) {
    const float* f = wild[o->kind]; const int habit = f[F_HABIT]; short first[MAX_ORGANS], last[MAX_ORGANS]; o->np = 0;
    // What hangs on each part weighs it down.
    float load[MAX_ORGANS]; memset(load, 0, sizeof load); for (int i = o->n - 1; i >= 0; i--) { const Organ* e = &o->org[i]; if (e->what != GONE && e->up >= 0) load[e->up] += e->made + load[i]; }
    for (int i = 0; i < o->n; i++) {
        const Organ* e = &o->org[i]; first[i] = o->np; last[i] = -1; if (e->what == GONE || !e->made) continue;
        float x, y, a = e->ang; int from = 0;
        if (e->up < 0) { x = e->at; y = 0; }
        else { const int p = e->up; if (last[p] < 0) continue; int q = clampi(first[p] + (int)e->at, first[p], last[p]); if (o->org[p].what == RUNNER) { x = part_x[q]; y = part_y[q]; a = part_a[q]; } else { x = part_x[q]; y = part_y[q]; a += (part_a[q] - o->org[p].ang) * .8f; } from = 1; }
        const float t = clampf(e->age / e->takes, 0, 1), limp = clampf(o->dry * 1.4f - .15f, 0, 1);
        if (e->what == RUNNER) { for (int k = 0; k < e->made; k++) { const int z = e->side < 0 ? k : MAX_PATH / 2 + k; put_part(o, i, o->rx[z], o->ry[z], o->ra[z] * .7854f, LEAFY, 4 + e->tone + (z * 7 % 5)); } }
        else if (e->what == FLOAT) { for (int k = 0; k < e->made; k++) put_part(o, i, x + (k & 1 ? (k + 1) / 2 : -k / 2), y, 0, LEAFY, k + 2 >= (int)e->full && e->full > 4 ? 4 : 8 + e->tone); }
        else if (e->what == HEAD) {
            const Bloom* m = bloom_[o->kind]; const int bell = f[F_SHAPE] == BELL, sx = e->side; x = roundf(x) + sx; y = roundf(y) + (bell ? 1 : sx ? 0 : -1); if (e->up >= 0 && o->org[e->up].what == RUNNER) { x = part_x[clampi(first[e->up] + (int)e->at, first[e->up], last[e->up])] + roundf(sinf(a)); y = roundf(part_y[clampi(first[e->up] + (int)e->at, first[e->up], last[e->up])] - cosf(a)); }
            if (f[F_SHAPE] == ROUND && f[F_SIZE] >= .8f) y -= 1; for (int k = 0; k < e->made; k++) put_part(o, i, x + m[k].dx, y + m[k].dy, a, e->set == 2 && e->ripe * 1.6f > (k * 5 % e->made + 1.f) / e->made ? SEEDY : m[k].what, m[k].tone + e->tone - 1);
        } else {
            // A stem bows under what it carries; a leaf bows by itself. Without water both go limp.
            const float full = fmaxf(e->full, 2), side = fabsf(a) > .05f ? (a > 0 ? 1 : -1) : (o->x & 1 ? 1 : -1), bend = e->side == 2 && e->what == STALK ? 0 : e->what == STALK ? e->curl * full + side * load[i] * full * .0006f + (f[F_SHAPE] == BELL && e->up < 0 ? side * .9f * t : 0) : side * f[F_BOW] * (e->up < 0 ? 1 : .5f);
            const float coil = habit == FROND ? side * 5 * (1 - t) * (1 - t) : 0; const int feather = habit == FROND && e->what == BLADE; const float a0 = a; int step = 0;
            for (int k = 0; k < e->made; k++) {
                const float s = (step + 1) / full; a = a0 + bend * s + side * limp * 1.8f * s * s + coil * s * s * s; if (habit == RIBBON) a += sinf(step * .5f + e->tone * 2 + i) * .45f;
                if (feather && step > 2 && k % 3 == 2) { put_part(o, i, x, y + 1, a, LEAFY, 3 + e->tone); part_x[o->np - 1] = x; part_y[o->np - 1] = y; continue; }
                if (from || k) { const float u = sinf(a), v = -cosf(a), m = fmaxf(fabsf(u), fabsf(v)); x += u / m; y += v / m; } step++;
                put_part(o, i, x, y > 0 && habit != PAD ? 0 : y, a, LEAFY, (e->what == STALK ? 5 : 4 + i * 5 % 4) + s * 6 + (e->tone & 1));
            }
        }
        last[i] = o->np - 1;
    }
    if (o->strand) strand_fit(o, first, last);
}
static int open_cell(int x, int y) { if (!in_world(x, y)) return 0; const int c = y * W + x; return !rock[c] && !firm(c) && !body_at[c]; }
/* ---- Plants in water. Each stem and leaf is a chain of joints, a few pixels apart, moved by what's around each joint. Moving water drags it along,
 * its own buoyancy lifts it, and its stiffness brings it back: the balance that decides how water plants bend (Luhar and Nepf, 2011). What the
 * water gives a plant, the plant takes from the water. Lily leaves float on stems that reach to the root, and go where the surface goes until
 * the stem is taut. Lengths are kept in whole pixels of the grid, so a stem never stretches or gaps. */
enum { JOINT = 4, LINKS = 128, MAX_STRANDS = 120 };
typedef struct {
    uint8_t used, moved, nj[MAX_ORGANS], floats[MAX_ORGANS]; short first[MAX_ORGANS], pt[MAX_ORGANS], start[MAX_ORGANS]; int n;
    float bx[MAX_ORGANS], by[MAX_ORGANS], tilt[MAX_ORGANS], L[MAX_ORGANS]; // where each part begins, and how long it is
    float x[LINKS], y[LINKS], u[LINKS], v[LINKS], sx[LINKS], sy[LINKS], rx[LINKS], ry[LINKS], len[LINKS]; // from the plant's foot; s: as shown; r: how it would stand in still water
    signed char ox[MAX_PARTS], oy[MAX_PARTS];
} Strand;
static Strand strand[MAX_STRANDS + 1]; static float knock[W];
static int strand_free(Flower* o) { if (o->strand) { strand[o->strand].used = 0; o->strand = 0; stale = 1; } return 0; }
/** Whether a plant stands in water, and so moves with it. */
static void strand_check(Flower* o) {
    const int h = wild[o->kind][F_HABIT]; if (h == FROND || h == CREEP || h == TURF) return; const float t = liquid_touch(o->x + .5f, o->y + .5f);
    if (o->strand) { if (t < .05f && h != PAD && h != RIBBON) strand_free(o); return; }
    if (t < .35f && h != PAD && h != RIBBON) return; for (int i = 1; i <= MAX_STRANDS; i++) if (!strand[i].used) { memset(&strand[i], 0, sizeof *strand); strand[i].used = 1; o->strand = i; stale = 1; return; }
}
/** A point t pixels along a part. */
static void along(const Strand* s, const float* X, const float* Y, int i, float t, float* x, float* y) {
    const int n = s->nj[i], f = s->first[i]; if (!n || t <= 0) { *x = s->bx[i]; *y = s->by[i]; return; }
    const int k = clampi((int)(t / JOINT), 0, n - 1); const float ax = k ? X[f + k - 1] : s->bx[i], ay = k ? Y[f + k - 1] : s->by[i], q = clampf((t - k * JOINT) / s->len[f + k], 0, 1); *x = ax + (X[f + k] - ax) * q; *y = ay + (Y[f + k] - ay) * q;
}
/** Puts the plant's pixels where its joints are. */
static void strand_show(Flower* o) {
    Strand* s = &strand[o->strand]; int prev = -1, px_ = 0, py_ = 0;
    for (int j = 0; j < s->n; j++) { const float a = s->x[j] - s->sx[j], e = s->y[j] - s->sy[j]; if (fabsf(a) > .3f) s->sx[j] = s->x[j] - copysignf(.3f, a); if (fabsf(e) > .3f) s->sy[j] = s->y[j] - copysignf(.3f, e); } // too small to see: it stays put, so nothing flickers
    for (int k = 0; k < o->np; k++) {
        const int i = o->of[k]; const Organ* e = &o->org[i]; float x, y;
        if (i != prev) { if (e->up >= 0) along(s, s->sx, s->sy, e->up, s->pt[i], &s->bx[i], &s->by[i]); px_ = roundf(s->bx[i]); py_ = roundf(s->by[i]); prev = i; }
        if (s->nj[i]) { along(s, s->sx, s->sy, i, k - s->start[i] + (e->up >= 0), &x, &y); px_ += clampi((int)roundf(x) - px_, -1, 1); py_ += clampi((int)roundf(y) - py_, -1, 1); }
        else { px_ = roundf(s->bx[i]) + s->ox[k]; py_ = roundf(s->by[i]) + s->oy[k] + (e->what == FLOAT ? (int)roundf(s->tilt[e->up >= 0 ? e->up : i] * s->ox[k]) : 0); }
        const int X = clampi(px_, -120, 120), Y = py_ > 0 && wild[o->kind][F_HABIT] != PAD && !s->nj[i] ? 0 : py_; if (X != o->px[k] || Y != o->py[k]) { o->px[k] = X; o->py[k] = Y; s->moved = 1; }
    }
}
/** After a plant has been laid out as it would stand in still water: joints for what's new, and the rest stay where they've got to. */
static void strand_fit(Flower* o, const short* first, const short* last) {
    static Strand was; Strand* s = &strand[o->strand]; was = *s; s->n = 0; memset(s->floats, 0, sizeof s->floats); const int pad = wild[o->kind][F_HABIT] == PAD;
    for (int i = 0; i < o->n; i++) {
        const Organ* e = &o->org[i]; s->nj[i] = 0; s->start[i] = first[i]; s->first[i] = s->n; s->L[i] = 0; if (last[i] < 0) continue; const int from = e->up >= 0; float rx, ry;
        if (from) { const int q = clampi(first[e->up] + (int)e->at, first[e->up], last[e->up]); rx = part_x[q]; ry = part_y[q]; s->pt[i] = q - first[e->up] + (o->org[e->up].up >= 0); if (pad && (e->what == FLOAT || e->what == HEAD)) s->floats[e->up] = 1 + (e->what == FLOAT) * (last[i] - first[i]); }
        else { rx = part_x[first[i]]; ry = part_y[first[i]]; s->bx[i] = rx; s->by[i] = ry; }
        for (int k = first[i]; k <= last[i]; k++) { s->ox[k] = clampi(roundf(part_x[k] - rx), -120, 120); s->oy[k] = clampi(roundf(part_y[k] - ry), -120, 120); }
        const int L = last[i] - first[i] + from; if ((e->what != STALK && e->what != BLADE) || L < 1) continue; const int n = (L + JOINT - 1) / JOINT; if (s->n + n > LINKS) continue;
        s->nj[i] = n; s->L[i] = L; if (from) along(s, s->x, s->y, e->up, s->pt[i], &s->bx[i], &s->by[i]); float ax = rx, ay = ry, X = s->bx[i], Y = s->by[i];
        for (int j = 0; j < n; j++) {
            const int t = j + 1 < n ? (j + 1) * JOINT : L, q = first[i] + t - from, z = s->n + j, w = was.first[i] + j; s->rx[z] = part_x[q] - ax; s->ry[z] = part_y[q] - ay; ax = part_x[q]; ay = part_y[q]; s->len[z] = t - j * JOINT;
            if (j < was.nj[i]) { s->x[z] = was.x[w]; s->y[z] = was.y[w]; s->u[z] = was.u[w]; s->v[z] = was.v[w]; s->sx[z] = was.sx[w]; s->sy[z] = was.sy[w]; }
            else { s->x[z] = s->sx[z] = X + s->rx[z]; s->y[z] = s->sy[z] = Y + s->ry[z]; s->u[z] = s->v[z] = 0; }
            X = s->x[z]; Y = s->y[z];
        }
        s->n += n;
    }
    strand_show(o); s->moved = 1;
}
/** Where the water's surface is in a column, close to a height, or -1. */
static float water_top(float x, float y) {
    int n = 0; float a = liquid_touch(x, y), e; if (a > .35f) { while (n++ < 90) { e = a; y--; if (y < 1) return -1; a = liquid_touch(x, y); if (a <= .35f) return y + (.35f - a) / fmaxf(e - a, .01f); } return -1; }
    while (n++ < 12) { e = a; y++; if (y > H - 2) return -1; a = liquid_touch(x, y); if (a > .35f) return y - (a - .35f) / fmaxf(a - e, .01f); } return -1;
}
/** Turns r by the turn there is from p to q. */
static void turned(float px, float py, float qx, float qy, float* rx, float* ry) { const float l = sqrtf((px * px + py * py) * (qx * qx + qy * qy)); if (l < 1e-4f) return; const float c = (px * qx + py * qy) / l, s = (px * qy - py * qx) / l, x = *rx; *rx = x * c - *ry * s; *ry = x * s + *ry * c; }
static void strand_step(Flower* o) {
    Strand* s = &strand[o->strand]; const int habit = wild[o->kind][F_HABIT], floppy = habit == PAD || habit == RIBBON; const float dt = 2 * DT, limp = clampf(1 - o->dry, .1f, 1); float ox[LINKS / 2], oy[LINKS / 2];
    for (int i = 0; i < o->n; i++) {
        const int n = s->nj[i], f = s->first[i]; const Organ* e = &o->org[i]; if (!n || n > LINKS / 2) continue; if (e->up >= 0) along(s, s->x, s->y, e->up, s->pt[i], &s->bx[i], &s->by[i]);
        for (int j = 0; j < n; j++) {
            const int z = f + j; const float X = o->x + s->x[z] + .5f, Y = o->y + s->y[z] + .5f; ox[j] = s->x[z]; oy[j] = s->y[z]; float u, v, full; liquid_sample(X, Y, &u, &v, &full); const float w = clampf((full - .25f) * 3, 0, 1);
            if (w > 0) { const float k = 14 * dt * w / (1 + 14 * dt), a = (u - s->u[z]) * k, q = (v - s->v[z]) * k; s->u[z] += a; s->v[z] += q; liquid_push(X, Y, a * -.08f, q * -.08f); if (floppy) s->v[z] -= 45 * w * dt; }
            if (w < 1) { float a, q; air_sample(X, Y, &a, &q); s->u[z] += (clampf(a, -110, 110) - s->u[z]) * 1.6f * dt * (1 - w); if (floppy) s->v[z] += GRAVITY * (1 - w) * dt; const int c = clampi(X, 0, W - 1); if (knock[c] > 0 && !floppy) s->u[z] += ((c * 7 + i) & 1 ? 1 : -1) * fminf(knock[c] * .12f, 14) * (j + 1) / n; }
            s->u[z] = clampf(s->u[z] * .985f, -150, 150); s->v[z] = clampf(s->v[z] * .985f, -150, 150); s->x[z] += s->u[z] * dt; s->y[z] += s->v[z] * dt;
        }
        if (s->floats[i]) { // it lies on the surface, and rides the waves
            const int z = f + n - 1; const float X = clampf(o->x + s->x[z] + .5f, 0, W - 1), Y = o->y + s->y[z] + .5f, half = fmaxf(s->floats[i] * .5f, 1), top = water_top(X, Y); if (top >= 0) {
                s->y[z] += clampf(top - .6f - ripple_at(X) - Y, -2, 2) * .6f; const float l = water_top(clampf(X - half, 0, W - 1), Y), r = water_top(clampf(X + half, 0, W - 1), Y);
                s->tilt[i] += ((l >= 0 && r >= 0 ? clampf((r - ripple_at(X + half) - l + ripple_at(X - half)) / (2 * half), -.45f, .45f) : 0) - s->tilt[i]) * .2f; } }
#define KEEP(A, B, S) { const float dx = s->x[B] - s->x[A], dy = s->y[B] - s->y[A], m = fmaxf(fmaxf(fabsf(dx), fabsf(dy)), 1e-3f), q = (m - s->len[B]) / m * .5f; s->x[B] -= dx * q; s->y[B] -= dy * q; s->x[A] += dx * q; s->y[A] += dy * q; }
        for (int r = 0; r < 2; r++) for (int j = n - 1; j > 0; j--) KEEP(f + j - 1, f + j, 1)
#undef KEEP
        // From the foot up: each joint is drawn towards where it stands at rest, seen from the one before.
        const float k = (habit == PAD ? .05f : habit == RIBBON ? .04f : e->what == STALK ? .34f : .26f) * limp; float px = s->bx[i], py = s->by[i], wx = 0, wy = 0, vx = 0, vy = 0;
        if (e->up >= 0 && s->nj[e->up]) { const int q = s->first[e->up] + clampi(s->pt[i] / JOINT, 0, s->nj[e->up] - 1), first_ = q == s->first[e->up]; wx = s->rx[q]; wy = s->ry[q]; vx = s->x[q] - (first_ ? s->bx[e->up] : s->x[q - 1]); vy = s->y[q] - (first_ ? s->by[e->up] : s->y[q - 1]); }
        for (int j = 0; j < n; j++) {
            const int z = f + j; float rx = s->rx[z], ry = s->ry[z]; if (wx || wy) turned(wx, wy, vx, vy, &rx, &ry); s->x[z] += (px + rx - s->x[z]) * k; s->y[z] += (py + ry - s->y[z]) * k;
            const float dx = s->x[z] - px, dy = s->y[z] - py, m = fmaxf(fmaxf(fabsf(dx), fabsf(dy)), 1e-3f), l = s->len[z] / m; s->x[z] = px + dx * l; s->y[z] = py + dy * l;
            const int X = floorf(o->x + s->x[z] + .5f), Y = floorf(o->y + s->y[z] + .5f); if (!open_cell(X, Y)) { int up = 1; while (up < 5 && !open_cell(X, Y - up)) up++; if (up < 5) s->y[z] -= up; else { s->x[z] = ox[j]; s->y[z] = oy[j]; } }
            wx = s->rx[z]; wy = s->ry[z]; vx = s->x[z] - px; vy = s->y[z] - py; px = s->x[z]; py = s->y[z]; s->u[z] = (px - ox[j]) / dt; s->v[z] = (py - oy[j]) / dt;
        }
    }
    strand_show(o);
}
static void paint_wet(void);
/** Everything that grows in water, moved along with it. */
static void strands(void) {
    static struct { float x, y, half; float* u; } pad[400]; int np = 0, moved = 0;
    for (int i = 0; i < nfl; i++) if (fl[i].strand) { Strand* s = &strand[fl[i].strand]; for (int q = 0; q < fl[i].n && np < 400; q++) if (s->floats[q] && s->nj[q]) { const int z = s->first[q] + s->nj[q] - 1; pad[np].x = fl[i].x + s->x[z]; pad[np].y = fl[i].y + s->y[z]; pad[np].half = s->floats[q] * .5f; pad[np++].u = &s->u[z]; } }
    for (int a = 0; a < np; a++) for (int e = a + 1; e < np; e++) { const float d_ = pad[e].x - pad[a].x, r = pad[a].half + pad[e].half + 1; if (fabsf(d_) < r && fabsf(pad[e].y - pad[a].y) < 4) { const float push = (r - fabsf(d_)) * (d_ < 0 ? -1 : 1) * 1.2f; *pad[a].u -= push; *pad[e].u += push; } } // leaves push each other aside
    for (int i = 0; i < nfl; i++) if (fl[i].strand) { strand_step(&fl[i]); moved |= strand[fl[i].strand].moved; strand[fl[i].strand].moved = 0; }
    memset(knock, 0, sizeof knock); if (moved && !stale) paint_wet();
}
static inline int flower_cell(const Flower* o, int k) { int x = o->x + o->px[k], y = o->y + o->py[k]; return in_world(x, y) ? y * W + x : -1; }
static inline int flower_mat(const Flower* o, int k) { return o->look[k] >> 4 ? petal : frond; }
static inline int flower_tone(const Flower* o, int k) { return o->tint << 11 | OF_WILD(o->kind) | o->look[k]; }
static inline float flower_dry(const Flower* o, int k) { return fmaxf(o->dry, o->org[o->of[k]].dry); }
/** What's drawn of grass and small plants, painted afresh. What they're made of is kept by the plants, not by the picture. */
static int wet_was[24000], nwet; static void wet_wipe(void) { for (int k = 0; k < nwet; k++) if (!veg_tree[wet_was[k]]) veg[wet_was[k]] = 0; nwet = 0; }
#define PAINT(C, M, TONE_, DRY, UP) { veg[C] = M; veg_tone[C] = TONE_; veg_dry[C] = DRY; veg_up[C] = UP; }
/** The ones in water move often, so they're painted by themselves. */
static void paint_wet(void) {
    wet_wipe(); for (int i = 0; i < nfl; i++) if (fl[i].strand) { const Flower* o = &fl[i]; for (int k = 0; k < o->np; k++) { const int c = flower_cell(o, k); if (c < 0 || (veg[c] && veg_up[c] != 255) || rock[c] || nwet >= 24000) continue; if (!veg[c]) wet_was[nwet++] = c; PAINT(c, flower_mat(o, k), flower_tone(o, k), clampf(flower_dry(o, k), 0, 1) * 255, 255) } }
}
static void paint(void) {
    static int was[24000], nwas; wet_wipe(); for (int k = 0; k < nwas; k++) if (!veg_tree[was[k]]) veg[was[k]] = 0; nwas = 0; stale = 0; memset(ground_at, 0, sizeof ground_at);
#define PUT(C, M, TONE_, DRY, UP) { const int c = C; if (!(veg[c] && veg_tree[c]) && nwas < 24000) { if (!veg[c]) was[nwas++] = c; PAINT(c, M, TONE_, DRY, UP) } }
    for (int i = 0; i < nblades; i++) for (int k = 0; k < blades[i].h; k++) { const int x = blade_x(&blades[i], k), y = blades[i].y - k; if (in_world(x, y)) { PUT(y * W + x, straw, blades[i].tone, blades[i].dry * 255, k); ground_at[x] = blades[i].y + 1; } }
    for (int i = 0; i < nfl; i++) if (!fl[i].strand) { const Flower* o = &fl[i]; const int h = wild[o->kind][F_HABIT], stiff = h == CREEP; for (int k = 0; k < o->np; k++) { const int at = flower_cell(o, k); if (at < 0) continue; PUT(at, flower_mat(o, k), flower_tone(o, k), clampf(flower_dry(o, k), 0, 1) * 255, stiff ? 0 : clampi(-o->py[k], 0, 200)); ground_at[at % W] = o->y + 1; } }
#undef PUT
    paint_wet();
}
#undef PAINT
static void plants_wet_clear(void) { memset(strand, 0, sizeof strand); nwet = 0; }
static double flowers_hold(int m) { double t = 0; for (int i = 0; i < nfl; i++) for (int k = 0; k < fl[i].n; k++) { const Organ* e = &fl[i].org[k]; if (e->what != GONE && (e->what == HEAD ? petal : frond) == m) t += e->made; } return t; }

// ---- Losing parts.
/** Cuts parts short: from[i] is how much of each stays. What grew from beyond a cut goes with it. */
static void trim(Flower* o, uint8_t* keep, int gone) {
    int any = 0; for (int i = 0; i < o->n; i++) { Organ* e = &o->org[i]; if (e->what == GONE) { keep[i] = 0; continue; } if (e->up >= 0) { const Organ* p = &o->org[e->up]; const int at = e->at > 98 ? (keep[e->up] < p->made || p->what == GONE ? 255 : 0) : (int)e->at; if (p->what == GONE || at >= (keep[e->up] < p->made ? keep[e->up] : 256)) keep[i] = 0; } any |= keep[i] < e->made || !keep[i]; }
    if (!any) return;
    int seen[MAX_ORGANS]; memset(seen, 0, sizeof seen); for (int k = 0; k < o->np; k++) { const int i = o->of[k]; if (seen[i]++ < keep[i]) continue; const int c = flower_cell(o, k), m = flower_mat(o, k), x = c >= 0 ? c % W : clampi(o->x + o->px[k], 0, W - 1), y = c >= 0 ? c / W : clampi(o->y + o->py[k], 0, H - 1); if (gone) removed[m]++; else fall(x, y, m, flower_tone(o, k), flower_dry(o, k), (rndf() - .5f) * 14, 0); }
    for (int i = 0; i < o->n; i++) { Organ* e = &o->org[i]; if (e->what == GONE || keep[i] >= e->made && keep[i]) continue; for (int q = seen[i]; q < e->made; q++) if (q >= keep[i]) { const int m = e->what == HEAD ? petal : frond; if (gone) removed[m]++; else { chip(o->x + .5f, o->y + .5f, 0, 0, m); chip_look(OF_WILD(o->kind) | 8, o->dry); } } if (keep[i]) { e->made = keep[i]; e->full = keep[i]; e->age = e->takes; } else { e->what = GONE; e->made = 0; } }
    while (o->n && o->org[o->n - 1].what == GONE) o->n--; layout(o); stale = 1;
}
static void flower_end(int i) { uint8_t none[MAX_ORGANS] = { 0 }; trim(&fl[i], none, 0); const int j = (fl[i].y + 1) * W + fl[i].x; if (j < CELLS && root_at[j] == 255) root_at[j] = 0; vapour += fl[i].sap; food_dead += fl[i].food; strand_free(&fl[i]); fl[i] = fl[--nfl]; stale = 1; }
/** Cuts a plant wherever it lies within r of a point. With `most`, no more than one part of it. Returns whether it did. */
static int flower_clip(Flower* o, float x, float y, float r, int one, int gone) {
    uint8_t keep[MAX_ORGANS]; memset(keep, 255, sizeof keep); int seen[MAX_ORGANS], any = 0; memset(seen, 0, sizeof seen);
    for (int k = 0; k < o->np; k++) { const int i = o->of[k], s = seen[i]++; const float dx = o->x + o->px[k] + .5f - x, dy = o->y + o->py[k] + .5f - y; if (dx * dx + dy * dy < r * r && s < keep[i] && !(one && any)) { keep[i] = o->org[i].what == HEAD ? 0 : s; any = 1; } }
    if (any) { trim(o, keep, gone); o->rest = 5; } return any;
}
static int flower_cut(int c, int gone) { for (int i = 0; i < nfl; i++) if (abs(fl[i].x - c % W) < 64 && flower_clip(&fl[i], c % W + .5f, c / W + .5f, .5f, 1, gone)) return 1; return 0; }
static void turf_cut(int x, int y);

// ---- Growing.
static int free_growth; // for pictures
static int afford(Flower* o, int m) { if (free_growth) { poured[m]++; return 1; } if (o->sugar < .8f || !pay(&o->sap, m)) return 0; o->sugar -= .8f; return 1; }
static int holds_on(int x, int y) { if (!in_world(x, y)) return 0; const int c = y * W + x; return rock[c] || (firm(c) && footing(c)) || (body_at[c] && !b[body_at[c] - 1].held); }
/** The way out from the surface something creeps on, in eighths of a turn from straight up, or -1 if there's nothing to hold. */
static int creep_out(int x, int y) { int u = 0, v = 0, n = 0; for (int j = -1; j <= 1; j++) for (int e = -1; e <= 1; e++) if ((e || j) && holds_on(x + e, y + j)) { u -= e * (e && j ? 1 : 2); v -= j * (e && j ? 1 : 2); n += !(e && j); } if (!n) return -1; if (!u && !v) return 0; const int a = (int)roundf(atan2f(u, -v) / .7854f); return (a + 8) & 7; }
/** It is stuck to the bark: as a trunk sways and thickens, what climbs it goes along. */
static int ride(Flower* o, int z, int k) {
    const int x = o->x + o->rx[z], y = o->y + o->ry[z];
    int best = 99, bx = 0, by = 0;
    for (int v = -2; v <= 2; v++) for (int u = -3; u <= 3; u++) {
        const int X = x + u, Y = y + v, far = u * u + 2 * v * v; if (far >= best || !open_cell(X, Y) || (k && (abs(X - o->x - o->rx[z - 1]) > 2 || abs(Y - o->y - o->ry[z - 1]) > 2))) continue;
        const int c = Y * W + X; if (!((X > 0 && own_tree[c - 1]) || (X + 1 < W && own_tree[c + 1]) || (c + W < CELLS && own_tree[c + W]))) continue;
        best = far; bx = X; by = Y;
    }
    if (best < 99) { o->rx[z] = bx - o->x; o->ry[z] = by - o->y; o->ra[z] = creep_out(bx, by); return 1; }
    return 0;
}
/** One step on along whatever it creeps over: the ground, a trunk, a post or a stone. */
static int creep(Flower* o, Organ* e) {
    const int z0 = e->side < 0 ? 0 : MAX_PATH / 2, k = e->made; if (k >= MAX_PATH / 2) return 0; const float* f = wild[o->kind];
    if (!k) { o->rx[z0] = e->side > 0 ? 1 : 0; o->ry[z0] = 0; if (e->side > 0 && !(open_cell(o->x + 1, o->y) && holds_on(o->x + 1, o->y + 1))) { int ok = 0; for (int j = 1; j >= -1; j--) if (open_cell(o->x + 1, o->y + j) && creep_out(o->x + 1, o->y + j) >= 0) { o->ry[z0] = j; ok = 1; break; } if (!ok) return 0; } const int w = creep_out(o->x + o->rx[z0], o->y + o->ry[z0]); o->ra[z0] = w < 0 ? 0 : w; return 1; }
    const int x = o->x + o->rx[z0 + k - 1], y = o->y + o->ry[z0 + k - 1], ux = k > 1 ? o->rx[z0 + k - 1] - o->rx[z0 + k - 2] : e->side, uy = k > 1 ? o->ry[z0 + k - 1] - o->ry[z0 + k - 2] : 0; float best = -1; int bx = 0, by = 0, bw = 0;
    for (int j = -1; j <= 1; j++) for (int u = -1; u <= 1; u++) {
        if (!u && !j) continue; const int X = x + u, Y = y + j; if (!open_cell(X, Y) || (u && j && !open_cell(X, y) && !open_cell(x, Y))) continue; const int w = creep_out(X, Y); if (w < 0) continue;
        int been = 0; for (int q = 0; q < MAX_PATH; q++) been |= (q < MAX_PATH / 2 ? q < (e->side < 0 ? k : 0) : q - MAX_PATH / 2 < (e->side > 0 ? k : 0)) && o->rx[q] == X - o->x && o->ry[q] == Y - o->y; if (been) continue;
        const float on = 1.2f + ux * u + uy * j - .3f * (u && j) - (f[F_CLIMBS] > 0 ? j * 1.3f : fabsf((float)(Y - o->y)) * .25f) + rndf() * .3f; if (on > best) { best = on; bx = X; by = Y; bw = w; }
    }
    if (best < 0) return 0; o->rx[z0 + k] = bx - o->x; o->ry[z0 + k] = by - o->y; o->ra[z0 + k] = bw; return 1;
}
// ---- Flowers to seed. A head opens, and waits for pollen of its own kind: on a bee, or on the wind. With it, the head turns to seed, and the
// plant pays for each one; without, it only fades. A seed is a real grain with its kind, its height and its shade of flower in it, taken half from each
// parent and a little by chance. How it leaves is up to how it's built.
enum { NO_SEED, DROPS, BLOWS, FLOATS, FLINGS, SHAKES };
static float stays_open(const float* f) { return clampf(f[F_LIFE] * .1f, 50, 130); }
static int is_open(const Organ* e) { return e->what == HEAD && e->made && e->set < 2 && e->dry <= .3f && e->age >= e->takes; }
static int small_spot(int id, float* x, float* y) {
    const int i = (id - CELLS) / MAX_ORGANS, q = (id - CELLS) % MAX_ORGANS; if (i >= nfl || q >= fl[i].n || !is_open(&fl[i].org[q])) return -1;
    for (int k = 0; k < fl[i].np; k++) if (fl[i].of[k] == q) { *x = fl[i].x + fl[i].px[k] + .5f; *y = fl[i].y + fl[i].py[k] - .5f; return 1000 + i; } return -1;
}
static int offer(int* list, int n, int* seen, int c);
static void offers(int i) { const Flower* o = &fl[i]; const float* f = wild[o->kind]; if (f[F_SEED] <= 0 || f[F_WIND] > 0) return; for (int q = 0; q < o->n; q++) if (is_open(&o->org[q]) && o->org[q].set == 0) nsmall = offer(small, nsmall, &seen_small, CELLS + i * MAX_ORGANS + q); }
static void pollinate(Organ* e, float tall, float tint) { e->set = 1; e->htall = clampi(roundf((tall - .5f) * 100), 0, 255); e->htint = clampi(roundf(tint), 1, 15); }
static void small_visit(int id, int* tree, int* kind, float* genes) {
    Flower* o = &fl[(id - CELLS) / MAX_ORGANS]; const int me = 1000 + o->x, is = 8 + o->kind; Organ* e = &o->org[(id - CELLS) % MAX_ORGANS];
    if (*kind == is && (*tree != me || rndf() < wild[o->kind][F_SELF])) pollinate(e, genes[0], genes[1]);
    if (*kind != is || rnd() % 3 == 0) { *kind = is; *tree = me; genes[0] = o->tall; genes[1] = o->tint; }
}
/** The kind of a seed that some plant here let go, if the spot suits it and there's room, or -1. */
static int suits(int x, int y, int kind) {
    Site s; if (!site(x, y, &s) || match(kind, &s, 0) < LEAST * 1.5f || !spaced(x, y, kind)) return -1;
    int near_ = 0; for (int k = 0; k < nfl; k++) near_ += fl[k].kind == kind && abs(fl[k].x - x) < 30; return near_ * wild[kind][F_ROOM] > 26 ? -1 : kind;
}
static int takes_after(Flower* o, int from) { o->tall = .8f + (from >> 7 & 7) * .06f; o->tint = from >> 10 & 15; come_up++; return 1; }
static int let_go(Flower* o, int q, float wind) {
    const float* f = wild[o->kind]; const Organ* e = &o->org[q]; int at = -1; for (int k = 0; k < o->np && at < 0; k++) if (o->of[k] == q) at = k; if (at < 0) return 0;
    const int X = o->x + o->px[at], Y = o->y + o->py[at]; int z = -1; for (int v = -1; v <= 2 && z < 0; v++) for (int u = 0; u < 3 && z < 0; u++) { const int x = X + (u == 2 ? -1 : u), y = Y + v; if (in_world(x, y) && bare(y * W + x)) z = y * W + x; }
    if (z < 0) return 0; if (free_growth) poured[wild_seed]++; else if (!pay(&o->sap, wild_seed)) return 0; const int i = grain_new(z % W + .5f, z / W + .5f, wild_seed); if (i < 0) { unmake(wild_seed, &o->sap); return 0; }
    const float tall = (o->tall + e->htall / 100.f + .5f) / 2 + (rndf() + rndf() - 1) * .07f, tint = (o->tint + e->htint) / 2.f + (rndf() + rndf() - 1) * 2.6f; const int how = f[F_SEED];
    g.temp[i] = 100 + o->kind + 128 * clampi(roundf((tall - .8f) / .06f), 0, 7) + 1024 * clampi(roundf(tint), 1, 15); g.shade[i] = (rnd() & 255) | (how == BLOWS ? S_BLOWS | S_FLOATS : how == FLOATS ? S_FLOATS : 0);
    if (how == FLINGS) { const float a = .5f + rndf() * .7f, v = 124 * (.6f + .4f * rndf()); g.vx[i] = cosf(a) * v * (rnd() & 1 ? 1 : -1); g.vy[i] = -sinf(a) * v; } // up to 4.7 m/s, as filmed in a sorrel
    else { g.vx[i] = wind * (how == SHAKES ? 1.2f : .6f) + (rndf() - .5f) * (how == SHAKES ? 40 : 14); g.vy[i] = how == SHAKES ? -20 * rndf() : 0; }
    sown++; o->seeded = 1; return 1;
}
static void seeding(Flower* o, float dt) {
    const float* f = wild[o->kind]; const int how = f[F_SEED]; uint8_t bears[MAX_ORGANS] = { 0 }; int heads = 0; o->ripening = 0; float u = 0, v = 0; if (air_moving()) air_sample(o->x, clampf(o->y - 6, 0, H - 1), &u, &v); const float blow = fminf(fabsf(u) + fabsf(v), 70);
    for (int i = o->n - 1; i >= 0; i--) {
        Organ* e = &o->org[i]; if (e->what == GONE) continue; if (e->what == HEAD) { bears[i] = 1; heads++; }
        if (bears[i] && e->up >= 0) bears[e->up] = 1; if (e->what != HEAD || !e->made || e->age < e->takes) continue; const float open = e->age - e->takes;
        if (e->set < 2) {
            // Grasses, rushes and reeds let their pollen go into the air. A breeze brings more, yours included.
            if (!e->set && f[F_WIND] > 0 && (tick >> 4) % 4 == i % 4) { int k = -1, n = 0; for (int q = 0; q < nfl; q++) if (fl[q].kind == o->kind && abs(fl[q].x - o->x) < 130 && &fl[q] != o && rnd() % ++n == 0) k = q; if (rndf() < dt * 4 * (n ? .03f : .006f) * (1 + blow / 15)) pollinate(e, k < 0 ? o->tall : fl[k].tall, k < 0 ? o->tint : fl[k].tint); }
            if (open < stays_open(f) * (e->set ? .75f : 1) * (.8f + .13f * e->tone)) continue; if (e->set && how) { e->set = 2; e->ripe = 0; e->seeds = 1 + (rnd() % 3 != 0) + (how == BLOWS) + 3 * (f[F_ONCE] > 0); if (heads > 6) e->seeds = rnd() % 3 == 0; /* many small heads share it out */ /* a plant that seeds only once puts everything into it */ } else e->dry += dt / 10; continue; // a flower that has had its pollen closes sooner
        }
        o->ripening = e->seeds > 0 || o->ripening; if (e->ripe < 1) { e->ripe += dt / 24; continue; } if (!e->seeds) { e->dry += dt / 14; continue; } e->ripe += dt / 32; if (e->ripe > 4) e->seeds = 0; // it never had the water to finish them
        const float ready = how == SHAKES ? .02f + blow * .012f : how == BLOWS ? .015f + blow * .008f : how == FLINGS ? .3f : .12f; if (rndf() < dt * ready && let_go(o, i, u)) e->seeds--;
    }
    // A stem that has done its work withers, and another comes up from the root later. A plant that seeds only once goes with it.
    for (int i = 0; i < o->n; i++) { Organ* e = &o->org[i]; if (e->what == STALK && e->side != 2 && !bears[i] && (e->up < 0 || o->org[e->up].what == RUNNER) && e->age > e->takes + 10) { e->dry += dt / (14 + 4 * e->tone); for (int k = i + 1; k < o->n; k++) if (o->org[k].what != GONE) { int r = k; while (o->org[r].up >= 0 && r != i) r = o->org[r].up; if (r == i) o->org[k].dry = fmaxf(o->org[k].dry, e->dry); } } }
    if (f[F_ONCE] > 0 && o->seeded && !heads) o->age = fmaxf(o->age, o->life);
}
/** One moment of a plant's growth. `worth` is how well it does where it is, 0 to 1. */
static void tend(Flower* o, float dt) {
    const float* f = wild[o->kind]; const int habit = f[F_HABIT], aquatic = f[F_TO] > 0, deep = o->deep; int blades_ = 0, stems = 0, runners = 0, floats = 0, heads = 0;
    for (int i = 0; i < o->n; i++) { const Organ* e = &o->org[i]; if (e->up < 0) { blades_ += e->what == BLADE; stems += e->what == STALK && e->side != 2; runners += e->what == RUNNER; } floats += e->what == STALK && e->side == 2; heads += e->what == HEAD; }
    const float size = .55f + .5f * o->worth, lasts_ = f[F_LIFE] * .3f; // grown in a poor place, every part is smaller
    // A new part, when it's time and there's something to make it with.
    if ((o->rest -= dt) <= 0) {
        o->rest = 1.6f + rndf() * 1.4f; const int side = (o->turn++ & 1) ? 1 : -1; const float open = habit == RIBBON || !aquatic ? 0 : deep;
        if (habit == CREEP) { if (runners < 2) organ_new(o, RUNNER, -1, 0, clampf(f[F_LONG] * size * o->tall, 2, MAX_PATH / 2), 0, 8 + f[F_LONG] * 1.6f, 0), o->org[o->n - 1].side = runners ? 1 : -1; }
        else if (habit == PAD) { if (floats < f[F_LEAVES] && deep > 1) { // a floating leaf, on a stem from the root; the small ones share theirs
            const int w = fmaxf(f[F_LONG] * size, 2); int from = -1; if (w < 4) for (int i = 0; i < o->n && from < 0; i++) if (o->org[i].what == STALK && o->org[i].up < 0 && o->org[i].side == 2 && !o->org[i].dry) from = i;
            const float up = from < 0 ? deep : fminf(deep * .6f, 9); float at = 0; for (int q = 0; q < 12; q++) { const float s_ = ((q + 1) / 2) * (w + 2) * (q & 1 ? 1 : -1); int taken = 0; for (int i = 0; i < o->n; i++) taken |= o->org[i].what == STALK && o->org[i].side == 2 && o->org[i].up == from && fabsf(o->org[i].ang * up - s_) < w; if (!taken) { at = s_; break; } }
            const float l = fmaxf(up, fabsf(at)) * 1.08f + 2; const int s = organ_new(o, STALK, from, from < 0 ? 0 : fmaxf(o->org[from].full - up, 1), l, clampf(at / up, -1, 1), 5 + l * .4f, 0); if (s >= 0) { o->org[s].side = 2; organ_new(o, FLOAT, s, 99, w, 0, 9, 0); } } }
        else if (blades_ < f[F_LEAVES]) { const int many = f[F_LEAVES], q = o->turn % many; const float out = (many > 1 ? (float)((q + 1) / 2) / (many / 2) : .6f) * side; float l = f[F_LONG] * size * o->tall * (.75f + rndf() * .5f) * (1 + (o->reach - 1) * .5f) + open; if (habit == RIBBON) l = fminf(l, deep - 3); organ_new(o, BLADE, -1, many > 3 ? out * many * .28f : 0, l, out * f[F_WIDE] * (.7f + rndf() * .5f), 6 + l * .5f, 0); }
        // It flowers when it's grown and has enough put by, not at an age.
        if (stems < f[F_STEMS] && (blades_ >= f[F_LEAVES] || floats >= f[F_LEAVES]) && o->sugar > 1.5f + .3f * f[F_TALL] * size && o->age < o->life * .8f && !(f[F_ONCE] > 0 && o->seeded)) { bolt(o, size, open); if (!free_growth) o->rest += 5; }
        if (habit == CREEP && heads < f[F_HEADS] * size && o->sugar > 2) { const int r = rnd() % (o->n ? o->n : 1); if (o->org[r].what == RUNNER && o->org[r].made > 1) { const float at = rnd() % o->org[r].made; int taken = 0; for (int i = 0; i < o->n; i++) taken |= o->org[i].up == r && o->org[i].at == at; if (!taken) { if (f[F_STALK] >= .5f) { const int s = organ_new(o, STALK, r, at, f[F_STALK], 0, 4, 0); if (s >= 0) organ_new(o, HEAD, s, 99, bloom_of(o->kind), 0, 5, 3); } else organ_new(o, HEAD, r, at, bloom_of(o->kind), 0, 5, 0); } } }
        if (habit == CREEP) { const int r = rnd() % (o->n ? o->n : 1); int k = 0; for (int i = 0; i < o->n; i++) k += o->org[i].what == BLADE; if (o->org[r].what == RUNNER && o->org[r].made > 2 && k < o->org[r].made * f[F_CAULINE]) { const float at = rnd() % (o->org[r].made - 1); int taken = 0; for (int i = 0; i < o->n; i++) taken |= o->org[i].up == r && o->org[i].at == at; if (!taken) organ_new(o, BLADE, r, at, f[F_CAULINE_LONG], 0, 5, 0); } }
    }
    int made = 0; float want = clampf(o->pull, -.6f, .6f);
    for (int i = 0; i < o->n; i++) {
        Organ* e = &o->org[i]; if (e->what == GONE) continue; const int target = roundf(e->full * grown_part(e->age / e->takes));
        if (e->age < 0 || target <= e->made || e->made >= e->full) e->age += dt;
        else if (made < 3 && (e->up < 0 || o->org[e->up].made > fminf(e->at, roundf(o->org[e->up].full) - 1))) {
            int ok = 1; if (e->what == RUNNER) ok = creep(o, e); else if (e->what != HEAD && e->made && o->np) { int tip = -1; for (int k = 0; k < o->np; k++) if (o->of[k] == i) tip = k; if (tip >= 0) { const int X = o->x + o->px[tip], Y = o->y + o->py[tip] - (e->what != FLOAT); ok = Y > 1 && (open_cell(X, Y) || open_cell(X + 1, Y) || open_cell(X - 1, Y) || (in_world(X, Y) && own_tree[Y * W + X])); } }
            if (!ok) { if (!e->made) { e->what = GONE; continue; } e->full = e->made; continue; } // something's in the way
            if (afford(o, e->what == HEAD ? petal : frond)) { e->made++; made++; e->age += dt; }
        }
        // Stems right themselves and lean to the light.
        if (e->what == STALK && e->side == 2 && e->made >= (int)roundf(e->full) && e->full < 110 && o->strand) { float x, y; const Strand* s = &strand[o->strand]; along(s, s->x, s->y, i, 999, &x, &y); const int taut = fmaxf(fabsf(x - s->bx[i]), fabsf(y - s->by[i])) > .93f * s->L[i]; e->curl = taut && liquid_touch(o->x + x + .5f, o->y + y - 1.5f) > .35f ? e->curl + dt : 0; if (e->curl > 3) { e->curl = 2.6f; e->full += 1; } } // drowned: its stem lengthens until the leaf floats again
        if (e->what == STALK && e->side != 2 && e->up < 0 && e->made > 1) { const float l = fmaxf(e->made, 2), A = e->ang + e->curl * l - want - e->ang * .5f; e->curl += dt * .035f * (-2.5f * A / l - e->curl); }
        // Leaves and spent stems wither in their turn, and new ones take their place.
        if (e->up < 0 && e->what != RUNNER && e->age > lasts_ * (.8f + .13f * e->tone) + e->takes) { e->dry += dt / 24; for (int k = i + 1; k < o->n; k++) if (o->org[k].up >= 0 && o->org[k].what != GONE) { int r = k; while (o->org[r].up >= 0) r = o->org[r].up; if (r == i) o->org[k].dry = e->dry; } }
    }
    seeding(o, dt);
    for (int i = 0; i < o->n; i++) if (o->org[i].what != GONE && o->org[i].dry >= 1) { uint8_t keep[MAX_ORGANS]; memset(keep, 255, sizeof keep); keep[i] = 0; trim(o, keep, 0); break; }
}
static int wild_new(int x, int y, int kind, float sap) {
    if (nfl >= MAX_FLOWERS || kind < 1 || kind >= nwild || !in_world(x, y) || !spaced(x, y, kind)) return 0;
    Flower* o = &fl[nfl]; memset(o, 0, sizeof *o); o->x = x; o->y = y; o->kind = kind; o->sap = sap; o->sugar = 4.5f; /* what a seed has in it */ o->rest = rndf(); o->tall = .85f + rndf() * .3f; o->tint = 6 + rnd() % 5; o->reach = 1; o->worth = .6f; o->turn = rnd() & 3; o->life = wild[kind][F_LIFE] * (.7f + rndf() * .6f); o->deep = depth(x, y); o->fits = 1; strand_check(o);
    nfl++; const int j = (y + 1) * W + x; if (y + 1 < H && g_head[j] >= 0 && !root_at[j]) root_at[j] = 255; return 1;
}
/** Takes up to px of water from the drops round a spot. */
static float sip(int x, int y, float px) { int near_[4]; const int n = drops_near(x + .5f, y + .5f, 2, near_, 4); for (int q = 0; q < n; q++) if (d.mat[near_[q]] == water && d.mass[near_[q]] > .5f + px) { d.mass[near_[q]] -= px; return px; } return 0; }
static void flowers(void) {
    const float dt = 2 * EVERY * DT; nsmall = seen_small = 0;
    for (int i = nfl - 1; i >= 0; i--) {
        Flower* o = &fl[i]; const float* f = wild[o->kind]; const int c_ = o->y * W + o->x, habit = f[F_HABIT];
        // The ground rises as litter turns to soil, and settles: it goes along.
        if (firm(c_) && c_ >= W && !firm(c_ - W) && !rock[c_ - W]) o->y--; else if (o->y + 2 < H && g_head[c_ + W] < 0 && !rock[c_ + W] && footing(c_ + 2 * W)) o->y++;
        const int c = o->y * W + o->x, held = footing(c + W), hardy = f[F_DAMP] <= 4 || f[F_SALT] > 0, j_ = o->y + 1 < H ? g_head[c + W] : -1; /* dug up, or washed out */ if ((!rock[c + W] && (j_ < 0 || (g.fl[j_] & G_HELD))) || (rock[c] && !own_tree[c]) || body_at[c]) { flower_end(i); continue; }
        int all = 0, green_ = 0, top = 0; for (int k = 0; k < o->np; k++) { all++; green_ += !(o->look[k] >> 4); if (o->py[k] < top) top = o->py[k]; }
        for (int k = 1; k <= (habit == FROND ? 18 : 8) && o->sap < (o->ripening ? .75f : .3f) && o->y + k < H; k++) { int q = g_head[c + k * W]; if (q < 0) break; float t = fminf(fmaxf(g.wet[q] - (hardy ? .02f : .06f) * mat[g.mat[q]][P_PORES], 0) * .12f, .04f); g.wet[q] -= t; o->sap += t; }
        // Where the ground has little to give, plants of dry places live on dew; under water they drink through their leaves.
        if (o->sap < .2f) { if ((tick >> 4) % 8 == i % 8 && depth(o->x, o->y) > 0) o->sap += sip(o->x, o->y, .1f); else o->sap += air_take(c, (hardy || held == 8 ? .012f : .003f) * dt); }
        float breath = fminf(o->sap, (hardy ? .00006f : .00025f) * all * thirst(c) * clampf(o->sap * 8, .05f, 1) * dt); /* short of water, they close their pores */ o->sap -= breath; air_give(c, breath); o->age += dt; feed(&o->food, o->np * .012f, c + (1 + rnd() % 6) * W);
        // Clover makes its own food from the air, with the help of what lives in its roots, as long as the ground is poor.
        if (f[F_FIXES] > 0 && c + W < CELLS) { const int e = clampi(c + (1 + rnd() % 3) * W + (int)(rnd() % 9) - 4, 0, CELLS - 1), q = g_head[e]; if (q >= 0 && EARTH(g.mat[q]) && g.rich[q] < .6f) { g.rich[q] += .004f; food_in += .004; } }
        // Now and then it's weighed up again: how good a place is this for it, and where does the light come from?
        if ((tick >> 4) % 8 == i % 8 || o->age < 2 * dt) {
            Site s; const int ok = site(o->x, o->y, &s); const float m = ok ? match(o->kind, &s, 1) : 0; o->fits = m > LEAST * .25f; if (ok) { o->worth += (sqrtf(m) - o->worth) * (o->age < 1 ? 1 : .15f); o->reach += (1 + .5f * clampf((f[F_LIGHT] - s.light) / 3, 0, 1) - o->reach) * .3f; } // short of light, stems stretch for it
            const int y = clampi(o->y + top - 1, 1, H - 1); const float l = lit_at(o->x - 6, y), r = lit_at(o->x + 6, y); o->pull = 1.3f * (r - l) / (r + l + .1f); o->lit = lit_at(o->x, y);
        }
        // What it held on to has moved: it comes down.
        if (habit == CREEP) {
            uint8_t keep[MAX_ORGANS]; memset(keep, 255, sizeof keep); int off = 0;
            for (int q = 0; q < o->n; q++) if (o->org[q].what == RUNNER) {
                int slack = 0; const int made = o->org[q].made; // it spans a small gap, no more
                for (int k = 0; k < made; k++) { const int z = (o->org[q].side < 0 ? 0 : MAX_PATH / 2) + k, X = o->x + o->rx[z], Y = o->y + o->ry[z]; const int on = creep_out(X, Y) >= 0; if ((on && !(in_world(X, Y) && own_tree[Y * W + X])) || ride(o, z, k) || on) { slack = 0; continue; } if (++slack > 3 || k == made - 1) { keep[q] = k + 1 - slack; off = 1; break; } }
            }
            if (off) trim(o, keep, 0);
        }
        if (habit == PAD && (tick >> 4 & 3) == (i & 3)) o->deep = clampi(depth(o->x, o->y), 1, 90); else if (!all) o->deep = depth(o->x, o->y);
        // It earns by the light on its leaves, and spends some just to stay alive. What a kind needs goes with where it likes to live.
        const float half = .15f * exp2f((f[F_LIGHT] - 7) / 1.26f); o->sugar = clampf(o->sugar + dt * (green_ * .075f * o->lit / (o->lit + half) * (.3f + .7f * o->worth) - all * .012f), 0, 3 + all * .35f);
        const int bad = o->sap < .015f || !o->fits, old = o->age > o->life;
        o->dry = clampf(o->dry + (bad || old ? dt / 26 : o->dry < .7f ? -dt / 12 : dt / 26), 0, 1); if (o->dry >= 1) { flower_end(i); continue; }
        if (!bad && !old) { tend(o, dt); offers(i); } strand_check(o); layout(o);
        if (bad || old || (f[F_SEED] > 0 && !f[F_RUNS]) || (o->next -= dt) > 0) continue; // those that spread by the root, and ferns and moss by spores too fine to see: a new one comes up close by, where there's room and it suits
        o->next = (f[F_SEED] > 0 ? 50 : 25) + rndf() * 40; if (all < 4 || o->sap < .1f || o->age < 30) continue; const int far_ = 6 + f[F_ROOM] * 2, x = o->x + (int)((rndf() + rndf() - 1) * far_), wet = f[F_TO] > 2; int near_ = 0; for (int k = 0; k < nfl; k++) near_ += fl[k].kind == o->kind && abs(fl[k].x - x) < 30;
        if (near_ * f[F_ROOM] > 26) continue; for (int q = 0; q < 17; q++) { const int y = o->y + (q & 1 ? -(q + 1) / 2 : q / 2); Site s; if (!site(x, y, &s)) continue; if (match(o->kind, &s, 0) > .2f && (wet || drift(o->kind, x) > .1f) && wild_new(x, y, o->kind, .04f)) { o->sap -= .04f; fl[nfl - 1].tint = o->tint; fl[nfl - 1].tall = o->tall; /* the same plant, really */ } break; }
    }
    paint();
}

/* The garden isn't cut off from the country round about: wind and birds bring seed, a real grain each, counted like anything poured.
 * Where plants already stand a stray seed comes to nothing, and those aren't followed. So it's bare ground that fills, whatever made it bare. */
static void arrive(void) {
    const float dt = 2 * EVERY * DT; for (int x = 0; x < W; x++) if (lies[x]) lies[x]--; if (!wild_seed) return;
    static int trees_; if (tick % 64 < 2 * EVERY) { trees_ = 0; for (int i = 0; i < MAX_TREES; i++) trees_ += trees[i].used; for (int i = 0; i < g.n; i++) trees_ += g.mat[i] == tree_seed; }
    for (int tries = 0; tries < 4; tries++) {
        if (rndf() > dt * 2) continue; const int x = 2 + rnd() % (W - 4), stray = rnd() % 60 == 0; int y = 1, dry = 1; // now and then one finds a gap in good turf
        while (y < H - 1 && !firm(y * W + x) && (!rock[y * W + x] || own_tree[y * W + x]) && !body_at[y * W + x]) { if (liquid_touch(x + .5f, y + .5f) > .35f) dry = 0; y++; }
        // Under a ledge or a beam nothing falls from above. Ants and mice carry seed in there; you don't see them, only what they leave.
        int in = 0; if ((rock[y * W + x] && !own_tree[y * W + x]) || body_at[y * W + x]) for (int q = y + 1, gap = 0; q < H - 1; q++) { const int c = q * W + x; if (open_cell(x, q)) { gap++; if (liquid_touch(x + .5f, q + .5f) > .35f) break; continue; } if (gap > 3 && footing(c) && light[c - W] > .03f) { in = 1; y = q; dry = 1; break; } gap = 0; if (firm(c)) break; }
        if (body_at[y * W + x]) continue;
        const int f = footing(y * W + x), r = !dry ? 10 : f == 1 ? 3 : 6; int full = 0; if (!f) continue;
        for (int e = -r; e <= r; e++) full |= x + e >= 0 && x + e < W && lies[x + e]; for (int k = 0; k < nblades && !full && !stray; k++) full |= abs(blades[k].x - x) <= r && blades[k].h && abs(blades[k].y - y) < 14; for (int k = 0; k < nfl && !full; k++) full |= abs(fl[k].x - x) <= r + wild[fl[k].kind][F_ROOM] / 3 && abs(fl[k].y - y) < 14; if (full) continue;
        const int m = !trees_ && f == 1 && dry && rnd() % 40 == 0 ? tree_seed : wild_seed; const float w = mat[m][P_DENSITY]; const int at = in ? (y - 1) * W + x : W + x; if (g_head[at] >= 0 || rock[at] || body_at[at]) continue;
        const int i = grain_add(x + .5f, at / W + .5f, m); if (i < 0) continue; abroad += w; if (!in) { g.vx[i] = (rndf() - .5f) * 40; g.vy[i] = 20; } trees_ += m == tree_seed;
    }
}
/** Something needs the pixel a blade is in. */
static void blade_cut(int x, int y) { if (!in_world(x, y)) return; const int c = y * W + x; if (!flower_cut(c, 0)) turf_cut(x, y); if (veg[c] && !veg_tree[c]) veg[c] = 0; stale = 1; }
/** A tree grows into this pixel. What climbs it is pushed aside; anything else is cut off there. */
static void overgrow(int x, int y) { const int c = y * W + x, k = WILD(veg_tone[c]); if (k < nwild && wild[k][F_CLIMBS] > 0) { veg[c] = 0; stale = 1; } else blade_cut(x, y); }
static void turf_cut(int x, int y) { for (int i = 0; i < nblades; i++) for (int k = 0; k < blades[i].h; k++) if (blades[i].y - k == y && blade_x(&blades[i], k) == x) { blade_shorten(&blades[i], k, 0, 0); return; } }

// ---- Trees.
static void leaf_off(int c, int drop) {
    Tree* t = &trees[veg_tree[c] - 1]; if (t->node[veg_node[c]].leaves > 0) t->node[veg_node[c]].leaves--; t->leaves--;
    int m = veg[c]; veg[c] = 0; veg_tree[c] = 0;
    if (drop && m == tree_seed) { const int i = in_world(c % W, c / W) && bare(c) ? grain_new(c % W + .5f, c / W + .5f, m) : -1; if (i >= 0) { g.shade[i] = veg_tone[c]; g.temp[i] = 99; } else { chip(c % W + .5f, c / W + .5f, 0, 0, m); chip_look(veg_tone[c], 0); } }
    else if (drop) fall(c % W, c / W, m, veg_tone[c], veg_dry[c] / 255.f, (rndf() - .5f) * 20, 0); else unmake(m, &t->sap);
}
static int node_new(Tree* t, int parent, float dx, float dy, float dz, int order) {
    if (t->n >= MAX_NODES) return -1;
    float l = sqrtf(dx * dx + dy * dy + dz * dz); if (l < 1e-3f) return -1;
    const Node* p = &t->node[parent]; Node* o = &t->node[t->n]; memset(o, 0, sizeof *o);
    const float step = STEP_PX * (1 - .07f * p->fine); // refined shoots are shorter between leaves
    o->dx = dx / l; o->dy = dy / l; o->dz = dz / l; o->z = p->z + o->dz * step; o->path = p->path + step; o->x = p->x + o->dx * step; o->y = p->y + o->dy * step; o->parent = parent; o->order = order; o->main = -1; o->want = t->p[K_TWIG]; o->fine = p->fine; o->turn = p->turn + 2.4f; // leaves and buds go round by the golden angle
    if (o->x < 3 || o->x > W - 3 || o->y < 4 || fabsf(o->z) > SD * STEP_PX / 2 - 3) return -1;
    if (order == 1 && p->order == 0) { o->fx = p->x; o->fy = p->y; } else { o->fx = p->fx; o->fy = p->fy; }
    return t->n++;
}
static int tree_new(int x, int y, float sap, int kind, int apart) {
    int i = 0; while (i < MAX_TREES && trees[i].used) i++;
    if (i == MAX_TREES || !nkinds || y + 1 >= H) return 0;
    // It stands at one of three distances, wherever it has most room, so trunks can pass in front of each other.
    float far_ = 0, most = -1; for (int q = 0, s = rnd() % 3; q < 3; q++) { const float z = ((s + q) % 3 - 1) * 14.f; float room = 60; for (int k = 0; k < MAX_TREES; k++) if (trees[k].used) { const float e = abs(trees[k].base % W - x), d_ = fabsf(trees[k].node[0].z - z); if (e < 5) room = -1; else room = fminf(room, (e + d_ * 1.4f) - apart); } if (room >= 0 && room > most + 6) { most = room; far_ = z; } } if (most < 0) return 0;
    Tree* t = &trees[i]; memset(t, 0, sizeof *t); t->used = 1; t->kind = rnd() % nkinds; for (int e = 0; e < 5; e++) { int same = 0; for (int k = 0; k < MAX_TREES; k++) same |= k != i && trees[k].used && trees[k].kind == t->kind; if (!same) break; t->kind = (t->kind + 1) % nkinds; } /* one of each before there are two */ if (kind >= 0) t->kind = kind % nkinds; t->base = y * W + x; t->sugar = 16; t->sap = sap;
    // Parameters, each a little different in every tree.
    for (int k = 0; k < K_COUNT; k++) t->p[k] = kinds[t->kind][k] * (k == K_HEIGHT || k == K_VIGOUR || k == K_ANGLE || k == K_LIGHT || k == K_WANDER ? .88f + rndf() * .24f : 1);
    if (heir) for (int k = 0; k < K_COUNT; k++) t->p[k] = heir[k]; heir = 0; t->purse = .8f + rndf() * .3f; t->sex = t->p[K_SEX] == SEPARATE || t->p[K_SEX] == TWO_TYPES ? rnd() & 1 : 0; if (t->sex) for (int k = 0, a = 0, z = 0; k < MAX_TREES; k++) if (k != i && trees[k].used && trees[k].kind == t->kind) { if (trees[k].sex) a++; else z++; if (a > z) t->sex = 0; }
    Node* o = &t->node[0]; o->x = x + .5f; o->y = y + 1; o->dy = -1; o->parent = o->main = -1; o->want = .5f; o->made = 1; o->turn = rndf() * 6.283f; o->z = far_; t->n = 1;
    int m = node_new(t, 0, (rndf() - .5f) * .3f, -1, 0, 0); if (m < 0) { t->used = 0; return 0; } o->main = m;
    t->roots[t->nroots++] = (y + 1) * W + x; root_at[(y + 1) * W + x] = i + 1;
    return 1;
}
/** The pixels along a node's middle, each touching the last by a side. */
static int spine(const Tree* t, int k, int* out) {
    const Node *o = &t->node[k], *p = &t->node[o->parent]; int n = 0, lx = floorf(p->x), ly = floorf(p->y - (o->parent ? 0 : .5f)); out[n++] = ly * W + lx;
    for (int s = 1; s <= 6; s++) { int x = floorf(p->x + (o->x - p->x) * s / 6), y = floorf(p->y - (o->parent ? 0 : .5f) + (o->y - p->y + (o->parent ? 0 : .5f)) * s / 6); if (x == lx && y == ly) continue; if (x != lx && y != ly) out[n++] = ly * W + x; out[n++] = y * W + x; lx = x; ly = y; }
    return n;
}
/* Branches cross in front of each other. A pixel is one piece of wood, so where they do, they
 * share it: it belongs to whichever is nearest you, and is only made and weighed once. */
static float dark[SD][SH][SW];
/** How a pixel of a tree is lit, about 0 to 1: how much crown is over it, and whether it's on the side the light comes from. */
static float glow(float x, float y, float z) {
#define DARK(X, Y) dark[clampi(z / STEP_PX + SD / 2, 0, SD - 1)][clampi((Y) / STEP_PX, 0, SH - 1)][clampi((X) / STEP_PX, 0, SW - 1)]
    return .72f * expf(-1.1f * DARK(x, y - 1)) + .28f * clampf(.5f + .7f * (DARK(x + 3, y + 3) - DARK(x - 3, y - 4)), 0, 1);
}
static inline int spot(int x, int y) { uint32_t h = (x * 73856093u) ^ (y * 19349663u); h ^= h >> 13; h *= 2654435761u; return h >> 20; }
static int leaf_tone(const Node* o, int x, int y) { return clampi(28 * glow(x, y, o->z) + clampf(o->z / (7 * U), -6, 4) + spot(x, y) % 4, 0, 31); }
static int bark_tone(const Node* o, int c) {
    const int x = c % W, y = c / W; const float round_ = clampf((x + .5f - o->x) * -o->dy + (y + .5f - o->y) * o->dx, -9, 9) / fmaxf(o->want, 1.5f), deep = clampf(o->z / (26 * U), -1, 1);
    return clampi(4 - 48 * round_ + 30 * deep + 135 * glow(x, y, o->z) + ((x * 7 + (y >> 2) * 13) % 5) * 9 + spot(x, y) % 16 - 26, 0, 199);
}
static uint8_t root_side[CELLS]; // whether a pixel is towards the top of its root or underneath, 0 to 255
/** A bare root is lit from above, with its grain along it. */
/** Each kind has its own bark: one colour while a branch is thin, another as it thickens. A kind that gives none has the plain colour of wood. */
uint32_t bark_color(int kind, int girth, float k) {
    const float* p = kinds[kind]; if (p[K_SKIN] <= 0) return 0; const float old = clampf((girth / 32.f - .8f) / .9f, 0, 1); k = 1 + (k - 1) * .62f; uint32_t out = 0xff000000u;
    for (int q = 0; q < 3; q++) out |= (uint32_t)clampf((p[K_SKIN + q] + (p[K_SKIN2 + q] - p[K_SKIN + q]) * old) * k, 0, 255) << (8 * q); return out;
}
uint32_t bark_at(int c, float k) { const Tree* t = &trees[own_tree[c] - 1]; return bark_color(t->kind, own[c] ? GIRTH(t->node[own[c]]) : 160, k); }
static int wood_tone(const Tree* t, int k, int c) {
    if (k) return bark_tone(&t->node[k], c); const int x = c % W, y = c / W;
    return clampi(62 - (root_side[c] - 60) * .42f + 90 * glow(x, y, 0) + spot(x >> 1, y) % 12, 0, 199);
}
static void mark_wood(Tree* t, int k, int c) {
    own[c] = k; rock_shade[c] = wood_tone(t, k, c);
}
static int wood_at(int ti, int c) { return own_tree[c] == ti + 1 && rock[c]; }
/** Puts one pixel of wood in place: 1 if it did, 0 if it can't be paid for, -1 if something's there. */
static int behind(int ti, int k, int c) { const int e = own_tree[c] - 1; return e >= 0 && e != ti && rock[c] == timber && own[c] && !trees[e].awake && trees[e].node[own[c]].z + 3 < trees[ti].node[k].z; }
static int lay(int ti, int k, int c) {
    Tree* t = &trees[ti]; int x = c % W, y = c / W;
    // Another tree's wood, further back: that pixel is this one's now, since this is what you'd see and touch there.
    if (behind(ti, k, c)) { if (t->sugar < 1) return 0; t->sugar -= 1; trees[own_tree[c] - 1].wood--; own_tree[c] = ti + 1; rock_worn[c] = rock_lich[c] = 0; mark_wood(t, k, c); t->wood++; return 1; }
    if (!bare(c) && g_head[c] >= 0 && !(g.fl[g_head[c]] & G_HELD)) grain_shove(g_head[c], x + .5f > t->node[k].x ? 1 : -1, -.3f, 0, 0);
    if (!roomy(x, y) || body_at[c]) return -1;
    if (t->sugar < 1 || !pay(&t->sap, timber)) return 0;
    if (veg[c] && !veg_tree[c]) overgrow(x, y); // leaves stay, in front of it
    if (g_head[c] >= 0) grain_shove(g_head[c], 0, -1, 0, 0);
    if (g_head[c] >= 0) { unmake(timber, &t->sap); return -1; }
    t->sugar -= 1; rock[c] = timber; rock_r[c] = rock_d[c] = 0; if (x) rock_r[c - 1] = 0; if (y) rock_d[c - W] = 0; rock_damp[c] = rock_moss[c] = rock_mud[c] = 0; rock_worn[c] = rock_lich[c] = 0;
    own_tree[c] = ti + 1; mark_wood(t, k, c); t->wood++; ground_changed(x, y); return 1;
}
/* How much light reaches a bud: each leafy node throws a widening, fading shadow on what's below. */
static void shadows(int near_) {
    const int x0_ = clampi((near_ - 110) / STEP_PX, 0, SW), x1_ = clampi((near_ + 110) / STEP_PX, 0, SW), wide_ = x1_ - x0_; for (int e = 0; e < SD; e++) for (int j = 0; j < SH; j++) memset(&dark[e][j][x0_], 0, wide_ * sizeof(float));
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && abs(trees[i].base % W - near_) < 140) {
        const Tree* t = &trees[i];
        for (int k = 1; k < t->n; k++) {
            const Node* o = &t->node[k]; if (o->dead || o->inner > t->p[K_LEAF_DEEP] + 1) continue; int x = o->x / STEP_PX, y = o->y / STEP_PX, z = o->z / STEP_PX + SD / 2; float s = t->p[K_SHADE];
            for (int q = 0; q <= SHADOW && y + q < SH; q++, s /= 1.6f) { int x0 = x - q < x0_ ? x0_ : x - q, x1 = x + q >= x1_ ? x1_ - 1 : x + q; for (int e = clampi(z - q, 0, SD - 1); e <= clampi(z + q, 0, SD - 1); e++) { float* r = dark[e][y + q]; for (int w = x0; w <= x1; w++) r[w] += s; } }
        }
    }
}
/** What a leaf makes of its light: it levels off well below full sun, so half the light is much more than half as good. */
static inline float use_of(float l, float half) { return l * (1 + half) / (l + half); } // `half`: the light at which it does half as well as it can. Low for kinds that bear shade
/* What reaches each place round a tree over a day, past ground, stone, timber and other trees, and which way most of it
 * comes from. The tree's own shade is the business of shadows(). */
enum { DW = 130 }; static struct { float sum, x, y; } day[SH][DW]; static int day_x;
static void daylight(int ti) {
    static float open_[SH][DW], in[SH][DW], out[SH + 1][DW + 2]; day_x = clampi((int)(trees[ti].base % W / STEP_PX) - DW / 2, 0, SW - DW);
    for (int y = 0; y < SH; y++) for (int x = 0; x < DW; x++) { float k = 1; for (int q = 0; q < 4; q++) { const int c = (y * 2 + (q >> 1)) * W + (x + day_x) * 2 + (q & 1); if (own_tree[c] && rock[c]) k -= own_tree[c] == ti + 1 ? 0 : .05f; else if (rock[c] || (resting[c] && !litter_at(c)) || (body_at[c] && !b[body_at[c] - 1].tree)) k -= .25f; else if (veg[c] == leafy && veg_tree[c] != ti + 1) k -= .015f; } open_[y][x] = k; }
    memset(day, 0, sizeof day);
    for (int w = 0; w < WAYS; w++) {
        const float vx = way_x[w], vy = way_y[w], ax = fabsf(vx);
        if (vy >= ax) { const float k = ax / vy; const int s = vx > 0 ? 1 : -1; for (int x = 0; x < DW + 2; x++) out[0][x] = 1;
            for (int y = 0; y < SH; y++) { const float *a = out[y]; for (int x = 0; x < DW; x++) { in[y][x] = a[x + 1] + (a[x + 1 + s] - a[x + 1]) * k; out[y + 1][x + 1] = in[y][x] * open_[y][x]; } out[y + 1][0] = out[y + 1][1]; out[y + 1][DW + 1] = out[y + 1][DW]; }
        } else { const float k = vy / ax; const int s = vx > 0 ? -1 : 1, from = vx > 0 ? DW - 1 : 0; static float col[SH + 1], next[SH + 1]; col[0] = next[0] = 1; for (int y = 0; y < SH; y++) col[y + 1] = col[y] * open_[y][from];
            for (int n = 0, x = from; n < DW; n++, x += s) { for (int y = 0; y < SH; y++) { in[y][x] = col[y + 1] + (col[y] - col[y + 1]) * k; next[y + 1] = in[y][x] * open_[y][x]; } memcpy(col, next, sizeof col); }
        }
        for (int y = 0; y < SH; y++) for (int x = 0; x < DW; x++) { const float l = in[y][x] * way_w[w]; day[y][x].sum += l; day[y][x].x += l * vx; day[y][x].y += l * vy; }
    }
}
#define DAY_AT(X, Y) day[clampi((Y) / STEP_PX, 0, SH - 1)][clampi((int)((X) / STEP_PX) - day_x, 0, DW - 1)]
/* Why trees stop getting taller. Water is pulled up from above, and both its weight and the length of the way it comes
 * leave less push for a new shoot to stretch with. So shoots get shorter little by little, not all at one height, and a branch
 * that has gone a long way out stops lower than one near the middle: old crowns round off. 0 to 1. */
static float stretch(const Tree* t, const Node* o) {
    const float h = t->base / W + 1 - o->y, s = (h + 1.15f * fmaxf(o->path - h, 0)) / (t->p[K_HEIGHT] * (1 + .22f * t->crowd) * (1.95f + .16f * sinf(o->fx * 3.3f + o->fy * 7.1f))), f = clampf((1 - s) * 2.2f, 0, 1);
    return t->hurt > 0 ? fmaxf(f, .85f * clampf((1.05f - s) * 4, 0, 1)) : f;
}
static float bright(const Tree* t, float x, float y, float z) {
    if (x < 2.5f || x >= W - 2.5f || fabsf(z) >= SD * STEP_PX / 2) return 0; if (y < 0) return 1; if (y >= H) return 0;
    return fmaxf(1 - dark[(int)(z / STEP_PX + SD / 2)][(int)(y / STEP_PX)][(int)(x / STEP_PX)] + t->p[K_SHADE], 0) * use_of(DAY_AT(x, y).sum, t->p[K_HALF]);
}
/** A direction leaning `a` away from a stem, `turn` of the way round it. */
static void aside(const Node* o, float a, float turn, float* x, float* y, float* z) {
    // Two directions square to the stem and to each other.
    float ux = 1 - o->dx * o->dx, uy = -o->dx * o->dy, uz = -o->dx * o->dz; if (fabsf(o->dx) > .9f) { ux = -o->dy * o->dx; uy = 1 - o->dy * o->dy; uz = -o->dy * o->dz; }
    float l = 1 / sqrtf(ux * ux + uy * uy + uz * uz); ux *= l; uy *= l; uz *= l; float vx = o->dy * uz - o->dz * uy, vy = o->dz * ux - o->dx * uz, vz = o->dx * uy - o->dy * ux, c = cosf(turn), s = sinf(turn), k = sinf(a), d = cosf(a);
    *x = o->dx * d + (ux * c + vx * s) * k; *y = o->dy * d + (uy * c + vy * s) * k; *z = o->dz * d + (uz * c + vz * s) * k;
}
static void tidy(Tree* t); static void bury(Tree* t, int k); static void loosen(int i); static void wake_limb(int ti, int held, int limb); static void wake(int ti, int held) { wake_limb(ti, held, 0); } static void take_shape(int ti);
static void lose(Tree* t, int k) { // a node and everything beyond it
    t->node[k].dead = 1; for (int q = k + 1; q < t->n; q++) if (t->node[t->node[q].parent].dead) t->node[q].dead = 1;
    int p = t->node[k].parent; if (p < 0) return; Node* o = &t->node[p]; if (o->main == k) o->main = -1; else if (o->kids) o->kids--;
}
/** A bud opens into a few nodes, turning a little with each. */
static void shoot(Tree* t, int k, float dx, float dy, float dz, int order, float v, int lateral, float topy) {
    const float* p = t->p; int m = (int)(v + rndf() * .5f), most = clampi((lateral ? 2 : (int)p[K_SHOOT]) - t->node[k].fine / 3, 1, 9); if (m > most) m = most;
    m = m * stretch(t, &t->node[k]) + rndf();
    for (int q = 0; q < m; q++) {
        float x = t->node[k].x, y = t->node[k].y, z = t->node[k].z, l = p[K_LIGHT], w = p[K_WANDER];
        const float e4 = 4 * U; float gx = bright(t, x + e4, y - U, z) - bright(t, x - e4, y - U, z), gz = bright(t, x, y - U, z + e4) - bright(t, x, y - U, z - e4), gy = bright(t, x, y - e4, z) - bright(t, x, y + e4, z);
        float up = order == 0 ? p[K_UP] : order == 1 ? p[K_UP_1] : p[K_UP_2], lean = order == 0 ? .004f / U : 0;
        /* It turns to where most light comes from, by an amount that belongs to its kind. How much its kind rises was found
         * in the open, so only the difference from an open sky counts upwards. A trunk leans so far and no further. */
        const float ex = DAY_AT(x, y).x, ey = DAY_AT(x, y).y, el = hypotf(ex, ey), sun = el > .02f ? p[K_SUN] : 0, tx = el > .02f ? ex / el : 0, ty = el > .02f ? ey / el - open_y : 0;
        if (!order) { const float off = fabsf(x - t->node[0].x) / fmaxf(t->base / W + 1 - y, 6); lean += .03f * clampf(off / p[K_LEAN] - .6f, 0, 1); up *= 1 + clampf(off / p[K_LEAN], 0, 1.5f); }
        int c = node_new(t, k, dx + (rndf() - .5f) * 2 * w + gx * l + (t->node[0].x - x) * lean + tx * sun, dy + (rndf() - .5f) * w - gy * l * .6f - up - ty * sun, dz + (rndf() - .5f) * 2 * w + gz * l + (t->node[0].z - z) * lean, order); if (c < 0) return;
        const Node* o = &t->node[c]; int ok = !order || o->y < t->base / W - 3;
        // The leading shoot holds back the branches below it: how far they may reach grows with how far down they are.
        if (order && p[K_CONE] > 0 && hypotf(o->x - o->fx, o->z - t->node[0].z) > fmaxf(4 * U, p[K_CONE] * (o->fy - topy) + 2 * U)) ok = 0;
        for (int e = 1; e < c && ok && order; e++) if (e != k && !t->node[e].dead && fabsf(t->node[e].x - o->x) < 2.1f * U && fabsf(t->node[e].y - o->y) < 2.1f * U && fabsf(t->node[e].z - o->z) < 2.1f * U) ok = 0;
        if (!ok) { t->n--; return; }
        if (lateral && q == 0) { t->node[k].kids++; t->node[k].used = 1; } else t->node[k].main = c;
        k = c; dx = o->dx; dy = o->dy; dz = o->dz;
    }
}
static void girth(Tree* t) {
    static float sum[MAX_NODES]; const float e = t->p[K_PIPE], one = powf(t->p[K_TWIG], e) / (1 + .7f * t->crowd);
    for (int k = 0; k < t->n; k++) { sum[k] = 0; t->node[k].inner = 0; }
    // What each twig needs adds up all the way down (the pipe model). Wood never gets thinner again.
    for (int k = t->n - 1; k >= 0; k--) { Node* o = &t->node[k]; if (o->dead) continue; if (sum[k] <= 0) sum[k] = one; o->want = clampf(fmaxf(o->want, powf(sum[k], 1 / e)), .3f, 9); if (o->parent >= 0) { Node* p = &t->node[o->parent]; sum[o->parent] += sum[k]; if (!o->jin && o->inner + 1 > p->inner) p->inner = o->inner + 1; } }
}
static int branch_off(int ti, int k);
/* Bark. A trunk thickens from inside, and its bark doesn't, so it's stretched round the stem until it splits (Federl and Prusinkiewicz
 * 2004; Kratt and others 2015). A split runs along the stem, and slackens the bark on either side of it, so the next one opens some way off:
 * that's what spaces them. They deepen as the wood goes on thickening. How each kind's bark gives is all that differs: pine also breaks across,
 * into plates; juniper parts in long strips; a cherry's marks run round it; an elm's comes off in scales; a maple's hardly gives. */
void bark_age(int c, float dt) {
    if (!own_tree[c] || root_wood(c)) return; Tree* t = &trees[own_tree[c] - 1]; const Node* o = &t->node[own[c]]; const float* p = t->p; uint8_t* w = &rock_worn[c]; const int x = c % W, y = c / W;
    if (own[c] >= t->n || t->awake || o->parent < 0 || x < 4 || x > W - 5 || y < 4 || y > H - 5) return;
    #define MINE(e) (own_tree[e] == own_tree[c] && rock[e])
    static const int N[4] = { 1, -1, W, -W }; const int q = c + N[rnd() & 3];
    if (*w >= BARK_HOLLOW) { // rot goes in where a big cut stayed open, and stops at sound wood a few pixels on
        if (*w < 255) { if (rndf() < dt * .5f) ++*w; } else if (MINE(q) && rock_worn[q] < BARK_CALLUS && t->node[own[q]].want > 2 && rndf() < dt / 60) { int n = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) n += rock_worn[c + j * W + i] >= BARK_HOLLOW; rock_worn[q] = n < 1 + o->want ? BARK_HOLLOW : BARK_CUT - 10; } return; // with a rolled lip round it
    }
    if (*w >= BARK_CUT) { // new wood rolls in over a cut from its edges. A small one closes; a big one may start to rot first
        if (*w > BARK_CUT && rndf() < dt * .25f) --*w; const int well = t->crowd < .6f && !t->dying;
        if (MINE(q) && rock_worn[q] < BARK_CUT && rndf() < dt / (well ? 80 : 200)) *w = o->want > 2.4f && rnd() % 24 == 0 ? BARK_HOLLOW : BARK_CUT - 1; // on a thick stem rot may have got in first
        else if (*w < BARK_CUT + 35 && o->want > 2.2f && rndf() < dt / 120) { int n = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const int e = rock_worn[c + j * W + i]; n += e >= BARK_CUT; } if (n > 7) *w = BARK_HOLLOW; } return; // only wood that's open all round it: the middle of a wide cut
    }
    if (*w >= BARK_CALLUS) { int rim = 0; for (int k = 0; k < 4; k++) rim |= MINE(c + N[k]) && rock_worn[c + N[k]] >= BARK_CUT; if (!rim && rndf() < dt * .22f) *w = *w == BARK_CALLUS ? 0 : *w - 1; return; }
    if (*w >= BARK_FLAKED) { // where a scale has come off it's bright, and dulls again
        if (rndf() < dt / 9) *w = *w == BARK_FLAKED ? 0 : *w - 1; else if (*w > BARK_FLAKED + 17 && MINE(q) && !rock_worn[q] && rndf() < dt * .05f) rock_worn[q] = *w - 1; return;
    }
    if (o->jin || o->want < p[K_SPLITS]) return; const float strain = clampf((o->want - p[K_SPLITS]) / p[K_SPLITS], 0, 1);
    if (p[K_FLAKES] > 0 && !*w) { if (rndf() < dt * p[K_FLAKES] * 1e-3f * (.3f + strain)) *w = BARK_CALLUS - 1; return; }
    const float most = 78 * p[K_DEEP] * (.35f + .65f * strain); if (*w) { if (*w < most && rndf() < dt * .3f) ++*w; }
    const Node* a = &t->node[o->parent]; float dx = o->x - a->x, dy = o->y - a->y; const float l = sqrtf(dx * dx + dy * dy) + 1e-4f; dx /= l; dy /= l; const int side = rnd() & 1 ? 1 : -1;
    if (*w > 12) { // it runs on from its ends
        const int round_ = rndf() * (p[K_ALONG] + p[K_ROUND]) < p[K_ROUND], e = c + (int)roundf(round_ ? dx * side : dy * side) * W + (int)roundf(round_ ? -dy * side : dx * side);
        if (!MINE(e) || rock_worn[e] || rndf() > dt * .12f * (round_ ? p[K_ROUND] : p[K_ALONG])) return; const float X = round_ ? dx : -dy, Y = round_ ? dy : dx; // unless there's another close beside where it's going
        for (int s = -1; s <= 1; s += 2) for (int r = 1; r <= p[K_APART]; r++) { const int f = e + (int)roundf(Y * r * s) * W + (int)roundf(X * r * s); if (f != c && f != e && MINE(f) && rock_worn[f] && rock_worn[f] < BARK_FLAKED) return; } rock_worn[e] = 3;
    } else if (!*w && rndf() < dt * .004f * (.4f + strain)) { const int r = p[K_APART]; for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (MINE(c + j * W + i) && rock_worn[c + j * W + i]) return; *w = 3; }
    #undef MINE
}
int bark_bears(int c) { return !root_wood(c) && own[c] < trees[own_tree[c] - 1].n && trees[own_tree[c] - 1].node[own[c]].want > 1.6f && rock_worn[c] < BARK_CALLUS; } // lichen wants bark that isn't growing fast
/** Where a limb comes away it leaves an oval of open wood about as wide as it was: `in` is what's going. What a twig leaves is too small to see. */
static void wounded(int ti, int c, const uint8_t* in) {
    static const int N[4] = { 1, -1, W, -W }; const Tree* t = &trees[ti]; const float wide = clampf(t->node[own[c]].want * .95f, 0, 3); if (wide < .7f || t->node[own[c]].parent < 0 || in[t->node[own[c]].parent]) return; // only at the joint, not all along what it crossed
    for (int q = 0; q < 4; q++) {
        const int e = c + N[q]; if (e < 4 * W || e >= CELLS - 4 * W || own_tree[e] != ti + 1 || !rock[e] || !own[e] || in[own[e]]) continue;
        for (int v = -3; v <= 3; v++) for (int u = -3; u <= 3; u++) { const int f = e + v * W + u; if (u * u + v * v <= wide * wide && own_tree[f] == ti + 1 && rock[f] && own[f] && !t->node[own[f]].jin) rock_worn[f] = BARK_HOLLOW - 1, rock_lich[f] = 0; }
    }
}
/** An old tree's outermost twigs are the hardest to get water to: now and then one dies and stands bare. */
static void dead_tip(Tree* t) {
    int have = 0; for (int k = 1; k < t->n; k++) have += t->node[k].jin && !t->node[t->node[k].parent].jin; if (have > 1) return;
    int best = -1; float low = 1e9f; for (int q = 0; q < 30; q++) { const int k = 1 + rnd() % (t->n - 1); const Node* o = &t->node[k]; if (o->jin || o->dead || !o->order || o->inner < 2 || o->inner > 5 || o->y > t->node[0].y - .55f * t->p[K_HEIGHT]) continue; const float v = o->q / o->size; if (v < low) { low = v; best = k; } }
    if (best < 0) return; t->node[best].jin = 1; for (int q = best + 1; q < t->n; q++) if (t->node[t->node[q].parent].jin) t->node[q].jin = 1;
}
/** One season: light flows down the tree as sugar, and is shared out again among the buds. */
static void season(int ti) {
    Tree* t = &trees[ti]; const float* p = t->p; shadows(t->base % W); daylight(ti); girth(t); t->seasons++;
    float lead = p[K_LEAD] + (p[K_LEAD_OLD] - p[K_LEAD]) * fmaxf(clampf(t->seasons / 16.f, 0, 1), t->ripe > 0 ? 1 - t->ripe : 0) + .1f * t->crowd, topy = H, top = H; int was = t->n; const float foot = t->base / W + 1;
    for (int k = 0; k < t->n; k++) { Node* o = &t->node[k]; o->qm = o->ql = 0; o->size = 1; o->lb = 0; if (!o->order && o->y < topy) topy = o->y; if (o->y < top) top = o->y; }
    /* How crowded it is: how much of the day's light its neighbours take from its outer twigs. Trees in a wood put more into height
     * and less into girth, and let their low branches go; one that gets too little for its kind, for long, starves. */
    float all_ = 0; int outer = 0; const float since = clampf(t->rested, 3, 20); for (int k = 1; k < was; k++) { const Node* o = &t->node[k]; if (o->main < 0 && !o->dead && !o->jin) { all_ += fminf(DAY_AT(o->x, o->y).sum, 1); outer++; } }
    if (outer) { const float got = all_ / outer; t->over = got; t->crowd += (clampf((.92f - got) * 1.5f, 0, 1) - t->crowd) * .2f; const float worth = use_of(got, p[K_HALF]), need = .62f + .06f * clampf(t->n / 400.f, 0, 1); /* big trees need more to keep going */ t->starve = clampf(t->starve + (worth < need ? since * clampf((need - worth) * 8, .3f, 1) : -since), 0, 1e4f); }
    if (!t->tended && !t->dying && (t->starve > 110 || ((t->crowd > .35f || t->age > 10800) && t->grown && rnd() % 7200 == 0))) t->dying = .01f; // or, in a wood or once it's twenty, now and then, of all the other things trees die of
    float tall = (foot - top) / (p[K_HEIGHT] * (1 + .22f * t->crowd)), vig = clampf(1 - tall * tall * tall * tall, 0, 1); // the higher, the harder it is to lift water
    if (t->ripe <= 0) t->ripe = 1; const float ripe = t->ripe = fmaxf(fminf(t->ripe, vig), .02f); // an old tree cut short is still old: it doesn't start shedding like a sapling
    if (t->hurt > 0) { t->hurt--; vig = fmaxf(vig, .85f * clampf((1.12f - tall) * 4, 0, 1)); }
    for (int k = t->n - 1; k >= 0; k--) {
        Node* o = &t->node[k];
        if (o->main < 0) o->qm = o->blunt || o->jin ? 0 : bright(t, o->x, o->y, o->z);
        // A bud in the angle of a leaf waits its turn, unless a cut has woken it.
        else if (!o->jin && !o->kids && !o->used && !o->wake && o->age >= 1 && o->age < 9 && o->order < 4 && (o->order || foot - o->y > (p[K_BARE] + .3f * t->crowd) * p[K_HEIGHT])) { float x, y, z; aside(o, 1.2f, o->turn, &x, &y, &z); o->lb = .8f * bright(t, o->x + x * 3 * U, o->y + y * 3 * U, o->z + z * 3 * U); o->ql += o->lb; }
        o->q = o->qm + o->ql;
        if (o->parent >= 0) { Node* e = &t->node[o->parent]; e->size += o->size; if (e->main == k) e->qm += o->q; else e->ql += o->q; }
    }
    t->node[0].v = p[K_VIGOUR] * t->node[0].q * (.25f + .75f * vig);
    for (int k = 0; k < was; k++) {
        Node* o = &t->node[k]; float l = o->order == 0 ? lead : p[K_CONE] > 0 ? .56f : (lead + .5f) / 2, d = l * o->qm + (1 - l) * o->ql;
        if (k) { const Node* e = &t->node[o->parent]; o->v = e->main == k ? e->v : e->vl / (e->kids ? e->kids : 1); }
        o->vl = d > 0 ? o->v * (1 - l) * o->ql / d : 0; o->v = d > 0 ? o->v * l * o->qm / d : 0;
    }
    // Buds woken by a cut open whatever the rest of the tree is doing. The first carries on as the
    // leader, off to one side; that's what gives a clipped trunk or branch its bends.
    for (int k = 1; k < was; k++) if (t->node[k].wake && !t->node[k].dead && !t->node[k].jin) {
        Node* o = &t->node[k]; if (t->leaves || o->wake > 1) o->wake--; /* a bare stump goes on trying */ if (o->kids > 1 || (o->blunt && o->main >= 0 && o->kids)) { o->wake = 0; continue; }
        float x, y, z; const int lead_ = o->main < 0; aside(o, lead_ ? .5f + rndf() * .3f : p[K_ANGLE_2] * (.8f + rndf() * .4f), o->turn + (lead_ ? 0 : 3.1416f), &x, &y, &z); if (bright(t, o->x + x * 3 * U, o->y + y * 3 * U, o->z + z * 3 * U) < .12f) continue;
        int from = t->n; shoot(t, k, x, y, z, lead_ ? o->order : clampi(o->order + 1, 0, 5), 1.6f, !lead_, topy); if (t->n > from) { if (!lead_) o->wake = 0; }
    }
    for (int k = 0; k < was; k++) {
        Node* o = &t->node[k]; if (o->age < 250) o->age++; float v = o->knock > 40 ? 0 : o->v; // knocking against another tree wears its buds away
        // A shoot that has run on past its last side branch has lost its hold on the buds behind it: they open, and it waits for them.
        int whip = 0; if (k > 9 && t->n > 60) for (int e = k; whip < 14 && e > 0 && t->node[e].size - (t->node[e].main >= 0 ? t->node[t->node[e].main].size : 0) < 2; e = t->node[e].parent) { Node* z = &t->node[e]; whip++; if (z->used && !z->kids && z->main >= 0) z->used = 0, z->age = z->age > 8 ? 4 : z->age; } // counting the branches it still has. Where one was shed, another can come
        if (o->main < 0 && !o->blunt && !o->jin && k && v >= .5f && whip < (o->order ? 9 : 8)) shoot(t, k, o->dx, o->dy, o->dz, o->order, v, 0, topy);
        if (o->lb > 0 && (o->vl >= .75f || (whip > 3 && whip < 14 && rnd() % 3 == 0))) for (int two = 0; two <= (p[K_PAIRS] > 0 && !o->order); two++) {
            float a = p[o->order ? K_ANGLE_2 : K_ANGLE] * (.8f + rndf() * .4f), x, y, z; aside(o, a, o->turn + two * 3.1416f, &x, &y, &z);
            shoot(t, k, x, y, z, o->order + 1, o->vl, 1, topy);
        }
    }
    if (!t->tended && !t->dying && t->age > 900 && t->grown && t->n > 150 && rnd() % 50 == 0) dead_tip(t);
    // Branches that don't earn their keep are dropped.
    for (int k = 1, n = 0; k < was && n < 1 + (int)(3 * t->crowd); k++) { Node* o = &t->node[k]; if (!o->dead && !o->jin && o->order && t->node[o->parent].main != k && o->age > 4 && (o->size >= 6 || o->age > 14) && o->q / o->size < p[K_SHED] * (.25f + .75f * fmaxf(ripe, t->crowd)) * (1 + 1.6f * t->crowd * clampf(1.3f - (foot - o->fy) / fmaxf(foot - top, 1) * 2, 0, 1)) && branch_off(ti, k)) { lose(t, k); n++; } }
}
static int thicken(int ti, int k) {
    Tree* t = &trees[ti]; Node* o = &t->node[k]; if (o->parent < 0 || o->want < .75f || o->jin) return 0;
    const Node* p = &t->node[o->parent]; float bx = o->x - p->x, by = o->y - p->y, l2 = bx * bx + by * by, flare = o->order ? 0 : clampf(1 - (t->base / W + 1 - o->y) / (2 + 3 * o->want), 0, 1), bd = o->want * (1 + .55f * flare * flare); int best = -1, e = (int)bd + 1;
    for (int y = (int)fminf(o->y, p->y) - e; y <= (int)fmaxf(o->y, p->y) + e; y++) for (int x = (int)fminf(o->x, p->x) - e; x <= (int)fmaxf(o->x, p->x) + e; x++) {
        if (!in_world(x, y) || x < 1 || x > W - 2 || y < 1 || y >= t->base / W + 1) continue; int c = y * W + x; if ((rock[c] && !(wood_at(ti, c) && t->node[own[c]].z < o->z - .6f) && !behind(ti, k, c)) || body_at[c]) continue;
        float ax = x + .5f - p->x, ay = y + .5f - p->y, q = clampf((ax * bx + ay * by) / l2, 0, 1), dx = ax - bx * q, dy = ay - by * q, dd = sqrtf(dx * dx + dy * dy);
        if (dd < bd && (wood_at(ti, c - 1) || wood_at(ti, c + 1) || wood_at(ti, c - W) || (y + 1 < H && wood_at(ti, c + W)))) { bd = dd; best = c; }
    }
    if (best >= 0 && wood_at(ti, best)) { mark_wood(t, k, best); return 1; }
    return best >= 0 ? lay(ti, k, best) == 1 : 0;
}

static int leaf_out(int ti, int k, int bloom) {
    Tree* t = &trees[ti]; Node* o = &t->node[k]; const float young = clampf(.3f + o->age * .2f, 0, 1); // a new shoot has few, small leaves
    if (o->dead || o->jin || !o->made || o->inner > t->p[K_LEAF_DEEP] || o->leaves >= t->p[K_LEAF_FILL] * young || k < 2) return 0;
    float a = rndf() * 6.283f, e = sqrtf(rndf()) * t->p[K_LEAF_SIZE] * young * (1 - .06f * o->fine); int x = floorf(o->x + cosf(a) * e), y = floorf(o->y + sinf(a) * e * .62f - .3f); if (x < 1 || x > W - 2 || y < 1 || y > H - 2) return 0;
    int c = y * W + x, on = wood_at(ti, c), over = veg[c] && veg_tree[c] == ti + 1; if (over && WHAT(veg_tone[c]) != OF_LEAF) return 0; if ((on && t->node[own[c]].z > o->z + U) || (!on && !veg[c] && !roomy(x, y) && !behind(ti, k, c))) return 0;
    // A nearer crown covers one further back: that leaf is this tree's now.
    if (!over && veg[c] == leafy && veg_tree[c] && WHAT(veg_tone[c]) == OF_LEAF && !trees[veg_tree[c] - 1].awake && trees[veg_tree[c] - 1].node[veg_node[c]].z + 5 < o->z && !bloom && t->sugar >= .3f && (rnd() & 1)) { Tree* e = &trees[veg_tree[c] - 1]; if (e->node[veg_node[c]].leaves > 0) e->node[veg_node[c]].leaves--; e->leaves--; t->sugar -= .3f; t->leaves++; veg_tree[c] = ti + 1; veg_node[c] = k; veg_tone[c] = OF_KIND(t->kind) | leaf_tone(o, x, y); o->leaves++; return 1; }
    if (over && t->node[veg_node[c]].z < o->z - 1.5f * U) { Node* e = &t->node[veg_node[c]]; if (e->leaves > 0) e->leaves--; } // it hides one further back
    else if (veg[c] || light[c] < .06f) return 0; else over = 0;
    int near_ = on || over; static const int N[4] = { 1, -1, W, -W }; for (int q = 0; q < 4; q++) near_ |= wood_at(ti, c + N[q]) || (veg_tree[c + N[q]] == ti + 1 && veg[c + N[q]]);
    const float costs = t->grown && t->p[K_DECID] > 0 && t->clock < .3f ? .07f : .3f; // a tree's reserves are enough to put out its whole crown again in spring
    if (!over) { if (!near_ || (!bloom && t->sugar < costs) || !pay(&t->sap, leafy)) return 0; if (!bloom) t->sugar -= costs; t->leaves++; }
    veg[c] = leafy; veg_tree[c] = ti + 1; veg_node[c] = k; veg_dry[c] = 0;
    veg_tone[c] = OF_KIND(t->kind) | leaf_tone(o, x, y) | (bloom ? OF_BLOOM << T_WHAT | (t->p[K_SEX] == BOTH_SEXES && rnd() % 4 ? T_MALE : 0) : 0); o->leaves++; return 1;
}
static void roots(int ti) {
    Tree* t = &trees[ti]; float cap = 4 + t->wood * .03f + t->leaves * .02f; const float thirst = clampf(1 - t->sap / (1 + t->wood * .004f), 0, 1);
    for (int k = t->nroots - 1; k >= 0; k--) {
        int c = t->roots[k], i = g_head[c];
        if (i < 0 || (g.fl[i] & G_HELD) || fabsf(g.vx[i]) + fabsf(g.vy[i]) > 40) { root_at[c] = 0; t->roots[k] = t->roots[--t->nroots]; continue; }
        int q_ = g_head[clampi(c / W + (int)(rnd() % 13) - 6, 0, H - 1) * W + clampi(c % W + (int)(rnd() % 13) - 6, 0, W - 1)]; if (q_ >= 0 && resting[g.cell[q_]]) i = q_; // fine root hairs drink from all round it
        float have = g.wet[i] - .06f * mat[g.mat[i]][P_PORES]; if (have <= 0 && thirst > .3f && t->nroots > MAX_ROOTS * 3 / 5 && c / W > t->base / W + 6 && (rnd() & 127) == 0) { root_at[c] = 0; t->roots[k] = t->roots[--t->nroots]; continue; } // fine roots die back where it's dry, and others grow where it isn't
        // Where it reaches rock it follows the cracks, and drinks what they hold (Rempe and Dietrich, 2018: see soak.c).
        if (thirst > 0 && c + W < CELLS && rock[c + W] && !own_tree[c + W]) { const float s = .002f * thirst; t->sap += s; poured[water] += s; }
        if (have <= 0 || t->sap >= cap) continue;
        float s = fminf(have * .06f, cap - t->sap); g.wet[i] -= s; t->sap += s; const float needs = t->leaves * .01f + t->wood * .002f; if (t->food < needs) { const float u = fminf(g.rich[i] * .004f, needs - t->food); g.rich[i] -= u; t->food += u; }
    }
    // A thirsty tree puts more into its roots than its crown, and sends them deeper, as real ones do in a drought.
    for (int more = 2 + (int)(10 * thirst); more > 0; more--) {
    if (t->nroots >= MAX_ROOTS || t->nroots > 30 + t->wood * (.8f + 1.2f * thirst) || !t->nroots || t->sugar < .2f) return;
    // Towards water and downwards, through anything loose enough.
    int c = t->roots[(rnd() & 1) ? t->nroots - 1 : rnd() % t->nroots], best = -1; if (thirst > .3f) for (int q = 0; q < 3; q++) { const int e = t->roots[rnd() % t->nroots]; if (e > c) c = e; } float bs = -1; static const int N[7] = { W, W - 1, W + 1, -1, 1, W, W };
    for (int q = 0; q < 5; q++) { int e = c + N[q], x = e % W; if (e >= CELLS - W || abs(x - c % W) > 1 || x < 1 || x > W - 2 || root_at[e] || !resting[e]) continue; int i = g_head[e], by = 0;
        for (int v = -W; v <= W; v += W) for (int u = -1; u <= 1; u++) by += root_at[e + v + u] == ti + 1; if (by > 2) continue; // roots run in threads, apart from each other
        if (mat[g.mat[i]][P_PORES] <= 0 || mat[g.mat[i]][P_LIFE] > 0) continue; float s = grain_full(i) * 1.6f + rndf() * .5f + (q < 3 ? .25f + .5f * thirst : 0) - (e / W <= t->base / W + 1 ? .5f : 0); if (s > bs) { bs = s; best = e; } }
    if (best >= 0) { root_at[best] = ti + 1; t->roots[t->nroots++] = best; t->sugar -= .1f; }
    }
}
/* Woody roots. Most of a tree's roots run just under the ground and spread wide rather than deep, a few go down from
 * them, and each keeps its own slope. A root follows the lie of the land, at a depth that wanders. It thickens with the
 * trunk, so where it's thicker than the soil over it, or the soil has washed away, it shows, as wood like any other;
 * the part inside the ground is among the grains, and only colours them. Next to the trunk they lift into its flare. */
static inline int solid_ground(int x, int y) { if (y >= H) return 1; if (y < 0) return 0; const int c = y * W + x; return firm(c) || (rock[c] && !own_tree[c]); }
/** The surface of the ground nearest a height, up or down. */
static int top_near(int x, int y) { x = clampi(x, 0, W - 1); y = clampi(y, 1, H - 1); if (solid_ground(x, y)) { for (int k = 0; k < 60 && y > 1 && solid_ground(x, y - 1); k++) y--; return y; } for (int k = 0; k < 24 && y < H - 1; k++) if (solid_ground(x, ++y)) return y; return y; }
static float lift_at(const Tree* t, float x) { const float w = t->n > 1 ? t->node[1].want : 0, d_ = fabsf(x - t->node[0].x); return w * 1.7f * expf(-d_ / (1.9f * w + .8f)); }
static int root_new(Tree* t, int parent, float x, float y, float dx, float dy, float goal, float slant, int deep) {
    if (t->nwoody >= MAX_WOODY || x < 3 || x > W - 3 || y > H - 3 || y < 4) return -1; const int k = t->nwoody++;
    t->woody[k] = (Root){ x, y, dx, dy, goal, slant, .4f, .4f + .45f * rndf(), parent, 0, 0, deep, 0 }; if (parent >= 0) t->woody[parent].kids++;
    const int c = (int)y * W + (int)x, i = g_head[c]; if (i >= 0 && resting[c] && !root_at[c] && t->nroots < MAX_ROOTS && mat[g.mat[i]][P_PORES] > 0) { root_at[c] = (int)(t - trees) + 1; t->roots[t->nroots++] = c; } // and it drinks there
    return k;
}
static void root_girth(Tree* t) {
    const float w = t->n > 1 ? t->node[1].want : .5f; for (int k = 0; k < t->nwoody; k++) t->woody[k].inner = 0;
    for (int k = t->nwoody - 1; k >= 0; k--) { const Root* o = &t->woody[k]; if (o->parent >= 0 && t->woody[o->parent].inner < o->inner + 1) t->woody[o->parent].inner = o->inner + 1; }
    for (int k = 0; k < t->nwoody; k++) { Root* o = &t->woody[k]; float r; if (o->parent < 0) r = w * (o->deep ? .6f : o->stout); else { const Root* p = &t->woody[o->parent]; r = p->r * powf((o->inner + 1.f) / (p->inner + 1.f), .8f); if (o->deep && !p->deep) r = fminf(r, p->r * .6f); } o->r = fmaxf(o->r, clampf(r, .4f, 6)); } // wood never gets thinner
}
static void woody_step(int ti) {
    Tree* t = &trees[ti]; const float w = t->n > 1 ? t->node[1].want : 0; if (w < .7f || t->leaves < 40 || t->shock > .5f || (t->sap < .2f && t->sugar < 5)) return; /* the crown comes first */ const int goal_ = 24 + (int)(t->leaves * .13f);
    if (t->nwoody < goal_ && t->nwoody < MAX_WOODY && t->sugar > 4) {
        int mains = 0; for (int k = 0; k < t->nwoody; k++) mains += t->woody[k].parent < 0;
        if (mains < 6 && mains <= t->nwoody / 11) { // out from the trunk, first to one side and then the other, some of them partly towards you or away
            const int down = mains == 2; const float s = mains & 1 ? 1 : -1; const float X = t->node[0].x + (down ? 0 : s * w * .35f);
            if (root_new(t, -1, X, t->base / W + 1.5f, down ? 0 : s * (.5f + .5f * rndf()), down ? 1 : .35f, mains < 2 ? .2f + rndf() : mains < 5 ? 1 + rndf() * 2 : 5 + rndf() * 4, 0, down) >= 0) t->sugar -= .5f;
        } else for (int tries = 0; tries < 14; tries++) {
            const int k = rnd() % t->nwoody; Root* o = &t->woody[k]; if (o->stop || o->kids > 1) continue; const int fork = o->kids == 1; if (fork && (o->inner < 6 || (rnd() & 31))) continue; 
            int deep = o->deep; float goal = clampf(o->goal + (rndf() - .49f) * 1.2f, o->goal > 3 ? 2 : -1.1f, o->goal > 3 ? 14 : 4), slant = o->slant, dx = o->dx, dy = o->dy; const float s = dx < 0 ? -1 : 1;
            if (fork) { if (!deep && rnd() % 3) { deep = 1; slant = s * (.2f + rndf() * 1.1f); } else { goal = o->goal + 3 + rndf() * 6; if (deep) slant += (rndf() - .5f) * 1.8f; dy += .5f; } }
            const float far_ = fabsf(dx) > .5f ? 1 : .6f; float wx, wy;
            if (deep) { slant = clampf(slant + (rndf() - .5f) * .7f, -1.4f, 1.4f); wx = slant + (rndf() - .5f) * 1.6f; wy = 1; } else { wx = s; const float X = o->x + s * 3; wy = clampf((top_near(X, o->y) + .5f + goal - o->y) / 3 + (rndf() - .5f) * .35f, -2.4f, 3); }
            float l = sqrtf(wx * wx + wy * wy); dx = dx * .55f + wx / l * .6f; dy = dy * .55f + wy / l * .6f; l = fmaxf(sqrtf(dx * dx + dy * dy), .01f); dx /= l; dy /= l; if (!deep && dx * s < .12f) dx = s * .12f;
            const float step = STEP_PX * far_, x = o->x + dx * step; float y = o->y + dy * step; if (x < 3 || x > W - 3 || y > H - 4) { o->stop = 1; break; }
            const int X = x, Y = y, c = Y * W + X;
            if (rock[c] && !own_tree[c]) { const int top = top_near(X, Y); if (deep || Y - top > 5) { o->stop = 1; break; } y = top - .3f; goal = fminf(goal, 0); } // over a rock, if it can climb it
            else if (!firm(c)) { int near_ = 0; for (int v = -3; v <= 3; v++) for (int u = -3; u <= 3; u++) near_ |= solid_ground(clampi(X + u, 0, W - 1), Y + v); if (!near_ || liquid_touch(x, y) > .3f) { o->stop = 1; break; } } // it won't cross open air, or water
            if (root_new(t, k, x, y, dx, dy, goal, slant, deep) >= 0) t->sugar -= .25f; break;
        }
    }
    if (!(rnd() & 7)) root_girth(t);
    // What shows is made a pixel at a time, from the ground or from wood that's already there.
    for (int q = 0, made = 0; q < 10 + t->nwoody / 12 && made < 2 && t->nwoody && t->sugar > 2; q++) {
        const int k = rnd() % t->nwoody; const Root *o = &t->woody[k], *p = o->parent >= 0 ? &t->woody[o->parent] : o; const float x1 = o->x, y1 = o->y - lift_at(t, x1), x0 = o->parent >= 0 ? p->x : t->node[0].x, y0 = (o->parent >= 0 ? p->y : t->base / W + 1.5f) - lift_at(t, x0), bx = x1 - x0, by = y1 - y0, l2 = fmaxf(bx * bx + by * by, .01f);
        float bd = o->r + .35f; int best = -1; const int e = (int)bd + 1;
        for (int y = (int)fminf(y0, y1) - e; y <= (int)fmaxf(o->y, p->y) + e; y++) for (int x = (int)fminf(x0, x1) - e; x <= (int)fmaxf(x0, x1) + e; x++) {
            if (x < 1 || x > W - 2 || y < 2 || y > H - 2) continue; const int c = y * W + x; if (rock[c] || body_at[c] || firm(c) || firm(c - W)) continue; if (!wood_at(ti, c - 1) && !wood_at(ti, c + 1) && !wood_at(ti, c + W) && !solid_ground(x, y + 1)) continue;
            float ax = x + .5f - x0, ay = y + .5f - y0, z = clampf((ax * bx + ay * by) / l2, 0, 1), dx = ax - bx * z, dy = ay - by * z; if (dy > 0 && fabsf(ax + x0 - t->node[0].x) < 3 * t->node[1].want) dy = fmaxf(dy - lift_at(t, x + .5f), 0); // the flare is solid down to the ground
            const float dd = sqrtf(dx * dx + dy * dy); if (dd < bd) { bd = dd; best = c; }
        }
        if (best >= 0 && lay(ti, 0, best) == 1) made++;
    }
}
uint8_t root_show[CELLS]; 
/** How much root there is among the grains of each pixel of ground, 0 to 255. */
static void roots_show(void) {
    memset(root_show, 0, sizeof root_show); memset(root_side, 255, sizeof root_side);
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) for (int k = 0; k < trees[i].nwoody; k++) {
        const Tree* t = &trees[i]; const Root *o = &t->woody[k], *p = o->parent >= 0 ? &t->woody[o->parent] : o; const float x1 = o->x, y1 = o->y - lift_at(t, x1), x0 = p->x, y0 = p->y - lift_at(t, x0), bx = x1 - x0, by = y1 - y0, l2 = fmaxf(bx * bx + by * by, .01f), r = o->r + .3f; const int e = (int)r + 1;
        for (int y = clampi(fminf(y0, y1) - e, 0, H - 1); y <= clampi(fmaxf(y0, y1) + e, 0, H - 1); y++) for (int x = clampi(fminf(x0, x1) - e, 0, W - 1); x <= clampi(fmaxf(x0, x1) + e, 0, W - 1); x++) {
            const float ax = x + .5f - x0, ay = y + .5f - y0, z = clampf((ax * bx + ay * by) / l2, 0, 1), dx = ax - bx * z, dy = ay - by * z, s = clampf(r - sqrtf(dx * dx + dy * dy) + .5f, 0, 1) * clampf(.55f + r * .3f, 0, 1); uint8_t* at = &root_show[y * W + x]; if (s * 255 > *at) *at = s * 255; const int side = clampf(120 + dy / r * 95 + fabsf(dx) / r * 20, 0, 254); if (s > .3f && side < root_side[y * W + x]) root_side[y * W + x] = side;
        }
    }
}
int root_wood(int c) { return own_tree[c] && rock[c] && !own[c]; }
/** The tree has gone, and its bare roots are dead wood lying where they were. */
static void roots_die(int ti) {
    static Lump l; static uint8_t tone[LN][LN], part[LN][LN]; static int size[256];
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && root_wood(c)) {
        const int X = clampi(c % W - 12, 0, W - LN), Y = clampi(c / W - 2, 0, H - LN); int n = 0; memset(&l, 0, sizeof l);
        for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) { const int e = (Y + v) * W + X + u; if (own_tree[e] == ti + 1 && root_wood(e)) { l.px[v][u] = 1; tone[v][u] = rock_shade[e]; rock[e] = 0; own_tree[e] = 0; ground_changed(X + u, Y + v); n++; } }
        if (!n) continue; const int i = n >= CHIP && lump_parts(&l, part, size) == 1 ? body_new(X + LN / 2, Y + LN / 2, 0, &l, timber, 0) : -1;
        if (i >= 0) { memcpy(b[i].tone, tone, sizeof tone); b[i].of = trees[ti].kind + 1; memset(b[i].girth, 160, sizeof b[i].girth); b[i].toned = 1; b[i].lying = 1; body_reweigh(i); } else for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (l.px[v][u]) chip(X + u + .5f, Y + v + .5f, 0, 0, timber);
    }
}
static void tree_end(int ti) {
    Tree* t = &trees[ti]; roots_die(ti); vapour += t->sap; food_dead += t->food; t->food = 0; t->used = 0;
    for (int c = 0; c < CELLS; c++) { if (root_at[c] == ti + 1) root_at[c] = 0; if (veg_tree[c] == ti + 1) { t->leaves++; leaf_off(c, 1); } if (own_tree[c] == ti + 1) { own_tree[c] = 0; if (rock[c]) { rock[c] = 0; ground_changed(c % W, c / W); chip(c % W + .5f, c / W + .5f, 0, 0, timber); } } }
}

/** Puts a grain, just as it is, in another empty cell. */
static void grain_to(int i, int z) { int tone = g.shade[i], m = g.mat[i]; float wet = g.wet[i], fine = g.silt[i], dry = g.spare[i], warm = g.temp[i], rich = g.rich[i]; grain_drop(i); int q = grain_new(z % W + .5f, z / W + .5f, m); if (q >= 0) { g.shade[q] = tone; g.wet[q] = wet; g.silt[q] = fine; g.spare[q] = dry; g.temp[q] = warm; g.rich[q] = rich; food_loose -= rich; } }
static void grain_swap(int i, int j) { const int a = g.cell[i], e = g.cell[j]; g.cell[i] = e; g.cell[j] = a; g_head[e] = i; g_head[a] = j; float t = g.x[i]; g.x[i] = g.x[j]; g.x[j] = t; t = g.y[i]; g.y[i] = g.y[j]; g.y[j] = t; }
/** Moves the grain in a cell out of the way, to the nearest space. */
static int make_way(int c) {
    if (g_head[c] < 0 || light_grain(g_head[c]) || grain_shove(g_head[c], 0, -1, 0, 0)) return 1; int z = -1; float bd = 1e9f;
    for (int v = -10; v <= 10; v++) for (int u = -10; u <= 10; u++) { int X = c % W + u, Y = c / W + v; float e = u * u + v * v; if (e < bd && in_world(X, Y) && bare(Y * W + X) && !own_tree[Y * W + X]) { bd = e; z = Y * W + X; } }
    if (z < 0) return 0; grain_to(g_head[c], z); return 1;
}

/** Turns a standing tree into jointed solids. `held` says whether its roots still hold it. With `limb`, only that branch
 * and all beyond it: it falls, and the tree goes on standing. */
static void wake_limb(int ti, int held, int limb) {
    Tree* t = &trees[ti]; if (t->awake) return; take_shape(ti);
    static Lump lumps[MAX_SEGS]; static struct { int up, body, node; float x, y, thick, len, x0, y0, x1, y1; int ox, oy, linked, n; } s[MAX_SEGS]; static short seg[MAX_NODES]; static float far_[MAX_NODES]; int ns = 0; static uint8_t in_[MAX_NODES]; for (int k = 0; k < t->n; k++) in_[k] = !limb || k == limb || (k > limb && in_[t->node[k].parent]);
    // A few nodes to each piece, never more than fit in one lump, with their leaves. Thick wood goes first, in the longest
    // pieces that fit, so a felled trunk is a log; then what grows from it.
    const float m = t->p[K_LEAF_SIZE] + 1;
    for (int k = 0; k < t->n; k++) seg[k] = -1;
    for (int thin = 0; thin < 2; thin++) for (int k = 0; k < t->n; k++) {
        Node* o = &t->node[k]; if (o->dead || !in_[k] || seg[k] >= 0 || (!thin && k != limb && (o->want < 1.1f || seg[o->parent] < 0))) continue;
        int p = o->parent < 0 ? -1 : seg[o->parent]; float e = fmaxf(o->inner > t->p[K_LEAF_DEEP] ? o->want : m, 1.5f), x0 = o->x - e, x1 = o->x + e, y0 = o->y - e, y1 = o->y + e;
        int join = p >= 0 && !o->cut && far_[o->parent] < (thin ? 13 : 27); if (join) { float a = fminf(x0, s[p].x0), c = fmaxf(x1, s[p].x1), f = fminf(y0, s[p].y0), h = fmaxf(y1, s[p].y1); join = c - a < LN - 3 && h - f < LN - 3; if (join || ns == MAX_SEGS) { s[p].x0 = a; s[p].x1 = c; s[p].y0 = f; s[p].y1 = h; join = 1; } }
        if (join) { seg[k] = p; far_[k] = far_[o->parent] + STEP_PX; continue; }
        if (ns == MAX_SEGS) continue;
        seg[k] = ns; far_[k] = 0; const Node* q = o->parent >= 0 ? &t->node[o->parent] : o;
        s[ns].up = p; s[ns].linked = p >= 0 && !o->cut; s[ns].node = k; s[ns].x = q->x; s[ns].y = q->y; s[ns].thick = o->want; s[ns].n = 0; s[ns].body = -1;
        s[ns].x0 = fminf(x0, q->x - 1); s[ns].x1 = fmaxf(x1, q->x + 1); s[ns].y0 = fminf(y0, q->y - 1); s[ns].y1 = fmaxf(y1, q->y + 1); ns++;
    }
    for (int k = 0; k < ns; k++) { s[k].ox = floorf((s[k].x0 + s[k].x1) / 2); s[k].oy = floorf((s[k].y0 + s[k].y1) / 2); memset(&lumps[k], 0, sizeof(Lump)); }
#define IN(k, c, u, v) (u = (c) % W - s[k].ox + LN / 2, v = (c) / W - s[k].oy + LN / 2, u >= 0 && v >= 0 && u < LN && v < LN)
    int u, v;
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && rock[c] && in_[own[c]] && !(held && !own[c])) { // bare roots stay in the ground if they hold
        int k = seg[own[c]]; if (limb) wounded(ti, c, in_); rock[c] = 0; if (limb) t->wood--; ground_changed(c % W, c / W);
        if (k >= 0 && IN(k, c, u, v)) { lumps[k].px[v][u] = 1; lumps[k].r[v][u] = rock_r[c]; lumps[k].d[v][u] = rock_d[c]; s[k].n++; } else { chip(c % W + .5f, c / W + .5f, 0, 0, timber); own_tree[c] = 0; }
    }
    t->group = group_new();
    for (int k = 0; k < ns; k++) {
        int up = s[k].up >= 0 ? s[s[k].up].body : -1;
        if (s[k].n) s[k].body = body_new(s[k].ox, s[k].oy, 0, &lumps[k], timber, t->group); else if (s[k].linked) s[k].body = up;
        int i = s[k].body; if (i < 0 || !s[k].n) { if (i < 0) for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (lumps[k].px[y][x]) chip(s[k].ox + x - LN / 2, s[k].oy + y - LN / 2, 0, 0, timber); continue; }
        b[i].tree = ti + 1; b[i].of = t->kind + 1; b[i].hx = s[k].ox; b[i].hy = s[k].oy; b[i].toned = 1; b[i].shown = 1; b[i].sx = b[i].hx; b[i].sy = b[i].hy; b[i].sa = 0; b[i].rooted = held && k == 0; { const Node *e = &t->node[s[k].node], *a = e->parent >= 0 ? &t->node[e->parent] : e; b[i].grown = fabsf(e->y - a->y) >= fabsf(e->x - a->x); b[i].gx = s[k].ox; b[i].gy = s[k].oy; b[i].seed = 900 + ti; } body_borne(i, held); // a branch grew holding its own weight: only what's extra strains it
        if (s[k].linked && up >= 0 && up != i) limb_link(up, i, s[k].x, s[k].y, s[k].thick / 3);
    }
    if (held && ns && s[0].body >= 0) limb_root(s[0].body, t->node[0].x, t->node[0].y, 1 + t->nroots * .05f, t->node[1].want / 3);
    for (int c = 0; c < CELLS; c++) {
        if (own_tree[c] == ti + 1 && in_[own[c]] && !rock[c]) { int k = seg[own[c]], i = k >= 0 ? s[k].body : -1; if (limb) own_tree[c] = 0; if (i >= 0 && s[k].n && IN(k, c, u, v)) { b[i].tone[v][u] = rock_shade[c]; b[i].damp[v][u] = rock_damp[c]; b[i].moss[v][u] = rock_moss[c]; b[i].mud[v][u] = rock_mud[c]; b[i].jin[v][u] = t->node[own[c]].jin; b[i].worn[v][u] = rock_worn[c]; b[i].lich[v][u] = rock_lich[c]; b[i].girth[v][u] = GIRTH(t->node[own[c]]); } }
        if (veg_tree[c] == ti + 1 && veg[c] && in_[veg_node[c]]) {
            int k = seg[veg_node[c]], i = k >= 0 && s[k].n ? s[k].body : -1;
            if (i >= 0 && IN(k, c, u, v)) { if (veg[c] != leafy) { leaf_off(c, 1); continue; } /* fruit shakes loose */ b[i].leaf[v][u] = 1; b[i].leaf_tone[v][u] = veg_tone[c]; b[i].leaf_dry[v][u] = veg_dry[c]; b[i].leaves++; veg[c] = 0; veg_tree[c] = 0; if (limb) t->leaves--; } else leaf_off(c, 1);
        }
    }
    if (limb) { for (int k = 0; k < ns; k++) if (s[k].body >= 0 && s[k].n) loosen(s[k].body); for (int k = limb; k < t->n; k++) if (in_[k]) t->node[k].leaves = 0; solids_raster(); return; }
    for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0;
    for (int k = 0; k < ns; k++) if (s[k].body >= 0 && s[k].n) body_reweigh(s[k].body);
    for (int k = 0; k < t->n; k++) if (seg[k] >= 0) t->node[k].leaves = -1 - s[seg[k]].body; // which body it's in, until it stands again. One wholly behind others goes with what it grows from
    t->awake = 1; t->stuck = 0; t->still = t->eased = 0; t->rest = 0; t->dirty = 0;
    solids_raster();
    if (t->hit > 0) { int i = body_pick(t->hx, t->hy, 8); if (i >= 0 && b[i].tree == ti + 1) { float w = b[i].n * mat[timber][P_DENSITY], sp = fminf(sqrtf(2 * t->hit / (w * 1.2e-6f)) * .3f, 160); body_impulse(i, t->hx, t->hy, t->hnx * w * sp, t->hny * w * sp); } }
    t->hit = 0;
}
/** Settled back exactly where it grew: it's fixed wood again, pixel for pixel. */
static int stand(int ti, const int* in, int n) {
    Tree* t = &trees[ti];
    for (int q = 0; q < n; q++) { const Body* o = &b[in[q]]; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) { int x = o->hx + u - LN / 2, y = o->hy + v - LN / 2, c = y * W + x; if (!in_world(x, y) || rock[c] || own_tree[c] != ti + 1) return 0; if (!make_way(c)) return 0; } }
    t->wood = 0; static uint8_t kept[CELLS]; memset(kept, 0, sizeof kept);
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1) { if (root_wood(c)) { kept[c] = 1; t->wood++; } else rock[c] = 0; }
    for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0;
    for (int q = 0; q < n; q++) {
        Body* o = &b[in[q]];
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) { int x = o->hx + u - LN / 2, y = o->hy + v - LN / 2, c = y * W + x; if (o->k.px[v][u]) { rock[c] = timber; rock_shade[c] = o->tone[v][u]; rock_r[c] = o->k.r[v][u]; rock_d[c] = o->k.d[v][u]; rock_damp[c] = o->damp[v][u]; rock_moss[c] = o->moss[v][u]; rock_mud[c] = o->mud[v][u]; rock_worn[c] = o->worn[v][u]; rock_lich[c] = o->lich[v][u]; kept[c] = 1; t->wood++; ground_changed(x, y); } }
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
/** How much of the tree's light-gathering goes with a branch, 0 to 1. */
static float share_of(const Tree* t, int k) { static uint8_t in[MAX_NODES]; memset(in, 0, sizeof in); in[k] = 1; int own_ = 0, all = 0; for (int q = 1; q < t->n; q++) if (!t->node[q].dead) { if (q > k && in[t->node[q].parent]) in[q] = 1; int leafy_ = t->node[q].inner <= t->p[K_LEAF_DEEP]; all += leafy_; own_ += in[q] && leafy_; } return all ? (float)own_ / all : 0; }
/** A branch has gone: its tip no longer holds back the buds behind the cut. */
static void bury(Tree* t, int k) {
    const float share = share_of(t, k); int p = t->node[k].parent, was_main = p >= 0 && t->node[p].main == k; lose(t, k); t->shock = fminf(t->shock + share, 1.5f); t->hurt = fmaxf(t->hurt, 3 + 12 * share); if (p <= 0) return;
    if (was_main) t->node[p].blunt = 1;
    for (int q = 0, order = t->node[p].order; q < 6 && p > 0; q++, p = t->node[p].parent) {
        Node* o = &t->node[p]; if (o->order == order && o->fine < 5) o->fine++;
        // Most conifers can only bud where they still have needles; other trees wake old buds too.
        if (q < 3 && (t->p[K_BACK] > 0 || o->inner <= t->p[K_LEAF_DEEP] + 2) && (q || was_main)) o->wake = 5;
        o->age = 1; if (!o->kids) o->used = 0;
    }
}
static void tidy(Tree* t) { // forget dead nodes, keeping parents before children
    static short to[MAX_NODES]; int n = 0, ti = t - trees; for (int k = 0; k < t->n; k++) { if (t->node[k].dead) { to[k] = -1; continue; } to[k] = n; Node o = t->node[k]; if (o.parent >= 0) o.parent = to[o.parent]; t->node[n++] = o; }
    for (int k = 0; k < n; k++) if (t->node[k].main >= 0) t->node[k].main = to[t->node[k].main];
    if (n == t->n) return; t->n = n;
    for (int c = 0; c < CELLS; c++) { if (own_tree[c] == ti + 1) {
        int k = to[own[c]];
        if (k < 0 && rock[c]) { // its branch has gone: it's part of another that crosses it, or it falls
            float bd = 1e9f; for (int q = 1; q < n; q++) { const Node* o = &t->node[q]; float dx = o->x - c % W - .5f, dy = o->y - c / W - .5f, e = sqrtf(dx * dx + dy * dy) - fmaxf(o->want, 1); if (e < bd) { bd = e; k = q; } }
            if (bd > .6f) { rock[c] = 0; own_tree[c] = 0; t->wood--; ground_changed(c % W, c / W); chip(c % W + .5f, c / W + .5f, 0, 0, timber); }
        }
        own[c] = k < 0 ? 0 : k;
    } if (veg_tree[c] == ti + 1 && veg[c]) { int k = to[veg_node[c]]; veg_node[c] = k < 0 ? 0 : k; if (k < 0) leaf_off(c, 1); } }
}
/* A tree's shape is where its nodes are. When that changes for good, because a branch has set in a wire or
 * the whole tree has come to rest leaning, its nodes take their new places and its wood is laid again on
 * the grid there, pixel for pixel. Where turning it makes two pixels share a place, one fills a gap
 * somewhere else; if there's none, its matter goes back to the tree. */
typedef struct { int c; short k; uint32_t tone; uint8_t dry; float damp, moss, mud; uint8_t worn, lich; } Bit;
static Bit bits[24000], greens[24000]; static int nbits, ngreens;
static void lay_again(int ti) {
    Tree* t = &trees[ti]; int spare = 0; t->wood = t->leaves = 0; for (int c = 0; c < CELLS; c++) t->wood += own_tree[c] == ti + 1 && root_wood(c); for (int k = 0; k < t->n; k++) t->node[k].leaves = 0;
#define FILL(C, K) (rock[C] = timber, rock_r[C] = rock_d[C] = 0, rock_damp[C] = rock_moss[C] = rock_mud[C] = 0, rock_worn[C] = rock_lich[C] = 0, own_tree[C] = ti + 1, mark_wood(t, K, C), t->wood++, ground_changed((C) % W, (C) / W))
    for (int q = 0; q < nbits; q++) {
        const Bit* e = &bits[q]; const int c = e->c; if (c < 0) { spare++; continue; }
        if (rock[c] && own_tree[c] == ti + 1) { spare++; if (t->node[e->k].z > t->node[own[c]].z) { own[c] = e->k; rock_shade[c] = e->tone; } continue; }
        if (rock[c] || body_at[c] || !make_way(c)) { spare++; continue; } if (veg[c] && !veg_tree[c]) overgrow(c % W, c / W);
        FILL(c, e->k); rock_shade[c] = e->tone; rock_damp[c] = e->damp; rock_moss[c] = e->moss; rock_mud[c] = e->mud; rock_worn[c] = e->worn; rock_lich[c] = e->lich;
    }
    for (int k = 1; k < t->n; k++) if (t->node[k].made && !t->node[k].dead) { int c[16], n = spine(t, k, c); for (int z = 0; z < n; z++) if (in_world(c[z] % W, c[z] / W) && !wood_at(ti, c[z])) { if (spare > 0 && !rock[c[z]] && !body_at[c[z]] && make_way(c[z])) { if (veg[c[z]] && !veg_tree[c[z]]) overgrow(c[z] % W, c[z] / W); FILL(c[z], k); spare--; } else t->node[k].made = 0; } }
    for (int q = 0; q < nbits && spare > 0; q++) for (int e = 0; e < 4 && spare > 0; e++) { static const int N[4] = { 1, -1, W, -W }; const int c = bits[q].c + N[e]; if (bits[q].c < 0 || c < W || c >= CELLS - W || rock[c] || !bare(c)) continue; if (wood_at(ti, c - 1) + wood_at(ti, c + 1) + wood_at(ti, c - W) + wood_at(ti, c + W) >= 3) { FILL(c, bits[q].k); spare--; } }
    while (spare-- > 0) unmake(timber, &t->sap);
#undef FILL
    for (int q = 0; q < ngreens; q++) {
        const Bit* e = &greens[q]; const int c = e->c; if (c < 0 || (rock[c] && !own_tree[c]) || firm(c) || body_at[c] || (veg[c] && veg_tree[c])) { unmake(leafy, &t->sap); continue; } if (veg[c]) overgrow(c % W, c / W);
        if (veg[c]) { unmake(leafy, &t->sap); continue; } veg[c] = leafy; veg_tree[c] = ti + 1; veg_node[c] = e->k; veg_tone[c] = e->tone; veg_dry[c] = e->dry; t->node[e->k].leaves++; t->leaves++;
    }
    // Where each main branch leaves the trunk, and which way everything points now.
    for (int k = 1; k < t->n; k++) { Node* o = &t->node[k]; const Node* p = &t->node[o->parent]; if (o->order == 1 && p->order == 0) { o->fx = p->x; o->fy = p->y; } else if (o->order) { o->fx = p->fx; o->fy = p->fy; } o->bear = 0; }
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && !rock[c]) own_tree[c] = 0;
}
/** The shape it was wired to becomes the shape it is. */
static void take_shape(int ti) {
    Tree* t = &trees[ti]; t->bent = 0; static float x[MAX_NODES], y[MAX_NODES], a[MAX_NODES]; float most = 0; x[0] = t->node[0].x; y[0] = t->node[0].y; a[0] = 0;
    for (int k = 1; k < t->n; k++) { const Node *o = &t->node[k], *p = &t->node[o->parent]; const float X = o->x - p->x, Y = o->y - p->y; a[k] = a[o->parent] + o->set; const float C = cosf(a[k]), Q = sinf(a[k]); x[k] = x[o->parent] + X * C - Y * Q; y[k] = y[o->parent] + X * Q + Y * C; most = fmaxf(most, fabsf(a[k])); }
    if (most < .01f) return; nbits = ngreens = 0;
#define MOVED(c, k) ({ const Node* o_ = &t->node[k]; const float C_ = cosf(a[k]), Q_ = sinf(a[k]), X_ = (c) % W + .5f - o_->x, Y_ = (c) / W + .5f - o_->y; const int x_ = floorf(x[k] + X_ * C_ - Y_ * Q_), y_ = floorf(y[k] + X_ * Q_ + Y_ * C_); in_world(x_, y_) ? y_ * W + x_ : -1; })
    for (int c = 0; c < CELLS; c++) {
        if (own_tree[c] == ti + 1 && !root_wood(c)) { if (rock[c]) { const int k = own[c]; if (nbits < 24000) bits[nbits++] = (Bit){ MOVED(c, k), k, rock_shade[c], 0, rock_damp[c], rock_moss[c], rock_mud[c], rock_worn[c], rock_lich[c] }; rock[c] = 0; ground_changed(c % W, c / W); } own_tree[c] = 0; }
        if (veg_tree[c] == ti + 1 && veg[c]) { if (veg[c] != leafy) { leaf_off(c, 1); continue; } const int k = veg_node[c]; if (ngreens < 24000) greens[ngreens++] = (Bit){ MOVED(c, k), k, veg_tone[c], veg_dry[c] }; veg[c] = 0; veg_tree[c] = 0; }
    }
    for (int k = 1; k < t->n; k++) { Node* o = &t->node[k]; const float C = cosf(a[k]), Q = sinf(a[k]), X = o->dx, Y = o->dy; o->dx = X * C - Y * Q; o->dy = X * Q + Y * C; o->x = x[k]; o->y = y[k]; o->ang -= o->set; o->set = 0; }
    lay_again(ti);
}
/** A tree that was pulled into solids and can't go back stands again as it is. */
static int settled;
static void settle(int ti, const int* in, int n) {
    settled++;
    Tree* t = &trees[ti]; nbits = ngreens = 0; static short at[MAX_NODES]; static short to_[MAX_BODIES]; for (int i = 0; i < MAX_BODIES; i++) to_[i] = 0; for (int q = 0; q < n; q++) to_[in[q]] = 1;
    static struct { float ox, oy, c, s; int hx, hy; } was[MAX_BODIES];
#define PLACE(i, X, Y) ({ const float x_ = was[i].ox + (X) * was[i].c - (Y) * was[i].s, y_ = was[i].oy + (X) * was[i].s + (Y) * was[i].c; in_world(floorf(x_), floorf(y_)) ? (int)floorf(y_) * W + (int)floorf(x_) : -1; })
    for (int q = 0; q < n; q++) { const int i = in[q]; Body* o = &b[i]; was[i].ox = o->ox; was[i].oy = o->oy; was[i].c = o->c; was[i].s = o->s; was[i].hx = o->hx; was[i].hy = o->hy; }
    for (int k = 0; k < t->n; k++) { const int i = -t->node[k].leaves - 1; at[k] = i >= 0 && i < MAX_BODIES && to_[i] ? i : t->node[k].parent >= 0 ? at[t->node[k].parent] : -1; }
    for (int q = 0; q < n; q++) {
        const int i = in[q]; Body* o = &b[i];
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) {
            const int hx = o->hx + u - LN / 2, hy = o->hy + v - LN / 2, h = in_world(hx, hy) ? hy * W + hx : -1; const float X = u + .5f - LN / 2, Y = v + .5f - LN / 2;
            if (o->k.px[v][u] && nbits < 24000) bits[nbits++] = (Bit){ PLACE(i, X, Y), h >= 0 && own_tree[h] == ti + 1 && own[h] < t->n ? own[h] : 1, o->tone[v][u], 0, o->damp[v][u], o->moss[v][u], o->mud[v][u], o->worn[v][u], o->lich[v][u] };
            if (o->leaf[v][u] && ngreens < 24000) { int k = 1; float bd = 1e9f; for (int z = 1; z < t->n; z++) if (!t->node[z].dead) { const float a = t->node[z].x - hx - .5f, e = t->node[z].y - hy - .5f, l = a * a + e * e; if (l < bd) { bd = l; k = z; } } greens[ngreens++] = (Bit){ PLACE(i, X, Y), k, o->leaf_tone[v][u], o->leaf_dry[v][u] }; o->leaf[v][u] = 0; o->leaves--; }
        }
    }
    for (int k = 1; k < t->n; k++) if (at[k] >= 0) { Node* o = &t->node[k]; const int i = at[k]; const float X = o->x - was[i].hx, Y = o->y - was[i].hy, dx = o->dx, dy = o->dy; o->x = clampf(was[i].ox + X * was[i].c - Y * was[i].s, 1, W - 1); o->y = clampf(was[i].oy + X * was[i].s + Y * was[i].c, 1, H - 1); o->dx = dx * was[i].c - dy * was[i].s; o->dy = dx * was[i].s + dy * was[i].c; o->ang = o->spin = o->set = 0; }
    for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && !root_wood(c)) { own_tree[c] = 0; }
    for (int q = 0; q < n; q++) body_drop(in[q]); solids_raster(); t->awake = 0; t->rest = 0; t->stuck = 0; lay_again(ti); tidy(t);
}
static void loosen(int i) { b[i].tree = 0; b[i].lying = 1; body_borne(i, 0); b[i].rooted = 0; body_reweigh(i); }
static void sway(int ti) {
    Tree* t = &trees[ti]; static int in[MAX_BODIES]; static uint8_t is[MAX_BODIES]; int n = 0, ground = 0, base = -1;
    for (int k = 0; k < t->n && base < 0; k++) if (!t->node[k].dead && t->node[k].leaves < 0) base = -t->node[k].leaves - 1;
    if (base >= 0 && base < MAX_BODIES && b[base].used && b[base].tree == ti + 1) n = limbs(base, in, &ground); else n = 0;
    memset(is, 0, sizeof is); if (ground) for (int q = 0; q < n; q++) is[in[q]] = 1;
    int lost = 0; for (int i = 0; i < body_top; i++) if (b[i].used && b[i].tree == ti + 1 && !is[i]) { loosen(i); lost = 1; }
    if (!ground) { for (int k = 0; k < t->n; k++) t->node[k].leaves = 0; t->leaves = 0; tree_end(ti); return; }
    if (lost) for (int k = 1; k < t->n; k++) { int i = -t->node[k].leaves - 1; if (!t->node[k].dead && t->node[k].made && (i < 0 || i >= MAX_BODIES || !is[i])) bury(t, k); }
    int home = 1; for (int q = 0; q < n && home; q++) { const Body* o = &b[in[q]]; float near_ = o->n < 12 && t->rest > 2 ? 1.4f : .45f + .09f * t->rest; home = !o->held && fabsf(o->ox - o->hx) < near_ && fabsf(o->oy - o->hy) < near_ && fabsf(o->s) < (near_ > 1 ? .6f : .035f) && o->c > 0 && fabsf(o->vx) + fabsf(o->vy) < 6; }
    // Springs do the last of the way back slowly: don't let it doze off just before it's there.
    for (int q = 0; q < n && !home; q++) { const Body* o = &b[in[q]]; if (!o->held && fabsf(o->ox - o->hx) < 2 && fabsf(o->oy - o->hy) < 2) body_borne(in[q], 1); }
    // Living wood remembers how it grew: left alone, it eases back, a little harder the longer it takes.
    int calm = 1; for (int q = 0; q < n; q++) { const Body* o = &b[in[q]]; calm &= !o->held && fabsf(o->vx) + fabsf(o->vy) < 12 && fabsf(o->ox - o->hx) + fabsf(o->oy - o->hy) < 14; }
    t->rest = home ? t->rest : calm ? fminf(t->rest + EVERY * DT, 6) : 0;
    // A low branch may have litter or soil where it used to be: it works its way back through that.
    if ((t->rest > 2.5f) != t->eased && (t->rest > 2.5f || !home)) { t->eased = !t->eased; for (int q = 0; q < n; q++) if (in[q] != base) { b[in[q]].rooted = t->eased; body_reweigh(in[q]); } }
    if (t->rest > 1) for (int q = 0; q < n; q++) { const Body* o = &b[in[q]]; float k = o->n * mat[timber][P_DENSITY] * t->rest * 3; body_impulse(in[q], o->mx, o->my, clampf(o->hx - o->ox, -3, 3) * k, clampf(o->hy - o->oy, -3, 3) * k); }
    t->still = home ? t->still + 1 : 0;
    // If it can't, because it's loaded, leaning on something or its roots have shifted, then this is its shape now, and it goes on growing from here.
    int quiet = 1; for (int q = 0; q < n; q++) { const Body* o = &b[in[q]]; if (o->held) { t->stuck = 0; quiet = 0; } quiet &= fabsf(o->vx) + fabsf(o->vy) < 25; }
    if (!home) t->stuck = fmaxf(t->stuck + (quiet ? 1 : -.5f) * EVERY * DT, 0); if (t->stuck > 9) { settle(ti, in, n); return; }
    if (t->still > 4 && stand(ti, in, n)) tidy(t);
}
/** A shaded branch comes away and falls, leaves and all. */
static int branch_off(int ti, int k) {
    Tree* t = &trees[ti]; static uint8_t in[MAX_NODES]; memset(in, 0, sizeof in); in[k] = 1; for (int q = k + 1; q < t->n; q++) if (in[t->node[q].parent]) in[q] = 1;
    int x0 = W, x1 = -1, y0 = H, y1 = -1, n = 0; for (int c = 0; c < CELLS; c++) if (own_tree[c] == ti + 1 && rock[c] && in[own[c]]) { int x = c % W, y = c / W; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; n++; }
    if (n && (x1 - x0 > LN - 3 || y1 - y0 > LN - 3)) return 0; // still too much of a limb to drop whole
    static Lump l; static uint8_t tone[LN][LN], pale[LN][LN], girth_[LN][LN], worn_[LN][LN], lich_[LN][LN]; memset(girth_, 0, sizeof girth_); memset(&l, 0, sizeof l); memset(pale, 0, sizeof pale); int ox = (x0 + x1 + 1) / 2, oy = (y0 + y1 + 1) / 2;
    for (int c = 0; c < CELLS && n; c++) if (own_tree[c] == ti + 1 && rock[c] && in[own[c]]) { int u = c % W - ox + LN / 2, v = c / W - oy + LN / 2; l.px[v][u] = 1; tone[v][u] = rock_shade[c]; pale[v][u] = t->node[own[c]].jin; girth_[v][u] = GIRTH(t->node[own[c]]); worn_[v][u] = rock_worn[c]; lich_[v][u] = rock_lich[c]; wounded(ti, c, in); rock[c] = 0; own_tree[c] = 0; t->wood--; ground_changed(c % W, c / W); }
    static uint8_t part[LN][LN]; static int size[256]; int i = n >= CHIP && lump_parts(&l, part, size) == 1 ? body_new(ox, oy, 0, &l, timber, 0) : -1;
    if (i >= 0) { memcpy(b[i].tone, tone, sizeof tone); memcpy(b[i].jin, pale, sizeof pale); memcpy(b[i].girth, girth_, sizeof girth_); memcpy(b[i].worn, worn_, sizeof worn_); memcpy(b[i].lich, lich_, sizeof lich_); b[i].of = t->kind + 1; b[i].toned = 1; b[i].lying = 1; body_reweigh(i); } else for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (n && l.px[v][u]) chip(ox + u - LN / 2 + .5f, oy + v - LN / 2 + .5f, 0, 0, timber);
    for (int c = 0; c < CELLS; c++) if (veg_tree[c] == ti + 1 && veg[c] && in[veg_node[c]]) {
        int u = c % W - ox + LN / 2, v = c / W - oy + LN / 2; if (i < 0 || veg[c] != leafy || u < 0 || v < 0 || u >= LN || v >= LN) { leaf_off(c, 1); continue; }
        b[i].leaf[v][u] = 1; b[i].leaf_tone[v][u] = veg_tone[c]; b[i].leaf_dry[v][u] = veg_dry[c]; b[i].leaves++; veg[c] = 0; veg_tree[c] = 0; t->leaves--; // it falls with its leaves on
    }
    t->shed = 1; return 1;
}
/** What the shears are on: the branch in front, of those in reach. Everything beyond the cut goes with it. */
static int cut_node;
static int shears_find(float x, float y, float reach, int* node) {
    int found = -1; float bd = 1e9f; const int e = (int)reach + 1;
    for (int v = -e; v <= e; v++) for (int u = -e; u <= e; u++) {
        int X = (int)x + u, Y = (int)y + v; if (!in_world(X, Y)) continue; int c = Y * W + X; float dd = u * u + v * v; if (dd > reach * reach) continue;
        // Wood shows between the leaves, and is what you're usually after.
        int ti = own_tree[c] && rock[c] ? own_tree[c] - 1 : -1, k = ti >= 0 ? own[c] : 0; if (ti < 0 && veg[c] && veg_tree[c]) { ti = veg_tree[c] - 1; k = veg_node[c]; dd += 1.5f; }
        if (ti < 0 || dd >= bd || trees[ti].awake || k <= 0 || k >= trees[ti].n || trees[ti].node[k].dead) continue; bd = dd; found = ti; *node = k < 2 ? 2 : k;
    }
    return found >= 0 && *node < trees[found].n ? found : -1;
}
/* Where a bonsai grower would think about cutting. These are the usual guidelines, turned into
 * reasons to take a branch off: branches start a third of the way up; no two at the same height, or
 * one straight above another, with the gaps closing towards the top; none that cross the trunk, or
 * point at you low down; and a broad, lopsided dome for an outline, its two sides about 62 to 38, so the
 * top and the outside are trimmed most. Never more than the tree can spare. They're only suggestions. */
enum { TIPS = 5 };
static struct { int node; float x, y, shown; } tip[TIPS]; static int tip_wait, tip_jin; // tip_jin: suggestions for stripping, not cutting
/* The shears' own place: at the pointer, or drawn smoothly on to a suggestion and held there. */
static struct { int on; float x, y, tx, ty, w; } snap_;
static void suggest_(int ti) {
    Tree* t = &trees[ti]; ntip = 0; if (t->awake || t->n < 24 || t->shock > .3f) return;
    static float why[MAX_NODES]; static short leafs[MAX_NODES], tipn[MAX_NODES], first[60]; int all = 0, nf = 0; const float foot = t->base / W + 1, fx = t->node[0].x; float top = H, topx = fx;
    for (int k = 0; k < t->n; k++) { const Node* o = &t->node[k]; why[k] = 0; leafs[k] = !o->dead && o->inner <= t->p[K_LEAF_DEEP]; all += leafs[k]; tipn[k] = k; if (!o->dead && o->made && o->y < top) { top = o->y; topx = o->x; } }
    for (int k = t->n - 1; k > 0; k--) { int p = t->node[k].parent; leafs[p] += leafs[k]; if (t->node[p].main == k || tipn[p] == p) tipn[p] = tipn[k]; }
    const float tall = foot - top; if (tall < 12 || !all) return;
    for (int k = 1; k < t->n && nf < 60; k++) if (!t->node[k].dead && t->node[k].made && t->node[k].order == 1 && t->node[t->node[k].parent].order == 0) first[nf++] = k;
    // The side with the lowest strong branch is the way the tree faces.
    int low = -1, strong = 0; for (int q = 0; q < nf; q++) { const Node* o = &t->node[first[q]]; if (leafs[first[q]] * 12 < all) continue; strong++; if (foot - o->fy >= tall * .28f && (low < 0 || o->fy > t->node[low].fy)) low = first[q]; }
    const float way = low >= 0 && t->node[tipn[low]].x < t->node[low].fx ? -1 : 1;
#define SIDE(k) (t->node[tipn[k]].x > t->node[k].fx ? 1 : -1)
    for (int q = 0; q < nf; q++) {
        int k = first[q]; const Node *o = &t->node[k], *e = &t->node[tipn[k]]; float up = (foot - o->fy) / tall; int s = SIDE(k);
        if (up < .3f && strong > 2) why[k] += .8f + (.3f - up) * 2;                                 // too low on the trunk
        if (up < .66f && e->z - o->z > 5 && fabsf(e->x - o->fx) < 4) why[k] += .5f;                      // straight at you
        if (o->size > 3 && (o->dx > 0 ? -1 : 1) * (e->x - o->fx) > 2.5f) why[k] += .7f;                 // back across the trunk
        for (int r = 0; r < nf && strong > 3; r++) if (r != q) {
            int j = first[r]; const Node* a = &t->node[j]; float gap = fabsf(a->fy - o->fy); if (leafs[j] < leafs[k] || (leafs[j] == leafs[k] && j > k)) continue; // the weaker one goes
            if (gap < 1.7f && SIDE(j) != s) why[k] += .45f; else if (SIDE(j) == s && gap < tall * .16f * (1.25f - up)) why[k] += .5f;
        }
    }
    // The outline, and what sticks out of it.
    const float from = tall * .3f, wide = tall * 1.05f;
    for (int k = 2; k < t->n; k++) {
        const Node *o = &t->node[k], *p = &t->node[o->parent]; if (o->dead || !o->made || p->parent < 1) continue; float out[2];
        for (int e = 0; e < 2; e++) { const Node* a = e ? p : o; float h = foot - a->y, u = clampf((h - from) / (tall * .97f - from), 0, 1), dx = a->x - (fx + (topx - fx) * clampf(h / tall, 0, 1) * .7f), r = wide * (dx * way > 0 ? .62f : .38f) * sqrtf(1 - u * u); out[e] = fabsf(dx) - fmaxf(r, 2); }
        if (out[0] > 1 && out[1] <= 1 && o->order) { float far_ = 0; const Node* a = &t->node[tipn[k]]; far_ = fabsf(a->x - o->x) + fabsf(a->y - o->y); if (far_ > 1.5f) why[k] += .3f + far_ * .05f + .2f * (foot - o->y) / tall; }
    }
    // A thin leader above the last strong branch makes a point, like a young tree's: cut it to a branch.
    for (int k = 2; k < t->n; k++) { const Node* o = &t->node[k]; if (!o->dead && o->made && !o->order && foot - o->y > tall * .72f && t->node[o->parent].kids && leafs[k] * 9 < all && o->inner > 4) { why[k] += .6f; break; } }
    float spare = .33f - t->shock; int want_ = TIPS;
    /* Where to leave deadwood. Growers strip branches they'd otherwise cut off (the weaker of two at one height, one
     * too low, one that's failing), and tops: the thin leader of a tall tree, or one of two. That's how old pines and junipers
     * age: the lower branches die first, and the crown closes in below a dead top. It's for conifers, whose
     * wood lasts; on other trees it rots and seldom looks right, so they get one at most. It should be seen, not
     * hidden behind; the lowest strong branch is the one that makes the tree, and stays. */
    if (tip_jin) {
        const int lasts_ = t->p[K_BACK] <= 0; int have = 0; memset(why, 0, t->n * sizeof *why); spare = .25f - t->shock; if (t->leaves < 60) return;
        for (int k = 1; k < t->n; k++) have += t->node[k].jin && !t->node[k].dead && !t->node[t->node[k].parent].jin; want_ = (lasts_ ? 3 : 1) - have;
        for (int q = 0; q < nf; q++) {
            const int k = first[q]; const Node *o = &t->node[k], *e = &t->node[tipn[k]]; const float up = (foot - o->fy) / tall, len = hypotf(e->x - o->fx, e->y - o->fy); if (k == low || len < 6) continue;
            if (up < .4f) why[k] += .5f + (.4f - up);                                                   // low down
            if (up > .45f && e->y < top + tall * .14f && fabsf(e->x - topx) > 3) why[k] += .7f;          // a second leader
            for (int r = 0; r < nf; r++) if (r != q && leafs[first[r]] > leafs[k] && fabsf(t->node[first[r]].fy - o->fy) < 2.5f) { why[k] += .35f; break; } // the weaker of two at one height
            if (o->q / o->size < t->p[K_SHED] * 1.3f) why[k] += .3f;                                   // failing already
            if (why[k] > 0) { why[k] += .3f * clampf(len / (tall * .4f), 0, 1); if (e->z - o->z < -5) why[k] *= .4f; } // long enough to have a shape, and in sight
        }
        for (int k = 2; k < t->n; k++) { const Node* o = &t->node[k]; if (!o->dead && o->made && !o->order && foot - o->y > tall * .74f && t->node[o->parent].kids && leafs[k] * 7 < all && o->inner > 3) { why[k] += .95f; break; } } // the top
        if (!lasts_) for (int k = 1; k < t->n; k++) why[k] *= .8f;
    }
    while (ntip < want_) {
        int best = -1; for (int k = 2; k < t->n; k++) if (why[k] > .3f && !t->node[k].jin && (best < 0 || why[k] > why[best])) best = k; if (best < 0) break;
        const Node *o = &t->node[best], *p = &t->node[o->parent]; const float share = (float)leafs[best] / all, x = (o->x + p->x) * .5f, y = (o->y + p->y) * .5f; why[best] = 0; int ok = share <= spare; 
        for (int q = 0; q < ntip && ok; q++) { if (hypotf(tip[q].x - x, tip[q].y - y) < 5) ok = 0; for (int e = best; e > 0; e = t->node[e].parent) if (e == tip[q].node) ok = 0; for (int e = tip[q].node; e > 0; e = t->node[e].parent) if (e == best) ok = 0; }
        if (ok) { spare -= share; tip[ntip].node = best; tip[ntip].x = x; tip[ntip].y = y; tip[ntip++].shown = 0; }
    }
}
/** New suggestions, which take over from those they agree with. */
static void suggest(int ti) {
    float x[TIPS], y[TIPS], a[TIPS]; const int n = ntip; for (int q = 0; q < n; q++) { x[q] = tip[q].x; y[q] = tip[q].y; a[q] = tip[q].shown; }
    suggest_(ti); int kept = 0;
    for (int q = 0; q < ntip; q++) for (int r = 0; r < n; r++) if (hypotf(tip[q].x - x[r], tip[q].y - y[r]) < 1.5f) { tip[q].shown = a[r]; if (snap_.on == r + 1) kept = q + 1; }
    snap_.on = kept;
}
/** Whether a suggestion still stands for the branch it was made for: trees grow, and lose branches. */
static int tip_good(int q) {
    if (tip_tree < 0 || !trees[tip_tree].used || trees[tip_tree].awake || tip[q].node >= trees[tip_tree].n) return 0; const Node *o = &trees[tip_tree].node[tip[q].node], *p = &trees[tip_tree].node[o->parent];
    return !o->dead && fabsf((o->x + p->x) * .5f - tip[q].x) + fabsf((o->y + p->y) * .5f - tip[q].y) < .3f;
}
static void tip_xy(int q, float* x, float* y) { const Node* o = &trees[tip_tree].node[tip[q].node]; *x = tip[q].x + o->bx; *y = tip[q].y + o->by; }
static void tips_step(float x, float y) {
    // For the tree nearest the pointer.
    int near_ = -1; float bd = 60; for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) { float e = fabsf(trees[i].base % W - x) + fmaxf(fabsf(trees[i].base / W - 40 - y) - 55, 0); if (i == tip_tree) e -= 6; if (e < bd) { bd = e; near_ = i; } }
    int stale = near_ != tip_tree || --tip_wait <= 0; for (int q = 0; q < ntip && !stale; q++) stale = !tip_good(q);
    if (stale) { if (near_ != tip_tree) { ntip = 0; snap_.on = 0; } tip_tree = near_; tip_wait = 240; if (near_ >= 0) suggest(near_); else ntip = 0; }
    for (int q = 0; q < ntip; q++) tip[q].shown = fminf(tip[q].shown + .08f, 1);
}
static void snap_step(float x, float y) {
    if (snap_.on) { float a, e; tip_xy(snap_.on - 1, &a, &e); if (snap_.w < .02f) { snap_.tx = a; snap_.ty = e; } snap_.tx += (a - snap_.tx) * .3f; snap_.ty += (e - snap_.ty) * .3f; snap_.w += (1 - snap_.w) * .22f; }
    else { snap_.w *= .72f; if (snap_.w < .02f) snap_.w = 0; }
    snap_.x = x + (snap_.tx - x) * snap_.w; snap_.y = y + (snap_.ty - y) * snap_.w;
}
void shears_aim(float x, float y, float reach, int strip) {
    if (strip != tip_jin) { shears_down(); tip_jin = strip; } tips_step(x, y);
    // It takes a firmer pull to leave a suggestion than to reach it, so it doesn't jump about.
    int best = 0; float bd = 7; for (int q = 0; q < ntip; q++) { float a, e; tip_xy(q, &a, &e); const float l = hypotf(a - x, e - y) - (snap_.on == q + 1 ? 3 : 0); if (l < bd) { bd = l; best = q + 1; } }
    snap_.on = best; snap_step(x, y);
    if (best) { cut_tree = tip_tree; cut_node = tip[best - 1].node; } else cut_tree = shears_find(x, y, reach, &cut_node);
}
/** While the button is down, the shears follow the pointer. */
void shears_hold(float x, float y) { snap_.on = 0; tips_step(x, y); snap_.on = 0; snap_step(x, y); }
/** Where the shears are and how firmly they've caught on a suggestion, 0 to 1. */
EXPORT float shears_at(int k) { return k == 0 ? snap_.x : k == 1 ? snap_.y : snap_.w; }
EXPORT float tip_at(int q, int what) { float x, y; if (q >= ntip || !tip_good(q)) return -1; tip_xy(q, &x, &y); return what == 0 ? x : what == 1 ? y : tip[q].shown; }
void shears_away(void) { cut_tree = -1; }
void shears_down(void) { tip_tree = -1; ntip = 0; snap_.on = 0; snap_.w = 0; }
/** Closes the shears. `most` is the thickest wood to cut. Returns 1 if something was cut. */
int shears_cut(float x, float y, float reach, float most) {
    int k = 0, ti = -1; if (most > 9 && snap_.on && tip_good(snap_.on - 1)) { ti = tip_tree; k = tip[snap_.on - 1].node; } else ti = shears_find(x, y, reach, &k);
    tip_wait = 0;
    if (ti < 0) { // grass and flowers
        int any = 0; for (int v = -(int)reach; v <= reach; v++) for (int u = -(int)reach; u <= reach; u++) { int X = (int)x + u, Y = (int)y + v; if (in_world(X, Y) && veg[Y * W + X] && !veg_tree[Y * W + X]) { blade_cut(X, Y); any = 1; } } return any;
    }
    Tree* t = &trees[ti]; if (t->node[k].want > most) return 0; t->tended = 1; t->dying = 0; const int p = t->node[k].parent;
    // The fresh end shows pale, and slowly heals over.
    const int at = clampi(t->node[p].y, 0, H - 1) * W + clampi(t->node[p].x, 0, W - 1);
    if (!branch_off(ti, k)) wake_limb(ti, 0, k); // too big to drop in one piece: it comes down as a jointed limb
    bury(t, k); tidy(t); t->shed = 0; if (own_tree[at] == ti + 1 && rock[at]) { rock_shade[at] = 255; t->cutx[t->ncut++ % 6] = at; }
    cut_tree = -1; return 1;
}
/** What a tool that works on one branch is over: it lights up like the shears' cut. */
void branch_aim(float x, float y, float reach) { cut_tree = shears_find(x, y, reach, &cut_node); }
/* Wiring. Growers wind copper wire round a branch, bend it, and leave it until the wood has set. Here you take
 * hold of a branch and lead it: every joint from there back to where it leaves the trunk gives a little, thin wood
 * more than thick, and none past the point where it would split. The wire holds it until it has set, and then
 * that's how it grows on. */
void wire_take(float x, float y, float reach) { int k = 0; const int ti = shears_find(x, y, reach, &k); if (ti >= 0) { take_shape(ti); trees[ti].tended = 1; trees[ti].dying = 0; } wire_.tree = ti; wire_.node = k; }
void wire_pull(float x, float y) {
    const int ti = wire_.tree; if (ti < 0) return; Tree* t = &trees[ti]; const int end = wire_.node; if (!t->used || t->awake || end >= t->n || t->node[end].dead) { wire_.tree = -1; return; }
    y = fminf(y, t->base / W - 1.f); const int order = t->node[end].order; const Node* e = &t->node[end];
    for (int k = end, q = 0; k > 1 && q < 24 && t->node[k].order == order; k = t->node[k].parent, q++) {
        Node* o = &t->node[k]; const Node* p = &t->node[o->parent]; const float ax = e->x + e->bx - p->x - p->bx, ay = e->y + e->by - p->y - p->by, gx = x - p->x - p->bx, gy = y - p->y - p->by; o->wired = 45;
        if (hypotf(ax, ay) < 1 || hypotf(gx, gy) < 1.5f) continue;
        const float most = clampf(.32f / fmaxf(o->want, .6f), .04f, .36f), way = remainderf(atan2f(gy, gx) - atan2f(ay, ax), 6.2832f); o->set = clampf(o->set + clampf(way * .06f, -.016f, .016f), -most, most);
    }
}
/** The wire is on. It springs back a little, and then holds. */
void wire_drop(void) { if (wire_.tree >= 0) { Tree* t = &trees[wire_.tree]; for (int k = 1; k < t->n; k++) t->node[k].set *= .93f; t->bent = 1.2f; } wire_.tree = -1; }
int wire_held(void) { return wire_.tree >= 0; }
/** Whether a pixel shows a turn of wire, and how bleached it is. */
int tree_wired(int who, int c) { return who >= 0 && trees[who / MAX_NODES].node[who % MAX_NODES].wired > 0 && (c % W + c / W * 2) % 5 == 0; }
int tree_jin(int c) { return own_tree[c] ? trees[own_tree[c] - 1].node[own[c]].jin : 0; }
/** Strips a branch, and all beyond it, to bare wood. It never grows again, and doesn't rot. */
int branch_strip(float x, float y, float reach) {
    int k = 0, ti; if (tip_jin && snap_.on && tip_good(snap_.on - 1)) { ti = tip_tree; k = tip[snap_.on - 1].node; } else ti = shears_find(x, y, reach, &k); if (ti < 0) return 0; tip_wait = 0; Tree* t = &trees[ti]; if (t->node[k].jin) return 0; t->tended = 1; t->dying = 0; const float share = share_of(t, k); t->node[k].jin = 1; for (int q = k + 1; q < t->n; q++) if (t->node[t->node[q].parent].jin) t->node[q].jin = 1;
    t->shock = fminf(t->shock + share, 1.5f); cut_tree = -1; return 1;
}
/** Lights up what the shears would take off: whether a branch is part of it. */
static uint8_t lit_[MAX_NODES]; static int lit_tree = -1;
void shears_show(void) {
    lit_tree = -1; if (cut_tree < 0 || !trees[cut_tree].used || trees[cut_tree].awake || cut_node >= trees[cut_tree].n) return; const Tree* t = &trees[lit_tree = cut_tree];
    memset(lit_, 0, sizeof lit_); lit_[cut_node] = 1; for (int q = cut_node + 1; q < t->n; q++) if (lit_[t->node[q].parent]) lit_[q] = 1;
}
int shears_lit(int who) { return who >= 0 && who / MAX_NODES == lit_tree && lit_[who % MAX_NODES]; }
/* A standing tree moves as a chain of stiff pieces, one for each step it grew, joined end to end by
 * springs. Every piece has its own weight, its share of leaves, the wind where it is and whatever
 * falls on it, and pushes on the piece that carries it, which pushes back; so each branch swings in its own
 * time, and the trunk feels all of them. It's solved exactly for the whole tree at once (Featherstone's
 * articulated bodies), with the springs taken at the end of the step, so that it can't blow up.
 *
 * Trees thicken where they're strained, so that big and small branches all bend about alike under their own
 * weight, a safe way short of buckling. So each joint is as stiff as what it grew to carry calls for: the
 * weight beyond it, times the square of its reach. It grew carrying that load, so that's also what holds its shape:
 * take leaves or a branch off and the rest springs up, add some and it sags, and either way it sets
 * again, slowly, as living wood does.
 *
 * It's only ever a few pixels. The wood keeps its place in the ground's grid and is drawn where it has
 * moved to; pull harder, and it turns into solids. */
#define SAFE 7.f    // how many times stiffer than it need be to stand
#define YIELDS .025f // how much of the movement is lost inside the wood
#define SETS 12.f   // seconds for wood to set once a load has gone
#define GROWS .7f   // and to grow strong enough for a new one: it thickens as it's loaded, so trees don't droop as they grow
static void bend(int ti) {
    Tree* t = &trees[ti]; if (t->awake || t->n < 2) return; const int n = t->n; const float dt = DT;
    typedef struct { float a, b, c, d, e, f, p0, p1, p2; } Part; // how it resists being moved (a symmetric 3 by 3), and what pushes it
    static Part part[MAX_NODES]; static float px[MAX_NODES], py[MAX_NODES], u0[MAX_NODES], u1[MAX_NODES], u2[MAX_NODES], D[MAX_NODES], T[MAX_NODES], mass_[MAX_NODES], mx[MAX_NODES], vx[MAX_NODES], vy[MAX_NODES], w_[MAX_NODES];
    const float ox = t->node[0].x, oy = t->node[0].y, woody = STEP_PX * mat[timber][P_DENSITY], leaf = mat[leafy][P_DENSITY], catch_ = mat[leafy][P_AIR];
    px[0] = py[0] = vx[0] = vy[0] = w_[0] = 0;
    for (int k = 0; k < n; k++) {
        Node* o = &t->node[k]; Part* q = &part[k]; memset(q, 0, sizeof *q); const int there = !o->dead && o->made;
        if (k) { px[k] = o->x + o->bx - ox; py[k] = o->y + o->by - oy; w_[k] = w_[o->parent] + o->spin; const float X = px[k] - px[o->parent], Y = py[k] - py[o->parent]; vx[k] = vx[o->parent] - w_[k] * Y; vy[k] = vy[o->parent] + w_[k] * X; }
        const float leaves = there && o->leaves > 0 ? o->leaves * leaf : 0, m = there ? o->want * woody + leaves : 0; mass_[k] = m; mx[k] = m * (o->x - ox);
        float fx = o->hx, fy = o->hy + m * GRAVITY, M = m; o->hx = o->hy = 0;
        // Air drags on leaves just as it does on loose ones, and a little on bare wood. Still air slows a swinging branch.
        float a = 0, e = 0; if (air_moving()) air_sample(o->x + o->bx, o->y + o->by, &a, &e); a -= vx[k]; e -= vy[k];
        const float drag = leaves * catch_ + (there ? .0007f * STEP_PX * sqrtf(a * a + e * e) : 0); fx += drag * a; fy += drag * e; M += drag * dt;
        const float X = px[k], Y = py[k]; q->a = M * (X * X + Y * Y); q->b = -M * Y; q->c = M * X; q->d = q->f = M; q->p0 = -(X * fy - Y * fx); q->p1 = -fx; q->p2 = -fy;
    }
    static short reach[MAX_NODES]; memset(reach, 0, n * sizeof *reach);
    for (int k = n - 1; k > 0; k--) { // from the twigs in: what each joint carries
        Node* o = &t->node[k]; const int p = o->parent; Part *q = &part[k], *z = &part[p]; const float s1 = py[p], s2 = -px[p]; if (!o->dead && o->made) { reach[k]++; if (reach[k] > reach[p]) reach[p] = reach[k]; }
        const float want = (SAFE / 2.5f) * fmaxf(mass_[k], .4f) * GRAVITY * STEP_PX * (reach[k] + 1) * (reach[k] + 1);
        if (o->firm == 0) o->firm = want; o->firm += (want - o->firm) * dt / (want > o->firm ? GROWS : 60); const float stiff = o->wired > 0 ? o->firm * 2.5f : o->firm;
        const float load = -(mx[k] - mass_[k] * (t->node[p].x - ox)) * GRAVITY; mx[p] += mx[k]; mass_[p] += mass_[k]; // what holds it as it grew
        if (o->bear == 0) o->bear = load; o->bear += (load - o->bear) * dt / (fabsf(load) > fabsf(o->bear) ? GROWS : SETS);
        u0[k] = q->a + q->b * s1 + q->c * s2; u1[k] = q->b + q->d * s1 + q->e * s2; u2[k] = q->c + q->e * s1 + q->f * s2;
        const float d_ = D[k] = u0[k] + u1[k] * s1 + u2[k] * s2 + stiff * dt * (dt + YIELDS), f = T[k] = o->bear - stiff * (o->ang - o->set + dt * o->spin) - stiff * YIELDS * o->spin - (q->p0 + q->p1 * s1 + q->p2 * s2);
        z->a += q->a - u0[k] * u0[k] / d_; z->b += q->b - u0[k] * u1[k] / d_; z->c += q->c - u0[k] * u2[k] / d_; z->d += q->d - u1[k] * u1[k] / d_; z->e += q->e - u1[k] * u2[k] / d_; z->f += q->f - u2[k] * u2[k] / d_;
        z->p0 += q->p0 + u0[k] * f / d_; z->p1 += q->p1 + u1[k] * f / d_; z->p2 += q->p2 + u2[k] * f / d_;
    }
    static float a0[MAX_NODES], a1[MAX_NODES], a2[MAX_NODES]; a0[0] = a1[0] = a2[0] = 0; float most = 0; Node* r_ = &t->node[0]; r_->bx = r_->by = r_->lean = 0;
    for (int k = 1; k < n; k++) { // and from the root out: how each one moves
        Node* o = &t->node[k]; const int p = o->parent; const Node* up = &t->node[p]; const float s1 = py[p], s2 = -px[p], turn = (T[k] - u0[k] * a0[p] - u1[k] * a1[p] - u2[k] * a2[p]) / D[k];
        a0[k] = a0[p] + turn; a1[k] = a1[p] + turn * s1; a2[k] = a2[p] + turn * s2; o->spin = clampf(o->spin + turn * dt, -12, 12); o->ang += o->spin * dt; if (fabsf(o->ang - o->set) > .3f) { o->ang = clampf(o->ang, o->set - .3f, o->set + .3f); o->spin = 0; }
        o->lean = up->lean + o->ang; const float C = cosf(o->lean), Q = sinf(o->lean), X = o->x - up->x, Y = o->y - up->y; o->bx = up->bx + X * C - Y * Q - X; o->by = up->by + X * Q + Y * C - Y; most = fmaxf(most, fabsf(o->bx) + fabsf(o->by));
    }
    t->swing = most;
}
static float lean_[W], leanv[W];
/** Water that falls through a tree knocks on what it passes, and is slowed by it. */
static void drips(void) {
    const float k = 2 * DT;
    for (int i = 0; i < d.n; i++) {
        if (d.fl[i] & G_HELD) continue; const int x = d.x[i], y = d.y[i]; if (!in_world(x, y)) continue; const int c = y * W + x, wood = tree_wood(c), ti = wood ? own_tree[c] - 1 : veg[c] ? veg_tree[c] - 1 : -1; if (ti < 0 && veg[c] && !wood && d.vy[i] > 30) { knock[x] += d.mass[i] * d.vy[i]; leanv[x] += ((x * 7 + (int)d.x[i]) & 1 ? 1 : -1) * d.mass[i] * d.vy[i] * .012f; d.vy[i] *= .97f; } if (ti < 0 || trees[ti].awake) continue;
        const int q = wood ? own[c] : veg_node[c]; if (q >= trees[ti].n) continue; Node* o = &trees[ti].node[q]; o->hx += d.mass[i] * d.vx[i] * k / DT; o->hy += d.mass[i] * d.vy[i] * k / DT; d.vx[i] *= 1 - k; d.vy[i] *= 1 - k;
    }
}
/** Something light pushes on the branch whose leaf is at c. */
void tree_weigh(int c, float fx, float fy) { const int ti = veg_tree[c] - 1; if (!veg[c] || ti < 0 || trees[ti].awake || veg_node[c] >= trees[ti].n) return; Node* o = &trees[ti].node[veg_node[c]]; o->hx += fx * .5f; o->hy += fy * .5f; }
/** Where a tree's pixel has moved to, and how near you it is. Returns its branch, or -1. */
int tree_moved(int c, int leaf, int* x, int* y, float* z) {
    const int ti = (leaf ? veg_tree[c] : own_tree[c]) - 1, k = leaf ? veg_node[c] : own[c]; *x = c % W; *y = c / W; *z = 0; if (ti < 0 || k >= trees[ti].n) return -1; const Node* o = &trees[ti].node[k]; *z = o->z;
    if (o->bx != 0 || o->by != 0) { const float C = cosf(o->lean), Q = sinf(o->lean), X = *x + .5f - o->x, Y = *y + .5f - o->y; *x = (int)floorf(o->x + o->bx + X * C - Y * Q); *y = (int)floorf(o->y + o->by + X * Q + Y * C); }
    return ti * MAX_NODES + k;
}
/** Whether two pieces are close along the same branch, so there's never a gap between them. */
int tree_joined(int a, int e) {
    if (a < 0 || e < 0 || a / MAX_NODES != e / MAX_NODES) return 0; const Node* o = trees[a / MAX_NODES].node; a %= MAX_NODES; e %= MAX_NODES;
    for (int s = 0; s < 6 && a != e; s++) if (a > e) a = o[a].parent; else e = o[e].parent; return a == e;
}
/* Grass and flowers: one spring to a column, bending more the higher up a stem it is. */
static void rustle(void) {
    static int still = 1; if (!air_moving() && still && !d.n) return; float most = 0; const float dt = 2 * DT;
    for (int x = 0; x < W; x++) { float a = 0, e; if (ground_at[x]) { float f_, v_; liquid_sample(x, ground_at[x] - 5, &a, &v_, &f_); if (f_ > .5f) a *= 2.5f; else air_sample(x, ground_at[x] - 4, &a, &e); } const float f = 11 + (x * 7 % 5); leanv[x] += dt * (f * f * (clampf(a * .02f, -2, 2) - lean_[x]) - .5f * f * leanv[x]); lean_[x] += dt * leanv[x]; most = fmaxf(most, fabsf(lean_[x]) + fabsf(leanv[x]) * .1f); }
    still = most < .03f; if (still) memset(lean_, 0, sizeof lean_), memset(leanv, 0, sizeof leanv);
}
int blown(int c, int* x, int* y) {
    *x = c % W; *y = c / W; const float up = veg_up[c], a = lean_[*x]; if (up < 1 || a == 0 || veg_up[c] == 255) return 0;
    const int s = (int)roundf(clampf(a * up * (1 + up * .12f) * .35f, -4, 4)); if (!s) return 0; *x += s; return 1;
}
/** A tree that has starved dies where it stands. Its leaves brown and fall, then its twigs; in the end its roots let go and it comes down, whole. */
static void die(int ti, float dt) {
    Tree* t = &trees[ti]; const float was = t->dying; t->dying += dt; t->grown = 0; if (t->n < 60) { if (t->dying > 40) wake(ti, 0); return; }
    if (t->dying > 45 && (int)(t->dying / 5) != (int)(was / 5)) for (int q = 0; q < 40; q++) { const int k = 1 + rnd() % (t->n - 1); const Node* o = &t->node[k]; if (o->dead || !o->order || o->inner > 7 || o->inner < 2 || t->node[o->parent].main == k && o->order < 2) continue; if (branch_off(ti, k)) { lose(t, k); t->shed = 0; tidy(t); break; } }
    if (t->dying > 150 && rndf() < dt / 60) wake(ti, 0);
}
static void grow(int ti) {
    Tree* t = &trees[ti]; const float dt = EVERY * DT; t->age += dt;
    roots(ti); { const float needs = t->leaves * .01f + t->wood * .002f; if (t->food > needs) { food_dead += t->food - needs; t->food = needs; } } t->shock = fmaxf(t->shock - dt / 60, 0);
    for (int q = 0; q < 6; q++) { int c = t->cutx[q]; if (c && own_tree[c] == ti + 1 && rock[c] && rock_shade[c] > 120) { if ((rnd() & 1)) rock_shade[c]--; } else t->cutx[q] = 0; }
    // A wired branch sets while the wire is on. Stripped wood bleaches.
    if (t->bent > 0 && (t->bent -= dt) <= 0) take_shape(ti); for (int k = 1; k < t->n; k++) { Node* o = &t->node[k]; if (o->wired > 0) o->wired -= dt; if (o->jin && o->jin < 250) o->jin += 1 + (rnd() & 1); }
    // Dead twigs last on pines and junipers, whose wood is full of resin. On other trees they snap off.
    if (!t->tended && t->p[K_BACK] > 0 && rnd() % 600 == 0) for (int k = 1; k < t->n; k++) if (t->node[k].jin > 240 && !t->node[k].dead && !t->node[t->node[k].parent].jin) { if (branch_off(ti, k)) { lose(t, k); t->shed = 0; tidy(t); } break; }
    // A conifer left without a single needle can't start again.
    if (t->p[K_BACK] <= 0 && t->leaves == 0 && t->wood > 20) { if ((t->bald += dt) > 40) { wake(ti, 0); return; } } else t->bald = 0;
    if (t->age > 30 && t->wood < 3) { tree_end(ti); return; } // it never found room
    // Dug out or washed out: nothing holds it up any more.
    int under = t->base + W, held = 0; for (int e = -2; e <= 2; e++) held |= under >= CELLS || rock[under + e] || g_head[under + e] >= 0;
    int need = 1 + t->wood / 28;
    if (!held || t->nroots < (need > 14 ? 14 : need)) { wake(ti, 0); return; }
    if (t->dirty || t->hit > 0) { wake(ti, 1); return; }
    if (t->dying) { die(ti, dt); return; }
    // Its leaves give off water all through the crown.
    for (int q = 0; q < 9; q++) { const int c = clampi(t->node[0].y - 15 * (1 + q / 3), 0, H - 1) * W + clampi(t->node[0].x + 12 * (q % 3 - 1), 0, W - 1); const float breath = fminf(t->sap, t->leaves * (.00005f / 9) * thirst(c) * dt); t->sap -= breath; air_give(c, breath); }
    int fed = t->sap > .2f; if (fed) t->sugar = fminf(t->sugar + (t->lit * .13f * (.75f + .3f * clampf(t->food / (t->leaves * .01f + t->wood * .002f + .01f), 0, 1)) * sun_now() + 2 * (1 - .9f * t->crowd)) * dt, 90); else if (t->sugar < 5) t->sugar += .6f * dt; // reserves in its wood, enough for roots to go on looking for water
    woody_step(ti);
    // Unfinished wood first, then new growth, thicker branches and leaves.
    if (!(rnd() & 3)) girth(t);
    int todo = 1 + (t->sugar > 6) + (t->sugar > 12) + (t->sugar > 18) + (t->sugar > 24) + (t->sugar > 30) + (int)fmaxf(t->sugar - 34, 0) / 5, raw = 0; const int awake_ = in_leaf(t); if (!awake_) todo = 0; // without leaves it rests, and saves what's in its wood for spring
    for (int k = 1; k < t->n; k++) {
        Node* o = &t->node[k]; raw += !o->made && !o->dead; if (o->main >= 0 || o->dead || !o->made) continue;
        const int x = clampi(o->x + o->bx * 1.5f, 1, W - 2), y = clampi(o->y + o->by * 1.5f, 1, H - 2); int hit = 0; for (int v = -W; v <= W; v += W) for (int u = -1; u <= 1; u++) { const int c = y * W + x + v + u; hit |= veg_tree[c] && veg[c] && veg_tree[c] != ti + 1 && fabsf(trees[veg_tree[c] - 1].node[veg_node[c]].z - o->z) < 7; }
        if (hit) o->knock = clampi(o->knock + 3, 0, 120); else if (o->knock) o->knock--;
    }
    for (int k = 1; k < t->n && todo > 0; k++) if (!t->node[k].made && !t->node[k].dead && t->node[t->node[k].parent].made) {
        int c[16], n = spine(t, k, c), all = 1;
        for (int q = 0; q < n; q++) if (wood_at(ti, c[q])) { if (t->node[own[c[q]]].z < t->node[k].z - .6f) mark_wood(t, k, c[q]); } else { int r = in_world(c[q] % W, c[q] / W) ? lay(ti, k, c[q]) : -1; todo--; all = 0; if (r < 0 && (t->node[k].main >= 0 || t->node[k].kids || (own_tree[c[q]] && rock[c[q]]))) t->node[k].made = 1; /* a gap in an old branch, with something in the way, or it goes behind another tree */ else if (r < 0 && k > 1) { lose(t, k); t->shed = 1; } /* a seedling's first shoot goes on pushing */ break; }
        if (all) t->node[k].made = 1;
    }
    for (int q = 0; q < 14 + t->n / 40 && todo > 0; q++) { int k = rnd() % t->n; if (!t->node[k].dead && thicken(ti, k)) todo--; }
    for (int q = 0, made = 0; q < 40 + t->n / 20 && in_leaf(t) && made < 2 + (t->sugar > 8) * 3 + (t->sugar > 20) * 3 + (t->sugar > 40) * 8; q++) made += leaf_out(ti, rnd() % t->n, 0);
    flower(ti, dt);
    if (t->shed) { t->shed = 0; tidy(t); }
    // The next season waits until most of the last one's wood is there and there's water to go on with.
    t->rest += dt; /* A tree can lose about a third of its leaves without minding; beyond that it takes time to recover. */ if (t->rest > 3 * (1 + 5 * fmaxf(t->shock - .33f, 0)) && raw <= t->n / 12 && awake_ && t->sap > .6f && t->sugar > 4) { t->rested = t->rest; t->rest = 0; season(ti); if (t->shed) { t->shed = 0; tidy(t); } }
}

/** For the hand: wakes the tree at a point. Returns 1 if there's one. */
int tree_take(float x, float y) {
    int best = 0; float bd = 5;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { int X = (int)x + i, Y = (int)y + j, c = Y * W + X; if (!in_world(X, Y)) continue; int t = own_tree[c] && rock[c] ? own_tree[c] : veg[c] ? veg_tree[c] : 0; float e = i * i + j * j; if (t && e < bd) { bd = e; best = t; } }
    if (!best) return 0; wake(best - 1, 1); return 1;
}
int tree_near(float x, float y) { int X = x, Y = y; return in_world(X, Y) && (veg_tree[Y * W + X] || (own_tree[Y * W + X] && rock[Y * W + X])); }
void tree_knock(int c, float x, float y, float nx, float ny, float e) { if (!own_tree[c] || !own[c]) return; Tree* t = &trees[own_tree[c] - 1]; if (t->used && !t->awake && e > t->hit) { t->hit = e; t->hx = x; t->hy = y; t->hnx = nx; t->hny = ny; } }
/** A pixel of fixed wood is about to be taken away. */
void tree_cut(int c) {
    if (!own_tree[c] || !rock[c]) return; Tree* t = &trees[own_tree[c] - 1]; int k = own[c], s[16]; own_tree[c] = 0; t->wood--;
    for (int q = 1; q < t->n; q++) if (abs((int)t->node[q].x - c % W) < 6 && abs((int)t->node[q].y - c / W) < 6 && !t->node[q].dead) { int n = spine(t, q, s); for (int z = 0; z < n; z++) if (s[z] == c) { t->node[q].cut = 1; t->dirty = 1; } }
    (void)k;
}
/** Loose plants in reach of the hand come along with a handful. */
void plants_pick(float x, float y, float r) {
    // Fruit comes off its twig into your hand; you don't get the twig with it.
    for (int Y = clampi(y - r - 4, 0, H - 1); Y <= clampi(y + r + 4, 0, H - 1); Y++) for (int X = clampi(x - r - 4, 0, W - 1); X <= clampi(x + r + 4, 0, W - 1); X++) { const int c = Y * W + X; float a, e; if (veg[c] == tree_seed && veg_tree[c] && crown_spot(c, &a, &e) >= 0 && hypotf(a - x, e - y) < r) { Tree* t = &trees[veg_tree[c] - 1]; const int tone = (veg_tone[c] & NO_MARKS) | (t->p[K_FALLS] > 0 && t->p[K_SEX] != BOTH_SEXES ? T_SET : 0); if (let_fall(t, c, tone, ON(tone) > 13)) crown_gone(t, c); } }
    for (int i = 0; i < nfl; i++) if (fabsf(fl[i].x - x) < r + 64) flower_clip(&fl[i], x, y, r, 0, 0);
    for (int i = nblades - 1; i >= 0; i--) for (int k = 0; k < blades[i].h; k++) { float dx = blade_x(&blades[i], k) + .5f - x, dy = blades[i].y - k + .5f - y; if (dx * dx + dy * dy < r * r) { blade_shorten(&blades[i], k, 0, 0); break; } } }
void plants_remove(float x, float y, float r, int most) {
    for (int i = nblades - 1; i >= 0 && most > 0; i--) if (fabsf(blades[i].x - x) < r + 4) { Blade* l = &blades[i]; int k = l->h - 1; if (k < 0) { float dx = l->x + .5f - x, dy = l->y - y; if (dx * dx + dy * dy < r * r) { removed[water] += l->sap; l->sap = 0; blade_end(i); } continue; } int bx = blade_x(l, k), by = l->y - k; if ((bx - x) * (bx - x) + (by - y) * (by - y) < r * r && in_world(bx, by)) { stale = 1; l->h--; l->next = 6; removed[straw]++; most--; } }
    for (int q = 0; q < most * 3; q++) { float a = rndf() * 6.283f, e = sqrtf(rndf()) * r; int X = floorf(x + cosf(a) * e), Y = floorf(y + sinf(a) * e); if (!in_world(X, Y)) continue; int c = Y * W + X; if (veg[c] && !veg_tree[c] && flower_cut(c, 1)) continue; if (veg[c] && veg_tree[c]) { Tree* t = &trees[veg_tree[c] - 1]; if (t->node[veg_node[c]].leaves > 0) t->node[veg_node[c]].leaves--; t->leaves--; veg[c] = 0; veg_tree[c] = 0; removed[leafy]++; } }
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
// ---- Flowers and fruit. Each tree keeps its own time, starting as it flowers. It saves some of what its leaves make, spends a
// little of that on flowers and much more on fruit for those that were pollinated, so good years empty it and lean ones follow
// (the resource budget model of Isagi and others 1997, as used by Bogdziewicz and others). Flowers and fruit are pixels of the
// crown like its leaves, on the same twigs, made of the same stores.
enum { ROUND_ = 540 }; // a tree's year, in seconds
static int in_leaf(const Tree* t) { return !t->grown || t->p[K_DECID] <= 0 || (t->clock > .1f && t->clock < .85f); }
/** A leaf at the end of its year: it changes colour, then lets go. */
static int turning(Tree* t, int c) {
    if (t->clock < .85f && t->clock > .1f) return 0; const int on = ON(veg_tone[c]); const float dt = 2 * EVERY * DT;
    if (on < 15) { if (rndf() < dt * 15 / 32 * (.4f + .04f * (veg_tone[c] & 31))) veg_tone[c] += 1 << T_ON; } // the sunny side first
    else if (rndf() < dt / (t->clock < .1f ? 5 : 18)) { leaf_off(c, 1); return 1; }
    return 0;
}
static int offer(int* list, int n, int* seen, int c) { if (n < MOST_OPEN) { list[n] = c; ++*seen; return n + 1; } const int k = rnd() % ++*seen; if (k < MOST_OPEN) list[k] = c; return n; }
/** What a seed takes from its parents: halfway between them, and a little chance. */
static int beget(const Tree* t) {
    const int s = bank_at = (bank_at + 1) % SEEDS; bank_kind[s] = t->kind; memcpy(bank[s], t->p, sizeof bank[s]); static const int V[] = { K_HEIGHT, K_VIGOUR, K_ANGLE, K_LIGHT, K_WANDER, K_LEAN };
    for (int q = 0; q < 6; q++) { const int k = V[q]; const float kind_ = kinds[t->kind][k], half = t->mate[K_HEIGHT] > 0 ? (t->p[k] + t->mate[k]) / 2 : t->p[k]; bank[s][k] = clampf(half + kind_ * .08f * (rndf() + rndf() - 1), kind_ * .78f, kind_ * 1.24f); }
    return s;
}
/** Lets a fruit, or a seed, go from a pixel of the crown. Returns 0 if there's no room beside it just now. */
static int let_fall(const Tree* t, int c, int tone, int sound) {
    int z = -1; float bd = 1e9f; for (int v = -1; v <= 5; v++) for (int u = -4; u <= 4; u++) { const int x = c % W + u, y = c / W + v; const float e = u * u + v * v; if (e < bd && roomy(x, y)) { bd = e; z = y * W + x; } }
    if (z < 0) return 0; const int i = grain_new(z % W + .5f, z / W + .5f, tree_seed); if (i < 0) return 0; g.shade[i] = tone; g.temp[i] = sound ? 100 + beget(t) : 99; g.vx[i] = (rndf() - .5f) * 16; return 1;
}
static void crown_gone(Tree* t, int c) { if (t->node[veg_node[c]].leaves > 0) t->node[veg_node[c]].leaves--; t->leaves--; veg[c] = 0; veg_tree[c] = 0; }
/** A flower opens, waits and falls, or sets; a fruit ripens and leaves. */
static void crown_life(int ti, int c) {
    Tree* t = &trees[ti]; const float* p = t->p; const float dt = 2 * EVERY * DT; const int on = ON(veg_tone[c]); const Node* o = &t->node[veg_node[c]];
    if (o->dead || o->jin || (rock[c] && !own_tree[c]) || resting[c]) { leaf_off(c, 1); return; }
    float a = 0, e = 0; if (air_moving()) air_sample(c % W, c / W, &a, &e); const float blow = fminf(fabsf(a) + fabsf(e), 80);
    if (WHAT(veg_tone[c]) == OF_BLOOM) {
        const int male = veg_tone[c] & T_MALE; if (on < 7) { if (rndf() < dt * 7 / 9) veg_tone[c] += 1 << T_ON; return; }
        t->nopen++; if (male || p[K_SEX] == WHOLE || p[K_SEX] == TWO_TYPES) t->nmale++; if (p[K_BEES] > 0 && !male) nopen = offer(open_, nopen, &seen_open, c);
        // Pollen on the wind. A gust carries more.
        if (!male && !(veg_tone[c] & T_SET) && rndf() < dt * .12f * t->dust * (1 - p[K_BEES]) * (1 + blow / 20)) veg_tone[c] |= T_SET;
        if (on < 15 && rndf() < dt * 8 / p[K_KEEPS]) { veg_tone[c] += 1 << T_ON; return; }
        if (on < 15 && !(blow > 25 && on > 11 && rndf() < blow * blow * 1.2e-5f)) return;
        // Not every seed that was started is sound. In maples it depends on which type of tree bore it.
        const float sound = p[K_SEX] == TWO_TYPES ? t->sex ? .35f : .58f : .7f;
        if ((veg_tone[c] & T_SET) && t->nfruit < p[K_FRUITS] && t->purse > .1f && rndf() < sound && rndf() < t->purse && t->sap > .5f) {
            const int tone = veg_tone[c], x = c % W, y = c / W, k = veg_node[c]; leaf_off(c, 1); // the petals fall; what's left swells
            if (pay(&t->sap, tree_seed)) { veg[c] = tree_seed; veg_tree[c] = ti + 1; veg_node[c] = k; veg_dry[c] = 0; veg_tone[c] = (tone & ITS_OWN) | OF_FRUIT << T_WHAT | T_SET; t->node[k].leaves++; t->leaves++; t->nfruit++; t->purse -= .8f / p[K_FRUITS]; }
            return;
        }
        leaf_off(c, 1); return;
    }
    t->nfruit++; if (on < 15) { if (rndf() < dt * 15 / p[K_RIPEN]) veg_tone[c] += 1 << T_ON; return; }
    if (p[K_BIRDS] > 0) nripe = offer(ripe_, nripe, &seen_ripe, c);
    const float go = dt / p[K_HANG] * (1 + blow / 25); if (rndf() > go) return;
    if (p[K_SEX] == BOTH_SEXES && (veg_tone[c] & T_SET)) { // an open cone lets its seed out first, and falls much later, empty
        if (!pay(&t->sap, tree_seed)) return; if (let_fall(t, c, (veg_tone[c] & ITS_OWN) | OF_FRUIT << T_WHAT | 9 << T_ON | T_SET, rnd() % 4 == 0)) veg_tone[c] &= ~T_SET; else unmake(tree_seed, &t->sap); return;
    }
    const int cone = p[K_SEX] == BOTH_SEXES; if (let_fall(t, c, (veg_tone[c] & NO_MARKS) | (p[K_FALLS] > 0 && !cone ? T_SET : 0), !cone && rnd() % 5 == 0)) crown_gone(t, c);
}
/** How it falls through air: a winged seed is held back until it comes down at a steady speed. */
float seed_air(int i) { const int tone = g.shade[i]; if (g.mat[i] == wild_seed) return tone & S_BLOWS && g.temp[i] >= 100 ? GRAVITY / fmaxf(wild[((int)g.temp[i] - 100) & 127][F_FALLS], 5) : mat[wild_seed][P_AIR]; if (WHAT(tone) != OF_FRUIT || !(tone & T_SET)) return 0; const float v = kinds[KIND(tone) % (nkinds ? nkinds : 1)][K_FALLS]; return v > 0 ? GRAVITY / v : 0; }
/** How much pollen of its own kind the wind brings each tree: less the further off, more downwind. */
static void pollen(void) {
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && trees[i].nopen && trees[i].p[K_BEES] < 1) {
        Tree* t = &trees[i]; const int x = t->base % W; float u = 0, v = 0; if (air_moving()) air_sample(x, clampi(t->base / W - 40, 0, H - 1), &u, &v); float all = .015f; // a trace, from beyond the hills
        for (int k = 0; k < MAX_TREES; k++) if (trees[k].used && trees[k].kind == t->kind && trees[k].nmale) {
            const Tree* z = &trees[k]; const float much = fminf(z->nmale / 15.f, 1), suits = k == i ? t->p[K_SELF] : t->p[K_SEX] == TWO_TYPES && z->sex == t->sex ? .4f : 1, got = much * suits * expf(-fabsf(x - z->base % W - clampf(u, -60, 60) * 2) / 160.f); all += got; if (k != i && got > .1f && rnd() % 8 == 0) memcpy(t->mate, z->p, sizeof t->mate);
        }
        t->dust = fminf(all, 1);
    }
}
/** Its year goes by; when it can afford to, it flowers. */
static void flower(int ti, float dt) {
    Tree* t = &trees[ti]; const float* p = t->p;
    if (!t->grown) {
        if (t->seasons < 14 || t->leaves < 90) return; t->grown = 1; t->clock = p[K_DECID] > 0 ? p[K_FLOWER] < 1 ? .45f : .9f : .62f + rndf() * .35f; // old enough: its first flowers aren't far off
        for (int k = 0; k < MAX_TREES; k++) if (k != ti && trees[k].used && trees[k].grown && trees[k].kind == t->kind) { t->clock = trees[k].clock + (rndf() - .5f) * .06f; t->clock -= floorf(t->clock); break; } // trees of a kind feel the same year, give or take some days
    }
    t->purse = fminf(t->purse + dt / ROUND_ * 1.1f * clampf(t->sugar / 20, 0, 1), 1.3f); t->clock += dt / ROUND_; if (t->clock >= 1) { t->clock -= 1; t->bloomed = 0; }
    if (t->clock > p[K_BLOOM] || p[K_FLOWER] <= 0 || t->purse < .25f || t->sap < .3f) return;
    const float some = clampf(t->purse, p[K_CROWD] > 0 ? .75f : .3f, 1); // showy trees flower well even in a lean year
    if (p[K_CROWD] > 0) { // blossom on bare twigs, before the leaves
        for (int q = 0, made = 0; q < 90 + t->n / 6 && made < 26; q++) { const int k = rnd() % t->n; if (p[K_FLOWER] < 1 && t->node[k].leaves >= 2) continue; /* catkins and cones stand one or two to a twig */ if (t->bloomed < p[K_FLOWER] * p[K_LEAF_FILL] * t->n && t->node[k].leaves < p[K_LEAF_FILL] * some * clampf(t->clock / p[K_BLOOM] * 2.6f, 0, 1) && leaf_out(ti, k, 1)) { made++; t->bloomed++; t->purse -= .1f / 900; } } return;
    }
    // Small flowers among the leaves: a twig opens one where a leaf would be.
    const int most = p[K_FLOWER] * t->leaves * some; for (int q = 0; q < 50 && t->bloomed < most; q++) {
        const int k = 1 + rnd() % (t->n - 1); const Node* o = &t->node[k]; if (o->dead || o->jin || !o->made || o->inner > 2 || o->leaves < 2) continue;
        const int x = floorf(o->x + (rndf() - .5f) * 5), y = floorf(o->y + (rndf() - .6f) * 4), c = y * W + x; if (!in_world(x, y) || veg[c] != leafy || veg_tree[c] != ti + 1 || WHAT(veg_tone[c]) != OF_LEAF || veg_dry[c] > 60) continue;
        int male = 0; if (p[K_SEX] == SEPARATE) male = t->sex; if (p[K_SEX] == BOTH_SEXES) male = o->inner > 0 || rnd() % 4; // pine: seed cones at the tip of a shoot, pollen cones at its foot
        veg_tone[c] = (veg_tone[c] & ITS_OWN) | OF_BLOOM << T_WHAT | (male ? T_MALE : 0); veg_dry[c] = 0; t->bloomed++; t->purse -= .1f / fmaxf(most, 1); if (rnd() % 3) break;
    }
}
// What the visitors ask.
int crown_spot(int c, float* x, float* y) { if (c >= CELLS) return small_spot(c, x, y); if (!veg[c] || !veg_tree[c] || WHAT(veg_tone[c]) == OF_LEAF || trees[veg_tree[c] - 1].awake) return -1; int X, Y; float z; if (tree_moved(c, 1, &X, &Y, &z) < 0) return -1; *x = X + .5f; *y = Y + .5f; return veg_tree[c] - 1; }
int crown_tone(int c) { float x, y; return c >= CELLS ? (small_spot(c, &x, &y) >= 0) << T_WHAT : veg_tone[c]; }
static int pick(const int* list, int n, int what, int tries, float x, float y) {
    int best = -1; float bd = 1e9f; for (int q = 0; q < tries && n; q++) { const int c = list[rnd() % n]; float X, Y; if (crown_spot(c, &X, &Y) < 0 || WHAT(veg_tone[c]) != what) continue; const float e = hypotf(X - x, Y - y); if (e < bd) { bd = e; best = c; } } return best;
}
int bloom_pick(int near_, float x, float y, int kind) {
    int best = -1; float bd = 1e9f; for (int q = 0; q < (near_ ? 14 : 1) && nopen + nsmall; q++) {
        const int k = rnd() % (nopen + nsmall), c = k < nopen ? open_[k] : small[k - nopen]; float X, Y; if (crown_spot(c, &X, &Y) < 0 || (crown_tone(c) >> T_WHAT & 3) != OF_BLOOM) continue;
        const int is = c >= CELLS ? 8 + fl[(c - CELLS) / MAX_ORGANS].kind : trees[veg_tree[c] - 1].kind; const float e = hypotf(X - x, Y - y) + rndf() * 8 + (kind >= 0 && is != kind) * 45; if (e < bd) { bd = e; best = c; } } // it mostly keeps to one kind
    return best;
}
int ripe_pick(float x, float y) { return pick(ripe_, nripe, OF_FRUIT, 8, x, y); }
/** A bee on a flower leaves some of the pollen it carries and takes some more. */
void bloom_visit(int c, int* tree, int* kind, float* genes) {
    if (c >= CELLS) { small_visit(c, tree, kind, genes); return; }
    const int ti = veg_tree[c] - 1; Tree* t = &trees[ti];
    if (*kind == t->kind) { const int own_ = *tree == ti; const float suits = own_ ? t->p[K_SELF] : t->p[K_SEX] == TWO_TYPES && *tree >= 0 && trees[*tree].used && trees[*tree].sex == t->sex ? .4f : 1; if (rndf() < suits) { veg_tone[c] |= T_SET; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) { const int z = c + v * W + u; if (z >= 0 && z < CELLS && veg_tree[z] == ti + 1 && veg[z] && WHAT(veg_tone[z]) == OF_BLOOM && rnd() % 3 == 0) veg_tone[z] |= T_SET; } /* it works its way over the cluster */ if (!own_) memcpy(t->mate, genes, sizeof t->mate); } }
    if (*kind != t->kind || rnd() % 3 == 0) { *kind = t->kind; *tree = ti; memcpy(genes, t->p, sizeof t->p); } // it carries pollen from tree to tree for a while
}
/** One that has come over the hills may have been to a tree of this kind there. */
void bloom_dust(int c, int* kind, float* genes) { if (c >= CELLS) { *kind = 8 + fl[(c - CELLS) / MAX_ORGANS].kind; genes[0] = .85f + rndf() * .3f; genes[1] = 5 + rnd() % 7; return; } *kind = trees[veg_tree[c] - 1].kind; memcpy(genes, kinds[*kind], sizeof kinds[0]); }
int fruit_at(float x, float y) { for (int v = -5; v <= 5; v++) for (int u = -5; u <= 5; u++) { const int X = x + u, Y = y + v; float a, e; if (in_world(X, Y) && veg[Y * W + X] == tree_seed && veg_tree[Y * W + X] && crown_spot(Y * W + X, &a, &e) >= 0 && hypotf(a - x, e - y) < 2.2f) return 1; } return 0; }
int fruit_take(int c, int* tone, int* slot) { if (!veg[c] || !veg_tree[c] || veg[c] != tree_seed) return 0; Tree* t = &trees[veg_tree[c] - 1]; *tone = veg_tone[c] & NO_MARKS; *slot = rnd() % 3 ? -1 : beget(t); crown_gone(t, c); return 1; }
/** Somewhere to sit: an outer twig near a place. */
int perch_pick(float x, float y, int* node) {
    int best = -1, some[MAX_TREES], n = 0; float bd = 1e9f; for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && !trees[i].awake && trees[i].n >= 40) some[n++] = i;
    for (int q = 0; q < 160 && n; q++) { const int i = some[rnd() % n]; const Tree* t = &trees[i]; const int k = 1 + rnd() % (t->n - 1); const Node* o = &t->node[k]; if (o->dead || !o->made || o->want < .7f || !o->order) continue; const float e = hypotf(o->x - x, (o->y - y) * 1.5f) + rndf() * 12; if (e < bd) { bd = e; best = i; *node = k; } } return best;
}
int perch_spot(int i, int k, float* x, float* y) { const Tree* t = &trees[i]; if (!t->used || t->awake || k >= t->n || t->node[k].dead) return 0; *x = t->node[k].x + t->node[k].bx; *y = t->node[k].y + t->node[k].by - 1; return 1; }
void perch_load(int i, int k, float fx, float fy) { trees[i].node[k].hx += fx; trees[i].node[k].hy += fy; }
static void foliage(void) {
    for (int i = 0; i < MAX_TREES; i++) { Tree* t = &trees[i]; t->lit = 0; t->nmale = t->nopen = t->nfruit = 0; } nopen = nripe = seen_open = seen_ripe = 0;
    for (int c = (tick >> 4 & 7); c < CELLS; c += 8) if (own_tree[c] && rock[c] == timber && rock_shade[c] < 200) { const int is = rock_shade[c], to = wood_tone(&trees[own_tree[c] - 1], own[c], c); rock_shade[c] = to > is + 3 ? is + 3 : to < is - 3 ? is - 3 : to; }
    for (int c = 0; c < CELLS; c++) if (veg[c] && veg_tree[c]) {
        Tree* t = &trees[veg_tree[c] - 1]; if (WHAT(veg_tone[c]) != OF_LEAF) { crown_life(veg_tree[c] - 1, c); continue; } t->lit += use_of(light[c], t->p[K_HALF]); int d0 = veg_dry[c];
        if (t->grown && t->p[K_DECID] > 0 && !t->awake && turning(t, c)) continue;
        int bad = t->sap < .1f || t->dying || light[c] < .03f || (rock[c] && !own_tree[c]) || resting[c];
        const Node* o = &t->node[veg_node[c]]; if ((rnd() & 7) == 0) { const int is = veg_tone[c] & 31, to = leaf_tone(o, c % W, c / W); if (to != is) veg_tone[c] += to > is ? 1 : -1; } // the crown grows, and what was lit is shaded
        if (o->jin && (rnd() & 3) == 0) { leaf_off(c, 1); continue; }
        if (d0 > 110) d0 += 2; else if (o->inner > t->p[K_LEAF_DEEP] + 1 && (rnd() & 31) == 0) d0 = 111; else if (bad) d0 += rnd() & 3; else if (d0) d0--; else if (rndf() < t->p[K_FALL]) d0 = 111; // old age
        // A gust shakes loose what was ready to go: old leaves, and blossom.
        if (air_moving() && !t->awake) { float a, e; air_sample(c % W, c / W, &a, &e); const float s = fminf(fabsf(a) + fabsf(e) - 30, 60); if (s > 0 && rndf() < s * s * (d0 > 60 ? 4e-6f : 2e-4f * t->p[K_FALL] * 5)) { leaf_off(c, 1); continue; } }
        if (d0 >= 255) { veg_dry[c] = 255; leaf_off(c, 1); } else veg_dry[c] = d0;
    }
    pollen();
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].leaves) leaves_drop(i, 0);
}
/* Whether a tree's own seed gets going where it lies. It's weighed up once, when the ground and light would do, and most don't make it.
 * Seedlings do worse near a grown tree of their own kind for maple, cherry, elm and juniper, and better for pine; small seeds are held back by
 * litter and turf, and big ones less. Kinds that bear shade can start in it, and wait there. */
static int may_start(int i, int x, int y, int kind, int woods) {
    const int c = y * W + x; const float* p = kinds[kind % (nkinds ? nkinds : 1)]; if (use_of(light[c], p[K_HALF]) < .36f || g.spare[i] > 0) return g.spare[i] > 0;
    int lit_ = 0, turf = 0, kin = 0; for (int e = -2; e <= 2; e++) for (int q = -2; q <= 2; q++) { const int X = x + e, Y = y + q; if (in_world(X, Y) && (e || q)) { lit_ += resting[Y * W + X] && litter_at(Y * W + X); turf += veg[Y * W + X] == straw; } }
    for (int k = 0; k < MAX_TREES; k++) kin += trees[k].used && trees[k].kind == kind && trees[k].grown && abs(trees[k].base % W - x) < 45;
    const float held = clampf(lit_ / 5.f + turf / 8.f, 0, 1), own_ = kin ? p[K_KIN] : 1, room = clampf((MAX_TREES - 6 - woods) / 10.f, 0, 1);
    if (rndf() < .6f * own_ * room * (1 - held * (1 - p[K_GRIT]))) return 1; g.spare[i] = 1.5f; return 0;
}
static float soaked(int x, int y) { float s = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (in_world(x + i, y + j)) { int q = g_head[(y + j) * W + x + i]; if (q >= 0) s = fmaxf(s, grain_full(q)); } return s; }
/** Worms and roots work food down from the top, a little at a time, and what was adrift comes to rest: rich dark earth above, pale below. */
static void earth(void) {
    for (int q = 0; q < 1400 && g.n; q++) {
        const int i = rnd() % g.n, c = g.cell[i]; if (g.fl[i] & (G_HELD | G_AWAKE) || mat[g.mat[i]][P_PORES] <= 0) continue; const int to = rnd() % 3 == 0 ? c + (rnd() & 1 ? 1 : -1) : c + W; if (to >= CELLS || c % W < 1 || c % W > W - 2) continue; const int j = g_head[to];
        if (j < 0 || (g.fl[j] & (G_HELD | G_AWAKE)) || mat[g.mat[j]][P_PORES] <= 0) continue; const float down = to == c + W ? .93f : 1, t = (g.rich[i] * down - g.rich[j]) * (g.rich[i] > 1 ? .3f : .12f) * (EARTH(g.mat[i]) && EARTH(g.mat[j]) ? 1 : .3f); g.rich[i] -= t; g.rich[j] += t;
    }
    for (int q = 0; q < 12 && food_loose > 1e-4; q++) { const int x = rnd() % W; for (int y = 0; y < H; y++) if (resting[y * W + x]) { const int i = g_head[y * W + x]; if (i >= 0 && mat[g.mat[i]][P_PORES] > 0) { const float t = fminf(food_loose, .002f + food_loose * .02f); g.rich[i] += t; food_loose -= t; } break; } }
}
/** Seeds wait for damp soil and light; what has fallen rots where it's damp. */
static void litter(void) {
    float bulk = 0; for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].tree && b[i].mat == timber && b[i].lying) bulk += b[i].n * .3f; earth();
    int woods = 0; for (int k = 0; k < MAX_TREES; k++) woods += trees[k].used;
    const float dt = 2 * EVERY * DT;
    for (int i = g.n - 1; i >= 0; i--) {
        int m = g.mat[i]; if (m != leafy && m != straw && m != timber && m != petal && m != wild_seed && m != tree_seed && m != mushroom && m != frond) continue;
        if (m == wild_seed && g.shade[i] & S_FLOATS && !(g.fl[i] & G_HELD) && liquid_touch(g.x[i], g.y[i] + 1) > .2f && rndf() < dt / 60) g.shade[i] &= ~S_FLOATS; // waterlogged at last, it sinks
        if (g.fl[i] & (G_HELD | G_AWAKE)) continue;
        if (tree_wood(g.cell[i])) { // it came down behind the trunk: it works its way out to the side, before it sprouts or rots
            const int c = g.cell[i]; int z = -1; float bd = 1e9f; for (int v = -6; v <= 3; v++) for (int u = -9; u <= 9; u++) { int X = c % W + u, Y = c / W + v; float e = u * u + v * v * 3; if (e < bd && in_world(X, Y) && bare(Y * W + X)) { bd = e; z = Y * W + X; } }
            if (z >= 0) grain_to(i, z); continue;
        }
        int c = g.cell[i], x = c % W, y = c / W, j = y + 1 < H ? g_head[c + W] : -1; float full = j >= 0 ? grain_full(j) : 0, wet = liquid_touch(x + .5f, y + .5f);
        const int fruit = m == tree_seed && WHAT(g.shade[i]) == OF_FRUIT, slot = (int)g.temp[i] - 100; if (fruit && slot < 0 && g.spare[i] < 1.5f) { if ((g.spare[i] = fmaxf(g.spare[i], 0) + dt / 25) < 1.5f) continue; } // fruit with nothing sound in it lies a while, then rots
        if ((m == wild_seed || m == tree_seed) && g.spare[i] < 1.5f) {
            if (m != wild_seed || g.temp[i] < 100) lies[x] = 40; /* seed from a plant here waits for its own sort of place, and leaves this one to others */ if (j >= 0 && resting[c + W] && litter_at(c + W) && (rnd() & 3) == 0) { grain_swap(i, j); continue; } // seeds sift down through litter
            // It may lie on another seed, and a tree can push up through a little loose cover.
            for (int q = 2; q < 4 && j >= 0 && m == tree_seed && y + q < H && (g.mat[j] == wild_seed || litter_at(g.cell[j])); q++) { j = g_head[c + q * W]; full = j >= 0 ? grain_full(j) : 0; }
            int over = y > 0 && ((rock[c - W] && !own_tree[c - W]) || firm(c - W) || (resting[c - W] && y > 1 && resting[c - 2 * W] && (m != tree_seed || !litter_at(c - 2 * W))));
            const int from = m == wild_seed ? (int)g.temp[i] - 100 : -1; if (from >= 0 && g.spare[i] == 0) { if (rnd() % 100 > (wild[from & 127][F_FIRST] > 0 ? 80 : 55)) { g.spare[i] = 1.5f; continue; } g.spare[i] = -.01f; } // most come to nothing: eaten, or never sound
            const int kind = m == wild_seed && !over ? from >= 0 ? suits(x, y, from & 127) : choose(x, y) : -1, good = m == wild_seed ? kind >= 0 : j >= 0 && EARTH(g.mat[j]) && resting[c + W] && full > .15f && wet < .2f && !over && (fruit ? may_start(i, x, y, KIND(g.shade[i]), woods) : light[c] > .1f); if (g.spare[i] >= 1.5f) continue;
            // Nothing in it suits this spot yet: it waits, for a good while. Buried, it keeps for ever.
            if (good) g.spare[i] = fmaxf(g.spare[i], 0) + dt / (m == tree_seed ? 5 : 3); else if (!over && (g.spare[i] -= dt / (from >= 0 ? 80 : 500)) < -1) g.spare[i] = 1.5f;
            if (!good || g.spare[i] < 1) continue;
            // It opens: the seed's own matter is the first the plant has.
            float w = mat[m][P_DENSITY] * WATERY; int tone = g.shade[i]; float held = g.wet[i], fine = g.silt[i]; const int own_ = fruit && slot >= 0 && slot < SEEDS, kin = own_ ? KIND(tone) : m == tree_seed && g.temp[i] >= 200 ? (int)g.temp[i] - 200 : -1; heir = own_ && bank_kind[slot] == kin ? bank[slot] : 0; grain_drop(i);
            if (m == wild_seed ? kind == 0 ? blade_new(x, y, w + held) : wild_new(x, y, kind, w + held) && (from < 0 || takes_after(&fl[nfl - 1], from)) : tree_new(x, y, w + held + 1.2f, kin, own_ ? 26 : 10)) { removed[m]++; poured[water] += w; carbon += mat[m][P_DENSITY] - w; if (m == tree_seed) { float take = 1.2f, got = 0; for (int e = 0; e < 60 && got < take; e++) { int z = g_head[clampi(y + 1 + e / 7, 0, H - 1) * W + clampi(x + e % 7 - 3, 0, W - 1)]; if (z >= 0) { float q = fminf(g.wet[z], take - got); g.wet[z] -= q; got += q; } } for (int e = 0; e < MAX_TREES; e++) if (trees[e].used && trees[e].base == c) trees[e].sap -= take - got; } if (fine > 0) { int z = g_head[c + W]; // the dust on it stays in the ground, or washes to the nearest there is
                for (int r = 1; r < 24 && z < 0; r++) for (int v = -2; v <= 6 && z < 0; v++) for (int e = -1; e <= 1 && z < 0; e += 2) if (in_world(x + e * r, y + v)) z = g_head[(y + v) * W + x + e * r];
                if (z >= 0) g.silt[z] += fine; else { removed[soil] += fine; carbon += fine * mat[soil][P_DENSITY]; } } }
            else { int z = grain_new(x + .5f, y + .5f, m); if (z >= 0) { g.shade[z] = tone; g.wet[z] = held; g.silt[z] = fine; g.spare[z] = 1.5f; } }
            continue;
        }
        // Damp things rot fastest, but in the end everything does. Where litter lies thick, its own weight
        // packs it down and keeps it damp, so it goes faster the deeper it is, and the heap settles as
        // it goes: what stays is a thin layer.
        int thick = 1; for (int e = -1; e <= 1; e += 2) for (int q = c + e * W; q >= 0 && q < CELLS && thick < 12 && resting[q] && litter_at(q); q += e * W) thick++;
        const float dt_ = dt * (1 + 9 * fmaxf(thick - 2.f, 0) + 9 * fmaxf(thick - 2.f, 0) * fmaxf(thick - 3.f, 0));
        float damp = fmaxf(fmaxf(grain_full(i), wet), fmaxf(full * .8f, .4f)), slow = m == timber ? 1.6f : m == leafy ? 1 / fmaxf(kinds[KIND(g.shade[i]) % (nkinds ? nkinds : 1)][K_ROTS], .2f) : 1; if (thick > 2) slow = fminf(slow, 1); bulk += m == timber ? .3f : 1; if (g.spare[i] < 1) { g.spare[i] = fminf(g.spare[i] + dt_ / (6 * slow), 1); continue; }
        if ((g.spare[i] += dt_ * damp / (4 * slow)) < 2) continue;
        // Gone: most of it goes back to the air, as real litter does, and the rest is soil. (How much is an estimate.)
        if (j < 0) { for (int e = -3; e <= 3 && j < 0; e++) if (x + e >= 0 && x + e < W && e) j = g_head[c + e]; if (j < 0) { g.spare[i] = 1.9f; continue; } }
        const float s = mat[m][P_DENSITY] * (1 - WATERY) * .3f / mat[soil][P_DENSITY] * clampf((float)carbon / 20000, 0, 1);
        float w = mat[m][P_DENSITY] * WATERY; removed[m]++; poured[water] += w; vapour += w + g.wet[i]; carbon += mat[m][P_DENSITY] - w - s * mat[soil][P_DENSITY]; poured[soil] += s;
        { const float gives = food_dead * clampf((m == timber ? .3f : 1) / fmaxf(dead_bulk, 1), 0, 1); food_dead -= gives; g.rich[i] += gives; } const float rich_ = g.rich[i]; g.rich[i] = 0; g.rich[j] += rich_;
        int at = g.cell[j]; float fine = g.silt[i] + s + g.silt[j]; g.silt[j] = 0; grain_drop(i); j = g_head[at];
        if (fine >= 1 && bare(c)) { int z = grain_new(x + .5f, y + .5f, soil); if (z >= 0) fine -= 1; }
        g.silt[j] += fine;
    }
    dead_bulk = bulk;
}

/** For tests: food that can't be accounted for. Should be 0. */
EXPORT double food_off(void) { double t = food_dead + food_loose; for (int i = 0; i < g.n; i++) t += g.rich[i]; for (int i = 0; i < nblades; i++) t += blades[i].food; for (int i = 0; i < nfl; i++) t += fl[i].food; for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) t += trees[i].food; return t - food_in + food_out; }
/** For tests: the food in the ground, 0 at the top of a column down to 40 px, or 1 all of it, 2 what's dead. */
EXPORT float food_at(int x, int d_) { int y = 0; while (y < H - 1 && !firm(y * W + x)) y++; y += d_; const int i = y < H ? g_head[y * W + x] : -1; return i < 0 ? -1 : g.rich[i]; }

/** Moss: a film that takes hold on wood and stone where it stays damp, and spreads from there. */
static void moss_at(float* m, float damp, float beside, int surface) {
    if (!surface && beside < .6f) damp = 0;
    if (damp > .3f) { if (*m <= 0) { if (rndf() < .0006f + (beside > .35f ? .03f : 0)) *m = .06f; } else *m += (surface ? 1 - *m : .5f - *m) * .02f; }
    else if (*m > 0) { *m -= .0025f; if (*m < 0) *m = 0; }
}
static void moss(void) {
    if (!mossy) return;
    for (int y = 1; y < H - 1; y++) for (int x = 1; x < W - 1; x++) {
        int c = y * W + x; if (!rock[c]) continue; int s = bare(c - 1) || bare(c + 1) || bare(c - W) || bare(c + W); if (!s && rock_moss[c] <= 0 && rock_moss[c - W] < .6f) continue;
        if (light[c] < .03f && rock_moss[c] <= 0) continue;
        moss_at(&rock_moss[c], fmaxf(rock_damp[c], s ? soaked(x, y) : rock_moss[c - W]), fmaxf(fmaxf(rock_moss[c - 1], rock_moss[c + 1]), fmaxf(rock_moss[c - W], rock_moss[c + W])), s);
    }
    // On soil it's a green skin over whatever the grass leaves bare. It goes wherever its grain goes.
    for (int i = 0; i < g.n; i++) if (EARTH(g.mat[i]) && !(g.fl[i] & (G_HELD | G_AWAKE))) {
        int c = g.cell[i], x = c % W, y = c / W; if (x < 1 || y < 1 || x > W - 2 || y > H - 2) continue; float* m = &g.spare[i];
        int s = !firm(c - 1) && !rock[c - 1] || !firm(c + 1) && !rock[c + 1] || !firm(c - W) && !rock[c - W], under = 0; float l = fmaxf(light[c - W], fmaxf(light[c - 1], light[c + 1])), near_ = 0;
        if (!s) { int q = g_head[c - W]; under = q >= 0 && EARTH(g.mat[q]) && g.spare[q] > .75f; if (!under) { if (*m > 0) *m = fmaxf(*m - .004f, 0); continue; } }
        for (int j = -1; j <= 1; j++) for (int e = -1; e <= 1; e++) { int q = g_head[c + j * W + e]; if (q >= 0 && q != i && EARTH(g.mat[q])) near_ = fmaxf(near_, g.spare[q]); }
        float damp = grain_full(i); int good = damp > .1f && (under || l > .04f) && liquid_touch(x + .5f, y - .5f) < .5f;
        if (!good) { if (*m > 0) *m = fmaxf(*m - .004f, 0); }
        else if (*m <= 0) { if (rndf() < .004f + (near_ > .25f ? .35f : 0)) *m = .05f; }
        else *m += ((under ? .45f : 1) - *m) * .05f;
    }
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].held) {
        Body* o = &b[i]; const float holds_ = clampf(o->n ? o->wet / (o->n * FIBRES) : 0, 0, 1) * (.6f + .4f * clampf(o->rot * 2, 0, 1)); // soft wood stays damp, which moss likes
        for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) if (o->k.px[v][u]) {
            int s = !o->k.px[v][u - 1] || !o->k.px[v][u + 1] || !o->k.px[v - 1][u] || !o->k.px[v + 1][u]; float near_ = fmaxf(fmaxf(o->moss[v][u - 1], o->moss[v][u + 1]), fmaxf(o->moss[v - 1][u], o->moss[v + 1][u]));
            if (!s && near_ < .6f && o->moss[v][u] <= 0) continue;
            float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; int x = floorf(o->ox + lx * o->c - ly * o->s), y = floorf(o->oy + lx * o->s + ly * o->c); if (!in_world(x, y)) continue;
            if (s && holds_ > .06f && o->moss[v][u] <= 0 && rnd() % 160 == 0) o->moss[v][u] = .06f;
            if (o->cane && o->moss[v][u] <= .06f && (u * 7 + v * 13 + (u * v >> 2)) % 9 > 1) { o->moss[v][u] = 0; continue; } // on the smooth skin of bamboo it only gets a hold here and there
            moss_at(&o->moss[v][u], fmaxf(fmaxf(o->damp[v][u], mat[o->mat][P_BEND_HZ] > 0 && s && holds_ > .06f ? .25f + holds_ : 0), s ? soaked(x, y) : near_), near_, s);
        }
    }
}

/* Dead wood. Thin wood rots first: a twig has far more surface for its size than a log, and dries and wets
 * right through. So each pixel's time depends on how thick the wood is around it: a fallen branch loses its twigs and
 * side shoots, then what's left is a log, which softens slowly, grows moss and mushrooms, and crumbles from
 * the outside in. It all goes faster where it's damp; under water there's too little air for it. Beams and posts
 * are seasoned timber and stay sound. */
static float lasts(float wide) { return 18 * powf(wide, 1.6f) * (1 + 1.5f * clampf((wide - 2) * .5f, 0, 1)); } // damp seconds
static void rots(int i, float damp) {
    Body* o = &b[i]; static uint8_t n5[LN][LN], gone[LN][LN]; float most = 0; int any = 0; memset(gone, 0, sizeof gone);
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) { int n = 0; if (o->k.px[v][u]) for (int y = v > 2 ? v - 2 : 0; y <= v + 2 && y < LN; y++) for (int x = u > 2 ? u - 2 : 0; x <= u + 2 && x < LN; x++) n += o->k.px[y][x]; n5[v][u] = n; }
    o->old += (.25f + .75f * damp) * (o->touch > .9f ? .25f : 1);
    // Fungus gets in from the ground, here and there, and spreads from pixel to pixel through the damp wood. Only what it has reached rots.
    for (int more = 0; more < (o->n < 60 ? 3 : 1); more++) if (rndf() < .1f + .4f * damp) for (int q = 0; q < 12; q++) { const int u = 1 + rnd() % (LN - 2), v = 1 + rnd() % (LN - 2); if (o->k.px[v][u] && !o->rotten[v][u] && (!o->k.px[v][u - 1] || !o->k.px[v][u + 1] || !o->k.px[v - 1][u] || !o->k.px[v + 1][u])) { o->rotten[v][u] = 30; break; } }
    for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) if (o->rotten[v][u] && o->k.px[v][u]) {
        o->rotten[v][u] = clampi(o->rotten[v][u] + (o->n < 60 ? 14 : 6) + 24 * damp, 0, 255); if (o->rotten[v][u] < 90 || rndf() > .25f + .6f * damp) continue;
        const int a = rnd() & 3, U_ = u + (a == 0) - (a == 1), V_ = v + (a == 2) - (a == 3); if (o->k.px[V_][U_] && !o->rotten[V_][U_] && o->jin[V_][U_] < 128) o->rotten[V_][U_] = 20;
    }
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) {
        int n = 0; for (int y = v > 2 ? v - 2 : 0; y <= v + 2 && y < LN; y++) for (int x = u > 2 ? u - 2 : 0; x <= u + 2 && x < LN; x++) if (n5[y][x] > n) n = n5[y][x];
        const float wide = o->girth[v][u] ? fmaxf(o->girth[v][u] / 16.f, 1) : n / 5.f, t = lasts(wide) * (o->jin[v][u] > 128 ? 3 : 1); if (t > most) most = t; // stripped, bleached wood lasts longest
        const int s = !u || !v || u == LN - 1 || v == LN - 1 || !o->k.px[v][u - 1] || !o->k.px[v][u + 1] || !o->k.px[v - 1][u] || !o->k.px[v + 1][u];
        const uint32_t h = (u * 73856093u ^ v * 19349663u ^ o->seed * 83492791u) * 2654435761u; if (s && o->rotten[v][u] > 200 && o->old > t * (.75f + (h >> 24) / 255.f * .8f) && (rnd() & 3) == 0) { gone[v][u] = 1; any = 1; }
    }
    o->rot = most > 0 ? o->old / (most * 1.1f) : 0; if (any) body_lose(i, gone);
}
/* Mushrooms: the fruit of what's eating the wood. They come up where it's damp and dead: a stem, a cap on that, then the
 * cap spreads. Each pixel is a real one, made as leaves are. */
enum { M_STEM = 32, M_CAP = 64, M_EDGE = 96 };
static void fungus_off(int i, int u, int v) {
    Body* o = &b[i]; const int what = o->fungus[v][u]; if (!what) return; const float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; o->fungus[v][u] = 0; o->nfungus--;
    fall(floorf(o->ox + lx * o->c - ly * o->s), floorf(o->oy + lx * o->s + ly * o->c), mushroom, what & 31, .3f, o->vx * .5f, o->vy * .5f);
}
void fungus_drop(int i) { if (b[i].nfungus) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) fungus_off(i, u, v); }
static int fungus_put(int i, int u, int v, int what) {
    Body* o = &b[i]; if (u < 0 || v < 0 || u >= LN || v >= LN || o->k.px[v][u] || o->fungus[v][u]) return 0; const float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; const int x = floorf(o->ox + lx * o->c - ly * o->s), y = floorf(o->oy + lx * o->s + ly * o->c);
    if (!roomy(x, y) || !pay(&o->wet, mushroom)) return 0; o->fungus[v][u] = what; o->nfungus++; return 1;
}
static void fungi(int i, float damp) {
    Body* o = &b[i]; const int flat = fabsf(o->c) > .7f, U_ = flat ? 0 : o->s > 0 ? -1 : 1, V_ = flat ? (o->c > 0 ? -1 : 1) : 0; // which way is up, on its own grid
    if (o->nfungus) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->fungus[v][u] >= M_STEM && o->fungus[v][u] < M_CAP) {
        const int tone = o->fungus[v][u] & 31, cu = u + U_, cv = v + V_, ok = u - U_ >= 0 && v - V_ >= 0 && u - U_ < LN && v - V_ < LN && o->k.px[v - V_][u - U_];
        if (!ok || rndf() < (damp > .15f ? .006f : .04f)) { for (int y = v - 1; y <= v + 1; y++) for (int x = u - 1; x <= u + 1; x++) if (x >= 0 && y >= 0 && x < LN && y < LN && (o->fungus[y][x] >= M_CAP || (x == u && y == v))) fungus_off(i, x, y); return; }
        if (rnd() & 3) continue; const int hue = tone % 12; // its cap's shade goes with its stem's
        if (!fungus_put(i, cu, cv, M_CAP | (2 + hue)) && (tone & 1) && cu >= 0 && cv >= 0 && cu < LN && cv < LN && o->fungus[cv][cu]) { const int side = rnd() & 1 ? 1 : -1; fungus_put(i, cu + (flat ? side : 0), cv + (flat ? 0 : side), M_EDGE | (5 + hue)); }
    }
    const float ripe = o->lying ? clampf(o->rot * 3, 0, 1) : clampf((body_full(o) - .35f) * 1.5f, 0, .6f); if (damp < .1f || o->n < 10 || o->nfungus > 3 + o->n / 12 || rndf() > ripe * .3f) return;
    for (int q = 0; q < 40; q++) { // near one that's there already, more often than not
        const int u = 1 + rnd() % (LN - 2), v = 1 + rnd() % (LN - 2); if (!o->k.px[v][u] || o->rotten[v][u] < (o->lying ? 180 : 0) || o->k.px[v + V_][u + U_]) continue; // where there's enough fungus in the wood to feed one
        int beside = 0; for (int y = v - 5; y <= v + 5; y++) for (int x = u - 5; x <= u + 5; x++) if (x >= 0 && y >= 0 && x < LN && y < LN && o->fungus[y][x]) beside = 1;
        if (o->nfungus && !beside && (rnd() & 3)) continue; if (fungus_put(i, u + U_, v + V_, M_STEM | (20 + (rnd() % 12)))) return;
    }
}
static void deadwood(void) {
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].tree && b[i].mat == timber) {
        Body* o = &b[i]; const float damp = clampf(fmaxf(o->wet / (o->n * FIBRES), soaked(o->x, o->y + fabsf(o->c) * o->hh + fabsf(o->s) * o->hw + 1)), 0, 1);
        if (o->lying && !o->held && o->touch < .5f) o->wet += (.7f * o->n * FIBRES * damp - o->wet > 0 ) ? air_take(clampi(o->y, 0, H - 1) * W + clampi(o->x, 0, W - 1), fminf((.7f * o->n * FIBRES * damp - o->wet) * .03f, 1)) : 0; // lying on damp ground, it takes that up
        fungi(i, damp); if (o->lying) rots(i, damp);
    }
}

void plants_step(void) {
    if (tick % 60 == 21) deadwood();
    tick++; if (tick & 1) rustle(); else strands(); drips(); for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) bend(i);
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && (tick + i) % EVERY == 0) { if (trees[i].awake) sway(i); else if (wire_.tree != i) grow(i); }
    switch (tick % (2 * EVERY)) { case 1: shine(); break; case 4: grass(); break; case 6: flowers(); break; case 9: foliage(); break; case 12: litter(); break; case 14: arrive(); break; }
    if (stale) paint(); if (tick % 32 == 15) moss(); if (tick % 64 == 47) roots_show();
}
/** Matter held by plants, for the books. */
double plants_hold(int m) {
    double t = 0;
    if (m == water) { for (int i = 0; i < nblades; i++) t += blades[i].sap; for (int i = 0; i < nfl; i++) t += fl[i].sap; for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) t += trees[i].sap; }
    if (m == tree_seed) t += visitors_hold(); if (m == leafy || m == tree_seed) for (int c = 0; c < CELLS; c++) t += veg[c] == m; if (m == straw) for (int i = 0; i < nblades; i++) t += blades[i].h; if (m == petal || m == frond) t += flowers_hold(m);
    if (m == leafy || m == mushroom) for (int i = 0; i < body_top; i++) if (b[i].used) t += m == leafy ? b[i].leaves : b[i].nfungus;
    return t;
}
EXPORT double carbon_left(void) { return carbon; }
/** For tests: 0 blades, 1 trees, 2 leaves on trees, 3 standing wood, 4 trees that are moving, 5 roots, 6 height of the tallest, 7 mossy pixels. */
EXPORT int plant_stat(int k) {
    int n = 0; if (k == 10) { for (int i = 0; i < body_top; i++) n += b[i].used ? b[i].nfungus : 0; return n; } if (k == 0) return nblades;
    if (k == 8) { for (int i = 0; i < nfl; i++) n += fl[i].dry < .5f; return n; }
    if (k == 15) return settled; if (k == 16) { for (int c = 0; c < CELLS; c++) n += veg[c] == leafy && veg_dry[c] > 90; return n; } if (k >= 20 && k < 44) return trees[k - 20].used ? trees[k - 20].sap * 100 : -1; if (k == 11) { for (int i = 0; i < nfl; i++) n += wild[fl[i].kind][F_HABIT] == FROND; return n; } if (k == 12) { for (int i = 0; i < nfl; i++) n += wild[fl[i].kind][F_TO] > 2; return n; }
    if (k == 14) { for (int c = 0; c < CELLS; c++) n += own_tree[c] && rock[c] && tree_jin(c) > 0; return n; }
    if (k == 9) { for (int i = 0; i < g.n; i++) n += (EARTH(g.mat[i])) && g.spare[i] > .3f; return n; }
    if (k == 7) { for (int c = 0; c < CELLS; c++) n += rock_moss[c] > .3f; for (int i = 0; i < body_top; i++) if (b[i].used) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) n += b[i].k.px[v][u] && b[i].moss[v][u] > .3f; return n; }
    for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) { const Tree* t = &trees[i]; if (k == 6) { for (int q = 0; q < t->n; q++) if (!t->node[q].dead && t->node[q].made) n = clampi(t->base / W - t->node[q].y, n, H); } else n += k == 1 ? 1 : k == 2 ? t->leaves : k == 3 ? t->wood : k == 4 ? t->awake : t->nroots; }
    return n;
}
static int fruit_where(int i, int y) { for (int c = 0; c < CELLS; c++) if (veg[c] == tree_seed && veg_tree[c] == i + 1) { float a, e; if (crown_spot(c, &a, &e) >= 0) return y ? e : a; } return -1; }
/** For tests: 8 and 9 where one of its fruit is, 0 its clock in thousandths, 1 flowers open, 2 fruit, 3 what it has saved in hundredths, 4 its kind, 5 whether it's grown up, 6 its sex. */
EXPORT float tree_swing(int i) { return i < MAX_TREES && trees[i].used ? trees[i].swing : -1; } // how far its most moved twig is, across and down, px
EXPORT int tree_stat(int i, int k) { const Tree* t = &trees[i]; return i >= MAX_TREES || !t->used ? -1 : k == 0 ? t->clock * 1000 : k == 1 ? t->nopen : k == 2 ? t->nfruit : k == 3 ? t->purse * 100 : k == 4 ? t->kind : k == 5 ? t->grown : k == 10 ? t->crowd * 100 : k == 11 ? t->starve : k == 12 ? (t->dying > 0) : k == 13 ? t->node[0].z : k == 14 ? t->n : k == 15 ? t->node[1].want * 100 : k == 16 ? t->over * 100 : k == 17 ? t->sap * 100 : k == 18 ? t->wood : k == 19 ? t->sugar * 100 : k == 20 ? t->nroots : k == 21 ? liquid_touch(t->base % W + .5f, t->base / W + .5f) * 100 : k == 22 ? (g_head[t->base] >= 0 ? g.mat[g_head[t->base]] : rock[t->base] ? -2 : -1) : k == 7 ? nripe : k == 8 || k == 9 ? fruit_where(i, k - 8) : t->sex; }
/** For pictures and tests: moves a tree's own year on. */
EXPORT void tree_clock(int i, float to) { if (i < MAX_TREES && trees[i].used) { trees[i].clock = to; trees[i].grown = 1; trees[i].bloomed = 0; } }
/** For tests: over all small plants, 0 heads open, 1 pollinated, 2 ripening or ripe, 3 seed let go so far, 4 come up from it; and for one kind, 100 + kind: its average tint in tenths. */
EXPORT int seed_stat(int k) { int n = 0, a = 0; if (k == 3) return sown; if (k == 4) return come_up; if (k >= 200) { for (int i = 0; i < g.n; i++) n += g.mat[i] == wild_seed && (int)g.temp[i] - 100 >= 0 && ((int)g.temp[i] - 100 & 127) == k - 200; return n; } for (int i = 0; i < nfl; i++) { if (k >= 100) { if (fl[i].kind == k - 100) { a += fl[i].tint; n++; } continue; } for (int q = 0; q < fl[i].n; q++) { const Organ* e = &fl[i].org[q]; if (e->what == HEAD && e->made) n += k == 0 ? e->set < 2 && e->dry <= 0 : k == 1 ? e->set == 1 : e->set == 2; } } return k >= 100 ? n ? a * 10 / n : -1 : n; }
/** For tests and pictures: every open flower of a small plant gets pollen, from a parent `tint` in colour. */
EXPORT void dust_all(int tint) { for (int i = 0; i < nfl; i++) for (int q = 0; q < fl[i].n; q++) if (is_open(&fl[i].org[q]) && !fl[i].org[q].set) pollinate(&fl[i].org[q], fl[i].tall, tint); }
/** For tests: a sound seed of tree i, dropped at x, y, with a mate `taller` hundredths as tall as the kind usually is. */
EXPORT int sow_from(int i, int x, int y, int taller) { Tree* t = &trees[i]; const float had = t->mate[K_HEIGHT]; memcpy(t->mate, t->p, sizeof t->mate); t->mate[K_HEIGHT] = kinds[t->kind][K_HEIGHT] * taller / 100; const int z = grain_new(x + .5f, y + .5f, tree_seed); if (z < 0) return -1; poured[tree_seed]++; g.temp[z] = 100 + beget(t); g.shade[z] = OF_KIND(t->kind) | OF_FRUIT << T_WHAT; t->mate[K_HEIGHT] = had; return z; }
EXPORT int tree_x(int i) { return i < MAX_TREES && trees[i].used ? trees[i].base % W : -1; }
/** For tests: how many plants there are of a kind; the turf counts by the blade. */
EXPORT int wild_count(int k) { int n = 0; if (!k) return nblades; for (int i = 0; i < nfl; i++) n += fl[i].kind == k; return n; }
/** For tests: the kind that would do best at a spot on the ground, or -1. */
EXPORT int wild_best(int x, int y) { Site s; int best = -1; float most = LEAST; if (site(x, y, &s)) for (int k = 0; k < nwild; k++) { const float m = match(k, &s, 0); if (m > most) { most = m; best = k; } } return best; }
/** For tests: the share of the ground, in hundredths, with nothing alive within 8 columns. */
EXPORT int life_cover(void) {
    static uint8_t near_[W]; memset(near_, 0, sizeof near_); int bare_ = 0;
#define NEAR(X, R) for (int e = -(R); e <= (R); e++) if ((X) + e >= 0 && (X) + e < W) near_[(X) + e] = 1
    for (int i = 0; i < nblades; i++) if (blades[i].h) NEAR(blades[i].x, 8); for (int i = 0; i < nfl; i++) if (fl[i].dry < .7f) NEAR(fl[i].x, 8 + (int)wild[fl[i].kind][F_ROOM] / 2); for (int i = 0; i < MAX_TREES; i++) if (trees[i].used) NEAR(trees[i].base % W, 8);
#undef NEAR
    for (int x = 0; x < W; x++) bare_ += !near_[x]; return bare_ * 100 / W;
}
/** For pictures and tests: a plant that has grown for some seconds, all at once, without being weighed up. */
EXPORT int wild_show(int x, int y, int kind, float secs) {
    if (!kind) { if (!blade_new(x, y, .1f)) return 0; Blade* l = &blades[nblades - 1]; poured[straw] += l->goal; l->h = l->goal; poured[water] += .1f; paint(); return 1; }
    if (!wild_new(x, y, kind, .2f)) return 0; poured[water] += .2f; Flower* o = &fl[nfl - 1]; o->worth = .95f; free_growth = 1; for (float t = 0; t < secs; t += .27f) { o->sugar = 60; o->age += .27f; layout(o); tend(o, .27f); } free_growth = 0; layout(o); paint(); return 1;
}
/** For tests and worlds: whether there's firm ground at a pixel. */
EXPORT int firm_at(int x, int y) { return in_world(x, y) && (firm(y * W + x) || (rock[y * W + x] && !own_tree[y * W + x])); }
/** For worlds: whether a pixel is soil, with some depth to it and nothing over it. */
EXPORT int soil_at(int x, int y) { for (int e = -2; e <= 2; e++) for (int q = 1; q < 60 && y - q > 0; q++) if (in_world(x + e, y - q) && body_at[(y - q) * W + x + e]) return 0; return in_world(x, y) && y > 0 && y + 7 < H && footing(y * W + x) & 17 && footing((y + 7) * W + x) && !rock[(y + 7) * W + x] && depth(x, y - 1) < 1 && bare((y - 1) * W + x) && bare((y - 2) * W + x) && bare((y - 3) * W + x); }
/** For worlds: a seed lying on the ground, of a kind of its own (or any, if it's below 0). */
EXPORT int place_seed(int x, int y, int kind) { const int i = grain_add(x + .5f, y + .5f, tree_seed); if (i >= 0 && kind >= 0) g.temp[i] = 200 + kind; return i >= 0; }
/** For worlds: a tree of some kind from the start, still to grow. */
EXPORT int place_tree(int x, int y) { return tree_new(x, y, 0, -1, 10); }
EXPORT int place_kind(int x, int y, int kind) { return tree_new(x, y, 0, kind, 10); }
/** For tests: whose standing wood is at a pixel, + 1, or 0. */
EXPORT int tree_at(int x, int y) { return in_world(x, y) && rock[y * W + x] ? own_tree[y * W + x] : 0; }
/** For tests: how much of its tree's leaves the branch under the shears carries, 0 to 1. */
EXPORT float shears_share(void) { return cut_tree < 0 ? 0 : share_of(&trees[cut_tree], cut_node); }
EXPORT void tree_kind(int x, int k) { for (int i = 0; i < MAX_TREES; i++) if (trees[i].used && trees[i].base % W == x) { trees[i].kind = k; memcpy(trees[i].p, kinds[k], sizeof trees[i].p); } }
