/**
 * @file os/src/os_priv.h
 * @brief Private OS composition declarations shared across `os/src/` files.
 */

#ifndef OS_PRIV_H
#define OS_PRIV_H

#include <kernel/config.h>
#include <os/app.h>

void *app_boot_runner(void *raw);
void  os_app_run_exit_hooks(const app_entry_t *e);
void  os_boot(void);

#endif /* OS_PRIV_H */
