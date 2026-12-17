/**
 * @file os/include/os/event.h
 * @brief Atomic lock-free event flags and kernel-native blocking @ref event_t.
 */

#ifndef OS_EVENT_H
#define OS_EVENT_H

#include <kernel/config.h>
#include <kernel/event.h>
#include <kernel/task.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define EVENT_STATIC_ASSERT_(cond, msg) static_assert(cond, msg)
#else
#define EVENT_STATIC_ASSERT_(cond, msg) _Static_assert(cond, msg)
#endif

/**
 * @brief Lock-free 32-bit atomic event bitmask (non-blocking).
 */
typedef struct event_flags {
    volatile uint32_t bits; /**< Atomically updated 32-bit flag word. */
} event_flags_t;

EVENT_STATIC_ASSERT_(sizeof(event_flags_t) == 4u, "event_flags_t must be 4 bytes");

#ifdef __cplusplus
/** @brief Zero-initializer for @ref event_flags_t. */
#define EVENT_FLAGS_INIT {}
#else
/** @brief Zero-initializer for @ref event_flags_t. */
#define EVENT_FLAGS_INIT { 0u }
#endif

/**
 * @brief Resets lock-free event flags to 0.
 *
 * @param[out] ev Flag word to initialize.
 */
static inline void event_flags_init(event_flags_t *ev)
{
    __atomic_store_n(&ev->bits, 0u, __ATOMIC_RELAXED);
}

/**
 * @brief Atomically sets `mask` bits and returns the previous bitmask.
 *
 * @param[in,out] ev   Flag word.
 * @param[in]     mask Bits to set.
 * @return Previous flag bitmask before setting `mask`.
 */
static inline uint32_t event_flags_set(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_or(&ev->bits, mask, __ATOMIC_RELEASE);
}

/**
 * @brief Atomically clears `mask` bits and returns the previous bitmask.
 *
 * @param[in,out] ev   Flag word.
 * @param[in]     mask Bits to clear.
 * @return Previous flag bitmask before clearing `mask`.
 */
static inline uint32_t event_flags_clear(event_flags_t *ev, uint32_t mask)
{
    return __atomic_fetch_and(&ev->bits, ~mask, __ATOMIC_ACQ_REL);
}

/**
 * @brief Atomically reads the current lock-free flag bitmask.
 *
 * @param[in] ev Flag word.
 * @return Current flag bitmask.
 */
static inline uint32_t event_flags_get(const event_flags_t *ev)
{
    return __atomic_load_n(&ev->bits, __ATOMIC_ACQUIRE);
}

/**
 * @brief Non-blocking attempt to atomically consume any bit present in `mask`.
 *
 * @param[in,out] ev   Flag word.
 * @param[in]     mask Bits to test and clear if any is set.
 * @return Matched bits cleared from `ev`, or `0` if none were set.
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
 * @brief Non-blocking attempt to atomically consume all bits in `mask`.
 *
 * @param[in,out] ev   Flag word.
 * @param[in]     mask Non-zero bitmask required.
 * @return `mask` if all bits were set and cleared, or `0` otherwise.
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

#endif /* OS_EVENT_H */
