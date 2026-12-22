# Porting and Hardware Backends

Porting KokoOS means implementing [`kernel/include/kernel/arch.h`](../../kernel/include/kernel/arch.h) under `kernel/arch/<arch>/` and board timer/TTY contracts ([`kernel/include/kernel/board.h`](../../kernel/include/kernel/board.h), `include/board/tty.h`), linker scripts, and startup code under `boards/<board>/`.

## Porting Boundaries

1. [`kernel/include/kernel/arch.h`](../../kernel/include/kernel/arch.h) declares the CPU-portable context, interrupt-masking, counter/deadline, idle wait, and stack-guard contract, pulling inline fast paths from `<arch_inline.h>` via `-Ikernel/arch/<arch>/include`.
2. [`kernel/include/kernel/board.h`](../../kernel/include/kernel/board.h) declares the kernel-called board hardware timer contract (`board_timer_init()`, `board_counter_read()`, `board_deadline_*()`).
3. `kernel/arch/<arch>/` implements architecture-specific context switching and inline helpers (such as [`kernel/arch/arm/armv7em/include/arch_inline.h`](../../kernel/arch/arm/armv7em/include/arch_inline.h) and [`kernel/arch/host/include/arch_inline.h`](../../kernel/arch/host/include/arch_inline.h)).
4. `boards/<board>/` provides `board.mk`, `include/board/tty.h`, linker script, startup code, and hardware timer driver.

## Architecture Contract

| Function | Responsibility |
|---|---|
| `arch_init()` | Initialize timer, exception priorities, FPU/MPU, and IRQ state |
| `arch_stack_init()` | Build initial task frame calling `entry(arg)` -> `on_exit(ret)` |
| `arch_start_first_task()` | Launch first task |
| `arch_switch_context()` | Switch context immediately (`host`) or via pending flag |
| `arch_yield()` | Request deferred PendSV reschedule on ARM |
| `arch_irq_lock()` / `arch_irq_unlock()` | Nested critical sections (`BASEPRI` on ARM, counter on host) |
| `arch_counter_read()` | Read `COUNTER_BITS`-wide monotonic counter in `COUNTER_HZ` units |
| `arch_deadline_set()` / `arch_deadline_disable()` | Arm or disarm one-shot deadline wakeup |
| `arch_deadline_pending()` | Check pending timer wakeup before idle `WFI` |
| `arch_idle_wait()` | Atomically unmask interrupts and wait for wakeup (`dsb; wfi` on ARM, `SYS_clock_nanosleep` or fake clock on host) |
| `arch_stop_scheduler()` | Halt CPU or return to host boot stack |

## ARMv7E-M & MPS2-AN386 Backend

- **PendSV Fast Path ([`kernel/arch/arm/armv7em/src/context.S`](../../kernel/arch/arm/armv7em/src/context.S)):** Loads consolidated `sched_ctx` (`{ current, pending }`) with one literal-pool load, narrows `BASEPRI` masking strictly to the `sched_ctx` swap, drops the trailing `isb` (keeping `isb` in `arch_irq_unlock()`), uses Thread-mode MSP idle (`EXC_RETURN = 0xFFFFFFF9`, `MSP = _estack` reset across idle↔task transitions), skips MPU overhead when `!(HAS_MPU || ENABLE_STACK_GUARD)`, and skips `lr`/FPU stacking when `HAS_FPU == 0`.
- **HAL ([`kernel/arch/arm/armv7em/src/arch.c`](../../kernel/arch/arm/armv7em/src/arch.c)):** Configures PendSV priority, FPU `CPACR`/`FPCCR`, optional MPU 32-byte stack guard region, and atomic `PRIMASK` `dsb; wfi; isb` inside `arch_idle_loop()` (never `wfi` inside `PendSV_Handler`).
- **Board Startup & Timer ([`boards/armv7em_qemu/src/startup.c`](../../boards/armv7em_qemu/src/startup.c), [`boards/armv7em_qemu/src/timer.c`](../../boards/armv7em_qemu/src/timer.c)):** Under `COUNTER_BITS=32` (default), CMSDK Timer 1 runs continuously as a free-running 32-bit up-counter (`~0u - TIMER1_VALUE`), avoiding interrupt-driven `wrap_epoch` handling while Timer 2 (`DualTimer_Handler`, IRQ 10) fires single-shot `/1`, `/16`, or `/256` prescaled countdowns.

## Host Backend (`x86_64` & Portable Fallback)

- [`kernel/arch/host/src/context_x86_64.S`](../../kernel/arch/host/src/context_x86_64.S) switches callee-saved SysV AMD64 registers (`rbp`, `rbx`, `r12`-`r15`) in ~140 ns roundtrip without `swapcontext()` syscalls.
- [`kernel/arch/host/src/arch.c`](../../kernel/arch/host/src/arch.c) falls back to `ucontext_t` on non-`x86_64` hosts and implements deterministic fake-clock hooks (`kernel/arch/host/include/arch_hooks.h`) for deadline-wrap testing.

**Previous:** [OS APIs and drivers](../reference/OS-API-Reference.md) |
**Next:** [Codebase reading guide](../guide/Reading-Guide.md)
