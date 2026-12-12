# Chapter 4: Application Development

An [app](../glossary.md#app) tells KokoOS what code to run and how much private stack
it needs. You write normal C or C++ functions. Small macros then place
that code in sections that the boot code can discover.

## Mental Model

An app entry is a named function with this C signature:

```c
int entry(int argc, char **argv);
```

The app can register one primary entry or several entries. A
[daemon](../glossary.md#daemon) runs at boot. A
[one-shot](../glossary.md#one-shot) runs once at boot. A
[command](../glossary.md#command) starts on demand. A
[service](../glossary.md#service) can handle hooks and events.

The registration macros allocate a
[TCB](../glossary.md#tcb) and stack. They place the entry descriptor in
a [linker section](../glossary.md#linker-section).

## Walkthrough

### 1. Inspect the template

The `apps/template/` directory has two build modes.

An integrated build uses `STANDALONE=0`. The root `Makefile` supplies
the target compiler and live [SDK](../glossary.md#sdk) include paths. It packages the app as
an archive and links it into the OS image.

A standalone build uses `STANDALONE=1`, the default in the template
Makefile. It copies headers and configuration into `sdk/include`, builds
with the host compiler, and links `sdk/standalone.c`.

Run the standalone template:

```sh
make -C apps/template run
```

Run all standalone [SDK](../glossary.md#sdk) tests:

```sh
make -C apps/template test
```

Run the template in the integrated OS:

```sh
make run WITH_TEMPLATE=1
```

### 2. Register entries

Start with `APP_DEFINE`. Give the entry a name, function, roles,
[priority](../glossary.md#priority), and stack size:

```c
#include <sys/app.h>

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

Use `ENTRY_DEFINE` for additional named entries:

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

The [compile-time](../glossary.md#compile-time) macros check the stack
size, alignment, and priority.

### 3. Add hooks

Hooks are optional. Register only the callbacks the app needs:

```c
APP_ON_INIT(on_init);
APP_ON_EXIT(on_exit);
APP_ON_EVENT(on_event);
APP_ON_SLEEP(on_sleep);
APP_ON_WAKE(on_wake);
```

Each macro places one callback in a dedicated linker section. Disabled
feature flags turn the macros into empty inline definitions.

### 4. Find and spawn entries

Use `app_find` for one exact name. Use `app_list` for every entry. Use
`app_list_launchable` for entries with `APP_ROLE_APP`.

Use `app_spawn` to create a [task](../glossary.md#task) for a named entry:

```c
pthread_t tid = 0;
char *argv[] = { "myapp-worker", "status", NULL };

int rc = app_spawn("myapp-worker", 2, argv, &tid);
if (rc == 0) {
    pthread_join(tid, NULL);
}
```

## Exact Specification

The entry macro places the app descriptor and its task storage in different
sections:

<figure>
  <img src="../assets/app-section-packing.svg"
       alt="App registration writes TCBs and stacks into dedicated sections, descriptors into .apps, and opt-in hooks into separate sections."
       width="720">
  <figcaption>Sections emitted by app registration and hook macros.</figcaption>
</figure>

<details>
<summary>Entry roles and flags</summary>

| Name | Numeric value | Behavior |
|---|---:|---|
| `APP_ROLE_NONE` | `0u` | No automatic role |
| `APP_ROLE_DAEMON` | `1u << 0` | Started at boot |
| `APP_ROLE_ONESHOT` | `1u << 1` | Started once at boot |
| `APP_ROLE_COMMAND` | `1u << 2` | Started with `app_spawn` |
| `APP_ROLE_SERVICE` | `1u << 3` | Service or hook entry |
| `APP_ROLE_APP` | `1u << 4` | Launchable entry |

`APP_FLAG_AUTO_RESTART` is `1u << 0`. `APP_FLAG_NEEDS_FPU` is
`1u << 1`. These values are reserved flags in `usr/include/sys/app.h`;
the header does not implement their behavior.

</details>

<details>
<summary>Registration macro specification</summary>

`ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)`
registers an entry. `ENTRY_DEFINE` uses `APP_FLAG_NONE`.
`APP_DEFINE_EX` and `APP_DEFINE` register the primary entry under the
identifier `main`. `APP_MAIN` uses `APP_ROLE_ONESHOT | APP_ROLE_APP`,
a middle priority, and `DEFAULT_STACK_SIZE`.

`ENTRY_DEFINE_EX` requires:

- `stack_bytes >= 512`
- `stack_bytes` aligned to 8 bytes
- `prio_val < MAX_PRIORITIES - 1`
- 32-byte stack alignment when `HAS_MPU` is `1`

The macro places a static TCB in [`.bss`](../glossary.md#bss).app_tcbs, a stack in
`.bss.app_stacks`, and an `app_entry_t` in `.apps`.

`SERVICE_DEFINE_EX` and `SERVICE_DEFINE` place only an entry descriptor
in `.apps`. Their entry, TCB, stack, and stack size are `NULL`, `NULL`,
`NULL`, and `0`.

Verified in `usr/include/sys/app.h`, `init/main.c`, and
`apps/template/src/main.c`.

</details>

<details>
<summary>Hook and runtime specification</summary>

| Hook | Callback type | Runs when |
|---|---|---|
| `APP_ON_INIT(fn)` | `int (*)(void)` | Before auto-started entries |
| `APP_ON_EXIT(fn)` | `void (*)(void)` | After the primary entry returns |
| `ENTRY_ON_EXIT(ident, fn)` | `void (*)(void)` | After matching entry returns |
| `APP_ON_EVENT(fn)` | `int (*)(uint32_t, void *)` | When `app_broadcast_event` runs |
| `APP_ON_SLEEP(fn)` | `void (*)(void)` | Before idle sleep |
| `APP_ON_WAKE(fn)` | `void (*)(void)` | After idle wake |

The [errno](../glossary.md#errno) values for `app_spawn` come from
`usr/include/sys/app.h`. `app_spawn` returns `-1` for no entry or no
entry function. It returns `-EAGAIN` when spawn argument slots are full.
It returns `-EBUSY` when the static TCB is busy and the
[dynamic task pool](../glossary.md#dynamic-task-pool) is
disabled.

Verified in `init/main.c` symbols `os_boot`, `app_spawn`,
`app_broadcast_event`, `app_notify_sleep`, and `app_notify_wake`.

</details>

<details>
<summary>C++23 wrappers</summary>

The optional `<sys/app.hpp>` header provides [`os::Mutex`](../glossary.md#mutex),
`os::MutexGuard`, `os::CondVar` (a
[condition variable](../glossary.md#condition-variable)), `os::File`,
`os::SpscQueue`, and [event flags](../glossary.md#event-flags) through
`os::EventFlags`. These wrappers are non-polymorphic.

`os::Mutex` is 5 bytes. `os::CondVar` is present only with
`ENABLE_CONDVAR` and its wrapper uses the underlying 2-byte
`pthread_cond_t`. `os::File` is move-only and stores one descriptor.
The [SPSC](../glossary.md#spsc) wrapper `os::SpscQueue<T, N>` requires
`N` to be a power of two from 2 through `2^31`. `os::EventFlags` is
32 bits.

Verified in `usr/include/sys/app.hpp`.

</details>

## Template Test Workflow

The standalone template builds C and C++ SDK tests under
`apps/template/tests/`. `make test` in that directory builds and runs
all `tests/*.c` and `tests/*.cpp` executables.

**Previous:** [Chapter 3: Build System and Configuration](../reference/Build-and-Config.md)
| **Next:** [Chapter 5: OS API and Driver Reference](../reference/OS-API-Reference.md)
