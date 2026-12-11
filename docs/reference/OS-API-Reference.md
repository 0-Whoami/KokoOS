# Chapter 5: OS API & Driver Reference

KokoOS exposes a minimal, deterministic Unix/POSIX surface across `usr/include/` and `kernel/include/`, backed by static tables, compile-time IPC headers, and zero heap allocation.

---

## 1. POSIX / Unix File I/O, `ioctl` & Time (`fs/file.c`, `usr/include/sys/ioctl.h`)

- **Standard mode (`MAX_FILES > 0`)**: File descriptors `0` (`STDIN_FILENO`), `1` (`STDOUT_FILENO`), and `2` (`STDERR_FILENO`) are pre-bound at boot by `fs_init()` (`INIT_FS`) to `/dev/tty0`. Calls to `open()` allocate slots `3 .. MAX_FILES - 1` and require a `"/dev/"` path prefix. When `ENABLE_FD_ACCESS_CHECK=0` (default), `fd_devs[MAX_FILES]` stores device pointers only; when `ENABLE_FD_ACCESS_CHECK=1`, `fd_table[MAX_FILES]` stores open flags and `sys_read()`/`sys_write()` reject mismatched `O_RDONLY`/`O_WRONLY` descriptors with `EBADF`.
- **Zero-RAM mode (`MAX_FILES == 0`)**: Descriptor tables and `fs_init()` are omitted (`0` bytes `.bss`). `fd` `0..2` resolve directly to a cached `tty0` device pointer (looked up once via `device_find("tty0")`), `sys_open()` fails with `errno = ENOMEM`, and any other `fd` fails with `errno = EINVAL`.

| Header        | Function                | Signature                                             | Return Value & `errno`                                                                    |
| ------------- | ----------------------- | ----------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `fcntl.h`     | `open` (`sys_open`)     | `int open(const char *path, int flags)`               | Returns `fd >= 3` on success; `-1` on error (`ENOENT`, `ENOMEM`, or driver `-rc`).        |
| `unistd.h`    | `read` (`sys_read`)     | `long read(int fd, void *buf, size_t count)`          | Returns bytes read `>= 0`; `-1` on error (`EINVAL`, `EBADF`, `ENOSYS`, or driver `-n`).   |
| `unistd.h`    | `write` (`sys_write`)   | `long write(int fd, const void *buf, size_t count)`   | Returns bytes written `>= 0`; `-1` on error (`EINVAL`, `EBADF`, `ENOSYS`, or driver `-n`). |
| `unistd.h`    | `close` (`sys_close`)   | `int close(int fd)`                                   | Returns `0` on success; `-1` (`EINVAL`) if `fd` is invalid/unused.                        |
| `sys/ioctl.h` | `ioctl` (`sys_ioctl`)   | `int ioctl(int fd, unsigned long request, void *arg)` | Returns driver `rc >= 0` on success; `-1` on error (`EINVAL`, `ENOSYS`, or driver `-rc`). |
| `unistd.h`    | `sleep` (`sys_sleep`)   | `unsigned int sleep(unsigned int seconds)`            | Sleeps `seconds * TICK_HZ` ticks (clamped to `UINT32_MAX`); returns `0`.                  |
| `unistd.h`    | `usleep` (`sys_usleep`) | `int usleep(uint32_t usec)`                           | Splits seconds and remainder microseconds to convert `usec` to ticks without 64-bit division or overflow (minimum `1` tick if `usec > 0`); returns `0`. |

**Flags (`fcntl.h`)**: `O_RDONLY` (`0x0000`), `O_WRONLY` (`0x0001`), `O_RDWR` (`0x0002`), `O_NONBLOCK` (`0x0800`).

### `ioctl` Command Encoding (`usr/include/sys/ioctl.h`)

32-bit `ioctl` commands encode direction (`[31:30]`), argument size (`[29:16]`), driver group (`[15:8]`), and command number (`[7:0]`):

- **Directions**: `IOCTL_DIR_NONE` (`0u`), `IOCTL_DIR_WRITE` (`1u`), `IOCTL_DIR_READ` (`2u`), `IOCTL_DIR_RW` (`3u`).
- **Builders**: `IOCTL_CMD_SIZE(dir, group, num, size)`, `IOCTL_CMD(dir, group, num)`, `IOCTL_IO(group, num)`, `IOCTL_IOW(group, num, type)`, `IOCTL_IOR(group, num, type)`, `IOCTL_IOWR(group, num, type)`.
- **Decoders**: `IOCTL_DIR(cmd)`, `IOCTL_SIZE(cmd)`, `IOCTL_GROUP(cmd)`, `IOCTL_NUM(cmd)`.
- **Call helper**: `ioctl_call(fd, cmd, arg)` forwards directly to `sys_ioctl((fd), (unsigned long)(cmd), (arg))`.

> [!NOTE]
> On `TARGET_HOST=1`, `open`/`read`/`write`/`close`/`ioctl`/`sleep`/`usleep` are `static inline` wrappers in `usr/include/` forwarding to `sys_*` so they do not collide with glibc symbols during host linking. On `!TARGET_HOST`, `fs/file.c` also exports strong symbol aliases.

---

## 2. Minimal Freestanding `libc` (`lib/libc/`)

Zero-heap implementations mapped via macros in `usr/include/`:

| Header     | Functions                                                                        | Notes                                                                                                                                                                                 |
| ---------- | -------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `stdio.h`  | `printf`, `snprintf`, `vsnprintf`, `puts`                                        | Mapped to `os_*`. Supports `%c`, `%s`, `%d`, `%i`, `%u`, `%x`, `%X`, `%p`, width, and `0`-padding. When `ENABLE_PRINTF_64=1`, enables 64-bit formatting and `l`/`ll` length modifiers; when `0`, restricts integers to 32-bit (`FMT_TMP_SIZE=11` vs `21`) and still consumes single `l` modifiers. `os_printf()` streams via `PRINTF_BUF_SIZE` stack chunks (no truncation); `os_puts()` writes directly to `STDOUT_FILENO`. |
| `string.h` | `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`, `strchr` | Mapped to `os_*`. `memcpy`/`memset`/`memmove`/`memcmp` use machine-word (`uintptr_t`) loops (`uword_t` on unaligned-capable targets). |
| `stdlib.h` | `strtol`                                                                         | Mapped to `os_strtol(str, endptr, base)`.                                                                                                                                             |

---

## 3. POSIX Threads, Sync & Per-Task `errno` (`kernel/include/pthread.h`, `errno.h`)

`pthread_t` is a `uint16_t` slot ID into `task_slots[MAX_TASKS]` (`1..MAX_TASKS-1` for user tasks). All `pthread_*` functions return `0` on success or a **positive** `errno` code (`EINVAL`, `EBUSY`, `EPERM`, `EAGAIN`, `ENOSYS`).

### Threads & Attributes

- **Lifecycle**: `pthread_create` (uses `dyn_tasks[MAX_DYNAMIC_TASKS]`; returns `EAGAIN` if `MAX_DYNAMIC_TASKS == 0`), `pthread_exit`, `pthread_join` (returns `ENOSYS` if `ENABLE_TASK_JOIN=0`), `pthread_detach`, `pthread_self`, `pthread_yield`.
- **Attributes**:
  - `pthread_attr_init(&attr)` / `pthread_attr_destroy(&attr)`
  - `pthread_attr_setstack(&attr, addr, size)` / `pthread_attr_setstacksize(&attr, size)`
  - `pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE | PTHREAD_CREATE_DETACHED)`
  - `pthread_attr_setpriority(&attr, priority)` — `0` is highest; `MAX_PRIORITIES - 1` is reserved for idle.

### Mutexes & Condition Variables

- **Mutexes (`sizeof(pthread_mutex_t) == 5`)**: `pthread_mutex_init`, `pthread_mutex_destroy`, `pthread_mutex_lock`, `pthread_mutex_trylock`, `pthread_mutex_unlock` (or static `PTHREAD_MUTEX_INITIALIZER`). When `MUTEX_PRIORITY_INHERIT=1`, holding a mutex temporarily boosts the owner's priority to match the highest-priority waiter.
- **Condition Variables (`sizeof(pthread_cond_t) == 2`, gated by `ENABLE_CONDVAR=1`)**: `pthread_cond_init`, `pthread_cond_destroy`, `pthread_cond_wait`, `pthread_cond_signal`, `pthread_cond_broadcast` (or static `PTHREAD_COND_INITIALIZER`).

### Per-Task `errno` (`kernel/include/errno.h`)

`errno` expands to `(*errno_location())`, pointing to `task_errno` inside the calling task's `task_t` when `ENABLE_TASK_ERRNO=1` (or a shared `boot_errno` before `sched_start()` / when `ENABLE_TASK_ERRNO=0`). Defined codes: `EPERM` (1), `ENOENT` (2), `EIO` (5), `EBADF` (9), `EAGAIN` (11), `ENOMEM` (12), `EACCES` (13), `EBUSY` (16), `EINVAL` (22), `ENOSYS` (38), `ETIMEDOUT` (110).

---

## 4. Authoring a Static Device Driver (`usr/include/sys/device.h`)

Drivers register a `device_t` in the `.devices` ELF section using `DEVICE_DEFINE(...)`, `DEVICE_DEFINE_WITH_OPS(...)`, or `DEVICE_DEFINE_SIMPLE(...)`.

### `file_ops_t` Contract

```c
typedef struct file_ops {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;
```

- Any unused callback may be `NULL` (`sys_read`/`sys_write`/`sys_ioctl` return `-1` with `errno = ENOSYS` if called).
- **Return convention**: Return `>= 0` on success (e.g., byte count for `read`/`write`, `0` for `open`/`close`/`ioctl`), or **negative `-errno`** (e.g., `-EIO`, `-EINVAL`) on failure. `fs/file.c` automatically sets `errno = -rc` and returns `-1` to the caller.

### Registration Macros

| Macro | Purpose |
|-------|---------|
| `DEVICE_DEFINE(...)` | Places a raw `device_t` designated initializer in `.devices`. |
| `DEVICE_OPS(...)` | Designated initializer helper for `file_ops_t`; omitted handlers default to `NULL`. |
| `DEVICE_DEFINE_WITH_OPS(dev_name, dev_ctx, ...)` | Defines both the `static const file_ops_t` table and `device_t` together in one call. |
| `DEVICE_DEFINE_SIMPLE(dev_name, read_fn, write_fn)` | Defines a stateless read/write device (`ctx = NULL`, `open`/`close`/`ioctl = NULL`), as used by `drivers/tty.c` (`DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);`). |

### Example (`DEVICE_DEFINE_WITH_OPS`)

```c
#include <errno.h>
#include <sys/device.h>

static long sensor_read(void *ctx, void *buf, size_t count)
{
    (void)ctx;
    if (!buf || count == 0) {
        return -EINVAL;
    }
    return 0;
}

DEVICE_DEFINE_WITH_OPS("sensor0", NULL, .read = sensor_read);
```

---

## 5. Lock-Free SPSC Rings, Event Flags & IPC Channels

Three header-only modules under `usr/include/sys/` provide zero-heap, compile-time-sized inter-task communication:

### `usr/include/sys/spsc.h` (Single-Producer Single-Consumer Rings)

- **Typed queue (`SPSC_DEFINE(name, elem_type, cap_pow2)`)**: Compile-time `_Static_assert` enforces `cap_pow2` is a power of 2 in `[2, 2^31]`. Automatically selects `uint16_t` indices (`4` B metadata) when `cap_pow2 <= 32768u`, else `uint32_t`.
  - Init / state: `SPSC_INIT`, `SPSC_CAPACITY(q)`, `spsc_reset(q)`, `spsc_count(q)`, `spsc_empty(q)`, `spsc_full(q)`.
  - Copy API: `spsc_push(q, val)` and `spsc_pop(q, out_ptr)` (return `0` on success or `-EAGAIN`).
  - Zero-copy API: `spsc_write_slot(q)` / `spsc_write_commit(q)` and `spsc_read_slot(q)` / `spsc_read_commit(q)`.
- **Byte stream (`spsc_ring_t`)**: `spsc_ring_init(r, buf, cap_pow2)` (`0` or `-EINVAL`), `spsc_ring_avail(r)`, `spsc_ring_free(r)`, `spsc_ring_write(r, data, len)`, `spsc_ring_read(r, out, len)`.

### `usr/include/sys/event.h` (Event Flags & Blocking Wait Groups)

- **Lock-free 4-byte `event_flags_t`** (`EVENT_FLAGS_INIT`):
  - `event_flags_init(ev)`, `event_flags_set(ev, mask)`, `event_flags_clear(ev, mask)`, `event_flags_get(ev)`
  - `event_flags_try_take_any(ev, mask)` / `event_flags_try_take_all(ev, mask)` (atomic CAS consume)
  - `event_flags_wait_any(ev, mask)` / `event_flags_wait_all(ev, mask)` (polls with `pthread_yield()`)
- **Blocking 12-byte `event_wait_group_t`** (`#if ENABLE_CONDVAR`, `EVENT_WAIT_GROUP_INIT`):
  - Combines `uint32_t bits`, 5-byte `pthread_mutex_t`, and 2-byte `pthread_cond_t` (`12` bytes total).
  - `event_wait_group_init/destroy/set/clear/get/wait_any/wait_all`.

### `usr/include/sys/ipc.h` (Typed Message Channels)

- **Yield-based channel (`MSG_CHANNEL_DEFINE(name, msg_type, cap_pow2)`, `MSG_CHANNEL_INIT`)**: Combines `SPSC_DEFINE` + `event_flags_t` (`MSG_EVENT_DATA`, `MSG_EVENT_SPACE`).
  - `MSG_CHANNEL_CAPACITY(ch)`, `msg_reset(ch)`, `msg_count(ch)`, `msg_empty(ch)`, `msg_full(ch)`
  - Non-blocking: `msg_try_send(ch, msg)`, `msg_try_recv(ch, out_ptr)` (`0` or `-EAGAIN`)
  - Zero-copy: `msg_begin_send(ch)`, `msg_end_send(ch)`, `msg_begin_recv(ch)`, `msg_end_recv(ch)`
  - Blocking: `msg_send(ch, msg)`, `msg_recv(ch, out_ptr)`
- **Condvar-backed channel (`#if ENABLE_CONDVAR`)**: `MSG_COND_CHANNEL_DEFINE(name, msg_type, cap_pow2)`, `MSG_COND_CHANNEL_INIT`, `msg_cond_init(ch)`, `msg_cond_destroy(ch)`, `msg_cond_try_send`, `msg_cond_try_recv`, `msg_cond_send`, `msg_cond_recv`.
