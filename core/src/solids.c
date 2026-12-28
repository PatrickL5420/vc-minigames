// Solids: Box2D bodies. Wood is made of short pieces joined by springy welds, so it bends and
// can snap. Wood you put down sticks to the ground or wood it settles on, as one object.
#include "silt.h"
Body b[MAX_BODIES];
int body_top;
uint16_t body_at[CELLS];
int grabbed = -1;
// What the hand has: a joint to something fixed, or where each piece of a loose thing was when taken.
static b2JointId hold;
static int holding;
static struct { int on; float hx, hy, x0[MAX_BODIES], y0[MAX_BODIES], dx0[MAX_BODIES], dy0[MAX_BODIES], a0[MAX_BODIES]; } lift;

static b2WorldId world;
static int alive;
static b2BodyId anchor_body; // the fixed frame that ground anchors and the hand hold on to
static int next_group = 1;

typedef struct { b2JointId id; int a, c; float force, torque, damage; float ax, ay; uint8_t used, kind; } Link;
enum { L_GRAIN, L_WOOD, L_GROUND }; // inside a log; wood to wood; wood to ground
static Link links[MAX_JOINTS];
static int link_top;

/* The ground, as Box2D sees it: rebuilt in 16 px blocks where it changed near a solid. */
enum { BL = 16, BW = W / BL, BH = (H + BL - 1) / BL };
static b2BodyId block[BW * BH];
static uint8_t block_made[BW * BH], block_dirty[BW * BH];
static inline void mark(int x, int y) { if (in_world(x, y)) block_dirty[(y / BL) * BW + x / BL] = 1; }
void ground_changed(int x, int y) { mark(x, y); }

static void ensure(void) {
    if (alive) return;
    b2WorldDef wd = b2DefaultWorldDef();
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
    alive = 0; body_top = 0; link_top = 0; grabbed = -1; holding = 0; lift.on = 0; next_group = 1; damp_clear();
    memset(b, 0, sizeof b); memset(links, 0, sizeof links); memset(block_made, 0, sizeof block_made); memset(body_at, 0, sizeof body_at);
    ensure();
}

static void build_block(int k) {
    if (block_made[k]) { b2DestroyBody(block[k]); block_made[k] = 0; }
    block_dirty[k] = 0;
    uint8_t s[BL][BL]; int any = 0, X = (k % BW) * BL, Y = (k / BW) * BL;
    for (int y = 0; y < BL; y++) for (int x = 0; x < BL; x++) { int in = in_world(X + x, Y + y); s[y][x] = in && (rock[(Y + y) * W + X + x] || (resting[(Y + y) * W + X + x] && !on_solid[(Y + y) * W + X + x])); any |= s[y][x]; }
    if (!any) return;
    b2BodyDef bd = b2DefaultBodyDef(); block[k] = b2CreateBody(world, &bd); block_made[k] = 1;
    b2ShapeDef sd = b2DefaultShapeDef(); sd.material.friction = .7f;
    // Fewest boxes: grow each one right, then down.
    for (int y = 0; y < BL; y++) for (int x = 0; x < BL; x++) if (s[y][x]) {
        int w = 1, h = 1;
        while (x + w < BL && s[y][x + w]) w++;
        for (; y + h < BL; h++) { int ok = 1; for (int i = 0; i < w; i++) if (!s[y + h][x + i]) { ok = 0; break; } if (!ok) break; }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) s[y + j][x + i] = 0;
        b2Polygon p = b2MakeOffsetBox(w * .5f * M_PER_PX, h * .5f * M_PER_PX, (b2Vec2){ (X + x + w * .5f) * M_PER_PX, (Y + y + h * .5f) * M_PER_PX }, b2Rot_identity);
        b2CreatePolygonShape(block[k], &sd, &p);
    }
}

int body_add(float x, float y, float angle, float hw, float hh, int m, int group) {
    ensure();
    int i = 0;
    while (i < MAX_BODIES && b[i].used) i++;
    if (i == MAX_BODIES) return -1;
    if (i >= body_top) body_top = i + 1;
    Body* o = &b[i]; memset(o, 0, sizeof *o);
    b2BodyDef bd = b2DefaultBodyDef(); bd.type = b2_dynamicBody; bd.position = (b2Vec2){ x * M_PER_PX, y * M_PER_PX }; bd.rotation = b2MakeRot(angle); bd.angularDamping = .3f; bd.linearDamping = .05f; bd.sleepThreshold = .12f;
    o->id = b2CreateBody(world, &bd);
    b2ShapeDef sd = b2DefaultShapeDef(); sd.density = mat[m][P_DENSITY]; sd.material.friction = mat[m][P_FRICTION]; sd.material.restitution = .05f;
    // Pieces of the same log overlap at their joints, so they don't collide with each other.
    if (group) sd.filter.groupIndex = -group;
    float r = mat[m][P_BEND_HZ] > 0 ? 0 : .8f * M_PER_PX;
    b2Polygon p = r > 0 ? b2MakeRoundedBox(hw * M_PER_PX - r, hh * M_PER_PX - r, r) : b2MakeBox(hw * M_PER_PX, hh * M_PER_PX);
    o->shape = b2CreatePolygonShape(o->id, &sd, &p);
    b2Body_SetUserData(o->id, (void*)(intptr_t)(i + 1));
    o->hw = hw; o->hh = hh; o->mat = m; o->group = group; o->used = 1; o->shrink = 1; o->seed = rnd() & 255; o->awake = 1;
    o->x = x; o->y = y; o->c = cosf(angle); o->s = sinf(angle);
    poured[m]++;
    return i;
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
    links[k] = (Link){ .id = b2CreateWeldJoint(world, &wd), .a = a, .c = c, .force = 1100 * strength, .torque = 520 * strength, .ax = px, .ay = py, .used = 1, .kind = kind };
    return k;
}
static void link_break(int k) {
    if (!links[k].used) return;
    links[k].used = 0;
    if (b2Joint_IsValid(links[k].id)) b2DestroyJoint(links[k].id);
}

int log_add(float x, float y, float angle, float len, int m) {
    int n = (int)(len / 11 + .5f); if (n < 1) n = 1;
    float seg = len / n, c = cosf(angle), s = sinf(angle); int prev = -1, mid = -1, grp = next_group++;
    for (int i = 0; i < n; i++) {
        float t = (i - (n - 1) * .5f) * seg;
        int k = body_add(x + c * t, y + s * t, angle, seg * .5f, 3, m, grp);
        if (k < 0) break;
        if (prev >= 0) link_add(prev, k, x + c * (t - seg * .5f), y + s * (t - seg * .5f), L_GRAIN, mat[m][P_BEND_HZ], mat[m][P_STRENGTH]);
        if (i == n / 2) mid = k;
        prev = k;
    }
    return mid;
}

void body_remove(int i) {
    if (!b[i].used) return;
    if (grabbed == i) body_release();
    for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == i || links[k].c == i)) link_break(k);
    b2DestroyBody(b[i].id); removed[b[i].mat]++; b[i].used = 0;
}

int body_push_out(int i, float* x, float* y, float r, float* nx, float* ny) {
    const Body* o = &b[i];
    float dx = *x - o->x, dy = *y - o->y, lx = dx * o->c + dy * o->s, ly = -dx * o->s + dy * o->c;
    float ex = o->hw + r - fabsf(lx), ey = o->hh + r - fabsf(ly);
    if (ex <= 0 || ey <= 0) return 0;
    float ax = 0, ay = 0;
    // Inside a log, the end that joins the next piece isn't a way out.
    if (ey <= ex || (o->group && ey < o->hh + r)) { ay = ly < 0 ? -1 : 1; ly += ay * ey; } else { ax = lx < 0 ? -1 : 1; lx += ax * ex; }
    *nx = ax * o->c - ay * o->s; *ny = ax * o->s + ay * o->c;
    *x = o->x + lx * o->c - ly * o->s; *y = o->y + lx * o->s + ly * o->c;
    return 1;
}

void body_impulse(int i, float x, float y, float jx, float jy) {
    Body* o = &b[i]; const float k = MASS_SCALE * M_PER_PX;
    jx *= k; jy *= k;
    o->jx += jx; o->jy += jy; o->jt += ((x - o->x) * jy - (y - o->y) * jx) * M_PER_PX;
}

/** Where to draw each piece. Pieces of a log are drawn in one straight line, on whole pixels when
 * it's level or upright, unless it's really bent; otherwise each would step across the pixel
 * grid at its own moment and the log would ripple as it moves. */
static int carried_pose(int i);
static float follow(float shown, float real, float slack) { return real > shown + slack ? real - slack : real < shown - slack ? real + slack : shown; }
static void line_up(void) {
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body *o = &b[i], *p = i && b[i - 1].used && o->group && b[i - 1].group == o->group ? &b[i - 1] : 0;
        // Something that sways by less than half a pixel would flicker between two pixels.
        float a = atan2f(o->s, o->c);
        if (!o->shown) { o->shown = 1; o->sx = o->x; o->sy = o->y; o->sa = a; }
        float turn = remainderf(a - o->sa, 2 * B2_PI);
        o->sx = follow(o->sx, o->x, .3f); o->sy = follow(o->sy, o->y, .3f); o->sa = remainderf(o->sa + follow(0, turn, .025f), 2 * B2_PI);
        if (o->held && carried_pose(i)) continue;
        if (p) {
            float along = p->hw + o->hw, x = p->dx + p->dc * along, y = p->dy + p->ds * along, off = o->lined ? 1.7f : 1.2f;
            o->lined = fabsf(x - o->x) < off && fabsf(y - o->y) < off && fabsf(p->dc * o->s - p->ds * o->c) < off * .045f;
            if (o->lined) { o->dx = x; o->dy = y; o->dc = p->dc; o->ds = p->ds; continue; }
        }
        o->dx = o->sx; o->dy = o->sy; o->dc = cosf(o->sa); o->ds = sinf(o->sa);
        o->level = o->group && fminf(fabsf(o->dc), fabsf(o->ds)) < (o->level ? .055f : .035f);
        if (!o->level) continue;
        o->dc = roundf(o->dc); o->ds = roundf(o->ds);
        // Whole pixels: an edge on a grid line both ways.
        float ex = fabsf(o->dc) * o->hw + fabsf(o->ds) * o->hh, ey = fabsf(o->ds) * o->hw + fabsf(o->dc) * o->hh;
        o->dx = roundf(o->dx - ex) + ex; o->dy = roundf(o->dy - ey) + ey;
    }
}

static int touched[CELLS], ntouched;
void solids_raster(void) {
    static int was[CELLS]; int nwas = ntouched;
    memcpy(was, touched, sizeof(int) * ntouched);
    for (int k = 0; k < ntouched; k++) body_at[touched[k]] = 0;
    ntouched = 0;
    line_up();
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        float ex = fabsf(o->dc) * o->hw + fabsf(o->ds) * o->hh, ey = fabsf(o->ds) * o->hw + fabsf(o->dc) * o->hh;
        int x0 = clampi(o->dx - ex, 0, W - 1), x1 = clampi(o->dx + ex, 0, W - 1), y0 = clampi(o->dy - ey, 0, H - 1), y1 = clampi(o->dy + ey, 0, H - 1);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float dx = x + .5f - o->dx, dy = y + .5f - o->dy;
            if (fabsf(dx * o->dc + dy * o->ds) > o->hw + .01f || fabsf(-dx * o->ds + dy * o->dc) > o->hh) continue;
            int c = y * W + x;
            if (rock[c]) continue;
            if (g_head[c] >= 0) { // lining up is only for looks: it doesn't push the ground about
                float ax = x + .5f - o->x, ay = y + .5f - o->y;
                if (fabsf(ax * o->c + ay * o->s) > o->hw || fabsf(-ax * o->s + ay * o->c) > o->hh) continue;
            }
            if (!body_at[c]) touched[ntouched++] = c;
            body_at[c] = i + 1;
        }
    }
    // Where a solid has left, grains may fall in; where it has arrived, they make way.
    for (int k = 0; k < nwas; k++) if (!body_at[was[k]]) grains_cell_freed(was[k], 0);
    for (int k = 0; k < ntouched; k++) {
        int c = touched[k], i = g_head[c]; if (i < 0) continue;
        int q = body_at[c] - 1; float x = g.x[i], y = g.y[i], nx = 0, ny = -1, u, v;
        body_push_out(q, &x, &y, .5f, &nx, &ny); body_vel(&b[q], g.x[i], g.y[i], &u, &v);
        int n = grain_shove(i, nx, ny, u, v);
        if (!n) n = grain_shove(i, 0, -1, u, v);
        if (!n) n = grain_shove(i, ny, -nx, u, v);
        if (!n) n = grain_shove(i, -ny, nx, u, v);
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
        for (int k = y - 1; k >= 0 && y - k < 70 && g_head[k * W + x] >= 0; k--) m += mat[g.mat[g_head[k * W + x]]][P_DENSITY];
        if (m > 0) { body_impulse(i, x + .5f, y, 0, m * GRAVITY * DT); total += m; }
        break;
    }
    if (fabsf(total - o->load) > 6 + o->load * .03f) { o->load = total; if (!o->awake) { b2Body_SetAwake(o->id, true); o->awake = 1; } }
}

int body_pick(float x, float y, float reach) {
    int best = -1; float bd = reach;
    for (int i = 0; i < body_top; i++) if (b[i].used && !b[i].removing) {
        float dx = x - b[i].x, dy = y - b[i].y, lx = fabsf(dx * b[i].c + dy * b[i].s) - b[i].hw, ly = fabsf(-dx * b[i].s + dy * b[i].c) - b[i].hh;
        float e = lx > ly ? lx : ly;
        if (e < bd) { bd = e; best = i; }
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
    // Nothing sticks while it's in your hand.
    int fixed, parts = find_joined(i, &fixed);
    for (int k = 0; k < parts; k++) { b[joined[k]].sticky = 0; b[joined[k]].held = 1; }
    grabbed = i; holding = 1;
    b2Body_SetAwake(b[i].id, true);
    if (fixed) {
        b2MotorJointDef md = b2DefaultMotorJointDef();
        b2Vec2 p = { x * M_PER_PX, y * M_PER_PX };
        md.base.bodyIdA = anchor_body; md.base.bodyIdB = b[i].id;
        md.base.localFrameA.p = p; md.base.localFrameB.p = b2Body_GetLocalPoint(b[i].id, p);
        md.linearHertz = 12; md.linearDampingRatio = 1; md.maxSpringForce = 1500;
        md.maxVelocityForce = 0; md.maxVelocityTorque = 2;
        md.base.collideConnected = true;
        hold = b2CreateMotorJoint(world, &md);
        return;
    }
    lift.on = 1; lift.hx = x; lift.hy = y;
    for (int q = 0; q < parts; q++) {
        int k = joined[q]; Body* o = &b[k];
        lift.x0[k] = o->x; lift.y0[k] = o->y; lift.dx0[k] = o->dx; lift.dy0[k] = o->dy;
        lift.a0[k] = b2Rot_GetAngle(b2Body_GetRotation(o->id));
        b2Body_SetGravityScale(o->id, 0);
    }
}
/** What you carry is drawn exactly as it was when you took it, moved by whole pixels. */
static int carried_pose(int i) {
    if (!lift.on) return 0;
    Body* o = &b[i]; const Body* r = &b[grabbed];
    float mx = roundf(r->x - lift.x0[grabbed]), my = roundf(r->y - lift.y0[grabbed]);
    if (fabsf(lift.x0[i] + mx - o->x) > 2.5f || fabsf(lift.y0[i] + my - o->y) > 2.5f) return 0; // pushed out of place
    o->dx = lift.dx0[i] + mx; o->dy = lift.dy0[i] + my; return 1;
}
static void carry(float x, float y) {
    // How far it has come, how fast it's going, and how fast it should.
    const Body* g0 = &b[grabbed]; int n = 0; float u = 0, v = 0;
    float gone_x = g0->x - lift.x0[grabbed], gone_y = g0->y - lift.y0[grabbed];
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) { b2Vec2 q = b2Body_GetLinearVelocity(b[k].id); u += q.x / M_PER_PX; v += q.y / M_PER_PX; n++; }
    u /= n; v /= n;
    float wu = (x - lift.hx - gone_x) * .6f / DT, wv = (y - lift.hy - gone_y) * .6f / DT, l = sqrtf(wu * wu + wv * wv);
    if (l > 480) { wu *= 480 / l; wv *= 480 / l; l = 480; }
    // It takes a moment to get going, and leans on things rather than ramming them.
    float du = wu - u, dv = wv - v, m = sqrtf(du * du + dv * dv);
    if (m > 80 && l > sqrtf(u * u + v * v)) { wu = u + du * 80 / m; wv = v + dv * 80 / m; }
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) {
        // Each piece also returns to its own place in the whole.
        float ex = lift.x0[k] + gone_x - b[k].x, ey = lift.y0[k] + gone_y - b[k].y, turn = lift.a0[k] - b2Rot_GetAngle(b2Body_GetRotation(b[k].id));
        turn = remainderf(turn, 2 * B2_PI);
        b2Body_SetLinearVelocity(b[k].id, (b2Vec2){ (wu + clampf(ex * .5f / DT, -120, 120)) * M_PER_PX, (wv + clampf(ey * .5f / DT, -120, 120)) * M_PER_PX });
        b2Body_SetAngularVelocity(b[k].id, clampf(turn * .6f / DT, -6, 6));
        b2Body_SetAwake(b[k].id, true);
    }
}
void body_drag(float x, float y) {
    if (!holding) return;
    if (lift.on) { carry(x, y); return; }
    if (!b2Joint_IsValid(hold)) { holding = 0; grabbed = -1; return; }
    b2Transform t = b2Joint_GetLocalFrameA(hold); t.p = (b2Vec2){ x * M_PER_PX, y * M_PER_PX };
    b2Joint_SetLocalFrameA(hold, t);
    b2Body_SetAwake(b[grabbed].id, true);
}
void body_release(void) {
    if (holding && !lift.on && b2Joint_IsValid(hold)) b2DestroyJoint(hold);
    if (grabbed >= 0 && b[grabbed].used) {
        // Everything joined to what you put down can stick to what it lands on.
        int fixed, parts = find_joined(grabbed, &fixed);
        for (int k = 0; k < parts; k++) { b[joined[k]].sticky = 12; b[joined[k]].slow = 0; }
    }
    for (int k = 0; k < body_top; k++) if (b[k].used && b[k].held) { b[k].held = 0; b2Body_SetGravityScale(b[k].id, 1); }
    holding = 0; grabbed = -1; lift.on = 0;
}

static int linked(int a, int c) { for (int k = 0; k < link_top; k++) if (links[k].used && ((links[k].a == a && links[k].c == c) || (links[k].a == c && links[k].c == a))) return 1; return 0; }

/** How many pixels of ground, settled or loose, are around a point. */
static int ground_near(float x, float y, int r) { int n = 0; for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { int cx = (int)x + i, cy = (int)y + j; n += !in_world(cx, cy) || rock[cy * W + cx] || g_head[cy * W + cx] >= 0; } return n; }

static void stick(int i) {
    Body* o = &b[i];
    float sp = fabsf(o->vx) + fabsf(o->vy);
    if (sp < 22 && fabsf(o->w) < 1.1f) o->slow++; else o->slow = 0;
    o->sticky -= DT;
    int did = 0;
    if (sp < 60 && fabsf(o->w) < 3 && !linked(-1, i)) {
        // Sand and soil grip an end that has sunk in: look just past its lowest corner.
        float lx = o->s > 0 ? o->hw : -o->hw, ly = o->c > 0 ? o->hh : -o->hh, px = o->x + lx * o->c - ly * o->s, py = o->y + lx * o->s + ly * o->c;
        if (ground_near(px, py + 1, 2) >= 9 && g_head[clampi((int)py, 0, H - 1) * W + clampi((int)px, 0, W - 1)] >= 0) { link_add(-1, i, px, py, L_GROUND, 0, .8f); did = 1; }
    }
    if (o->slow < 6 && !did) return;
    b2ContactData cd[12]; int n = b2Body_GetContactData(o->id, cd, 12);
    for (int q = 0; q < n; q++) {
        if (!cd[q].manifold.pointCount) continue;
        b2BodyId A = b2Shape_GetBody(cd[q].shapeIdA), C = b2Shape_GetBody(cd[q].shapeIdB), other = B2_ID_EQUALS(A, o->id) ? C : A;
        int j = (int)(intptr_t)b2Body_GetUserData(other) - 1; float px = 0, py = 0; int pc = 0;
        for (int z = 0; z < cd[q].manifold.pointCount; z++) if (cd[q].manifold.points[z].separation < .06f) {
            b2Vec2 r = cd[q].manifold.points[z].anchorA, c0 = b2Body_GetWorldCenter(A); px += (c0.x + r.x) / M_PER_PX; py += (c0.y + r.y) / M_PER_PX; pc++;
        }
        if (!pc) continue;
        px /= pc; py /= pc;
        if (j < 0) { if (!linked(-1, i)) { link_add(-1, i, px, py, L_GROUND, 0, 1.1f); did = 1; } }
        else if (b[j].group && b[j].group != o->group && !b[j].held && !linked(i, j)) { link_add(i, j, px, py, L_WOOD, 0, 1.f); did = 1; }
    }
    // Once part of it holds, the rest has a moment longer to join what it touches.
    if (did) { int fixed, parts = find_joined(i, &fixed); for (int k = 0; k < parts; k++) if (b[joined[k]].sticky > 1) b[joined[k]].sticky = 1; }
}

static void water_on(int i) {
    // Friction from water moving past, on each side. (Lift comes from the water's own pressure,
    // in liquid.c.)
    Body* o = &b[i]; int n = (int)(o->hw / 3) + 1; float step = 2 * o->hw / n, area = step * 2 * o->hh, off = o->hh + 1.2f;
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

void solids_step(void) {
    ensure();
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        o->awake = b2Body_IsAwake(o->id);
        float before = fabsf(o->jx) + fabsf(o->jy), mass = b2Body_GetMass(o->id);
        int wasload = before > 0;
        water_on(i);
        grains_on(i);
        if (!o->awake && wasload && before > mass * 2.f) o->awake = 1;
        if (o->jx != 0 || o->jy != 0) {
            // Loose grains can't throw a solid faster than they hit it.
            float cap = mass * 30.f, m = sqrtf(o->jx * o->jx + o->jy * o->jy), k = m > cap ? cap / m : 1;
            int wake = o->awake || fabsf(o->jx) + fabsf(o->jy + mass * GRAVITY * M_PER_PX * DT * 0) > mass * .6f;
            b2Body_ApplyLinearImpulseToCenter(o->id, (b2Vec2){ o->jx * k, o->jy * k }, wake);
            b2Body_ApplyAngularImpulse(o->id, o->jt * k, wake);
        }
        o->jx = o->jy = o->jt = 0;
        if (o->removing) {
            o->shrink -= .05f; b2Body_SetAwake(o->id, true);
            if (o->shrink <= .1f) { body_remove(i); continue; }
        }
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
        float f = b2Length(b2Joint_GetConstraintForce(l->id)) / l->force, t = fabsf(b2Joint_GetConstraintTorque(l->id)) / l->torque, s = f > t ? f : t;
        if (s > 1) l->damage += (s - 1 > 2 ? 2 : s - 1) * DT * 9 + DT; else if (l->damage > 0) l->damage -= DT * .5f;
        if (l->damage > 1 && !(lift.on && b[l->c].held)) { link_break(k); b2Body_SetAwake(b[l->c].id, true); }
    }
    for (int i = 0; i < body_top; i++) if (b[i].used) {
        Body* o = &b[i];
        b2Vec2 p = b2Body_GetPosition(o->id), v = b2Body_GetLinearVelocity(o->id); b2Rot q = b2Body_GetRotation(o->id);
        o->x = p.x / M_PER_PX; o->y = p.y / M_PER_PX; o->c = q.c; o->s = q.s; o->vx = v.x / M_PER_PX; o->vy = v.y / M_PER_PX; o->w = b2Body_GetAngularVelocity(o->id);
        if (o->sticky > 0 && mat[o->mat][P_BEND_HZ] > 0) stick(i);
    }
    solids_raster();
}

EXPORT int link_count(int kind) { int n = 0; for (int k = 0; k < link_top; k++) n += links[k].used && links[k].kind == kind; return n; }
/** Worst strain on any joint, 0 to 1 and over. */
EXPORT float worst_strain(void) { float w = 0; for (int k = 0; k < link_top; k++) if (links[k].used) { float f = b2Length(b2Joint_GetConstraintForce(links[k].id)) / links[k].force, t = fabsf(b2Joint_GetConstraintTorque(links[k].id)) / links[k].torque; if (f > w) w = f; if (t > w) w = t; } return w; }
float body_damage(int i) { float m = 0; for (int k = 0; k < link_top; k++) if (links[k].used && (links[k].a == i || links[k].c == i) && links[k].damage > m) m = links[k].damage; return m; }
