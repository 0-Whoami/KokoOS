/**
 * @file boards/armv7em_qemu/include/board/tty.h
 * @brief MPS2-AN386 (ARMv7E-M QEMU) UART peripheral addresses and clock constants.
 */

#ifndef BOARD_TTY_H
#define BOARD_TTY_H

#define UART0_DATA     (*(volatile unsigned int *)0x40004000u)
#define UART0_STATE    (*(volatile unsigned int *)0x40004004u)
#define UART0_CTRL     (*(volatile unsigned int *)0x40004008u)
#define UART0_BAUDDIV  (*(volatile unsigned int *)0x40004010u)
#define UART_CLOCK_HZ  25000000u
#define UART_BAUD_RATE 115200u

#endif /* BOARD_TTY_H */
