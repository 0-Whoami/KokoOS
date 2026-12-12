# KokoOS

![KokoOS mascot](web/assets/mascot_body.svg)

KokoOS is a small [RTOS](./docs/glossary.md#rtos) with familiar file and thread interfaces.

[Docs](./docs/README.md) · [Glossary](./docs/glossary.md) · [Contributing](./AGENTS.md) · [Website](./web/)

[![CI](https://github.com/0-Whoami/KokoOS/actions/workflows/ci.yml/badge.svg)](https://github.com/0-Whoami/KokoOS/actions/workflows/ci.yml)
![Last commit](https://img.shields.io/github/last-commit/0-Whoami/KokoOS)

## What is KokoOS?

Small projects for [embedded targets](./docs/glossary.md#embedded-target) need predictable behavior and tight memory use, but a full operating system can bring more machinery than a small target needs.

KokoOS aims to keep the [kernel](./docs/glossary.md#kernel) and OS layer small, using [compile-time](./docs/glossary.md#compile-time) configuration and familiar interfaces for apps.

The repository includes host-side kernel tests and a host build-and-run path, as well as an ARM target and a QEMU run target.

## Quick start

1. Clone the repository with its kernel [submodule](./docs/glossary.md#submodule), then enter the project:
   ```sh
   git clone --recursive https://github.com/0-Whoami/KokoOS.git
   cd KokoOS
   ```
2. Run the host-side kernel tests: `make test`.
3. Build and run KokoOS on the host: `make run`.

## Project map

| Area | Project path | Documentation |
| --- | --- | --- |
| Getting started | `init/`, `apps/` | [Getting Started](./docs/guide/Getting-Started.md) |
| Architecture and boot | `kernel/`, `init/` | [Architecture & Boot Flow](./docs/internals/Architecture.md) |
| Build and configuration | `Makefile`, `boards/` | [Build System & Configuration](./docs/reference/Build-and-Config.md) |
| Application development | `apps/` | [Application Development](./docs/guide/App-Development.md) |
| OS APIs and drivers | `fs/`, `drivers/`, `usr/include/` | [OS API & Driver Reference](./docs/reference/OS-API-Reference.md) |
| Porting and acceleration | `kernel/`, `boards/` | [Porting & Hardware Acceleration](./docs/internals/Porting-and-Hardware-Accel.md) |
| Reading the codebase | Repository-wide | [Codebase Reading Guide](./docs/guide/Reading-Guide.md) |

## Requirements and build details

<details>
<summary>Build targets and tools</summary>

- The default target is `host` (`Makefile`, target `all`). `make test` and `make run` are host-only (`Makefile`, targets `test` and `run`).
- `ARCH=arm` selects `armv7em_qemu`; `make qemu` runs that target with `qemu-system-arm` (`Makefile`, variables `ARCH` and `TARGET`, target `qemu`).
- `make docs` runs Doxygen and writes HTML documentation to `build/docs/html/index.html` (`Makefile`, target `docs`).
- Building requires the configured compiler and archiver (`boards/common/toolchain.mk`, `TARGET_CC` and `TARGET_AR`).

</details>

## Contributing

Start with the [Codebase Reading Guide](./docs/guide/Reading-Guide.md) to orient yourself. Use [GitHub Issues](https://github.com/0-Whoami/KokoOS/issues) to discuss a proposed change.

## License

License terms: Needs verification.
