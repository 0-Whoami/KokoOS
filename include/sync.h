/**
 * @file include/sync.h
 * @brief Public opaque mutex and condition variable primitives (`ENABLE_SYNC`).
 */

#ifndef OS_SYNC_H
#define OS_SYNC_H

#include "os_config.h"
#include "status.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if ENABLE_SYNC

/** @brief Opaque public mutex object (size/alignment checked inside OS layer). */
typedef struct {
    uint8_t  initialized;
    uint64_t storage[3];
} os_mutex_t;

/** @brief Static zero-initializer for `os_mutex_t`. */
#define OS_MUTEX_INITIALIZER { 0u, { 0ULL, 0ULL, 0ULL } }

/** @brief Defines and initializes a static `os_mutex_t` variable named @p name. */
#define OS_MUTEX_DEFINE(name) os_mutex_t name = OS_MUTEX_INITIALIZER

int os_mutex_init(os_mutex_t *m);
int os_mutex_destroy(os_mutex_t *m);
int os_mutex_lock(os_mutex_t *m);
int os_mutex_trylock(os_mutex_t *m);
int os_mutex_unlock(os_mutex_t *m);

#if ENABLE_CONDVAR
/** @brief Opaque public condition variable object. */
typedef struct {
    uint8_t  initialized;
    uint32_t storage[2];
} os_cond_t;

/** @brief Static zero-initializer for `os_cond_t`. */
#define OS_COND_INITIALIZER { 0u, { 0u, 0u } }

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
