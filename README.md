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

## Performance comparison

The [performance workflow](./.github/workflows/performance.yml) compares
KokoOS's memory and IPC primitives with the host libc on the same GitHub Actions
runner. It reports median nanoseconds per operation from 25 samples and uploads
the full Markdown report as a workflow artifact.

| Operation | KokoOS | Host libc | KokoOS / libc |
|---|---:|---:|---:|
| `os_memcpy_64B_aligned` | 3.00 ns/op | 1.91 ns/op | 1.57x |
| `os_memset_64B_aligned` | 4.00 ns/op | 1.91 ns/op | 2.09x |
| `os_memcmp_64B_aligned` | 6.00 ns/op | 2.00 ns/op | 3.00x |
| `os_memmove_64B_overlap` | 5.00 ns/op | 6.67 ns/op | 0.75x |
| `os_memcpy_512B_aligned` | 20.00 ns/op | 5.72 ns/op | 3.50x |
| `os_memset_512B_aligned` | 18.00 ns/op | 7.15 ns/op | 2.52x |
| `os_memcmp_512B_aligned` | 33.00 ns/op | 5.12 ns/op | 6.45x |
| `os_memmove_512B_overlap` | 17.00 ns/op | 10.51 ns/op | 1.62x |
| `os_memcpy_4096B_aligned` | 164.00 ns/op | 32.72 ns/op | 5.01x |
| `os_memset_4096B_aligned` | 143.00 ns/op | 33.86 ns/op | 4.22x |
| `os_memcmp_4096B_aligned` | 257.00 ns/op | 31.81 ns/op | 8.08x |
| `os_memmove_4096B_overlap` | 174.00 ns/op | 37.87 ns/op | 4.59x |

The values above are a representative local result, not a cross-machine
guarantee. A ratio below `1.00x` means KokoOS was faster. Run
`make bench-compare` locally or use the latest workflow run for the current
runner result.

## Contributing

Read the [Codebase reading guide](./docs/guide/Reading-Guide.md), then follow
the repository's [contribution instructions](./AGENTS.md). Documentation
changes should follow the implementation and include source-verified behavior.

## License

The repository does not currently contain a license file. Licensing terms
must be confirmed before redistribution or reuse.
