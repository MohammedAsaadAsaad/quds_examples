ENTRY(_start)

SECTIONS
{
    /* External QudsOS application address space (isolated from kernel at 0x100000) */
    . = 0x00800000;

    .text ALIGN(4K) :
    {
        *(.text.entry)
        *(.text*)
    }

    .rodata ALIGN(4K) :
    {
        *(.rodata*)
    }

    .data ALIGN(4K) :
    {
        *(.data*)
    }

    .bss ALIGN(4K) :
    {
        *(COMMON)
        *(.bss*)
    }
}
