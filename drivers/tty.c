/**
 * @file drivers/tty.c
 * @brief Console TTY device driver ("tty0") for QEMU PL011 UART and host builds.
 */

#include "config_defaults.h"
#include "sys/device.h"

#if TARGET_HOST
/**
 * @brief Reads console input bytes from the host HAL backend.
 *
 * @param buf   Destination buffer to receive input bytes.
 * @param count Maximum number of bytes to read.
 * @return Number of bytes read on success, or negative errno on failure.
 */
long host_tty_read(void *buf, size_t count);

/**
 * @brief Writes console output bytes through the host HAL backend.
 *
 * @param buf   Source buffer containing bytes to write.
 * @param count Number of bytes to write.
 * @return Number of bytes written on success, or negative errno on failure.
 */
long host_tty_write(const void *buf, size_t count);
#else
/** @brief PL011 UART0 Data Register (MMIO at `0x40004000`). */
#define UART0_DR (*(volatile unsigned int *)0x40004000u)
/** @brief PL011 UART0 Flag Register (MMIO at `0x40004018`); bit 5 (TXFF) indicates TX FIFO full. */
#define UART0_FR (*(volatile unsigned int *)0x40004018u)
#endif

/**
 * @brief Reads up to @p count bytes from the `"tty0"` console device.
 *
 * @param ctx   Unused device context pointer (`NULL`).
 * @param buf   Destination buffer for received bytes.
 * @param count Maximum number of bytes to read.
 * @return Number of bytes read, or negative errno on host read failure.
 *
 * @note Bare-metal ARMv7E-M builds do not currently implement UART RX and return `0`.
 */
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

/**
 * @brief Writes @p count bytes to the `"tty0"` console device.
 *
 * @param ctx   Unused device context pointer (`NULL`).
 * @param buf   Source buffer containing bytes to transmit.
 * @param count Number of bytes to write.
 * @return Number of bytes written, or negative errno on host write failure.
 *
 * @note On bare-metal targets, spins on `UART0_FR` bit 5 (TXFF) before writing each byte.
 */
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

/** @brief Registers the `"tty0"` console device and its read/write handlers. */
DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);
