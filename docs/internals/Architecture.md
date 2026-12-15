# Architecture and boot flow

KokoOS is a small [RTOS](../glossary.md#rtos) organized around strict one-way
boundaries: applications use the public `include/` API, operating-system
services compose kernel facilities with drivers and filesystems, the kernel
manages tasks and tickless deadlines, and architecture/board ports implement
hardware-specific CPU and timer operations.

The same kernel and OS code runs on a Linux host target (using `ucontext_t`
fibers and `CLOCK_MONOTONIC`) and on ARMv7E-M (`armv7em_qemu`, using PendSV,
BASEPRI, atomic `WFI`, and the CMSDK Dual-Timer in
[`boards/armv7em_qemu/timer.c`](../../boards/armv7em_qemu/timer.c)).

## System boundaries

<figure>
  <img src="../assets/three-layer-boundary.svg"
       alt="Applications call operating-system APIs; the OS invokes kernel services and devices; architecture backends control CPU and hardware."
       width="720">
  <figcaption>Dependency boundaries between applications, OS services, and CPU-specific code.</figcaption>
</figure>

| Layer | Sources | Responsibilities | Dependencies |
|---|---|---|---|
| Applications | `apps/*/src`, `include/app.h`, `include/app.hpp` | Register entries, use native OS APIs | Public `include/` (and optional `include/posix/`) |
| Operating system | `os/`, `fs/`, `drivers/`, `lib/libc/` | Boot, sync adapters, app lifecycle, descriptors, devices, freestanding libc | `kernel/include/`, `include/`, target HAL |
| Kernel | `kernel/src/`, `kernel/modules/`, `kernel/include/` | Tasks, tickless deadline queue, sync, optional modules | `kernel/include/arch.h` only |
| Architecture & board | `kernel/arch/`, `boards/` | Contexts, IRQ lock, timer, startup, linker memory layout | CPU and board hardware |

The kernel never includes `include/`, `os/`, `fs/`, `drivers/`, `lib/`, or POSIX
headers (`check-boundaries` enforces this). Applications include only `include/`
and never see `kernel/include/` internals (`task_t` is hidden behind opaque
`task_storage_t`).

The main integration points are:

- [`os/boot.c`](../../os/boot.c) (`os_internal.h`) initializes the kernel,
  registers explicit sleep hooks (`sched_set_idle_hooks`), runs initcalls,
  auto-starts apps, and calls `sched_start()`.
- [`os/os_sync.c`](../../os/os_sync.c) adapts opaque `os_mutex_t` / `os_cond_t`
  to kernel `mutex_t` / `cond_t`.
- [`os/app_runtime.c`](../../os/app_runtime.c) provides optional `app_find()`,
  `app_list()`, `app_spawn()`, and hook/event dispatch.
- [`os/posix/posix_pthread.c`](../../os/posix/posix_pthread.c) and
  [`os/posix/posix_io.c`](../../os/posix/posix_io.c) provide optional POSIX
  compatibility (`OS_SERVICES=posix`).
- [`fs/file.c`](../../fs/file.c) resolves `/dev/<name>` nodes and descriptors.
- [`drivers/tty.c`](../../drivers/tty.c) (`tty_host.c`, `tty_host.h`) provides
  the `"tty0"` console driver.
- [`kernel/src/sched.c`](../../kernel/src/sched.c) owns core task queues and
  the 64-bit tickless deadline queue.
- [`kernel/arch/host/arch.c`](../../kernel/arch/host/arch.c) supplies host
  fibers, `CLOCK_MONOTONIC`, and fake-clock test hooks (`host_test_hooks.h`).
- [`kernel/arch/arm/armv7em/`](../../kernel/arch/arm/armv7em/) supplies ARM
  exception frames, PendSV switching, BASEPRI locking, and atomic idle wait.

## Boot and initialization

<figure>
  <img src="../assets/boot-flow.svg"
       alt="Reset or host main enters os_boot, initializes the scheduler, runs initcall levels and app hooks, creates auto-start tasks, and starts scheduling."
       width="720">
  <figcaption>Boot sequence implemented by reset startup and `os_boot()`.</figcaption>
</figure>

### Target entry

On the host, `main()` in [`os/boot.c`](../../os/boot.c) calls `os_boot()`.

On ARMv7E-M, [`boards/armv7em_qemu/startup.c`](../../boards/armv7em_qemu/startup.c)
defines `Reset_Handler()` and `isr_vector[]` (including IRQ 10 `DualTimer_Handler`):

1. copy `.data` from `_sidata` into `[_sdata, _edata)`;
2. zero `.bss` in `[_sbss, _ebss)`;
3. call `os_boot()`;
4. enter `default_handler()` if `os_boot()` returns.

### `os_boot()` sequence

1. Call `sched_init()`.
2. When `ENABLE_SLEEP_HOOKS != 0`, call `sched_set_idle_hooks(app_notify_sleep, app_notify_wake)`.
3. Run `.init_1`, `.init_2`, and `.init_3` initcall ranges.
4. When `ENABLE_APP_HOOKS != 0`, execute `.app_init`.
5. Scan `.apps` and launch entries carrying `APP_ROLE_DAEMON` or
   `APP_ROLE_ONESHOT` (unless `APP_FLAG_NO_AUTOSTART` is set) via
   `os_task_create_static()`.
6. Call `sched_start()`.

## Linker registration

Registration macros emit descriptors into ELF sections kept by the board linker
scripts (`boards/host/sections.ld` and `boards/armv7em_qemu/memory.ld`):

| Section | Object | Producer | Consumer |
|---|---|---|---|
| `.init_1` | Architecture initcall | `INIT_ARCH` | `os_boot()` |
| `.init_2` | Driver initcall | `INIT_DRIVER` | `os_boot()` |
| `.init_3` | Filesystem initcall | `INIT_FS` | `os_boot()` |
| `.devices` | `device_t` | `DEVICE_DEFINE*` | `device_find()` |
| `.apps` | `app_entry_t` | `APP_DEFINE*`, `ENTRY_DEFINE*`, `SERVICE_DEFINE*` | `os_boot()`, `app_*()` |
| `.app_init` | App init callback | `APP_ON_INIT` | `os_boot()` |
| `.app_exit` | App exit hook | `APP_ON_EXIT`, `ENTRY_ON_EXIT` | `os_app_run_exit_hooks()` |
| `.app_event` | Event callback | `APP_ON_EVENT` | `app_broadcast_event()` |
| `.app_sleep` | Sleep callback | `APP_ON_SLEEP` | `app_notify_sleep()` |
| `.app_wake` | Wake callback | `APP_ON_WAKE` | `app_notify_wake()` |

All components and apps link without global `--whole-archive` (`apps/` produce
a relocatable `app_<name>.o`, and only selected OS/driver/fs/lib `.o` files enter
the link).

## Memory ownership

<figure>
  <img src="../assets/static-memory-layout.svg"
       alt="Static memory groups for the idle task, application task control blocks and stacks, application descriptors, optional dynamic pools, and file and spawn storage."
       width="720">
  <figcaption>Conceptual grouping of fixed storage; exact placement is defined by the linker scripts.</figcaption>
</figure>

| Storage | Owner | Lifetime |
|---|---|---|
| `sched_idle_task`, `idle_stack` | `kernel/src/sched.c` | Entire runtime |
| `sched_slots[]` | `kernel/src/sched.c` | Entire runtime |
| `dyn_tasks[]`, `default_stacks[][]` | `kernel/modules/dyn_task.c` (when `dyn_task` selected) | Pooled until task reap |
| App `task_storage_t` and stacks | `.bss.app_tcbs`, `.bss.app_stacks` | Entire image; slot reused |
| `.apps`, `.devices` descriptors | Linker-emitted sections | Entire image |
| `spawn_slots[]` | `os/app_runtime.c` | Reserved until spawned runner reads args |
| File descriptor table | `fs/file.c` (when `devfs` selected) | Entire runtime when `MAX_FILES > 0` |

### ARM memory map

[`boards/armv7em_qemu/memory.ld`](../../boards/armv7em_qemu/memory.ld) defines
256 KiB Flash at `0x00000000` and 128 KiB RAM at `0x20000000`.

## Runtime execution

`sched_start()` launches the highest-priority ready task. By default the kernel
is tickless: `sched_rearm_deadline_locked()` programs the earliest 64-bit
deadline (`sleep_head` or active round-robin peer slice) via `arch_deadline_set()`
and disarms via `arch_deadline_disable()` when idle with no pending deadlines.
`arch_idle_wait()` masks/unmasks interrupts atomically around `WFI` on ARM.

## Device and I/O integration

`fs/file.c` implements `device_find()`, `io_open()`, `io_read()`, `io_write()`,
`io_close()`, and `io_ioctl()`. Invalid or closed descriptors return `-OS_EBADF`.

**Previous:** [Getting started](../guide/Getting-Started.md) |
**Next:** [Build system and configuration](../reference/Build-and-Config.md)
