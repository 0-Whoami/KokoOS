# OS API Reference

## POSIX / Unix File I/O (`fcntl.h`, `unistd.h`, `sys/ioctl.h`)

| Header | Functions / Macros |
|--------|--------------------|
| `fcntl.h` | `open(path, flags)`, `O_RDONLY`, `O_WRONLY`, `O_RDWR`, `O_NONBLOCK` |
| `unistd.h` | `read(fd, buf, count)`, `write(fd, buf, count)`, `close(fd)`, `sleep(sec)`, `usleep(usec)`, `STDIN_FILENO` (0), `STDOUT_FILENO` (1), `STDERR_FILENO` (2) |
| `sys/ioctl.h` | `ioctl(fd, request, arg)` |

File descriptors `0`, `1`, and `2` are pre-bound at boot by `fs_init()` to `/dev/tty0`. Up to `MAX_FILES` simultaneous descriptors are supported statically.

## Minimal C Library (`lib/libc/`)

- `stdio.h`: `printf`, `snprintf`, `vsnprintf`, `puts` (supports `%c`, `%s`, `%d`, `%i`, `%u`, `%x`, `%X`, `%p`, width, `0`-pad, `l` modifier; zero heap usage).
- `string.h`: `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`, `strchr`.
- `stdlib.h`: `strtol`.

## Threading & Synchronization (`pthread.h`, `errno.h`)

- **Threads**: `pthread_create`, `pthread_exit`, `pthread_join`, `pthread_detach`, `pthread_self`, `pthread_yield`.
- **Attributes**: `pthread_attr_init`, `pthread_attr_destroy`, `pthread_attr_setstack`, `pthread_attr_setstacksize`, `pthread_attr_setdetachstate`, `pthread_attr_setpriority`.
- **Mutexes**: `pthread_mutex_init`, `pthread_mutex_destroy`, `pthread_mutex_lock`, `pthread_mutex_trylock`, `pthread_mutex_unlock` (priority inheritance enabled via `MUTEX_PRIORITY_INHERIT=1`).
- **Condition Variables**: `pthread_cond_init`, `pthread_cond_destroy`, `pthread_cond_wait`, `pthread_cond_signal`, `pthread_cond_broadcast`.
- **Per-Task `errno`**: `errno` resolves to `(*errno_location())` stored inside each `task_t`.

## Authoring a Static Device Driver (`sys/device.h`)

```c
#include <sys/device.h>

static long my_read(void *ctx, void *buf, size_t count) { /* ... */ }
static long my_write(void *ctx, const void *buf, size_t count) { /* ... */ }

static const file_ops_t my_ops = {
    .read  = my_read,
    .write = my_write,
};

DEVICE_DEFINE(
    .name = "sensor0",   /* Accessible via open("/dev/sensor0", O_RDONLY) */
    .ops  = &my_ops,
    .ctx  = NULL
);
```
