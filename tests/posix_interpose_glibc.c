/**
 * @file tests/posix_interpose_glibc.c
 * @brief Host-only TU compiled against real glibc headers to verify zero POSIX symbol hijacking.
 */

#include <string.h>
#include <unistd.h>

int host_glibc_pipe_roundtrip(void);

int host_glibc_pipe_roundtrip(void)
{
    int fds[2];
    if (pipe(fds) != 0) {
        return -1;
    }
    const char msg[] = "glibc-ok";
    if (write(fds[1], msg, sizeof(msg)) != (ssize_t)sizeof(msg)) {
        close(fds[0]);
        close(fds[1]);
        return -2;
    }
    char buf[16];
    if (read(fds[0], buf, sizeof(buf)) != (ssize_t)sizeof(msg)) {
        close(fds[0]);
        close(fds[1]);
        return -3;
    }
    close(fds[0]);
    close(fds[1]);
    return (memcmp(buf, msg, sizeof(msg)) == 0) ? 0 : -4;
}
