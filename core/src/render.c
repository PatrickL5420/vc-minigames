// What you see, worked out from the matter itself: a picture of grains, rock and solids at two
// dots per pixel, and a map of the liquid that the shader turns into a smooth surface.
#include "silt.h"
enum { S = 2, RW = W * S, RH = H * S };
static uint32_t img[RW * RH];
static float thick[CELLS], rough[CELLS];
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
    memset(img, 0, sizeof img);
    // Rock, lighter where it meets the open.
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int c = y * W + x; if (!rock[c]) continue;
        float k = vary(rock[c], rock_shade[c]);
        if (y && !rock[c - W]) k *= 1.3f; else if (y > 1 && !rock[c - 2 * W]) k *= 1.12f;
        uint32_t p = shade(rock[c], k); uint32_t* o = img + y * S * RW + x * S; o[0] = o[1] = o[RW] = o[RW + 1] = p;
    }
    // Grains twice: a dark, slightly larger one first, so gaps between them read as shadow.
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < g.n; i++) {
        int m = g.mat[i], x = (int)(g.x[i] * S - .5f), y = (int)(g.y[i] * S - .5f);
        uint32_t p = shade(m, vary(m, g.shade[i]) * (pass ? 1.f : .62f));
        int a = pass ? 0 : -1, z = pass ? 1 : 2;
        for (int yy = y + a; yy <= y + z; yy++) for (int xx = x + a; xx <= x + z; xx++) if (xx >= 0 && yy >= 0 && xx < RW && yy < RH && (pass || !img[yy * RW + xx])) img[yy * RW + xx] = p;
    }
    // Solids: the pattern belongs to the piece and turns with it.
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i]; float hw = o->hw * o->shrink, hh = o->hh * o->shrink, ex = fabsf(o->c) * hw + fabsf(o->s) * hh, ey = fabsf(o->s) * hw + fabsf(o->c) * hh, dmg = body_damage(i); int wood = mat[o->mat][P_BEND_HZ] > 0;
        for (int y = clampi((o->y - ey) * S, 0, RH - 1); y <= clampi((o->y + ey) * S, 0, RH - 1); y++) for (int x = clampi((o->x - ex) * S, 0, RW - 1); x <= clampi((o->x + ex) * S, 0, RW - 1); x++) {
            float dx = (x + .5f) / S - o->x, dy = (y + .5f) / S - o->y, lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c;
            if (fabsf(lx) > hw || fabsf(ly) > hh) continue;
            if (!wood && fabsf(lx) > hw - 1 && fabsf(ly) > hh - 1) continue;
            int u = (int)floorf(lx + 64), v = (int)floorf(ly + 64); uint32_t hsh = (u * 73856093u) ^ (v * 19349663u) ^ (o->seed * 83492791u); hsh ^= hsh >> 13;
            float k;
            if (wood) { uint32_t row = (v * 2654435761u) ^ (o->group * 40503u); k = .86f + ((row >> 12) & 63) / 200.f + ((hsh >> 5) & 31) / 260.f; if (fabsf(ly) > hh - 1) k *= .66f; if (dmg > .05f && fabsf(fabsf(lx) - hw) < 1.5f && (hsh & 3) < 2) k *= 1 - dmg * .8f; }
            else k = .84f + ((hsh >> 5) & 63) / 190.f;
            // Lit from above, whichever way up it is.
            float up = fabsf(ly) > hh - 1 ? (ly > 0 ? -o->c : o->c) : 0; k *= 1 + .28f * up;
            img[y * RW + x] = shade(o->mat, k);
        }
    }
    // The liquid's thickness and how rough it is.
    memset(thick, 0, sizeof thick); memset(rough, 0, sizeof rough);
    for (int k = 0; k < d.n; k++) {
        float x = d.x[k] - .5f, y = d.y[k] - .5f; int cx = floorf(x), cy = floorf(y); float s = sqrtf(d.vx[k] * d.vx[k] + d.vy[k] * d.vy[k]);
        for (int j = -1; j <= 2; j++) for (int i = -1; i <= 2; i++) { int xx = cx + i, yy = cy + j; if (!in_world(xx, yy)) continue; float dx = xx - x, dy = yy - y, w = 1 - (dx * dx + dy * dy) / 3.6f; if (w <= 0) continue; w = w * w * d.mass[k]; thick[yy * W + xx] += w; rough[yy * W + xx] += w * s; }
    }
    for (int c = 0; c < CELLS; c++) {
        float t = thick[c]; liquid[c * 4] = clampf(t * 105, 0, 255); liquid[c * 4 + 1] = t > 0 ? clampf(rough[c] / t * .9f, 0, 255) : 0;
        liquid[c * 4 + 2] = rock[c] || resting[c] || body_at[c] ? 255 : 0; liquid[c * 4 + 3] = 255;
    }
}
