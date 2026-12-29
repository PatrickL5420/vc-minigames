// What you see, worked out from the matter itself: a picture of grains, rock and solids, one
// dot per pixel, and a map of the liquid that the shader turns into a smooth surface, with how damp matter is.
#include "zen.h"
static uint32_t img[CELLS];
static float thick[CELLS], rough[CELLS], shown[CELLS], damp[CELLS], silt[CELLS], cloudy[CELLS];
static uint8_t liquid[CELLS * 4];
float body_damage(int i);
EXPORT uint32_t* image_ptr(void) { return img; }
EXPORT uint8_t* liquid_ptr(void) { return liquid; }

static inline uint32_t shade(int m, float k) {
    float r = clampf(mat[m][P_R] * k, 0, 255), gg = clampf(mat[m][P_G] * k, 0, 255), bb = clampf(mat[m][P_B] * k, 0, 255);
    return 0xff000000u | (uint32_t)bb << 16 | (uint32_t)gg << 8 | (uint32_t)r;
}
static inline float vary(int m, int s) { return 1 + (s / 255.f - .5f) * mat[m][P_VARY]; }

/** A crack is dark where the bond beside a pixel has gone. */
static inline float cracked(int a, int b2, int c, int e) { int m = a > b2 ? a : b2; if (c > m) m = c; if (e > m) m = e; return 1 - .5f * m / 255.f; }

static inline uint32_t mix(uint32_t a, uint32_t c, float k) { uint32_t o = 0xff000000u; for (int s = 0; s < 24; s += 8) o |= (uint32_t)(((a >> s) & 255) * (1 - k) + ((c >> s) & 255) * k) << s; return o; }
static inline uint32_t mossed(uint32_t c, float m, int s, float lit) { return m > .02f ? mix(c, shade(mossy, vary(mossy, s) * lit), clampf(m * 1.1f, 0, .92f)) : c; }

/** A smear of mud, unevenly thick. */
static inline uint32_t muddy(uint32_t c, float m, int s) { return m > .02f ? mix(c, shade(soil, vary(soil, s) * .8f), clampf(m * (1.25f - (s & 63) / 63.f * .6f), 0, .95f)) : c; }

/** Roots show only as richer ground: how many there are around each spot, spread softly. */
static float rooty[CELLS];
static void rootiness(void) {
    static float t[CELLS]; static int turn; if (turn++ % 12) return; enum { R = 5 };
    for (int c = 0; c < CELLS; c++) t[c] = root_at[c] && root_at[c] != 255;
    for (int pass = 0; pass < 2; pass++) { // a box each way, twice over, is near enough to a soft round brush
        static float u[CELLS];
        for (int y = 0; y < H; y++) { float s = 0; for (int x = -R; x < W; x++) { if (x + R < W) s += t[y * W + x + R]; if (x - R - 1 >= 0) s -= t[y * W + x - R - 1]; if (x >= 0) u[y * W + x] = s / (2 * R + 1); } }
        for (int x = 0; x < W; x++) { float s = 0; for (int y = -R; y < H; y++) { if (y + R < H) s += u[(y + R) * W + x]; if (y - R - 1 >= 0) s -= u[(y - R - 1) * W + x]; if (y >= 0) t[y * W + x] = s / (2 * R + 1); } }
    }
    for (int c = 0; c < CELLS; c++) rooty[c] += (t[c] - rooty[c]) * .25f; // it comes and goes slowly
}

/** Draws standing trees where the wind has bent them to. How far they've moved is evened out over a
 * few pixels and looked up backwards, so that no gaps open as they stretch. */
static void sway_trees(void) {
    enum { Q = 4, QW = W / Q + 1, QH = H / Q + 1 }; static float mx[QH][QW], my[QH][QW], mn[QH][QW]; static uint32_t was[CELLS]; static float wet[CELLS];
    memset(mx, 0, sizeof mx); memset(my, 0, sizeof my); memset(mn, 0, sizeof mn); int x0 = W, x1 = -1, y0 = H, y1 = -1;
#define TREE(c) ((own_tree[c] && rock[c]) || (veg[c] == leafy && veg[c]))
    for (int c = 0; c < CELLS; c++) { was[c] = 0; if (!TREE(c)) continue; const int x = c % W, y = c / W; was[c] = img[c]; wet[c] = damp[c]; img[c] = 0; damp[c] = 0; float a, e; tree_bend(c, &a, &e); mx[y / Q][x / Q] += a; my[y / Q][x / Q] += e; mn[y / Q][x / Q]++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    static float ax[QH][QW], ay[QH][QW];
    for (int j = 0; j < QH; j++) for (int i = 0; i < QW; i++) { float a = 0, e = 0, n = 0; for (int q = -1; q <= 1; q++) for (int r = -1; r <= 1; r++) { int J = j + q, I = i + r; if (J < 0 || I < 0 || J >= QH || I >= QW) continue; const float k = q || r ? .35f : 1; a += mx[J][I] * k; e += my[J][I] * k; n += mn[J][I] * k; } ax[j][i] = n > 0 ? a / n : 0; ay[j][i] = n > 0 ? e / n : 0; }
    for (int y = clampi(y0 - 6, 0, H - 1); y <= clampi(y1 + 6, 0, H - 1); y++) for (int x = clampi(x0 - 12, 0, W - 1); x <= clampi(x1 + 12, 0, W - 1); x++) {
        if (img[y * W + x]) continue; float sx = x, sy = y;
        for (int n = 0; n < 3; n++) { float qx = clampf(sx / Q - .4f, 0, QW - 1.01f), qy = clampf(sy / Q - .4f, 0, QH - 1.01f); int i = qx, j = qy; float a = qx - i, e = qy - j;
            sx = x - ((ax[j][i] * (1 - a) + ax[j][i + 1] * a) * (1 - e) + (ax[j + 1][i] * (1 - a) + ax[j + 1][i + 1] * a) * e); sy = y - ((ay[j][i] * (1 - a) + ay[j][i + 1] * a) * (1 - e) + (ay[j + 1][i] * (1 - a) + ay[j + 1][i + 1] * a) * e); }
        const int X = (int)floorf(sx + .5f), Y = (int)floorf(sy + .5f); if (in_world(X, Y) && was[Y * W + X]) { img[y * W + x] = was[Y * W + X]; damp[y * W + x] = wet[Y * W + X]; }
    }
}

EXPORT void render(void) {
    memset(img, 0, sizeof img); memset(damp, 0, sizeof damp);
    // Rock, lighter where it meets the open.
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int c = y * W + x; if (!rock[c]) continue;
        float k = vary(rock[c], rock_shade[c]);
        // Bark has no lit edge: a tree is the same to look at whether it's standing or in pieces.
        if (rock[c] != timber) { if (y && !rock[c - W]) k *= 1.3f; else if (y > 1 && !rock[c - 2 * W]) k *= 1.12f; }
        if (x && x < W - 1 && y && y < H - 1) k *= cracked(rock[c + 1] ? rock_r[c] : 0, rock[c + W] ? rock_d[c] : 0, rock[c - 1] ? rock_r[c - 1] : 0, rock[c - W] ? rock_d[c - W] : 0);
        img[c] = muddy(mossed(shade(rock[c], k), rock_moss[c], rock_shade[c], 1.1f), rock_mud[c], (c * 37) & 255); damp[c] = rock_damp[c];
    }
    rootiness(); const uint32_t humus = mix(shade(soil, .62f), shade(timber, .5f), .35f);
    for (int i = 0; i < g.n; i++) { int c = g.cell[i], m = g.mat[i]; if (tree_wood(c)) continue; img[c] = m == leafy || m == straw || m == petal ? plant_shade(m, g.shade[i], g.spare[i]) : shade(m, vary(m, g.shade[i])); if (m == timber && g.spare[i] > 0) img[c] = mix(img[c], shade(soil, vary(soil, g.shade[i])), clampf(g.spare[i] * .5f, 0, 1)); if (m == soil && g.spare[i] > 0) img[c] = mossed(img[c], g.spare[i], g.shade[i], 1); if (rooty[c] > .01f && m == soil) img[c] = mix(img[c], humus, clampf(rooty[c] * 1.3f, 0, .5f)); damp[g.cell[i]] = grain_full(i); }
    // Solids: the pattern belongs to the piece and turns with it.
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i]; const Lump* l = &o->k; float ex = fabsf(o->dc) * o->hw + fabsf(o->ds) * o->hh, ey = fabsf(o->ds) * o->hw + fabsf(o->dc) * o->hh, dmg = body_damage(i); int wood = mat[o->mat][P_BEND_HZ] > 0, u, v;
        float cx = o->dx + o->bx * o->dc - o->by * o->ds, cy = o->dy + o->bx * o->ds + o->by * o->dc;
        for (int y = clampi(cy - ey, 0, H - 1); y <= clampi(cy + ey, 0, H - 1); y++) for (int x = clampi(cx - ex, 0, W - 1); x <= clampi(cx + ex, 0, W - 1); x++) {
            float dx = x + .5f - o->dx, dy = y + .5f - o->dy, lx = dx * o->dc + dy * o->ds, ly = -dx * o->ds + dy * o->dc;
            if (body_at[y * W + x] != i + 1 || !body_px(o, lx, ly, &u, &v)) continue;
            uint32_t hsh = (u * 73856093u) ^ (v * 19349663u) ^ (o->seed * 83492791u); hsh ^= hsh >> 15; hsh *= 2246822519u; hsh ^= hsh >> 13;
            // Which sides of the pixel are open, so edges can be lit from above whichever way up it is.
            int L = !u || !l->px[v][u - 1], R = u == LN - 1 || !l->px[v][u + 1], T = !v || !l->px[v - 1][u], B = v == LN - 1 || !l->px[v + 1][u];
            float k, up = wood ? (T - B) * o->dc : (T - B) * o->dc + (L - R) * o->ds;
            if (wood) { uint32_t row = (v * 2654435761u) ^ (o->mat * 40503u); k = .86f + ((row >> 12) & 63) / 200.f + ((hsh >> 5) & 31) / 260.f; if (T || B) k *= .66f; if (dmg > .05f && fabsf(fabsf(lx - o->bx) - o->hw) < 1.5f && (hsh & 3) < 2) k *= 1 - dmg * .8f; }
            else k = .84f + ((hsh >> 5) & 63) / 190.f;
            if (o->toned) { // cut from something fixed: it keeps the look it had there
                float top = wood ? 0 : clampf(T * o->dc + L * o->ds, 0, 1); int T2 = v > 1 && !T && !l->px[v - 2][u];
                k = vary(o->mat, o->tone[v][u]) * (1 + .3f * top + (T2 && !T && !wood ? .12f * clampf(o->dc, 0, 1) * (top <= 0) : 0));
            } else k *= 1 + .28f * clampf(up, -1, 1);
            k *= cracked(l->r[v][u] * !R, l->d[v][u] * !B, L ? 0 : l->r[v][u - 1], T ? 0 : l->d[v - 1][u]);
            img[y * W + x] = muddy(mossed(o->rot > 0 ? mix(shade(o->mat, k), shade(soil, k), clampf(o->rot * .5f, 0, .5f)) : shade(o->mat, k), o->moss[v][u], o->toned ? o->tone[v][u] : hsh & 255, 1.1f), o->mud[v][u], hsh & 255); damp[y * W + x] = o->damp[v][u];
        }
    }
    // Leaves and grass, behind anything solid.
    for (int c = 0; c < CELLS; c++) if (veg[c] && veg[c] == leafy && (!img[c] || (own_tree[c] && rock[c]) || (body_at[c] ? b[body_at[c] - 1].lying && b[body_at[c] - 1].mat == timber : g_head[c] >= 0 && light_grain(g_head[c])))) img[c] = plant_shade(leafy, veg_tone[c], veg_dry[c] / 255.f);
    for (int c = 0; c < CELLS; c++) if (veg[c] && veg[c] != leafy) { int x, y; blown(c, &x, &y); if (!in_world(x, y)) continue; const int e = y * W + x; if (!img[e] || (g_head[e] >= 0 && g.mat[g_head[e]] != soil && !body_at[e]) || (own_tree[e] && rock[e])) img[e] = plant_shade(veg[c], veg_tone[c], veg_dry[c] / 255.f); }
    for (int i = 0; i < body_top; i++) if (b[i].used && b[i].leaves) {
        const Body* o = &b[i]; int e = 24, u, v;
        for (int y = clampi(o->dy - e, 0, H - 1); y <= clampi(o->dy + e, 0, H - 1); y++) for (int x = clampi(o->dx - e, 0, W - 1); x <= clampi(o->dx + e, 0, W - 1); x++) {
            int at = body_at[y * W + x]; if (img[y * W + x] && !(!at && o->tree && g_head[y * W + x] >= 0 && light_grain(g_head[y * W + x])) && !(at && (at == i + 1 || (o->tree && b[at - 1].tree == o->tree)))) continue; float dx = x + .5f - o->dx, dy = y + .5f - o->dy; u = floorf(dx * o->dc + dy * o->ds + LN / 2 + .002f); v = floorf(-dx * o->ds + dy * o->dc + LN / 2 + .002f);
            if (u >= 0 && v >= 0 && u < LN && v < LN && o->leaf[v][u]) img[y * W + x] = plant_shade(leafy, o->leaf_tone[v][u], o->leaf_dry[v][u] / 255.f);
        }
    }
    shears_show(img);
    if (trees_swaying()) sway_trees();
    // The liquid's thickness and how rough it is.
    memset(thick, 0, sizeof thick); memset(rough, 0, sizeof rough); memset(silt, 0, sizeof silt);
    for (int k = 0; k < d.n; k++) {
        float x = d.x[k] - .5f, y = d.y[k] - .5f; int cx = floorf(x), cy = floorf(y); float s = sqrtf(d.vx[k] * d.vx[k] + d.vy[k] * d.vy[k]);
        for (int j = -1; j <= 2; j++) for (int i = -1; i <= 2; i++) { int xx = cx + i, yy = cy + j; if (!in_world(xx, yy)) continue; float dx = xx - x, dy = yy - y, w = 1 - (dx * dx + dy * dy) / 3.6f; if (w <= 0) continue; w = w * w * d.mass[k]; thick[yy * W + xx] += w; rough[yy * W + xx] += w * s; silt[yy * W + xx] += w * d.silt[k]; }
    }
    for (int c = 0; c < CELLS; c++) {
        // Small changes are eased in, so drops shuffling at the surface don't make it twitch. Big
        // ones, like a splash, show at once.
        float t = thick[c], e = t - shown[c], quick = clampf((fabsf(e) - .35f) * 1.6f, 0, 1); shown[c] = t = shown[c] + e * (.12f + .88f * quick);
        liquid[c * 4] = clampf(t * 105, 0, 255); liquid[c * 4 + 1] = thick[c] > 0 ? clampf(rough[c] / thick[c] * .9f, 0, 255) : 0;
        liquid[c * 4 + 2] = (rock[c] && !own_tree[c]) || resting[c] || (body_at[c] && !limb_at(c)) ? 255 : 0;
        // Matter shows how damp it is here, and open water how much soil it carries.
        float full = thick[c] > 0 ? clampf(silt[c] / thick[c] * 3, 0, 1) : 0; cloudy[c] += (full - cloudy[c]) * .15f;
        liquid[c * 4 + 3] = clampf(img[c] ? damp[c] : cloudy[c], 0, 1) * 255;
    }
}
