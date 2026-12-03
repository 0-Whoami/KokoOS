# KokoOS

**KokoOS** is a minimal, deterministic, Unix/Linux-style RTOS written in C (`-std=c2x` / C23) for near-bare-metal speed and footprint.

## Highlights

- **Zero-Overhead Compile-Time Configuration**: Target capabilities, static pool sizes, hooks, and hardware accelerators resolve at compile time via generated `config.h` constants (`#if`, `_Static_assert`). Disabled features emit zero code and zero runtime branches.
- **Pure `Makefile` Build**: Building requires only `make`, `gcc`, and `binutils` (`ar`, `objcopy`, `ld`). Host Python is strictly optional (only invoked if a board provides `prepare.py` or an app uses `build.py`).
- **Independent Kernel Submodule**: `kernel/` (`KokoOS_kernel`) has zero dependencies on the OS layer or apps and passes its own standalone test suite (`make test`).
- **Unix/Linux Workflow**: Familiar directory layout (`init/`, `fs/`, `drivers/`, `lib/libc/`, `usr/include/`) and POSIX-style APIs (`pthread_create`, `open`, `read`, `write`, `close`, `ioctl`, `errno`, `sleep`, `usleep`).
- **Multi-Entry, Multi-Role Apps**: Apps register one or more entry points in `.apps` with combinable roles (`APP_ROLE_DAEMON | APP_ROLE_SERVICE | APP_ROLE_COMMAND | APP_ROLE_ONESHOT`) and optional lifecycle/sleep/event hooks—with zero heap allocation.
- **Independent App Development**: Clone `apps/template/` standalone with `sdk/include/` and build with `make run`, or drop an app into `apps/` for automatic header syncing and single-image linking.

## Quick Start (Linux Host — No Hardware Required)

```sh
# Clone with the kernel submodule
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS

# Run standalone kernel unit tests
make test

# Build and run the OS with the reference template app
make run WITH_TEMPLATE=1

# Cross-compile for ARMv7E-M (Cortex-M4)
make ARCH=arm

# Sync updated kernel + OS headers into apps/template/sdk/include
make sync-sdk
```

## Repository Structure

| Path           | Purpose                                                                                                       |
| -------------- | ------------------------------------------------------------------------------------------------------------- |
| `kernel/`      | Independent RTOS kernel submodule (`arch/`, `include/`, `src/`, `tests/`, `docs/`)                            |
| `init/`        | OS boot sequence (`os_boot`), initcall runner, app launcher & hook dispatch                                   |
| `fs/`          | Static `/dev` file descriptor table (`MAX_FILES`) and Unix I/O dispatch (`sys_open`, `sys_read`, `sys_write`) |
| `drivers/`     | Hardware & host-simulated device drivers (`/dev/tty0`)                                                        |
| `lib/libc/`    | Minimal zero-heap freestanding C library (`string.c`, `stdio.c`, `stdlib.c`)                                  |
| `usr/include/` | Public Unix-style OS headers (`unistd.h`, `fcntl.h`, `sys/app.h`, `sys/device.h`, etc.)                       |
| `boards/`      | Target board configurations (`host`, `armv7em_qemu`) and linker scripts                                       |
| `apps/`        | Application modules (`apps/template/`, etc.)                                                                  |
| `Makefile`     | GNU Make build orchestrator, `config.h` generator, and SDK header sync                                        |
| `docs/wiki/`   | Full KokoOS documentation book and specifications                                                             |
| `AGENTS.md`    | Coding and mandatory documentation guidelines                                                                 |

## Documentation

Start at the **[KokoOS Wiki](./docs/wiki/Home.md)** or jump straight to **[Getting Started](./docs/wiki/Getting-Started.md)**.
