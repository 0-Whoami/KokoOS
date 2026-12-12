# Chapter 5: OS API & Driver Reference

KokoOS programs can read and write files, work with text, run tasks, and send
messages. This chapter shows the small set of functions they use.

## Quick find

| Need | Go to |
|---|---|
| Open or use `/dev/` [devices](../glossary.md#device) | [File and I/O APIs](#file-and-io-apis) |
| Encode an [`ioctl`](../glossary.md#ioctl) command | [`ioctl` encoding](#ioctl-encoding) |
| Format text or convert strings | [Freestanding](../glossary.md#freestanding) library |
| Use threads, [mutexes](../glossary.md#mutex), or events | [Thread and synchronization APIs](#thread-and-synchronization-apis) |
| Define a [device driver](../glossary.md#device-driver) [callback](../glossary.md#driver-callback) | [Device drivers](#device-drivers) |
| Create a typed ring | [SPSC](../glossary.md#spsc) rings |
| Wait with [event flags](../glossary.md#event-flags) | [Event flags](#event-flags) |
| Send typed messages | [Typed channels](../glossary.md#typed-channel) |

## Mental model

The public API is split across `usr/include/` headers and a small
[freestanding](../glossary.md#freestanding) C library. Standard I/O
uses numeric [file descriptors](../glossary.md#file-descriptor).
Drivers return bytes or negative [errno](../glossary.md#errno) values. Header-only ring and event
code adds fixed storage for inter-[task](../glossary.md#task) communication.

## Walkthrough

### File and I/O APIs

`open()` names a registered device under `/dev/`. The device name is the text
after `/dev/`; for example, `/dev/tty0` finds the device named `tty0`.
Descriptors `0`, `1`, and `2` are reserved for standard input, output, and
error. `MAX_FILES` controls whether a descriptor table exists.

| Header | API | Verified signature |
|---|---|---|
| `fcntl.h` | `open` / `sys_open` | `int open(const char *path, int flags)` |
| `unistd.h` | `read` / `sys_read` | `long read(int fd, void *buf, size_t count)` |
| `unistd.h` | `write` / `sys_write` | `long write(int fd, const void *buf, size_t count)` |
| `unistd.h` | `close` / `sys_close` | `int close(int fd)` |
| `sys/ioctl.h` | `ioctl` / `sys_ioctl` | `int ioctl(int fd, unsigned long request, void *arg)` |
| `unistd.h` | `sleep` / `sys_sleep` | `unsigned int sleep(unsigned int seconds)` |
| `unistd.h` | `usleep` / `sys_usleep` | `int usleep(uint32_t usec)` |

These signatures and declarations are verified in `usr/include/fcntl.h`,
`usr/include/unistd.h`, and `usr/include/sys/ioctl.h`.

<details>
<summary>File descriptor and I/O behavior</summary>

| API | Verified behavior |
|---|---|
| `open` | Requires a `/dev/` path and a registered device. On error, return `-1` with `errno` set. |
| `read` | Dispatches to a device `read` callback. Return bytes read or `-1` with `errno` set. |
| `write` | Dispatches to a device `write` callback. Return bytes written or `-1` with `errno` set. |
| `close` | Returns `0` on success or `-1` with `EINVAL` for an invalid or unopened descriptor. |
| `sleep` | Converts whole seconds to [ticks](../glossary.md#tick), saturating when needed. |
| `usleep` | Splits seconds and remainder to avoid overflow and 64-bit division. A positive short duration becomes at least one tick. |

The exact descriptor-table implementation and `fs/file.c` behavior are outside
the sources permitted for this unit. **Needs verification**.

</details>

Open flags are `O_RDONLY` (`0x0000`), `O_WRONLY` (`0x0001`),
`O_RDWR` (`0x0002`), and `O_NONBLOCK` (`0x0800`) in `usr/include/fcntl.h`.

#### `ioctl` encoding

The 32-bit command layout places transfer direction in bits `[31:30]`,
payload size in `[29:16]`, driver group in `[15:8]`, and command number in
`[7:0]`. Payload size is limited to `16383` bytes. Group and command numbers
are limited to `255`.

<details>
<summary>Encoding macros and decoders</summary>

| API | Verified purpose |
|---|---|
| `IOCTL_DIR_NONE`, `WRITE`, `READ`, `RW` | Direction codes `0`, `1`, `2`, and `3`. |
| `IOCTL_CMD_SIZE` | Encodes direction, size, group, and command. |
| `IOCTL_CMD` | Encodes a command with size `0`. |
| `IOCTL_IO` | Encodes a no-payload, no-transfer command. |
| `IOCTL_IOW`, `IOCTL_IOR`, `IOCTL_IOWR` | Encodes write, read, or read/write payload size as `sizeof(type)`. |
| `IOCTL_DIR`, `IOCTL_SIZE`, `IOCTL_GROUP`, `IOCTL_NUM` | Decodes one command field. |
| `ioctl_call(fd, cmd, arg)` | Calls `sys_ioctl()` with an unsigned-long command. |

</details>

The return is a non-negative driver result on success or `-1` with `errno` on
error. The declarations are verified in `usr/include/sys/ioctl.h`.

### Freestanding library

The headers map familiar C names to minimal `os_*` implementations. These
functions are suitable for a [zero-heap](../glossary.md#zero-heap)
build; `strtol` does not set `ERANGE` or clamp overflow.

<details>
<summary>Formatted I/O functions</summary>

| API | Verified behavior |
|---|---|
| `os_vsnprintf` / `vsnprintf` | Formats to a bounded buffer. It always NUL-terminates a non-NULL buffer with positive size. |
| `os_snprintf` / `snprintf` | Formats with a supplied destination and size. |
| `os_printf` / `printf` | Streams to `STDOUT_FILENO` in `PRINTF_BUF_SIZE` stack chunks. |
| `os_puts` / `puts` | Writes a string and newline to `STDOUT_FILENO`. |

Supported conversions are `%c`, `%s`, `%d`, `%i`, `%u`, `%x`, `%X`, `%p`,
and `%%`, with optional zero and decimal width. `NULL` strings render as
`"(null)"`.

</details>

<details>
<summary>String and numeric functions</summary>

| Header | APIs | Verified return or behavior |
|---|---|---|
| `string.h` | `memcpy`, `memset`, `memmove`, `memcmp` | Original destination for copy/set/move; negative, zero, or positive for compare. |
| `string.h` | `strlen`, `strcmp`, `strncmp`, `strchr` | Byte length or unsigned-byte comparison, plus matched pointer or `NULL`. |
| `stdlib.h` | `strtol` / `os_strtol` | Converts an initial decimal, octal, or hex section. `endptr` is optional. |

`memcpy` must not receive overlapping regions; `memmove` handles overlap.
The implementations use machine-word loops where the target permits them.
These details are verified in `lib/libc/*.c`.

</details>

When `ENABLE_PRINTF_64=1`, `%l` and `%ll` signed and unsigned conversions use
64-bit types. When `0`, formatting uses 32-bit types and consumes a single
`l`; the implementation scratch sizes are 21 and 11 bytes respectively.
The gates are verified in `lib/libc/stdio.c` and
`kernel/include/config_defaults.h` was read as a permitted fallback source.

### Thread and synchronization APIs

The public declarations include [POSIX](../glossary.md#posix)-style thread,
attribute, mutex, and [condition-variable](../glossary.md#condition-variable)
APIs in headers outside the sources permitted for this unit.
Their return codes and implementation behavior are therefore
**Needs verification**.

Verified declarations under `usr/include/**` include a 32-bit event flag
object and condvar-backed event wait group. Header static assertions also
verify `pthread_mutex_t` and `pthread_cond_t` sizes in C++ wrappers:

| Header | Verified size or gate |
|---|---|
| `usr/include/sys/event.h` | `event_flags_t` is 4 bytes. |
| `usr/include/sys/event.h` | `event_wait_group_t` is 12 bytes when `ENABLE_CONDVAR=1`. |
| `usr/include/sys/app.hpp` | `os::Mutex` is the size of `pthread_mutex_t`; the wrapper also asserts a 5-byte size in this build. |

The exact `pthread_*` signatures, positive `errno` values, [task slot](../glossary.md#task-slot) range,
and initialization behavior are **Needs verification**.

## Exact specification

### Device drivers

`usr/include/sys/device.h` defines the public callback table:

```c
typedef struct file_ops {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;
```

A callback should return `>= 0` on success. A failure should return negative
`-errno`, for example `-EIO` or `-EINVAL`. `sys_close()` ignores the close
callback's return value. A missing callback is `NULL`.

The callback table and return convention are verified in
`usr/include/sys/device.h`.
The system call conversion of negative callback values to `errno` is implemented
outside the permitted sources, so that conversion is **Needs verification**.

<details>
<summary>Registration macros</summary>

| Macro | Verified purpose |
|---|---|
| `DEVICE_DEFINE(...)` | Places a raw `device_t` initializer in `.devices`. |
| `DEVICE_OPS(...)` | Supplies designated `file_ops_t` fields; omitted fields are `NULL`. |
| `DEVICE_DEFINE_WITH_OPS(...)` | Defines an operations table and matching `device_t`. |
| `DEVICE_DEFINE_SIMPLE(...)` | Defines a stateless read/write device with `open`, `close`, and `ioctl` set to `NULL`. |
| `device_find(name)` | Finds an exact registered device name or returns `NULL`. |

</details>

The `tty0` example is verified in `drivers/tty.c`:

```c
DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);
```

On bare-metal ARM, `tty_read()` returns `0` and `tty_write()` polls the PL011
transmit register. On host builds, it forwards to Linux stdin and stdout
through `SYS_read` and `SYS_write`. These paths are verified in
`drivers/tty.c` and `drivers/tty_host.c`.

### SPSC rings

[SPSC](../glossary.md#spsc) means one producer and one consumer.
The ring must have one producer and one consumer only. The typed API is:

| API | Verified behavior |
|---|---|
| `SPSC_DEFINE(name, elem_type, cap_pow2)` | Defines a [compile-time](../glossary.md#compile-time) fixed ring. Capacity must be a power of two in `[2, 2^31]`. |
| `SPSC_INIT`, `SPSC_CAPACITY(q)` | Zero initializer and compile-time capacity. |
| `spsc_reset`, `spsc_count`, `spsc_empty`, `spsc_full` | Reset or inspect the ring. |
| `spsc_push`, `spsc_pop` | Copy one element; return `0` or `-EAGAIN`. |
| `spsc_write_slot`, `spsc_write_commit` | Acquire and publish a zero-copy producer slot. |
| `spsc_read_slot`, `spsc_read_commit` | Acquire and release a zero-copy consumer slot. |

The declarations and assertions are verified in `usr/include/sys/spsc.h`.
The byte-ring API was not read completely during this unit.
Its exact API is **Needs verification**.

### Event flags

`event_flags_t` is a 32-bit atomic bitmask. `EVENT_FLAGS_INIT` provides a
zeroed static initializer.

<details>
<summary>Event flag API</summary>

| API | Verified behavior |
|---|---|
| `event_flags_init`, `event_flags_set`, `event_flags_clear`, `event_flags_get` | Initialize or atomically change/get the bitmask. |
| `event_flags_try_take_any`, `event_flags_try_take_all` | Consume matching flags; all mode requires every requested bit. |
| `event_flags_wait_any`, `event_flags_wait_all` | Yield-based polling waits for one or all requested flags. |
| `event_wait_group_*` | Condvar-backed blocking group, available only with `ENABLE_CONDVAR=1`. |

</details>

These declarations are verified in `usr/include/sys/event.h`.
The wait API's [scheduler](../glossary.md#scheduler) implementation is outside the permitted sources
and is **Needs verification**.

### Typed message channels

Typed channels combine an SPSC ring with event flags or a condition wait
group. Capacity rules match `SPSC_DEFINE`.

| API | Verified behavior |
|---|---|
| `MSG_CHANNEL_DEFINE`, `MSG_CHANNEL_INIT` | Defines a fixed yield-based channel. |
| `msg_try_send`, `msg_try_recv` | Return `0` or `-EAGAIN`. |
| `msg_begin_send`, `msg_end_send` | Zero-copy send steps. |
| `msg_begin_recv`, `msg_end_recv` | Zero-copy receive steps. |
| `msg_send`, `msg_recv` | Yield until a send or receive succeeds. |
| `MSG_COND_CHANNEL_*`, `msg_cond_*` | Condvar-backed channel APIs, gated by `ENABLE_CONDVAR=1`. |

The declarations are verified in `usr/include/sys/ipc.h`.

**Previous:** [Chapter 4: Application Development](../guide/App-Development.md) |
**Next:** [Chapter 6: Internals & Architecture](../internals/Architecture.md)
