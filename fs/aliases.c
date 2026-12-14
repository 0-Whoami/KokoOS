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
int open(const char *path, int flags) { return sys_open(path, flags); }
/** @brief Bare-metal alias for sys_read(). */
long read(int fd, void *buf, size_t count) { return sys_read(fd, buf, count); }
/** @brief Bare-metal alias for sys_write(). */
long write(int fd, const void *buf, size_t count) { return sys_write(fd, buf, count); }
/** @brief Bare-metal alias for sys_close(). */
int close(int fd) { return sys_close(fd); }
/** @brief Bare-metal alias for sys_ioctl(). */
int ioctl(int fd, unsigned long request, void *arg) { return sys_ioctl(fd, request, arg); }
/** @brief Bare-metal alias for sys_sleep(). */
unsigned int sleep(unsigned int seconds) { return sys_sleep(seconds); }
/** @brief Bare-metal alias for sys_usleep(). */
int usleep(uint32_t usec) { return sys_usleep(usec); }
#endif
