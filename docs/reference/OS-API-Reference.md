# OS APIs and Drivers

KokoOS provides a static device I/O subsystem, native blocking synchronization and wait-queue channels, a compact freestanding C library, C++20/23 RAII wrappers, and optional header-only POSIX headers. Public declarations reside in `os/include/os/`, `kernel/include/kernel/`, `lib/libc/include/`, and `lib/posix/include/`.

## I/O Architecture

<figure>
  <img src="../assets/device-io-flow.svg"
       alt="An application calls io_open, io_read, io_write, io_close, or io_ioctl; devfs resolves a descriptor and invokes the registered device callback."
       width="720">
  <figcaption>Descriptor and callback path for KokoOS device I/O (`fs/devfs/src/devfs.c`).</figcaption>
</figure>

- **Status convention:** Non-negative return values indicate success (`0` = `EOK`, or byte count / fd); failures return `-Exxx` (`-EBADF`, `-ENOENT`, `-EMFILE`, `-ENOSYS`, `-EINVAL`).
- **Compile-time safety:** `os/include/os/compiler.h` supplies `OS_NONNULL(...)`, `OS_WARN_UNUSED` (`[[nodiscard]]`), and `ENABLE_RUNTIME_CHECKS` (defaults to `BUILD_DEBUG`; disables `KERNEL_NONNULL` when `1`).

### Device Registration (`os/include/os/device.h`)

- `DEVICE_DEFINE_WITH_OPS(ident, name, ctx, ...)` and `DEVICE_DEFINE_SIMPLE(ident, name, read_fn, write_fn)` place `device_t dev_<ident>` in `.devices` using `&(fn)` identifier checks and global symbol anchors for duplicate detection.
- `DEVICE_DECLARE(ident)` and `DEVICE_REF(ident)` allow compile-time binding without runtime `strcmp` scanning.

The console driver [`drivers/tty/src/tty.c`](../../drivers/tty/src/tty.c) registers `tty0` via `DEVICE_DEFINE_SIMPLE(tty0, "tty0", tty_read, tty_write)` when `ENABLE_DEVFS || TARGET_HOST`; when `!ENABLE_DEVFS && !TARGET_HOST`, it provides direct-wired `io_write()` over UART0 without `fd_table`.

### Descriptors (`fs/devfs/src/devfs.c` & `os/include/os/io.h`)

- `stdio_fds[0..2]` are `static const` and initialized to weak `DEVICE_REF(tty0)` (`IO_STDIN`, `IO_STDOUT`, `IO_STDERR`) at link time (`.rodata`, `0 B` `.data`)—eliminating boot `fs_init()` lookup so `--gc-sections` drops `device_find()` when only `io_write()` is used.
- `fd_table[MAX_FILES - 3]` tracks opened `/dev/<name>` descriptors (`io_open()`, `io_read()`, `io_write()`, `io_close()`, `io_ioctl()` + `os/include/os/ioctl.h`).

## Freestanding C Library (`lib/libc/`)

Compiled when `LIBS` includes `libc` (`ENABLE_LIBC=1`) and injected on ARM builds via `-isystem lib/libc/include`:

- `lib/libc/src/stdio.c` (`stdio.h`): `os_vsnprintf()`, `os_snprintf()`, `os_printf()`, and streaming `os_puts()` using `out_span()` literal batching (zero stack line buffer in `os_puts()`). Configurable via `PRINTF_BUF_SIZE`, `ENABLE_PRINTF_64`, `ENABLE_PRINTF_HEX`, `ENABLE_PRINTF_WIDTH`.
- `lib/libc/src/stdlib.c` (`stdlib.h`): `os_atoi()`, `os_strtol()`, `os_abs()`.
- `lib/libc/src/string.c` (`string.h`): Compiled `-fno-lto` into `liblibc.a` linked after `libkernel.a`; provides word-aligned `os_memcpy()`, `os_memset()`, `os_memmove()`, `os_memcmp()`, string utilities, standard `memcpy`/`memset`/`memmove`/`memcmp` aliases, and ARM `#if defined(__arm__)` `__aeabi_memcpy{,4,8}` / `__aeabi_memmove{,4,8}` / `__aeabi_memset{,4,8}` / `__aeabi_memclr{,4,8}` helpers.

## Tasks, Sync, Blocking Events & Direct IPC

- **Tasks & time (`kernel/include/kernel/`):** `task_create_static()`, `task_create()`, `task_exit()`, `task_join()`, `task_detach()`, `time_now()`, `time_elapsed_us()`, `task_sleep_until()`, `task_sleep_ticks()`, and compile-time range-checked `task_sleep_us()` / `task_sleep_ms()`.
- **Mutex & CondVar (`kernel/include/kernel/sync.h`):** Zero-initialized 2-byte `mutex_t` (`owner` + `wq` sharing a 16-bit halfword; optional lazy 1-hop PI when `ENABLE_PI == 1`) with ARM `LDREXB`/`STREXB` + `LDREXH`/`STREXH` fast paths (`!ENABLE_RUNTIME_CHECKS`, `noinline` slow paths) and 1-byte `cond_t` (`ENABLE_CONDVAR`), returning `EOK` or `-Exxx`.
- **Blocking events & lock-free flags (`os/include/os/event.h`, `kernel/include/kernel/event.h`):** Kernel blocking `event_t` (`ENABLE_EVENT`, `uint32_t bits` + 1-byte `waitq_t`) blocks cleanly on scheduler wait queues (`event_wait_any`, `event_wait_all`), alongside non-blocking atomic `event_flags_t`.
- **Direct wait1 SPSC channels (`os/include/os/ipc.h`, `os/include/os/spsc.h`):** C23/C++20 typed `static inline` generators (`SPSC_DEFINE_EX`, `SPSC_DEFINE`, `MSG_CHANNEL_DEFINE` — zero GNU `({ ... })` statement expressions) with `uint8_t` index tier (`cap <= 128`) and freestanding `__builtin_memcpy`. `MSG_CHANNEL_DEFINE` pairs the ring with two 1-byte `wait1_t` slots (`rx_wq`, `tx_wq`), `always_inline` `wait1_empty()`, UP compiler fences when `ARCH_SMP == 0`, and `critical_enter()` predicate recheck to prevent lost wakeups.

## Header-Only POSIX Compatibility (`lib/posix/`)

Enabled via `LIBS=posix` (`ENABLE_POSIX=1`), exposing `<errno.h>`, `<fcntl.h>`, `<pthread.h>`, and `<unistd.h>` as pure `static inline` wrappers (`posix_status_(rc) = -rc` for positive `pthread_*` error codes; `-1` + `*task_errno_ptr()` for I/O) with zero emitted ELF symbols.

**Previous:** [Application development](../guide/App-Development.md) |
**Next:** [Porting and hardware backends](../design/Porting-and-Hardware-Accel.md)
