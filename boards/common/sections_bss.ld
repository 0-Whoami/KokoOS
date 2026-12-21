        . = ALIGN(32);
        __start_app_stacks = .;
        KEEP(*(.bss.app_stacks))
        __stop_app_stacks = .;

        . = ALIGN(8);
        __start_tcbs = .;
        __start_tcbs_0 = .;
        KEEP(*(.bss.tcbs.0))
        __stop_tcbs_0 = .;
        KEEP(*(SORT_BY_NAME(.bss.tcbs.p*)))
        KEEP(*(SORT_BY_NAME(.bss.tcbs.1*)))
        KEEP(*(SORT_BY_NAME(.bss.tcbs.2*)))
        __stop_tcbs = .;

        ASSERT((__stop_tcbs - __start_tcbs) > 0, "No TCBs in .bss.tcbs.*");
        ASSERT((__stop_tcbs_0 == __start_tcbs_0) ||
               ((__stop_tcbs - __start_tcbs) <= (32 * (__stop_tcbs_0 - __start_tcbs_0))),
               "Total tasks exceed 32-bit allocator mask");
        ASSERT((__stop_tcbs_0 == __start_tcbs_0) ||
               (((__stop_tcbs - __start_tcbs) % ((__stop_tcbs_0 > __start_tcbs_0) ? (__stop_tcbs_0 - __start_tcbs_0) : 1)) == 0),
               "TCB section padding detected");
