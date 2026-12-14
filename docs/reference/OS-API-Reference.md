# OS APIs and drivers

The operating-system API exposes a compact device I/O layer, task
synchronization, inter-task communication, and a freestanding C library.
KokoOS does not implement a general filesystem or an inode tree. A
[file descriptor](../glossary.md#file-descriptor) identifies a statically
registered [device](../glossary.md#device), and every I/O operation eventually
calls a [driver callback](../glossary.md#driver-callback).

The public declarations are under `usr/include/`. Their implementations are
in `fs/file.c`, `drivers/`, `lib/libc/`, and `kernel/src/`.

## I/O architecture

<figure>
  <img src="../assets/device-io-flow.svg"
       alt="An application calls open, read, write, close, or ioctl; fs/file.c resolves a name or descriptor and invokes the registered device callback."
       width="720">
  <figcaption>Descriptor and callback path for KokoOS device I/O.</figcaption>
</figure>

The I/O path has four objects:

1. `device_t` describes a named device and its operation table.
2. `file_ops_t` contains the callback functions.
3. The descriptor table maps integer descriptors to devices and optional flags.
4. The driver context is an opaque pointer passed unchanged to every callback.

The device table is linker-generated. `DEVICE_DEFINE*` places a `device_t` in
`.devices`. `device_find()` scans the half-open range
`[__start_devices, __stop_devices)`, compares names exactly, and returns the
first match.

The descriptor path is:

1. `sys_open()` validates `/dev/<name>`.
2. `device_find()` resolves the name.
3. An unused slot from 3 to `MAX_FILES - 1` is selected.
4. The optional open callback receives the device context and flags.
5. The device and optional flags are stored in the descriptor table.
6. Later read, write, close, and ioctl calls resolve the descriptor and invoke
   the matching callback.

The API uses a consistent callback convention: a non-negative callback result
is success. A negative result is a negative errno value and is converted to
`-1` with a positive `errno`.

## Device registration

`usr/include/sys/device.h` defines:

```c
typedef struct file_ops {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;

typedef struct device {
    const char       *name;
    const file_ops_t *ops;
    void             *ctx;
} device_t;
```

| Field | Purpose | Ownership |
|---|---|---|
| `name` | Name after `/dev/`, for example `tty0` | Driver supplies a stable string |
| `ops` | Callback table; must be non-null for usable devices | Static operation table |
| `ctx` | Driver state or hardware identity | Driver owns lifetime |

`DEVICE_DEFINE_WITH_OPS()` creates a static `file_ops_t` and `device_t` in
`.devices`. `DEVICE_DEFINE_SIMPLE()` creates a stateless read/write device
with null open, close, and ioctl callbacks. `DEVICE_DEFINE()` allows a caller
to provide a fully designated `device_t`.

The macros use `__COUNTER__` for unique symbols, `used` and `retain`
attributes when available, and alignment matching `device_t`. The linker
script must keep `.devices`; otherwise the registration can be discarded.

The console registration is in [`drivers/tty.c`](../../drivers/tty.c):

- `tty0` has static read and write callbacks;
- host builds call `host_tty_read()` and `host_tty_write()`;
- ARM builds write to UART0 data register `0x40004000`;
- ARM writes poll flag register `0x40004018` bit 5 before each byte;
- ARM receive is unimplemented and returns zero.

The host implementation is in
[`drivers/tty_host.c`](../../drivers/tty_host.c). It delegates to host
descriptor 0 for input and descriptor 1 for output.

## Descriptor state

`fs/file.c` selects one of three descriptor representations at compile time.

| Configuration | Storage | Behavior |
|---|---|---|
| `MAX_FILES == 0` | `tty0_cached` only | 0-2 resolve to cached `tty0`; `open()` always fails |
| `MAX_FILES > 0`, access check disabled | `fd_devs[MAX_FILES]` | Each slot stores one device pointer |
| `MAX_FILES > 0`, access check enabled | `fd_table[MAX_FILES]` | Each slot stores device pointer and open flags |

`tty0_cached` is a static pointer initialized on the first stdio lookup. It
does not own the device; the linker table owns the `device_t`. It is accessed
without a lock because it is only populated with the same immutable device
pointer.

When access checking is enabled, `file_desc_t` contains:

| Field | Type | Purpose |
|---|---|---|
| `dev` | `const device_t *` | Backing device, or null when free |
| `flags` | `uint16_t` | Open flags used for read/write mode checks |

`fd_slot_dev()` and `fd_slot_set()` isolate the representation difference.
The descriptor table is global static state. Calls are not synchronized by
`fs/file.c`; concurrent operations on the same descriptor are the caller's
responsibility.

### Standard descriptors

When `MAX_FILES > 0`, `fs_init()` runs in `.init_3`:

1. clear every descriptor slot;
2. find `tty0`;
3. bind descriptor 0 to `tty0` with `O_RDONLY`;
4. bind descriptors 1 and 2 to `tty0` with `O_WRONLY`.

If `MAX_FILES` is less than three, only the available standard descriptors
are initialized. If `tty0` is absent or has no operation table, the slots
remain free.

When `MAX_FILES == 0`, no descriptor table exists. Descriptors 0-2 resolve
to cached `tty0` on demand. A read from descriptor 0 and writes to 1 or 2
are permitted by the access-check path, but `open()` is unavailable.

## File operations

The public wrappers are declared in `usr/include/fcntl.h`,
`usr/include/unistd.h`, and `usr/include/sys/ioctl.h`.

| Operation | Implementation | Success | Error behavior |
|---|---|---|---|
| `open(path, flags)` | `sys_open()` | Descriptor in `[3, MAX_FILES-1]` | `-1`, positive `errno` |
| `read(fd, buf, count)` | `sys_read()` | Bytes read, including zero | `-1`, positive `errno` |
| `write(fd, buf, count)` | `sys_write()` | Bytes written | `-1`, positive `errno` |
| `close(fd)` | `sys_close()` | Zero | `-1`, positive `errno` |
| `ioctl(fd, request, arg)` | `sys_ioctl()` | Non-negative callback result | `-1`, positive `errno` |

`sys_open()` rejects paths that are null or do not begin with `/dev/`. It
also rejects unknown devices and devices with no operation table. It scans
slots 3 upward, so 0-2 remain reserved. The open callback runs before the
slot is committed; a negative callback result leaves the slot free.

`sys_read()` and `sys_write()` resolve the descriptor, enforce optional
access mode, verify that the callback exists, and translate negative callback
results. `sys_close()` invokes an optional close callback, ignores its return
value, and releases the slot. `sys_ioctl()` forwards the request and argument
without interpreting the payload.

The following errors are explicitly implemented:

- `ENOENT`: invalid path, unknown device, or missing operation table;
- `ENOMEM`: no descriptor slot or descriptor-free build;
- `EINVAL`: invalid or unopened descriptor;
- `ENOSYS`: missing callback;
- `EBADF`: access-check mismatch;
- driver-defined positive errno: negative callback result magnitude.

When `MAX_FILES == 0`, `sys_close()` is allowed for 0-2 but does not release
storage. `sys_close()` for descriptor 3 or higher fails with `EINVAL`.

## ioctl encoding

`IOCTL_CMD_SIZE()` packs an unsigned-long request into a 32-bit field:

| Bits | Field | Width | Meaning |
|---|---|---:|---|
| 31-30 | direction | 2 | none, write, read, or read/write |
| 29-16 | payload size | 14 | bytes, maximum 16383 |
| 15-8 | group | 8 | driver or subsystem identifier |
| 7-0 | command | 8 | command number |

The macros mask values rather than rejecting out-of-range inputs. A group,
command, direction, or size outside the field width is truncated. The
filesystem layer does not validate direction or size; the driver decides how
to interpret the request and argument.

`IOCTL_IO`, `IOCTL_IOW`, `IOCTL_IOR`, and `IOCTL_IOWR` provide common request
shapes. `IOCTL_DIR`, `IOCTL_SIZE`, `IOCTL_GROUP`, and `IOCTL_NUM` extract
fields.

## Sleep wrappers

`sys_sleep()` converts seconds to ticks and calls `sched_sleep_ticks()`.
Overflow clamps the tick count to `UINT32_MAX`. The returned value is always
zero, so it does not report interrupted sleep.

`sys_usleep()` separates seconds and microseconds to avoid 64-bit division
on freestanding ARM. It uses different multiplication forms based on
`TICK_HZ` to avoid overflow. A positive sub-tick delay is clamped to one tick.
The function always returns zero.

## Freestanding C library

The library is intentionally small. It avoids a hosted runtime and uses no
heap. The public `os_*` names are in `usr/include/stdio.h`,
`usr/include/string.h`, and `usr/include/stdlib.h`.

### Formatting state

`fmt_out_t` in `lib/libc/stdio.c` tracks formatter output:

| Field | Type | Purpose |
|---|---|---|
| `buf` | `char *` | Destination or streaming chunk buffer |
| `cap` | `size_t` | Buffer capacity |
| `pos` | `size_t` | Current streaming chunk position |
| `len` | `size_t` | Total formatted characters, not clamped |
| `stream_fd` | `int` | Output descriptor, or -1 for bounded output |

`os_vsnprintf()` initializes bounded mode. `os_snprintf()` supplies the
variadic arguments. `fmt_core()` emits characters, numbers, strings, and
pointers.

For bounded output:

- a non-null buffer with positive size is always NUL-terminated;
- the terminator is written at `min(len, cap - 1)`;
- the return value is the number of characters that would have been written;
- truncation does not change the return value.

For streaming output, `os_printf()` uses a `PRINTF_BUF_SIZE` stack buffer.
Full chunks are sent to `STDOUT_FILENO`. `os_puts()` writes the string and a
newline. Both functions ignore `sys_write()` failures and return the formatted
length.

Supported conversions are:

- `%c`, `%s`, `%d`, `%i`, `%u`, `%x`, `%X`, `%p`, and `%%`;
- decimal field width;
- zero padding;
- `l` and `ll` modifiers when `ENABLE_PRINTF_64` is enabled.

Unsupported conversions are emitted as a literal `%` followed by the
unsupported character. A null string renders as `"(null)"`.

### Memory and string functions

`lib/libc/string.c` implements `os_memcpy`, `os_memmove`, `os_memset`,
`os_memcmp`, `os_strlen`, `os_strcmp`, `os_strncmp`, and `os_strchr`.

The implementation uses machine-word copies when alignment permits:

- targets with hardware unaligned access can copy word-sized units directly;
- other targets align both pointers first and require matching alignment;
- `os_memmove()` copies backward when destination starts above source;
- `os_memcmp()` compares unsigned bytes and returns their difference at the
  first mismatch.

`os_memcpy()` requires non-overlapping ranges. `os_memmove()` supports
overlap. `os_strchr(s, 0)` returns the terminating NUL. String comparison
uses unsigned-char ordering.

`os_strtol()` is implemented in [`lib/libc/stdlib.c`](../../lib/libc/stdlib.c).
It skips ASCII whitespace, accepts an optional sign, and supports base 0,
base 16, and decimal digits with `a`-`f`. It does not report overflow or
clamp a result.

### Standard aliases

On bare-metal builds, `string.c`, `fs/file.c`, and `fs/aliases.c` expose
standard names as aliases:

- `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`,
  `strchr`;
- `open`, `read`, `write`, `close`, `ioctl`, `sleep`, `usleep`.

The aliases are omitted on `TARGET_HOST` to avoid collisions with the host C
library. Applications should use `os_*` names where portability to the host
is required.

The library does not provide heap allocation, dynamic formatting, locale,
thread-local runtime state, or a complete standard C library. It is a
freestanding subset selected for KokoOS's fixed-memory model.

## Thread and synchronization API

The kernel thread API is implemented in `kernel/src/pthread.c`. It is backed
by KokoOS task slots, not host pthreads.

`pthread_create()` requires a dynamic task pool entry. With
`MAX_DYNAMIC_TASKS == 0`, it returns `EAGAIN`. Attributes control stack,
priority, and detach state. The default priority is 16 when
`MAX_PRIORITIES > 17`, otherwise `MAX_PRIORITIES / 2`.

`pthread_mutex_t` is a five-byte object containing owner, wait queue
endpoints, lock state, and type. Locking rechecks ownership after wakeup
because wakeup does not transfer ownership. `pthread_cond_wait()` releases
the owned mutex, queues the task, blocks, and reacquires the mutex.

The exact scheduler and synchronization model is documented in
[Scheduler and synchronization](../../kernel/docs/scheduler-and-sync.md).

## Inter-task communication

`usr/include/sys/spsc.h` provides a single-producer/single-consumer queue.
The producer owns `head`; the consumer owns `tail`. Release/acquire memory
ordering publishes data and observes it. The API is not safe for multiple
producers or consumers.

`usr/include/sys/event.h` provides:

- `event_flags_t`, a 32-bit atomic bitmask with yield-based waits;
- `event_wait_group_t`, a mutex-and-condition-variable wait model when
  `ENABLE_CONDVAR` is enabled.

`usr/include/sys/ipc.h` builds typed channels from SPSC storage and events.
The channel is fixed-capacity and requires exactly one producer and one
consumer. Blocking send and receive loops retry on `EAGAIN`.

**Previous:** [Application development](../guide/App-Development.md) |
**Next:** [Porting and hardware acceleration](../internals/Porting-and-Hardware-Accel.md)
