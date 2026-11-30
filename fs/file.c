#include "config_defaults.h"
#include "errno.h"
#include "fcntl.h"
#include "sched.h"
#include "string.h"
#include "sys/device.h"
#include "sys/init.h"
#include "sys/ioctl.h"
#include "unistd.h"

extern const device_t __start_devices[];
extern const device_t __stop_devices[];

typedef struct {
    const device_t *dev;
    int             flags;
    uint8_t         in_use;
} file_desc_t;

static file_desc_t fd_table[MAX_FILES];

static file_desc_t *fd_lookup(int fd)
{
    if (fd < 0 || fd >= MAX_FILES || !fd_table[fd].in_use) {
        errno = EINVAL;
        return NULL;
    }
    return &fd_table[fd];
}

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

int sys_open(const char *path, int flags)
{
    if (!path || os_strncmp(path, "/dev/", 5u) != 0) {
        errno = ENOENT;
        return -1;
    }

    const device_t *dev = device_find(path + 5);
    if (!dev || !dev->ops) {
        errno = ENOENT;
        return -1;
    }

    int slot = -1;
    for (int i = 3; i < MAX_FILES; i++) {
        if (!fd_table[i].in_use) {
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
            errno = -rc;
            return -1;
        }
    }

    fd_table[slot].dev    = dev;
    fd_table[slot].flags  = flags;
    fd_table[slot].in_use = 1u;
    return slot;
}

long sys_read(int fd, void *buf, size_t count)
{
    file_desc_t *desc = fd_lookup(fd);
    if (!desc) {
        return -1;
    }
    if (!desc->dev->ops->read) {
        errno = ENOSYS;
        return -1;
    }
    long n = desc->dev->ops->read(desc->dev->ctx, buf, count);
    if (n < 0) {
        errno = (int)(-n);
        return -1;
    }
    return n;
}

long sys_write(int fd, const void *buf, size_t count)
{
    file_desc_t *desc = fd_lookup(fd);
    if (!desc) {
        return -1;
    }
    if (!desc->dev->ops->write) {
        errno = ENOSYS;
        return -1;
    }
    long n = desc->dev->ops->write(desc->dev->ctx, buf, count);
    if (n < 0) {
        errno = (int)(-n);
        return -1;
    }
    return n;
}

int sys_close(int fd)
{
    file_desc_t *desc = fd_lookup(fd);
    if (!desc) {
        return -1;
    }
    if (desc->dev->ops->close) {
        desc->dev->ops->close(desc->dev->ctx);
    }
    desc->dev    = NULL;
    desc->in_use = 0u;
    return 0;
}

int sys_ioctl(int fd, unsigned long request, void *arg)
{
    file_desc_t *desc = fd_lookup(fd);
    if (!desc) {
        return -1;
    }
    if (!desc->dev->ops->ioctl) {
        errno = ENOSYS;
        return -1;
    }
    int rc = desc->dev->ops->ioctl(desc->dev->ctx, request, arg);
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return rc;
}

unsigned int sys_sleep(unsigned int seconds)
{
    sched_sleep_ticks((uint32_t)seconds * (uint32_t)TICK_HZ);
    return 0;
}

int sys_usleep(uint32_t usec)
{
    uint32_t ticks = (usec * (uint32_t)TICK_HZ) / 1000000u;
    if (ticks == 0 && usec > 0) {
        ticks = 1u;
    }
    sched_sleep_ticks(ticks);
    return 0;
}

static int fs_init(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        fd_table[i].dev    = NULL;
        fd_table[i].flags  = 0;
        fd_table[i].in_use = 0u;
    }

    const device_t *tty = device_find("tty0");
    if (tty) {
        for (int fd = 0; fd <= 2; fd++) {
            fd_table[fd].dev    = tty;
            fd_table[fd].flags  = (fd == 0) ? O_RDONLY : O_WRONLY;
            fd_table[fd].in_use = 1u;
        }
    }
    return 0;
}

INIT_FS(fs_init);

#if !TARGET_HOST
int  open(const char *path, int flags) __attribute__((alias("sys_open")));
long read(int fd, void *buf, size_t count) __attribute__((alias("sys_read")));
long write(int fd, const void *buf, size_t count) __attribute__((alias("sys_write")));
int  close(int fd) __attribute__((alias("sys_close")));
int  ioctl(int fd, unsigned long request, void *arg) __attribute__((alias("sys_ioctl")));
unsigned int sleep(unsigned int seconds) __attribute__((alias("sys_sleep")));
int  usleep(uint32_t usec) __attribute__((alias("sys_usleep")));
#endif
