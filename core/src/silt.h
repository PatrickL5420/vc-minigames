// Silt's physics core: shared state. SPDX-License-Identifier: GPL-3.0-or-later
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

enum { W = 320, H = 200, CELLS = W * H };
enum { HC = 2, GW = W / HC, GH = H / HC, GN = GW * GH }; // the liquid's pressure grid
enum { MAX_GRAINS = 40000, MAX_DROPS = 24000, MAX_BODIES = 600, MAX_JOINTS = 3000 };
static const float DT = 1.f / 60;
#define GRAVITY 260.f
#define M_PER_PX 0.1f
#define MASS_SCALE (M_PER_PX * M_PER_PX) // px of water -> kg in Box2D

// Materials are numbered here and described by numbers sent from materials.ts.
enum { MAX_MATS = 32 };
enum { KIND_NONE, KIND_GRAIN, KIND_LIQUID, KIND_ROCK, KIND_BODY };
enum { P_KIND, P_DENSITY, P_FRICTION, P_COHESION, P_DRAG, P_STRENGTH, P_BEND_HZ, P_R, P_G, P_B, P_VARY, P_BOUNCE, P_COUNT = 16 };
extern float mat[MAX_MATS][P_COUNT];

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline int in_world(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; }
uint32_t rnd(void);
float rndf(void); // 0..1

// ledger.c: the only place matter is made or destroyed.
extern int poured[MAX_MATS], removed[MAX_MATS];
void world_clear(void);

// ground: fixed rock, and grains at rest, both by pixel.
extern uint8_t rock[CELLS];     // material of fixed rock, or 0
extern uint8_t rock_shade[CELLS];
extern uint8_t resting[CELLS];  // whether a resting grain is in this pixel
static inline int solid_at(int x, int y) { return !in_world(x, y) || rock[y * W + x] || resting[y * W + x]; }
void ground_changed(int x, int y); // marks the ground there for rebuilding in Box2D

// grains.c
enum { G_AWAKE = 1, G_HELD = 2 };
typedef struct {
    int n;
    float x[MAX_GRAINS], y[MAX_GRAINS];   // the middle of its cell
    float ox[MAX_GRAINS], oy[MAX_GRAINS]; // how far it is towards the next one
    float vx[MAX_GRAINS], vy[MAX_GRAINS];
    float wet[MAX_GRAINS];                       // how damp its surface is, 0 to 1
    float temp[MAX_GRAINS], spare[MAX_GRAINS]; // for later stages
    int cell[MAX_GRAINS];
    uint8_t mat[MAX_GRAINS], fl[MAX_GRAINS], still[MAX_GRAINS], shade[MAX_GRAINS];
} Grains;
extern Grains g;
extern int g_head[CELLS];     // the grain in each cell, or -1
extern uint8_t on_solid[CELLS]; // a resting grain held up by a solid, not by the ground
extern int awake_grains;
int grain_add(float x, float y, int m);
void grain_remove(int i);
void grain_wake(int i);
void grain_rest(int i);
void grains_wake_near(float x, float y, float r);
void grains_cell_freed(int c, float vy);
int grains_carry(const int* held, int n, int dx, int dy, float vx, float vy);
int grain_shove(int i, float nx, float ny, float vx, float vy);
void grains_step(void);
void grains_clear(void);

// liquid.c
typedef struct {
    int n;
    float x[MAX_DROPS], y[MAX_DROPS], vx[MAX_DROPS], vy[MAX_DROPS], mass[MAX_DROPS], temp[MAX_DROPS], spare[MAX_DROPS];
    uint8_t mat[MAX_DROPS], fl[MAX_DROPS];
} Drops;
extern Drops d;
extern float liq_u[GN], liq_v[GN], liq_fill[GN];   // velocity on faces, how full each cell is
extern float liq_fx[GN], liq_fy[GN];               // velocity to add to a cell (pushes from others)
int drop_add(float x, float y, int m);
void drop_remove(int i);
void liquid_step(void);
float liquid_touch(float x, float y);
void liquid_clear(void);
void liquid_sample(float x, float y, float* u, float* v, float* fill);
void liquid_push(float x, float y, float du, float dv); // momentum given to the liquid at a point

// solids.c: Box2D bodies. A log is several pieces joined so that it bends, and can snap.
typedef struct {
    b2BodyId id;
    b2ShapeId shape;
    float hw, hh;                  // half size, px
    float x, y, c, s, vx, vy, w;   // where it is, px
    float dx, dy, dc, ds;          // where it's drawn: in line with the rest of its log
    float sx, sy, sa;              // the same before lining up: it ignores the tiniest movements
    float jx, jy, jt;              // impulse from grains and water this step (Box2D units)
    float load;                    // mass of grains lying on it
    int group;                     // pieces joined into one log
    float sticky;                  // seconds left in which it sticks to what it settles on
    int slow;                      // steps it has been nearly still
    float shrink;                  // 1, or less while being removed
    int removing;
    uint8_t mat, used, seed, awake, held, shown, level, lined;
    float damp[16][16];            // how damp each pixel of it is
} Body;
extern Body b[MAX_BODIES];
extern int body_top;
extern uint16_t body_at[CELLS]; // body index + 1
int body_add(float x, float y, float angle, float hw, float hh, int m, int group);
int log_add(float x, float y, float angle, float len, int m);
void body_remove(int i);
void solids_step(void);

// damp.c: how wet surfaces are.
extern float rock_damp[CELLS];
void damp_step(void);
void damp_clear(void);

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

// hand.c
void hand_step(void);
void hand_after(void);
void hand_clear(void);
