#ifndef QUDS_GUI_H
#define QUDS_GUI_H

#include "quds_rt.h"
#include <stdbool.h>
#include <stdint.h>

/*
 * Tiny Zero-SDK Cross-Platform Native Window & Framebuffer Bridge for Quds
 * Backends:
 *   - Windows (_WIN32):  Win32 API + GDI (user32, gdi32)
 *   - Linux / Unix:      X11 Xlib (-lX11)
 *   - macOS (__APPLE__): Cocoa + CoreGraphics (-framework Cocoa)
 *   - Headless fallback: Offscreen XRGB8888 buffer (QUDS_GUI_HEADLESS=1 or no DISPLAY)
 */

bool qgui_open(int64_t width, int64_t height, QudsString title);
void qgui_close(void);

uint32_t *qgui_pixels(void);
bool qgui_poll_and_present(void);

int64_t qgui_mouse_x(void);
int64_t qgui_mouse_y(void);
bool qgui_mouse_down(void);
bool qgui_mouse_clicked(void);
int64_t qgui_last_key(void);
bool qgui_is_headless(void);
QudsString qgui_platform_name(void);

int64_t qgui_time_ms(void);
void qgui_sleep_ms(int64_t ms);
bool qgui_save_bmp(QudsString path);

#endif /* QUDS_GUI_H */
