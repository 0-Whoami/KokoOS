/* Linker script for ARMv7E-M (QEMU MPS2-AN386 / Cortex-M4) */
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

        . = ALIGN(8);
        __start_app_init = .;
        KEEP(*(.app_init))
        __stop_app_init = .;

        . = ALIGN(8);
        __start_app_exit = .;
        KEEP(*(.app_exit))
        __stop_app_exit = .;

        . = ALIGN(8);
        __start_app_event = .;
        KEEP(*(.app_event))
        __stop_app_event = .;

        . = ALIGN(8);
        __start_app_sleep = .;
        KEEP(*(.app_sleep))
        __stop_app_sleep = .;

        . = ALIGN(8);
        __start_app_wake = .;
        KEEP(*(.app_wake))
        __stop_app_wake = .;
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
        . = ALIGN(32);
        __start_app_stacks = .;
        KEEP(*(.bss.app_stacks))
        __stop_app_stacks = .;

        . = ALIGN(16);
        __start_app_tcbs = .;
        KEEP(*(.bss.app_tcbs))
        __stop_app_tcbs = .;

        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
