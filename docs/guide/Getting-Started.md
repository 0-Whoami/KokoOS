# Chapter 1: Getting Started

This chapter takes you from a fresh clone to running the kernel test suite, booting KokoOS on your Linux host, overriding compile-time configuration, creating your first application, and cross-compiling for ARMv7E-M.

---

## 1. Prerequisites

| Target | Required Tools | Optional Tools |
|--------|---------------|----------------|
| **Linux Host (`TARGET=host`)** | `make` (GNU Make), `gcc`, `binutils` (`ar`, `objcopy`, `ld`) | `g++` (for C++ apps), `python3` (for `stack-usage`, `web`, or apps using `build.py`) |
| **ARMv7E-M (`ARCH=arm`)** | `make`, `arm-none-eabi-gcc`, `arm-none-eabi-ar`, `arm-none-eabi-objcopy` | `arm-none-eabi-g++` (for C++ apps) |

> [!NOTE]
> KokoOS has **no mandatory Python dependency**. The core build, `config.h` generation, and `compile_commands.json` generation run purely in GNU Make.

---

## 2. Clone the Repository

`kernel/` is an independent Git submodule (`KokoOS_kernel`). Clone with `--recursive` so the kernel sources are checked out alongside the OS:

```sh
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS
```

If you already cloned without `--recursive`, initialize the submodule:

```sh
git submodule update --init --recursive
```

---

## 3. Run Standalone Kernel Tests

Before booting the full OS, verify the kernel (`kernel/`) in isolation. The kernel has zero dependencies on `fs/`, `drivers/`, `init/`, or `apps/`:

```sh
make test
```

**What happens under the hood:**
1. `Makefile` generates `build/host/config_include/config.h` from `boards/host/config.mk`.
2. It compiles `kernel/arch/host/arch.c`, `kernel/src/sched.c`, and `kernel/src/pthread.c` into `build/host/libkernel.a`.
3. It compiles `kernel/tests/test_kernel.c`, links `build/host/test_kernel`, and runs it.

**Expected output:**

```text
  TEST build/host/test_kernel
ALL KERNEL TESTS PASSED
```

---

## 4. Boot KokoOS on Linux Host

Now build and run the OS image (`libkernel.a` + `libos.a` + `init/main.c` + apps).

By default, `Makefile` excludes `apps/template/` so you don't accidentally ship sample code in a real firmware image. Build your own app with `APPS=<name>` (or build the base OS with `make run`):

```sh
make run APPS=myapp
```

And inspect static `.text` / `.data` / `.bss` sizes at any time with:

```sh
make size
```

> [!NOTE]
> `APP_DEFINE(...)` and `ENTRY_DEFINE(...)` use positional arguments and emit per-entry static TCBs/stacks into `.bss.app_tcbs` and `.bss.app_stacks`, while lifecycle hooks (`APP_ON_INIT`, `APP_ON_EXIT`, `ENTRY_ON_EXIT`, `APP_ON_EVENT`, `APP_ON_SLEEP`, `APP_ON_WAKE`) live in separate `.app_*` sections.

---

## 5. Override Compile-Time Configuration

Every key in `boards/host/config.mk` can be overridden on the `make` command line without editing any file:

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 SCHED_ROUND_ROBIN=0 ENABLE_SLEEP_HOOKS=0
```

> [!NOTE]
> `APP_ON_INIT()`, `APP_ON_EXIT()`, `ENTRY_ON_EXIT()`, `APP_ON_EVENT()`, `APP_ON_SLEEP()`, and `APP_ON_WAKE()` compile to uncalled `static inline` sinks (`APP_HOOK_NOOP_*`) when `ENABLE_APP_HOOKS=0`, `ENABLE_EVENTS=0`, or `ENABLE_SLEEP_HOOKS=0`—no `#if` guards are needed around either the hook functions or macro invocations, and unused hook functions are stripped cleanly by the compiler.

---

## 6. Create Your First App

### Option A: In-Tree App (Linked into the OS Image)

1. Create an app directory (e.g. `apps/myapp/` with a `Makefile` modeled on `apps/template/Makefile`):
   ```sh
   mkdir -p apps/myapp/src
   cp apps/template/Makefile apps/myapp/Makefile
   ```
2. Write `apps/myapp/src/main.c` using `APP_DEFINE(name_str, fn, roles_val, prio_val, stack_bytes)`:
   ```c
   #include <stdio.h>
   #include <sys/app.h>

   static int myapp_main(int argc, char **argv)
   {
       (void)argc;
       (void)argv;
       printf("Hello from myapp!\n");
       return 0;
   }

   APP_DEFINE("myapp", myapp_main, APP_ROLE_ONESHOT, 8, DEFAULT_STACK_SIZE);
   ```
3. Build and run only your app:
   ```sh
   make run APPS=myapp
   ```
   (When you run `make run` without `APPS=...`, `Makefile` automatically builds every directory in `apps/` that contains a `Makefile`, `build.sh`, or `build.py`, excluding `template/` unless `WITH_TEMPLATE=1`.)

### Option B: Standalone App (Out-of-Tree Repository)

You can develop an app in its own Git repository without keeping the full OS tree around:

1. From the KokoOS root, refresh `apps/template/sdk/include/` with the current kernel, OS, and `config.h` headers:
   ```sh
   make sync-sdk
   ```
2. Copy `apps/template/` to a location outside KokoOS.
3. Inside that standalone directory, `STANDALONE` defaults to `1`, which compiles `sdk/standalone.c` (with optional `sdk/standalone.ld` for linker-section discovery) alongside your `src/` files:
   ```sh
   make run
   ```

---

## 7. Cross-Compile for ARMv7E-M

To cross-compile for the `armv7em_qemu` board (Cortex-M4F, hard-float):

```sh
make ARCH=arm
```

This produces:
- `build/armv7em_qemu/os.elf` — ELF image with debug symbols
- `build/armv7em_qemu/os.bin` — Raw flash binary via `arm-none-eabi-objcopy -O binary`

---

## Troubleshooting

- **`kernel/src/sched.c: No such file or directory`**: The `kernel/` submodule is not initialized. Run `git submodule update --init --recursive`.
- **`make run` fails with `"make run is only supported on host target"`**: `make run` executes the native Linux binary (`build/host/os`). For ARM, use `make ARCH=arm` and flash or run `build/armv7em_qemu/os.elf` in your emulator/debugger.
- **`SKIP apps/<name> (no compile script)`**: The directory `apps/<name>/` has no `Makefile`, `build.sh`, or `build.py` (for example, `apps/wisp/`). Add a `Makefile` or filter with `APPS=<your_app>`.

---

**Next Chapter:** [Chapter 2: Architecture & Boot Flow](../internals/Architecture.md)
