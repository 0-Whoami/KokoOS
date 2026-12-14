# Build system and configuration

The root `Makefile` turns board settings and compile-time configuration into
kernel, OS, application, test, and analysis products. Normal builds use GNU
Make and a C/C++ toolchain; Python is used only by selected tools and the
documentation website builder.

The build has one configuration source of truth: `CONFIG_KEYS`. The Makefile
writes the selected values to `build/<target>/config_include/config.h`.
Sources include that file through the appropriate include group.

## Build model

The build proceeds in these stages:

1. Select a target and load `boards/<target>/config.mk`.
2. Resolve tools, flags, source lists, and configuration keys.
3. Generate `config.h` if its contents changed.
4. Compile host HAL, kernel, OS, init, and application sources.
5. Archive kernel and OS libraries.
6. Link the target executable with app archives in a whole-archive group.
7. Generate or run selected test, benchmark, analysis, and documentation
   outputs.

The root Makefile uses separate include groups:

| Source group | Include paths |
|---|---|
| Host HAL | generated config directory only |
| Kernel | generated config directory and `kernel/include/` |
| OS, init, drivers, libc, apps | generated config, `kernel/include/`, and `usr/include/` |

The split prevents kernel code from depending on OS or application headers.
The OS and app layers can use both kernel interfaces and public KokoOS APIs.

## Targets and variables

The target is selected by `TARGET`. The default is `host`. `ARCH=arm` maps to
`TARGET=armv7em_qemu`.

| Variable | Default | Effect |
|---|---|---|
| `TARGET` | `host` | Loads `boards/<target>/config.mk` |
| `ARCH` | unset | `ARCH=arm` selects `armv7em_qemu` |
| `TOOLCHAIN` | `gcc` | Selects GCC or Clang/LLVM tool definitions |
| `WITH_TEMPLATE` | `0` | Includes `apps/template/` when set to 1 |
| `APPS` | unset | Explicit app selection overrides `WITH_TEMPLATE` |
| `OPT_LEVEL` | `-O2` host, `-Os` ARM | Optimization flags |
| `ENABLE_LTO` | `0` | Enables link-time optimization |

The host board sets:

```text
CPU_ARCH=host
CROSS_COMPILE=
LLVM_TRIPLE=
```

The ARM board sets:

```text
CPU_ARCH=arm/armv7em
CROSS_COMPILE=arm-none-eabi-
LLVM_TRIPLE=armv7em-none-eabihf
```

The selected toolchain supplies `CC`, `CXX`, `AS`, `AR`, `NM`, `OBJCOPY`,
and `SIZE`. The ARM board also supplies Cortex-M4 CPU flags and the memory
linker script.

## Primary targets

| Target | Behavior |
|---|---|
| `make`, `make all` | Build kernel and OS archives, init, apps, output image, and compile commands |
| `make run` | Build and run the host executable; rejected for ARM |
| `make test` | Build and run kernel tests on host |
| `make bench` | Build and run kernel and OS benchmarks on host |
| `make qemu` | Build and boot the ARM image in QEMU |
| `make qemu-debug` | Start QEMU with GDB on TCP port 1234 |
| `make sync-sdk` | Replace standalone SDK headers from kernel and public headers |
| `make check-sdk` | Reject stale or mismatched SDK headers |
| `make new-app NAME=<name>` | Create an app directory from the template |
| `make size` | Report section sizes for libraries, init, and linked image |
| `make clean` | Remove build output and compile commands |

The host-only targets fail explicitly when `CPU_ARCH` is not `host`. The ARM
targets fail explicitly when the selected architecture is not ARM.

## Configuration generation

Board files use GNU Make `?=` assignments. A command-line value overrides a
board default:

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 ENABLE_SLEEP_HOOKS=0
```

The Makefile writes every `CONFIG_KEYS` entry to `config.h`. It writes a
temporary file and replaces the output only if contents changed. This avoids
unnecessary recompilation.

When `config.h` is absent, `kernel/include/config_defaults.h` supplies
fallback values. The headers also contain `_Static_assert` checks for ranges
and incompatible combinations.

The configuration is compile-time:

- `#if` branches remove unused arrays and functions;
- arrays and queues use configured sizes;
- architecture frame layout changes with FPU and MPU flags;
- no runtime configuration table is consulted.

## Configuration keys

The following keys are generated from `CONFIG_KEYS`.

| Key | Host default | ARM default | Constraint or effect |
|---|---:|---:|---|
| `TARGET_HOST` | 1 | 0 | Selects host HAL and host I/O |
| `TARGET_ARMV7EM` | 0 | 1 | Selects ARMv7E-M implementation |
| `TICK_HZ` | 1000 | 1000 | At least 1; host maximum 1,000,000,000 |
| `MAX_TASKS` | 32 | 16 | 2-254; slot 0 is idle |
| `MAX_DYNAMIC_TASKS` | 8 | 4 | 0 to `MAX_TASKS-1` |
| `MAX_PRIORITIES` | 32 | 32 | 2-32 |
| `MAX_FILES` | 16 | 16 | At least 0; zero omits the descriptor table |
| `DEFAULT_STACK_SIZE` | 65536 | 2048 | At least 512 bytes |
| `IDLE_STACK_SIZE` | 8192 | 512 | At least 256 bytes |
| `SCHED_ROUND_ROBIN` | 1 | 1 | Enables equal-priority rotation |
| `SCHED_RR_TICKS` | 1 | 1 | At least 1 |
| `MUTEX_PRIORITY_INHERIT` | 1 | 1 | Adds base-priority inheritance state |
| `ENABLE_APP_HOOKS` | 1 | 1 | Enables app init, exit, and event hooks |
| `ENABLE_SLEEP_HOOKS` | 1 | 1 | Enables pre/post idle hooks |
| `ENABLE_EVENTS` | 1 | 1 | Enables app event dispatch |
| `ENABLE_PRINTF_64` | 1 | 0 | Enables 64-bit numeric formatting |
| `PRINTF_BUF_SIZE` | 256 | 64 | At least 16 bytes |
| `ENABLE_TASK_JOIN` | 1 | 1 | Zero makes join return `ENOSYS` |
| `ENABLE_TASK_ERRNO` | 1 | 1 | Zero uses shared errno |
| `ENABLE_CONDVAR` | 1 | 1 | Zero removes condition variables |
| `ENABLE_STACK_GUARD` | 0 | 0 | Enables canary checks |
| `MAX_SPAWN_SLOTS` | 4 | 4 | At least 0 |
| `ENABLE_FD_ACCESS_CHECK` | 0 | 0 | Stores open flags and checks access |
| `CRC32_FAST` | 0 | 0 | 0 bit loop, 1 nibble table, 2 byte table |
| `HAS_FPU` | 0 | 1 | Changes ARM frame layout and FPU state |
| `HAS_MPU` | 0 | 0 | Enables ARM MPU guard; incompatible with host |
| `HAS_DMA` | 0 | 0 | Selects `arch_accel_copy()` |
| `HAS_DSP` | 0 | 1 | Selects ARM `smlad` dot product |
| `HAS_CRC` | 0 | 0 | Selects `arch_accel_crc32()` |
| `KERNEL_IRQ_PRIO` | `0x80` | `0x80` | `0x10`-`0xE0`, 16-byte aligned |

The table is a build-time contract. `config_defaults.h` contains the fallback
definitions and compile-time assertions. The board files provide the selected
defaults.

### Memory impact

The key memory effects are:

- `MAX_TASKS` sizes `task_slots[]` and, when <=32, the free-slot bitmap;
- `MAX_DYNAMIC_TASKS` sizes the dynamic TCB and default-stack arrays;
- `MAX_PRIORITIES` sizes ready queue endpoints;
- `IDLE_STACK_SIZE` sizes the idle stack;
- `DEFAULT_STACK_SIZE` sizes each pooled default stack;
- `MAX_FILES` sizes the descriptor table;
- `MAX_SPAWN_SLOTS` sizes argument handoff records;
- `ENABLE_TASK_JOIN` adds joiner and exit-value state to each TCB;
- `ENABLE_TASK_ERRNO` adds per-task errno storage;
- `MUTEX_PRIORITY_INHERIT` adds base-priority storage;
- `HAS_MPU` changes stack alignment and adds MPU setup;
- `HAS_FPU` changes task frame size;
- `CRC32_FAST` selects a 64-byte or 1 KiB read-only table.

The build does not report a complete RAM total automatically. Linker map and
size output are required to determine the final image layout.

## Application discovery

Application directories are discovered under `apps/*/`. `template` is
excluded unless `WITH_TEMPLATE=1`. `APPS` replaces discovery with an explicit
selection.

An app is built only if it contains one of:

1. `Makefile`;
2. `build.sh`;
3. `build.py`.

The Makefile checks in that order. A directory without a build script is
reported as skipped.

The root Makefile exports these variables to app build scripts:

- tool variables: `TARGET_CC`, `TARGET_CXX`, `TARGET_AS`, `TARGET_AR`,
  `TARGET_NM`, `TARGET_OBJCOPY`, `TARGET_SIZE`;
- flag variables: `TARGET_CFLAGS`, `TARGET_CXXFLAGS`, `TARGET_ASFLAGS`,
  `SDK_FLAGS`;
- output variables: `APP_OUT`, `APP_ARCHIVE`, `APP_NAME`, `STANDALONE=0`.

The app archive is linked with `--whole-archive`. This preserves linker
sections that contain app descriptors and hooks. The build also renames a
global `main` symbol to `app_<name>_main`, preventing multiple app archives
from defining the same symbol.

## SDK synchronization

`make sync-sdk` is supported only for host builds. It replaces
`apps/template/sdk/include/` with:

- `kernel/include/` headers;
- `usr/include/` headers;
- generated `config.h`.

`make check-sdk` rejects:

- extra SDK headers;
- missing SDK headers;
- mismatched header content.

The SDK is a copy, not a second source of truth. Update the real headers and
run `make sync-sdk`.

## Analysis and verification

`make stack-usage` compiles C, C++, and app sources with `-fstack-usage` and
`-fcallgraph-info=su`, then invokes `tools/stack_usage.py`.

The analyzer parses `.su` and `.ci` files and reports:

- static call-chain maximum;
- padded recommended stack;
- critical path;
- unresolved indirect calls or recursion hazards;
- ELF `.apps` stack checks when an ELF is supplied.

The host target uses glibc and `ucontext_t`; these can use more stack than
bare-metal static analysis predicts. The Makefile target does not enable
`--check` or `--strict`.

`make docs` runs Doxygen and writes `build/docs/html/index.html`. The
documentation website is generated separately by `web/build.py`.

**Previous:** [Architecture and boot flow](../internals/Architecture.md) |
**Next:** [Application development](../guide/App-Development.md)
