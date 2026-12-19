/*
 * Overlays (port of overlays.dart): start menu + panels, HUD, pause and game over.
 * Immediate mode: every frame registers its clickable rects; clicks are resolved
 * against the rects of the last drawn frame.
 */
#include "runny.h"

#define MAX_HITS 48

typedef struct { int x, y, w, h; UiAction a; } Hit;

static Hit s_hits[MAX_HITS], s_prev[MAX_HITS];
static int s_nhits, s_nprev;
static int s_mx = -1, s_my = -1;
static const char k_dot[] = "\xB7";   /* middle dot glyph */

/* volume slider geometry of the last drawn frame ([0] effects, [1] music), and drag state */
static int s_slider_x0[2], s_slider_w[2] = {1, 1};
static int s_drag_slider = -1;

/* gamepad focus: the action of the focused item, kept per screen (state + panel) */
static UiAction s_focus = UI_NONE;
static int s_focus_nth;          /* which of the items with that action (DONE and CLOSE share one) */
static int s_focus_screen = -1;
static void validate_focus(void);
static void draw_focus(void);

void ui_set_mouse(int x, int y) { s_mx = x; s_my = y; }

static bool hovered(int x, int y, int w, int h)
{
    return s_mx >= x && s_mx < x + w && s_my >= y && s_my < y + h;
}

static void add_hit(int x, int y, int w, int h, UiAction a)
{
    if (s_nhits < MAX_HITS) s_hits[s_nhits++] = (Hit){x, y, w, h, a};
}

UiAction ui_hit(int x, int y)
{
    for (int i = s_nprev - 1; i >= 0; i--) {
        const Hit *h = &s_prev[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return h->a;
    }
    return UI_NONE;
}

/* ---------------------------------------------------------------- widgets */

static void panel(int x, int y, int w, int h, int border, int shadow, u32 border_color)
{
    if (shadow > 0) fb_rect(x + shadow, y + shadow, w, h, C_BLACK);
    fb_rect(x, y, w, h, C_PANEL_BG);
    fb_frame(x, y, w, h, border, border_color);
}

static void text_center(int cx, int y, int p, u32 color, const char *s)
{
    text_draw_shadow(cx - text_width(s, p) / 2, y, p, color, C_BLACK, p, s);
}

/* Badge: panel-coloured box with a coloured border (optionally clickable). */
static int badge_width(const char *label, bool icon)
{
    return text_width(label, 2) + 24 + (icon ? 26 : 0);
}

#define BADGE_H 26

static void badge(int x, int y, const char *label, u32 color, bool icon, UiAction a)
{
    int w = badge_width(label, icon);
    bool hot = a != UI_NONE && hovered(x, y, w, BADGE_H);
    fb_rect(x, y, w, BADGE_H, hot ? color_mix(C_PANEL_BG, color, 70) : C_PANEL_BG);
    fb_frame(x, y, w, BADGE_H, 3, color);
    int tx = x + 12;
    if (icon) {
        fb_blit(&g_art.mini_coin, tx, y + 4, 18, 18, 0, 0, 255);
        tx += 26;
    }
    text_draw_shadow(tx, y + 6, 2, color, C_BLACK, 2, label);
    if (a != UI_NONE) add_hit(x, y, w, BADGE_H, a);
}

/* Button: filled box, white border, centred label. */
static void button(int x, int y, int w, int h, u32 bg, int border, const char *label, int p, u32 fg,
                   bool text_shadow, int drop, UiAction a)
{
    bool hot = a != UI_NONE && hovered(x, y, w, h);
    if (drop > 0) fb_rect(x + drop, y + drop, w, h, C_BLACK);
    fb_rect(x, y, w, h, hot ? color_mix(bg, C_WHITE, 48) : bg);
    fb_frame(x, y, w, h, border, hot ? C_GOLD_BRIGHT : C_WHITE);
    int tw = text_width(label, p);
    int tx = x + (w - tw) / 2, ty = y + (h - 7 * p) / 2;
    if (text_shadow) text_draw_shadow(tx, ty, p, fg, C_BLACK, p, label);
    else text_draw(tx, ty, p, fg, label);
    if (a != UI_NONE) add_hit(x, y, w, h, a);
}

static int back_button(int cx, int y)
{
    int w = text_width("BACK", 2) + 54, h = 38;
    button(cx - w / 2, y, w, h, C_GRASS_MID, 3, "BACK", 2, C_WHITE, true, 0, UI_BACK);
    return h;
}

static void stat_row(int x, int y, int w, const char *label, const char *value, u32 color)
{
    text_draw_shadow(x, y, 2, C_WHITE, C_BLACK, 2, label);
    text_draw_shadow(x + w - text_width(value, 2), y, 2, color, C_BLACK, 2, value);
}

static void mission_row(int x, int y, int w, const Mission *m)
{
    bool done = m->progress >= m->target;
    char right[32];
    if (done) snprintf(right, sizeof right, "DONE +%d", m->reward);
    else snprintf(right, sizeof right, "%d/%d", m->progress, m->target);
    text_draw_shadow(x, y, 2, done ? C_GRASS_BRIGHT : C_WHITE, C_BLACK, 2, m->label);
    text_draw_shadow(x + w - text_width(right, 2), y, 2, done ? C_GOLD_BRIGHT : C_ACCENT_CYAN, C_BLACK, 2, right);
}

/* One volume row (overlays.dart _SfxControls): ON/OFF toggle, a 20-step slider, the percentage.
   which: 0 = sound effects, 1 = music. */
static int volume_row(int x, int y, int w, int which)
{
    bool on = which ? g_save.music_on : g_save.sfx;
    int vol = which ? g_save.music_volume : g_save.sfx_volume;
    const char *tl = which ? (on ? "MUSIC ON" : "MUSIC OFF") : (on ? "SFX ON" : "SFX OFF");
    badge(x, y + 9, tl, on ? (which ? C_GOLD_BRIGHT : C_ACCENT_CYAN) : C_STEEL, false, which ? UI_MUSIC : UI_SFX);
    int bw = badge_width("MUSIC OFF", false);
    char pct[8];
    snprintf(pct, sizeof pct, "%d%%", vol);
    int pw = text_width("100%", 2);
    text_draw_shadow(x + w - text_width(pct, 2), y + 15, 2, C_WHITE, C_BLACK, 2, pct);

    int sx = x + bw + 24, sw = w - bw - 24 - pw - 24;
    s_slider_x0[which] = sx;
    s_slider_w[which] = sw > 1 ? sw : 1;
    u32 accent = which ? C_GOLD_BRIGHT : C_ACCENT_CYAN;
    int knob = sx + (int)((long long)sw * clampi(vol, 0, 100) / 100);
    fb_rect(sx, y + 19, sw, 6, on ? C_STEEL : C_STEEL_DARK);
    fb_rect(sx, y + 19, knob - sx, 6, on ? accent : C_STEEL);
    bool hot = on && (s_drag_slider == which || hovered(sx - 12, y, sw + 24, 44));
    fb_rect(knob - 9, y + 13, 18, 18, C_BLACK);
    fb_rect(knob - 7, y + 15, 14, 14, on ? (hot ? C_WHITE : accent) : C_STEEL);
    if (on) add_hit(sx - 12, y, sw + 24, 44, which ? UI_MSLIDER : UI_SLIDER);
    return 44;
}

void ui_slider_grab(UiAction slider) { s_drag_slider = slider == UI_MSLIDER ? 1 : 0; }

void ui_slider_drag(int x, bool release)
{
    int which = s_drag_slider;
    if (which < 0) return;
    int pct = clampi((int)((long long)(x - s_slider_x0[which]) * 100 / s_slider_w[which]), 0, 100);
    if (which) game_set_music_volume(pct, release);
    else game_set_sfx_volume(pct, release);
    if (release) s_drag_slider = -1;
}

void ui_slider_commit(void)
{
    if (s_drag_slider == 1) game_set_music_volume(g_save.music_volume, true);
    else if (s_drag_slider == 0) game_set_sfx_volume(g_save.sfx_volume, true);
    s_drag_slider = -1;
}

/* Lays out badges in rows (wrapping), each row aligned right (align=1) or centred (0). */
typedef struct { const char *label; u32 color; UiAction a; } BadgeItem;

static int badge_wrap(const BadgeItem *items, int n, int x, int y, int max_w, int align)
{
    int i = 0, rows = 0;
    while (i < n) {
        int j = i, row_w = 0;
        while (j < n) {
            int bw = badge_width(items[j].label, false);
            int add = (j == i) ? bw : row_w + 9 + bw;
            if (j > i && add > max_w) break;
            row_w = add;
            j++;
        }
        int rx = align == 1 ? x + max_w - row_w : x + (max_w - row_w) / 2;
        int ry = y + rows * (BADGE_H + 9);
        for (int k = i; k < j; k++) {
            badge(rx, ry, items[k].label, items[k].color, false, items[k].a);
            rx += badge_width(items[k].label, false) + 9;
        }
        rows++;
        i = j;
    }
    return rows * (BADGE_H + 9) - 9;
}

/* Name of the first binding of an action for the device used last (else the other device). */
static void binding_label(int act, char *out, size_t n)
{
    bool pad = input_last_was_pad();
    for (int pass = 0; pass < 2; pass++, pad = !pad)
        for (int s = 0; s < BIND_SLOTS; s++) {
            if (pad && g_save.pads[act][s]) { snprintf(out, n, "%s", input_pad_name(g_save.pads[act][s])); return; }
            if (!pad && g_save.keys[act][s]) { input_key_name(g_save.keys[act][s], out, n); return; }
        }
    snprintf(out, n, "-");
}

/* ---------------------------------------------------------------- start screen */

static void draw_main_menu(void)
{
    int W = g_fb.w, cx = W / 2;
    char sub[48];
    snprintf(sub, sizeof sub, "DASH. STOMP. SURVIVE.");
    int title_w = 334, title_h = 112;
    char jump[16], slam[16], pause[16], play[40], hint[96];
    binding_label(ACT_JUMP, jump, sizeof jump);
    binding_label(ACT_SLAM, slam, sizeof slam);
    binding_label(ACT_PAUSE, pause, sizeof pause);
    snprintf(play, sizeof play, "PRESS %s TO PLAY", jump[0] != '-' ? jump : "ENTER");
    if (input_last_was_pad())
        snprintf(hint, sizeof hint, "%s JUMP (X3)  %s SLAM  %s PAUSE", jump, slam, pause);
    else
        snprintf(hint, sizeof hint, "%s JUMP (X3)  %s SLAM  ESC PAUSE  F11 FULLSCREEN", jump, slam);
    int play_label_w = text_width(play, 3);
    int play_w = play_label_w + 72, play_h = 53;
    int total = title_h + 33 + play_h;
    int y = (FB_H - total) / 2 + 10;

    panel(cx - title_w / 2, y, title_w, title_h, 6, 9, C_WHITE);
    text_draw_shadow(cx - text_width("RUNNY", 8) / 2, y + 18, 8, C_GOLD_BRIGHT, C_ACCENT_RED, 6, "RUNNY");
    text_center(cx, y + 18 + 56 + 10, 2, C_ACCENT_CYAN, sub);

    int py = y + title_h + 33;
    bool bright = ((int)(g_view.blink_time / 0.5f)) % 2 == 0;
    u32 fg = bright ? C_WHITE : color_mix(C_GRASS_MID, C_WHITE, 166);
    button(cx - play_w / 2, py, play_w, play_h, C_GRASS_MID, 4, play, 3, fg, true, 6, UI_PLAY);

    text_center(cx, FB_H - 42, 2, C_WHITE, hint); /* on the dirt, clear of the hero */
}

static void draw_options_panel(void)
{
    int w = 480, pad = 24, inner = w - 2 * pad;
    int h = pad + BADGE_H + 12 + 44 + 8 + 44 + 14 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 0, C_WHITE);
    text_draw_shadow(x + pad, y + pad + 3, 3, C_WHITE, C_BLACK, 3, "OPTIONS");
    badge(x + pad + inner - badge_width("DONE", false), y + pad, "DONE", C_GOLD_BRIGHT, false, UI_P_OPTIONS);
    int ry = y + pad + BADGE_H + 12;
    ry += volume_row(x + pad, ry, inner, 1) + 8;
    ry += volume_row(x + pad, ry, inner, 0) + 14;
    button(x + pad, ry, inner, 38, C_SKY_DEEP, 3, "CONTROLS: KEYS & GAMEPAD", 2, C_WHITE, true, 0, UI_P_CONTROLS);
}

static void draw_controls_panel(void)
{
    static const char *const k_rows[ACT_COUNT] = {"JUMP", "SLAM", "PAUSE"};
    static const char *const k_cols[2 * BIND_SLOTS] = {"KEY 1", "KEY 2", "PAD 1", "PAD 2"};
    int lab = 96, sw = 118, gap = 8, rh = 40;
    int pad = 24, inner = lab + 4 * (sw + gap), w = inner + 2 * pad;
    int h = pad + 21 + 18 + 20 + ACT_COUNT * rh + 12 + 20 + 22 + 16 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 7, C_WHITE);
    text_draw_shadow(x + pad, y + pad, 3, C_GOLD_BRIGHT, C_BLACK, 3, "CONTROLS");
    bool pad_on = input_pad_connected();
    const char *st = pad_on ? "GAMEPAD CONNECTED" : "NO GAMEPAD FOUND";
    text_draw_shadow(x + w - pad - text_width(st, 2), y + pad + 4, 2, pad_on ? C_GRASS_BRIGHT : C_STEEL, C_BLACK, 2, st);

    int ry = y + pad + 21 + 18;
    int cx0 = x + pad + lab + gap;
    for (int c = 0; c < 2 * BIND_SLOTS; c++)
        text_center(cx0 + c * (sw + gap) + sw / 2, ry, 2, C_STEEL, k_cols[c]);
    ry += 20;

    int cap_a, cap_s;
    bool capturing = input_capturing(&cap_a, &cap_s);
    bool blink = ((int)(g_view.blink_time / 0.4f)) % 2 == 0;
    for (int a = 0; a < ACT_COUNT; a++, ry += rh) {
        text_draw_shadow(x + pad, ry + 10, 2, C_WHITE, C_BLACK, 2, k_rows[a]);
        for (int c = 0; c < 2 * BIND_SLOTS; c++) {
            char name[16];
            if (c < BIND_SLOTS) input_key_name(g_save.keys[a][c], name, sizeof name);
            else snprintf(name, sizeof name, "%s", input_pad_name(g_save.pads[a][c - BIND_SLOTS]));
            bool cap = capturing && cap_a == a && cap_s == c;
            bool empty = name[0] == 0;
            const char *label = cap ? "PRESS..." : empty ? "-" : name;
            u32 bg = cap ? (blink ? C_GOLD_BRIGHT : color_mix(C_GOLD_BRIGHT, C_PANEL_BG, 110))
                         : (c < BIND_SLOTS ? C_SKY_DEEP : C_STEEL_DARK);
            u32 fg = cap ? C_BLACK : empty ? C_STEEL : C_WHITE;
            button(cx0 + c * (sw + gap), ry, sw, rh - 8, bg, 3, label, 2, fg, !cap, 0,
                   (UiAction)(UI_BIND0 + a * 2 * BIND_SLOTS + c));
        }
    }

    ry += 12;
    const char *l1, *l2;
    if (capturing && cap_s < BIND_SLOTS) { l1 = "PRESS THE NEW KEY"; l2 = "DEL CLEARS THE SLOT  ESC CANCELS"; }
    else if (capturing) { l1 = "PRESS A GAMEPAD BUTTON"; l2 = "DEL CLEARS THE SLOT  ESC CANCELS"; }
    else { l1 = "CLICK A SLOT, THEN PRESS A KEY OR BUTTON"; l2 = "ESC, ENTER AND F11 ARE FIXED"; }
    text_center(x + w / 2, ry, 2, capturing ? C_GOLD_BRIGHT : C_WHITE, l1);
    text_center(x + w / 2, ry + 22, 2, C_STEEL, l2);
    ry += 20 + 22 + 16;

    int dw = text_width("DEFAULTS", 2) + 54, bw = text_width("BACK", 2) + 54;
    int bx = x + (w - (dw + 15 + bw)) / 2;
    button(bx, ry, dw, 38, C_STEEL_DARK, 3, "DEFAULTS", 2, C_WHITE, true, 0, UI_BIND_DEFAULTS);
    button(bx + dw + 15, ry, bw, 38, C_GRASS_MID, 3, "BACK", 2, C_WHITE, true, 0, UI_BACK);
}

static void draw_missions_panel(void)
{
    int w = 510, pad = 24, inner = w - 2 * pad;
    int h = pad + 21 + 18 + MISSION_COUNT * 26 + 12 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 7, C_WHITE);
    text_center(x + w / 2, y + pad, 3, C_GOLD_BRIGHT, "DAILY MISSIONS");
    int ry = y + pad + 21 + 18;
    for (int i = 0; i < MISSION_COUNT; i++, ry += 26) mission_row(x + pad, ry, inner, &g_save.missions[i]);
    back_button(x + w / 2, ry + 12);
}

static void draw_upgrades_panel(void)
{
    int w = 620, pad = 24, inner = w - 2 * pad;
    int h = pad + 21 + 18 + UPG_COUNT * 61 + 9 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 10;
    panel(x, y, w, h, 4, 7, C_WHITE);
    char title[48];
    snprintf(title, sizeof title, "UPGRADES   %s   %d COINS", k_dot, g_save.bank);
    text_center(x + w / 2, y + pad, 3, C_ACCENT_CYAN, title);
    int ry = y + pad + 21 + 18;
    for (int i = 0; i < UPG_COUNT; i++, ry += 61) {
        const UpgradeSpec *u = &g_upgrades[i];
        int lv = clampi(g_save.upgrades[i], 0, u->levels);
        bool court = i == UPG_COURT;
        text_draw_shadow(x + pad, ry, 2, C_WHITE, C_BLACK, 2, court ? g_court_names[lv] : u->name);
        const char *desc = court ? (g_save.princess_mode ? g_court_hints[lv] : "PRINCESS MODE ONLY") : u->desc;
        text_draw_shadow(x + pad, ry + 20, 2, C_STEEL, C_BLACK, 2, desc);
        for (int k = 0; k < u->levels; k++) fb_rect(x + pad + k * 27, ry + 40, 21, 9, k < lv ? C_ACCENT_CYAN : C_STEEL_DARK);

        bool is_max = lv >= u->levels;
        int cost = is_max ? 0 : u->costs[lv];
        bool can = !is_max && g_save.bank >= cost;
        char label[16];
        if (is_max) snprintf(label, sizeof label, "MAX");
        else snprintf(label, sizeof label, "%d", cost);
        int bw = 96, bh = 36;
        u32 bg = is_max ? C_GRASS_MID : can ? C_GOLD_BRIGHT : C_STEEL_DARK;
        u32 fg = (is_max || !can) ? C_WHITE : C_BLACK;
        button(x + pad + inner - bw, ry + 6, bw, bh, bg, 3, label, 2, fg, is_max || !can, 0,
               can ? (UiAction)(UI_UPG0 + i) : UI_NONE);
    }
    back_button(x + w / 2, ry + 9);
}

static void draw_stats_panel(void)
{
    BadgeItem items[MILESTONE_COUNT];
    for (int i = 0; i < MILESTONE_COUNT; i++)
        items[i] = (BadgeItem){g_milestone_labels[i], daily_milestone(i) ? C_GOLD_BRIGHT : C_STEEL_DARK, UI_NONE};

    int w = 540, pad = 24, inner = w - 2 * pad;
    int badges_h = 2 * BADGE_H + 9;
    int h = pad + 21 + 15 + 5 * 20 + 15 + badges_h + 18 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 7, C_WHITE);
    text_center(x + w / 2, y + pad, 3, C_GOLD_BRIGHT, "LIFETIME STATS");
    int ry = y + pad + 21 + 15;
    char v[32];
    snprintf(v, sizeof v, "%d", g_save.best_score);  stat_row(x + pad, ry, inner, "BEST SCORE", v, C_ACCENT_CYAN);  ry += 20;
    snprintf(v, sizeof v, "%d", g_save.total_runs);  stat_row(x + pad, ry, inner, "TOTAL RUNS", v, C_WHITE);        ry += 20;
    snprintf(v, sizeof v, "%d", g_save.total_stomps); stat_row(x + pad, ry, inner, "TOTAL STOMPS", v, C_GRASS_BRIGHT); ry += 20;
    snprintf(v, sizeof v, "%d", g_save.total_coins); stat_row(x + pad, ry, inner, "TOTAL COINS", v, C_GOLD_BRIGHT); ry += 20;
    snprintf(v, sizeof v, "x%d", g_save.best_combo); stat_row(x + pad, ry, inner, "BEST COMBO", v, C_ACCENT_RED);   ry += 20;
    ry += 15;
    ry += badge_wrap(items, MILESTONE_COUNT, x + pad, ry, inner, 0);
    back_button(x + w / 2, ry + 18);
}

static void draw_shop_panel(void)
{
    int w = 690, pad = 21, inner = w - 2 * pad;
    int card_w = 150, card_h = 114, gap = 16;
    int h = pad + 21 + 15 + 2 * card_h + 12 + 18 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 7, C_WHITE);
    text_draw_shadow(x + pad, y + pad, 3, C_GOLD_BRIGHT, C_BLACK, 3, g_save.princess_mode ? "ROYAL WARDROBE" : "SKIN SHOP");
    char coins[32];
    snprintf(coins, sizeof coins, "COINS: %d", g_save.bank);
    text_draw_shadow(x + pad + inner - text_width(coins, 2), y + pad + 4, 2, C_ACCENT_CYAN, C_BLACK, 2, coins);

    int cy = y + pad + 21 + 15;
    for (int i = 0; i < SKIN_COUNT; i++) {
        int col = i % 4, row = i / 4;
        int bx = x + pad + col * (card_w + gap), by = cy + row * (card_h + 12);
        bool unlocked = daily_skin_unlocked(i), equipped = g_save.skin == i;
        bool afford = g_save.bank >= g_skins[i].cost;
        u32 border = equipped ? C_GRASS_BRIGHT : unlocked ? C_WHITE : C_STEEL_DARK;
        char action[16];
        u32 action_color;
        if (equipped) { snprintf(action, sizeof action, "EQUIPPED"); action_color = C_GRASS_BRIGHT; }
        else if (unlocked) { snprintf(action, sizeof action, "EQUIP"); action_color = C_ACCENT_CYAN; }
        else { snprintf(action, sizeof action, "%d C", g_skins[i].cost); action_color = afford ? C_GOLD_BRIGHT : C_STEEL_DARK; }

        bool clickable = !equipped && (unlocked || afford);
        bool hot = clickable && hovered(bx, by, card_w, card_h);
        fb_rect_blend(bx, by, card_w, card_h, hot ? 0xFF2A3A66u : C_BLACK, hot ? 255 : 115);
        fb_frame(bx, by, card_w, card_h, 3, hot ? C_GOLD_BRIGHT : border);
        fb_blit(&g_art.hero_preview[g_save.princess_mode ? 1 : 0][i], bx + (card_w - 48) / 2, by + 12, 48, 48, 0, 0, 255);
        if (hero_skin(i)->sparkles) draw_starlight((float)(bx + (card_w - 48) / 2), (float)(by + 12), 48, 1.5f, 0);
        text_center(bx + card_w / 2, by + 69, 2, C_WHITE, hero_skin(i)->name);
        text_center(bx + card_w / 2, by + 88, 2, action_color, action);
        if (clickable) add_hit(bx, by, card_w, card_h, (UiAction)(UI_SKIN0 + i));
    }

    int by = cy + 2 * card_h + 12 + 18;
    const char *wl = g_save.winter ? "WINTER: ON" : "WINTER: OFF";
    char ml[32];
    u32 mbg, mfg;
    bool mclick = true;
    if (!g_save.princess_owned) {
        bool afford = g_save.bank >= PRINCESS_COST;
        snprintf(ml, sizeof ml, "PRINCESS: %d C", PRINCESS_COST);
        mbg = C_PANEL_BG;
        mfg = afford ? C_GOLD_BRIGHT : C_STEEL_DARK;
        mclick = afford;
    } else {
        snprintf(ml, sizeof ml, "MODE: %s", g_save.princess_mode ? "PRINCESS" : "CLASSIC");
        mbg = g_save.princess_mode ? C_ACCENT_RED : C_PANEL_BG;
        mfg = C_WHITE;
    }
    int mw = text_width(ml, 2) + 36;
    int ww = text_width(wl, 2) + 36, bw = text_width("BACK", 2) + 54, bh = 38;
    int total = mw + 15 + ww + 15 + bw, bx = x + (w - total) / 2;
    button(bx, by, mw, bh, mbg, 3, ml, 2, mfg, true, 0, mclick ? UI_MODE : UI_NONE);
    bx += mw + 15;
    button(bx, by, ww, bh, g_save.winter ? C_SKY_DEEP : C_PANEL_BG, 3, wl, 2,
           g_save.winter ? C_WHITE : C_STEEL, true, 0, UI_WINTER);
    button(bx + ww + 15, by, bw, bh, C_GRASS_MID, 3, "BACK", 2, C_WHITE, true, 0, UI_BACK);
}

static void draw_start(void)
{
    int W = g_fb.w;
    char bank[24];
    snprintf(bank, sizeof bank, "%d", g_save.bank);
    badge(21, 15, bank, C_GOLD_BRIGHT, true, UI_NONE);
    int left_w = badge_width(bank, true) + 30;

    Panel p = g_view.panel;
    BadgeItem items[] = {
        {"GITHUB", C_WHITE, UI_GITHUB},
        {(p == PANEL_OPTIONS || p == PANEL_CONTROLS) ? "CLOSE" : "OPTIONS", C_ACCENT_CYAN, UI_P_OPTIONS},
        {p == PANEL_MISSIONS ? "CLOSE" : "MISSIONS", C_GRASS_BRIGHT, UI_P_MISSIONS},
        {p == PANEL_UPGRADES ? "CLOSE" : "UPGRADES", C_ACCENT_CYAN, UI_P_UPGRADES},
        {p == PANEL_STATS ? "CLOSE" : "STATS", C_STEEL, UI_P_STATS},
        {p == PANEL_SHOP ? "CLOSE" : "SHOP", C_GOLD_BRIGHT, UI_P_SHOP},
    };
    badge_wrap(items, (int)COUNT_OF(items), 21 + left_w, 15, W - 42 - left_w, 1);

    switch (p) {
    case PANEL_OPTIONS: draw_options_panel(); break;
    case PANEL_CONTROLS: draw_controls_panel(); break;
    case PANEL_MISSIONS: draw_missions_panel(); break;
    case PANEL_UPGRADES: draw_upgrades_panel(); break;
    case PANEL_STATS: draw_stats_panel(); break;
    case PANEL_SHOP: draw_shop_panel(); break;
    default: draw_main_menu(); break;
    }
}

/* ---------------------------------------------------------------- HUD */

static void draw_hud(void)
{
    int W = g_fb.w;
    char buf[40];
    snprintf(buf, sizeof buf, "SCORE %05d", g_view.score);
    text_draw_shadow(18, 18, 3, C_WHITE, C_BLACK, 3, buf);
    int x = 18 + text_width(buf, 3) + 9;
    if (g_view.combo > 1) {
        snprintf(buf, sizeof buf, "x%d", g_view.combo);
        int bw = text_width(buf, 2) + 18;
        fb_rect(x, 14, bw, 26, C_ACCENT_RED);
        fb_frame(x, 14, bw, 26, 3, C_WHITE);
        text_draw_shadow(x + 9, 20, 2, C_GOLD_BRIGHT, C_BLACK, 2, buf);
        int bar_w = 51;
        int bx = x + (bw - bar_w) / 2;
        fb_rect(bx, 43, bar_w, 6, C_BLACK);
        fb_rect(bx, 43, (int)(bar_w * clampf(g_view.combo_progress, 0, 1)), 6, C_GOLD_BRIGHT);
        x += (bw > bar_w ? bw : bar_w) + 6;
    }
    if (g_view.fever) badge(x, 14, "FEVER!", C_GOLD_BRIGHT, false, UI_NONE);

    fb_rect(18, 60, 21, 21, C_BLACK);
    fb_rect(21, 63, 15, 15, C_GOLD_BRIGHT);
    snprintf(buf, sizeof buf, "COINS %03d", g_view.coins);
    text_draw_shadow(48, 60, 3, C_GOLD_BRIGHT, C_BLACK, 3, buf);
    if (g_view.powerup_label[0]) badge(18, 93, g_view.powerup_label, C_ACCENT_CYAN, false, UI_NONE);

    int pw = badge_width("II", false);
    badge(W - 18 - pw, 15, "II", C_WHITE, false, UI_PAUSE);
    snprintf(buf, sizeof buf, "BEST %05d", g_save.best_score); /* updates at game over, as before */
    text_draw_shadow(W - 18 - pw - 15 - text_width(buf, 3), 18, 3, C_ACCENT_CYAN, C_BLACK, 3, buf);

    if (g_view.banner[0]) {
        int bw = text_width(g_view.banner, 2) + 42, bh = 14 + 15;
        int bx = (W - bw) / 2, by = 66;
        fb_rect(bx + 4, by + 4, bw, bh, C_BLACK);
        fb_rect(bx, by, bw, bh, C_PANEL_BG);
        fb_frame(bx, by, bw, bh, 3, C_GOLD_BRIGHT);
        text_draw_shadow(bx + 21, by + 8, 2, C_GOLD_BRIGHT, C_BLACK, 2, g_view.banner);
    }
}

/* ---------------------------------------------------------------- pause / game over */

static void draw_pause(void)
{
    fb_rect_blend(0, 0, g_fb.w, g_fb.h, 0xFF000000u, 0x88);
    int w = 420, pad = 27, inner = w - 2 * pad;
    int h = pad + 28 + 24 + 44 + 12 + 38 + 6 + 44 + 4 + 44 + 6 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2;
    panel(x, y, w, h, 6, 9, C_WHITE);
    text_draw_shadow(x + pad, y + pad, 4, C_GOLD_BRIGHT, C_BLACK, 4, "PAUSED");
    int ry = y + pad + 28 + 24;
    button(x + pad, ry, inner, 44, C_GRASS_MID, 4, "RESUME", 2, C_WHITE, true, 0, UI_RESUME);
    ry += 44 + 12;
    button(x + pad, ry, inner, 38, C_SKY_DEEP, 3, "RESTART", 2, C_WHITE, true, 0, UI_RESTART);
    ry += 38 + 6;
    ry += volume_row(x + pad, ry, inner, 1) + 4;
    ry += volume_row(x + pad, ry, inner, 0) + 6;
    button(x + pad, ry, inner, 38, C_STEEL_DARK, 3, "BANK & MENU", 2, C_WHITE, true, 0, UI_BANK_MENU);
}

static void draw_game_over(void)
{
    int w = 495, pad = 27, inner = w - 2 * pad;
    int n_ms = clampi(g_view.new_ms_count, 0, MILESTONE_COUNT);
    BadgeItem ms[MILESTONE_COUNT + 1];
    int n_items = 0;
    if (n_ms > 0) {
        ms[n_items++] = (BadgeItem){"NEW BADGE", C_ACCENT_CYAN, UI_NONE};
        for (int i = 0; i < n_ms; i++)
            ms[n_items++] = (BadgeItem){g_milestone_labels[clampi(g_view.new_ms[i], 0, MILESTONE_COUNT - 1)], C_GOLD_BRIGHT, UI_NONE};
    }
    /* measure badge rows */
    int badge_rows = 0;
    if (n_items > 0) {
        int i = 0;
        while (i < n_items) {
            int j = i, row = 0;
            while (j < n_items) {
                int bw = badge_width(ms[j].label, false);
                int add = (j == i) ? bw : row + 9 + bw;
                if (j > i && add > inner) break;
                row = add;
                j++;
            }
            badge_rows++;
            i = j;
        }
    }
    int badges_h = badge_rows > 0 ? 15 + badge_rows * (BADGE_H + 9) - 9 : 0;
    int h = pad + 28 + 18 + 3 * 14 + 2 * 9 + badges_h + 18 + MISSION_COUNT * 20 - 6 + 24 + 41 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2;
    panel(x, y, w, h, 6, 9, C_WHITE);
    text_draw_shadow(x + (w - text_width("GAME OVER", 4)) / 2, y + pad, 4, C_ACCENT_RED, C_BLACK, 4, "GAME OVER");

    int ry = y + pad + 28 + 18;
    char v[48];
    snprintf(v, sizeof v, "%05d", g_view.score);
    stat_row(x + pad, ry, inner, "SCORE", v, C_WHITE);
    ry += 23;
    if (g_view.last_bonus > 0) snprintf(v, sizeof v, "%d (+%d)", g_view.coins, g_view.last_bonus);
    else snprintf(v, sizeof v, "%03d", g_view.coins);
    stat_row(x + pad, ry, inner, "COINS", v, C_GOLD_BRIGHT);
    ry += 23;
    snprintf(v, sizeof v, "%05d", g_save.best_score);
    stat_row(x + pad, ry, inner, "BEST", v, C_ACCENT_CYAN);
    ry += 14;
    if (n_items > 0) {
        ry += 15;
        ry += badge_wrap(ms, n_items, x + pad, ry, inner, 0);
    }
    ry += 18;
    for (int i = 0; i < MISSION_COUNT; i++, ry += 20) mission_row(x + pad, ry, inner, &g_save.missions[i]);
    ry += 24 - 6;

    int aw = text_width("PLAY AGAIN", 2) + 48, mw = text_width("MENU", 2) + 42, bh = 41;
    int bx = x + (w - (aw + 15 + mw)) / 2;
    button(bx, ry, aw, bh, C_GRASS_MID, 4, "PLAY AGAIN", 2, C_WHITE, true, 4, UI_PLAY);
    button(bx + aw + 15, ry, mw, bh, C_SKY_DEEP, 4, "MENU", 2, C_WHITE, true, 4, UI_MENU);
}

void ui_render(void)
{
    s_nhits = 0;
    switch (g_view.state) {
    case GS_START: draw_start(); break;
    case GS_PLAYING: draw_hud(); break;
    case GS_PAUSED: draw_pause(); break;
    case GS_GAMEOVER: draw_game_over(); break;
    }
    memcpy(s_prev, s_hits, sizeof(Hit) * (size_t)s_nhits);
    s_nprev = s_nhits;
    validate_focus();
    draw_focus();
}

/* ---------------------------------------------------------------- gamepad focus */

static const Hit *focus_hit(void)
{
    for (int i = 0, nth = 0; i < s_nprev; i++)
        if (s_prev[i].a == s_focus && nth++ == s_focus_nth) return &s_prev[i];
    return NULL;
}

static void set_focus(int i)
{
    s_focus = s_prev[i].a;
    s_focus_nth = 0;
    for (int k = 0; k < i; k++)
        if (s_prev[k].a == s_focus) s_focus_nth++;
}

/* A new screen focuses PLAY / RESUME, else the first item below the top badge row. */
static void validate_focus(void)
{
    int screen = (int)g_view.state * 16 + (int)g_view.panel;
    if (screen == s_focus_screen && focus_hit()) return;
    s_focus_screen = screen;
    s_focus = UI_NONE;
    s_focus_nth = 0;
    for (int i = 0; i < s_nprev && s_focus == UI_NONE; i++)
        if (s_prev[i].a == UI_PLAY || s_prev[i].a == UI_RESUME) set_focus(i);
    for (int i = 0; i < s_nprev && s_focus == UI_NONE; i++)
        if (s_prev[i].y >= 60 && s_prev[i].a != UI_PAUSE) set_focus(i);
    if (s_focus == UI_NONE && s_nprev > 0 && g_view.state != GS_PLAYING) set_focus(0);
}

static void draw_focus(void)
{
    if (!input_last_was_pad() || g_view.state == GS_PLAYING) return;
    const Hit *h = focus_hit();
    if (!h) return;
    bool bright = ((int)(g_view.blink_time / 0.35f)) % 2 == 0;
    fb_frame(h->x - 6, h->y - 6, h->w + 12, h->h + 12, 3, bright ? C_GOLD_BRIGHT : C_WHITE);
}

void ui_nav(NavDir d)
{
    const Hit *f = focus_hit();
    if (!f) { validate_focus(); return; }
    if ((d == NAV_LEFT || d == NAV_RIGHT) && (f->a == UI_SLIDER || f->a == UI_MSLIDER)) {
        int step = d == NAV_LEFT ? -5 : 5;
        if (f->a == UI_MSLIDER) game_set_music_volume(clampi(g_save.music_volume + step, 0, 100), true);
        else game_set_sfx_volume(clampi(g_save.sfx_volume + step, 0, 100), true);
        return;
    }
    /* nearest item in that direction; sideways distance counts double */
    int fx = f->x + f->w / 2, fy = f->y + f->h / 2;
    long long best = -1;
    int pick = -1;
    for (int i = 0; i < s_nprev; i++) {
        const Hit *h = &s_prev[i];
        if (h == f || h->a == UI_PAUSE) continue;
        int dx = h->x + h->w / 2 - fx, dy = h->y + h->h / 2 - fy;
        int along = d == NAV_UP ? -dy : d == NAV_DOWN ? dy : d == NAV_LEFT ? -dx : dx;
        int side = (d == NAV_UP || d == NAV_DOWN) ? dx : dy;
        if (along <= 4) continue;
        long long score = (long long)along + 2LL * (side < 0 ? -side : side);
        if (best < 0 || score < best) { best = score; pick = i; }
    }
    if (pick >= 0) set_focus(pick);
}

void ui_nav_press(void)
{
    const Hit *f = focus_hit();
    if (!f) { validate_focus(); f = focus_hit(); }
    if (!f) return;
    if (f->a == UI_SLIDER) game_toggle_sfx();         /* A on a slider switches it on / off */
    else if (f->a == UI_MSLIDER) game_toggle_music();
    else ui_activate(f->a);
}

/* ---------------------------------------------------------------- actions */

static void toggle_panel(Panel p)
{
    if (p == PANEL_OPTIONS && g_view.panel == PANEL_CONTROLS) p = PANEL_CONTROLS;   /* its CLOSE badge */
    g_view.panel = (g_view.panel == p) ? PANEL_NONE : p;
}

void ui_activate(UiAction a)
{
    if (a >= UI_BIND0 && a <= UI_BIND_LAST) {
        int k = (int)a - UI_BIND0;
        input_begin_capture(k / (2 * BIND_SLOTS), k % (2 * BIND_SLOTS));
        return;
    }
    input_cancel_capture();   /* any other click ends a pending rebind */
    if (a >= UI_UPG0 && a <= UI_UPG_LAST) { daily_buy_upgrade((int)a - UI_UPG0); return; }
    switch (a) {
    case UI_PLAY: case UI_RESTART: game_start(); break;
    case UI_GITHUB: platform_open_url(L"https://github.com/acidstout/Runny"); break;
    case UI_SFX: game_toggle_sfx(); break;
    case UI_MUSIC: game_toggle_music(); break;
    case UI_P_OPTIONS: toggle_panel(PANEL_OPTIONS); break;
    case UI_P_CONTROLS: g_view.panel = PANEL_CONTROLS; break;
    case UI_BIND_DEFAULTS: input_reset_bindings(); break;
    case UI_BANK_MENU: game_bank_and_menu(); break;
    case UI_SLIDER: case UI_MSLIDER: break; /* handled as a drag by the window procedure */
    case UI_P_MISSIONS: toggle_panel(PANEL_MISSIONS); break;
    case UI_P_UPGRADES: toggle_panel(PANEL_UPGRADES); break;
    case UI_P_STATS: toggle_panel(PANEL_STATS); break;
    case UI_P_SHOP: toggle_panel(PANEL_SHOP); break;
    case UI_BACK: g_view.panel = g_view.panel == PANEL_CONTROLS ? PANEL_OPTIONS : PANEL_NONE; break;
    case UI_WINTER: game_toggle_winter(); break;
    case UI_MODE: game_toggle_mode(); break;
    case UI_PAUSE: game_pause(); break;
    case UI_RESUME: game_resume(); break;
    case UI_MENU: game_to_menu(); break;
    default:
        if (a >= UI_SKIN0 && a <= UI_SKIN_LAST) game_select_skin(a - UI_SKIN0);
        break;
    }
}
