# Porting and hardware acceleration

Porting KokoOS means implementing the CPU and board contracts that the kernel
and operating system assume. The scheduler owns task policy; the architecture
backend owns CPU state and interrupt mechanics. The board owns startup,
memory, toolchain, and hardware register access.

A port is complete only when the architecture implementation, board startup,
linker layout, configuration, and accelerator callbacks agree.

## Porting boundaries

The three implementation boundaries are:

1. `kernel/include/arch.h` declares CPU operations.
2. `kernel/arch/<arch>/` implements those operations.
3. `boards/<board>/` supplies toolchain, memory, startup, and target options.

The OS and kernel must not contain board-specific register addresses. The
ARMv7E-M implementation is the reference port. The host implementation is a
test and development port.

## Architecture contract

The required functions are:

| Function | Responsibility |
|---|---|
| `arch_init()` | Initialize timer, interrupt state, and CPU features |
| `arch_stack_init()` | Build an initial task context |
| `arch_start_first_task()` | Enter the first task |
| `arch_switch_context()` | Save and restore task contexts |
| `arch_yield()` | Request a scheduler switch |
| `arch_irq_lock()` | Enter a nested critical section |
| `arch_irq_unlock()` | Restore prior critical-section state |
| `arch_idle_sleep()` | Wait while no task is runnable |
| `arch_tick_now()` | Return monotonic ticks |
| `arch_stop_scheduler()` | Stop or return from the scheduler |
| `arch_prepare_next_task()` | Perform architecture-side switch preparation |

The architecture interface is in [`kernel/include/arch.h`](../../kernel/include/arch.h).

### Initialization

`arch_init()` runs from `sched_init()` before task creation. It must configure:

- the tick source and `TICK_HZ`;
- interrupt priority or preemption policy;
- any CPU feature that affects task context;
- stack-protection hardware if enabled.

ARMv7E-M sets PendSV and SysTick to lowest exception priority, configures
SysTick from `CPU_HZ / TICK_HZ`, and enables it. It enables FPU access and lazy
stacking for `HAS_FPU`. It enables MemManage and the MPU for `HAS_MPU`.

The host backend resets its critical-section nesting depth and records
`CLOCK_MONOTONIC` boot time.

### Initial task context

`arch_stack_init()` receives a stack base, byte count, entry, argument, and
exit callback. It must build a context that calls:

```text
entry(arg)
```

and then invokes `on_exit()` with the entry return value.

The scheduler does not allocate or reclaim this stack. The caller owns the
storage for its lifetime.

ARMv7E-M aligns the top to eight bytes and creates:

- xPSR with the Thumb bit set;
- entry in PC;
- `sched_task_exit()` in LR;
- R12, R3, R2, R1;
- argument in R0;
- `EXC_RETURN` when FPU support is enabled;
- zeroed R11-R4.

Host builds place `host_frame_t` at the aligned lower edge of the stack:

| Field | Purpose |
|---|---|
| `context` | POSIX `ucontext_t` |
| `entry` | Task entry function |
| `arg` | Entry argument |
| `on_exit` | Exit callback |

The host sets the fiber stack to the remaining bytes and uses a trampoline
because `makecontext()` accepts only integer arguments.

### First task and switching

`arch_start_first_task()` enters the initial context. ARM switches Thread mode
to PSP, clears BASEPRI, enables interrupts, restores the frame, and branches
to entry. Host swaps from `boot_context` into the first fiber.

The host switch is synchronous. ARM sets PendSV and defers the switch until
the exception handler:

1. saves R4-R11 and optional FPU registers;
2. raises BASEPRI to `KERNEL_IRQ_PRIO`;
3. stores the outgoing stack pointer;
4. selects `sched_pending_next_task`;
5. restores incoming registers and PSP;
6. restores the prior BASEPRI.

When MPU or stack guards are enabled, `PendSV_Handler` calls
`arch_prepare_next_task()` so the scheduler can validate the outgoing stack,
update the MPU region, and return the incoming stack pointer.

### Interrupt lock

`arch_irq_lock()` returns an opaque prior-state key. `arch_irq_unlock()` must
restore that exact state. Nested calls are supported.

ARM uses BASEPRI. `KERNEL_IRQ_PRIO` is constrained to `0x10` through `0xE0`
and aligned to 16. The mask blocks interrupts at or below the threshold while
leaving higher-priority interrupts active.

The host implementation uses `irq_depth`; cooperative fibers do not receive
asynchronous preemption.

### Tick and idle behavior

`arch_tick_now()` must return a monotonic 32-bit count. ARM uses
`sched_tick_count`; host derives ticks from `CLOCK_MONOTONIC`.

`arch_idle_sleep(ticks)` is called with interrupts unlocked:

- ARM executes `wfi`;
- host calls `clock_nanosleep()` for the requested interval.

The timer source must generate one interrupt or update per `TICK_HZ`. ARM
sets SysTick reload to `CPU_HZ / TICK_HZ - 1`.

`arch_stop_scheduler()` is non-returning. ARM loops on `wfi`; host restores
the saved bootstrap context.

## Stack protection

The optional guard API is:

```c
void arch_stack_guard_init(void *stack_base, size_t stack_bytes);
int arch_stack_guard_check(const void *stack_base,
                           const uint32_t *stack_ptr);
```

The guard is initialized after the initial context is built. The scheduler
checks it before switching. A failure calls `sched_on_stack_overflow()`.

ARM writes `0xA5A55A5A` at the aligned stack base and checks that the saved
stack pointer remains above it. Host writes the same canary immediately after
`host_frame_t`.

When `HAS_MPU` is enabled on ARM:

1. `arch_init()` enables the MPU and privileged default access;
2. `arch_mpu_set_stack_guard()` aligns the base upward to 32 bytes;
3. MPU region 7 becomes a 32-byte no-access region;
4. a MemManage fault invokes the stack-overflow hook and stops the scheduler.

`HAS_MPU` is not supported on the host.

## Board requirements

A board configuration supplies:

- `CPU_ARCH`;
- `CROSS_COMPILE` or `LLVM_TRIPLE`;
- CPU and ABI flags;
- linker script;
- output image name;
- target configuration defaults.

The ARM board uses `arm/armv7em`, `arm-none-eabi-`, and
`armv7em-none-eabihf`. It compiles for Cortex-M4 with hardware FPU and a
hard-float ABI.

The board startup must:

1. install a vector table;
2. initialize the stack pointer;
3. copy initialized data from load to run address;
4. clear `.bss`;
5. call `os_boot()`;
6. handle an unexpected return from `os_boot()`.

The ARM reference is
[`boards/armv7em_qemu/startup.c`](../../boards/armv7em_qemu/startup.c).

## Linker requirements

The board linker script must preserve and expose every registration table:

| Section | Boundary symbols |
|---|---|
| `.init_1` | `__start_init_1`, `__stop_init_1` |
| `.init_2` | `__start_init_2`, `__stop_init_2` |
| `.init_3` | `__start_init_3`, `__stop_init_3` |
| `.devices` | `__start_devices`, `__stop_devices` |
| `.apps` | `__start_apps`, `__stop_apps` |
| `.app_init` | `__start_app_init`, `__stop_app_init` |
| `.app_exit` | `__start_app_exit`, `__stop_app_exit` |
| `.app_event` | `__start_app_event`, `__stop_app_event` |
| `.app_sleep` | `__start_app_sleep`, `__stop_app_sleep` |
| `.app_wake` | `__start_app_wake`, `__stop_app_wake` |

Every range is half-open. The table is kept with `KEEP()`. The app TCB and
stack sections are placed in RAM and marked `NOLOAD` on host. The ARM script
places the tables in flash and app storage in `.bss`.

The ARM memory script defines 256 KiB flash at `0x00000000`, 128 KiB RAM at
`0x20000000`, and `_estack` at the end of RAM. `.data` has a flash load
address and RAM run address.

## Hardware acceleration

`kernel/include/accel.h` selects implementations at compile time.

| API | Enabled path | Fallback |
|---|---|---|
| `accel_crc32()` | `arch_accel_crc32()` with `HAS_CRC` | Bit loop or 16/256-entry table |
| `accel_copy()` | `arch_accel_copy()` with `HAS_DMA` | `__builtin_memcpy` |
| `accel_dot_i16()` | ARM `smlad` with `HAS_DSP && TARGET_ARMV7EM` | Scalar arithmetic |

The CRC-32 software variants use the reflected `0xEDB88320` polynomial.
`CRC32_FAST=1` uses a 64-byte nibble table; `CRC32_FAST=2` uses a 1 KiB byte
table.

`accel_copy()` requires non-overlapping ranges. Hardware callback blocking and
interrupt safety are implementation-specific. The current ARM board enables
DSP and uses `smlad`; CRC and DMA are disabled.

## Port verification

Verify a new port with:

1. task entry argument and exit callback;
2. higher-priority preemption;
3. equal-priority round-robin behavior;
4. nested IRQ locks;
5. sleep deadlines across tick wrap;
6. join and detach lifetime;
7. mutex wake and ownership recheck;
8. condition-variable reacquisition;
9. stack guard or MPU fault;
10. startup data copy and `.bss` clear;
11. linker table discovery;
12. timer rate at `TICK_HZ`;
13. accelerator callback behavior when enabled.

**Previous:** [OS APIs and drivers](../reference/OS-API-Reference.md) |
**Next:** [Codebase reading guide](../guide/Reading-Guide.md)
