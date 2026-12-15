# Build system and configuration

The root `Makefile` orchestrates target selection, `config.h` generation,
independent `kernel/Makefile` builds, explicitly selected OS/driver/fs/lib
objects, and app-owned Makefiles (`apps/<name>/Makefile`).

## Build model

1. Select `TARGET` (`host` or `armv7em_qemu`) and `BUILD` (`debug` or `release`),
   loading `boards/<target>/config.mk` and `boards/common/toolchain.mk`.
2. Validate `KERNEL_MODULES`, `OS_SERVICES`, `DRIVERS`, `FILESYSTEMS`, `LIBS`,
   and `APPS` before recipes (unknown or duplicate names fail immediately).
3. Generate `build/<target>/<build>/config_include/config.h` from `CONFIG_KEYS`.
4. Invoke `make -C kernel` to build `libkernel.a` from `kernel/src/`,
   `kernel/arch/`, and selected `kernel/modules/`.
5. Compile only selected `os/`, `drivers/`, `fs/`, `lib/`, and `boards/` `.c`
   files (unselected components are never compiled or linked).
6. Build each selected app via `make -C apps/<name>` into `app_<name>.o`.
7. Link `$(OUT_BIN)` directly without `--whole-archive` or symbol rewriting.

| Source group | Include paths |
|---|---|
| Host HAL / `drivers/tty_host.c` | generated config directory |
| Kernel (`kernel/`) | generated config directory and `kernel/include/` |
| OS (`os/`) | generated config, `kernel/include/`, `include/`, optional `include/posix/` |
| Drivers, FS, Libs, Apps | generated config, `include/`, optional `include/posix/` |

## Targets and variables

| Variable | Default | Valid values / effect |
|---|---|---|
| `TARGET` | `host` | `host`, `armv7em_qemu` (`ARCH=arm` alias) |
| `BUILD` | `debug` | `debug` (`BUILD_DEBUG=1`), `release` (`BUILD_DEBUG=0`) |
| `TOOLCHAIN` | `gcc` | `gcc`, `clang` |
| `APPS` | empty | Space-separated app directories under `apps/` |
| `KERNEL_MODULES` | empty | `sync`, `dyn_task`, `join`, `task_errno`, `stack_guard`, `periodic_tick` |
| `OS_SERVICES` | empty | `app_hooks`, `sleep_hooks`, `events`, `app_spawn`, `posix` |
| `DRIVERS` | empty | `tty` |
| `FILESYSTEMS` | empty | `devfs` |
| `LIBS` | empty | `libc` |
| `ENABLE_LTO` | `0` | Enables `-flto` when `1` |

Prerequisites: `OS_SERVICES=events` requires `app_hooks`; `OS_SERVICES=posix`
requires `KERNEL_MODULES` to include `sync`, `dyn_task`, and `join`.

## Primary targets

| Target | Behavior |
|---|---|
| `make firmware` (`make`, `make all`) | Build kernel, selected components, selected apps, and output binary |
| `make components-list` | Print valid and currently selected components |
| `make components-build` | Build `libkernel.a` and selected component objects |
| `make apps-list` | List apps under `apps/` with ready/selected status |
| `make apps-build` | Build selected `APPS` |
| `make run` | Build and execute `build/host/<build>/os` |
| `make test` | Run standalone `kernel/` tests, firmware C/C++ integration tests, and Python unit tests |
| `make qemu`, `make qemu-debug` | Run ARM ELF in QEMU (`TARGET=armv7em_qemu`) |
| `make size` | Print ELF and component section sizes |
| `make check-boundaries` | Verify forbidden include boundaries across layers |
| `make clean`, `make rebuild` | Remove `build/` or perform clean sequential rebuild |

## Configuration keys

`CONFIG_KEYS` generates `config.h` for kernel defaults
(`kernel/include/kernel_config.h`) and OS/public defaults
(`include/os_config.h`):

| Key | Host default | ARM default | Purpose |
|---|---:|---:|---|
| `TARGET_HOST` / `TARGET_ARMV7EM` | 1 / 0 | 0 / 1 | Mutually exclusive target architecture |
| `BUILD_DEBUG` | 1 (debug) | 1 (debug) | Enables `KERNEL_ASSERT()` in debug builds |
| `COUNTER_HZ` | 1000000 | 25000000 | Monotonic counter frequency in Hz |
| `ENABLE_PERIODIC_TICK` | 0 | 0 | `0` = tickless one-shot default; `1` = periodic SysTick |
| `MAX_TASKS` | 32 | 16 | Task slots (`2..254`, slot 0 is idle) |
| `MAX_PRIORITIES` | 32 | 32 | Priority levels (`2..32`) |
| `DEFAULT_STACK_SIZE` | 65536 | 2048 | Default stack bytes (`>= 512`, `TASK_STACK_ALIGN`-aligned) |
| `IDLE_STACK_SIZE` | 8192 | 512 | Idle stack bytes (`>= 256`, `TASK_STACK_ALIGN`-aligned) |
| `ENABLE_SYNC` / `MUTEX_PRIORITY_INHERIT` / `ENABLE_CONDVAR` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `sync` |
| `ENABLE_DYN_TASK` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `dyn_task` |
| `ENABLE_TASK_JOIN` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `join` |
| `ENABLE_TASK_ERRNO` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `task_errno` |
| `ENABLE_STACK_GUARD` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `stack_guard` |
| `ENABLE_APP_HOOKS`, `ENABLE_SLEEP_HOOKS`, `ENABLE_EVENTS`, `ENABLE_APP_SPAWN`, `ENABLE_POSIX` | 0 | 0 | Controlled by `OS_SERVICES` |
| `ENABLE_DEVFS`, `MAX_FILES`, `ENABLE_FD_ACCESS_CHECK` | 0 | 0 | Controlled by `FILESYSTEMS=devfs` |
| `ENABLE_LIBC`, `ENABLE_PRINTF_64`, `PRINTF_BUF_SIZE` | 0 / 1 / 256 | 0 / 0 / 64 | Controlled by `LIBS=libc` |
| `HAS_FPU`, `HAS_MPU`, `HAS_DMA`, `HAS_DSP`, `HAS_CRC` | 0 | 1/0/0/1/0 | Hardware capabilities |
| `KERNEL_IRQ_PRIO` | `0x80` | `0x80` | ARM `BASEPRI` critical-section threshold |

**Previous:** [Architecture and boot flow](../internals/Architecture.md) |
**Next:** [Application development](../guide/App-Development.md)
