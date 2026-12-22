# Getting started

KokoOS builds for a Linux host target (`TARGET=host`) and a Cortex-M4 QEMU
target (`TARGET=armv7em_qemu`).

## Prerequisites

| Target | Required tools |
|---|---|
| Host | GNU Make, GCC (or Clang + `ld.lld`), `ld`, `ar`, `size` |
| ARMv7E-M | GNU Make and `arm-none-eabi-gcc`, `ld`, `ar`, `objcopy`, `size` (optional Clang + `ld.lld` for `-Oz` / `--icf=all`) |
| QEMU | `qemu-system-arm` for `make qemu` and `make test-qemu` |
| Documentation | Python 3 for `tools/check_docs.py` / `web/build.py`; Doxygen + Graphviz `dot` for `make docs` |

The core kernel and firmware build requires only POSIX shell, GNU Make, and a C
compiler (no Python).

## Obtain the source

```sh
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS
```

## Build and test on host

Run the standalone kernel tests (core-only and full modules) plus firmware C/C++
example integration tests:

```sh
make test
```

Build minimal bare firmware (empty optional selections = zero optional modules,
drivers, filesystems, or libc):

```sh
make firmware
make size
```

Build and run the example application (dependencies resolve automatically from `apps/example/app.mk`):

```sh
make run APPS=example
```

Export and validate the Source SDK (`SDK_DIR ?= ~/.cache/os-sdk`):

```sh
make sdk
make check-sdk
```

List available and selected components or apps:

```sh
make components-list
make apps-list
```

## Build for ARMv7E-M

```sh
make firmware TARGET=armv7em_qemu \
  APPS=example \
  KERNEL_MODULES="sync dyn_task join" \
  OS_SERVICES="hooks app_spawn" \
  DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
make qemu TARGET=armv7em_qemu
```

## Override configuration

Override `BUILD=debug|release` or `CONFIG_KEYS` defaults from `kernel/module.mk`,
`os/module.mk`, and `boards/*/board.mk` on the Make command line:

```sh
make test BUILD=release
```

Generated configuration headers are written to
`build/<target>/<toolchain>/<build>/config_include/config.h`.

**Previous:** [Documentation home](../README.md) |
**Next:** [Architecture and boot flow](../design/Architecture.md)
