/**
 * @file drivers/tty_host.c
 * @brief Host-side TTY backend forwarding console I/O to Linux stdin/stdout syscalls.
 */

#include "config.h"

#if TARGET_HOST
#include <stddef.h>
#include <sys/syscall.h>
#include <unistd.h>

/**
 * @brief Reads console input from host file descriptor `0` (stdin).
 *
 * @param buf   Destination buffer to receive input bytes.
 * @param count Maximum number of bytes to read.
 * @return Number of bytes read on success, or `-1` with host `errno` set on error.
 *
 * @note Invokes `SYS_read` directly via `syscall()` to avoid colliding with
 *       KokoOS's own `read()` symbol.
 */
long host_tty_read(void *buf, size_t count)
{
    return syscall(SYS_read, 0, buf, count);
}

/**
 * @brief Writes console output to host file descriptor `1` (stdout).
 *
 * @param buf   Source buffer containing bytes to write.
 * @param count Number of bytes to write.
 * @return Number of bytes written on success, or `-1` with host `errno` set on error.
 *
 * @note Invokes `SYS_write` directly via `syscall()` to avoid colliding with
 *       KokoOS's own `write()` symbol.
 */
long host_tty_write(const void *buf, size_t count)
{
    return syscall(SYS_write, 1, buf, count);
}
#endif
