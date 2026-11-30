/* Linker script for ARMv7E-M (QEMU MPS2-AN385 / Cortex-M4) */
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
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)

        . = ALIGN(8);
        __start_init_1 = .;
        KEEP(*(.init_1))
        __stop_init_1 = .;

        __start_init_2 = .;
        KEEP(*(.init_2))
        __stop_init_2 = .;

        __start_init_3 = .;
        KEEP(*(.init_3))
        __stop_init_3 = .;

        . = ALIGN(8);
        __start_devices = .;
        KEEP(*(.devices))
        __stop_devices = .;

        . = ALIGN(8);
        __start_apps = .;
        KEEP(*(.apps))
        __stop_apps = .;
    } > FLASH

    .data : ALIGN(4)
    {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
