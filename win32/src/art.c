/*
 * Pixel art: character-grid sprites + palettes, baked once into 32-bit sprites.
 * Sprite grids are taken 1:1 from the original game's pixel_art.dart.
 */
#include "runny.h"

typedef struct { char ch; u32 color; } PalEntry;
typedef struct { const PalEntry *e; int n; } Palette;
#define PAL(arr) ((Palette){ (arr), (int)COUNT_OF(arr) })

const HeroSkin g_skins[SKIN_COUNT] = {
    {"mint",   "MINT",   0xFF28D090u, 0xFF88FFCCu, 0xFF108058u, 0xFFFF4858u, 0xFFFF8820u, 0},
    {"ember",  "EMBER",  0xFFFF5828u, 0xFFFFB060u, 0xFFA82010u, 0xFFFFE830u, 0xFF2070E8u, 150},
    {"violet", "VIOLET", 0xFF8840F8u, 0xFFC898FFu, 0xFF481898u, 0xFF40F0FFu, 0xFFFF4090u, 350},
    {"solar",  "SOLAR",  0xFFF8C018u, 0xFFFFF880u, 0xFFB07000u, 0xFFE02828u, 0xFF1898FFu, 600},
    {"neon",   "NEON",   0xFF18F0B8u, 0xFFA0FFF0u, 0xFF088878u, 0xFFFF20C8u, 0xFFFFF040u, 1000},
    {"frost",  "FROST",  0xFF58C8FFu, 0xFFD8F8FFu, 0xFF2070B8u, 0xFFFFFFFFu, 0xFF1A2444u, 1500},
    {"bubble", "BUBBLE", 0xFFFF68B8u, 0xFFFFC0E8u, 0xFFB02068u, 0xFF60E8FFu, 0xFFFFFFFFu, 2200},
    {"shadow", "SHADOW", 0xFF383C58u, 0xFF7078A0u, 0xFF181828u, 0xFFFF3040u, 0xFFFFF040u, 3000},
};

ArtBank g_art;

/* ---------------------------------------------------------------- sprite grids */

static const char *const k_hero_run0[] = {
    ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...", "..KAAAAAAAAAAK..",
    "KKAAKBBBBBBBBK..", ".KK.KBBBBWWKWWK.", "....KBBBBWKWKWK.", "....KBBBBWWKWWK.",
    "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.", "....KDDDDDDDDK..",
    "....KBBK..KBBK..", "...KSSK....KSSK.", "..KWWWK....KWWWK", "..KKKKK....KKKKK",
};
static const char *const k_hero_run1[] = {
    "................", ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...",
    ".KKAAAAAAAAAAK..", "KAA.KBBBBBBBBK..", "....KBBBBWWKWWK.", "....KBBBBWKWKWK.",
    "....KBBBBWWKWWK.", "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.",
    "....KDDDDDDDDK..", ".....KBBKKBBK...", "....KSSKKSSK....", "....KKKKKKKK....",
};
static const char *const k_hero_run2[] = {
    ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...", "..KAAAAAAAAAAK..",
    "KKAAKBBBBBBBBK..", ".KK.KBBBBWWKWWK.", "....KBBBBWKWKWK.", "....KBBBBWWKWWK.",
    "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.", "....KDDDDDDDDK..",
    ".....KBKKBBK....", "....KSSK.KSSK...", "...KWWWK.KWWWK..", "...KKKKK.KKKKK..",
};
static const char *const k_hero_run3[] = {
    "................", ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...",
    "KK.AAAAAAAAAAK..", ".KK.KBBBBBBBBK..", "....KBBBBWWKWWK.", "....KBBBBWKWKWK.",
    "....KBBBBWWKWWK.", "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.",
    "....KDDDDDDDDK..", ".....KBBK.......", "....KSSWK.......", "....KKKKK.......",
};
static const char *const k_hero_flip0[] = {
    "................", "....KKKKKKKK....", "...KLLLLBBBBK...", "..KLBBBBWWKWWK..",
    "..KBBBBBWKWKWK..", "..KAAAAAAAAAAK..", "KKAAKBBBBBBBBK..", "..KDBBBBBBBBDK..",
    "...KDDDDDDDDK...", "...KSSK..KSSK...", "...KKK....KKK...", "................",
    "................", "................", "................", "................",
};
static const char *const k_hero_flip1[] = {
    "................", ".....KKKKKK.....", "....KDDAAALK....", "...KDDAAABLLK...",
    "..KSSKBBBBLLK...", "..KSSKBBWWBBK...", "...KKKBBWKWBK...", "....KDBBWWBBK...",
    "....KDBBBBBBK...", ".....KDDDDDK....", "......KAAK......", ".......KK.......",
    "................", "................", "................", "................",
};
static const char *const k_hero_flip2[] = {
    "................", "....KKKKKKKK....", "...KSSK..KSSK...", "..KDDDDDDDDDDK..",
    "..KBBBBBBBBBBK..", "..KAAAAAAAAAAK..", "..KWWKWWBBBBKAAK", "..KWKWKWBBBBK.KK",
    "..KBBBBLLLLLK...", "...KKKKKKKKK....", "................", "................",
    "................", "................", "................", "................",
};
static const char *const k_hero_flip3[] = {
    "................", "......KAAK......", ".....KDDDDDK....", "....KBBBBBBK....",
    "...KBBWWBBKSSK..", "...KBWKWWBKSSK..", "...KLLBBWWK.KK..", "...KLLBBAAK.....",
    "....KDDAAAK.....", ".....KKKKKK.....", "................", "................",
    "................", "................", "................", "................",
};

static const char *const k_coin0[] = {
    "...KKKKKK...", "..KYYYYYYK..", ".KYYGGGGYYK.", "KYGGWWWWGGYK", "KYGGWGGDGGYK", "KYGGWGGDGGYK",
    "KYGGWGGDGGYK", "KYGGWGGDGGYK", "KYGGDDDDGGYK", ".KDDGGGGDDK.", "..KDDDDDDK..", "...KKKKKK...",
};
static const char *const k_coin1[] = {
    "....KKKK....", "...KYYYYK...", "..KYYGGYYK..", "..KYGWWGYK..", "..KYGWGGYK..", "..KYGWGGYK..",
    "..KYGWGGYK..", "..KYGDGGYK..", "..KYDDDDYK..", "..KDDGGDDK..", "...KDDDDK...", "....KKKK....",
};
static const char *const k_coin2[] = {
    ".....KK.....", "....KYYK....", "....KWWK....", "....KYGK....", "....KYGK....", "....KYGK....",
    "....KYGK....", "....KGDK....", "....KGDK....", "....KDDK....", "....KDDK....", ".....KK.....",
};

static const char *const k_robot0[] = {
    ".......KK.......", "......KYYK......", ".......KK.......", "....KKKKKKKK....",
    "...KRRRRRRRRK...", "..KRRRRRRRRRRK..", ".KRRKWWKKRRRRRK.", ".KRRKWYKKDDDDDK.",
    ".KRRKKKKKDDDDDK.", "..KSSSSSSSSSSK..", "..KSSMMMMMMSSK..", ".KKSSSSSSSSSSKK.",
    "KMMK........KMMK", "KYYK........KYYK", ".KK..........KK.", "................",
};
static const char *const k_robot1[] = {
    ".......KK.......", "......KWWK......", ".......KK.......", "....KKKKKKKK....",
    "...KRRRRRRRRK...", "..KRRRRRRRRRRK..", ".KRRKWWKKRRRRRK.", ".KRRKWYKKDDDDDK.",
    ".KRRKKKKKDDDDDK.", "..KSSSSSSSSSSK..", "..KSSMMMMMMSSK..", ".KKSSSSSSSSSSKK.",
    ".KMMK......KMMK.", ".KYYK......KYYK.", "..KK........KK..", "................",
};

static const char *const k_spikes[] = {
    "...KK......KK...", "...KWK....KWK...", "..KWSK....KWSK..", "..KWSMK..KWSMK..",
    ".KWSSMK..KWSSMK.", ".KWSSMMKKWSSMMK.", "KWSSSMMKWSSSMMK.", "KWSSSMMKWSSSMMK.",
    "KWSSSMMKWSSSMMK.", "KWSSSMMKWSSSMMK.", "KWSSSMMKWSSSMMK.", "KKKKKKKKKKKKKKKK",
};

static const char *const k_drone0[] = {
    "WWWWWW....WWWWWW", "..KK........KK..", "..KSSKKKKKKSSK..", ".KRRRRRRRRRRRRK.",
    "KRRKWWKKKKRRDDDK", "KRRKWYKKKKDDDDDK", ".KRRRRRRRRRRRRK.", "..KSSSSSSSSSSK..",
    "...KK..YY..KK...", ".......YY.......", "................", "................",
};
static const char *const k_drone1[] = {
    "..WWWW....WWWW..", "..KK........KK..", "..KSSKKKKKKSSK..", ".KRRRRRRRRRRRRK.",
    "KRRKWWKKKKRRDDDK", "KRRKWYKKKKDDDDDK", ".KRRRRRRRRRRRRK.", "..KSSSSSSSSSSK..",
    "...KK..WW..KK...", "................", "................", "................",
};

static const char *const k_spring0[] = {
    "................", "................", "................", "..KKKKKKKKKKKK..",
    ".KRRRRRRRRWWWWK.", ".KKKKKKKKKKKKKK.", "...KSSMMMMSSK...", "....KMMSSMMK....",
    "...KSSMMMMSSK...", "..KKKKKKKKKKKK..", ".KMMMMMMMMMMMMK.", "KKKKKKKKKKKKKKKK",
};
static const char *const k_spring1[] = {
    "..KKKKKKKKKKKK..", ".KYYYYYYYYWWWWK.", ".KKKKKKKKKKKKKK.", "....KSSMMSSK....",
    ".....KSMMSK.....", "....KSSMMSSK....", ".....KSMMSK.....", "....KSSMMSSK....",
    ".....KSMMSK.....", "..KKKKKKKKKKKK..", ".KMMMMMMMMMMMMK.", "KKKKKKKKKKKKKKKK",
};

static const char *const k_shield_item[] = {
    "....KKKKKK....", "..KKCCCCCCKK..", ".KCCWWWWWWCCK.", "KCWWCCCCCCWWCK", "KCWCCCCCCCCWCK",
    "KCWCCCCCCCCWCK", "KCWCCBBBBCCWCK", "KCWCCBBBBCCWCK", "KCWCCCCCCCCWCK", "KCWCCCCCCCCWCK",
    "KCWWCCCCCCWWCK", ".KCCWWWWWWCCK.", "..KKCCCCCCKK..", "....KKKKKK....",
};
static const char *const k_magnet_item[] = {
    "..KKKK..KKKK..", ".KSSSSKKSSSSK.", ".KSSSSKKSSSSK.", ".KRRRRKKRRRRK.", ".KRRRRKKRRRRK.",
    ".KRRRRKKRRRRK.", ".KRRRRKKRRRRK.", ".KRRRRRRRRRRK.", "..KRRRRRRRRK..", "...KKKKKKKK...",
    "..............", "..............",
};
static const char *const k_dash_item[] = {
    "......KK......", ".....KYYK.....", "....KYYYYK....", "...KYWWWWYK...", ".KKYYYYYYYYKK.",
    "KYYYYWWWWYYYYK", ".KYYYYYYYYYYK.", "..KYYYYYYYYK..", "...KYYRRYYK...", "..KYYRKKRYYK..",
    ".KYYK....KYYK.", "..KK......KK..",
};

static const char *const k_charger0[] = {
    "....KKKKKKKK....", "..KKRRRRRRRRKK..", ".KRRAAWWWWAAARK.", "KRRAAWKYYKWAAARK",
    "KRRRRKKKKKKRRRRK", "KSSSSSSSSSSSSSSK", ".KKKKKKKKKKKKKK.", "..KYYK....KYYK..",
    "..KSSK....KSSK..", "...KK......KK...",
};
static const char *const k_charger1[] = {
    "....KKKKKKKK....", "..KKRRRRRRRRKK..", ".KRRAAWWWWAAARK.", "KRRAAWKWWKWAAARK",
    "KRRRRKKKKKKRRRRK", "KSSSSSSSSSSSSSSK", ".KKKKKKKKKKKKKK.", "...KYYK..KYYK...",
    "...KSSK..KSSK...", "....KK....KK....",
};

static const char *const k_platform[] = {
    "KKKKKKKKKKKKKKKK", "LLLLLLLLLLLLLLLL", "GGGGGGGGGGGGGGGG", "DDDDDDDDDDDDDDDD",
    "KBBBBKBBBBKBBBBK", "KOOOOKOOOOKOOOOK", "KKKKKKKKKKKKKKKK",
};
static const char *const k_bridge[] = {
    "KKKKKKKKKKKKKKKK", "OOOOOTOOOOOTOOOO", "TTTTTBTTTTTBTTTT", "BBBBBBBBBBBBBBBB", "KKKKKKKKKKKKKKKK",
};

static const char *const k_cloud[] = {
    ".......WWWWWW...........", ".....WWWWWWWWWW.........", "...WWWWWWWWWWWWWW.......",
    "..WWWWWWWWWWWWWWWWWWW...", ".WWWWWWWWWWWWWWWWWWWWWW.", "WWWWWWWWWWWWWWWWWWWWWWWW",
    "CCCCCCCCCCCCCCCCCCCCCCCC", ".CCCCCCCCCCCCCCCCCCCCCC.",
};
static const char *const k_mountain[] = {
    "...............SS...............", "..............SSSS..............",
    ".............SSSSSS.............", "............SSSMMDDD............",
    "...........SSMMMMDDDD...........", "..........SSMMMMMDDDDD..........",
    ".........MMMMMMMDDDDDDD.........", "........MMMMMMMMDDDDDDDD........",
    ".......MMMMMMMMMDDDDDDDDD.......", "......MMMMMMMMMMDDDDDDDDDD......",
    ".....MMMMMMMMMMMDDDDDDDDDDD.....", "....MMMMMMMMMMMMDDDDDDDDDDDD....",
    "...MMMMMMMMMMMMMDDDDDDDDDDDDD...", "..MMMMMMMMMMMMMMDDDDDDDDDDDDDD..",
    ".MMMMMMMMMMMMMMMDDDDDDDDDDDDDDD.", "MMMMMMMMMMMMMMMMDDDDDDDDDDDDDDDD",
};
static const char *const k_palm[] = {
    "....GGGG....GGGG....", "..GGLLLLGGGGLLLLGG..", ".GLLLEEEGGGGEEELLLG.", "GLEEE..GLLLLG..EEELG",
    ".......GGGGGG.......", "....GGGEEEEEEGGG....", "..GGLLL......LLLGG..", ".GLEEE...TT...EEELG.",
    ".........TB.........", "........TTB.........", "........TTB.........", ".......TTB..........",
    ".......TTB..........", ".......TTB..........", "........TTB.........", "........TTB.........",
    "........TTB.........", "........TTB.........", "........TTB.........", "........TTB.........",
};
static const char *const k_pine[] = {
    ".........SS.........", "........SSSS........", ".......SSGGSS.......", "......SSGGGESS......",
    "........GGGG........", "......SSGGGGSS......", ".....SSGGGGGGSS.....", "....SSGGGGGGGESS....",
    "......GGGGGGEE......", "....SSGGGGGGGGSS....", "...SSGGGGGGGGGGSS...", "..SSGGGGGGGGGGGESS..",
    "....GGGGGGGGGGEE....", "..SSGGGGGGGGGGGGSS..", ".SSGGGGGGGGGGGGGGSS.", "SSGGGGGGGGGGGGGGGESS",
    "..EEEEEEEEEEEEEEEE..", "........TTB.........", "........TTB.........", "........TTB.........",
};
static const char *const k_mini_coin[] = {
    ".KKKK.", "KYYYYK", "KYWWGK", "KYWGKK", "KYGGGK", ".KKKK.",
};

/* ---------------------------------------------------------------- palettes */

static const PalEntry k_coin_pal[] = {
    {'K', C_BLACK}, {'Y', C_GOLD_BRIGHT}, {'G', C_GOLD_MID}, {'D', C_GOLD_DARK}, {'W', C_WHITE},
};
static const PalEntry k_robot_pal[] = {
    {'K', C_BLACK}, {'R', C_ROBOT_RED}, {'D', C_ROBOT_DARK}, {'S', C_STEEL},
    {'M', C_STEEL_DARK}, {'Y', C_GOLD_BRIGHT}, {'W', C_WHITE},
};
static const PalEntry k_spikes_pal[] = {
    {'K', C_BLACK}, {'W', C_WHITE}, {'S', C_STEEL}, {'M', C_STEEL_DARK},
};
static const PalEntry k_ground_pal[] = {
    {'K', C_BLACK}, {'L', C_GRASS_BRIGHT}, {'G', C_GRASS_MID}, {'D', C_GRASS_DARK},
    {'O', C_DIRT_ORANGE}, {'B', C_DIRT_BROWN}, {'S', C_DIRT_DARK},
};
static const PalEntry k_spring_pal[] = {
    {'K', C_BLACK}, {'R', C_ACCENT_RED}, {'Y', C_GOLD_BRIGHT}, {'S', C_STEEL},
    {'M', C_STEEL_DARK}, {'W', C_WHITE},
};
static const PalEntry k_power_pal[] = {
    {'K', C_BLACK}, {'C', C_ACCENT_CYAN}, {'W', C_WHITE}, {'B', C_SKY_DEEP},
    {'R', C_ACCENT_RED}, {'S', C_STEEL}, {'Y', C_GOLD_BRIGHT},
};
static const PalEntry k_charger_pal[] = {
    {'K', C_BLACK}, {'R', C_ROBOT_DARK}, {'A', C_ACCENT_RED}, {'Y', C_GOLD_BRIGHT},
    {'S', C_STEEL}, {'W', C_WHITE},
};
static const PalEntry k_bridge_pal[] = {
    {'K', C_BLACK}, {'T', C_TRUNK}, {'B', C_TRUNK_DARK}, {'O', C_DIRT_ORANGE},
};
static const PalEntry k_scenery_pal[] = {
    {'W', C_CLOUD_LIGHT}, {'C', C_CLOUD_SHADOW}, {'M', C_MTN_LIGHT}, {'D', C_MTN_DARK},
    {'S', C_MTN_CAP}, {'T', C_TRUNK}, {'B', C_TRUNK_DARK}, {'L', C_GRASS_BRIGHT},
    {'G', C_GRASS_MID}, {'E', C_GRASS_DARK}, {'K', C_BLACK},
};
static const PalEntry k_water_pal[] = {
    {'W', C_WHITE}, {'L', C_ACCENT_CYAN}, {'B', C_SKY}, {'D', C_SKY_DEEP}, {'N', C_PANEL_BG},
};
static const PalEntry k_mini_coin_pal[] = {
    {'K', C_BLACK}, {'Y', C_GOLD_BRIGHT}, {'G', C_GOLD_MID}, {'W', C_WHITE},
};

/* ---------------------------------------------------------------- baking */

#define ARENA_PIXELS 24576
static u32 s_arena[ARENA_PIXELS];
static size_t s_arena_used;
static bool s_arena_overflow;

/* Hero frames are re-baked on skin change into their own fixed slot. */
static u32 s_hero_px[8][16 * 16];

static u32 pal_lookup(Palette pal, char ch)
{
    for (int i = 0; i < pal.n; i++)
        if (pal.e[i].ch == ch) return pal.e[i].color | 0xFF000000u;
    return 0; /* transparent */
}

static void bake_into(u32 *dst, int w, int h, const char *const *rows, Palette pal)
{
    for (int y = 0; y < h; y++) {
        const char *row = rows[y];
        size_t len = strnlen(row, (size_t)w);
        for (int x = 0; x < w; x++)
            dst[y * w + x] = ((size_t)x < len) ? pal_lookup(pal, row[x]) : 0;
    }
}

static Sprite bake_rows(const char *const *rows, int h, Palette pal)
{
    Sprite s = {0};
    if (h <= 0 || !rows[0]) return s;
    int w = (int)strnlen(rows[0], 256);
    size_t need = (size_t)w * (size_t)h;
    if (w <= 0 || need > ARENA_PIXELS - s_arena_used) { s_arena_overflow = true; return s; }
    u32 *dst = s_arena + s_arena_used;
    s_arena_used += need;
    bake_into(dst, w, h, rows, pal);
    s.w = w; s.h = h; s.px = dst;
    return s;
}
#define BAKE(rows, pal) bake_rows((rows), (int)COUNT_OF(rows), PAL(pal))

static void skin_palette(int skin, PalEntry out[7])
{
    const HeroSkin *k = &g_skins[clampi(skin, 0, SKIN_COUNT - 1)];
    out[0] = (PalEntry){'K', C_BLACK};
    out[1] = (PalEntry){'B', k->body};
    out[2] = (PalEntry){'L', k->highlight};
    out[3] = (PalEntry){'D', k->shadow};
    out[4] = (PalEntry){'A', k->accent};
    out[5] = (PalEntry){'S', k->shoe};
    out[6] = (PalEntry){'W', C_WHITE};
}

void art_load_hero(int skin)
{
    static const char *const *const frames[8] = {
        k_hero_run0, k_hero_run1, k_hero_run2, k_hero_run3,
        k_hero_flip0, k_hero_flip1, k_hero_flip2, k_hero_flip3,
    };
    PalEntry pe[7];
    skin_palette(skin, pe);
    Palette pal = {pe, 7};
    for (int f = 0; f < 8; f++) {
        bake_into(s_hero_px[f], 16, 16, frames[f], pal);
        Sprite s = {16, 16, s_hero_px[f]};
        if (f < 4) g_art.hero_run[f] = s; else g_art.hero_flip[f - 4] = s;
    }
}

/* Procedural tiles, as in the original _buildGroundTile/_buildWaterTile. */
static char s_ground_rows[27][17];
static char s_water_rows[21][17];
static const char *s_ground_ptr[27];
static const char *s_water_ptr[21];

static void build_tiles(void)
{
    static const char *const top[6] = {
        "KKKKKKKKKKKKKKKK", "LLLLLLLLLLLLLLLL", "LLGLLLGLLLGLLLGL",
        "GGGGGGGGGGGGGGGG", "GDDGGDDGGDDGGDDG", "DDDDDDDDDDDDDDDD",
    };
    for (int y = 0; y < 27; y++) {
        if (y < 6) {
            memcpy(s_ground_rows[y], top[y], 17);
        } else {
            int row_in_brick = (y - 6) % 5, brick_row = (y - 6) / 5;
            int offset = (brick_row % 2) * 4;
            for (int x = 0; x < 16; x++) {
                int bx = (x + offset) % 8;
                char c = 'B';
                if (row_in_brick == 4 || bx == 7) c = 'S';
                else if (row_in_brick == 0 && bx < 6) c = 'O';
                s_ground_rows[y][x] = c;
            }
            s_ground_rows[y][16] = 0;
        }
        s_ground_ptr[y] = s_ground_rows[y];
    }
    static const char *const wtop[3] = { "WWLLBBBBWWLLBBBB", "LLBBBBLLLLBBBBLL", "BBBBDDDDDDDDDDDD" };
    for (int y = 0; y < 21; y++) {
        if (y < 3) {
            memcpy(s_water_rows[y], wtop[y], 17);
        } else {
            for (int x = 0; x < 16; x++) {
                char c;
                if (y % 5 == 0 && (x + y) % 6 < 2) c = 'L';
                else if (y > 12) c = ((x + y) % 4 == 0) ? 'N' : 'D';
                else c = ((x + y) % 3 == 0) ? 'B' : 'D';
                s_water_rows[y][x] = c;
            }
            s_water_rows[y][16] = 0;
        }
        s_water_ptr[y] = s_water_rows[y];
    }
}

bool art_init(int skin)
{
    s_arena_used = 0;
    s_arena_overflow = false;
    build_tiles();
    art_load_hero(skin);

    PalEntry pe[7];
    for (int i = 0; i < SKIN_COUNT; i++) {
        skin_palette(i, pe);
        g_art.hero_preview[i] = bake_rows(k_hero_run0, 16, (Palette){pe, 7});
    }

    g_art.coin[0] = BAKE(k_coin0, k_coin_pal);
    g_art.coin[1] = BAKE(k_coin1, k_coin_pal);
    g_art.coin[2] = BAKE(k_coin2, k_coin_pal);
    g_art.coin[3] = g_art.coin[1];
    g_art.robot[0] = BAKE(k_robot0, k_robot_pal);
    g_art.robot[1] = BAKE(k_robot1, k_robot_pal);
    g_art.drone[0] = BAKE(k_drone0, k_robot_pal);
    g_art.drone[1] = BAKE(k_drone1, k_robot_pal);
    g_art.charger[0] = BAKE(k_charger0, k_charger_pal);
    g_art.charger[1] = BAKE(k_charger1, k_charger_pal);
    g_art.platform = BAKE(k_platform, k_ground_pal);
    g_art.bridge = BAKE(k_bridge, k_bridge_pal);
    g_art.spring[0] = BAKE(k_spring0, k_spring_pal);
    g_art.spring[1] = BAKE(k_spring1, k_spring_pal);
    g_art.shield_item = BAKE(k_shield_item, k_power_pal);
    g_art.magnet_item = BAKE(k_magnet_item, k_power_pal);
    g_art.dash_item = BAKE(k_dash_item, k_power_pal);
    g_art.spikes = BAKE(k_spikes, k_spikes_pal);
    g_art.ground = bake_rows(s_ground_ptr, 27, PAL(k_ground_pal));
    g_art.water = bake_rows(s_water_ptr, 21, PAL(k_water_pal));
    g_art.cloud = BAKE(k_cloud, k_scenery_pal);
    g_art.mountain = BAKE(k_mountain, k_scenery_pal);
    g_art.palm = BAKE(k_palm, k_scenery_pal);
    g_art.pine = BAKE(k_pine, k_scenery_pal);
    g_art.mini_coin = BAKE(k_mini_coin, k_mini_coin_pal);
    return !s_arena_overflow;
}
