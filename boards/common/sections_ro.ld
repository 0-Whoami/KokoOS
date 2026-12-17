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
