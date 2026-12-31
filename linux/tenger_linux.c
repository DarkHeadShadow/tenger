/* Tenger képernyőkímélő – Linux (X11 + OpenGL) – (c) 2026 DarkHeadShadow
 *
 * Használat:
 *   tenger                  önálló, teljes képernyő; bármilyen billentyű/kattintás/egérmozgás kilép
 *   tenger --window         ablakban fut (Esc vagy q: kilépés)
 *   tenger -root            a gyökérablakba rajzol (XScreenSaver így hívja)
 *   tenger -window-id <id>  megadott ablakba rajzol
 *   (XSCREENSAVER_WINDOW környezeti változót is figyeli)
 */
#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <GL/gl.h>
#include <GL/glx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include "../common/ocean_common.h"

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static void *lx_getproc(const char *name) {
    return (void *)glXGetProcAddressARB((const GLubyte *)name);
}

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void write_ppm(const char *path, int w, int h) {
    unsigned char *buf = malloc((size_t)w * h * 3);
    FILE *f = fopen(path, "wb");
    if (!buf || !f) { free(buf); if (f) fclose(f); return; }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, buf);
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; y--) fwrite(buf + (size_t)y * w * 3, 1, (size_t)w * 3, f);
    fclose(f); free(buf);
}

static void usage(void) {
    fprintf(stderr,
        "Tenger képernyőkímélő\n"
        "  tenger                 teljes képernyő (bármilyen bemenetre kilép)\n"
        "  tenger --window        ablakban (Esc / q: kilépés)\n"
        "  tenger -root           gyökérablakba (XScreenSaver)\n"
        "  tenger -window-id ID   megadott ablakba\n");
}

int main(int argc, char **argv) {
    Window target = 0;
    int use_root = 0, windowed = 0, foreign = 0;
    const char *shot = NULL;
    double shot_after = 3.0, start_at = 0.0;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-root") || !strcmp(a, "--root")) use_root = 1;
        else if ((!strcmp(a, "-window-id") || !strcmp(a, "--window-id")) && i + 1 < argc)
            target = (Window)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(a, "--window") || !strcmp(a, "-window")) windowed = 1;
        else if (!strcmp(a, "--screenshot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(a, "--start-at") && i + 1 < argc) { start_at = atof(argv[++i]); shot_after = 0; }  /* próbához: ennyi mp futás utáni állapot */
        else if (!strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        /* az XScreenSaver által küldött ismeretlen kapcsolókat figyelmen kívül hagyja */
    }
    if (!target && !use_root && !windowed) {
        const char *e = getenv("XSCREENSAVER_WINDOW");
        if (e && *e) target = (Window)strtoul(e, NULL, 0);
    }

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) { fprintf(stderr, "tenger: nem érhető el X kijelző (DISPLAY).\n"); return 1; }
    int scr = DefaultScreen(dpy);
    XVisualInfo *vi = NULL;
    Window win;
    int dbuf = 1;

    if (use_root) target = RootWindow(dpy, scr);

    if (target) {
        /* idegen ablakba rajzolás: az ablak saját vizualitásával */
        XWindowAttributes wa;
        if (!XGetWindowAttributes(dpy, target, &wa)) { fprintf(stderr, "tenger: rossz ablakazonosító\n"); return 1; }
        XVisualInfo tmpl; int n = 0;
        tmpl.visualid = XVisualIDFromVisual(wa.visual);
        vi = XGetVisualInfo(dpy, VisualIDMask, &tmpl, &n);
        if (!vi) { fprintf(stderr, "tenger: nincs vizuális információ\n"); return 1; }
        int useGL = 0;
        glXGetConfig(dpy, vi, GLX_USE_GL, &useGL);
        glXGetConfig(dpy, vi, GLX_DOUBLEBUFFER, &dbuf);
        if (!useGL) { fprintf(stderr, "tenger: az ablak nem támogatja az OpenGL-t\n"); return 1; }
        win = target; foreign = 1;
        XSelectInput(dpy, win, StructureNotifyMask);
    } else {
        int attrs[] = { GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, None };
        vi = glXChooseVisual(dpy, scr, attrs);
        if (!vi) { fprintf(stderr, "tenger: nincs megfelelő OpenGL-vizuál\n"); return 1; }
        XSetWindowAttributes swa;
        memset(&swa, 0, sizeof swa);
        swa.colormap = XCreateColormap(dpy, RootWindow(dpy, scr), vi->visual, AllocNone);
        swa.background_pixel = 0; swa.border_pixel = 0;
        swa.event_mask = KeyPressMask | ButtonPressMask | PointerMotionMask | StructureNotifyMask;
        int w = windowed ? 1280 : DisplayWidth(dpy, scr);
        int h = windowed ? 720 : DisplayHeight(dpy, scr);
        win = XCreateWindow(dpy, RootWindow(dpy, scr), 0, 0, w, h, 0, vi->depth, InputOutput, vi->visual,
                            CWColormap | CWBackPixel | CWBorderPixel | CWEventMask, &swa);
        XStoreName(dpy, win, "Tenger");
        Atom wmDel = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(dpy, win, &wmDel, 1);
        if (!windowed) {
            Atom st = XInternAtom(dpy, "_NET_WM_STATE", False);
            Atom fs = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
            XChangeProperty(dpy, win, st, XA_ATOM, 32, PropModeReplace, (unsigned char *)&fs, 1);
            /* láthatatlan kurzor */
            char z = 0; XColor c; memset(&c, 0, sizeof c);
            Pixmap pm = XCreateBitmapFromData(dpy, win, &z, 1, 1);
            Cursor cur = XCreatePixmapCursor(dpy, pm, pm, &c, &c, 0, 0);
            XDefineCursor(dpy, win, cur);
        }
        XMapRaised(dpy, win);
    }

    GLXContext ctx = glXCreateContext(dpy, vi, NULL, True);
    if (!ctx || !glXMakeCurrent(dpy, win, ctx)) { fprintf(stderr, "tenger: OpenGL-kontextus hiba\n"); return 1; }

    typedef int (*PFNSWAPMESA)(unsigned int);
    PFNSWAPMESA swapMesa = (PFNSWAPMESA)lx_getproc("glXSwapIntervalMESA");
    if (swapMesa) swapMesa(1);

    if (!ocean_init(lx_getproc)) { fprintf(stderr, "tenger: %s\n", o_err); return 1; }

    double t0 = now_s(), startIgnore = t0 + 0.8;
    int ptInit = 0, sx = 0, sy = 0;
    Atom wmDel = XInternAtom(dpy, "WM_DELETE_WINDOW", False);

    while (!g_stop) {
        while (XPending(dpy)) {
            XEvent ev; XNextEvent(dpy, &ev);
            if (ev.type == DestroyNotify) g_stop = 1;
            if (foreign) continue;
            int standalone_quit = !windowed && now_s() > startIgnore;
            if (ev.type == ClientMessage && (Atom)ev.xclient.data.l[0] == wmDel) g_stop = 1;
            else if (ev.type == KeyPress) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                if (!windowed ? standalone_quit : (ks == XK_Escape || ks == XK_q)) g_stop = 1;
            } else if (ev.type == ButtonPress && standalone_quit) g_stop = 1;
            else if (ev.type == MotionNotify && !windowed) {
                if (!ptInit) { sx = ev.xmotion.x_root; sy = ev.xmotion.y_root; ptInit = 1; }
                else if (standalone_quit && (abs(ev.xmotion.x_root - sx) > 10 || abs(ev.xmotion.y_root - sy) > 10)) g_stop = 1;
            }
        }
        if (g_stop) break;

        XWindowAttributes wa;
        if (!XGetWindowAttributes(dpy, win, &wa)) break;
        double t = now_s() - t0;
        double fstart = now_s();
        ocean_render(wa.width, wa.height, start_at + t, &OCEAN_DEFAULT);
        if (shot && t >= shot_after) { glFinish(); write_ppm(shot, wa.width, wa.height); break; }
        if (dbuf) glXSwapBuffers(dpy, win); else glFinish();

        /* legfeljebb kb. 60 kép/mp, ha nincs vsync */
        double el = now_s() - fstart;
        if (el < 1.0 / 60) {
            struct timespec ts = { 0, (long)((1.0 / 60 - el) * 1e9) };
            nanosleep(&ts, NULL);
        }
    }

    glXMakeCurrent(dpy, None, NULL);
    glXDestroyContext(dpy, ctx);
    if (!foreign) XDestroyWindow(dpy, win);
    XCloseDisplay(dpy);
    return 0;
}
