/**
 * @file fs/devfs/src/devfs.c
 * @brief Device-backed file descriptor table and native OS I/O implementation (`ENABLE_DEVFS`).
 */

#include <kernel/config.h>
#include <kernel/critical.h>
#include <kernel/status.h>
#include <os/device.h>
#include <os/io.h>
#include <os/ioctl.h>
#include <stdint.h>
#include <string.h>

_Static_assert(MAX_FILES >= 3, "MAX_FILES must be >= 3 when ENABLE_DEVFS=1");
_Static_assert((IO_RDONLY | IO_WRONLY | IO_RDWR | IO_NONBLOCK) <= 0xFFFFu,
               "IO_* flags must fit in uint16_t");

extern const device_t __start_devices[];
extern const device_t __stop_devices[];

/** @brief Mask isolating read/write access mode bits in `file_desc_t::flags`. */
#define FD_ACCMODE (IO_RDONLY | IO_WRONLY | IO_RDWR)

/** @brief Open file descriptor slot binding a registered device and open flags. */
typedef struct {
    const device_t *dev;   /**< Backing device descriptor (`NULL` when closed). */
    uint16_t        flags; /**< Open access mode and mode flags (`IO_*`). */
} file_desc_t;

/** @brief Optional console device; resolves to `NULL` when `tty` is not linked. */
extern const device_t dev_tty0 __attribute__((weak));

/** @brief Compile-time bound standard I/O descriptors (`fd` `0..2` -> `tty0`). */
static const file_desc_t stdio_fds[3] = {
    { DEVICE_REF(tty0), IO_RDONLY },
    { DEVICE_REF(tty0), IO_WRONLY },
    { DEVICE_REF(tty0), IO_WRONLY },
};

#if MAX_FILES > 3
/** @brief Dynamic file descriptor slots (`fd` `3..MAX_FILES-1`). */
static file_desc_t fd_table[MAX_FILES - 3];

/** @brief Resolves dynamic descriptor index `fd` (`3..MAX_FILES-1`) to its mutable slot. */
static inline file_desc_t *fd_slot(int fd)
{
    if ((unsigned)fd >= 3u && (unsigned)fd < (unsigned)MAX_FILES) {
        return &fd_table[fd - 3];
    }
    return NULL;
}
#endif

/** @brief Resolves descriptor index `fd` to its read-only slot (`NULL` if out of range). */
static inline const file_desc_t *fd_slot_ro(int fd)
{
    if ((unsigned)fd < 3u) {
        return &stdio_fds[fd];
    }
#if MAX_FILES > 3
    if ((unsigned)fd < (unsigned)MAX_FILES) {
        return &fd_table[fd - 3];
    }
#endif
    return NULL;
}

const device_t *device_find(const char *name)
{
    for (const device_t *d = __start_devices; d < __stop_devices; d++) {
        if (d->name && strcmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

int io_open(const char *path, int flags)
{
#if MAX_FILES <= 3
    (void)path;
    (void)flags;
    return -EMFILE;
#else
    if (strncmp(path, "/dev/", 5u) != 0) {
        return -ENOENT;
    }
    const device_t *dev = device_find(path + 5);
    if (!dev || !dev->ops) {
        return -ENOENT;
    }

    uint32_t key  = critical_enter();
    int      slot = -1;
    for (int i = 3; i < MAX_FILES; i++) {
        if (!fd_table[i - 3].dev) {
            slot                  = i;
            fd_table[i - 3].dev   = dev;
            fd_table[i - 3].flags = (uint16_t)flags;
            break;
        }
    }
    critical_exit(key);
    if (slot < 0) {
        return -EMFILE;
    }

    if (dev->ops->open) {
        int rc = dev->ops->open(dev->ctx, flags);
        if (rc < 0) {
            key = critical_enter();
            fd_table[slot - 3].dev   = NULL;
            fd_table[slot - 3].flags = 0u;
            critical_exit(key);
            return rc;
        }
    }
    return slot;
#endif
}

long io_read(int fd, void *buf, size_t count)
{
    const file_desc_t *slot = fd_slot_ro(fd);
    if (!slot || !slot->dev) {
        return -EBADF;
    }
    uint16_t acc = slot->flags & FD_ACCMODE;
    if (acc != IO_RDONLY && acc != IO_RDWR) {
        return -EBADF;
    }
    if (!slot->dev->ops->read) {
        return -ENOSYS;
    }
    return slot->dev->ops->read(slot->dev->ctx, buf, count);
}

long io_write(int fd, const void *buf, size_t count)
{
    const file_desc_t *slot = fd_slot_ro(fd);
    if (!slot || !slot->dev) {
        return -EBADF;
    }
    uint16_t acc = slot->flags & FD_ACCMODE;
    if (acc != IO_WRONLY && acc != IO_RDWR) {
        return -EBADF;
    }
    if (!slot->dev->ops->write) {
        return -ENOSYS;
    }
    return slot->dev->ops->write(slot->dev->ctx, buf, count);
}

int io_close(int fd)
{
    if ((unsigned)fd < 3u) {
        return -EPERM;
    }
#if MAX_FILES <= 3
    return -EBADF;
#else
    if ((unsigned)fd >= (unsigned)MAX_FILES) {
        return -EBADF;
    }
    uint32_t     key  = critical_enter();
    file_desc_t *slot = fd_slot(fd);
    if (!slot || !slot->dev) {
        critical_exit(key);
        return -EBADF;
    }
    const device_t *dev = slot->dev;
    slot->dev           = NULL;
    slot->flags         = 0u;
    critical_exit(key);

    if (dev->ops->close) {
        return dev->ops->close(dev->ctx);
    }
    return EOK;
#endif
}

int io_ioctl(int fd, unsigned long request, void *arg)
{
    const file_desc_t *slot = fd_slot_ro(fd);
    if (!slot || !slot->dev) {
        return -EBADF;
    }
    if (!slot->dev->ops->ioctl) {
        return -ENOSYS;
    }
    return slot->dev->ops->ioctl(slot->dev->ctx, request, arg);
}
