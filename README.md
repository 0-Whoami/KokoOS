# KokoOS

![KokoOS mascot](web/assets/mascot_body.svg)

KokoOS is a small [RTOS](./docs/glossary.md#rtos) with fixed task storage,
priority scheduling, device I/O, and POSIX-style thread interfaces.

[Documentation](./docs/README.md) ·
[Glossary](./docs/glossary.md) ·
[Contributing](./AGENTS.md) ·
[Website](./web/)

[![CI](https://github.com/0-Whoami/KokoOS/actions/workflows/ci.yml/badge.svg)](https://github.com/0-Whoami/KokoOS/actions/workflows/ci.yml)
![Last commit](https://img.shields.io/github/last-commit/0-Whoami/KokoOS)

## What is KokoOS?

Small embedded systems need deterministic task execution and bounded memory,
but a general-purpose operating system may add unnecessary runtime and
storage costs.

KokoOS uses compile-time configuration and static or pooled storage for tasks,
stacks, descriptors, and applications. The scheduler selects ready tasks by
priority. The OS connects applications to named devices. The architecture
backend supplies context switching, interrupt locking, timing, and idle
behavior.

The repository supports a Linux host target for tests and development and an
ARMv7E-M target for QEMU. The host uses cooperative `ucontext_t` fibers; ARM
uses exception frames and PendSV.

## Quick start

1. Clone with the kernel submodule:

   ```sh
   git clone --recursive https://github.com/0-Whoami/KokoOS.git
   cd KokoOS
   ```

2. Run the host kernel tests:

   ```sh
   make test
   ```

3. Build and run the host operating system:

   ```sh
   make run
   ```

The default target is `host`. For the ARMv7E-M image, use `make ARCH=arm`
and `make qemu`.

## Project map

| Area | Sources | Documentation |
|---|---|---|
| Boot and applications | `init/`, `apps/` | [Getting started](./docs/guide/Getting-Started.md) |
| System architecture | `kernel/`, `init/`, `boards/` | [Architecture and boot flow](./docs/internals/Architecture.md) |
| Build and configuration | `Makefile`, `boards/` | [Build system and configuration](./docs/reference/Build-and-Config.md) |
| Application APIs | `usr/include/sys/app.h`, `apps/` | [Application development](./docs/guide/App-Development.md) |
| Devices and libc | `fs/`, `drivers/`, `lib/libc/` | [OS APIs and drivers](./docs/reference/OS-API-Reference.md) |
| Porting and acceleration | `kernel/arch/`, `boards/` | [Porting and hardware acceleration](./docs/internals/Porting-and-Hardware-Accel.md) |
| Source reading path | Repository-wide | [Codebase reading guide](./docs/guide/Reading-Guide.md) |

## Requirements

The host build requires GNU Make and a GCC toolchain. The ARM build requires
the `arm-none-eabi-*` tools. `make qemu` also requires `qemu-system-arm`.
Python 3 is used by selected analysis and documentation tools, not by the core
build.

The complete tool and target matrix is in
[Getting started](./docs/guide/Getting-Started.md).

## Performance and footprint

`make bench` measures KokoOS kernel components on the host. The
[RTOS benchmark workflow](./.github/workflows/performance.yml) runs the
example app's self-contained queue ping-pong and mutex benchmark under KokoOS,
FreeRTOS, and Zephyr on Cortex-M4 QEMU MPS2-AN386. Benchmark code and tests
live in [`apps/example/benchmark/`](./apps/example/benchmark/) and
[`apps/example/tests/`](./apps/example/tests/). It reports ELF text/data/BSS,
flash load, static SRAM, raw binary size, and cycle-count median/p95. All three
RTOS ports report through the MPS2 UART console.

Run the comparison locally with the ARM GCC toolchain, QEMU, `west`, a Zephyr
workspace, and a FreeRTOS-Kernel checkout:

```sh
FREERTOS_KERNEL_PATH=/path/to/FreeRTOS-Kernel \
ZEPHYR_BASE=/path/to/zephyrproject/zephyr \
make rtos-benchmark
```

The table below is populated by the Actions workflow after a successful
comparison on `main`; the same run is also published in the Actions summary
and as an artifact. Values remain pending until the first successful run.

<!-- RTOS_BENCHMARK_RESULTS_START -->
### Latest RTOS comparison — QEMU MPS2-AN386

Shared example-app workload; Cortex-M4, `-Os`, statically allocated 2 KiB main/worker stacks, and 64 measured samples after 8 warm-ups. Queue latency is one blocking request/response round-trip. Mutex latency is one uncontended lock/unlock pair.

- QEMU: `QEMU emulator version 10.2.1 (Debian 1:10.2.1+ds-1ubuntu3.4)`
- ARM GCC: `arm-none-eabi-gcc (15:14.2.rel1-1) 14.2.1 20241119`
- KokoOS: `97d9b4a`
- FreeRTOS-Kernel: `V11.1.0`
- Zephyr: `v4.1.0`
- Common compiler flags: `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os`.

| RTOS | ELF text+rodata (B) | .data (B) | .bss (B) | Flash load (text+data, B) | Static SRAM (.data+.bss, B) | Raw .bin (B) | Queue median / p95 (cycles) | Mutex median / p95 (cycles) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| KokoOS | 4,280 | 56 | 5,024 | 4,336 | 5,080 | 4,336 | 311 / 519 | 14 / 32 |
| FreeRTOS | 7,764 | 4 | 6,144 | 7,768 | 6,148 | 7,768 | 251 / 290 | 38 / 85 |
| Zephyr | 17,376 | 516 | 7,870 | 17,892 | 8,386 | 17,892 | 174 / 186 | 19 / 22 |

Cycle counts use the Cortex-M SysTick down-counter and wrap within one tick; measured operations must finish in less than one tick. QEMU cycle counts are emulator-specific, not physical hardware timing or power measurements. ELF sizes include each RTOS's required boot and runtime code; `.bss` includes statically reserved task stacks and other static storage. Raw `.bin` size includes any flash image gaps, while `Flash load` is the summed ELF text and initialized data.
<!-- RTOS_BENCHMARK_RESULTS_END -->

Cycle counts use the Cortex-M SysTick down-counter and wrap within one tick;
each measured operation must complete in less than one tick. QEMU counts are
emulator-specific, not physical hardware timing or power measurements. No
host-libc timing is presented as an RTOS comparison.

## Contributing

Read the [Codebase reading guide](./docs/guide/Reading-Guide.md), then follow
the repository's [contribution instructions](./AGENTS.md). Documentation
changes should follow the implementation and include source-verified behavior.

## License

The repository does not currently contain a license file. Licensing terms
must be confirmed before redistribution or reuse.
