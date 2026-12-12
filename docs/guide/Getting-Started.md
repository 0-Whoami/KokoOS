# Chapter 1: Getting Started

KokoOS is a small real-time operating system ([RTOS](../glossary.md#rtos))
that can run on Linux or an [ARMv7E-M](../glossary.md#armv7e-m) board.
Start with the [host target](../glossary.md#host-target). It lets you test the
[kernel](../glossary.md#kernel) and run a full OS image before you need
cross-compiling tools.

## Mental Model

A build turns source files into libraries and one executable. The
[compile-time](../glossary.md#compile-time) settings come from a board
file. The host board is Linux. The ARM board is `armv7em_qemu`.

The root `Makefile` creates `build/host/` or `build/armv7em_qemu/`.
It links the kernel, OS, `init/main.c`, and selected
[applications](../glossary.md#app).

## Prerequisites

Install these tools before building.

| Target | Required tools |
|---|---|
| Linux host, `TARGET=host` | GNU Make, `gcc`, `ar`, `ld`, and `objcopy` |
| [ARMv7E-M](../glossary.md#armv7e-m), `ARCH=arm` | GNU Make and the `arm-none-eabi-*` GCC tools |

The ARM target needs `arm-none-eabi-gcc`, `arm-none-eabi-ar`,
`arm-none-eabi-objcopy`, and the ARM
[linker script](../glossary.md#linker-script) in
`boards/armv7em_qemu/memory.ld`.

Python is optional. It is used by helpers such as stack analysis and
the web build. It is not required for the core build.

## Walkthrough

### 1. Get the sources

Clone with submodules:

```sh
git clone --recursive https://github.com/0-Whoami/KokoOS.git
cd KokoOS
```

If the clone already exists, run:

```sh
git submodule update --init --recursive
```

The `kernel/` directory is a
[submodule](../glossary.md#submodule).

### 2. Run the kernel test

Run the standalone kernel test on the Linux host:

```sh
make test
```

This target writes `build/host/test_kernel`, runs it, and prints
`ALL KERNEL TESTS PASSED` when it succeeds. `make test` is only defined
for the host.

### 3. Run the host OS

Build the base OS and run it:

```sh
make run
```

The executable is `build/host/os`. The build does not select
`apps/template/` unless `WITH_TEMPLATE=1` or `APPS` names an app that
exists. Select one or more application directories with `APPS`:

```sh
make run APPS=myapp
```

Inspect the size of the kernel and OS libraries and, if present, the
final image:

```sh
make size
```

### 4. Create an application

Create an in-tree app from the template:

```sh
make new-app NAME=myapp
make run APPS=myapp
```

This creates `apps/myapp/Makefile` and
`apps/myapp/src/main.c`. The generated source contains one
[one-shot](../glossary.md#one-shot) application entry.

You can also copy the complete template for standalone host work:

```sh
make sync-sdk
cp -r apps/template ../myapp
cd ../myapp
make run
```

`make sync-sdk` copies live headers and the generated `config.h` into
`apps/template/sdk/include`. The standalone [SDK](../glossary.md#sdk) template defaults
`STANDALONE=1`.

### 5. Change compile-time settings

Pass a setting with a
[command-line override](../glossary.md#command-line-override):

```sh
make run MAX_TASKS=16 MAX_DYNAMIC_TASKS=0 SCHED_ROUND_ROBIN=0
```

The setting also applies to the generated `build/<target>/config_include/config.h`.
It does not change `boards/*/config.mk`.

### 6. Cross-compile for ARM

Build the ARMv7E-M image:

```sh
make ARCH=arm
```

This creates `build/armv7em_qemu/os.elf`. The Makefile then uses
`arm-none-eabi-objcopy -O binary` to create
`build/armv7em_qemu/os.bin`.

Run `make run` or `make test` only on the host. They stop with an error
for ARM builds.

## Exact Specification

<details>
<summary>Verified build and configuration behavior</summary>

| Item | Verified behavior |
|---|---|
| Host target | `TARGET=host`, `CPU_ARCH=host`, and `OUT_BIN=build/host/os` |
| ARM target | `ARCH=arm` maps to `TARGET=armv7em_qemu` and `CPU_ARCH=arm/armv7em` |
| Application discovery | Directories in `apps/` are built when they contain `Makefile`, `build.sh`, or `build.py` |
| Template exclusion | `WITH_TEMPLATE=0` excludes `template` unless `APPS=template` or `WITH_TEMPLATE=1` |
| Configuration keys | [`CONFIG_KEYS`](../glossary.md#config_keys) is emitted into generated `config.h` |
| SDK sync | `make sync-sdk` requires the host target |

Verified symbols and targets are in `Makefile`,
`boards/host/config.mk`, and `boards/armv7em_qemu/config.mk`.

</details>

## Troubleshooting

- If `kernel/` is empty, initialize submodules.
- If `make run` says it is only supported on host, build or run the
  ARM image instead of calling the host runner.
- If an app is skipped, add `Makefile`, `build.sh`, or `build.py` in
  that app directory.
- If a standalone SDK header is stale, run `make sync-sdk`, then
  `make check-sdk`.

**Next chapter:** [Chapter 2: Architecture and Boot Flow](../internals/Architecture.md)
