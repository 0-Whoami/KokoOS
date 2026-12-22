# KokoOS

![KokoOS mascot](web/assets/mascot_body.svg)

KokoOS is a small [RTOS](./docs/glossary.md#rtos) with fixed task storage,
priority tickless deadline scheduling, device I/O, and optional POSIX
compatibility.

[Documentation](./docs/README.md) ·
[Glossary](./docs/glossary.md#glossary) ·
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
ARMv7E-M target for QEMU (`make test-qemu` runs ARM regression checks under
QEMU MPS2-AN386). Host targets use a fast SysV `x86_64` callee-save assembly
context switch (with `ucontext_t` portable fallback); ARM uses Cortex-M exception
frames, Thread-mode MSP idle, and `PendSV`.

## Quick start

1. Clone with the pinned kernel and example-app submodules:

   ```sh
   git clone --recursive https://github.com/0-Whoami/KokoOS.git
   cd KokoOS
   ```

2. Run the host kernel tests:

   ```sh
   make test
   ```

3. Build and run the host operating system (or package & validate the external SDK):

   ```sh
   make run APPS=example KERNEL_MODULES="sync dyn_task join" \
     OS_SERVICES="hooks app_spawn" \
     DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
   make check-sdk
   ```

The default target is `host`. Build and run the ARMv7E-M image with
`make ARCH=arm qemu` (or `make TARGET=armv7em_qemu qemu`).

## Project map

| Area | Sources | Documentation |
|---|---|---|
| Boot and applications | `os/`, `apps/` | [Getting started](./docs/guide/Getting-Started.md) |
| System architecture | `kernel/`, `os/`, `boards/` | [Architecture and boot flow](./docs/design/Architecture.md) |
| Build and configuration | `Makefile`, `mk/`, `boards/` | [Build system and configuration](./docs/reference/Build-and-Config.md) |
| Application APIs | `os/include/os/app.h`, `apps/` | [Application development](./docs/guide/App-Development.md) |
| Devices and libraries | `fs/devfs/`, `drivers/tty/`, `lib/` | [OS APIs and drivers](./docs/reference/OS-API-Reference.md) |
| Porting and HALs | `kernel/arch/`, `boards/` | [Porting and hardware backends](./docs/design/Porting-and-Hardware-Accel.md) |
| Performance & footprint | Benchmark suite & reports | [Metrics](./docs/reference/Metrics.md) |
| Source reading path | Repository-wide | [Codebase reading guide](./docs/guide/Reading-Guide.md) |

## Requirements

The host build requires GNU Make and a GCC toolchain. The ARM build requires
the `arm-none-eabi-*` tools. `make qemu` also requires `qemu-system-arm`.
Python 3 is used by selected analysis and documentation tools, not by the core
build.

The complete tool and target matrix is in
[Getting started](./docs/guide/Getting-Started.md).

## Performance and footprint

`make -C kernel bench` measures KokoOS kernel primitives on the host. The
example app's self-contained queue ping-pong and mutex benchmark runs under
KokoOS, FreeRTOS, and Zephyr on Cortex-M4 QEMU MPS2-AN386. The benchmark
workload lives in [`apps/example/benchmark/`](./apps/example/benchmark/); the
runner and unit tests live in [`tools/example_benchmark.py`](./tools/example_benchmark.py)
and [`tools/test_example_benchmark.py`](./tools/test_example_benchmark.py). It reports ELF text/data/BSS,
flash load, static SRAM, raw binary size, and cycle-count median/p95. All three
RTOS ports report through the MPS2 UART console.

Run the comparison locally and refresh the table below before committing/pushing:

```sh
make bench-readme
```

`make bench-readme` expects `qemu-system-arm`, `arm-none-eabi-*`, `make`,
`west`, and the `FREERTOS_KERNEL_PATH` (`V11.1.0`) and `ZEPHYR_BASE` (`v4.1.0`)
environment variables pointing to existing checkouts; if anything is missing it
reports all missing prerequisites and exits. Pass
`BENCH_REPORT=/path/to/report.md` to update the README from an existing report
without re-running the benchmark. The
[RTOS benchmark workflow](./.github/workflows/performance.yml) is kept for
manual `workflow_dispatch` runs only and does not run automatically on push or
pull requests.

The current merged `opt-v4` ARM Cortex-M4 (`armv7em_qemu`, MPS2-AN386, `HAS_FPU=0`, `ENABLE_LTO=1`, `ENABLE_TIMERS=0`, `ENABLE_CONDVAR=0`, `ENABLE_EVENT=0`) benchmark build measures:

| Toolchain | ELF text+rodata (B) | .data (B) | .bss (B) | OS-only SRAM* (B) | QEMU `-icount` Queue med / p95 (ticks) | QEMU `-icount` Mutex med / p95 (ticks) |
|---|---:|---:|---:|---:|---:|---:|
| ARM GCC 10.3.1 (`-Os -flto`) | 3,212 | 0 | 4,424 | 72 | 7 / 8 | 1 / 1 |
| Clang 14 + `ld.lld` (`-Oz -flto --icf=all`) | 3,248 | 0 | 4,420 | 68 | 7 / 7 | 1 / 1 |

*\*`.bss` minus fixed 4,352 B (`2 × 2048 B` task stacks + `256 B` `samples[64]`); remaining 68–72 B includes app-owned `request_channel` (16 B), `response_channel` (16 B), `benchmark_mutex` (2 B), and `tick_cycles` (4 B). Both ELFs emit `0` `dmb` instructions. QEMU `-icount shift=0,align=off` reports deterministic emulator instruction-count ticks, not physical Cortex-M4 DWT `CYCCNT` silicon cycles or power measurements. Do not compare `-icount` ticks directly with the non-icount cross-RTOS table below.*

<!-- RTOS_BENCHMARK_RESULTS_START -->
### Latest RTOS comparison — QEMU MPS2-AN386

Shared example-app workload; Cortex-M4, `-Os`, statically allocated 2 KiB main/worker stacks, and 64 measured samples after 8 warm-ups. Queue latency is one blocking request/response round-trip. Mutex latency is one uncontended lock/unlock pair.

- QEMU: `QEMU emulator version 6.2.0 (Debian 1:6.2+dfsg-2ubuntu6.32)`
- ARM GCC: `arm-none-eabi-gcc (15:10.3-2021.07-4) 10.3.1 20210621 (release)`
- KokoOS: `e9f1002-dirty`
- FreeRTOS-Kernel: `V11.1.0`
- Zephyr: `v4.1.0`
- Common compiler flags: `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os`.

| RTOS | ELF text+rodata (B) | .data (B) | .bss (B) | Flash load (text+data, B) | Static SRAM (.data+.bss, B) | Raw .bin (B) | Queue median / p95 (cycles) | Mutex median / p95 (cycles) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| KokoOS | **5,172** | 24 | **5,204** | **5,196** | **5,228** | **5,196** | **126** / **153** | 27 / 30 |
| FreeRTOS | 7,820 | **8** | 6,144 | 7,828 | 6,152 | 7,828 | 321 / 596 | 36 / 64 |
| Zephyr | 17,440 | 516 | 7,870 | 17,956 | 8,386 | 17,956 | 217 / 244 | **18** / **18** |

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

KokoOS is licensed under the [Apache License 2.0](./LICENSE). The kernel
submodule has its own copy of the same license. Third-party tools and separately
maintained submodules may have different licensing terms.
