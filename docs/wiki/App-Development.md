# Chapter 4: Application Development

Applications in KokoOS are written in standard C (`-std=c2x` / C23), with optional C++ (`-std=c++2b`, `-fno-exceptions -fno-rtti`) and assembly (`.S`) sources. Each app can expose **one or multiple entry points**, combine roles with bitmasks, and run either linked inside the OS image (`STANDALONE=0`) or standalone on Linux (`STANDALONE=1`).

---

## 1. Template Layout (`apps/template/`)

```text
apps/template/
├── Makefile          # Handles both STANDALONE=0 (OS) and STANDALONE=1 (host)
├── sdk/
│   ├── include/      # Synced copy of kernel/include + usr/include + config.h
│   └── standalone.c  # Minimal Linux host shim used only when STANDALONE=1
└── src/
    └── main.c        # App source (Makefile scans src/ recursively for *.c, *.cpp, *.S)
```

- **In-tree OS build (`STANDALONE=0`)**: The root `Makefile` passes `SDK_FLAGS` pointing directly to the live `kernel/include/`, `usr/include/`, and `build/<target>/config_include/`, ignoring `sdk/standalone.c`.
- **Standalone build (`STANDALONE=1`)**: Running `make run` inside a cloned app directory compiles `src/**/*.{c,cpp,S}` against `sdk/include/` and links `sdk/standalone.c`. Run `make sync-sdk` from the KokoOS root whenever OS/kernel headers change.

---

## 2. Entry Points, Roles & Flags (`usr/include/sys/app.h`)

An app registers entry points in the `.apps` ELF section using `APP_DEFINE(...)` (which binds `.entry = main`) and `ENTRY_DEFINE(...)` (for any additional entry functions).

### `APP_ROLE_*` Bitmasks (Combinable with `|`)

| Role | Value | Behavior |
|------|-------|----------|
| `APP_ROLE_NONE` | `0` | No automatic role |
| `APP_ROLE_DAEMON` | `1u << 0` | Auto-spawned as a detached `pthread` during `os_boot()` |
| `APP_ROLE_ONESHOT` | `1u << 1` | Auto-spawned once during `os_boot()` and exits when done |
| `APP_ROLE_COMMAND` | `1u << 2` | Not started at boot; launched on demand via `app_spawn()` |
| `APP_ROLE_SERVICE` | `1u << 3` | Eligible to receive events from `app_broadcast_event()` |

### `APP_FLAG_*` Bitmasks

| Flag | Value | Status |
|------|-------|--------|
| `APP_FLAG_NONE` | `0` | Default |
| `APP_FLAG_AUTO_RESTART` | `1u << 0` | Defined in `sys/app.h` (reserved for supervisor restart policy) |
| `APP_FLAG_NEEDS_FPU` | `1u << 1` | Defined in `sys/app.h` (reserved for FPU-aware task tagging) |

### `app_entry_t` Specification

```c
typedef struct app_entry {
    const char *app;        /* Logical app name (e.g. "template") */
    const char *name;       /* Unique entry name used by app_find() / app_spawn() */
    uint32_t    roles;      /* Bitmask of APP_ROLE_* */
    uint32_t    flags;      /* Bitmask of APP_FLAG_* */
    uint32_t    stack_size; /* Bytes; if < 512, DEFAULT_STACK_SIZE is used */
    uint8_t     priority;   /* 0 = use pthread_attr_init default; > 0 sets priority */
    int       (*entry)(int argc, char **argv);
#if ENABLE_APP_HOOKS
    int       (*on_init)(void);
    void      (*on_stop)(void);
#if ENABLE_EVENTS
    int       (*on_event)(uint32_t event, void *data);
#endif
#endif
#if ENABLE_SLEEP_HOOKS
    void      (*on_sleep)(void);
    void      (*on_wake)(void);
#endif
} app_entry_t;
```

> [!NOTE]
> `APP_DEFINE(...)` expands to `int main(int argc, char **argv); ENTRY_DEFINE(.entry = main, __VA_ARGS__)`. When the root `Makefile` renames `main` to `app_<name>_main` in `libapp_<name>.a`, the `.entry` relocation in `.apps` is updated automatically by `objcopy`.

---

## 3. Complete Multi-Entry Example (`apps/template/src/main.c`)

```c
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/app.h>
#include <unistd.h>

static int template_on_init(void)   { printf("[template] on_init hook\n"); return 0; }
static void template_on_stop(void)  { printf("[template] on_stop hook\n"); }
static int template_on_event(uint32_t event, void *data) {
    printf("[template] service event=%u data=%s\n",
           (unsigned)event, data ? (const char *)data : "(null)");
    return 0;
}
static void template_on_sleep(void) { printf("[template] on_sleep hook\n"); }
static void template_on_wake(void)  { printf("[template] on_wake hook\n"); }

static int template_cmd(int argc, char **argv) {
    printf("[template-cmd] invoked argc=%d arg0=%s\n",
           argc, (argc > 0 && argv[0]) ? argv[0] : "(none)");
    return 0;
}

static int template_worker(int argc, char **argv) {
    (void)argc; (void)argv;
    printf("[template-worker] daemon tick\n");
    usleep(5000u);
    printf("[template-worker] done\n");
    return 0;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;

    pthread_t cmd_tid = 0;
    char *cmd_argv[] = { "template-cmd", "status", NULL };
    if (app_spawn("template-cmd", 2, cmd_argv, &cmd_tid) == 0) {
        pthread_join(cmd_tid, NULL);
    }

    app_broadcast_event(1u, "hello-service");
    return 0;
}

APP_DEFINE(
    .app        = "template",
    .name       = "template",
    .roles      = APP_ROLE_ONESHOT | APP_ROLE_SERVICE,
    .priority   = 8,
    .stack_size = DEFAULT_STACK_SIZE,
    .on_init    = template_on_init,
    .on_stop    = template_on_stop,
    .on_event   = template_on_event,
    .on_sleep   = template_on_sleep,
    .on_wake    = template_on_wake
);

ENTRY_DEFINE(
    .app = "template", .name = "template-worker",
    .roles = APP_ROLE_DAEMON, .priority = 10, .stack_size = DEFAULT_STACK_SIZE,
    .entry = template_worker
);

ENTRY_DEFINE(
    .app = "template", .name = "template-cmd",
    .roles = APP_ROLE_COMMAND, .priority = 12, .stack_size = DEFAULT_STACK_SIZE,
    .entry = template_cmd
);
```

---

## 4. App Runtime API (`init/main.c`)

| Function | Signature | Behavior |
|----------|-----------|----------|
| `app_find` | `const app_entry_t *app_find(const char *name)` | Scans `.apps` for matching `e->name`; returns `NULL` if not found. |
| `app_list` | `size_t app_list(const app_entry_t **out, size_t max_count)` | Copies up to `max_count` entry pointers into `out`; returns total entries in `.apps`. |
| `app_spawn` | `int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread)` | Finds `name`, populates a slot in `boot_launch_args[MAX_TASKS]` (if `argc <= 0 \|\| !argv`, passes `argc=1, argv={name, NULL}`), creates a `pthread` (detached if `out_thread == NULL`, joinable otherwise). Returns `0` on success, `-1` if `name` is missing, or positive `errno` from `pthread_create`. |
| `app_broadcast_event` | `int app_broadcast_event(uint32_t event, void *data)` | When `ENABLE_APP_HOOKS && ENABLE_EVENTS`, invokes `e->on_event(event, data)` on all entries with `APP_ROLE_SERVICE` and non-null `on_event`. Returns the last non-zero return code (or `0`). Compiles to a no-op inline returning `0` when disabled. |

---

## 5. Hook Lifecycle & Compile-Time Gating

| Hook | Config Gate | When It Runs |
|------|-------------|--------------|
| `on_init(void)` | `ENABLE_APP_HOOKS` | Sequentially during `os_boot()`, after `.init_1..3` and before `DAEMON`/`ONESHOT` threads spawn. |
| `on_stop(void)` | `ENABLE_APP_HOOKS` | Immediately after `entry(argc, argv)` returns inside `app_thread_runner()`. |
| `on_event(event, data)` | `ENABLE_APP_HOOKS && ENABLE_EVENTS` | Synchronously in the caller's thread when `app_broadcast_event()` is called. |
| `on_sleep(void)` / `on_wake(void)` | `ENABLE_SLEEP_HOOKS` | Called by `sched_on_sleep_enter()` / `sched_on_sleep_exit()` around `arch_idle_sleep()`. |

---

**Previous:** [Chapter 3: Build System & Configuration](./Build-and-Config.md) | **Next:** [Chapter 5: OS API & Driver Reference](./OS-API-Reference.md)
