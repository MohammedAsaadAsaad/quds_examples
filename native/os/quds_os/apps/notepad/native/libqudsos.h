#ifndef QUDSOS_LIB_USER_H
#define QUDSOS_LIB_USER_H

#include <stdbool.h>
#include <stdint.h>
#include "quds_rt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * QudsOS User-Space int $0x80 Syscall Client API (Zero Kernel Pointers!)
 * All application state & buffers live in pure @noalloc Quds (static var + [T; N]).
 * ========================================================================= */
void    os_exit(void);
int64_t os_ticks(void);
int64_t os_get_tid(void);
void    os_log(QudsString msg);
void    os_halt_tick(void);

int64_t os_win_create(QudsString title, int64_t x, int64_t y, int64_t w, int64_t h, int64_t accent);
void    os_win_clear(int64_t rgb);
void    os_win_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb);
void    os_win_text(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale, bool bold);
void    os_win_text_bytes(int64_t x, int64_t y, uint8_t *buf, int64_t len, int64_t rgb, int64_t scale, bool bold);
void    os_win_text_i64(int64_t x, int64_t y, int64_t v, int64_t rgb, int64_t scale);
void    os_win_set_title(QudsString title);
bool    os_win_is_open(void);
int64_t os_win_poll_key(void);
int64_t os_win_poll_click(void); /* packed: bit32=clicked, bits16..31=y, bits0..15=x */

int64_t os_vfs_read(QudsString path, uint8_t *buf, int64_t max_len);
int64_t os_vfs_write(QudsString path, uint8_t *buf, int64_t len);

#ifdef __cplusplus
}
#endif

#endif /* QUDSOS_LIB_USER_H */
