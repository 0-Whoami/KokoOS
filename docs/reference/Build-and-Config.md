# Chapter 3: Build System & Configuration

The build turns source files and board settings into a runnable KokoOS image.
It works with GNU Make and does not require Python for normal builds.

## Quick find

| Need | Go to |
|---|---|
| Find a [build target](../glossary.md#build-target) | [Make targets](#make-targets) |
| Select an [ARMv7E-M](../glossary.md#armv7e-m) or [host target](../glossary.md#host-target) | [Targets and variables](#targets-and-variables) |
| Override a [configuration key](../glossary.md#config_keys) | [Generate config.h](#generate-configh) |
| Check a key's default or range | [Configuration keys](#configuration-keys) |
| Understand compiler include layers | [Header isolation](#header-isolation) |
| Build selected [apps](../glossary.md#app) | [App discovery](#app-discovery) |
| Sync [SDK](../glossary.md#sdk) headers | [SDK commands](#sdk-commands) |
| Explain the stack usage report | [Analysis targets](#analysis-targets) |

## Mental model

The root `Makefile` chooses a target, loads that board's `config.mk`, and
generates `build/<target>/config_include/config.h`. Board settings are
[compile-time](../glossary.md#compile-time) constants. A host build
uses host tools. An [ARMv7E-M](../glossary.md#armv7e-m) build uses the
selected cross-toolchain.

## Walkthrough

### Make targets

Run `make` from the repository root. The default target builds the
[kernel](../glossary.md#kernel),
OS library, init code, discovered apps, and the output binary.

| Target | Verified behavior |
|---|---|
| `make`, `make all` | Builds `libkernel.a`, `libos.a`, init code, apps, and `OUT_BIN`; creates `compile_commands.json`. |
| `make run` | Builds and runs the host executable. It fails unless `CPU_ARCH=host`. |
| `make test` | Builds and runs the kernel test executable on host. It fails unless `CPU_ARCH=host`. |
| `make bench` | Builds and runs kernel and OS benchmarks on host. It fails unless `CPU_ARCH=host`. |
| `make qemu` | Builds and boots the ARM image in QEMU. It fails unless `CPU_ARCH` is ARM. |
| `make qemu-debug` | Builds and starts QEMU with GDB on TCP port 1234. It fails unless `CPU_ARCH` is ARM. |
| `make sync-sdk` | Copies headers and generated `config.h` into `apps/template/sdk/include/`; host only. |
| `make check-sdk` | Rejects stale or mismatched SDK headers; host or ARM may run it. |
| `make new-app NAME=<app>` | Creates `apps/<name>/` from the template. The name is required and must be unused. |
| `make size` | Reports section sizes for the kernel library, OS library, init object, and linked image when present. |
| `make clean` | Removes `build/` and `compile_commands.json`. |

The build targets above are verified in `Makefile:120-347`.

<details>
<summary>More build and analysis targets</summary>

| Target | Verified behavior |
|---|---|
| `make stack-usage` | Compiles C, C++, and app sources with stack-use flags, then runs `tools/stack_usage.py`. |
| `make docs` | Runs [Doxygen](../glossary.md#doxygen) and writes `build/docs/html/index.html`. |
| `make web` | Runs `web/build.py` and writes `web/dist/index.html`. |

</details>

### Targets and variables

Set [build variables](../glossary.md#build-variable) on the `make` command
line or in the environment.

| Variable | Default | Effect |
|---|---:|---|
| `TARGET` | `host` | Loads `boards/<TARGET>/config.mk`. |
| `ARCH` | unset | `ARCH=arm` sets `TARGET=armv7em_qemu`. |
| `TOOLCHAIN` | `gcc` | Selects GCC or Clang/LLVM. |
| `WITH_TEMPLATE` | `0` | Includes `apps/template/` when set to `1`. |
| `APPS` | unset | Selects app names explicitly and overrides `WITH_TEMPLATE`. |
| `OPT_LEVEL` | `-O2` host, `-Os` ARM | Sets optimization for C, C++, and HAL flags. |
| `ENABLE_LTO` | `0` | Builds with link-time optimization when set to `1`. |

`CROSS_COMPILE` and `LLVM_TRIPLE` come from the board configuration.
The host board sets them to empty values. The ARM board sets
`CROSS_COMPILE=arm-none-eabi-` and `LLVM_TRIPLE=armv7em-none-eabihf`.
These values are verified in `boards/host/config.mk`,
`boards/armv7em_qemu/config.mk`, and `Makefile:1-46`.

### Generate `config.h`

Board files use GNU Make `?=` assignments. A
[command-line override](../glossary.md#command-line-override) replaces the
board default. For example:

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 ENABLE_SLEEP_HOOKS=0
```

`Makefile` writes all entries in `CONFIG_KEYS` to
`build/<target>/config_include/config.h`. It replaces the file only when its
contents change. If `config.h` is missing, `kernel/include/config_defaults.h`
supplies defaults and compile-time checks.

## Exact specification

### Configuration keys

The following 30 keys are generated from `CONFIG_KEYS` in `Makefile:48-63`.
The host and ARM columns are board defaults. `config_defaults.h` is the fallback
used when `config.h` omits a key.

<details>
<summary>Complete configuration key table</summary>

| Key | Host | ARM | Verified fallback and constraint |
|---|---:|---:|---|
| `TARGET_HOST` | `1` | `0` | `0`; host HAL mode. |
| `TARGET_ARMV7EM` | `0` | `1` | `0`; ARMv7E-M hardware mode. |
| `TICK_HZ` | `1000` | `1000` | `1000`; must be at least `1`. Host additionally forbids values above `1000000000`. |
| `MAX_TASKS` | `32` | `16` | `16`; range `[2, 254]`; `0xFF` is `TASK_NONE`. |
| `MAX_DYNAMIC_TASKS` | `8` | `4` | `8`; range `[0, MAX_TASKS-1]`. |
| `MAX_PRIORITIES` | `32` | `32` | `32`; range `[2, 32]`. |
| `MAX_FILES` | `16` | `16` | `16`; minimum `0`. `0` enables descriptor-free stdio mode. |
| `DEFAULT_STACK_SIZE` | `65536` | `2048` | `2048`; minimum `512` bytes. |
| `IDLE_STACK_SIZE` | `8192` | `512` | `8192` host or `512` ARM; minimum `256` bytes. |
| `SCHED_ROUND_ROBIN` | `1` | `1` | `1`; `1` rotates equal-[priority](../glossary.md#priority) tasks. |
| `SCHED_RR_TICKS` | `1` | `1` | `1`; minimum `1`. |
| `MUTEX_PRIORITY_INHERIT` | `1` | `1` | `1`; `1` enables [priority inheritance](../glossary.md#priority-inheritance) and the base-priority field. |
| `ENABLE_APP_HOOKS` | `1` | `1` | `1`; `0` makes app init, exit, and entry-exit hooks no-ops. |
| `ENABLE_SLEEP_HOOKS` | `1` | `1` | `1`; controls sleep/wake callbacks around idle sleep. |
| `ENABLE_EVENTS` | `1` | `1` | `1`; `0` makes event broadcast a no-op. |
| `ENABLE_PRINTF_64` | `1` | `0` | `0`; `1` enables 64-bit and `l`/`ll` formatting. |
| `PRINTF_BUF_SIZE` | `256` | `64` | `256` host or `64` ARM; minimum `16` bytes. |
| `ENABLE_TASK_JOIN` | `1` | `1` | `1`; `0` join support returns `ENOSYS`. |
| `ENABLE_TASK_ERRNO` | `1` | `1` | `1`; `0` uses shared [`errno`](../glossary.md#errno) storage. |
| `ENABLE_CONDVAR` | `1` | `1` | `1`; `0` omits [condition-variable](../glossary.md#condition-variable) support. |
| `ENABLE_STACK_GUARD` | `0` | `0` | `0`; `1` enables stack [canary](../glossary.md#canary) checks. |
| `MAX_SPAWN_SLOTS` | `4` | `4` | `4`; minimum `0`. |
| `ENABLE_FD_ACCESS_CHECK` | `0` | `0` | `0`; `1` stores open flags and rejects mismatched access. |
| `CRC32_FAST` | `0` | `0` | `0`; `0` bit loop, `1` 64-byte nibble table, `2` 1 KiB byte table. |
| `HAS_FPU` | `0` | `1` | `0`; controls hardware [FPU](../glossary.md#fpu) context state. |
| `HAS_MPU` | `0` | `0` | `0`; `1` enables ARM [MPU](../glossary.md#mpu) [stack guard](../glossary.md#stack-guard). It is incompatible with host mode. |
| `HAS_DMA` | `0` | `0` | `0`; `1` uses `arch_accel_copy()`. |
| `HAS_DSP` | `0` | `1` | `0`; `1` uses ARMv7E-M `smlad` when target hardware is selected. |
| `HAS_CRC` | `0` | `0` | `0`; `1` uses `arch_accel_crc32()`. |
| `KERNEL_IRQ_PRIO` | `0x80` | `0x80` | `0x80u`; range `[0x10, 0xE0]` and 4-bit aligned. |

</details>

All board values and fallback values are verified in
`boards/host/config.mk`, `boards/armv7em_qemu/config.mk`, and
`kernel/include/config_defaults.h`.

### Header isolation

The compiler includes different headers for each source layer:

| Source layer | Include flags |
|---|---|
| Host HAL | generated `config.h` and system headers |
| Kernel | generated `config.h` plus `kernel/include/` |
| OS, init, drivers, libraries, apps | generated `config.h`, `kernel/include/`, and `usr/include/` |

This is verified in `Makefile:42-44` and `Makefile:124-132`.

### App discovery

The build lists app directories, excluding `template` unless
`WITH_TEMPLATE=1`. `APPS` replaces that selection.
An app builds only when it has `Makefile`, `build.sh`, or `build.py`,
checked in that order. A directory without a compile script is skipped.

<details>
<summary>Environment passed to app scripts</summary>

| Name | Verified value |
|---|---|
| Tool variables | `TARGET_CC`, `TARGET_CXX`, `TARGET_AS`, `TARGET_AR`, `TARGET_NM`, `TARGET_OBJCOPY`, `TARGET_SIZE` |
| Flag variables | `TARGET_CFLAGS`, `TARGET_CXXFLAGS`, `TARGET_ASFLAGS`, `SDK_FLAGS` |
| Output variables | `APP_OUT`, `APP_ARCHIVE`, `APP_NAME`, `STANDALONE=0` |

</details>

External app archives are renamed through `objcopy` when they expose a global
`main` symbol. This prevents multiple apps colliding on the `main` symbol.
The rule is verified in `Makefile:173-196`.

### SDK commands

`make sync-sdk` is supported only for the host target. It replaces
`apps/template/sdk/include/` with headers from `kernel/include/`,
`usr/include/`, and generated `config.h`.
`make check-sdk` rejects stale, missing, or mismatched headers.
These rules are verified in `Makefile:253-270`.

### Analysis targets

`make stack-usage` compiles C and C++ sources with `-fstack-usage` and
`-fcallgraph-info=su`, then calls `tools/stack_usage.py`. `tools/` was not
within the sources permitted for this unit, so the report format and analysis
algorithm are **Needs verification**.

**Previous:** [Chapter 2: Architecture & Boot Flow](../internals/Architecture.md) |
**Next:** [Chapter 4: Application Development](../guide/App-Development.md)
