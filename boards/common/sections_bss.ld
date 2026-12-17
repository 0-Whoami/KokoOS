        . = ALIGN(32);
        __start_app_stacks = .;
        KEEP(*(.bss.app_stacks))
        __stop_app_stacks = .;

        . = ALIGN(16);
        __start_app_tcbs = .;
        KEEP(*(.bss.app_tcbs))
        __stop_app_tcbs = .;
