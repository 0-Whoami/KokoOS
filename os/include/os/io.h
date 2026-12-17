/**
 * @file include/io.h
 * @brief Native OS device and file descriptor I/O interface.
 */

#ifndef OS_IO_H
#define OS_IO_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IO_STDIN  0
#define IO_STDOUT 1
#define IO_STDERR 2

#define IO_RDONLY   0x0000
#define IO_WRONLY   0x0001
#define IO_RDWR     0x0002
#define IO_NONBLOCK 0x0800

int  io_open(const char *path, int flags);
long io_read(int fd, void *buf, size_t count);
long io_write(int fd, const void *buf, size_t count);
int  io_close(int fd);
int  io_ioctl(int fd, unsigned long request, void *arg);

#ifdef __cplusplus
}
#endif

#endif /* OS_IO_H */
