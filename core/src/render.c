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

EXPORT void render(void) {
    memset(img, 0, sizeof img); memset(damp, 0, sizeof damp);
    // Rock, lighter where it meets the open.
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int c = y * W + x; if (!rock[c]) continue;
        float k = vary(rock[c], rock_shade[c]);
        if (y && !rock[c - W]) k *= 1.3f; else if (y > 1 && !rock[c - 2 * W]) k *= 1.12f;
        img[c] = shade(rock[c], k); damp[c] = rock_damp[c];
    }
    for (int i = 0; i < g.n; i++) { img[g.cell[i]] = shade(g.mat[i], vary(g.mat[i], g.shade[i])); damp[g.cell[i]] = clampf(grain_full(i) * 1.15f, 0, 1); }
    // Solids: the pattern belongs to the piece and turns with it.
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i]; float hw = o->hw * o->shrink, hh = o->hh * o->shrink, ex = fabsf(o->dc) * hw + fabsf(o->ds) * hh, ey = fabsf(o->ds) * hw + fabsf(o->dc) * hh, dmg = body_damage(i); int wood = mat[o->mat][P_BEND_HZ] > 0;
        for (int y = clampi(o->dy - ey, 0, H - 1); y <= clampi(o->dy + ey, 0, H - 1); y++) for (int x = clampi(o->dx - ex, 0, W - 1); x <= clampi(o->dx + ex, 0, W - 1); x++) {
            float dx = x + .5f - o->dx, dy = y + .5f - o->dy, lx = dx * o->dc + dy * o->ds, ly = -dx * o->ds + dy * o->dc;
            if (body_at[y * W + x] != i + 1 || fabsf(lx) > hw + .01f || fabsf(ly) > hh) continue;
            if (!wood && fabsf(lx) > hw - 1 && fabsf(ly) > hh - 1) continue;
            int u = (int)floorf(lx + 64.01f), v = (int)floorf(ly + 64.01f); uint32_t hsh = (u * 73856093u) ^ (v * 19349663u) ^ (o->seed * 83492791u); hsh ^= hsh >> 13;
            float k;
            if (wood) { uint32_t row = (v * 2654435761u) ^ (o->group * 40503u); k = .86f + ((row >> 12) & 63) / 200.f + ((hsh >> 5) & 31) / 260.f; if (fabsf(ly) > hh - 1) k *= .66f; if (dmg > .05f && fabsf(fabsf(lx) - hw) < 1.5f && (hsh & 3) < 2) k *= 1 - dmg * .8f; }
            else k = .84f + ((hsh >> 5) & 63) / 190.f;
            // Lit from above, whichever way up it is.
            float up = fabsf(ly) > hh - 1 ? (ly > 0 ? -o->dc : o->dc) : 0; k *= 1 + .28f * up;
            img[y * W + x] = shade(o->mat, k); damp[y * W + x] = o->damp[clampi(v - 56, 0, 15)][clampi(u - 56, 0, 15)];
        }
    }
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
        liquid[c * 4 + 2] = rock[c] || resting[c] || body_at[c] ? 255 : 0; 
        // Matter shows how damp it is here, and open water how much soil it carries.
        float full = thick[c] > 0 ? clampf(silt[c] / thick[c] * 3, 0, 1) : 0; cloudy[c] += (full - cloudy[c]) * .15f;
        liquid[c * 4 + 3] = (img[c] ? damp[c] : cloudy[c]) * 255;
    }
}
