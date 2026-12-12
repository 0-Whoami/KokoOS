# KokoOS Documentation

Welcome to the **KokoOS** documentation (`docs/`). It is organized into `guide/`, `reference/`, and `internals/` and structured like a book: each chapter starts with the mental model (_why_ a mechanism exists and _how_ it flows), walks through concrete examples, and ends with the exact specification.

## Table of Contents

### Part I — Start & Orient

1. **[Getting Started](./guide/Getting-Started.md)** — Prerequisites, cloning with [submodules](./glossary.md#submodule), running `make test` and `make run`, overriding config flags, creating your first [app](./glossary.md#app), and [ARMv7E-M](./glossary.md#armv7e-m) cross-builds.
2. **[Architecture & Boot Flow](./internals/Architecture.md)** — The boundary between apps, OS services, and the [kernel](./glossary.md#kernel); its [scheduler](./glossary.md#scheduler); and registered [devices](./glossary.md#device). It covers static memory and ELF [linker-section](./glossary.md#linker-section) packing (`.init_1..3`, `.devices`, `.apps`, `.app_*`, and [`.bss`](./glossary.md#bss) app sections), then the boot timeline.

### Part II — Build, Develop & Reference

3. **[Build System & Configuration](./reference/Build-and-Config.md)** — `Makefile` targets (including `make size`), `boards/<target>/config.mk`, all 30 [`CONFIG_KEYS`](./glossary.md#config_keys) with [`_Static_assert`](./glossary.md#_static_assert) invariants, `compile_commands.json`, and the app build contract.
4. **[Application Development](./guide/App-Development.md)** — `apps/template/` layout (`sdk/standalone.{c,ld}`), standalone vs. integrated builds, `APP_ROLE_*` bitmasks (including `APP_ROLE_APP`), `APP_DEFINE` / `ENTRY_DEFINE` / `SERVICE_DEFINE`, `APP_ON_*` hook macros, `app_spawn()` / `app_list_launchable()`, and the C++23 [SDK](./glossary.md#sdk) (`sys/app.hpp`).
5. **[OS API & Driver Reference](./reference/OS-API-Reference.md)** — [POSIX](./glossary.md#posix) file I/O (`MAX_FILES=0` zero-RAM mode, [ioctl](./glossary.md#ioctl) macros), [freestanding](./glossary.md#freestanding) [`libc`](./glossary.md#libc) (`ENABLE_PRINTF_64`), compact `pthread` sync, `DEVICE_DEFINE_SIMPLE` / `DEVICE_DEFINE_WITH_OPS`, and [lock-free](./glossary.md#lock-free) [SPSC](./glossary.md#spsc), [event flag](./glossary.md#event-flags), and typed message-channel headers (`sys/spsc.h`, `sys/event.h`, `sys/ipc.h`).

### Part III — Internals & Porting

6. **[Porting & Hardware Acceleration](./internals/Porting-and-Hardware-Accel.md)** — Implementing `kernel/include/arch.h`, [stack frame](./glossary.md#stack-frame), [PendSV](./glossary.md#pendsv), and [SysTick](./glossary.md#systick) contracts, `accel.h` [compile-time](./glossary.md#compile-time) primitives, and verifying zero overhead with `nm` / `objdump`.
7. **[Codebase Reading Guide](./guide/Reading-Guide.md)** — A 5-phase, file-by-file reading path through the entire repository with checkpoints.

---

## Standalone [Kernel](./glossary.md#kernel) Docs (`kernel/` Submodule)

The `kernel/` directory is an independent submodule (`KokoOS_kernel`) with its own concise documentation for standalone use:

- [Kernel README](../kernel/readme.md)
- [Kernel Architecture](../kernel/docs/architecture.md)
- [Scheduler & Synchronization](../kernel/docs/scheduler-and-sync.md)
- [Architecture Porting Guide](../kernel/docs/arch-porting.md)

## Conventions Used

- **[Compile-time](./glossary.md#compile-time) flags** (e.g., `ENABLE_SLEEP_HOOKS=0`) are preprocessor macros generated into `build/<target>/config_include/config.h` and guarded by `kernel/include/config_defaults.h`.
- **[Priorities](./glossary.md#priority)**: `0` is the **highest** priority; `MAX_PRIORITIES - 1` is reserved for the kernel [idle task](./glossary.md#idle-task). Verified by `MAX_PRIORITIES` in `kernel/include/config_defaults.h` and `IDLE_PRIORITY` in `kernel/src/sched.c`.
- **Error returns**:
  - `pthread_*` and `sched_task_*` functions return `0` on success or a **positive** [`errno`](./glossary.md#errno) code (`EINVAL`, `ENOMEM`, `EBUSY`, etc.).
  - [POSIX](./glossary.md#posix) I/O functions (`open`, `read`, `write`, `close`, `ioctl`) return `-1` on failure and store the positive error code in per-task [`errno`](./glossary.md#errno).
  - Driver `file_ops_t` callbacks return `>= 0` on success or **negative** `-errno` on failure.
  These conventions are declared in `kernel/include/pthread.h`, `usr/include/unistd.h`, and `usr/include/sys/device.h`, and implemented in `fs/file.c`.

## Source file map

These tracked source paths are covered by the chapters above.

### Application SDK — [Application Development](./guide/App-Development.md) and [OS API Reference](./reference/OS-API-Reference.md)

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
- `apps/template/sdk/standalone.c`
- `apps/template/sdk/standalone.ld`

### Build and porting — [Build System](./reference/Build-and-Config.md) and [Porting](./internals/Porting-and-Hardware-Accel.md)

- `boards/common/toolchain.mk`
- `kernel/arch/arm/armv7em/arch.c`
- `kernel/arch/arm/armv7em/arch_inline.h`
- `kernel/arch/arm/armv7em/context.S`

### C library — [OS API Reference](./reference/OS-API-Reference.md)

- `usr/include/stdio.h`
- `usr/include/fcntl.h`
- `usr/include/stdlib.h`
- `usr/include/string.h`
