// Cracks. A solid thing is a lump of pixels held to its neighbours by bonds. A knock or a pull has
// some energy to spend, and a crack spends it bond by bond, along whichever way through is
// weakest: flaws, old damage, and in wood the direction of the grain. If it gets from one side to
// another, something comes off. If it doesn't, the damage stays and the next knock goes further.
#include "zen.h"
uint32_t rock_seed = 77; // this world's beds
uint8_t rock_r[CELLS], rock_d[CELLS]; // damage to fixed rock's bonds: to the right, and down

/* What things are made of inside. Nothing breaks like a uniform block: rock parts along its beds and
 * joints and round its crystals, wood along its fibres, soil between its clods. This says, for any
 * pixel, which bed, block, crystal or fibre it's part of; the bond between two of the same is
 * strong, and where they differ it's weak. The same layers give each pixel its shade, so what you
 * see is where it will break. */
static inline uint32_t hash3(int a, int b2, uint32_t c) { uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b2 * 19349663u ^ c * 83492791u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ h >> 16; }
static inline float hashf(int a, int b2, uint32_t c) { return (hash3(a, b2, c) & 0xffff) / 65536.f; }
/** The nearest of a jittered lattice of points: crystals and clods. */
static uint32_t crystal(float x, float y, float size, uint32_t seed) {
    int cx = floorf(x / size), cy = floorf(y / size); uint32_t id = 0; float bd = 1e9f;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { uint32_t h = hash3(cx + i, cy + j, seed); float dx = (cx + i + .15f + (h & 255) * (.7f / 255)) * size - x, dy = (cy + j + .15f + ((h >> 8) & 255) * (.7f / 255)) * size - y, e = dx * dx + dy * dy; if (e < bd) { bd = e; id = h; } }
    return id;
}
typedef struct { int bed; uint32_t block, grain; } Fabric; enum { FLINT = 0xf117 };
static float wavy(float v, float len, uint32_t seed) { const int i = floorf(v / len); const float f = v / len - i, t = f * f * (3 - 2 * f); return hashf(i, 51, seed) * (1 - t) + hashf(i + 1, 51, seed) * t; }
/* Beds that were folded: which fold each pixel of fixed rock is in (0 for none), and how far along and across the fold it is, in quarters of
 * a pixel. Beds lie along folds, and joints and columns stand across them. */
static uint8_t fold_[CELLS]; static int16_t lie_[CELLS * 2]; static int folded; static int8_t wash_[CELLS]; // and how much paler or darker it's drawn
EXPORT int8_t* wash_ptr(void) { return wash_; }
EXPORT uint8_t* fold_ptr(void) { return fold_; }
EXPORT int16_t* lie_ptr(void) { return lie_; }
static Fabric rock_fabric(float x, float y, uint32_t seed, int kind) {
    const int stone = kind == FAB_STONE;
    if (kind >= FAB_LIME) {
        const float roll = (wavy(x, 90, seed) - .5f) * 22 + (wavy(x, 31, seed + 1) - .5f) * 6; // beds sag and rise a little along their way
        if (kind == FAB_LIME) { const float v = y + roll * .5f; const int k = floorf(v / 15); const float w = 24 + 16 * hashf(k, 6, seed), u = x + hashf(k, 8, seed) * w + 1.2f * (wavy(v, 6, seed + k) - .5f); return (Fabric){ k, hash3(k, floorf(u / w), seed + 9), crystal(x, y, 5, seed + 11) }; } // thick level beds, cut by upright joints
        if (kind == FAB_SAND) { const float v = y + roll; int k = floorf(v / 9); if (v / 9 - k < hashf(k, 5, seed) * .8f) k--; const float lean = hashf(k, 7, seed) - .5f; return (Fabric){ k, hash3(k, floorf((v + x * lean * .5f) / 3), seed + 9), crystal(x, y, 3, seed + 11) }; } // old dunes: each bed holds thinner slanting ones
        if (kind == FAB_SLATE) { const float dip = folded ? 0 : .35f + .5f * hashf(1, 0, seed), v = y * cosf(dip) + x * sinf(dip) * (seed & 1 ? 1 : -1) + roll * .3f, u = x * cosf(dip) - y * sinf(dip) * (seed & 1 ? 1 : -1); int k = floorf(v / 3); if (hashf(k, 5, seed) < .4f) k--; return (Fabric){ k, hash3(k, floorf((u + hashf(k, 8, seed) * 40) / 26), seed + 9), crystal(x, y, 6, seed + 11) }; } // thin tilted leaves
        if (kind == FAB_BASALT) { const float u = x + 3 * (wavy(y, 60, seed) - .5f), w = 10; int k = floorf(u / w); const float edge = u / w - k; if (edge < .25f * hashf(k, 5, seed)) k--; const float v = y + 60 * hashf(k, 8, seed); return (Fabric){ k, hash3(k, floorf(v / (26 + 22 * hashf(k, 6, seed))), seed + 9), crystal(x, y, 7, seed + 11) }; } // columns, as lava shrank while it cooled
        if (kind == FAB_CHALK) { // soft beds with a line of flints at the foot of most of them
            const float v = y + roll * .5f; const int k = floorf(v / 14), n = floorf(x / 9); const float w = 40 + 30 * hashf(k, 6, seed), dx = x / 9 - n - .5f, dy = v - k * 14 - 11.5f + 1.5f * (hashf(n, k, seed + 3) - .5f), big = .7f + .9f * hashf(n, k, seed + 4);
            if (hashf(k, 5, seed) < .55f && hashf(n, k, seed + 2) < .5f && dx * dx * 81 / (big * big * 4) + dy * dy / (big * big) < 1) return (Fabric){ k, hash3(k, n, seed + 9), FLINT };
            return (Fabric){ k, hash3(k, floorf((x + hashf(k, 8, seed) * w) / w), seed + 9), crystal(x, y, 6, seed + 11) }; }
        if (kind == FAB_GRANITE) { const float v = y + roll; const int k = floorf(v / 17); const float w = 30 + 26 * hashf(k, 6, seed), u = x + hashf(k, 8, seed) * w + 2 * (wavy(v, 9, seed + k) - .5f); return (Fabric){ k, hash3(k, floorf(u / w), seed + 9), crystal(x, y, 2.3f, seed + 11) }; } // sheets that part along the surface, cut into blocks, and crystals you can see
        if (kind == FAB_LOESS) { const float v = y + roll * .4f; const int k = floorf(v / 21); return (Fabric){ k, hash3(floorf((x + 3 * (wavy(v, 30, seed) - .5f)) / 17), k / 3, seed + 9), crystal(x, y, 4, seed + 11) }; } // dust without beds that splits upright; the bands in it are old soils
        return (Fabric){ 0, 0, crystal(x * 1.4f, y, 4, seed + 11) }; // tufa: a crust of old moss, full of holes
    }
    // Beds were laid down level, then tilted and folded; joints cross them, and stop where a bed ends.
    float tilt = (hashf(1, 0, seed) - .5f) * (stone ? 6.28f : .5f), c = cosf(tilt), s = sinf(tilt), u = x * c + y * s, v = y * c - x * s;
    v += 2.6f * sinf(u * .043f + hashf(2, 0, seed) * 6.28f) + 1.1f * sinf(u * .13f + hashf(3, 0, seed) * 6.28f) + .5f * sinf(u * .47f);
    const float thick = stone ? 5.5f : 7; int k = floorf(v / thick); if (v / thick - k < hashf(k, 5, seed) * .7f) k--; // beds of different thickness
    float w = thick * (1.1f + 1.6f * hashf(k, 6, seed)) * (stone ? 1.3f : 1), lean = (hashf(k, 7, seed) - .5f) * .9f; int j = floorf((u + lean * v + hashf(k, 8, seed) * w + .7f * sinf(v * 1.3f + k)) / w);
    return (Fabric){ k, hash3(k, j, seed + 9), crystal(x, y, stone ? 3.4f : 4.2f, seed + 11) };
}
/** The fold at a pixel of this world's rock, or 0. Pieces that came off keep theirs. */
static inline int fold_at(float x, float y, uint32_t seed, int kind) { return seed == rock_seed && kind >= FAB_LIME && kind != FAB_TUFA && in_world((int)x, (int)y) ? fold_[(int)y * W + (int)x] : 0; }
static Fabric fabric_at(float x, float y, uint32_t seed, int kind) {
    const int n = fold_at(x, y, seed, kind); if (!n) return rock_fabric(x, y, seed, kind);
    const int c = (int)y * W + (int)x; folded = 1; Fabric f = rock_fabric(lie_[c * 2] * .25f, lie_[c * 2 + 1] * .25f, seed + n * 31, kind); folded = 0; f.bed += n * 1000; f.block += n; return f;
}
/** Shade of a pixel of rock, 0 to 255: its bed, a little of its block and crystal, and some speckle. */
int rock_tone(float x, float y, uint32_t seed, int kind) {
    const int stone = kind == FAB_STONE;
    if (kind >= FAB_LIME) {
        const Fabric f = fabric_at(x, y, seed, kind), a = fabric_at(x, y - 1, seed, kind), l = fabric_at(x - 1, y, seed, kind); const float bed = hashf(f.bed, 21, seed) - .5f, block = (f.block & 255) / 255.f - .5f, grain = (f.grain >> 16 & 255) / 255.f - .5f, dust = hashf((int)x, (int)y, seed + 5) - .5f; float t = 128; const int n = fold_at(x, y, seed, kind);
        if (n) t += (n % 3 - 1) * 14 + wash_[(int)y * W + (int)x] - (fold_at(x, y - 1, seed, kind) != n || fold_at(x - 1, y, seed, kind) != n ? 34 : 0); // one fold lies over another
        if (kind == FAB_LIME) t += bed * 40 + block * 52 + grain * 22 + dust * 24 - (a.bed != f.bed || a.block != f.block ? 50 : l.block != f.block ? 44 : 0);
        else if (kind == FAB_SAND) t += bed * 190 + block * 30 + dust * 30 - (a.bed != f.bed ? 22 : 0);
        else if (kind == FAB_SLATE) t += bed * 150 + block * 34 + dust * 26 - (a.bed != f.bed && hashf(f.bed, 3, seed) > .5f ? 26 : 0);
        else if (kind == FAB_BASALT) t += bed * 60 + block * 40 + grain * 22 + dust * 26 - (l.bed != f.bed ? 62 : a.block != f.block ? 44 : 0);
        else if (kind == FAB_CHALK) { if (f.grain == FLINT) return clampi(20 + dust * 40, 0, 255); t += 66 + bed * 26 + block * 22 + grain * 12 + dust * 16 - (a.bed != f.bed ? 30 : l.block != f.block ? 26 : 0); }
        else if (kind == FAB_GRANITE) t += bed * 64 + block * 46 + ((f.grain >> 8 & 15) == 0 ? -46 : grain * 34) + dust * 30 - (a.bed != f.bed ? 50 : l.block != f.block ? 40 : 0);
        else if (kind == FAB_LOESS) t += (hashf(f.bed, 4, seed) < .3f ? -74 : bed * 34) + block * 20 + grain * 12 + dust * 22 - (l.block != f.block ? 20 : 0);
        else t += grain * 120 + dust * 60 - (a.grain != f.grain && (f.grain & 3) == 0 ? 80 : 0);
        return clampi(t, 0, 255);
    }
    Fabric f = rock_fabric(x, y, seed, stone), a = rock_fabric(x, y - 1, seed, stone); float t = 128 + (hashf(f.bed, 21, seed) - .5f) * (stone ? 90 : 130) + ((f.block & 255) / 255.f - .5f) * 34 + ((f.grain >> 16 & 255) / 255.f - .5f) * 30 + (hashf((int)x, (int)y, seed + 5) - .5f) * 26;
    if (a.bed != f.bed) t -= 34; else if (a.block != f.block || rock_fabric(x - 1, y, seed, stone).block != f.block) t -= 16;
    return clampi(t, 0, 255);
}
/** Soil: dark humus on top, then beds of lighter subsoil, in clods. */
int soil_tone(int x, int y, int deep) { float v = deep + 2 * sinf(x * .05f) + 1.2f * sinf(x * .17f + 2); int k = floorf(v / 6); return clampi(128 + (v < 5 ? -58 + v * 7 : (hashf(k, 3, 5) - .5f) * 84) + (hashf(x, y, 9) - .5f) * 120 + ((crystal(x, y, 4, 13) & 255) / 255.f - .5f) * 46, 0, 255); }
/** How well a pixel of soil sits with those around it: weakest at the edge of a clod. */
float clod(int x, int y) { uint32_t a = crystal(x, y, 5, 17); return a != crystal(x + 1, y, 5, 17) || a != crystal(x, y + 1, 5, 17) ? .55f : 1.25f; }

enum { M = LN + 1, NODES = M * M }; // cracks run along pixel edges, from corner to corner
static float cost[NODES]; static short from[NODES]; static int heap[NODES * 4], hn;
static float heapc[NODES * 4];
static struct { const Lump* l; int fabric; float tough, splits; uint32_t seed; int hx, hy; float nx, ny, cx, cy, ring; } q;

static inline int px(const Lump* l, int u, int v) { return u >= 0 && v >= 0 && u < LN && v < LN ? l->px[v][u] : l->fixed; }
static inline int inside(int u, int v) { return u >= 0 && v >= 0 && u < LN && v < LN; }
/** Whether a corner is on the open surface: something on one side of it and nothing on another. */
static int at_surface(const Lump* l, int x, int y) {
    int n = 0; for (int j = -1; j <= 0; j++) for (int i = -1; i <= 0; i++) n += px(l, x + i, y + j) != 0;
    return n > 0 && n < 4;
}
/** How strong the bond is between a pixel and the one to its right, or below it. */
static float bond_of(int u, int v, int down) {
    if (q.fabric == FAB_WOOD || q.fabric == FAB_BARK) {
        // Fibres run along the wood and end at different places, so it breaks in long splinters.
        int up = q.fabric == FAB_BARK, along = up ? v + q.hy : u + q.hx, row = up ? u + q.hx : v + q.hy, across = up ? down : !down;
        if (!across) return q.splits * (.55f + .9f * hashf(row, 31, q.seed)) * (.8f + .4f * hashf(along / 3, row, q.seed));
        const int len = 9; int at = along + (int)(hash3(row, 33, q.seed) % len); return at % len == 0 ? .5f : 1.15f + .4f * hashf(at / len, row, q.seed);
    }
    float x = u + q.hx, y = v + q.hy; Fabric a = fabric_at(x, y, q.seed, q.fabric), z = fabric_at(x + !down, y + down, q.seed, q.fabric);
    float k = .92f + .16f * hashf((int)x * 2 + down, (int)y, q.seed);
    if (a.bed != z.bed) return k * .2f; if (a.block != z.block) return k * .32f; if (a.grain != z.grain) return k * (.8f + .5f * hashf(a.bed, 41, q.seed));
    return k * (2 + 1.2f * hashf(a.bed, 41, q.seed)); // some beds are harder than others
}

/** The bond a crack breaks going from one corner to the next, or 0 if there's none there. */
static uint8_t* bond_at(Lump* l, int x, int y, int dir, int* u, int* v, int* down) {
    // dir: 0 right, 1 down, 2 left, 3 up.
    if (dir == 2) x--; if (dir == 3) y--;
    int a, b2; *down = !(dir & 1);
    if (*down) { *u = x; *v = y - 1; a = px(l, x, y - 1); b2 = px(l, x, y); } else { *u = x - 1; *v = y; a = px(l, x - 1, y); b2 = px(l, x, y); }
    if (!a || !b2 || !inside(*u, *v)) return 0;
    if (*down ? *v + 1 >= LN : *u + 1 >= LN) return 0;
    return *down ? &l->d[*v][*u] : &l->r[*v][*u];
}
/** What breaking that bond takes. `aim` also counts where the strain is, which steers the crack. */
static float takes(Lump* l, int x, int y, int dir, float* aim) {
    int u, v, down; uint8_t* k = bond_at(l, x, y, dir, &u, &v, &down); if (!k) return -1;
    if (*k == 255) { *aim = .02f; return 0; }
    float c = q.tough * bond_of(u, v, down) * (1 - *k / 255.f * .9f); *aim = c;
    if (q.nx != 0 || q.ny != 0) *aim *= 1 + .7f * (1 - fabsf(down ? q.nx : q.ny));
    if (q.ring > 0) { float dx = x - q.cx, dy = y - q.cy, e = sqrtf(dx * dx + dy * dy); if (e < q.ring) *aim *= 1 + 5 * (1 - e / q.ring); }
    return c;
}
static void push(float c, int n) { if (hn >= NODES * 4) return; int i = hn++; while (i && heapc[(i - 1) / 2] > c) { heapc[i] = heapc[(i - 1) / 2]; heap[i] = heap[(i - 1) / 2]; i = (i - 1) / 2; } heapc[i] = c; heap[i] = n; }
static int pop(float* c) {
    int n = heap[0]; *c = heapc[0]; float lc = heapc[--hn]; int ln = heap[hn], i = 0;
    for (;;) { int k = 2 * i + 1; if (k >= hn) break; if (k + 1 < hn && heapc[k + 1] < heapc[k]) k++; if (heapc[k] >= lc) break; heapc[i] = heapc[k]; heap[i] = heap[k]; i = k; }
    heapc[i] = lc; heap[i] = ln; return n;
}
static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };
/** The easiest way from one corner to every other. */
static void spread(Lump* l, int sx, int sy, float most) {
    for (int i = 0; i < NODES; i++) { cost[i] = 1e9f; from[i] = -1; }
    hn = 0; cost[sy * M + sx] = 0; push(0, sy * M + sx);
    while (hn) {
        float c; int n = pop(&c), x = n % M, y = n / M; if (c > cost[n] || c > most) continue;
        for (int k = 0; k < 4; k++) {
            int xx = x + DX[k], yy = y + DY[k]; if (xx < 0 || yy < 0 || xx >= M || yy >= M) continue;
            float aim; if (takes(l, x, y, k, &aim) < 0) continue;
            int o = yy * M + xx; if (c + aim < cost[o]) { cost[o] = c + aim; from[o] = n; push(c + aim, o); }
        }
    }
}
/** The corners of the crack that ends at a node, first to last. */
static int path_to(int end, short* out) { int n = 0; for (int i = end; i >= 0 && n < NODES; i = from[i]) out[n++] = i; for (int a = 0, z = n - 1; a < z; a++, z--) { short t = out[a]; out[a] = out[z]; out[z] = t; } return n; }
static inline int way(int a, int z) { return z == a + 1 ? 0 : z == a + M ? 1 : z == a - 1 ? 2 : 3; }

/** Labels what still hangs together; returns how many parts. size[] is 1e6 bigger for parts that reach the edge of a window onto fixed rock. */
int lump_parts(const Lump* l, uint8_t part[LN][LN], int* size) {
    static short stack[LN * LN]; int n = 0; memset(part, 0, LN * LN);
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (l->px[v][u] && !part[v][u]) {
        if (n == 255) return n;
        int top = 0; size[++n] = 0; part[v][u] = n; stack[top++] = v * LN + u;
        while (top) {
            int c = stack[--top], x = c % LN, y = c / LN; size[n]++;
            if (l->fixed && (x == 0 || y == 0 || x == LN - 1 || y == LN - 1)) size[n] += 1000000;
#define GO(X, Y, B) if (inside(X, Y) && l->px[Y][X] && !part[Y][X] && (B) != 255) { part[Y][X] = n; stack[top++] = (Y) * LN + (X); }
            GO(x + 1, y, l->r[y][x]) GO(x, y + 1, l->d[y][x]) if (x) GO(x - 1, y, l->r[y][x - 1]) if (y) GO(x, y - 1, l->d[y - 1][x])
#undef GO
        }
    }
    return n;
}
/** What a crack along this path would separate: the size of the smaller part, or 0. With `u, v`
 * given, the size of the part holding that pixel, if it comes free. */
static int comes_off(Lump* l, const short* p, int n, int u, int v) {
    static uint8_t was[NODES], part[LN][LN]; static int size[256];
    int a, b2, down;
    for (int k = 0; k + 1 < n; k++) { uint8_t* e = bond_at(l, p[k] % M, p[k] / M, way(p[k], p[k + 1]), &a, &b2, &down); if (e) { was[k] = *e; *e = 255; } }
    int parts = lump_parts(l, part, size), off = 0;
    if (u >= 0) { int w = part[v][u]; off = w && size[w] < 1000000 ? size[w] : 0; }
    else if (parts > 1) { int big = 1, all = 0; for (int k = 1; k <= parts; k++) { all += size[k] % 1000000; if (size[k] > size[big]) big = k; } off = all - size[big] % 1000000; for (int k = 1; k <= parts; k++) if (k != big && size[k] >= 1000000) off -= size[k] % 1000000; }
    for (int k = n - 2; k >= 0; k--) { uint8_t* e = bond_at(l, p[k] % M, p[k] / M, way(p[k], p[k + 1]), &a, &b2, &down); if (e) *e = was[k]; }
    return off;
}

/** A blow at a point (in the lump's pixels) heading along (nx, ny). Returns 1 if anything changed. */
int lump_crack(Lump* l, int fabric, uint32_t seed, int hx, int hy, float x, float y, float nx, float ny, float energy, float tough, float splits) {
    q.fabric = fabric;
    int sx = -1, sy = 0, changed = 0; float best = 1e9f; // things move on a little during a step, so the nearest corner is where it struck
    for (int j = 0; j <= LN; j++) for (int i = 0; i <= LN; i++) if (at_surface(l, i, j)) { float e = (i - x) * (i - x) + (j - y) * (j - y); if (e < best) { best = e; sx = i; sy = j; } }
    if (sx < 0) return 0;
    q.l = l; q.tough = tough; q.splits = splits; q.seed = seed; q.hx = hx; q.hy = hy; q.nx = nx; q.ny = ny; q.ring = 0;
    for (int again = 0; again < 3 && energy > tough * .6f; again++) {
        spread(l, sx, sy, 1e8f);
        static short p[NODES], pick[NODES]; int ends[NODES], n = 0, near_ = -1, np = 0, most = 0; float spent = 0;
        for (int i = 0; i < NODES; i++) if (cost[i] < 1e8f && cost[i] > .05f && at_surface(l, i % M, i / M)) { if (near_ < 0 || cost[i] < cost[near_]) near_ = i; if (cost[i] <= energy) ends[n++] = i; }
        if (near_ < 0) break;
        // Of the ways out it can afford, the one that frees the most is where the strain goes.
        for (int k = 0, step = n / 24 + 1; k < n; k += step) { int len = path_to(ends[k], p), off = comes_off(l, p, len, -1, -1); if (off > most) { most = off; np = len; memcpy(pick, p, len * sizeof *p); spent = cost[ends[k]]; } }
        if (!np) { np = path_to(near_, pick); spent = energy; }
        float left = energy; int a, b2, down; changed = 1;
        for (int k = 0; k + 1 < np && left > 0; k++) {
            float aim, c = takes(l, pick[k] % M, pick[k] / M, way(pick[k], pick[k + 1]), &aim); uint8_t* e = bond_at(l, pick[k] % M, pick[k] / M, way(pick[k], pick[k + 1]), &a, &b2, &down);
            if (!e || c < 0) continue;
            if (most) *e = 255; else if (*e < 230) *e = clampi(*e + 230 * clampf(left / (aim + 1e-3f), 0, 1), 0, 230);
            left -= aim;
        }
        energy -= spent; if (!most || spent < .05f) break;
    }
    return changed;
}

/* Fixed rock. It's one piece as far as anyone can see, so cracks work on a window of it. */
static Lump win; static int wx, wy;
static void window(float x, float y) {
    wx = (int)x - LN / 2; wy = (int)y - LN / 2; memset(&win, 0, sizeof win); win.fixed = 1;
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) { int X = wx + u, Y = wy + v; if (!in_world(X, Y)) { win.px[v][u] = 1; continue; } int c = Y * W + X; win.px[v][u] = rock[c] && !own_tree[c]; win.r[v][u] = rock_r[c]; win.d[v][u] = rock_d[c]; }
}
/** Puts the window's damage back, and sets free whatever no longer hangs on. Returns the piece
 * that holds (x, y), or -1. */
static int settle_window(float x, float y) {
    static uint8_t part[LN][LN]; static int size[256]; int parts = lump_parts(&win, part, size), got = -1;
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (in_world(wx + u, wy + v)) { int c = (wy + v) * W + wx + u; rock_r[c] = win.r[v][u]; rock_d[c] = win.d[v][u]; }
    for (int k = 1; k <= parts; k++) if (size[k] < 1000000) {
        static Lump off; memset(&off, 0, sizeof off); int m = 0, mine = 0;
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (part[v][u] == k) {
            int c = (wy + v) * W + wx + u; m = rock[c]; off.px[v][u] = 1; off.r[v][u] = win.r[v][u]; off.d[v][u] = win.d[v][u];
            rock[c] = 0; rock_r[c] = rock_d[c] = 0; ground_changed(c % W, c / W); if (c % W == (int)x && c / W == (int)y) mine = 1;
        }
        // What it broke from is fresh there, and so is the piece's own broken side.
        static uint8_t worn_[LN][LN], lich_[LN][LN]; for (int v = 1; v < LN - 1; v++) for (int u = 1; u < LN - 1; u++) if (off.px[v][u]) { static const int U[4] = { 1, -1, 0, 0 }, V[4] = { 0, 0, 1, -1 }; const int c = (wy + v) * W + wx + u; int broke = 0; for (int q = 0; q < 4; q++) { const int e = c + V[q] * W + U[q]; if (!off.px[v + V[q]][u + U[q]] && rock[e] && !own_tree[e]) { broke = 1; rock_worn[e] = rock_lich[e] = 0; } } worn_[v][u] = broke ? 0 : rock_worn[c]; lich_[v][u] = broke ? 0 : rock_lich[c]; }
        static uint8_t tone[LN][LN]; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (off.px[v][u]) tone[v][u] = rock_shade[(wy + v) * W + wx + u];
        int i = size[k] >= CHIP ? body_new(wx + LN / 2, wy + LN / 2, 0, &off, m, 0) : -1; if (i >= 0) { memcpy(b[i].tone, tone, sizeof tone); memcpy(b[i].worn, worn_, sizeof worn_); memcpy(b[i].lich, lich_, sizeof lich_); b[i].toned = 1; b[i].gx = wx; b[i].gy = wy; b[i].bedded = 1; b[i].seed = rock_seed; } if (i >= 0 && mine) body_wedged(i);
        if (i < 0) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (off.px[v][u]) chip(wx + u + .5f, wy + v + .5f, 0, 0, m);
        if (mine) got = i;
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (off.px[v][u]) grains_cell_freed((wy + v) * W + wx + u, 0);
    }
    return got;
}
void rock_hit(float x, float y, float nx, float ny, float energy) {
    window(x, y); int c = -1;
    float bd = 65; for (int j = -8; j <= 8; j++) for (int i = -8; i <= 8; i++) if (in_world((int)x + i, (int)y + j) && rock[((int)y + j) * W + (int)x + i] && i * i + j * j < bd) { bd = i * i + j * j; c = ((int)y + j) * W + (int)x + i; }
    if (c < 0) return;
    if (own_tree[c]) { tree_knock(c, x, y, nx, ny, energy); return; }
    if (lump_crack(&win, mat[rock[c]][P_FABRIC], rock_seed, wx, wy, x - wx, y - wy, nx, ny, energy, mat[rock[c]][P_TOUGH], 1)) settle_window(-1, -1);
}

/* Pulling a piece out of fixed rock: the crack opens around what you hold as you put work in. */
static struct { int on, n, done; short p[NODES]; float c[NODES], need, work, x, y, gx, gy, ox, oy; } pull;
void rock_let_go(void) { pull.on = 0; }
int rock_held(void) { return pull.on; }
void rock_point(float* x, float* y) { *x = pull.gx; *y = pull.gy; }
int rock_grab(float x, float y, float size) {
    pull.on = 0;
    // The nearest rock to the pointer.
    int bx = -1, by = 0; float bd = 7;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { int X = (int)x + i, Y = (int)y + j; if (in_world(X, Y) && rock[Y * W + X] && i * i + j * j < bd) { bd = i * i + j * j; bx = X; by = Y; } }
    if (bx < 0) return 0;
    // Deep inside, there's nowhere for a piece to go: what gives is the nearest surface.
    int nx = bx, ny = by, e = 1 << 20;
    for (int j = -48; j <= 48; j++) for (int i = -48; i <= 48; i++) {
        int X = bx + i, Y = by + j; if (i * i + j * j >= e || !in_world(X, Y) || !rock[Y * W + X]) continue;
        if ((X && !rock[Y * W + X - 1]) || (X < W - 1 && !rock[Y * W + X + 1]) || (Y && !rock[(Y - 1) * W + X]) || (Y < H - 1 && !rock[(Y + 1) * W + X])) { e = i * i + j * j; nx = X; ny = Y; }
    }
    if (e < 1 << 20 && e > size * size * .25f) { float l = sqrtf(e), t = (l - fminf(size, 13) * .4f) / l; bx = roundf(bx + (nx - bx) * t); by = roundf(by + (ny - by) * t); }
    window(bx, by); const float R = clampf(size, 4, 13);
    q.l = &win; q.tough = mat[rock[by * W + bx]][P_TOUGH]; q.splits = 1; q.fabric = mat[rock[by * W + bx]][P_FABRIC]; q.seed = rock_seed; q.hx = wx; q.hy = wy; q.nx = q.ny = 0; q.cx = bx - wx + .5f; q.cy = by - wy + .5f; q.ring = R;
    // Corners on the open surface, about as far away as the piece is to be big.
    int s[NODES], n = 0; float ox = 0, oy = 0;
    for (int i = 0; i < NODES; i++) { float dx = i % M - q.cx, dy = i / M - q.cy, e = sqrtf(dx * dx + dy * dy); if (e > R * .55f && e < R * 1.25f && at_surface(&win, i % M, i / M)) s[n++] = i; }
    for (int v = -6; v <= 6; v++) for (int u = -6; u <= 6; u++) if (!px(&win, (int)q.cx + u, (int)q.cy + v)) { ox += u; oy += v; }
    float l = sqrtf(ox * ox + oy * oy); pull.ox = l > 0 ? ox / l : 0; pull.oy = l > 0 ? oy / l : 0;
    float best = 1e9f; static short p[NODES];
    for (int a = 0, step = n / 7 + 1; a < n; a += step) {
        spread(&win, s[a] % M, s[a] / M, 1e8f);
        for (int z = 0, st = n / 20 + 1; z < n; z += st) if (cost[s[z]] < best && s[z] != s[a]) {
            int len = path_to(s[z], p), off = comes_off(&win, p, len, (int)q.cx, (int)q.cy);
            if (off >= CHIP && off > R * R * .3f) { best = cost[s[z]]; pull.n = len; memcpy(pull.p, p, len * sizeof *p); }
        }
    }
    if (best > 1e8f) { pull.n = 0; }
    pull.need = 0; pull.on = 1; pull.work = 0; pull.done = 0; pull.x = x; pull.y = y; pull.gx = bx + .5f; pull.gy = by + .5f;
    for (int k = 0; k + 1 < pull.n; k++) { float aim; pull.c[k] = fmaxf(takes(&win, pull.p[k] % M, pull.p[k] / M, way(pull.p[k], pull.p[k + 1]), &aim), 0); pull.need += pull.c[k]; }
    return 1;
}
/** Pull towards (x, y). Returns the piece once it comes free, else -1. */
int rock_drag(float x, float y) {
    if (!pull.on || !pull.n) return -1;
    float dx = x - pull.x, dy = y - pull.y, far = sqrtf(dx * dx + dy * dy); if (far < 4) return -1;
    // Pulling it out works; pushing it in hardly does.
    pull.work += clampf(far - 4, 0, 60) * .018f * clampf(.4f + (dx * pull.ox + dy * pull.oy) / far, .08f, 1);
    int a, b2, down; float w = pull.work;
    // It opens from both ends towards the middle.
    for (int o = 0; o + 1 < pull.n; o++) {
        int k = o & 1 ? pull.n - 2 - o / 2 : o / 2; uint8_t* e = bond_at(&win, pull.p[k] % M, pull.p[k] / M, way(pull.p[k], pull.p[k + 1]), &a, &b2, &down); if (!e || *e == 255) continue;
        int dmg = clampi(230 * clampf(w / (pull.c[k] + 1e-3f), 0, 1), 0, 230); if (dmg > *e) *e = dmg; w -= pull.c[k];
        if (pull.work >= pull.need) *e = 255;
        int X = wx + a, Y = wy + b2; if (in_world(X, Y)) { if (down) rock_d[Y * W + X] = *e; else rock_r[Y * W + X] = *e; }
        if (w <= 0 && pull.work < pull.need) break;
    }
    if (pull.work < pull.need) return -1;
    pull.on = 0; int gx = wx + LN / 2, gy = wy + LN / 2;
    // The rock may have changed since; only what's still there comes along.
    Lump kept = win; window(gx, gy); for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) { if (kept.r[v][u] == 255) win.r[v][u] = 255; if (kept.d[v][u] == 255) win.d[v][u] = 255; }
    return settle_window(gx, gy);
}
