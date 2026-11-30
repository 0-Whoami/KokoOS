# KokoOS Wiki

Welcome to the **KokoOS** documentation.

## Pages

1. [Architecture](./Architecture.md) — Submodule separation, Unix/Linux layering, static memory model, and ELF linker-section discovery.
2. [Build and Configuration](./Build-and-Config.md) — `Makefile`, `boards/*/config.mk`, `config.h`, and header auto-sync.
3. [App Development](./App-Development.md) — Cloning `apps/template/`, multi-language `src/{c,cpp,asm}/`, `APP_ROLE_*` bitmasks, `APP_DEFINE` / `ENTRY_DEFINE`, hooks, and SDK updates.
4. [OS API Reference](./OS-API-Reference.md) — `unistd.h`, `fcntl.h`, `sys/ioctl.h`, `stdio.h`, `string.h`, `/dev/*`, and driver authoring (`DEVICE_DEFINE`).
5. [Porting and Hardware Acceleration](./Porting-and-Hardware-Accel.md) — Implementing `arch.h`, zero-cost `accel.h` primitives, and verifying zero overhead with `nm` / `objdump`.

## Standalone Kernel Docs

Kernel-specific internals live inside the `kernel/` submodule:
- [Kernel README](../../kernel/readme.md)
- [Kernel Architecture](../../kernel/docs/architecture.md)
- [Scheduler & Synchronization](../../kernel/docs/scheduler-and-sync.md)
- [Architecture Porting Guide](../../kernel/docs/arch-porting.md)
