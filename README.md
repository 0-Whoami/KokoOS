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
KokoOS's memory primitives with the host libc on the same GitHub Actions
runner. It reports median nanoseconds per operation from 25 samples and uploads
the full Markdown report as a workflow artifact.

| Operation | KokoOS | Host libc | KokoOS / libc |
|---|---:|---:|---:|
| `os_memcpy_64B_aligned` | 3.00 ns/op | 2.44 ns/op | 1.23x |
| `os_memset_64B_aligned` | 3.00 ns/op | 2.17 ns/op | 1.38x |
| `os_memcmp_64B_aligned` | 4.00 ns/op | 2.44 ns/op | 1.64x |
| `os_memmove_64B_overlap` | 3.00 ns/op | 7.23 ns/op | 0.41x |
| `os_memcpy_512B_aligned` | 19.00 ns/op | 6.66 ns/op | 2.85x |
| `os_memset_512B_aligned` | 11.00 ns/op | 5.14 ns/op | 2.14x |
| `os_memcmp_512B_aligned` | 25.00 ns/op | 5.77 ns/op | 4.33x |
| `os_memmove_512B_overlap` | 19.00 ns/op | 14.15 ns/op | 1.34x |
| `os_memcpy_4096B_aligned` | 145.00 ns/op | 36.28 ns/op | 4.00x |
| `os_memset_4096B_aligned` | 72.00 ns/op | 38.38 ns/op | 1.88x |
| `os_memcmp_4096B_aligned` | 173.00 ns/op | 37.68 ns/op | 4.59x |
| `os_memmove_4096B_overlap` | 144.00 ns/op | 44.61 ns/op | 3.23x |

The values above are the latest GitHub Actions result, not a cross-machine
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
