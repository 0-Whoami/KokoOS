# Chapter 2: Architecture & Boot Flow

KokoOS is built around three ideas: **strict layer isolation**, **zero dynamic allocation**, and **linker-driven discovery**. Understanding these three ideas makes the entire codebase predictable.

---

## 1. The Three-Layer Boundary

```text
+---------------------------------------------------------------+
|  apps/       User Applications (standard main(), multi-entry) |
+---------------------------------------------------------------+
|  OS Layer    init/ · fs/ · drivers/ · lib/libc/ · usr/include/|
+---------------------------------------------------------------+
|  kernel/     Independent Submodule (arch/ · sched · pthread)  |
+---------------------------------------------------------------+
```

The dependency arrow points strictly downward:

- **`kernel/` (`KokoOS_kernel` submodule)** knows nothing about filesystems, device drivers, `stdio.h`, or `apps/`. It compiles standalone (`make test`) using only `kernel/include/` and `config.h`.
  - On `TARGET_HOST`, host HAL files (`kernel/arch/host/arch.c` and `drivers/tty_host.c`) are compiled with `HAL_CFLAGS` and `-Ibuild/<target>/config_include` so they can use Linux host headers (`<ucontext.h>`, `<sys/syscall.h>`) without colliding with KokoOS's own `usr/include/` headers.
- **OS Layer** glues the kernel to hardware and applications:
  - `init/main.c`: Drives `os_boot()`, runs `.init_1..3` initcalls, dispatches app hooks, and spawns boot threads.
  - `fs/file.c`: Implements the static file descriptor table (`fd_table[MAX_FILES]`) and `/dev/*` dispatch.
  - `drivers/`: Implements device drivers (`tty.c` + `tty_host.c` for `/dev/tty0`).
  - `lib/libc/`: Freestanding, zero-heap implementations of `string.h`, `stdio.h`, and `stdlib.h`.
  - `usr/include/`: The public Unix-style API exposed to apps.
- **`apps/`** only include headers from `usr/include/` and `kernel/include/`.

---

## 2. Static Memory Model (Zero `malloc`)

Every core table in KokoOS is statically sized at compile time from `config.h` constants. There is **no heap allocator** in the kernel or OS layer:

| Table / Pool            | Location             | Size Constant                    | Purpose                                                             |
| ----------------------- | -------------------- | -------------------------------- | ------------------------------------------------------------------- |
| Task Control Blocks     | `kernel/src/sched.c` | `MAX_TASKS`                      | One `task_t` per thread (slot `0` is the idle task)                 |
| Default Task Stacks     | `kernel/src/sched.c` | `MAX_TASKS * DEFAULT_STACK_SIZE` | Used when `pthread_create` does not supply a custom stack           |
| Boot Launch Descriptors | `init/main.c`        | `MAX_TASKS`                      | `boot_launch_args[MAX_TASKS]` holds `argc`/`argv` for `app_spawn()` |
| File Descriptor Table   | `fs/file.c`          | `MAX_FILES`                      | Slots `0..2` bound to `/dev/tty0`; `3..MAX_FILES-1` for `open()`    |

Because all sizes are known at link time, `arm-none-eabi-size` (or `size`) tells you your exact RAM footprint before flashing.

---

## 3. ELF Linker-Section Discovery

In many embedded OSes, adding a driver or app means editing a central table in `main.c`. KokoOS avoids this using **custom ELF sections** and linker-provided boundary symbols.

When you write `INIT_FS(fs_init)`, `DEVICE_DEFINE(...)`, `APP_DEFINE(...)`, or `ENTRY_DEFINE(...)`, the macro places a `static const` struct or function pointer into a named ELF section with `__attribute__((used, retain, aligned(...)))`:

| Section    | Macro                                   | Header                     | Element Type                    | Consumer                                          |
| ---------- | --------------------------------------- | -------------------------- | ------------------------------- | ------------------------------------------------- |
| `.init_1`  | `INIT_ARCH(fn)`                         | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.init_2`  | `INIT_DRIVER(fn)`                       | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.init_3`  | `INIT_FS(fn)`                           | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.devices` | `DEVICE_DEFINE(...)`                    | `usr/include/sys/device.h` | `device_t`                      | `fs/file.c` (`device_find`)                       |
| `.apps`    | `APP_DEFINE(...)` / `ENTRY_DEFINE(...)` | `usr/include/sys/app.h`    | `app_entry_t`                   | `init/main.c` (`os_boot`, `app_find`, `app_list`) |

Both `boards/host/sections.ld` and `boards/armv7em_qemu/memory.ld` wrap each section with `KEEP()` and export `__start_<name>` and `__stop_<name>` symbols:

```ld
.apps : ALIGN(8) {
    __start_apps = .;
    KEEP(*(.apps))
    __stop_apps = .;
}
```

### Why `--whole-archive` Matters

In static libraries (`.a`), the linker normally pulls in an object file _only_ if another object references one of its symbols. Because `.apps` and `.devices` entries are `static` and discovered solely by iterating `__start_*` to `__stop_*`, `Makefile` wraps `$(APP_ARCHIVES)` and `$(OS_LIB)` in `-Wl,--whole-archive ... -Wl,--no-whole-archive`. That guarantees every registered app and driver is linked into the final binary.

---

## 4. Exact Boot Timeline

```mermaid
flowchart TD
    A["Reset_Handler (ARM) or main() (Host)"] --> B["os_boot() in init/main.c"]
    B --> C["sched_init() — init task pool & idle task (slot 0)"]
    C --> D["Run .init_1 (INIT_ARCH) callbacks"]
    D --> E["Run .init_2 (INIT_DRIVER) callbacks"]
    E --> F["Run .init_3 (INIT_FS) callbacks — fs_init() binds fd 0..2 to tty0"]
    F --> G{"ENABLE_APP_HOOKS == 1?"}
    G -- Yes --> H["Call e->on_init() for every entry in .apps"]
    G -- No --> I["Scan .apps for APP_ROLE_DAEMON | APP_ROLE_ONESHOT"]
    H --> I
    I --> J["app_spawn() creates a pthread for each matching entry"]
    J --> K["sched_start() — switches to highest-priority ready task"]
```

### What Happens During Runtime & Idle

- **Preemption & Scheduling**: `kernel/src/sched.c` maintains a 32-bit `ready_mask` (`MAX_PRIORITIES <= 32`). Priority `0` is highest; `MAX_PRIORITIES - 1` is the idle task.
- **App Exit**: When an entry function returns from `app_thread_runner()`, `on_stop()` is called (if `ENABLE_APP_HOOKS == 1` and `e->on_stop != NULL`), and the thread exits cleanly.
- **Tickless Idle & Sleep Hooks**: When no user task is ready, the idle task computes `wait_ticks` until the next sleeping task wakes, calls `sched_on_sleep_enter()` -> `app_notify_sleep()` (if `ENABLE_SLEEP_HOOKS == 1`), enters `arch_idle_sleep(wait_ticks)`, and on wake calls `sched_on_sleep_exit()` -> `app_notify_wake()`.

---

## 5. Coding Rules (`AGENTS.md`)

1. **Flow-of-execution order**: Internal helpers appear before callers; no internal forward declarations.
2. **Compile-time resolution**: Feature flags and hardware accelerators resolve via `#if` and `_Static_assert`.
3. **Generic naming**: Short, domain-standard names without project prefixes (`INIT_FS`, `MAX_TASKS`, `app_entry_t`).
4. **Zero-cost abstractions**: Disabled hooks (`ENABLE_APP_HOOKS=0`, `ENABLE_SLEEP_HOOKS=0`, `ENABLE_EVENTS=0`) and absent accelerators (`HAS_*=0`) compile out completely.
5. **Mandatory documentation**: Every change to build rules, config keys, public APIs, or kernel/OS behavior must update the affected docs before pushing.

---

**Previous:** [Chapter 1: Getting Started](./Getting-Started.md) | **Next:** [Chapter 3: Build System & Configuration](./Build-and-Config.md)
