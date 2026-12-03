# Chapter 1: Getting Started

This chapter takes you from a fresh clone to running the kernel test suite, booting KokoOS on your Linux host, overriding compile-time configuration, creating your first application, and cross-compiling for ARMv7E-M.

---

## 1. Prerequisites

| Target | Required Tools | Optional Tools |
|--------|---------------|----------------|
| **Linux Host (`TARGET=host`)** | `make` (GNU Make), `gcc`, `binutils` (`ar`, `objcopy`, `ld`) | `g++` (for C++ apps), `python3` (only if a board/app uses `prepare.py` / `build.py`) |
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

Now build and run the full OS image (`libkernel.a` + `libos.a` + `init/main.c` + apps).

By default, `Makefile` excludes `apps/template/` so you don't accidentally ship sample code in a real firmware image. Pass `WITH_TEMPLATE=1` to include it:

```sh
make run WITH_TEMPLATE=1
```

**Expected output:**

```text
  APP  template
  SKIP apps/wisp (no compile script)
  LD  build/host/os
[template] on_init hook
[template] main() via write(STDOUT_FILENO)
[template] discovered 3 app entry point(s)
[template-worker] daemon tick
[template-cmd] invoked argc=2 arg0=template-cmd
[template] service event=1 data=hello-service
[template] on_stop hook
[template] on_sleep hook
[template] on_wake hook
[template-worker] done
```

Look closely at that output—it shows the entire OS lifecycle in action:
1. `on_init hook` ran *before* any app thread started.
2. `template`'s `main()` (`APP_ROLE_ONESHOT`) wrote to `STDOUT_FILENO` (fd `1`, bound to `/dev/tty0`), listed all 3 registered `.apps` entries, spawned `template-cmd` (`APP_ROLE_COMMAND`), broadcast event `1` to `APP_ROLE_SERVICE` entries, and exited (`on_stop hook`).
3. `template-worker` (`APP_ROLE_DAEMON`) ran concurrently, called `usleep(5000u)`, triggering `on_sleep` / `on_wake` hooks around idle sleep, and finished.
4. On `TARGET_HOST`, once all user tasks exit, the scheduler returns to `main()` and exits cleanly.

---

## 5. Override Compile-Time Configuration

Every key in `boards/host/config.mk` can be overridden on the `make` command line without editing any file:

```sh
make run WITH_TEMPLATE=1 MAX_TASKS=16 SCHED_ROUND_ROBIN=0
```

> [!NOTE]
> Setting `ENABLE_SLEEP_HOOKS=0`, `ENABLE_APP_HOOKS=0`, or `ENABLE_EVENTS=0` removes the corresponding hook fields from `app_entry_t` at compile time. Any app (such as `apps/template/src/main.c`) that initializes `.on_sleep` or `.on_wake` must guard those fields with `#if ENABLE_SLEEP_HOOKS` if you intend to build it with `ENABLE_SLEEP_HOOKS=0`.

---

## 6. Create Your First App

### Option A: In-Tree App (Linked into the OS Image)

1. Copy the reference template:
   ```sh
   cp -r apps/template apps/myapp
   ```
2. Edit `apps/myapp/src/main.c`. Update `.app` and `.name` in `APP_DEFINE(...)`:
   ```c
   #include <stdio.h>
   #include <sys/app.h>

   int main(int argc, char **argv)
   {
       (void)argc;
       (void)argv;
       printf("Hello from myapp!\n");
       return 0;
   }

   APP_DEFINE(
       .app        = "myapp",
       .name       = "myapp",
       .roles      = APP_ROLE_ONESHOT,
       .priority   = 8,
       .stack_size = DEFAULT_STACK_SIZE
   );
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
3. Inside that standalone directory, `STANDALONE` defaults to `1`, which compiles `sdk/standalone.c` alongside your `src/` files:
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

**Next Chapter:** [Chapter 2: Architecture & Boot Flow](./Architecture.md)
