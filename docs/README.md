# KokoOS Documentation

This documentation describes the design, build system, APIs, and porting contracts of KokoOS. The source code and per-component READMEs remain authoritative.

## Reading Order

1. [Getting started](./guide/Getting-Started.md) — prerequisites, host build, application creation, and ARM cross-build.
2. [Architecture and boot flow](./design/Architecture.md) — layer isolation, reset, unified initcalls, `.bss.tcbs.*` layout, and execution.
3. [Build system and configuration](./reference/Build-and-Config.md) — `mk/` orchestration, component selection, `CONFIG_KEYS`, SDK packaging, and verification targets.
4. [Application development](./guide/App-Development.md) — descriptors, `&(fn)` registration macros, roles, hooks, spawn, and C++20/23 RAII APIs.
5. [OS APIs and drivers](./reference/OS-API-Reference.md) — device callbacks, devfs descriptors, freestanding libc, sync, blocking events/IPC, and header-only POSIX.
6. [Porting and hardware backends](./design/Porting-and-Hardware-Accel.md) — HAL contracts, ARMv7E-M `PendSV` / 32-bit timer, and `x86_64` host switching.
7. [Performance and footprint metrics](./reference/Metrics.md) — host and ARM Cortex-M4 benchmarks, flash/RAM tracking, and LTO measurements.
8. [Codebase reading guide](./guide/Reading-Guide.md) — dependency-ordered walkthrough.

## Component Documentation

- [Kernel (`kernel/`)](../kernel/readme.md)
- [OS composition (`os/`)](../os/README.md)
- [TTY driver (`drivers/tty/`)](../drivers/tty/README.md)
- [Device filesystem (`fs/devfs/`)](../fs/devfs/README.md)
- [Freestanding C library (`lib/libc/`)](../lib/libc/README.md)
- [Header-only POSIX compatibility (`lib/posix/`)](../lib/posix/README.md)
- [Board support packages (`boards/`)](../boards/README.md)

## Conventions

- Priority `0` is highest; `MAX_PRIORITIES - 1` is reserved for idle.
- Kernel and OS APIs return `EOK` (`0`) on success (or non-negative byte counts/fds) and `-Exxx` (`-EINVAL`, `-EBUSY`, `-EAGAIN`, `-EPERM`, `-ETIMEDOUT`, `-ENOSYS`, `-ENOENT`, `-EMFILE`, `-EBADF`) on failure.
- Header-only POSIX compatibility (`LIBS=posix`) converts `-Exxx` to positive `Exxx` for `pthread_*` and `-1` with per-task `errno` (`*task_errno_ptr()`) for POSIX I/O.
- Linker section ranges are half-open: `[__start_*, __stop_*)`.
- All configuration (`CONFIG_KEYS`, `KERNEL_MODULES`, `OS_SERVICES`, `DRIVERS`, `FILESYSTEMS`, `LIBS`) is resolved at compile time.

Definitions of technical terms are collected in the [glossary](./glossary.md#glossary).

## Source Map

| Area | Build / Component Files |
|---|---|
| Build orchestration (`mk/`) | `mk/select.mk`, `mk/config.mk`, `mk/toolchain.mk`, `mk/rules.mk`, `mk/sdk.mk`, `mk/check.mk`, `mk/extra.mk` |
| OS runtime (`os/`) | `os/module.mk`, `os/src/boot.c`, `os/src/apps.c`, `os/src/os_priv.h` |
| OS & SDK headers (`os/include/os/`) | `os/include/os/app.h`, `os/include/os/app.hpp`, `os/include/os/compiler.h`, `os/include/os/device.h`, `os/include/os/event.h`, `os/include/os/init.h`, `os/include/os/io.h`, `os/include/os/ioctl.h`, `os/include/os/ipc.h`, `os/include/os/spsc.h` |
| Kernel core & modules (`kernel/`) | `kernel/module.mk`, `kernel/src/sched.c`, `kernel/src/event.c`, `kernel/src/sync.c`, `kernel/src/dyn_task.c`, `kernel/src/task_join.c`, `kernel/src/task_errno.c`, `kernel/src/stack_guard.c` |
| Kernel headers (`kernel/include/kernel/`) | `kernel/include/kernel/arch.h`, `kernel/include/kernel/board.h`, `kernel/include/kernel/config.h`, `kernel/include/kernel/config_check.h`, `kernel/include/kernel/critical.h`, `kernel/include/kernel/debug.h`, `kernel/include/kernel/event.h`, `kernel/include/kernel/sched.h`, `kernel/include/kernel/status.h`, `kernel/include/kernel/sync.h`, `kernel/include/kernel/task.h`, `kernel/include/kernel/task_layout.h`, `kernel/include/kernel/time.h`, `kernel/include/kernel/waitq.h` |
| Kernel HALs & host hooks | `kernel/arch/host/include/arch_inline.h`, `kernel/arch/host/include/arch_hooks.h`, `kernel/arch/host/src/arch.c`, `kernel/arch/host/src/context_x86_64.S`, `kernel/arch/arm/armv7em/include/arch_inline.h`, `kernel/arch/arm/armv7em/src/arch.c`, `kernel/arch/arm/armv7em/src/context.S` |
| Drivers & devfs | `drivers/tty/module.mk`, `drivers/tty/src/tty.c`, `fs/devfs/module.mk`, `fs/devfs/src/devfs.c` |
| Libraries (`lib/`) | `lib/libc/module.mk`, `lib/libc/include/stdio.h`, `lib/libc/include/stdlib.h`, `lib/libc/include/string.h`, `lib/libc/src/stdio.c`, `lib/libc/src/stdlib.c`, `lib/libc/src/string.c`, `lib/libc/tests/test_printf.c`, `lib/posix/module.mk`, `lib/posix/include/errno.h`, `lib/posix/include/fcntl.h`, `lib/posix/include/pthread.h`, `lib/posix/include/unistd.h` |
| Boards (`boards/`) | `boards/common/sections_ro.ld`, `boards/common/sections_bss.ld`, `boards/host/board.mk`, `boards/host/include/board/tty.h`, `boards/host/src/tty_host.c`, `boards/host/src/tty_host.h`, `boards/armv7em_qemu/board.mk`, `boards/armv7em_qemu/include/board/tty.h`, `boards/armv7em_qemu/link.ld`, `boards/armv7em_qemu/src/startup.c`, `boards/armv7em_qemu/src/timer.c` |
| Example app submodule | `apps/example/` |
