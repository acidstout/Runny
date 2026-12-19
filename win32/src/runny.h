/*
 * Runny for Windows - native Win32 port of "Runny" (Royal Flight edition).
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
#define LEVEL_SPEED_STEP 1.15f     /* normal speed x1.15 with every level */
#define LEVEL_SPEED_CAP  4.05f     /* at most BASE_SPEED x 1.15^10 (level 11), so collisions stay exact */
#define DASH_TIME   6.0f           /* rocket dash duration in seconds */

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
void fb_blit_rot(const Sprite *s, float cx, float cy, float dw, float dh, float angle);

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
    bool sparkles;      /* the Starlight skin: own sprite rows + twinkles */
} HeroSkin;

extern const HeroSkin g_skins[SKIN_COUNT];
const HeroSkin *hero_skin(int i);   /* the skin as shown in the current mode (classic slot 8 = SHADOW) */

typedef struct {
    /* classic: 16x16 runner, 4 run + 4 flip frames; princess: 32x32, idle/stride, flips = idle */
    Sprite hero_run[4], hero_flip[4], hero_idle;
    Sprite hero_preview[2][SKIN_COUNT];  /* [princess_mode][skin] */
    Sprite coin[4], robot[2], drone[2], charger[2], spring[2], flutter[2], jelly[2];
    Sprite platform, bridge, shield_item, magnet_item, dash_item, spikes;
    Sprite ground, water, cloud, mountain, palm, pine, mini_coin;
    Sprite coach, wheel, guard, horse, chestnut;   /* royal escort */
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
void audio_set_sfx_volume(int percent);       /* 0..100 */
void audio_set_music_volume(int percent);     /* 0..100 */
void audio_music_enable(bool on);             /* the player's music on/off setting */
void audio_music_active(bool on);             /* pause/resume without losing the position */

/* ---------------------------------------------------------------- persistence + daily */
enum { UPG_COURT, UPG_MAGNET, UPG_SHIELD, UPG_FEVER, UPG_COUNT };
#define UPG_MAX_LEVELS 4
enum { MISSION_COINS, MISSION_STOMPS, MISSION_SCORE };
enum { MILESTONE_COUNT = 6, MISSION_COUNT = 3 };

typedef struct {
    int type, target, reward, progress;
    bool rewarded;
    char label[32];
} Mission;

/* rebindable actions: two keyboard and two gamepad slots each */
typedef enum { ACT_JUMP, ACT_SLAM, ACT_PAUSE, ACT_COUNT } InputAction;
#define BIND_SLOTS 2

typedef struct {
    /* settings / records */
    int best_score;
    int skin;
    bool sfx;
    int sfx_volume;         /* percent, 0..100 in steps of 5 */
    bool music_on;
    int music_volume;       /* percent, 0..100 in steps of 5 */
    bool winter;
    bool princess_owned;    /* princess mode bought */
    bool princess_mode;     /* false = classic runner */
    u8 keys[ACT_COUNT][BIND_SLOTS];   /* virtual-key codes, 0 = empty */
    u8 pads[ACT_COUNT][BIND_SLOTS];   /* PadButton ids, 0 = empty */
    /* daily system */
    int bank;
    u32 skins_unlocked;     /* bit per skin; bit 0 always set */
    int upgrades[UPG_COUNT];
    int total_runs, total_stomps, total_coins, best_combo;
    int day;                /* yyyymmdd the missions belong to */
    Mission missions[MISSION_COUNT];
} SaveData;

extern SaveData g_save;

typedef struct { const char *name, *desc; int levels; int costs[UPG_MAX_LEVELS]; } UpgradeSpec;
extern const UpgradeSpec g_upgrades[UPG_COUNT];
extern const char *const g_court_names[UPG_MAX_LEVELS + 1];
extern const char *const g_court_hints[UPG_MAX_LEVELS + 1];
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
int daily_court_level(void);
#define PRINCESS_COST 5000
bool daily_buy_princess(void);   /* spends PRINCESS_COST coins; false if not affordable */
/* returns bonus coins; writes indexes of newly reached milestones */
int daily_record_run(int coins, int stomps, int score, int max_combo, int *new_ms, int *new_ms_count);

/* ---------------------------------------------------------------- game */
typedef enum { GS_START, GS_PLAYING, GS_PAUSED, GS_GAMEOVER } GameState;
typedef enum { SKY_DAY, SKY_SUNSET, SKY_NIGHT } SkyPhase;
typedef enum { PANEL_NONE, PANEL_OPTIONS, PANEL_CONTROLS, PANEL_MISSIONS, PANEL_UPGRADES, PANEL_STATS, PANEL_SHOP } Panel;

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
void game_bank_and_menu(void);
void game_jump(void);                 /* jump, then double and triple jump in the air */
void game_fast_fall(void);            /* slam down */
void game_toggle_sfx(void);
void game_set_sfx_volume(int percent, bool commit);
void game_toggle_music(void);
void game_set_music_volume(int percent, bool commit);
void game_toggle_winter(void);
void game_toggle_mode(void);           /* buy / switch classic <-> princess */
void game_select_skin(int i);
SkyPhase game_sky_phase(void);
/* Starlight twinkles; (fx, fy, side) in framebuffer pixels, unit = fb px per sprite px */
void draw_starlight(float fx, float fy, float side, float unit, float time);

/* ---------------------------------------------------------------- input (input.c) */
/* Gamepad buttons in one id space: XInput pads by name, other joysticks (winmm) map their
   first ten buttons onto A..R3, the hat onto the d-pad and the Y axis onto the stick. */
typedef enum {
    PAD_NONE, PAD_A, PAD_B, PAD_X, PAD_Y, PAD_LB, PAD_RB, PAD_BACK, PAD_START, PAD_L3, PAD_R3,
    PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_LT, PAD_RT, PAD_LS_UP, PAD_LS_DOWN,
    PAD_BTN11, PAD_BTN16 = PAD_BTN11 + 5, PAD_LS_LEFT, PAD_LS_RIGHT, PAD_COUNT
} PadButton;

void input_defaults(void);                            /* writes the default bindings into g_save */
bool input_key_allowed(int vk);                       /* false for keys that cannot be bound */
void input_sanitize(void);                            /* drops invalid / duplicate bindings */
int  input_action_for_key(int vk);                    /* ACT_* or -1 */
void input_key_name(int vk, char *out, size_t n);
const char *input_pad_name(int id);
/* gamepad polling, once per frame: returns a mask of PadButtons that went down */
u32  input_poll_pads(void);
bool input_pad_connected(void);
u32  input_pads_held(void);                            /* PadButtons currently down */
bool input_last_was_pad(void);                         /* the last game input came from a gamepad */
void input_used_keyboard(void);
/* rebinding: slot 0..1 keyboard, 2..3 gamepad */
void input_begin_capture(int action, int slot);
void input_cancel_capture(void);
bool input_capturing(int *action, int *slot);
bool input_capture_key(int vk);                        /* true if the key was consumed */
bool input_capture_pad(u32 pressed);                   /* true if a button was consumed */
void input_reset_bindings(void);

/* ---------------------------------------------------------------- ui */
typedef enum {
    UI_NONE, UI_PLAY, UI_GITHUB, UI_MUSIC, UI_P_OPTIONS, UI_SFX, UI_SLIDER, UI_MSLIDER, UI_P_MISSIONS,
    UI_P_UPGRADES, UI_P_STATS, UI_P_SHOP, UI_BACK, UI_UPG0, UI_UPG_LAST = UI_UPG0 + UPG_COUNT - 1,
    UI_SKIN0, UI_SKIN_LAST = UI_SKIN0 + SKIN_COUNT - 1,
    UI_WINTER, UI_MODE, UI_PAUSE, UI_RESUME, UI_RESTART, UI_MENU, UI_BANK_MENU,
    UI_P_CONTROLS, UI_BIND_DEFAULTS, UI_BIND0, UI_BIND_LAST = UI_BIND0 + ACT_COUNT * 2 * BIND_SLOTS - 1
} UiAction;

void ui_render(void);
UiAction ui_hit(int x, int y);
void ui_set_mouse(int x, int y);
void ui_activate(UiAction a);
/* volume slider drag: press on UI_SLIDER, then move, then release */
void ui_slider_grab(UiAction slider);    /* UI_SLIDER (effects) or UI_MSLIDER (music) */
void ui_slider_drag(int x, bool release);
void ui_slider_commit(void);             /* drag ended without a release point */
/* gamepad menu navigation: a focus highlight moved between the clickable items */
typedef enum { NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT } NavDir;
void ui_nav(NavDir d);                   /* moves the focus, or changes a focused slider */
void ui_nav_press(void);                 /* activates the focused item */

/* ---------------------------------------------------------------- platform */
void platform_open_url(const wchar_t *url);

#endif
