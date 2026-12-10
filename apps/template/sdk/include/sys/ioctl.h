#ifndef SYS_IOCTL_H
#define SYS_IOCTL_H

#define IOCTL_DIR_NONE  0u
#define IOCTL_DIR_WRITE 1u
#define IOCTL_DIR_READ  2u
#define IOCTL_DIR_RW    3u

#define IOCTL_CMD_SIZE(dir, group, num, size)                                 \
    ((((unsigned long)(dir)   & 0x03ul) << 30) |                              \
     (((unsigned long)(size)  & 0x3FFFul) << 16) |                            \
     (((unsigned long)(group) & 0xFFul) << 8) |                               \
     ((unsigned long)(num)    & 0xFFul))

#define IOCTL_CMD(dir, group, num) \
    IOCTL_CMD_SIZE((dir), (group), (num), 0u)

#define IOCTL_IO(group, num)         IOCTL_CMD(IOCTL_DIR_NONE, (group), (num))
#define IOCTL_IOW(group, num, type)  IOCTL_CMD_SIZE(IOCTL_DIR_WRITE, (group), (num), sizeof(type))
#define IOCTL_IOR(group, num, type)  IOCTL_CMD_SIZE(IOCTL_DIR_READ, (group), (num), sizeof(type))
#define IOCTL_IOWR(group, num, type) IOCTL_CMD_SIZE(IOCTL_DIR_RW, (group), (num), sizeof(type))

#define IOCTL_DIR(cmd)   (((unsigned long)(cmd) >> 30) & 0x03ul)
#define IOCTL_SIZE(cmd)  (((unsigned long)(cmd) >> 16) & 0x3FFFul)
#define IOCTL_GROUP(cmd) (((unsigned long)(cmd) >> 8) & 0xFFul)
#define IOCTL_NUM(cmd)   ((unsigned long)(cmd) & 0xFFul)

int sys_ioctl(int fd, unsigned long request, void *arg);

static inline int ioctl(int fd, unsigned long request, void *arg)
{
    return sys_ioctl(fd, request, arg);
}

#define ioctl_call(fd, cmd, arg) sys_ioctl((fd), (unsigned long)(cmd), (arg))

#endif /* SYS_IOCTL_H */
