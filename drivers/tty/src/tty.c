/**
 * @file drivers/tty/src/tty.c
 * @brief Console TTY device driver ("tty0") for MPS2 CMSDK UART and host builds.
 */

#include <board/tty.h>
#include <kernel/config.h>
#include <os/device.h>
#include <os/init.h>
#include <os/io.h>

#if !TARGET_HOST
static int tty_init(void)
{
    UART0_BAUDDIV = UART_CLOCK_HZ / UART_BAUD_RATE;
    UART0_CTRL    = 1u;
    return 0;
}

INIT_DRIVER(tty_init);
#endif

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
    const unsigned char *p = (const unsigned char *)buf;
    for (size_t i = 0u; i < count; i++) {
        while (UART0_STATE & 1u) {
        }
        UART0_DATA = p[i];
    }
    return (long)count;
#endif
}

DEVICE_DEFINE_SIMPLE(tty0, "tty0", tty_read, tty_write);
