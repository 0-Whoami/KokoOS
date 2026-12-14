# Getting started

KokoOS can run as a Linux process or as a bare-metal ARMv7E-M image. The host
target is the fastest way to learn the system because it uses the same
scheduler, application registration, and OS APIs without requiring a
cross-compiler or emulator.

The host build is not a separate implementation of KokoOS. It selects the host
architecture backend and host device implementation while using the same
kernel, OS, and application code.

## Prerequisites

| Target | Required tools |
|---|---|
| Host | GNU Make, GCC, ar, linker, objcopy |
| ARMv7E-M | GNU Make and `arm-none-eabi-gcc`, `ar`, `objcopy`, `size`, and `nm` |
| QEMU | `qemu-system-arm` for `make qemu` |
| Documentation | Python 3 for the website builder; Doxygen for API HTML |

The core build does not require Python. The ARM board also requires the
`boards/armv7em_qemu/memory.ld` linker script and a compatible Cortex-M4
toolchain.

## Obtain the source

Clone with submodules:

```sh
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS
```

If the repository already exists:

```sh
git submodule update --init --recursive
```

The `kernel/` directory is a separate Git repository recorded as a
[submodule](../glossary.md#submodule). The root build consumes the checked-out
kernel source directly.

## Build and run the host target

The default target is `host`. Run the kernel tests:

```sh
make test
```

The test target compiles the kernel and host architecture backend, then runs
`build/host/test_kernel`. It is host-only.

Build and run the operating system:

```sh
make run
```

The executable is `build/host/os`. The default build includes the kernel,
OS library, init code, and discovered applications except `apps/template`.

The host process does not create an isolated process for each KokoOS task.
Tasks are cooperative fibers backed by `ucontext_t`. They share one address
space and are scheduled by the KokoOS kernel.

## Select applications

Application directories are discovered under `apps/`. An app is included only
if it contains `Makefile`, `build.sh`, or `build.py`.

Include the template:

```sh
make run WITH_TEMPLATE=1
```

Select one or more app directories explicitly:

```sh
make run APPS=myapp
```

`APPS` replaces automatic discovery. `WITH_TEMPLATE=1` includes every app
directory, including the template.

The root build links app archives with `--whole-archive`. This preserves
linker sections containing app descriptors and hooks. The app's global
`main` symbol is renamed to avoid collisions.

## Create an application

Create an app from the template:

```sh
make new-app NAME=myapp
make run APPS=myapp
```

The command creates:

- `apps/myapp/Makefile`;
- `apps/myapp/src/main.c`.

The generated entry uses `APP_DEFINE()` and a static stack. A minimal entry
has this shape:

```c
static int myapp_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

APP_DEFINE("myapp", myapp_main,
           APP_ROLE_ONESHOT | APP_ROLE_APP,
           8, DEFAULT_STACK_SIZE);
```

The macro emits a TCB, stack, and descriptor into linker sections. The entry
does not need a global `main` symbol.

## Build the standalone template

The template supports a host-only standalone mode:

```sh
make -C apps/template run
make -C apps/template test
```

The standalone runtime uses host `ucontext_t`, host allocation, and host
system calls to execute the registered app. It is a compatibility runtime,
not the KokoOS kernel.

To copy the template and current SDK headers:

```sh
make sync-sdk
cp -r apps/template ../myapp
cd ../myapp
make run
```

`make sync-sdk` requires the host target and writes headers plus generated
`config.h` into `apps/template/sdk/include/`.

## Override configuration

Pass configuration values on the command line:

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 SCHED_ROUND_ROBIN=0
```

The values are written to:

```text
build/host/config_include/config.h
```

The command-line value does not modify a board configuration file. It applies
to the selected build directory and is used by conditional compilation.

Use configuration overrides only when the selected value satisfies the
constraints in `kernel/include/config_defaults.h`.

## Cross-build for ARMv7E-M

Build the QEMU target:

```sh
make ARCH=arm
```

This selects `TARGET=armv7em_qemu` and creates:

- `build/armv7em_qemu/os.elf`;
- `build/armv7em_qemu/os.bin`.

Run the image in QEMU:

```sh
make qemu
```

The ARM target uses `boards/armv7em_qemu/memory.ld` and the Cortex-M4
toolchain. `make run` and `make test` remain host-only and fail for ARM.

## Inspect the result

Useful build targets are:

| Target | Output |
|---|---|
| `make size` | Section sizes for libraries, init, and linked image |
| `make stack-usage` | Static stack and call-chain report |
| `make check-sdk` | SDK header parity check |
| `make docs` | Doxygen HTML |
| `make bench` | Host kernel and OS benchmarks |

The build outputs are under `build/<target>/`. The root Makefile creates
`compile_commands.json` for the selected configuration.

## Troubleshooting

- **Empty `kernel/` directory:** initialize submodules.
- **Host-only target rejected:** check `TARGET` or `ARCH`; `make run` and
  `make test` require `CPU_ARCH=host`.
- **Application skipped:** add `Makefile`, `build.sh`, or `build.py`.
- **Multiple `main` symbols:** use `APP_DEFINE()` and let the build rename the
  app's global symbol.
- **Stale SDK headers:** run `make sync-sdk`, then `make check-sdk`.
- **Missing ARM tools:** install the `arm-none-eabi-*` toolchain or use the
  host target.
- **Configuration rejected:** inspect `_Static_assert` messages and the
  constraints in `config_defaults.h`.

**Next:** [Architecture and boot flow](../internals/Architecture.md)
