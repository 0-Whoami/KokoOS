# Architecture

The OS is structured in three strict layers following Unix/Linux separation of concerns:

```text
+---------------------------------------------------------------+
|  apps/  (User Applications — standard C main(), multi-entry)  |
+---------------------------------------------------------------+
|  OS Layer: init/ · fs/ · drivers/ · lib/libc/ · usr/include/  |
+---------------------------------------------------------------+
|  kernel/ (Independent Git Submodule: sched · pthread · arch)  |
+---------------------------------------------------------------+
```

## 1. Layer Boundaries

- **`kernel/` (`KokoOS_kernel` submodule)**:
  Contains only CPU architecture backends (`arch/`), the O(1) priority bitmap scheduler (`src/sched.c`), POSIX thread/mutex/condvar primitives (`src/pthread.c`), per-task `errno`, and compile-time hardware acceleration primitives (`include/accel.h`). It never includes headers from `usr/include/`, `fs/`, `drivers/`, or `apps/`.
- **OS Layer (`KokoOS` root)**:
  - `init/main.c`: Runs `.init_1..3` initcalls, executes `on_init` app hooks, spawns `APP_ROLE_DAEMON` and `APP_ROLE_ONESHOT` entries, and connects idle sleep hooks.
  - `fs/file.c`: Maps file descriptors (`0..2` bound to `/dev/tty0`, `3..MAX_FILES-1` via `open()`) to static drivers registered in `.devices`.
  - `drivers/`: Implements `/dev/*` devices (`tty.c`, `tty_host.c`).
  - `lib/libc/`: Minimal zero-heap freestanding C primitives (`os_memcpy`, `os_vsnprintf`, `os_strtol`, etc.).

## 2. Static Memory & Zero-Overhead Discovery

- **Static Pools**: Task control blocks, default stacks, launch descriptors, and file descriptor slots are statically sized at compile time (`MAX_TASKS`, `DEFAULT_STACK_SIZE`, `MAX_FILES`). No heap allocator (`malloc`) is required.
- **ELF Linker Sections**:
  - `.init_1` (`INIT_ARCH`), `.init_2` (`INIT_DRIVER`), `.init_3` (`INIT_FS`)
  - `.devices` (`DEVICE_DEFINE`)
  - `.apps` (`APP_DEFINE`, `ENTRY_DEFINE`)

The linker packs all entries contiguously in flash/data (`__start_*` .. `__stop_*`) with `KEEP()` in `boards/*/sections.ld` / `memory.ld`. Adding or removing apps or drivers requires **zero edits** to `init/main.c` or `fs/file.c`.

## 3. Coding Rules (`AGENTS.md`)

1. **Flow-of-execution order**: Internal helpers appear before callers; no internal forward declarations.
2. **Compile-time resolution**: All board features and accelerator presence resolve via `#if` and `_Static_assert`.
3. **Generic naming**: Short, domain-standard names without project/brand prefixes.
4. **Zero-cost abstractions**: Disabled hooks (`ENABLE_APP_HOOKS=0`, `ENABLE_SLEEP_HOOKS=0`) and absent accelerators (`HAS_*=0`) compile out completely.
