# KokoOS Documentation

Welcome to the **KokoOS** documentation (`docs/`). It is organized into `guide/`, `reference/`, and `internals/` and structured like a book: each chapter starts with the mental model (_why_ a mechanism exists and _how_ it flows), walks through concrete examples, and ends with the exact specification.

## Table of Contents

### Part I — Start & Orient

1. **[Getting Started](./guide/Getting-Started.md)** — Prerequisites, cloning with submodules, running `make test` and `make run`, overriding config flags, creating your first app, and ARM cross-builds.
2. **[Architecture & Boot Flow](./internals/Architecture.md)** — The three-layer boundary, zero-unused-overhead static memory model, ELF linker-section packing (`.init_1..3`, `.devices`, `.apps`, `.app_*`, `.bss.app_*`), and the exact boot timeline.

### Part II — Build, Develop & Reference

3. **[Build System & Configuration](./reference/Build-and-Config.md)** — `Makefile` targets (including `make size`), `boards/<target>/config.mk`, all 26 `CONFIG_KEYS` with `_Static_assert` invariants, `compile_commands.json`, and the app build contract.
4. **[Application Development](./guide/App-Development.md)** — `apps/template/` layout (`sdk/standalone.{c,ld}`), standalone vs. integrated builds, `APP_ROLE_*` bitmasks (including `APP_ROLE_APP`), `APP_DEFINE` / `ENTRY_DEFINE` / `SERVICE_DEFINE`, `APP_ON_*` hook macros, `app_spawn()` / `app_list_launchable()`, and the C++23 SDK (`sys/app.hpp`).
5. **[OS API & Driver Reference](./reference/OS-API-Reference.md)** — POSIX file I/O (`MAX_FILES=0` zero-RAM mode, `IOCTL_*` / `ioctl_call`), freestanding `lib/libc/` (`ENABLE_PRINTF_64`), compact `pthread` sync, `DEVICE_DEFINE_SIMPLE` / `DEVICE_DEFINE_WITH_OPS`, and lock-free SPSC / event / IPC headers (`sys/spsc.h`, `sys/event.h`, `sys/ipc.h`).

### Part III — Internals & Porting

6. **[Porting & Hardware Acceleration](./internals/Porting-and-Hardware-Accel.md)** — Implementing `kernel/include/arch.h`, stack frame & PendSV/SysTick contracts, `accel.h` compile-time primitives, and verifying zero overhead with `nm` / `objdump`.
7. **[Codebase Reading Guide](./guide/Reading-Guide.md)** — A 5-phase, file-by-file reading path through the entire repository with checkpoints.

---

## Standalone Kernel Docs (`kernel/` Submodule)

The `kernel/` directory is an independent submodule (`KokoOS_kernel`) with its own concise documentation for standalone use:

- [Kernel README](../kernel/readme.md)
- [Kernel Architecture](../kernel/docs/architecture.md)
- [Scheduler & Synchronization](../kernel/docs/scheduler-and-sync.md)
- [Architecture Porting Guide](../kernel/docs/arch-porting.md)

## Conventions Used

- **Compile-time flags** (e.g., `ENABLE_SLEEP_HOOKS=0`) are preprocessor macros generated into `build/<target>/config_include/config.h` and guarded by `kernel/include/config_defaults.h`.
- **Priorities**: `0` is the **highest** priority; `MAX_PRIORITIES - 1` is reserved for the kernel idle task.
- **Error returns**:
  - `pthread_*` and `sched_task_*` functions return `0` on success or a **positive** `errno` code (`EINVAL`, `ENOMEM`, `EBUSY`, etc.).
  - POSIX I/O functions (`open`, `read`, `write`, `close`, `ioctl`) return `-1` on failure and store the positive error code in per-task `errno`.
  - Driver `file_ops_t` callbacks return `>= 0` on success or **negative** `-errno` on failure.
