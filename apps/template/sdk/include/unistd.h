#ifndef UNISTD_H
#define UNISTD_H

#include <stddef.h>
#include <stdint.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

long sys_read(int fd, void *buf, size_t count);
long sys_write(int fd, const void *buf, size_t count);
int  sys_close(int fd);
unsigned int sys_sleep(unsigned int seconds);
int  sys_usleep(uint32_t usec);

static inline long read(int fd, void *buf, size_t count)
{
    return sys_read(fd, buf, count);
}

static inline long write(int fd, const void *buf, size_t count)
{
    return sys_write(fd, buf, count);
}

static inline int close(int fd)
{
    return sys_close(fd);
}

static inline unsigned int sleep(unsigned int seconds)
{
    return sys_sleep(seconds);
}

static inline int usleep(uint32_t usec)
{
    return sys_usleep(usec);
}

#endif /* UNISTD_H */
