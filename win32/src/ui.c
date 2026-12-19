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

/* ---------------------------------------------------------------- start screen */

static void draw_main_menu(void)
{
    int W = g_fb.w, cx = W / 2;
    int title_w = 334, title_h = 112;
    int play_label_w = text_width("PRESS SPACE TO PLAY", 3);
    int play_w = play_label_w + 72, play_h = 53;
    int total = title_h + 33 + play_h;
    int y = (FB_H - total) / 2 + 10;

    panel(cx - title_w / 2, y, title_w, title_h, 6, 9, C_WHITE);
    text_draw_shadow(cx - text_width("RUNNY", 8) / 2, y + 18, 8, C_GOLD_BRIGHT, C_ACCENT_RED, 6, "RUNNY");
    text_center(cx, y + 18 + 56 + 10, 2, C_ACCENT_CYAN, "DASH. STOMP. SURVIVE.");

    int py = y + title_h + 33;
    bool bright = ((int)(g_view.blink_time / 0.5f)) % 2 == 0;
    u32 fg = bright ? C_WHITE : color_mix(C_GRASS_MID, C_WHITE, 166);
    button(cx - play_w / 2, py, play_w, play_h, C_GRASS_MID, 4, "PRESS SPACE TO PLAY", 3, fg, true, 6, UI_PLAY);

    const char *hint = "SPACE JUMP  DOWN SLAM  ESC PAUSE  F11 FULLSCREEN";
    text_center(cx, FB_H - 42, 2, C_WHITE, hint); /* on the dirt, clear of the hero */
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
    int w = 540, pad = 24, inner = w - 2 * pad;
    int h = pad + 21 + 18 + UPG_COUNT * 61 + 9 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2 + 20;
    panel(x, y, w, h, 4, 7, C_WHITE);
    text_center(x + w / 2, y + pad, 3, C_ACCENT_CYAN, "UPGRADES");
    int ry = y + pad + 21 + 18;
    for (int i = 0; i < UPG_COUNT; i++, ry += 61) {
        const UpgradeSpec *u = &g_upgrades[i];
        int lv = clampi(g_save.upgrades[i], 0, 3);
        text_draw_shadow(x + pad, ry, 2, C_WHITE, C_BLACK, 2, u->name);
        text_draw_shadow(x + pad, ry + 20, 2, C_STEEL, C_BLACK, 2, u->desc);
        for (int k = 0; k < 3; k++) fb_rect(x + pad + k * 27, ry + 40, 21, 9, k < lv ? C_ACCENT_CYAN : C_STEEL_DARK);

        bool is_max = lv >= 3;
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
    text_draw_shadow(x + pad, y + pad, 3, C_GOLD_BRIGHT, C_BLACK, 3, "SKIN SHOP");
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
        fb_blit(&g_art.hero_preview[i], bx + (card_w - 48) / 2, by + 12, 48, 48, 0, 0, 255);
        text_center(bx + card_w / 2, by + 69, 2, C_WHITE, g_skins[i].name);
        text_center(bx + card_w / 2, by + 88, 2, action_color, action);
        if (clickable) add_hit(bx, by, card_w, card_h, (UiAction)(UI_SKIN0 + i));
    }

    int by = cy + 2 * card_h + 12 + 18;
    const char *wl = g_save.winter ? "WINTER THEME: ON" : "WINTER THEME: OFF";
    int ww = text_width(wl, 2) + 36, bw = text_width("BACK", 2) + 54, bh = 38;
    int total = ww + 15 + bw, bx = x + (w - total) / 2;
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
        {"BUY ME A COFFEE", C_GOLD_BRIGHT, UI_KOFI},
        {g_save.sfx ? "SFX" : "MUTE", g_save.sfx ? C_ACCENT_CYAN : C_STEEL_DARK, UI_SFX},
        {p == PANEL_MISSIONS ? "CLOSE" : "MISSIONS", C_GRASS_BRIGHT, UI_P_MISSIONS},
        {p == PANEL_UPGRADES ? "CLOSE" : "UPGRADES", C_ACCENT_CYAN, UI_P_UPGRADES},
        {p == PANEL_STATS ? "CLOSE" : "STATS", C_STEEL, UI_P_STATS},
        {p == PANEL_SHOP ? "CLOSE" : "SHOP", C_GOLD_BRIGHT, UI_P_SHOP},
    };
    badge_wrap(items, (int)COUNT_OF(items), 21 + left_w, 15, W - 42 - left_w, 1);

    switch (p) {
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
    int h = pad + 28 + 24 + 44 + 12 + 38 + 12 + 38 + pad;
    int x = (g_fb.w - w) / 2, y = (FB_H - h) / 2;
    panel(x, y, w, h, 6, 9, C_WHITE);
    text_center(x + w / 2, y + pad, 4, C_GOLD_BRIGHT, "PAUSED");
    int ry = y + pad + 28 + 24;
    button(x + pad, ry, inner, 44, C_GRASS_MID, 4, "RESUME", 2, C_WHITE, true, 0, UI_RESUME);
    ry += 44 + 12;
    const char *sfx = g_save.sfx ? "SFX" : "MUTE";
    int sw = text_width("MUTE", 2) + 36;
    button(x + pad, ry, inner - sw - 12, 38, C_SKY_DEEP, 3, "RESTART", 2, C_WHITE, true, 0, UI_RESTART);
    button(x + pad + inner - sw, ry, sw, 38, g_save.sfx ? C_ACCENT_CYAN : C_STEEL_DARK, 3, sfx, 2,
           g_save.sfx ? C_BLACK : C_WHITE, !g_save.sfx, 0, UI_SFX);
    ry += 38 + 12;
    button(x + pad, ry, inner, 38, C_STEEL_DARK, 3, "MENU", 2, C_WHITE, true, 0, UI_MENU);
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
}

/* ---------------------------------------------------------------- actions */

static void toggle_panel(Panel p)
{
    g_view.panel = (g_view.panel == p) ? PANEL_NONE : p;
}

void ui_activate(UiAction a)
{
    switch (a) {
    case UI_PLAY: case UI_RESTART: game_start(); break;
    case UI_GITHUB: platform_open_url(L"https://github.com/sidhant947/Runny"); break;
    case UI_KOFI: platform_open_url(L"https://ko-fi.com/sidhant947"); break;
    case UI_SFX: game_toggle_sfx(); break;
    case UI_P_MISSIONS: toggle_panel(PANEL_MISSIONS); break;
    case UI_P_UPGRADES: toggle_panel(PANEL_UPGRADES); break;
    case UI_P_STATS: toggle_panel(PANEL_STATS); break;
    case UI_P_SHOP: toggle_panel(PANEL_SHOP); break;
    case UI_BACK: g_view.panel = PANEL_NONE; break;
    case UI_UPG0: case UI_UPG1: case UI_UPG2: daily_buy_upgrade(a - UI_UPG0); break;
    case UI_WINTER: game_toggle_winter(); break;
    case UI_PAUSE: game_pause(); break;
    case UI_RESUME: game_resume(); break;
    case UI_MENU: game_to_menu(); break;
    default:
        if (a >= UI_SKIN0 && a <= UI_SKIN_LAST) game_select_skin(a - UI_SKIN0);
        break;
    }
}
