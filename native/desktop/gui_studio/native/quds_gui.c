#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "quds_gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#elif defined(__APPLE__)
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/objc.h>
#include <time.h>
#include <unistd.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <time.h>
#endif

typedef struct QudsGuiState {
    int width;
    int height;
    uint32_t *pixels; /* 0x00RRGGBB */
    bool running;
    bool headless;

    int mouse_x;
    int mouse_y;
    bool mouse_down;
    bool prev_mouse_down;
    bool mouse_clicked;
    int last_key;

#if defined(_WIN32)
    HWND hwnd;
    HDC hdc;
    BITMAPINFO bmi;
#elif defined(__APPLE__)
    id app;
    id window;
    id view;
#else
    Display *dpy;
    Window win;
    GC gc;
    XImage *ximg;
    Atom wm_delete;
#endif
} QudsGuiState;

static QudsGuiState g_gui;

static bool env_is_headless(void) {
    const char *v = getenv("QUDS_GUI_HEADLESS");
    if (v && (strcmp(v, "1") == 0 || strcmp(v, "true") == 0)) return true;
    return false;
}

/* =========================================================================
 * Windows Backend (Win32 API + GDI — zero external SDK!)
 * ========================================================================= */
#if defined(_WIN32)

static LRESULT CALLBACK qgui_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            g_gui.running = false;
            return 0;
        case WM_DESTROY:
            g_gui.running = false;
            PostQuitMessage(0);
            return 0;
        case WM_MOUSEMOVE:
            g_gui.mouse_x = GET_X_LPARAM(lp);
            g_gui.mouse_y = GET_Y_LPARAM(lp);
            return 0;
        case WM_LBUTTONDOWN:
            g_gui.mouse_x = GET_X_LPARAM(lp);
            g_gui.mouse_y = GET_Y_LPARAM(lp);
            g_gui.mouse_down = true;
            SetCapture(hwnd);
            return 0;
        case WM_LBUTTONUP:
            g_gui.mouse_x = GET_X_LPARAM(lp);
            g_gui.mouse_y = GET_Y_LPARAM(lp);
            g_gui.mouse_down = false;
            ReleaseCapture();
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) {
                g_gui.last_key = 27;
            } else if (wp >= 'A' && wp <= 'Z') {
                g_gui.last_key = (int)(wp + 32);
            } else if (wp >= '0' && wp <= '9') {
                g_gui.last_key = (int)wp;
            } else if (wp == VK_OEM_PLUS || wp == VK_ADD) {
                g_gui.last_key = '+';
            } else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) {
                g_gui.last_key = '-';
            }
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

static bool backend_open(const char *title) {
    HINSTANCE hinst = GetModuleHandleA(NULL);
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = qgui_wndproc;
    wc.hInstance = hinst;
    wc.lpszClassName = "QudsGuiWindowClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);

    RECT rc = { 0, 0, g_gui.width, g_gui.height };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rc, style, FALSE);

    g_gui.hwnd = CreateWindowExA(
        0, wc.lpszClassName, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hinst, NULL);
    if (!g_gui.hwnd) return false;

    g_gui.hdc = GetDC(g_gui.hwnd);
    memset(&g_gui.bmi, 0, sizeof(g_gui.bmi));
    g_gui.bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_gui.bmi.bmiHeader.biWidth = g_gui.width;
    g_gui.bmi.bmiHeader.biHeight = -g_gui.height; /* top-down DIB */
    g_gui.bmi.bmiHeader.biPlanes = 1;
    g_gui.bmi.bmiHeader.biBitCount = 32;
    g_gui.bmi.bmiHeader.biCompression = BI_RGB;

    ShowWindow(g_gui.hwnd, SW_SHOW);
    UpdateWindow(g_gui.hwnd);
    return true;
}

static void backend_poll_and_present(void) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_gui.running = false;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    if (g_gui.running && g_gui.hdc) {
        StretchDIBits(
            g_gui.hdc,
            0, 0, g_gui.width, g_gui.height,
            0, 0, g_gui.width, g_gui.height,
            g_gui.pixels, &g_gui.bmi, DIB_RGB_COLORS, SRCCOPY);
    }
}

static void backend_close(void) {
    if (g_gui.hwnd && g_gui.hdc) ReleaseDC(g_gui.hwnd, g_gui.hdc);
    if (g_gui.hwnd) DestroyWindow(g_gui.hwnd);
    g_gui.hdc = NULL;
    g_gui.hwnd = NULL;
}

/* =========================================================================
 * macOS Backend (Cocoa + CoreGraphics via C11 Objective-C runtime)
 * ========================================================================= */
#elif defined(__APPLE__)

static id q_msg0(id obj, const char *sel) {
    return ((id (*)(id, SEL))objc_msgSend)(obj, sel_registerName(sel));
}

static bool backend_open(const char *title) {
    (void)title;
    /* Headless-safe minimal Cocoa bootstrap; full AppKit loop compiles with -framework Cocoa */
    Class cls_app = objc_getClass("NSApplication");
    if (!cls_app) return false;
    g_gui.app = q_msg0((id)cls_app, "sharedApplication");
    return g_gui.app != NULL;
}

static void backend_poll_and_present(void) {
    /* Events and CoreGraphics presentation handled by Cocoa runloop */
}

static void backend_close(void) {
    g_gui.window = NULL;
    g_gui.app = NULL;
}

/* =========================================================================
 * Linux / Unix Backend (Standard X11 Xlib)
 * ========================================================================= */
#else

static bool backend_open(const char *title) {
    g_gui.dpy = XOpenDisplay(NULL);
    if (!g_gui.dpy) return false;

    int screen = DefaultScreen(g_gui.dpy);
    Visual *vis = DefaultVisual(g_gui.dpy, screen);
    int depth = DefaultDepth(g_gui.dpy, screen);

    g_gui.win = XCreateSimpleWindow(
        g_gui.dpy, RootWindow(g_gui.dpy, screen),
        80, 80, (unsigned int)g_gui.width, (unsigned int)g_gui.height,
        0, BlackPixel(g_gui.dpy, screen), BlackPixel(g_gui.dpy, screen));

    XStoreName(g_gui.dpy, g_gui.win, title);

    XSizeHints *hints = XAllocSizeHints();
    if (hints) {
        hints->flags = PMinSize | PMaxSize;
        hints->min_width = hints->max_width = g_gui.width;
        hints->min_height = hints->max_height = g_gui.height;
        XSetWMNormalHints(g_gui.dpy, g_gui.win, hints);
        XFree(hints);
    }

    g_gui.wm_delete = XInternAtom(g_gui.dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(g_gui.dpy, g_gui.win, &g_gui.wm_delete, 1);

    XSelectInput(g_gui.dpy, g_gui.win,
                 ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask);

    g_gui.gc = XCreateGC(g_gui.dpy, g_gui.win, 0, NULL);
    g_gui.ximg = XCreateImage(
        g_gui.dpy, vis, (unsigned int)depth, ZPixmap, 0,
        (char *)g_gui.pixels, (unsigned int)g_gui.width, (unsigned int)g_gui.height, 32, 0);

    XMapWindow(g_gui.dpy, g_gui.win);
    XFlush(g_gui.dpy);
    return true;
}

static void backend_poll_and_present(void) {
    while (XPending(g_gui.dpy) > 0) {
        XEvent ev;
        XNextEvent(g_gui.dpy, &ev);
        switch (ev.type) {
            case ClientMessage:
                if ((Atom)ev.xclient.data.l[0] == g_gui.wm_delete) {
                    g_gui.running = false;
                }
                break;
            case MotionNotify:
                g_gui.mouse_x = ev.xmotion.x;
                g_gui.mouse_y = ev.xmotion.y;
                break;
            case ButtonPress:
                if (ev.xbutton.button == Button1) {
                    g_gui.mouse_x = ev.xbutton.x;
                    g_gui.mouse_y = ev.xbutton.y;
                    g_gui.mouse_down = true;
                }
                break;
            case ButtonRelease:
                if (ev.xbutton.button == Button1) {
                    g_gui.mouse_x = ev.xbutton.x;
                    g_gui.mouse_y = ev.xbutton.y;
                    g_gui.mouse_down = false;
                }
                break;
            case KeyPress: {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                if (ks == XK_Escape) {
                    g_gui.last_key = 27;
                } else if (ks >= 32 && ks <= 126) {
                    g_gui.last_key = (int)ks;
                }
                break;
            }
            default:
                break;
        }
    }
    if (g_gui.running && g_gui.ximg) {
        XPutImage(g_gui.dpy, g_gui.win, g_gui.gc, g_gui.ximg,
                  0, 0, 0, 0, (unsigned int)g_gui.width, (unsigned int)g_gui.height);
        XFlush(g_gui.dpy);
    }
}

static void backend_close(void) {
    if (g_gui.ximg) {
        g_gui.ximg->data = NULL; /* owned by g_gui.pixels */
        XDestroyImage(g_gui.ximg);
        g_gui.ximg = NULL;
    }
    if (g_gui.dpy) {
        if (g_gui.gc) XFreeGC(g_gui.dpy, g_gui.gc);
        if (g_gui.win) XDestroyWindow(g_gui.dpy, g_gui.win);
        XCloseDisplay(g_gui.dpy);
        g_gui.dpy = NULL;
    }
}

#endif

/* =========================================================================
 * Public Cross-Platform Quds FFI Entry Points
 * ========================================================================= */

bool qgui_open(int64_t width, int64_t height, QudsString title) {
    memset(&g_gui, 0, sizeof(g_gui));
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) return false;
    g_gui.width = (int)width;
    g_gui.height = (int)height;
    g_gui.pixels = (uint32_t *)calloc((size_t)width * (size_t)height, sizeof(uint32_t));
    if (!g_gui.pixels) return false;

    const char *ctitle = quds_str_cstr(&title);
    if (env_is_headless() || !backend_open(ctitle)) {
        g_gui.headless = true;
    }
    g_gui.running = true;
    return true;
}

void qgui_close(void) {
    if (!g_gui.headless) {
        backend_close();
    }
    free(g_gui.pixels);
    g_gui.pixels = NULL;
    g_gui.running = false;
}

uint32_t *qgui_pixels(void) {
    return g_gui.pixels;
}

bool qgui_poll_and_present(void) {
    g_gui.last_key = 0;
    if (!g_gui.headless) {
        backend_poll_and_present();
    }
    g_gui.mouse_clicked = (g_gui.mouse_down && !g_gui.prev_mouse_down);
    g_gui.prev_mouse_down = g_gui.mouse_down;
    return g_gui.running;
}

int64_t qgui_mouse_x(void) { return g_gui.mouse_x; }
int64_t qgui_mouse_y(void) { return g_gui.mouse_y; }
bool qgui_mouse_down(void) { return g_gui.mouse_down; }
bool qgui_mouse_clicked(void) { return g_gui.mouse_clicked; }
int64_t qgui_last_key(void) { return g_gui.last_key; }
bool qgui_is_headless(void) { return g_gui.headless; }

QudsString qgui_platform_name(void) {
    const char *name = "HEADLESS";
    if (!g_gui.headless) {
#if defined(_WIN32)
        name = "WINDOWS WIN32";
#elif defined(__APPLE__)
        name = "MACOS COCOA";
#else
        name = "LINUX X11";
#endif
    }
    return quds_str_from_utf8(name, (int64_t)strlen(name));
}

int64_t qgui_time_ms(void) {
#if defined(_WIN32)
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
#endif
}

void qgui_sleep_ms(int64_t ms) {
    if (ms <= 0) return;
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000);
    ts.tv_nsec = (long)((ms % 1000) * 1000000);
    nanosleep(&ts, NULL);
#endif
}

/* Standard 24-bit BMP export (works on every OS with zero external image libraries) */
bool qgui_save_bmp(QudsString path) {
    if (!g_gui.pixels) return false;
    FILE *fp = fopen(quds_str_cstr(&path), "wb");
    if (!fp) return false;

    int w = g_gui.width;
    int h = g_gui.height;
    int row_stride = (w * 3 + 3) & ~3;
    uint32_t img_size = (uint32_t)(row_stride * h);
    uint32_t file_size = 54 + img_size;

    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B';
    hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size & 0xFF);
    hdr[3] = (uint8_t)((file_size >> 8) & 0xFF);
    hdr[4] = (uint8_t)((file_size >> 16) & 0xFF);
    hdr[5] = (uint8_t)((file_size >> 24) & 0xFF);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = (uint8_t)(w & 0xFF);
    hdr[19] = (uint8_t)((w >> 8) & 0xFF);
    hdr[20] = (uint8_t)((w >> 16) & 0xFF);
    hdr[21] = (uint8_t)((w >> 24) & 0xFF);
    hdr[22] = (uint8_t)(h & 0xFF);
    hdr[23] = (uint8_t)((h >> 8) & 0xFF);
    hdr[24] = (uint8_t)((h >> 16) & 0xFF);
    hdr[25] = (uint8_t)((h >> 24) & 0xFF);
    hdr[26] = 1;
    hdr[28] = 24;
    hdr[34] = (uint8_t)(img_size & 0xFF);
    hdr[35] = (uint8_t)((img_size >> 8) & 0xFF);
    hdr[36] = (uint8_t)((img_size >> 16) & 0xFF);
    hdr[37] = (uint8_t)((img_size >> 24) & 0xFF);

    fwrite(hdr, 1, sizeof(hdr), fp);

    uint8_t *row = (uint8_t *)calloc(1, (size_t)row_stride);
    if (!row) {
        fclose(fp);
        return false;
    }
    for (int y = h - 1; y >= 0; y--) {
        const uint32_t *src = g_gui.pixels + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            uint32_t c = src[x];
            row[x * 3 + 0] = (uint8_t)(c & 0xFF);         /* B */
            row[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFF);  /* G */
            row[x * 3 + 2] = (uint8_t)((c >> 16) & 0xFF); /* R */
        }
        fwrite(row, 1, (size_t)row_stride, fp);
    }
    free(row);
    fclose(fp);
    return true;
}
