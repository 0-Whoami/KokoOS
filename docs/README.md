# KokoOS documentation

This book explains how KokoOS is designed, implemented, configured, and
ported. It is written for developers who want to understand the system from
first principles and for engineers who need exact interfaces and constraints.

The source code remains authoritative. Each chapter identifies the
implementation paths and configuration-dependent behavior that affect its
claims.

## Reading order

1. [Getting started](./guide/Getting-Started.md) — prerequisites, host build,
   application creation, and ARM cross-build.
2. [Architecture and boot flow](./internals/Architecture.md) — system layers,
   reset, initcalls, linker registration, memory ownership, and runtime
   execution.
3. [Build system and configuration](./reference/Build-and-Config.md) — targets,
   component selection, configuration generation, app orchestration, and
   boundary checks.
4. [Application development](./guide/App-Development.md) — descriptors,
   registration macros, roles, hooks, boot startup, spawning, and native APIs.
5. [OS APIs and drivers](./reference/OS-API-Reference.md) — descriptors,
   device callbacks, ioctl, libc, synchronization, IPC, and optional POSIX
   compatibility.
6. [Porting and hardware acceleration](./internals/Porting-and-Hardware-Accel.md)
   — architecture contracts, startup, timer porting, stack protection, and
   accelerator selection.
7. [Codebase reading guide](./guide/Reading-Guide.md) — dependency-aware source
   traversal with checkpoints.

## Reference topics

| Topic | Chapter |
|---|---|
| Boot and reset | [Architecture and boot flow](./internals/Architecture.md#boot-and-initialization) |
| Linker sections | [Architecture and boot flow](./internals/Architecture.md#linker-registration) |
| Static memory | [Architecture and boot flow](./internals/Architecture.md#memory-ownership) |
| Configuration keys | [Build system and configuration](./reference/Build-and-Config.md#configuration-keys) |
| Application descriptors | [Application development](./guide/App-Development.md#application-model) |
| Device I/O | [OS APIs and drivers](./reference/OS-API-Reference.md#io-architecture) |
| Freestanding library | [OS APIs and drivers](./reference/OS-API-Reference.md#freestanding-c-library) |
| Architecture port | [Porting and hardware acceleration](./internals/Porting-and-Hardware-Accel.md#architecture-contract) |

## Kernel documentation

The `kernel/` submodule has standalone documentation:

- [Kernel README](../kernel/readme.md)
- [Kernel architecture](../kernel/docs/architecture.md)
- [Scheduler and synchronization](../kernel/docs/scheduler-and-sync.md)
- [Architecture porting](../kernel/docs/arch-porting.md)

## Conventions

- Priority zero is highest. `MAX_PRIORITIES - 1` is reserved for idle.
- Native kernel status codes (`K_OK`, `K_EINVAL`, etc.) and OS status codes
  (`OS_OK`, `OS_EINVAL`, etc.) are positive integers; OS I/O functions return
  `>= 0` on success or negative `-OS_E*` on failure.
- Optional POSIX compatibility wrappers (`OS_SERVICES=posix`) return `-1` and
  set positive `errno` for POSIX I/O, or return positive `errno` for
  `pthread_*` macros.
- Linker ranges are half-open: start is included and stop is excluded.
- Configuration values and component lists (`KERNEL_MODULES`, `OS_SERVICES`,
  `DRIVERS`, `FILESYSTEMS`, `LIBS`) are selected at compile time.

The definitions for technical terms are collected in the
[glossary](./glossary.md#glossary).

## Source map

The main source areas are:

| Area | Sources |
|---|---|
| Boot and OS composition | `os/boot.c`, `os/os_internal.h`, `os/os_sync.c`, `os/app_runtime.c` |
| Optional POSIX compatibility | `os/posix/posix_pthread.c`, `os/posix/posix_io.c` |
| Kernel core | `kernel/src/sched.c`, `kernel/src/sched_internal.h` |
| Kernel optional modules | `kernel/modules/sync.c`, `kernel/modules/dyn_task.c`, `kernel/modules/task_join.c`, `kernel/modules/task_errno.c`, `kernel/modules/stack_guard.c`, `kernel/modules/periodic_tick.c` |
| Kernel contracts | `kernel/include/arch.h`, `kernel/include/accel.h`, `kernel/include/kernel_config.h`, `kernel/include/kernel_debug.h`, `kernel/include/kernel_status.h`, `kernel/include/kernel_sync.h`, `kernel/include/sched.h` |
| Architecture backends | `kernel/arch/host/arch.c`, `kernel/arch/host/host_test_hooks.h`, `kernel/arch/arm/armv7em/arch.c`, `kernel/arch/arm/armv7em/arch_inline.h`, `kernel/arch/arm/armv7em/context.S` |
| Board targets | `boards/common/toolchain.mk`, `boards/host/config.mk`, `boards/host/sections.ld`, `boards/armv7em_qemu/config.mk`, `boards/armv7em_qemu/memory.ld`, `boards/armv7em_qemu/startup.c`, `boards/armv7em_qemu/timer.c` |
| Device I/O and drivers | `fs/file.c`, `drivers/tty.c`, `drivers/tty_host.c`, `drivers/tty_host.h` |
| Freestanding library | `lib/libc/stdio.c`, `lib/libc/stdlib.c`, `lib/libc/string.c` |
| Public SDK headers | `include/app.h`, `include/app.hpp`, `include/device.h`, `include/event.h`, `include/init.h`, `include/io.h`, `include/ioctl.h`, `include/ipc.h`, `include/os_config.h`, `include/spsc.h`, `include/status.h`, `include/stdio.h`, `include/stdlib.h`, `include/string.h`, `include/sync.h`, `include/task.h` |
| Optional POSIX headers | `include/posix/errno.h`, `include/posix/fcntl.h`, `include/posix/pthread.h`, `include/posix/unistd.h` |
| Example application | `apps/example/` |
