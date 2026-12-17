/**
 * @file os/src/internal.h
 * @brief Internal OS composition declarations bridging kernel headers and OS/fs/driver services.
 */

#ifndef OS_INTERNAL_H
#define OS_INTERNAL_H

#include <kernel/config.h>
#include <os/app.h>
#include <stdint.h>

void     os_app_run_exit_hooks(const app_entry_t *e);
void     os_boot(void);
uint32_t os_critical_enter(void);
void     os_critical_exit(uint32_t key);

#endif /* OS_INTERNAL_H */
