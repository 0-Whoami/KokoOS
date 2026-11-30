#include "config_defaults.h"
#include "sys/device.h"

#if TARGET_HOST
long host_tty_read(void *buf, size_t count);
long host_tty_write(const void *buf, size_t count);
#else
#define UART0_DR (*(volatile unsigned int *)0x40004000u)
#define UART0_FR (*(volatile unsigned int *)0x40004018u)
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
    for (size_t i = 0; i < count; i++) {
        while (UART0_FR & (1u << 5)) {
        }
        UART0_DR = p[i];
    }
    return (long)count;
#endif
}

static const file_ops_t tty_ops = {
    .open  = NULL,
    .close = NULL,
    .read  = tty_read,
    .write = tty_write,
    .ioctl = NULL,
};

DEVICE_DEFINE(
    .name = "tty0",
    .ops  = &tty_ops,
    .ctx  = NULL
);
