/*
 * Runny for Windows - entry point, window, input, frame pacing and presentation.
 *
 * The game renders into a fixed-height 540-line software framebuffer whose width
 * follows the window aspect (like the original's world width), which GDI scales to
 * the window with nearest-neighbour filtering. Frame pacing uses DwmFlush (v-sync of
 * the desktop compositor) with a timer-based fallback.
 */
#include "runny.h"
#include <windowsx.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <objbase.h>

static HWND s_hwnd;
static HDC s_dc;
static RECT s_dest;                 /* framebuffer destination inside the client area */
static int s_client_w = 1, s_client_h = 1;
static bool s_fullscreen;
static WINDOWPLACEMENT s_prev_place = {sizeof(WINDOWPLACEMENT)};
static bool s_mouse_down;           /* left button held on the play area */
static bool s_sliding;              /* left button dragging the volume slider */
static int s_drag_last_y;
static float s_drag_accum;
static bool s_minimized;

/* ---------------------------------------------------------------- helpers */

void platform_open_url(const wchar_t *url)
{
    /* Only the two fixed, hard-coded https links of the original are ever opened. */
    if (!url || wcsncmp(url, L"https://", 8) != 0) return;
    if (s_fullscreen) ShowWindow(s_hwnd, SW_MINIMIZE);
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

static void update_layout(void)
{
    RECT rc;
    GetClientRect(s_hwnd, &rc);
    s_client_w = rc.right > 1 ? rc.right : 1;
    s_client_h = rc.bottom > 1 ? rc.bottom : 1;

    int fbw = (int)((long long)FB_H * s_client_w / s_client_h);
    fb_set_width(fbw);
    game_resize((float)g_fb.w / FB_SCALE);

    /* fit the framebuffer into the client area, letterboxing if the aspect is extreme */
    double sx = (double)s_client_w / g_fb.w, sy = (double)s_client_h / g_fb.h;
    double s = sx < sy ? sx : sy;
    int dw = (int)(g_fb.w * s + 0.5), dh = (int)(g_fb.h * s + 0.5);
    s_dest.left = (s_client_w - dw) / 2;
    s_dest.top = (s_client_h - dh) / 2;
    s_dest.right = s_dest.left + dw;
    s_dest.bottom = s_dest.top + dh;
}

/* Maps a client point to framebuffer pixels; false when it lies outside (outputs still set). */
static bool client_to_fb(int cx, int cy, int *fx, int *fy)
{
    int dw = s_dest.right - s_dest.left, dh = s_dest.bottom - s_dest.top;
    *fx = *fy = -1;
    if (dw <= 0 || dh <= 0) return false;
    *fx = (int)((long long)(cx - s_dest.left) * g_fb.w / dw);
    *fy = (int)((long long)(cy - s_dest.top) * g_fb.h / dh);
    return *fx >= 0 && *fy >= 0 && *fx < g_fb.w && *fy < g_fb.h;
}


static void present(HDC dc)
{
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = g_fb.w;
    bi.bmiHeader.biHeight = -g_fb.h;      /* top-down */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    /* letterbox bars */
    if (s_dest.left > 0) {
        PatBlt(dc, 0, 0, s_dest.left, s_client_h, BLACKNESS);
        PatBlt(dc, s_dest.right, 0, s_client_w - s_dest.right, s_client_h, BLACKNESS);
    }
    if (s_dest.top > 0) {
        PatBlt(dc, 0, 0, s_client_w, s_dest.top, BLACKNESS);
        PatBlt(dc, 0, s_dest.bottom, s_client_w, s_client_h - s_dest.bottom, BLACKNESS);
    }
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, s_dest.left, s_dest.top, s_dest.right - s_dest.left, s_dest.bottom - s_dest.top,
                  0, 0, g_fb.w, g_fb.h, g_fb.px, &bi, DIB_RGB_COLORS, SRCCOPY);
}

static void render_frame(void)
{
    fb_clip_reset();
    game_render_world();
    fb_clip_reset();
    ui_render();
}

static void toggle_fullscreen(void)
{
    DWORD style = (DWORD)GetWindowLongPtrW(s_hwnd, GWL_STYLE);
    if (!s_fullscreen) {
        MONITORINFO mi = {sizeof mi};
        if (!GetWindowPlacement(s_hwnd, &s_prev_place) ||
            !GetMonitorInfoW(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), &mi))
            return;
        SetWindowLongPtrW(s_hwnd, GWL_STYLE, (LONG_PTR)((style & ~(DWORD)WS_OVERLAPPEDWINDOW) | WS_POPUP));
        SetWindowPos(s_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        s_fullscreen = true;
    } else {
        SetWindowLongPtrW(s_hwnd, GWL_STYLE, (LONG_PTR)((style & ~(DWORD)WS_POPUP) | WS_OVERLAPPEDWINDOW));
        SetWindowPlacement(s_hwnd, &s_prev_place);
        SetWindowPos(s_hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        s_fullscreen = false;
    }
    update_layout();
}

/* ---------------------------------------------------------------- input */

static void on_confirm_key(void)
{
    switch (g_view.state) {
    case GS_START: case GS_GAMEOVER: game_start(); break;
    case GS_PLAYING: game_jump(); break;
    case GS_PAUSED: break;
    }
}

/* Escape (fixed) and the gamepad pause button: pause / resume, close a panel, leave game over. */
static void on_back(void)
{
    if (g_view.state == GS_PLAYING) game_pause();
    else if (g_view.state == GS_PAUSED) game_resume();
    else if (g_view.state == GS_START && g_view.panel == PANEL_CONTROLS) g_view.panel = PANEL_OPTIONS;
    else if (g_view.state == GS_START && g_view.panel != PANEL_NONE) g_view.panel = PANEL_NONE;
    else if (g_view.state == GS_GAMEOVER) game_to_menu();
}

#ifdef RUNNY_PADSIM
void input_sim_press(int id);   /* test build only */
void game_debug_skip(void);
void game_debug_dash(void);
#endif

static void on_key(WPARAM vk, LPARAM lp)
{
    bool repeat = (lp & (1 << 30)) != 0;
#ifdef RUNNY_PADSIM
    {
        static const struct { WPARAM vk; int id; } sim[] = {
            {VK_NUMPAD8, PAD_UP}, {VK_NUMPAD2, PAD_DOWN}, {VK_NUMPAD4, PAD_LEFT}, {VK_NUMPAD6, PAD_RIGHT},
            {VK_NUMPAD5, PAD_A}, {VK_NUMPAD0, PAD_B}, {VK_NUMPAD9, PAD_START}, {VK_NUMPAD7, PAD_X},
        };
        if (vk == VK_NUMPAD3) { if (!repeat) game_debug_skip(); return; }
        if (vk == VK_NUMPAD1) { if (!repeat) game_debug_dash(); return; }
        for (size_t i = 0; i < COUNT_OF(sim); i++)
            if (sim[i].vk == vk) { if (!repeat) input_sim_press(sim[i].id); return; }
    }
#endif
    if (input_capturing(NULL, NULL)) {       /* the controls panel waits for a key */
        if (!repeat) input_capture_key((int)vk);
        return;
    }
    input_used_keyboard();
    switch (vk) {
    case VK_F11:
        if (!repeat) toggle_fullscreen();
        return;
    case VK_ESCAPE:
        if (!repeat) on_back();
        return;
    case VK_RETURN:
        if (repeat) return;
        if (g_view.state == GS_PAUSED) game_resume();
        else if (g_view.state != GS_PLAYING) game_start();
        return;
    default:
        break;
    }
    if (repeat) return;
    switch (input_action_for_key((int)vk)) {
    case ACT_JUMP: on_confirm_key(); break;
    case ACT_SLAM: game_fast_fall(); break;
    case ACT_PAUSE:
        if (g_view.state == GS_PLAYING) game_pause();
        else if (g_view.state == GS_PAUSED) game_resume();
        break;
    default: break;
    }
}

static bool pad_action(u32 pressed, int act)
{
    for (int s = 0; s < BIND_SLOTS; s++) {
        int id = g_save.pads[act][s];
        if (id > 0 && (pressed & (1u << id))) return true;
    }
    return false;
}

#define PAD_BIT(b) (1u << (b))
static const u32 k_nav_bits[4] = {
    PAD_BIT(PAD_UP) | PAD_BIT(PAD_LS_UP), PAD_BIT(PAD_DOWN) | PAD_BIT(PAD_LS_DOWN),
    PAD_BIT(PAD_LEFT) | PAD_BIT(PAD_LS_LEFT), PAD_BIT(PAD_RIGHT) | PAD_BIT(PAD_LS_RIGHT),
};
static float s_nav_hold;   /* seconds a direction has been held in a menu, for auto-repeat */

/* Menus (start, panels, pause, game over): d-pad / left stick move the focus, A presses,
   B and Start go back. These menu buttons are fixed; the bindings apply to play. */
static void on_pad_menu(u32 pressed)
{
    if (pressed & (PAD_BIT(PAD_B) | PAD_BIT(PAD_START) | PAD_BIT(PAD_BACK))) { on_back(); return; }
    if (pressed & PAD_BIT(PAD_A)) { ui_nav_press(); return; }
    for (int d = 0; d < 4; d++)
        if (pressed & k_nav_bits[d]) { ui_nav((NavDir)d); s_nav_hold = 0; }
}

/* held direction in a menu: repeat after 0.4 s, then every 0.1 s */
static void pad_menu_repeat(float dt)
{
    u32 held = input_pads_held();
    int dir = -1;
    for (int d = 0; d < 4 && dir < 0; d++)
        if (held & k_nav_bits[d]) dir = d;
    if (dir < 0 || g_view.state == GS_PLAYING || input_capturing(NULL, NULL)) { s_nav_hold = 0; return; }
    s_nav_hold += dt;
    if (s_nav_hold >= 0.4f) {
        ui_nav((NavDir)dir);
        s_nav_hold -= 0.1f;   /* next repeat in 0.1 s */
    }
}

static void on_pad(u32 pressed)
{
    if (input_capture_pad(pressed)) return;   /* the controls panel waits for a button */
    if (g_view.state != GS_PLAYING) { on_pad_menu(pressed); return; }
    if (pad_action(pressed, ACT_PAUSE)) { on_back(); return; }
    if (pad_action(pressed, ACT_JUMP)) {
        if (g_view.state == GS_PAUSED) game_resume();
        else on_confirm_key();
    }
    if (pad_action(pressed, ACT_SLAM)) game_fast_fall();
}

static void on_mouse_down(int cx, int cy)
{
    int fx, fy;
    bool inside = client_to_fb(cx, cy, &fx, &fy);
    UiAction a = UI_NONE;
    if (inside) {
        ui_set_mouse(fx, fy);
        a = ui_hit(fx, fy);
    }
    if (a == UI_SLIDER || a == UI_MSLIDER) {
        s_sliding = true;
        ui_slider_grab(a);
        ui_slider_drag(fx, false);
    } else if (a != UI_NONE) {
        ui_activate(a);
    } else if (g_view.state == GS_PLAYING) {
        s_mouse_down = true;
        game_jump();
    }
}

static void end_drag(int cx, int cy)
{
    if (s_sliding) {
        int fx, fy;
        client_to_fb(cx, cy, &fx, &fy);
        ui_slider_drag(fx, true);
    }
    s_sliding = false;
    s_mouse_down = false;
}

/* ---------------------------------------------------------------- window proc */

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        s_minimized = (wp == SIZE_MINIMIZED);
        if (s_minimized) game_pause();
        else if (s_hwnd) update_layout();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) {
            game_pause();
            if (s_sliding) { ui_slider_commit(); s_sliding = false; }
            s_mouse_down = false;
        }
        return 0;
    case WM_ENTERSIZEMOVE:
        /* moving/resizing runs a modal loop that starves the game loop: pause instead of freezing */
        game_pause();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = 480;
        mm->ptMinTrackSize.y = 300;
        return 0;
    }
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lp;
        if (!s_fullscreen && r)
            SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        render_frame();
        present(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN:
        on_key(wp, lp);
        return 0;
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN && (lp & (1 << 29))) {
            if (!(lp & (1 << 30))) toggle_fullscreen();
            return 0;
        }
        if (wp == VK_F10) return 0;    /* don't enter the (non-existent) menu */
        break;
    case WM_SYSCHAR:
        if (wp == VK_RETURN) return 0; /* no beep on Alt+Enter */
        break;
    case WM_MENUCHAR:
        return MAKELRESULT(0, MNC_CLOSE);
    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        s_drag_last_y = GET_Y_LPARAM(lp);
        s_drag_accum = 0;
        on_mouse_down(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return 0;
    case WM_LBUTTONUP:
        end_drag(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)lp != hwnd && (s_sliding || s_mouse_down)) {
            if (s_sliding) ui_slider_commit();
            s_sliding = s_mouse_down = false;
        }
        return 0;
    case WM_RBUTTONDOWN:
        game_fast_fall();
        return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp), fx, fy;
        if (client_to_fb(x, y, &fx, &fy)) ui_set_mouse(fx, fy);
        else ui_set_mouse(-1, -1);
        if (s_sliding) {
            ui_slider_drag(fx, false);
        } else if (s_mouse_down && g_view.state == GS_PLAYING) {
            /* swipe down = slam (original: drag delta > 5 logical px) */
            int dh = s_dest.bottom - s_dest.top;
            float scale = dh > 0 ? (float)FB_H / (float)dh : 1.0f;
            s_drag_accum += (float)(y - s_drag_last_y) * scale;
            if (s_drag_accum > 8.0f) { game_fast_fall(); s_drag_accum = 0; }
            else if (s_drag_accum < 0) s_drag_accum = 0;
        }
        s_drag_last_y = y;
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt;
            int fx, fy;
            bool hand = false;
            if (GetCursorPos(&pt) && ScreenToClient(hwnd, &pt) && client_to_fb(pt.x, pt.y, &fx, &fy))
                hand = ui_hit(fx, fy) != UI_NONE;
            SetCursor(LoadCursorW(NULL, hand ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------------------------------------------------------------- startup hardening */

static void harden_process(void)
{
    /* Fail fast on heap corruption; load DLLs from System32 only (no DLL planting). */
    HeapSetInformation(NULL, HeapEnableTerminationOnCorruption, NULL, 0);
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (k32) {
        typedef BOOL(WINAPI * SetDefaultDllDirectoriesFn)(DWORD);
        SetDefaultDllDirectoriesFn fn = (SetDefaultDllDirectoriesFn)(void *)GetProcAddress(k32, "SetDefaultDllDirectories");
        if (fn) fn(LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    SetDllDirectoryW(L"");
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)cmd;
    harden_process();
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    save_load();
    font_init();
    if (!art_init(g_save.skin)) {
        MessageBoxW(NULL, L"Runny could not initialise its graphics.", L"Runny", MB_ICONERROR);
        return 1;
    }
    fb_init();
    game_init();
    audio_init(inst);
    audio_set_enabled(g_save.sfx);
    audio_set_sfx_volume(g_save.sfx_volume);
    audio_set_music_volume(g_save.music_volume);
    audio_music_enable(g_save.music_on);

    WNDCLASSEXW wc = {sizeof wc};
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"RunnyWindow";
    if (!RegisterClassExW(&wc)) return 1;

    /* initial size: 16:9 client, about 2/3 of the work area height */
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int wh = (work.bottom - work.top) * 2 / 3;
    if (wh < 360) wh = 360;
    int ww = wh * 16 / 9;
    RECT r = {0, 0, ww, wh};
    DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRectEx(&r, style, FALSE, 0);
    int x = work.left + ((work.right - work.left) - (r.right - r.left)) / 2;
    int y = work.top + ((work.bottom - work.top) - (r.bottom - r.top)) / 2;

    s_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Runny", style, x, y, r.right - r.left, r.bottom - r.top,
                             NULL, NULL, inst, NULL);
    if (!s_hwnd) return 1;
    s_dc = GetDC(s_hwnd);
    update_layout();
    ShowWindow(s_hwnd, show);
    UpdateWindow(s_hwnd);

    timeBeginPeriod(1);
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    bool running = true;

    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        if (s_minimized) {
            WaitMessage();
            QueryPerformanceCounter(&last);
            continue;
        }

        QueryPerformanceCounter(&now);
        float dt = (float)((double)(now.QuadPart - last.QuadPart) / (double)freq.QuadPart);
        last = now;
        u32 pad = input_poll_pads();
#ifdef RUNNY_PADSIM
        bool focused = !s_minimized;   /* test build: driven by posted messages, maybe from the background */
#else
        bool focused = !s_minimized && GetForegroundWindow() == s_hwnd;
#endif
        if (pad && focused) on_pad(pad);
        if (focused) pad_menu_repeat(dt);
        game_update(dt);
        /* music plays while the window is in front and the game is not paused (main.dart _syncMusic) */
        audio_music_active(!s_minimized && GetForegroundWindow() == s_hwnd && g_view.state != GS_PAUSED);
#ifdef RUNNY_BENCH
        /* Benchmark build: auto-play, log average render/present cost to runny_bench.txt. */
        static double t_render, t_present;
        static int frames;
        LARGE_INTEGER b0, b1, b2;
        if (g_view.state != GS_PLAYING) game_start();
        if ((frames % 25) == 0) game_jump();
        QueryPerformanceCounter(&b0);
        render_frame();
        QueryPerformanceCounter(&b1);
        present(s_dc);
        GdiFlush();
        QueryPerformanceCounter(&b2);
        t_render += (double)(b1.QuadPart - b0.QuadPart) / (double)freq.QuadPart;
        t_present += (double)(b2.QuadPart - b1.QuadPart) / (double)freq.QuadPart;
        if (++frames == 600) {
            FILE *bf = NULL;
            if (fopen_s(&bf, "runny_bench.txt", "a") == 0 && bf) {
                fprintf(bf, "fb %dx%d -> client %dx%d: render %.3f ms, present %.3f ms per frame\n", g_fb.w,
                        g_fb.h, s_client_w, s_client_h, t_render * 1000.0 / frames, t_present * 1000.0 / frames);
                fclose(bf);
            }
            frames = 0;
            t_render = t_present = 0;
        }
#else
        render_frame();
        present(s_dc);
        GdiFlush();
#endif

        /* pacing: compositor v-sync; fall back to ~60 fps; idle menus in background run slower */
        bool background = GetForegroundWindow() != s_hwnd;
        if (background && g_view.state != GS_PLAYING) {
            Sleep(33);
        } else if (FAILED(DwmFlush())) {
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            double spent = (double)(t.QuadPart - now.QuadPart) / (double)freq.QuadPart;
            double wait = 1.0 / 60.0 - spent;
            if (wait > 0.001) Sleep((DWORD)(wait * 1000.0));
        } else {
            /* DwmFlush can return at once (e.g. window fully occluded): never spin a core */
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            if ((double)(t.QuadPart - now.QuadPart) / (double)freq.QuadPart < 0.004) Sleep(4);
        }
    }

    timeEndPeriod(1);
    audio_shutdown();
    save_write();
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}
