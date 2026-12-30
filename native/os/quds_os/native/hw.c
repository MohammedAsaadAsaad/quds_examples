/* QudsOS x86_64 Bare-Metal Hardware Abstraction Layer, Preemptive Scheduler & Drivers
 * 100% freestanding C11 — ZERO libc, ZERO host OS dependencies!
 */

#include "hw.h"
#include "ata_fat32.h"
#include "tm_font.h"

/* Assembly entry points from boot.S */
extern void irq0_stub(void);
extern void irq1_stub(void);
extern void irq12_stub(void);
extern void irq_master_spurious(void);
extern void irq_slave_spurious(void);
extern void exc_default_stub(void);
extern void syscall80_stub(void);
extern void hw_load_idt_asm(void *idtr);
extern void hw_sti_asm(void);
extern void hw_cli_asm(void);
extern void hw_hlt_asm(void);

/* Quds @export worker entry functions defined in src/workers.quds */
extern void quds_worker_primes(void);
extern void quds_worker_heartbeat(void);
extern void quds_worker_monitor(void);
extern void quds_worker_idle(void);
extern void quds_worker_extra(void);

/* Linker symbols */
extern char _kernel_start[];
extern char _kernel_end[];

/* =========================================================================
 * Port I/O & Minimal Freestanding Helpers
 * ========================================================================= */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_wait(void) {
    outb(0x80, 0);
}

static size_t kstrlen(const char *s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

static void kstrcpy_n(char *dst, const char *src, size_t max_len) {
    if (!dst || max_len == 0) return;
    size_t i = 0;
    if (src) {
        while (src[i] && i + 1 < max_len) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static bool kstreq(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return false;
        i++;
    }
    return a[i] == b[i];
}

static bool kstartswith(const char *s, const char *pre) {
    size_t i = 0;
    while (pre[i]) {
        if (s[i] != pre[i]) return false;
        i++;
    }
    return true;
}

static int kfmt_i64(char *buf, int64_t v) {
    char tmp[32];
    int p = 0, out = 0;
    if (v < 0) {
        buf[out++] = '-';
        v = -v;
    }
    if (v == 0) {
        buf[out++] = '0';
        buf[out] = '\0';
        return out;
    }
    uint64_t uv = (uint64_t)v;
    while (uv > 0 && p < 30) {
        tmp[p++] = (char)('0' + (uv % 10));
        uv /= 10;
    }
    while (p > 0) buf[out++] = tmp[--p];
    buf[out] = '\0';
    return out;
}

static int kfmt_hex(char *buf, uint64_t v) {
    static const char hex[] = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    int p = 2;
    bool started = false;
    for (int shift = 60; shift >= 0; shift -= 4) {
        uint8_t nib = (uint8_t)((v >> shift) & 0xF);
        if (nib != 0 || started || shift == 0) {
            started = true;
            buf[p++] = hex[nib];
        }
    }
    buf[p] = '\0';
    return p;
}

/* =========================================================================
 * COM1 Serial Output (0x3F8)
 * ========================================================================= */
static void serial_init(void) {
    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x80);
    outb(0x3F8 + 0, 0x03);
    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x03);
    outb(0x3F8 + 2, 0xC7);
    outb(0x3F8 + 4, 0x0B);
}

static void serial_putc(char c) {
    for (int spin = 0; spin < 10000; spin++) {
        if (inb(0x3F8 + 5) & 0x20) break;
    }
    outb(0x3F8, (uint8_t)c);
}

static void serial_puts(const char *s) {
    if (!s) return;
    while (*s) serial_putc(*s++);
}

void hw_serial_str(QudsString s) {
    const char *p = quds_str_data(&s);
    int64_t n = quds_str_len(s);
    for (int64_t i = 0; i < n; i++) serial_putc(p[i]);
}

void hw_serial_i64(int64_t v) {
    char buf[32];
    kfmt_i64(buf, v);
    serial_puts(buf);
}

void hw_serial_nl(void) {
    serial_putc('\r');
    serial_putc('\n');
}

/* =========================================================================
 * Hardware State: Framebuffer, Memory Map, PMM, CPUID, Input
 * ========================================================================= */
#define FB_MAX_W 1024
#define FB_MAX_H 768

static uint32_t g_backbuf[FB_MAX_W * FB_MAX_H];
static volatile uint8_t *g_fb_mmio = NULL;
static uint64_t g_fb_phys = 0;
static uint32_t g_fb_pitch = 0;
static int32_t  g_fb_w = 1024;
static int32_t  g_fb_h = 768;
static uint8_t  g_fb_bpp = 32;

static int32_t g_clip_x0 = 0, g_clip_y0 = 0, g_clip_x1 = 1024, g_clip_y1 = 768;

static char g_cpu_brand[64] = "x86_64 Processor";
static char g_boot_name[48] = "Multiboot2";

static int64_t g_ram_total_mb = 256;
static int64_t g_ram_usable_mb = 250;

/* Simple 4KB Frame Physical Memory Manager (tracks up to 512MB = 131072 frames) */
#define PMM_MAX_FRAMES 131072
static uint8_t g_pmm_bitmap[PMM_MAX_FRAMES / 8];
static int64_t g_pmm_total = 0;
static int64_t g_pmm_used = 0;

static void pmm_mark_used(int64_t frame) {
    if (frame < 0 || frame >= PMM_MAX_FRAMES) return;
    uint8_t mask = (uint8_t)(1u << (frame & 7));
    if (!(g_pmm_bitmap[frame >> 3] & mask)) {
        g_pmm_bitmap[frame >> 3] |= mask;
        g_pmm_used++;
    }
}

static void pmm_mark_free(int64_t frame) {
    if (frame < 0 || frame >= PMM_MAX_FRAMES) return;
    uint8_t mask = (uint8_t)(1u << (frame & 7));
    if (g_pmm_bitmap[frame >> 3] & mask) {
        g_pmm_bitmap[frame >> 3] &= (uint8_t)(~mask);
        if (g_pmm_used > 0) g_pmm_used--;
    }
}

/* =========================================================================
 * CPUID Brand String
 * ========================================================================= */
static void cpuid_call(uint32_t leaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile ("cpuid"
                      : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                      : "a"(leaf), "c"(0));
}

static void detect_cpu_brand(void) {
    uint32_t a, b, c, d;
    cpuid_call(0x80000000u, &a, &b, &c, &d);
    if (a >= 0x80000004u) {
        uint32_t regs[12];
        cpuid_call(0x80000002u, &regs[0], &regs[1], &regs[2], &regs[3]);
        cpuid_call(0x80000003u, &regs[4], &regs[5], &regs[6], &regs[7]);
        cpuid_call(0x80000004u, &regs[8], &regs[9], &regs[10], &regs[11]);
        const char *raw = (const char *)regs;
        int src = 0;
        while (src < 48 && raw[src] == ' ') src++;
        int dst = 0;
        while (src < 48 && dst < 60 && raw[src]) {
            g_cpu_brand[dst++] = raw[src++];
        }
        g_cpu_brand[dst] = '\0';
    }
}

/* =========================================================================
 * Multiboot2 Boot Info Parsing
 * ========================================================================= */
typedef struct __attribute__((packed)) Mb2Tag {
    uint32_t type;
    uint32_t size;
} Mb2Tag;

typedef struct __attribute__((packed)) Mb2Framebuffer {
    uint32_t type;
    uint32_t size;
    uint64_t addr;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t  bpp;
    uint8_t  fb_type;
    uint16_t reserved;
} Mb2Framebuffer;

typedef struct __attribute__((packed)) Mb2MmapEntry {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type; /* 1 = available RAM */
    uint32_t reserved;
} Mb2MmapEntry;

typedef struct __attribute__((packed)) Mb2MmapTag {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} Mb2MmapTag;

typedef struct __attribute__((packed)) Mb2ModuleTag {
    uint32_t type;
    uint32_t size;
    uint32_t mod_start;
    uint32_t mod_end;
} Mb2ModuleTag;

#define MAX_APP_MODS 8
typedef struct AppModule {
    char     name[48];
    uint64_t start_addr;
    uint64_t size_bytes;
} AppModule;

static AppModule g_app_mods[MAX_APP_MODS];
static int64_t   g_app_mod_count = 0;

static void parse_multiboot2(uint64_t magic, uint64_t addr) {
    /* Initially mark all PMM frames as used until mmap reveals available regions */
    for (size_t i = 0; i < sizeof(g_pmm_bitmap); i++) g_pmm_bitmap[i] = 0xFF;
    g_pmm_total = 0;
    g_pmm_used = 0;
    g_app_mod_count = 0;

    if (magic != 0x36D76289ULL || addr == 0) {
        serial_puts("[QudsOS] Warning: non-Multiboot2 entry\r\n");
        return;
    }

    uint32_t total_size = *(const uint32_t *)(uintptr_t)addr;
    uint64_t cur = addr + 8;
    uint64_t end = addr + total_size;
    uint64_t total_bytes = 0;
    uint64_t usable_bytes = 0;

    while (cur < end) {
        const Mb2Tag *tag = (const Mb2Tag *)(uintptr_t)cur;
        if (tag->type == 0 || tag->size < 8) break;

        if (tag->type == 2) {
            /* Bootloader name */
            const char *name = (const char *)(uintptr_t)(cur + 8);
            kstrcpy_n(g_boot_name, name, sizeof(g_boot_name));
        } else if (tag->type == 3) {
            /* Multiboot2 external executable module (/apps/notepad.elf etc.) */
            const Mb2ModuleTag *mod = (const Mb2ModuleTag *)(uintptr_t)cur;
            if (g_app_mod_count < MAX_APP_MODS && mod->mod_end > mod->mod_start) {
                AppModule *am = &g_app_mods[g_app_mod_count++];
                const char *cname = (const char *)(uintptr_t)(cur + sizeof(Mb2ModuleTag));
                if (cname[0] != '\0') kstrcpy_n(am->name, cname, sizeof(am->name));
                else kstrcpy_n(am->name, "app.elf", sizeof(am->name));
                am->start_addr = (uint64_t)mod->mod_start;
                am->size_bytes = (uint64_t)(mod->mod_end - mod->mod_start);
            }
        } else if (tag->type == 8) {
            /* Framebuffer info */
            const Mb2Framebuffer *fb = (const Mb2Framebuffer *)(uintptr_t)cur;
            g_fb_phys = fb->addr;
            g_fb_mmio = (volatile uint8_t *)(uintptr_t)fb->addr;
            g_fb_pitch = fb->pitch;
            g_fb_w = (int32_t)(fb->width > FB_MAX_W ? FB_MAX_W : fb->width);
            g_fb_h = (int32_t)(fb->height > FB_MAX_H ? FB_MAX_H : fb->height);
            g_fb_bpp = fb->bpp;
            g_clip_x1 = g_fb_w;
            g_clip_y1 = g_fb_h;
        } else if (tag->type == 6) {
            /* Memory map */
            const Mb2MmapTag *mt = (const Mb2MmapTag *)(uintptr_t)cur;
            uint64_t ep = cur + sizeof(Mb2MmapTag);
            uint64_t eend = cur + mt->size;
            while (ep + sizeof(Mb2MmapEntry) <= eend) {
                const Mb2MmapEntry *me = (const Mb2MmapEntry *)(uintptr_t)ep;
                if (me->type == 1) {
                    usable_bytes += me->length;
                    int64_t f0 = (int64_t)((me->base_addr + 4095ULL) >> 12);
                    int64_t f1 = (int64_t)((me->base_addr + me->length) >> 12);
                    if (f1 > PMM_MAX_FRAMES) f1 = PMM_MAX_FRAMES;
                    if (f1 > g_pmm_total) g_pmm_total = f1;
                    for (int64_t f = f0; f < f1; f++) {
                        g_pmm_bitmap[f >> 3] &= (uint8_t)(~(1u << (f & 7)));
                    }
                }
                if (me->base_addr + me->length > total_bytes && me->base_addr < 0x100000000ULL) {
                    total_bytes = me->base_addr + me->length;
                }
                ep += mt->entry_size;
            }
        }

        uint64_t step = (tag->size + 7ULL) & ~7ULL;
        cur += step;
    }

    if (usable_bytes > 0) {
        g_ram_usable_mb = (int64_t)(usable_bytes / (1024ULL * 1024ULL));
        g_ram_total_mb = (int64_t)((usable_bytes + 4ULL * 1024ULL * 1024ULL) / (1024ULL * 1024ULL));
    }

    /* Recount used frames and reserve low 1MB + kernel image + modules + app slot 0x800000..0x900000 */
    g_pmm_used = 0;
    for (int64_t f = 0; f < g_pmm_total; f++) {
        if (g_pmm_bitmap[f >> 3] & (uint8_t)(1u << (f & 7))) g_pmm_used++;
    }
    int64_t k_end_frame = (int64_t)(((uintptr_t)_kernel_end + 4095ULL) >> 12);
    for (int64_t f = 0; f < k_end_frame && f < g_pmm_total; f++) {
        pmm_mark_used(f);
    }
    for (int64_t m = 0; m < g_app_mod_count; m++) {
        int64_t f0 = (int64_t)(g_app_mods[m].start_addr >> 12);
        int64_t f1 = (int64_t)((g_app_mods[m].start_addr + g_app_mods[m].size_bytes + 4095ULL) >> 12);
        for (int64_t f = f0; f < f1 && f < g_pmm_total; f++) pmm_mark_used(f);
    }
    for (int64_t f = (0x800000 >> 12); f < (0x900000 >> 12) && f < g_pmm_total; f++) {
        pmm_mark_used(f);
    }
    (void)pmm_mark_free;
}

/* =========================================================================
 * x86_64 IDT, 8259 PIC Remap & 100 Hz PIT Timer
 * ========================================================================= */
typedef struct __attribute__((packed)) IdtEntry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} IdtEntry;

typedef struct __attribute__((packed)) IdtPtr {
    uint16_t limit;
    uint64_t base;
} IdtPtr;

static IdtEntry g_idt[256];

static void idt_set_gate(int vec, void (*handler)(void)) {
    uint64_t addr = (uint64_t)(uintptr_t)handler;
    g_idt[vec].offset_low  = (uint16_t)(addr & 0xFFFF);
    g_idt[vec].selector    = 0x08;
    g_idt[vec].ist         = 0;
    g_idt[vec].type_attr   = 0x8E; /* Present | Ring0 | 64-bit Interrupt Gate */
    g_idt[vec].offset_mid  = (uint16_t)((addr >> 16) & 0xFFFF);
    g_idt[vec].offset_high = (uint32_t)((addr >> 32) & 0xFFFFFFFF);
    g_idt[vec].zero        = 0;
}

static void pic_remap(void) {
    outb(0x20, 0x11); io_wait();
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait(); /* Master offset = 32 */
    outb(0xA1, 0x28); io_wait(); /* Slave offset = 40 */
    outb(0x21, 0x04); io_wait();
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();
    outb(0xA1, 0x01); io_wait();

    /* Unmask IRQ0 (timer), IRQ1 (keyboard), IRQ2 (cascade) on master; IRQ12 (mouse) on slave */
    outb(0x21, 0xF8); /* 1111 1000 */
    outb(0xA1, 0xEF); /* 1110 1111 (bit 4 = IRQ12) */
}

static void pit_init_100hz(void) {
    uint16_t div = 11932; /* 1193182 / 100 = ~100 Hz (10ms preemption quantum) */
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(div & 0xFF));
    outb(0x40, (uint8_t)((div >> 8) & 0xFF));
}

void hw_irq_spurious_master(void) { outb(0x20, 0x20); }
void hw_irq_spurious_slave(void)  { outb(0xA0, 0x20); outb(0x20, 0x20); }

void hw_exception_panic(uint64_t rsp) {
    serial_puts("\r\n[QudsOS] CPU EXCEPTION PANIC rsp=");
    char buf[32];
    kfmt_hex(buf, rsp);
    serial_puts(buf);
    serial_puts("\r\n");
    for (;;) hw_hlt_asm();
}

/* =========================================================================
 * PS/2 Hardware Keyboard (IRQ1) & Mouse (IRQ12)
 * ========================================================================= */
#define KBD_Q_SIZE 64
static volatile int64_t g_kbd_q[KBD_Q_SIZE];
static volatile int     g_kbd_head = 0;
static volatile int     g_kbd_tail = 0;
static volatile bool    g_shift_down = false;
static volatile bool    g_ctrl_down  = false;

static const char g_scancode_lo[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=',  8,  9,
   'q','w','e','r','t','y','u','i','o','p','[',']', 13,  0, 'a','s',
   'd','f','g','h','j','k','l',';','\'','`', 0,'\\','z','x','c','v',
   'b','n','m',',','.','/', 0, '*', 0, ' ', 0
};

static const char g_scancode_hi[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+',  8,  9,
   'Q','W','E','R','T','Y','U','I','O','P','{','}', 13,  0, 'A','S',
   'D','F','G','H','J','K','L',':','"','~',  0, '|','Z','X','C','V',
   'B','N','M','<','>','?', 0, '*', 0, ' ', 0
};

void hw_irq1_keyboard(void) {
    uint8_t sc = inb(0x60);
    if (sc == 0x2A || sc == 0x36) {
        g_shift_down = true;
    } else if (sc == 0xAA || sc == 0xB6) {
        g_shift_down = false;
    } else if (sc == 0x1D) {
        g_ctrl_down = true;
    } else if (sc == 0x9D) {
        g_ctrl_down = false;
    } else if ((sc & 0x80) == 0 && sc < 128) {
        char ch = g_shift_down ? g_scancode_hi[sc] : g_scancode_lo[sc];
        if (g_ctrl_down && ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 1); /* Ctrl+S = 19 */
        }
        if (ch != 0) {
            int next = (g_kbd_tail + 1) % KBD_Q_SIZE;
            if (next != g_kbd_head) {
                g_kbd_q[g_kbd_tail] = (int64_t)(unsigned char)ch;
                g_kbd_tail = next;
            }
        }
    }
    outb(0x20, 0x20);
}

int64_t hw_poll_key(void) {
    if (g_kbd_head == g_kbd_tail) return 0;
    int64_t k = g_kbd_q[g_kbd_head];
    g_kbd_head = (g_kbd_head + 1) % KBD_Q_SIZE;
    return k;
}

/* PS/2 Mouse */
static volatile int32_t g_mouse_x = 512;
static volatile int32_t g_mouse_y = 384;
static volatile bool    g_mouse_left = false;
static bool             g_prev_mouse_left = false;
static bool             g_mouse_clicked = false;
static uint8_t          g_mouse_cycle = 0;
static int8_t           g_mouse_pkt[3];

static void ps2_wait_write(void) {
    for (int i = 0; i < 100000; i++) if ((inb(0x64) & 2) == 0) return;
}
static void ps2_wait_read(void) {
    for (int i = 0; i < 100000; i++) if (inb(0x64) & 1) return;
}
static void ps2_mouse_write(uint8_t val) {
    ps2_wait_write(); outb(0x64, 0xD4);
    ps2_wait_write(); outb(0x60, val);
}
static void ps2_mouse_init(void) {
    ps2_wait_write(); outb(0x64, 0xA8); /* enable auxiliary device */
    ps2_wait_write(); outb(0x64, 0x20);
    ps2_wait_read();  uint8_t status = (uint8_t)(inb(0x60) | 2);
    ps2_wait_write(); outb(0x64, 0x60);
    ps2_wait_write(); outb(0x60, status);
    ps2_mouse_write(0xF6); ps2_wait_read(); (void)inb(0x60);
    ps2_mouse_write(0xF4); ps2_wait_read(); (void)inb(0x60);
}

void hw_irq12_mouse(void) {
    uint8_t b = inb(0x60);
    if (g_mouse_cycle == 0 && (b & 0x08) == 0) {
        outb(0xA0, 0x20);
        outb(0x20, 0x20);
        return;
    }
    g_mouse_pkt[g_mouse_cycle++] = (int8_t)b;
    if (g_mouse_cycle == 3) {
        g_mouse_cycle = 0;
        uint8_t flags = (uint8_t)g_mouse_pkt[0];
        if ((flags & 0xC0) == 0) {
            int32_t nx = g_mouse_x + (int32_t)g_mouse_pkt[1];
            int32_t ny = g_mouse_y - (int32_t)g_mouse_pkt[2];
            if (nx < 0) nx = 0;
            if (ny < 0) ny = 0;
            if (nx >= g_fb_w) nx = g_fb_w - 1;
            if (ny >= g_fb_h) ny = g_fb_h - 1;
            g_mouse_x = nx;
            g_mouse_y = ny;
            g_mouse_left = (flags & 0x01) != 0;
        }
    }
    outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void hw_input_frame_update(void) {
    bool cur = g_mouse_left;
    g_mouse_clicked = (!g_prev_mouse_left && cur);
    g_prev_mouse_left = cur;
}

int64_t hw_mouse_x(void) { return (int64_t)g_mouse_x; }
int64_t hw_mouse_y(void) { return (int64_t)g_mouse_y; }
bool    hw_mouse_left(void) { return g_mouse_left; }
bool    hw_mouse_clicked(void) { return g_mouse_clicked; }

/* =========================================================================
 * Preemptive Round-Robin x86_64 Task Scheduler (100 Hz Hardware Preemption)
 * ========================================================================= */
#define MAX_TASKS   12
#define TASK_STACK_BYTES 16384

typedef struct TaskCB {
    int64_t  tid;
    char     name[24];
    int64_t  state;          /* 0=Dead, 1=Ready, 2=Running */
    uint64_t rsp;
    int64_t  ticks_total;
    int64_t  ticks_window;
    int64_t  cpu_tenths;     /* 0..1000 over last 100-tick window */
    int64_t  priority;
} TaskCB;

static TaskCB  g_tasks[MAX_TASKS];
static uint8_t g_task_stacks[MAX_TASKS][TASK_STACK_BYTES] __attribute__((aligned(16)));
static int64_t g_task_count = 0;
static int64_t g_cur_task = 0;
static int64_t g_next_tid = 1;
static volatile int64_t g_total_ticks = 0;
static volatile int64_t g_ctx_switches = 0;
static volatile bool    g_sched_ready = false;

void hw_sched_init(void) {
    g_task_count = 1;
    g_cur_task = 0;
    g_next_tid = 1;
    g_tasks[0].tid = g_next_tid++;
    kstrcpy_n(g_tasks[0].name, "compositor", sizeof(g_tasks[0].name));
    g_tasks[0].state = 2; /* Running */
    g_tasks[0].rsp = 0;
    g_tasks[0].ticks_total = 0;
    g_tasks[0].ticks_window = 0;
    g_tasks[0].cpu_tenths = 250;
    g_tasks[0].priority = 10;
    g_sched_ready = true;
}

static int64_t sched_spawn_internal(const char *name, void (*entry)(void), int64_t priority) {
    hw_cli_asm();
    int slot = -1;
    for (int i = 1; i < MAX_TASKS; i++) {
        if (i >= g_task_count || g_tasks[i].state == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        hw_sti_asm();
        return -1;
    }
    if (slot >= g_task_count) g_task_count = slot + 1;

    /* Craft an initial hardware interrupt + PUSH_ALL_GPRS frame at top of this task's 16KB stack */
    uint64_t stack_top = (uint64_t)(uintptr_t)&g_task_stacks[slot][TASK_STACK_BYTES];
    stack_top &= ~15ULL;
    uint64_t *sp = (uint64_t *)(uintptr_t)stack_top;

    /* Hardware iretq frame (5 qwords): SS, RSP, RFLAGS (IF=1), CS, RIP */
    *(--sp) = 0x10;                        /* SS */
    *(--sp) = stack_top;                   /* RSP */
    *(--sp) = 0x202;                       /* RFLAGS: IF=1, reserved bit 1=1 */
    *(--sp) = 0x08;                        /* CS */
    *(--sp) = (uint64_t)(uintptr_t)entry;  /* RIP */

    /* 15 zeroed GPRs matching PUSH_ALL_GPRS / POP_ALL_GPRS order */
    for (int r = 0; r < 15; r++) *(--sp) = 0;

    TaskCB *t = &g_tasks[slot];
    t->tid = g_next_tid++;
    kstrcpy_n(t->name, name, sizeof(t->name));
    t->state = 1; /* Ready */
    t->rsp = (uint64_t)(uintptr_t)sp;
    t->ticks_total = 0;
    t->ticks_window = 0;
    t->cpu_tenths = 0;
    t->priority = priority;

    int64_t tid = t->tid;
    if (g_sched_ready) hw_sti_asm();
    return tid;
}

int64_t hw_sched_spawn_worker(int64_t kind, int64_t priority) {
    if (kind == 1) return sched_spawn_internal("quds_primes", quds_worker_primes, priority);
    if (kind == 2) return sched_spawn_internal("quds_wave", quds_worker_heartbeat, priority);
    if (kind == 3) return sched_spawn_internal("quds_monitor", quds_worker_monitor, priority);
    if (kind == 4) return sched_spawn_internal("quds_idle", quds_worker_idle, priority);
    return sched_spawn_internal("quds_worker", quds_worker_extra, priority);
}

bool hw_sched_kill(int64_t tid) {
    if (tid <= 1) return false; /* protect compositor (TID 1) */
    hw_cli_asm();
    bool ok = false;
    for (int i = 1; i < g_task_count; i++) {
        if (g_tasks[i].state != 0 && g_tasks[i].tid == tid) {
            g_tasks[i].state = 0;
            g_tasks[i].cpu_tenths = 0;
            ok = true;
            break;
        }
    }
    hw_sti_asm();
    return ok;
}

void hw_sched_yield_hlt(void) { hw_hlt_asm(); }

/* Called directly by irq0_stub (boot.S) on every 100 Hz PIT hardware timer interrupt! */
uint64_t sched_on_timer_tick(uint64_t current_rsp) {
    g_total_ticks++;
    outb(0x20, 0x20); /* Send PIC Master EOI */

    if (!g_sched_ready || g_task_count <= 1) return current_rsp;

    /* Save interrupted task's RSP and charge 1 tick */
    g_tasks[g_cur_task].rsp = current_rsp;
    g_tasks[g_cur_task].ticks_total++;
    g_tasks[g_cur_task].ticks_window++;
    if (g_tasks[g_cur_task].state == 2) g_tasks[g_cur_task].state = 1;

    /* Every 100 ticks (1 second), compute per-task CPU % (in tenths, 0..1000) */
    if ((g_total_ticks % 100) == 0) {
        for (int i = 0; i < g_task_count; i++) {
            g_tasks[i].cpu_tenths = g_tasks[i].ticks_window * 10;
            g_tasks[i].ticks_window = 0;
        }
    }

    /* Round-Robin selection of next live task */
    int64_t next = g_cur_task;
    for (int step = 1; step <= g_task_count; step++) {
        int64_t cand = (g_cur_task + step) % g_task_count;
        if (g_tasks[cand].state == 1) {
            next = cand;
            break;
        }
    }

    if (next != g_cur_task) {
        g_cur_task = next;
        g_ctx_switches++;
    }
    g_tasks[g_cur_task].state = 2; /* Running */
    return g_tasks[g_cur_task].rsp;
}

int64_t hw_sched_ticks(void)    { return g_total_ticks; }
int64_t hw_sched_switches(void) { return g_ctx_switches; }
int64_t hw_sched_task_count(void) { return g_task_count; }
int64_t hw_sched_active_count(void) {
    int64_t c = 0;
    for (int i = 0; i < g_task_count; i++) if (g_tasks[i].state != 0) c++;
    return c;
}
int64_t hw_sched_task_tid(int64_t i)   { return (i >= 0 && i < g_task_count) ? g_tasks[i].tid : 0; }
int64_t hw_sched_task_state(int64_t i) { return (i >= 0 && i < g_task_count) ? g_tasks[i].state : 0; }
int64_t hw_sched_task_ticks(int64_t i) { return (i >= 0 && i < g_task_count) ? g_tasks[i].ticks_total : 0; }
int64_t hw_sched_task_cpu_tenths(int64_t i) { return (i >= 0 && i < g_task_count) ? g_tasks[i].cpu_tenths : 0; }
int64_t hw_sched_task_prio(int64_t i)  { return (i >= 0 && i < g_task_count) ? g_tasks[i].priority : 0; }
int64_t hw_sched_task_stack_kb(int64_t i) { (void)i; return TASK_STACK_BYTES / 1024; }

/* =========================================================================
 * Shared Lock-Free Worker Telemetry Channels
 * ========================================================================= */
static volatile int64_t g_prime_count = 0;
static volatile int64_t g_last_prime = 2;
static volatile int64_t g_wave[64];
static volatile int64_t g_monitor_cycles = 0;
static volatile int64_t g_extra_work = 0;

void    hw_set_prime_stats(int64_t count, int64_t last_prime) { g_prime_count = count; g_last_prime = last_prime; }
int64_t hw_prime_count(void) { return g_prime_count; }
int64_t hw_last_prime(void)  { return g_last_prime; }
void    hw_wave_set(int64_t idx, int64_t val) { if (idx >= 0 && idx < 64) g_wave[idx] = val; }
int64_t hw_wave_get(int64_t idx) { return (idx >= 0 && idx < 64) ? g_wave[idx] : 0; }
void    hw_monitor_tick(int64_t cycles, int64_t checksum) { (void)checksum; g_monitor_cycles = cycles; }
int64_t hw_monitor_cycles(void) { return g_monitor_cycles; }
int64_t hw_extra_work_inc(void) { g_extra_work++; return g_extra_work; }
int64_t hw_extra_work_count(void) { return g_extra_work; }

/* =========================================================================
 * Platform Initialization
 * ========================================================================= */
void hw_init_platform(uint64_t mb2_magic, uint64_t mb2_info_addr) {
    serial_init();
    serial_puts("\r\n==================================================\r\n");
    serial_puts("  QudsOS 0.1 (x86_64 Freestanding Native Quds)\r\n");
    serial_puts("==================================================\r\n");

    detect_cpu_brand();
    parse_multiboot2(mb2_magic, mb2_info_addr);

    serial_puts("[BOOT] CPU: "); serial_puts(g_cpu_brand); serial_puts("\r\n");
    serial_puts("[BOOT] Loader: "); serial_puts(g_boot_name); serial_puts("\r\n");
    serial_puts("[BOOT] Framebuffer: ");
    hw_serial_i64(g_fb_w); serial_puts("x"); hw_serial_i64(g_fb_h);
    serial_puts("x"); hw_serial_i64(g_fb_bpp);
    serial_puts(" @ ");
    char hbuf[32]; kfmt_hex(hbuf, g_fb_phys); serial_puts(hbuf);
    serial_puts("\r\n");
    serial_puts("[BOOT] Usable RAM: "); hw_serial_i64(g_ram_usable_mb); serial_puts(" MB\r\n");
    for (int64_t m = 0; m < g_app_mod_count; m++) {
        serial_puts("[FS] External app binary: /apps/");
        serial_puts(g_app_mods[m].name);
        serial_puts(" (");
        hw_serial_i64((int64_t)g_app_mods[m].size_bytes);
        serial_puts(" bytes)\r\n");
    }

    /* Populate IDT */
    for (int i = 0; i < 32; i++) idt_set_gate(i, exc_default_stub);
    for (int i = 32; i < 40; i++) idt_set_gate(i, irq_master_spurious);
    for (int i = 40; i < 48; i++) idt_set_gate(i, irq_slave_spurious);
    for (int i = 48; i < 256; i++) idt_set_gate(i, exc_default_stub);

    idt_set_gate(32, irq0_stub);       /* PIT Timer Preemption */
    idt_set_gate(33, irq1_stub);       /* PS/2 Keyboard */
    idt_set_gate(44, irq12_stub);      /* PS/2 Mouse */
    idt_set_gate(0x80, syscall80_stub); /* External App Syscall Gate (int 0x80) */

    IdtPtr idtr;
    idtr.limit = (uint16_t)(sizeof(g_idt) - 1);
    idtr.base  = (uint64_t)(uintptr_t)g_idt;
    hw_load_idt_asm(&idtr);

    pic_remap();
    pit_init_100hz();
    ps2_mouse_init();
    if (ata_fat32_init()) {
        serial_puts("[ATA/FAT32] Mounted '");
        serial_puts(fat32_volume_label());
        serial_puts("' (");
        hw_serial_i64(ata_disk_size_mb());
        serial_puts(" MB, ");
        serial_puts(ata_disk_model());
        serial_puts(")\r\n");
    } else {
        serial_puts("[VFS] No FAT32 ATA disk detected; using RamFS fallback\r\n");
    }
    hw_sched_init();
    hw_shell_init();
}

void hw_enable_interrupts(void)  { hw_sti_asm(); }
void hw_disable_interrupts(void) { hw_cli_asm(); }
void hw_halt_once(void)          { hw_hlt_asm(); }
void hw_reboot(void) {
    hw_cli_asm();
    outb(0x64, 0xFE);
    for (;;) hw_hlt_asm();
}

int64_t hw_fb_width(void)  { return g_fb_w; }
int64_t hw_fb_height(void) { return g_fb_h; }
int64_t hw_fb_bpp(void)    { return g_fb_bpp; }
int64_t hw_fb_phys_addr(void) { return (int64_t)g_fb_phys; }
int64_t hw_ram_total_mb(void) { return g_ram_total_mb; }
int64_t hw_ram_usable_mb(void) { return g_ram_usable_mb; }
int64_t hw_pmm_total_frames(void) { return g_pmm_total; }
int64_t hw_pmm_used_frames(void)  { return g_pmm_used; }
int64_t hw_pmm_free_frames(void)  { return g_pmm_total > g_pmm_used ? (g_pmm_total - g_pmm_used) : 0; }
int64_t hw_kernel_start_addr(void) { return (int64_t)(uintptr_t)_kernel_start; }
int64_t hw_kernel_end_addr(void)   { return (int64_t)(uintptr_t)_kernel_end; }
int64_t hw_kernel_size_kb(void) {
    return (int64_t)(((uintptr_t)_kernel_end - (uintptr_t)_kernel_start + 1023ULL) / 1024ULL);
}

/* =========================================================================
 * Double-Buffered Linear Framebuffer 2D Primitives & Anti-Aliased Typography
 * ========================================================================= */
static inline uint32_t blend_px(uint32_t dst, uint32_t src, uint32_t a) {
    if (a == 0) return dst;
    if (a >= 255) return src;
    uint32_t ia = 255 - a;
    uint32_t r = (((src >> 16) & 0xFF) * a + ((dst >> 16) & 0xFF) * ia) >> 8;
    uint32_t g = (((src >> 8)  & 0xFF) * a + ((dst >> 8)  & 0xFF) * ia) >> 8;
    uint32_t b = ((src         & 0xFF) * a + (dst         & 0xFF) * ia) >> 8;
    return (r << 16) | (g << 8) | b;
}

static inline void put_px(int x, int y, uint32_t c) {
    if (x >= g_clip_x0 && x < g_clip_x1 && y >= g_clip_y0 && y < g_clip_y1) {
        g_backbuf[(size_t)y * (size_t)g_fb_w + (size_t)x] = c;
    }
}

static inline void put_px_a(int x, int y, uint32_t c, uint32_t a) {
    if (x >= g_clip_x0 && x < g_clip_x1 && y >= g_clip_y0 && y < g_clip_y1) {
        size_t idx = (size_t)y * (size_t)g_fb_w + (size_t)x;
        g_backbuf[idx] = blend_px(g_backbuf[idx], c, a);
    }
}

static int isqrt_i32(int v) {
    if (v <= 0) return 0;
    int r = 0, bit = 1 << 14;
    while (bit > v) bit >>= 2;
    while (bit != 0) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}

void hw_fb_clip_set(int64_t x, int64_t y, int64_t w, int64_t h) {
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > g_fb_w) x1 = g_fb_w;
    if (y1 > g_fb_h) y1 = g_fb_h;
    g_clip_x0 = x0; g_clip_y0 = y0; g_clip_x1 = x1; g_clip_y1 = y1;
}

void hw_fb_clip_reset(void) {
    g_clip_x0 = 0; g_clip_y0 = 0; g_clip_x1 = g_fb_w; g_clip_y1 = g_fb_h;
}

void hw_fb_clear(int64_t rgb) {
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    uint64_t c2 = ((uint64_t)c << 32) | (uint64_t)c;
    size_t n64 = ((size_t)g_fb_w * (size_t)g_fb_h) / 2;
    uint64_t *dst = (uint64_t *)(void *)g_backbuf;
    for (size_t i = 0; i < n64; i++) dst[i] = c2;
}

void hw_fb_present(void) {
    if (!g_fb_mmio || g_fb_bpp != 32) return;
    int w64 = g_fb_w / 2;
    for (int y = 0; y < g_fb_h; y++) {
        const uint64_t *src = (const uint64_t *)(const void *)&g_backbuf[(size_t)y * (size_t)g_fb_w];
        volatile uint64_t *dst = (volatile uint64_t *)(volatile void *)(g_fb_mmio + (size_t)y * (size_t)g_fb_pitch);
        for (int x = 0; x < w64; x++) dst[x] = src[x];
    }
}

void hw_fb_rect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb) {
    if (w <= 0 || h <= 0) return;
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < g_clip_x0) x0 = g_clip_x0;
    if (y0 < g_clip_y0) y0 = g_clip_y0;
    if (x1 > g_clip_x1) x1 = g_clip_x1;
    if (y1 > g_clip_y1) y1 = g_clip_y1;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &g_backbuf[(size_t)yy * (size_t)g_fb_w];
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

void hw_fb_rect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t rgb, int64_t alpha) {
    if (w <= 0 || h <= 0 || alpha <= 0) return;
    if (alpha >= 255) { hw_fb_rect(x, y, w, h, rgb); return; }
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
    if (x0 < g_clip_x0) x0 = g_clip_x0;
    if (y0 < g_clip_y0) y0 = g_clip_y0;
    if (x1 > g_clip_x1) x1 = g_clip_x1;
    if (y1 > g_clip_y1) y1 = g_clip_y1;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF), a = (uint32_t)alpha;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &g_backbuf[(size_t)yy * (size_t)g_fb_w];
        for (int xx = x0; xx < x1; xx++) row[xx] = blend_px(row[xx], c, a);
    }
}

static void rrect_impl(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, uint32_t c, uint32_t a) {
    if (w <= 0 || h <= 0 || a == 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h), rad = (int)r;
    for (int yy = y0; yy < y1; yy++) {
        if (yy < g_clip_y0 || yy >= g_clip_y1) continue;
        int inset = 0, dy = 0;
        if (yy < y0 + rad) dy = (y0 + rad) - yy;
        else if (yy >= y1 - rad) dy = yy - (y1 - rad - 1);
        if (dy > 0) {
            int dx2 = rad * rad - dy * dy;
            inset = rad - (dx2 > 0 ? isqrt_i32(dx2) : 0);
        }
        int sx = x0 + inset, ex = x1 - inset;
        if (sx < g_clip_x0) sx = g_clip_x0;
        if (ex > g_clip_x1) ex = g_clip_x1;
        uint32_t *row = &g_backbuf[(size_t)yy * (size_t)g_fb_w];
        if (a >= 255) { for (int xx = sx; xx < ex; xx++) row[xx] = c; }
        else { for (int xx = sx; xx < ex; xx++) row[xx] = blend_px(row[xx], c, a); }
    }
}

void hw_fb_rrect(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb) {
    rrect_impl(x, y, w, h, r, (uint32_t)(rgb & 0x00FFFFFF), 255);
}

void hw_fb_rrect_a(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb, int64_t alpha) {
    if (alpha > 255) alpha = 255;
    if (alpha > 0) rrect_impl(x, y, w, h, r, (uint32_t)(rgb & 0x00FFFFFF), (uint32_t)alpha);
}

void hw_fb_rrect_outline(int64_t x, int64_t y, int64_t w, int64_t h, int64_t r, int64_t rgb) {
    if (w <= 1 || h <= 1) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h), rad = (int)r;
    hw_fb_rect(x0 + rad, y0, w - 2 * rad, 1, rgb);
    hw_fb_rect(x0 + rad, y1 - 1, w - 2 * rad, 1, rgb);
    hw_fb_rect(x0, y0 + rad, 1, h - 2 * rad, rgb);
    hw_fb_rect(x1 - 1, y0 + rad, 1, h - 2 * rad, rgb);
    for (int dy = 1; dy <= rad; dy++) {
        int dx = isqrt_i32(rad * rad - dy * dy);
        put_px(x0 + rad - dx, y0 + rad - dy, c);
        put_px(x1 - 1 - rad + dx, y0 + rad - dy, c);
        put_px(x0 + rad - dx, y1 - 1 - rad + dy, c);
        put_px(x1 - 1 - rad + dx, y1 - 1 - rad + dy, c);
    }
}

void hw_fb_line(int64_t x0, int64_t y0, int64_t x1, int64_t y1, int64_t rgb, int64_t thickness) {
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int ix0 = (int)x0, iy0 = (int)y0, ix1 = (int)x1, iy1 = (int)y1;
    int dx = ix1 >= ix0 ? (ix1 - ix0) : (ix0 - ix1);
    int sx = ix0 < ix1 ? 1 : -1;
    int dy = -(iy1 >= iy0 ? (iy1 - iy0) : (iy0 - iy1));
    int sy = iy0 < iy1 ? 1 : -1;
    int err = dx + dy;
    int t = thickness < 1 ? 1 : (int)thickness;
    for (;;) {
        for (int oy = 0; oy < t; oy++)
            for (int ox = 0; ox < t; ox++)
                put_px(ix0 + ox, iy0 + oy, c);
        if (ix0 == ix1 && iy0 == iy1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; ix0 += sx; }
        if (e2 <= dx) { err += dx; iy0 += sy; }
    }
}

void hw_fb_vline_grad(int64_t x, int64_t y0, int64_t y1, int64_t rgb, int64_t a_top, int64_t a_bot) {
    if (y1 <= y0) return;
    int ix = (int)x;
    if (ix < g_clip_x0 || ix >= g_clip_x1) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int64_t span = y1 - y0;
    int sy = (int)y0 < g_clip_y0 ? g_clip_y0 : (int)y0;
    int ey = (int)y1 > g_clip_y1 ? g_clip_y1 : (int)y1;
    for (int yy = sy; yy < ey; yy++) {
        int64_t a = a_top + ((a_bot - a_top) * (int64_t)(yy - y0)) / span;
        if (a < 0) a = 0;
        if (a > 255) a = 255;
        put_px_a(ix, yy, c, (uint32_t)a);
    }
}

void hw_fb_circle_a(int64_t cx, int64_t cy, int64_t r, int64_t rgb, int64_t alpha) {
    if (r <= 0 || alpha <= 0) return;
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF), a = (uint32_t)(alpha > 255 ? 255 : alpha);
    int ir = (int)r, icx = (int)cx, icy = (int)cy;
    for (int dy = -ir; dy <= ir; dy++)
        for (int dx = -ir; dx <= ir; dx++)
            if (dx * dx + dy * dy <= ir * ir) put_px_a(icx + dx, icy + dy, c, a);
}

static const TmFont *pick_font(int64_t scale, bool bold) {
    if (scale <= 0) return &tm_font_f11;
    if (scale >= 2) return &tm_font_f20b;
    return bold ? &tm_font_f13b : &tm_font_f13;
}

static void draw_cstr_n(int64_t x, int64_t y, const char *s, int64_t len, int64_t rgb, int64_t scale, bool bold) {
    const TmFont *fnt = pick_font(scale, bold);
    uint32_t c = (uint32_t)(rgb & 0x00FFFFFF);
    int pen_x = (int)x, pen_y = (int)y;
    for (int64_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        const TmGlyph *g = &fnt->glyphs[ch - 32];
        if (g->w > 0 && g->h > 0) {
            int gx0 = pen_x + (int)g->xoff, gy0 = pen_y + (int)g->yoff;
            const uint8_t *src = &fnt->alpha4[g->offset];
            int idx = 0;
            for (int yy = 0; yy < (int)g->h; yy++) {
                int py = gy0 + yy;
                for (int xx = 0; xx < (int)g->w; xx++) {
                    uint8_t byte = src[idx >> 1];
                    uint8_t a4 = (idx & 1) ? (byte & 0x0F) : (byte >> 4);
                    idx++;
                    if (a4 > 0) put_px_a(gx0 + xx, py, c, (uint32_t)a4 * 17U);
                }
            }
        }
        pen_x += (int)g->adv;
    }
}

void hw_text(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale) {
    draw_cstr_n(x, y, quds_str_data(&s), quds_str_len(s), rgb, scale, false);
}

void hw_text_bold(int64_t x, int64_t y, QudsString s, int64_t rgb, int64_t scale) {
    draw_cstr_n(x, y, quds_str_data(&s), quds_str_len(s), rgb, scale, true);
}

void hw_text_i64(int64_t x, int64_t y, int64_t val, int64_t rgb, int64_t scale) {
    char buf[32];
    int n = kfmt_i64(buf, val);
    draw_cstr_n(x, y, buf, n, rgb, scale, false);
}

void hw_text_hex(int64_t x, int64_t y, int64_t val, int64_t rgb, int64_t scale) {
    char buf[32];
    int n = kfmt_hex(buf, (uint64_t)val);
    draw_cstr_n(x, y, buf, n, rgb, scale, false);
}

void hw_text_pct(int64_t x, int64_t y, int64_t tenths, int64_t rgb, int64_t scale) {
    if (tenths < 0) tenths = 0;
    char buf[24];
    int n = kfmt_i64(buf, tenths / 10);
    buf[n++] = '.';
    buf[n++] = (char)('0' + (tenths % 10));
    buf[n++] = '%';
    buf[n] = '\0';
    draw_cstr_n(x, y, buf, n, rgb, scale, false);
}

void hw_text_uptime(int64_t x, int64_t y, int64_t ticks, int64_t rgb, int64_t scale) {
    int64_t sec = ticks / 100;
    int64_t h = sec / 3600;
    int64_t m = (sec % 3600) / 60;
    int64_t s = sec % 60;
    char buf[24];
    int p = 0;
    buf[p++] = (char)('0' + (h / 10) % 10); buf[p++] = (char)('0' + (h % 10)); buf[p++] = ':';
    buf[p++] = (char)('0' + (m / 10)); buf[p++] = (char)('0' + (m % 10)); buf[p++] = ':';
    buf[p++] = (char)('0' + (s / 10)); buf[p++] = (char)('0' + (s % 10)); buf[p] = '\0';
    draw_cstr_n(x, y, buf, p, rgb, scale, true);
}

void hw_text_task_name(int64_t x, int64_t y, int64_t task_idx, int64_t rgb, int64_t scale) {
    if (task_idx < 0 || task_idx >= g_task_count) return;
    const char *n = g_tasks[task_idx].name;
    draw_cstr_n(x, y, n, (int64_t)kstrlen(n), rgb, scale, false);
}

void hw_text_cpu_brand(int64_t x, int64_t y, int64_t rgb, int64_t scale) {
    draw_cstr_n(x, y, g_cpu_brand, (int64_t)kstrlen(g_cpu_brand), rgb, scale, false);
}

void hw_text_boot_name(int64_t x, int64_t y, int64_t rgb, int64_t scale) {
    draw_cstr_n(x, y, g_boot_name, (int64_t)kstrlen(g_boot_name), rgb, scale, false);
}

/* =========================================================================
 * Virtual File System (In-RAM /home/notes.txt & /apps/<module>)
 * ========================================================================= */
#define VFS_MAX_FILES 8
#define VFS_MAX_BYTES 4096

typedef struct VfsFile {
    char    path[48];
    char    data[VFS_MAX_BYTES];
    int64_t len;
    bool    used;
} VfsFile;

static VfsFile g_vfs[VFS_MAX_FILES];
static bool    g_vfs_inited = false;

static void vfs_seed_if_needed(void) {
    if (g_vfs_inited) return;
    g_vfs_inited = true;
    for (int i = 0; i < VFS_MAX_FILES; i++) g_vfs[i].used = false;

    const char *seed =
        "Welcome to Quds Notepad!\n"
        "Running as a SEPARATE ELF64 executable (/apps/notepad.elf)\n"
        "Storage: Persistent FAT32 on ATA PIO Hard Disk!\n"
        "All graphics, keyboard & disk I/O use real int 0x80 syscalls!\n";

    if (ata_fat32_mounted()) {
        /* Only seed NOTES.TXT if it does not already exist on the persistent FAT32 disk! */
        char probe[16];
        if (fat32_read_file("/home/notes.txt", probe, (int64_t)sizeof(probe)) < 0) {
            fat32_write_file("/home/notes.txt", seed, (int64_t)kstrlen(seed));
            serial_puts("[ATA/FAT32] Seeded initial /NOTES.TXT on persistent disk\r\n");
        } else {
            serial_puts("[ATA/FAT32] Found existing persistent /NOTES.TXT on disk!\r\n");
        }
        return;
    }

    /* RamFS fallback when booted without an ATA FAT32 disk */
    g_vfs[0].used = true;
    kstrcpy_n(g_vfs[0].path, "/home/notes.txt", sizeof(g_vfs[0].path));
    kstrcpy_n(g_vfs[0].data, seed, VFS_MAX_BYTES);
    g_vfs[0].len = (int64_t)kstrlen(g_vfs[0].data);
}

static int64_t vfs_write(const char *path, const char *data, int64_t len) {
    vfs_seed_if_needed();
    if (!path || !path[0] || len < 0) return -1;
    if (ata_fat32_mounted()) {
        return fat32_write_file(path, data, len);
    }
    if (len >= VFS_MAX_BYTES) len = VFS_MAX_BYTES - 1;
    int slot = -1;
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_vfs[i].used && kstreq(g_vfs[i].path, path)) { slot = i; break; }
    }
    if (slot < 0) {
        for (int i = 0; i < VFS_MAX_FILES; i++) {
            if (!g_vfs[i].used) { slot = i; break; }
        }
    }
    if (slot < 0) return -1;
    g_vfs[slot].used = true;
    kstrcpy_n(g_vfs[slot].path, path, sizeof(g_vfs[slot].path));
    for (int64_t i = 0; i < len; i++) g_vfs[slot].data[i] = data[i];
    g_vfs[slot].data[len] = '\0';
    g_vfs[slot].len = len;
    return len;
}

static int64_t vfs_read(const char *path, char *out, int64_t max_len) {
    vfs_seed_if_needed();
    if (!path || !out || max_len <= 0) return -1;
    if (ata_fat32_mounted()) {
        return fat32_read_file(path, out, max_len);
    }
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (g_vfs[i].used && kstreq(g_vfs[i].path, path)) {
            int64_t n = g_vfs[i].len;
            if (n >= max_len) n = max_len - 1;
            for (int64_t j = 0; j < n; j++) out[j] = g_vfs[i].data[j];
            out[n] = '\0';
            return n;
        }
    }
    return -1;
}

bool    hw_disk_mounted(void) { return ata_fat32_mounted(); }
int64_t hw_disk_size_mb(void) { return ata_disk_size_mb(); }

void hw_text_disk_info(int64_t x, int64_t y, int64_t rgb, int64_t scale) {
    char buf[72];
    buf[0] = '\0';
    if (ata_fat32_mounted()) {
        const char *lbl = fat32_volume_label();
        char num[24];
        kfmt_i64(num, ata_disk_size_mb());
        int p = 0;
        const char *a = "FAT32 '";
        for (int i = 0; a[i]; i++) buf[p++] = a[i];
        for (int i = 0; lbl[i] && p < 40; i++) buf[p++] = lbl[i];
        const char *b = "' (";
        for (int i = 0; b[i]; i++) buf[p++] = b[i];
        for (int i = 0; num[i]; i++) buf[p++] = num[i];
        const char *c = " MB ATA PIO)";
        for (int i = 0; c[i] && p < 70; i++) buf[p++] = c[i];
        buf[p] = '\0';
    } else {
        kstrcpy_n(buf, "RamFS (No ATA Disk)", sizeof(buf));
    }
    draw_cstr_n(x, y, buf, (int64_t)kstrlen(buf), rgb, scale, false);
}

/* =========================================================================
 * External Standalone App Managed Window Canvas + Focused Input Routing
 * ========================================================================= */
#define APP_WIN_MAX_W 540
#define APP_WIN_MAX_H 400
#define APP_KEY_Q_SZ  64

typedef struct AppWindow {
    bool     active;
    bool     focused;
    int32_t  x, y, w, h;
    uint32_t accent;
    char     title[64];
    int64_t  owner_tid;
    int32_t  rel_mx, rel_my;
    bool     pending_click;
    int64_t  key_q[APP_KEY_Q_SZ];
    int      key_head, key_tail;
} AppWindow;

static AppWindow g_app_win;
static uint32_t  g_app_canvas[APP_WIN_MAX_W * APP_WIN_MAX_H];

static void app_win_push_key(int64_t k) {
    int next = (g_app_win.key_tail + 1) % APP_KEY_Q_SZ;
    if (next != g_app_win.key_head) {
        g_app_win.key_q[g_app_win.key_tail] = k;
        g_app_win.key_tail = next;
    }
}

static int64_t app_win_pop_key(void) {
    if (g_app_win.key_head == g_app_win.key_tail) return 0;
    int64_t k = g_app_win.key_q[g_app_win.key_head];
    g_app_win.key_head = (g_app_win.key_head + 1) % APP_KEY_Q_SZ;
    return k;
}

static void app_canvas_rect(int x, int y, int w, int h, uint32_t c) {
    if (!g_app_win.active || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > g_app_win.w ? g_app_win.w : x + w;
    int y1 = y + h > g_app_win.h ? g_app_win.h : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &g_app_canvas[(size_t)yy * (size_t)g_app_win.w];
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

static void app_canvas_text(int x, int y, const char *s, int64_t len, uint32_t c, int scale, bool bold) {
    if (!g_app_win.active || !s || len <= 0) return;
    const TmFont *fnt = pick_font(scale, bold);
    int pen_x = x, pen_y = y;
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
                    int px = gx0 + xx;
                    if (a4 > 0 && px >= 0 && px < g_app_win.w && py >= 0 && py < g_app_win.h) {
                        size_t ci = (size_t)py * (size_t)g_app_win.w + (size_t)px;
                        g_app_canvas[ci] = blend_px(g_app_canvas[ci], c, (uint32_t)a4 * 17U);
                    }
                }
            }
        }
        pen_x += (int)g->adv;
    }
}

bool hw_app_win_visible(void) { return g_app_win.active; }
bool hw_app_win_focused(void) { return g_app_win.active && g_app_win.focused; }
void hw_app_win_set_focus(bool focused) { if (g_app_win.active) g_app_win.focused = focused; }

void hw_route_key(int64_t key) {
    if (key == 0) return;
    if (key == 27 && g_app_win.active) {
        /* Esc toggles keyboard focus between external app window and QudsOS terminal */
        g_app_win.focused = !g_app_win.focused;
        return;
    }
    if (g_app_win.active && g_app_win.focused) {
        app_win_push_key(key);
    } else {
        hw_shell_on_key(key);
    }
}

void hw_app_win_composite(int64_t mx, int64_t my, bool clicked) {
    if (!g_app_win.active) return;
    int x = g_app_win.x, y = g_app_win.y, w = g_app_win.w, h = g_app_win.h;
    int total_h = h + 30;

    if (clicked) {
        if (mx >= x && mx < x + w && my >= y && my < y + total_h) {
            /* Close button [x] on top-right of title bar */
            if (mx >= x + w - 26 && mx < x + w - 6 && my >= y + 5 && my < y + 25) {
                int64_t tid = g_app_win.owner_tid;
                g_app_win.active = false;
                g_app_win.focused = false;
                if (tid > 1) hw_sched_kill(tid);
                return;
            }
            g_app_win.focused = true;
            if (my >= y + 30) {
                g_app_win.rel_mx = (int32_t)(mx - x);
                g_app_win.rel_my = (int32_t)(my - (y + 30));
                g_app_win.pending_click = true;
            }
        } else {
            g_app_win.focused = false;
        }
    } else if (mx >= x && mx < x + w && my >= y + 30 && my < y + total_h) {
        g_app_win.rel_mx = (int32_t)(mx - x);
        g_app_win.rel_my = (int32_t)(my - (y + 30));
    }

    /* Drop shadow + floating Fluent window chrome */
    hw_fb_rrect_a(x + 6, y + 8, w, total_h, 8, 0x000000, 140);
    hw_fb_rrect(x, y, w, total_h, 8, 0x1A1E28);
    hw_fb_rrect(x, y, w, 30, 8, g_app_win.focused ? 0x243145 : 0x202633);
    hw_fb_rect(x, y + 22, w, 8, g_app_win.focused ? 0x243145 : 0x202633);
    hw_fb_rect(x + 1, y + 29, w - 2, 1, 0x354359);
    hw_fb_rrect(x + 10, y + 8, 4, 14, 2, g_app_win.accent);
    draw_cstr_n(x + 22, y + 7, g_app_win.title, (int64_t)kstrlen(g_app_win.title), 0xF4F7FC, 1, true);
    /* Close dot */
    hw_fb_circle_a(x + w - 16, y + 15, 6, 0xC9454E, 255);
    draw_cstr_n(x + w - 19, y + 8, "x", 1, 0xFFFFFF, 0, true);

    /* Blit external app's private pixel canvas into desktop backbuffer */
    int cy0 = y + 30;
    for (int yy = 0; yy < h; yy++) {
        int dy = cy0 + yy;
        if (dy < 0 || dy >= g_fb_h) continue;
        const uint32_t *src = &g_app_canvas[(size_t)yy * (size_t)w];
        uint32_t *dst = &g_backbuf[(size_t)dy * (size_t)g_fb_w];
        for (int xx = 0; xx < w; xx++) {
            int dx = x + xx;
            if (dx >= 0 && dx < g_fb_w) dst[dx] = src[xx];
        }
    }
    hw_fb_rrect_outline(x, y, w, total_h, 8, g_app_win.focused ? g_app_win.accent : 0x3A4558);
}

/* =========================================================================
 * Real ELF64 Executable Loader (/apps/<name>.elf -> 0x00800000 -> Task)
 * ========================================================================= */
typedef struct __attribute__((packed)) Elf64Ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64Ehdr;

typedef struct __attribute__((packed)) Elf64Phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64Phdr;

static int64_t elf64_exec_cstr(const char *name) {
    vfs_seed_if_needed();
    if (!name || !name[0]) return -1;
    /* Allow either "notepad.elf", "notepad", or "/apps/notepad.elf" */
    const char *clean = name;
    if (kstartswith(clean, "/apps/")) clean += 6;

    const AppModule *mod = NULL;
    for (int64_t i = 0; i < g_app_mod_count; i++) {
        if (kstreq(g_app_mods[i].name, clean) ||
            (kstreq(clean, "notepad") && kstreq(g_app_mods[i].name, "notepad.elf"))) {
            mod = &g_app_mods[i];
            break;
        }
    }
    if (!mod || mod->size_bytes < sizeof(Elf64Ehdr)) return -2;

    const uint8_t *img = (const uint8_t *)(uintptr_t)mod->start_addr;
    const Elf64Ehdr *eh = (const Elf64Ehdr *)img;
    if (eh->e_ident[0] != 0x7F || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L'  || eh->e_ident[3] != 'F' ||
        eh->e_ident[4] != 2    || eh->e_machine != 62) {
        return -3; /* Not a valid x86_64 ELF64 binary */
    }

    /* If an earlier instance of external app window is active, kill it first */
    if (g_app_win.active && g_app_win.owner_tid > 1) {
        hw_sched_kill(g_app_win.owner_tid);
        g_app_win.active = false;
    }

    /* Load all PT_LOAD segments into target address space (0x00800000+) */
    hw_cli_asm();
    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        uint64_t off = eh->e_phoff + (uint64_t)i * (uint64_t)eh->e_phentsize;
        if (off + sizeof(Elf64Phdr) > mod->size_bytes) break;
        const Elf64Phdr *ph = (const Elf64Phdr *)(img + off);
        if (ph->p_type != 1) continue; /* PT_LOAD only */
        if (ph->p_vaddr < 0x00800000ULL || ph->p_vaddr + ph->p_memsz > 0x00900000ULL) {
            hw_sti_asm();
            return -4; /* Safety bounds check: outside user app slot */
        }
        uint8_t *dst = (uint8_t *)(uintptr_t)ph->p_vaddr;
        const uint8_t *src = img + ph->p_offset;
        for (uint64_t b = 0; b < ph->p_filesz && (ph->p_offset + b) < mod->size_bytes; b++) {
            dst[b] = src[b];
        }
        for (uint64_t b = ph->p_filesz; b < ph->p_memsz; b++) {
            dst[b] = 0; /* Zero .bss */
        }
    }

    int64_t tid = sched_spawn_internal(mod->name, (void (*)(void))(uintptr_t)eh->e_entry, 7);
    serial_puts("[ELF64] Loaded /apps/");
    serial_puts(mod->name);
    serial_puts(" ("); hw_serial_i64((int64_t)mod->size_bytes); serial_puts(" B) entry=");
    char hb[32]; kfmt_hex(hb, eh->e_entry); serial_puts(hb);
    serial_puts(" -> TID "); hw_serial_i64(tid); serial_puts("\r\n");
    return tid;
}

int64_t hw_exec_app(QudsString name) {
    char buf[48];
    const char *p = quds_str_data(&name);
    int64_t n = quds_str_len(name);
    if (n >= 47) n = 47;
    for (int64_t i = 0; i < n; i++) buf[i] = p[i];
    buf[n] = '\0';
    return elf64_exec_cstr(buf);
}

int64_t hw_app_module_count(void) { return g_app_mod_count; }

/* =========================================================================
 * External Application int 0x80 Syscall Dispatcher
 * Register map in saved PUSH_ALL_GPRS frame:
 *   regs[14]=rax(num), regs[9]=rdi(a1), regs[10]=rsi(a2),
 *   regs[11]=rdx(a3),  regs[5]=r10(a4), regs[7]=r8(a5), regs[6]=r9(a6)
 * ========================================================================= */
uint64_t hw_syscall_dispatch(uint64_t *regs) {
    uint64_t num = regs[14];
    int64_t  a1  = (int64_t)regs[9];
    int64_t  a2  = (int64_t)regs[10];
    int64_t  a3  = (int64_t)regs[11];
    int64_t  a4  = (int64_t)regs[5];
    int64_t  a5  = (int64_t)regs[7];
    int64_t  a6  = (int64_t)regs[6];

    switch (num) {
        case 0: { /* SYS_EXIT */
            int64_t tid = g_tasks[g_cur_task].tid;
            if (g_app_win.active && g_app_win.owner_tid == tid) {
                g_app_win.active = false;
                g_app_win.focused = false;
            }
            if (g_cur_task > 0) g_tasks[g_cur_task].state = 0;
            return 0;
        }
        case 1: /* SYS_TICKS */
            return (uint64_t)g_total_ticks;
        case 2: /* SYS_GET_TID */
            return (uint64_t)g_tasks[g_cur_task].tid;
        case 10: { /* SYS_WIN_CREATE(title_cstr, x, y, w, h, accent) */
            const char *title = (const char *)(uintptr_t)a1;
            int w = (int)a4, h = (int)a5;
            if (w < 120) w = 120;
            if (w > APP_WIN_MAX_W) w = APP_WIN_MAX_W;
            if (h < 80) h = 80;
            if (h > APP_WIN_MAX_H) h = APP_WIN_MAX_H;
            g_app_win.active = true;
            g_app_win.focused = true;
            g_app_win.x = (int32_t)a2;
            g_app_win.y = (int32_t)a3;
            g_app_win.w = w;
            g_app_win.h = h;
            g_app_win.accent = (uint32_t)(a6 & 0x00FFFFFF);
            g_app_win.owner_tid = g_tasks[g_cur_task].tid;
            g_app_win.key_head = 0;
            g_app_win.key_tail = 0;
            g_app_win.pending_click = false;
            kstrcpy_n(g_app_win.title, title ? title : "External App", sizeof(g_app_win.title));
            app_canvas_rect(0, 0, w, h, 0x161920);
            return 1;
        }
        case 11: /* SYS_WIN_CLEAR(rgb) */
            app_canvas_rect(0, 0, g_app_win.w, g_app_win.h, (uint32_t)(a1 & 0x00FFFFFF));
            return 0;
        case 12: /* SYS_WIN_RECT(x, y, w, h, rgb) */
            app_canvas_rect((int)a1, (int)a2, (int)a3, (int)a4, (uint32_t)(a5 & 0x00FFFFFF));
            return 0;
        case 13: { /* SYS_WIN_TEXT(x, y, cstr, len, rgb, style: bit0=bold, bit1..2=scale) */
            const char *s = (const char *)(uintptr_t)a3;
            bool bold = (a6 & 1) != 0;
            int scale = (int)((a6 >> 1) & 3);
            app_canvas_text((int)a1, (int)a2, s, a4, (uint32_t)(a5 & 0x00FFFFFF), scale, bold);
            return 0;
        }
        case 14: /* SYS_WIN_POLL_KEY() */
            return (uint64_t)app_win_pop_key();
        case 15: { /* SYS_WIN_POLL_CLICK() -> packed (clicked<<32)|(y<<16)|x */
            if (!g_app_win.pending_click) return 0;
            g_app_win.pending_click = false;
            uint64_t x = (uint64_t)(uint16_t)g_app_win.rel_mx;
            uint64_t y = (uint64_t)(uint16_t)g_app_win.rel_my;
            return (1ULL << 32) | (y << 16) | x;
        }
        case 16: { /* SYS_WIN_SET_TITLE(cstr) */
            const char *title = (const char *)(uintptr_t)a1;
            if (title) kstrcpy_n(g_app_win.title, title, sizeof(g_app_win.title));
            return 0;
        }
        case 17: /* SYS_WIN_IS_OPEN() */
            return (g_app_win.active && g_app_win.owner_tid == g_tasks[g_cur_task].tid) ? 1 : 0;
        case 20: { /* SYS_FS_WRITE(path, buf, len) */
            const char *path = (const char *)(uintptr_t)a1;
            const char *buf  = (const char *)(uintptr_t)a2;
            int64_t wr = vfs_write(path, buf, a3);
            serial_puts("[SYSCALL] SYS_FS_WRITE "); serial_puts(path);
            serial_puts(" ("); hw_serial_i64(wr); serial_puts(" bytes)\r\n");
            return (uint64_t)wr;
        }
        case 21: { /* SYS_FS_READ(path, out_buf, max_len) */
            const char *path = (const char *)(uintptr_t)a1;
            char *out = (char *)(uintptr_t)a2;
            return (uint64_t)vfs_read(path, out, a3);
        }
        case 30: { /* SYS_SERIAL_LOG(cstr, len) */
            const char *s = (const char *)(uintptr_t)a1;
            for (int64_t i = 0; i < a2; i++) serial_putc(s[i]);
            return 0;
        }
        default:
            return (uint64_t)-1;
    }
}

/* =========================================================================
 * Zero-Alloc Interactive Kernel Shell (PS/2 Keyboard -> Commands)
 * ========================================================================= */
#define SH_LINES 16
#define SH_COLS  72

static char     g_sh_lines[SH_LINES][SH_COLS];
static uint32_t g_sh_colors[SH_LINES];
static int      g_sh_count = 0;
static char     g_sh_input[SH_COLS];
static int      g_sh_in_len = 0;

static void sh_push_line(const char *txt, uint32_t col) {
    if (g_sh_count < SH_LINES) {
        kstrcpy_n(g_sh_lines[g_sh_count], txt, SH_COLS);
        g_sh_colors[g_sh_count] = col;
        g_sh_count++;
    } else {
        for (int i = 0; i < SH_LINES - 1; i++) {
            kstrcpy_n(g_sh_lines[i], g_sh_lines[i + 1], SH_COLS);
            g_sh_colors[i] = g_sh_colors[i + 1];
        }
        kstrcpy_n(g_sh_lines[SH_LINES - 1], txt, SH_COLS);
        g_sh_colors[SH_LINES - 1] = col;
    }
}

static void sh_append(char *dst, size_t max_len, const char *src) {
    size_t n = kstrlen(dst), i = 0;
    while (src && src[i] && n + 1 < max_len) dst[n++] = src[i++];
    dst[n] = '\0';
}

static void sh_exec_cmd(const char *cmd) {
    vfs_seed_if_needed();
    char line[SH_COLS];
    line[0] = '\0';
    sh_append(line, SH_COLS, "quds@kernel:~$ ");
    sh_append(line, SH_COLS, cmd);
    sh_push_line(line, 0x60CDFF);

    if (cmd[0] == '\0') return;
    if (kstreq(cmd, "help")) {
        sh_push_line("Commands: help, ls, run notepad.elf, cat /home/notes.txt, ps, mem, clear", 0xD4D4DC);
    } else if (kstreq(cmd, "clear")) {
        g_sh_count = 0;
    } else if (kstreq(cmd, "ls") || kstreq(cmd, "ls /apps") || kstreq(cmd, "ls /home")) {
        for (int64_t i = 0; i < g_app_mod_count; i++) {
            char b[SH_COLS]; b[0] = '\0'; char num[24];
            sh_append(b, SH_COLS, "  [ELF64] /apps/");
            sh_append(b, SH_COLS, g_app_mods[i].name);
            sh_append(b, SH_COLS, "  ("); kfmt_i64(num, (int64_t)g_app_mods[i].size_bytes);
            sh_append(b, SH_COLS, num); sh_append(b, SH_COLS, " bytes)");
            sh_push_line(b, 0x47D16C);
        }
        if (ata_fat32_mounted()) {
            Fat32DirInfo dents[8];
            int64_t dn = fat32_list_root(dents, 8);
            for (int64_t i = 0; i < dn; i++) {
                char b[SH_COLS]; b[0] = '\0'; char num[24];
                sh_append(b, SH_COLS, "  [FAT32] /");
                sh_append(b, SH_COLS, dents[i].name);
                sh_append(b, SH_COLS, "  ("); kfmt_i64(num, dents[i].size_bytes);
                sh_append(b, SH_COLS, num); sh_append(b, SH_COLS, " bytes, persistent ATA)");
                sh_push_line(b, 0xF5B742);
            }
        } else {
            for (int i = 0; i < VFS_MAX_FILES; i++) {
                if (!g_vfs[i].used) continue;
                char b[SH_COLS]; b[0] = '\0'; char num[24];
                sh_append(b, SH_COLS, "  [RAMFS] ");
                sh_append(b, SH_COLS, g_vfs[i].path);
                sh_append(b, SH_COLS, "  ("); kfmt_i64(num, g_vfs[i].len);
                sh_append(b, SH_COLS, num); sh_append(b, SH_COLS, " bytes)");
                sh_push_line(b, 0xF5B742);
            }
        }
    } else if (kstartswith(cmd, "run ")) {
        const char *arg = cmd + 4;
        int64_t tid = elf64_exec_cstr(arg);
        if (tid > 0) {
            char b[SH_COLS]; b[0] = '\0'; char num[24];
            sh_append(b, SH_COLS, "Loaded external ELF64 '");
            sh_append(b, SH_COLS, arg);
            sh_append(b, SH_COLS, "' @ 0x800000 -> TID ");
            kfmt_i64(num, tid); sh_append(b, SH_COLS, num);
            sh_push_line(b, 0x47D16C);
        } else {
            sh_push_line("ELF64 load failed (not found or invalid ELF64 binary).", 0xE8535B);
        }
    } else if (kstartswith(cmd, "cat ")) {
        const char *path = cmd + 4;
        char buf[512];
        int64_t n = vfs_read(path, buf, sizeof(buf));
        if (n < 0) {
            sh_push_line("File not found in VFS.", 0xE8535B);
        } else {
            int start = 0;
            for (int i = 0; i <= (int)n; i++) {
                if (i == (int)n || buf[i] == '\n') {
                    char lbuf[SH_COLS];
                    int ln = i - start;
                    if (ln >= SH_COLS) ln = SH_COLS - 1;
                    for (int k = 0; k < ln; k++) lbuf[k] = buf[start + k];
                    lbuf[ln] = '\0';
                    if (ln > 0) sh_push_line(lbuf, 0xE5E9F0);
                    start = i + 1;
                }
            }
        }
    } else if (kstreq(cmd, "uname") || kstreq(cmd, "uname -a")) {
        sh_push_line("QudsOS 0.1.0-freestanding x86_64 Preemptive + ELF64 Loader + int 0x80", 0x47D16C);
    } else if (kstreq(cmd, "mem")) {
        char b[SH_COLS]; b[0] = '\0'; char num[24];
        sh_append(b, SH_COLS, "RAM: "); kfmt_i64(num, g_ram_usable_mb); sh_append(b, SH_COLS, num);
        sh_append(b, SH_COLS, " MB usable | PMM 4K frames free: ");
        kfmt_i64(num, hw_pmm_free_frames()); sh_append(b, SH_COLS, num);
        sh_push_line(b, 0xB47CFF);
    } else if (kstreq(cmd, "primes")) {
        char b[SH_COLS]; b[0] = '\0'; char num[24];
        sh_append(b, SH_COLS, "Preemptive worker found "); kfmt_i64(num, g_prime_count); sh_append(b, SH_COLS, num);
        sh_append(b, SH_COLS, " primes (last="); kfmt_i64(num, g_last_prime); sh_append(b, SH_COLS, num);
        sh_append(b, SH_COLS, ")");
        sh_push_line(b, 0xF5B742);
    } else if (kstreq(cmd, "ps")) {
        char b[SH_COLS]; b[0] = '\0'; char num[24];
        sh_append(b, SH_COLS, "Active tasks: "); kfmt_i64(num, hw_sched_active_count()); sh_append(b, SH_COLS, num);
        sh_append(b, SH_COLS, " | Context switches: "); kfmt_i64(num, g_ctx_switches); sh_append(b, SH_COLS, num);
        sh_push_line(b, 0x4CC2FF);
        for (int i = 0; i < g_task_count; i++) {
            if (g_tasks[i].state == 0) continue;
            b[0] = '\0';
            sh_append(b, SH_COLS, "  TID "); kfmt_i64(num, g_tasks[i].tid); sh_append(b, SH_COLS, num);
            sh_append(b, SH_COLS, "  "); sh_append(b, SH_COLS, g_tasks[i].name);
            sh_append(b, SH_COLS, "  ticks="); kfmt_i64(num, g_tasks[i].ticks_total); sh_append(b, SH_COLS, num);
            sh_push_line(b, 0xC8C8D4);
        }
    } else if (kstreq(cmd, "spawn")) {
        int64_t tid = hw_sched_spawn_worker(5, 5);
        char b[SH_COLS]; b[0] = '\0'; char num[24];
        if (tid > 0) {
            sh_append(b, SH_COLS, "Spawned preemptive task quds_worker (TID ");
            kfmt_i64(num, tid); sh_append(b, SH_COLS, num); sh_append(b, SH_COLS, ")");
            sh_push_line(b, 0x47D16C);
        } else {
            sh_push_line("Task table full (max 12 tasks)", 0xE8535B);
        }
    } else if (kstartswith(cmd, "kill ")) {
        int64_t tid = 0;
        const char *p = cmd + 5;
        while (*p >= '0' && *p <= '9') { tid = tid * 10 + (*p - '0'); p++; }
        if (hw_sched_kill(tid)) sh_push_line("Terminated kernel task.", 0xF5B742);
        else sh_push_line("Cannot kill protected or unknown TID.", 0xE8535B);
    } else {
        sh_push_line("Unknown command. Type 'help' for available commands.", 0xE8535B);
    }
}

void hw_shell_init(void) {
    vfs_seed_if_needed();
    g_sh_count = 0;
    g_sh_in_len = 0;
    g_sh_input[0] = '\0';
    sh_push_line("QudsOS 0.1 x86_64 Bare-Metal Kernel [Freestanding Quds + ELF64 Loader]", 0x60CDFF);
    sh_push_line("Type 'run notepad.elf' or click 'Notepad' in Dock. Press Esc to toggle focus.", 0xA6A6B4);
}

void hw_shell_exec_cstr(QudsString cmd) {
    char buf[SH_COLS];
    const char *p = quds_str_data(&cmd);
    int64_t n = quds_str_len(cmd);
    if (n >= SH_COLS) n = SH_COLS - 1;
    for (int64_t i = 0; i < n; i++) buf[i] = p[i];
    buf[n] = '\0';
    sh_exec_cmd(buf);
}

void hw_shell_on_key(int64_t key) {
    if (key == 13) {
        g_sh_input[g_sh_in_len] = '\0';
        sh_exec_cmd(g_sh_input);
        g_sh_in_len = 0;
        g_sh_input[0] = '\0';
    } else if (key == 8) {
        if (g_sh_in_len > 0) {
            g_sh_in_len--;
            g_sh_input[g_sh_in_len] = '\0';
        }
    } else if (key >= 32 && key <= 126 && g_sh_in_len < 48) {
        g_sh_input[g_sh_in_len++] = (char)key;
        g_sh_input[g_sh_in_len] = '\0';
    }
}

void hw_shell_render(int64_t x, int64_t y, int64_t w, int64_t h) {
    hw_fb_clip_set(x, y, w, h);
    int line_h = 16;
    int max_vis = (int)((h - 28) / line_h);
    int start = g_sh_count > max_vis ? (g_sh_count - max_vis) : 0;
    int yy = (int)y + 6;
    for (int i = start; i < g_sh_count; i++) {
        draw_cstr_n(x + 10, yy, g_sh_lines[i], (int64_t)kstrlen(g_sh_lines[i]), g_sh_colors[i], 0, false);
        yy += line_h;
    }
    int py = (int)(y + h - 22);
    char prompt[SH_COLS];
    prompt[0] = '\0';
    sh_append(prompt, SH_COLS, "quds@kernel:~$ ");
    sh_append(prompt, SH_COLS, g_sh_input);
    if (!hw_app_win_focused() && ((g_total_ticks / 35) & 1) == 0) sh_append(prompt, SH_COLS, "_");
    draw_cstr_n(x + 10, py, prompt, (int64_t)kstrlen(prompt), 0xF4F4F6, 0, true);
    hw_fb_clip_reset();
}
