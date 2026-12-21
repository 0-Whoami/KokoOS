/**
 * @file drivers/tty/src/tty.c
 * @brief Console TTY device driver ("tty0") for MPS2 CMSDK UART and host builds.
 */

#include <board/tty.h>
#include <kernel/config.h>
#if ENABLE_DEVFS || TARGET_HOST
#include <os/device.h>
#endif
#include <os/init.h>
#include <os/io.h>

#if !TARGET_HOST
static int tty_init(void)
{
    board_uart_init();
    return 0;
}

INIT_DRIVER(tty_init);
#endif

#if !ENABLE_DEVFS && !TARGET_HOST
/* Direct-wired console: avoids file_ops_t, tty_read, and indirect dispatch. */
long io_write(int fd, const void *buf, size_t count)
{
    (void)fd;
    return board_uart_write(buf, count);
}
#else
static long tty_read(void *ctx, void *buf, size_t count)
{
    (void)ctx;
#if TARGET_HOST
    return host_tty_read(buf, count);
#else
    (void)buf;
    (void)count;
    return 0;
#endif
}

static long tty_write(void *ctx, const void *buf, size_t count)
{
    (void)ctx;
#if TARGET_HOST
    return host_tty_write(buf, count);
#else
    return board_uart_write(buf, count);
#endif
}

DEVICE_DEFINE_SIMPLE(tty0, "tty0", tty_read, tty_write);
#endif
