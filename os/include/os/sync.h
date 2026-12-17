/**
 * @file include/sync.h
 * @brief Public opaque mutex and condition variable primitives (`ENABLE_SYNC`).
 */

#ifndef OS_SYNC_H
#define OS_SYNC_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if ENABLE_SYNC

#include <kernel/sync_storage.h>

/** @brief Static zero initializer; first use safely initializes kernel state. */
#define OS_MUTEX_INITIALIZER { { 0u } }

/** @brief Defines and initializes a static `os_mutex_t` variable named @p name. */
#define OS_MUTEX_DEFINE(name) os_mutex_t name = OS_MUTEX_INITIALIZER

int os_mutex_init(os_mutex_t *m);
int os_mutex_destroy(os_mutex_t *m);
int os_mutex_lock(os_mutex_t *m);
int os_mutex_trylock(os_mutex_t *m);
int os_mutex_unlock(os_mutex_t *m);

#if ENABLE_CONDVAR
/** @brief Static zero initializer; first use safely initializes kernel state. */
#define OS_COND_INITIALIZER { { 0u } }

/** @brief Defines and initializes a static `os_cond_t` variable named @p name. */
#define OS_COND_DEFINE(name) os_cond_t name = OS_COND_INITIALIZER

int os_cond_init(os_cond_t *c);
int os_cond_destroy(os_cond_t *c);
int os_cond_wait(os_cond_t *c, os_mutex_t *m);
int os_cond_wait_timeout_us(os_cond_t *c, os_mutex_t *m, uint64_t timeout_us);
int os_cond_signal(os_cond_t *c);
int os_cond_broadcast(os_cond_t *c);
#endif /* ENABLE_CONDVAR */

#endif /* ENABLE_SYNC */

#ifdef __cplusplus
}
#endif

#endif /* OS_SYNC_H */
