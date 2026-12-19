# Board Support Packages (`boards/`)

Board manifests, hardware definitions, linker scripts, and target startup/timer code live under `boards/<target>/`, sharing target-agnostic section input lists under `boards/common/`.

## Files

- `boards/common/sections_ro.ld` — Shared read-only `.init.*` (`SORT_BY_NAME`), `.devices`, `.apps`, `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, and `.app_wake` linker sections.
- `boards/common/sections_bss.ld` — Shared `.bss.app_stacks` and ordered `.bss.tcbs.0` (idle) / `.bss.tcbs.1*` (static) / `.bss.tcbs.2*` (dynamic) sections with linker `ASSERT`s guarding idle presence, <=32 total slots, and uniform TCB stride.
- `boards/host/board.mk` — Host target settings (`COUNTER_HZ`, `DEFAULT_STACK_SIZE`, etc.) and `HOST_KEYS`.
- `boards/host/include/board/tty.h` — Host board TTY declarations (`host_tty_read`, `host_tty_write`).
- `boards/host/sections.ld` — Host ELF `INSERT AFTER .data/.bss` script pulling in `sections_{ro,bss}.ld`.
- `boards/host/src/tty_host.c`, `boards/host/src/tty_host.h` — Host STDIN/STDOUT console bridge.
- `boards/armv7em_qemu/board.mk` — ARM Cortex-M4 MPS2-AN386 target flags (`-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard`), defaults, and `ARMV7EM_KEYS`.
- `boards/armv7em_qemu/include/board/tty.h` — MPS2 UART0 register addresses and clock constants.
- `boards/armv7em_qemu/link.ld` — Flash/RAM memory map plus ARM-only `ASSERT`s (vector table at `ORIGIN(FLASH)`, 8-byte `_estack`, >=1024 B MSP margin).
- `boards/armv7em_qemu/src/startup.c` — Vector table (`isr_vector[]`), `Reset_Handler()` `.data`/`.bss` init, and fault handlers.
- `boards/armv7em_qemu/src/timer.c` — 32-bit free-running CMSDK Dual-Timer 1 (`TIMER1`) monotonic counter + one-shot `TIMER2` (`DualTimer_Handler`) deadline backend.
