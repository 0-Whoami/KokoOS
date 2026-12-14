/**
 * @file fs/aliases.c
 * @brief Standard POSIX aliases for the freestanding file API.
 */

#include "config_defaults.h"

#include <stddef.h>
#include <stdint.h>

extern int sys_open(const char *path, int flags);
extern long sys_read(int fd, void *buf, size_t count);
extern long sys_write(int fd, const void *buf, size_t count);
extern int sys_close(int fd);
extern int sys_ioctl(int fd, unsigned long request, void *arg);
extern unsigned int sys_sleep(unsigned int seconds);
extern int sys_usleep(uint32_t usec);

#if !TARGET_HOST
/** @brief Bare-metal alias for sys_open(). */
int open(const char *path, int flags) __attribute__((alias("sys_open")));
/** @brief Bare-metal alias for sys_read(). */
long read(int fd, void *buf, size_t count) __attribute__((alias("sys_read")));
/** @brief Bare-metal alias for sys_write(). */
long write(int fd, const void *buf, size_t count) __attribute__((alias("sys_write")));
/** @brief Bare-metal alias for sys_close(). */
int close(int fd) __attribute__((alias("sys_close")));
/** @brief Bare-metal alias for sys_ioctl(). */
int ioctl(int fd, unsigned long request, void *arg) __attribute__((alias("sys_ioctl")));
/** @brief Bare-metal alias for sys_sleep(). */
unsigned int sleep(unsigned int seconds) __attribute__((alias("sys_sleep")));
/** @brief Bare-metal alias for sys_usleep(). */
int usleep(uint32_t usec) __attribute__((alias("sys_usleep")));
#endif
