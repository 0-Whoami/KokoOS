# Build and Configuration

Building requires only `make`, `gcc`, `ld`, `objcopy`, and `ar`. Host Python is **strictly optional**—invoked only if a board provides `boards/<target>/prepare.py` or an app uses `build.py` for host-side compile-time evaluation/codegen.

## Common Commands

| Command | Action |
|---------|--------|
| `make test` | Builds `kernel/` standalone and executes `kernel/tests/test_kernel.c` |
| `make` | Builds the full `host` OS image (`build/host/os`) |
| `make run WITH_TEMPLATE=1` | Builds and runs the OS on host with `apps/template/` included |
| `make ARCH=arm` | Cross-compiles `armv7em_qemu` (`build/armv7em_qemu/os.elf`, `.bin`) |
| `make sync-sdk` | Refreshes `apps/template/sdk/include/` with current kernel + OS headers |
| `make clean` | Removes `build/` |

## Constant Generation (`boards/<target>/config.mk`)

Each board defines:
- Toolchain binaries and compiler flags (`CFLAGS`, `CXXFLAGS`, `ASFLAGS`, `LDFLAGS`, `LDSCRIPT`)
- Compile-time defaults (`?=`) for `config.h`:
  - `TICK_HZ`, `MAX_TASKS`, `MAX_PRIORITIES`, `MAX_FILES`, `DEFAULT_STACK_SIZE`
  - `SCHED_ROUND_ROBIN`, `MUTEX_PRIORITY_INHERIT`
  - `ENABLE_APP_HOOKS`, `ENABLE_SLEEP_HOOKS`, `ENABLE_EVENTS`
  - `HAS_FPU`, `HAS_DMA`, `HAS_DSP`, `HAS_CRC`

Override any constant directly on the `make` command line without editing files:

```sh
make run WITH_TEMPLATE=1 ENABLE_SLEEP_HOOKS=0
```

`Makefile` generates `build/<target>/config_include/config.h` using GNU Make's built-in `$(file ...)` and only updates it when values actually change (`cmp -s`). It also generates `compile_commands.json` for IDE IntelliSense.

## Direct Headers, IDE Config & SDK Sync

1. **In-Tree OS & App Builds**: `Makefile` passes `-Ibuild/<target>/config_include -Ikernel/include -Iusr/include` directly to OS sources and app compile scripts (`SDK_FLAGS`), paired with `-MMD -MP` dependency files—zero header copying on disk.
2. **Standalone App Template (`apps/template/sdk/include/`)**: Running `make sync-sdk` copies the unified headers (`kernel/include/` + `usr/include/` + `config.h`) into `apps/template/sdk/include/` so cloned standalone app repos stay self-contained.

## App Compile Script Contract

`Makefile` scans `apps/*/` (excluding `apps/template` unless `WITH_TEMPLATE=1` or `APPS=template`) and invokes the first compile script found:
1. `Makefile` (`$(MAKE) -s -C apps/<name>`)
2. `build.sh` (`bash apps/<name>/build.sh`)
3. `build.py` (`python3 apps/<name>/build.py` — optional)

Environment variables passed to the app script:
`TARGET_CC`, `TARGET_CXX`, `TARGET_AS`, `TARGET_AR`, `TARGET_OBJCOPY`, `TARGET_CFLAGS`, `TARGET_CXXFLAGS`, `TARGET_ASFLAGS`, `SDK_INCLUDE`, `APP_OUT`, `APP_ARCHIVE`, `APP_NAME`, `STANDALONE=0`.

If the produced `libapp_<name>.a` exports a `T main` symbol, `Makefile` renames it via `objcopy --redefine-sym main=app_<name>_main` before linking so multiple apps can each write standard `int main(int argc, char **argv)` with zero collisions.
