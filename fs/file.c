/**
 * @file fs/file.c
 * @brief Device-backed file descriptor table and POSIX I/O system call layer.
 */

#include "config_defaults.h"
#include "errno.h"
#include "fcntl.h"
#include "sched.h"
#include "string.h"
#include "sys/device.h"
#include "sys/init.h"
#include "sys/ioctl.h"
#include "unistd.h"

_Static_assert(MAX_FILES >= 0, "MAX_FILES must be non-negative");
_Static_assert((O_RDONLY | O_WRONLY | O_RDWR | O_NONBLOCK) <= 0xFFFFu,
               "O_* flags must fit in uint16_t");

/** @brief Linker-defined start of the registered `.devices` section table. */
extern const device_t __start_devices[];
/** @brief Linker-defined end (one past last) of the `.devices` section table. */
extern const device_t __stop_devices[];

#if MAX_FILES == 0
/** @brief Cached `"tty0"` device descriptor populated on first stdio lookup. */
static const device_t *tty0_cached;
#elif ENABLE_FD_ACCESS_CHECK
/**
 * @brief Open file descriptor entry associating a device driver with mode flags.
 */
typedef struct {
    const device_t *dev;   /**< Backing device descriptor, or `NULL` if slot is free. */
    uint16_t        flags; /**< Open mode flags (`O_*`) recorded by sys_open(). */
} file_desc_t;

/** @brief Bitmask covering POSIX access mode bits (`O_RDONLY`, `O_WRONLY`, `O_RDWR`). */
#define FD_ACCMODE (O_RDONLY | O_WRONLY | O_RDWR)

/** @brief Global open file descriptor table (slots 0..2 reserved for stdio). */
static file_desc_t fd_table[MAX_FILES];
#else
/** @brief Global open file descriptor device pointers (slots 0..2 reserved for stdio). */
static const device_t *fd_devs[MAX_FILES];
#endif

const device_t *device_find(const char *name)
{
    if (!name) {
        return NULL;
    }
    /* Devices are registered statically into the contiguous `.devices` linker section. */
    for (const device_t *d = __start_devices; d < __stop_devices; d++) {
        if (d->name && os_strcmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

#if MAX_FILES > 0
/**
 * @brief Returns the backing device descriptor stored in descriptor slot @p fd.
 *
 * @param fd Valid descriptor index in `[0, MAX_FILES - 1]`.
 * @return Pointer to the backing @ref device_t, or `NULL` if the slot is free.
 */
static inline const device_t *fd_slot_dev(int fd)
{
#if ENABLE_FD_ACCESS_CHECK
    return fd_table[fd].dev;
#else
    return fd_devs[fd];
#endif
}

/**
 * @brief Writes a device descriptor and access flags into descriptor slot @p fd.
 *
 * @param fd    Valid descriptor index in `[0, MAX_FILES - 1]`.
 * @param dev   Backing @ref device_t pointer, or `NULL` when releasing the slot.
 * @param flags Open mode flags (`O_*`); ignored when `ENABLE_FD_ACCESS_CHECK == 0`.
 */
static inline void fd_slot_set(int fd, const device_t *dev, uint16_t flags)
{
#if ENABLE_FD_ACCESS_CHECK
    fd_table[fd].dev   = dev;
    fd_table[fd].flags = flags;
#else
    (void)flags;
    fd_devs[fd] = dev;
#endif
}
#endif

/**
 * @brief Resolves an open file descriptor to its backing device descriptor.
 *
 * @param fd File descriptor index to look up.
 * @return Pointer to the backing @ref device_t on success.
 * @retval NULL @p fd is out of range, closed, or `"tty0"` is unavailable (sets `errno = EINVAL`).
 *
 * @note When `MAX_FILES == 0`, stdio descriptors `0..2` resolve to a cached `"tty0"`
 *       descriptor without allocating an fd table.
 */
static const device_t *fd_resolve(int fd)
{
#if MAX_FILES == 0
    if (fd >= 0 && fd <= 2) {
        const device_t *dev = tty0_cached;
        if (!dev) {
            dev = device_find("tty0");
            if (dev && dev->ops) {
                tty0_cached = dev;
            } else {
                dev = NULL;
            }
        }
        if (dev) {
            return dev;
        }
    }
    errno = EINVAL;
    return NULL;
#else
    if (fd >= 0 && fd < MAX_FILES) {
        const device_t *dev = fd_slot_dev(fd);
        if (dev) {
            return dev;
        }
    }
    errno = EINVAL;
    return NULL;
#endif
}

int sys_open(const char *path, int flags)
{
#if MAX_FILES == 0
    (void)path;
    (void)flags;
    errno = ENOMEM;
    return -1;
#else
    /* Only "/dev/<name>" device nodes are supported; strip the 5-byte prefix. */
    if (!path || os_strncmp(path, "/dev/", 5u) != 0) {
        errno = ENOENT;
        return -1;
    }

    const device_t *dev = device_find(path + 5);
    if (!dev || !dev->ops) {
        errno = ENOENT;
        return -1;
    }

    /* Slots 0..2 are reserved for stdin/stdout/stderr initialized by fs_init(). */
    int slot = -1;
    for (int i = 3; i < MAX_FILES; i++) {
        if (!fd_slot_dev(i)) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        errno = ENOMEM;
        return -1;
    }

    if (dev->ops->open) {
        int rc = dev->ops->open(dev->ctx, flags);
        if (rc < 0) {
            /* Driver callbacks return negative errno values; translate to positive errno. */
            errno = -rc;
            return -1;
        }
    }

    fd_slot_set(slot, dev, (uint16_t)flags);
    return slot;
#endif
}

long sys_read(int fd, void *buf, size_t count)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -1;
    }
#if ENABLE_FD_ACCESS_CHECK
#if MAX_FILES == 0
    if (fd != 0) {
        errno = EBADF;
        return -1;
    }
#else
    {
        uint16_t acc = fd_table[fd].flags & FD_ACCMODE;
        if (acc != O_RDONLY && acc != O_RDWR) {
            errno = EBADF;
            return -1;
        }
    }
#endif
#endif
    if (!dev->ops->read) {
        errno = ENOSYS;
        return -1;
    }
    long n = dev->ops->read(dev->ctx, buf, count);
    if (n < 0) {
        errno = (int)(-n);
        return -1;
    }
    return n;
}

long sys_write(int fd, const void *buf, size_t count)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -1;
    }
#if ENABLE_FD_ACCESS_CHECK
#if MAX_FILES == 0
    if (fd == 0) {
        errno = EBADF;
        return -1;
    }
#else
    {
        uint16_t acc = fd_table[fd].flags & FD_ACCMODE;
        if (acc != O_WRONLY && acc != O_RDWR) {
            errno = EBADF;
            return -1;
        }
    }
#endif
#endif
    if (!dev->ops->write) {
        errno = ENOSYS;
        return -1;
    }
    long n = dev->ops->write(dev->ctx, buf, count);
    if (n < 0) {
        errno = (int)(-n);
        return -1;
    }
    return n;
}

int sys_close(int fd)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -1;
    }
    if (dev->ops->close) {
        dev->ops->close(dev->ctx);
    }
#if MAX_FILES > 0
    fd_slot_set(fd, NULL, 0);
#endif
    return 0;
}

int sys_ioctl(int fd, unsigned long request, void *arg)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -1;
    }
    if (!dev->ops->ioctl) {
        errno = ENOSYS;
        return -1;
    }
    int rc = dev->ops->ioctl(dev->ctx, request, arg);
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return rc;
}

unsigned int sys_sleep(unsigned int seconds)
{
    uint32_t max_sec = UINT32_MAX / (uint32_t)TICK_HZ;
    uint32_t ticks   = (seconds > max_sec) ? UINT32_MAX
                                           : (uint32_t)seconds * (uint32_t)TICK_HZ;
    sched_sleep_ticks(ticks);
    return 0;
}

int sys_usleep(uint32_t usec)
{
    /* Split into whole seconds and remainder microseconds to avoid 32-bit overflow
     * and 64-bit division (__aeabi_uldivmod is absent on freestanding ARM). */
    uint32_t sec = usec / 1000000u;
    uint32_t rem = usec % 1000000u;
    uint32_t ticks;

    if (sec > UINT32_MAX / (uint32_t)TICK_HZ) {
        ticks = UINT32_MAX;
    } else {
        uint32_t sec_ticks = sec * (uint32_t)TICK_HZ;
#if TICK_HZ <= 4000u
        uint32_t rem_ticks = (rem * (uint32_t)TICK_HZ) / 1000000u;
#elif TICK_HZ <= 4000000u
        uint32_t rem_ticks = ((rem / 1000u) * (uint32_t)TICK_HZ) / 1000u;
#else
        uint32_t ms        = rem / 1000u;
        uint32_t hz_khz    = (uint32_t)TICK_HZ / 1000u;
        uint32_t rem_ticks = (ms > UINT32_MAX / hz_khz) ? UINT32_MAX : (ms * hz_khz);
#endif
        ticks = (sec_ticks > UINT32_MAX - rem_ticks) ? UINT32_MAX : (sec_ticks + rem_ticks);
    }

    /* Clamp sub-tick non-zero delays up to 1 tick so callers still sleep/yield. */
    if (ticks == 0 && usec > 0) {
        ticks = 1u;
    }
    sched_sleep_ticks(ticks);
    return 0;
}

#if MAX_FILES > 0
/**
 * @brief Initializes the file descriptor table and binds stdio (fds 0..2) to `"tty0"`.
 *
 * @return Always returns `0`.
 *
 * @note Executed during `.init_3` via @ref INIT_FS after device drivers are available.
 */
static int fs_init(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        fd_slot_set(i, NULL, 0);
    }

    const device_t *tty = device_find("tty0");
    if (tty && tty->ops) {
        int stdio_count = MAX_FILES < 3 ? MAX_FILES : 3;
        for (int fd = 0; fd < stdio_count; fd++) {
            fd_slot_set(fd, tty, (uint16_t)((fd == 0) ? O_RDONLY : O_WRONLY));
        }
    }
    return 0;
}

/** @brief Registers fs_init() in the `.init_3` filesystem initcall section. */
INIT_FS(fs_init);
#endif

#if !TARGET_HOST
/* Linker symbol aliases exposing standard POSIX names for freestanding builds. */
int  open(const char *path, int flags) __attribute__((alias("sys_open")));
long read(int fd, void *buf, size_t count) __attribute__((alias("sys_read")));
long write(int fd, const void *buf, size_t count) __attribute__((alias("sys_write")));
int  close(int fd) __attribute__((alias("sys_close")));
int  ioctl(int fd, unsigned long request, void *arg) __attribute__((alias("sys_ioctl")));
unsigned int sleep(unsigned int seconds) __attribute__((alias("sys_sleep")));
int  usleep(uint32_t usec) __attribute__((alias("sys_usleep")));
#endif
