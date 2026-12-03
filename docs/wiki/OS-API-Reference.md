# Chapter 5: OS API & Driver Reference

KokoOS exposes a minimal, deterministic Unix/POSIX surface across `usr/include/` and `kernel/include/`, backed by static tables and zero heap allocation.

---

## 1. POSIX / Unix File I/O & Time (`fs/file.c`)

File descriptors `0` (`STDIN_FILENO`), `1` (`STDOUT_FILENO`), and `2` (`STDERR_FILENO`) are pre-bound at boot by `fs_init()` (`INIT_FS`) to `/dev/tty0`. Calls to `open()` allocate slots `3 .. MAX_FILES - 1` and require a `"/dev/"` path prefix.

| Header        | Function                | Signature                                             | Return Value & `errno`                                                                    |
| ------------- | ----------------------- | ----------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `fcntl.h`     | `open` (`sys_open`)     | `int open(const char *path, int flags)`               | Returns `fd >= 3` on success; `-1` on error (`ENOENT`, `ENOMEM`, or driver `-rc`).        |
| `unistd.h`    | `read` (`sys_read`)     | `long read(int fd, void *buf, size_t count)`          | Returns bytes read `>= 0`; `-1` on error (`EINVAL`, `ENOSYS`, or driver `-n`).            |
| `unistd.h`    | `write` (`sys_write`)   | `long write(int fd, const void *buf, size_t count)`   | Returns bytes written `>= 0`; `-1` on error (`EINVAL`, `ENOSYS`, or driver `-n`).         |
| `unistd.h`    | `close` (`sys_close`)   | `int close(int fd)`                                   | Returns `0` on success; `-1` (`EINVAL`) if `fd` is invalid/unused.                        |
| `sys/ioctl.h` | `ioctl` (`sys_ioctl`)   | `int ioctl(int fd, unsigned long request, void *arg)` | Returns driver `rc >= 0` on success; `-1` on error (`EINVAL`, `ENOSYS`, or driver `-rc`). |
| `unistd.h`    | `sleep` (`sys_sleep`)   | `unsigned int sleep(unsigned int seconds)`            | Sleeps `seconds * TICK_HZ` ticks; returns `0`.                                            |
| `unistd.h`    | `usleep` (`sys_usleep`) | `int usleep(uint32_t usec)`                           | Sleeps `(usec * TICK_HZ) / 1000000` ticks (minimum `1` tick if `usec > 0`); returns `0`.  |

**Flags (`fcntl.h`)**: `O_RDONLY` (`0x0000`), `O_WRONLY` (`0x0001`), `O_RDWR` (`0x0002`), `O_NONBLOCK` (`0x0800`).

> [!NOTE]
> On `TARGET_HOST=1`, `open`/`read`/`write`/`close`/`ioctl`/`sleep`/`usleep` are `static inline` wrappers in `usr/include/` forwarding to `sys_*` so they do not collide with glibc symbols during host linking. On `!TARGET_HOST`, `fs/file.c` also exports strong symbol aliases.

---

## 2. Minimal Freestanding `libc` (`lib/libc/`)

Zero-heap implementations mapped via macros in `usr/include/`:

| Header     | Functions                                                                        | Notes                                                                                                                                                        |
| ---------- | -------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `stdio.h`  | `printf`, `snprintf`, `vsnprintf`, `puts`                                        | Mapped to `os_*`. Supports `%c`, `%s`, `%d`, `%i`, `%u`, `%x`, `%X`, `%p`, width, `0`-padding, and `l` modifier. `printf` / `puts` write to `STDOUT_FILENO`. |
| `string.h` | `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`, `strchr` | Mapped to `os_*`.                                                                                                                                            |
| `stdlib.h` | `strtol`                                                                         | Mapped to `os_strtol(str, endptr, base)`.                                                                                                                    |

---

## 3. POSIX Threads, Sync & Per-Task `errno` (`kernel/include/pthread.h`, `errno.h`)

`pthread_t` is a `uint16_t` index into the static `tasks[MAX_TASKS]` pool. All `pthread_*` functions return `0` on success or a **positive** `errno` code (`EINVAL`, `ENOMEM`, `EBUSY`, `EPERM`, `EAGAIN`, `ETIMEDOUT`).

### Threads & Attributes

- **Lifecycle**: `pthread_create`, `pthread_exit`, `pthread_join`, `pthread_detach`, `pthread_self`, `pthread_yield`.
- **Attributes**:
  - `pthread_attr_init(&attr)` / `pthread_attr_destroy(&attr)`
  - `pthread_attr_setstack(&attr, addr, size)` / `pthread_attr_setstacksize(&attr, size)`
  - `pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE | PTHREAD_CREATE_DETACHED)`
  - `pthread_attr_setpriority(&attr, priority)` — `0` is highest; `MAX_PRIORITIES - 1` is reserved for idle.

### Mutexes & Condition Variables

- **Mutexes**: `pthread_mutex_init`, `pthread_mutex_destroy`, `pthread_mutex_lock`, `pthread_mutex_trylock`, `pthread_mutex_unlock` (or static `PTHREAD_MUTEX_INITIALIZER`). When `MUTEX_PRIORITY_INHERIT=1`, holding a mutex temporarily boosts the owner's priority to match the highest-priority waiter.
- **Condition Variables**: `pthread_cond_init`, `pthread_cond_destroy`, `pthread_cond_wait`, `pthread_cond_signal`, `pthread_cond_broadcast` (or static `PTHREAD_COND_INITIALIZER`).

### Per-Task `errno` (`kernel/include/errno.h`)

`errno` expands to `(*errno_location())`, which points to `task_errno` inside the calling task's `task_t` (or a fallback global before `sched_start()`). Defined codes: `EPERM` (1), `ENOENT` (2), `EIO` (5), `EAGAIN` (11), `ENOMEM` (12), `EACCES` (13), `EBUSY` (16), `EINVAL` (22), `ENOSYS` (38), `ETIMEDOUT` (110).

---

## 4. Authoring a Static Device Driver (`usr/include/sys/device.h`)

Drivers register a `device_t` in the `.devices` ELF section using `DEVICE_DEFINE(...)`.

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

### Example (`drivers/tty.c`)

```c
#include <sys/device.h>

static long sensor_read(void *ctx, void *buf, size_t count)
{
    (void)ctx;
    if (!buf || count == 0) {
        return -EINVAL;
    }
    return 0;
}

static const file_ops_t sensor_ops = {
    .read = sensor_read,
};

DEVICE_DEFINE(
    .name = "sensor0",  /* Opened via open("/dev/sensor0", O_RDONLY) */
    .ops  = &sensor_ops,
    .ctx  = NULL
);
```

---

**Previous:** [Chapter 4: Application Development](./App-Development.md) | **Next:** [Chapter 6: Porting & Hardware Acceleration](./Porting-and-Hardware-Accel.md)
