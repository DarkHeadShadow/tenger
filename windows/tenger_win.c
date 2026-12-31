/* Tenger képernyőkímélő – Windows (.scr) – (c) 2026 DarkHeadShadow
 *
 * Képernyőkímélő-paraméterek (Windows hívja):
 *   /s          futtatás teljes képernyőn
 *   /p <HWND>   kis előnézet a Képernyőkímélő-beállítások ablakban
 *   /c[:HWND]   beállítások ablaka (a beállítások helye: HKCU\Software\Tenger)
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <GL/gl.h>
#include <stdlib.h>
#include <ctype.h>
#include "../common/ocean_common.h"
#include "resource.h"

static HWND g_hwnd;
static int g_preview = 0, g_running = 1, g_ptInit = 0;
static POINT g_startPt;
static ULONGLONG g_startTick;

static void *win_getproc(const char *name) {
    void *p = (void *)wglGetProcAddress(name);
    if (p == 0 || p == (void *)1 || p == (void *)2 || p == (void *)3 || p == (void *)-1) {
        HMODULE m = GetModuleHandleA("opengl32.dll");
        p = (void *)GetProcAddress(m, name);
    }
    return p;
}

static void quit_ss(HWND h) {
    /* az első fél másodperc bemeneteit figyelmen kívül hagyja */
    if (GetTickCount64() - g_startTick < 600) return;
    PostMessage(h, WM_CLOSE, 0, 0);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SETCURSOR:
        if (!g_preview) { SetCursor(NULL); return TRUE; }
        break;
    case WM_MOUSEMOVE:
        if (!g_preview) {
            POINT p; GetCursorPos(&p);
            if (!g_ptInit) { g_startPt = p; g_ptInit = 1; }
            else if (abs(p.x - g_startPt.x) > 10 || abs(p.y - g_startPt.y) > 10) quit_ss(h);
        }
        break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_MOUSEWHEEL:
        if (!g_preview) quit_ss(h);
        break;
    case WM_ACTIVATEAPP:
        if (!g_preview && !w) quit_ss(h);
        break;
    case WM_SYSCOMMAND:
        if (!g_preview && (w == SC_SCREENSAVE || w == SC_MONITORPOWER)) return 0;
        break;
    case WM_CLOSE:
        g_running = 0; DestroyWindow(h); return 0;
    case WM_DESTROY:
        g_running = 0; PostQuitMessage(0); return 0;
    }
    return DefWindowProc(h, m, w, l);
}

/* ---- beállítások ---- */

enum { S_SPEED, S_HEIGHT, S_GLOW, S_FOAM, S_BRIGHT, S_VIEW, S_QUALITY, S_COUNT };
static const struct { const wchar_t *name; int def, min, max; } SET[S_COUNT] = {
    { L"Sebesseg",      100,  20, 200 },   /* százalék */
    { L"Hullammagassag",100,  40, 150 },
    { L"Fenyerek",      100,   0, 200 },
    { L"Tajtek",        100,   0, 200 },
    { L"Fenyero",       100,  40, 160 },
    { L"Nezet",           0,   0,   1 },
    { L"Reszletesseg",    1,   0,   3 },
};
static const int QUALITY_W[4] = { 1280, 1920, 2560, 0 };   /* képpont kijelzőnként; 0 = teljes */
static int g_set[S_COUNT];

static void settings_defaults(void) {
    for (int i = 0; i < S_COUNT; i++) g_set[i] = SET[i].def;
}

static void settings_load(void) {
    settings_defaults();
    for (int i = 0; i < S_COUNT; i++) {
        DWORD v, n = sizeof v;
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Tenger", SET[i].name, RRF_RT_REG_DWORD, NULL, &v, &n) == ERROR_SUCCESS
            && (int)v >= SET[i].min && (int)v <= SET[i].max) g_set[i] = (int)v;
    }
}

static int settings_save(void) {
    int ok = 1;
    for (int i = 0; i < S_COUNT; i++) {
        DWORD v = (DWORD)g_set[i];
        if (RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Tenger", SET[i].name, REG_DWORD, &v, sizeof v) != ERROR_SUCCESS) ok = 0;
    }
    return ok;
}

static ocean_params current_params(void) {
    ocean_params p;
    p.height = g_set[S_HEIGHT] / 100.f; p.glow = g_set[S_GLOW] / 100.f;
    p.foam = g_set[S_FOAM] / 100.f;     p.bright = g_set[S_BRIGHT] / 100.f;
    p.view = (float)g_set[S_VIEW];      p.maxw = QUALITY_W[g_set[S_QUALITY]];
    return p;
}

static double clock_s(void) {
    LARGE_INTEGER f, n;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&n);
    return (double)n.QuadPart / (double)f.QuadPart;
}

/* OpenGL indítása egy ablakon; hiba esetén 0, és o_err tartalmazza az okát */
static int gl_start(HWND h, HDC *dc, HGLRC *rc) {
    PIXELFORMATDESCRIPTOR pfd;
    ZeroMemory(&pfd, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cAlphaBits = 8;
    *dc = GetDC(h);
    SetPixelFormat(*dc, ChoosePixelFormat(*dc, &pfd), &pfd);
    *rc = wglCreateContext(*dc);
    if (!*rc || !wglMakeCurrent(*dc, *rc)) {
        snprintf(o_err, sizeof o_err, "Nem sikerült OpenGL-t indítani.");
        return 0;
    }
    return ocean_init(win_getproc);
}

static void show_gl_error(void) {
    wchar_t w[2048];
    MultiByteToWideChar(CP_UTF8, 0, o_err, -1, w, 2048);
    w[2047] = 0;
    MessageBoxW(NULL, w, L"Tenger – OpenGL hiba", MB_ICONERROR);
}

static HDC c_dc; static HGLRC c_rc;
static HWND c_view;
static double c_time, c_last;

static void config_value(HWND d, int i) {
    wchar_t b[16];
    wsprintfW(b, L"%d%%", g_set[i]);
    SetDlgItemTextW(d, IDC_VAL0 + i, b);
}

static void config_show(HWND d) {
    for (int i = S_SPEED; i <= S_BRIGHT; i++) {
        SendDlgItemMessageW(d, IDC_SPEED + i, TBM_SETPOS, TRUE, g_set[i]);
        config_value(d, i);
    }
    SendDlgItemMessageW(d, IDC_VIEW, CB_SETCURSEL, g_set[S_VIEW], 0);
    SendDlgItemMessageW(d, IDC_QUALITY, CB_SETCURSEL, g_set[S_QUALITY], 0);
}

static INT_PTR CALLBACK ConfigProc(HWND d, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_INITDIALOG: {
        static const wchar_t *VIEWS[] = { L"Ferde rálátás", L"Magasabbról, lefelé" };
        static const wchar_t *QUALS[] = { L"Takarékos (1280)", L"Normál (1920)", L"Részletes (2560)", L"A kijelző teljes felbontása" };
        for (int i = S_SPEED; i <= S_BRIGHT; i++) {
            SendDlgItemMessageW(d, IDC_SPEED + i, TBM_SETRANGE, FALSE, MAKELPARAM(SET[i].min, SET[i].max));
            SendDlgItemMessageW(d, IDC_SPEED + i, TBM_SETPAGESIZE, 0, 10);
        }
        for (int i = 0; i < 2; i++) SendDlgItemMessageW(d, IDC_VIEW, CB_ADDSTRING, 0, (LPARAM)VIEWS[i]);
        for (int i = 0; i < 4; i++) SendDlgItemMessageW(d, IDC_QUALITY, CB_ADDSTRING, 0, (LPARAM)QUALS[i]);
        config_show(d);

        HWND box = GetDlgItem(d, IDC_PREVIEW);
        RECT r; GetWindowRect(box, &r); MapWindowPoints(NULL, d, (POINT *)&r, 2);
        c_view = CreateWindowExW(0, L"TengerElonezet", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                 r.left, r.top, r.right - r.left, r.bottom - r.top, d, NULL, GetModuleHandleW(NULL), NULL);
        if (c_view && gl_start(c_view, &c_dc, &c_rc)) {
            ShowWindow(box, SW_HIDE);
            c_last = clock_s();
            SetTimer(d, 1, 33, NULL);
        } else if (c_view) {
            DestroyWindow(c_view); c_view = NULL;   /* előnézet nélkül is állítható */
        }
        return TRUE;
    }
    case WM_TIMER: {
        RECT r; ocean_params p = current_params();
        double n = clock_s();
        c_time += (n - c_last) * g_set[S_SPEED] / 100.0; c_last = n;
        GetClientRect(c_view, &r);
        ocean_render(r.right, r.bottom, c_time, &p);
        SwapBuffers(c_dc);
        return TRUE;
    }
    case WM_HSCROLL:
        for (int i = S_SPEED; i <= S_BRIGHT; i++)
            if ((HWND)l == GetDlgItem(d, IDC_SPEED + i)) {
                g_set[i] = (int)SendMessageW((HWND)l, TBM_GETPOS, 0, 0);
                config_value(d, i);
            }
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_VIEW: case IDC_QUALITY:
            if (HIWORD(w) == CBN_SELCHANGE) {
                int s = (int)SendMessageW((HWND)l, CB_GETCURSEL, 0, 0);
                if (s >= 0) g_set[LOWORD(w) == IDC_VIEW ? S_VIEW : S_QUALITY] = s;
            }
            return TRUE;
        case IDC_DEFAULTS: settings_defaults(); config_show(d); return TRUE;
        case IDOK:
            if (!settings_save()) {
                MessageBoxW(d, L"Nem sikerült elmenteni a beállításokat.", L"Tenger", MB_ICONERROR);
                return TRUE;
            }
            EndDialog(d, IDOK); return TRUE;
        case IDCANCEL: EndDialog(d, IDCANCEL); return TRUE;
        }
        break;
    case WM_DESTROY:
        KillTimer(d, 1);
        if (c_rc) { wglMakeCurrent(NULL, NULL); wglDeleteContext(c_rc); c_rc = NULL; }
        break;
    }
    return FALSE;
}

static int show_config(HINSTANCE hi, HWND owner) {
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    WNDCLASSW wc;
    InitCommonControlsEx(&ic);
    ZeroMemory(&wc, sizeof wc);
    wc.style = CS_OWNDC; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = L"TengerElonezet";
    RegisterClassW(&wc);
    if (!IsWindow(owner)) owner = NULL;
    return DialogBoxParamW(hi, MAKEINTRESOURCEW(IDD_CONFIG), owner, ConfigProc, 0) == -1;
}

/* Enélkül nagyított (pl. 150%-os) kijelzőn a Windows kisebb képet kér, és azt húzza szét: pixeles lesz. */
static void enable_dpi(void) {
    typedef BOOL (WINAPI *PFNCTX)(HANDLE);
    PFNCTX f = (PFNCTX)(void *)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext");
    if (!f || !f((HANDLE)(INT_PTR)-4)) SetProcessDPIAware();   /* -4: kijelzőnkénti, v2 */
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show) {
    HWND parent = NULL;
    char mode = 'c';
    const char *c = cmd;
    (void)hp; (void)show;

    while (*c == ' ' || *c == '"') c++;
    if (*c == '/' || *c == '-') {
        mode = (char)tolower((unsigned char)c[1]);
        c += 2;
        while (*c == ':' || *c == ' ') c++;
        if ((mode == 'p' || mode == 'c') && *c) parent = (HWND)(UINT_PTR)_strtoui64(c, NULL, 10);
    } else if (*c) {
        mode = 'c';
    }

    settings_load();
    if (mode != 'p') enable_dpi();   /* előnézetben a Windows ablakához igazodik */
    if (mode != 's' && !(mode == 'p' && parent)) return show_config(hi, parent);
    g_preview = (mode == 'p');

    /* ne fusson két példány teljes képernyőn */
    if (!g_preview) {
        HANDLE mx = CreateMutexA(NULL, TRUE, "TengerScreensaverMutex");
        if (mx && GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    }

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof wc);
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "TengerSS";
    wc.hCursor = g_preview ? LoadCursor(NULL, IDC_ARROW) : NULL;
    RegisterClassA(&wc);

    if (g_preview) {
        RECT r; GetClientRect(parent, &r);
        g_hwnd = CreateWindowExA(0, "TengerSS", "Tenger", WS_CHILD | WS_VISIBLE,
                                 0, 0, r.right - r.left, r.bottom - r.top, parent, NULL, hi, NULL);
    } else {
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        g_hwnd = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "TengerSS", "Tenger",
                                 WS_POPUP | WS_VISIBLE, x, y, w, h, NULL, NULL, hi, NULL);
    }
    if (!g_hwnd) return 1;

    HDC dc; HGLRC rc;
    if (!gl_start(g_hwnd, &dc, &rc)) {
        if (!g_preview) { ShowWindow(g_hwnd, SW_HIDE); show_gl_error(); }
        return 1;
    }
    typedef BOOL (WINAPI *PFNSWAP)(int);
    PFNSWAP swapInterval = (PFNSWAP)win_getproc("wglSwapIntervalEXT");
    if (swapInterval) swapInterval(1);

    /* a felbontási határ kijelzőnként értendő, nem az összes kijelzőre együtt */
    ocean_params par = current_params();
    if (!g_preview && par.maxw > 0) {
        int one = GetSystemMetrics(SM_CXSCREEN), all = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        if (one > 0 && all > one) par.maxw = MulDiv(par.maxw, all, one);
    }

    if (!g_preview) { ShowCursor(FALSE); SetForegroundWindow(g_hwnd); SetFocus(g_hwnd); }

    double t0 = clock_s();
    g_startTick = GetTickCount64();

    MSG msg;
    while (g_running) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) g_running = 0;
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        if (!g_running) break;
        if (g_preview && !IsWindow(parent)) break;

        RECT r; GetClientRect(g_hwnd, &r);
        double t = (clock_s() - t0) * g_set[S_SPEED] / 100.0;
        ocean_render(r.right - r.left, r.bottom - r.top, t, &par);
        SwapBuffers(dc);
        if (g_preview) Sleep(30);
    }

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(rc);
    if (!g_preview) ShowCursor(TRUE);
    return 0;
}
