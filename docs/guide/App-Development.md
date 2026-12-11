# Chapter 4: Application Development

Applications in KokoOS are written in standard C (`-std=c2x` / C23), with optional C++ (`-std=c++2b`, `-fno-exceptions -fno-rtti`) and assembly (`.S`) sources. Each app can expose **one or multiple entry points**, combine roles with bitmasks, emit exact-sized static TCBs/stacks, attach opt-in lifecycle hooks, and run either linked inside the OS image (`STANDALONE=0`) or standalone on Linux (`STANDALONE=1`).

---

## 1. Template Layout (`apps/template/`)

```text
apps/template/
├── Makefile          # Handles both STANDALONE=0 (OS) and STANDALONE=1 (host)
├── sdk/
│   ├── include/      # Synced copy of kernel/include + usr/include + config.h
│   ├── standalone.c  # Minimal Linux host shim (ucontext threads, 5B mutex, 2B condvar)
│   └── standalone.ld # Optional linker script exporting .init_1..3, .devices, .apps, .app_*, .bss.app_*
├── src/
│   └── main.c        # App source (Makefile scans src/ recursively for *.c, *.cpp, *.S)
└── tests/
    ├── test_sdk_c.c   # Standalone C SDK integration tests
    └── test_sdk_cpp.cpp # Standalone C++23 SDK integration tests
```

- **In-tree OS build (`STANDALONE=0`)**: The root `Makefile` passes `SDK_FLAGS` pointing directly to the live `kernel/include/`, `usr/include/`, and `build/<target>/config_include/`, ignoring `sdk/standalone.c`.
- **Standalone build (`STANDALONE=1`)**: Compiling against `sdk/include/` and linking `sdk/standalone.c` provides cooperative `ucontext` scheduling, 5-byte `pthread_mutex_t` / 2-byte `pthread_cond_t` ABI compatibility, and a `weak` `main()` lifecycle runner. `sdk/standalone.c` declares `__start_*`/`__stop_*` section boundaries as `weak`, so linking with `sdk/standalone.ld` discovers all `.apps`, `.app_*`, and `.devices` sections automatically (while a plain test defining its own strong `main()` overrides the weak runner). Run `make sync-sdk` from the KokoOS root whenever OS/kernel headers change, and verify header parity with `make check-sdk`.
- **Standalone SDK tests (`make -C apps/template test`)**: Compiles and runs every `tests/*.c` and `tests/*.cpp` test binary against `sdk/include/`, `sdk/standalone.c`, and `sdk/standalone.ld`, verifying SPSC queues, event flags, IPC channels, devices/`ioctl`, app hooks, and C++23 `os::*` wrappers.
- **Scaffolding a new app (`make new-app NAME=<app>`)**: Creates `apps/<app>/Makefile` (copied from `apps/template/Makefile`) and a minimal `apps/<app>/src/main.c` using `APP_DEFINE`.

---

## 2. Entry Points, Static Storage & Opt-In Hooks (`usr/include/sys/app.h`)

### Mental Model

Every `APP_DEFINE*` or `ENTRY_DEFINE*` emits:
1. A static `task_t` in `.bss.app_tcbs` (`aligned(8)`).
2. A static `uint8_t[stack_bytes]` stack in `.bss.app_stacks` (`aligned(APP_STACK_ALIGN)`: `32` when `HAS_MPU`, else `16`; compile-time checked `>= 512u`).
3. A compact `const app_entry_t` descriptor in `.apps` pointing to `tcb` and `stack`.

For hook/event-only services that do not need their own thread or stack, `SERVICE_DEFINE` / `SERVICE_DEFINE_EX` emits only the `app_entry_t` descriptor in `.apps` (`entry = NULL`, `tcb = NULL`, `stack = NULL`, `stack_size = 0u`) with **zero** bytes in `.bss.app_tcbs` and `.bss.app_stacks`.

Because `app_entry_t` stores **no hook pointers**, apps that do not register hooks pay zero `.rodata` cost, and disabling `ENABLE_APP_HOOKS`, `ENABLE_EVENTS`, or `ENABLE_SLEEP_HOOKS` turns `APP_ON_*` macros into uncalled `static inline` sinks (`APP_HOOK_NOOP_*`) that silence `-Wunused-function` while stripping the static hook functions completely.

### `APP_ROLE_*` Bitmasks (Combinable with `|`)

| Role | Value | Behavior |
|------|-------|----------|
| `APP_ROLE_NONE` | `0u` | No automatic role |
| `APP_ROLE_DAEMON` | `1u << 0` | Auto-started during `os_boot()` via `sched_task_create_static()` (detached) |
| `APP_ROLE_ONESHOT` | `1u << 1` | Auto-started once during `os_boot()` via `sched_task_create_static()` and exits when done |
| `APP_ROLE_COMMAND` | `1u << 2` | Not started at boot; launched on demand via `app_spawn()` |
| `APP_ROLE_SERVICE` | `1u << 3` | Marks an event/service entry |
| `APP_ROLE_APP` | `1u << 4` | User-launchable interactive/icon app (enumerated by `app_list_launchable()`) |

### `APP_FLAG_*` Bitmasks

| Flag | Value | Status |
|------|-------|--------|
| `APP_FLAG_NONE` | `0u` | Default |
| `APP_FLAG_AUTO_RESTART` | `1u << 0` | Defined in `sys/app.h` (reserved for supervisor restart policy) |
| `APP_FLAG_NEEDS_FPU` | `1u << 1` | Defined in `sys/app.h` (reserved for FPU-aware task tagging) |

### Compact `app_entry_t` Specification

```c
typedef struct app_entry {
    const char *name;       /* Unique entry name used by app_find() / app_spawn() */
    int       (*entry)(int argc, char **argv);
    task_t     *tcb;        /* Points into .bss.app_tcbs */
    void       *stack;      /* Points into .bss.app_stacks */
    uint32_t    stack_size; /* Exact static stack size in bytes (>= 512) */
    uint8_t     roles;      /* Bitmask of APP_ROLE_* */
    uint8_t     flags;      /* Bitmask of APP_FLAG_* */
    uint8_t     priority;   /* Task priority (0 = highest, < MAX_PRIORITIES - 1) */
    uint8_t     reserved;
} app_entry_t;
```

### Entry Registration Macros

| Macro | Signature | Behavior |
|-------|-----------|----------|
| `ENTRY_DEFINE_EX` | `ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)` | Asserts `stack_bytes >= 512u`, 8-byte alignment (32-byte when `HAS_MPU=1`), and `prio_val < MAX_PRIORITIES - 1`; defines static `_app_tcb_<ident>` (`.bss.app_tcbs`), `_app_stk_<ident>` (`.bss.app_stacks`), and `_app_entry_<ident>` (`.apps`). |
| `ENTRY_DEFINE` | `ENTRY_DEFINE(ident, name_str, fn, roles_val, prio_val, stack_bytes)` | Shorthand for `ENTRY_DEFINE_EX(..., APP_FLAG_NONE, ...)`. |
| `APP_DEFINE_EX` | `APP_DEFINE_EX(name_str, fn, roles_val, flags_val, prio_val, stack_bytes)` | Invokes `ENTRY_DEFINE_EX(main, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)` with the exact same `static int fn(int argc, char **argv)` signature as `ENTRY_DEFINE`. |
| `APP_DEFINE` | `APP_DEFINE(name_str, fn, roles_val, prio_val, stack_bytes)` | Shorthand for `APP_DEFINE_EX(..., APP_FLAG_NONE, ...)`. |
| `APP_MAIN` | `APP_MAIN(name_str, fn)` | Convenience shorthand expanding to `APP_DEFINE(name_str, fn, APP_ROLE_ONESHOT \| APP_ROLE_APP, ((MAX_PRIORITIES > 2u) ? (MAX_PRIORITIES / 2u) : 0u), DEFAULT_STACK_SIZE)`. |
| `SERVICE_DEFINE_EX` | `SERVICE_DEFINE_EX(ident, name_str, roles_val, flags_val)` | Emits only `_app_entry_<ident>` in `.apps` (`entry = NULL`, `tcb = NULL`, `stack = NULL`, `stack_size = 0u`, `priority = 0u`) with zero `.bss.app_tcbs` / `.bss.app_stacks` overhead. |
| `SERVICE_DEFINE` | `SERVICE_DEFINE(ident, name_str, roles_val)` | Shorthand for `SERVICE_DEFINE_EX(..., APP_FLAG_NONE)`. |

> [!NOTE]
> Because `APP_DEFINE` registers a `static` entry function (e.g., `template_main`) instead of a global `main()`, multi-app OS builds never collide on `main` symbols (the root `Makefile` also retains an `objcopy` guard for external apps that export `main`).

### Opt-In Hook Macros & Types

| Macro | Type & Section | Config Gate | When It Runs |
|-------|----------------|-------------|--------------|
| `APP_ON_INIT(fn)` | `app_init_fn_t` (`int (*)(void)`) in `.app_init` | `ENABLE_APP_HOOKS` | Sequentially during `os_boot()`, after `.init_1..3` and before `DAEMON`/`ONESHOT` tasks start. |
| `ENTRY_ON_EXIT(ident, fn_ptr)` | `app_exit_hook_t` (`{ const app_entry_t *entry; void (*fn)(void); }`) in `.app_exit` | `ENABLE_APP_HOOKS` | Immediately after `entry(argc, argv)` returns, for every hook where `h->entry == e` (pointer comparison, zero strings). Use `<ident>` from `ENTRY_DEFINE`. |
| `APP_ON_EXIT(fn_ptr)` | Shorthand for `ENTRY_ON_EXIT(main, fn_ptr)` in `.app_exit` | `ENABLE_APP_HOOKS` | Immediately after the primary `APP_DEFINE()` entry returns. |
| `APP_ON_EVENT(fn)` | `app_event_fn_t` (`int (*)(uint32_t event, void *data)`) in `.app_event` | `ENABLE_APP_HOOKS && ENABLE_EVENTS` | Synchronously in caller's thread when `app_broadcast_event(event, data)` is called. |
| `APP_ON_SLEEP(fn)` | `app_sleep_fn_t` (`void (*)(void)`) in `.app_sleep` | `ENABLE_SLEEP_HOOKS` | Inside `sched_on_sleep_enter()` -> `app_notify_sleep()` before `arch_idle_sleep()`. |
| `APP_ON_WAKE(fn)` | `app_wake_fn_t` (`void (*)(void)`) in `.app_wake` | `ENABLE_SLEEP_HOOKS` | Inside `sched_on_sleep_exit()` -> `app_notify_wake()` after `arch_idle_sleep()`. |

---

## 3. Multi-Entry Example (`sys/app.h` Syntax)

```c
#include <pthread.h>
#include <stdio.h>
#include <sys/app.h>
#include <unistd.h>

static int app_init_hook(void)   { printf("[demo] on_init\n"); return 0; }
static void app_exit_hook(void)  { printf("[demo] on_exit\n"); }
static int app_event_hook(uint32_t event, void *data)
{
    printf("[demo] event=%u data=%s\n", (unsigned)event, data ? (const char *)data : "(null)");
    return 0;
}
static void app_sleep_hook(void) { printf("[demo] on_sleep\n"); }
static void app_wake_hook(void)  { printf("[demo] on_wake\n"); }

static int demo_cmd(int argc, char **argv)
{
    printf("[demo-cmd] argc=%d arg0=%s\n", argc, (argc > 0 && argv[0]) ? argv[0] : "(none)");
    return 0;
}

static int demo_worker(int argc, char **argv)
{
    (void)argc; (void)argv;
    usleep(5000u);
    return 0;
}

static int demo_main(int argc, char **argv)
{
    (void)argc; (void)argv;

    pthread_t cmd_tid = 0;
    char *cmd_argv[] = { "demo-cmd", "status", NULL };
    if (app_spawn("demo-cmd", 2, cmd_argv, &cmd_tid) == 0) {
        pthread_join(cmd_tid, NULL);
    }

    app_broadcast_event(1u, "hello-service");
    return 0;
}

APP_DEFINE("demo", demo_main, APP_ROLE_ONESHOT | APP_ROLE_SERVICE, 8, DEFAULT_STACK_SIZE);
ENTRY_DEFINE(worker, "demo-worker", demo_worker, APP_ROLE_DAEMON, 10, DEFAULT_STACK_SIZE);
ENTRY_DEFINE(cmd, "demo-cmd", demo_cmd, APP_ROLE_COMMAND, 12, DEFAULT_STACK_SIZE);

APP_ON_INIT(app_init_hook);
APP_ON_EXIT(app_exit_hook);
APP_ON_EVENT(app_event_hook);
APP_ON_SLEEP(app_sleep_hook);
APP_ON_WAKE(app_wake_hook);
```

---

## 4. App Runtime API (`init/main.c`)

| Function | Signature | Behavior |
|----------|-----------|----------|
| `app_find` | `const app_entry_t *app_find(const char *name)` | Scans `.apps` for matching `e->name`; returns `NULL` if not found. |
| `app_list` | `size_t app_list(const app_entry_t **out, size_t max_count)` | Copies up to `max_count` entry pointers into `out`; returns total entries in `.apps`. |
| `app_list_launchable` | `size_t app_list_launchable(const app_entry_t **out, size_t max_count)` | Enumerates entries matching `(e->roles & APP_ROLE_APP) != 0u && e->entry != NULL`, copying up to `max_count` pointers into `out` and returning total launchable count. |
| `app_spawn` | `int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread)` | Finds `name` (returns `-1` if missing or `e->entry == NULL`); if `argc > 0 && argv`, claims one of `spawn_slots[MAX_SPAWN_SLOTS]` (`4`, returns `-EAGAIN` if full or `MAX_SPAWN_SLOTS == 0`). Uses `sched_task_create_static(e->tcb, e->stack, ...)` when `e->tcb->state == TASK_UNUSED`; otherwise falls back to `pthread_create()` if `MAX_DYNAMIC_TASKS > 0` (or returns `-EBUSY` if `MAX_DYNAMIC_TASKS == 0`). |
| `app_broadcast_event` | `int app_broadcast_event(uint32_t event, void *data)` | When `ENABLE_APP_HOOKS && ENABLE_EVENTS`, invokes every handler in `.app_event`, returning the last non-zero return code (or `0`). Compiles to a no-op inline returning `0` when disabled. |
| `app_notify_sleep` / `app_notify_wake` | `void app_notify_sleep(void)` / `void app_notify_wake(void)` | Iterates `.app_sleep` / `.app_wake` when `ENABLE_SLEEP_HOOKS=1`; no-op inlines when `0`. |

---

## 5. C++23 Zero-Cost SDK (`usr/include/sys/app.hpp`)

C++ apps compiled with `-std=c++2b -fno-exceptions -fno-rtti` can include `<sys/app.hpp>`, which places non-polymorphic, zero-overhead wrappers inside `namespace os`:

| Symbol | Backing Primitive / Invariant | Methods / Notes |
|--------|-------------------------------|-----------------|
| `os::is_pow2(n)` / `os::valid_stack_size(bytes)` | `consteval bool` | Compile-time validation helpers (`bytes >= 512u && (bytes % 8u) == 0u`). |
| `os::Mutex` | Wraps `pthread_mutex_t` (`static_assert(sizeof(Mutex) == 5u)`) | Non-copyable/non-movable, `constexpr` default ctor, `lock()`, `try_lock()`, `unlock()`, `native_handle()`. |
| `os::MutexGuard` | RAII lock guard over `os::Mutex &` | Acquires in ctor, unlocks in dtor; non-copyable/non-movable. |
| `os::CondVar` | Wraps `pthread_cond_t` (`#if ENABLE_CONDVAR`) | `wait(Mutex &)`, `signal()`, `broadcast()`, `native_handle()`. |
| `os::File` | Move-only RAII wrapper over `int fd` (`sizeof(File) == sizeof(int)`) | `File::open(path, flags)`, `close()`, `read()`, `write()`, `ioctl()`, `fd()`, `is_open()`, `operator bool()`, `release()`. |
| `os::SpscQueue<T, N>` | Lock-free ring (`N` power of 2 in `[2, 2^31]`) | `__atomic` acquire/release `push(const T &)`, `pop(T &)`, `empty()`, `full()`, `size()`, `consteval capacity()`. |
| `os::EventFlags` | 4-byte atomic bitmask (`sizeof(EventFlags) == 4`) | `set(mask)`, `clear(mask)`, `get()`, `try_take(mask, all, out_bits)` via `__atomic` CAS loop. |

---

**Previous:** [Chapter 3: Build System & Configuration](../reference/Build-and-Config.md) | **Next:** [Chapter 5: OS API & Driver Reference](../reference/OS-API-Reference.md)
