// Zen's physics core: shared state. SPDX-License-Identifier: GPL-3.0-or-later
//
// Units: 1 px = one bit of matter; time in seconds; y points down. A grain or drop is one
// px of matter, so its mass is its material's density. Box2D works in metres (10 px = 1 m).
//
// Each kind of matter is its own file behind the same few calls (xxx_step, xxx_...), and all
// matter enters and leaves through ledger.c, so a part can be replaced without the others.
#pragma once
#include "box2d/box2d.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

#define EXPORT __attribute__((visibility("default")))

enum { W = 640, H = 400, CELLS = W * H };
enum { HC = 2, GW = W / HC, GH = H / HC, GN = GW * GH }; // the liquid's pressure grid
enum { MAX_GRAINS = 140000, MAX_DROPS = 70000, MAX_BODIES = 1000, MAX_JOINTS = 4000 };
static const float DT = 1.f / 60;
#define GRAVITY 260.f
#define M_PER_PX 0.1f
#define MASS_SCALE (M_PER_PX * M_PER_PX) // px of water -> kg in Box2D

// Materials are numbered here and described by numbers sent from materials.ts.
enum { MAX_MATS = 48 };
enum { KIND_NONE, KIND_GRAIN, KIND_LIQUID, KIND_ROCK, KIND_BODY };
enum { P_KIND, P_DENSITY, P_FRICTION, P_COHESION, P_DRAG, P_STRENGTH, P_BEND_HZ, P_R, P_G, P_B, P_VARY, P_BOUNCE, P_PORES, P_FLOW, P_SOFT, P_SILT, P_TOUGH, P_SPLITS, P_AIR, P_LIFE, P_DRY_R, P_DRY_G, P_DRY_B, P_AIR_ENTRY, P_EVEN, P_EARTH, P_FABRIC, P_ACID, P_COUNT };
extern float mat[MAX_MATS][P_COUNT];
/** Ground that anything can root in: how rich it is to begin with. */
#define EARTH(m) (mat[m][P_EARTH] > 0)

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline int in_world(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; }
uint32_t rnd(void);
float rndf(void); // 0..1
static inline uint32_t hash3(int a, int b2, uint32_t c) { uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b2 * 19349663u ^ c * 83492791u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ h >> 16; }
static inline float hashf(int a, int b2, uint32_t c) { return (hash3(a, b2, c) & 0xffff) / 65536.f; }

// ledger.c: the only place matter is made or destroyed.
extern double poured[MAX_MATS], removed[MAX_MATS];
enum { LIFE_NONE, LIFE_WILD_SEED, LIFE_TREE_SEED, LIFE_LEAF, LIFE_GRASS, LIFE_MOSS, LIFE_PETAL, LIFE_MUSHROOM, LIFE_FROND }; // the parts plants need, by material
extern int water, soil; // the material that soaks in, and the one that clouds water
void world_clear(void); void render_walls(void); int near_spring(int x, int y); void warm_clear(void); void warm_step(void); double steam_water(void); int steam_draw(uint8_t* sky_out); uint32_t bark_color(int kind, int girth, float k), bark_at(int c, float k);

// ground: fixed rock, and grains at rest, both by pixel.
extern uint8_t rock[CELLS];     // material of fixed rock, or 0
extern uint8_t rock_shade[CELLS], sky_[CELLS];
extern uint8_t resting[CELLS];  // whether a resting grain is in this pixel
static inline int solid_at(int x, int y) { return !in_world(x, y) || rock[y * W + x] || resting[y * W + x]; }
void ground_changed(int x, int y); // marks the ground there for rebuilding in Box2D

// grains.c
enum { G_AWAKE = 1, G_HELD = 2, G_MOVING = 4, G_CHURNED = 8 }; // churned: it's been moved since it was last firm
typedef struct {
    int n;
    float x[MAX_GRAINS], y[MAX_GRAINS];   // the middle of its cell
    float ox[MAX_GRAINS], oy[MAX_GRAINS]; // how far it is towards the next one
    float vx[MAX_GRAINS], vy[MAX_GRAINS];
    float wet[MAX_GRAINS];                // water held in the pores around it, px
    float seen[MAX_GRAINS];               // how full they were when it last found its footing
    float silt[MAX_GRAINS];               // fine soil stuck to it, px
    float temp[MAX_GRAINS], spare[MAX_GRAINS]; // for later stages
    float rich[MAX_GRAINS];               // plant food held in it: 0 none, 1 as rich as good compost
    int cell[MAX_GRAINS];
    short hx[MAX_GRAINS], hy[MAX_GRAINS]; // while it's held: its place in the handful, from the pointer
    uint8_t mat[MAX_GRAINS], fl[MAX_GRAINS], still[MAX_GRAINS]; uint32_t shade[MAX_GRAINS];
} Grains;
extern Grains g; extern double food_loose, food_in, food_out; // food adrift, on its way back to the ground; what came in and went out
extern int g_head[CELLS];     // the grain in each cell, or -1
extern uint8_t on_solid[CELLS]; // a resting grain held up by a solid, not by the ground
extern int awake_grains;
int grain_new(float x, float y, int m); // the _new and _drop calls move matter from one form
void grain_drop(int i);                 // to another; _add and _remove also enter it in the books
int grain_add(float x, float y, int m);
void grain_remove(int i);
void grain_wake(int i);
void grain_rest(int i);
void grains_wake_near(float x, float y, float r);
void grains_cell_freed(int c, float vy);
int grains_carry(const int* held, int n, int dx, int dy, float vx, float vy);
void grains_follow(int* held, int* n, int* at_x, int* at_y, int dx, int dy, float vx, float vy);
void grains_gather(int* held, int* n, int at_x, int at_y, float far_);
int grains_leap(const int* held, int n, const int* wx, const int* wy, int steps);
int grain_squeeze(int i);
float mud_strength(float full); // how much of itself mud can carry, in px of depth
extern uint8_t mire[CELLS]; // a resting grain too soft to stand on: solids sink into it
int grain_shove(int i, float nx, float ny, float vx, float vy);
void grains_step(void);
float grain_mud(int i);   // how far it has turned to mud, 0 to 1
float grain_cling(int i); // how strongly it moves as one with what it touches
void grains_clear(void);
static inline float grain_mass(int i) { return mat[g.mat[i]][P_DENSITY] + g.wet[i]; }
/** How full a grain's pores are: 0 is dry, 1 is all the water it can hold. */
static inline float grain_full(int i) { float p = mat[g.mat[i]][P_PORES]; return p > 0 ? g.wet[i] / p : 0; }

// liquid.c
typedef struct {
    int n;
    float x[MAX_DROPS], y[MAX_DROPS], vx[MAX_DROPS], vy[MAX_DROPS], mass[MAX_DROPS], temp[MAX_DROPS], spare[MAX_DROPS];
    float silt[MAX_DROPS]; // fine soil carried in it, px
    float tone[MAX_DROPS], under[MAX_DROPS], bed[MAX_DROPS]; // for drawing: how much of a pool's colour it shows, 0 to 1, and how deep it lies, px. They follow slowly, and go where the water goes
    uint8_t mat[MAX_DROPS], fl[MAX_DROPS];
} Drops;
extern Drops d;
enum { D_IN = 128 }; // it's inside a tube
enum { CUP_LONG = 15, CUP_CUT = 8, CUP_HALF = 3, CUP_WALL = 2, CUP_TAIL = 11 }; // a tube: from its joint to its mouth, how much shorter it is on top, half of what's open inside, its wall, and its tail
extern float liq_u[GN], liq_v[GN], liq_fill[GN];   // velocity on faces, how full each cell is
extern float liq_fx[GN], liq_fy[GN];               // velocity to add to a cell (pushes from others)
int drop_new(float x, float y, int m); void stream_clear(void), stream_step(void);
void drop_drop(int i);
int drop_add(float x, float y, int m);
int drops_near(float x, float y, int r, int* out, int most);
void drop_remove(int i);
void liquid_step(void);
float liquid_touch(float x, float y);
void liquid_clear(void);
extern int liquid_ticks; float liquid_full(float x, float y); float liquid_held(float x, float y);

// far.c: life on the land behind the garden
typedef struct { float height, half, wide, leaf[3], light[3], turns[3], petal[3], bloom; int decid, showy, shape; } FarKind; // shape: 0 round, 1 a cone, 2 in tiers
void far_step(void); void kind_look(int k, FarKind* to); float breeze_over(float x); float sky_get(int k), sun_get(int k);

// sea.c
void sea_clear(void), sea_step(void); int sea_here(void), sea_salt(int y); float sea_covers(int x, int y);

// ripple.c
void ripple_clear(void); void ripple_step(void); void ripple_hit(float x, float mass, float speed); int liquid_tops(short* top); float ripple_at(float x);

// froth.c
extern float froth_gas[GN]; void froth_clear(void); void froth_step(void); double froth_water(void);

void liquid_sample(float x, float y, float* u, float* v, float* fill);
void liquid_push(float x, float y, float du, float dv); // momentum given to the liquid at a point

// crack.c: pixels held together by bonds, and how they come apart.
enum { LN = 32, CHIP = 8 }; // a lump's size; anything smaller than CHIP pixels becomes loose grains
typedef struct { uint8_t px[LN][LN], r[LN][LN], d[LN][LN], fixed; } Lump; // filled; damage to the bond on the right, and below (255 is broken); whether the rock goes on outside
extern uint8_t rock_r[CELLS], rock_d[CELLS];
int lump_parts(const Lump* l, uint8_t part[LN][LN], int* size);
extern uint32_t rock_seed; extern uint8_t fold_[CELLS]; // which stroke each pixel of rock belongs to
enum { FAB_ROCK, FAB_STONE, FAB_WOOD, FAB_BARK, FAB_LIME, FAB_SAND, FAB_SLATE, FAB_BASALT, FAB_TUFA, FAB_CHALK, FAB_GRANITE, FAB_LOESS }; // how things are put together inside. Wood that grew upright has its fibres upright
int rock_tone(float x, float y, uint32_t seed, int fabric);
int soil_tone(int x, int y, int deep);
float clod(int x, int y);
int lump_crack(Lump* l, int fabric, uint32_t seed, int hx, int hy, float x, float y, float nx, float ny, float energy, float tough, float splits);
void rock_hit(float x, float y, float nx, float ny, float energy);
int rock_grab(float x, float y, float size);
int rock_drag(float x, float y);
int rock_held(void);
void rock_point(float* x, float* y); // where you took hold of it
void rock_let_go(void);

// solids.c: Box2D bodies, each a lump of pixels. A log is several joined so that it bends, and can snap.
typedef struct {
    b2BodyId id;
    Lump k; int n;                 // its pixels, and how many
    float ox, oy;                  // where the middle of its pixel grid is, px; never moves within the body
    float bx, by, hw, hh;          // the box its pixels take up: its middle (from ox, oy) and half size
    float x, y, c, s, vx, vy, w;   // the middle of that box in the world, how it's turned, and how that moves
    float mx, my;                  // its centre of mass
    float dx, dy, dc, ds;          // where its grid is drawn: in line with the rest of its log
    float sx, sy, sa;              // the same before lining up: it ignores the tiniest movements
    float jx, jy, jt;              // impulse from grains and water this step (Box2D units)
    float mired;                   // how many pixels of mud touch it
    float load;                    // mass of grains lying on it
    int group;                     // pieces joined into one log
    int prev; float rest;          // the piece before it in the log, or -1, and how far along that is
    int ends;                      // which ends are joined to the next piece: 1 left, 2 right
    uint32_t seed; int gx, gy;     // which pattern of layers it has, and where in it the piece was
    uint8_t bedded, grown;         // cut from bedrock; grew upright
    uint8_t mat, used, awake, held, shown, drawn, wedged, level, lined;
    float damp[LN][LN];            // how damp each pixel of it is
    float moss[LN][LN], mud[LN][LN];
    uint8_t round, hung, back;     // a wheel, which is one circle to Box2D; it turns on a pin; it stands behind the rest, so nothing touches it
    uint8_t cane, cup;             // bamboo and not wood; and it's hollow, and holds water
    uint8_t rooted;                // the foot of a tree: the ground is around it, not under it
    uint8_t toned, tone[LN][LN];   // the shade each pixel had when it was part of something fixed
    float wet, weighed, touch;     // water soaked into it, px; how much of that was in its weight when last worked out; share of it in water
    uint8_t lying; float rot, old; // it fell from a tree, so it rots: how far that has gone (1 is all through), and for how long, in damp seconds
    uint8_t fungus[LN][LN]; int nfungus; // mushrooms growing on it, on the same grid
    uint8_t rotten[LN][LN];        // how far fungus has got into each pixel of dead wood, 0 to 255
    uint8_t worn[LN][LN], lich[LN][LN]; // what time has done to each pixel, and what lichen grows on it (age.c)
    uint8_t jin[LN][LN];           // bark stripped and bleached, 0 to 255
    uint8_t girth[LN][LN];         // how thick the branch was that each pixel grew as, in 1/16 px; 0 if it isn't known
    int of;                        // the kind of tree it grew as, + 1; 0 for a plain beam
    int tree, hx, hy;              // the tree it's part of, + 1, and where it was when that stood still
    int leaves; uint8_t leaf[LN][LN], leaf_dry[LN][LN]; uint32_t leaf_tone[LN][LN];
} Body;
extern Body b[MAX_BODIES];
extern int body_top;
extern uint16_t body_at[CELLS]; // body index + 1
int body_add(float x, float y, float angle, float hw, float hh, int m, int group);
int log_add(float x, float y, float angle, float len, int m);
int body_new(float ox, float oy, float angle, const Lump* k, int m, int group);
void body_wedged(int i); // it was cut out of rock: lets it slide out of its own hole
void body_gnaw(int i, float x, float y, float r, int most);
void body_lose(int i, uint8_t gone[LN][LN]); // these pixels of it come loose
void body_weigh(int i);
float body_sound(const Body* o); // how strong its wood is, compared with dry and new
void fungus_drop(int i);
#define FIBRES .18f // water the walls of wood's fibres can hold, px for each px of it: about 30% of its dry weight
#define SODDEN .33f // and the most it takes up with its hollows filling too
static inline float body_full(const Body* o) { return o->n ? o->wet / (o->n * SODDEN) : 0; }
float body_cover(const Body* o, float x, float y);
void chip(float x, float y, float vx, float vy, int m); // a loose pixel, put into the world when there's room
void chip_look(int tone, float dry); // how the last one looks, if it was part of a plant
double chips_waiting(int m);
/** The body's pixel at a point measured from the middle of its grid: 0 if there's none. */
static inline int body_px(const Body* o, float lx, float ly, int* u, int* v) { *u = (int)floorf(lx + LN / 2 + .002f); *v = (int)floorf(ly + LN / 2 + .002f); return *u >= 0 && *v >= 0 && *u < LN && *v < LN && o->k.px[*v][*u]; }
void solids_step(void);

// soak.c: water in the ground, soil in the water, and moisture in the air.
extern double vapour; // given off into the air, but not by whom
void soak_step(void);
float soak_in(int x, float px); // water that settles on the ground in a column; returns how much
void soak_start(int level); // a new world's ground water; level is the row its open water starts at

// damp.c: the film of water on rock and solids, and the smears that mud leaves.
extern float rock_damp[CELLS], rock_mud[CELLS];
void damp_step(void);
void damp_clear(void);

// age.c: how things show their age.
extern uint8_t rock_worn[CELLS], rock_lich[CELLS]; extern float rock_moss[CELLS];
enum { BARK_FLAKED = 80, BARK_CALLUS = 100, BARK_CUT = 150, BARK_HOLLOW = 200 }; // bark: below 80 how deep it has split; then where a scale has come off; then new wood rolling over a cut; the cut itself; and where it has rotted hollow
void age_step(void);
void age_clear(void);
void bark_age(int c, float dt); int bark_bears(int c); // plants.c
float sun_on(int c), sun_round(int c); // light straight from the sun, and from all round
void sun_step(void);
void sun_clear(void);
float sun_get(int k); float sun_air(void); float sun_warm(int c); float steam(float t); // how warm the day is, and a pixel; how much vapour air can hold, against 25 degrees
float dries(int c); float sun_now(void); void sun_day(int n, const float* way, float* share); void light_sweep(float sx, float sy, const uint8_t* kind, const float* passes, int n, float* out); // how fast a pixel dries where it is: 1 at 25 degrees

void solids_clear(void);
void solids_raster(void);
int body_pick(float x, float y, float reach);
int body_push_out(int i, float* x, float* y, float r, float* nx, float* ny);
static inline void body_vel(const Body* o, float x, float y, float* u, float* v) { *u = o->vx - o->w * (y - o->y); *v = o->vy + o->w * (x - o->x); }
void body_impulse(int i, float x, float y, float jx, float jy); // px units
void body_grab(int i, float x, float y);
void body_drag(float x, float y);
void body_release(void);
extern int grabbed;

void body_drop(int i);
void body_reweigh(int i);
void body_borne(int i, int on); // whether its weight is already held by how it grew
void body_turn(float angle);
int group_new(void); int body_stands(int i); void pipe_set(int k, int body, float lx, float ly, float x, float foot);
int limb_link(int a, int c, float x, float y, float thick);
int limb_root(int i, float x, float y, float strength, float thick);
int limbs(int i, int* out, int* ground); // everything that's still one tree with a piece

// plants.c
extern int timber, leafy, straw, wild_seed, tree_seed, mossy, petal, mushroom, frond;
extern uint8_t veg[CELLS], veg_dry[CELLS]; extern uint32_t veg_tone[CELLS]; // leaves and grass: they're in the way of light, but not of matter
int root_wood(int c); extern uint8_t root_show[CELLS]; extern uint8_t root_at[CELLS], own_tree[CELLS];             // whose roots, and whose wood, + 1
extern float rock_moss[CELLS];
/* A tree is deep, and its branches are narrow: what falls on it goes past them, in front or behind.
 * So water, leaves, petals and the like pass a tree's wood and end up on the ground beneath. */
static inline int tree_wood(int c) { return rock[c] && own_tree[c]; }
extern int tree_seed, wild_seed; float seed_air(int i); static inline int floats(int i) { return g.mat[i] == wild_seed && g.shade[i] >> 15; }
static inline int light_grain(int i) { return mat[g.mat[i]][P_AIR] > 0 || g.mat[i] == timber; }
static inline int limb_at(int c) { return body_at[c] && b[body_at[c] - 1].tree; } // the same, while the tree is swinging as solids
extern double carbon, abroad;
void plants_step(void);
// Bees and birds (visitors.c), and what they can ask of the trees.
void visitors_step(void); void visitors_clear(void); double visitors_hold(void); void visitors_draw(uint32_t* img);
float hand_far(float x, float y);
int bloom_pick(int near_, float x, float y, int kind); int ripe_pick(float x, float y); // a pixel, or -1
int crown_spot(int c, float* x, float* y); // where it is now, and its tree; -1 when it's gone
int crown_tone(int c); void bloom_visit(int c, int* tree, int* kind, float* genes); int fruit_at(float x, float y); void bloom_dust(int c, int* kind, float* genes); int fruit_take(int c, int* tone, int* slot);
int perch_pick(float x, float y, int* node); int perch_spot(int tree, int node, float* x, float* y); void perch_load(int tree, int node, float fx, float fy);
enum { GENES = 80 };
void plants_clear(void);
void plants_pick(float x, float y, float r);
void plants_remove(float x, float y, float r, int most);
double plants_hold(int m);
uint32_t plant_shade(int m, int tone, float dry);
void leaves_drop(int i, int all);
int tree_take(float x, float y);
int tree_near(float x, float y);
void tree_knock(int c, float x, float y, float nx, float ny, float e);
void tree_cut(int c);
void shears_aim(float x, float y, float reach, int strip);
void shears_away(void);
void shears_down(void); // put away: no more suggestions
void shears_hold(float x, float y);
int shears_cut(float x, float y, float reach, float most);
void shears_show(void);
int shears_lit(int who);
void branch_aim(float x, float y, float reach);
void wire_take(float x, float y, float reach);
void wire_pull(float x, float y);
void wire_drop(void);
int wire_held(void);
int tree_wired(int who, int c);
int tree_jin(int c);
int branch_strip(float x, float y, float reach);

// air.c: wind.
void air_clear(void);
void air_start(void); // a new world's air
void air_give(int c, float px); // vapour, given off at a pixel
float air_take(int c, float px);
float air_damp(int c); // against what air at 25 degrees can hold
float air_warm(int c); float air_room(int c);
float* air_due(int x);
double air_water(void); // all the water in it
void air_step(void);
void ice_clear(void); void ice_step(float dt, float much, float high); double ice_water(void); // ice.c
void sky_wind(float x, float y, float* a, float* e); float sky_damp(float x, float y); float sky_cloud(float x, float y); void sky_take(float x, float y, float m); void sky_give(float x, float y, float m); void sky_dry(float x, float y, float m); float sky_floor(void); // air.c
void rain_clear(void); void rain_step(void); double rain_water(void); void rain_load(float* to, int a, int wide); float rain_size(void); int rain_drop(float x, float y, float mass); // rain.c
void tree_weigh(int c, float fx, float fy); // pushes on the branch whose leaf is at c
const float* air_shade(float sx, float sy); // sunlight that gets past the clouds
int air_moving(void);
void air_sample(float x, float y, float* u, float* v); // px a second
void air_push(float x, float y, float r, float vx, float vy, float k);
/** Where a pixel of a plant is drawn while the wind bends it. */
int blown(int c, int* x, int* y);
int tree_moved(int c, int leaf, int* x, int* y, float* z);
int tree_joined(int a, int e);

// hand.c
void hand_step(void);
void hand_after(void);
void hand_clear(void);
