/*
 * Game simulation and world rendering: port of runny_game.dart, player.dart, royal.dart,
 * ground_manager.dart, obstacles.dart, collectibles.dart and parallax_bg.dart.
 *
 * All objects live in fixed-size pools; nothing is allocated while playing.
 * When a pool is full a spawn is dropped instead of overflowing anything.
 */
#include "runny.h"
#include <math.h>

GameView g_view;

#define PI_F 3.14159265f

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
static bool rng_bool(void) { return (rng_next() >> 63) != 0; }

/* ---------------------------------------------------------------- types */

typedef enum {
    E_COIN, E_POWERUP, E_SPIKE, E_ROBOT, E_DRONE, E_CHARGER, E_SPRING, E_PLATFORM, E_BRIDGE,
    E_REPELLED  /* a blocked hazard spinning away: visual only */
} EType;

typedef enum { PU_SHIELD, PU_MAGNET, PU_DASH, PU_COUNT } PowerKind;
typedef enum { FLY_DRONE, FLY_FLUTTER, FLY_JELLY } FlyerKind;

typedef struct {
    EType type;
    bool alive;
    float x, y, w, h;
    float hx, hy, hw, hh;     /* hitbox relative to x,y; hw == 0 -> no collisions */
    float px, py;             /* position before this frame's move (swept hazard test) */
    float base_y, anim, bob, timer, fall_v;
    float amp, freq;          /* flyers */
    float sx0, sy0, travel, rise; /* repelled */
    const Sprite *sprite;     /* repelled */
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
typedef struct { float l, t, r, b; } Box;

#define MAX_ENTITIES 192
#define MAX_PARTICLES 512
#define MAX_TEXTS 48
#define MAX_SEGMENTS 64
#define MAX_AFTER 16
#define MAX_SCENERY 16
#define RECENT 6

typedef enum {
    CH_COIN_WAVE, CH_RIVER_ARC, CH_SPIKE_HURDLE, CH_ROBOT_BOUNCE, CH_DOUBLE_SPIKES,
    CH_RIVER_THEN_BOT, CH_TWIN_RIVERS, CH_GAUNTLET, CH_SPRING_SKY_TRAIL, CH_DRONE_PATROL,
    CH_ELEVATED_PLATFORM, CH_SPIKE_DRONE_COMBO, CH_CRUMBLING_RIVER, CH_CHARGER_AMBUSH,
    CH_FLUTTER_PASS, CH_JELLY_PASS, CH_SKY_RIBBON, CH_COUNT
} ChunkType;

typedef struct {
    float x, y, vy;
    bool grounded, has_shield, slamming;
    int air_jumps;            /* jumps left before landing again (double + triple) */
    int air_chain;
    float magnet, dash, invuln, coyote, jump_buffer, anim, trail, clock;
    int frame;
    int horses, guards;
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
    float speed_line_offset, castle_offset;

    int recent[RECENT], n_recent;
    int chunk_count;
    float distance_score;
    float shake_time, shake_intensity, hit_stop, combo_timer, fever_timer, banner_timer;
    int combo_hits;
    SkyPhase last_sky;
    int level;              /* 0-based; a new level with every sky change (25 s) */
    float cruise;           /* current normal speed, easing toward the level's speed */
} G;

#define PLAYER_W 32.0f
#define PLAYER_H 32.0f
#define GRAVITY 1180.0f
#define JUMP_V (-410.0f)
#define DOUBLE_JUMP_V (-365.0f)
#define AIR_JUMPS 2      /* double jump + triple jump */
#define BOUNCE_V (-355.0f)
#define SPRING_V (-530.0f)
#define SLAM_V 560.0f
#define TILE_W 32.0f
#define TILE_H 54.0f
#define RIVER_TOP 12.0f
#define RIVER_H 42.0f

static void trigger_game_over(void);
static void sync_powerup_hud(void);
static bool try_stomp(Entity *e);

/* ---------------------------------------------------------------- spawning helpers */

static Entity *spawn(EType t, float x, float y, float w, float h, float hx, float hy, float hw, float hh)
{
    if (G.ent_count >= MAX_ENTITIES) return NULL;
    Entity *e = &G.ent[G.ent_count++];
    memset(e, 0, sizeof *e);
    e->type = t;
    e->alive = true;
    e->x = x; e->y = y; e->w = w; e->h = h;
    e->px = x; e->py = y;
    e->hx = hx; e->hy = hy; e->hw = hw; e->hh = hh;
    e->base_y = y;
    return e;
}

static void spawn_coin(float x, float y) { spawn(E_COIN, x, y, 20, 20, 2, 2, 16, 16); }
static void spawn_spike(float x, float y) { spawn(E_SPIKE, x, y, 32, 24, 6, 6, 20, 18); }
static void spawn_robot(float x, float y) { spawn(E_ROBOT, x, y, 32, 32, 4, 4, 24, 26); }
static void spawn_flyer(float x, float y, int kind, float amp, float freq, float phase)
{
    Entity *e = spawn(E_DRONE, x, y, 32, 24, 4, 4, 24, 18);
    if (!e) return;
    e->kind = kind;
    e->amp = amp;
    e->freq = freq;
    e->bob = phase;
}
static void spawn_drone(float x, float y) { spawn_flyer(x, y, FLY_DRONE, 10, 4, 0); }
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
        float angle = (2.0f * PI_F * (float)i) / (float)count + (rng_f() - 0.5f) * 0.4f;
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
    G.n_recent = 0;
    G.chunk_count = 0;
    float initial = maxf(TILE_W * 18, g_view.world_w + TILE_W * 2);
    G.seg[G.seg_count++] = (Segment){0, initial};
}

static void coin_arc(float cx, float peak_y, int count, float spread)
{
    peak_y -= (float)rng_int(4) * 9.0f;
    float start = cx - ((float)(count - 1) * spread) / 2.0f;
    float half = maxf(1.0f, (float)(count - 1) / 2.0f);
    for (int i = 0; i < count; i++) {
        float norm = ((float)i - (float)(count - 1) / 2.0f) / half;
        spawn_coin(start + (float)i * spread, peak_y + norm * norm * 16.0f);
    }
}

static bool is_flyer_chunk(int c) { return c == CH_FLUTTER_PASS || c == CH_JELLY_PASS; }

static int pick_chunk(void)
{
    int pool[CH_COUNT + 3], n = 0;
    if (G.chunk_count < 2) {
        static const int early[] = {CH_COIN_WAVE, CH_RIVER_ARC, CH_SPIKE_HURDLE, CH_ROBOT_BOUNCE, CH_SPRING_SKY_TRAIL};
        for (size_t i = 0; i < COUNT_OF(early); i++) pool[n++] = early[i];
    } else {
        int upto = (g_view.run_time < 25) ? CH_DRONE_PATROL : (g_view.run_time < 50) ? CH_SPIKE_DRONE_COMBO : CH_COUNT - 1;
        for (int c = 0; c <= upto; c++) pool[n++] = c;
    }
    if (G.chunk_count >= 2 && g_view.run_time < 50) {
        pool[n++] = CH_FLUTTER_PASS;
        pool[n++] = CH_JELLY_PASS;
        pool[n++] = CH_SKY_RIBBON;
    }
    /* no repeats among the last six; no flyer right after a flyer */
    bool recent_flyer = false;
    for (int i = G.n_recent - 1; i >= 0 && i >= G.n_recent - 2; i--) recent_flyer |= is_flyer_chunk(G.recent[i]);
    int m = 0;
    for (int i = 0; i < n; i++) {
        bool drop = recent_flyer && is_flyer_chunk(pool[i]);
        for (int r = 0; r < G.n_recent && !drop; r++) drop = G.recent[r] == pool[i];
        if (!drop) pool[m++] = pool[i];
    }
    if (m == 0) { pool[0] = CH_COIN_WAVE; m = 1; }
    int chosen = pool[rng_int(m)];
    if (G.n_recent == RECENT) {
        memmove(G.recent, G.recent + 1, sizeof(int) * (RECENT - 1));
        G.n_recent--;
    }
    G.recent[G.n_recent++] = chosen;
    G.chunk_count++;
    return chosen;
}

static void spawn_next_chunk(void)
{
    int chunk = pick_chunk();
    float ss = clampf(g_view.scroll_speed / BASE_SPEED, 1.0f, LEVEL_SPEED_CAP);
    float cur = rightmost_edge();
    float chunk_start = cur;
    const float gy = GROUND_Y;
    /* a little breathing room of varying length between encounters */
    cur = append_ground(cur, (float)rng_int(5) * 14.0f * ss);

    switch (chunk) {
    case CH_FLUTTER_PASS:
    case CH_JELLY_PASS: {
        /* keep the entire sweep on the opposite side of the coin path */
        bool high = rng_bool(), flutter = chunk == CH_FLUTTER_PASS;
        float width = 400 * ss;
        append_ground(cur, width);
        spawn_flyer(cur + width / 2 - 16, high ? 55.0f : 140.0f, flutter ? FLY_FLUTTER : FLY_JELLY,
                    (flutter ? 25.0f : 31.0f) + rng_f() * 5.0f, flutter ? 2.45f : 1.65f, rng_f() * 2.0f * PI_F);
        for (int i = 0; i < 5; i++) {
            float t = (float)i / 4.0f, bend = sinf(t * PI_F) * 18.0f;
            spawn_coin(cur + width * (0.2f + 0.6f * t) - 10, high ? 137 + bend : 62 - bend);
        }
    } break;
    case CH_SKY_RIBBON:
    case CH_COIN_WAVE: {
        bool ribbon = chunk == CH_SKY_RIBBON;
        int count = ribbon ? 8 : 6;
        float width = (ribbon ? 420.0f : 320.0f) * sqrtf(ss);
        append_ground(cur, width);
        float mid = ribbon ? 100.0f : 125 + rng_f() * 32;
        float dir = rng_bool() ? 1.0f : -1.0f;
        float bend = 16 + rng_f() * 16;
        for (int i = 0; i < count; i++) {
            float t = (float)i / (float)(count - 1);
            float dy = ribbon ? 54 * cosf(t * PI_F) : bend * sinf(t * 2 * PI_F);
            spawn_coin(cur + 50 + t * (width - 120), mid + dir * dy);
        }
    } break;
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
    int guard = 0; /* every chunk adds ground, so this terminates; guard anyway */
    while (rightmost_edge() < g_view.world_w + 220 && guard++ < 32) spawn_next_chunk();
}

/* ---------------------------------------------------------------- parallax */

static void fill_layer(Scenery *items, int *n, float spacing, float base_y, float w, float h, bool stagger,
                       float off, bool fixed_width)
{
    static const float scales[7] = {1.0f, 0.66f, 0.84f, 1.16f, 0.74f, 0.94f, 0.58f};
    int needed = (int)ceilf((g_view.world_w + spacing * 2) / spacing);
    if (needed > MAX_SCENERY) needed = MAX_SCENERY;
    while (*n < needed) {
        int i = *n;
        float x = (i == 0) ? off : items[i - 1].x + spacing;
        float scale = scales[i % 7];
        float height = roundf(h * scale);
        float y = stagger ? base_y + (float)((i * 19) % 46) + (float)(i % 3) * 6 : base_y + h - height;
        float width = fixed_width ? w : roundf(w * scale);
        items[(*n)++] = (Scenery){x, y, width, height};
    }
}

static void parallax_coverage(void)
{
    fill_layer(G.clouds, &G.n_clouds, 150, 22, 72, 24, true, 0, false);
    fill_layer(G.mountains, &G.n_mountains, 128, 144, 128, 72, false, 0, true);
    fill_layer(G.palms, &G.n_palms, 130, 136, 40, 80, false, 40, false);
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
    G.castle_offset = fmodf(G.castle_offset + speed * 0.19f * dt, 860.0f);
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

/* ---------------------------------------------------------------- royal escort */

/* The escort is one horse and one guard. It is laid out in royal.dart's coordinates and then
   drawn at 3/4 size around the princess's feet (16, 32), with the horse and guard pulled in
   closer: rx()/ry() map a royal.dart coordinate into party coordinates. */
#define ROYAL_K 0.75f
#define HORSE_SHIFT (-3.0f)
#define GUARD_SHIFT (-5.0f)
static float rx(float x, float shift) { return 16.0f + ROYAL_K * (x - 16.0f) + shift; }
static float ry(float y) { return 32.0f - ROYAL_K * (32.0f - y); }

/* royal.dart's unscaled positions */
static float horse_left0(void) { return 34.0f; }
static float guard_left0(int horses) { return 34.0f + (float)horses * 36.0f + 2.0f; }

/* x just in front of the party (royal.dart RoyalArt.front), in party coordinates */
static float royal_front(int horses, int guards)
{
    if (guards > 0) return rx(guard_left0(horses) + 24.0f, GUARD_SHIFT);
    if (horses > 0) return rx(horse_left0() + 36.0f, HORSE_SHIFT);
    return 34.0f;   /* the princess alone is not scaled */
}

static void restore_escort(void)
{
    int level = g_save.princess_mode ? daily_court_level() : 0;   /* no escort in classic mode */
    G.pl.horses = level >= 1 ? 1 : 0;
    G.pl.guards = level >= 2 ? 1 : 0;
}

/* ---------------------------------------------------------------- player */

static float player_anchor_x(void) { return minf(84.0f, g_view.world_w * 0.22f); }

static void player_reset(void)
{
    Player *p = &G.pl;
    memset(p, 0, sizeof *p);
    p->x = player_anchor_x();
    p->y = GROUND_Y - PLAYER_H;
    restore_escort();
    p->grounded = true;
    p->air_jumps = AIR_JUMPS;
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
        p->air_jumps = AIR_JUMPS;
        p->sx = 0.80f; p->sy = 1.24f;
        spawn_dust();
        audio_play(SFX_JUMP);
        return;
    }
    if (p->air_jumps > 0) {
        p->vy = DOUBLE_JUMP_V;
        p->air_jumps--;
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
    p->air_jumps = AIR_JUMPS;
    p->air_chain++;
    p->sx = 0.82f; p->sy = 1.22f;
}

static void player_spring(void)
{
    Player *p = &G.pl;
    p->vy = SPRING_V;
    p->grounded = false;
    p->slamming = false;
    p->air_jumps = AIR_JUMPS;
    p->sx = 0.74f; p->sy = 1.30f;
    spawn_dust();
    audio_play(SFX_SPRING);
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
        p->air_jumps = AIR_JUMPS;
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

/* Does a hazard moving from `a` to `b` (party coordinates) touch `t` during the frame?
   Intersects the horizontal and vertical overlap intervals (player.dart _crosses). */
static bool sweep_axis(float v, float delta, float lo, float hi, float *enter, float *leave)
{
    if (fabsf(delta) < 1e-8f) return v > lo && v < hi;
    float a = (lo - v) / delta, b = (hi - v) / delta;
    *enter = maxf(*enter, minf(a, b));
    *leave = minf(*leave, maxf(a, b));
    return *enter < *leave;
}

static bool crosses(Box a, Box b, Box t)
{
    float enter = 0, leave = 1;
    float aw = a.r - a.l, ah = a.b - a.t;
    return sweep_axis(a.l, b.l - a.l, t.l - aw, t.r, &enter, &leave) &&
           sweep_axis(a.t, b.t - a.t, t.t - ah, t.b, &enter, &leave);
}

/* Only the forward face of each guard intercepts; a hazard past the shields can still
   reach the party from above or below. */
static bool blocked(Box a, Box b)
{
    const Player *p = &G.pl;
    for (int row = 0; row < p->guards; row++) {
        float face = royal_front(p->horses, row + 1) - 2;
        if (a.l < face || b.l > face || b.l >= a.l) continue;
        float t = (a.l - face) / (a.l - b.l);
        float top = a.t + (b.t - a.t) * t;
        if (top < ry(31.0f - (float)row * 16) && top + (a.b - a.t) > ry(2.0f - (float)row * 16)) return true;
    }
    return false;
}

static void impact(float wx, float wy, bool was_blocked)
{
    audio_play(was_blocked ? SFX_STOMP : SFX_SHIELD_BREAK);
    float_text(wx, maxf(12.0f, wy - 19), C_GOLD_BRIGHT, was_blocked ? "BLOCK!" : "HORSE RETREATS");
    static const u32 c[] = {C_GOLD_BRIGHT, C_WHITE};
    burst(wx, wy, c, 2, 10, 120, 0.4f, 110, 4);
}

static const Sprite *hazard_sprite(const Entity *e)
{
    switch (e->type) {
    case E_ROBOT: return &g_art.robot[0];
    case E_CHARGER: return &g_art.charger[0];
    case E_DRONE:
        return e->kind == FLY_FLUTTER ? &g_art.flutter[e->frame & 1]
             : e->kind == FLY_JELLY ? &g_art.jelly[e->frame & 1] : &g_art.drone[e->frame & 1];
    default: return &g_art.spikes;
    }
}

/* A blocked hazard is replaced by a spinning visual that cannot hit again. */
static void repel(Entity *e)
{
    float cx = e->x + e->w / 2, cy = e->y + e->h / 2;
    const Sprite *s = hazard_sprite(e);
    float w = e->w, h = e->h, x = e->x, y = e->y;
    e->alive = false;
    Entity *r = spawn(E_REPELLED, cx, cy, w, h, 0, 0, 0, 0);
    if (r) {
        r->sprite = s;
        r->sx0 = cx;
        r->sy0 = cy;
        r->travel = maxf(220.0f, g_view.world_w - x + 40);
        r->rise = minf(106.0f, y * 0.62f);
    }
    impact(cx, cy, true);
}

static void take_hit(float hit_x)
{
    Player *p = &G.pl;
    if (p->has_shield) {
        p->has_shield = false;
        p->invuln = daily_shield_invuln();
        sync_powerup_hud();
        audio_play(SFX_SHIELD_BREAK);
        static const u32 c[] = {C_ACCENT_CYAN, C_WHITE};
        burst(p->x + PLAYER_W / 2, p->y + PLAYER_H / 2, c, 2, 10, 160, 0.4f, 140, 4);
        return;
    }
    if (p->horses > 0) {
        p->horses--;
        p->invuln = 1.15f;
        impact(hit_x, p->y + 14, false);
        return;
    }
    trigger_game_over();
}

static bool is_hazard(const Entity *e)
{
    return e->type == E_SPIKE || e->type == E_ROBOT || e->type == E_DRONE || e->type == E_CHARGER;
}

/* player.dart _defend: swept test of every moving hazard against the whole party */
static void defend(float old_y)
{
    Player *p = &G.pl;
    bool riding = p->horses > 0;
    Box princess = riding ? (Box){6, -13, 27, 19} : (Box){6, 4, 26, 30};
    Box coach = {rx(-8, 0), ry(16), rx(40, 0), 31};   /* the carriage body: matters now that the party can land on spikes */
    float front = royal_front(p->horses, p->guards);
    for (int i = 0; i < G.ent_count; i++) {
        Entity *e = &G.ent[i];
        if (!e->alive || !is_hazard(e)) continue;
        Box a = {e->px + 5 - p->x, e->py + 5 - old_y, e->px + e->w - 5 - p->x, e->py + e->h - 5 - old_y};
        Box b = {e->x + 5 - p->x, e->y + 5 - p->y, e->x + e->w - 5 - p->x, e->y + e->h - 5 - p->y};
        if (minf(a.l, b.l) > front || maxf(a.r, b.r) < 0) continue;
        if (blocked(a, b)) { repel(e); continue; }
        if (p->invuln > 0 || p->dash > 0) continue;
        bool hit = crosses(a, b, princess) || (riding && crosses(a, b, coach));
        for (int k = 0; !hit && k < p->horses; k++) {
            float l = horse_left0() + (float)k * 36;
            hit = crosses(a, b, (Box){rx(l + 5, HORSE_SHIFT), ry(9), rx(l + 27, HORSE_SHIFT), ry(26)}) ||
                  crosses(a, b, (Box){rx(l + 21, HORSE_SHIFT), ry(4), rx(l + 34, HORSE_SHIFT), ry(16)});
        }
        if (hit) {
            if (try_stomp(e)) continue;
            e->alive = false;
            take_hit(e->x + e->w / 2);
            if (g_view.state != GS_PLAYING) return;
        }
    }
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

    if (g_view.state == GS_START || g_view.state == GS_PLAYING) p->clock += dt;
    if (g_view.state == GS_START) {
        restore_escort();
        advance_anim(dt, 0.11f);
        return;
    }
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

    float old_y = p->y, prev_bottom = p->y + PLAYER_H;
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
    defend(old_y);
    if (g_view.state != GS_PLAYING) return;

    if (p->horses == 0 && (g_view.fever || p->slamming || p->dash > 0 || p->vy < -420)) {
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
        p->dash = DASH_TIME;
        show_banner("ROCKET DASH!");
        float_text(wx, wy - 8, C_GOLD_BRIGHT, "DASH!");
    }
    sync_powerup_hud();
    audio_play(SFX_POWERUP);
}

static void bank_run(void)
{
    if (g_view.score > g_save.best_score) g_save.best_score = g_view.score;
    g_view.last_bonus = daily_record_run(g_view.coins, g_view.stomps, g_view.score, g_view.max_combo,
                                         g_view.new_ms, &g_view.new_ms_count);
}

static void trigger_game_over(void)
{
    if (g_view.state == GS_GAMEOVER) return;
    g_view.state = GS_GAMEOVER;
    audio_stop_all();
    trigger_shake(0.24f, 5.0f);
    audio_play(SFX_GAME_OVER);
    bank_run();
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

static void collect_coin_entity(Entity *e)
{
    if (e->done || g_view.state != GS_PLAYING) return;
    e->done = true;
    collect_coin(e->x + e->w / 2, e->y);
    static const u32 c[] = {C_GOLD_BRIGHT, C_WHITE, C_GOLD_MID};
    burst(e->x + e->w / 2, e->y + e->h / 2, c, 3, 8, 260, 0.35f, 130, 4);
    e->alive = false;
}

static void entity_update(Entity *e, float dt)
{
    if (e->type == E_REPELLED) {   /* runs in every unpaused state, like the original */
        e->timer += dt;
        float t = minf(1.0f, e->timer / 0.85f);
        e->x = e->sx0 + e->travel * t;
        e->y = e->sy0 - e->rise * 4 * t * (1 - t) - 25 * t;
        if (t >= 1) e->alive = false;
        return;
    }
    if (g_view.state != GS_PLAYING) return;
    float sp = g_view.scroll_speed;
    const Player *p = &G.pl;
    e->px = e->x;
    e->py = e->y;
    switch (e->type) {
    case E_COIN:
        /* riders collect coins with the horses' reach */
        if (p->horses > 0 && e->x + e->w > p->x + PLAYER_W && e->x < p->x + royal_front(p->horses, 0) &&
            e->y + e->h > p->y + 4 && e->y < p->y + 30) {
            collect_coin_entity(e);
            return;
        }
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
        e->bob += dt;
        e->y = e->base_y - 4 * maxf(0.0f, sinf(e->bob * 4.2f)); /* a four-pixel hop, then a rest */
        check_near_miss(e);
        if (e->x + e->w < -32) { e->alive = false; return; }
        tick_anim(e, dt, 0.16f, 2);
        break;
    case E_DRONE:
        e->x -= (sp + (e->kind == FLY_DRONE ? 42.0f : 0.0f)) * dt;
        e->bob += dt * e->freq;
        e->y = e->base_y + sinf(e->bob) * e->amp;
        check_near_miss(e);
        if (e->x + e->w < -32) { e->alive = false; return; }
        tick_anim(e, dt, e->kind == FLY_DRONE ? 0.08f : e->kind == FLY_FLUTTER ? 0.14f : 0.32f, 2);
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
    default:
        break;
    }
}

/* Landing on an enemy from above (or touching it while dashing) defeats it and bounces the
   party up. Side and underneath contact is damage, handled by defend(). */
static bool try_stomp(Entity *e)
{
    const Player *p = &G.pl;
    if (e->done || g_view.state != GS_PLAYING) return false;
    int bonus;
    float depth, speed;
    const u32 *colors;
    static const u32 cr[] = {C_WHITE, C_STEEL, C_STEEL_DARK};
    static const u32 cd[] = {C_WHITE, C_GOLD_BRIGHT, C_STEEL};
    static const u32 cc[] = {C_ACCENT_RED, C_GOLD_BRIGHT, C_WHITE};
    switch (e->type) {
    case E_ROBOT: bonus = 50; depth = 0.72f; speed = 95; colors = cr; break;
    case E_DRONE: bonus = 75; depth = 0.78f; speed = 105; colors = cd; break;
    case E_CHARGER: bonus = 80; depth = 0.78f; speed = 110; colors = cc; break;
    default: return false;
    }
    if (!(p->dash > 0 || (p->vy > 0 && (p->y + PLAYER_H) <= (e->y + e->h * depth)))) return false;
    e->done = true;
    e->grazed = true;
    player_bounce();
    defeat_robot(e->x + e->w / 2, e->y, bonus);
    burst(e->x + e->w / 2, e->y + e->h / 2, colors, 3, 10, -40, 0.42f, speed, 6);
    e->alive = false;
    return true;
}

static void entity_collide(Entity *e)
{
    switch (e->type) {
    case E_COIN:
        collect_coin_entity(e);
        break;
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
        e->grazed = true;
        break;
    case E_ROBOT:
    case E_DRONE:
    case E_CHARGER:
        e->grazed = true;
        try_stomp(e);
        break;
    case E_SPRING:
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
            if (g_view.state != GS_PLAYING) return;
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
    G.level = 0;
    G.cruise = BASE_SPEED;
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

void game_bank_and_menu(void)
{
    if (g_view.state != GS_PAUSED) return;
    g_view.state = GS_GAMEOVER;
    bank_run();
    game_to_menu();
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

void game_set_sfx_volume(int percent, bool commit)
{
    g_save.sfx_volume = clampi((percent + 2) / 5 * 5, 0, 100);
    audio_set_sfx_volume(g_save.sfx_volume);
    if (!commit) return;
    if (g_save.sfx_volume == 0) audio_stop_all();
    else audio_play(SFX_COIN);
    save_write();
}

void game_toggle_music(void)
{
    g_save.music_on = !g_save.music_on;
    audio_music_enable(g_save.music_on);
    save_write();
}

void game_set_music_volume(int percent, bool commit)
{
    g_save.music_volume = clampi((percent + 2) / 5 * 5, 0, 100);
    audio_set_music_volume(g_save.music_volume);
    if (commit) save_write();
}

/* Shop mode button: buys princess mode the first time, then switches between the modes. */
void game_toggle_mode(void)
{
    if (g_view.state != GS_START) return;
    if (!g_save.princess_owned) {
        if (!daily_buy_princess()) return;
        audio_play(SFX_POWERUP);
        g_save.princess_mode = true;
    } else {
        g_save.princess_mode = !g_save.princess_mode;
    }
    art_load_hero(g_save.skin);
    player_reset();
    save_write();
}

#ifdef RUNNY_PADSIM
void game_debug_skip(void) { if (g_view.state == GS_PLAYING) { g_view.run_time += 25.0f; G.pl.invuln = 30.0f; } }
void game_debug_dash(void) { if (g_view.state == GS_PLAYING) activate_powerup(PU_DASH, G.pl.x, G.pl.y); }
#endif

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
        G.level++;
        char b[32];
        snprintf(b, sizeof b, "%s LEVEL %d", phase == SKY_DAY ? "DAYBREAK!" : phase == SKY_SUNSET ? "SUNSET!" : "NIGHTFALL!",
                 G.level + 1);
        show_banner(b);
    }

    /* normal speed: +15 % per level (compounding), reached over about a second */
    float target = BASE_SPEED * minf(powf(LEVEL_SPEED_STEP, (float)G.level), LEVEL_SPEED_CAP);
    G.cruise = minf(target, G.cruise + target * 0.15f * dt);
    g_view.scroll_speed = G.pl.dash > 0 ? G.cruise * 1.45f : G.cruise;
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
    /* Sub-step so the swept tests and contacts stay reliable at low frame rates. */
    int n = (int)ceilf(dt / (1.0f / 120.0f));
    if (n < 1) n = 1;
    float h = dt / (float)n;
    for (int i = 0; i < n; i++) step(h);
}

/* ---------------------------------------------------------------- world rendering */

static float s_cam_x, s_cam_y;

static int wx(float x) { return (int)lroundf((x - s_cam_x) * FB_SCALE); }
static int wy(float y) { return (int)lroundf((y - s_cam_y) * FB_SCALE); }

static void world_rect(float x, float y, float w, float h, u32 color, int alpha)
{
    int x0 = wx(x), y0 = wy(y);
    fb_rect_blend(x0, y0, wx(x + w) - x0, wy(y + h) - y0, color, alpha);
}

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

static u32 lerp_color(u32 a, u32 b, float t)
{
    return color_mix(a, b, (int)lroundf(clampf(t, 0, 1) * 256.0f));
}

/* parallax_bg.dart _castle: three pink towers with flags, lit windows at night */
static void draw_castle(float x, SkyPhase phase)
{
    bool night = phase == SKY_NIGHT;
    u32 wall = night ? 0xFF736CA6u : 0xFFEEE0EEu;
    u32 shade = night ? 0xFF514987u : 0xFFB5ADDBu;
    u32 roof = night ? 0xFFAE6CAAu : 0xFFCE719Fu;
    u32 glass = night ? 0xFFFFDF93u : 0xFF796EACu;
    static const float towers[3][3] = {{25, 112, 22}, {0, 141, 16}, {54, 133, 16}};
    for (int k = 0; k < 3; k++) {
        if (k == 1) {  /* the wall and its battlements go between the centre tower and the side ones */
            world_rect(x + 8, 157, 58, 59, shade, 255);
            for (float a = 10; a < 68; a += 8) world_rect(x + a, 151, 5, 6, shade, 255);
        }
        float left = towers[k][0], top = towers[k][1], width = towers[k][2];
        world_rect(x + left, top, width, 216 - top, wall, 255);
        world_rect(x + left + width - 5, top, 5, 216 - top, shade, 255);
        float mid = left + width / 2;
        for (int i = 0; i < 6; i++) {
            float half = (width / 2 + 2) * (float)(6 - i) / 6.0f;
            world_rect(x + mid - half, top - 4.0f * (float)(i + 1), half * 2, 4, roof, 255);
            world_rect(x + mid, top - 4.0f * (float)(i + 1), half, 4, 0xFF342376u, 0x44);
        }
        world_rect(x + mid - 1, top - 36, 2, 12, shade, 255);
        world_rect(x + mid + 1, top - 36, 10, 4, roof, 255);
        world_rect(x + mid + 1, top - 32, 6, 2, roof, 255);
        for (float y = top + 6; y < 200; y += 16) {
            world_rect(x + mid - 3, y, 4, 8, glass, 255);
            world_rect(x + mid - 2, y - 2, 2, 2, glass, 255);
        }
    }
}

static void render_parallax(void)
{
    SkyPhase phase = game_sky_phase();
    bool winter = g_save.winter;
    u32 sky, horizon, glow;
    if (phase == SKY_DAY) { sky = winter ? C_WINTER_SKY : C_SKY; horizon = winter ? C_WINTER_HORIZON : C_SKY_DEEP; glow = 0xFFFFF2DAu; }
    else if (phase == SKY_SUNSET) { sky = winter ? C_WINTER_SUNSET_SKY : C_SUNSET_SKY; horizon = winter ? C_WINTER_SUNSET_HORIZON : C_SUNSET_HORIZON; glow = 0xFFFFC697u; }
    else { sky = C_NIGHT_SKY; horizon = winter ? C_WINTER_NIGHT_HORIZON : C_NIGHT_HORIZON; glow = 0xFF9283CFu; }

    float W = g_view.world_w;
    for (int i = 0; i < 18; i++) world_rect(0, (float)i * 12, W, 12, lerp_color(sky, glow, (float)i / 22.0f), 255);
    world_rect(0, 180, W, 36, horizon, 255);

    /* sun (or moon): a stepped disc */
    static const float halves[11] = {6, 10, 13, 15, 16, 16, 16, 15, 13, 10, 6};
    float sun_x = roundf(W * 0.72f), sun_y = phase == SKY_SUNSET ? 107.0f : 56.0f;
    u32 disc = phase == SKY_NIGHT ? 0xFFFFF5DFu : 0xFFFFE7A2u;
    for (int i = 0; i < 11; i++) world_rect(sun_x - halves[i], sun_y + (float)i * 3, halves[i] * 2, 3, disc, 255);
    if (winter) world_rect(0, GROUND_Y - 4, W, 4, C_MTN_CAP, 255);

    if (phase == SKY_NIGHT) {
        static const float stars[][2] = {{32, 22}, {95, 44}, {156, 18}, {220, 56}, {284, 28},
                                         {348, 48}, {412, 20}, {468, 38}, {532, 24}, {600, 52}};
        for (size_t i = 0; i < COUNT_OF(stars); i++)
            if (stars[i][0] < W) world_rect(stars[i][0], stars[i][1], 2, 2, C_WHITE, 255);
    }
    for (int i = 0; i < G.n_clouds; i++) {
        Scenery *c = &G.clouds[i];
        draw_sprite(&g_art.cloud, roundf(c->x), c->y, c->w, c->h);
    }
    for (float x = 214 - G.castle_offset; x < W; x += 860)
        if (x > -72) draw_castle(roundf(x), phase);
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
            if (f->x < W) world_rect(roundf(f->x), roundf(f->y), f->size, f->size, C_WHITE, 255);
        }
    if (g_view.state == GS_PLAYING && (g_view.scroll_speed > 290 || g_view.fever)) {
        for (int i = 0; i < 4; i++) {
            float lx = W - fmodf(G.speed_line_offset + (float)i * 95, W + 60);
            float ly = 28.0f + (float)i * 44.0f;
            world_rect(roundf(lx), ly, 26, 2, C_WHITE, 0x55);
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
    case E_DRONE: draw_sprite(hazard_sprite(e), e->x, e->y, e->w, e->h); break;
    case E_CHARGER: draw_sprite(&g_art.charger[e->frame & 1], e->x, e->y, e->w, e->h); break;
    case E_SPRING: draw_sprite(&g_art.spring[e->extended ? 1 : 0], e->x, e->y, e->w, e->h); break;
    case E_PLATFORM: draw_tiles(&g_art.platform, e->x, e->y, e->w, 32, e->h); break;
    case E_BRIDGE: {
        float shake = 0;
        if (e->triggered && !e->fallen) shake = (((int)floorf(e->timer * 60)) % 2 == 0) ? 1.0f : -1.0f;
        draw_tiles(&g_art.bridge, e->x + shake, e->y, e->w, 24, e->h);
    } break;
    case E_REPELLED: {
        float t = minf(1.0f, e->timer / 0.85f), scale = 1 - 0.92f * t;
        fb_blit_rot(e->sprite, (e->x - s_cam_x) * FB_SCALE, (e->y - s_cam_y) * FB_SCALE,
                    e->w * scale * FB_SCALE, e->h * scale * FB_SCALE, t * 3 * PI_F);
    } break;
    }
}

/* pixel_art.dart drawStarlight: six pulsing twinkles around the Starlight skin.
   (fx, fy, side) are framebuffer pixels; `unit` is fb pixels per sprite pixel. */
void draw_starlight(float fx, float fy, float side, float unit, float time)
{
    static const float pts[6][2] = {{0.01f, 0.22f}, {0.96f, 0.46f}, {0.14f, 0.77f}, {0.85f, 0.83f}, {0.53f, 0.02f}, {0.50f, 0.80f}};
    for (int i = 0; i < 6; i++) {
        float pulse = (1 + sinf(time * 5 + (float)i * 2.35f)) / 2;
        float dx = fx + side * pts[i][0], dy = fy + side * pts[i][1];
        float r = side * (0.028f + 0.07f * pulse);
        u32 c = (i % 2 == 0) ? 0xFF96FFFFu : 0xFFFFF3AFu;
        int a = (int)lroundf((0.25f + 0.75f * pulse) * 255);
        float thin = 1.2f * unit;
        fb_rect_blend((int)lroundf(dx - r), (int)lroundf(dy - thin / 2), (int)lroundf(2 * r), (int)lroundf(thin), c, a);
        fb_rect_blend((int)lroundf(dx - thin / 2), (int)lroundf(dy - 1.2f * r), (int)lroundf(thin), (int)lroundf(2.4f * r), c, a);
        float dot = 1.8f * unit;
        fb_rect((int)lroundf(dx - dot / 2), (int)lroundf(dy - dot / 2), (int)lroundf(dot), (int)lroundf(dot), C_WHITE);
    }
}

/* Stroked rounded rectangle (stroke centred on the edge, like Canvas.drawRRect). */
static void round_frame(float l, float t, float r, float b, float radius, float stroke, u32 color, int alpha)
{
    float h = stroke / 2;
    float ol = l - h, ot = t - h, or_ = r + h, ob = b + h, orad = radius + h;
    float il = l + h, it = t + h, ir = r - h, ib = b - h, irad = maxf(0, radius - h);
    for (int y = (int)floorf(ot); y < (int)ceilf(ob); y++) {
        float cy = (float)y + 0.5f;
        if (cy < ot || cy >= ob) continue;
        float oin = 0;  /* outer inset at this row */
        if (cy < ot + orad) { float d = ot + orad - cy; oin = orad - sqrtf(maxf(0, orad * orad - d * d)); }
        else if (cy > ob - orad) { float d = cy - (ob - orad); oin = orad - sqrtf(maxf(0, orad * orad - d * d)); }
        int x0 = (int)lroundf(ol + oin), x1 = (int)lroundf(or_ - oin);
        if (cy < it || cy >= ib) { fb_rect_blend(x0, y, x1 - x0, 1, color, alpha); continue; }
        float iin = 0;
        if (cy < it + irad) { float d = it + irad - cy; iin = irad - sqrtf(maxf(0, irad * irad - d * d)); }
        else if (cy > ib - irad) { float d = cy - (ib - irad); iin = irad - sqrtf(maxf(0, irad * irad - d * d)); }
        int i0 = (int)lroundf(il + iin), i1 = (int)lroundf(ir - iin);
        fb_rect_blend(x0, y, i0 - x0, 1, color, alpha);
        fb_rect_blend(i1, y, x1 - i1, 1, color, alpha);
    }
}

/* royal.dart rect at 3/4 scale; (x, y, w, h) in royal.dart coordinates */
static void royal_rect(float ox, float oy, float x, float y, float w, float h, float shift, u32 color)
{
    world_rect(ox + rx(x, shift), oy + ry(y), w * ROYAL_K, h * ROYAL_K, color, 255);
}

/* royal.dart RoyalArt.draw (one horse, one guard), in party coordinates (origin = player top-left) */
static void draw_royal(float ox, float oy, int horses, int guards, float t)
{
    if (horses == 0 && guards == 0) return;
    const u32 K = 0xFF21162Fu, F = 0xFFFFACD4u, M = 0xFF7CEDDEu, W = 0xFFFFFAF0u, D = 0xFF7183ABu, C = 0xFFC7D9EDu;
    if (horses > 0) {
        royal_rect(ox, oy, 30, 18, 26, 4, 0, K);   /* harness pole */
        royal_rect(ox, oy, 30, 19, 26, 2, 0, F);
        /* 36x8 keeps the 24x8 coach on whole 3x2 framebuffer pixels */
        draw_sprite(&g_art.coach, ox + rx(-8, 0), oy + ry(16), 36, 8);
        for (int i = 0; i < 4; i++) {  /* a soft trail of starlight powers the coach */
            float phase = fmodf(t * 0.75f + (float)i / 4, 1.0f);
            float x = -10 - roundf(phase * 28);
            float y = 21 + roundf(sinf(phase * PI_F * 2 + (float)i * 2) * 7);
            float r = 1 + roundf(sinf(phase * PI_F) * 2);
            royal_rect(ox, oy, x - r, y, 2 * r + 1, 1, 0, (i % 2 == 0) ? M : F);
            royal_rect(ox, oy, x, y - r, 1, 2 * r + 1, 0, W);
        }
        float x = horse_left0();
        float phase = t * 13;
        float y = roundf(sinf(phase * 2));
        for (int j = 0; j < 4; j++) {
            float root = x + (j < 2 ? 8.0f : 20.0f) + (float)(j % 2) * 2;
            float stride = roundf(sinf(phase + (float)j * PI_F + (j < 2 ? 0.0f : PI_F / 2)) * 4);
            royal_rect(ox, oy, root, 22 + y, 4, 5, HORSE_SHIFT, K);
            royal_rect(ox, oy, root + stride / 2, 25 + y, 4, 4, HORSE_SHIFT, (j % 2 == 0) ? D : C);
            royal_rect(ox, oy, root + stride, 28 + y, 5, 3, HORSE_SHIFT, K);
        }
        /* 28.5x19.5 = the 19x13 horse at exactly 3 framebuffer pixels per sprite pixel */
        draw_sprite(&g_art.horse, ox + rx(x, HORSE_SHIFT), oy + ry(y), 28.5f, 19.5f);
        /* 9x9 wheels = 2 framebuffer pixels per sprite pixel, centred where royal.dart puts them */
        draw_sprite(&g_art.wheel, ox + rx(1.75f, 0) - 4.5f, oy + ry(26.75f) - 4.5f, 9, 9);
        draw_sprite(&g_art.wheel, ox + rx(30.75f, 0) - 4.5f, oy + ry(26.75f) - 4.5f, 9, 9);
    }
    if (guards > 0) {
        float x = guard_left0(horses);
        float stepv = roundf(sinf(t * 16));
        royal_rect(ox, oy, x + 5 + stepv * 2, 26, 6, 6, GUARD_SHIFT, K);
        royal_rect(ox, oy, x + 12 - stepv * 2, 26, 6, 6, GUARD_SHIFT, K);
        /* 18x24 = the 12x16 guard at 3 framebuffer pixels per sprite pixel */
        draw_sprite(&g_art.guard, ox + rx(x, GUARD_SHIFT), oy + ry(fabsf(stepv)), 18, 24);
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

    if (!g_save.princess_mode) {  /* classic runner: tumbling flips in the air, blink while invulnerable */
        bool blink_hidden = p->invuln > 0 && (((int)floorf(p->invuln * 18)) % 2 == 0);
        if (!blink_hidden) {
            const Sprite *s = p->grounded ? &g_art.hero_run[p->frame & 3] : &g_art.hero_flip[p->frame & 3];
            float w = PLAYER_W * p->sx, h = PLAYER_H * p->sy;
            float cx = p->x + PLAYER_W / 2, bottom = p->y + PLAYER_H;
            draw_sprite(s, cx - w / 2, bottom - h, w, h);
        }
        if (p->has_shield) fb_frame(wx(p->x - 2), wy(p->y - 2), 36 * FB_SCALE, 36 * FB_SCALE, 2 * FB_SCALE, C_ACCENT_CYAN);
        return;
    }
    bool riding = p->horses > 0;
    float top = riding ? -19.0f : 0.0f, side = riding ? 40.0f : PLAYER_W;  /* she sits on the smaller coach */
    draw_royal(p->x, p->y, p->horses, p->guards, p->clock);
    const Sprite *s = (p->grounded && !riding) ? &g_art.hero_run[p->frame & 3] : &g_art.hero_idle;
    float left = p->x + (PLAYER_W - side) / 2;
    if (riding) {
        draw_sprite(s, left, p->y + top, side, side);
    } else {  /* squash and stretch around the feet */
        float w = PLAYER_W * p->sx, h = PLAYER_H * p->sy;
        float cx = p->x + PLAYER_W / 2, bottom = p->y + PLAYER_H;
        draw_sprite(s, cx - w / 2, bottom - h, w, h);
    }
    if (hero_skin(g_save.skin)->sparkles)
        draw_starlight((left - s_cam_x) * FB_SCALE, (p->y + top - s_cam_y) * FB_SCALE, side * FB_SCALE, FB_SCALE, p->clock);
    if (p->has_shield || p->invuln > 0) {
        round_frame((left - 3 - s_cam_x) * FB_SCALE, (p->y + top - 2 - s_cam_y) * FB_SCALE,
                    (left + side + 3 - s_cam_x) * FB_SCALE, (p->y + PLAYER_H + 2 - s_cam_y) * FB_SCALE,
                    9 * FB_SCALE, 2 * FB_SCALE, p->has_shield ? C_ACCENT_CYAN : C_WHITE, p->has_shield ? 255 : 128);
    }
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
