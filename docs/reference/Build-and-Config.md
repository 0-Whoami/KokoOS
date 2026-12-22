# Build System and Configuration

The root `Makefile` includes modular build fragments under `mk/`, drives per-component `module.mk` manifests, generates `config.h`, compiles `kernel/` via `kernel/Makefile`, compiles only selected components with per-layer `-I` isolation, and links `app_<name>.o` objects without Python dependencies.

## Build Architecture (`mk/`)

| File              | Responsibility                                                                                                                          |
| ----------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| `mk/select.mk`    | Validate `TARGET`, `BUILD`, `KERNEL_MODULES`, `OS_SERVICES`, `DRIVERS`, `FILESYSTEMS`, `LIBS`, `APPS` and resolve source lists          |
| `mk/config.mk`    | Compute `CONFIG_KEYS` signature and emit `build/<target>/<toolchain>/<build>/config_include/config.h`                                   |
| `mk/toolchain.mk` | Configure GCC/Clang tools (`CC`, `CXX`, `AS`, `LD`, `AR`), `-fuse-ld=lld` + `-Wl,--icf=all` (when `ld.lld` is present), `-Werror=nonnull`, `-fno-ident`, `-fstack-usage` (GCC), and release `-flto` |
| `mk/rules.mk`     | Compile kernel, per-module isolated objects, `-fno-lto` `string.c` in `liblibc.a`, thin-archive `app_<name>.o` (`--whole-archive`), and link `os` / `os.elf` / `os.bin` |
| `mk/sdk.mk`       | Export Source SDK (`SDK_DIR ?= ~/.cache/os-sdk`, `os-sdk.mk`) with cached objects and verify byte-identical ELFs (`check-sdk`, `check-reproducible`) |
| `mk/check.mk`     | Verification targets (`check-config`, `check-apps`, `check-map`, `check-elf`, `check-boundaries`, `test`, `test-qemu`, `test-bench`, `qemu`, `size`) |
| `mk/extra.mk`     | Introspection (`components-list`, `apps-list`), `apps-fetch`, `docs`, `check-docs`, `bench-readme`, `clean`                             |

## Targets and Selection Variables

| Variable            | Default | Valid values / effect                                                           |
| ------------------- | ------- | ------------------------------------------------------------------------------- |
| `TARGET`            | `host`  | `host`, `armv7em_qemu` (`ARCH=arm` alias)                                       |
| `BUILD`             | `debug` | `debug` (`BUILD_DEBUG=1`), `release` (`BUILD_DEBUG=0`)                          |
| `TOOLCHAIN`         | `gcc`   | `gcc`, `clang`                                                                  |
| `APPS`              | empty   | Space-separated app directories under `apps/` (`apps/<name>/Makefile`)          |
| `KERNEL_MODULES`    | empty   | `sync`, `dyn_task`, `join`, `task_errno`, `stack_guard`                         |
| `OS_SERVICES`       | empty   | `hooks`, `app_spawn`                                                            |
| `DRIVERS`           | empty   | `tty`                                                                           |
| `FILESYSTEMS`       | empty   | `devfs`                                                                         |
| `LIBS`              | empty   | `libc`, `posix`                                                                 |
| `ENABLE_LTO`        | `1` (release) / `0` (debug) | Enables `-flto=auto` (GCC) or `-flto` (Clang) across OS, kernel, and apps; `string.c` stays `-fno-lto` in `liblibc.a` |
| `ENABLE_RUNTIME_CHECKS` | `1` (debug) / `0` (release) | Enables runtime `NULL`/bounds checks and disables `KERNEL_NONNULL` when `1` |
| `EXAMPLE_TESTS`     | `0`     | `1` builds integrated C/C++ SDK test suite in `apps/example`                    |
| `EXAMPLE_BENCHMARK` | `0`     | `1` builds RTOS cycle/size benchmark workload in `apps/example`                 |
| `SDK_DIR`           | `~/.cache/os-sdk` | Destination directory for the Source SDK (`os-sdk.mk` + cached OS objects) |

Prerequisites: `LIBS=posix` requires `KERNEL_MODULES` to include `sync`, `dyn_task`, `join`, and `task_errno` (enforced by both `mk/select.mk` and header `#error` checks).

## Primary Targets

| Target                                     | Behavior                                                                                                                                                                                  |
| ------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `make firmware` (`make`, `make all`)       | Build kernel, selected components, apps, and target binary (`build/<target>/<toolchain>/<build>/`)                                                                                        |
| `make test`                                | Python-free C/C++ test suite: `kernel test`, firmware SDK C/C++ tests, `test_printf`, and `posix_interpose_test`                                                                          |
| `make test-qemu`                           | ARM QEMU regression suite (`B1`–`B4`, `M1_COPY200`, `M2_IDLE_MSP`) across debug `HAS_FPU=0`, release `HAS_FPU=0`, and release `HAS_FPU=1`                                                 |
| `make test-bench`                          | Run Python benchmark unit tests (`tools/test_example_benchmark.py`)                                                                                                          |
| `make bench-readme`                        | Execute the RTOS QEMU benchmark (requires `qemu-system-arm`, `arm-none-eabi-*`, `make`, `west`, `FREERTOS_KERNEL_PATH`, `ZEPHYR_BASE`) and update `README.md`; pass `BENCH_REPORT=<path>` to reuse a saved report |
| `make -C tests/compile-fail check-strict`  | Run negative-compile safety verification (`COUNTER_BITS`, `NULL` identifiers, duplicate anchors, sleep overflow, boundary isolation)                                                      |
| `make check-elf`                           | Run `tools/check_elf.py` verifying `.bss.tcbs.*` stride, ARM Thumb bit, unique non-empty `.apps`/`.devices` names, and optional budgets                                                   |
| `make check-map`                           | Link with `-Map` (plus `--print-memory-usage` and `-fstack-usage` summary on GCC) and verify section anchors                                                                              |
| `make check-boundaries`                    | Verify one-way `#include` architectural boundaries                                                                                                                                        |
| `make check-config`, `make check-apps`     | Validate config range `_Static_assert` checks and app manifests                                                                                                                           |
| `make sdk`, `make check-sdk`               | Build and verify external SDK consumer build in an isolated temp directory                                                                                                                |
| `make check-reproducible`                  | Clone clean HEAD twice and verify byte-identical SDK archives                                                                                                                             |
| `make check-docs`, `make docs`             | Run `tools/check_docs.py` and build Doxygen HTML documentation (`docs/Doxyfile`)                                                                                                          |
| `make qemu`, `make qemu-debug`, `make run` | Execute ARM ELF in QEMU or host binary directly                                                                                                                                           |

## Configuration Keys (`CONFIG_KEYS`)

`mk/config.mk` writes `config.h`, validated by [`kernel/include/kernel/config_check.h`](../../kernel/include/kernel/config_check.h):

| Key                   | Host default             | ARM default              | Purpose                                                               |
| --------------------- | ------------------------ | ------------------------ | --------------------------------------------------------------------- |
| `COUNTER_BITS`        | `32`                     | `32`                     | Monotonic `tick_t` width (`32` or `64`)                               |
| `COUNTER_HZ`          | `1000000ULL`             | `25000000ULL`            | Monotonic counter ticks per second (`>= 1MHz`, multiple of `1MHz`)    |
| `RR_SLICE_US`         | `1000u`                  | `1000u`                  | Round-robin peer slice in microseconds (`0` disables RR rotation)     |
| `MAX_PRIORITIES`      | `32`                     | `32`                     | Priority levels (`0..MAX_PRIORITIES-2` user, `MAX_PRIORITIES-1` idle) |
| `DEFAULT_STACK_SIZE`  | `65536u`                 | `2048u`                  | Default thread stack size in bytes                                    |
| `IDLE_STACK_SIZE`     | `8192u`                  | `512u`                   | Idle task stack size in bytes                                         |
| `MAX_TASKS`           | `32`                     | `16`                     | Compile-time dynamic task bound check (`<= 255`)                      |
| `MAX_DYNAMIC_TASKS`   | `0` (`4` if `dyn_task`)  | `0` (`4` if `dyn_task`)  | Size of `dyn_tcbs[]` pool (`ENABLE_DYN_TASK`)                         |
| `MAX_SPAWN_SLOTS`     | `0` (`4` if `app_spawn`) | `0` (`4` if `app_spawn`) | Concurrent `app_spawn` argv slot count                                |
| `MAX_FILES`           | `0` (`16` if `devfs`)    | `0` (`16` if `devfs`)    | File descriptor capacity (`>= 3` when `ENABLE_DEVFS=1`)               |
| `PRINTF_BUF_SIZE`     | `256`                    | `256`                    | Stack chunk/line buffer size for `os_printf()` and `os_puts()`        |
| `ENABLE_PRINTF_64`    | `1`                      | `0`                      | Enable `%lld`/`%llu`/`%llx` in minimal stdio                          |
| `ENABLE_PRINTF_HEX`   | `1`                      | `1`                      | Enable `%x`, `%X`, `%p` in minimal stdio                              |
| `ENABLE_PRINTF_WIDTH` | `1`                      | `1`                      | Enable width and `'0'` zero-padding in minimal stdio                  |
| `HAS_FPU`, `HAS_MPU`  | `0`, `0`                 | `0`, `0`                 | Cortex-M4 FPU lazy stacking (`-mfloat-abi=soft` when `0`) and MPU stack guard |
| `KERNEL_IRQ_PRIO`     | `0x80`                   | `0x80`                   | ARM `BASEPRI` interrupt mask threshold                                |
| `ENABLE_PI`           | `0`                      | `0`                      | Enable lazy 1-hop mutex priority inheritance (requires `ENABLE_SYNC=1`) |
| `ENABLE_RR`           | `0`                      | `0`                      | Enable time-sliced round-robin scheduling (requires `ENABLE_TIMERS=1`) |
| `ENABLE_TIMERS`       | `1` (or `0` w/o `timers`) | `1` (or `0` w/o `timers`) | Enable tickless deadline queue and board timer driver                 |
| `ENABLE_CONDVAR`      | `ENABLE_SYNC`            | `ENABLE_SYNC`            | Enable `cond_t` wait/signal/broadcast APIs                            |
| `ENABLE_EVENT`        | `1`                      | `1`                      | Enable kernel blocking `event_t` (`kernel/src/event.c`)               |
| `ENABLE_TASK_EXIT`    | derived                  | derived                  | Enabled when `join`, `app_spawn`, or `dyn_task` is active             |
| `UNIQUE_PRIORITIES`   | derived                  | derived                  | `1` (Profile S: `.bss.tcbs.pNN`, `prio_slot_NN`) when PI/RR/spawn/dyn are `0` |

Additional derived keys: `TARGET_ARMV7EM`, `TARGET_HOST`, `BUILD_DEBUG`, `ENABLE_RUNTIME_CHECKS`, `TASK_STACK_ALIGN`, `ENABLE_SYNC`, `ENABLE_DYN_TASK`, `ENABLE_TASK_JOIN`, `ENABLE_TASK_ERRNO`, `ENABLE_STACK_GUARD`, `ENABLE_HOOKS`, `ENABLE_APP_SPAWN`, `ENABLE_DEVFS`, `ENABLE_LIBC`, `ENABLE_POSIX`. Declarative `app.mk` manifests additionally declare `APP_REQUIRES`, `APP_HW` (validated against `BOARD_HW`), `APP_FEATURES` (OR-merged booleans), and `APP_MIN_KEYS` (MAX-merged numeric keys via `awk`).

**Previous:** [Architecture and boot flow](../design/Architecture.md) |
**Next:** [Application development](../guide/App-Development.md)
