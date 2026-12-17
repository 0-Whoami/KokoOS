/**
 * @file boards/host/src/tty_host.h
 * @brief Host-side TTY backend prototypes shared between tty.c and tty_host.c.
 */

#ifndef DRIVERS_TTY_HOST_H
#define DRIVERS_TTY_HOST_H

#include <stddef.h>

long host_tty_read(void *buf, size_t count);
long host_tty_write(const void *buf, size_t count);

#endif /* DRIVERS_TTY_HOST_H */
