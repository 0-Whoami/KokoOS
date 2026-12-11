# Chapter 6: Porting & Hardware Acceleration

KokoOS separates CPU/board specifics from the scheduler behind two compile-time boundaries: `kernel/include/arch.h` (the CPU abstraction) and `kernel/include/accel.h` (zero-overhead hardware acceleration).

---

## 1. Porting to a New CPU Architecture (`kernel/include/arch.h`)

To add a new CPU architecture, create `kernel/arch/<arch>/` and implement every function declared in `kernel/include/arch.h`. The scheduler in `kernel/src/sched.c` never touches hardware registers directly.

### Complete `arch.h` Contract

| Function                      | Exact Signature                                                                                                            | Required Behavior                                                                                                                                                                                               |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `arch_init`                   | `void arch_init(void)`                                                                                                     | Configure system tick timer (`TICK_HZ`), interrupt priorities (PendSV/SysTick lowest), and (on ARM when `HAS_MPU=1`) enable `MEMFAULTENA` in `SCB_SHCSR` + `MPU_CTRL` (`PRIVDEFENA \| ENABLE`). |
| `arch_stack_init`             | `uint32_t *arch_stack_init(void *stack_base, size_t stack_bytes, void *(*entry)(void *), void *arg, void (*on_exit)(void *))` | Build an initial exception/context frame at the top of `[stack_base, stack_base + stack_bytes)` so restoring it enters `entry(arg)` with link register (`LR`) set to `on_exit`. Return the initial `stack_ptr`. |
| `arch_start_first_task`       | `void arch_start_first_task(uint32_t *first_sp)`                                                                           | Load `first_sp` and enter Thread mode for the first task. (On `TARGET_HOST`, returns once `arch_stop_scheduler()` is called.)                                                                                   |
| `arch_switch_context`         | `void arch_switch_context(uint32_t **from_sp, uint32_t *to_sp)`                                                            | Save outgoing task context to `*from_sp` and switch to `to_sp` (or pend PendSV on ARM).                                                                                                                         |
| `arch_yield`                  | `void arch_yield(void)`                                                                                                    | Trigger a synchronous or deferred reschedule.                                                                                                                                                                   |
| `arch_prepare_next_task`      | `uint32_t *arch_prepare_next_task(uint32_t *current_sp)`                                                                   | Weak default in `arch/`, overridden by `sched.c`. Invoked by `PendSV_Handler` when `HAS_MPU \|\| ENABLE_STACK_GUARD` to save `current_sp`, commit `sched_pending_next_task`, update MPU/stack guard, and return the next `stack_ptr`. |
| `arch_irq_lock`               | `uint32_t arch_irq_lock(void)`                                                                                             | Mask preemptive interrupts/signals (on ARMv7E-M, raises `BASEPRI` to `KERNEL_IRQ_PRIO`) and return the prior state key.                                                                                         |
| `arch_irq_unlock`             | `void arch_irq_unlock(uint32_t key)`                                                                                       | Restore interrupt/signal state (`BASEPRI` on ARMv7E-M) from a prior `arch_irq_lock()` key.                                                                                                                      |
| `arch_idle_sleep`             | `void arch_idle_sleep(uint32_t ticks)`                                                                                     | Enter low-power wait (e.g., `wfi`) for up to `ticks` ticks.                                                                                                                                                     |
| `arch_tick_now`               | `uint32_t arch_tick_now(void)`                                                                                             | Return monotonic tick count.                                                                                                                                                                                    |
| `arch_stop_scheduler`         | `_Noreturn void arch_stop_scheduler(void)`                                                                                 | Host-only: return to boot context when no user tasks remain; `wfi` loop on ARM.                                                                                                                                 |
| `arch_stack_guard_init`       | `void arch_stack_guard_init(void *stack_base, size_t stack_bytes)`                                                         | (`#if ENABLE_STACK_GUARD`) Write canary word `0xA5A55A5Au` at the stack guard address.                                                                                                                          |
| `arch_stack_guard_check`      | `int arch_stack_guard_check(const void *stack_base, const uint32_t *stack_ptr)`                                            | (`#if ENABLE_STACK_GUARD`) Return non-zero if the `0xA5A55A5Au` canary (and `stack_ptr > guard` on ARM) is intact.                                                                                              |
| `arch_mpu_set_stack_guard`    | `void arch_mpu_set_stack_guard(const void *stack_base)`                                                                    | (`#if HAS_MPU && TARGET_ARMV7EM`) Align `stack_base` up to 32 bytes and program ARMv7E-M MPU region 7 as a 32-byte No-Access guard.                                                                           |
| `arch_count_trailing_zeros32` | `static inline uint32_t arch_count_trailing_zeros32(uint32_t mask)`                                                        | Provided inline in `arch.h` via `__builtin_ctz(mask)` for non-zero `mask`.                                                                                                                                      |

### ARMv7E-M `BASEPRI` Fast-Path, Stack Guard & MPU (`kernel/arch/arm/armv7em/`)

- **Zero-latency high-priority ISRs (`KERNEL_IRQ_PRIO`)**: `arch_irq_lock()` / `arch_irq_unlock()` and `PendSV_Handler` mask interrupts via `BASEPRI` at `KERNEL_IRQ_PRIO` (default `0x80`, `_Static_assert` in `[0x10, 0xE0]` and 4-bit aligned) rather than `PRIMASK`. Hardware ISRs with numerical priority `< KERNEL_IRQ_PRIO` never wait on kernel critical sections or context switches.
- **Inline `PendSV_Handler` fast-path (`context.S`)**: When `!(HAS_MPU || ENABLE_STACK_GUARD)`, `PendSV_Handler` saves/restores registers and swaps `sched_current_task` / `sched_pending_next_task` directly in assembly (guaranteed safe by `_Static_assert(offsetof(task_t, stack_ptr) == 0)` in `kernel/src/sched.c`) with zero C call overhead. When `HAS_MPU || ENABLE_STACK_GUARD` is active, `PendSV_Handler` calls `arch_prepare_next_task(psp)`.
- **Software stack guard (`ENABLE_STACK_GUARD=1`)**: Adds `void *stack_base` to `task_t`, writes `0xA5A55A5Au` via `arch_stack_guard_init()`, and checks it in `sched_reschedule_locked()` (`!HAS_MPU`) and `arch_prepare_next_task()` (`PendSV`), invoking weak `sched_on_stack_overflow(task_t *task)` on failure.
- **Hardware MPU guard (`HAS_MPU=1`, `TARGET_HOST == 0`)**: Aligns task stacks to `32` bytes (`STACK_ALIGN=32` / `APP_STACK_ALIGN=32`), enables `MEMFAULTENA` + `MPU_CTRL` (`PRIVDEFENA | ENABLE`), routes vector slot 4 to weak `MemManage_Handler` in `boards/armv7em_qemu/startup.c`, and reprograms MPU region 7 (`MPU_RBAR` / `MPU_RASR`) to a 32-byte No-Access window at `stack_base` via `arch_mpu_set_stack_guard()` in `sched_start()` and `arch_prepare_next_task()`.

---

## 2. Adding a New Board (`boards/<board>/`)

1. **`boards/<board>/config.mk`**:
   - Set `CPU_ARCH` (maps to `kernel/arch/$(CPU_ARCH)/`), toolchain binaries (`CC`, `CXX`, `AS`, `AR`, `OBJCOPY`, `SIZE`), flags (`CFLAGS`, `CXXFLAGS`, `ASFLAGS`, `LDFLAGS`, `HAL_CFLAGS`), `LDSCRIPT`, and `OUT_BIN`.
   - Set `?=` defaults for all 30 `CONFIG_KEYS` (respecting `MAX_TASKS <= 254`, `0 <= MAX_DYNAMIC_TASKS < MAX_TASKS`, `IDLE_STACK_SIZE >= 256`, `DEFAULT_STACK_SIZE >= 512`, `MAX_SPAWN_SLOTS >= 0`, `!(HAS_MPU && TARGET_HOST)`, and `KERNEL_IRQ_PRIO` in `[0x10, 0xE0]` 4-bit aligned).
2. **Linker Script (`boards/<board>/memory.ld` or `sections.ld`)**:
   - Preserve `.isr_vector` (if bare-metal).
   - Wrap `.init_1`, `.init_2`, `.init_3`, `.devices`, `.apps`, `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, and `.app_wake` with `ALIGN(8)`, `KEEP(...)`, and `__start_*` / `__stop_*` symbols.
   - Inside `.bss (NOLOAD)` (or `INSERT AFTER .bss`), place `.bss.app_tcbs` (`ALIGN(8)`) and `.bss.app_stacks` (`ALIGN(16)` in linker script; individual stacks align to `APP_STACK_ALIGN`: `32` when `HAS_MPU=1`, else `16`) with `KEEP(...)` and `__start_*` / `__stop_*` symbols.
3. **Startup (`boards/<board>/startup.c`)**:
   - Define `isr_vector` (including weak `MemManage_Handler` at slot 4 for `HAS_MPU=1`), copy `.data` (`_sidata` -> `_sdata.._edata`), zero `.bss` (`_sbss.._ebss`), and call `os_boot()`.

---

## 3. Zero-Overhead Hardware Acceleration (`kernel/include/accel.h`)

Hardware accelerators are selected **strictly at compile time** (`#if HAS_CRC`, `#if HAS_DMA`, `#if HAS_DSP`, `#if HAS_FPU`). There are no runtime capability structs, vtables, or branch checks.

| Primitive       | Signature                                                                 | When Flag is `1`                                                   | When Flag is `0`                                   |
| --------------- | ------------------------------------------------------------------------- | ------------------------------------------------------------------ | -------------------------------------------------- |
| `accel_crc32`   | `uint32_t accel_crc32(uint32_t seed, const void *data, size_t bytes)`     | Calls `arch_accel_crc32(seed, data, bytes)` (`HAS_CRC=1`).         | Expands inline to software CRC-32 (`0xEDB88320u`). |
| `accel_copy`    | `void accel_copy(void *dst, const void *src, size_t bytes)`               | Calls `arch_accel_copy(dst, src, bytes)` (`HAS_DMA=1`).            | Expands inline to `__builtin_memcpy`.              |
| `accel_dot_i16` | `int32_t accel_dot_i16(const int16_t *a, const int16_t *b, size_t count)` | Emits ARM `smlad` dual-MAC loop (`HAS_DSP=1 && TARGET_ARMV7EM=1`). | Expands inline to a scalar `int32_t` MAC loop.     |

---

## 4. Verifying Zero Overhead

You can prove that disabled hooks, pools, and unused helpers emit zero bytes in the final binary:

```sh
make MAX_DYNAMIC_TASKS=0 MAX_FILES=0 MAX_SPAWN_SLOTS=0 ENABLE_SLEEP_HOOKS=0 ENABLE_EVENTS=0 \
     ENABLE_TASK_JOIN=0 ENABLE_TASK_ERRNO=0 ENABLE_CONDVAR=0 ENABLE_PRINTF_64=0
nm --defined-only build/host/os | grep -E 'app_notify_sleep|app_broadcast_event|dyn_tasks|fd_table|spawn_slots'
objdump -d build/host/libkernel.a
make size
```

Under `-ffunction-sections -fdata-sections` and `-Wl,--gc-sections`, disabled hooks, disabled pools (`MAX_DYNAMIC_TASKS=0`, `MAX_FILES=0`), and unreferenced helpers are completely absent from the linked binary.

---

**Previous:** [Chapter 5: OS API & Driver Reference](../reference/OS-API-Reference.md) | **Next:** [Chapter 7: Codebase Reading Guide](../guide/Reading-Guide.md)
