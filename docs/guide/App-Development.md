# Application development

KokoOS applications are ordinary C or C++ entry functions combined with
compile-time registration macros. The macros produce a descriptor, a direct
task control block (`task_t` in `.bss.tcbs.1`), and a stack. The linker collects
those objects into sections that `os/src/boot.c` discovers at boot.

The registration model avoids a runtime app registry and avoids dynamic
allocation. It also makes an application's memory requirements visible at
link time.

## Application model

An entry has the signature:

```c
int entry(int argc, char **argv);
```

The entry is not a process. It runs inside a KokoOS task and shares the
system address space with every other application. The descriptor supplies
the name, function, static storage, priority, roles, and flags.

`app_entry_t` is declared in `os/include/os/app.h`:

| Field | Type | Purpose |
|---|---|---|
| `name` | `const char *` | Unique lookup name |
| `entry` | `app_entry_fn_t` (`int (*)(int, char **)`) | Entry function; null identifies a service descriptor |
| `tcb` | `task_t *` | Direct static task control block in `.bss.tcbs.1` |
| `stack` | `uint8_t *` | Static stack in `.bss.app_stacks` |
| `stack_size` | `uint32_t` | Stack capacity in bytes |
| `roles` | `uint8_t` | Launch and classification bits |
| `flags` | `uint8_t` | Reserved behavior hints |
| `priority` | `uint8_t` | Task priority |
| `reserved` | `uint8_t` | Alignment padding; initialized to zero |

The descriptor is immutable and stored in `.apps`. The TCB and stack are
mutable task storage. The entry function and name strings are also expected
to remain valid for the image lifetime.

### Roles

| Role | Value | Implemented behavior |
|---|---:|---|
| `APP_ROLE_NONE` | `0u` | No role |
| `APP_ROLE_ONESHOT` | `1u << 0` | Auto-started once at boot as detached |
| `APP_ROLE_DAEMON` | `1u << 1` | Auto-started at boot as detached |
| `APP_ROLE_SERVICE` | `1u << 2` | Describes a hook/event service |
| `APP_ROLE_COMMAND` | `1u << 3` | Describes an on-demand entry; `app_spawn()` does not require it |
| `APP_ROLE_APP` | `1u << 4` | Included by `app_list_launchable()` |

Roles are classification bits. `APP_ROLE_APP` does not start an entry.
`APP_ROLE_COMMAND` does not authorize or restrict `app_spawn()`.
`app_spawn()` accepts any registered entry with a non-null function.

### Flags

The header defines (`os/include/os/app.h`):

- `APP_FLAG_NONE` (`0u`): default behavior;
- `APP_FLAG_NO_AUTOSTART` (`1u << 0`): suppresses auto-start in `os_boot()`;
- `APP_FLAG_DETACHED` (`1u << 1`): launch hint flag stored on the descriptor.

## Registration

`ENTRY_DEFINE_EX()` creates three objects:

1. `_app_tcb_<ident>` in `.bss.tcbs.pNN` (Profile S, `UNIQUE_PRIORITIES == 1`, sorted by name with `prio_slot_NN` in `.discard.prio` rejecting duplicate priorities) or `.bss.tcbs.1` (Profile G);
2. `_app_stk_<ident>` in `.bss.app_stacks`;
3. `app_<ident>` in `.apps` (external anchor enforcing link-time uniqueness across TUs).

The macro checks:

- stack size is at least 512 bytes;
- stack size is a multiple of 8 bytes;
- stack size is a multiple of 32 bytes when `HAS_MPU` is enabled;
- priority is below `MAX_PRIORITIES - 1`.

The stack alignment is 16 bytes without MPU and 32 bytes with MPU. The TCB
is aligned to eight bytes. The descriptor uses `app_entry_t` alignment.

`ENTRY_DEFINE()` supplies `APP_FLAG_NONE`. `APP_DEFINE()` uses the identifier
`main` for the primary entry. `APP_MAIN()` selects:

- `APP_ROLE_ONESHOT | APP_ROLE_APP`;
- a middle priority;
- `DEFAULT_STACK_SIZE`.

Example:

```c
#include <app.h>

static int myapp_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

APP_DEFINE("myapp", myapp_main,
           APP_ROLE_ONESHOT | APP_ROLE_APP,
           8, DEFAULT_STACK_SIZE);
```

Additional entries use `ENTRY_DEFINE()`:

```c
static int worker_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

ENTRY_DEFINE(worker, "myapp-worker", worker_main,
             APP_ROLE_DAEMON, 10, DEFAULT_STACK_SIZE);
```

`SERVICE_DEFINE()` creates only a descriptor. It sets entry, TCB, stack, and
stack size to null or zero. It is useful for a service represented by hooks,
but it does not create a task.

<figure>
  <img src="../assets/app-section-packing.svg"
       alt="Application registration emits a TCB and stack in BSS subsections and a descriptor and optional hooks in linker sections."
       width="720">
  <figcaption>Objects emitted by app registration and hook macros.</figcaption>
</figure>

## Discovery and lookup

`app_find()` scans `.apps` and compares names exactly. It returns the first
matching descriptor or null. `app_list()` returns the total number of
descriptors and optionally copies pointers up to `max_count`.

`app_list_launchable()` applies two filters:

```c
(entry->roles & APP_ROLE_APP) != 0
entry->entry != NULL
```

The output array is caller-owned. The function returns the total match count,
which may exceed `max_count`. This permits a caller to query the required
capacity before allocating a result array.

The registration table is static and immutable. The API does not remove or
replace descriptors at runtime.

## Boot lifecycle

`os_boot()` runs app initialization hooks after the three initcall levels and
before auto-started tasks.

For every descriptor in `.apps`, it starts a detached static task when:

- `APP_ROLE_DAEMON` or `APP_ROLE_ONESHOT` is set;
- `entry` is non-null;
- `tcb` is non-null;
- `stack` is non-null.

The boot runner supplies `argc == 1` and:

```c
argv[0] = entry->name;
argv[1] = NULL;
```

The runner calls the entry and then runs `.app_exit` hooks whose descriptor
pointer matches that entry. The entry's integer return value is passed to the
scheduler as the task exit value.

The boot loop ignores `task_create_static()` errors. A descriptor that
does not meet the startup conditions is not started.

## Hooks

The hook macros place callbacks in dedicated linker sections:

| Macro | Section | Invocation |
|---|---|---|
| `APP_ON_INIT(fn)` | `.app_init` | After initcalls, before auto-start tasks |
| `APP_ON_EXIT(fn)` | `.app_exit` | After the primary entry returns |
| `ENTRY_ON_EXIT(ident, fn)` | `.app_exit` | After a matching named entry returns |
| `APP_ON_EVENT(fn)` | `.app_event` | During `app_broadcast_event()` |
| `APP_ON_SLEEP(fn)` | `.app_sleep` | Before idle sleep |
| `APP_ON_WAKE(fn)` | `.app_wake` | After idle wake |

The hook macros are compile-time gated by `ENABLE_HOOKS` (`OS_SERVICES=hooks`):

- `APP_ON_INIT(fn)`, `ENTRY_ON_EXIT(ident, fn)`, `APP_ON_EVENT(fn)`, `APP_ON_SLEEP(fn)`, and `APP_ON_WAKE(fn)` emit active section entries when `ENABLE_HOOKS == 1`.

When `ENABLE_HOOKS == 0`, each macro emits a checked no-op using `&(fn)` so undefined or null symbols still fail at compile time. `app_init()` return values are ignored. Event broadcasting returns the last non-zero handler result, or zero if every handler succeeds or no handler exists.

## Spawning entries

`app_spawn()` first looks up the name and verifies a non-null entry function.
It then chooses storage:

1. Use the entry's static TCB and stack when the TCB is unused.
2. Otherwise create a dynamic thread if `MAX_DYNAMIC_TASKS > 0`.
3. Return `-EBUSY` if static storage is occupied and no dynamic pool exists.

The selected task priority comes from the descriptor. Dynamic creation uses
the descriptor stack size when it is at least 512 bytes.

If `out_thread` is non-null, the task is joinable and its ID is returned.
Otherwise, the task is detached. A detached task releases its slot on exit;
joinable task storage remains until joined or detached.

### Custom arguments

When `argc > 0 && argv != NULL`, `app_spawn()` reserves one of
`MAX_SPAWN_SLOTS` handoff records. `app_spawn_args_t` contains:

| Field | Type | Purpose |
|---|---|---|
| `entry` | `const app_entry_t *` | Target descriptor; null marks slot free |
| `argc` | `int` | Argument count |
| `argv` | `char **` | Argument vector |

The slot is reserved under `arch_irq_lock()`. The runner copies the fields,
clears `entry`, and then invokes the application. Clearing `entry` releases
the slot before the entry begins.

The handoff stores pointers only. The caller must keep `argv` and every string
it references alive until the task reads them. If task creation fails, the
slot is released.

When custom arguments are not requested, the entry receives the default
`{ name, NULL }` vector.

### Spawn errors

| Result | Meaning |
|---|---|
| `-EINVAL` | Name missing, invalid argument, or entry function null |
| `-EAGAIN` | No handoff slot, or `MAX_SPAWN_SLOTS == 0` |
| `-EBUSY` | Static TCB busy and dynamic tasks disabled |
| `-ENOMEM` / `-EAGAIN` | Dynamic pool exhausted or scheduler creation failure |

All KokoOS APIs return `EOK` (`0`) on success or a negative `-Exxx` error code
from `<kernel/status.h>`.

## Build modes

Apps use a declarative `app.mk` (`apps/<name>/app.mk`) declaring `APP_NAME`, `APP_SRCS`, `APP_REQUIRES`, `APP_HW` (validated against `BOARD_HW`), `APP_FEATURES` (OR-merged booleans), `APP_MIN_KEYS` (MAX-merged numeric keys via `awk`), and per-app flags with strict `-I` isolation. App objects are archived with `ar rcsT` and wrapped in `--whole-archive` at link time to preserve LTO bitcode and section descriptors.

Use:

```sh
make run APPS=example
make test
make test-qemu
```

For standalone external builds via the Source SDK (`SDK_DIR ?= ~/.cache/os-sdk`), run `make sdk` and build with `os-sdk.mk` (`make check-sdk` verifies byte-identical ELFs).

## C++ wrappers

`os/include/os/app.hpp` provides non-polymorphic C++23 wrappers for mutexes,
condition variables, files (`io_open` / `io_close`), SPSC queues, and event flags.

`os::File` is move-only and stores one descriptor. `os::MutexGuard` releases
the mutex on scope exit. The wrappers preserve the underlying C API's error
and lifetime rules.

**Previous:** [Build system and configuration](../reference/Build-and-Config.md) |
**Next:** [OS APIs and drivers](../reference/OS-API-Reference.md)
