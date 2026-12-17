# Header-Only POSIX Compatibility (`lib/posix/`)

Pure `static inline` POSIX compatibility headers selected via `LIBS=posix` and exposed through `-isystem lib/posix/include`.

Because every wrapper is `static inline` with internal linkage, `LIBS=posix` produces zero `.o` files and zero global ELF symbols, preventing symbol interposition with host glibc while translating KokoOS `EOK`/`-Exxx` returns cleanly (`posix_status_(rc) = -rc` for `pthread_*`, `-1` + `errno` for I/O).

## Files

- `lib/posix/module.mk` — Registers `posix` in `LIBS_VALID` with empty `LIB_SRCS_posix` and `POSIX_INC_DIR`.
- `lib/posix/include/errno.h` — Maps `errno` to `(*task_errno_ptr())`; requires `ENABLE_TASK_ERRNO=1`.
- `lib/posix/include/fcntl.h` — `O_*` flags and `open()` wrapper over `io_open()`.
- `lib/posix/include/unistd.h` — `read()`, `write()`, `close()`, `sleep()`, `usleep()` wrappers over `<os/io.h>` and `task_sleep_us()`.
- `lib/posix/include/pthread.h` — `pthread_t`, `pthread_attr_*`, `pthread_create/join/detach/self/yield`, `pthread_mutex_*`, `pthread_cond_*` (requires `ENABLE_SYNC`, `ENABLE_DYN_TASK`, `ENABLE_TASK_JOIN`).

## `CONFIG_KEYS`

`ENABLE_POSIX` (derived from `LIBS` containing `posix`). Requires `KERNEL_MODULES="sync dyn_task join task_errno"`.
