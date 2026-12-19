/**
 * @file boards/host/include/board/tty.h
 * @brief Linux host board TTY backend declarations.
 */

#ifndef BOARD_TTY_H
#define BOARD_TTY_H

#include <stddef.h>

long host_tty_read(void *buf, size_t count);
long host_tty_write(const void *buf, size_t count);

#endif /* BOARD_TTY_H */
