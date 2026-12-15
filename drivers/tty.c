/**
 * @file drivers/tty.c
 * @brief Console TTY device driver ("tty0") for MPS2 CMSDK UART and host builds.
 */

#include "device.h"
#include "init.h"
#include "io.h"
#include "os_config.h"

#if TARGET_HOST
#include "tty_host.h"
#else
#define UART0_DATA    (*(volatile unsigned int *)0x40004000u)
#define UART0_STATE   (*(volatile unsigned int *)0x40004004u)
#define UART0_CTRL    (*(volatile unsigned int *)0x40004008u)
#define UART0_BAUDDIV (*(volatile unsigned int *)0x40004010u)
#define UART_CLOCK_HZ 25000000u
#define UART_BAUD_RATE 115200u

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

#if !ENABLE_DEVFS
/* Direct stdout/stderr console output when devfs is omitted. */
long io_write(int fd, const void *buf, size_t count)
{
    if (fd != IO_STDOUT && fd != IO_STDERR) {
        return -OS_EBADF;
    }
    return tty_write(NULL, buf, count);
}
#endif

DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);
