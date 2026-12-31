// Solids: Box2D bodies, each a lump of pixels that can crack. Wood is made of short pieces joined by springy welds, so it bends and
// can snap. Nothing sticks to what it lands on: it lies, leans and rolls.
#include "zen.h"
Body b[MAX_BODIES];
int body_top;
uint16_t body_at[CELLS];
int grabbed = -1;
// What the hand has: a joint to something fixed, or where each piece of a loose thing was when taken.
static b2JointId hold;
static int holding;
static struct { int on, turning; float turn; float hx, hy, x0[MAX_BODIES], y0[MAX_BODIES], dx0[MAX_BODIES], dy0[MAX_BODIES], a0[MAX_BODIES]; } lift;

static b2WorldId world;
static int alive;
static b2BodyId anchor_body; // the fixed frame that ground anchors and the hand hold on to
static int next_group = 1;
static struct { float x, y, vx, vy, rot; int m, tone; } chips[8192]; static float crumb; // how far gone what comes loose now is
static int nchips;

typedef struct { b2JointId id; int a, c; float force, torque, damage; float ax, ay; float hz, face; uint8_t used, kind; } Link;
enum { L_GRAIN, L_GROUND, L_LIMB, L_PIN }; // inside a log; a tree's foot to the ground; within a tree; a pin that something turns on
static Link links[MAX_JOINTS];
static int link_top;

/* The ground, as Box2D sees it: rebuilt in 16 px blocks where it changed near a solid. */
enum { GROUND = 2, TREES = 4 }; // a branch that falls from a tree falls in front of it or behind it, so it ignores standing trees
enum { BL = 16, BW = W / BL, BH = (H + BL - 1) / BL };
static b2BodyId block[BW * BH];
static uint8_t block_made[BW * BH], block_dirty[BW * BH];
static inline void mark(int x, int y) { if (in_world(x, y)) block_dirty[(y / BL) * BW + x / BL] = 1; }
void ground_changed(int x, int y) { mark(x, y); const int c = y * W + x; if (in_world(x, y) && !rock[c] && g_head[c] < 0) grains_cell_freed(c, 0); } // and what lay on it falls

static void ensure(void) {
    if (alive) return;
    b2WorldDef wd = b2DefaultWorldDef();
    wd.hitEventThreshold = 4;
    wd.gravity = (b2Vec2){ 0, GRAVITY * M_PER_PX };
    world = b2CreateWorld(&wd);
    b2BodyDef bd = b2DefaultBodyDef();
    anchor_body = b2CreateBody(world, &bd);
    // The edge of the world.
    b2ShapeDef sd = b2DefaultShapeDef(); sd.material.friction = .6f;
    float w = W * M_PER_PX, h = H * M_PER_PX;
    b2Polygon s[4] = { b2MakeOffsetBox(w, 1, (b2Vec2){ w / 2, h + 1 }, b2Rot_identity), b2MakeOffsetBox(w, 1, (b2Vec2){ w / 2, -1 }, b2Rot_identity), b2MakeOffsetBox(1, h, (b2Vec2){ -1, h / 2 }, b2Rot_identity), b2MakeOffsetBox(1, h, (b2Vec2){ w + 1, h / 2 }, b2Rot_identity) };
    b2BodyDef ed = b2DefaultBodyDef(); b2BodyId edge = b2CreateBody(world, &ed);
    for (int i = 0; i < 4; i++) b2CreatePolygonShape(edge, &sd, &s[i]);
    b2Body_SetUserData(edge, (void*)0);
    alive = 1;
    memset(block_dirty, 1, sizeof block_dirty);
}

void solids_clear(void) {
    if (alive) b2DestroyWorld(world);
    alive = 0; body_top = 0; link_top = 0; grabbed = -1; holding = 0; lift.on = 0; next_group = 1; nchips = 0; damp_clear(); age_clear(); sun_clear(); rock_let_go();
    memset(b, 0, sizeof b); memset(links, 0, sizeof links); memset(block_made, 0, sizeof block_made); memset(body_at, 0, sizeof body_at);
    ensure();
}

static void build_block(int k) {
    if (block_made[k]) { b2DestroyBody(block[k]); block_made[k] = 0; }
    block_dirty[k] = 0;
    uint8_t s[BL][BL]; int any = 0, X = (k % BW) * BL, Y = (k / BW) * BL;
    for (int y = 0; y < BL; y++) for (int x = 0; x < BL; x++) { int in = in_world(X + x, Y + y); s[y][x] = !in ? 0 : rock[(Y + y) * W + X + x] ? 1 + (own_tree[(Y + y) * W + X + x] != 0) : resting[(Y + y) * W + X + x] && !on_solid[(Y + y) * W + X + x] && !mire[(Y + y) * W + X + x]; any |= s[y][x]; }
    if (!any) return;
    b2BodyDef bd = b2DefaultBodyDef(); block[k] = b2CreateBody(world, &bd); block_made[k] = 1;
    b2ShapeDef sd = b2DefaultShapeDef(); sd.material.friction = .7f; sd.filter.categoryBits = GROUND;
    // Fewest boxes: grow each one right, then down.
    for (int y = 0; y < BL; y++) for (int x = 0; x < BL; x++) if (s[y][x]) {
        int w = 1, h = 1;
        const uint8_t kind = s[y][x]; while (x + w < BL && s[y][x + w] == kind) w++;
        for (; y + h < BL; h++) { int ok = 1; for (int i = 0; i < w; i++) if (s[y + h][x + i] != kind) { ok = 0; break; } if (!ok) break; }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) s[y + j][x + i] = 0;
        b2Polygon p = b2MakeOffsetBox(w * .5f * M_PER_PX, h * .5f * M_PER_PX, (b2Vec2){ (X + x + w * .5f) * M_PER_PX, (Y + y + h * .5f) * M_PER_PX }, b2Rot_identity); sd.filter.categoryBits = kind == 2 ? TREES : GROUND;
        b2CreatePolygonShape(block[k], &sd, &p);
    }
}

/** Works out the body's place and movement from Box2D's. */
static void pose(int i) {
    Body* o = &b[i];
    b2Vec2 p = b2Body_GetPosition(o->id), m = b2Body_GetWorldCenter(o->id); b2Rot q = b2Body_GetRotation(o->id);
    o->ox = p.x / M_PER_PX; o->oy = p.y / M_PER_PX; o->c = q.c; o->s = q.s; o->mx = m.x / M_PER_PX; o->my = m.y / M_PER_PX;
    o->x = o->ox + o->bx * o->c - o->by * o->s; o->y = o->oy + o->bx * o->s + o->by * o->c;
    b2Vec2 v = b2Body_GetWorldPointVelocity(o->id, (b2Vec2){ o->x * M_PER_PX, o->y * M_PER_PX });
    o->vx = v.x / M_PER_PX; o->vy = v.y / M_PER_PX; o->w = b2Body_GetAngularVelocity(o->id);
}
/** A wheel is hollow, so it's harder to turn than a full disc of its weight. */
static float hollow_of(const Body* o) { float t = 0; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) { const float x = u + .5f - LN / 2 - o->bx, y = v + .5f - LN / 2 - o->by; t += x * x + y * y; } return t / o->n * M_PER_PX * M_PER_PX; }
/** Its pixels, and the leaves on it and the water in it. */
void body_weigh(int i) {
    Body* o = &b[i]; b2Body_UpdateMassFromShapes(o->id); o->weighed = o->wet; if (o->round && o->n) { b2MassData w = b2Body_GetMassData(o->id); w.rotationalInertia = w.mass * hollow_of(o); b2Body_SetMassData(o->id, w); } if (!o->n || (!o->leaves && o->wet <= 0)) return;
    b2MassData w = b2Body_GetMassData(o->id); float k = 1 + (o->leaves * mat[leafy][P_DENSITY] + o->wet) / (o->n * mat[o->mat][P_DENSITY]); w.mass *= k; w.rotationalInertia *= k; b2Body_SetMassData(o->id, w);
}
/** Wood loses about two fifths of its strength as its fibres fill with water, and nearly all of it as it rots. */
float body_sound(const Body* o) { return mat[o->mat][P_BEND_HZ] <= 0 ? 1 : (1 - .42f * clampf(o->n ? o->wet / (o->n * FIBRES) : 0, 0, 1)) * (1 - .88f * clampf(o->rot, 0, 1)); }
/** Fits Box2D's shapes to the pixels: one smooth outline if that's close enough, else boxes. */
static void reshape(int i) {
    Body* o = &b[i]; const Lump* k = &o->k; int u0 = LN, u1 = -1, v0 = LN, v1 = -1;
    b2ShapeId old[64]; int no = b2Body_GetShapes(o->id, old, 64);
    for (int q = 0; q < no; q++) b2DestroyShape(old[q], false);
    o->n = 0;
    b2Vec2 far_[8]; float reach[8]; for (int q = 0; q < 8; q++) reach[q] = -1e9f;
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (k->px[v][u]) {
        o->n++; if (u < u0) u0 = u; if (u > u1) u1 = u; if (v < v0) v0 = v; if (v > v1) v1 = v;
        for (int q = 0; q < 8; q++) { float ax = cosf((q + .5f) * B2_PI / 4), ay = sinf((q + .5f) * B2_PI / 4), x = u + (ax > 0) - LN / 2, y = v + (ay > 0) - LN / 2; if (x * ax + y * ay > reach[q]) { reach[q] = x * ax + y * ay; far_[q] = (b2Vec2){ x * M_PER_PX, y * M_PER_PX }; } }
    }
    o->hw = (u1 - u0 + 1) * .5f; o->hh = (v1 - v0 + 1) * .5f; o->bx = (u0 + u1 + 1) * .5f - LN / 2; o->by = (v0 + v1 + 1) * .5f - LN / 2;
    b2ShapeDef sd = b2DefaultShapeDef(); sd.material.friction = mat[o->mat][P_FRICTION]; sd.material.restitution = .05f; sd.enableHitEvents = true;
    // Pieces of the same log overlap as it bends, so they don't collide with each other.
    if (o->group) sd.filter.groupIndex = -o->group;
    if (o->wedged || o->rooted) sd.filter.maskBits = ~(uint64_t)(GROUND | TREES); else if (o->lying || o->tree) sd.filter.maskBits = ~(uint64_t)TREES;
    if (o->tree) sd.filter.categoryBits = TREES;
    if (o->back) sd.filter.maskBits = sd.filter.categoryBits = 0;
    b2Vec2 pts[8]; int np = 0; for (int q = 0; q < 8; q++) { int dup = 0; for (int z = 0; z < np; z++) dup |= fabsf(pts[z].x - far_[q].x) + fabsf(pts[z].y - far_[q].y) < .01f; if (!dup) pts[np++] = far_[q]; }
    b2Hull hull = { 0 }; if (np >= 3) hull = b2ComputeHull(pts, np);
    float area = 0; for (int q = 0; q < hull.count; q++) { b2Vec2 a = hull.points[q], c = hull.points[(q + 1) % hull.count]; area += (a.x * c.y - a.y * c.x) * .5f; }
    area = fabsf(area) / (M_PER_PX * M_PER_PX);
    if (o->round) {
        const float r = fmaxf(o->hw, o->hh); sd.density = mat[o->mat][P_DENSITY] * o->n / (B2_PI * r * r); const b2Circle disc = { { o->bx * M_PER_PX, o->by * M_PER_PX }, r * M_PER_PX }; b2CreateCircleShape(o->id, &sd, &disc);
    } else if (hull.count >= 3 && o->n > area * .82f && o->n < area * 1.4f) {
        sd.density = mat[o->mat][P_DENSITY] * o->n / area;
        b2Polygon p = b2MakePolygon(&hull, 0); b2CreatePolygonShape(o->id, &sd, &p);
    } else {
        sd.density = mat[o->mat][P_DENSITY]; static uint8_t t[LN][LN]; memcpy(t, k->px, sizeof t); int made = 0;
        for (int v = v0; v <= v1; v++) for (int u = u0; u <= u1; u++) if (t[v][u]) {
            int w = 1, h = 1; while (u + w < LN && t[v][u + w]) w++;
            for (; v + h < LN; h++) { int ok = 1; for (int q = 0; q < w; q++) if (!t[v + h][u + q]) { ok = 0; break; } if (!ok) break; }
            for (int j = 0; j < h; j++) for (int q = 0; q < w; q++) t[v + j][u + q] = 0;
            if (made++ > 60) continue;
            b2Polygon p = b2MakeOffsetBox(w * .5f * M_PER_PX, h * .5f * M_PER_PX, (b2Vec2){ (u + w * .5f - LN / 2) * M_PER_PX, (v + h * .5f - LN / 2) * M_PER_PX }, b2Rot_identity);
            b2CreatePolygonShape(o->id, &sd, &p);
        }
    }
    body_weigh(i);
    b2Body_SetAwake(o->id, true); o->awake = 1;
    pose(i);
}
int body_new(float ox, float oy, float angle, const Lump* k, int m, int group) {
    ensure();
    int i = 0;
    while (i < MAX_BODIES && b[i].used) i++;
    if (i == MAX_BODIES) return -1;
    if (i >= body_top) body_top = i + 1;
    Body* o = &b[i]; memset(o, 0, sizeof *o);
    b2BodyDef bd = b2DefaultBodyDef(); bd.type = b2_dynamicBody; bd.position = (b2Vec2){ ox * M_PER_PX, oy * M_PER_PX }; bd.rotation = b2MakeRot(angle); bd.angularDamping = .3f; bd.linearDamping = .05f; bd.sleepThreshold = .12f;
    o->id = b2CreateBody(world, &bd);
    b2Body_SetUserData(o->id, (void*)(intptr_t)(i + 1));
    o->k = *k; o->k.fixed = 0; o->mat = m; o->group = group; o->used = 1; o->seed = rnd() & 255; o->prev = -1;
    reshape(i);
    return i;
}
/** A new piece with its middle at (x, y): wood is sawn square, stone is a rough boulder. */
int body_add(float x, float y, float angle, float hw, float hh, int m, int group) {
    static Lump k; memset(&k, 0, sizeof k);
    int w = clampi(roundf(hw * 2), 1, LN), h = clampi(roundf(hh * 2), 1, LN), u0 = LN / 2 - w / 2, v0 = LN / 2 - h / 2, n = 0, wood = mat[m][P_BEND_HZ] > 0;
    float a1 = rndf() * 6.283f, a2 = rndf() * 6.283f, a3 = rndf() * 6.283f;
    for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) {
        float dx = (u + .5f - w * .5f) / (w * .5f), dy = (v + .5f - h * .5f) / (h * .5f), t = atan2f(dy, dx);
        if (!wood && w > 3 && h > 3 && powf(fabsf(dx), 2.8f) + powf(fabsf(dy), 2.8f) > 1.12f + .12f * sinf(2 * t + a1) + .09f * sinf(3 * t + a2) + .06f * sinf(5 * t + a3)) continue;
        k.px[v0 + v][u0 + u] = 1; n++;
    }
    float bx = u0 + w * .5f - LN / 2, by = v0 + h * .5f - LN / 2, c = cosf(angle), s = sinf(angle);
    int i = body_new(x - bx * c + by * s, y - bx * s - by * c, angle, &k, m, group);
    if (i >= 0) poured[m] += b[i].n;
    if (i >= 0 && !wood) { Body* o = &b[i]; o->toned = 1; for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) o->tone[v][u] = rock_tone(u, v, o->seed, mat[m][P_FABRIC] > 0 ? (int)mat[m][P_FABRIC] : FAB_STONE); }
    return i;
}

void body_reweigh(int i) { reshape(i); }
void body_borne(int i, int on) { b2Body_SetGravityScale(b[i].id, on ? 0 : 1); b2Body_SetAwake(b[i].id, true); }
void body_wedged(int i) { b[i].wedged = 1; reshape(i); }
/** Once it's clear of the rock it came from, it bumps into it like anything else. */
static void unwedge(int i) {
    Body* o = &b[i]; int in = 0;
    if (o->held) for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) { float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; int x = floorf(o->ox + lx * o->c - ly * o->s), y = floorf(o->oy + lx * o->s + ly * o->c); in += solid_at(x, y); }
    if (o->held && (in || o->wedged < 20)) { if (o->wedged < 20) o->wedged++; return; }
    o->wedged = 0; reshape(i);
}

void chip(float x, float y, float vx, float vy, int m) { if (nchips < 8192) { chips[nchips].x = x; chips[nchips].y = y; chips[nchips].vx = vx; chips[nchips].rot = crumb; chips[nchips].vy = vy; chips[nchips].tone = -1; chips[nchips++].m = m; } }
void chip_look(int tone, float dry) { if (nchips) { chips[nchips - 1].tone = tone; chips[nchips - 1].rot = dry; } }
double chips_waiting(int m) { int n = 0; for (int k = 0; k < nchips; k++) n += chips[k].m == m; return n; }
/** Chips go into the nearest empty pixel. One that finds none waits. */
static void place_chips(void) {
    for (int k = nchips - 1; k >= 0; k--) {
        int X = clampi(chips[k].x, 0, W - 1), Y = clampi(chips[k].y, 0, H - 1), best = -1; float bd = 1e9f;
        for (int e = 0; e <= 9 && best < 0; e++) for (int j = -e; j <= e; j++) for (int i = -e; i <= e; i++) {
            if (abs(i) != e && abs(j) != e) continue;
            int x = X + i, y = Y + j, c = y * W + x; if (!in_world(x, y) || g_head[c] >= 0) continue; const int light_ = chips[k].m == timber || mat[chips[k].m][P_AIR] > 0; if ((rock[c] && !(light_ && own_tree[c])) || (body_at[c] && !(light_ && limb_at(c)))) continue;
            if (i * i + j * j < bd) { bd = i * i + j * j; best = c; }
        }
        int i = best >= 0 ? grain_new(best % W, best / W, chips[k].m) : -1; if (i < 0) continue; if (chips[k].m == timber || chips[k].tone >= 0) g.spare[i] = chips[k].rot; if (chips[k].tone >= 0) g.shade[i] = chips[k].tone;
        g.vx[i] = clampf(chips[k].vx, -250, 250); g.vy[i] = clampf(chips[k].vy, -250, 250); chips[k] = chips[--nchips];
    }
}

static int link_add(int a, int c, float px, float py, int kind, float bend_hz, float strength) {
    int k = 0;
    while (k < MAX_JOINTS && links[k].used) k++;
    if (k == MAX_JOINTS) return -1;
    if (k >= link_top) link_top = k + 1;
    b2WeldJointDef wd = b2DefaultWeldJointDef();
    b2BodyId A = a < 0 ? anchor_body : b[a].id, C = b[c].id; b2Vec2 p = { px * M_PER_PX, py * M_PER_PX };
    wd.base.bodyIdA = A; wd.base.bodyIdB = C;
    wd.base.localFrameA.p = b2Body_GetLocalPoint(A, p); wd.base.localFrameB.p = b2Body_GetLocalPoint(C, p);
    wd.base.localFrameA.q = b2InvMulRot(b2Body_GetRotation(A), b2Body_GetRotation(C)); wd.base.localFrameB.q = b2Rot_identity;
    wd.base.collideConnected = false;
    wd.angularHertz = bend_hz; wd.angularDampingRatio = 1.f;
    links[k] = (Link){ .id = b2CreateWeldJoint(world, &wd), .a = a, .c = c, .force = 1100 * strength, .torque = 520 * strength, .ax = px, .ay = py, .hz = bend_hz, .face = 1, .used = 1, .kind = kind };
    if (kind == L_GRAIN) { b[a].ends |= 2; b[c].ends |= 1; }
    return k;
}
static void regroup(int i);
static void link_break(int k) {
    if (!links[k].used) return;
    links[k].used = 0; if (links[k].kind == L_PIN) b[links[k].c].hung = b[links[k].c].cup = 0; // off its pin it's a loose thing like any other
    if (links[k].kind == L_GROUND && !b[links[k].c].tree && b[links[k].c].rooted) { b[links[k].c].back = b[links[k].c].rooted = 0; reshape(links[k].c); }
    if (b2Joint_IsValid(links[k].id)) b2DestroyJoint(links[k].id);
    if (links[k].kind != L_GRAIN) return;
    int a = links[k].a, c = links[k].c; b[a].ends &= ~2; b[c].ends &= ~1; if (b[c].prev == a) b[c].prev = -1;
}
/** Wood never snaps clean: at the break, some fibres stay with one side and some with the other. */
static void snap(int k) {
    int a = links[k].a, c = links[k].c, grain = links[k].kind == L_GRAIN && b[c].prev == a, rest = (int)roundf(b[c].rest);
    link_break(k);
    if (!grain) return;
    Lump *A = &b[a].k, *C = &b[c].k; int end = -1, off = 0;
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (A->px[v][u] && u > end) end = u;
    for (int v = 0; v < LN; v++) {
        off = clampi(off + (int)(rnd() % 5) - 2, -3, 3);
        for (int q = 0; q < abs(off); q++) {
            int ua = off > 0 ? end + 1 + q : end - q, uc = ua - rest; if (ua < 0 || ua >= LN || uc < 0 || uc >= LN) break;
            if (off > 0 && C->px[v][uc] && !A->px[v][ua]) { C->px[v][uc] = 0; A->px[v][ua] = 1; } else if (off < 0 && A->px[v][ua] && !C->px[v][uc]) { A->px[v][ua] = 0; C->px[v][uc] = 1; }
        }
    }
    regroup(c); reshape(a); reshape(c);
}
/** What has come off a log is a log of its own, and can bump into the rest of it. */
static void regroup(int i) {
    static int set[MAX_BODIES]; static uint8_t seen[MAX_BODIES]; int n = 0, grp = next_group++; memset(seen, 0, sizeof seen);
    set[n++] = i; seen[i] = 1;
    for (int q = 0; q < n; q++) for (int k = 0; k < link_top; k++) if (links[k].used && links[k].kind == L_GRAIN) { int o = links[k].a == set[q] ? links[k].c : links[k].c == set[q] ? links[k].a : -1; if (o >= 0 && !seen[o]) { seen[o] = 1; set[n++] = o; } }
    for (int q = 0; q < n; q++) { b[set[q]].group = grp; reshape(set[q]); }
}

int log_add(float x, float y, float angle, float len, int m) {
    int all = (int)roundf(len), n = (int)(len / 11 + .5f); if (n < 1) n = 1;
    float c = cosf(angle), s = sinf(angle); int prev = -1, mid = -1, grp = next_group++, at = 0;
    for (int i = 0; i < n; i++) {
        int w = all * (i + 1) / n - at; float t = at + w * .5f - all * .5f;
        int k = body_add(x + c * t, y + s * t, angle, w * .5f, 3, m, grp);
        if (k < 0) break;
        if (prev >= 0) {
            float e = at - all * .5f; link_add(prev, k, x + c * e, y + s * e, L_GRAIN, mat[m][P_BEND_HZ], mat[m][P_STRENGTH]);
            b[k].prev = prev; b[k].rest = roundf((b[k].ox - b[prev].ox) * c + (b[k].oy - b[prev].oy) * s);
        }
        if (i == n / 2) mid = k;
        prev = k; at += w;
    }
    return mid;
}

int group_new(void) { return next_group++; }
int limb_link(int a, int c, float x, float y, float thick) { int k = link_add(a, c, x, y, L_LIMB, 12 + 24 * thick, 1); if (k >= 0) links[k].face = thick; return k; }
int limb_root(int i, float x, float y, float strength, float thick) { int k = link_add(-1, i, x, y, L_GROUND, 12 + 24 * thick, strength); if (k >= 0) links[k].face = thick; return k; }
int limbs(int i, int* out, int* ground) {
    static uint8_t seen[MAX_BODIES]; int n = 0; memset(seen, 0, sizeof seen); out[n++] = i; seen[i] = 1; *ground = 0;
    for (int q = 0; q < n; q++) for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == out[q] || links[k].c == out[q])) {
        if (links[k].a < 0) { *ground = 1; continue; }
        int o = links[k].a == out[q] ? links[k].c : links[k].a; if (links[k].kind == L_LIMB && !seen[o]) { seen[o] = 1; out[n++] = o; }
    }
    return n;
}

/** Takes a body out of the world without touching the books. */
void body_drop(int i) {
    if (!b[i].used) return;
    leaves_drop(i, 1); fungus_drop(i); vapour += b[i].wet; b[i].wet = 0;
    if (grabbed == i) body_release();
    for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == i || links[k].c == i)) link_break(k);
    b2DestroyBody(b[i].id); b[i].used = 0;
}

/** Moves one end of a joint to another body with the same pixel grid. */
static void link_move(int k, int i, int j) {
    Link* l = &links[k]; if (l->kind == L_PIN) { const int c = l->c; link_break(k); reshape(c); return; } b2WeldJointDef wd = b2DefaultWeldJointDef();
    wd.base.localFrameA = b2Joint_GetLocalFrameA(l->id); wd.base.localFrameB = b2Joint_GetLocalFrameB(l->id);
    b2DestroyJoint(l->id);
    if (l->a == i) l->a = j; else l->c = j;
    wd.base.bodyIdA = l->a < 0 ? anchor_body : b[l->a].id; wd.base.bodyIdB = b[l->c].id;
    wd.base.collideConnected = false; wd.angularHertz = l->hz; wd.angularDampingRatio = 1;
    l->id = b2CreateWeldJoint(world, &wd);
}
/** After pixels have gone or bonds have broken: whatever no longer hangs together goes its own way. */
static void come_apart(int i) {
    Body* o = &b[i]; static uint8_t part[LN][LN]; static int size[256], to[256]; o->round = 0;
    int parts = lump_parts(&o->k, part, size), big = 1;
    if (!parts) { body_drop(i); return; }
    for (int k = 2; k <= parts; k++) if (size[k] > size[big]) big = k;
    if (parts > 1) fungus_drop(i);
    // A broken side is fresh: pale, bare and unsilvered.
    if (parts > 1) for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (part[y][x] && ((x && part[y][x - 1] && part[y][x - 1] != part[y][x]) || (x < LN - 1 && part[y][x + 1] && part[y][x + 1] != part[y][x]) || (y && part[y - 1][x] && part[y - 1][x] != part[y][x]) || (y < LN - 1 && part[y + 1][x] && part[y + 1][x] != part[y][x]))) { o->worn[y][x] = o->lich[y][x] = 0; if (!o->lying && !o->tree) o->jin[y][x] = 0; }
    // Each piece keeps its share of the water; what the crumbs held dries off.
    const float soaked_ = o->n ? o->wet / o->n : 0; for (int k = 1; k <= parts; k++) if (size[k] >= CHIP) o->wet -= soaked_ * size[k]; vapour += fmaxf(o->wet, 0); o->wet = size[big] >= CHIP ? soaked_ * size[big] : 0;
    const Lump all = o->k; const b2Vec2 v = b2Body_GetLinearVelocity(o->id), at = b2Body_GetWorldCenter(o->id); const float w = b2Body_GetAngularVelocity(o->id), a = b2Rot_GetAngle(b2Body_GetRotation(o->id));
    const float ox = o->ox, oy = o->oy, dx = o->dx, dy = o->dy, dc = o->shown ? o->dc : o->c, ds = o->shown ? o->ds : o->s; const int m = o->mat, shown = o->shown;
    for (int k = 1; k <= parts; k++) {
        to[k] = -1; static Lump off; int loose = size[k] < CHIP;
        if (k == big && !loose) { to[k] = i; continue; }
        memset(&off, 0, sizeof off);
        for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (part[y][x] == k) { off.px[y][x] = 1; off.r[y][x] = all.r[y][x]; off.d[y][x] = all.d[y][x]; o->k.px[y][x] = 0; }
        if (!loose) to[k] = body_new(ox, oy, a, &off, m, o->group);
        if (to[k] >= 0) {
            Body* z = &b[to[k]]; z->wet = soaked_ * size[k]; z->seed = o->seed; z->of = o->of; z->gx = o->gx; z->gy = o->gy; z->cane = o->cane; z->bedded = o->bedded; z->grown = o->grown; z->old = o->old; memcpy(z->jin, o->jin, sizeof z->jin); memcpy(z->worn, o->worn, sizeof z->worn); memcpy(z->lich, o->lich, sizeof z->lich); memcpy(z->rotten, o->rotten, sizeof z->rotten); memcpy(z->girth, o->girth, sizeof z->girth); memcpy(z->damp, o->damp, sizeof z->damp); memcpy(z->moss, o->moss, sizeof z->moss); memcpy(z->mud, o->mud, sizeof z->mud); memcpy(z->tone, o->tone, sizeof z->tone); z->toned = o->toned; z->lying = o->lying; z->rot = o->rot;
            if (o->leaves) for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (o->leaf[y][x]) { // leaves go with the nearest wood
                int in = 0; float bd = 1e9f; for (int j = 0; j < LN; j++) for (int q = 0; q < LN; q++) if (part[j][q]) { float e = (q - x) * (q - x) + (j - y) * (j - y); if (e < bd) { bd = e; in = part[j][q]; } }
                if (in == k) { z->leaf[y][x] = 1; z->leaf_tone[y][x] = o->leaf_tone[y][x]; z->leaf_dry[y][x] = o->leaf_dry[y][x]; z->leaves++; o->leaf[y][x] = 0; o->leaves--; }
            }
            body_weigh(to[k]);
            b2Vec2 c = b2Body_GetWorldCenter(z->id); b2Body_SetLinearVelocity(z->id, (b2Vec2){ v.x - w * (c.y - at.y), v.y + w * (c.x - at.x) }); b2Body_SetAngularVelocity(z->id, w); pose(to[k]);
        } else for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (off.px[y][x]) {
            float lx = x + .5f - LN / 2, ly = y + .5f - LN / 2, X = (shown ? dx : ox) + lx * dc - ly * ds, Y = (shown ? dy : oy) + lx * ds + ly * dc;
            if (to[k] < 0 && x >= 0 && size[k] >= CHIP) { vapour += soaked_; } // there was no room for another solid
            chip(X, Y, v.x / M_PER_PX - w * (Y - at.y / M_PER_PX) + (rndf() - .5f) * 30, v.y / M_PER_PX + w * (X - at.x / M_PER_PX) - rndf() * 20, m);
        }
    }
    // Joints stay with the part they're in.
    for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == i || links[k].c == i)) {
        b2Vec2 p = (links[k].a == i ? b2Joint_GetLocalFrameA(links[k].id) : b2Joint_GetLocalFrameB(links[k].id)).p; float X = p.x / M_PER_PX + LN / 2, Y = p.y / M_PER_PX + LN / 2, bd = 16; int in = 0;
        for (int y = 0; y < LN; y++) for (int x = 0; x < LN; x++) if (part[y][x]) { float e = (x + .5f - X) * (x + .5f - X) + (y + .5f - Y) * (y + .5f - Y); if (e < bd) { bd = e; in = part[y][x]; } }
        int j = in ? to[in] : -1; if (j == i) continue;
        if (j < 0) { link_break(k); continue; }
        int left = links[k].c == i, grain = links[k].kind == L_GRAIN; link_move(k, i, j);
        if (grain && left) { b[j].prev = o->prev; b[j].rest = o->rest; o->prev = -1; b[j].ends |= 1; o->ends &= ~1; }
        if (grain && !left) { if (b[links[k].c].prev == i) b[links[k].c].prev = j; b[j].ends |= 2; o->ends &= ~2; }
    }
    if (o->group) for (int k = 1; k <= parts; k++) if (to[k] >= 0 && to[k] != i) regroup(to[k]);
    if (to[big] != i) { body_drop(i); return; }
    if (o->group && parts > 1) regroup(i);
    reshape(i);
    // A joint is as strong as the wood that's left at it.
    for (int k = 0; k < link_top; k++) if (links[k].used && links[k].kind == L_GRAIN && (links[k].a == i || links[k].c == i)) {
        b2Vec2 p = (links[k].a == i ? b2Joint_GetLocalFrameA(links[k].id) : b2Joint_GetLocalFrameB(links[k].id)).p; int u = (int)roundf(p.x / M_PER_PX) + LN / 2 - (links[k].a == i), n = 0;
        if (u >= 0 && u < LN) for (int y = 0; y < LN; y++) n += o->k.px[y][u] != 0;
        links[k].face = fminf(links[k].face, clampf(n / 6.f, .1f, 1));
    }
}
void body_gnaw(int i, float x, float y, float r, int most) {
    Body* o = &b[i]; float dx = x - o->ox, dy = y - o->oy, lx = dx * o->c + dy * o->s + LN / 2, ly = -dx * o->s + dy * o->c + LN / 2; int took = 0;
    while (took < most) {
        int bu = -1, bv = 0; float bd = r * r;
        for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (o->k.px[v][u]) { float e = (u + .5f - lx) * (u + .5f - lx) + (v + .5f - ly) * (v + .5f - ly); if (e < bd) { bd = e; bu = u; bv = v; } }
        if (bu < 0) break;
        o->k.px[bv][bu] = 0; removed[o->mat]++; took++;
    }
    if (took) { vapour += o->wet * took / o->n; o->wet -= o->wet * took / o->n; o->n -= took; come_apart(i); }
}

void body_lose(int i, uint8_t gone[LN][LN]) {
    Body* o = &b[i]; int took = 0; crumb = 1.35f; const float left = o->n ? o->wet / o->n : 0;
    for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++) if (gone[v][u] && o->k.px[v][u]) {
        float lx = u + .5f - LN / 2, ly = v + .5f - LN / 2; o->k.px[v][u] = 0; took++; vapour += left; o->wet -= left; chip(o->ox + lx * o->c - ly * o->s, o->oy + lx * o->s + ly * o->c, 0, 0, o->mat);
    }
    if (took) { o->n -= took; come_apart(i); }
    crumb = 0;
}

/** Knocks: what two things hit each other with goes into cracks, if there's enough of it. */
static void knocks(void) {
    b2ContactEvents ev = b2World_GetContactEvents(world); enum { MOST = 24 };
    struct { float x, y, nx, ny, e; int i; } hit[MOST * 2]; int n = 0;
    for (int q = 0; q < ev.hitCount && n < MOST * 2 - 2; q++) {
        const b2ContactHitEvent* h = &ev.hitEvents[q]; if (!b2Shape_IsValid(h->shapeIdA) || !b2Shape_IsValid(h->shapeIdB)) continue;
        int i[2] = { (int)(intptr_t)b2Body_GetUserData(b2Shape_GetBody(h->shapeIdA)) - 1, (int)(intptr_t)b2Body_GetUserData(b2Shape_GetBody(h->shapeIdB)) - 1 };
        float x = h->point.x / M_PER_PX, y = h->point.y / M_PER_PX, v = h->approachSpeed / M_PER_PX, light = 0, soft = 1;
        for (int k = 0; k < 2; k++) if (i[k] >= 0) light += 1 / (b[i[k]].n * mat[b[i[k]].mat][P_DENSITY] * (b[i[k]].group ? 2.5f : 1)); // the rest of a log pushes too
        if (i[0] < 0 || i[1] < 0) { // loose ground gives way, and soaks most of it up
            // What it landed on is whatever ground is nearest.
            float hard = 100, loose = 100; for (int j = -8; j <= 8; j++) for (int k = -8; k <= 8; k++) { int X = (int)x + k, Y = (int)y + j; float e = k * k + j * j; if (!in_world(X, Y) || rock[Y * W + X]) hard = fminf(hard, e); else if (g_head[Y * W + X] >= 0) loose = fminf(loose, e); }
            soft = hard <= loose ? 1 : .1f;
        }
        float e = .5f / light * v * v * 1.2e-6f * soft; if (e < 1) continue;
        for (int k = 0; k < 2; k++) { hit[n].x = x; hit[n].y = y; hit[n].nx = k ? h->normal.x : -h->normal.x; hit[n].ny = k ? h->normal.y : -h->normal.y; hit[n].e = i[0] >= 0 && i[1] >= 0 ? e * .6f : e; hit[n++].i = i[k]; }
    }
    for (int q = 0; q < n; q++) {
        int i = hit[q].i; float x = hit[q].x, y = hit[q].y, nx = hit[q].nx, ny = hit[q].ny;
        if (i < 0) { rock_hit(x, y, nx, ny, hit[q].e - 4); continue; }
        Body* o = &b[i]; if (!o->used) continue;
        const float tough = mat[o->mat][P_TOUGH] * body_sound(o), e = hit[q].e - 2.5f * tough * mat[o->mat][P_SPLITS]; if (e <= 0) continue; // the first part of a blow only makes it ring
        float dx = x - o->ox, dy = y - o->oy;
        if (lump_crack(&o->k, mat[o->mat][P_BEND_HZ] > 0 ? FAB_WOOD + o->grown : mat[o->mat][P_FABRIC] > 0 ? (int)mat[o->mat][P_FABRIC] : o->bedded ? FAB_ROCK : FAB_STONE, o->seed, o->gx, o->gy, dx * o->c + dy * o->s + LN / 2, -dx * o->s + dy * o->c + LN / 2, nx * o->c + ny * o->s, -nx * o->s + ny * o->c, e, tough, mat[o->mat][P_SPLITS])) come_apart(i);
    }
}

int body_push_out(int i, float* x, float* y, float r, float* nx, float* ny) {
    const Body* o = &b[i]; int u, v;
    float dx = *x - o->ox, dy = *y - o->oy, lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c;
    if (!body_px(o, lx, ly, &u, &v)) return 0;
    // The shortest way out. The end of a piece that joins the next one isn't a way out.
    float fu = lx + LN / 2 - u, fv = ly + LN / 2 - v, best = 1e9f; int side = 3;
    for (int k = 0; k < 4; k++) {
        if ((k == 0 && o->ends & 2) || (k == 2 && o->ends & 1)) continue;
        int a = u, z = v, n = 0; const int ax = k == 0 ? 1 : k == 2 ? -1 : 0, ay = k == 1 ? 1 : k == 3 ? -1 : 0;
        while (a >= 0 && z >= 0 && a < LN && z < LN && o->k.px[z][a]) { a += ax; z += ay; n++; }
        float e = n - (k == 0 ? fu : k == 1 ? fv : k == 2 ? 1 - fu : 1 - fv); if (e < best) { best = e; side = k; }
    }
    float ax = side == 0 ? 1 : side == 2 ? -1 : 0, ay = side == 1 ? 1 : side == 3 ? -1 : 0;
    *nx = ax * o->c - ay * o->s; *ny = ax * o->s + ay * o->c; *x += *nx * (best + r); *y += *ny * (best + r);
    return 1;
}
/** How much of a 2 x 2 px square around a point a solid fills, 0 to 1. Changes smoothly as it moves. */
float body_cover(const Body* o, float x, float y) {
    float dx = x - o->ox, dy = y - o->oy, lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c;
    if (fabsf(lx - o->bx) > o->hw + 1.5f || fabsf(ly - o->by) > o->hh + 1.5f) return 0;
    float t = 0;
    // Each way, a tent-shaped weight over the pixels within a pixel and a half.
    int u0 = (int)floorf(lx + LN / 2 - 1.5f), v0 = (int)floorf(ly + LN / 2 - 1.5f); float wu[4], wv[4], su = 0, sv = 0;
    for (int k = 0; k < 4; k++) { wu[k] = clampf(1.5f - fabsf(u0 + k + .5f - lx - LN / 2), 0, 1); wv[k] = clampf(1.5f - fabsf(v0 + k + .5f - ly - LN / 2), 0, 1); su += wu[k]; sv += wv[k]; }
    for (int j = 0; j < 4; j++) for (int k = 0; k < 4; k++) { int u = u0 + k, v = v0 + j; if (u >= 0 && v >= 0 && u < LN && v < LN && o->k.px[v][u]) t += wu[k] * wv[j]; }
    return t / (su * sv);
}

void body_impulse(int i, float x, float y, float jx, float jy) {
    Body* o = &b[i]; const float k = MASS_SCALE * M_PER_PX;
    jx *= k; jy *= k;
    o->jx += jx; o->jy += jy; o->jt += ((x - o->mx) * jy - (y - o->my) * jx) * M_PER_PX;
}

/** Where to draw each piece. Pieces of a log are drawn in one straight line, on whole pixels when
 * it's level or upright, unless it's really bent; otherwise each would step across the pixel
 * grid at its own moment and the log would ripple as it moves. */
static int carried_pose(int i);
static float follow(float shown, float real, float slack) { return real > shown + slack ? real - slack : real < shown - slack ? real + slack : shown; }
static void line_up(void) {
    for (int i = 0; i < body_top; i++) if (b[i].used) b[i].drawn = 0;
    for (int again = 1; again;) { again = 0; for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].drawn) {
        Body *o = &b[i], *p = o->prev >= 0 && b[o->prev].used ? &b[o->prev] : 0;
        if (p && !p->drawn) { again = 1; continue; } // after the piece before it
        o->drawn = 1;
        // Something that sways by less than half a pixel would flicker between two pixels.
        float a = atan2f(o->s, o->c);
        if (!o->shown) { o->shown = 1; o->sx = o->ox; o->sy = o->oy; o->sa = a; }
        float turn = remainderf(a - o->sa, 2 * B2_PI);
        const float still = o->hung ? .25f : 1; // what holds water is drawn where it is
        o->sx = follow(o->sx, o->ox, .3f * still); o->sy = follow(o->sy, o->oy, .3f * still); o->sa = remainderf(o->sa + follow(0, turn, .025f * still), 2 * B2_PI);
        if (o->held && carried_pose(i)) continue;
        if (p) {
            float x = p->dx + p->dc * o->rest, y = p->dy + p->ds * o->rest, off = o->lined ? 1.7f : 1.2f;
            o->lined = fabsf(x - o->ox) < off && fabsf(y - o->oy) < off && fabsf(p->dc * o->s - p->ds * o->c) < off * .045f;
            if (o->lined) { o->dx = x; o->dy = y; o->dc = p->dc; o->ds = p->ds; continue; }
        }
        o->dx = o->sx; o->dy = o->sy; o->dc = cosf(o->sa); o->ds = sinf(o->sa);
        o->level = o->group && !o->hung && fminf(fabsf(o->dc), fabsf(o->ds)) < (o->level ? .055f : .035f);
        if (!o->level) continue;
        // On whole pixels: its grid lies exactly on the world's.
        o->dc = roundf(o->dc); o->ds = roundf(o->ds); o->dx = roundf(o->dx); o->dy = roundf(o->dy);
    } }
}

static int touched[CELLS], ntouched;
/** Moves a grain in a solid's way to the gap it leaves behind, straight back or a little to one side. */
static int gone_behind(int i, int c, float u, float v) {
    const float l = fmaxf(fabsf(u), fabsf(v)); u /= l; v /= l;
    for (int t = 0; t < 15; t++) {
        const int off = t & 1 ? (t + 1) / 2 : -t / 2; float X = c % W + .5f - v * off, Y = c / W + .5f + u * off; int in = 0;
        for (int s = 0; s < 64; s++, X -= u, Y -= v) {
            if (!in_world(floorf(X), floorf(Y))) break; const int z = (int)Y * W + (int)X; if (body_at[z]) { in = 1; continue; } if (!in) { if (s > 3) break; continue; }
            if (g_head[z] >= 0 || rock[z]) break;
            grain_wake(i); g_head[c] = -1; g_head[z] = i; g.cell[i] = z; g.x[i] = z % W + .5f; g.y[i] = z / W + .5f; g.ox[i] = g.oy[i] = g.vx[i] = g.vy[i] = 0; g.fl[i] |= G_CHURNED; return 1;
        }
    }
    return 0;
}
void solids_raster(void) {
    static int was[CELLS]; int nwas = ntouched;
    memcpy(was, touched, sizeof(int) * ntouched);
    for (int k = 0; k < ntouched; k++) body_at[touched[k]] = 0;
    ntouched = 0;
    line_up();
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].back) {
        Body* o = &b[i];
        float ex = fabsf(o->dc) * o->hw + fabsf(o->ds) * o->hh, ey = fabsf(o->ds) * o->hw + fabsf(o->dc) * o->hh;
        float cx = o->dx + o->bx * o->dc - o->by * o->ds, cy = o->dy + o->bx * o->ds + o->by * o->dc; int u, v;
        int x0 = clampi(cx - ex, 0, W - 1), x1 = clampi(cx + ex, 0, W - 1), y0 = clampi(cy - ey, 0, H - 1), y1 = clampi(cy + ey, 0, H - 1);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float dx = x + .5f - o->dx, dy = y + .5f - o->dy;
            if (!body_px(o, dx * o->dc + dy * o->ds, -dx * o->ds + dy * o->dc, &u, &v)) continue;
            int c = y * W + x;
            if (rock[c]) continue;
            if (g_head[c] >= 0) { // lining up is only for looks: it doesn't push the ground about
                float ax = x + .5f - o->ox, ay = y + .5f - o->oy;
                if (!body_px(o, ax * o->c + ay * o->s, -ax * o->s + ay * o->c, &u, &v)) continue;
            }
            if (!body_at[c]) touched[ntouched++] = c;
            body_at[c] = i + 1;
        }
    }
    // Where a solid has left, grains may fall in; where it has arrived, they make way.
    for (int k = 0; k < nwas; k++) if (!body_at[was[k]]) grains_cell_freed(was[k], 0);
    for (int k = 0; k < ntouched; k++) {
        int c = touched[k], i = g_head[c]; if (i < 0 || limb_at(c)) continue;
        int q = body_at[c] - 1; float x = g.x[i], y = g.y[i], nx = 0, ny = -1, u, v;
        body_push_out(q, &x, &y, .5f, &nx, &ny); body_vel(&b[q], g.x[i], g.y[i], &u, &v);
        // What you pull through the ground doesn't heap it up: it closes in behind.
        if (b[q].held && hypotf(u, v) > 8 && gone_behind(i, c, u, v)) { body_impulse(q, x, y, -u * .02f, -v * .02f); continue; }
        const int soft = grain_mud(i) > .2f; int n = soft ? grain_squeeze(i) : 0; if (n) continue; // mud pushes back in its own way: see mire_on
        n = grain_shove(i, nx, ny, u, v);
        if (!n) n = grain_shove(i, 0, -1, u, v);
        if (!n) n = grain_shove(i, ny, -nx, u, v);
        if (!n) n = grain_shove(i, -ny, nx, u, v);
        if (!n && !soft) n = grain_squeeze(i);
        // Pushing them takes effort, and packed ground pushes back harder than loose.
        float into = u * nx + v * ny, push = n ? clampf(into, 0, 40) * .6f * (n > 6 ? 6 : n) : 40;
        body_impulse(q, g.x[i], g.y[i], -nx * push, -ny * push);
    }
}

/** The weight of the grains lying on a solid, column by column. */
static void grains_on(int i) {
    Body* o = &b[i]; float ex = fabsf(o->c) * o->hw + fabsf(o->s) * o->hh, ey = fabsf(o->s) * o->hw + fabsf(o->c) * o->hh, total = 0;
    int x0 = clampi(o->x - ex, 0, W - 1), x1 = clampi(o->x + ex, 0, W - 1), y0 = clampi(o->y - ey, 0, H - 1), y1 = clampi(o->y + ey, 0, H - 1);
    for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) if (body_at[y * W + x] == i + 1) {
        float m = 0;
        for (int k = y - 1; k >= 0 && y - k < 70 && g_head[k * W + x] >= 0; k--) m += grain_mass(g_head[k * W + x]);
        if (m > 0) { body_impulse(i, x + .5f, y, 0, m * GRAVITY * DT); total += m; }
        break;
    }
    if (fabsf(total - o->load) > 6 + o->load * .03f) { o->load = total; if (!o->awake) { b2Body_SetAwake(o->id, true); o->awake = 1; } }
}

int body_pick(float x, float y, float reach) {
    int best = -1, w = (int)ceilf(reach); float bd = reach;
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        const Body* o = &b[i]; float dx = x - o->ox, dy = y - o->oy, lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c; int u, v;
        if (fabsf(lx - o->bx) > o->hw + reach || fabsf(ly - o->by) > o->hh + reach) continue;
        if (body_px(o, lx, ly, &u, &v)) return i;
        for (int j = clampi(v - w, 0, LN - 1); j <= clampi(v + w, 0, LN - 1); j++) for (int k = clampi(u - w, 0, LN - 1); k <= clampi(u + w, 0, LN - 1); k++) if (o->k.px[j][k]) {
            float ex = fmaxf(fabsf(k + .5f - LN / 2 - lx) - .5f, 0), ey = fmaxf(fabsf(j + .5f - LN / 2 - ly) - .5f, 0), e = sqrtf(ex * ex + ey * ey); if (e < bd) { bd = e; best = i; }
        }
    }
    return best;
}

/* Your hand. Something loose is carried as one rigid piece, at the angle you took hold of it, and
 * stops at what's in the way. Something fixed to the ground is tugged by a spring. */
/** Everything joined to a piece, itself included. Returns how many; *ground says if any of it is fixed down. */
static int joined[MAX_BODIES];
static int find_joined(int i, int* ground) {
    static uint8_t seen[MAX_BODIES]; int n = 0; memset(seen, 0, sizeof seen); joined[n++] = i; seen[i] = 1; *ground = 0;
    for (int q = 0; q < n; q++) for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == joined[q] || links[k].c == joined[q])) {
        if (links[k].a < 0) { *ground = 1; continue; }
        int o = links[k].a == joined[q] ? links[k].c : links[k].a;
        if (!seen[o]) { seen[o] = 1; joined[n++] = o; }
    }
    return n;
}
void body_grab(int i, float x, float y) {
    body_release();
    line_up();
    int fixed, parts = find_joined(i, &fixed);
    for (int k = 0; k < parts; k++) b[joined[k]].held = 1;
    grabbed = i; holding = 1;
    b2Body_SetAwake(b[i].id, true);
    if (fixed) {
        b2MotorJointDef md = b2DefaultMotorJointDef();
        b2Vec2 p = { x * M_PER_PX, y * M_PER_PX };
        md.base.bodyIdA = anchor_body; md.base.bodyIdB = b[i].id;
        md.base.localFrameA.p = p; md.base.localFrameB.p = b2Body_GetLocalPoint(b[i].id, p);
        const int tree = b[i].tree; md.linearHertz = tree ? 5 : b[i].hung ? 2.5f : b[i].rooted ? 4 : 12; // what's fixed in place gives to a nudge, and comes away when it's pulled hard
         md.linearDampingRatio = 1; md.maxSpringForce = tree ? 900 : 1500;
        md.maxVelocityForce = 0; md.maxVelocityTorque = 2;
        md.base.collideConnected = true;
        hold = b2CreateMotorJoint(world, &md);
        return;
    }
    lift.on = 1; lift.turning = 0; lift.turn = 0; lift.hx = x; lift.hy = y;
    for (int q = 0; q < parts; q++) {
        int k = joined[q]; Body* o = &b[k];
        lift.x0[k] = o->ox; lift.y0[k] = o->oy; lift.dx0[k] = o->dx; lift.dy0[k] = o->dy;
        lift.a0[k] = b2Rot_GetAngle(b2Body_GetRotation(o->id));
        b2Body_SetGravityScale(o->id, 0);
    }
}
/** What you carry is drawn exactly as it was when you took it, moved by whole pixels. */
static int carried_pose(int i) {
    if (!lift.on || lift.turning) return 0;
    Body* o = &b[i]; const Body* r = &b[grabbed];
    float mx = roundf(r->ox - lift.x0[grabbed]), my = roundf(r->oy - lift.y0[grabbed]);
    if (fabsf(lift.x0[i] + mx - o->ox) > 2.5f || fabsf(lift.y0[i] + my - o->oy) > 2.5f) return 0; // pushed out of place
    o->dx = lift.dx0[i] + mx; o->dy = lift.dy0[i] + my; return 1;
}
static void carry(float x, float y) {
    // How far it has come, how fast it's going, and how fast it should.
    const Body* g0 = &b[grabbed]; int n = 0; float u = 0, v = 0;
    float gone_x = g0->ox - lift.x0[grabbed], gone_y = g0->oy - lift.y0[grabbed], mass = 0;
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) { b2Vec2 q = b2Body_GetLinearVelocity(b[k].id); u += q.x / M_PER_PX; v += q.y / M_PER_PX; mass += b[k].n * mat[b[k].mat][P_DENSITY]; n++; }
    u /= n; v /= n;
    float wu = (x - lift.hx - gone_x) * .6f / DT, wv = (y - lift.hy - gone_y) * .6f / DT, l = sqrtf(wu * wu + wv * wv);
    // The heavier it is, the slower it comes along.
    const float top = 1300 / (1 + mass / 300), pull = 240 / (1 + mass / 150);
    if (l > top) { wu *= top / l; wv *= top / l; l = top; }
    // It takes a moment to get going, and leans on things rather than ramming them.
    float du = wu - u, dv = wv - v, m = sqrtf(du * du + dv * dv);
    if (m > pull && l > sqrtf(u * u + v * v)) { wu = u + du * pull / m; wv = v + dv * pull / m; }
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) {
        // Each piece also returns to its own place in the whole.
        float ex = lift.x0[k] + gone_x - b[k].ox, ey = lift.y0[k] + gone_y - b[k].oy, turn = lift.a0[k] - b2Rot_GetAngle(b2Body_GetRotation(b[k].id));
        turn = remainderf(turn, 2 * B2_PI);
        b2Body_SetLinearVelocity(b[k].id, (b2Vec2){ (wu + clampf(ex * .5f / DT, -120, 120)) * M_PER_PX, (wv + clampf(ey * .5f / DT, -120, 120)) * M_PER_PX });
        b2Body_SetAngularVelocity(b[k].id, clampf(turn * .6f / DT, -6, 6));
        b2Body_SetAwake(b[k].id, true);
    }
}
void body_drag(float x, float y) {
    if (!holding) return;
    if (lift.on) {
        // Turning it in your hand, a little each step, around where you hold it.
        if (fabsf(lift.turn) > 1e-4f) {
            float a = clampf(lift.turn, -.06f, .06f), c = cosf(a), s = sinf(a); lift.turn -= a; lift.turning = 24;
            for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) { float dx = lift.x0[k] - lift.hx, dy = lift.y0[k] - lift.hy; lift.x0[k] = lift.hx + dx * c - dy * s; lift.y0[k] = lift.hy + dx * s + dy * c; lift.a0[k] += a; }
        } else if (lift.turning && !--lift.turning) { body_grab(grabbed, x, y); return; }
        carry(x, y); return;
    }
    if (!b2Joint_IsValid(hold)) { holding = 0; grabbed = -1; return; }
    b2Transform t = b2Joint_GetLocalFrameA(hold); t.p = (b2Vec2){ x * M_PER_PX, y * M_PER_PX };
    b2Joint_SetLocalFrameA(hold, t);
    b2Body_SetAwake(b[grabbed].id, true);
}
void body_turn(float angle) { if (lift.on) lift.turn = clampf(lift.turn + angle, -B2_PI, B2_PI); }
void body_release(void) {
    if (holding && !lift.on && b2Joint_IsValid(hold)) b2DestroyJoint(hold);
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) { b[k].held = 0; b2Body_SetGravityScale(b[k].id, b[k].tree ? 0 : 1); }
    holding = 0; grabbed = -1; lift.on = 0;
}

/** How many pixels of ground, settled or loose, are around a point. */
static int ground_near(float x, float y, int r) { int n = 0; for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { int cx = (int)x + i, cy = (int)y + j; n += !in_world(cx, cy) || rock[cy * W + cx] || g_head[cy * W + cx] >= 0; } return n; }

static void water_on(int i) {
    // Friction from water moving past, on each side. (Lift comes from the water's own pressure,
    // in liquid.c.)
    Body* o = &b[i]; if (o->round || o->back || o->cup) return; int n = (int)(o->hw / 3) + 1; float step = 2 * o->hw / n, area = step * 2 * o->hh, off = o->hh + 1.2f;
    for (int k = 0; k < n; k++) {
        float t = -o->hw + (k + .5f) * step, x = o->x + o->c * t, y = o->y + o->s * t, u = 0, v = 0, f = 0;
        int sides = 0;
        for (int sd = -1; sd <= 1; sd += 2) {
            // A side lying against the ground has no water to ask, so the other one speaks for both.
            float px = x - o->s * off * sd, py = y + o->c * off * sd, a, q, e;
            if (solid_at((int)floorf(px), (int)floorf(py))) continue;
            liquid_sample(px, py, &a, &q, &e); u += a * e; v += q * e; f += e; sides++;
        }
        if (f < .04f) continue;
        u /= f; v /= f; f /= sides;
        float bu, bv; body_vel(o, x, y, &bu, &bv);
        float ru = u - bu, rv = v - bv, along = ru * o->c + rv * o->s, across = -ru * o->s + rv * o->c;
        float ka = 1 - expf(-.8f * f * DT), kc = 1 - expf(-4.f * f * DT);
        float jx = (along * ka * o->c - across * kc * o->s) * area, jy = (along * ka * o->s + across * kc * o->c) * area;
        body_impulse(i, x, y, jx, jy);
        for (int sd = -1; sd <= 1; sd += 2) liquid_push(x - o->s * off * sd, y + o->c * off * sd, -jx * .5f, -jy * .5f);
    }
}

/* Mud holds a solid up in two ways. It's a heavy liquid, so what's sunk in it is lighter by the mud it takes the place of.
 * And it has a strength, below which it doesn't flow at all: it carries 5.14 times that for each px of width lying on it, and
 * about 9 times once the solid is deep in it, as foundations and piles in soft clay do. Deeper mud is stronger, by about a
 * fifth of the weight on it. A solid sinks until the two together carry it, then stays, and it can be lifted out. */
static void mire_on(int i) {
    Body* o = &b[i]; float ex = fabsf(o->c) * o->hw + fabsf(o->s) * o->hh, ey = fabsf(o->s) * o->hw + fabsf(o->c) * o->hh; if (o->held) return;
    const int x0 = clampi(o->x - ex - 1, 1, W - 2), x1 = clampi(o->x + ex + 1, 1, W - 2), y0 = clampi(o->y - ey - 1, 1, H - 2), y1 = clampi(o->y + ey + 1, 1, H - 2);
    int touch = 0, edge = 0, under = 0, low = y0; float strength = 0, heavy = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (body_at[y * W + x] == i + 1) {
        if (y > low) low = y; static const int N[4] = { W, -W, 1, -1 };
        for (int q = 0; q < 4; q++) { const int c = y * W + x + N[q], j = g_head[c]; if (body_at[c] == i + 1) continue; edge++; if (j < 0 || (!mire[c] && !((g.fl[j] & G_AWAKE) && !(g.fl[j] & G_HELD) && grain_mud(j) > .3f))) continue; touch++; under += q == 0; strength += mud_strength(grain_full(j)) * (g.fl[j] & G_CHURNED ? 1 : 2); /* undisturbed clay is stronger */ heavy += grain_mass(j); }
    }
    if (!o->awake) { if (fabsf(touch - o->mired) > 4 + o->mired * .2f) { o->mired = touch; b2Body_SetAwake(o->id, true); o->awake = 1; } return; }
    o->mired = touch; if (!touch) return; strength *= 1.4f / touch; heavy /= touch; // it's packed as it's pushed aside
    // Where the mud comes up to, at each side of it.
    float level = 0; int sides = 0; for (int q = 0; q < 2; q++) { const int x = q ? x1 + 2 : x0 - 2; int y = low; if (!in_world(x, y) || g_head[y * W + x] < 0) continue; while (y > y0 && g_head[(y - 1) * W + x] >= 0) y--; level += y; sides++; } level = sides ? level / sides : low + 1;
    float sunk = 0, cx = 0, cy = 0; for (int y = clampi(level, y0, y1); y <= y1; y++) for (int x = x0; x <= x1; x++) if (body_at[y * W + x] == i + 1) { sunk++; cx += x + .5f; cy += y + .5f; }
    const float mass = b2Body_GetMass(o->id) / MASS_SCALE, wide = x1 - x0 - 1, deep = clampf(low + 1 - level, 0, 60), share = (float)touch / edge, k = MASS_SCALE * M_PER_PX; strength += .16f * deep * .5f;
    if (sunk > 0) body_impulse(i, cx / sunk, cy / sunk, 0, -sunk * heavy * GRAVITY * DT);
    // How it would move now, and what it takes to stop that.
    const float vx = o->vx + o->jx / k / mass, vy = o->vy + o->jy / k / mass + GRAVITY * DT, v = sqrtf(vx * vx + vy * vy); if (v < 1e-4f) return;
    const float across = under ? under : touch * .5f, hold = across * strength * heavy * GRAVITY * (under ? 5.14f + 3.86f * clampf(deep / wide, 0, 1) : 1), flow = heavy * across * v * (1.3f * v + 40); // the drag of a blunt thing, and as much again for the mud it has to set moving
    const float stop = fminf(1, (hold + flow) * DT / (mass * v)); body_impulse(i, o->mx, o->my, -vx * mass * stop, -vy * mass * stop);
    // It resists turning by the same strength, along its sides.
    const float in = b2Body_GetRotationalInertia(o->id), w = b2Body_GetAngularVelocity(o->id) + o->jt / in, most = (.35f * hold * wide * DT * k * M_PER_PX) / in; b2Body_SetAngularVelocity(o->id, b2Body_GetAngularVelocity(o->id) - clampf(w, -most, most) - w * .15f * share);
}

void solids_step(void) {
    ensure(); static int b_tick; b_tick++;
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        o->awake = b2Body_IsAwake(o->id);
        float before = fabsf(o->jx) + fabsf(o->jy), mass = b2Body_GetMass(o->id);
        int wasload = before > 0;
        water_on(i);
        grains_on(i);
        if (o->awake || ((i + b_tick) & 7) == 0) mire_on(i);
        if (!o->awake && wasload && before > mass * 2.f) o->awake = 1;
        if (o->jx != 0 || o->jy != 0) {
            // Loose grains can't throw a solid faster than they hit it.
            float cap = mass * 30.f, m = sqrtf(o->jx * o->jx + o->jy * o->jy), k = m > cap ? cap / m : 1;
            int wake = o->awake || fabsf(o->jx) + fabsf(o->jy + mass * GRAVITY * M_PER_PX * DT * 0) > mass * .6f;
            b2Body_ApplyLinearImpulseToCenter(o->id, (b2Vec2){ o->jx * k, o->jy * k }, wake);
            b2Body_ApplyAngularImpulse(o->id, o->jt * k, wake);
        }
        o->jx = o->jy = o->jt = 0;
        if (o->awake) {
            // The ground near it.
            int e = (int)(o->hw + o->hh) + 4 + (int)((fabsf(o->vx) + fabsf(o->vy)) * DT * 2);
            for (int y = clampi(((int)o->y - e), 0, H - 1) / BL; y <= clampi((int)o->y + e, 0, H - 1) / BL; y++) for (int x = clampi((int)o->x - e, 0, W - 1) / BL; x <= clampi((int)o->x + e, 0, W - 1) / BL; x++) if (block_dirty[y * BW + x]) build_block(y * BW + x);
            float sp = fabsf(o->vx) + fabsf(o->vy) + fabsf(o->w) * o->hw;
            float blow = sp * mat[o->mat][P_DENSITY];
            if (blow > 130) {
                float ex = fabsf(o->c) * o->hw + fabsf(o->s) * o->hh + 1.5f, ey = fabsf(o->s) * o->hw + fabsf(o->c) * o->hh;
                    // Something heavy hitting the ground hard digs in.
                    float r = clampf(blow * .006f, 1.f, 3.f); int m = (int)(ex + r), my = (int)(ey + r) + 1;
                    for (int y = -my; y <= my; y++) for (int x = -m; x <= m; x++) {
                        int cx = (int)o->x + x, cy = (int)o->y + y; if (!in_world(cx, cy) || !resting[cy * W + cx]) continue;
                        float lx = x * o->c + y * o->s, ly = -x * o->s + y * o->c;
                        if (fabsf(lx) < o->hw + r && fabsf(ly) < o->hh + r) grain_wake(g_head[cy * W + cx]);
                    }
            }
        }
    }
    b2World_Step(world, DT, 6);
    // Joints that carry too much crack over a few steps, then give.
    for (int k = 0; k < link_top; k++) if (links[k].used) {
        Link* l = &links[k];
        if (l->kind == L_GROUND && (rnd() & 7) == 0 && !ground_near(l->ax, l->ay, 3)) { link_break(k); continue; }
        if (!b[l->c].awake) continue;
        const float good = fminf(body_sound(&b[l->c]), l->a >= 0 ? body_sound(&b[l->a]) : 1);
        float f = b2Length(b2Joint_GetConstraintForce(l->id)) / (l->force * l->face * good), t = fabsf(b2Joint_GetConstraintTorque(l->id)) / (l->torque * l->face * l->face * good), s = f > t ? f : t;
        if (s > 1) l->damage += (s - 1 > 2 ? 2 : s - 1) * DT * 9 + DT; else if (l->damage > 0) l->damage -= DT * .5f;
        if (l->damage > 1 && !(lift.on && b[l->c].held)) { int c = l->c; snap(k); b2Body_SetAwake(b[c].id, true); }
    }
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        pose(i);
        if (o->wedged) unwedge(i);
    }
    knocks();
    solids_raster();
    place_chips();
}

/* Things that turn on a pin. Nothing drives them: only the weight of what's in them and on them, and how they balance. */
static int pin_add(int a, int c, float x, float y, float low, float high, float rub) {
    int k = 0; while (k < MAX_JOINTS && links[k].used) k++; if (k == MAX_JOINTS) return -1; if (k >= link_top) link_top = k + 1;
    b2RevoluteJointDef rd = b2DefaultRevoluteJointDef(); const b2Vec2 p = { x * M_PER_PX, y * M_PER_PX };
    rd.base.bodyIdA = b[a].id; rd.base.bodyIdB = b[c].id; rd.base.localFrameA.p = b2Body_GetLocalPoint(b[a].id, p); rd.base.localFrameB.p = b2Body_GetLocalPoint(b[c].id, p); rd.base.localFrameA.q = b2InvMulRot(b2Body_GetRotation(b[a].id), b2Rot_identity); rd.base.collideConnected = false;
    if (low < high) { rd.enableLimit = true; rd.lowerAngle = low; rd.upperAngle = high; } rd.enableMotor = true; rd.motorSpeed = 0; rd.maxMotorTorque = rub * MASS_SCALE * M_PER_PX * GRAVITY * M_PER_PX; // what the pin rubs with, as px of water one px out
    links[k] = (Link){ .id = b2CreateRevoluteJoint(world, &rd), .a = a, .c = c, .force = 1150, .torque = 1e9f, .face = 1, .used = 1, .kind = L_PIN };
    b[c].hung = 1; b2Body_EnableSleeping(b[c].id, false); return k;
}
/** A part of something built, from a picture of it: one letter for each pixel that's there. Its middle is at (x, y). */
static int part_add(float x, float y, float angle, const Lump* k, int group) { const int i = body_new(x, y, angle, k, timber, group); if (i >= 0) poured[timber] += b[i].n; return i; }
#define ALL for (int v = 0; v < LN; v++) for (int u = 0; u < LN; u++)
/** A post that stands behind something, from y down to its foot in the ground. */
static int post_add(float x, float y, float foot, int wide, int cane, int group) {
    static Lump k; memset(&k, 0, sizeof k); const int tall = clampi(foot - y, 4, LN); ALL k.px[v][u] = u >= LN / 2 - wide / 2 && u < LN / 2 - wide / 2 + wide && v >= LN / 2 - tall / 2 && v < LN / 2 - tall / 2 + tall;
    const int i = part_add(x, y + tall / 2, 0, &k, group); if (i < 0) return i; b[i].back = b[i].rooted = 1; b[i].cane = cane; b[i].grown = 1; body_reweigh(i); limb_root(i, x, foot - 2, 4, 1); return i;
}
/** A wheel of wood on a post: a closed rim with buckets on it that lean forward, so they fill high up and let go low down. `side` is which way it's to turn: 1 is clockwise. */
EXPORT int place_wheel(float x, float y, float foot, int side) {
    enum { BUCKETS = 10 }; static Lump k; memset(&k, 0, sizeof k); const float R = 15.8f, r = 9.6f;
    ALL { const float dx = u + .5f - LN / 2, dy = v + .5f - LN / 2, e = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx * side); int in = e < 3.2f || (e > r - 2.4f && e < r + .3f); for (int q = 0; q < BUCKETS; q++) { const float t = remainderf(a - q * 2 * B2_PI / BUCKETS - (e - r) * .075f, 2 * B2_PI); if (e >= r && e < R && fabsf(t) * e < 1.15f) in = 1; } if (e < r && fminf(fabsf(dx), fabsf(dy)) < 1.1f) in = 1; k.px[v][u] = in; }
    const int grp = next_group++, post = post_add(x, y - 3, foot, 4, 0, grp), i = part_add(x, y, 0, &k, grp); if (post < 0 || i < 0) return -1;
    b[i].round = 1; body_reweigh(i); pin_add(post, i, x, y, 0, 0, 12); solids_raster(); return i;
}
/** A tube of bamboo on a post: open at one end, cut slantwise so that it catches what falls there, and closed by a joint behind the middle. Its tail is the heavier. The open end is to the right when `side` is 1. */
enum { CUP_LOW = 1 }; // it hangs a little below its middle, which is what makes it go over all at once
EXPORT int place_tipper(float x, float y, float foot, int side) {
    static Lump k; memset(&k, 0, sizeof k);
    ALL { const int e = side > 0 ? u - LN / 2 : LN / 2 - 1 - u; const float z = v + .5f - LN / 2; if (fabsf(z) > CUP_HALF + CUP_WALL || e < -CUP_TAIL || e >= CUP_LONG) continue; if (e >= 0 && (fabsf(z) < CUP_HALF || (z < 0 && e >= CUP_LONG - CUP_CUT - (v & 1)))) continue; k.px[v][u] = 1; }
    const int grp = next_group++, post = post_add(x, y - 1, foot, 3, 1, grp), i = part_add(x - CUP_LOW * .324f * side, y - CUP_LOW * .946f, -.33f * side, &k, grp); if (post < 0 || i < 0) return -1;
    // The fork it hangs in lets it go so far. The stone under its tail stops it before that.
    b[i].cane = 1; b[i].cup = side > 0 ? 1 : 2; pin_add(post, i, x, y, side > 0 ? -.75f : -.5f, side > 0 ? .5f : .75f, 3); solids_raster(); return i;
}
/** A bamboo pipe that stands in the ground, with a spout near its top. Spring k comes up through it, and out where it stood if it's pulled away. */
EXPORT int place_pipe(float x, float foot, int side, int spring) {
    static Lump k; memset(&k, 0, sizeof k); ALL { const int e = side > 0 ? u : LN - 1 - u; k.px[v][u] = (e >= 1 && e < 5) || (e >= 5 && e < 20 && v >= 4 + (e - 5) / 6 && v < 7 + (e - 5) / 6); }
    const int i = part_add(x + side * (LN / 2 - 3), foot - LN / 2, 0, &k, next_group++); if (i < 0) return -1; b[i].cane = 1; b[i].grown = 1; b[i].rooted = 1; body_reweigh(i); limb_root(i, x, foot - 2, 1.1f, 1); pipe_set(spring, i, (20.6f - LN / 2) * side, 8.6f - LN / 2, x, foot); solids_raster(); return i;
}
/** Whether something stands where it was put. */
int body_stands(int i) { for (int k = 0; k < link_top; k++) if (links[k].used && links[k].kind == L_GROUND && links[k].c == i) return 1; return 0; }

EXPORT int link_count(int kind) { int n = 0; for (int k = 0; k < link_top; k++) n += links[k].used && links[k].kind == kind; return n; }
/** Worst strain on any joint, 0 to 1 and over. */
EXPORT float worst_strain(void) { float w = 0; for (int k = 0; k < link_top; k++) if (links[k].used) { float f = b2Length(b2Joint_GetConstraintForce(links[k].id)) / links[k].force, t = fabsf(b2Joint_GetConstraintTorque(links[k].id)) / links[k].torque; if (f > w) w = f; if (t > w) w = t; } return w; }
float body_damage(int i) { float m = 0; for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == i || links[k].c == i) && links[k].damage > m) m = links[k].damage; return m; }
