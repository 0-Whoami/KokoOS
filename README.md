# KokoOS

**KokoOS** is a minimal, deterministic, Unix/Linux-style RTOS written in C (`-std=c2x` / C23) for near-bare-metal speed and footprint.

## Highlights

- **Zero-Unused-Overhead & Linker-Section Packing**: Target capabilities, static pool sizes (`MAX_DYNAMIC_TASKS=0`, `MAX_FILES=0`, `MAX_SPAWN_SLOTS=0`), kernel/libc tuning (`SCHED_RR_TICKS`, `PRINTF_BUF_SIZE`, `CRC32_FAST`, `ENABLE_FD_ACCESS_CHECK`, `ENABLE_TASK_JOIN`, `ENABLE_TASK_ERRNO`, `ENABLE_CONDVAR`, `ENABLE_PRINTF_64`, `ENABLE_STACK_GUARD`), hardware protection/interrupts (`HAS_MPU`, `KERNEL_IRQ_PRIO`), and hardware accelerators resolve at compile time via generated `config.h` constants (`#if`, `_Static_assert`). Apps emit per-entry TCBs/stacks into `.bss.app_tcbs`/`.bss.app_stacks` (or zero `.bss` via `SERVICE_DEFINE`) and opt-in hooks into `.app_init`/`.app_exit`/`.app_event`/`.app_sleep`/`.app_wake`, so unused features and pools emit zero code and zero RAM.
- **Portable Pure-`Makefile` Cross-Compilation**: Building uses pure GNU Make (`rwildcard` with zero `find`/`grep`/`sh -c` dependency) across Linux, macOS, and Windows hosts, with shared `boards/common/toolchain.mk` supporting both GCC (`TOOLCHAIN=gcc`, `CROSS_COMPILE=...`) and Clang/LLVM (`TOOLCHAIN=clang`, `LLVM_TRIPLE=...`), plus `OPT_LEVEL` and `ENABLE_LTO=1`. Host Python is strictly optional (only invoked if a board provides `prepare.py` or an app uses `build.py`).
- **Independent Kernel Submodule**: `kernel/` (`KokoOS_kernel`) has zero dependencies on the OS layer or apps and passes its own standalone test suite (`make test`). On ARMv7E-M, `arch_irq_lock()`, `arch_irq_unlock()`, `arch_yield()`, and `arch_tick_now()` compile `static inline` via `arch_inline.h` (`BASEPRI` = `KERNEL_IRQ_PRIO` for zero-latency high-priority ISRs), with an inline assembly `PendSV` context-switch fast-path when `!(HAS_MPU || ENABLE_STACK_GUARD)`.
- **Unix/Linux Workflow & Lock-Free IPC**: Familiar directory layout (`init/`, `fs/`, `drivers/`, `lib/libc/`, `usr/include/`) with POSIX-style APIs (`pthread_create`, `open`, `read`, `write`, `close`, `ioctl`, `errno`, `sleep`, `usleep`), compile-time typed SPSC rings (`sys/spsc.h`), event flags/wait groups (`sys/event.h`), zero-copy IPC channels (`sys/ipc.h`), and zero-cost C++23 wrappers (`sys/app.hpp`).
- **Multi-Entry, Multi-Role Apps**: Apps register entry points in `.apps` with `APP_DEFINE` / `ENTRY_DEFINE` / `SERVICE_DEFINE` and combinable roles (`APP_ROLE_DAEMON | APP_ROLE_SERVICE | APP_ROLE_COMMAND | APP_ROLE_ONESHOT | APP_ROLE_APP`) plus opt-in `APP_ON_*` hooks—with zero heap allocation.
- **Independent App Development**: Clone `apps/template/` standalone with `sdk/include/` and `sdk/standalone.{c,ld}` to build with `make run`, or drop an app into `apps/` for automatic header syncing (`make sync-sdk`) and single-image linking.

## Quick Start (Linux Host — No Hardware Required)

```sh
# Clone with the kernel submodule
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS

# Run standalone kernel unit tests
make test

# Run kernel and OS/libc/IPC microbenchmarks (host)
make bench

# Build and run the OS (add APPS=<app> or WITH_TEMPLATE=1)
make run

# Inspect static text/data/bss sizes
make size

# Cross-compile for ARMv7E-M (Cortex-M4)
make ARCH=arm

# Sync updated kernel + OS headers into apps/template/sdk/include
make sync-sdk

# Generate Doxygen HTML documentation (requires doxygen)
make docs
```

## Repository Structure

| Path           | Purpose                                                                                                                                                   |
| -------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `kernel/`      | Independent RTOS kernel submodule (`arch/`, `include/`, `src/`, `tests/`, `docs/`)                                                                        |
| `init/`        | OS boot sequence (`os_boot`), `.init_1..3` runner, static app launcher & `.app_*` hook dispatch                                                           |
| `fs/`          | Static `/dev` file descriptor table (`MAX_FILES`, or zero-RAM stdio-only at `0`) and Unix I/O dispatch (`sys_open`, `sys_read`, etc.)                     |
| `drivers/`     | Hardware & host-simulated device drivers (`/dev/tty0`)                                                                                                    |
| `lib/libc/`    | Minimal zero-heap freestanding C library (`string.c`, `stdio.c` with `ENABLE_PRINTF_64`, `stdlib.c`)                                                      |
| `usr/include/` | Public Unix-style OS headers (`unistd.h`, `fcntl.h`, `sys/app.h`, `sys/app.hpp`, `sys/device.h`, `sys/ioctl.h`, `sys/spsc.h`, `sys/event.h`, `sys/ipc.h`) |
| `boards/`      | Target board configurations (`host`, `armv7em_qemu`), `common/toolchain.mk`, and linker scripts                                                           |
| `apps/`        | Application modules (`apps/template/`, etc.)                                                                                                              |
| `Makefile`     | GNU Make build orchestrator, `config.h` generator, `size` report, `docs` generation, and SDK header sync                                                  |
| `Doxyfile`     | Doxygen configuration (`build/docs/html/index.html`) for the C/C++/ASM codebase                                                                           |
| `docs/`        | Full KokoOS documentation (`docs/guide/`, `docs/reference/`, `docs/internals/`)                                                                           |
| `web/`         | KokoOS website & static docs submodule (`web/build.py`)                                                                                                   |
| `AGENTS.md`    | Coding and mandatory documentation guidelines                                                                                                             |

## Documentation

Start at the **[KokoOS Documentation](./docs/README.md)** or jump straight to **[Getting Started](./docs/guide/Getting-Started.md)**.
