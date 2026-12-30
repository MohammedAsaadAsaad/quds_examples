/* QudsOS User-Space Syscall Library (int $0x80) + Notepad Document Buffer
 * Compiled completely independently inside notepad.elf @ 0x00800000.
 * Zero direct references to kernel symbols — ALL OS calls go through int $0x80!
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

/* =========================================================================
 * Notepad Private Multi-Line Text Buffer (Zero-Alloc, in notepad.elf .bss)
 * ========================================================================= */
#define DOC_MAX_LINES 32
#define DOC_MAX_COLS  64

static char g_lines[DOC_MAX_LINES][DOC_MAX_COLS];
static int  g_line_lens[DOC_MAX_LINES];
static int  g_num_lines = 1;
static int  g_cur_line = 0;
static int  g_cur_col = 0;
static char g_io_buf[2048];

void doc_clear(void) {
    for (int i = 0; i < DOC_MAX_LINES; i++) {
        g_lines[i][0] = '\0';
        g_line_lens[i] = 0;
    }
    g_num_lines = 1;
    g_cur_line = 0;
    g_cur_col = 0;
}

int64_t doc_load_file(QudsString path) {
    doc_clear();
    int64_t n = quds_syscall6(21, (int64_t)(uintptr_t)quds_str_cstr(&path),
                              (int64_t)(uintptr_t)g_io_buf, (int64_t)sizeof(g_io_buf), 0, 0, 0);
    if (n < 0) return -1;
    g_num_lines = 1;
    g_cur_line = 0;
    g_cur_col = 0;
    for (int64_t i = 0; i < n; i++) {
        char ch = g_io_buf[i];
        if (ch == '\r') continue;
        if (ch == '\n') {
            if (g_num_lines < DOC_MAX_LINES) {
                g_cur_line++;
                g_num_lines++;
                g_cur_col = 0;
            }
        } else if (ch >= 32 && ch <= 126) {
            if (g_cur_col < DOC_MAX_COLS - 2) {
                g_lines[g_cur_line][g_cur_col++] = ch;
                g_lines[g_cur_line][g_cur_col] = '\0';
                g_line_lens[g_cur_line] = g_cur_col;
            }
        }
    }
    return n;
}

int64_t doc_save_file(QudsString path) {
    int pos = 0;
    for (int l = 0; l < g_num_lines; l++) {
        for (int c = 0; c < g_line_lens[l] && pos < (int)sizeof(g_io_buf) - 2; c++) {
            g_io_buf[pos++] = g_lines[l][c];
        }
        if (l + 1 < g_num_lines && pos < (int)sizeof(g_io_buf) - 2) {
            g_io_buf[pos++] = '\n';
        }
    }
    g_io_buf[pos] = '\0';
    return quds_syscall6(20, (int64_t)(uintptr_t)quds_str_cstr(&path),
                         (int64_t)(uintptr_t)g_io_buf, (int64_t)pos, 0, 0, 0);
}

void doc_insert_key(int64_t key) {
    if (key == 13) {
        /* Enter -> new line */
        if (g_num_lines < DOC_MAX_LINES) {
            for (int l = g_num_lines; l > g_cur_line + 1; l--) {
                g_line_lens[l] = g_line_lens[l - 1];
                for (int c = 0; c <= g_line_lens[l]; c++) g_lines[l][c] = g_lines[l - 1][c];
            }
            g_num_lines++;
            g_cur_line++;
            g_cur_col = 0;
            g_lines[g_cur_line][0] = '\0';
            g_line_lens[g_cur_line] = 0;
        }
    } else if (key == 8) {
        /* Backspace */
        if (g_cur_col > 0) {
            g_cur_col--;
            g_lines[g_cur_line][g_cur_col] = '\0';
            g_line_lens[g_cur_line] = g_cur_col;
        } else if (g_cur_line > 0) {
            for (int l = g_cur_line; l < g_num_lines - 1; l++) {
                g_line_lens[l] = g_line_lens[l + 1];
                for (int c = 0; c <= g_line_lens[l]; c++) g_lines[l][c] = g_lines[l + 1][c];
            }
            g_num_lines--;
            g_cur_line--;
            g_cur_col = g_line_lens[g_cur_line];
        }
    } else if (key == 9) {
        /* Tab -> 2 spaces */
        doc_insert_key(32);
        doc_insert_key(32);
    } else if (key >= 32 && key <= 126) {
        if (g_cur_col < DOC_MAX_COLS - 2) {
            g_lines[g_cur_line][g_cur_col++] = (char)key;
            g_lines[g_cur_line][g_cur_col] = '\0';
            g_line_lens[g_cur_line] = g_cur_col;
        }
    }
}

int64_t doc_line_count(void) { return (int64_t)g_num_lines; }
int64_t doc_cursor_line(void) { return (int64_t)g_cur_line + 1; }
int64_t doc_cursor_col(void)  { return (int64_t)g_cur_col + 1; }
int64_t doc_char_count(void) {
    int64_t tot = 0;
    for (int i = 0; i < g_num_lines; i++) tot += g_line_lens[i];
    return tot;
}

void doc_draw_lines(int64_t x, int64_t y, int64_t w, int64_t h, bool blink_on) {
    int row_h = 18;
    int max_rows = (int)((h - 8) / row_h);
    int start = g_cur_line >= max_rows ? (g_cur_line - max_rows + 1) : 0;

    /* Line number gutter background */
    os_win_rect(x, y, 36, h, 0x12151C);
    os_win_rect(x + 36, y, 1, h, 0x283040);

    for (int r = 0; r < max_rows && (start + r) < g_num_lines; r++) {
        int ln = start + r;
        int ry = (int)y + 6 + r * row_h;
        if (ln == g_cur_line) {
            os_win_rect(x + 37, ry - 2, w - 37, row_h, 0x1D2533);
        }
        /* Line number */
        char nbuf[8];
        int nn = fmt_i64(nbuf, ln + 1);
        win_text_raw(x + (ln + 1 >= 10 ? 10 : 16), ry, nbuf, nn, ln == g_cur_line ? 0x60CDFF : 0x5E6A7D, 0, false);

        /* Line content */
        if (g_line_lens[ln] > 0) {
            win_text_raw(x + 46, ry, g_lines[ln], g_line_lens[ln], 0xEFF3FA, 0, false);
        }

        /* Blinking text cursor at end of active line */
        if (ln == g_cur_line && blink_on) {
            /* Approximate cursor x using ~6.6px avg glyph advance for 11px proportional font, or draw cleanly at tail */
            char tmp[DOC_MAX_COLS + 2];
            int len = g_line_lens[ln];
            for (int c = 0; c < len; c++) tmp[c] = g_lines[ln][c];
            tmp[len] = '|';
            tmp[len + 1] = '\0';
            win_text_raw(x + 46, ry, tmp, len + 1, 0x60CDFF, 0, true);
            if (len > 0) {
                win_text_raw(x + 46, ry, g_lines[ln], len, 0xEFF3FA, 0, false);
            }
        }
    }
}
