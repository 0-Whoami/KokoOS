/**
 * @file include/posix/unistd.h
 * @brief Optional POSIX I/O and sleep compatibility declarations (`OS_SERVICES=posix`).
 */

#ifndef POSIX_UNISTD_H
#define POSIX_UNISTD_H

#include <os/io.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define STDIN_FILENO  IO_STDIN
#define STDOUT_FILENO IO_STDOUT
#define STDERR_FILENO IO_STDERR

long         read(int fd, void *buf, size_t count);
long         write(int fd, const void *buf, size_t count);
int          close(int fd);
unsigned int sleep(unsigned int seconds);
int          usleep(uint32_t usec);

#ifdef __cplusplus
}
#endif

#endif /* POSIX_UNISTD_H */
