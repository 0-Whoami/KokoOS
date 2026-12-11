# Chapter 2: Architecture & Boot Flow

KokoOS is built around three ideas: **strict layer isolation**, **zero-unused-overhead static sizing**, and **linker-section packing**.

### Mental Model: Why Zero-Unused-Overhead + Linker-Section Packing Works

Rather than sizing one giant monolithic task/stack/hook array for `MAX_TASKS`, KokoOS splits resources along two axes:
1. **Static-per-entry allocation via linker sections**: Each `APP_DEFINE` / `ENTRY_DEFINE` emits its own `task_t` into `.bss.app_tcbs` and exact-sized stack into `.bss.app_stacks` (aligned to `APP_STACK_ALIGN`: `32` bytes when `HAS_MPU`, else `16`), while its descriptor sits in `.apps`. Hook/event-only services registered with `SERVICE_DEFINE` / `SERVICE_DEFINE_EX` emit only an `app_entry_t` in `.apps` with zero `.bss.app_tcbs` / `.bss.app_stacks` overhead. Opt-in hooks (`APP_ON_INIT`, `APP_ON_EXIT`, `ENTRY_ON_EXIT`, `APP_ON_EVENT`, `APP_ON_SLEEP`, `APP_ON_WAKE`) sit in dedicated `.app_*` sections instead of bloating every `app_entry_t`.
2. **Opt-in runtime pools**: `MAX_DYNAMIC_TASKS=0` compiles out `dyn_tasks[]` and `default_stacks[][]` completely (`0` bytes `.bss`), `MAX_FILES=0` compiles out `fd_table[]` (routing stdio `0..2` directly to `"tty0"`), `MAX_SPAWN_SLOTS=0` strips `spawn_slots[]` and `spawn_entry_runner()`, and `IDLE_STACK_SIZE` sizes the idle task's stack independently of user stacks.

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
  - `init/main.c`: Drives `os_boot()`, runs `.init_1..3` and `.app_init` initcalls, dispatches `.app_exit`/`.app_event`/`.app_sleep`/`.app_wake` hooks, and starts static/dynamic app threads.
  - `fs/file.c`: Implements the static file descriptor table (`fd_devs[MAX_FILES]` by default, `fd_table[MAX_FILES]` when `ENABLE_FD_ACCESS_CHECK=1`, or zero-RAM stdio-only mode when `MAX_FILES == 0`) and `/dev/*` dispatch.
  - `drivers/`: Implements device drivers (`tty.c` + `tty_host.c` for `/dev/tty0`).
  - `lib/libc/`: Freestanding, zero-heap implementations of `string.h`, `stdio.h`, and `stdlib.h`.
  - `usr/include/`: The public Unix/C++23 API exposed to apps (`sys/app.h`, `sys/app.hpp`, `sys/spsc.h`, `sys/event.h`, `sys/ipc.h`, `sys/device.h`, `sys/ioctl.h`, etc.).
- **`apps/`** only include headers from `usr/include/` and `kernel/include/`.

---

## 2. Static Memory Model (Zero `malloc`, Zero Unused Overhead)

Every core table in KokoOS is statically sized at compile time from `config.h` constants. There is **no heap allocator** in the kernel or OS layer:

| Table / Pool                   | Location              | Size / Guard                               | Purpose                                                                                             |
| ------------------------------ | --------------------- | ------------------------------------------ | --------------------------------------------------------------------------------------------------- |
| Task Slot Pointers             | `kernel/src/sched.c`  | `task_t *task_slots[MAX_TASKS]`            | Maps `uint8_t` slot IDs (`0..MAX_TASKS-1`) to static or dynamic `task_t` (`0` = idle)               |
| Idle Task & Stack              | `kernel/src/sched.c`  | `idle_task` + `idle_stack[IDLE_STACK_SIZE]`| Dedicated TCB and `STACK_ALIGN`-aligned stack (`32` B if `HAS_MPU`, else `16` B) for slot `0`       |
| Dynamic Task & Stack Pool      | `kernel/src/sched.c`  | `MAX_DYNAMIC_TASKS * (sizeof(task_t) + DEFAULT_STACK_SIZE)` | Used by `sched_task_create()` / `pthread_create()`; **0 bytes** when `MAX_DYNAMIC_TASKS == 0`       |
| Static App TCBs & Stacks       | `.bss.app_tcbs` / `.bss.app_stacks` | Exact per-entry `task_t` + `stack_bytes` | Emitted per `APP_DEFINE` / `ENTRY_DEFINE` (`0` B for `SERVICE_DEFINE*`); launched with `sched_task_create_static()` |
| Spawn Argument Slots           | `init/main.c`         | `spawn_slots[MAX_SPAWN_SLOTS]` (`4`)       | Temporary `argc`/`argv` handoff when `app_spawn()` is called with `argc > 0 && argv`; **0 bytes** (omits `spawn_entry_runner()`) when `MAX_SPAWN_SLOTS == 0` |
| File Descriptor Table          | `fs/file.c`           | `fd_devs[MAX_FILES]` (`fd_table[MAX_FILES]` if `ENABLE_FD_ACCESS_CHECK=1`) | Slots `0..2` bound to `tty0`; `3..MAX_FILES-1` for `open()`; **0 bytes** when `MAX_FILES == 0` |

Because all sizes are known at link time, `make size` (`arm-none-eabi-size` or `size`) reports your exact RAM footprint before flashing.

---

## 3. ELF Linker-Section Discovery & Packing

In many embedded OSes, adding a driver, app, or hook means editing a central table in `main.c`. KokoOS avoids this using **custom ELF sections** and linker-provided boundary symbols.

When you use the registration macros, each item is placed as a `static` object into a named ELF section with `__attribute__((used, retain, aligned(...)))`:

| Section           | Macro                                      | Header                     | Element Type                    | Consumer                                          |
| ----------------- | ------------------------------------------ | -------------------------- | ------------------------------- | ------------------------------------------------- |
| `.init_1`         | `INIT_ARCH(fn)`                            | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.init_2`         | `INIT_DRIVER(fn)`                          | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.init_3`         | `INIT_FS(fn)`                              | `usr/include/sys/init.h`   | `init_call_t` (`int (*)(void)`) | `init/main.c` (`os_boot`)                         |
| `.devices`        | `DEVICE_DEFINE*`                           | `usr/include/sys/device.h` | `device_t`                      | `fs/file.c` (`device_find`)                       |
| `.apps`           | `APP_DEFINE*` / `ENTRY_DEFINE*` / `SERVICE_DEFINE*` | `usr/include/sys/app.h` | `app_entry_t`             | `init/main.c` (`os_boot`, `app_find`, `app_list`, `app_list_launchable`) |
| `.app_init`       | `APP_ON_INIT(fn)`                          | `usr/include/sys/app.h`    | `app_init_fn_t`                 | `init/main.c` (`os_boot`, `#if ENABLE_APP_HOOKS`) |
| `.app_exit`       | `APP_ON_EXIT(fn)` / `ENTRY_ON_EXIT(id, fn)` | `usr/include/sys/app.h`   | `app_exit_hook_t`               | `init/main.c` (`run_exit_hooks`, `#if ENABLE_APP_HOOKS`) |
| `.app_event`      | `APP_ON_EVENT(fn)`                         | `usr/include/sys/app.h`    | `app_event_fn_t`                | `init/main.c` (`app_broadcast_event`, `#if ENABLE_APP_HOOKS && ENABLE_EVENTS`) |
| `.app_sleep`      | `APP_ON_SLEEP(fn)`                         | `usr/include/sys/app.h`    | `app_sleep_fn_t`                | `init/main.c` (`app_notify_sleep`, `#if ENABLE_SLEEP_HOOKS`) |
| `.app_wake`       | `APP_ON_WAKE(fn)`                          | `usr/include/sys/app.h`    | `app_wake_fn_t`                 | `init/main.c` (`app_notify_wake`, `#if ENABLE_SLEEP_HOOKS`) |
| `.bss.app_tcbs`   | `APP_DEFINE*` / `ENTRY_DEFINE*`            | `usr/include/sys/app.h`    | `task_t` (`NOLOAD`, `ALIGN(8)`) | `e->tcb` -> `sched_task_create_static()`          |
| `.bss.app_stacks` | `APP_DEFINE*` / `ENTRY_DEFINE*`            | `usr/include/sys/app.h`    | `uint8_t[]` (`NOLOAD`, `APP_STACK_ALIGN`: `32` if `HAS_MPU`, else `16`) | `e->stack` -> `sched_task_create_static()` |

Both `boards/host/sections.ld` (`INSERT AFTER .data` / `INSERT AFTER .bss`) and `boards/armv7em_qemu/memory.ld` wrap each section with `KEEP()` and export `__start_<name>` and `__stop_<name>` symbols:

```ld
.apps : ALIGN(8) {
    __start_apps = .;
    KEEP(*(.apps))
    __stop_apps = .;
}
```

### Why `--whole-archive` Matters

In static libraries (`.a`), the linker normally pulls in an object file _only_ if another object references one of its symbols. Because `.apps`, `.app_*`, and `.devices` entries are `static` and discovered solely by iterating `__start_*` to `__stop_*`, `Makefile` wraps `$(APP_ARCHIVES)` and `$(OS_LIB)` in `-Wl,--whole-archive ... -Wl,--no-whole-archive`. That guarantees every registered app, hook, and driver is linked into the final binary.

---

## 4. Exact Boot Timeline

```mermaid
flowchart TD
    A["Reset_Handler (ARM) or main() (Host)"] --> B["os_boot() in init/main.c"]
    B --> C["sched_init() — init task_slots[], dyn_tasks[] (if > 0), idle_task (slot 0)"]
    C --> D["Run .init_1 (INIT_ARCH) callbacks"]
    D --> E["Run .init_2 (INIT_DRIVER) callbacks"]
    E --> F["Run .init_3 (INIT_FS) callbacks — fs_init() binds fd 0..2 to tty0 (if MAX_FILES > 0)"]
    F --> G{"ENABLE_APP_HOOKS == 1?"}
    G -- Yes --> H["Call each fn in .app_init"]
    G -- No --> I["Scan .apps for APP_ROLE_DAEMON | APP_ROLE_ONESHOT (with non-NULL entry/tcb/stack)"]
    H --> I
    I --> J["sched_task_create_static(e->tcb, e->stack, e->stack_size, ...)"]
    J --> K["sched_start() — switches to highest-priority ready task"]
```

### What Happens During Runtime & Idle

- **Preemption & Scheduling**: `kernel/src/sched.c` maintains a 32-bit `ready_mask` (`MAX_PRIORITIES <= 32`). Priority `0` is highest; `MAX_PRIORITIES - 1` is the idle task.
- **App Exit**: When an entry function returns from `boot_entry_runner()` or `spawn_entry_runner()`, `run_exit_hooks(e)` iterates `.app_exit` (if `ENABLE_APP_HOOKS == 1`) and invokes every hook whose `h->entry == e`, then the thread exits cleanly.
- **Tickless Idle & Sleep Hooks**: When no user task is ready, the idle task computes `wait_ticks` until the next sleeping task wakes, calls `sched_on_sleep_enter()` -> `app_notify_sleep()` (iterating `.app_sleep` if `ENABLE_SLEEP_HOOKS == 1`), enters `arch_idle_sleep(wait_ticks)`, and on wake calls `sched_on_sleep_exit()` -> `app_notify_wake()` (iterating `.app_wake`).

---

## 5. Coding Rules (`AGENTS.md`)

1. **Flow-of-execution order**: Internal helpers appear before callers; no internal forward declarations.
2. **Compile-time resolution**: Feature flags and hardware accelerators resolve via `#if` and `_Static_assert`.
3. **Generic naming**: Short, domain-standard names without project prefixes (`INIT_FS`, `MAX_TASKS`, `app_entry_t`).
4. **Zero-cost abstractions**: Disabled hooks (`ENABLE_APP_HOOKS=0`, `ENABLE_SLEEP_HOOKS=0`, `ENABLE_EVENTS=0`), `MAX_DYNAMIC_TASKS=0`, `MAX_FILES=0`, and absent accelerators (`HAS_*=0`) compile out completely.
5. **Mandatory documentation**: Every change to build rules, config keys, public APIs, or kernel/OS behavior must update the affected docs before pushing.

---

**Previous:** [Chapter 1: Getting Started](../guide/Getting-Started.md) | **Next:** [Chapter 3: Build System & Configuration](../reference/Build-and-Config.md)
