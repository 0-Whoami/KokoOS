/**
 * @file os/posix/posix_io.c
 * @brief Optional POSIX I/O, sleep, and errno compatibility wrappers (`OS_SERVICES=posix`).
 */

#include "errno.h"
#include "fcntl.h"
#include "unistd.h"
#include <kernel/task.h>
#include <kernel/time.h>
#include <os/task.h>

#if ENABLE_POSIX

#if !ENABLE_TASK_ERRNO
static int posix_fallback_errno;
#endif

int *os_posix_errno_location(void)
{
#if ENABLE_TASK_ERRNO
    return task_errno_ptr();
#else
    return &posix_fallback_errno;
#endif
}

#if ENABLE_DEVFS
static int posix_ret_rc(int rc)
{
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return rc;
}

static long posix_ret_long(long rc)
{
    if (rc < 0) {
        errno = (int)(-rc);
        return -1;
    }
    return rc;
}
#endif

int open(const char *path, int flags)
{
#if ENABLE_DEVFS
    return posix_ret_rc(io_open(path, flags));
#else
    (void)path;
    (void)flags;
    errno = ENOSYS;
    return -1;
#endif
}

long read(int fd, void *buf, size_t count)
{
#if ENABLE_DEVFS
    return posix_ret_long(io_read(fd, buf, count));
#else
    (void)fd;
    (void)buf;
    (void)count;
    errno = ENOSYS;
    return -1;
#endif
}

long write(int fd, const void *buf, size_t count)
{
#if ENABLE_DEVFS
    return posix_ret_long(io_write(fd, buf, count));
#else
    (void)fd;
    (void)buf;
    (void)count;
    errno = ENOSYS;
    return -1;
#endif
}

int close(int fd)
{
#if ENABLE_DEVFS
    return posix_ret_rc(io_close(fd));
#else
    (void)fd;
    errno = ENOSYS;
    return -1;
#endif
}

unsigned int sleep(unsigned int seconds)
{
    uint64_t us = (uint64_t)seconds * 1000000ULL;
    (void)task_sleep_us(us);
    return 0u;
}

int usleep(uint32_t usec)
{
    (void)task_sleep_us((uint64_t)usec);
    return 0;
}

#endif /* ENABLE_POSIX */
