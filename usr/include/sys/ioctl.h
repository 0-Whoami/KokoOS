#ifndef SYS_IOCTL_H
#define SYS_IOCTL_H

int sys_ioctl(int fd, unsigned long request, void *arg);

static inline int ioctl(int fd, unsigned long request, void *arg)
{
    return sys_ioctl(fd, request, arg);
}

#endif /* SYS_IOCTL_H */
