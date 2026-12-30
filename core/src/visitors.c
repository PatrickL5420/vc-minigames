// Bees and birds. They come from beyond the edge when there's something for them: bees for open flowers, birds for ripe fruit.
// Nothing here is a recorded movement. A bee steers towards the next flower; a bird is a weight that beats its wings when it
// would sink and rides on them when it wouldn't, and the twig it lands on carries it. How fast they fly is an estimate.
#include "zen.h"
enum { BEES = 6, BIRDS = 2, CROP = 3 };
typedef struct { int on, goal, tree, kind; float x, y, u, v, wait; float genes[GENES]; } Bee;
typedef struct { int on, tree, node, held, tone[CROP], slot[CROP], goal, face; float x, y, u, v, wait, flap, beat, keep[CROP], out; } Bird; // on: 0 away, 1 on the wing, 2 on a twig, 3 leaving
static Bee bee[BEES]; static Bird bird[BIRDS]; static int ticks; static float next_bird; static int eaten;
void visitors_clear(void) { memset(bee, 0, sizeof bee); memset(bird, 0, sizeof bird); ticks = 0; next_bird = 10; }
double visitors_hold(void) { int n = 0; for (int i = 0; i < BIRDS; i++) n += bird[i].on ? bird[i].held : 0; return n; }
/** For tests: 0 bees, 1 birds, 2 seeds the birds carry, 3 to 5 what the first bird does and where, 6 fruit eaten. */
EXPORT int visitors(int k) { int n = 0; if (k == 0) for (int i = 0; i < BEES; i++) n += bee[i].on; if (k == 1) for (int i = 0; i < BIRDS; i++) n += bird[i].on > 0; return k == 2 ? visitors_hold() : k == 3 ? bird[0].on : k == 4 ? bird[0].x : k == 5 ? bird[0].y : k == 6 ? eaten : n; }

static void bee_step(Bee* o) {
    const int day = sun_now() > .25f; float gx, gy;
    if (!o->on) { if (!day || rnd() % 240) return; const int c = bloom_pick(0, 0, 0, -1); if (c < 0 || crown_spot(c, &gx, &gy) < 0) return; memset(o, 0, sizeof *o); o->on = 1; o->goal = c; o->kind = o->tree = -1; if (rnd() % 5 < 2) bloom_dust(c, &o->kind, o->genes); o->x = gx < W / 2 ? 1 : W - 2; o->y = clampf(gy - 20 - rndf() * 40, 4, H - 1); return; }
    if (o->on == 1 && !day) o->on = 2;
    if (o->on == 1 && (o->goal < 0 || crown_spot(o->goal, &gx, &gy) < 0 || (crown_tone(o->goal) >> 12 & 3) != 1)) { o->goal = bloom_pick(rnd() % 3 != 0, o->x, o->y, rnd() % 6 ? o->kind : -1); if (o->goal < 0) { if ((o->wait += DT) > 3) o->on = 2; } else o->wait = 0; }
    if (o->on == 1 && o->goal >= 0 && crown_spot(o->goal, &gx, &gy) >= 0) {
        const float X = gx - o->x, Y = gy - 1 - o->y, l = hypotf(X, Y);
        if (l < 1.6f) { o->x = gx; o->y = gy - 1; o->u = o->v = 0; if (o->wait <= 0) { bloom_visit(o->goal, &o->tree, &o->kind, o->genes); o->wait = .7f + rndf() * 1.5f; } else if ((o->wait -= DT) <= 0) { o->wait = 0; o->goal = -1; o->v = -18; } return; }
        const float s = fminf(48, 10 + l * 2.2f) / (l + .01f); o->u += (X * s - o->u) * 5 * DT; o->v += (Y * s - o->v) * 5 * DT;
    } else if (o->on == 2) { o->u += ((o->x < W / 2 ? -50 : 50) - o->u) * 2 * DT; o->v += (-14 - o->v) * 2 * DT; if (o->x < 1 || o->x > W - 2 || o->y < 1) { o->on = 0; return; } }
    float a = 0, e = 0; if (air_moving()) air_sample(o->x, o->y, &a, &e); o->u += (rndf() - .5f) * 26; o->v += (rndf() - .5f) * 26; o->x = clampf(o->x + (o->u + a * .4f) * DT, 0, W - 1); o->y = clampf(o->y + (o->v + e * .4f) * DT, 0, H - 1);
}

/** The seed comes through whole. */
static int put_down(Bird* o, int k) {
    const int x = o->x, y = o->y + 2; int i = -1; for (int q = 0; q < 6 && i < 0; q++) if (in_world(x, y + q) && !rock[(y + q) * W + x] && !body_at[(y + q) * W + x]) i = grain_new(x + .5f, y + q + .5f, tree_seed);
    if (i < 0) return 0; g.shade[i] = o->tone[k]; g.temp[i] = o->slot[k] < 0 ? 99 : 100 + o->slot[k]; g.vx[i] = o->u * .5f; g.vy[i] = 0;
    o->held--; for (int q = k; q < o->held; q++) { o->tone[q] = o->tone[q + 1]; o->slot[q] = o->slot[q + 1]; o->keep[q] = o->keep[q + 1]; } return 1;
}
static void off(Bird* o) { o->on = 1; o->v = -60; o->u = o->face * 30; o->flap = .3f; o->goal = -1; o->tree = -1; }
static void bird_step(Bird* o, int first) {
    const int day = sun_now() > .2f; float gx, gy;
    if (!o->on) { if (!first || !day || next_bird > 0) return; const int c = ripe_pick(rndf() * W, 100); if (c < 0 || crown_spot(c, &gx, &gy) < 0 || hand_far(gx, gy) < 70) return; next_bird = 14 + rndf() * 20; memset(o, 0, sizeof *o); o->on = 1; o->goal = c; o->tree = -1; o->face = gx < W / 2 ? 1 : -1; o->x = o->face > 0 ? 2 : W - 3; o->y = clampf(gy - 60 - rndf() * 40, 12, H - 1); o->u = o->face * 130; o->out = 45 + rndf() * 40; return; }
    for (int k = 0; k < o->held; k++) if ((o->keep[k] -= DT) <= 0 && o->on != 1) { put_down(o, k); break; }
    o->out -= DT; const int scared = hand_far(o->x, o->y) < 34;
    if (o->on != 3 && (scared || !day || (o->out < 0 && !o->held))) { if (o->on == 2) off(o); o->on = 3; o->tree = -1; if (scared) o->keep[0] = o->keep[1] = o->keep[2] = 0; }
    if (o->on == 2) {
        if (!perch_spot(o->tree, o->node, &gx, &gy)) { off(o); return; }
        o->x = gx; o->y = gy; perch_load(o->tree, o->node, 0, 1.6f * GRAVITY); if ((o->wait -= DT) > 0) return;
        const int c = o->held < CROP && o->out > 0 ? ripe_pick(o->x, o->y) : -1; o->wait = 1.6f + rndf() * 3;
        if (c >= 0 && crown_spot(c, &gx, &gy) >= 0 && hypotf(gx - o->x, gy - o->y) < 11) { if (gx != o->x) o->face = gx > o->x ? 1 : -1; const int k = o->held; if (fruit_take(c, &o->tone[k], &o->slot[k])) { o->keep[k] = 9 + rndf() * 16; o->held++; eaten++; } }
        else if (o->held < CROP || rnd() % 3 == 0) off(o);
        else if (rnd() % 2) o->face = -o->face; // it looks about
        return;
    }
    if (o->on == 1 && (o->tree < 0 || !perch_spot(o->tree, o->node, &gx, &gy))) { // full, it wants any quiet twig; hungry, one by the fruit
        o->goal = o->held < CROP ? ripe_pick(o->x, o->y) : -1; float x = rndf() * W, y = 180; if (o->goal >= 0) crown_spot(o->goal, &x, &y); o->tree = perch_pick(x, y, &o->node); if (o->tree < 0 || !perch_spot(o->tree, o->node, &gx, &gy)) { o->on = 3; o->tree = -1; }
    }
    if (o->on == 3) { gx = o->face > 0 ? W + 60 : -60; gy = 40; if (o->x < 5 || o->x > W - 6 || o->y < 4) { while (o->held && put_down(o, 0)); if (!o->held) { o->on = 0; next_bird = fmaxf(next_bird, 12 + rndf() * 20); return; } o->face = -o->face; } }
    const float X = gx - o->x, Y = gy - o->y, l = hypotf(X, Y); if (o->on == 1 && l < 3.5f && hypotf(o->u, o->v) < 75) { o->on = 2; o->wait = .6f + rndf(); perch_load(o->tree, o->node, o->u * 1.6f, o->v * 1.6f / DT * .2f); o->u = o->v = 0; return; }
    if (fabsf(o->u) > 8) o->face = o->u > 0 ? 1 : -1;
    // Where it means to go, slowing as it gets there. It comes to a perch from a little above.
    const float s = fminf(135, 24 + l * 1.7f) / (l + .01f), wu = X * s, wv = (Y - fminf(fabsf(X) * .25f, 18)) * s;
    if (o->flap <= 0 && (o->v > wv + 14 || fabsf(wu) > fabsf(o->u) + 30)) o->flap = .16f + rndf() * .12f;
    float ax = (wu - o->u) * 2.2f, ay = GRAVITY; if (o->flap > 0) { o->flap -= DT; o->beat += DT * 11; ay -= GRAVITY + clampf((o->v - wv) * 9, -200, 700); } else { ay -= GRAVITY * clampf(o->u * o->u / 16000.f, 0, .8f); ax *= .4f; }
    o->u += ax * DT; o->v = clampf(o->v + ay * DT, -160, 160); o->x = clampf(o->x + o->u * DT, 1, W - 2); o->y = clampf(o->y + o->v * DT, 2, H - 3);
    for (int q = 0; q < 6 && in_world(o->x, o->y + 1) && (resting[(int)(o->y + 1) * W + (int)o->x] || (rock[(int)(o->y + 1) * W + (int)o->x] && !tree_wood((int)(o->y + 1) * W + (int)o->x))); q++) { o->y -= 1; o->v = -30; }
}
void visitors_step(void) { ticks++; next_bird -= DT; for (int i = 0; i < BEES; i++) bee_step(&bee[i]); for (int i = 0, free_ = 1; i < BIRDS; i++) { const int was = bird[i].on; bird_step(&bird[i], free_); if (!was) free_ = 0; } }

static void dot(uint32_t* img, float x, float y, uint32_t col) { const int X = floorf(x), Y = floorf(y); if (!in_world(X, Y)) return; const int e = Y * W + X; if (resting[e] || body_at[e] || (rock[e] && !tree_wood(e))) return; img[e] = 0xff000000u | col; }
void visitors_draw(uint32_t* img) {
    for (int i = 0; i < BEES; i++) if (bee[i].on) dot(img, bee[i].x, bee[i].y, 0x2a6a9c);
    for (int i = 0; i < BIRDS; i++) if (bird[i].on) { // about 20 cm from beak to tail, so five pixels
        const Bird* o = &bird[i]; const float x = o->x, y = o->y; const int f = o->face; const uint32_t body = 0x6e6a68, dark = 0x4c4846, pale = 0x8c8a8a;
        if (o->on == 2) { dot(img, x, y, body); dot(img, x + f, y - 1, body); dot(img, x, y - 1, dark); dot(img, x - f, y, dark); dot(img, x - 2 * f, y + 1, dark); dot(img, x + f, y - 2, pale); }
        else { // its wings, from the shoulder out: beating, or held a little up as it glides
            const float w = o->flap > 0 ? cosf(o->beat * 6.283f) : .3f; dot(img, x, y, body); dot(img, x + f, y, body); dot(img, x + 2 * f, y, pale); dot(img, x - f, y, dark); dot(img, x - 2 * f, y, dark);
            for (int q = 1; q <= 3; q++) { const int up = (int)floorf(w * q * 1.15f + .5f); if (up) dot(img, x - (q > 1) * f, y - up, q == 3 ? dark : body); }
        }
    }
}
