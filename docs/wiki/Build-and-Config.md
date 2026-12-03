# Chapter 3: Build System & Configuration

KokoOS uses a single root `Makefile` with **zero mandatory Python**. Building requires only GNU Make, `gcc`, and `binutils` (`ar`, `objcopy`, `ld`). Host Python is invoked only if a board provides `boards/<target>/prepare.py` or an app uses `build.py`.

---

## 1. Make Targets & Variables

### Targets

| Target                 | Action                                                                                                                                                                                                    |
| ---------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `make` (or `make all`) | Generates `config.h` and `compile_commands.json`, compiles `libkernel.a`, `libos.a`, `init/main.c`, and discovered apps, and links `OUT_BIN` (`build/host/os` or `build/armv7em_qemu/os.elf` + `os.bin`). |
| `make test`            | Builds `libkernel.a` standalone and compiles + runs `kernel/tests/test_kernel.c` (`build/host/test_kernel`).                                                                                              |
| `make run`             | Runs `all` and executes `./build/host/os`. Errors if `CPU_ARCH != host`.                                                                                                                                  |
| `make sync-sdk`        | Copies `kernel/include/`, `usr/include/`, and `build/<target>/config_include/config.h` into `apps/template/sdk/include/`.                                                                                 |
| `make clean`           | Removes `build/` and `compile_commands.json`.                                                                                                                                                             |

### Top-Level Variables

| Variable        | Default   | Purpose                                                                                            |
| --------------- | --------- | -------------------------------------------------------------------------------------------------- |
| `TARGET`        | `host`    | Board directory under `boards/<TARGET>/`.                                                          |
| `ARCH`          | _(unset)_ | Shorthand: `ARCH=arm` sets `TARGET := armv7em_qemu`.                                               |
| `WITH_TEMPLATE` | `0`       | Set `WITH_TEMPLATE=1` to include `apps/template/` in the build.                                    |
| `APPS`          | _(unset)_ | Explicitly select app names (e.g., `APPS=myapp` or `APPS="app1 app2"`). Overrides `WITH_TEMPLATE`. |

---

## 2. How `config.h` Generation Works

Every board defines `?=` defaults in `boards/<target>/config.mk`. Because they use `?=`, any key can be overridden on the `make` command line:

```sh
make run WITH_TEMPLATE=1 MAX_TASKS=16 ENABLE_SLEEP_HOOKS=0
```

`Makefile` writes all 16 `CONFIG_KEYS` into `build/<target>/config_include/config.h` using GNU Make's built-in `$(file ...)` and compares against the existing file (`cmp -s`) so unchanged headers do not trigger unnecessary rebuilds.

If `config.h` is ever omitted (e.g., standalone kernel compilation), `kernel/include/config_defaults.h` provides safe fallbacks and enforces compile-time invariants via `_Static_assert`.

---

## 3. Complete `CONFIG_KEYS` Specification

| Key                      | `host` Default | `armv7em_qemu` Default | `config_defaults.h` | Meaning & Constraints                                                                                                     |
| ------------------------ | -------------- | ---------------------- | ------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `TARGET_HOST`            | `1`            | `0`                    | `0`                 | Enables Linux host HAL paths (`sys_open` vs. POSIX aliases, `tty_host.c`).                                                |
| `TARGET_ARMV7EM`         | `0`            | `1`                    | `0`                 | Enables ARMv7E-M inline DSP/hardware paths.                                                                               |
| `TICK_HZ`                | `1000`         | `1000`                 | `1000`              | OS tick frequency in Hz. **Invariant:** `TICK_HZ >= 1`.                                                                   |
| `MAX_TASKS`              | `32`           | `16`                   | `16`                | Static `tasks[]` and `boot_launch_args[]` capacity (slot `0` is idle). **Invariant:** `MAX_TASKS >= 2`.                   |
| `MAX_PRIORITIES`         | `32`           | `32`                   | `32`                | Priority levels (`0` = highest, `MAX_PRIORITIES - 1` = idle). **Invariant:** `2 <= MAX_PRIORITIES <= 32` (32-bit bitmap). |
| `MAX_FILES`              | `16`           | `16`                   | `16`                | Static `fd_table[]` size (`0..2` reserved for `/dev/tty0`).                                                               |
| `DEFAULT_STACK_SIZE`     | `65536`        | `2048`                 | `2048`              | Default thread stack size in bytes. **Invariant:** `DEFAULT_STACK_SIZE >= 512`.                                           |
| `SCHED_ROUND_ROBIN`      | `1`            | `1`                    | `1`                 | `1` rotates equal-priority tasks on tick/yield; `0` disables round-robin rotation.                                        |
| `MUTEX_PRIORITY_INHERIT` | `1`            | `1`                    | `1`                 | `1` boosts mutex owner priority to prevent priority inversion.                                                            |
| `ENABLE_APP_HOOKS`       | `1`            | `1`                    | `1`                 | `1` compiles `on_init` / `on_stop` fields and dispatch; `0` omits them.                                                   |
| `ENABLE_SLEEP_HOOKS`     | `1`            | `1`                    | `1`                 | `1` compiles `on_sleep` / `on_wake` hooks and idle sleep notifications.                                                   |
| `ENABLE_EVENTS`          | `1`            | `1`                    | `1`                 | `1` compiles `on_event` and `app_broadcast_event()`; `0` makes `app_broadcast_event()` a no-op inline.                    |
| `HAS_FPU`                | `0`            | `1`                    | `0`                 | Enables FPU context save/restore on targets with hardware FPU.                                                            |
| `HAS_DMA`                | `0`            | `0`                    | `0`                 | `1` routes `accel_copy()` to `arch_accel_copy()`; `0` uses `__builtin_memcpy`.                                            |
| `HAS_DSP`                | `0`            | `1`                    | `0`                 | `1` routes `accel_dot_i16()` to ARM `smlad` (when `TARGET_ARMV7EM=1`).                                                    |
| `HAS_CRC`                | `0`            | `0`                    | `0`                 | `1` routes `accel_crc32()` to `arch_accel_crc32()`; `0` uses inline software CRC-32.                                      |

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
| `TARGET_CC`, `TARGET_CXX`, `TARGET_AS`, `TARGET_AR`, `TARGET_OBJCOPY` | Target toolchain binaries                                                             |
| `TARGET_CFLAGS`, `TARGET_CXXFLAGS`, `TARGET_ASFLAGS`                  | Target compiler/assembler flags                                                       |
| `SDK_FLAGS`                                                           | `-I<root>/build/<target>/config_include -I<root>/kernel/include -I<root>/usr/include` |
| `APP_OUT`                                                             | Absolute path to `build/<target>/apps/<name>`                                         |
| `APP_ARCHIVE`                                                         | Absolute path to `build/<target>/apps/<name>/libapp_<name>.a`                         |
| `APP_NAME`                                                            | `<name>`                                                                              |
| `STANDALONE`                                                          | `0` (tells the app script it is building inside the OS)                               |

### Symbol Collision Prevention (`main`)

Every app can define a standard `int main(int argc, char **argv)`. After the app script produces `libapp_<name>.a`, `Makefile` checks `nm --defined-only`: if the archive exports `T main`, `Makefile` runs:

```sh
objcopy --redefine-sym main=app_<name>_main libapp_<name>.a
```

This keeps `APP_DEFINE(...)` functional across multiple linked apps without `multiple definition of 'main'` linker errors.

---

**Previous:** [Chapter 2: Architecture & Boot Flow](./Architecture.md) | **Next:** [Chapter 4: Application Development](./App-Development.md)
