#ifndef QUDS_TM_PLATFORM_H
#define QUDS_TM_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>
#include "quds_rt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Window, Input & Framebuffer Lifecycle
 * ========================================================================= */
bool tm_init(QudsString title, int64_t width, int64_t height);
void tm_shutdown(void);
bool tm_is_running(void);
void tm_poll_events(void);
void tm_present(void);
void tm_sleep_ms(int64_t ms);
void tm_mark_first_frame(void);
bool tm_save_bmp(QudsString path);

int64_t    tm_width(void);
int64_t    tm_height(void);
int64_t    tm_mouse_x(void);
int64_t    tm_mouse_y(void);
bool       tm_mouse_down(void);
bool       tm_mouse_clicked(void);
bool       tm_mouse_right_clicked(void);
int64_t    tm_wheel_delta(void);
int64_t    tm_poll_key(void);
bool       tm_has_input_event(void);
QudsString tm_platform_name(void);

/* =========================================================================
 * Fast 2D Surface Primitives (RGB32 Software Canvas)
 * ========================================================================= */
void tm_clear(int64_t rgb);
void tm_px(int64_t x, int64_t y, int64_t rgb);
void tm_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb);
void tm_rect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb, int64_t alpha);
void tm_rect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb);
void tm_rrect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb);
void tm_rrect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb, int64_t alpha);
void tm_rrect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb);
void tm_line(int64_t x0, int64_t y0, int64_t x1, int64_t y1, int64_t rgb, int64_t thickness);
void tm_vline_grad(int64_t x, int64_t y0, int64_t y1, int64_t rgb, int64_t alpha_top, int64_t alpha_bot);
void tm_circle_a(int64_t cx, int64_t cy, int64_t r, int64_t rgb, int64_t alpha);
void tm_clip_set(int64_t x, int64_t y, int64_t w, int64_t h);
void tm_clip_reset(void);

/* Crisp bitmap text renderer (full ASCII 32..126, regular & bold) */
void    tm_text(int64_t x, int64_t y, QudsString text, int64_t rgb, int64_t scale);
void    tm_text_bold(int64_t x, int64_t y, QudsString text, int64_t rgb, int64_t scale);
int64_t tm_text_width(QudsString text, int64_t scale);

/* =========================================================================
 * Live OS Telemetry (Linux /proc + /sys, Windows Win32/Toolhelp32)
 * ========================================================================= */
void tm_refresh(void);

/* CPU */
int64_t    tm_cpu_total_tenths(void);      /* 0..1000 (e.g. 142 = 14.2%) */
int64_t    tm_cpu_core_count(void);        /* logical processors */
int64_t    tm_cpu_core_tenths(int64_t i);  /* per-core utilization 0..1000 */
int64_t    tm_cpu_mhz(void);
int64_t    tm_uptime_sec(void);
int64_t    tm_total_threads(void);
int64_t    tm_total_handles(void);
QudsString tm_cpu_model(void);
QudsString tm_hostname(void);

/* Memory */
int64_t tm_mem_total_mb(void);
int64_t tm_mem_used_mb(void);
int64_t tm_mem_avail_mb(void);
int64_t tm_mem_cached_mb(void);
int64_t tm_swap_total_mb(void);
int64_t tm_swap_used_mb(void);

/* Disk & Network */
int64_t    tm_disk_read_kbs(void);
int64_t    tm_disk_write_kbs(void);
int64_t    tm_disk_active_tenths(void);
QudsString tm_disk_name(void);

int64_t    tm_net_rx_kbps(void);
int64_t    tm_net_tx_kbps(void);
QudsString tm_net_name(void);

/* Process Snapshot */
int64_t    tm_proc_count(void);
int64_t    tm_proc_pid(int64_t i);
int64_t    tm_proc_ppid(int64_t i);
QudsString tm_proc_name(int64_t i);
QudsString tm_proc_user(int64_t i);
int64_t    tm_proc_status(int64_t i);      /* 0=Running, 1=Sleeping, 2=Suspended, 3=Background */
int64_t    tm_proc_cpu_tenths(int64_t i);  /* 0..1000 */
int64_t    tm_proc_mem_kb(int64_t i);
int64_t    tm_proc_threads(int64_t i);
int64_t    tm_proc_priority(int64_t i);
int64_t    tm_proc_cpu_time_ms(int64_t i);
int64_t    tm_proc_disk_kbs(int64_t i);

/* Startup Apps */
int64_t    tm_startup_count(void);
QudsString tm_startup_name(int64_t i);
QudsString tm_startup_publisher(int64_t i);
bool       tm_startup_enabled(int64_t i);
int64_t    tm_startup_impact(int64_t i);   /* 0=Low, 1=Medium, 2=High, 3=Not measured */
void       tm_startup_toggle(int64_t i);

/* Process Control */
bool tm_kill_process(int64_t pid);
bool tm_launch_process(QudsString cmd);

/* Self Performance & Benchmark Instrumentation */
int64_t tm_self_pid(void);
int64_t tm_self_rss_kb(void);
int64_t tm_self_hwm_kb(void);
int64_t tm_self_cpu_tenths(void);
int64_t tm_startup_ms(void);
int64_t tm_app_uptime_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* QUDS_TM_PLATFORM_H */
