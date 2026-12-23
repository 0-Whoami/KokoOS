/* Linker script for ARMv6-M (QEMU MPS2-AN386 with Cortex-M0 / M0+) */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

ENTRY(Reset_Handler)

SECTIONS
{
    .text : ALIGN(4)
    {
        _svector = .;
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)

        INCLUDE sections_ro.ld
    } > FLASH

    .data : ALIGN(4)
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        INCLUDE sections_bss.ld

        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /DISCARD/ :
    {
        *(.discard.prio)
        *(.discard.*)
    }

    _estack = ORIGIN(RAM) + LENGTH(RAM);

    ASSERT(_svector == ORIGIN(FLASH), "ISR vector table must reside at ORIGIN(FLASH)")
    ASSERT((_estack % 8) == 0, "_estack must be 8-byte aligned")
    ASSERT(_ebss + 1024 <= _estack, "Insufficient RAM for MSP stack (need >= 1024 B)")
}
