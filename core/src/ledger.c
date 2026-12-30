// The world's books: everything that enters or leaves is counted, so it can be checked.
#include "zen.h"
float mat[MAX_MATS][P_COUNT];
double poured[MAX_MATS], removed[MAX_MATS];
int water, soil;
uint8_t rock[CELLS], rock_shade[CELLS], resting[CELLS];
static uint32_t seed = 1;
uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
float rndf(void) { return (rnd() & 0xffffff) / 16777216.f; }

EXPORT void set_seed(uint32_t s) { seed = s ? s : 1; }
EXPORT void set_mat(int m, int p, float v) { if (m > 0 && m < MAX_MATS && p >= 0 && p < P_COUNT) mat[m][p] = v; if (p == P_KIND && v == KIND_LIQUID) water = m; if (p == P_SILT && v > 0) soil = m; if (p == P_BEND_HZ && v > 0) timber = m;
    if (p == P_LIFE) switch ((int)v) { case LIFE_WILD_SEED: wild_seed = m; break; case LIFE_TREE_SEED: tree_seed = m; break; case LIFE_LEAF: leafy = m; break; case LIFE_GRASS: straw = m; break; case LIFE_MOSS: mossy = m; break; case LIFE_PETAL: petal = m; break; case LIFE_MUSHROOM: mushroom = m; break; case LIFE_FROND: frond = m; } }

static uint8_t map[CELLS];
EXPORT uint8_t* map_ptr(void) { return map; }

void world_clear(void) {
    stream_clear(); sea_clear(); warm_clear(); grains_clear(); liquid_clear(); froth_clear(); ripple_clear(); solids_clear(); hand_clear(); plants_clear(); air_clear();
    memset(rock, 0, sizeof rock); memset(rock_r, 0, sizeof rock_r); memset(rock_d, 0, sizeof rock_d); memset(resting, 0, sizeof resting);
    memset(poured, 0, sizeof poured); memset(removed, 0, sizeof removed); food_loose = food_in = food_out = 0;
}

static int filled(int x, int y) { if (x < 0 || x >= W || y >= H) return 1; int k = (int)mat[map[y * W + x]][P_KIND]; return k == KIND_ROCK || k == KIND_GRAIN; }

/** Starts a world from a picture of materials (map_ptr), one per pixel. */
EXPORT void world_load(void) {
    world_clear();
    int level = H; rock_seed = rnd() & 0xffff; int top[W]; for (int x = 0; x < W; x++) { top[x] = 0; while (top[x] < H - 1 && !filled(x, top[x])) top[x]++; }
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < W; x++) {
        int c = y * W + x, m = map[c], k = (int)mat[m][P_KIND];
        if (!m) continue;
        if (k == KIND_ROCK) { rock[c] = m; rock_shade[c] = rock_tone(x, y, rock_seed, mat[m][P_FABRIC]); poured[m]++; ground_changed(x, y); }
        else if (k == KIND_GRAIN) {
            int i = grain_add(x + .5f, y + .5f, m);
            if (i >= 0 && EARTH(m)) g.shade[i] = soil_tone(x, y, m == soil ? y - top[x] : 99); if (i >= 0 && m == soil) { food_in -= g.rich[i]; g.rich[i] = .2f + .4f * expf(-(y - top[x]) / 13.f); food_in += g.rich[i]; } // rich on top, poor below
            // Ground that is well supported is already at rest; the rest finds its own slope.
            if (i >= 0 && filled(x - 1, y + 1) && filled(x, y + 1) && filled(x + 1, y + 1)) grain_rest(i);
        }
        else if (k == KIND_LIQUID) { level = y; drop_add(x + .5f + (rndf() - .5f) * .2f, y + .5f + (rndf() - .5f) * .2f, m); }
    }
    render_walls(); soak_start(level);
}

/** How much of a material is in the world now, in px. */
EXPORT double amount(int m) {
    double t = 0;
    // The same matter can be fixed rock, a loose piece, or chips.
    for (int i = 0; i < CELLS; i++) t += rock[i] == m;
    for (int i = 0; i < g.n; i++) t += g.mat[i] == m;
    for (int i = 0; i < d.n; i++) if (d.mat[i] == m) t += d.mass[i];
    // The same matter in other places.
    if (m == water) { t += air_water() + froth_water(); for (int i = 0; i < g.n; i++) t += g.wet[i]; for (int i = 0; i < body_top; i++) if (b[i].used) t += b[i].wet; }
    if (m == soil) { for (int i = 0; i < d.n; i++) t += d.silt[i]; for (int i = 0; i < g.n; i++) t += g.silt[i]; }
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].mat == m) t += b[i].n;
    t += chips_waiting(m) + plants_hold(m);
    return t;
}
/** Everything's mass together, the carbon in the air and what has come in from outside included: growing and rotting don't change it. */
EXPORT double mass(void) { double t = carbon - abroad; for (int m = 1; m < MAX_MATS; m++) if (mat[m][P_DENSITY] > 0) t += amount(m) * mat[m][P_DENSITY]; return t; }
EXPORT double count_poured(int m) { return poured[m]; }
EXPORT double count_removed(int m) { return removed[m]; }

/** Anything that isn't a number, outside the world or inside rock: should always be 0. */
EXPORT int count_bad(void) {
    int bad = 0;
    for (int i = 0; i < g.n; i++) { float x = g.x[i], y = g.y[i]; if (!(x >= 0 && x <= W && y >= 0 && y <= H)) bad++; else { int c = clampi(y, 0, H - 1) * W + clampi(x, 0, W - 1); if (rock[c] && !own_tree[c]) bad++; } }
    for (int i = 0; i < d.n; i++) { float x = d.x[i], y = d.y[i]; if (!(x >= 0 && x <= W && y >= 0 && y <= H)) bad++; else { int c = clampi(y, 0, H - 1) * W + clampi(x, 0, W - 1); if (rock[c] && !own_tree[c]) bad++; } }
    for (int i = 0; i < body_top; i++) if (b[i].used && !(b[i].x > -5 && b[i].x < W + 5 && b[i].y > -5 && b[i].y < H + 5)) bad++;
    return bad;
}
