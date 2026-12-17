/**
 * @file os/include/os/io.h
 * @brief Native OS device and file descriptor I/O interface.
 */

#ifndef OS_IO_H
#define OS_IO_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <os/compiler.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IO_STDIN  0 /**< Standard input file descriptor index. */
#define IO_STDOUT 1 /**< Standard output file descriptor index. */
#define IO_STDERR 2 /**< Standard error file descriptor index. */

#define IO_RDONLY   0x0000 /**< Open for reading only. */
#define IO_WRONLY   0x0001 /**< Open for writing only. */
#define IO_RDWR     0x0002 /**< Open for reading and writing. */
#define IO_NONBLOCK 0x0800 /**< Non-blocking I/O mode flag. */

/** @brief Opens a `/dev/<name>` device descriptor with `IO_*` flags. */
OS_WARN_UNUSED int  io_open(const char *path, int flags) OS_NONNULL(1);
/** @brief Reads up to `count` bytes from `fd` into `buf`. */
long io_read(int fd, void *buf, size_t count);
/** @brief Writes up to `count` bytes from `buf` to `fd`. */
long io_write(int fd, const void *buf, size_t count);
/** @brief Closes open file descriptor `fd`. */
int  io_close(int fd);
/** @brief Invokes device-specific ioctl `request` on `fd`. */
int  io_ioctl(int fd, unsigned long request, void *arg);

#ifdef __cplusplus
}
#endif

#endif /* OS_IO_H */
