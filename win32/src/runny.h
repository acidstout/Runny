/*
 * Runny for Windows - native Win32 port of "Runny: Pixel Endless Runner".
 * Original Flutter/Flame game (c) sidhant947, GPL-3.0. This port is GPL-3.0 too.
 *
 * Shared declarations. Pure C17, Win32 + GDI + winmm only.
 */
#ifndef RUNNY_H
#define RUNNY_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

typedef uint32_t u32;
typedef uint8_t u8;

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }
static inline int sat_add(int a, int b) /* saturating add for scores/coins */
{
    long long r = (long long)a + (long long)b;
    if (r > 2000000000LL) r = 2000000000LL;
    if (r < -2000000000LL) r = -2000000000LL;
    return (int)r;
}

/* ---------------------------------------------------------------- world */
#define WORLD_H     270.0f
#define GROUND_Y    216.0f
#define BASE_SPEED  190.0f
#define MAX_SPEED   410.0f

/* The framebuffer is 2 fb pixels per world unit; width follows the window aspect. */
#define FB_SCALE  2
#define FB_H      540
#define FB_W_MIN  720
#define FB_W_MAX  1280

/* ---------------------------------------------------------------- palette (0xAARRGGBB) */
#define C_SKY            0xFF1898FFu
#define C_SKY_DEEP       0xFF0E6BD8u
#define C_GRASS_BRIGHT   0xFF68E830u
#define C_GRASS_MID      0xFF28B020u
#define C_GRASS_DARK     0xFF106818u
#define C_DIRT_ORANGE    0xFFD86818u
#define C_DIRT_BROWN     0xFF883808u
#define C_DIRT_DARK      0xFF582000u
#define C_PANEL_BG       0xFF1A2444u
#define C_ACCENT_CYAN    0xFF60E8FFu
#define C_ACCENT_RED     0xFFE83030u
#define C_GOLD_BRIGHT    0xFFFFF040u
#define C_GOLD_MID       0xFFF8B000u
#define C_GOLD_DARK      0xFFA85800u
#define C_ROBOT_RED      0xFFE02828u
#define C_ROBOT_DARK     0xFF701018u
#define C_STEEL          0xFFB8C8D8u
#define C_STEEL_DARK     0xFF586878u
#define C_WHITE          0xFFFFFFFFu
#define C_BLACK          0xFF101018u
#define C_CLOUD_LIGHT    0xFFF8FCFFu
#define C_CLOUD_SHADOW   0xFFA8D8FFu
#define C_MTN_LIGHT      0xFF3890D8u
#define C_MTN_DARK       0xFF205898u
#define C_MTN_CAP        0xFFD8F0FFu
#define C_TRUNK          0xFF984818u
#define C_TRUNK_DARK     0xFF602808u
#define C_SUNSET_SKY     0xFFE86830u
#define C_SUNSET_HORIZON 0xFFB83848u
#define C_NIGHT_SKY      0xFF141840u
#define C_NIGHT_HORIZON  0xFF282868u
#define C_WINTER_SKY     0xFF5FA8E8u
#define C_WINTER_HORIZON 0xFFD6EEFFu
#define C_WINTER_SUNSET_SKY     0xFF9868A8u
#define C_WINTER_SUNSET_HORIZON 0xFFE0C8E8u
#define C_WINTER_NIGHT_HORIZON  0xFF385088u

/* ---------------------------------------------------------------- framebuffer + drawing */
typedef struct {
    u32 *px;      /* top-down, 0x00RRGGBB, stride == w */
    int w, h;
    int cx0, cy0, cx1, cy1; /* clip rect, half-open */
} Framebuffer;

extern Framebuffer g_fb;

typedef struct {
    int w, h;
    const u32 *px; /* alpha is 0x00 (transparent) or 0xFF */
} Sprite;

void fb_init(void);
void fb_set_width(int w);
void fb_clip_reset(void);
void fb_clip(int x0, int y0, int x1, int y1);
void fb_fill(u32 color);
void fb_rect(int x, int y, int w, int h, u32 color);
void fb_rect_blend(int x, int y, int w, int h, u32 color, int alpha);
void fb_frame(int x, int y, int w, int h, int t, u32 color);
/* Nearest-neighbour scaled blit. tint_a 0 = none; alpha 255 = opaque. */
void fb_blit(const Sprite *s, int dx, int dy, int dw, int dh, u32 tint, int tint_a, int alpha);
u32 color_mix(u32 a, u32 b, int t /*0..256 toward b*/);

/* Bitmap font: bold 5x7 glyphs, scale p => cap height 7p, advance 7p. */
void font_init(void);
int  text_width(const char *s, int p);
void text_draw(int x, int y, int p, u32 color, const char *s);
void text_draw_shadow(int x, int y, int p, u32 color, u32 shadow, int off, const char *s);

/* ---------------------------------------------------------------- art */
enum { SKIN_COUNT = 8 };

typedef struct {
    const char *id;
    const char *name;
    u32 body, highlight, shadow, accent, shoe;
    int cost;
} HeroSkin;

extern const HeroSkin g_skins[SKIN_COUNT];

typedef struct {
    Sprite hero_run[4], hero_flip[4];
    Sprite hero_preview[SKIN_COUNT];
    Sprite coin[4], robot[2], drone[2], charger[2], spring[2];
    Sprite platform, bridge, shield_item, magnet_item, dash_item, spikes;
    Sprite ground, water, cloud, mountain, palm, pine, mini_coin;
} ArtBank;

extern ArtBank g_art;

bool art_init(int skin);
void art_load_hero(int skin);

/* ---------------------------------------------------------------- audio */
typedef enum {
    SFX_COIN, SFX_JUMP, SFX_DOUBLE_JUMP, SFX_STOMP, SFX_SPRING, SFX_POWERUP,
    SFX_SHIELD_BREAK, SFX_GAME_OVER, SFX_SLAM, SFX_FEVER, SFX_COUNT
} SfxId;

void audio_init(HINSTANCE inst);
void audio_shutdown(void);
void audio_play(SfxId id);
void audio_stop_all(void);
void audio_set_enabled(bool on);

/* ---------------------------------------------------------------- persistence + daily */
enum { UPG_MAGNET, UPG_SHIELD, UPG_FEVER, UPG_COUNT };
enum { MISSION_COINS, MISSION_STOMPS, MISSION_SCORE };
enum { MILESTONE_COUNT = 6, MISSION_COUNT = 3 };

typedef struct {
    int type, target, reward, progress;
    bool rewarded;
    char label[32];
} Mission;

typedef struct {
    /* settings / records */
    int best_score;
    int skin;
    bool sfx;
    bool winter;
    /* daily system */
    int bank;
    u32 skins_unlocked;     /* bit per skin; bit 0 always set */
    int upgrades[UPG_COUNT];
    int total_runs, total_stomps, total_coins, best_combo;
    int day;                /* yyyymmdd the missions belong to */
    Mission missions[MISSION_COUNT];
} SaveData;

extern SaveData g_save;

typedef struct { const char *name, *desc; int costs[3]; } UpgradeSpec;
extern const UpgradeSpec g_upgrades[UPG_COUNT];
extern const char *const g_milestone_labels[MILESTONE_COUNT];

void save_load(void);
bool save_write(void);
void daily_refresh(void);            /* regenerate missions when the date changed */
bool daily_milestone(int i);
bool daily_skin_unlocked(int i);
bool daily_unlock_skin(int i);
bool daily_buy_upgrade(int i);
float daily_magnet_duration(void);
float daily_fever_duration(void);
bool daily_start_with_shield(void);
float daily_shield_invuln(void);
/* returns bonus coins; writes indexes of newly reached milestones */
int daily_record_run(int coins, int stomps, int score, int max_combo, int *new_ms, int *new_ms_count);

/* ---------------------------------------------------------------- game */
typedef enum { GS_START, GS_PLAYING, GS_PAUSED, GS_GAMEOVER } GameState;
typedef enum { SKY_DAY, SKY_SUNSET, SKY_NIGHT } SkyPhase;
typedef enum { PANEL_NONE, PANEL_MISSIONS, PANEL_UPGRADES, PANEL_STATS, PANEL_SHOP } Panel;

typedef struct {
    GameState state;
    Panel panel;
    float world_w;
    float scroll_speed;
    float run_time;
    int score, coins, combo, stomps, max_combo;
    float combo_progress;
    bool fever;
    char banner[32];
    char powerup_label[40];
    int last_bonus;
    int new_ms[MILESTONE_COUNT], new_ms_count;
    float shake_x, shake_y;
    float blink_time;
    /* player view for HUD/render */
    bool has_shield;
} GameView;

extern GameView g_view;

void game_init(void);
void game_resize(float world_w);
void game_update(float dt);
void game_render_world(void);
void game_start(void);
void game_pause(void);
void game_resume(void);
void game_to_menu(void);
void game_jump(void);
void game_fast_fall(void);
void game_toggle_sfx(void);
void game_toggle_winter(void);
void game_select_skin(int i);
SkyPhase game_sky_phase(void);

/* ---------------------------------------------------------------- ui */
typedef enum {
    UI_NONE, UI_PLAY, UI_GITHUB, UI_KOFI, UI_SFX, UI_P_MISSIONS, UI_P_UPGRADES, UI_P_STATS,
    UI_P_SHOP, UI_BACK, UI_UPG0, UI_UPG1, UI_UPG2, UI_SKIN0, UI_SKIN_LAST = UI_SKIN0 + SKIN_COUNT - 1,
    UI_WINTER, UI_PAUSE, UI_RESUME, UI_RESTART, UI_MENU
} UiAction;

void ui_render(void);
UiAction ui_hit(int x, int y);
void ui_set_mouse(int x, int y);
void ui_activate(UiAction a);

/* ---------------------------------------------------------------- platform */
void platform_open_url(const wchar_t *url);

#endif
