# Chapter 7: Codebase Reading Guide

KokoOS has a top-to-bottom reading path. Start with the build rules,
then follow boot, then the [kernel](../glossary.md#kernel),
[devices](../glossary.md#device), and [apps](../glossary.md#app).

This order helps you see each tool before it becomes a dependency.
You can read source files from top to bottom because the project avoids
forward declarations between internal functions.

## Mental Model

The build creates a system image from [compile-time](../glossary.md#compile-time)
settings and [linker sections](../glossary.md#linker-section). Boot dispatches
[init calls](../glossary.md#initcall) and [app](../glossary.md#app) entries.
The [kernel](../glossary.md#kernel) runs [tasks](../glossary.md#task).
[Devices](../glossary.md#device) and the file system connect apps to hardware.

The [RTOS](../glossary.md#rtos) uses a
[TCB](../glossary.md#tcb) for each task. The
[context switch](../glossary.md#context-switch) changes the currently
running task.

## Reading Rules

1. Read top-down. Internal static functions are defined before callers.
2. Resolve [compile-time](../glossary.md#compile-time) settings from
   `config.h` and `kernel/include/config_defaults.h`.
3. Keep layers separate. Kernel code does not include OS or application
   headers.

## Phase 1: Build System and Configuration

Start with the build rules and board settings.

| Order | File | Look for |
|---:|---|---|
| 1 | `Makefile` | [`CONFIG_KEYS`](../glossary.md#config_keys), generated `config.h`, app discovery, archives, and link rules |
| 2 | `boards/host/config.mk` | Host defaults and host compiler variables |
| 3 | `boards/armv7em_qemu/config.mk` | ARM defaults and cross-compiler variables |

Checkpoint: A [command-line override](../glossary.md#command-line-override)
reaches generated `config.h`.
App archives must stay in the linker whole-archive group so their
[linker sections](../glossary.md#linker-section) are not discarded.

## Phase 2: Boot Sequence and Linker Sections

Follow reset and boot discovery next.

| Order | File | Look for |
|---:|---|---|
| 1 | `boards/armv7em_qemu/startup.c` | Reset handler and exception entry points |
| 2 | `usr/include/sys/init.h` | `.init_1`, `.init_2`, and `.init_3` declarations |
| 3 | `usr/include/sys/app.h` | App entries, roles, flags, hooks, and registration macros |
| 4 | `usr/include/sys/app.hpp` | C++ wrappers over the C API |
| 5 | `init/main.c` | `sched_init`, init sections, app hooks, app tasks, and `sched_start` |

The boot order in `os_boot()` is:

1. Initialize the [scheduler](../glossary.md#scheduler).
2. Run `.init_1`, `.init_2`, and `.init_3`.
3. Run `.app_init` callbacks.
4. Start entries with a [daemon](../glossary.md#daemon) or
   [one-shot](../glossary.md#one-shot) role.
5. Start the scheduler.

Checkpoint: Trace from the reset handler or host `main()` to the first
user task.

## Phase 3: Kernel Core

Read interfaces before implementations.

| Order | File | Look for |
|---:|---|---|
| 1 | `kernel/include/arch.h` | [Architecture backend](../glossary.md#architecture-backend) interface |
| 2 | `kernel/include/sched.h`, `kernel/src/sched.c` | Tasks, [ready queues](../glossary.md#ready-queue), sleep, [wait queues](../glossary.md#wait-queue), and scheduling |
| 3 | `kernel/include/pthread.h`, `kernel/src/pthread.c` | [POSIX](../glossary.md#posix)-style threads and synchronization |
| 4 | `kernel/include/errno.h` | Per-task [errno](../glossary.md#errno) |
| 5 | Architecture backend and tests | Host or ARM implementation and kernel tests |

Checkpoint: Explain how `pthread_mutex_lock` finds a wait queue for a
[mutex](../glossary.md#mutex) and
how a scheduler switch selects another task.

## Phase 4: File System, Devices, and IPC

Trace application I/O from a name to a [driver callback](../glossary.md#driver-callback).

| Order | File | Look for |
|---:|---|---|
| 1 | `usr/include/sys/device.h`, `usr/include/sys/ioctl.h` | [Device](../glossary.md#device) and I/O-control contracts |
| 2 | `fs/file.c` | Descriptor tables and `sys_*` operations |
| 3 | `drivers/tty.c`, `drivers/tty_host.c` | Console device implementations |
| 4 | `lib/` [libc](../glossary.md#libc) headers and sources | Library calls used by applications |
| 5 | `usr/include/sys/spsc.h`, `event.h`, `ipc.h` | [SPSC](../glossary.md#spsc) queue, event, and typed message-channel primitives |

Checkpoint: Trace `printf` through `write`, `sys_write`, and the
console driver.

## Phase 5: Applications and Standalone SDK

Finish by reading app registration and the standalone host runtime.

| Order | File | Look for |
|---:|---|---|
| 1 | `apps/template/Makefile` | Integrated and standalone build modes |
| 2 | `apps/template/src/main.c` | Entry, hook, IPC, device, and spawn examples |
| 3 | `apps/template/sdk/standalone.c` | Host scheduler and section discovery in the standalone [SDK](../glossary.md#sdk) |
| 4 | `apps/template/sdk/standalone.ld` | Host linker section boundaries |
| 5 | `usr/include/sys/app.h`, `usr/include/sys/app.hpp` | C and C++ app interfaces |

Checkpoint: Trace one app entry from its macro in `main.c` to the
runner in `init/main.c`.

## Exact Specifications

<details>
<summary>Verified reading checkpoints</summary>

The build targets and symbols named here are verified in `Makefile`,
`boards/host/config.mk`, `boards/armv7em_qemu/config.mk`,
`usr/include/sys/app.h`, `usr/include/sys/app.hpp`, and `init/main.c`.

The kernel, file-system, and driver details require reading their
source files after completing the five phases. Those source areas are
not cited here without source verification.

</details>

## Quick Lookup

| Goal | Start here |
|---|---|
| Change boot or app startup | `init/main.c` |
| Add a configuration flag | `Makefile`, `boards/*/config.mk` |
| Add a device | `usr/include/sys/device.h`, `fs/file.c`, `drivers/` |
| Debug scheduling | `kernel/src/sched.c`, architecture sources |
| Understand app spawning | `usr/include/sys/app.h`, `init/main.c` |

**Previous:** [Chapter 6: Porting and Hardware Acceleration](../internals/Porting-and-Hardware-Accel.md)
| **Back to:** [Documentation Home](../README.md)
