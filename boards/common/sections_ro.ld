        . = ALIGN(4);
        __start_init = .;
        KEEP(*(SORT_BY_NAME(.init.*)))
        __stop_init = .;

        . = ALIGN(4);
        __start_devices = .;
        KEEP(*(.devices))
        __stop_devices = .;

        . = ALIGN(4);
        __start_apps = .;
        KEEP(*(.apps))
        __stop_apps = .;

        . = ALIGN(4);
        __start_app_init = .;
        KEEP(*(.app_init))
        __stop_app_init = .;

        . = ALIGN(4);
        __start_app_exit = .;
        KEEP(*(.app_exit))
        __stop_app_exit = .;

        . = ALIGN(4);
        __start_app_event = .;
        KEEP(*(.app_event))
        __stop_app_event = .;

        . = ALIGN(4);
        __start_app_sleep = .;
        KEEP(*(.app_sleep))
        __stop_app_sleep = .;

        . = ALIGN(4);
        __start_app_wake = .;
        KEEP(*(.app_wake))
        __stop_app_wake = .;
