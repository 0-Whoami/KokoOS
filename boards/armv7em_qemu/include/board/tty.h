/**
 * @file boards/armv7em_qemu/include/board/tty.h
 * @brief MPS2-AN386 (ARMv7E-M QEMU) UART peripheral addresses and clock constants.
 */

#ifndef BOARD_TTY_H
#define BOARD_TTY_H

#include <stddef.h>

#define UART0_DATA     (*(volatile unsigned int *)0x40004000u)
#define UART0_STATE    (*(volatile unsigned int *)0x40004004u)
#define UART0_CTRL     (*(volatile unsigned int *)0x40004008u)
#define UART0_BAUDDIV  (*(volatile unsigned int *)0x40004010u)
#define UART_CLOCK_HZ  25000000u
#define UART_BAUD_RATE 115200u

/**
 * @brief Initializes CMSDK UART0 baud rate divider and enables transmit.
 */
static inline void board_uart_init(void)
{
    UART0_BAUDDIV = UART_CLOCK_HZ / UART_BAUD_RATE;
    UART0_CTRL    = 1u;
}

/**
 * @brief Writes `count` raw bytes from `buf` to CMSDK UART0 via polled TX.
 *
 * @param[in] buf   Source byte buffer.
 * @param[in] count Number of bytes to transmit.
 * @return Number of bytes written (`(long)count`).
 */
static inline long board_uart_write(const void *buf, size_t count)
{
    const unsigned char *p = (const unsigned char *)buf;
    for (size_t i = 0u; i < count; i++) {
        while (UART0_STATE & 1u) {
        }
        UART0_DATA = p[i];
    }
    return (long)count;
}

#endif /* BOARD_TTY_H */
