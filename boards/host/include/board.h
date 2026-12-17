/**
 * @file boards/host/include/board.h
 * @brief Linux host board backend declarations.
 */

#ifndef BOARD_H
#define BOARD_H

#include <stddef.h>

long host_tty_read(void *buf, size_t count);
long host_tty_write(const void *buf, size_t count);

#endif /* BOARD_H */
