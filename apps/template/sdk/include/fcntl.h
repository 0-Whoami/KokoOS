#ifndef FCNTL_H
#define FCNTL_H

#define O_RDONLY   0x0000
#define O_WRONLY   0x0001
#define O_RDWR     0x0002
#define O_NONBLOCK 0x0800

int sys_open(const char *path, int flags);

static inline int open(const char *path, int flags)
{
    return sys_open(path, flags);
}

#endif /* FCNTL_H */
