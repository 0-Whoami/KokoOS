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
   configuration generation, app discovery, SDK synchronization, and
   analysis tools.
4. [Application development](./guide/App-Development.md) — descriptors,
   registration macros, roles, hooks, boot startup, spawning, and build modes.
5. [OS APIs and drivers](./reference/OS-API-Reference.md) — descriptors,
   device callbacks, ioctl, libc, threads, synchronization, and IPC.
6. [Porting and hardware acceleration](./internals/Porting-and-Hardware-Accel.md)
   — architecture contracts, startup, linker requirements, stack protection,
   and accelerator selection.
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

The parent architecture chapter covers system-wide boot and OS boundaries.
The kernel chapters focus on scheduler objects and CPU backend contracts.

## Conventions

- Priority zero is highest. `MAX_PRIORITIES - 1` is reserved for idle.
- Scheduler and thread APIs return zero on success and positive errno values
  on failure.
- POSIX-style I/O APIs return `-1` and set positive `errno`.
- Driver callbacks return a non-negative result or negative `-errno`.
- Linker ranges are half-open: start is included and stop is excluded.
- Configuration values are compile-time constants. Optional behavior can
  add fields, storage, or functions.

The definitions for technical terms are collected in the
[glossary](./glossary.md#glossary).

## Source map

The main source areas are:

| Area | Sources |
|---|---|
| Boot and app lifecycle | `init/main.c`, `usr/include/sys/app.h` |
| Kernel scheduler | `kernel/src/sched.c`, `kernel/include/sched.h` |
| Threads and synchronization | `kernel/src/pthread.c`, `kernel/include/pthread.h` |
| Architecture backends | `kernel/arch/host/`, `kernel/arch/arm/armv7em/` |
| Device I/O | `fs/file.c`, `drivers/`, `usr/include/sys/device.h` |
| Freestanding library | `lib/libc/`, `usr/include/stdio.h`, `usr/include/string.h` |
| Build and board configuration | `Makefile`, `boards/` |
| Application template | `apps/template/` |

The standalone SDK mirrors these public headers:

- `apps/template/sdk/include/accel.h`
- `apps/template/sdk/include/arch.h`
- `apps/template/sdk/include/config.h`
- `apps/template/sdk/include/config_defaults.h`
- `apps/template/sdk/include/errno.h`
- `apps/template/sdk/include/fcntl.h`
- `apps/template/sdk/include/pthread.h`
- `apps/template/sdk/include/sched.h`
- `apps/template/sdk/include/stdio.h`
- `apps/template/sdk/include/stdlib.h`
- `apps/template/sdk/include/string.h`
- `apps/template/sdk/include/sys/app.h`
- `apps/template/sdk/include/sys/app.hpp`
- `apps/template/sdk/include/sys/device.h`
- `apps/template/sdk/include/sys/event.h`
- `apps/template/sdk/include/sys/init.h`
- `apps/template/sdk/include/sys/ioctl.h`
- `apps/template/sdk/include/sys/ipc.h`
- `apps/template/sdk/include/sys/spsc.h`
- `apps/template/sdk/include/unistd.h`

The shared toolchain definitions are in `boards/common/toolchain.mk`.
