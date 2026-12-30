/* Standalone QudsOS External ELF64 Entry Stub (_start -> app_main -> SYS_EXIT) */
.section .text.entry, "ax"
.code64
.global _start
.type _start, @function
_start:
    call app_main
    /* SYS_EXIT (num = 0) via int $0x80 */
    xor %rax, %rax
    int $0x80
1:
    hlt
    jmp 1b
.size _start, . - _start

.section .note.GNU-stack,"",@progbits
