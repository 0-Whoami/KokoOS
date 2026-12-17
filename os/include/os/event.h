/**
 * @file include/event.h
 * @brief Atomic 32-bit event-flag bitmasks and condvar-backed event wait groups.
 */

#ifndef OS_EVENT_H
#define OS_EVENT_H

#include <kernel/config.h>
#include <os/sync.h>
#include <os/task.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define EVENT_STATIC_ASSERT_(cond, msg) static_assert(cond, msg)
#else
#define EVENT_STATIC_ASSERT_(cond, msg) _Static_assert(cond, msg)
#endif

typedef struct event_flags {
    volatile uint32_t bits;
} event_flags_t;

EVENT_STATIC_ASSERT_(sizeof(event_flags_t) == 4u, "event_flags_t must be 4 bytes");

#define EVENT_FLAGS_INIT { 0u }

static inline void event_flags_init(event_flags_t *ev)
{
    __atomic_store_n(&ev->bits, 0u, __ATOMIC_RELAXED);
}

static inline uint32_t event_flags_set(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_or(&ev->bits, mask, __ATOMIC_RELEASE);
}

static inline uint32_t event_flags_clear(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_and(&ev->bits, ~mask, __ATOMIC_ACQ_REL);
}

static inline uint32_t event_flags_get(const event_flags_t *ev)
{
    return __atomic_load_n(&ev->bits, __ATOMIC_ACQUIRE);
}

static inline uint32_t event_flags_try_take_any(event_flags_t *ev, uint32_t mask)
{
    uint32_t cur = __atomic_load_n(&ev->bits, __ATOMIC_RELAXED);
    for (;;) {
        uint32_t matched = cur & mask;
        if (matched == 0u) {
            return 0u;
        }
        if (__atomic_compare_exchange_n(&ev->bits, &cur, cur & ~matched,
                                        true, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            return matched;
        }
    }
}

static inline uint32_t event_flags_try_take_all(event_flags_t *ev, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    uint32_t cur = __atomic_load_n(&ev->bits, __ATOMIC_RELAXED);
    for (;;) {
        if ((cur & mask) != mask) {
            return 0u;
        }
        if (__atomic_compare_exchange_n(&ev->bits, &cur, cur & ~mask,
                                        true, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            return mask;
        }
    }
}

static inline uint32_t event_flags_wait_any(event_flags_t *ev, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    for (;;) {
        uint32_t got = event_flags_try_take_any(ev, mask);
        if (got != 0u) {
            return got;
        }
        task_yield();
    }
}

static inline uint32_t event_flags_wait_all(event_flags_t *ev, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    for (;;) {
        uint32_t got = event_flags_try_take_all(ev, mask);
        if (got != 0u) {
            return got;
        }
        task_yield();
    }
}

#if ENABLE_SYNC && ENABLE_CONDVAR

typedef struct event_wait_group {
    uint32_t   bits;
    os_mutex_t lock;
    os_cond_t  cond;
} event_wait_group_t;

#define EVENT_WAIT_GROUP_INIT { 0u, OS_MUTEX_INITIALIZER, OS_COND_INITIALIZER }

static inline int event_wait_group_init(event_wait_group_t *wg)
{
    wg->bits = 0u;
    int rc   = os_mutex_init(&wg->lock);
    if (rc != EOK) {
        return rc;
    }
    rc = os_cond_init(&wg->cond);
    if (rc != EOK) {
        (void)os_mutex_destroy(&wg->lock);
    }
    return rc;
}

static inline void event_wait_group_destroy(event_wait_group_t *wg)
{
    (void)os_cond_destroy(&wg->cond);
    (void)os_mutex_destroy(&wg->lock);
}

static inline void event_wait_group_set(event_wait_group_t *wg, uint32_t mask)
{
    (void)os_mutex_lock(&wg->lock);
    wg->bits |= mask;
    (void)os_cond_broadcast(&wg->cond);
    (void)os_mutex_unlock(&wg->lock);
}

static inline void event_wait_group_clear(event_wait_group_t *wg, uint32_t mask)
{
    (void)os_mutex_lock(&wg->lock);
    wg->bits &= ~mask;
    (void)os_mutex_unlock(&wg->lock);
}

static inline uint32_t event_wait_group_get(event_wait_group_t *wg)
{
    (void)os_mutex_lock(&wg->lock);
    uint32_t bits = wg->bits;
    (void)os_mutex_unlock(&wg->lock);
    return bits;
}

static inline uint32_t event_wait_group_wait_any(event_wait_group_t *wg, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    (void)os_mutex_lock(&wg->lock);
    while ((wg->bits & mask) == 0u) {
        (void)os_cond_wait(&wg->cond, &wg->lock);
    }
    uint32_t matched = wg->bits & mask;
    wg->bits &= ~matched;
    (void)os_mutex_unlock(&wg->lock);
    return matched;
}

static inline uint32_t event_wait_group_wait_all(event_wait_group_t *wg, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    (void)os_mutex_lock(&wg->lock);
    while ((wg->bits & mask) != mask) {
        (void)os_cond_wait(&wg->cond, &wg->lock);
    }
    wg->bits &= ~mask;
    (void)os_mutex_unlock(&wg->lock);
    return mask;
}

#endif /* ENABLE_SYNC && ENABLE_CONDVAR */

#endif /* OS_EVENT_H */
