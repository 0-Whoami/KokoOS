# KokoOS

**KokoOS** is a minimal, deterministic, Unix/Linux-style RTOS written in C (C23/C2x) for near-bare-metal speed and footprint.

## Highlights

- **Zero-Overhead Compile-Time Configuration**: Target capabilities, pool sizes, hooks, and hardware accelerators resolve at compile time via generated `config.h` constants (`#if`, `_Static_assert`). Disabled features emit zero code and zero runtime branches.
- **Pure `Makefile` Build (Zero Mandatory Python)**: Building requires only `make`, `gcc`, and `binutils`. Host Python is strictly optional for board/app compile-time codegen (`prepare.py` / `build.py`).
- **Independent Kernel Submodule**: `kernel/` (`KokoOS_kernel`) has zero dependencies on the OS layer or apps and passes its own standalone test suite (`make test`).
- **Unix/Linux Workflow**: Familiar directory layout (`init/`, `fs/`, `drivers/`, `lib/libc/`, `usr/include/`) and POSIX-style APIs (`pthread_create`, `open`, `read`, `write`, `close`, `ioctl`, `errno`, `sleep`, `usleep`).
- **Multi-Entry, Multi-Role Apps**: Apps register one or more entry points in `.apps` with combinable roles (`APP_ROLE_DAEMON | APP_ROLE_SERVICE | APP_ROLE_COMMAND | APP_ROLE_ONESHOT`) and optional lifecycle/sleep/event hooks—with zero RAM overhead.
- **Independent App Development**: Clone `apps/template/` standalone with `sdk/include/` and build with `make`, or drop into `apps/` for automatic header syncing and single-image linking.

## Quick Start (Linux Host — No Hardware Required)

```sh
# Run standalone kernel unit tests
make test

# Build and run the OS with the reference template app
make run WITH_TEMPLATE=1

# Sync updated kernel + OS headers into apps/template/sdk/include
make sync-sdk
```

## Repository Structure

| Path           | Purpose                                                                                         |
| -------------- | ----------------------------------------------------------------------------------------------- |
| `kernel/`      | Independent RTOS kernel submodule (`arch/`, `include/`, `src/`, `tests/`, `docs/`)              |
| `init/`        | OS boot sequence (`os_boot`), initcall runner, app launcher & hook dispatch                     |
| `fs/`          | Static `/dev` file descriptor table and Unix I/O dispatch (`sys_open`, `sys_read`, `sys_write`) |
| `drivers/`     | Hardware & host-simulated device drivers (`/dev/tty0`)                                          |
| `lib/libc/`    | Minimal zero-bloat freestanding C library (`string.c`, `stdio.c`, `stdlib.c`)                   |
| `usr/include/` | Public Unix-style OS headers auto-synced to apps                                                |
| `boards/`      | Target board configurations (`host`, `armv7em_qemu`) and linker scripts                         |
| `apps/`        | Application modules (`apps/template/`, `apps/wisp/`, etc.)                                      |
| `Makefile`     | Pure GNU Make build orchestrator, config generator, and header sync                             |
| `docs/wiki/`   | Detailed project documentation and wiki                                                         |

## Documentation

Start at the [Wiki Home](./docs/wiki/Home.md).
