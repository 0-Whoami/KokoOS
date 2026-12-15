/**
 * @file fs/file.c
 * @brief Device-backed file descriptor table and native OS I/O implementation (`ENABLE_DEVFS`).
 */

#include "device.h"
#include "init.h"
#include "io.h"
#include "ioctl.h"
#include "os_config.h"
#include "status.h"
#include "string.h"
#include <stdint.h>

uint32_t os_critical_enter(void);
void     os_critical_exit(uint32_t key);

_Static_assert(MAX_FILES >= 0, "MAX_FILES must be non-negative");
_Static_assert((IO_RDONLY | IO_WRONLY | IO_RDWR | IO_NONBLOCK) <= 0xFFFFu,
               "IO_* flags must fit in uint16_t");

extern const device_t __start_devices[];
extern const device_t __stop_devices[];

#if MAX_FILES == 0
static const device_t *tty0_cached;
#elif ENABLE_FD_ACCESS_CHECK
typedef struct {
    const device_t *dev;
    uint16_t        flags;
} file_desc_t;

#define FD_ACCMODE (IO_RDONLY | IO_WRONLY | IO_RDWR)
static file_desc_t fd_table[MAX_FILES];
#else
static const device_t *fd_devs[MAX_FILES];
#endif

const device_t *device_find(const char *name)
{
    if (!name) {
        return NULL;
    }
    for (const device_t *d = __start_devices; d < __stop_devices; d++) {
        if (d->name && os_strcmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

#if MAX_FILES > 0
static inline const device_t *fd_slot_dev(int fd)
{
#if ENABLE_FD_ACCESS_CHECK
    return fd_table[fd].dev;
#else
    return fd_devs[fd];
#endif
}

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
        return dev;
    }
    return NULL;
#else
    if (fd >= 0 && fd < MAX_FILES) {
        return fd_slot_dev(fd);
    }
    return NULL;
#endif
}

int io_open(const char *path, int flags)
{
#if MAX_FILES == 0
    (void)path;
    (void)flags;
    return -OS_ENOMEM;
#else
    if (!path || os_strncmp(path, "/dev/", 5u) != 0) {
        return -OS_ENOENT;
    }
    const device_t *dev = device_find(path + 5);
    if (!dev || !dev->ops) {
        return -OS_ENOENT;
    }

    uint32_t key  = os_critical_enter();
    int      slot = -1;
    for (int i = 3; i < MAX_FILES; i++) {
        if (!fd_slot_dev(i)) {
            slot = i;
            fd_slot_set(slot, dev, (uint16_t)flags);
            break;
        }
    }
    os_critical_exit(key);
    if (slot < 0) {
        return -OS_EMFILE;
    }

    if (dev->ops->open) {
        int rc = dev->ops->open(dev->ctx, flags);
        if (rc < 0) {
            key = os_critical_enter();
            fd_slot_set(slot, NULL, 0u);
            os_critical_exit(key);
            return rc;
        }
    }
    return slot;
#endif
}

long io_read(int fd, void *buf, size_t count)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -OS_EBADF;
    }
#if ENABLE_FD_ACCESS_CHECK
#if MAX_FILES == 0
    if (fd != IO_STDIN) {
        return -OS_EBADF;
    }
#else
    uint16_t acc = fd_table[fd].flags & FD_ACCMODE;
    if (acc != IO_RDONLY && acc != IO_RDWR) {
        return -OS_EBADF;
    }
#endif
#endif
    if (!dev->ops->read) {
        return -OS_ENOSYS;
    }
    return dev->ops->read(dev->ctx, buf, count);
}

long io_write(int fd, const void *buf, size_t count)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -OS_EBADF;
    }
#if ENABLE_FD_ACCESS_CHECK
#if MAX_FILES == 0
    if (fd == IO_STDIN) {
        return -OS_EBADF;
    }
#else
    uint16_t acc = fd_table[fd].flags & FD_ACCMODE;
    if (acc != IO_WRONLY && acc != IO_RDWR) {
        return -OS_EBADF;
    }
#endif
#endif
    if (!dev->ops->write) {
        return -OS_ENOSYS;
    }
    return dev->ops->write(dev->ctx, buf, count);
}

int io_close(int fd)
{
    uint32_t        key = os_critical_enter();
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        os_critical_exit(key);
        return -OS_EBADF;
    }
#if MAX_FILES > 0
    fd_slot_set(fd, NULL, 0u);
#endif
    os_critical_exit(key);

    if (dev->ops->close) {
        return dev->ops->close(dev->ctx);
    }
    return OS_OK;
}

int io_ioctl(int fd, unsigned long request, void *arg)
{
    const device_t *dev = fd_resolve(fd);
    if (!dev) {
        return -OS_EBADF;
    }
    if (!dev->ops->ioctl) {
        return -OS_ENOSYS;
    }
    return dev->ops->ioctl(dev->ctx, request, arg);
}

#if MAX_FILES > 0
static int fs_init(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        fd_slot_set(i, NULL, 0u);
    }
    const device_t *tty = device_find("tty0");
    if (tty && tty->ops) {
        int stdio_count = MAX_FILES < 3 ? MAX_FILES : 3;
        for (int fd = 0; fd < stdio_count; fd++) {
            fd_slot_set(fd, tty, (uint16_t)((fd == 0) ? IO_RDONLY : IO_WRONLY));
        }
    }
    return 0;
}

INIT_FS(fs_init);
#endif
