/*
 * Linker script for FreeRTOS on Cortex-A76 (AArch64)
 * Boot address: 0x80100000
 */

ENTRY(_start)

SECTIONS
{
    . = 0x80100000;
    __boot_start = .;

    .text : {
        KEEP(*(.text.boot))
        KEEP(*(.text.vector_table))
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    . = ALIGN(8);
    __bss_start = .;
    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)
    }
    . = ALIGN(8);
    __bss_end = .;

    . = ALIGN(16);
    . = . + 0x20000;            /* 128KB startup/EL1 exception stack */
    __stack_top = .;

    __end = .;
}
