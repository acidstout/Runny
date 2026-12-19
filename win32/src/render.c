/*
 * Software framebuffer: rects, blended rects, scaled sprite blits and a bitmap font.
 * Every write is clipped against the framebuffer clip rect, so no caller can write
 * outside the buffer regardless of the coordinates it passes.
 */
#include "runny.h"
#include <math.h>

static u32 s_pixels[FB_W_MAX * FB_H];
Framebuffer g_fb;

void fb_init(void)
{
    g_fb.px = s_pixels;
    g_fb.h = FB_H;
    fb_set_width(960);
}

void fb_set_width(int w)
{
    w = clampi(w, FB_W_MIN, FB_W_MAX) & ~1;
    g_fb.w = w;
    fb_clip_reset();
}

void fb_clip_reset(void)
{
    g_fb.cx0 = 0;
    g_fb.cy0 = 0;
    g_fb.cx1 = g_fb.w;
    g_fb.cy1 = g_fb.h;
}

void fb_clip(int x0, int y0, int x1, int y1)
{
    g_fb.cx0 = clampi(x0, 0, g_fb.w);
    g_fb.cy0 = clampi(y0, 0, g_fb.h);
    g_fb.cx1 = clampi(x1, g_fb.cx0, g_fb.w);
    g_fb.cy1 = clampi(y1, g_fb.cy0, g_fb.h);
}

void fb_fill(u32 color)
{
    u32 c = color & 0x00FFFFFFu;
    size_t n = (size_t)g_fb.w * (size_t)g_fb.h;
    for (size_t i = 0; i < n; i++) g_fb.px[i] = c;
}

/* Clip [x,x+w) x [y,y+h) to the clip rect. Returns false when empty. */
static bool clip_rect(int *x, int *y, int *w, int *h)
{
    long long x0 = *x, y0 = *y, x1 = (long long)*x + *w, y1 = (long long)*y + *h;
    if (x0 < g_fb.cx0) x0 = g_fb.cx0;
    if (y0 < g_fb.cy0) y0 = g_fb.cy0;
    if (x1 > g_fb.cx1) x1 = g_fb.cx1;
    if (y1 > g_fb.cy1) y1 = g_fb.cy1;
    if (x1 <= x0 || y1 <= y0) return false;
    *x = (int)x0; *y = (int)y0; *w = (int)(x1 - x0); *h = (int)(y1 - y0);
    return true;
}

void fb_rect(int x, int y, int w, int h, u32 color)
{
    if (!clip_rect(&x, &y, &w, &h)) return;
    u32 c = color & 0x00FFFFFFu;
    for (int j = 0; j < h; j++) {
        u32 *row = g_fb.px + (size_t)(y + j) * g_fb.w + x;
        for (int i = 0; i < w; i++) row[i] = c;
    }
}

u32 color_mix(u32 a, u32 b, int t)
{
    t = clampi(t, 0, 256);
    u32 ra = (a >> 16) & 255, ga = (a >> 8) & 255, ba = a & 255;
    u32 rb = (b >> 16) & 255, gb = (b >> 8) & 255, bb = b & 255;
    u32 r = (ra * (u32)(256 - t) + rb * (u32)t) >> 8;
    u32 g = (ga * (u32)(256 - t) + gb * (u32)t) >> 8;
    u32 bl = (ba * (u32)(256 - t) + bb * (u32)t) >> 8;
    return 0xFF000000u | (r << 16) | (g << 8) | bl;
}

void fb_rect_blend(int x, int y, int w, int h, u32 color, int alpha)
{
    if (alpha <= 0) return;
    if (alpha >= 255) { fb_rect(x, y, w, h, color); return; }
    if (!clip_rect(&x, &y, &w, &h)) return;
    int t = alpha + (alpha >> 7); /* 0..256 */
    for (int j = 0; j < h; j++) {
        u32 *row = g_fb.px + (size_t)(y + j) * g_fb.w + x;
        for (int i = 0; i < w; i++) row[i] = color_mix(row[i], color, t) & 0x00FFFFFFu;
    }
}

void fb_frame(int x, int y, int w, int h, int t, u32 color)
{
    fb_rect(x, y, w, t, color);
    fb_rect(x, y + h - t, w, t, color);
    fb_rect(x, y + t, t, h - 2 * t, color);
    fb_rect(x + w - t, y + t, t, h - 2 * t, color);
}

void fb_blit(const Sprite *s, int dx, int dy, int dw, int dh, u32 tint, int tint_a, int alpha)
{
    if (!s || !s->px || s->w <= 0 || s->h <= 0 || dw <= 0 || dh <= 0 || alpha <= 0) return;
    if (dw > 4 * FB_W_MAX || dh > 4 * FB_H) return; /* nonsense sizes */
    int x = dx, y = dy, w = dw, h = dh;
    if (!clip_rect(&x, &y, &w, &h)) return;

    static int sx_of[FB_W_MAX];
    for (int i = 0; i < w; i++) {
        int sx = (int)(((long long)(x + i - dx) * s->w) / dw);
        sx_of[i] = clampi(sx, 0, s->w - 1);
    }
    int tt = clampi(tint_a, 0, 255);
    tt += tt >> 7;
    int at = clampi(alpha, 0, 255);
    at += at >> 7;
    bool plain = (tt == 0 && at >= 256);

    for (int j = 0; j < h; j++) {
        int sy = (int)(((long long)(y + j - dy) * s->h) / dh);
        sy = clampi(sy, 0, s->h - 1);
        const u32 *src = s->px + (size_t)sy * s->w;
        u32 *dst = g_fb.px + (size_t)(y + j) * g_fb.w + x;
        if (plain) {
            for (int i = 0; i < w; i++) {
                u32 p = src[sx_of[i]];
                if (p >> 24) dst[i] = p & 0x00FFFFFFu;
            }
        } else {
            for (int i = 0; i < w; i++) {
                u32 p = src[sx_of[i]];
                if (!(p >> 24)) continue;
                if (tt) p = color_mix(p, tint, tt);
                if (at < 256) p = color_mix(dst[i], p, at);
                dst[i] = p & 0x00FFFFFFu;
            }
        }
    }
}

/* Rotated + scaled blit around the destination centre (cx, cy), inverse-mapped per pixel. */
void fb_blit_rot(const Sprite *s, float cx, float cy, float dw, float dh, float angle)
{
    if (!s || !s->px || s->w <= 0 || s->h <= 0 || !(dw >= 1.0f) || !(dh >= 1.0f)) return;
    if (dw > 2.0f * FB_H || dh > 2.0f * FB_H || !(cx > -1e6f && cx < 1e6f && cy > -1e6f && cy < 1e6f)) return;
    float c = cosf(angle), sn = sinf(angle);
    float hw = dw * 0.5f, hh = dh * 0.5f;
    float ex = fabsf(c) * hw + fabsf(sn) * hh, ey = fabsf(sn) * hw + fabsf(c) * hh;
    int x0 = (int)floorf(cx - ex), x1 = (int)ceilf(cx + ex);
    int y0 = (int)floorf(cy - ey), y1 = (int)ceilf(cy + ey);
    int x = x0, y = y0, w = x1 - x0, h = y1 - y0;
    if (!clip_rect(&x, &y, &w, &h)) return;
    float sxs = (float)s->w / dw, sys = (float)s->h / dh;
    for (int j = 0; j < h; j++) {
        float py = (float)(y + j) + 0.5f - cy;
        u32 *dst = g_fb.px + (size_t)(y + j) * g_fb.w + x;
        for (int i = 0; i < w; i++) {
            float px = (float)(x + i) + 0.5f - cx;
            float u = (px * c + py * sn + hw) * sxs;    /* rotate back by -angle */
            float v = (-px * sn + py * c + hh) * sys;
            if (u < 0 || v < 0) continue;
            int iu = (int)u, iv = (int)v;
            if (iu >= s->w || iv >= s->h) continue;
            u32 p = s->px[(size_t)iv * s->w + iu];
            if (p >> 24) dst[i] = p & 0x00FFFFFFu;
        }
    }
}

/* ---------------------------------------------------------------- font */

typedef struct { char ch; const char *rows[7]; } GlyphDef;

static const GlyphDef k_glyphs[] = {
    {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
    {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
    {'"', {".#.#.", ".#.#.", ".....", ".....", ".....", ".....", "....."}},
    {'%', {"##...", "##..#", "...#.", "..#..", ".#...", "#..##", "...##"}},
    {'&', {".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"}},
    {'\'', {"..#..", "..#..", ".....", ".....", ".....", ".....", "....."}},
    {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
    {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
    {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {',', {".....", ".....", ".....", ".....", ".##..", "..#..", ".#..."}},
    {'-', {".....", ".....", ".....", ".####", ".....", ".....", "....."}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
    {'/', {"....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...."}},
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {':', {".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."}},
    {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."}},
    {'D', {"###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".####"}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'x', {".....", ".....", "#...#", ".#.#.", "..#..", ".#.#.", "#...#"}},
    {'\xB7', {".....", ".....", ".#...", ".#...", ".....", ".....", "....."}}, /* middle dot */
};

/* Bold glyph rows: 6 bits wide (glyph OR glyph>>1), indexed by byte value. */
static u8 s_glyph[256][7];
static bool s_has_glyph[256];

void font_init(void)
{
    for (size_t g = 0; g < COUNT_OF(k_glyphs); g++) {
        u8 c = (u8)k_glyphs[g].ch;
        for (int r = 0; r < 7; r++) {
            const char *row = k_glyphs[g].rows[r];
            u8 bits = 0;
            for (int i = 0; i < 5 && row[i]; i++)
                if (row[i] == '#') bits |= (u8)(1u << (5 - i));
            s_glyph[c][r] = (u8)(bits | (bits >> 1));
        }
        s_has_glyph[c] = true;
    }
}

static int glyph_index(char ch)
{
    u8 c = (u8)ch;
    if (s_has_glyph[c]) return c;
    if (c >= 'a' && c <= 'z' && s_has_glyph[c - 32]) return c - 32;
    return '?';
}

int text_width(const char *s, int p)
{
    if (!s || p <= 0) return 0;
    size_t n = strnlen(s, 256);
    if (n == 0) return 0;
    return (int)n * 7 * p - p;
}

void text_draw(int x, int y, int p, u32 color, const char *s)
{
    if (!s || p <= 0) return;
    for (size_t k = 0; k < 256 && s[k]; k++) {
        int g = glyph_index(s[k]);
        int gx = x + (int)k * 7 * p;
        if (gx >= g_fb.cx1) break;
        if (gx + 6 * p <= g_fb.cx0) continue;
        for (int r = 0; r < 7; r++) {
            u8 bits = s_glyph[g][r];
            if (!bits) continue;
            int i = 0;
            while (i < 6) {
                if (!(bits & (1u << (5 - i)))) { i++; continue; }
                int run = i;
                while (run < 6 && (bits & (1u << (5 - run)))) run++;
                fb_rect(gx + i * p, y + r * p, (run - i) * p, p, color);
                i = run;
            }
        }
    }
}

void text_draw_shadow(int x, int y, int p, u32 color, u32 shadow, int off, const char *s)
{
    if (off > 0) text_draw(x + off, y + off, p, shadow, s);
    text_draw(x, y, p, color, s);
}
