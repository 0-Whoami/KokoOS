# Porting and hardware acceleration

Porting KokoOS means implementing the CPU architecture contract
(`kernel/include/arch.h`) and, for embedded boards, the board timer and startup
contracts (`boards/<board>/`).

## Porting boundaries

1. [`kernel/include/arch.h`](../../kernel/include/arch.h) declares CPU,
   monotonic counter, one-shot deadline, and atomic idle operations.
2. `kernel/arch/<arch>/` implements CPU context, interrupt masking, and wait
   mechanics.
3. `boards/<board>/` supplies toolchain/config defaults (`config.mk`), linker
   script (`memory.ld` / `sections.ld`), reset startup (`startup.c`), and
   board timer hardware (`timer.c`).

## Architecture contract

| Function | Responsibility |
|---|---|
| `arch_init()` | Initialize timer, interrupt priorities, FPU/MPU, and lock state |
| `arch_stack_init()` | Build initial task frame calling `entry(arg)` -> `on_exit(ret)` |
| `arch_start_first_task()` | Launch first task |
| `arch_switch_context()` | Switch context (host) or pend PendSV (ARM) |
| `arch_yield()` | Request deferred reschedule |
| `arch_irq_lock()` / `arch_irq_unlock()` | Nested interrupt critical sections |
| `arch_counter_read()` | Read 64-bit monotonic counter in `COUNTER_HZ` units |
| `arch_deadline_set()` / `arch_deadline_disable()` | Arm or disarm one-shot deadline wakeup |
| `arch_deadline_pending()` | Check pending timer wakeup before idle sleep |
| `arch_idle_wait()` | Atomically unmask interrupts and wait for wakeup |
| `arch_stop_scheduler()` | Halt CPU or return to host boot context |
| `arch_prepare_next_task()` | Save outgoing SP and apply MPU/stack guard |

### ARMv7E-M and MPS2-AN386 timer backend

In default tickless mode (`ENABLE_PERIODIC_TICK=0`),
[`boards/armv7em_qemu/timer.c`](../../boards/armv7em_qemu/timer.c) uses the
MPS2-AN386 CMSDK APB Dual-Timer (`DualTimer_Handler`, IRQ 10 in
[`boards/armv7em_qemu/startup.c`](../../boards/armv7em_qemu/startup.c)):
Timer 1 runs as a free-running 32-bit wrap counter extended to 64 bits via
`wrap_epoch`, and Timer 2 runs as a one-shot countdown timer with `/1`, `/16`,
or `/256` prescaling.

`arch_idle_wait()` in
[`kernel/arch/arm/armv7em/arch.c`](../../kernel/arch/arm/armv7em/arch.c) holds
`PRIMASK=1` while dropping `BASEPRI=0`, verifies `!arch_deadline_pending()`,
executes `dsb; wfi`, and restores `BASEPRI=KERNEL_IRQ_PRIO` before `cpsie i`.

## Hardware acceleration

`kernel/include/accel.h` selects `accel_crc32()`, `accel_copy()`, and
`accel_dot_i16()` at compile time via `HAS_CRC`, `CRC32_FAST`, `HAS_DMA`, and
`HAS_DSP`.

**Previous:** [OS APIs and drivers](../reference/OS-API-Reference.md) |
**Next:** [Codebase reading guide](../guide/Reading-Guide.md)
