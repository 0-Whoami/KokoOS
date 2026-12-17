/**
 * @file lib/posix/include/unistd.h
 * @brief Header-only POSIX I/O and sleep wrappers (`LIBS=posix`).
 */

#ifndef POSIX_UNISTD_H
#define POSIX_UNISTD_H

#include <kernel/config.h>
#include <kernel/task.h>
#include <kernel/time.h>
#include <os/io.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define STDIN_FILENO  IO_STDIN  /**< POSIX standard input fd. */
#define STDOUT_FILENO IO_STDOUT /**< POSIX standard output fd. */
#define STDERR_FILENO IO_STDERR /**< POSIX standard error fd. */

/** @brief Reads up to `count` bytes from `fd`, setting `errno` and returning `-1` on failure. */
static inline long read(int fd, void *buf, size_t count)
{
#if ENABLE_DEVFS
    long rc = io_read(fd, buf, count);
    if (rc < 0) {
        errno = (int)(-rc);
        return -1;
    }
    return rc;
#else
    (void)fd;
    (void)buf;
    (void)count;
    errno = ENOSYS;
    return -1;
#endif
}

/** @brief Writes up to `count` bytes to `fd`, setting `errno` and returning `-1` on failure. */
static inline long write(int fd, const void *buf, size_t count)
{
#if ENABLE_DEVFS
    long rc = io_write(fd, buf, count);
    if (rc < 0) {
        errno = (int)(-rc);
        return -1;
    }
    return rc;
#else
    (void)fd;
    (void)buf;
    (void)count;
    errno = ENOSYS;
    return -1;
#endif
}

/** @brief Closes file descriptor `fd`, setting `errno` and returning `-1` on failure. */
static inline int close(int fd)
{
#if ENABLE_DEVFS
    int rc = io_close(fd);
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return rc;
#else
    (void)fd;
    errno = ENOSYS;
    return -1;
#endif
}

/** @brief Suspends the calling task for @p seconds seconds. */
static inline unsigned int sleep(unsigned int seconds)
{
    (void)(task_sleep_us)((uint64_t)seconds * 1000000ULL);
    return 0u;
}

/** @brief Suspends the calling task for @p usec microseconds. */
static inline int usleep(uint32_t usec)
{
    int rc = (task_sleep_us)((uint64_t)usec);
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* POSIX_UNISTD_H */
