/*
 * Game simulation and world rendering: port of runny_game.dart, player.dart,
 * ground_manager.dart, obstacles.dart, collectibles.dart and parallax_bg.dart.
 *
 * All objects live in fixed-size pools; nothing is allocated while playing.
 * When a pool is full a spawn is dropped instead of overflowing anything.
 */
#include "runny.h"
#include <math.h>

GameView g_view;

/* ---------------------------------------------------------------- rng */

static uint64_t s_rng = 0x2545F4914F6CDD1Dull;

static uint64_t rng_next(void)
{
    s_rng ^= s_rng >> 12;
    s_rng ^= s_rng << 25;
    s_rng ^= s_rng >> 27;
    return s_rng * 0x2545F4914F6CDD1Dull;
}
static float rng_f(void) { return (float)(rng_next() >> 40) / 16777216.0f; }
static int rng_int(int n) { return n > 0 ? (int)(rng_next() % (uint64_t)n) : 0; }

/* ---------------------------------------------------------------- types */

typedef enum {
    E_COIN, E_POWERUP, E_SPIKE, E_ROBOT, E_DRONE, E_CHARGER, E_SPRING, E_PLATFORM, E_BRIDGE
} EType;

typedef enum { PU_SHIELD, PU_MAGNET, PU_DASH, PU_COUNT } PowerKind;

typedef struct {
    EType type;
    bool alive;
    float x, y, w, h;
    float hx, hy, hw, hh;     /* hitbox relative to x,y; hw == 0 -> no collisions */
    float base_y, anim, bob, timer, fall_v;
    int frame, kind;
    bool done;                /* collected / defeated */
    bool grazed;
    bool extended, triggered, fallen; /* spring / bridge */
    bool overlapping;         /* for collision-start edge detection */
} Entity;

typedef struct { float x, y, vx, vy, size, gravity, elapsed, life; u32 color; } Particle;
typedef struct { float x, y, elapsed; u32 color; char text[28]; bool alive; } FloatText;
typedef struct { float x, w; } Segment;
typedef struct { float x, y, life; int frame; bool grounded; } Afterimage;
typedef struct { float x, y, w, h; } Scenery;
typedef struct { float x, y, speed, size; } Snowflake;

#define MAX_ENTITIES 192
#define MAX_PARTICLES 512
#define MAX_TEXTS 48
#define MAX_SEGMENTS 64
#define MAX_AFTER 16
#define MAX_SCENERY 16

typedef enum {
    CH_COIN_WAVE, CH_RIVER_ARC, CH_SPIKE_HURDLE, CH_ROBOT_BOUNCE, CH_DOUBLE_SPIKES,
    CH_RIVER_THEN_BOT, CH_TWIN_RIVERS, CH_GAUNTLET, CH_SPRING_SKY_TRAIL, CH_DRONE_PATROL,
    CH_ELEVATED_PLATFORM, CH_SPIKE_DRONE_COMBO, CH_CRUMBLING_RIVER, CH_CHARGER_AMBUSH, CH_COUNT
} ChunkType;

typedef struct {
    float x, y, vy;
    bool grounded, has_double, has_shield, slamming;
    int air_chain;
    float magnet, dash, invuln, coyote, jump_buffer, anim, trail;
    int frame;
    float sx, sy;
    Afterimage after[MAX_AFTER];
} Player;

static struct {
    Entity ent[MAX_ENTITIES];
    int ent_count;
    Particle part[MAX_PARTICLES];
    int part_count;
    FloatText text[MAX_TEXTS];
    Segment seg[MAX_SEGMENTS];
    int seg_count;
    Player pl;
    Scenery clouds[MAX_SCENERY], mountains[MAX_SCENERY], palms[MAX_SCENERY];
    int n_clouds, n_mountains, n_palms;
    Snowflake snow[32];
    bool snow_init;
    float speed_line_offset;

    int last_chunk;
    int chunk_count;
    float distance_score;
    float shake_time, shake_intensity, hit_stop, combo_timer, fever_timer, banner_timer;
    int combo_hits;
    SkyPhase last_sky;
} G;

#define PLAYER_W 32.0f
#define PLAYER_H 32.0f
#define GRAVITY 1180.0f
#define JUMP_V (-410.0f)
#define DOUBLE_JUMP_V (-365.0f)
#define BOUNCE_V (-355.0f)
#define SPRING_V (-530.0f)
#define SLAM_V 560.0f
#define TILE_W 32.0f
#define TILE_H 54.0f
#define RIVER_TOP 12.0f
#define RIVER_H 42.0f

static void trigger_game_over(void);
static void sync_powerup_hud(void);

/* ---------------------------------------------------------------- spawning helpers */

static Entity *spawn(EType t, float x, float y, float w, float h, float hx, float hy, float hw, float hh)
{
    if (G.ent_count >= MAX_ENTITIES) return NULL;
    Entity *e = &G.ent[G.ent_count++];
    memset(e, 0, sizeof *e);
    e->type = t;
    e->alive = true;
    e->x = x; e->y = y; e->w = w; e->h = h;
    e->hx = hx; e->hy = hy; e->hw = hw; e->hh = hh;
    e->base_y = y;
    return e;
}

static void spawn_coin(float x, float y) { spawn(E_COIN, x, y, 20, 20, 2, 2, 16, 16); }
static void spawn_spike(float x, float y) { spawn(E_SPIKE, x, y, 32, 24, 6, 6, 20, 18); }
static void spawn_robot(float x, float y) { spawn(E_ROBOT, x, y, 32, 32, 4, 4, 24, 26); }
static void spawn_drone(float x, float y) { spawn(E_DRONE, x, y, 32, 24, 4, 4, 24, 18); }
static void spawn_charger(float x, float y) { spawn(E_CHARGER, x, y, 32, 22, 4, 2, 24, 18); }
static void spawn_spring(float x, float y) { spawn(E_SPRING, x, y, 32, 24, 4, 8, 24, 16); }
static void spawn_platform(float x, float y, float w) { spawn(E_PLATFORM, x, y, w, 14, 0, 0, 0, 0); }
static void spawn_bridge(float x, float y, float w)
{
    Entity *e = spawn(E_BRIDGE, x, y, w, 10, 0, 0, 0, 0);
    if (e) e->timer = 0.35f;
}
static void spawn_powerup(int kind, float x, float y)
{
    Entity *e = spawn(E_POWERUP, x, y, 22, 22, 2, 2, 18, 18);
    if (e) e->kind = kind;
}

static void burst(float ox, float oy, const u32 *colors, int ncolors, int count, float gravity,
                  float life, float speed, float size)
{
    if (ncolors <= 0) return;
    for (int i = 0; i < count; i++) {
        if (G.part_count >= MAX_PARTICLES) return;
        float angle = (6.2831853f * (float)i) / (float)count + (rng_f() - 0.5f) * 0.4f;
        float mag = speed * (0.6f + rng_f() * 0.6f);
        Particle *p = &G.part[G.part_count++];
        p->x = ox; p->y = oy;
        p->vx = cosf(angle) * mag;
        p->vy = sinf(angle) * mag - 40.0f;
        p->color = colors[i % ncolors];
        p->size = size;
        p->gravity = gravity;
        p->elapsed = 0;
        p->life = life;
    }
}

static void float_text(float x, float y, u32 color, const char *text)
{
    for (int i = 0; i < MAX_TEXTS; i++) {
        FloatText *t = &G.text[i];
        if (t->alive) continue;
        t->alive = true;
        t->x = x; t->y = y; t->elapsed = 0; t->color = color;
        snprintf(t->text, sizeof t->text, "%s", text);
        return;
    }
}

static void show_banner(const char *text)
{
    snprintf(g_view.banner, sizeof g_view.banner, "%s", text);
    G.banner_timer = 2.0f;
}

static void trigger_shake(float duration, float intensity)
{
    G.shake_time = duration;
    G.shake_intensity = intensity;
}

/* ---------------------------------------------------------------- ground manager */

static float rightmost_edge(void)
{
    if (G.seg_count == 0) return 0;
    return G.seg[G.seg_count - 1].x + G.seg[G.seg_count - 1].w;
}

static float append_ground(float start, float width)
{
    if (G.seg_count > 0) {
        Segment *last = &G.seg[G.seg_count - 1];
        if (fabsf(last->x + last->w - start) < 0.5f) {
            last->w += width;
            return start + width;
        }
    }
    if (G.seg_count < MAX_SEGMENTS) G.seg[G.seg_count++] = (Segment){start, width};
    return start + width;
}

static bool is_ground_at(float x)
{
    for (int i = 0; i < G.seg_count; i++)
        if (x >= G.seg[i].x && x <= G.seg[i].x + G.seg[i].w) return true;
    return false;
}

static void ground_reset(void)
{
    G.seg_count = 0;
    G.last_chunk = -1;
    G.chunk_count = 0;
    float initial = maxf(TILE_W * 18, g_view.world_w + TILE_W * 2);
    G.seg[G.seg_count++] = (Segment){0, initial};
}

static void coin_arc(float cx, float peak_y, int count, float spread)
{
    float start = cx - ((float)(count - 1) * spread) / 2.0f;
    float half = maxf(1.0f, (float)(count - 1) / 2.0f);
    for (int i = 0; i < count; i++) {
        float norm = ((float)i - (float)(count - 1) / 2.0f) / half;
        spawn_coin(start + (float)i * spread, peak_y + norm * norm * 16.0f);
    }
}

static int pick_chunk(void)
{
    int pool[CH_COUNT], n = 0;
    if (G.chunk_count < 2) {
        static const int early[] = {CH_COIN_WAVE, CH_RIVER_ARC, CH_SPIKE_HURDLE, CH_ROBOT_BOUNCE, CH_SPRING_SKY_TRAIL};
        for (size_t i = 0; i < COUNT_OF(early); i++) pool[n++] = early[i];
    } else {
        int upto = (g_view.run_time < 25) ? CH_DRONE_PATROL : (g_view.run_time < 50) ? CH_SPIKE_DRONE_COMBO : CH_COUNT - 1;
        for (int c = 0; c <= upto; c++) pool[n++] = c;
    }
    /* remove the previous chunk type */
    int m = 0;
    for (int i = 0; i < n; i++) if (pool[i] != G.last_chunk) pool[m++] = pool[i];
    if (m == 0) { pool[0] = CH_COIN_WAVE; m = 1; }
    int chosen = pool[rng_int(m)];
    G.last_chunk = chosen;
    G.chunk_count++;
    return chosen;
}

static void spawn_next_chunk(void)
{
    int chunk = pick_chunk();
    float ss = clampf(g_view.scroll_speed / BASE_SPEED, 1.0f, 1.9f);
    float cur = rightmost_edge();
    float chunk_start = cur;
    const float gy = GROUND_Y;

    switch (chunk) {
    case CH_COIN_WAVE:
        append_ground(cur, TILE_W * 10);
        for (int i = 0; i < 6; i++)
            spawn_coin(cur + 44 + (float)i * 38, gy - 40 - sinf((float)i * 0.9f) * 14);
        break;
    case CH_RIVER_ARC: {
        cur = append_ground(cur, TILE_W * 3);
        float rw = roundf(76 * ss);
        coin_arc(cur + rw * 0.5f, gy - 62, 5, 24);
        cur += rw;
        append_ground(cur, TILE_W * 4);
    } break;
    case CH_SPIKE_HURDLE: {
        float entry = TILE_W * 4 * ss, exitw = TILE_W * 4, sx = cur + entry;
        append_ground(cur, entry + 32 + exitw);
        spawn_spike(sx, gy - 24);
        coin_arc(sx + 16, gy - 72, 3, 26);
    } break;
    case CH_ROBOT_BOUNCE: {
        float entry = TILE_W * 4.5f * ss, exitw = TILE_W * 4.5f, bx = cur + entry;
        append_ground(cur, entry + 32 + exitw);
        spawn_robot(bx, gy - 32);
        coin_arc(bx - 10, gy - 84, 3, 26);
    } break;
    case CH_DOUBLE_SPIKES: {
        float entry = TILE_W * 3.5f * ss, mid = TILE_W * 5 * ss, exitw = TILE_W * 3.5f;
        float s1 = cur + entry, s2 = s1 + 32 + mid;
        append_ground(cur, entry + 32 + mid + 32 + exitw);
        spawn_spike(s1, gy - 24);
        coin_arc(s1 + 16, gy - 70, 3, 24);
        spawn_spike(s2, gy - 24);
        coin_arc(s2 + 16, gy - 70, 3, 24);
    } break;
    case CH_RIVER_THEN_BOT: {
        cur = append_ground(cur, TILE_W * 3);
        float rw = roundf(72 * ss);
        coin_arc(cur + rw * 0.5f, gy - 58, 3, 24);
        cur += rw;
        float landing = TILE_W * 5 * ss, bx = cur + landing;
        append_ground(cur, landing + 32 + TILE_W * 4);
        spawn_robot(bx, gy - 32);
        coin_arc(bx - 8, gy - 82, 3, 24);
    } break;
    case CH_TWIN_RIVERS: {
        cur = append_ground(cur, TILE_W * 3);
        float r1 = roundf(68 * ss);
        coin_arc(cur + r1 * 0.5f, gy - 58, 3, 24);
        cur += r1;
        float island = TILE_W * 4 * ss;
        append_ground(cur, island);
        spawn_coin(cur + island * 0.5f - 10, gy - 32);
        cur += island;
        float r2 = roundf(72 * ss);
        coin_arc(cur + r2 * 0.5f, gy - 58, 3, 24);
        cur += r2;
        append_ground(cur, TILE_W * 4);
    } break;
    case CH_GAUNTLET: {
        float entry = TILE_W * 3.5f * ss, mid = TILE_W * 5 * ss, exitw = TILE_W * 4.5f;
        float sx = cur + entry, bx = sx + 32 + mid;
        append_ground(cur, entry + 32 + mid + 32 + exitw);
        spawn_spike(sx, gy - 24);
        coin_arc(sx + 16, gy - 70, 3, 24);
        spawn_robot(bx, gy - 32);
        for (int i = 0; i < 3; i++) spawn_coin(bx + 56 + (float)i * 28, gy - 32);
    } break;
    case CH_SPRING_SKY_TRAIL: {
        cur = append_ground(cur, TILE_W * 4);
        float spx = cur - 44;
        spawn_spring(spx, gy - 24);
        float gap = roundf(96 * ss);
        coin_arc(spx + gap * 0.7f, gy - 120, 6, 26);
        cur += gap;
        append_ground(cur, TILE_W * 5);
    } break;
    case CH_DRONE_PATROL: {
        float entry = TILE_W * 4 * ss, exitw = TILE_W * 4.5f, dx = cur + entry;
        append_ground(cur, entry + 32 + exitw);
        spawn_drone(dx, gy - 68);
        coin_arc(dx - 10, gy - 110, 3, 26);
    } break;
    case CH_ELEVATED_PLATFORM: {
        float entry = TILE_W * 3.5f * ss, mid = TILE_W * 5 * ss, exitw = TILE_W * 4, px = cur + entry;
        append_ground(cur, entry + mid + exitw);
        spawn_platform(px, gy - 64, 96);
        spawn_spike(px + 12, gy - 24);
        spawn_spike(px + 56, gy - 24);
        for (int i = 0; i < 4; i++) spawn_coin(px + 6 + (float)i * 24, gy - 94);
    } break;
    case CH_SPIKE_DRONE_COMBO: {
        float entry = TILE_W * 3.5f * ss, sx = cur + entry;
        cur = append_ground(cur, entry + 32 + TILE_W * 2);
        spawn_spike(sx, gy - 24);
        float rw = roundf(92 * ss);
        spawn_drone(cur + rw * 0.45f, gy - 64);
        coin_arc(cur + rw * 0.5f, gy - 104, 3, 24);
        cur += rw;
        append_ground(cur, TILE_W * 4);
    } break;
    case CH_CRUMBLING_RIVER: {
        cur = append_ground(cur, TILE_W * 3);
        cur += roundf(54 * ss);
        spawn_bridge(cur, gy, 48);
        spawn_coin(cur + 14, gy - 32);
        cur += 48 + roundf(54 * ss);
        spawn_bridge(cur, gy, 48);
        spawn_coin(cur + 14, gy - 32);
        cur += 48 + roundf(54 * ss);
        append_ground(cur, TILE_W * 4);
    } break;
    case CH_CHARGER_AMBUSH:
    default: {
        float entry = TILE_W * 5 * ss, exitw = TILE_W * 4, bx = cur + entry;
        append_ground(cur, entry + 32 + exitw);
        spawn_charger(bx, gy - 22);
        coin_arc(bx - 24, gy - 76, 4, 24);
    } break;
    }

    if (G.chunk_count > 1 && G.chunk_count % 4 == 0)
        spawn_powerup(rng_int(PU_COUNT), chunk_start + 52, gy - 68);
}

static void ground_update(float dt)
{
    if (g_view.state != GS_PLAYING) return;
    float dx = g_view.scroll_speed * dt;
    for (int i = 0; i < G.seg_count; i++) G.seg[i].x -= dx;
    int m = 0;
    for (int i = 0; i < G.seg_count; i++)
        if (G.seg[i].x + G.seg[i].w >= -64) G.seg[m++] = G.seg[i];
    G.seg_count = m;
    int guard = 0; /* each chunk adds >= 96 units, so this always terminates; guard anyway */
    while (rightmost_edge() < g_view.world_w + 220 && guard++ < 32) spawn_next_chunk();
}

/* ---------------------------------------------------------------- parallax */

static void fill_layer(Scenery *items, int *n, float spacing, float base_y, float w, float h, bool stagger, float off)
{
    int needed = (int)ceilf((g_view.world_w + spacing * 2) / spacing);
    if (needed > MAX_SCENERY) needed = MAX_SCENERY;
    while (*n < needed) {
        int i = *n;
        float x = (i == 0) ? off : items[i - 1].x + spacing;
        float y = stagger ? base_y + (float)(i % 2) * 18 : base_y;
        items[(*n)++] = (Scenery){x, y, w, h};
    }
}

static void parallax_coverage(void)
{
    fill_layer(G.clouds, &G.n_clouds, 150, 22, 72, 24, true, 0);
    fill_layer(G.mountains, &G.n_mountains, 128, 144, 128, 72, false, 0);
    fill_layer(G.palms, &G.n_palms, 130, 136, 40, 80, false, 40);
    if (!G.snow_init) {
        for (int i = 0; i < 32; i++)
            G.snow[i] = (Snowflake){fmodf((float)i * 53.0f, g_view.world_w), fmodf((float)i * 37.0f, GROUND_Y),
                                    18.0f + (float)(i % 4) * 9.0f, (i % 3 == 0) ? 3.0f : 2.0f};
        G.snow_init = true;
    }
}

static void scroll_layer(Scenery *items, int n, float dx, float spacing)
{
    if (dx == 0 || n == 0) return;
    float max_x = -9999.0f;
    for (int i = 0; i < n; i++) {
        items[i].x -= dx;
        if (items[i].x > max_x) max_x = items[i].x;
    }
    for (int i = 0; i < n; i++) {
        if (items[i].x + items[i].w < -16) {
            items[i].x = max_x + spacing;
            max_x = items[i].x;
        }
    }
}

static float active_scroll_speed(void)
{
    if (g_view.state == GS_START) return BASE_SPEED * 0.45f;
    if (g_view.state == GS_PLAYING) return g_view.scroll_speed;
    return 0;
}

static void parallax_update(float dt)
{
    float speed = active_scroll_speed();
    scroll_layer(G.clouds, G.n_clouds, speed * 0.12f * dt, 150);
    scroll_layer(G.mountains, G.n_mountains, speed * 0.25f * dt, 128);
    scroll_layer(G.palms, G.n_palms, speed * 0.55f * dt, 130);
    G.speed_line_offset = fmodf(G.speed_line_offset + speed * 2.2f * dt, 120.0f);
    if (g_save.winter) {
        float w = g_view.world_w;
        for (int i = 0; i < 32; i++) {
            Snowflake *f = &G.snow[i];
            f->y += f->speed * dt;
            f->x -= (14.0f + speed * 0.08f) * dt;
            if (f->y >= GROUND_Y) f->y -= GROUND_Y;
            if (f->x < -4) f->x += w + 4;
            else if (f->x > w + 4) f->x = fmodf(f->x, w);
        }
    }
}

/* ---------------------------------------------------------------- player */

static float player_anchor_x(void) { return minf(84.0f, g_view.world_w * 0.22f); }

static void player_reset(void)
{
    Player *p = &G.pl;
    memset(p, 0, sizeof *p);
    p->x = player_anchor_x();
    p->y = GROUND_Y - PLAYER_H;
    p->grounded = true;
    p->has_double = true;
    p->sx = p->sy = 1.0f;
    g_view.has_shield = false;
}

static void spawn_dust(void)
{
    static const u32 c[] = {C_WHITE, C_STEEL};
    burst(G.pl.x + PLAYER_W / 2, G.pl.y + PLAYER_H - 2, c, 2, 4, 90, 0.25f, 55, 3);
}

static void player_jump(void)
{
    Player *p = &G.pl;
    if (p->grounded || p->coyote > 0) {
        p->vy = JUMP_V;
        p->grounded = false;
        p->slamming = false;
        p->coyote = 0;
        p->jump_buffer = 0;
        p->has_double = true;
        p->sx = 0.80f; p->sy = 1.24f;
        spawn_dust();
        audio_play(SFX_JUMP);
        return;
    }
    if (p->has_double) {
        p->vy = DOUBLE_JUMP_V;
        p->has_double = false;
        p->slamming = false;
        p->jump_buffer = 0;
        p->sx = 0.82f; p->sy = 1.22f;
        spawn_dust();
        audio_play(SFX_DOUBLE_JUMP);
        return;
    }
    p->jump_buffer = 0.1f;
}

static void player_fast_fall(void)
{
    Player *p = &G.pl;
    if (p->grounded || p->slamming) return;
    p->slamming = true;
    p->vy = maxf(p->vy, SLAM_V);
    p->sx = 0.76f; p->sy = 1.28f;
    audio_play(SFX_SLAM);
}

static void player_bounce(void)
{
    Player *p = &G.pl;
    p->vy = BOUNCE_V;
    p->grounded = false;
    p->slamming = false;
    p->has_double = true;
    p->air_chain++;
    p->sx = 0.82f; p->sy = 1.22f;
}

static void player_spring(void)
{
    Player *p = &G.pl;
    p->vy = SPRING_V;
    p->grounded = false;
    p->slamming = false;
    p->has_double = true;
    p->sx = 0.74f; p->sy = 1.30f;
    spawn_dust();
    audio_play(SFX_SPRING);
}

static void player_take_hit(void)
{
    Player *p = &G.pl;
    if (p->invuln > 0 || p->dash > 0) return;
    if (p->has_shield) {
        p->has_shield = false;
        p->invuln = daily_shield_invuln();
        sync_powerup_hud();
        audio_play(SFX_SHIELD_BREAK);
        static const u32 c[] = {C_ACCENT_CYAN, C_WHITE};
        burst(p->x + PLAYER_W / 2, p->y + PLAYER_H / 2, c, 2, 10, 160, 0.4f, 140, 4);
        return;
    }
    trigger_game_over();
}

static void player_land(float surface)
{
    Player *p = &G.pl;
    p->y = surface - PLAYER_H;
    p->vy = 0;
    if (p->slamming) {
        p->slamming = false;
        p->sx = 1.34f; p->sy = 0.70f;
        spawn_dust();
    }
    if (!p->grounded) {
        p->grounded = true;
        p->has_double = true;
        p->air_chain = 0;
        p->sx = 1.24f; p->sy = 0.78f;
        spawn_dust();
        if (p->jump_buffer > 0) player_jump();
    }
}

static bool find_support(float prev_bottom, float *out)
{
    Player *p = &G.pl;
    float foot_l = p->x + 8, foot_r = p->x + PLAYER_W - 8;
    float bottom = p->y + PLAYER_H;
    for (int i = 0; i < G.ent_count; i++) {
        Entity *e = &G.ent[i];
        if (!e->alive) continue;
        bool plat = e->type == E_PLATFORM;
        bool bridge = e->type == E_BRIDGE && !e->fallen;
        if (!plat && !bridge) continue;
        if (foot_r >= e->x && foot_l <= e->x + e->w && prev_bottom <= e->y + 8 && bottom >= e->y) {
            if (bridge) e->triggered = true;
            *out = e->y;
            return true;
        }
    }
    bool over = is_ground_at(foot_l) || is_ground_at(foot_r);
    if (over && prev_bottom <= GROUND_Y + 10 && bottom >= GROUND_Y) {
        *out = GROUND_Y;
        return true;
    }
    return false;
}

static void advance_anim(float dt, float frame_time)
{
    Player *p = &G.pl;
    p->anim += dt;
    if (p->anim >= frame_time) {
        p->anim -= frame_time;
        p->frame = (p->frame + 1) % 4;
    }
}

static void player_update(float dt)
{
    Player *p = &G.pl;
    float k = minf(1.0f, 12 * dt);
    p->sx += (1.0f - p->sx) * k;
    p->sy += (1.0f - p->sy) * k;
    for (int i = 0; i < MAX_AFTER; i++) if (p->after[i].life > 0) p->after[i].life -= dt;

    if (g_view.state == GS_START) { advance_anim(dt, 0.11f); return; }
    if (g_view.state != GS_PLAYING) return;

    if (p->coyote > 0) p->coyote -= dt;
    if (p->jump_buffer > 0) p->jump_buffer -= dt;
    if (p->invuln > 0) p->invuln -= dt;
    if (p->magnet > 0) {
        p->magnet = maxf(0, p->magnet - dt);
        if (p->magnet == 0) sync_powerup_hud();
    }
    if (p->dash > 0) {
        p->dash = maxf(0, p->dash - dt);
        if (p->dash == 0) sync_powerup_hud();
    }

    float prev_bottom = p->y + PLAYER_H;
    p->vy += GRAVITY * dt;
    p->y += p->vy * dt;

    float support;
    if (p->vy >= 0 && find_support(prev_bottom, &support)) {
        player_land(support);
    } else if (p->grounded) {
        p->grounded = false;
        p->coyote = 0.08f;
    }

    if (p->y > WORLD_H + 16) { trigger_game_over(); return; }

    if (g_view.fever || p->slamming || p->dash > 0 || p->vy < -420) {
        p->trail += dt;
        if (p->trail >= 0.035f) {
            p->trail = 0;
            for (int i = 0; i < MAX_AFTER; i++) {
                if (p->after[i].life > 0) continue;
                p->after[i] = (Afterimage){p->x, p->y, 0.18f, p->frame, p->grounded};
                break;
            }
        }
    }
    float ft = p->grounded ? clampf(0.11f * BASE_SPEED / maxf(g_view.scroll_speed, 1.0f), 0.045f, 0.11f) : 0.05f;
    advance_anim(dt, ft);
}

/* ---------------------------------------------------------------- scoring */

static void sync_powerup_hud(void)
{
    char buf[40] = {0};
    const Player *p = &G.pl;
    if (p->has_shield) strncat_s(buf, sizeof buf, "SHIELD", _TRUNCATE);
    if (p->magnet > 0) {
        if (buf[0]) strncat_s(buf, sizeof buf, " + ", _TRUNCATE);
        strncat_s(buf, sizeof buf, "MAGNET", _TRUNCATE);
    }
    if (p->dash > 0) {
        if (buf[0]) strncat_s(buf, sizeof buf, " + ", _TRUNCATE);
        strncat_s(buf, sizeof buf, "DASH", _TRUNCATE);
    }
    memcpy(g_view.powerup_label, buf, sizeof buf);
    g_view.has_shield = p->has_shield;
}

static void bump_combo(void)
{
    G.combo_hits = clampi(G.combo_hits + 1, 0, 1000);
    G.combo_timer = 2.4f;
    g_view.combo_progress = 1.0f;
    int next = clampi(1 + G.combo_hits / 4, 1, 4);
    if (next > g_view.max_combo) g_view.max_combo = next;
    if (next == 4 && g_view.combo < 4 && !g_view.fever) {
        G.fever_timer = daily_fever_duration();
        g_view.fever = true;
        show_banner("FEVER MODE!");
        audio_play(SFX_FEVER);
    }
    g_view.combo = next;
}

static void collect_coin(float wx, float wy)
{
    bump_combo();
    int mult = g_view.fever ? 2 : 1;
    int pts = 10 * g_view.combo * mult;
    g_view.coins = sat_add(g_view.coins, mult);
    g_view.score = sat_add(g_view.score, pts);
    audio_play(SFX_COIN);
    char t[28];
    if (g_view.fever) snprintf(t, sizeof t, "+%d FEVER!", pts);
    else if (g_view.combo > 1) snprintf(t, sizeof t, "+%d x%d", pts, g_view.combo);
    else snprintf(t, sizeof t, "+%d", pts);
    float_text(wx, wy - 6, g_view.fever ? C_ACCENT_CYAN : C_GOLD_BRIGHT, t);
}

static void defeat_robot(float wx, float wy, int base_bonus)
{
    g_view.stomps = sat_add(g_view.stomps, 1);
    bump_combo();
    int chain = 1 << clampi(G.pl.air_chain - 1, 0, 2);
    int pts = base_bonus * g_view.combo * chain;
    g_view.score = sat_add(g_view.score, pts);
    G.hit_stop = 0.04f;
    trigger_shake(0.14f, 3.0f);
    audio_play(SFX_STOMP);
    char t[28];
    if (G.pl.air_chain > 1) snprintf(t, sizeof t, "+%d CHAIN x%d!", pts, chain);
    else snprintf(t, sizeof t, "+%d!", pts);
    float_text(wx, wy - 8, C_ACCENT_CYAN, t);
}

static void near_miss(float wx, float wy)
{
    bump_combo();
    g_view.score = sat_add(g_view.score, 25);
    float_text(wx, wy - 10, C_GRASS_BRIGHT, "CLOSE! +25");
}

static void activate_powerup(int kind, float wx, float wy)
{
    Player *p = &G.pl;
    if (kind == PU_SHIELD) {
        p->has_shield = true;
        float_text(wx, wy - 8, C_ACCENT_CYAN, "SHIELD!");
    } else if (kind == PU_MAGNET) {
        p->magnet = daily_magnet_duration();
        float_text(wx, wy - 8, C_ACCENT_RED, "MAGNET!");
    } else {
        p->dash = 3.0f;
        show_banner("ROCKET DASH!");
        float_text(wx, wy - 8, C_GOLD_BRIGHT, "DASH!");
    }
    sync_powerup_hud();
    audio_play(SFX_POWERUP);
}

static void trigger_game_over(void)
{
    if (g_view.state == GS_GAMEOVER) return;
    g_view.state = GS_GAMEOVER;
    audio_stop_all();
    trigger_shake(0.24f, 5.0f);
    audio_play(SFX_GAME_OVER);
    if (g_view.score > g_save.best_score) g_save.best_score = g_view.score;
    g_view.last_bonus = daily_record_run(g_view.coins, g_view.stomps, g_view.score, g_view.max_combo,
                                         g_view.new_ms, &g_view.new_ms_count);
}

/* ---------------------------------------------------------------- entities */

static void check_near_miss(Entity *e)
{
    if (e->grazed || g_view.state != GS_PLAYING) return;
    const Player *p = &G.pl;
    if (e->x + e->w < p->x && e->x + e->w >= p->x - 16) {
        float gap = e->y - (p->y + PLAYER_H);
        if (gap >= -8 && gap <= 26) {
            e->grazed = true;
            near_miss(p->x + PLAYER_W / 2, p->y);
        }
    }
}

static void tick_anim(Entity *e, float dt, float step, int frames)
{
    e->anim += dt;
    if (e->anim >= step) {
        e->anim -= step;
        e->frame = (e->frame + 1) % frames;
    }
}

static void entity_update(Entity *e, float dt)
{
    if (g_view.state != GS_PLAYING) return;
    float sp = g_view.scroll_speed;
    const Player *p = &G.pl;
    switch (e->type) {
    case E_COIN:
        if (p->magnet > 0) {
            float dx = (p->x + PLAYER_W / 2) - (e->x + e->w / 2);
            float dy = (p->y + PLAYER_H / 2) - (e->y + e->h / 2);
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist < 155 && dist > 1) {
                float pull = 360 * dt;
                e->x += dx / dist * pull;
                e->y += dy / dist * pull;
            } else {
                e->x -= sp * dt;
            }
        } else {
            e->x -= sp * dt;
        }
        if (e->x + e->w < -20) { e->alive = false; return; }
        tick_anim(e, dt, 0.09f, 4);
        break;
    case E_POWERUP:
        e->x -= sp * dt;
        e->bob += dt * 4.5f;
        e->y = e->base_y + sinf(e->bob) * 4;
        if (e->x + e->w < -24) e->alive = false;
        break;
    case E_SPIKE:
        e->x -= sp * dt;
        check_near_miss(e);
        if (e->x + e->w < -24) e->alive = false;
        break;
    case E_ROBOT:
        e->x -= (sp + 28) * dt;
        check_near_miss(e);
        if (e->x + e->w < -32) { e->alive = false; return; }
        tick_anim(e, dt, 0.16f, 2);
        break;
    case E_DRONE:
        e->x -= (sp + 42) * dt;
        e->bob += dt * 4.0f;
        e->y = e->base_y + sinf(e->bob) * 8;
        check_near_miss(e);
        if (e->x + e->w < -32) { e->alive = false; return; }
        tick_anim(e, dt, 0.08f, 2);
        break;
    case E_CHARGER: {
        float dist = e->x - (p->x + PLAYER_W);
        float extra = (dist > 0 && dist < 210) ? 105.0f : 32.0f;
        e->x -= (sp + extra) * dt;
        check_near_miss(e);
        if (e->x + e->w < -32) { e->alive = false; return; }
        tick_anim(e, dt, 0.08f, 2);
    } break;
    case E_SPRING:
        e->x -= sp * dt;
        if (e->extended) {
            e->timer -= dt;
            if (e->timer <= 0) e->extended = false;
        }
        if (e->x + e->w < -32) e->alive = false;
        break;
    case E_PLATFORM:
        e->x -= sp * dt;
        if (e->x + e->w < -32) e->alive = false;
        break;
    case E_BRIDGE:
        e->x -= sp * dt;
        if (e->triggered && !e->fallen) {
            e->timer -= dt;
            if (e->timer <= 0) {
                e->fallen = true;
                static const u32 c[] = {C_TRUNK, C_DIRT_ORANGE};
                burst(e->x + e->w / 2, e->y + e->h / 2, c, 2, 6, 340, 0.4f, 80, 4);
            }
        }
        if (e->fallen) {
            e->fall_v += 900 * dt;
            e->y += e->fall_v * dt;
        }
        if (e->x + e->w < -32 || e->y > WORLD_H + 24) e->alive = false;
        break;
    }
}

static void stomp_or_hit(Entity *e, float depth, int bonus, const u32 *colors, float speed)
{
    Player *p = &G.pl;
    bool stomp = p->dash > 0 || (p->vy > 0 && (p->y + PLAYER_H) <= (e->y + e->h * depth));
    if (stomp) {
        e->done = true;
        player_bounce();
        defeat_robot(e->x + e->w / 2, e->y, bonus);
        burst(e->x + e->w / 2, e->y + e->h / 2, colors, 3, 10, -40, 0.42f, speed, 6);
        e->alive = false;
    } else {
        player_take_hit();
    }
}

static void entity_collide(Entity *e)
{
    Player *p = &G.pl;
    switch (e->type) {
    case E_COIN: {
        if (e->done) return;
        e->done = true;
        collect_coin(e->x + e->w / 2, e->y);
        static const u32 c[] = {C_GOLD_BRIGHT, C_WHITE, C_GOLD_MID};
        burst(e->x + e->w / 2, e->y + e->h / 2, c, 3, 8, 260, 0.35f, 130, 4);
        e->alive = false;
    } break;
    case E_POWERUP: {
        if (e->done) return;
        e->done = true;
        activate_powerup(e->kind, e->x + e->w / 2, e->y);
        static const u32 cs[] = {C_ACCENT_CYAN, C_WHITE};
        static const u32 cm[] = {C_ACCENT_RED, C_WHITE};
        static const u32 cd[] = {C_GOLD_BRIGHT, C_ACCENT_RED, C_WHITE};
        if (e->kind == PU_SHIELD) burst(e->x + e->w / 2, e->y + e->h / 2, cs, 2, 10, 160, 0.4f, 130, 4);
        else if (e->kind == PU_MAGNET) burst(e->x + e->w / 2, e->y + e->h / 2, cm, 2, 10, 160, 0.4f, 130, 4);
        else burst(e->x + e->w / 2, e->y + e->h / 2, cd, 3, 10, 160, 0.4f, 130, 4);
        e->alive = false;
    } break;
    case E_SPIKE:
        if (g_view.state != GS_PLAYING) return;
        e->grazed = true;
        if (p->dash > 0) return;
        player_take_hit();
        break;
    case E_ROBOT: {
        if (e->done || g_view.state != GS_PLAYING) return;
        e->grazed = true;
        static const u32 c[] = {C_WHITE, C_STEEL, C_STEEL_DARK};
        stomp_or_hit(e, 0.72f, 50, c, 95);
    } break;
    case E_DRONE: {
        if (e->done || g_view.state != GS_PLAYING) return;
        e->grazed = true;
        static const u32 c[] = {C_WHITE, C_GOLD_BRIGHT, C_STEEL};
        stomp_or_hit(e, 0.78f, 75, c, 105);
    } break;
    case E_CHARGER: {
        if (e->done || g_view.state != GS_PLAYING) return;
        e->grazed = true;
        static const u32 c[] = {C_ACCENT_RED, C_GOLD_BRIGHT, C_WHITE};
        stomp_or_hit(e, 0.78f, 80, c, 110);
    } break;
    case E_SPRING:
        if (g_view.state != GS_PLAYING) return;
        e->extended = true;
        e->timer = 0.25f;
        player_spring();
        break;
    default:
        break;
    }
}

static void collisions(void)
{
    const Player *p = &G.pl;
    float px0 = p->x + 6, py0 = p->y + 4, px1 = px0 + 20, py1 = py0 + 26;
    for (int i = 0; i < G.ent_count; i++) {
        Entity *e = &G.ent[i];
        if (!e->alive || e->hw <= 0) continue;
        float ex0 = e->x + e->hx, ey0 = e->y + e->hy, ex1 = ex0 + e->hw, ey1 = ey0 + e->hh;
        bool hit = px0 <= ex1 && px1 >= ex0 && py0 <= ey1 && py1 >= ey0;
        if (hit && !e->overlapping) {
            e->overlapping = true;
            entity_collide(e);
        } else if (!hit) {
            e->overlapping = false;
        }
    }
}

static void compact_entities(void)
{
    int m = 0;
    for (int i = 0; i < G.ent_count; i++)
        if (G.ent[i].alive) {
            if (m != i) G.ent[m] = G.ent[i];
            m++;
        }
    G.ent_count = m;
}

static void effects_update(float dt)
{
    int m = 0;
    for (int i = 0; i < G.part_count; i++) {
        Particle *p = &G.part[i];
        p->elapsed += dt;
        if (p->elapsed >= p->life) continue;
        p->vy += p->gravity * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        if (m != i) G.part[m] = *p;
        m++;
    }
    G.part_count = m;
    for (int i = 0; i < MAX_TEXTS; i++) {
        FloatText *t = &G.text[i];
        if (!t->alive) continue;
        t->elapsed += dt;
        t->y -= 42 * dt;
        if (t->elapsed >= 0.55f) t->alive = false;
    }
}

/* ---------------------------------------------------------------- game flow */

SkyPhase game_sky_phase(void) { return (SkyPhase)(((int)(g_view.run_time / 25.0f)) % 3); }

static void clear_world(void)
{
    G.ent_count = 0;
    G.part_count = 0;
    memset(G.text, 0, sizeof G.text);
}

void game_init(void)
{
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    s_rng ^= (uint64_t)q.QuadPart * 0x9E3779B97F4A7C15ull ^ (uint64_t)GetTickCount64();
    if (!s_rng) s_rng = 1;
    memset(&G, 0, sizeof G);
    g_view.state = GS_START;
    g_view.panel = PANEL_NONE;
    g_view.combo = 1;
    g_view.scroll_speed = BASE_SPEED;
    if (g_view.world_w <= 0) g_view.world_w = 480;
    parallax_coverage();
    ground_reset();
    player_reset();
}

void game_resize(float world_w)
{
    g_view.world_w = clampf(world_w, FB_W_MIN / (float)FB_SCALE, FB_W_MAX / (float)FB_SCALE);
    parallax_coverage();
    G.pl.x = player_anchor_x();
}

void game_start(void)
{
    daily_refresh();
    if (!daily_skin_unlocked(g_save.skin)) {
        g_save.skin = 0;
        art_load_hero(0);
    }
    clear_world();
    ground_reset();
    player_reset();
    g_view.scroll_speed = BASE_SPEED;
    g_view.stomps = 0;
    g_view.last_bonus = 0;
    g_view.max_combo = 1;
    g_view.new_ms_count = 0;
    G.distance_score = 0;
    g_view.run_time = 0;
    G.hit_stop = 0;
    G.combo_timer = 0;
    G.fever_timer = 0;
    G.banner_timer = 0;
    G.combo_hits = 0;
    G.last_sky = SKY_DAY;
    g_view.combo = 1;
    g_view.combo_progress = 0;
    g_view.fever = false;
    g_view.banner[0] = 0;
    g_view.powerup_label[0] = 0;
    g_view.score = 0;
    g_view.coins = 0;
    G.shake_time = 0;
    g_view.shake_x = g_view.shake_y = 0;
    if (daily_start_with_shield()) {
        G.pl.has_shield = true;
        sync_powerup_hud();
    }
    g_view.panel = PANEL_NONE;
    g_view.state = GS_PLAYING;
}

void game_pause(void)
{
    if (g_view.state != GS_PLAYING) return;
    g_view.state = GS_PAUSED;
}

void game_resume(void)
{
    if (g_view.state != GS_PAUSED) return;
    g_view.state = GS_PLAYING;
}

void game_to_menu(void)
{
    daily_refresh();
    g_view.state = GS_START;
    g_view.panel = PANEL_NONE;
    g_view.run_time = 0;
    G.fever_timer = 0;
    G.banner_timer = 0;
    g_view.fever = false;
    g_view.banner[0] = 0;
    audio_stop_all();
    clear_world();
    ground_reset();
    player_reset();
}

void game_jump(void)
{
    if (g_view.state == GS_PLAYING) player_jump();
}

void game_fast_fall(void)
{
    if (g_view.state == GS_PLAYING) player_fast_fall();
}

void game_toggle_sfx(void)
{
    g_save.sfx = !g_save.sfx;
    audio_set_enabled(g_save.sfx);
    save_write();
}

void game_toggle_winter(void)
{
    g_save.winter = !g_save.winter;
    save_write();
}

void game_select_skin(int i)
{
    if (i < 0 || i >= SKIN_COUNT) return;
    if (daily_skin_unlocked(i)) {
        g_save.skin = i;
        art_load_hero(i);
        save_write();
    } else if (daily_unlock_skin(i)) {
        g_save.skin = i;
        art_load_hero(i);
        audio_play(SFX_POWERUP);
        save_write();
    }
}

static void step(float dt)
{
    g_view.blink_time += dt;
    if (g_view.state == GS_PAUSED) return;
    if (G.hit_stop > 0) { G.hit_stop -= dt; return; }

    /* component updates in the original tree order: parallax, ground, world layer, player */
    parallax_update(dt);
    ground_update(dt);
    for (int i = 0; i < G.ent_count; i++) if (G.ent[i].alive) entity_update(&G.ent[i], dt);
    effects_update(dt);
    player_update(dt);
    if (g_view.state == GS_PLAYING) collisions();
    compact_entities();

    if (G.shake_time > 0) {
        G.shake_time -= dt;
        if (G.shake_time <= 0) {
            g_view.shake_x = g_view.shake_y = 0;
        } else {
            g_view.shake_x = (rng_f() * 2 - 1) * G.shake_intensity;
            g_view.shake_y = (rng_f() * 2 - 1) * G.shake_intensity;
        }
    }

    if (g_view.state != GS_PLAYING) return;

    if (G.combo_timer > 0) {
        G.combo_timer -= dt;
        g_view.combo_progress = clampf(G.combo_timer / 2.4f, 0, 1);
        if (G.combo_timer <= 0) {
            G.combo_hits = 0;
            g_view.combo = 1;
            g_view.combo_progress = 0;
        }
    }
    if (G.fever_timer > 0) {
        G.fever_timer -= dt;
        if (G.fever_timer <= 0) { G.fever_timer = 0; g_view.fever = false; }
    }
    if (G.banner_timer > 0) {
        G.banner_timer -= dt;
        if (G.banner_timer <= 0) g_view.banner[0] = 0;
    }

    g_view.run_time += dt;
    SkyPhase phase = game_sky_phase();
    if (phase != G.last_sky) {
        G.last_sky = phase;
        show_banner(phase == SKY_DAY ? "DAYBREAK!" : phase == SKY_SUNSET ? "SUNSET!" : "NIGHTFALL!");
    }

    float base_run = BASE_SPEED + (MAX_SPEED - BASE_SPEED) * (1.0f - expf(-g_view.run_time / 70.0f));
    g_view.scroll_speed = G.pl.dash > 0 ? base_run * 1.45f : base_run;
    G.distance_score += (g_view.scroll_speed / BASE_SPEED) * 12 * dt;
    if (G.distance_score >= 1) {
        float whole = floorf(G.distance_score);
        G.distance_score -= whole;
        g_view.score = sat_add(g_view.score, (int)whole);
    }
}

void game_update(float dt)
{
    if (!(dt > 0)) return;          /* also rejects NaN */
    if (dt > 0.1f) dt = 0.1f;       /* long hitch: don't teleport through obstacles */
    /* Sub-step so collisions stay reliable at low frame rates. */
    int n = (int)ceilf(dt / (1.0f / 120.0f));
    if (n < 1) n = 1;
    float h = dt / (float)n;
    for (int i = 0; i < n; i++) step(h);
}

/* ---------------------------------------------------------------- world rendering */

static float s_cam_x, s_cam_y;

static int wx(float x) { return (int)lroundf((x - s_cam_x) * FB_SCALE); }
static int wy(float y) { return (int)lroundf((y - s_cam_y) * FB_SCALE); }

static void draw_sprite(const Sprite *s, float x, float y, float w, float h)
{
    int x0 = wx(x), y0 = wy(y);
    fb_blit(s, x0, y0, wx(x + w) - x0, wy(y + h) - y0, 0, 0, 255);
}

/* Tiled strip: whole tiles, the last one clipped (instead of squashed). */
static void draw_tiles(const Sprite *s, float x, float y, float total_w, float tile_w, float h)
{
    int clip_r = wx(x + total_w);
    fb_clip(0, 0, clip_r, g_fb.h);
    for (float ox = 0; ox < total_w; ox += tile_w) draw_sprite(s, x + ox, y, tile_w, h);
    fb_clip_reset();
}

static void render_parallax(void)
{
    SkyPhase phase = game_sky_phase();
    bool winter = g_save.winter;
    u32 sky, horizon;
    if (phase == SKY_DAY) { sky = winter ? C_WINTER_SKY : C_SKY; horizon = winter ? C_WINTER_HORIZON : C_SKY_DEEP; }
    else if (phase == SKY_SUNSET) { sky = winter ? C_WINTER_SUNSET_SKY : C_SUNSET_SKY; horizon = winter ? C_WINTER_SUNSET_HORIZON : C_SUNSET_HORIZON; }
    else { sky = C_NIGHT_SKY; horizon = winter ? C_WINTER_NIGHT_HORIZON : C_NIGHT_HORIZON; }

    float W = g_view.world_w;
    int x0 = wx(0), x1 = wx(W);
    fb_rect(x0, wy(0), x1 - x0, wy(GROUND_Y) - wy(0), sky);
    fb_rect(x0, wy(GROUND_Y - 36), x1 - x0, wy(GROUND_Y) - wy(GROUND_Y - 36), horizon);
    if (winter) fb_rect(x0, wy(GROUND_Y - 4), x1 - x0, wy(GROUND_Y) - wy(GROUND_Y - 4), C_MTN_CAP);

    if (phase == SKY_NIGHT) {
        static const float stars[][2] = {{32, 22}, {95, 44}, {156, 18}, {220, 56}, {284, 28},
                                         {348, 48}, {412, 20}, {468, 38}, {532, 24}, {600, 52}};
        for (size_t i = 0; i < COUNT_OF(stars); i++)
            if (stars[i][0] < W) fb_rect(wx(stars[i][0]), wy(stars[i][1]), 2 * FB_SCALE, 2 * FB_SCALE, C_WHITE);
    }
    for (int i = 0; i < G.n_clouds; i++) {
        Scenery *c = &G.clouds[i];
        draw_sprite(&g_art.cloud, roundf(c->x), c->y, c->w, c->h);
    }
    for (int i = 0; i < G.n_mountains; i++) {
        Scenery *m = &G.mountains[i];
        draw_sprite(&g_art.mountain, roundf(m->x), m->y, m->w, m->h);
    }
    const Sprite *tree = winter ? &g_art.pine : &g_art.palm;
    for (int i = 0; i < G.n_palms; i++) {
        Scenery *p = &G.palms[i];
        draw_sprite(tree, roundf(p->x), p->y, p->w, p->h);
    }
    if (winter)
        for (int i = 0; i < 32; i++) {
            Snowflake *f = &G.snow[i];
            if (f->x < W) fb_rect(wx(roundf(f->x)), wy(roundf(f->y)), (int)f->size * FB_SCALE, (int)f->size * FB_SCALE, C_WHITE);
        }
    if (g_view.state == GS_PLAYING && (g_view.scroll_speed > 290 || g_view.fever)) {
        for (int i = 0; i < 4; i++) {
            float lx = W - fmodf(G.speed_line_offset + (float)i * 95, W + 60);
            float ly = 28.0f + (float)i * 44.0f;
            fb_rect_blend(wx(roundf(lx)), wy(ly), 26 * FB_SCALE, 2 * FB_SCALE, C_WHITE, 0x55);
        }
    }
}

static void render_ground(void)
{
    float W = g_view.world_w;
    for (int i = 0; i + 1 < G.seg_count; i++) {
        float gs = G.seg[i].x + G.seg[i].w, ge = G.seg[i + 1].x;
        if (ge <= gs || ge < -8 || gs > W + 8) continue;
        draw_tiles(&g_art.water, roundf(gs), GROUND_Y + RIVER_TOP, ge - roundf(gs), TILE_W, RIVER_H);
    }
    for (int i = 0; i < G.seg_count; i++) {
        Segment *s = &G.seg[i];
        float start = s->x, end = s->x + s->w;
        /* skip tiles left of the screen, keeping the tile phase */
        float first = start;
        if (first < -TILE_W - 8) first = start + floorf((-TILE_W - 8 - start) / TILE_W) * TILE_W;
        if (end > W + TILE_W + 8) end = minf(end, first + ceilf((W + 2 * TILE_W + 16 - first) / TILE_W) * TILE_W);
        if (end <= first) continue;
        draw_tiles(&g_art.ground, roundf(first), GROUND_Y, roundf(end) - roundf(first), TILE_W, TILE_H);
    }
}

static void render_entity(const Entity *e)
{
    switch (e->type) {
    case E_COIN: draw_sprite(&g_art.coin[e->frame & 3], e->x, e->y, e->w, e->h); break;
    case E_POWERUP: {
        const Sprite *s = e->kind == PU_SHIELD ? &g_art.shield_item : e->kind == PU_MAGNET ? &g_art.magnet_item : &g_art.dash_item;
        draw_sprite(s, e->x, e->y, e->w, e->h);
    } break;
    case E_SPIKE: draw_sprite(&g_art.spikes, e->x, e->y, e->w, e->h); break;
    case E_ROBOT: draw_sprite(&g_art.robot[e->frame & 1], e->x, e->y, e->w, e->h); break;
    case E_DRONE: draw_sprite(&g_art.drone[e->frame & 1], e->x, e->y, e->w, e->h); break;
    case E_CHARGER: draw_sprite(&g_art.charger[e->frame & 1], e->x, e->y, e->w, e->h); break;
    case E_SPRING: draw_sprite(&g_art.spring[e->extended ? 1 : 0], e->x, e->y, e->w, e->h); break;
    case E_PLATFORM: draw_tiles(&g_art.platform, e->x, e->y, e->w, 32, e->h); break;
    case E_BRIDGE: {
        float shake = 0;
        if (e->triggered && !e->fallen) shake = (((int)floorf(e->timer * 60)) % 2 == 0) ? 1.0f : -1.0f;
        draw_tiles(&g_art.bridge, e->x + shake, e->y, e->w, 24, e->h);
    } break;
    }
}

static void render_player(void)
{
    const Player *p = &G.pl;
    for (int i = 0; i < MAX_AFTER; i++) {
        const Afterimage *a = &p->after[i];
        if (a->life <= 0) continue;
        const Sprite *s = a->grounded ? &g_art.hero_run[a->frame & 3] : &g_art.hero_flip[a->frame & 3];
        int x0 = wx(a->x), y0 = wy(a->y);
        fb_blit(s, x0, y0, wx(a->x + PLAYER_W) - x0, wy(a->y + PLAYER_H) - y0, C_ACCENT_CYAN, 0x88, 200);
    }
    bool blink_hidden = p->invuln > 0 && (((int)floorf(p->invuln * 18)) % 2 == 0);
    if (!blink_hidden) {
        const Sprite *s = p->grounded ? &g_art.hero_run[p->frame & 3] : &g_art.hero_flip[p->frame & 3];
        float w = PLAYER_W * p->sx, h = PLAYER_H * p->sy;
        float cx = p->x + PLAYER_W / 2, bottom = p->y + PLAYER_H;
        int x0 = wx(cx - w / 2), y0 = wy(bottom - h);
        fb_blit(s, x0, y0, wx(cx + w / 2) - x0, wy(bottom) - y0, 0, 0, 255);
    }
    if (p->has_shield) fb_frame(wx(p->x - 2), wy(p->y - 2), 36 * FB_SCALE, 36 * FB_SCALE, 2 * FB_SCALE, C_ACCENT_CYAN);
}

void game_render_world(void)
{
    s_cam_x = g_view.shake_x;
    s_cam_y = g_view.shake_y;
    fb_fill(g_save.winter ? C_WINTER_SKY : C_SKY);
    render_parallax();
    render_ground();
    for (int i = 0; i < G.ent_count; i++) if (G.ent[i].alive) render_entity(&G.ent[i]);
    for (int i = 0; i < G.part_count; i++) {
        const Particle *p = &G.part[i];
        float scale = clampf(1.0f - p->elapsed / p->life, 0.25f, 1.0f);
        float s = ceilf(p->size * scale);
        fb_rect(wx(roundf(p->x)), wy(roundf(p->y)), (int)(s * FB_SCALE), (int)(s * FB_SCALE), p->color);
    }
    for (int i = 0; i < MAX_TEXTS; i++) {
        const FloatText *t = &G.text[i];
        if (!t->alive) continue;
        int tw = text_width(t->text, 2);
        text_draw_shadow(wx(t->x) - tw / 2, wy(t->y), 2, t->color, C_BLACK, 3, t->text);
    }
    render_player();
}
