# App Development

Apps are written primarily in C (`-std=c2x`/`c23`), with separate optional folders for C++ (`src/cpp/*.cpp`) and assembly (`src/asm/*.S`).

## Directory Template (`apps/template/`)

```text
my_app/
├── Makefile          # Supports standalone host build & integrated OS build
├── sdk/
│   ├── include/      # Auto-synced kernel + OS headers (for standalone IDE/builds)
│   └── standalone.c  # Host-only shim used only when STANDALONE=1
└── src/
    ├── c/main.c      # Primary C source
    ├── cpp/          # Optional C++23 sources
    └── asm/          # Optional assembly sources (.S)
```

## Independent App Workflow

1. Copy or clone `apps/template/` into its own Git repository.
2. Build and run standalone on Linux at any time:
   ```sh
   make run
   ```
3. To update headers from a newer OS release, pull updated `sdk/include/` (via `git submodule update --remote sdk` if using a submodule, or `make sync-sdk` from the OS root).
4. Drop or submodule the app under `apps/<name>/`. The root `Makefile` automatically overrides `-I` via `SDK_FLAGS` with live `kernel/include` and `usr/include` headers and links `libapp_<name>.a` into the OS image.

## Registering Entry Points & Combinable Roles

An app can expose **one or multiple entry points**, each combining any subset of `APP_ROLE_*` flags in `usr/include/sys/app.h`:

| Flag | Behavior |
|------|----------|
| `APP_ROLE_DAEMON` | Auto-started as a persistent `pthread` at boot |
| `APP_ROLE_ONESHOT` | Auto-started once at boot and exits |
| `APP_ROLE_COMMAND` | Callable on demand by name via `app_spawn()` (0 boot RAM cost) |
| `APP_ROLE_SERVICE` | Receives broadcast events (`on_event`) and lifecycle hooks |

### Example: Multi-Entry App

```c
#include <stdio.h>
#include <sys/app.h>

static int my_on_init(void) { return 0; }
static int my_on_event(uint32_t event, void *data) { (void)data; return (int)event; }

static int my_daemon(int argc, char **argv) {
    (void)argc; (void)argv;
    return 0;
}

static int my_cmd(int argc, char **argv) {
    printf("cmd argc=%d\n", argc);
    (void)argv;
    return 0;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    app_broadcast_event(1u, "ready");
    return 0;
}

APP_DEFINE(
    .app        = "myapp",
    .name       = "myapp",
    .roles      = APP_ROLE_ONESHOT | APP_ROLE_SERVICE,
    .priority   = 8,
    .stack_size = DEFAULT_STACK_SIZE,
    .on_init    = my_on_init,
    .on_event   = my_on_event
);

ENTRY_DEFINE(
    .app        = "myapp",
    .name       = "myapp-daemon",
    .roles      = APP_ROLE_DAEMON,
    .priority   = 10,
    .stack_size = DEFAULT_STACK_SIZE,
    .entry      = my_daemon
);

ENTRY_DEFINE(
    .app        = "myapp",
    .name       = "myapp-ctl",
    .roles      = APP_ROLE_COMMAND,
    .priority   = 12,
    .stack_size = DEFAULT_STACK_SIZE,
    .entry      = my_cmd
);
```

## Available Hooks (`app_entry_t`)

- `on_init(void)`: Runs during boot before daemon/oneshot threads start (`ENABLE_APP_HOOKS`).
- `on_stop(void)`: Runs when an entry function returns (`ENABLE_APP_HOOKS`).
- `on_event(uint32_t event, void *data)`: Invoked by `app_broadcast_event()` for entries carrying `APP_ROLE_SERVICE` (`ENABLE_EVENTS`).
- `on_sleep(void)` / `on_wake(void)`: Invoked around idle sleep entry/exit (`ENABLE_SLEEP_HOOKS`).
