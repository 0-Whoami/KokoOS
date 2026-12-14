/**
 * @file drivers/tty.c
 * @brief Console TTY device driver ("tty0") for MPS2 CMSDK UART and host builds.
 */

#include "config_defaults.h"
#include "sys/device.h"
#include "sys/init.h"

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
/** @brief CMSDK UART0 Data Register (MMIO at `0x40004000`). */
#define UART0_DATA (*(volatile unsigned int *)0x40004000u)
/** @brief CMSDK UART0 State Register (MMIO at `0x40004004`); bit 0 is TXFULL. */
#define UART0_STATE (*(volatile unsigned int *)0x40004004u)
/** @brief CMSDK UART0 Control Register (MMIO at `0x40004008`); bit 0 enables TX. */
#define UART0_CTRL (*(volatile unsigned int *)0x40004008u)
/** @brief CMSDK UART0 Baud Divider Register (MMIO at `0x40004010`). */
#define UART0_BAUDDIV (*(volatile unsigned int *)0x40004010u)
/** @brief MPS2-AN386 peripheral clock frequency in Hz. */
#define UART_CLOCK_HZ 25000000u
/** @brief UART baud rate used by the MPS2 console. */
#define UART_BAUD_RATE 115200u

/**
 * @brief Configures CMSDK UART0 for 115200-baud transmit before app startup.
 * @return 0 after configuring the UART.
 */
static int tty_init(void)
{
    UART0_BAUDDIV = UART_CLOCK_HZ / UART_BAUD_RATE;
    UART0_CTRL = 1u;
    return 0;
}

INIT_DRIVER(tty_init);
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
 * @note On ARM, spins on `UART0_STATE` bit 0 (TXFULL) before writing each byte.
 */
static long tty_write(void *ctx, const void *buf, size_t count)
{
    (void)ctx;
#if TARGET_HOST
    return host_tty_write(buf, count);
#else
    const unsigned char *p = (const unsigned char *)buf;
    for (size_t i = 0; i < count; i++) {
        while (UART0_STATE & 1u) {
        }
        UART0_DATA = p[i];
    }
    return (long)count;
#endif
}

/** @brief Registers the `"tty0"` console device and its read/write handlers. */
DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);
