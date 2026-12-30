// One step of the world. The order is: the sun, your hand, air, water, grains, solids, soaking, plants.
#include "zen.h"
/** Where nothing else moves, the sky still does. */
EXPORT void sky_step(void) { sun_step(); air_step(); }
EXPORT void world_step(void) { sun_step(); hand_step(); air_step(); stream_step(); liquid_step(); ripple_step(); froth_step(); grains_step(); solids_step(); soak_step(); damp_step(); age_step(); plants_step(); visitors_step(); }
EXPORT int world_stat(int k) { switch (k) { case 0: return g.n; case 1: return awake_grains; case 2: return d.n; case 3: { int n = 0; for (int i = 0; i < body_top; i++) n += b[i].used; return n; } case 4: { int n = 0; for (int i = 0; i < body_top; i++) n += b[i].used && b[i].awake; return n; } } return 0; }
// Putting solids into a new world, and looking at what is there.
EXPORT int place_log(float x, float y, float a, float len, int m) { int i = log_add(x, y, a, len, m); solids_raster(); return i; }
EXPORT int place_block(float x, float y, float a, float hw, float hh, int m) { int i = body_add(x, y, a, hw, hh, m, 0); solids_raster(); return i; }
EXPORT float body_get(int i, int k) { const Body* o = &b[i]; if (!o->used) return NAN; switch (k) { case 0: return o->x; case 1: return o->y; case 2: return atan2f(o->s, o->c); case 3: return o->vx; case 4: return o->vy; case 5: return o->n; case 6: return o->tree; case 7: return o->ox - o->hx; case 8: return o->oy - o->hy; case 9: return o->s; case 10: return o->rot; case 11: return o->n ? o->wet / (o->n * FIBRES) : 0; case 12: { float m = 0; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) m += o->k.px[v][u] && o->moss[v][u] > .3f; return m; } case 13: return o->nfungus; } return 0; }
EXPORT uint8_t* grains_mat(void) { return g.mat; }
EXPORT float* grains_x(void) { return g.x; }
EXPORT float* grains_y(void) { return g.y; }
EXPORT float* drops_x(void) { return d.x; }
EXPORT float* drops_y(void) { return d.y; }
EXPORT float* drops_silt(void) { return d.silt; }
/** Average speed of the liquid, px/s. */
EXPORT float liquid_speed(void) { float e = 0; for (int i = 0; i < d.n; i++) e += d.vx[i] * d.vx[i] + d.vy[i] * d.vy[i]; return d.n ? sqrtf(e / d.n) : 0; }
/** A log that has lain there for a good while: soft, and sinking in. */
EXPORT int place_old(float x, float y, float a, float len, int m, float rot) { const int i = place_log(x, y, a, len, m); if (i >= 0) for (int k = 0; k < body_top; k++) if (b[k].used && b[k].group == b[i].group) { b[k].lying = 1; b[k].rot = rot; } return i; }
