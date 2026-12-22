# Device Filesystem (`fs/devfs/`)

Maps integer file descriptors `0..MAX_FILES - 1` onto statically registered `.devices` entries (`/dev/<name>`).

## Entry Points & Design

- `fs/devfs/module.mk` — Filesystem manifest (`FS_VALID := devfs`, exports `FS_KEYS`).
- `fs/devfs/src/devfs.c` — Implements `device_find()`, `io_open()`, `io_read()`, `io_write()`, `io_close()`, `io_ioctl()`. Binds `static const stdio_fds[0..2]` in `.rodata` (`0 B` `.data`) directly to weak `DEVICE_REF(tty0)` (zero boot initcall and zero `strcmp` lookup for stdout/stderr), and manages dynamic `/dev/` opens in `fd_table[MAX_FILES - 3]`.

## `CONFIG_KEYS`

- `ENABLE_DEVFS` (`0` or `1`, derived from `FILESYSTEMS` containing `devfs`).
- `MAX_FILES` (default `16` when `ENABLE_DEVFS=1`; requires `>= 3`).
