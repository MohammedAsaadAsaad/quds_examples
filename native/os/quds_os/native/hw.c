/* QudsOS x86_64 Bare-Metal Hardware Abstraction Layer, Preemptive Scheduler & Drivers
 * 100% freestanding C11 — ZERO libc, ZERO host OS dependencies!
 */

#include "hw.h"
#include "tm_font.h"

/* Assembly entry points from boot.S */
extern void irq0_stub(void);
extern void irq1_stub(void);
extern void irq12_stub(void);
extern void irq_master_spurious(void);
extern void irq_slave_spurious(void);
extern void exc_default_stub(void);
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

static void parse_multiboot2(uint64_t magic, uint64_t addr) {
    /* Initially mark all PMM frames as used until mmap reveals available regions */
    for (size_t i = 0; i < sizeof(g_pmm_bitmap); i++) g_pmm_bitmap[i] = 0xFF;
    g_pmm_total = 0;
    g_pmm_used = 0;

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

    /* Recount used frames and reserve low 1MB + kernel image */
    g_pmm_used = 0;
    for (int64_t f = 0; f < g_pmm_total; f++) {
        if (g_pmm_bitmap[f >> 3] & (uint8_t)(1u << (f & 7))) g_pmm_used++;
    }
    int64_t k_end_frame = (int64_t)(((uintptr_t)_kernel_end + 4095ULL) >> 12);
    for (int64_t f = 0; f < k_end_frame && f < g_pmm_total; f++) {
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
    } else if ((sc & 0x80) == 0 && sc < 128) {
        char ch = g_shift_down ? g_scancode_hi[sc] : g_scancode_lo[sc];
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

    /* Populate IDT */
    for (int i = 0; i < 32; i++) idt_set_gate(i, exc_default_stub);
    for (int i = 32; i < 40; i++) idt_set_gate(i, irq_master_spurious);
    for (int i = 40; i < 48; i++) idt_set_gate(i, irq_slave_spurious);
    for (int i = 48; i < 256; i++) idt_set_gate(i, exc_default_stub);

    idt_set_gate(32, irq0_stub);  /* PIT Timer Preemption */
    idt_set_gate(33, irq1_stub);  /* PS/2 Keyboard */
    idt_set_gate(44, irq12_stub); /* PS/2 Mouse */

    IdtPtr idtr;
    idtr.limit = (uint16_t)(sizeof(g_idt) - 1);
    idtr.base  = (uint64_t)(uintptr_t)g_idt;
    hw_load_idt_asm(&idtr);

    pic_remap();
    pit_init_100hz();
    ps2_mouse_init();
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
 * Zero-Alloc Interactive Kernel Shell (PS/2 Keyboard -> Commands)
 * ========================================================================= */
#define SH_LINES 16
#define SH_COLS  72

static char    g_sh_lines[SH_LINES][SH_COLS];
static uint32_t g_sh_colors[SH_LINES];
static int     g_sh_count = 0;
static char    g_sh_input[SH_COLS];
static int     g_sh_in_len = 0;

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
    char line[SH_COLS];
    line[0] = '\0';
    sh_append(line, SH_COLS, "quds@kernel:~$ ");
    sh_append(line, SH_COLS, cmd);
    sh_push_line(line, 0x60CDFF);

    if (cmd[0] == '\0') return;
    if (kstreq(cmd, "help")) {
        sh_push_line("Commands: help, uname, ps, mem, primes, spawn, kill <id>, clear", 0xD4D4DC);
    } else if (kstreq(cmd, "clear")) {
        g_sh_count = 0;
    } else if (kstreq(cmd, "uname") || kstreq(cmd, "uname -a")) {
        sh_push_line("QudsOS 0.1.0-freestanding x86_64 Preemptive SMP-Ready Kernel", 0x47D16C);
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
    g_sh_count = 0;
    g_sh_in_len = 0;
    g_sh_input[0] = '\0';
    sh_push_line("QudsOS 0.1 x86_64 Bare-Metal Kernel [Freestanding Quds]", 0x60CDFF);
    sh_push_line("Preemptive PIT 100Hz scheduler + PS/2 Keyboard & Mouse active.", 0xA6A6B4);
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
    /* Active prompt line with blinking cursor */
    int py = (int)(y + h - 22);
    char prompt[SH_COLS];
    prompt[0] = '\0';
    sh_append(prompt, SH_COLS, "quds@kernel:~$ ");
    sh_append(prompt, SH_COLS, g_sh_input);
    if (((g_total_ticks / 35) & 1) == 0) sh_append(prompt, SH_COLS, "_");
    draw_cstr_n(x + 10, py, prompt, (int64_t)kstrlen(prompt), 0xF4F4F6, 0, true);
    hw_fb_clip_reset();
}
