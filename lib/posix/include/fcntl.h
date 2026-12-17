/**
 * @file include/posix/fcntl.h
 * @brief Optional POSIX file-open flags and `open()` wrapper (`OS_SERVICES=posix`).
 */

#ifndef POSIX_FCNTL_H
#define POSIX_FCNTL_H

#include <os/io.h>

#ifdef __cplusplus
extern "C" {
#endif

#define O_RDONLY   IO_RDONLY
#define O_WRONLY   IO_WRONLY
#define O_RDWR     IO_RDWR
#define O_NONBLOCK IO_NONBLOCK

int open(const char *path, int flags);

#ifdef __cplusplus
}
#endif

#endif /* POSIX_FCNTL_H */
