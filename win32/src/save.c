/*
 * Persistence (replaces SharedPreferences) and the daily mission / upgrade / milestone
 * system (port of daily_system.dart).
 *
 * The save file is a small "key=value" text file in %APPDATA%\Runny\runny.sav
 * (or %RUNNY_DATA_DIR% when set). Reading is bounded and every value is range-checked,
 * so a damaged or hand-edited file can never put the game into an invalid state.
 * Writing goes to a temp file first and is then atomically moved over the old one.
 */
#include "runny.h"
#include <shlobj.h>

SaveData g_save;

const UpgradeSpec g_upgrades[UPG_COUNT] = {
    {"ROYAL ESCORT", "RESTORED EVERY RUN", 2, {5, 18}},
    {"MAGNET BOOST", "+1.5S DURATION / LV", 3, {30, 60, 100}},
    {"START SHIELD", "SHIELD + LONGER I-FRAMES", 3, {40, 75, 120}},
    {"FEVER EXTEND", "+1.5S FEVER / LV", 3, {35, 70, 110}},
};

/* The escort row shows the name/hint of the next level (indexed by the current level). */
const char *const g_court_names[UPG_MAX_LEVELS + 1] = {
    "HORSE & CARRIAGE", "ROYAL GUARD", "FULL ROYAL ESCORT", "FULL ROYAL ESCORT", "FULL ROYAL ESCORT",
};
const char *const g_court_hints[UPG_MAX_LEVELS + 1] = {
    "COLLECT COINS WITH YOUR HORSE", "BLOCK HEAD-ON ATTACKS", "HORSE COLLECTS \xB7 GUARD BLOCKS",
    "HORSE COLLECTS \xB7 GUARD BLOCKS", "HORSE COLLECTS \xB7 GUARD BLOCKS",
};

const char *const g_milestone_labels[MILESTONE_COUNT] = {
    "10 RUNS", "25 STOMPS", "100 STOMPS", "250 COINS", "1000 COINS", "FEVER x4",
};

#define MAX_VALUE 1000000000
#define SAVE_MAX_BYTES 8192

static wchar_t s_dir[MAX_PATH];
static wchar_t s_path[MAX_PATH];
static wchar_t s_tmp[MAX_PATH];
static bool s_paths_ok;

static bool build_paths(void)
{
    wchar_t base[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"RUNNY_DATA_DIR", base, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        if (swprintf(s_dir, MAX_PATH, L"%ls", base) < 0) return false;
    } else {
        PWSTR appdata = NULL;
        if (FAILED(SHGetKnownFolderPath(&FOLDERID_RoamingAppData, KF_FLAG_CREATE, NULL, &appdata)) || !appdata)
            return false;
        int r = swprintf(s_dir, MAX_PATH, L"%ls\\Runny", appdata);
        CoTaskMemFree(appdata);
        if (r < 0) return false;
    }
    if (swprintf(s_path, MAX_PATH, L"%ls\\runny.sav", s_dir) < 0) return false;
    if (swprintf(s_tmp, MAX_PATH, L"%ls\\runny.sav.tmp", s_dir) < 0) return false;
    return true;
}

/* ---------------------------------------------------------------- date + missions */

static int today_key(void)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

static uint64_t splitmix(uint64_t *s)
{
    uint64_t z = (*s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

static void generate_missions(int day)
{
    uint64_t seed = (uint64_t)(unsigned)day;
    int coin_target = 25 + (int)(splitmix(&seed) % 4) * 10;
    int stomp_target = 3 + (int)(splitmix(&seed) % 4) * 2;
    int score_target = 500 + (int)(splitmix(&seed) % 5) * 200;
    Mission *m = g_save.missions;
    m[0] = (Mission){MISSION_COINS, coin_target, 20, 0, false, {0}};
    m[1] = (Mission){MISSION_STOMPS, stomp_target, 25, 0, false, {0}};
    m[2] = (Mission){MISSION_SCORE, score_target, 30, 0, false, {0}};
    snprintf(m[0].label, sizeof m[0].label, "COLLECT %d COINS", coin_target);
    snprintf(m[1].label, sizeof m[1].label, "STOMP %d BOTS", stomp_target);
    snprintf(m[2].label, sizeof m[2].label, "SCORE %d", score_target);
}

void daily_refresh(void)
{
    int today = today_key();
    if (today != g_save.day) {
        g_save.day = today;
        generate_missions(today);
        save_write();
    }
}

/* ---------------------------------------------------------------- parsing */

static bool parse_int(const char *s, size_t len, long long *out)
{
    if (len == 0 || len > 12) return false;
    size_t i = 0;
    bool neg = false;
    if (s[0] == '-') { neg = true; i = 1; if (len == 1) return false; }
    long long v = 0;
    for (; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
    }
    *out = neg ? -v : v;
    return true;
}

static int clamp_ll(long long v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : (int)v);
}

static bool key_is(const char *k, size_t klen, const char *name)
{
    size_t n = strlen(name);
    return n == klen && memcmp(k, name, n) == 0;
}

static void defaults(void)
{
    memset(&g_save, 0, sizeof g_save);
    g_save.sfx = true;
    g_save.sfx_volume = 50;
    g_save.music_on = true;
    g_save.music_volume = 30;
    g_save.winter = true;
    g_save.skins_unlocked = 1u;
    g_save.best_combo = 1;
    input_defaults();
}

/* save keys of the bindings: key_jump1, key_jump2, pad_jump1, ... */
static const char *const k_act_names[ACT_COUNT] = {"jump", "slam", "pause"};

static bool apply_binding(const char *k, size_t klen, long long n)
{
    char name[16];
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < BIND_SLOTS; s++) {
            snprintf(name, sizeof name, "key_%s%d", k_act_names[a], s + 1);
            if (key_is(k, klen, name)) { g_save.keys[a][s] = (u8)clamp_ll(n, 0, 255); return true; }
            snprintf(name, sizeof name, "pad_%s%d", k_act_names[a], s + 1);
            if (key_is(k, klen, name)) { g_save.pads[a][s] = (u8)clamp_ll(n, 0, PAD_COUNT - 1); return true; }
        }
    return false;
}

/* Per-mission values are only meaningful for the day they were saved on. */
static int s_loaded_prog[MISSION_COUNT];
static bool s_loaded_rew[MISSION_COUNT];

static void apply_kv(const char *k, size_t klen, const char *v, size_t vlen)
{
    long long n;
    if (!parse_int(v, vlen, &n)) return;
    if (key_is(k, klen, "best")) g_save.best_score = clamp_ll(n, 0, MAX_VALUE);
    else if (key_is(k, klen, "skin")) g_save.skin = clamp_ll(n, 0, SKIN_COUNT - 1);
    else if (key_is(k, klen, "sfx")) g_save.sfx = n != 0;
    else if (key_is(k, klen, "sfx_vol")) g_save.sfx_volume = clamp_ll(n, 0, 100) / 5 * 5;
    else if (key_is(k, klen, "music")) g_save.music_on = n != 2;   /* 1.2.0 format: 2 = OFF */
    else if (key_is(k, klen, "music_on")) g_save.music_on = n != 0;
    else if (key_is(k, klen, "music_vol")) g_save.music_volume = clamp_ll(n, 0, 100) / 5 * 5;
    else if (key_is(k, klen, "princess")) g_save.princess_owned = n != 0;
    else if (key_is(k, klen, "mode")) g_save.princess_mode = n != 0;
    else if (apply_binding(k, klen, n)) return;
    else if (key_is(k, klen, "winter")) g_save.winter = n != 0;
    else if (key_is(k, klen, "bank")) g_save.bank = clamp_ll(n, 0, MAX_VALUE);
    else if (key_is(k, klen, "skins")) g_save.skins_unlocked = ((u32)clamp_ll(n, 0, (1 << SKIN_COUNT) - 1)) | 1u;
    else if (key_is(k, klen, "upg_court")) g_save.upgrades[UPG_COURT] = clamp_ll(n, 0, g_upgrades[UPG_COURT].levels);
    else if (key_is(k, klen, "upg_magnet")) g_save.upgrades[UPG_MAGNET] = clamp_ll(n, 0, g_upgrades[UPG_MAGNET].levels);
    else if (key_is(k, klen, "upg_shield")) g_save.upgrades[UPG_SHIELD] = clamp_ll(n, 0, g_upgrades[UPG_SHIELD].levels);
    else if (key_is(k, klen, "upg_fever")) g_save.upgrades[UPG_FEVER] = clamp_ll(n, 0, g_upgrades[UPG_FEVER].levels);
    else if (key_is(k, klen, "runs")) g_save.total_runs = clamp_ll(n, 0, MAX_VALUE);
    else if (key_is(k, klen, "stomps")) g_save.total_stomps = clamp_ll(n, 0, MAX_VALUE);
    else if (key_is(k, klen, "coins")) g_save.total_coins = clamp_ll(n, 0, MAX_VALUE);
    else if (key_is(k, klen, "combo")) g_save.best_combo = clamp_ll(n, 1, 4);
    else if (key_is(k, klen, "day")) g_save.day = clamp_ll(n, 0, 99991231);
    else if (klen == 7 && memcmp(k, "m", 1) == 0 && k[1] >= '0' && k[1] < '0' + MISSION_COUNT &&
             memcmp(k + 2, "_prog", 5) == 0)
        s_loaded_prog[k[1] - '0'] = clamp_ll(n, 0, MAX_VALUE);
    else if (klen == 6 && k[0] == 'm' && k[1] >= '0' && k[1] < '0' + MISSION_COUNT &&
             memcmp(k + 2, "_rew", 4) == 0)
        s_loaded_rew[k[1] - '0'] = n != 0;
}

void save_load(void)
{
    defaults();
    memset(s_loaded_prog, 0, sizeof s_loaded_prog);
    memset(s_loaded_rew, 0, sizeof s_loaded_rew);
    s_paths_ok = build_paths();

    if (s_paths_ok) {
        HANDLE f = CreateFileW(s_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            static char buf[SAVE_MAX_BYTES + 1];
            DWORD got = 0;
            LARGE_INTEGER size;
            if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart <= SAVE_MAX_BYTES &&
                ReadFile(f, buf, (DWORD)size.QuadPart, &got, NULL)) {
                buf[got] = 0;
                size_t i = 0;
                while (i < got) {
                    size_t start = i;
                    while (i < got && buf[i] != '\n' && buf[i] != '\r') i++;
                    size_t end = i;
                    while (i < got && (buf[i] == '\n' || buf[i] == '\r')) i++;
                    const char *line = buf + start;
                    size_t len = end - start;
                    const char *eq = memchr(line, '=', len);
                    if (!eq || len == 0 || line[0] == '#') continue;
                    size_t klen = (size_t)(eq - line);
                    apply_kv(line, klen, eq + 1, len - klen - 1);
                }
            }
            CloseHandle(f);
        }
    }

    if (!daily_skin_unlocked(g_save.skin)) g_save.skin = 0;
    if (!g_save.princess_owned) g_save.princess_mode = false;
    input_sanitize();

    int today = today_key();
    generate_missions(today);
    if (g_save.day == today) {
        for (int i = 0; i < MISSION_COUNT; i++) {
            Mission *m = &g_save.missions[i];
            m->progress = clampi(s_loaded_prog[i], 0, m->target);
            m->rewarded = s_loaded_rew[i];
        }
    } else {
        g_save.day = today;
        save_write();
    }
}

bool save_write(void)
{
    if (!s_paths_ok) return false;
    if (!CreateDirectoryW(s_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;

    char buf[2048];
    int n = snprintf(buf, sizeof buf,
        "# Runny save file\r\nversion=2\r\nbest=%d\r\nskin=%d\r\nsfx=%d\r\nsfx_vol=%d\r\nmusic_on=%d\r\nmusic_vol=%d\r\n"
        "princess=%d\r\nmode=%d\r\n"
        "winter=%d\r\nbank=%d\r\nskins=%u\r\nupg_court=%d\r\nupg_magnet=%d\r\nupg_shield=%d\r\n"
        "upg_fever=%d\r\nruns=%d\r\nstomps=%d\r\n"
        "coins=%d\r\ncombo=%d\r\nday=%d\r\n"
        "m0_prog=%d\r\nm0_rew=%d\r\nm1_prog=%d\r\nm1_rew=%d\r\nm2_prog=%d\r\nm2_rew=%d\r\n",
        g_save.best_score, g_save.skin, g_save.sfx ? 1 : 0, g_save.sfx_volume, g_save.music_on ? 1 : 0, g_save.music_volume,
        g_save.princess_owned ? 1 : 0, (g_save.princess_owned && g_save.princess_mode) ? 1 : 0,
        g_save.winter ? 1 : 0, g_save.bank, (unsigned)g_save.skins_unlocked,
        g_save.upgrades[UPG_COURT], g_save.upgrades[UPG_MAGNET], g_save.upgrades[UPG_SHIELD], g_save.upgrades[UPG_FEVER],
        g_save.total_runs, g_save.total_stomps, g_save.total_coins, g_save.best_combo, g_save.day,
        g_save.missions[0].progress, g_save.missions[0].rewarded ? 1 : 0,
        g_save.missions[1].progress, g_save.missions[1].rewarded ? 1 : 0,
        g_save.missions[2].progress, g_save.missions[2].rewarded ? 1 : 0);
    if (n <= 0 || (size_t)n >= sizeof buf) return false;
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < BIND_SLOTS; s++) {
            int m = snprintf(buf + n, sizeof buf - (size_t)n, "key_%s%d=%d\r\npad_%s%d=%d\r\n", k_act_names[a], s + 1,
                             g_save.keys[a][s], k_act_names[a], s + 1, g_save.pads[a][s]);
            if (m <= 0 || (size_t)m >= sizeof buf - (size_t)n) return false;
            n += m;
        }

    HANDLE f = CreateFileW(s_tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    BOOL ok = WriteFile(f, buf, (DWORD)n, &wrote, NULL) && wrote == (DWORD)n;
    ok = ok && FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) { DeleteFileW(s_tmp); return false; }
    if (!MoveFileExW(s_tmp, s_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(s_tmp);
        return false;
    }
    return true;
}

/* ---------------------------------------------------------------- daily system */

bool daily_milestone(int i)
{
    switch (i) {
    case 0: return g_save.total_runs >= 10;
    case 1: return g_save.total_stomps >= 25;
    case 2: return g_save.total_stomps >= 100;
    case 3: return g_save.total_coins >= 250;
    case 4: return g_save.total_coins >= 1000;
    case 5: return g_save.best_combo >= 4;
    default: return false;
    }
}

bool daily_skin_unlocked(int i)
{
    if (i < 0 || i >= SKIN_COUNT) return false;
    return (g_save.skins_unlocked >> i) & 1u;
}

bool daily_unlock_skin(int i)
{
    if (i < 0 || i >= SKIN_COUNT) return false;
    if (daily_skin_unlocked(i)) return true;
    int cost = g_skins[i].cost;
    if (g_save.bank < cost) return false;
    g_save.bank -= cost;
    g_save.skins_unlocked |= 1u << i;
    save_write();
    return true;
}

bool daily_buy_princess(void)
{
    if (g_save.princess_owned) return true;
    if (g_save.bank < PRINCESS_COST) return false;
    g_save.bank -= PRINCESS_COST;
    g_save.princess_owned = true;
    save_write();
    return true;
}

bool daily_buy_upgrade(int i)
{
    if (i < 0 || i >= UPG_COUNT) return false;
    int lv = g_save.upgrades[i];
    if (lv < 0 || lv >= g_upgrades[i].levels) return false;
    int cost = g_upgrades[i].costs[lv];
    if (g_save.bank < cost) return false;
    g_save.bank -= cost;
    g_save.upgrades[i] = lv + 1;
    save_write();
    return true;
}

float daily_magnet_duration(void) { return 6.0f + (float)g_save.upgrades[UPG_MAGNET] * 1.5f; }
float daily_fever_duration(void) { return 5.0f + (float)g_save.upgrades[UPG_FEVER] * 1.5f; }
bool daily_start_with_shield(void) { return g_save.upgrades[UPG_SHIELD] >= 1; }
int daily_court_level(void) { return clampi(g_save.upgrades[UPG_COURT], 0, g_upgrades[UPG_COURT].levels); }
float daily_shield_invuln(void)
{
    int lv = g_save.upgrades[UPG_SHIELD] - 1;
    return 0.9f + (float)(lv > 0 ? lv : 0) * 0.6f;
}

int daily_record_run(int coins, int stomps, int score, int max_combo, int *new_ms, int *new_ms_count)
{
    bool before[MILESTONE_COUNT];
    for (int i = 0; i < MILESTONE_COUNT; i++) before[i] = daily_milestone(i);

    coins = clampi(coins, 0, MAX_VALUE);
    stomps = clampi(stomps, 0, MAX_VALUE);
    score = clampi(score, 0, MAX_VALUE);
    g_save.total_runs = clampi(sat_add(g_save.total_runs, 1), 0, MAX_VALUE);
    g_save.total_stomps = clampi(sat_add(g_save.total_stomps, stomps), 0, MAX_VALUE);
    g_save.total_coins = clampi(sat_add(g_save.total_coins, coins), 0, MAX_VALUE);
    if (max_combo > g_save.best_combo) g_save.best_combo = clampi(max_combo, 1, 4);

    int bonus = 0;
    for (int i = 0; i < MISSION_COUNT; i++) {
        Mission *m = &g_save.missions[i];
        if (m->type == MISSION_COINS) m->progress = clampi(sat_add(m->progress, coins), 0, m->target);
        else if (m->type == MISSION_STOMPS) m->progress = clampi(sat_add(m->progress, stomps), 0, m->target);
        else if (score > m->progress) m->progress = clampi(score, 0, m->target);
        if (m->progress >= m->target && !m->rewarded) {
            m->rewarded = true;
            bonus += m->reward;
        }
    }
    if (coins + bonus > 0) g_save.bank = clampi(sat_add(g_save.bank, coins + bonus), 0, MAX_VALUE);

    int count = 0;
    for (int i = 0; i < MILESTONE_COUNT; i++)
        if (!before[i] && daily_milestone(i) && new_ms) new_ms[count++] = i;
    if (new_ms_count) *new_ms_count = count;

    save_write();
    return bonus;
}
