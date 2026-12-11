# Chapter 3: Build System & Configuration

KokoOS uses a portable root `Makefile` with **zero mandatory Python** and **zero `find`/`grep`/`sh -c` dependencies**. Source discovery uses pure GNU Make (`rwildcard`), and host commands adapt across Linux, macOS, WSL/MSYS2/Git-Bash, and native Windows `cmd.exe`. Shared cross-toolchain selection lives in `boards/common/toolchain.mk` supporting both GCC (`TOOLCHAIN=gcc`) and Clang/LLVM (`TOOLCHAIN=clang`). Host Python is invoked only for `stack-usage`, `web`, or if an app uses `build.py`.

---

## 1. Make Targets & Variables

### Targets

| Target                 | Action                                                                                                                                                                                                    |
| ---------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `make` (or `make all`) | Generates `config.h` and `compile_commands.json`, compiles `libkernel.a`, `libos.a`, `init/main.c`, and discovered apps, and links `OUT_BIN` (`build/host/os` or `build/armv7em_qemu/os.elf` + `os.bin`). |
| `make test`            | Builds `libkernel.a` standalone and compiles + runs `kernel/tests/test_kernel.c` (`build/host/test_kernel`). Errors if `CPU_ARCH != host`.                                                                            |
| `make bench`           | Builds and runs standalone kernel (`kernel/tests/bench_kernel.c`) and OS/libc/IPC (`tools/bench_os.c`) microbenchmarks on host (`CPU_ARCH == host`).                                                      |
| `make run`             | Runs `all` and executes `./build/host/os`. Errors if `CPU_ARCH != host`.                                                                                                                                  |
| `make qemu`            | Runs `all` and boots `build/<target>/os.elf` in `qemu-system-arm` (`mps2-an385`, `cortex-m4`, semihosting enabled). Errors if `CPU_ARCH == host`.                                                         |
| `make qemu-debug`      | Runs `all` and launches `qemu-system-arm` halted at reset with a GDB server on `tcp::1234` (`-S -gdb tcp::1234`). Errors if `CPU_ARCH == host`.                                                           |
| `make sync-sdk`        | Copies `kernel/include/`, `usr/include/`, and `build/host/config_include/config.h` into `apps/template/sdk/include/`. Errors if `CPU_ARCH != host`.                                                       |
| `make check-sdk`       | Verifies that `apps/template/sdk/include/` matches `kernel/include/` and `usr/include/` (excluding `config.h`) with no stale headers.                                                                     |
| `make new-app NAME=<app>` | Scaffolds `apps/<app>/` with `apps/template/Makefile` and a minimal `src/main.c` using `APP_DEFINE`. Errors if `NAME` is unset or `apps/<app>/` already exists.                                         |
| `make size`            | Builds `libkernel.a`, `libos.a`, and `init/main.o`, prints per-object section sizes via `$(SIZE)`, and also runs `$(SIZE) $(OUT_BIN)` if linked.                                                          |
| `make stack-usage`     | Compiles C and C++ sources (OS and all `BUILD_APPS`) with `-fstack-usage -fcallgraph-info=su` into `build/<target>/stack_usage/` and runs `tools/stack_usage.py` to estimate call-chain stack bounds and warn on indirect/dynamic/external/cyclic paths. |
| `make docs`            | Runs `doxygen Doxyfile` to generate HTML API & internal documentation under `build/docs/html/index.html`.                                                                                                |
| `make web`             | Runs `python3 web/build.py --repo-root . --out web/dist` to compile the landing site, Markdown docs, search index, and Doxygen bundle into `web/dist/`.                                                 |
| `make clean`           | Removes `build/` and `compile_commands.json`.                                                                                                                                                             |

### Top-Level Variables

| Variable        | Default   | Purpose                                                                                            |
| --------------- | --------- | -------------------------------------------------------------------------------------------------- |
| `TARGET`        | `host`    | Board directory under `boards/<TARGET>/`.                                                          |
| `ARCH`          | _(unset)_ | Shorthand: `ARCH=arm` sets `TARGET := armv7em_qemu`.                                               |
| `TOOLCHAIN`     | `gcc`     | Selects `gcc` (`$(CROSS_COMPILE)gcc/...`) or `clang` (`clang --target=$(LLVM_TRIPLE)` / `llvm-*`). |
| `CROSS_COMPILE` | _(board)_ | Cross-compiler prefix (e.g., `arm-none-eabi-`, `riscv64-unknown-elf-`).                           |
| `LLVM_TRIPLE`   | _(board)_ | Target triple passed to `clang` when `TOOLCHAIN=clang` (e.g., `armv7em-none-eabihf`).              |
| `WITH_TEMPLATE` | `0`       | Set `WITH_TEMPLATE=1` to include `apps/template/` in the build.                                    |
| `APPS`          | _(unset)_ | Explicitly select app names (e.g., `APPS=myapp` or `APPS="app1 app2"`). Overrides `WITH_TEMPLATE`. |
| `OPT_LEVEL`     | `-O2` (`host`) / `-Os` (ARM) | Optimization flag passed to `CFLAGS`/`CXXFLAGS`/`HAL_CFLAGS` (`-Os`, `-O2`, `-O3`).   |
| `ENABLE_LTO`    | `0`       | Set `ENABLE_LTO=1` to enable `-flto` across kernel/OS/init (`gcc-ar`/`gcc-nm` for GCC).            |

---

## 2. How `config.h` Generation Works

Every board defines `?=` defaults in `boards/<target>/config.mk`. Because they use `?=`, any key can be overridden on the `make` command line:

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 ENABLE_SLEEP_HOOKS=0
```

`Makefile` writes all 30 `CONFIG_KEYS` into `build/<target>/config_include/config.h` using GNU Make's built-in `$(file ...)` and compares against the existing file (`cmp -s`) so unchanged headers do not trigger unnecessary rebuilds.

If `config.h` is ever omitted (e.g., standalone kernel compilation), `kernel/include/config_defaults.h` provides safe fallbacks and enforces compile-time invariants via `_Static_assert`.

---

## 3. Complete `CONFIG_KEYS` Specification

| Key                      | `host` Default | `armv7em_qemu` Default | `config_defaults.h`       | Meaning & Constraints                                                                                                     |
| ------------------------ | -------------- | ---------------------- | ------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `TARGET_HOST`            | `1`            | `0`                    | `0`                       | Enables Linux host HAL paths (`sys_open` vs. POSIX aliases, `tty_host.c`).                                                |
| `TARGET_ARMV7EM`         | `0`            | `1`                    | `0`                       | Enables ARMv7E-M inline DSP/hardware paths.                                                                               |
| `TICK_HZ`                | `1000`         | `1000`                 | `1000`                    | OS tick frequency in Hz. **Invariant:** `TICK_HZ >= 1`.                                                                   |
| `MAX_TASKS`              | `32`           | `16`                   | `16`                      | `task_slots[MAX_TASKS]` capacity (slot `0` is idle). **Invariant:** `2 <= MAX_TASKS <= 254` (`0xFF` is `TASK_NONE`).       |
| `MAX_DYNAMIC_TASKS`      | `8`            | `4`                    | `8`                       | `dyn_tasks[]` and `default_stacks[][]` pool size; `0` emits `0` B `.bss`. **Invariant:** `0 <= MAX_DYNAMIC_TASKS < MAX_TASKS`. |
| `MAX_PRIORITIES`         | `32`           | `32`                   | `32`                      | Priority levels (`0` = highest, `MAX_PRIORITIES - 1` = idle). **Invariant:** `2 <= MAX_PRIORITIES <= 32` (32-bit bitmap). |
| `MAX_FILES`              | `16`           | `16`                   | `16`                      | Static `fd_table[]` size (`0..2` bound to `tty0`); `0` enables zero-RAM stdio-only mode. **Invariant:** `MAX_FILES >= 0`.  |
| `DEFAULT_STACK_SIZE`     | `65536`        | `2048`                 | `2048`                    | Default dynamic thread stack size in bytes. **Invariant:** `DEFAULT_STACK_SIZE >= 512`.                                   |
| `IDLE_STACK_SIZE`        | `8192`         | `512`                  | `8192` (`HOST`) / `512`   | Dedicated idle task stack size in bytes. **Invariant:** `IDLE_STACK_SIZE >= 256`.                                         |
| `SCHED_ROUND_ROBIN`      | `1`            | `1`                    | `1`                       | `1` rotates equal-priority tasks on tick/yield; `0` disables round-robin rotation.                                        |
| `SCHED_RR_TICKS`         | `1`            | `1`                    | `1`                       | Number of ticks per equal-priority round-robin slice (`1` rotates every tick). **Invariant:** `SCHED_RR_TICKS >= 1`.      |
| `MUTEX_PRIORITY_INHERIT` | `1`            | `1`                    | `1`                       | `1` boosts mutex owner priority to prevent priority inversion; `0` omits `base_priority` from `task_t`.                   |
| `ENABLE_APP_HOOKS`       | `1`            | `1`                    | `1`                       | `1` enables `.app_init` / `.app_exit` dispatch; `0` compiles `APP_ON_INIT`/`APP_ON_EXIT`/`ENTRY_ON_EXIT` to no-ops. |
| `ENABLE_SLEEP_HOOKS`     | `1`            | `1`                    | `1`                       | `1` enables `.app_sleep` / `.app_wake` dispatch around `arch_idle_sleep()`; `0` compiles `APP_ON_SLEEP`/`APP_ON_WAKE` to no-ops. |
| `ENABLE_EVENTS`          | `1`            | `1`                    | `1`                       | `1` enables `.app_event` dispatch and `app_broadcast_event()`; `0` makes `app_broadcast_event()` a no-op inline.          |
| `ENABLE_PRINTF_64`       | `1`            | `0`                    | `0`                       | `1` enables 64-bit integer formatting and `l`/`ll` modifiers in `os_vsnprintf()`; `0` restricts formatting to 32-bit.       |
| `PRINTF_BUF_SIZE`        | `256`          | `64`                   | `256` (`HOST`) / `64`     | Stack chunk flush buffer size in bytes for `os_printf()`. **Invariant:** `PRINTF_BUF_SIZE >= 16`.                         |
| `ENABLE_TASK_JOIN`       | `1`            | `1`                    | `1`                       | `1` enables `sched_task_join()` / `pthread_join()` and `exit_value`/`joiner`; `0` omits them and returns `ENOSYS`.        |
| `ENABLE_TASK_ERRNO`      | `1`            | `1`                    | `1`                       | `1` stores per-task `task_errno` in `task_t`; `0` omits it and routes `errno_location()` to shared `boot_errno`.          |
| `ENABLE_CONDVAR`         | `1`            | `1`                    | `1`                       | `1` compiles `pthread_cond_*`, `event_wait_group_t`, and `MSG_COND_CHANNEL_*`; `0` omits them completely.                 |
| `ENABLE_STACK_GUARD`     | `0`            | `0`                    | `0`                       | `1` adds `stack_base` to `task_t`, writes/checks `0xA5A55A5Au` stack canary, and calls `sched_on_stack_overflow()`.    |
| `MAX_SPAWN_SLOTS`        | `4`            | `4`                    | `4`                       | Concurrent `app_spawn()` argument handoff slots (`spawn_slots[]`); `0` strips `spawn_slots[]` & `spawn_entry_runner()`. **Invariant:** `MAX_SPAWN_SLOTS >= 0`. |
| `ENABLE_FD_ACCESS_CHECK` | `0`            | `0`                    | `0`                       | `1` stores open mode `flags` in `fd_table[]` and enforces `O_RDONLY`/`O_WRONLY` (`EBADF`); `0` stores `const device_t *` only (`fd_devs[]`). |
| `CRC32_FAST`             | `0`            | `0`                    | `0`                       | `1` enables a 64-byte nibble lookup table for software `accel_crc32()` when `HAS_CRC == 0`; `0` uses the compact bit loop. |
| `HAS_FPU`                | `0`            | `1`                    | `0`                       | Enables FPU context save/restore on targets with hardware FPU.                                                            |
| `HAS_MPU`                | `0`            | `0`                    | `0`                       | `1` aligns stacks to `32` B and enables ARMv7E-M `MemManage_Handler` + region-7 32-byte No-Access stack guard. **Invariant:** `!(HAS_MPU && TARGET_HOST)`. |
| `HAS_DMA`                | `0`            | `0`                    | `0`                       | `1` routes `accel_copy()` to `arch_accel_copy()`; `0` uses `__builtin_memcpy`.                                            |
| `HAS_DSP`                | `0`            | `1`                    | `0`                       | `1` routes `accel_dot_i16()` to ARM `smlad` (when `TARGET_ARMV7EM=1`).                                                    |
| `HAS_CRC`                | `0`            | `0`                    | `0`                       | `1` routes `accel_crc32()` to `arch_accel_crc32()`; `0` uses inline software CRC-32.                                      |
| `KERNEL_IRQ_PRIO`        | `0x80`         | `0x80`                 | `0x80u`                   | ARMv7E-M `BASEPRI` threshold masked by `arch_irq_lock()` / `PendSV_Handler`. **Invariant:** `0x10 <= KERNEL_IRQ_PRIO <= 0xE0` and `(KERNEL_IRQ_PRIO & 0x0F) == 0`. |

---

## 4. Header Isolation & `compile_commands.json`

`Makefile` enforces layer boundaries at the compiler `-I` level:

- **Host HAL files** (`kernel/arch/host/*.c`, `drivers/*_host.c`): compiled with `$(HAL_CFLAGS) -I$(CFG_INC_DIR)` — they see **only** `config.h` and system Linux headers.
- **Kernel files** (`kernel/src/*.c`, non-host `kernel/arch/*`): compiled with `$(CFLAGS) $(KRN_FLAGS)` (`-I$(CFG_INC_DIR) -Ikernel/include`) — they **cannot** include `usr/include/`.
- **OS & App files** (`init/`, `fs/`, `drivers/`, `lib/`, `apps/`): compiled with `$(CFLAGS) $(INC_FLAGS)` (`-I$(CFG_INC_DIR) -Ikernel/include -Iusr/include`).

`Makefile` also generates `compile_commands.json` automatically for IDE/LSP IntelliSense.

---

## 5. App Discovery & Build Contract

`Makefile` scans `apps/*/` (excluding `template` unless `WITH_TEMPLATE=1` or `APPS=...` is set) and checks for a compile script in this priority order:

1. `apps/<name>/Makefile` -> `$(MAKE) -s -C apps/<name>`
2. `apps/<name>/build.sh` -> `bash apps/<name>/build.sh`
3. `apps/<name>/build.py` -> `python3 apps/<name>/build.py`

Directories without any of these three files are skipped with `SKIP apps/<name> (no compile script)`.

### Environment Variables Passed to App Scripts

| Variable                                                              | Value                                                                                 |
| --------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| `TARGET_CC`, `TARGET_CXX`, `TARGET_AS`, `TARGET_AR`, `TARGET_NM`, `TARGET_OBJCOPY`, `TARGET_SIZE` | Target toolchain binaries |
| `TARGET_CFLAGS`, `TARGET_CXXFLAGS`, `TARGET_ASFLAGS`                  | Target compiler/assembler flags                                                       |
| `SDK_FLAGS`                                                           | `-I<root>/build/<target>/config_include -I<root>/kernel/include -I<root>/usr/include` |
| `APP_OUT`                                                             | Absolute path to `build/<target>/apps/<name>`                                         |
| `APP_ARCHIVE`                                                         | Absolute path to `build/<target>/apps/<name>/libapp_<name>.a`                         |
| `APP_NAME`                                                            | `<name>`                                                                              |
| `STANDALONE`                                                          | `0` (tells the app script it is building inside the OS)                               |

### Symbol Collision Prevention (`main`)

`APP_DEFINE(...)` registers a `static` entry function (so multi-app builds never collide on `main`). For any external app that exports a global `main` symbol, `Makefile` unconditionally runs:

```sh
$(OBJCOPY) --redefine-sym main=app_<name>_main libapp_<name>.a
```

(This is a safe no-op when `main` is not present in the archive, avoiding `nm`/`grep` dependencies across hosts.)

---

**Previous:** [Chapter 2: Architecture & Boot Flow](../internals/Architecture.md) | **Next:** [Chapter 4: Application Development](../guide/App-Development.md)
