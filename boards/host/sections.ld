SECTIONS
{
    .init_1 : ALIGN(8) {
        __start_init_1 = .;
        KEEP(*(.init_1))
        __stop_init_1 = .;
    }
    .init_2 : ALIGN(8) {
        __start_init_2 = .;
        KEEP(*(.init_2))
        __stop_init_2 = .;
    }
    .init_3 : ALIGN(8) {
        __start_init_3 = .;
        KEEP(*(.init_3))
        __stop_init_3 = .;
    }
    .devices : ALIGN(8) {
        __start_devices = .;
        KEEP(*(.devices))
        __stop_devices = .;
    }
    .apps : ALIGN(8) {
        __start_apps = .;
        KEEP(*(.apps))
        __stop_apps = .;
    }
}
INSERT AFTER .data;
