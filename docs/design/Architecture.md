# Architecture and Boot Flow

KokoOS is a minimal [RTOS](../glossary.md#rtos) organized around strict one-way compile-time boundaries: applications use `os/include/os/*` and `kernel/include/kernel/*` public headers, OS composition binds drivers and filesystems, the kernel manages tasks and tickless deadlines, and board/arch ports implement CPU and timer operations.

Host targets run on Linux using fast `x86_64` callee-saved fibers (`kernel/arch/host/src/context_x86_64.S`, with `ucontext_t` portable fallback) and `CLOCK_MONOTONIC`; ARMv7E-M (`armv7em_qemu`) runs on Cortex-M4 with `PendSV`, `BASEPRI`, atomic `WFI`, and CMSDK Dual-Timer 1/2 in [`boards/armv7em_qemu/src/timer.c`](../../boards/armv7em_qemu/src/timer.c).

## System Boundaries

<figure>
  <img src="../assets/three-layer-boundary.svg"
       alt="Applications call operating-system APIs; the OS invokes kernel services and devices; architecture backends control CPU and hardware."
       width="720">
  <figcaption>Dependency boundaries between applications, OS services, and CPU-specific code.</figcaption>
</figure>

| Layer | Sources | Responsibilities | Dependencies |
|---|---|---|---|
| Applications | `apps/*/src`, `os/include/os/` | Register entries, use native C/C++ OS APIs | Public `kernel/include/kernel/`, `os/include/os/` (optional `lib/posix/include/`) |
| Operating system | `os/`, `fs/devfs/`, `drivers/tty/`, `lib/libc/` | Boot, optional app spawn/hooks, descriptors, console, freestanding libc | `kernel/include/kernel/`, `os/include/os/`, `<board/tty.h>` |
| Kernel | `kernel/src/`, `kernel/include/kernel/` | Tasks, `.bss.tcbs.*`, tickless deadlines, waitqs, blocking events, sync, optional modules | Self-contained (`<config.h>`, `<kernel/arch.h>`, and `<kernel/board.h>` only) |
| Architecture & board | `kernel/arch/`, `boards/` | Contexts, IRQ lock, timer, startup, linker scripts | CPU and board hardware |

The kernel never includes `os/`, `fs/`, `drivers/`, `lib/`, `boards/`, `pthread.h`, or `errno.h`, drivers/filesystems/libs/apps never include `sched.h`, `arch.h`, or `kernel/board.h`, and no `arch_*`/`board_*` declarations appear outside `arch.h`/`board.h`/port/board directories (`make check-boundaries` enforces this).

Key source files:

- [`os/src/boot.c`](../../os/src/boot.c) (`os/src/os_priv.h`) initializes the scheduler, installs non-empty idle hooks, dispatches `.init.*`, starts autostart entries, and enters `sched_start()`.
- [`os/src/apps.c`](../../os/src/apps.c) provides optional `app_find()`, `app_list()`, `app_spawn()`, and lifecycle hook dispatch when `OS_SERVICES` selects `hooks` or `app_spawn`.
- [`lib/posix/include/`](../../lib/posix/README.md) supplies header-only `static inline` POSIX compatibility (`LIBS=posix`) via `-isystem` with zero ELF symbols.
- [`fs/devfs/src/devfs.c`](../../fs/devfs/src/devfs.c) resolves `/dev/<name>` nodes and binds `static const stdio_fds[0..2]` in `.rodata` to weak `DEVICE_REF(tty0)`.
- [`drivers/tty/src/tty.c`](../../drivers/tty/src/tty.c) ([`boards/host/src/tty_host.c`](../../boards/host/src/tty_host.c), [`boards/host/src/tty_host.h`](../../boards/host/src/tty_host.h)) provides `"tty0"`, or direct-wired `io_write()` on ARM when `ENABLE_DEVFS == 0`.
- [`kernel/src/sched.c`](../../kernel/src/sched.c) owns ready queues (Profile S/G), direct task handoff, `sched_cur_id`, `waitq_t`/`wait1_t`, optional deadline list (`ENABLE_TIMERS`), and host `sched_idle_task` in `.bss.tcbs.0`.
- [`kernel/arch/host/src/arch.c`](../../kernel/arch/host/src/arch.c) and [`kernel/arch/host/src/context_x86_64.S`](../../kernel/arch/host/src/context_x86_64.S) implement host context switching, monotonic time, and fake-clock test hooks (`kernel/arch/host/include/arch_hooks.h`).
- [`kernel/arch/arm/armv7em/`](../../kernel/arch/arm/armv7em/src/arch.c) supplies ARMv7E-M `PendSV` (`context.S`), `BASEPRI`, FPU/MPU, and atomic idle `WFI`.

## Boot and Initialization

<figure>
  <img src="../assets/boot-flow.svg"
       alt="Reset or host main enters os_boot, initializes the scheduler, runs initcall levels and app hooks, creates auto-start tasks, and starts scheduling."
       width="720">
  <figcaption>Boot sequence implemented by reset startup and `os_boot()`.</figcaption>
</figure>

### Target Entry

- On host, `main()` in [`os/src/boot.c`](../../os/src/boot.c) calls `os_boot()`.
- On ARMv7E-M, [`boards/armv7em_qemu/src/startup.c`](../../boards/armv7em_qemu/src/startup.c) defines `Reset_Handler()` and `isr_vector[]` (`64 B` without timers, `108 B` with IRQ 10 `DualTimer_Handler`), skips the `.data` copy loop when `_sdata == _edata`, zeroes `.bss`, calls `os_boot()`, and falls into `default_handler()` on unexpected return.

### `os_boot()` Sequence

1. Call `sched_init()` (`arch_init()` + `sched_idle_task` setup; host calls `sched_reset()` for multi-suite isolation, while ARM relies on `.bss` zero-init).
2. Under `#if ENABLE_HOOKS`, if either `.app_sleep` or `.app_wake` is non-empty, call `sched_set_idle_hooks()` passing non-NULL pointers only for populated hook sections (zero idle overhead when unused).
3. Run unified `SORT_BY_NAME(.init.*)` initcall range `[__start_init, __stop_init)`.
4. Under `#if ENABLE_HOOKS`, execute `.app_init` callbacks.
5. Scan `.apps` and start entries carrying `APP_ROLE_DAEMON` or `APP_ROLE_ONESHOT` (unless `APP_FLAG_NO_AUTOSTART`) using `task_create_static()` and `app_boot_runner()`.
6. Call `sched_start()`.

## Linker Registration

Target-agnostic input sections in [`boards/common/sections_ro.ld`](../../boards/common/sections_ro.ld) and [`boards/common/sections_bss.ld`](../../boards/common/sections_bss.ld) are included by [`boards/host/sections.ld`](../../boards/host/sections.ld) and [`boards/armv7em_qemu/link.ld`](../../boards/armv7em_qemu/link.ld):

| Section | Contents | Producer | Consumer |
|---|---|---|---|
| `.init.*` (`.init.1`, `.init.2`, `.init.3`) | `init_call_t` pointers (`SORT_BY_NAME`) | `INIT_ARCH`, `INIT_DRIVER`, `INIT_FS` | `os_boot()` |
| `.devices` | `device_t` descriptors | `DEVICE_DEFINE*` | `DEVICE_REF()`, `device_find()` |
| `.apps` | `app_entry_t` descriptors | `APP_DEFINE*`, `ENTRY_DEFINE*`, `SERVICE_DEFINE*` | `os_boot()`, `app_*()` |
| `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, `.app_wake` | Optional hook entries (`ENABLE_HOOKS`) | `APP_ON_*`, `ENTRY_ON_EXIT` | `os_boot()`, `os/src/apps.c` |
| `.bss.app_stacks` | App stack buffers | `APP_DEFINE*`, `ENTRY_DEFINE*` | `os_boot()`, `app_spawn()` |
| `.bss.tcbs.0`, `.bss.tcbs.p*`, `.bss.tcbs.1*`, `.bss.tcbs.2*` | Host idle (empty on ARM MSP-idle), Profile S (`SORT_BY_NAME`), Profile G static, and dynamic (`dyn_tcbs[]`) TCBs | `sched.c`, `task.h`, `app.h`, `dyn_task.c` | `__tcb_base` indexing (`prio_slot_NN` in `.discard.prio`) |

Linker `ASSERT`s verify total task count `<= 32` and uniform `sizeof(task_t)` stride (allowing empty `.bss.tcbs.0` on ARM MSP-idle); `/DISCARD/` drops `.discard.prio` duplicate-priority anchors; `boards/armv7em_qemu/link.ld` additionally asserts vector table placement at `ORIGIN(FLASH)`, 8-byte `_estack`, and >=1024 B MSP stack margin. Both host and ARM wrap the shared sections into `.os_ro` and `.os_bss`.

## Memory Ownership

<figure>
  <img src="../assets/static-memory-layout.svg"
       alt="Static memory groups for the idle task, task control blocks, stacks, descriptors, and file tables."
       width="720">
  <figcaption>Conceptual grouping of static storage anchored by linker sections.</figcaption>
</figure>

| Storage | Owner | Lifetime |
|---|---|---|
| `sched_idle_task` (`.bss.tcbs.0`) & `idle_stack` | `kernel/src/sched.c` (host only; ARM runs Thread-mode MSP idle) | Entire runtime |
| Static `task_t` (`.bss.tcbs.p*` / `.bss.tcbs.1*`) & `_app_stk_*` | `TASK_DEFINE` / `ENTRY_DEFINE` | Entire image; slot reusable after exit/join |
| `dyn_tcbs[]`, `default_stacks[][]` (`.bss.tcbs.2*`) | `kernel/src/dyn_task.c` (`ENABLE_DYN_TASK`) | Zero-init `dyn_used_mask` pool |
| `spawn_slots[]` | `os/src/apps.c` (`MAX_SPAWN_SLOTS > 0`) | Reserved until spawned runner copies args |
| `stdio_fds[0..2]` (`.rodata`) & `fd_table[3..]` (`.bss`) | `fs/devfs/src/devfs.c` (`ENABLE_DEVFS`) | Compile-time `tty0` stdio + open descriptors |

## Runtime Execution

`sched_start()` picks the highest-priority task from the 32-bit `sched_ready_mask` bitmap. When `ENABLE_TIMERS == 1`, KokoOS is tickless: `rearm_deadline_locked()` arms the earliest wrap-safe `tick_t` deadline (`sleep_head` or `RR_SLICE_US` slice when `ENABLE_RR == 1`) via `arch_deadline_set()` and disarms via `arch_deadline_disable()` when idle with no deadlines. Blocking primitives (`mutex_t`, `cond_t`, `event_t`, `MSG_CHANNEL_*`) sleep on 1-byte `waitq_t` / `wait1_t` queues so idle enters atomic `WFI` without busy polling. On `ARCH_SMP == 0`, IPC and wait queues use compiler fences instead of hardware `dmb` barriers.

**Previous:** [Getting started](../guide/Getting-Started.md) |
**Next:** [Build system and configuration](../reference/Build-and-Config.md)
