# TTY Console Driver (`drivers/tty/`)

Provides the static `/dev/tty0` stream device (`DEVICE_REF(tty0)`) for host and ARMv7E-M QEMU builds.

## Entry Points & Files

- `drivers/tty/module.mk` — Driver manifest (`DRIVERS_VALID := tty`, requires `kernel`, `os`, `board`).
- `drivers/tty/src/tty.c` — Registers `dev_tty0` via `DEVICE_DEFINE_SIMPLE(tty0, "tty0", tty_read, tty_write)` when `ENABLE_DEVFS || TARGET_HOST` (stripping `tty_read` and providing direct-wired `io_write()` on ARM when `ENABLE_DEVFS == 0`), and hardware UART init via `INIT_DRIVER(tty_init)`. Delegates to `<board/tty.h>` (`host_tty_read`/`host_tty_write` on `TARGET_HOST`, CMSDK `UART0` registers on `armv7em_qemu`).

## `CONFIG_KEYS`

None (`tty` uses board `UART_CLOCK_HZ` / `UART_BAUD_RATE` constants from `<board/tty.h>`).
