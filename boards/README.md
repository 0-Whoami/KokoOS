# Board Support Packages (`boards/`)

Board manifests, hardware definitions, linker scripts, and target startup/timer code live under `boards/<target>/`, sharing target-agnostic section input lists under `boards/common/`.

## Files

- `boards/common/sections_ro.ld` — Shared read-only `.init.*` (`SORT_BY_NAME`), `.devices`, `.apps`, `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, and `.app_wake` linker sections.
- `boards/common/sections_bss.ld` — Shared `.bss.app_stacks` and ordered `.bss.tcbs.0` (host idle; empty on ARM MSP-idle) / `SORT_BY_NAME(.bss.tcbs.p*)` (Profile S) / `.bss.tcbs.1*` (Profile G) / `.bss.tcbs.2*` (dynamic) sections with linker `ASSERT`s guarding `<= 32` total slots and uniform TCB stride.
- `boards/host/board.mk` — Host target settings (`BOARD_HW := uart timer`, `COUNTER_HZ`, `DEFAULT_STACK_SIZE`, etc.) and `HOST_KEYS`.
- `boards/host/include/board/tty.h` — Host board TTY declarations (`host_tty_read`, `host_tty_write`).
- `boards/host/sections.ld` — Host ELF `.os_ro` / `.os_bss` `INSERT AFTER .data/.bss` script pulling in `sections_{ro,bss}.ld` and discarding `.discard.prio`.
- `boards/host/src/tty_host.c`, `boards/host/src/tty_host.h` — Host STDIN/STDOUT console bridge.
- `boards/armv7em_qemu/board.mk` — ARM Cortex-M4 MPS2-AN386 target flags (`BOARD_HW := uart timer`, `HAS_FPU ?= 0` deriving `-mfloat-abi=soft`, or `-mfpu=fpv4-sp-d16 -mfloat-abi=hard` when `HAS_FPU=1`), defaults, and `BOARD_KEYS`.
- `boards/armv7em_qemu/include/board/tty.h` — MPS2 UART0 register addresses and clock constants.
- `boards/armv7em_qemu/link.ld` — Flash/RAM memory map (`.os_ro`, `.os_bss`, `/DISCARD/` `.discard.prio`) plus ARM-only `ASSERT`s (vector table at `ORIGIN(FLASH)`, 8-byte `_estack`, >=1024 B MSP margin).
- `boards/armv7em_qemu/src/startup.c` — Trimmed vector table (`isr_vector[]`: `64 B` w/o timers, `108 B` w/ timers), `Reset_Handler()` (skips `.data` copy when `_sdata == _edata`), and fault handlers.
- `boards/armv7em_qemu/src/timer.c` — 32-bit free-running CMSDK Dual-Timer 1 (`TIMER1`) monotonic counter + one-shot `TIMER2` (`DualTimer_Handler`) deadline backend.
- `boards/armv6m_qemu/board.mk` — ARMv6-M (Cortex-M0/M0+) QEMU MPS2-AN386 target flags (`ARM_CPU ?= cortex-m0`, valid: `cortex-m0`, `cortex-m0plus`; `HAS_FPU := 0`, `HAS_MPU ?= 0`), defaults, and `BOARD_KEYS`.
- `boards/armv6m_qemu/include/board/tty.h` — MPS2 UART0 register addresses and clock constants for `armv6m_qemu`.
- `boards/armv6m_qemu/link.ld` — Flash/RAM memory map reusing `boards/common/sections_{ro,bss}.ld` with ARM alignment/stack `ASSERT`s.
- `boards/armv6m_qemu/src/startup.c` — ARMv6-M vector table (slot 4 reserved, no `MemManage`/`BusFault`/`UsageFault`/`DebugMon`), `Reset_Handler()`, and default fault handlers.
- `boards/armv6m_qemu/src/timer.c` — CMSDK Dual-Timer 1/2 backend for ARMv6-M using `NVIC_ISPR0` instead of `NVIC_STIR`.
