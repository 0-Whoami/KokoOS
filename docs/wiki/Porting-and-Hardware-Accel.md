# Porting and Hardware Acceleration

## Porting to a New CPU Architecture

Implement the interface in `kernel/include/arch.h` under `kernel/arch/<arch>/`:

1. `arch_init(void)` — Configure system tick timer and interrupt priorities.
2. `arch_stack_init(stack_base, stack_bytes, entry, arg, on_exit)` — Build the initial stack frame so returning from exception/context-switch enters `entry(arg)` with link register set to `on_exit`.
3. `arch_start_first_task(uint32_t *first_sp)` — Load the first task stack pointer and enter Thread mode.
4. `arch_switch_context` / `arch_yield` / `arch_prepare_next_task(current_sp)` — Save outgoing registers and return incoming `stack_ptr`.
5. `arch_irq_lock(void)` / `arch_irq_unlock(uint32_t key)` — Critical section protection.
6. `arch_idle_sleep(uint32_t ticks)` & `arch_tick_now(void)` — Low-power sleep and tick counter.

Add a board definition `boards/<board>/config.mk` and linker script (`KEEP(*(.init_1..3))`, `KEEP(*(.devices))`, `KEEP(*(.apps))`).

## Zero-Overhead Hardware Acceleration (`kernel/include/accel.h`)

Hardware accelerators are selected **strictly at compile time** (`#if HAS_CRC`, `#if HAS_DMA`, `#if HAS_DSP`, `#if HAS_FPU`). There are no runtime capability structs or function pointers.

- When `HAS_DSP=1` on `armv7em`, `accel_dot_i16` compiles inline to the ARM `smlad` dual-MAC instruction.
- When `HAS_DSP=0`, `accel_dot_i16` compiles directly to a tight scalar loop.
- When `HAS_CRC=1`, `accel_crc32` calls the architecture's hardware CRC unit (`arch_accel_crc32`). When `0`, it expands inline to the software CRC32 fallback.

## Verifying Zero Overhead

Inspect compiled symbol size and assembly after toggling feature flags:

```sh
make WITH_TEMPLATE=1 ENABLE_SLEEP_HOOKS=0
nm --defined-only build/host/os | grep app_
objdump -d build/host/libkernel.a
size build/host/libkernel.a build/host/libos.a
```

Disabled hooks (`app_notify_sleep`, `app_broadcast_event`) and unused accelerator helpers disappear completely from the linked binary under `--gc-sections`.
