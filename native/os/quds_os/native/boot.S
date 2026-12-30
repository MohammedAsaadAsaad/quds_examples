/* QudsOS x86_64 Bare-Metal Bootstrap + Hardware Preemptive Context Switcher
 *
 * 1. Multiboot2 header requesting 1024x768x32bpp Linear Framebuffer from GRUB2.
 * 2. 32-bit -> 64-bit Long Mode transition with 4 GB identity-mapped 2MB huge pages
 *    (covering low RAM and high MMIO framebuffer addresses such as 0xFD000000).
 * 3. Preemptive IRQ0 PIT timer context switcher saving/restoring all 15 GPRs + iretq frame.
 * 4. Hardware IRQ1 (PS/2 Keyboard), IRQ12 (PS/2 Mouse), and CPU exception stubs.
 */

.section .multiboot2, "a"
.align 8
mb2_header_start:
    .long 0xE85250D6                                    /* Multiboot2 magic */
    .long 0                                             /* i386 protected mode entry */
    .long mb2_header_end - mb2_header_start
    .long -(0xE85250D6 + 0 + (mb2_header_end - mb2_header_start))

    /* Framebuffer request tag (type = 5, flags = 0, size = 20) */
    .align 8
    .word 5
    .word 0
    .long 20
    .long 1024                                          /* width */
    .long 768                                           /* height */
    .long 32                                            /* bpp */

    /* End tag (type = 0, flags = 0, size = 8) */
    .align 8
    .word 0
    .word 0
    .long 8
mb2_header_end:

/* =========================================================================
 * Static Page Tables (4 GB Identity Map using 2MB Huge Pages) & Boot Stack
 * ========================================================================= */
.section .bss
.align 4096
pml4_table:
    .skip 4096
pdpt_table:
    .skip 4096
pd_tables:
    .skip 4096 * 4                                      /* 4 PDs x 512 x 2MB = 4 GB */

.align 16
boot_stack_bottom:
    .skip 32768
boot_stack_top:

.align 8
saved_mb2_magic:
    .skip 8
saved_mb2_info:
    .skip 8

/* =========================================================================
 * 64-bit GDT (Null, Kernel Code 0x08, Kernel Data 0x10)
 * ========================================================================= */
.section .rodata
.align 16
gdt64:
    .quad 0x0000000000000000                            /* 0x00: null */
    .quad 0x00AF9A000000FFFF                            /* 0x08: 64-bit code (L=1, P=1, DPL=0) */
    .quad 0x00CF92000000FFFF                            /* 0x10: 64-bit data (P=1, W=1) */
gdt64_end:

gdt64_ptr:
    .word gdt64_end - gdt64 - 1
    .quad gdt64

/* =========================================================================
 * 32-bit Multiboot2 Entry -> Identity Page Tables -> x86_64 Long Mode
 * ========================================================================= */
.section .text
.code32
.global _start
.type _start, @function
_start:
    cli
    /* Save Multiboot2 magic (eax) and boot info pointer (ebx) */
    mov %eax, saved_mb2_magic
    mov %ebx, saved_mb2_info

    /* Zero PML4, PDPT, and 4 PD tables (6 * 4096 / 4 = 6144 dwords) */
    mov $pml4_table, %edi
    xor %eax, %eax
    mov $6144, %ecx
    rep stosl

    /* PML4[0] -> pdpt_table | Present | Writable */
    mov $pdpt_table, %eax
    or $0x03, %eax
    mov %eax, pml4_table

    /* PDPT[0..3] -> pd_tables[0..3] | Present | Writable */
    mov $pd_tables, %eax
    or $0x03, %eax
    mov %eax, pdpt_table + 0
    add $4096, %eax
    mov %eax, pdpt_table + 8
    add $4096, %eax
    mov %eax, pdpt_table + 16
    add $4096, %eax
    mov %eax, pdpt_table + 24

    /* Map 2048 x 2MB huge pages (0 .. 4GB) */
    mov $pd_tables, %edi
    mov $0x00000083, %eax                               /* Present | Writable | PageSize(2MB) */
    xor %edx, %edx
    mov $2048, %ecx
1:
    mov %eax, (%edi)
    mov %edx, 4(%edi)
    add $0x00200000, %eax
    adc $0, %edx
    add $8, %edi
    dec %ecx
    jnz 1b

    /* Load CR3 = pml4_table */
    mov $pml4_table, %eax
    mov %eax, %cr3

    /* Enable PAE (CR4 bit 5) */
    mov %cr4, %eax
    or $(1 << 5), %eax
    mov %eax, %cr4

    /* Enable Long Mode in IA32_EFER MSR (0xC0000080, bit 8) */
    mov $0xC0000080, %ecx
    rdmsr
    or $(1 << 8), %eax
    wrmsr

    /* Enable Paging (CR0 bit 31) and Protection (bit 0) */
    mov %cr0, %eax
    or $(1 << 31), %eax
    or $1, %eax
    mov %eax, %cr0

    /* Load 64-bit GDT and far jump into 64-bit Long Mode */
    lgdt gdt64_ptr
    ljmp $0x08, $long_mode_start
.size _start, . - _start

/* =========================================================================
 * 64-bit Long Mode Entry
 * ========================================================================= */
.code64
long_mode_start:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs

    lea boot_stack_top(%rip), %rsp
    and $-16, %rsp

    /* Pass (mb2_magic, mb2_info) to Quds kmain() */
    mov saved_mb2_magic(%rip), %rdi
    mov saved_mb2_info(%rip), %rsi
    call kmain

.halt_loop:
    cli
    hlt
    jmp .halt_loop

/* =========================================================================
 * Hardware Preemptive Timer Interrupt (IRQ0, Vector 32)
 * Saves full GPR context on interrupted task's stack, calls
 *   uint64_t sched_on_timer_tick(uint64_t current_rsp)
 * switches RSP to returned task stack, restores next task's GPRs, iretq!
 * ========================================================================= */
.macro PUSH_ALL_GPRS
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
.endm

.macro POP_ALL_GPRS
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
.endm

.global irq0_stub
irq0_stub:
    PUSH_ALL_GPRS
    mov %rsp, %rdi
    call sched_on_timer_tick
    mov %rax, %rsp
    POP_ALL_GPRS
    iretq

.global irq1_stub
irq1_stub:
    PUSH_ALL_GPRS
    call hw_irq1_keyboard
    POP_ALL_GPRS
    iretq

.global irq12_stub
irq12_stub:
    PUSH_ALL_GPRS
    call hw_irq12_mouse
    POP_ALL_GPRS
    iretq

.global irq_master_spurious
irq_master_spurious:
    PUSH_ALL_GPRS
    call hw_irq_spurious_master
    POP_ALL_GPRS
    iretq

.global irq_slave_spurious
irq_slave_spurious:
    PUSH_ALL_GPRS
    call hw_irq_spurious_slave
    POP_ALL_GPRS
    iretq

.global exc_default_stub
exc_default_stub:
    cli
    PUSH_ALL_GPRS
    mov %rsp, %rdi
    call hw_exception_panic
1:
    hlt
    jmp 1b

/* =========================================================================
 * External Application Syscall Gate (int $0x80)
 * Passes saved GPR frame pointer in %rdi to hw_syscall_dispatch(),
 * writes return value back into saved %rax slot (112(%rsp)), and iretq.
 * ========================================================================= */
.global syscall80_stub
syscall80_stub:
    PUSH_ALL_GPRS
    mov %rsp, %rdi
    call hw_syscall_dispatch
    mov %rax, 112(%rsp)
    POP_ALL_GPRS
    iretq

/* =========================================================================
 * Low-level CPU Instructions Exposed to Kernel HAL
 * ========================================================================= */
.global hw_load_idt_asm
hw_load_idt_asm:
    lidt (%rdi)
    ret

.global hw_sti_asm
hw_sti_asm:
    sti
    ret

.global hw_cli_asm
hw_cli_asm:
    cli
    ret

.global hw_hlt_asm
hw_hlt_asm:
    hlt
    ret

.section .note.GNU-stack,"",@progbits
