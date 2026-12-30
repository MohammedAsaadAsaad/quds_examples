/* QudsOS User-Space Syscall Library (int $0x80)
 * Compiled completely independently inside notepad.elf @ 0x00800000.
 * Zero direct references to kernel symbols — ALL OS calls go through int $0x80!
 * Zero application logic or document buffers here: 100% of Notepad lives in notepad.quds!
 */

#include "libqudsos.h"

/* Raw 6-argument x86_64 software interrupt syscall (int $0x80) */
static inline int64_t quds_syscall6(int64_t num, int64_t a1, int64_t a2, int64_t a3,
                                    int64_t a4, int64_t a5, int64_t a6) {
    int64_t ret;
    register int64_t r10 __asm__("r10") = a4;
    register int64_t r8  __asm__("r8")  = a5;
    register int64_t r9  __asm__("r9")  = a6;
    __asm__ volatile (
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8), "r"(r9)
        : "memory", "rcx", "r11"
    );
    return ret;
}

void os_exit(void) {
    quds_syscall6(0, 0, 0, 0, 0, 0, 0);
    for (;;) __asm__ volatile ("hlt");
}

int64_t os_ticks(void)   { return quds_syscall6(1, 0, 0, 0, 0, 0, 0); }
int64_t os_get_tid(void) { return quds_syscall6(2, 0, 0, 0, 0, 0, 0); }

void os_log(QudsString msg) {
    quds_syscall6(30, (int64_t)(uintptr_t)quds_str_data(&msg), quds_str_len(msg), 0, 0, 0, 0);
}

void os_halt_tick(void) {
    __asm__ volatile ("hlt");
}

int64_t os_win_create(QudsString title, int64_t x, int64_t y, int64_t w, int64_t h, int64_t accent) {
    return quds_syscall6(10, (int64_t)(uintptr_t)quds_str_cstr(&title), x, y, w, h, accent);
}

void os_win_clear(int64_t rgb) {
    quds_syscall6(11, rgb, 0, 0, 0, 0, 0);
}

void os_win_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb) {
    quds_syscall6(12, x, y, w, h, rgb, 0);
}

static void win_text_raw(int64_t x, int64_t y, const char *s, int64_t len, int64_t rgb, int64_t scale, bool bold) {
    int64_t style = ((scale & 3) << 1) | (bold ? 1 : 0);
    quds_syscall6(13, x, y, (int64_t)(uintptr_t)s, len, rgb, style);
}

void os_win_text(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale, bool bold) {
    win_text_raw(x, y, quds_str_data(&s), quds_str_len(s), rgb, scale, bold);
}

void os_win_text_bytes(int64_t x, int64_t y, uint8_t *buf, int64_t len, int64_t rgb, int64_t scale, bool bold) {
    win_text_raw(x, y, (const char *)buf, len, rgb, scale, bold);
}

static int fmt_i64(char *buf, int64_t v) {
    char tmp[24];
    int p = 0, out = 0;
    if (v < 0) { buf[out++] = '-'; v = -v; }
    if (v == 0) { buf[out++] = '0'; buf[out] = '\0'; return out; }
    uint64_t uv = (uint64_t)v;
    while (uv > 0 && p < 22) { tmp[p++] = (char)('0' + (uv % 10)); uv /= 10; }
    while (p > 0) buf[out++] = tmp[--p];
    buf[out] = '\0';
    return out;
}

void os_win_text_i64(int64_t x, int64_t y, int64_t v, int64_t rgb, int64_t scale) {
    char buf[24];
    int n = fmt_i64(buf, v);
    win_text_raw(x, y, buf, n, rgb, scale, false);
}

void os_win_set_title(QudsString title) {
    quds_syscall6(16, (int64_t)(uintptr_t)quds_str_cstr(&title), 0, 0, 0, 0, 0);
}

bool os_win_is_open(void) {
    return quds_syscall6(17, 0, 0, 0, 0, 0, 0) != 0;
}

int64_t os_win_poll_key(void)   { return quds_syscall6(14, 0, 0, 0, 0, 0, 0); }
int64_t os_win_poll_click(void) { return quds_syscall6(15, 0, 0, 0, 0, 0, 0); }

int64_t os_vfs_read(QudsString path, uint8_t *buf, int64_t max_len) {
    return quds_syscall6(21, (int64_t)(uintptr_t)quds_str_cstr(&path),
                         (int64_t)(uintptr_t)buf, max_len, 0, 0, 0);
}

int64_t os_vfs_write(QudsString path, uint8_t *buf, int64_t len) {
    return quds_syscall6(20, (int64_t)(uintptr_t)quds_str_cstr(&path),
                         (int64_t)(uintptr_t)buf, len, 0, 0, 0);
}
