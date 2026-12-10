#ifndef SYS_EVENT_H
#define SYS_EVENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#ifndef _Static_assert
#define _Static_assert static_assert
#define SYS_EVENT_UNDEF_SA_
#endif
#ifndef restrict
#define restrict __restrict__
#define SYS_EVENT_UNDEF_RESTRICT_
#endif
#ifndef _Noreturn
#define _Noreturn [[noreturn]]
#define SYS_EVENT_UNDEF_NORETURN_
#endif
#endif

#include "config_defaults.h"
#include "pthread.h"

#ifdef __cplusplus
#ifdef SYS_EVENT_UNDEF_NORETURN_
#undef _Noreturn
#undef SYS_EVENT_UNDEF_NORETURN_
#endif
#ifdef SYS_EVENT_UNDEF_RESTRICT_
#undef restrict
#undef SYS_EVENT_UNDEF_RESTRICT_
#endif
#ifdef SYS_EVENT_UNDEF_SA_
#undef _Static_assert
#undef SYS_EVENT_UNDEF_SA_
#endif
}
#endif

#ifdef __cplusplus
#define EVENT_STATIC_ASSERT_(cond, msg) static_assert(cond, msg)
#else
#define EVENT_STATIC_ASSERT_(cond, msg) _Static_assert(cond, msg)
#endif

/** Minimal lock-free 32-bit atomic event-flag bitmask (4 bytes). */
typedef struct event_flags {
    volatile uint32_t bits;
} event_flags_t;

EVENT_STATIC_ASSERT_(sizeof(event_flags_t) == 4u, "event_flags_t must be 4 bytes");

#define EVENT_FLAGS_INIT { 0u }

/** Clears all event flags to 0. */
static inline void event_flags_init(event_flags_t *ev)
{
    __atomic_store_n(&ev->bits, 0u, __ATOMIC_RELAXED);
}

/** Atomically sets bits in mask; returns previous bitmask value. */
static inline uint32_t event_flags_set(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_or(&ev->bits, mask, __ATOMIC_RELEASE);
}

/** Atomically clears bits in mask; returns previous bitmask value. */
static inline uint32_t event_flags_clear(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_and(&ev->bits, ~mask, __ATOMIC_ACQ_REL);
}

/** Atomically reads the current event-flag bitmask. */
static inline uint32_t event_flags_get(const event_flags_t *ev)
{
    return __atomic_load_n(&ev->bits, __ATOMIC_ACQUIRE);
}

/**
 * Atomically consumes any set bits matching mask.
 * Returns the matched bits (non-zero) if any were set, or 0 otherwise.
 */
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

/**
 * Atomically consumes all bits in mask iff every bit in mask is set.
 * Returns mask on success, or 0 if mask == 0 or any bit is missing.
 */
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

/** Yields until at least one bit in mask is set, consumes and returns matched bits. */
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
        (void)pthread_yield();
    }
}

/** Yields until all bits in mask are set, consumes and returns mask. */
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
        (void)pthread_yield();
    }
}

#if ENABLE_CONDVAR

/** Condvar-backed blocking event-flag group (12 bytes with KokoOS pthread types). */
typedef struct event_wait_group {
    uint32_t        bits;
    pthread_mutex_t lock;
    pthread_cond_t  cond;
} event_wait_group_t;

EVENT_STATIC_ASSERT_(
    sizeof(pthread_mutex_t) != 5u || sizeof(pthread_cond_t) != 2u ||
    sizeof(event_wait_group_t) == 12u,
    "event_wait_group_t must be 12 bytes");

#define EVENT_WAIT_GROUP_INIT                                                 \
    { 0u, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER }

/** Initializes an event wait group; returns 0 or positive errno. */
static inline int event_wait_group_init(event_wait_group_t *wg)
{
    wg->bits = 0u;
    int rc = pthread_mutex_init(&wg->lock, NULL);
    if (rc != 0) {
        return rc;
    }
    rc = pthread_cond_init(&wg->cond, NULL);
    if (rc != 0) {
        (void)pthread_mutex_destroy(&wg->lock);
    }
    return rc;
}

/** Destroys an event wait group. */
static inline void event_wait_group_destroy(event_wait_group_t *wg)
{
    (void)pthread_cond_destroy(&wg->cond);
    (void)pthread_mutex_destroy(&wg->lock);
}

/** Sets bits in mask and wakes all waiting tasks. */
static inline void event_wait_group_set(event_wait_group_t *wg, uint32_t mask)
{
    (void)pthread_mutex_lock(&wg->lock);
    wg->bits |= mask;
    (void)pthread_cond_broadcast(&wg->cond);
    (void)pthread_mutex_unlock(&wg->lock);
}

/** Clears bits in mask. */
static inline void event_wait_group_clear(event_wait_group_t *wg, uint32_t mask)
{
    (void)pthread_mutex_lock(&wg->lock);
    wg->bits &= ~mask;
    (void)pthread_mutex_unlock(&wg->lock);
}

/** Returns a snapshot of the wait group's bitmask. */
static inline uint32_t event_wait_group_get(event_wait_group_t *wg)
{
    (void)pthread_mutex_lock(&wg->lock);
    uint32_t bits = wg->bits;
    (void)pthread_mutex_unlock(&wg->lock);
    return bits;
}

/** Blocks until any bit in mask is set, consumes and returns matched bits. */
static inline uint32_t event_wait_group_wait_any(event_wait_group_t *wg, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    (void)pthread_mutex_lock(&wg->lock);
    while ((wg->bits & mask) == 0u) {
        (void)pthread_cond_wait(&wg->cond, &wg->lock);
    }
    uint32_t matched = wg->bits & mask;
    wg->bits &= ~matched;
    (void)pthread_mutex_unlock(&wg->lock);
    return matched;
}

/** Blocks until all bits in mask are set, consumes and returns mask. */
static inline uint32_t event_wait_group_wait_all(event_wait_group_t *wg, uint32_t mask)
{
    if (mask == 0u) {
        return 0u;
    }
    (void)pthread_mutex_lock(&wg->lock);
    while ((wg->bits & mask) != mask) {
        (void)pthread_cond_wait(&wg->cond, &wg->lock);
    }
    wg->bits &= ~mask;
    (void)pthread_mutex_unlock(&wg->lock);
    return mask;
}

#endif /* ENABLE_CONDVAR */

#endif /* SYS_EVENT_H */
