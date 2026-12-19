/*
 * Pixel art: character-grid sprites + palettes, baked once into 32-bit sprites.
 * Sprite grids are taken 1:1 from the original game's pixel_art.dart and royal.dart.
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
    {"shadow", "STARLIGHT", 0xFFBF9AFFu, 0xFFF9DAFAu, 0xFF8561DFu, 0xFFFF6DA9u, 0xFFFFF3B1u, 3000, true},
};

/* Classic mode keeps the original runner's last skin (the princess mode has Starlight there). */
static const HeroSkin k_classic_shadow =
    {"shadow", "SHADOW", 0xFF383C58u, 0xFF7078A0u, 0xFF181828u, 0xFFFF3040u, 0xFFFFF040u, 3000, false};

const HeroSkin *hero_skin(int i)
{
    i = clampi(i, 0, SKIN_COUNT - 1);
    if (!g_save.princess_mode && i == SKIN_COUNT - 1) return &k_classic_shadow;
    return &g_skins[i];
}

ArtBank g_art;

/* ---------------------------------------------------------------- classic runner (16x16) */

static const char *const k_runner_run0[] = {
    ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...", "..KAAAAAAAAAAK..",
    "KKAAKBBBBBBBBK..", ".KK.KBBBBWWKWWK.", "....KBBBBWKWKWK.", "....KBBBBWWKWWK.",
    "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.", "....KDDDDDDDDK..",
    "....KBBK..KBBK..", "...KSSK....KSSK.", "..KWWWK....KWWWK", "..KKKKK....KKKKK",
};
static const char *const k_runner_run1[] = {
    "................", ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...",
    ".KKAAAAAAAAAAK..", "KAA.KBBBBBBBBK..", "....KBBBBWWKWWK.", "....KBBBBWKWKWK.",
    "....KBBBBWWKWWK.", "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.",
    "....KDDDDDDDDK..", ".....KBBKKBBK...", "....KSSKKSSK....", "....KKKKKKKK....",
};
static const char *const k_runner_run2[] = {
    ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...", "..KAAAAAAAAAAK..",
    "KKAAKBBBBBBBBK..", ".KK.KBBBBWWKWWK.", "....KBBBBWKWKWK.", "....KBBBBWWKWWK.",
    "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.", "....KDDDDDDDDK..",
    ".....KBKKBBK....", "....KSSK.KSSK...", "...KWWWK.KWWWK..", "...KKKKK.KKKKK..",
};
static const char *const k_runner_run3[] = {
    "................", ".....KKKKKK.....", "....KLLLLLLK....", "...KLLBBBBBBK...",
    "KK.AAAAAAAAAAK..", ".KK.KBBBBBBBBK..", "....KBBBBWWKWWK.", "....KBBBBWKWKWK.",
    "....KBBBBWWKWWK.", "....KBBBBBBBBBK.", "...KDBBBBBBBBDK.", "...KDBBBBBBBBDK.",
    "....KDDDDDDDDK..", ".....KBBK.......", "....KSSWK.......", "....KKKKK.......",
};
static const char *const k_runner_flip0[] = {
    "................", "....KKKKKKKK....", "...KLLLLBBBBK...", "..KLBBBBWWKWWK..",
    "..KBBBBBWKWKWK..", "..KAAAAAAAAAAK..", "KKAAKBBBBBBBBK..", "..KDBBBBBBBBDK..",
    "...KDDDDDDDDK...", "...KSSK..KSSK...", "...KKK....KKK...", "................",
    "................", "................", "................", "................",
};
static const char *const k_runner_flip1[] = {
    "................", ".....KKKKKK.....", "....KDDAAALK....", "...KDDAAABLLK...",
    "..KSSKBBBBLLK...", "..KSSKBBWWBBK...", "...KKKBBWKWBK...", "....KDBBWWBBK...",
    "....KDBBBBBBK...", ".....KDDDDDK....", "......KAAK......", ".......KK.......",
    "................", "................", "................", "................",
};
static const char *const k_runner_flip2[] = {
    "................", "....KKKKKKKK....", "...KSSK..KSSK...", "..KDDDDDDDDDDK..",
    "..KBBBBBBBBBBK..", "..KAAAAAAAAAAK..", "..KWWKWWBBBBKAAK", "..KWKWKWBBBBK.KK",
    "..KBBBBLLLLLK...", "...KKKKKKKKK....", "................", "................",
    "................", "................", "................", "................",
};
static const char *const k_runner_flip3[] = {
    "................", "......KAAK......", ".....KDDDDDK....", "....KBBBBBBK....",
    "...KBBWWBBKSSK..", "...KBWKWWBKSSK..", "...KLLBBWWK.KK..", "...KLLBBAAK.....",
    "....KDDAAAK.....", ".....KKKKKK.....", "................", "................",
    "................", "................", "................", "................",
};

/* ---------------------------------------------------------------- sprite grids */

static const char *const k_hero[] = { /* 32x32 */
    "..................G.............", ".............G...GYG...G........",
    ".............YG.GYIYG.GY........", ".............GYGYWIGYGYG........",
    "............VGGGGGGGGGGGV.......", "..........VVHTUUUUUTTTTHHV......",
    ".........VHTUYYUUTTTTTTTHHV.....", "........VHTUUTTTTTHHTTUTTHV.....",
    ".......VHTUTTTTHHFFJHHTTTTHV....", ".......VHTTTHHHFFFFFFFHHHTHV....",
    "......VHTTHHJFFKKKFFFFFKKHHV....", ".....VHTUTHFFFKWWKFFFFFWKFV.....",
    "....VHTTTHFJFFFWKEFFFFFKEFK.....", "...VHTUHTHJJFFFWEEFFFFFEEFK.....",
    "..VHTTHHTHYGFFPPFFFFFJFFPK......", ".VHTTHVHTHWGJFFFFFFRRFFFK.......",
    ".VHTHVHTTHHVVJJFFFFFFJJKK.......", "..VHVHTHHTVKLWWFJJJWWLK.........",
    "...VHTUHTVKLWLBGWWGBLWLK........", "..VHTTHHVKLBLDBBIGBBDLBLK.......",
    ".VHTTHVVKFFKDBBLWLBBDKFFK.......", ".VHHV..KJFK.KGGGAGGGK.KFJK......",
    "..VV...KKK.KLBBLWLBBLK.KKK......", "..........KLBBLWWWLBBLK.........",
    ".........KLBLBLWLWLBLBLK........", "........KLLBBLWWLWWLBBLLK.......",
    ".......KLWBLBLWLWLWLBLBWLK......", "......KLBBBBDLWWLWWLDBBBBLK.....",
    ".....KDLWLLBDLLWWWLLDBLLWLDK....", "....KWWLWWLWWLWWLWWLWWLWWLWWK...",
    ".....KKKKKKKKKKKKKKKKKKKKKKK....", "...........KSSK...KSSK..........",
};
static const char *const k_starlight[] = { /* 32x32 */
    "..................W.............", ".............W...WYW...W........",
    "............GYG.WYIYW.GYG.......", ".............GWGWYIYWGWG........",
    "..........W..VGGWWYWWGGV..W.....", ".........WYWVTTUUUUUUTTTVWYW....",
    "........WYGWUTWTTUUUTTUTTWGW....", ".........VUTUTTUUTTHTTTTUTV.....",
    "........VUTUTHHTTFFJHTTUTTHV....", ".......VUTTHTHTFFFFFFFHTHTHV....",
    "......VUTTWHJFFKKKFFFFFKKHHV....", ".....VTTTWYWFFKWWKFFFFFWKFV.....",
    "....VUTTHFWJFFFWKEFFFFFKEFK.....", "...VUTHTTWHJFFFWEEFFFFFEEFK.....",
    "..VTTHTTTWYGFFPPFFFFFJFFPK......", ".VUTTHVHTHWGJFFFFFFRRFFFK.......",
    "VUTTTVTUTHHVVJJFFFFFFJJKK.......", "VUTHVUTTHGVKWWMFJJJMWWK.........",
    ".VTHVTHWWYKMLWBGWWGBWLMK........", "..VHTTWYWLKLBDBIYIBDBLLK........",
    ".VUTTHWWKFFKWLBBIBBLWKFFK.......", ".VTTHV.KJFK.KMWWYWWMK.KFJK......",
    "..VHV..KKK.KLBBMWMBBLK.KKK......", "...V......KLBWWMYMWWBLK.........",
    ".........KLLWQWGYGWQWLLK........", "........KBBWQBWMWMWBQWBBK.......",
    ".......KLWBYWBWLWLWBYWBWLK......", "......KMWWWBBWLLYLLWBBWWWMK.....",
    ".....KMMGMMMWLLYYYLLWMMMGMMK....", "....KWWLLWWMGWWLYLWWGMWWLLWWK...",
    ".....KKQKKKKQKKWWWKKQKKKKQKK....", "...........KSSK...KSSK..........",
};
static const char *const k_flutter_up[] = { /* 16x12 */
    "................", "K...K......K...K",
    "KK.KPKKKKKKPK.KK", "KBKKBBBBBBBBKKBK",
    "KDKBBWBBBBBBBKDK", "KDKBKKBBBBKKBKDK",
    ".KKBBKBBBBKBBDK.", ".KKPPBWBBWPPBDK.",
    "..KDBBBBBBBBBDK.", "...KDDDDDDDDDK..",
    "....KKKKKKKKK...", "................",
};
static const char *const k_flutter_down[] = { /* 16x12 */
    "................", "....K......K....",
    "...KPKKKKKKPK...", "...KBBBBBBBBK...",
    "..KBBWBBBBBBBK..", ".KKBKKBBBBKKBKK.",
    "KBKBBKBBBBKBBDKK", "KDKPPBWBBWPPBDDK",
    "KKKDBBBBBBBBBDKK", "K..KDDDDDDDDDK.K",
    "....KKKKKKKKK...", "................",
};
static const char *const k_jelly_long[] = { /* 16x12 */
    "......KKKK......", "....KKBBBBKK....",
    "...KBPWWBBBBK...", "..KBPBBBBBBBDK..",
    "..KBBKKBBKKBBDK.", ".KBBBKBBBBKBBBK.",
    ".KBBPPBKKBBPPDK.", ".KDDDBBDDBBDDDK.",
    "..KKDKKDDKKDKK..", "...KDK.KDK.KDK..",
    "..KDK..KK..KDK..", "...K........K...",
};
static const char *const k_jelly_short[] = { /* 16x12 */
    "................", ".....KKKKKK.....",
    "...KKBPWWBBKK...", "..KBPBBBBBBBDK..",
    ".KBBBKKBBKKBBDK.", "KBBBBKBBBBKBBBDK",
    "KBBBPPBKKBBPPBDK", ".KDDDBBDDBBDDDK.",
    "..KKDKKDDKKDKK..", "...KK..KK..KK...",
    "................", "................",
};
static const char *const k_horse[] = { /* 19x13 */
    "...........K..K....", "..........KWKKWK...",
    ".........KDWWWWK...", "........KDCWWKWK...",
    ".......KDBWWWGGWK..", "......KDBWWWRWWWCK.",
    "KKK...KBCWWGRKCCK..", "KCCKKKKWWWRWK.KK...",
    ".KDWCCWWWWGWK......", "KDKWRRRGGGRWK......",
    "DKKWPRGRRWCCK......", "K.KCWPWWCCCDK......",
    "..KDDCKKKDDK.......",
};
static const char *const k_guard[] = { /* 12x16 */
    "..KKKKK.....", ".KRRRPRK....",
    "KRP.KGGK....", "KP.KWCCDK...",
    "..KWCCCDBK..", "..KGGGGGGK..",
    "..KDKAKAKK..", "..KDCBCDK...",
    ".KRGGGGGK...", "KRRKBDKWGKKK",
    "KRPWCKGYGGGK", "KPKCDKGRYRGK",
    "PKKGGKGRGRGK", "K.KBBKGRGRGK",
    "..KDDKKGRGK.", "..KKKK.KGK..",
};
static const char *const k_coach[] = { /* 24x8 */
    "KKKKKKKKKKKKKKKKKKKKKKKK", "KWWWWWWWWWWWWWWWWWWWWWWK",
    "KFFHHFFHHFFFFHHFFHHFFHHK", ".KVLLVLLVWHHWHHWLLVLLVK.",
    "..KLVMLLWWHHHHWWLLMLVK..", "...KVLLVLLWHHWLLVLLVK...",
    "....KKVVVVVWWVVVVVKK....", "......KKKKKKKKKKKK......",
};
static const char *const k_wheel[] = { /* 9x9 */
    "..KKKKK..", ".KWWLLVK.",
    "KWVNNNVVK", "KWNFNFNLK",
    "KLNHHHNLK", "KVNNHNNVK",
    "KVVNNNVVK", ".KVLLLVK.",
    "..KKKKK..",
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
static const PalEntry k_flutter_pal[] = {
    {'K', 0xFF402453u}, {'W', 0xFFFFF8E9u}, {'B', 0xFFAD78DEu}, {'D', 0xFF7546ABu}, {'P', 0xFFFF97BDu},
};
static const PalEntry k_jelly_pal[] = {
    {'K', 0xFF59294Du}, {'W', 0xFFFFF9EAu}, {'B', 0xFFFF888Eu}, {'D', 0xFFDF4875u}, {'P', 0xFFFFD09Eu},
};
/* royal.dart: the coach, harness, horses and guards */
#define ROYAL_PAL_ENTRIES \
    {'K', 0xFF21162Fu}, {'C', 0xFFC7D9EDu}, {'D', 0xFF7183ABu}, {'B', 0xFF3F4976u}, {'G', 0xFFFFC145u}, \
    {'Y', 0xFFFFEF9Au}, {'R', 0xFFD12E59u}, {'P', 0xFF791C51u}, {'A', 0xFF46EFE0u}, {'N', 0xFF342053u}, \
    {'L', 0xFFD0BAFFu}, {'V', 0xFF8760C4u}, {'F', 0xFFFFACD4u}, {'H', 0xFFFF5799u}, {'M', 0xFF7CEDDEu}
static const PalEntry k_royal_pal[] = { {'W', 0xFFFFFAF0u}, ROYAL_PAL_ENTRIES };
/* the chestnut horse overrides W, C, D and B (first match wins in pal_lookup) */
static const PalEntry k_chestnut_pal[] = {
    {'W', 0xFFED9962u}, {'C', 0xFFB0553Du}, {'D', 0xFF6B3040u}, {'B', 0xFF4A273Cu}, ROYAL_PAL_ENTRIES
};

/* ---------------------------------------------------------------- baking */

#define ARENA_PIXELS 65536
static u32 s_arena[ARENA_PIXELS];
static size_t s_arena_used;
static bool s_arena_overflow;

/* Hero frames (idle + stride) are re-baked on skin change into their own fixed slot. */
#define HERO_SIZE 32
static u32 s_hero_px[2][HERO_SIZE * HERO_SIZE];
static u32 s_runner_px[8][16 * 16];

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

/* HeroSkin.toPalette(): first match wins, so the Starlight overrides come first. */
#define HERO_PAL_MAX 32
static int skin_palette(int skin, PalEntry *out)
{
    const HeroSkin *k = &g_skins[clampi(skin, 0, SKIN_COUNT - 1)];  /* princess table */
    int n = 0;
    if (k->sparkles) {
        static const PalEntry star[] = {
            {'K', 0xFF493579u}, {'V', 0xFF8E498Bu}, {'H', 0xFFD776AFu}, {'T', 0xFFFFB1D6u}, {'U', 0xFFFFDFEDu},
            {'G', 0xFF67E8FFu}, {'Y', 0xFFFFF5ADu}, {'I', 0xFFE055BBu}, {'M', 0xFF73EADDu}, {'Q', 0xFF8353BFu},
        };
        for (size_t i = 0; i < COUNT_OF(star); i++) out[n++] = star[i];
    }
    const PalEntry base[] = {
        {'K', C_BLACK}, {'B', k->body}, {'L', k->highlight}, {'D', k->shadow}, {'A', k->accent}, {'S', k->shoe},
        {'G', 0xFFFFB92Eu}, {'Y', 0xFFFFEF8Fu}, {'F', 0xFFFFD4AEu}, {'H', 0xFF9F443Du}, {'U', 0xFFFFB268u},
        {'V', 0xFF6A3044u}, {'E', 0xFF295B81u}, {'I', 0xFF54E5EFu}, {'R', 0xFFCE3563u}, {'J', 0xFFED996Eu},
        {'T', 0xFFF68145u}, {'P', 0xFFF28085u}, {'W', C_WHITE},
    };
    for (size_t i = 0; i < COUNT_OF(base) && n < HERO_PAL_MAX; i++) out[n++] = base[i];
    return n;
}

static const char *const *skin_rows(int skin)
{
    return g_skins[clampi(skin, 0, SKIN_COUNT - 1)].sparkles ? k_starlight : k_hero;
}

/* the original runner's palette */
static void runner_palette(const HeroSkin *k, PalEntry out[7])
{
    out[0] = (PalEntry){'K', C_BLACK};
    out[1] = (PalEntry){'B', k->body};
    out[2] = (PalEntry){'L', k->highlight};
    out[3] = (PalEntry){'D', k->shadow};
    out[4] = (PalEntry){'A', k->accent};
    out[5] = (PalEntry){'S', k->shoe};
    out[6] = (PalEntry){'W', C_WHITE};
}

static const HeroSkin *classic_skin(int i)
{
    i = clampi(i, 0, SKIN_COUNT - 1);
    return i == SKIN_COUNT - 1 ? &k_classic_shadow : &g_skins[i];
}

static void load_runner(int skin)
{
    static const char *const *const frames[8] = {
        k_runner_run0, k_runner_run1, k_runner_run2, k_runner_run3,
        k_runner_flip0, k_runner_flip1, k_runner_flip2, k_runner_flip3,
    };
    PalEntry pe[7];
    runner_palette(classic_skin(skin), pe);
    Palette pal = {pe, 7};
    for (int f = 0; f < 8; f++) {
        bake_into(s_runner_px[f], 16, 16, frames[f], pal);
        Sprite s = {16, 16, s_runner_px[f]};
        if (f < 4) g_art.hero_run[f] = s; else g_art.hero_flip[f - 4] = s;
    }
    g_art.hero_idle = g_art.hero_run[0];
}

/* Bakes the hero of the current mode (g_save.princess_mode) in the given skin. */
void art_load_hero(int skin)
{
    if (!g_save.princess_mode) {
        load_runner(skin);
        return;
    }
    PalEntry pe[HERO_PAL_MAX];
    Palette pal = {pe, skin_palette(skin, pe)};
    const char *const *rows = skin_rows(skin);
    /* stride frame: the same pose with the feet swapped (pixel_art.dart loadHeroSkin) */
    const char *stride[HERO_SIZE];
    for (int i = 0; i < HERO_SIZE - 1; i++) stride[i] = rows[i];
    stride[HERO_SIZE - 1] = "........KKSSK......KSSKK........";
    bake_into(s_hero_px[0], HERO_SIZE, HERO_SIZE, rows, pal);
    bake_into(s_hero_px[1], HERO_SIZE, HERO_SIZE, stride, pal);
    Sprite idle = {HERO_SIZE, HERO_SIZE, s_hero_px[0]}, step = {HERO_SIZE, HERO_SIZE, s_hero_px[1]};
    g_art.hero_run[0] = g_art.hero_run[2] = idle;
    g_art.hero_run[1] = g_art.hero_run[3] = step;
    g_art.hero_idle = idle;
    for (int f = 0; f < 4; f++) g_art.hero_flip[f] = idle;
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

    PalEntry pe[HERO_PAL_MAX];
    for (int i = 0; i < SKIN_COUNT; i++) {
        int n = skin_palette(i, pe);
        g_art.hero_preview[1][i] = bake_rows(skin_rows(i), HERO_SIZE, (Palette){pe, n});
        PalEntry rp[7];
        runner_palette(classic_skin(i), rp);
        g_art.hero_preview[0][i] = bake_rows(k_runner_run0, 16, (Palette){rp, 7});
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
    g_art.flutter[0] = BAKE(k_flutter_up, k_flutter_pal);
    g_art.flutter[1] = BAKE(k_flutter_down, k_flutter_pal);
    g_art.jelly[0] = BAKE(k_jelly_long, k_jelly_pal);
    g_art.jelly[1] = BAKE(k_jelly_short, k_jelly_pal);
    g_art.coach = BAKE(k_coach, k_royal_pal);
    g_art.wheel = BAKE(k_wheel, k_royal_pal);
    g_art.guard = BAKE(k_guard, k_royal_pal);
    g_art.horse = BAKE(k_horse, k_royal_pal);
    g_art.chestnut = BAKE(k_horse, k_chestnut_pal);
    return !s_arena_overflow;
}
