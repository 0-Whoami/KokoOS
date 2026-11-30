#include "config.h"

#if TARGET_HOST
#include <stddef.h>
#include <sys/syscall.h>
#include <unistd.h>

long host_tty_read(void *buf, size_t count)
{
    return syscall(SYS_read, 0, buf, count);
}

long host_tty_write(const void *buf, size_t count)
{
    return syscall(SYS_write, 1, buf, count);
}
#endif
