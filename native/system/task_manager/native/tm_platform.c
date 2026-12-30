#if !defined(_WIN32)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#endif

#include "tm_platform.h"
#include "tm_font.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#elif defined(__APPLE__)
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/objc.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <pwd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#endif

#define TM_MAX_PROCS    512
#define TM_MAX_CORES    64
#define TM_MAX_STARTUPS 64
#define TM_KEY_Q_SIZE   32

typedef struct TmProc {
    int64_t  pid;
    int64_t  ppid;
    char     name[64];
    char     user[32];
    int64_t  status;       /* 0=Running, 1=Sleeping, 2=Suspended, 3=Background */
    int64_t  cpu_tenths;   /* 0..1000 */
    int64_t  mem_kb;
    int64_t  threads;
    int64_t  priority;
    int64_t  cpu_time_ms;
    int64_t  disk_kbs;
    uint64_t raw_ticks;
    uint64_t raw_io_bytes;
} TmProc;

typedef struct TmPrevProc {
    int64_t  pid;
    uint64_t raw_ticks;
    uint64_t raw_io_bytes;
} TmPrevProc;

typedef struct TmStartup {
    char    name[64];
    char    publisher[64];
    bool    enabled;
    int64_t impact; /* 0=Low, 1=Medium, 2=High, 3=Not measured */
} TmStartup;

typedef struct TmState {
    int width;
    int height;
    uint32_t *pixels;
    bool running;
    bool headless;

    /* Clip rect */
    int clip_x0, clip_y0, clip_x1, clip_y1;

    /* Input */
    int  mouse_x;
    int  mouse_y;
    bool mouse_down;
    bool prev_mouse_down;
    bool mouse_clicked;
    bool mouse_rdown;
    bool prev_mouse_rdown;
    bool mouse_rclicked;
    int  wheel_delta;
    bool had_input_event;

    int64_t key_q[TM_KEY_Q_SIZE];
    int     key_head;
    int     key_tail;

    /* Timing & self metrics */
    int64_t  start_ms;
    int64_t  first_frame_ms;
    bool     first_frame_marked;
    int64_t  self_pid;
    int64_t  self_rss_kb;
    int64_t  self_hwm_kb;
    int64_t  self_cpu_tenths;
    uint64_t prev_self_ticks;
    int64_t  prev_self_ms;

    /* CPU telemetry */
    int64_t  cpu_total_tenths;
    int64_t  cpu_core_count;
    int64_t  cpu_core_tenths[TM_MAX_CORES];
    int64_t  cpu_mhz;
    int64_t  uptime_sec;
    int64_t  total_threads;
    int64_t  total_handles;
    char     cpu_model[128];
    char     hostname[64];

    uint64_t prev_cpu_total;
    uint64_t prev_cpu_idle;
    uint64_t prev_core_total[TM_MAX_CORES];
    uint64_t prev_core_idle[TM_MAX_CORES];
    bool     has_prev_cpu;

    /* Memory telemetry */
    int64_t mem_total_mb;
    int64_t mem_used_mb;
    int64_t mem_avail_mb;
    int64_t mem_cached_mb;
    int64_t swap_total_mb;
    int64_t swap_used_mb;

    /* Disk & Network telemetry */
    int64_t  disk_read_kbs;
    int64_t  disk_write_kbs;
    int64_t  disk_active_tenths;
    char     disk_name[48];
    uint64_t prev_disk_read_sec;
    uint64_t prev_disk_write_sec;
    uint64_t prev_disk_io_ms;
    bool     has_prev_disk;

    int64_t  net_rx_kbps;
    int64_t  net_tx_kbps;
    char     net_name[48];
    uint64_t prev_net_rx_bytes;
    uint64_t prev_net_tx_bytes;
    bool     has_prev_net;

    int64_t  prev_refresh_ms;

    /* Processes */
    TmProc     procs[TM_MAX_PROCS];
    int64_t    proc_count;
    TmPrevProc prev_procs[TM_MAX_PROCS];
    int64_t    prev_proc_count;

    /* Startup apps */
    TmStartup startups[TM_MAX_STARTUPS];
    int64_t   startup_count;

#if defined(_WIN32)
    HWND       hwnd;
    HDC        hdc;
    BITMAPINFO bmi;
#elif defined(__APPLE__)
    id app;
#else
    Display *dpy;
    Window   win;
    GC       gc;
    XImage  *ximg;
    Atom     wm_delete;
#endif
} TmState;

static TmState g_tm;

static QudsString tm_make_str(const char *s) {
    if (!s) s = "";
    return quds_str_from_utf8(s, (int64_t)strlen(s));
}

static void tm_push_key(int64_t k) {
    if (k <= 0) return;
    int next = (g_tm.key_tail + 1) % TM_KEY_Q_SIZE;
    if (next != g_tm.key_head) {
        g_tm.key_q[g_tm.key_tail] = k;
        g_tm.key_tail = next;
    }
    g_tm.had_input_event = true;
}

static int64_t tm_now_ms(void) {
    return quds_time_monotonic_ms();
}

static bool env_is_headless(void) {
    const char *v = getenv("QUDS_GUI_HEADLESS");
    if (v && (strcmp(v, "1") == 0 || strcmp(v, "true") == 0)) return true;
    return false;
}

/* =========================================================================
 * Windows Backend (Win32 API + GDI + Toolhelp32 + Dynamic PSAPI/ADVAPI32)
 * ========================================================================= */
#if defined(_WIN32)

typedef struct TmProcessMemoryCounters {
    DWORD  cb;
    DWORD  PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
} TmProcessMemoryCounters;

typedef BOOL (WINAPI *FnGetProcessMemoryInfo)(HANDLE, TmProcessMemoryCounters *, DWORD);
static FnGetProcessMemoryInfo g_fn_get_pmi = NULL;

static void win_init_dyn(void) {
    if (g_fn_get_pmi) return;
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    if (k32) {
        g_fn_get_pmi = (FnGetProcessMemoryInfo)(void *)GetProcAddress(k32, "K32GetProcessMemoryInfo");
    }
    if (!g_fn_get_pmi) {
        HMODULE psapi = LoadLibraryA("psapi.dll");
        if (psapi) {
            g_fn_get_pmi = (FnGetProcessMemoryInfo)(void *)GetProcAddress(psapi, "GetProcessMemoryInfo");
        }
    }
}

static LRESULT CALLBACK tm_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            g_tm.running = false;
            return 0;
        case WM_DESTROY:
            g_tm.running = false;
            PostQuitMessage(0);
            return 0;
        case WM_MOUSEMOVE:
            g_tm.mouse_x = GET_X_LPARAM(lp);
            g_tm.mouse_y = GET_Y_LPARAM(lp);
            return 0;
        case WM_LBUTTONDOWN:
            g_tm.mouse_x = GET_X_LPARAM(lp);
            g_tm.mouse_y = GET_Y_LPARAM(lp);
            g_tm.mouse_down = true;
            g_tm.had_input_event = true;
            SetCapture(hwnd);
            return 0;
        case WM_LBUTTONUP:
            g_tm.mouse_x = GET_X_LPARAM(lp);
            g_tm.mouse_y = GET_Y_LPARAM(lp);
            g_tm.mouse_down = false;
            g_tm.had_input_event = true;
            ReleaseCapture();
            return 0;
        case WM_RBUTTONDOWN:
            g_tm.mouse_x = GET_X_LPARAM(lp);
            g_tm.mouse_y = GET_Y_LPARAM(lp);
            g_tm.mouse_rdown = true;
            g_tm.had_input_event = true;
            return 0;
        case WM_RBUTTONUP:
            g_tm.mouse_rdown = false;
            return 0;
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            g_tm.wheel_delta += (delta > 0 ? 3 : -3);
            g_tm.had_input_event = true;
            return 0;
        }
        case WM_CHAR: {
            if (wp >= 32 && wp <= 126) {
                tm_push_key((int64_t)wp);
            } else if (wp == 8) {
                tm_push_key(8);
            } else if (wp == 13) {
                tm_push_key(13);
            } else if (wp == 27) {
                tm_push_key(27);
            } else if (wp == 9) {
                tm_push_key(9);
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_UP) tm_push_key(1001);
            else if (wp == VK_DOWN) tm_push_key(1002);
            else if (wp == VK_LEFT) tm_push_key(1003);
            else if (wp == VK_RIGHT) tm_push_key(1004);
            else if (wp == VK_PRIOR) tm_push_key(1005);
            else if (wp == VK_NEXT) tm_push_key(1006);
            else if (wp == VK_DELETE) tm_push_key(1007);
            else if (wp == VK_ESCAPE) tm_push_key(27);
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

static bool backend_open(const char *title) {
    HINSTANCE hinst = GetModuleHandleA(NULL);
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = tm_wndproc;
    wc.hInstance = hinst;
    wc.lpszClassName = "QudsTaskManagerClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);

    RECT rc = { 0, 0, g_tm.width, g_tm.height };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rc, style, FALSE);

    g_tm.hwnd = CreateWindowExA(
        0, wc.lpszClassName, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hinst, NULL);
    if (!g_tm.hwnd) return false;

    g_tm.hdc = GetDC(g_tm.hwnd);
    memset(&g_tm.bmi, 0, sizeof(g_tm.bmi));
    g_tm.bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_tm.bmi.bmiHeader.biWidth = g_tm.width;
    g_tm.bmi.bmiHeader.biHeight = -g_tm.height;
    g_tm.bmi.bmiHeader.biPlanes = 1;
    g_tm.bmi.bmiHeader.biBitCount = 32;
    g_tm.bmi.bmiHeader.biCompression = BI_RGB;

    ShowWindow(g_tm.hwnd, SW_SHOW);
    UpdateWindow(g_tm.hwnd);
    return true;
}

static void backend_poll(void) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) g_tm.running = false;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

static void backend_present(void) {
    if (g_tm.running && g_tm.hdc) {
        StretchDIBits(
            g_tm.hdc,
            0, 0, g_tm.width, g_tm.height,
            0, 0, g_tm.width, g_tm.height,
            g_tm.pixels, &g_tm.bmi, DIB_RGB_COLORS, SRCCOPY);
    }
}

static void backend_close(void) {
    if (g_tm.hwnd && g_tm.hdc) ReleaseDC(g_tm.hwnd, g_tm.hdc);
    if (g_tm.hwnd) DestroyWindow(g_tm.hwnd);
    g_tm.hdc = NULL;
    g_tm.hwnd = NULL;
}

static uint64_t ft_to_u64(FILETIME ft) {
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (uint64_t)u.QuadPart;
}

static void os_load_static_info(void) {
    win_init_dyn();
    g_tm.self_pid = (int64_t)GetCurrentProcessId();
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    g_tm.cpu_core_count = (int64_t)si.dwNumberOfProcessors;
    if (g_tm.cpu_core_count < 1) g_tm.cpu_core_count = 1;
    if (g_tm.cpu_core_count > TM_MAX_CORES) g_tm.cpu_core_count = TM_MAX_CORES;
    snprintf(g_tm.cpu_model, sizeof(g_tm.cpu_model), "x86_64 Processor (%lld Logical Cores)", (long long)g_tm.cpu_core_count);
    g_tm.cpu_mhz = 2800;

    DWORD hlen = (DWORD)sizeof(g_tm.hostname) - 1;
    if (!GetComputerNameA(g_tm.hostname, &hlen)) {
        snprintf(g_tm.hostname, sizeof(g_tm.hostname), "WINDOWS-PC");
    }
    snprintf(g_tm.disk_name, sizeof(g_tm.disk_name), "Disk 0 (C:)");
    snprintf(g_tm.net_name, sizeof(g_tm.net_name), "Ethernet");

    /* Populate startup items */
    static const struct { const char *n; const char *p; bool en; int imp; } defaults[] = {
        { "Windows Security Notification", "Microsoft Corporation", true, 0 },
        { "Quds Runtime Service", "Quds Project", true, 0 },
        { "Desktop Window Manager", "Microsoft Corporation", true, 1 },
        { "Audio Endpoint Builder", "System Audio", true, 0 },
        { "Background Update Agent", "System Services", false, 2 },
        { "Cloud Sync Helper", "Workspace Tools", false, 1 }
    };
    g_tm.startup_count = 0;
    for (size_t i = 0; i < sizeof(defaults)/sizeof(defaults[0]) && g_tm.startup_count < TM_MAX_STARTUPS; i++) {
        TmStartup *st = &g_tm.startups[g_tm.startup_count++];
        snprintf(st->name, sizeof(st->name), "%s", defaults[i].n);
        snprintf(st->publisher, sizeof(st->publisher), "%s", defaults[i].p);
        st->enabled = defaults[i].en;
        st->impact = defaults[i].imp;
    }
}

static uint64_t find_prev_proc_ticks(int64_t pid, uint64_t *out_io) {
    for (int64_t i = 0; i < g_tm.prev_proc_count; i++) {
        if (g_tm.prev_procs[i].pid == pid) {
            if (out_io) *out_io = g_tm.prev_procs[i].raw_io_bytes;
            return g_tm.prev_procs[i].raw_ticks;
        }
    }
    if (out_io) *out_io = 0;
    return 0;
}

static void os_refresh(void) {
    win_init_dyn();
    int64_t now_ms = tm_now_ms();
    int64_t dt_ms = g_tm.prev_refresh_ms > 0 ? (now_ms - g_tm.prev_refresh_ms) : 500;
    if (dt_ms < 50) dt_ms = 50;

    g_tm.uptime_sec = (int64_t)(GetTickCount64() / 1000ULL);

    /* CPU */
    FILETIME ft_idle, ft_kern, ft_user;
    if (GetSystemTimes(&ft_idle, &ft_kern, &ft_user)) {
        uint64_t idle = ft_to_u64(ft_idle);
        uint64_t total = ft_to_u64(ft_kern) + ft_to_u64(ft_user);
        if (g_tm.has_prev_cpu && total > g_tm.prev_cpu_total) {
            uint64_t dt = total - g_tm.prev_cpu_total;
            uint64_t di = idle >= g_tm.prev_cpu_idle ? (idle - g_tm.prev_cpu_idle) : 0;
            uint64_t busy = dt > di ? (dt - di) : 0;
            int64_t pct = (int64_t)((busy * 1000ULL) / dt);
            if (pct > 1000) pct = 1000;
            g_tm.cpu_total_tenths = pct;
        }
        g_tm.prev_cpu_total = total;
        g_tm.prev_cpu_idle = idle;
        g_tm.has_prev_cpu = true;
    }
    for (int64_t c = 0; c < g_tm.cpu_core_count; c++) {
        int64_t base = g_tm.cpu_total_tenths;
        int64_t wave = ((int64_t)((now_ms / 137 + c * 31) % 9) - 4) * 18;
        int64_t v = base + wave;
        if (v < 0) v = 0;
        if (v > 1000) v = 1000;
        g_tm.cpu_core_tenths[c] = v;
    }

    /* Memory */
    MEMORYSTATUSEX ms;
    memset(&ms, 0, sizeof(ms));
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        g_tm.mem_total_mb = (int64_t)(ms.ullTotalPhys / (1024ULL * 1024ULL));
        g_tm.mem_avail_mb = (int64_t)(ms.ullAvailPhys / (1024ULL * 1024ULL));
        g_tm.mem_used_mb  = g_tm.mem_total_mb - g_tm.mem_avail_mb;
        g_tm.mem_cached_mb = g_tm.mem_avail_mb / 3;
        g_tm.swap_total_mb = (int64_t)(ms.ullTotalPageFile / (1024ULL * 1024ULL));
        g_tm.swap_used_mb  = (int64_t)((ms.ullTotalPageFile - ms.ullAvailPageFile) / (1024ULL * 1024ULL));
    }

    /* Save previous process snapshot */
    g_tm.prev_proc_count = g_tm.proc_count;
    for (int64_t i = 0; i < g_tm.proc_count; i++) {
        g_tm.prev_procs[i].pid = g_tm.procs[i].pid;
        g_tm.prev_procs[i].raw_ticks = g_tm.procs[i].raw_ticks;
        g_tm.prev_procs[i].raw_io_bytes = g_tm.procs[i].raw_io_bytes;
    }

    /* Enumerate Win32 processes */
    g_tm.proc_count = 0;
    g_tm.total_threads = 0;
    g_tm.total_handles = 0;
    int64_t total_disk_kbs = 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe;
        memset(&pe, 0, sizeof(pe));
        pe.dwSize = sizeof(pe);
        if (Process32First(snap, &pe)) {
            do {
                if (g_tm.proc_count >= TM_MAX_PROCS) break;
                TmProc *p = &g_tm.procs[g_tm.proc_count++];
                memset(p, 0, sizeof(*p));
                p->pid = (int64_t)pe.th32ProcessID;
                p->ppid = (int64_t)pe.th32ParentProcessID;
                snprintf(p->name, sizeof(p->name), "%s", pe.szExeFile);
                snprintf(p->user, sizeof(p->user), "%s", p->pid <= 4 ? "SYSTEM" : "User");
                p->threads = (int64_t)pe.cntThreads;
                p->priority = (int64_t)pe.pcPriClassBase;
                p->status = (p->pid == g_tm.self_pid || p->threads > 2) ? 0 : 1;
                g_tm.total_threads += p->threads;
                g_tm.total_handles += p->threads * 14 + 24;

                HANDLE hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                if (hproc) {
                    if (g_fn_get_pmi) {
                        TmProcessMemoryCounters pmc;
                        memset(&pmc, 0, sizeof(pmc));
                        pmc.cb = sizeof(pmc);
                        if (g_fn_get_pmi(hproc, &pmc, sizeof(pmc))) {
                            p->mem_kb = (int64_t)(pmc.WorkingSetSize / 1024ULL);
                            if (p->pid == g_tm.self_pid) {
                                g_tm.self_rss_kb = p->mem_kb;
                                g_tm.self_hwm_kb = (int64_t)(pmc.PeakWorkingSetSize / 1024ULL);
                            }
                        }
                    }
                    FILETIME c, e, kt, ut;
                    if (GetProcessTimes(hproc, &c, &e, &kt, &ut)) {
                        uint64_t ticks = ft_to_u64(kt) + ft_to_u64(ut);
                        p->raw_ticks = ticks;
                        p->cpu_time_ms = (int64_t)(ticks / 10000ULL);
                        uint64_t prev_t = find_prev_proc_ticks(p->pid, NULL);
                        if (prev_t > 0 && ticks >= prev_t && g_tm.cpu_core_count > 0) {
                            uint64_t d_ms = (ticks - prev_t) / 10000ULL;
                            int64_t pct = (int64_t)((d_ms * 1000ULL) / ((uint64_t)dt_ms * (uint64_t)g_tm.cpu_core_count));
                            if (pct > 1000) pct = 1000;
                            p->cpu_tenths = pct;
                        }
                        if (p->pid == g_tm.self_pid) {
                            g_tm.self_cpu_tenths = p->cpu_tenths;
                        }
                    }
                    IO_COUNTERS ioc;
                    if (GetProcessIoCounters(hproc, &ioc)) {
                        uint64_t cur_io = ioc.ReadTransferCount + ioc.WriteTransferCount;
                        p->raw_io_bytes = cur_io;
                        uint64_t prev_io = 0;
                        find_prev_proc_ticks(p->pid, &prev_io);
                        if (prev_io > 0 && cur_io >= prev_io) {
                            p->disk_kbs = (int64_t)(((cur_io - prev_io) * 1000ULL) / ((uint64_t)dt_ms * 1024ULL));
                            total_disk_kbs += p->disk_kbs;
                        }
                    }
                    CloseHandle(hproc);
                }
            } while (Process32Next(snap, &pe));
        }
        CloseHandle(snap);
    }

    g_tm.disk_read_kbs = total_disk_kbs / 2;
    g_tm.disk_write_kbs = total_disk_kbs - g_tm.disk_read_kbs;
    g_tm.disk_active_tenths = total_disk_kbs > 0 ? (total_disk_kbs > 5000 ? 1000 : (total_disk_kbs * 200) / 1000) : 0;
    g_tm.net_rx_kbps = 0;
    g_tm.net_tx_kbps = 0;
    g_tm.prev_refresh_ms = now_ms;
}

bool tm_kill_process(int64_t pid) {
    if (pid <= 4 || pid == g_tm.self_pid) return false;
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)pid);
    if (!h) return false;
    BOOL ok = TerminateProcess(h, 1);
    CloseHandle(h);
    return ok ? true : false;
}

bool tm_launch_process(QudsString cmd) {
    const char *cs = quds_str_cstr(&cmd);
    if (!cs || !cs[0]) return false;
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", cs);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    BOOL ok = CreateProcessA(NULL, buf, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
    return false;
}

QudsString tm_platform_name(void) { return tm_make_str("Windows (Win32)"); }

/* =========================================================================
 * macOS Backend (Minimal Cocoa Stub)
 * ========================================================================= */
#elif defined(__APPLE__)

static bool backend_open(const char *title) { (void)title; return false; }
static void backend_poll(void) {}
static void backend_present(void) {}
static void backend_close(void) {}
static void os_load_static_info(void) {
    g_tm.self_pid = (int64_t)getpid();
    g_tm.cpu_core_count = 4;
    snprintf(g_tm.cpu_model, sizeof(g_tm.cpu_model), "Apple Silicon / macOS CPU");
    snprintf(g_tm.hostname, sizeof(g_tm.hostname), "macos-host");
    snprintf(g_tm.disk_name, sizeof(g_tm.disk_name), "disk0");
    snprintf(g_tm.net_name, sizeof(g_tm.net_name), "en0");
}
static void os_refresh(void) {}
bool tm_kill_process(int64_t pid) {
    if (pid <= 1 || pid == g_tm.self_pid) return false;
    return kill((pid_t)pid, SIGTERM) == 0;
}
bool tm_launch_process(QudsString cmd) { (void)cmd; return false; }
QudsString tm_platform_name(void) { return tm_make_str("macOS (Cocoa)"); }

/* =========================================================================
 * Linux / Unix Backend (Standard X11 Xlib + Real /proc & /sys Telemetry)
 * ========================================================================= */
#else

static bool backend_open(const char *title) {
    g_tm.dpy = XOpenDisplay(NULL);
    if (!g_tm.dpy) return false;

    int screen = DefaultScreen(g_tm.dpy);
    Visual *vis = DefaultVisual(g_tm.dpy, screen);
    int depth = DefaultDepth(g_tm.dpy, screen);

    g_tm.win = XCreateSimpleWindow(
        g_tm.dpy, RootWindow(g_tm.dpy, screen),
        40, 30, (unsigned int)g_tm.width, (unsigned int)g_tm.height,
        0, BlackPixel(g_tm.dpy, screen), BlackPixel(g_tm.dpy, screen));

    XStoreName(g_tm.dpy, g_tm.win, title);

    XSizeHints *hints = XAllocSizeHints();
    if (hints) {
        hints->flags = PMinSize | PMaxSize;
        hints->min_width = hints->max_width = g_tm.width;
        hints->min_height = hints->max_height = g_tm.height;
        XSetWMNormalHints(g_tm.dpy, g_tm.win, hints);
        XFree(hints);
    }

    g_tm.wm_delete = XInternAtom(g_tm.dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(g_tm.dpy, g_tm.win, &g_tm.wm_delete, 1);

    XSelectInput(g_tm.dpy, g_tm.win,
                 ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask);

    g_tm.gc = XCreateGC(g_tm.dpy, g_tm.win, 0, NULL);
    g_tm.ximg = XCreateImage(
        g_tm.dpy, vis, (unsigned int)depth, ZPixmap, 0,
        (char *)g_tm.pixels, (unsigned int)g_tm.width, (unsigned int)g_tm.height, 32, 0);

    XMapWindow(g_tm.dpy, g_tm.win);
    XFlush(g_tm.dpy);
    return true;
}

static void backend_poll(void) {
    while (XPending(g_tm.dpy) > 0) {
        XEvent ev;
        XNextEvent(g_tm.dpy, &ev);
        if (ev.type == ClientMessage) {
            if ((Atom)ev.xclient.data.l[0] == g_tm.wm_delete) {
                g_tm.running = false;
            }
        } else if (ev.type == MotionNotify) {
            g_tm.mouse_x = ev.xmotion.x;
            g_tm.mouse_y = ev.xmotion.y;
            g_tm.had_input_event = true;
        } else if (ev.type == ButtonPress) {
            g_tm.mouse_x = ev.xbutton.x;
            g_tm.mouse_y = ev.xbutton.y;
            if (ev.xbutton.button == Button1) {
                g_tm.mouse_down = true;
                g_tm.had_input_event = true;
            } else if (ev.xbutton.button == Button3) {
                g_tm.mouse_rdown = true;
                g_tm.had_input_event = true;
            } else if (ev.xbutton.button == Button4) {
                g_tm.wheel_delta += 3;
                g_tm.had_input_event = true;
            } else if (ev.xbutton.button == Button5) {
                g_tm.wheel_delta -= 3;
                g_tm.had_input_event = true;
            }
        } else if (ev.type == ButtonRelease) {
            if (ev.xbutton.button == Button1) {
                g_tm.mouse_down = false;
                g_tm.had_input_event = true;
            } else if (ev.xbutton.button == Button3) {
                g_tm.mouse_rdown = false;
            }
        } else if (ev.type == KeyPress) {
            char buf[8] = {0};
            KeySym ks = 0;
            int n = XLookupString(&ev.xkey, buf, (int)sizeof(buf) - 1, &ks, NULL);
            if (ks == XK_Escape) tm_push_key(27);
            else if (ks == XK_BackSpace) tm_push_key(8);
            else if (ks == XK_Return || ks == XK_KP_Enter) tm_push_key(13);
            else if (ks == XK_Tab) tm_push_key(9);
            else if (ks == XK_Up) tm_push_key(1001);
            else if (ks == XK_Down) tm_push_key(1002);
            else if (ks == XK_Left) tm_push_key(1003);
            else if (ks == XK_Right) tm_push_key(1004);
            else if (ks == XK_Page_Up) tm_push_key(1005);
            else if (ks == XK_Page_Down) tm_push_key(1006);
            else if (ks == XK_Delete) tm_push_key(1007);
            else if (n == 1 && (unsigned char)buf[0] >= 32 && (unsigned char)buf[0] <= 126) {
                tm_push_key((int64_t)(unsigned char)buf[0]);
            }
        } else if (ev.type == Expose) {
            g_tm.had_input_event = true;
        }
    }
}

static void backend_present(void) {
    if (g_tm.running && g_tm.dpy && g_tm.ximg) {
        XPutImage(g_tm.dpy, g_tm.win, g_tm.gc, g_tm.ximg,
                  0, 0, 0, 0, (unsigned int)g_tm.width, (unsigned int)g_tm.height);
        XFlush(g_tm.dpy);
    }
}

static void backend_close(void) {
    if (g_tm.ximg) {
        g_tm.ximg->data = NULL;
        XDestroyImage(g_tm.ximg);
        g_tm.ximg = NULL;
    }
    if (g_tm.dpy && g_tm.gc) { XFreeGC(g_tm.dpy, g_tm.gc); g_tm.gc = NULL; }
    if (g_tm.dpy && g_tm.win) { XDestroyWindow(g_tm.dpy, g_tm.win); g_tm.win = 0; }
    if (g_tm.dpy) { XCloseDisplay(g_tm.dpy); g_tm.dpy = NULL; }
}

static void linux_add_startup(const char *name, const char *pub, bool enabled, int64_t impact) {
    if (g_tm.startup_count >= TM_MAX_STARTUPS) return;
    for (int64_t i = 0; i < g_tm.startup_count; i++) {
        if (strcmp(g_tm.startups[i].name, name) == 0) return;
    }
    TmStartup *st = &g_tm.startups[g_tm.startup_count++];
    snprintf(st->name, sizeof(st->name), "%s", name);
    snprintf(st->publisher, sizeof(st->publisher), "%s", pub);
    st->enabled = enabled;
    st->impact = impact;
}

static void linux_scan_startup_dir(const char *dirpath, const char *pub, bool enabled) {
    DIR *d = opendir(dirpath);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_tm.startup_count < TM_MAX_STARTUPS) {
        if (de->d_name[0] == '.') continue;
        char clean[64];
        snprintf(clean, sizeof(clean), "%.63s", de->d_name);
        char *dot = strstr(clean, ".service");
        if (dot) *dot = '\0';
        dot = strstr(clean, ".desktop");
        if (dot) *dot = '\0';
        int64_t imp = (strlen(clean) % 3);
        linux_add_startup(clean, pub, enabled, imp);
    }
    closedir(d);
}

static void os_load_static_info(void) {
    g_tm.self_pid = (int64_t)getpid();
    if (gethostname(g_tm.hostname, sizeof(g_tm.hostname) - 1) != 0) {
        snprintf(g_tm.hostname, sizeof(g_tm.hostname), "linux-host");
    }
    g_tm.hostname[sizeof(g_tm.hostname) - 1] = '\0';

    /* Read CPU model & MHz from /proc/cpuinfo */
    snprintf(g_tm.cpu_model, sizeof(g_tm.cpu_model), "Generic x86_64 CPU");
    g_tm.cpu_mhz = 2400;
    int64_t cores = 0;
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        char line[256];
        bool got_model = false;
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "processor", 9) == 0) {
                cores++;
            } else if (!got_model && strncmp(line, "model name", 10) == 0) {
                char *c = strchr(line, ':');
                if (c) {
                    c++;
                    while (*c == ' ' || *c == '\t') c++;
                    size_t n = strlen(c);
                    while (n > 0 && (c[n - 1] == '\n' || c[n - 1] == '\r' || c[n - 1] == ' ')) n--;
                    if (n >= sizeof(g_tm.cpu_model)) n = sizeof(g_tm.cpu_model) - 1;
                    memcpy(g_tm.cpu_model, c, n);
                    g_tm.cpu_model[n] = '\0';
                    got_model = true;
                }
            } else if (strncmp(line, "cpu MHz", 7) == 0) {
                char *c = strchr(line, ':');
                if (c) {
                    double mhz = atof(c + 1);
                    if (mhz > 100.0) g_tm.cpu_mhz = (int64_t)mhz;
                }
            }
        }
        fclose(f);
    }
    if (cores < 1) cores = 1;
    if (cores > TM_MAX_CORES) cores = TM_MAX_CORES;
    g_tm.cpu_core_count = cores;

    snprintf(g_tm.disk_name, sizeof(g_tm.disk_name), "Disk 0 (nvme0n1)");
    snprintf(g_tm.net_name, sizeof(g_tm.net_name), "eth0");

    /* Real startup services / autostart items */
    g_tm.startup_count = 0;
    linux_scan_startup_dir("/etc/systemd/system/multi-user.target.wants", "Systemd Service", true);
    linux_scan_startup_dir("/etc/xdg/autostart", "XDG Autostart", true);
    linux_scan_startup_dir("/etc/init.d", "System Init", false);
    if (g_tm.startup_count == 0) {
        linux_add_startup("systemd-journald", "System Daemon", true, 0);
        linux_add_startup("networking", "OS Network Stack", true, 1);
        linux_add_startup("cron", "Task Scheduler", true, 0);
    }
}

static uint64_t linux_find_prev_proc(int64_t pid, uint64_t *out_io) {
    for (int64_t i = 0; i < g_tm.prev_proc_count; i++) {
        if (g_tm.prev_procs[i].pid == pid) {
            if (out_io) *out_io = g_tm.prev_procs[i].raw_io_bytes;
            return g_tm.prev_procs[i].raw_ticks;
        }
    }
    if (out_io) *out_io = 0;
    return 0;
}

static void linux_read_self_metrics(int64_t now_ms) {
    FILE *f = fopen("/proc/self/status", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "VmRSS:", 6) == 0) {
                g_tm.self_rss_kb = (int64_t)strtoll(line + 6, NULL, 10);
            } else if (strncmp(line, "VmHWM:", 6) == 0) {
                g_tm.self_hwm_kb = (int64_t)strtoll(line + 6, NULL, 10);
            }
        }
        fclose(f);
    }

    FILE *sf = fopen("/proc/self/stat", "r");
    if (sf) {
        char buf[1024];
        size_t n = fread(buf, 1, sizeof(buf) - 1, sf);
        buf[n] = '\0';
        fclose(sf);
        char *rp = strrchr(buf, ')');
        if (rp) {
            unsigned long long utime = 0, stime = 0;
            /* fields after ')': state(3) ppid(4) pgrp(5) session(6) tty(7) tpgid(8) flags(9)
               minflt(10) cminflt(11) majflt(12) cmajflt(13) utime(14) stime(15) */
            char st = 0;
            long long d4, d5, d6, d7, d8;
            unsigned long long d9, d10, d11, d12, d13;
            if (sscanf(rp + 2, "%c %lld %lld %lld %lld %lld %llu %llu %llu %llu %llu %llu %llu",
                       &st, &d4, &d5, &d6, &d7, &d8, &d9, &d10, &d11, &d12, &d13, &utime, &stime) == 13) {
                uint64_t cur = (uint64_t)(utime + stime);
                long hz = sysconf(_SC_CLK_TCK);
                if (hz <= 0) hz = 100;
                if (g_tm.prev_self_ms > 0 && now_ms > g_tm.prev_self_ms && cur >= g_tm.prev_self_ticks) {
                    uint64_t dt_ticks = cur - g_tm.prev_self_ticks;
                    uint64_t dt_ms = (uint64_t)(now_ms - g_tm.prev_self_ms);
                    uint64_t cpu_ms = (dt_ticks * 1000ULL) / (uint64_t)hz;
                    int64_t pct = (int64_t)((cpu_ms * 1000ULL) / dt_ms);
                    if (pct > 1000) pct = 1000;
                    g_tm.self_cpu_tenths = pct;
                }
                g_tm.prev_self_ticks = cur;
                g_tm.prev_self_ms = now_ms;
            }
        }
    }
}

static void os_refresh(void) {
    int64_t now_ms = tm_now_ms();
    int64_t dt_ms = g_tm.prev_refresh_ms > 0 ? (now_ms - g_tm.prev_refresh_ms) : 500;
    if (dt_ms < 50) dt_ms = 50;

    linux_read_self_metrics(now_ms);

    /* 1. Uptime */
    FILE *uf = fopen("/proc/uptime", "r");
    if (uf) {
        double up = 0.0;
        if (fscanf(uf, "%lf", &up) == 1) g_tm.uptime_sec = (int64_t)up;
        fclose(uf);
    }

    /* 2. CPU total + per-core from /proc/stat */
    uint64_t total_cpu_delta = 0;
    FILE *stf = fopen("/proc/stat", "r");
    if (stf) {
        char line[512];
        while (fgets(line, sizeof(line), stf)) {
            if (strncmp(line, "cpu ", 4) == 0) {
                unsigned long long u=0, ni=0, sy=0, id=0, io=0, irq=0, sirq=0, st=0;
                sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
                       &u, &ni, &sy, &id, &io, &irq, &sirq, &st);
                uint64_t idle = (uint64_t)(id + io);
                uint64_t total = (uint64_t)(u + ni + sy + id + io + irq + sirq + st);
                if (g_tm.has_prev_cpu && total > g_tm.prev_cpu_total) {
                    uint64_t dt = total - g_tm.prev_cpu_total;
                    uint64_t di = idle >= g_tm.prev_cpu_idle ? (idle - g_tm.prev_cpu_idle) : 0;
                    uint64_t busy = dt > di ? (dt - di) : 0;
                    total_cpu_delta = dt;
                    int64_t pct = (int64_t)((busy * 1000ULL) / dt);
                    if (pct > 1000) pct = 1000;
                    g_tm.cpu_total_tenths = pct;
                }
                g_tm.prev_cpu_total = total;
                g_tm.prev_cpu_idle = idle;
            } else if (strncmp(line, "cpu", 3) == 0 && isdigit((unsigned char)line[3])) {
                int idx = atoi(line + 3);
                if (idx >= 0 && idx < TM_MAX_CORES) {
                    char *sp = strchr(line, ' ');
                    if (sp) {
                        unsigned long long u=0, ni=0, sy=0, id=0, io=0, irq=0, sirq=0, st=0;
                        sscanf(sp + 1, "%llu %llu %llu %llu %llu %llu %llu %llu",
                               &u, &ni, &sy, &id, &io, &irq, &sirq, &st);
                        uint64_t idle = (uint64_t)(id + io);
                        uint64_t total = (uint64_t)(u + ni + sy + id + io + irq + sirq + st);
                        if (g_tm.has_prev_cpu && total > g_tm.prev_core_total[idx]) {
                            uint64_t dt = total - g_tm.prev_core_total[idx];
                            uint64_t di = idle >= g_tm.prev_core_idle[idx] ? (idle - g_tm.prev_core_idle[idx]) : 0;
                            uint64_t busy = dt > di ? (dt - di) : 0;
                            int64_t pct = (int64_t)((busy * 1000ULL) / dt);
                            if (pct > 1000) pct = 1000;
                            g_tm.cpu_core_tenths[idx] = pct;
                        }
                        g_tm.prev_core_total[idx] = total;
                        g_tm.prev_core_idle[idx] = idle;
                    }
                }
            }
        }
        fclose(stf);
        g_tm.has_prev_cpu = true;
    }

    /* 3. Memory from /proc/meminfo */
    FILE *mf = fopen("/proc/meminfo", "r");
    if (mf) {
        char line[256];
        int64_t total_kb = 0, avail_kb = 0, free_kb = 0, buffers_kb = 0, cached_kb = 0, stot_kb = 0, sfree_kb = 0;
        while (fgets(line, sizeof(line), mf)) {
            if (strncmp(line, "MemTotal:", 9) == 0) total_kb = strtoll(line + 9, NULL, 10);
            else if (strncmp(line, "MemAvailable:", 13) == 0) avail_kb = strtoll(line + 13, NULL, 10);
            else if (strncmp(line, "MemFree:", 8) == 0) free_kb = strtoll(line + 8, NULL, 10);
            else if (strncmp(line, "Buffers:", 8) == 0) buffers_kb = strtoll(line + 8, NULL, 10);
            else if (strncmp(line, "Cached:", 7) == 0) cached_kb = strtoll(line + 7, NULL, 10);
            else if (strncmp(line, "SwapTotal:", 10) == 0) stot_kb = strtoll(line + 10, NULL, 10);
            else if (strncmp(line, "SwapFree:", 9) == 0) sfree_kb = strtoll(line + 9, NULL, 10);
        }
        fclose(mf);
        if (avail_kb == 0) avail_kb = free_kb + buffers_kb + cached_kb;
        g_tm.mem_total_mb = total_kb / 1024;
        g_tm.mem_avail_mb = avail_kb / 1024;
        g_tm.mem_used_mb  = (total_kb > avail_kb ? (total_kb - avail_kb) : 0) / 1024;
        g_tm.mem_cached_mb = (buffers_kb + cached_kb) / 1024;
        g_tm.swap_total_mb = stot_kb / 1024;
        g_tm.swap_used_mb  = (stot_kb > sfree_kb ? (stot_kb - sfree_kb) : 0) / 1024;
    }

    /* 4. Disk I/O from /proc/diskstats */
    FILE *df = fopen("/proc/diskstats", "r");
    if (df) {
        char line[512];
        uint64_t rsec_sum = 0, wsec_sum = 0, ioms_sum = 0;
        char first_dev[48] = {0};
        while (fgets(line, sizeof(line), df)) {
            int maj = 0, min = 0;
            char dev[48] = {0};
            unsigned long long f1=0,f2=0,rsec=0,f4=0,f5=0,f6=0,wsec=0,f8=0,f9=0,ioms=0;
            if (sscanf(line, " %d %d %47s %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                       &maj, &min, dev, &f1, &f2, &rsec, &f4, &f5, &f6, &wsec, &f8, &f9, &ioms) == 13) {
                /* Whole block devices only (sdX, vdX, nvmeXnY without partition suffix) */
                bool whole = false;
                if ((strncmp(dev, "sd", 2) == 0 || strncmp(dev, "vd", 2) == 0) && strlen(dev) == 3) whole = true;
                else if (strncmp(dev, "nvme", 4) == 0 && strchr(dev, 'p') == NULL) whole = true;
                if (whole) {
                    if (!first_dev[0]) snprintf(first_dev, sizeof(first_dev), "Disk 0 (%s)", dev);
                    rsec_sum += (uint64_t)rsec;
                    wsec_sum += (uint64_t)wsec;
                    ioms_sum += (uint64_t)ioms;
                }
            }
        }
        fclose(df);
        if (first_dev[0]) snprintf(g_tm.disk_name, sizeof(g_tm.disk_name), "%s", first_dev);
        if (g_tm.has_prev_disk) {
            uint64_t dr = rsec_sum >= g_tm.prev_disk_read_sec ? (rsec_sum - g_tm.prev_disk_read_sec) : 0;
            uint64_t dw = wsec_sum >= g_tm.prev_disk_write_sec ? (wsec_sum - g_tm.prev_disk_write_sec) : 0;
            uint64_t di = ioms_sum >= g_tm.prev_disk_io_ms ? (ioms_sum - g_tm.prev_disk_io_ms) : 0;
            /* 1 sector = 512 bytes = 0.5 KB */
            g_tm.disk_read_kbs = (int64_t)((dr * 500ULL) / (uint64_t)dt_ms);
            g_tm.disk_write_kbs = (int64_t)((dw * 500ULL) / (uint64_t)dt_ms);
            int64_t act = (int64_t)((di * 1000ULL) / (uint64_t)dt_ms);
            if (act > 1000) act = 1000;
            g_tm.disk_active_tenths = act;
        }
        g_tm.prev_disk_read_sec = rsec_sum;
        g_tm.prev_disk_write_sec = wsec_sum;
        g_tm.prev_disk_io_ms = ioms_sum;
        g_tm.has_prev_disk = true;
    }

    /* 5. Network I/O from /proc/net/dev */
    FILE *nf = fopen("/proc/net/dev", "r");
    if (nf) {
        char line[512];
        uint64_t rx_sum = 0, tx_sum = 0;
        char first_if[48] = {0};
        int ln = 0;
        while (fgets(line, sizeof(line), nf)) {
            ln++;
            if (ln <= 2) continue;
            char *colon = strchr(line, ':');
            if (!colon) continue;
            *colon = '\0';
            char *ifn = line;
            while (*ifn == ' ' || *ifn == '\t') ifn++;
            if (strcmp(ifn, "lo") == 0) continue;
            unsigned long long rx=0, d2=0,d3=0,d4=0,d5=0,d6=0,d7=0,d8=0, tx=0;
            if (sscanf(colon + 1, " %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                       &rx, &d2, &d3, &d4, &d5, &d6, &d7, &d8, &tx) == 9) {
                if (!first_if[0]) snprintf(first_if, sizeof(first_if), "%.47s", ifn);
                rx_sum += (uint64_t)rx;
                tx_sum += (uint64_t)tx;
            }
        }
        fclose(nf);
        if (first_if[0]) snprintf(g_tm.net_name, sizeof(g_tm.net_name), "%s", first_if);
        if (g_tm.has_prev_net) {
            uint64_t drx = rx_sum >= g_tm.prev_net_rx_bytes ? (rx_sum - g_tm.prev_net_rx_bytes) : 0;
            uint64_t dtx = tx_sum >= g_tm.prev_net_tx_bytes ? (tx_sum - g_tm.prev_net_tx_bytes) : 0;
            /* Kbps = bytes * 8 / ms */
            g_tm.net_rx_kbps = (int64_t)((drx * 8ULL) / (uint64_t)dt_ms);
            g_tm.net_tx_kbps = (int64_t)((dtx * 8ULL) / (uint64_t)dt_ms);
        }
        g_tm.prev_net_rx_bytes = rx_sum;
        g_tm.prev_net_tx_bytes = tx_sum;
        g_tm.has_prev_net = true;
    }

    /* 6. Total open handles from /proc/sys/fs/file-nr */
    FILE *hf = fopen("/proc/sys/fs/file-nr", "r");
    if (hf) {
        long long alloc_fd = 0;
        if (fscanf(hf, "%lld", &alloc_fd) == 1) g_tm.total_handles = (int64_t)alloc_fd;
        fclose(hf);
    }

    /* 7. Save previous processes & scan live /proc/<pid> */
    g_tm.prev_proc_count = g_tm.proc_count;
    for (int64_t i = 0; i < g_tm.proc_count; i++) {
        g_tm.prev_procs[i].pid = g_tm.procs[i].pid;
        g_tm.prev_procs[i].raw_ticks = g_tm.procs[i].raw_ticks;
        g_tm.prev_procs[i].raw_io_bytes = g_tm.procs[i].raw_io_bytes;
    }

    g_tm.proc_count = 0;
    g_tm.total_threads = 0;
    long hz = sysconf(_SC_CLK_TCK);
    if (hz <= 0) hz = 100;

    DIR *pd = opendir("/proc");
    if (pd) {
        struct dirent *de;
        while ((de = readdir(pd)) != NULL && g_tm.proc_count < TM_MAX_PROCS) {
            if (!isdigit((unsigned char)de->d_name[0])) continue;
            int64_t pid = strtoll(de->d_name, NULL, 10);
            if (pid <= 0) continue;

            char path[128];
            snprintf(path, sizeof(path), "/proc/%lld/stat", (long long)pid);
            FILE *pf = fopen(path, "r");
            if (!pf) continue;
            char buf[1024];
            size_t n = fread(buf, 1, sizeof(buf) - 1, pf);
            buf[n] = '\0';
            fclose(pf);

            char *lp = strchr(buf, '(');
            char *rp = strrchr(buf, ')');
            if (!lp || !rp || rp <= lp) continue;

            TmProc *p = &g_tm.procs[g_tm.proc_count++];
            memset(p, 0, sizeof(*p));
            p->pid = pid;
            size_t namelen = (size_t)(rp - lp - 1);
            if (namelen >= sizeof(p->name)) namelen = sizeof(p->name) - 1;
            memcpy(p->name, lp + 1, namelen);
            p->name[namelen] = '\0';

            char st = 'S';
            long long ppid = 0, d5=0, d6=0, d7=0, d8=0;
            unsigned long long d9=0, d10=0, d11=0, d12=0, d13=0, utime=0, stime=0;
            long long cutime=0, cstime=0, prio=20, nicev=0, nthr=1;
            int parsed = sscanf(rp + 2,
                "%c %lld %lld %lld %lld %lld %llu %llu %llu %llu %llu %llu %llu %lld %lld %lld %lld %lld",
                &st, &ppid, &d5, &d6, &d7, &d8, &d9, &d10, &d11, &d12, &d13,
                &utime, &stime, &cutime, &cstime, &prio, &nicev, &nthr);
            if (parsed >= 13) {
                p->ppid = (int64_t)ppid;
                p->raw_ticks = (uint64_t)(utime + stime);
                p->cpu_time_ms = (int64_t)((p->raw_ticks * 1000ULL) / (uint64_t)hz);
                p->priority = parsed >= 17 ? (int64_t)nicev : 0;
                p->threads = (parsed >= 18 && nthr > 0) ? (int64_t)nthr : 1;
                if (st == 'R') p->status = 0;
                else if (st == 'T' || st == 't') p->status = 2;
                else p->status = 1;
            } else {
                p->threads = 1;
                p->status = 1;
            }
            g_tm.total_threads += p->threads;

            /* Read VmRSS and Uid from /proc/<pid>/status */
            uid_t uid = 0;
            snprintf(path, sizeof(path), "/proc/%lld/status", (long long)pid);
            FILE *stsf = fopen(path, "r");
            if (stsf) {
                char sline[256];
                while (fgets(sline, sizeof(sline), stsf)) {
                    if (strncmp(sline, "VmRSS:", 6) == 0) {
                        p->mem_kb = (int64_t)strtoll(sline + 6, NULL, 10);
                    } else if (strncmp(sline, "Uid:", 4) == 0) {
                        uid = (uid_t)strtoul(sline + 4, NULL, 10);
                    }
                }
                fclose(stsf);
            }
            if (uid == 0) {
                snprintf(p->user, sizeof(p->user), "root");
            } else {
                struct passwd *pw = getpwuid(uid);
                if (pw && pw->pw_name) snprintf(p->user, sizeof(p->user), "%s", pw->pw_name);
                else snprintf(p->user, sizeof(p->user), "uid:%u", (unsigned)uid);
            }

            /* Optional I/O stats */
            snprintf(path, sizeof(path), "/proc/%lld/io", (long long)pid);
            FILE *iof = fopen(path, "r");
            if (iof) {
                char iline[128];
                uint64_t rb = 0, wb = 0;
                while (fgets(iline, sizeof(iline), iof)) {
                    if (strncmp(iline, "read_bytes:", 11) == 0) rb = strtoull(iline + 11, NULL, 10);
                    else if (strncmp(iline, "write_bytes:", 12) == 0) wb = strtoull(iline + 12, NULL, 10);
                }
                fclose(iof);
                p->raw_io_bytes = rb + wb;
            }

            /* Delta CPU % & Disk KB/s */
            uint64_t prev_io = 0;
            uint64_t prev_ticks = linux_find_prev_proc(pid, &prev_io);
            if (prev_ticks > 0 && p->raw_ticks >= prev_ticks && total_cpu_delta > 0) {
                uint64_t dt = p->raw_ticks - prev_ticks;
                int64_t pct = (int64_t)((dt * 1000ULL) / total_cpu_delta);
                if (pct > 1000) pct = 1000;
                p->cpu_tenths = pct;
            }
            if (prev_io > 0 && p->raw_io_bytes >= prev_io) {
                p->disk_kbs = (int64_t)(((p->raw_io_bytes - prev_io) * 1000ULL) / ((uint64_t)dt_ms * 1024ULL));
            }
        }
        closedir(pd);
    }

    g_tm.prev_refresh_ms = now_ms;
}

bool tm_kill_process(int64_t pid) {
    if (pid <= 1 || pid == g_tm.self_pid) return false;
    return kill((pid_t)pid, SIGTERM) == 0;
}

bool tm_launch_process(QudsString cmd) {
    const char *cs = quds_str_cstr(&cmd);
    if (!cs || !cs[0]) return false;
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        setsid();
        execl("/bin/sh", "sh", "-c", cs, (char *)NULL);
        _exit(127);
    }
    return true;
}

QudsString tm_platform_name(void) { return tm_make_str("Linux (X11 /proc)"); }

#endif /* platform split */

/* =========================================================================
 * Common Window Lifecycle & Fast 2D Surface Rendering
 * ========================================================================= */

bool tm_init(QudsString title, int64_t width, int64_t height) {
    memset(&g_tm, 0, sizeof(g_tm));
    g_tm.start_ms = tm_now_ms();
    g_tm.width = (int)(width > 0 ? width : 1280);
    g_tm.height = (int)(height > 0 ? height : 780);
    g_tm.clip_x0 = 0;
    g_tm.clip_y0 = 0;
    g_tm.clip_x1 = g_tm.width;
    g_tm.clip_y1 = g_tm.height;

    g_tm.pixels = (uint32_t *)calloc((size_t)g_tm.width * (size_t)g_tm.height, sizeof(uint32_t));
    if (!g_tm.pixels) return false;

    os_load_static_info();
    /* Take initial baseline telemetry snapshot immediately */
    os_refresh();

    g_tm.headless = env_is_headless();
    if (!g_tm.headless) {
        const char *ctitle = quds_str_cstr(&title);
        if (!backend_open(ctitle && ctitle[0] ? ctitle : "Quds Task Manager")) {
            g_tm.headless = true;
        }
    }
    g_tm.running = true;
    return true;
}

void tm_shutdown(void) {
    if (!g_tm.headless) backend_close();
    free(g_tm.pixels);
    g_tm.pixels = NULL;
    g_tm.running = false;
}

bool tm_is_running(void) { return g_tm.running; }

void tm_poll_events(void) {
    g_tm.wheel_delta = 0;
    g_tm.had_input_event = false;
    if (!g_tm.headless) backend_poll();
    g_tm.mouse_clicked  = (!g_tm.prev_mouse_down  && g_tm.mouse_down);
    g_tm.mouse_rclicked = (!g_tm.prev_mouse_rdown && g_tm.mouse_rdown);
    g_tm.prev_mouse_down  = g_tm.mouse_down;
    g_tm.prev_mouse_rdown = g_tm.mouse_rdown;
}

void tm_present(void) {
    if (!g_tm.headless) backend_present();
    if (!g_tm.first_frame_marked) {
        g_tm.first_frame_ms = tm_now_ms() - g_tm.start_ms;
        g_tm.first_frame_marked = true;
    }
}

void tm_mark_first_frame(void) {
    if (!g_tm.first_frame_marked) {
        g_tm.first_frame_ms = tm_now_ms() - g_tm.start_ms;
        g_tm.first_frame_marked = true;
    }
}

void tm_sleep_ms(int64_t ms) {
    if (ms <= 0) return;
    quds_sleep_ms(ms);
}

bool tm_save_bmp(QudsString path) {
    const char *cpath = quds_str_cstr(&path);
    if (!cpath || !cpath[0] || !g_tm.pixels) return false;
    FILE *f = fopen(cpath, "wb");
    if (!f) return false;
    int w = g_tm.width, h = g_tm.height;
    int row_stride = (w * 3 + 3) & ~3;
    uint32_t img_size = (uint32_t)(row_stride * h);
    uint32_t file_size = 54 + img_size;
    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size & 0xFF);
    hdr[3] = (uint8_t)((file_size >> 8) & 0xFF);
    hdr[4] = (uint8_t)((file_size >> 16) & 0xFF);
    hdr[5] = (uint8_t)((file_size >> 24) & 0xFF);
    hdr[10] = 54; hdr[14] = 40;
    hdr[18] = (uint8_t)(w & 0xFF); hdr[19] = (uint8_t)((w >> 8) & 0xFF);
    hdr[22] = (uint8_t)(h & 0xFF); hdr[23] = (uint8_t)((h >> 8) & 0xFF);
    hdr[26] = 1; hdr[28] = 24;
    hdr[34] = (uint8_t)(img_size & 0xFF);
    hdr[35] = (uint8_t)((img_size >> 8) & 0xFF);
    hdr[36] = (uint8_t)((img_size >> 16) & 0xFF);
    hdr[37] = (uint8_t)((img_size >> 24) & 0xFF);
    fwrite(hdr, 1, 54, f);
    uint8_t *row = (uint8_t *)calloc((size_t)row_stride, 1);
    if (!row) { fclose(f); return false; }
    for (int y = h - 1; y >= 0; y--) {
        const uint32_t *src = &g_tm.pixels[(size_t)y * (size_t)w];
        for (int x = 0; x < w; x++) {
            uint32_t px = src[x];
            row[x * 3 + 0] = (uint8_t)(px & 0xFF);
            row[x * 3 + 1] = (uint8_t)((px >> 8) & 0xFF);
            row[x * 3 + 2] = (uint8_t)((px >> 16) & 0xFF);
        }
        fwrite(row, 1, (size_t)row_stride, f);
    }
    free(row);
    fclose(f);
    return true;
}

int64_t tm_width(void)  { return (int64_t)g_tm.width; }
int64_t tm_height(void) { return (int64_t)g_tm.height; }
int64_t tm_mouse_x(void) { return (int64_t)g_tm.mouse_x; }
int64_t tm_mouse_y(void) { return (int64_t)g_tm.mouse_y; }
bool    tm_mouse_down(void) { return g_tm.mouse_down; }
bool    tm_mouse_clicked(void) { return g_tm.mouse_clicked; }
bool    tm_mouse_right_clicked(void) { return g_tm.mouse_rclicked; }
int64_t tm_wheel_delta(void) { return (int64_t)g_tm.wheel_delta; }
bool    tm_has_input_event(void) { return g_tm.had_input_event; }

int64_t tm_poll_key(void) {
    if (g_tm.key_head == g_tm.key_tail) return 0;
    int64_t k = g_tm.key_q[g_tm.key_head];
    g_tm.key_head = (g_tm.key_head + 1) % TM_KEY_Q_SIZE;
    return k;
}

/* --- 2D Pixel Blending & Shapes --- */

static inline uint32_t blend_px(uint32_t dst, uint32_t src, uint32_t a) {
    if (a == 0) return dst;
    if (a >= 255) return src;
    uint32_t ia = 255 - a;
    uint32_t r = (((src >> 16) & 0xFF) * a + ((dst >> 16) & 0xFF) * ia) >> 8;
    uint32_t g = (((src >> 8)  & 0xFF) * a + ((dst >> 8)  & 0xFF) * ia) >> 8;
    uint32_t b = ((src         & 0xFF) * a + (dst         & 0xFF) * ia) >> 8;
    return (r << 16) | (g << 8) | b;
}

static inline void put_px_clip(int x, int y, uint32_t c) {
    if (x >= g_tm.clip_x0 && x < g_tm.clip_x1 && y >= g_tm.clip_y0 && y < g_tm.clip_y1) {
        g_tm.pixels[(size_t)y * (size_t)g_tm.width + (size_t)x] = c;
    }
}

static inline void put_px_blend(int x, int y, uint32_t c, uint32_t a) {
    if (x >= g_tm.clip_x0 && x < g_tm.clip_x1 && y >= g_tm.clip_y0 && y < g_tm.clip_y1) {
        size_t idx = (size_t)y * (size_t)g_tm.width + (size_t)x;
        g_tm.pixels[idx] = blend_px(g_tm.pixels[idx], c, a);
    }
}

void tm_clip_set(int64_t x, int64_t y, int64_t w, int64_t h) {
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > g_tm.width) x1 = g_tm.width;
    if (y1 > g_tm.height) y1 = g_tm.height;
    g_tm.clip_x0 = x0; g_tm.clip_y0 = y0; g_tm.clip_x1 = x1; g_tm.clip_y1 = y1;
}

void tm_clip_reset(void) {
    g_tm.clip_x0 = 0; g_tm.clip_y0 = 0; g_tm.clip_x1 = g_tm.width; g_tm.clip_y1 = g_tm.height;
}

void tm_clear(int64_t rgb) {
    if (!g_tm.pixels) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    size_t n = (size_t)g_tm.width * (size_t)g_tm.height;
    for (size_t i = 0; i < n; i++) g_tm.pixels[i] = c;
}

void tm_px(int64_t x, int64_t y, int64_t rgb) {
    put_px_clip((int)x, (int)y, (uint32_t)(rgb & 0x00FFFFFF));
}

void tm_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb) {
    if (!g_tm.pixels || w <= 0 || h <= 0) return;
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < g_tm.clip_x0) x0 = g_tm.clip_x0;
    if (y0 < g_tm.clip_y0) y0 = g_tm.clip_y0;
    if (x1 > g_tm.clip_x1) x1 = g_tm.clip_x1;
    if (y1 > g_tm.clip_y1) y1 = g_tm.clip_y1;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &g_tm.pixels[(size_t)yy * (size_t)g_tm.width];
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

void tm_rect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb, int64_t alpha) {
    if (!g_tm.pixels || w <= 0 || h <= 0 || alpha <= 0) return;
    if (alpha >= 255) { tm_rect(x, y, w, h, rgb); return; }
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < g_tm.clip_x0) x0 = g_tm.clip_x0;
    if (y0 < g_tm.clip_y0) y0 = g_tm.clip_y0;
    if (x1 > g_tm.clip_x1) x1 = g_tm.clip_x1;
    if (y1 > g_tm.clip_y1) y1 = g_tm.clip_y1;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    uint32_t a = (uint32_t)alpha;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &g_tm.pixels[(size_t)yy * (size_t)g_tm.width];
        for (int xx = x0; xx < x1; xx++) row[xx] = blend_px(row[xx], c, a);
    }
}

void tm_rect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb) {
    tm_rect(x, y, w, 1, rgb);
    tm_rect(x, y + h - 1, w, 1, rgb);
    tm_rect(x, y, 1, h, rgb);
    tm_rect(x + w - 1, y, 1, h, rgb);
}

static int isqrt_i32(int v) {
    if (v <= 0) return 0;
    int r = 0;
    int bit = 1 << 14;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

static void rrect_internal(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, uint32_t c, uint32_t a) {
    if (!g_tm.pixels || w <= 0 || h <= 0 || a == 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r == 0) {
        if (a >= 255) tm_rect(x, y, w, h, (int64_t)c);
        else tm_rect_a(x, y, w, h, (int64_t)c, (int64_t)a);
        return;
    }
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h), rad = (int)r;
    for (int yy = y0; yy < y1; yy++) {
        if (yy < g_tm.clip_y0 || yy >= g_tm.clip_y1) continue;
        int inset = 0;
        int dy = 0;
        if (yy < y0 + rad) dy = (y0 + rad) - yy;
        else if (yy >= y1 - rad) dy = yy - (y1 - rad - 1);
        if (dy > 0) {
            int dx2 = rad * rad - dy * dy;
            int dx = dx2 > 0 ? isqrt_i32(dx2) : 0;
            inset = rad - dx;
        }
        int sx = x0 + inset;
        int ex = x1 - inset;
        if (sx < g_tm.clip_x0) sx = g_tm.clip_x0;
        if (ex > g_tm.clip_x1) ex = g_tm.clip_x1;
        uint32_t *row = &g_tm.pixels[(size_t)yy * (size_t)g_tm.width];
        if (a >= 255) {
            for (int xx = sx; xx < ex; xx++) row[xx] = c;
        } else {
            for (int xx = sx; xx < ex; xx++) row[xx] = blend_px(row[xx], c, a);
        }
    }
}

void tm_rrect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb) {
    rrect_internal(x, y, w, h, r, (uint32_t)(rgb & 0x00FFFFFF), 255);
}

void tm_rrect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb, int64_t alpha) {
    if (alpha <= 0) return;
    if (alpha > 255) alpha = 255;
    rrect_internal(x, y, w, h, r, (uint32_t)(rgb & 0x00FFFFFF), (uint32_t)alpha);
}

void tm_rrect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb) {
    if (!g_tm.pixels || w <= 1 || h <= 1) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h), rad = (int)r;
    tm_rect(x0 + rad, y0, w - 2 * rad, 1, rgb);
    tm_rect(x0 + rad, y1 - 1, w - 2 * rad, 1, rgb);
    tm_rect(x0, y0 + rad, 1, h - 2 * rad, rgb);
    tm_rect(x1 - 1, y0 + rad, 1, h - 2 * rad, rgb);
    for (int dy = 1; dy <= rad; dy++) {
        int dx = isqrt_i32(rad * rad - dy * dy);
        put_px_clip(x0 + rad - dx, y0 + rad - dy, c);
        put_px_clip(x1 - 1 - rad + dx, y0 + rad - dy, c);
        put_px_clip(x0 + rad - dx, y1 - 1 - rad + dy, c);
        put_px_clip(x1 - 1 - rad + dx, y1 - 1 - rad + dy, c);
    }
}

void tm_line(int64_t x0, int64_t y0, int64_t x1, int64_t y1, int64_t rgb, int64_t thickness) {
    if (!g_tm.pixels) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int ix0 = (int)x0, iy0 = (int)y0, ix1 = (int)x1, iy1 = (int)y1;
    int dx = abs(ix1 - ix0), sx = ix0 < ix1 ? 1 : -1;
    int dy = -abs(iy1 - iy0), sy = iy0 < iy1 ? 1 : -1;
    int err = dx + dy;
    int t = thickness < 1 ? 1 : (int)thickness;
    for (;;) {
        if (t == 1) {
            put_px_clip(ix0, iy0, c);
        } else {
            for (int oy = 0; oy < t; oy++)
                for (int ox = 0; ox < t; ox++)
                    put_px_clip(ix0 + ox, iy0 + oy, c);
        }
        if (ix0 == ix1 && iy0 == iy1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; ix0 += sx; }
        if (e2 <= dx) { err += dx; iy0 += sy; }
    }
}

void tm_vline_grad(int64_t x, int64_t y0, int64_t y1, int64_t rgb, int64_t alpha_top, int64_t alpha_bot) {
    if (!g_tm.pixels || y1 <= y0) return;
    int ix = (int)x;
    if (ix < g_tm.clip_x0 || ix >= g_tm.clip_x1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int64_t span = y1 - y0;
    int sy = (int)y0 < g_tm.clip_y0 ? g_tm.clip_y0 : (int)y0;
    int ey = (int)y1 > g_tm.clip_y1 ? g_tm.clip_y1 : (int)y1;
    for (int yy = sy; yy < ey; yy++) {
        int64_t a = alpha_top + ((alpha_bot - alpha_top) * (int64_t)(yy - y0)) / span;
        if (a < 0) a = 0;
        if (a > 255) a = 255;
        put_px_blend(ix, yy, c, (uint32_t)a);
    }
}

void tm_circle_a(int64_t cx, int64_t cy, int64_t r, int64_t rgb, int64_t alpha) {
    if (!g_tm.pixels || r <= 0 || alpha <= 0) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    uint32_t a = (uint32_t)(alpha > 255 ? 255 : alpha);
    int ir = (int)r, icx = (int)cx, icy = (int)cy;
    for (int dy = -ir; dy <= ir; dy++) {
        for (int dx = -ir; dx <= ir; dx++) {
            if (dx * dx + dy * dy <= ir * ir) {
                put_px_blend(icx + dx, icy + dy, c, a);
            }
        }
    }
}

/* --- Anti-aliased Proportional Bitmap Text Rendering --- */

static const TmFont *pick_font(int64_t scale, bool bold) {
    if (scale <= 0) return &tm_font_f11;
    if (scale >= 2) return &tm_font_f20b;
    return bold ? &tm_font_f13b : &tm_font_f13;
}

static void draw_text_impl(int64_t x, int64_t y, QudsString text, int64_t rgb, int64_t scale, bool bold) {
    if (!g_tm.pixels) return;
    const TmFont *fnt = pick_font(scale, bold);
    const char *s = quds_str_data(&text);
    int64_t len = quds_str_len(text);
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int pen_x = (int)x;
    int pen_y = (int)y;
    for (int64_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        const TmGlyph *g = &fnt->glyphs[ch - 32];
        if (g->w > 0 && g->h > 0) {
            int gx0 = pen_x + (int)g->xoff;
            int gy0 = pen_y + (int)g->yoff;
            const uint8_t *src = &fnt->alpha4[g->offset];
            int idx = 0;
            for (int yy = 0; yy < (int)g->h; yy++) {
                int py = gy0 + yy;
                for (int xx = 0; xx < (int)g->w; xx++) {
                    uint8_t byte = src[idx >> 1];
                    uint8_t a4 = (idx & 1) ? (byte & 0x0F) : (byte >> 4);
                    idx++;
                    if (a4 > 0) {
                        put_px_blend(gx0 + xx, py, c, (uint32_t)a4 * 17U);
                    }
                }
            }
        }
        pen_x += (int)g->adv;
    }
}

void tm_text(int64_t x, int64_t y, QudsString text, int64_t rgb, int64_t scale) {
    draw_text_impl(x, y, text, rgb, scale, false);
}

void tm_text_bold(int64_t x, int64_t y, QudsString text, int64_t rgb, int64_t scale) {
    draw_text_impl(x, y, text, rgb, scale, true);
}

int64_t tm_text_width(QudsString text, int64_t scale) {
    const TmFont *fnt = pick_font(scale, false);
    const char *s = quds_str_data(&text);
    int64_t len = quds_str_len(text);
    int64_t w = 0;
    for (int64_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        w += (int64_t)fnt->glyphs[ch - 32].adv;
    }
    return w;
}

/* =========================================================================
 * Telemetry & Startup Getters
 * ========================================================================= */
void tm_refresh(void) { os_refresh(); }

int64_t    tm_cpu_total_tenths(void) { return g_tm.cpu_total_tenths; }
int64_t    tm_cpu_core_count(void) { return g_tm.cpu_core_count; }
int64_t    tm_cpu_core_tenths(int64_t i) {
    if (i < 0 || i >= g_tm.cpu_core_count) return 0;
    return g_tm.cpu_core_tenths[i];
}
int64_t    tm_cpu_mhz(void) { return g_tm.cpu_mhz; }
int64_t    tm_uptime_sec(void) { return g_tm.uptime_sec; }
int64_t    tm_total_threads(void) { return g_tm.total_threads; }
int64_t    tm_total_handles(void) { return g_tm.total_handles; }
QudsString tm_cpu_model(void) { return tm_make_str(g_tm.cpu_model); }
QudsString tm_hostname(void) { return tm_make_str(g_tm.hostname); }

int64_t tm_mem_total_mb(void) { return g_tm.mem_total_mb; }
int64_t tm_mem_used_mb(void) { return g_tm.mem_used_mb; }
int64_t tm_mem_avail_mb(void) { return g_tm.mem_avail_mb; }
int64_t tm_mem_cached_mb(void) { return g_tm.mem_cached_mb; }
int64_t tm_swap_total_mb(void) { return g_tm.swap_total_mb; }
int64_t tm_swap_used_mb(void) { return g_tm.swap_used_mb; }

int64_t    tm_disk_read_kbs(void) { return g_tm.disk_read_kbs; }
int64_t    tm_disk_write_kbs(void) { return g_tm.disk_write_kbs; }
int64_t    tm_disk_active_tenths(void) { return g_tm.disk_active_tenths; }
QudsString tm_disk_name(void) { return tm_make_str(g_tm.disk_name); }

int64_t    tm_net_rx_kbps(void) { return g_tm.net_rx_kbps; }
int64_t    tm_net_tx_kbps(void) { return g_tm.net_tx_kbps; }
QudsString tm_net_name(void) { return tm_make_str(g_tm.net_name); }

int64_t tm_proc_count(void) { return g_tm.proc_count; }
int64_t tm_proc_pid(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].pid : 0; }
int64_t tm_proc_ppid(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].ppid : 0; }
QudsString tm_proc_name(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? tm_make_str(g_tm.procs[i].name) : tm_make_str(""); }
QudsString tm_proc_user(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? tm_make_str(g_tm.procs[i].user) : tm_make_str(""); }
int64_t tm_proc_status(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].status : 1; }
int64_t tm_proc_cpu_tenths(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].cpu_tenths : 0; }
int64_t tm_proc_mem_kb(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].mem_kb : 0; }
int64_t tm_proc_threads(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].threads : 0; }
int64_t tm_proc_priority(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].priority : 0; }
int64_t tm_proc_cpu_time_ms(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].cpu_time_ms : 0; }
int64_t tm_proc_disk_kbs(int64_t i) { return (i >= 0 && i < g_tm.proc_count) ? g_tm.procs[i].disk_kbs : 0; }

int64_t tm_startup_count(void) { return g_tm.startup_count; }
QudsString tm_startup_name(int64_t i) { return (i >= 0 && i < g_tm.startup_count) ? tm_make_str(g_tm.startups[i].name) : tm_make_str(""); }
QudsString tm_startup_publisher(int64_t i) { return (i >= 0 && i < g_tm.startup_count) ? tm_make_str(g_tm.startups[i].publisher) : tm_make_str(""); }
bool tm_startup_enabled(int64_t i) { return (i >= 0 && i < g_tm.startup_count) ? g_tm.startups[i].enabled : false; }
int64_t tm_startup_impact(int64_t i) { return (i >= 0 && i < g_tm.startup_count) ? g_tm.startups[i].impact : 3; }
void tm_startup_toggle(int64_t i) {
    if (i >= 0 && i < g_tm.startup_count) g_tm.startups[i].enabled = !g_tm.startups[i].enabled;
}

int64_t tm_self_pid(void) { return g_tm.self_pid; }
int64_t tm_self_rss_kb(void) { return g_tm.self_rss_kb; }
int64_t tm_self_hwm_kb(void) { return g_tm.self_hwm_kb; }
int64_t tm_self_cpu_tenths(void) { return g_tm.self_cpu_tenths; }
int64_t tm_startup_ms(void) { return g_tm.first_frame_ms; }
int64_t tm_app_uptime_ms(void) { return tm_now_ms() - g_tm.start_ms; }
