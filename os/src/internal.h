/**
 * @file os/src/internal.h
 * @brief Internal OS composition declarations bridging kernel headers and OS/fs/driver services.
 */

#ifndef OS_INTERNAL_H
#define OS_INTERNAL_H

#include <kernel/config.h>
#include <os/app.h>

void *app_boot_runner(void *raw);
void  os_app_run_exit_hooks(const app_entry_t *e);
void  os_boot(void);

#endif /* OS_INTERNAL_H */
