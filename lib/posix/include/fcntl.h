/**
 * @file lib/posix/include/fcntl.h
 * @brief Header-only POSIX file-open flags and `open()` wrapper (`LIBS=posix`).
 */

#ifndef POSIX_FCNTL_H
#define POSIX_FCNTL_H

#include <kernel/config.h>
#include <os/io.h>
#include <errno.h>

#ifdef __cplusplus
extern "C" {
#endif

#define O_RDONLY   IO_RDONLY   /**< Open read-only. */
#define O_WRONLY   IO_WRONLY   /**< Open write-only. */
#define O_RDWR     IO_RDWR     /**< Open read/write. */
#define O_NONBLOCK IO_NONBLOCK /**< Non-blocking mode. */

/**
 * @brief Opens a `/dev/<name>` device descriptor, mapping negative `-Exxx` to `-1` and `errno`.
 *
 * @param[in] path  Device path string.
 * @param[in] flags Access mode flags (`O_*`).
 * @return Non-negative file descriptor on success, or `-1` with `errno` set on error.
 */
static inline int open(const char *path, int flags)
{
#if ENABLE_DEVFS
    int rc = io_open(path, flags);
    if (rc < 0) {
        errno = -rc;
        return -1;
    }
    return rc;
#else
    (void)path;
    (void)flags;
    errno = ENOSYS;
    return -1;
#endif
}

#ifdef __cplusplus
}
#endif

#endif /* POSIX_FCNTL_H */
