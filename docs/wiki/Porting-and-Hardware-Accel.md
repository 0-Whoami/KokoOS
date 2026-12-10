# Chapter 6: Porting & Hardware Acceleration

KokoOS separates CPU/board specifics from the scheduler behind two compile-time boundaries: `kernel/include/arch.h` (the CPU abstraction) and `kernel/include/accel.h` (zero-overhead hardware acceleration).

---

## 1. Porting to a New CPU Architecture (`kernel/include/arch.h`)

To add a new CPU architecture, create `kernel/arch/<arch>/` and implement every function declared in `kernel/include/arch.h`. The scheduler in `kernel/src/sched.c` never touches hardware registers directly.

### Complete `arch.h` Contract

| Function                      | Exact Signature                                                                                                            | Required Behavior                                                                                                                                                                                               |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `arch_init`                   | `void arch_init(void)`                                                                                                     | Configure system tick timer (`TICK_HZ`) and interrupt priorities (e.g., PendSV lowest, SysTick above PendSV).                                                                                                   |
| `arch_stack_init`             | `uint32_t *arch_stack_init(void *stack_base, size_t stack_bytes, void (*entry)(void *), void *arg, void (*on_exit)(void))` | Build an initial exception/context frame at the top of `[stack_base, stack_base + stack_bytes)` so restoring it enters `entry(arg)` with link register (`LR`) set to `on_exit`. Return the initial `stack_ptr`. |
| `arch_start_first_task`       | `void arch_start_first_task(uint32_t *first_sp)`                                                                           | Load `first_sp` and enter Thread mode for the first task. (On `TARGET_HOST`, returns once `arch_stop_scheduler()` is called.)                                                                                   |
| `arch_switch_context`         | `void arch_switch_context(uint32_t **from_sp, uint32_t *to_sp)`                                                            | Save outgoing task context to `*from_sp` and switch to `to_sp` (or pend PendSV on ARM).                                                                                                                         |
| `arch_yield`                  | `void arch_yield(void)`                                                                                                    | Trigger a synchronous or deferred reschedule.                                                                                                                                                                   |
| `arch_prepare_next_task`      | `uint32_t *arch_prepare_next_task(uint32_t *current_sp)`                                                                   | Weak default in `arch/`, overridden by `sched.c`. Saves `current_sp` and returns the next runnable task's `stack_ptr` for PendSV.                                                                               |
| `arch_irq_lock`               | `uint32_t arch_irq_lock(void)`                                                                                             | Disable preemptive interrupts/signals and return the prior interrupt mask key.                                                                                                                                  |
| `arch_irq_unlock`             | `void arch_irq_unlock(uint32_t key)`                                                                                       | Restore interrupt/signal state from a prior `arch_irq_lock()` key.                                                                                                                                              |
| `arch_idle_sleep`             | `void arch_idle_sleep(uint32_t ticks)`                                                                                     | Enter low-power wait (e.g., `wfi`) for up to `ticks` ticks.                                                                                                                                                     |
| `arch_tick_now`               | `uint32_t arch_tick_now(void)`                                                                                             | Return monotonically increasing tick count.                                                                                                                                                                     |
| `arch_stop_scheduler`         | `_Noreturn void arch_stop_scheduler(void)`                                                                                 | Host-only: return control to the boot context when no user tasks remain.                                                                                                                                        |
| `arch_count_trailing_zeros32` | `static inline uint32_t arch_count_trailing_zeros32(uint32_t mask)`                                                        | Provided inline in `arch.h` via `__builtin_ctz(mask)` for non-zero `mask`.                                                                                                                                      |

---

## 2. Adding a New Board (`boards/<board>/`)

1. **`boards/<board>/config.mk`**:
   - Set `CPU_ARCH` (maps to `kernel/arch/$(CPU_ARCH)/`), toolchain binaries (`CC`, `CXX`, `AS`, `AR`, `OBJCOPY`, `SIZE`), flags (`CFLAGS`, `CXXFLAGS`, `ASFLAGS`, `LDFLAGS`, `HAL_CFLAGS`), `LDSCRIPT`, and `OUT_BIN`.
   - Set `?=` defaults for all 22 `CONFIG_KEYS` (respecting `MAX_TASKS <= 254`, `0 <= MAX_DYNAMIC_TASKS < MAX_TASKS`, `IDLE_STACK_SIZE >= 256`, `DEFAULT_STACK_SIZE >= 512`).
2. **Linker Script (`boards/<board>/memory.ld` or `sections.ld`)**:
   - Preserve `.isr_vector` (if bare-metal).
   - Wrap `.init_1`, `.init_2`, `.init_3`, `.devices`, `.apps`, `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, and `.app_wake` with `ALIGN(8)`, `KEEP(...)`, and `__start_*` / `__stop_*` symbols.
   - Inside `.bss (NOLOAD)` (or `INSERT AFTER .bss`), place `.bss.app_tcbs` (`ALIGN(8)`) and `.bss.app_stacks` (`ALIGN(16)`) with `KEEP(...)` and `__start_*` / `__stop_*` symbols.
3. **Startup (`boards/<board>/startup.c`)**:
   - Define `isr_vector`, copy `.data` (`_sidata` -> `_sdata.._edata`), zero `.bss` (`_sbss.._ebss`), and call `os_boot()`.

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
make MAX_DYNAMIC_TASKS=0 MAX_FILES=0 ENABLE_SLEEP_HOOKS=0 ENABLE_EVENTS=0 \
     ENABLE_TASK_JOIN=0 ENABLE_TASK_ERRNO=0 ENABLE_CONDVAR=0 ENABLE_PRINTF_64=0
nm --defined-only build/host/os | grep -E 'app_notify_sleep|app_broadcast_event|dyn_tasks|fd_table'
objdump -d build/host/libkernel.a
make size
```

Under `-ffunction-sections -fdata-sections` and `-Wl,--gc-sections`, disabled hooks, disabled pools (`MAX_DYNAMIC_TASKS=0`, `MAX_FILES=0`), and unreferenced helpers are completely absent from the linked binary.

---

**Previous:** [Chapter 5: OS API & Driver Reference](./OS-API-Reference.md) | **Next:** [Chapter 7: Codebase Reading Guide](./Reading-Guide.md)
