/*
 * Input bindings and gamepads.
 *
 * Every action (jump, slam, pause) has two keyboard and two gamepad slots, stored in the
 * save file. Escape, Enter and F11 are fixed and cannot be rebound, so the game can always
 * be paused, started and left full screen.
 *
 * Gamepads: XInput pads (Xbox and compatible) through xinput1_4.dll / xinput9_1_0.dll,
 * loaded from System32 at runtime; any other joystick through winmm's joyGetPosEx. Probing
 * an empty slot is slow, so at most one empty slot is probed per frame, each one about
 * every two seconds.
 */
#include "runny.h"
#include <mmsystem.h>
#include <xinput.h>

/* ---------------------------------------------------------------- bindings */

static const u8 k_default_keys[ACT_COUNT][BIND_SLOTS] = {
    {VK_SPACE, VK_UP},   /* jump */
    {VK_DOWN, 'S'},      /* slam */
    {'P', 0},            /* pause (Escape always pauses as well) */
};
static const u8 k_default_pads[ACT_COUNT][BIND_SLOTS] = {
    {PAD_A, PAD_UP},
    {PAD_DOWN, PAD_B},
    {PAD_START, 0},
};

void input_defaults(void)
{
    memcpy(g_save.keys, k_default_keys, sizeof g_save.keys);
    memcpy(g_save.pads, k_default_pads, sizeof g_save.pads);
}

bool input_key_allowed(int vk)
{
    if (vk <= 0 || vk > 254) return false;
    switch (vk) {
    case VK_ESCAPE: case VK_RETURN: case VK_F11: case VK_BACK: case VK_DELETE:
    case VK_LWIN: case VK_RWIN: case VK_APPS: case VK_SNAPSHOT: case VK_MENU: case VK_F10:
    case VK_LBUTTON: case VK_RBUTTON: case VK_MBUTTON: case VK_XBUTTON1: case VK_XBUTTON2:
    case VK_PROCESSKEY: case VK_PACKET:
        return false;
    default:
        return true;
    }
}

void input_sanitize(void)
{
    /* invalid values become empty; a key or button may only be bound once */
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < BIND_SLOTS; s++) {
            if (!input_key_allowed(g_save.keys[a][s])) g_save.keys[a][s] = 0;
            if (g_save.pads[a][s] >= PAD_COUNT) g_save.pads[a][s] = 0;
        }
    for (int i = 0; i < ACT_COUNT * BIND_SLOTS; i++)
        for (int j = i + 1; j < ACT_COUNT * BIND_SLOTS; j++) {
            u8 *ki = &g_save.keys[i / BIND_SLOTS][i % BIND_SLOTS], *kj = &g_save.keys[j / BIND_SLOTS][j % BIND_SLOTS];
            u8 *pi = &g_save.pads[i / BIND_SLOTS][i % BIND_SLOTS], *pj = &g_save.pads[j / BIND_SLOTS][j % BIND_SLOTS];
            if (*kj && *kj == *ki) *kj = 0;
            if (*pj && *pj == *pi) *pj = 0;
        }
}

int input_action_for_key(int vk)
{
    if (vk <= 0) return -1;
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < BIND_SLOTS; s++)
            if (g_save.keys[a][s] == vk) return a;
    return -1;
}

void input_reset_bindings(void)
{
    input_defaults();
    save_write();
}

/* ---------------------------------------------------------------- names (font: A-Z 0-9 and a little punctuation) */

void input_key_name(int vk, char *out, size_t n)
{
    static const struct { int vk; const char *name; } k[] = {
        {VK_SPACE, "SPACE"}, {VK_UP, "UP"}, {VK_DOWN, "DOWN"}, {VK_LEFT, "LEFT"}, {VK_RIGHT, "RIGHT"},
        {VK_SHIFT, "SHIFT"}, {VK_CONTROL, "CTRL"}, {VK_TAB, "TAB"}, {VK_CAPITAL, "CAPS"},
        {VK_INSERT, "INS"}, {VK_HOME, "HOME"}, {VK_END, "END"}, {VK_PRIOR, "PG UP"}, {VK_NEXT, "PG DN"},
        {VK_PAUSE, "PAUSE"}, {VK_NUMLOCK, "NUM"}, {VK_SCROLL, "SCROLL"}, {VK_CLEAR, "CLEAR"},
        {VK_MULTIPLY, "NUM X"}, {VK_ADD, "NUM +"}, {VK_SUBTRACT, "NUM -"}, {VK_DECIMAL, "NUM ."},
        {VK_DIVIDE, "NUM /"}, {VK_OEM_PLUS, "+"}, {VK_OEM_MINUS, "-"}, {VK_OEM_COMMA, ","},
        {VK_OEM_PERIOD, "."},
    };
    if (n == 0) return;
    out[0] = 0;
    if (vk <= 0) return;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { snprintf(out, n, "%c", vk); return; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { snprintf(out, n, "NUM %d", vk - VK_NUMPAD0); return; }
    if (vk >= VK_F1 && vk <= VK_F24) { snprintf(out, n, "F%d", vk - VK_F1 + 1); return; }
    for (size_t i = 0; i < COUNT_OF(k); i++)
        if (k[i].vk == vk) { snprintf(out, n, "%s", k[i].name); return; }
    /* layout-dependent punctuation: show the character when the font has it */
    UINT ch = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_CHAR) & 0x7FFF;
    if (ch && ch < 128 && strchr("!\"%&'()+,-./:?", (int)ch)) { snprintf(out, n, "%c", (char)ch); return; }
    snprintf(out, n, "KEY %d", vk);
}

const char *input_pad_name(int id)
{
    static const char *const k[PAD_COUNT] = {
        "", "A", "B", "X", "Y", "LB", "RB", "BACK", "START", "L3", "R3",
        "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT", "LT", "RT", "LS UP", "LS DOWN",
        "BTN 11", "BTN 12", "BTN 13", "BTN 14", "BTN 15", "BTN 16", "LS LEFT", "LS RIGHT",
    };
    return id > 0 && id < PAD_COUNT ? k[id] : "";
}

/* ---------------------------------------------------------------- capture */

static int s_cap_action = -1, s_cap_slot = -1;

void input_begin_capture(int action, int slot)
{
    if (action < 0 || action >= ACT_COUNT || slot < 0 || slot >= 2 * BIND_SLOTS) return;
    s_cap_action = action;
    s_cap_slot = slot;
}

void input_cancel_capture(void) { s_cap_action = s_cap_slot = -1; }

bool input_capturing(int *action, int *slot)
{
    if (action) *action = s_cap_action;
    if (slot) *slot = s_cap_slot;
    return s_cap_action >= 0;
}

static void clear_slot(void)
{
    if (s_cap_slot < BIND_SLOTS) g_save.keys[s_cap_action][s_cap_slot] = 0;
    else g_save.pads[s_cap_action][s_cap_slot - BIND_SLOTS] = 0;
}

bool input_capture_key(int vk)
{
    if (s_cap_action < 0) return false;
    if (vk == VK_ESCAPE) { input_cancel_capture(); return true; }
    if (vk == VK_DELETE || vk == VK_BACK) {
        clear_slot();
    } else if (s_cap_slot < BIND_SLOTS) {
        if (!input_key_allowed(vk)) return true;   /* ignored, keep waiting */
        for (int a = 0; a < ACT_COUNT; a++)
            for (int s = 0; s < BIND_SLOTS; s++)
                if (g_save.keys[a][s] == vk) g_save.keys[a][s] = 0;
        g_save.keys[s_cap_action][s_cap_slot] = (u8)vk;
    } else {
        return true;   /* a gamepad slot waits for a gamepad button */
    }
    input_cancel_capture();
    save_write();
    return true;
}

bool input_capture_pad(u32 pressed)
{
    if (s_cap_action < 0 || !pressed) return false;
    if (s_cap_slot < BIND_SLOTS) { input_cancel_capture(); return true; }   /* a pad button cancels a key rebind */
    int id = 1;
    while (id < PAD_COUNT && !(pressed & (1u << id))) id++;
    if (id >= PAD_COUNT) return true;
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < BIND_SLOTS; s++)
            if (g_save.pads[a][s] == id) g_save.pads[a][s] = 0;
    g_save.pads[s_cap_action][s_cap_slot - BIND_SLOTS] = (u8)id;
    input_cancel_capture();
    save_write();
    return true;
}

/* ---------------------------------------------------------------- gamepad polling */

#define MAX_JOYS 16
#define XPROBE_MS 500      /* one empty XInput slot every 0.5 s: each of 4 about every 2 s */
#define JPROBE_MS 125      /* one empty joystick id every 0.125 s: each of 16 about every 2 s */

typedef DWORD(WINAPI *XInputGetStateFn)(DWORD, XINPUT_STATE *);
static XInputGetStateFn s_xget;
static bool s_xloaded;
static bool s_xconn[XUSER_MAX_COUNT];
static ULONGLONG s_xprobe;
static DWORD s_xnext;

static bool s_jconn[MAX_JOYS];
static JOYCAPSW s_jcaps[MAX_JOYS];
static ULONGLONG s_jprobe;
static UINT s_jnext;
static u32 s_held;           /* buttons down after the last poll */
static bool s_any_pad, s_last_pad;
#ifdef RUNNY_PADSIM
static u32 s_sim;
void input_sim_press(int id) { if (id > 0 && id < PAD_COUNT) s_sim |= 1u << id; }
#endif

static void load_xinput(void)
{
    s_xloaded = true;
    static const wchar_t *const dlls[] = {L"xinput1_4.dll", L"xinput9_1_0.dll"};
    for (size_t i = 0; i < COUNT_OF(dlls) && !s_xget; i++) {
        HMODULE m = LoadLibraryExW(dlls[i], NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (m) s_xget = (XInputGetStateFn)(void *)GetProcAddress(m, "XInputGetState");
    }
}

/* analog direction with hysteresis: pressed beyond 50 %, released below 35 % */
static bool axis_on(float v, u32 bit)
{
    return v > ((s_held & bit) ? 0.35f : 0.5f);
}

static u32 xinput_mask(const XINPUT_GAMEPAD *g)
{
    static const struct { WORD flag; int id; } k[] = {
        {XINPUT_GAMEPAD_A, PAD_A}, {XINPUT_GAMEPAD_B, PAD_B}, {XINPUT_GAMEPAD_X, PAD_X}, {XINPUT_GAMEPAD_Y, PAD_Y},
        {XINPUT_GAMEPAD_LEFT_SHOULDER, PAD_LB}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, PAD_RB},
        {XINPUT_GAMEPAD_BACK, PAD_BACK}, {XINPUT_GAMEPAD_START, PAD_START},
        {XINPUT_GAMEPAD_LEFT_THUMB, PAD_L3}, {XINPUT_GAMEPAD_RIGHT_THUMB, PAD_R3},
        {XINPUT_GAMEPAD_DPAD_UP, PAD_UP}, {XINPUT_GAMEPAD_DPAD_DOWN, PAD_DOWN},
        {XINPUT_GAMEPAD_DPAD_LEFT, PAD_LEFT}, {XINPUT_GAMEPAD_DPAD_RIGHT, PAD_RIGHT},
    };
    u32 m = 0;
    for (size_t i = 0; i < COUNT_OF(k); i++)
        if (g->wButtons & k[i].flag) m |= 1u << k[i].id;
    if (axis_on(g->bLeftTrigger / 255.0f, 1u << PAD_LT)) m |= 1u << PAD_LT;
    if (axis_on(g->bRightTrigger / 255.0f, 1u << PAD_RT)) m |= 1u << PAD_RT;
    if (axis_on(g->sThumbLY / 32767.0f, 1u << PAD_LS_UP)) m |= 1u << PAD_LS_UP;
    if (axis_on(-g->sThumbLY / 32768.0f, 1u << PAD_LS_DOWN)) m |= 1u << PAD_LS_DOWN;
    if (axis_on(-g->sThumbLX / 32768.0f, 1u << PAD_LS_LEFT)) m |= 1u << PAD_LS_LEFT;
    if (axis_on(g->sThumbLX / 32767.0f, 1u << PAD_LS_RIGHT)) m |= 1u << PAD_LS_RIGHT;
    return m;
}

static u32 joy_mask(UINT id, const JOYINFOEX *j)
{
    u32 m = 0;
    for (int b = 0; b < 16; b++) {
        if (!(j->dwButtons & (1u << b))) continue;
        m |= 1u << (b < 10 ? PAD_A + b : PAD_BTN11 + (b - 10));
    }
    if ((j->dwFlags & JOY_RETURNPOV) && j->dwPOV != JOY_POVCENTERED && j->dwPOV < 36000) {
        DWORD p = j->dwPOV;   /* hundredths of a degree, 0 = up, clockwise */
        if (p >= 31500 || p <= 4500) m |= 1u << PAD_UP;
        if (p >= 4500 && p <= 13500) m |= 1u << PAD_RIGHT;
        if (p >= 13500 && p <= 22500) m |= 1u << PAD_DOWN;
        if (p >= 22500 && p <= 31500) m |= 1u << PAD_LEFT;
    }
    const JOYCAPSW *c = &s_jcaps[id];
    if (c->wYmax > c->wYmin) {
        float mid = (c->wYmin + c->wYmax) * 0.5f, half = (c->wYmax - c->wYmin) * 0.5f;
        float y = ((float)j->dwYpos - mid) / half;   /* +1 = down */
        if (axis_on(-y, 1u << PAD_LS_UP)) m |= 1u << PAD_LS_UP;
        if (axis_on(y, 1u << PAD_LS_DOWN)) m |= 1u << PAD_LS_DOWN;
    }
    if (c->wXmax > c->wXmin) {
        float mid = (c->wXmin + c->wXmax) * 0.5f, half = (c->wXmax - c->wXmin) * 0.5f;
        float x = ((float)j->dwXpos - mid) / half;   /* +1 = right */
        if (axis_on(-x, 1u << PAD_LS_LEFT)) m |= 1u << PAD_LS_LEFT;
        if (axis_on(x, 1u << PAD_LS_RIGHT)) m |= 1u << PAD_LS_RIGHT;
    }
    return m;
}

u32 input_poll_pads(void)
{
    if (!s_xloaded) load_xinput();
    ULONGLONG now = GetTickCount64();
    u32 m = 0;
    bool xany = false;

    if (s_xget) {
        DWORD probe = XUSER_MAX_COUNT;   /* the one empty slot probed this frame */
        if (now >= s_xprobe) {
            s_xprobe = now + XPROBE_MS;
            for (DWORD k = 0; k < XUSER_MAX_COUNT && probe == XUSER_MAX_COUNT; k++, s_xnext = (s_xnext + 1) % XUSER_MAX_COUNT)
                if (!s_xconn[s_xnext]) probe = s_xnext;
        }
        for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
            if (!s_xconn[i] && i != probe) continue;
            XINPUT_STATE st;
            memset(&st, 0, sizeof st);
            s_xconn[i] = s_xget(i, &st) == ERROR_SUCCESS;
            if (!s_xconn[i]) continue;
            xany = true;
            m |= xinput_mask(&st.Gamepad);
        }
    }

    /* XInput pads also show up as winmm joysticks: use winmm only when there is none */
    bool jany = false;
    if (!xany) {
        UINT n = joyGetNumDevs();
        if (n > MAX_JOYS) n = MAX_JOYS;
        UINT probe = MAX_JOYS;
        if (n > 0 && now >= s_jprobe) {
            s_jprobe = now + JPROBE_MS;
            for (UINT k = 0; k < n && probe == MAX_JOYS; k++, s_jnext = (s_jnext + 1) % n)
                if (!s_jconn[s_jnext % n]) probe = s_jnext % n;
        }
        for (UINT i = 0; i < n; i++) {
            if (!s_jconn[i] && i != probe) continue;
            JOYINFOEX j;
            memset(&j, 0, sizeof j);
            j.dwSize = sizeof j;
            j.dwFlags = JOY_RETURNBUTTONS | JOY_RETURNPOV | JOY_RETURNX | JOY_RETURNY;
            bool ok = joyGetPosEx(i, &j) == JOYERR_NOERROR;
            if (ok && !s_jconn[i] && joyGetDevCapsW(i, &s_jcaps[i], sizeof s_jcaps[i]) != JOYERR_NOERROR)
                memset(&s_jcaps[i], 0, sizeof s_jcaps[i]);
            s_jconn[i] = ok;
            if (!ok) continue;
            jany = true;
            m |= joy_mask(i, &j);
        }
    }

    s_any_pad = xany || jany;
#ifdef RUNNY_PADSIM
    m |= s_sim;   /* test build: numpad keys act as gamepad buttons for one frame */
    s_sim = 0;
#endif
    u32 pressed = m & ~s_held;
    s_held = m;
    if (pressed) s_last_pad = true;
    return pressed;
}

bool input_pad_connected(void) { return s_any_pad; }
u32 input_pads_held(void) { return s_held; }
bool input_last_was_pad(void) { return s_last_pad; }
void input_used_keyboard(void) { s_last_pad = false; }
