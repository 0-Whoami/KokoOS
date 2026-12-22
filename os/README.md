# OS Composition Layer (`os/`)

The `os/` layer bridges the standalone kernel with board drivers, filesystems, and static `.apps` / `.init.*` / `.devices` linker sections.

## Entry Points & Design

- **`os_boot()` (`os/src/boot.c`):** Calls `sched_init()`, conditionally installs idle sleep/wake hooks only when `.app_sleep` or `.app_wake` sections are non-empty, runs `SORT_BY_NAME(.init.*)` initcalls in one pass, runs `.app_init` hooks, starts `APP_ROLE_DAEMON` / `APP_ROLE_ONESHOT` entries via `app_boot_runner`, and calls `sched_start()`.
- **Optional Runtime (`os/src/apps.c`):** Compiled only when `OS_SERVICES` selects `hooks` or `app_spawn`. Implements `app_find()`, `app_list()`, `app_list_launchable()`, `app_spawn()`, and hook/event dispatch.
- **Type-Safe Registration (`&(fn)`):** `APP_DEFINE`, `ENTRY_DEFINE`, `INIT_*`, `DEVICE_DEFINE*`, and `APP_ON_*` take function identifiers using `&(fn)` without emitting forward prototypes, catching `NULL`, `0`, and signature mismatches at compile time and duplicate names at link time.

## Files

- `os/module.mk` — Manifest defining `OS_VALID_SERVICES` (`hooks`, `app_spawn`) and `OS_KEYS`.
- `os/src/boot.c` — `os_boot()`, `app_boot_runner()`, host `main()`.
- `os/src/apps.c` — App discovery, dynamic spawn slots, exit/event/sleep/wake hook dispatch.
- `os/src/os_priv.h` — Private declarations shared between `boot.c` and `apps.c`.
- `os/include/os/compiler.h` — `OS_NONNULL`, `OS_WARN_UNUSED` (`[[nodiscard]]` when supported), branch hints, `ENABLE_RUNTIME_CHECKS`.
- `os/include/os/app.h` — C registration macros (`APP_DEFINE`, `ENTRY_DEFINE`, `SERVICE_DEFINE`, `APP_ON_*`), `app_entry_t`, `app_spawn()`.
- `os/include/os/app.hpp` — Non-polymorphic C++20/23 RAII wrappers (`os::Mutex`, `os::MutexGuard`, `os::CondVar`, `os::File`, `os::SpscQueue`, `os::EventFlags`).
- `os/include/os/init.h` — `.init.1` (`INIT_ARCH`), `.init.2` (`INIT_DRIVER`), `.init.3` (`INIT_FS`) initcall macros.
- `os/include/os/device.h` — `device_t`, `file_ops_t`, `DEVICE_DEFINE*`, `DEVICE_DECLARE`, `DEVICE_REF`.
- `os/include/os/io.h`, `os/include/os/ioctl.h` — Native descriptor I/O (`io_open`, `io_read`, `io_write`, `io_close`, `io_ioctl`) and ioctl encoding macros.
- `os/include/os/event.h` — Kernel blocking `event_t` re-export plus lock-free atomic `event_flags_t`.
- `os/include/os/ipc.h` — Blocking SPSC `MSG_CHANNEL_DEFINE` (C23/C++20 typed `static inline` generators, zero GNU `({ ... })`) backed by 1-byte `rx_wq` / `tx_wq` `wait1_t` slots, `always_inline` `wait1_empty()`, UP compiler fences (`ARCH_SMP == 0`), and lost-wakeup recheck.
- `os/include/os/spsc.h` — Lock-free power-of-two `SPSC_DEFINE_EX` / `SPSC_DEFINE` (typed `static inline` generators, `uint8_t` index tier for `cap <= 128`, freestanding `__builtin_memcpy`) and byte ring `spsc_ring_t`.

## `CONFIG_KEYS`

`ENABLE_HOOKS`, `ENABLE_APP_SPAWN`, `MAX_SPAWN_SLOTS`.
