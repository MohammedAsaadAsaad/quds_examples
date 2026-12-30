#ifndef QUDS_OS_HW_H
#define QUDS_OS_HW_H

#include <stdbool.h>
#include <stdint.h>
#include "quds_rt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Platform Bootstrap, Serial, CPU, Interrupts & PMM
 * ========================================================================= */
void hw_init_platform(uint64_t mb2_magic, uint64_t mb2_info_addr);
void hw_enable_interrupts(void);
void hw_disable_interrupts(void);
void hw_halt_once(void);
void hw_reboot(void);

void hw_serial_str(QudsString s);
void hw_serial_i64(int64_t v);
void hw_serial_nl(void);

int64_t hw_fb_width(void);
int64_t hw_fb_height(void);
int64_t hw_fb_bpp(void);
int64_t hw_fb_phys_addr(void);

int64_t hw_ram_total_mb(void);
int64_t hw_ram_usable_mb(void);
int64_t hw_pmm_total_frames(void);
int64_t hw_pmm_used_frames(void);
int64_t hw_pmm_free_frames(void);
int64_t hw_kernel_size_kb(void);
int64_t hw_kernel_start_addr(void);
int64_t hw_kernel_end_addr(void);

/* =========================================================================
 * Preemptive Multitasking Scheduler (IRQ0 100Hz Hardware Preemption)
 * ========================================================================= */
void    hw_sched_init(void);
int64_t hw_sched_spawn_worker(int64_t kind, int64_t priority);
bool    hw_sched_kill(int64_t tid);
void    hw_sched_yield_hlt(void);

int64_t hw_sched_ticks(void);         /* 100 Hz PIT ticks */
int64_t hw_sched_switches(void);      /* Total hardware context switches */
int64_t hw_sched_task_count(void);
int64_t hw_sched_active_count(void);
int64_t hw_sched_task_tid(int64_t i);
int64_t hw_sched_task_state(int64_t i);      /* 0=Dead, 1=Ready, 2=Running */
int64_t hw_sched_task_ticks(int64_t i);
int64_t hw_sched_task_cpu_tenths(int64_t i); /* 0..1000 */
int64_t hw_sched_task_prio(int64_t i);
int64_t hw_sched_task_stack_kb(int64_t i);

/* Shared Lock-Free Worker Telemetry Channels (Zero-Alloc) */
void    hw_set_prime_stats(int64_t count, int64_t last_prime);
int64_t hw_prime_count(void);
int64_t hw_last_prime(void);
void    hw_wave_set(int64_t idx, int64_t val);
int64_t hw_wave_get(int64_t idx);
void    hw_monitor_tick(int64_t cycles, int64_t checksum);
int64_t hw_monitor_cycles(void);
int64_t hw_extra_work_inc(void);
int64_t hw_extra_work_count(void);

/* =========================================================================
 * PS/2 Hardware Keyboard & Mouse Input
 * ========================================================================= */
int64_t hw_poll_key(void);
int64_t hw_mouse_x(void);
int64_t hw_mouse_y(void);
bool    hw_mouse_left(void);
bool    hw_mouse_clicked(void);
void    hw_input_frame_update(void);

/* =========================================================================
 * Zero-Alloc Double-Buffered Linear Framebuffer 2D Graphics & Typography
 * ========================================================================= */
void hw_fb_clear(int64_t rgb);
void hw_fb_present(void);
void hw_fb_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb);
void hw_fb_rect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb, int64_t alpha);
void hw_fb_rrect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb);
void hw_fb_rrect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb, int64_t alpha);
void hw_fb_rrect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb);
void hw_fb_line(int64_t x0, int64_t y0, int64_t x1, int64_t y1, int64_t rgb, int64_t thickness);
void hw_fb_vline_grad(int64_t x, int64_t y0, int64_t y1, int64_t rgb, int64_t a_top, int64_t a_bot);
void hw_fb_circle_a(int64_t cx, int64_t cy, int64_t r, int64_t rgb, int64_t alpha);
void hw_fb_clip_set(int64_t x, int64_t y, int64_t w, int64_t h);
void hw_fb_clip_reset(void);

/* Zero-Allocation Text Renderers */
void hw_text(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale);
void hw_text_bold(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale);
void hw_text_i64(int64_t x, int64_t y, int64_t val, int64_t rgb, int64_t scale);
void hw_text_hex(int64_t x, int64_t y, int64_t val, int64_t rgb, int64_t scale);
void hw_text_pct(int64_t x, int64_t y, int64_t tenths, int64_t rgb, int64_t scale);
void hw_text_uptime(int64_t x, int64_t y, int64_t ticks, int64_t rgb, int64_t scale);
void hw_text_task_name(int64_t x, int64_t y, int64_t task_idx, int64_t rgb, int64_t scale);
void hw_text_cpu_brand(int64_t x, int64_t y, int64_t rgb, int64_t scale);
void hw_text_boot_name(int64_t x, int64_t y, int64_t rgb, int64_t scale);

/* Zero-Allocation Interactive Shell Buffer & Command Dispatcher */
void hw_shell_init(void);
void hw_shell_on_key(int64_t key);
void hw_shell_exec_cstr(QudsString cmd);
void hw_shell_render(int64_t x, int64_t y, int64_t w, int64_t h);

/* External Standalone ELF64 App Loader, VFS & Managed Window Compositor */
int64_t hw_exec_app(QudsString name);
int64_t hw_app_module_count(void);
bool    hw_app_win_visible(void);
bool    hw_app_win_focused(void);
void    hw_app_win_set_focus(bool focused);
void    hw_route_key(int64_t key);
void    hw_app_win_composite(int64_t mx, int64_t my, bool clicked);

/* Persistent ATA PIO + FAT32 Storage */
bool    hw_disk_mounted(void);
int64_t hw_disk_size_mb(void);
void    hw_text_disk_info(int64_t x, int64_t y, int64_t rgb, int64_t scale);

#ifdef __cplusplus
}
#endif

#endif /* QUDS_OS_HW_H */
