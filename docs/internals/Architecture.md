# Chapter 2: Architecture & Boot Flow

KokoOS keeps [apps](../glossary.md#app), system services, and hardware in
separate layers. The same [scheduler](../glossary.md#scheduler) and OS rules
can run on different [architectures](../glossary.md#architecture) and boards.

## 1. Mental Model: The Three-Layer Boundary

Applications call public OS services. The OS layer registers
[devices](../glossary.md#device) and apps, then
dispatches [kernel](../glossary.md#kernel) operations. The kernel layer provides scheduling and architecture
abstraction.

<figure>
  <img src="../assets/three-layer-boundary.svg"
       alt="Three stacked boxes: applications, OS services, and kernel architecture support."
       width="720">
  <figcaption>The application-to-hardware dependency boundary.</figcaption>
</figure>

The boundary keeps [hardware abstraction](../glossary.md#hardware-abstraction) details below
the OS. `init/main.c` connects the parts by running
[initcalls](../glossary.md#initcall), starting registered
app entries, and entering the scheduler. `fs/file.c` connects `open()`, `read()`,
`write()`, `close()`, and [`ioctl`](../glossary.md#ioctl)() to registered device operations.

## 2. Walkthrough: Boot and Runtime

`os_boot()` is the verified boot entry in `init/main.c`. It runs
[initcalls](../glossary.md#initcall). On the [host target](../glossary.md#host-target),
`main()` calls `os_boot()`. Bare-metal reset startup is
**Needs verification** in this unit because `boards/*/startup.c` was outside the
approved source set.

<figure>
  <img src="../assets/boot-flow.svg"
       alt="Boot flow from target entry through initcalls, app startup, and scheduler execution."
       width="720">
  <figcaption>Boot flow implemented by `os_boot()` and `sched_start()`.</figcaption>
</figure>

The boot order is:

1. `sched_init()` initializes scheduler state.
2. `run_init_range()` runs the `.init_1` architecture initcalls.
3. `run_init_range()` runs the `.init_2` driver initcalls.
4. `run_init_range()` runs the `.init_3` filesystem initcalls.
5. With `ENABLE_APP_HOOKS`, `os_boot()` runs functions in `.app_init`.
6. It creates static [tasks](../glossary.md#task) for `.apps` entries with both `APP_ROLE_DAEMON` and
   `APP_ROLE_ONESHOT` that have an entry function and allocated
   [TCB](../glossary.md#tcb) and stack.
7. `sched_start()` transfers control to the scheduler.

After boot, app entry runners call the app function and then matching
`.app_exit` hooks. `app_spawn()` prefers an idle static TCB and stack. If that
storage is unavailable, it may create a dynamic pthread when
`MAX_DYNAMIC_TASKS > 0`.

## 3. Exact Specification

### 3.1 Linker-Registered Tables

[Linker sections](../glossary.md#linker-section) and their boundary symbols are
declared by both board [linker scripts](../glossary.md#linker-script). The
symbols mark one-past-last entries,
and `init/main.c` iterates in the half-open range `[__start_*, __stop_*)`.

| Section | Registered content | Verified consumer |
|---|---|---|
| `.init_1` | Architecture initcalls | `os_boot()` |
| `.init_2` | Driver initcalls | `os_boot()` |
| `.init_3` | Filesystem initcalls | `os_boot()` |
| `.devices` | `device_t` descriptors | `device_find()` in `fs/file.c` |
| `.apps` | `app_entry_t` descriptors | `app_find()` and app startup in `init/main.c` |
| `.app_init` | App init functions | `os_boot()` |
| `.app_exit` | App exit hooks | `run_exit_hooks()` |
| `.app_event` | Event functions | `app_broadcast_event()` |
| `.app_sleep` | Sleep functions | `app_notify_sleep()` |
| `.app_wake` | Wake functions | `app_notify_wake()` |

The ARM board script keeps these tables in `.text` and wraps each input section
with `KEEP()`. The host linker script inserts
the tables after `.data`. Both scripts verify named boundary symbols. The host
script additionally declares [.bss](../glossary.md#bss) app sections
`.bss.app_tcbs` and `.bss.app_stacks` with
[NOLOAD](../glossary.md#noload).

<details>
<summary>Verified section boundary names</summary>

- `.init_1`: `__start_init_1`, `__stop_init_1`
- `.init_2`: `__start_init_2`, `__stop_init_2`
- `.init_3`: `__start_init_3`, `__stop_init_3`
- `.devices`: `__start_devices`, `__stop_devices`
- `.apps`: `__start_apps`, `__stop_apps`
- `.app_init`: `__start_app_init`, `__stop_app_init`
- `.app_exit`: `__start_app_exit`, `__stop_app_exit`
- `.app_event`: `__start_app_event`, `__stop_app_event`
- `.app_sleep`: `__start_app_sleep`, `__stop_app_sleep`
- `.app_wake`: `__start_app_wake`, `__stop_app_wake`
- `.bss.app_tcbs`: `__start_app_tcbs`, `__stop_app_tcbs`
- `.bss.app_stacks`: `__start_app_stacks`, `__stop_app_stacks`

</details>

### 3.2 Static Memory Layout

The [scheduler](../glossary.md#scheduler) keeps fixed storage for the
[idle task](../glossary.md#idle-task). [Compile-time](../glossary.md#compile-time)
settings decide whether a [dynamic task pool](../glossary.md#dynamic-task-pool),
[file descriptors](../glossary.md#file-descriptor), and spawn-argument pools are present. App macros place each [TCB](../glossary.md#tcb)
and stack in dedicated linker sections.

<figure>
  <img src="../assets/static-memory-layout.svg"
       alt="Memory groups for the idle task, app TCBs and stacks, app descriptors, optional dynamic task pools, and optional file and spawn storage."
       width="720">
  <figcaption>Fixed and optional storage used by KokoOS.</figcaption>
</figure>

The idle stack and optional dynamic task arrays are declared in
`kernel/src/sched.c`. App TCBs and stacks use `.bss.app_tcbs` and
`.bss.app_stacks` in `usr/include/sys/app.h`. File descriptor storage is
declared in `fs/file.c`; spawn argument slots are controlled by
`MAX_SPAWN_SLOTS` in `usr/include/sys/app.h`.

### 3.3 [Device](../glossary.md#device) Descriptor Storage

`fs/file.c` does not allocate a [heap](../glossary.md#zero-heap) for this table. When `MAX_FILES == 0`, descriptor
slots are omitted and stdio descriptors `0..2` resolve to the cached `"tty0"`
device. When `MAX_FILES > 0`, `fd_devs[MAX_FILES]` stores device pointers unless
`ENABLE_FD_ACCESS_CHECK` selects `fd_table[MAX_FILES]` entries with both device
and open-mode fields.

For `MAX_FILES > 0`, `fs_init()` clears every slot and binds descriptors `0`,
`1`, and `2` to `"tty0"` when that device is available. `sys_open()` searches
slots `3` through `MAX_FILES - 1` and rejects a missing slot with `ENOMEM`.

### 3.4 Console and [Freestanding](../glossary.md#freestanding) Library

`drivers/tty.c` registers the `"tty0"` [device](../glossary.md#device).
On `TARGET_HOST`, it forwards reads and writes to host descriptors `0` and `1`.
On the ARM target, it writes to [UART](../glossary.md#uart) data register
`0x40004000` and waits for UART flag register `0x40004018` bit `5`; UART receive is not implemented and
returns `0`.

`lib/libc/string.c`, `lib/libc/stdio.c`, and `lib/libc/stdlib.c` provide named
`os_*` implementations. In bare-metal builds, `string.c` and `fs/file.c` expose
selected standard names as aliases. `stdio.c` supports bounded `os_snprintf`,
streaming `os_printf`, and `os_puts` in a
[zero-heap](../glossary.md#zero-heap) build.

**Needs verification:** Whether each public [`libc`](../glossary.md#libc) declaration has the exact
header-level contract belongs in a later API documentation unit.

**Previous:** [Chapter 1: Getting Started](../guide/Getting-Started.md) |
**Next:** [Chapter 3: Build System & Configuration](../reference/Build-and-Config.md)
