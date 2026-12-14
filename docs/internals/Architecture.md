# Architecture and boot flow

KokoOS is a small [RTOS](../glossary.md#rtos) organized around three
responsibilities: applications describe work, operating-system services
connect those applications to devices and libraries, and the kernel manages
tasks and CPU state. The architecture boundary keeps hardware-specific
register access below the OS API.

The system is designed for fixed-memory embedded operation, but the same
source supports a Linux host target. The host backend uses POSIX fibers and
host I/O to run tests and applications. The ARMv7E-M backend uses a real
exception frame, SysTick, PendSV, BASEPRI, and optional MPU and FPU support.

## System boundaries

<figure>
  <img src="../assets/three-layer-boundary.svg"
       alt="Applications call operating-system APIs; the OS invokes kernel services and devices; architecture backends control CPU and hardware."
       width="720">
  <figcaption>Dependency boundaries between applications, OS services, and CPU-specific code.</figcaption>
</figure>

The layers have these responsibilities:

| Layer | Sources | Responsibilities | Dependencies |
|---|---|---|---|
| Applications | `apps/*/src`, `usr/include/sys/app.h` | Register entries, use OS APIs, own application state | Public OS and kernel headers |
| Operating system | `init/`, `fs/`, `drivers/`, `lib/libc/` | Boot, app discovery, descriptors, devices, freestanding library | Kernel APIs, public headers, target HAL |
| Kernel | `kernel/src/`, `kernel/include/` | Tasks, scheduling, synchronization, timers, errno | Architecture interface only |
| Architecture | `kernel/arch/`, `boards/` | Contexts, interrupts, timer, startup, memory layout | CPU and board hardware |

The kernel does not include application or OS headers. The OS may call kernel
APIs, but kernel code does not depend on the application registry or device
table. This separation lets the kernel build independently and lets the host
backend exercise scheduler behavior without an embedded board.

The main integration points are:

- [`init/main.c`](../../init/main.c) initializes the scheduler, runs initcalls,
  starts application entries, and enters the scheduler.
- [`fs/file.c`](../../fs/file.c) resolves names and descriptors to devices.
- [`kernel/src/sched.c`](../../kernel/src/sched.c) owns task and queue state.
- [`kernel/arch/host/arch.c`](../../kernel/arch/host/arch.c) supplies host
  fibers and monotonic time.
- [`kernel/arch/arm/armv7em/`](../../kernel/arch/arm/armv7em/) supplies ARM
  exception frames, context switching, timers, and interrupt locking.

## Boot and initialization

<figure>
  <img src="../assets/boot-flow.svg"
       alt="Reset or host main enters os_boot, initializes the scheduler, runs initcall levels and app hooks, creates auto-start tasks, and starts scheduling."
       width="720">
  <figcaption>Boot sequence implemented by reset startup and `os_boot()`.</figcaption>
</figure>

### Target entry

On the host, `main()` in `init/main.c` calls `os_boot()`. The host build
therefore enters KokoOS through the same OS initialization function as the
embedded build.

On ARMv7E-M, [`boards/armv7em_qemu/startup.c`](../../boards/armv7em_qemu/startup.c)
defines `Reset_Handler()`:

1. load `_sidata` into `_sdata` through `_edata`;
2. zero `_sbss` through `_ebss`;
3. call `os_boot()`;
4. if `os_boot()` returns, enter `default_handler()` indefinitely.

The vector table places `_estack` at the initial stack pointer and
`Reset_Handler` at reset. The startup code does not initialize a heap or
copy the application tables; the linker has already placed those tables in
flash and exported their boundaries.

### `os_boot()` sequence

`os_boot()` runs in this order:

1. `sched_init()` initializes architecture state, task slots, queues, the
   idle task, and the tick clock.
2. `run_init_range()` executes `.init_1`, the architecture initcall level.
3. `run_init_range()` executes `.init_2`, the driver level.
4. `run_init_range()` executes `.init_3`, the filesystem level.
5. When `ENABLE_APP_HOOKS` is enabled, execute `.app_init`.
6. Scan `.apps` and create detached static tasks for entries carrying
   `APP_ROLE_DAEMON` or `APP_ROLE_ONESHOT`.
7. Call `sched_start()`.

The initcall runner ignores a function's return value. It only invokes non-null
entries in the linker-defined half-open range. The same is true for
auto-start task creation: `os_boot()` ignores the return value from
`sched_task_create_static()`.

App role bits are not a general permission system:

- `APP_ROLE_DAEMON` and `APP_ROLE_ONESHOT` trigger boot startup;
- `APP_ROLE_APP` makes an entry visible to `app_list_launchable()`;
- `APP_ROLE_COMMAND` marks an entry as on-demand but does not gate
  `app_spawn()`;
- `APP_ROLE_SERVICE` describes a hook-driven entry.

An entry is auto-started only if it has a function, TCB, and stack. A
service entry normally has null task storage and is not started by this loop.

### Initial task arguments and exit

The `boot_entry_runner()` creates a local argument vector:

```text
argv[0] = entry->name
argv[1] = NULL
argc = 1
```

It calls the entry, then runs matching `.app_exit` hooks. The entry return
value is encoded as a `void *` and passed to `sched_task_exit()`.

When `app_spawn()` supplies custom arguments, `spawn_entry_runner()` copies
the entry, argc, and argv out of a reserved `spawn_slots[]` element, clears
the slot, invokes the entry, runs exit hooks, and returns the exit value.
The caller owns the argument strings and vector until the task consumes them.

## Linker registration

KokoOS uses linker sections to discover functions and descriptors without a
central runtime registry. Registration macros place objects in named input
sections. The linker script keeps the sections and exports start and stop
symbols.

| Section | Object | Producer | Consumer |
|---|---|---|---|
| `.init_1` | Architecture initcall | `INIT_CALL_1` | `os_boot()` |
| `.init_2` | Driver initcall | `INIT_CALL_2` | `os_boot()` |
| `.init_3` | Filesystem initcall | `INIT_CALL_3` | `os_boot()` |
| `.devices` | `device_t` | `DEVICE_DEFINE*` | `device_find()` |
| `.apps` | `app_entry_t` | `APP_DEFINE*`, `ENTRY_DEFINE*` | app lookup and boot startup |
| `.app_init` | App init callback | `APP_ON_INIT` | `os_boot()` |
| `.app_exit` | App exit hook | `APP_ON_EXIT`, `ENTRY_ON_EXIT` | `run_exit_hooks()` |
| `.app_event` | Event callback | `APP_ON_EVENT` | `app_broadcast_event()` |
| `.app_sleep` | Sleep callback | `APP_ON_SLEEP` | `app_notify_sleep()` |
| `.app_wake` | Wake callback | `APP_ON_WAKE` | `app_notify_wake()` |

The ranges are half-open: `__start_*` is included and `__stop_*` is excluded.
The ARM script places these tables in flash `.text`. The host script inserts
them after `.data`. Both scripts use `KEEP()` to prevent link-time garbage
collection from discarding registered objects.

The boundary symbols are:

- `__start_init_1` / `__stop_init_1`
- `__start_init_2` / `__stop_init_2`
- `__start_init_3` / `__stop_init_3`
- `__start_devices` / `__stop_devices`
- `__start_apps` / `__stop_apps`
- `__start_app_init` / `__stop_app_init`
- `__start_app_exit` / `__stop_app_exit`
- `__start_app_event` / `__stop_app_event`
- `__start_app_sleep` / `__stop_app_sleep`
- `__start_app_wake` / `__stop_app_wake`

The app TCB and stack sections are separate:

- `.bss.app_tcbs` contains static TCB objects;
- `.bss.app_stacks` contains aligned stack buffers.

The ARM script keeps both inside RAM `.bss`. The host script declares both
as `NOLOAD` sections after `.bss`. The app descriptor contains pointers to the
matching TCB and stack, but the linker does not infer that relationship; the
registration macro generates all three objects together.

## Memory ownership

<figure>
  <img src="../assets/static-memory-layout.svg"
       alt="Static memory groups for the idle task, application task control blocks and stacks, application descriptors, optional dynamic pools, and file and spawn storage."
       width="720">
  <figcaption>Conceptual grouping of fixed storage; exact placement is defined by the linker scripts.</figcaption>
</figure>

KokoOS does not allocate task, descriptor, or application storage from a heap.
The storage source is determined by the subsystem:

| Storage | Owner | Lifetime |
|---|---|---|
| `idle_task`, `idle_stack` | Kernel static state | Entire runtime |
| `task_slots[]` | Kernel static state | Entire runtime |
| `dyn_tasks[]`, `default_stacks[][]` | Kernel dynamic pool | Pooled until task reap |
| App TCBs and stacks | Linker-emitted static objects | Entire image; task slot reused |
| `.apps` descriptors | Linker-emitted static objects | Entire image |
| `spawn_slots[]` | `init/main.c` | Reserved until runner copies arguments |
| File descriptor table | `fs/file.c` | Entire runtime when `MAX_FILES > 0` |
| Device table | Linker-emitted `.devices` | Entire image |

The scheduler and OS use different ownership rules. A dynamic task's TCB and
default stack are returned to the pool when the task exits or is reaped. A
static app task's TCB and stack remain allocated in the image and can be reused
by a later spawn after the previous task exits.

The `spawn_slots[]` handoff is not a general argument allocator. It stores
pointer and count fields only. It does not copy argument strings. The caller
must keep the vector and strings alive until the spawned runner reads them.

### ARM memory map

[`boards/armv7em_qemu/memory.ld`](../../boards/armv7em_qemu/memory.ld) defines:

- flash: 256 KiB at `0x00000000`;
- RAM: 128 KiB at `0x20000000`;
- `_estack`: top of RAM.

The vector table, code, read-only data, and registration tables are placed in
flash. `.data` has a RAM run address and flash load address. `_sidata` is the
load address used by startup. `.bss` is `NOLOAD` and contains zero-initialized
objects, app stacks, and app TCBs.

The exact RAM usage is configuration-dependent. The largest fixed objects
include:

- `MAX_TASKS` task-slot pointers;
- one idle TCB and `IDLE_STACK_SIZE` bytes;
- `MAX_DYNAMIC_TASKS` TCBs and default stacks;
- ready queues and sleep-list state;
- app TCBs and stacks from every registered entry;
- descriptor storage when `MAX_FILES > 0`;
- spawn handoff records when `MAX_SPAWN_SLOTS > 0`.

The host linker script uses the host toolchain's default memory layout and
adds the registration and app-storage sections.

## Runtime execution

After `sched_start()`, control moves between tasks through the architecture
backend:

- The host backend stores `ucontext_t` in each task stack and calls
  `swapcontext()`.
- ARM saves R4-R11 and optional FPU registers to PSP, then PendSV restores
  the selected task.

The scheduler chooses the lowest-numbered non-empty priority. It uses
`ready_mask` to avoid scanning every priority. A higher-priority ready task
preempts the current task. Equal-priority tasks rotate only when
`SCHED_ROUND_ROBIN` is enabled.

The tick source updates `sched_tick_count` and wakes due sleepers. The idle
task runs when no user task is ready. On host, it stops scheduling after all
user tasks and sleepers are gone. On ARM, it waits with `wfi`.

## Device and I/O integration

The `.devices` table contains `device_t` objects. `device_find()` scans the
table for an exact name. `sys_open()` accepts only `/dev/<name>`, finds the
device, reserves a descriptor slot, and calls its optional open callback.

The descriptor table is optional:

- `MAX_FILES == 0` omits the table; descriptors 0-2 resolve to cached `tty0`,
  and `open()` fails with `ENOMEM`.
- `MAX_FILES > 0` stores device pointers or full slot records.
- `ENABLE_FD_ACCESS_CHECK` stores open flags and rejects mismatched read/write
  access.

The standard descriptor initialization and callback dispatch are documented
in [OS APIs and drivers](../reference/OS-API-Reference.md).

## Configuration impact

The build writes selected configuration values to `config.h`. The kernel and
OS use compile-time `#if` branches rather than runtime feature lookup.

Important effects include:

- `MAX_TASKS` controls task-slot array size and the valid task ID range;
- `MAX_DYNAMIC_TASKS` controls pooled TCB and default-stack arrays;
- `MAX_PRIORITIES` changes ready queue count and idle priority;
- `IDLE_STACK_SIZE` controls the idle stack allocation;
- `MAX_FILES` controls descriptor storage and standard descriptor behavior;
- `MAX_SPAWN_SLOTS` controls argument handoff capacity;
- `ENABLE_TASK_JOIN` changes exit-state retention and join availability;
- `ENABLE_CONDVAR` removes condition-variable implementations;
- `ENABLE_STACK_GUARD` adds canary state and checks;
- `HAS_MPU` changes stack alignment and adds region programming;
- `HAS_FPU` changes task frame layout and saves FPU registers;
- `HAS_CRC`, `HAS_DMA`, and `HAS_DSP` select acceleration implementations.

The exact defaults, ranges, and constraints are listed in
[Build system and configuration](../reference/Build-and-Config.md).

**Previous:** [Getting started](../guide/Getting-Started.md) |
**Next:** [Build system and configuration](../reference/Build-and-Config.md)
