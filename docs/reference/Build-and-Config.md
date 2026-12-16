# Build system and configuration

The root `Makefile` orchestrates target selection, `config.h` generation,
independent `kernel/Makefile` builds, explicitly selected OS/driver/fs/lib
objects, and app-owned Makefiles (`apps/<name>/Makefile`).

## Build model

1. Select `TARGET` (`host` or `armv7em_qemu`) and `BUILD` (`debug` or `release`),
   loading `boards/<target>/config.mk` and `boards/common/toolchain.mk`.
2. Validate `KERNEL_MODULES`, `OS_SERVICES`, `DRIVERS`, `FILESYSTEMS`, `LIBS`,
   and `APPS` before recipes (unknown or duplicate names fail immediately).
3. Generate `build/<target>/<toolchain>/<build>/config_include/config.h` from `CONFIG_KEYS`.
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
| `ARCH` | unset | `ARCH=arm` selects `TARGET=armv7em_qemu`; other values do not select a target |
| `APPS` | empty | Space-separated app directories under `apps/` |
| `KERNEL_MODULES` | empty | `sync`, `dyn_task`, `join`, `task_errno`, `stack_guard`, `periodic_tick` |
| `OS_SERVICES` | empty | `app_hooks`, `sleep_hooks`, `events`, `app_spawn`, `posix` |
| `DRIVERS` | empty | `tty` |
| `FILESYSTEMS` | empty | `devfs` |
| `LIBS` | empty | `libc` |
| `ENABLE_LTO` | `0` | Enables `-flto` when `1` |
| `EXAMPLE_TESTS` | `0` | `1` selects the example app's integrated C/C++ SDK test entry |
| `EXAMPLE_BENCHMARK` | `0` | `1` selects the example app's RTOS benchmark entry and sources |
| `SDK_VERSION` | `dev` | Version identifier embedded into generated SDK archives (`make sdk`) |
| `CROSS_COMPILE` | empty on host; `arm-none-eabi-` on ARM | Prefix for GCC/binutils tools |
| `LLVM_TRIPLE` | empty on host; `armv7em-none-eabihf` on ARM | Clang target triple |
| `OPT_LEVEL` | `-O2` on host; `-Os` on ARM | Default optimization level |
| `CSTD`, `CXXSTD` | `-std=c2x`, `-std=c++20` | C and C++ language modes |
| `CC`, `CXX`, `AS`, `LD`, `AR`, `NM`, `OBJCOPY`, `SIZE` | Selected from target and toolchain | Executable overrides; `TOOLCHAIN=clang` selects LLD/LLVM tools when available |
| `CFLAGS`, `CXXFLAGS`, `ASFLAGS`, `LDFLAGS`, `LDLIBS`, `HAL_CFLAGS`, `LIBC_STR_CFLAGS` | Derived by `boards/common/toolchain.mk` | Compiler/linker flag overrides; defaults vary by target and toolchain |

Prerequisites: `OS_SERVICES=events` requires `app_hooks`; `OS_SERVICES=posix`
requires `KERNEL_MODULES` to include `sync`, `dyn_task`, and `join`.

The application list is validated against `apps/<name>/Makefile`. `apps-fetch`
only fetches paths declared in `.gitmodules`; it does not convert an ordinary
directory into a submodule. `apps/example/` is an independently maintained,
pinned submodule at `https://github.com/0-Whoami/KokoOS-example.git`. Use
`git clone --recursive` or `make apps-fetch APPS=example` to initialize it.
The missing-app parse check is skipped for the `apps-fetch` goal so a
not-yet-initialized declared app can be fetched; other build goals fail with a
fetch hint. Its shared opaque synchronization storage declaration is
`kernel/include/sync_storage.h`; SDK packaging exports that header only when
the `sync` module is selected.

## Primary targets

| Target | Behavior |
|---|---|
| `make firmware` (`make`, `make all`) | Build kernel, selected components, selected apps, and output binary |
| `make components-list` | Print valid and currently selected components |
| `make components-build` | Build `libkernel.a` and selected component objects |
| `make apps-list` | List apps under `apps/` and `.gitmodules` with ready/unfetched/selected status |
| `make apps-fetch` | Fetch only selected `APPS` submodules via `git submodule update --init` |
| `make apps-build` | Build selected `APPS` |
| `make sdk` | Package public `include/` headers, generated configuration, selected OS/component and kernel libraries, target linker script, SDK make contract, and metadata into `.tar.gz` + `.sha256` |
| `make check-sdk` | Verify checksum and header allowlist, then copy `tests/sdk-consumer/` and build it from a temporary directory against only the unpacked SDK |
| `make check-config`, `make check-apps`, `make check-map` | Validate Make selections, selected app contracts, and linker map sections |
| `make check-reproducible` | Require a clean Git checkout, build from two fresh independent clones, and compare SDK archives bit-for-bit |
| `make run` | Build and execute `build/host/<toolchain>/<build>/os` |
| `make test` | Run standalone `kernel/` tests, firmware C/C++ integration tests, and Python unit tests |
| `make qemu`, `make qemu-debug` | Run ARM ELF in QEMU (`TARGET=armv7em_qemu`) |
| `make size` | Print ELF and component section sizes |
| `make check-boundaries` | Verify forbidden include boundaries across layers |
| `make check-docs` | Run `python3 tools/check_docs.py` Markdown/link/source coverage checks |
| `make clean`, `make rebuild` | Remove `build/` or perform clean sequential rebuild |

Build artifacts are isolated by target, toolchain, and build configuration in
`build/<target>/<toolchain>/<build>/`, so switching GCC and Clang cannot reuse
the other compiler's objects, archives, SDK, or firmware. Standalone kernel
builds use the same directory dimensions by default.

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
| `MAX_TASKS` | 32 | 16 | Task slots (`2..255`, slot 0 is idle) |
| `MAX_PRIORITIES` | 32 | 32 | Priority levels (`2..32`) |
| `DEFAULT_STACK_SIZE` | 65536 | 2048 | Default stack bytes (`>= 512`, `TASK_STACK_ALIGN`-aligned) |
| `IDLE_STACK_SIZE` | 8192 | 512 | Idle stack bytes (`>= 256`, `TASK_STACK_ALIGN`-aligned) |
| `ENABLE_SYNC` / `MUTEX_PRIORITY_INHERIT` / `ENABLE_CONDVAR` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `sync` |
| `ENABLE_DYN_TASK` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `dyn_task` |
| `ENABLE_TASK_JOIN` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `join` |
| `ENABLE_TASK_ERRNO` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `task_errno` |
| `ENABLE_STACK_GUARD` | 0 | 0 | Enabled when `KERNEL_MODULES` contains `stack_guard` |
| `ENABLE_APP_HOOKS`, `ENABLE_SLEEP_HOOKS`, `ENABLE_EVENTS`, `ENABLE_APP_SPAWN`, `ENABLE_POSIX` | 0 | 0 | Controlled by `OS_SERVICES` |
| `ENABLE_DEVFS` | 0 | 0 | Enabled by `FILESYSTEMS=devfs` |
| `ENABLE_LIBC` | 0 | 0 | Enabled by `LIBS=libc` |
| `ENABLE_PRINTF_64` | 1 | 0 | Board default; controlled by the target config |
| `PRINTF_BUF_SIZE` | 256 | 64 | Board default |
| `HAS_FPU`, `HAS_MPU`, `HAS_DMA`, `HAS_DSP`, `HAS_CRC` | 0 | 1/0/0/1/0 | Hardware capabilities |
| `KERNEL_IRQ_PRIO` | `0x80` | `0x80` | ARM `BASEPRI` critical-section threshold |

Additional header defaults are not emitted by root `CONFIG_KEYS`: `TICK_HZ=1000`
is used only with periodic ticks; `SCHED_ROUND_ROBIN=1` and
`SCHED_RR_SLICE_US=1000`; `MAX_DYNAMIC_TASKS=0` (or `4` when dynamic tasks are
enabled); `MAX_SPAWN_SLOTS=0` (or `4` when app spawning is enabled);
`MAX_FILES=0` (or `16` when devfs is enabled); `ENABLE_FD_ACCESS_CHECK=0`;
`CRC32_FAST=0`; and `TASK_STACK_ALIGN` is derived from the target ABI or MPU
requirement. These header defaults are not root Make command-line
configuration variables.

The target config selects `-O2` for host and `-Os` for ARM by default. `make
docs` requires Doxygen and Graphviz (`dot`). SDK archives contain the generated
`sdk-info.txt` fields `sdk_version`, source commit, source cleanliness, target,
build, toolchain, compiler version, public-header SHA-256, and configuration
signature. The header hash covers the exported headers in that specific SDK;
the archive also contains `kokoos-sdk.mk`, `libos.a`, `libkernel.a`, and the
selected board linker script. `libos.a` includes the selected board startup
object when the target has one. POSIX headers are packaged only when
`OS_SERVICES=posix`; the opaque `sync_storage.h` ABI header is packaged only
when `KERNEL_MODULES` includes `sync`. It contains byte storage declarations,
not kernel synchronization fields or implementation. No app source or kernel
source is packaged.

**Previous:** [Architecture and boot flow](../internals/Architecture.md) |
**Next:** [Application development](../guide/App-Development.md)
