# Chapter 6: Porting & Hardware Acceleration

To run KokoOS on a new CPU, add the functions it needs to start and switch
[tasks](../glossary.md#task), then describe the board's memory. The CPU code
uses the [architecture interface](../glossary.md#architecture), and the board
selects memory regions and [linker sections](../glossary.md#linker-section).

## 1. Mental Model: CPU, Board, and OS

The OS and [scheduler](../glossary.md#scheduler) call `arch_*` functions. They
do not contain board-specific register addresses. An
[architecture backend](../glossary.md#architecture-backend) provides context
setup, [IRQ](../glossary.md#irq) control, [tick](../glossary.md#tick) time, idle
sleep, and stack protection. A board backend supplies
memory and toolchain configuration.

The three [hardware abstraction](../glossary.md#hardware-abstraction) boundaries
are:

1. `kernel/include/arch.h`: function contract for a CPU backend.
2. `kernel/arch/<arch>/`: implementation of the contract.
3. `boards/<board>/`: toolchain, memory, sections, and startup configuration.

## 2. Walkthrough: Add a CPU Architecture

Create `kernel/arch/<arch>/`. Implement the symbols declared by
`kernel/include/arch.h`, then select the backend through board configuration.

The [ARMv7E-M](../glossary.md#armv7e-m) backend in
`kernel/arch/arm/armv7em/` demonstrates the contract:

1. `arch_init()` configures [SysTick](../glossary.md#systick), interrupt priorities,
   and optional [MPU](../glossary.md#mpu) state.
2. `arch_stack_init()` frames the initial task registers.
3. `arch_start_first_task()` restores the first stack and enters task execution.
4. `arch_switch_context()` or `arch_yield()` requests a switch; ARM defers it to
   [PendSV](../glossary.md#pendsv).
5. `arch_idle_sleep()` enters low-power wait.
6. Optional [stack guard](../glossary.md#stack-guard) functions record and
   check a [canary](../glossary.md#canary).

The host backend instead stores [`ucontext_t`](../glossary.md#ucontext_t) state
in each stack buffer. It uses `swapcontext()` for
[context switches](../glossary.md#context-switch), `clock_nanosleep` for idle
sleep, and a [critical-section](../glossary.md#critical-section) nesting
counter for IRQ-locking behavior.

## 3. Walkthrough: Add a Board

Use `boards/host/sections.ld` or `boards/armv7em_qemu/memory.ld` as the layout
reference.

1. Set the CPU, toolchain, flags, [linker script](../glossary.md#linker-script),
   and output in board `config.mk`.
   Exact required key names and ranges are
   **Needs verification** in this unit because `boards/*/config.mk` was outside
   the approved source set.
2. Give the board linker script a `.isr_vector` for the ARM reset entry.
3. Preserve `.init_1`, `.init_2`, `.init_3`, `.devices` for each
   [device](../glossary.md#device), `.apps`, and all [app](../glossary.md#app)
   hook sections.
4. Export each `__start_*` and `__stop_*` boundary symbol.
5. Keep the app [TCB](../glossary.md#tcb) and stack sections as
   [NOLOAD](../glossary.md#noload) RAM.
6. Implement reset startup outside this chapter's verified source set:
   **Needs verification** for startup data copy, [BSS](../glossary.md#bss)
   clear, and `os_boot()` call.

## 4. Exact Specification

### 4.1 Architecture Contract

The declarations in `kernel/include/arch.h` are the source of the exact types.

| Function | Verified signature |
|---|---|
| `arch_init` | `void arch_init(void)` |
| `arch_stack_init` | `uint32_t *arch_stack_init(void *stack_base, size_t stack_bytes, void *(*entry)(void *), void *arg, void (*on_exit)(void *))` |
| `arch_start_first_task` | `void arch_start_first_task(uint32_t *first_sp)` |
| `arch_switch_context` | `void arch_switch_context(uint32_t **from_sp, uint32_t *to_sp)` |
| `arch_yield` | `void arch_yield(void)` |
| `arch_prepare_next_task` | `uint32_t *arch_prepare_next_task(uint32_t *current_sp)` |
| `arch_irq_lock` | `uint32_t arch_irq_lock(void)` |
| `arch_irq_unlock` | `void arch_irq_unlock(uint32_t key)` |
| `arch_idle_sleep` | `void arch_idle_sleep(uint32_t ticks)` |
| `arch_tick_now` | `uint32_t arch_tick_now(void)` |
| `arch_stop_scheduler` | `_Noreturn void arch_stop_scheduler(void)` |

Optional declarations are selected by [compile-time](../glossary.md#compile-time) flags:

| Function | Guard |
|---|---|
| `arch_stack_guard_init` | `ENABLE_STACK_GUARD` |
| `arch_stack_guard_check` | `ENABLE_STACK_GUARD` |
| `arch_mpu_set_stack_guard` | `HAS_MPU && TARGET_ARMV7EM` |

### 4.2 ARMv7E-M Implementation

The ARM backend uses [BASEPRI](../glossary.md#basepri) to mask
[kernel](../glossary.md#kernel)-level interrupts. `KERNEL_IRQ_PRIO` selects
the mask level. `PendSV_Handler` saves
and restores the task stack. It uses an inline [TCB](../glossary.md#tcb) pointer
swap when neither an [MPU](../glossary.md#mpu) nor software stack guard is active.
It calls `arch_prepare_next_task()` for MPU or guard-enabled builds.

For `HAS_FPU`, the initial frame and `PendSV_Handler` include floating-point
save state. Exact [FPU](../glossary.md#fpu) behavior **Needs verification** beyond the source comments
and assembly read for this unit.

When `ENABLE_STACK_GUARD` is active, the ARM backend writes a
[canary](../glossary.md#canary)
`0xA5A55A5A` at the aligned stack base, then checks that the saved
[stack pointer](../glossary.md#stack-pointer) is above the guard. When
`HAS_MPU` is active, `arch_mpu_set_stack_guard()` aligns
the stack base upward and programs MPU region 7 as a 32-byte no-access region.

### 4.3 Host Implementation

`kernel/arch/host/arch.c` verifies these host behaviors:

| Operation | Implementation |
|---|---|
| Stack context | 16-byte-aligned `ucontext_t` frame in the supplied stack |
| First task | `swapcontext(&boot_context, ...)` |
| Context switch | `swapcontext()` when contexts differ |
| IRQ lock | Nesting counter; no real signal mask |
| Tick clock | `CLOCK_MONOTONIC`, converted to `TICK_HZ` |
| Idle sleep | `clock_nanosleep(CLOCK_MONOTONIC, ...)` |
| Stop | `setcontext(&boot_context)` |

When stack guards are enabled on the host, the canary follows the host frame.
`arch_stack_guard_check()` reads it.

### 4.4 Verified Linker Sections

The host `SECTIONS` block exports the init, device, app, and hook boundaries.
The ARM script exports the same boundaries in `.text`, plus app TCB and stack
areas inside RAM `.bss`.

| Section | ARM placement | Host placement |
|---|---|---|
| Init, device, app, hook tables | `.text` | Inserted after `.data` |
| `.bss.app_stacks` | `.bss`, 32-byte `. = ALIGN(32)` | `NOLOAD`, alignment 16 |
| `.bss.app_tcbs` | `.bss`, alignment 8 | `NOLOAD`, alignment 8 |

### 4.5 Hardware Acceleration

**Needs verification:** This unit did not read `kernel/include/accel.h`,
`kernel/arch/*/accel.c`, or board acceleration implementations. Therefore, exact
acceleration primitives, feature flags, and fallback behavior are not specified
here. Add them in a follow-up unit after the approved source set includes those
files.

**Previous:** [Chapter 5: OS API & Driver Reference](../reference/OS-API-Reference.md) |
**Next:** [Chapter 7: Codebase Reading Guide](../guide/Reading-Guide.md)
