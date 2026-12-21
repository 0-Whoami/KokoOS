/**
 * @file os/include/os/ipc.h
 * @brief Typed SPSC inter-task message channels backed directly by 1-byte single-waiter slots.
 */

#ifndef OS_IPC_H
#define OS_IPC_H

#include <kernel/critical.h>
#include <kernel/status.h>
#include <kernel/waitq.h>
#include <os/spsc.h>

/**
 * @brief Defines a typed blocking SPSC channel (`ring` + `rx_wq` + `tx_wq`) and its `static inline` API.
 *
 * Generates the following pure typed `static inline` functions for channel type `name`
 * (zero GNU statement expressions):
 * - `void name_reset(name *ch)` (single-threaded reset only)
 * - `size_t name_count(const name *ch)`
 * - `bool name_empty(const name *ch)`
 * - `bool name_full(const name *ch)`
 * - `int name_try_send(name *ch, msg_type msg)` (`EOK` or `-EAGAIN`)
 * - `int name_try_recv(name *ch, msg_type *out)` (`EOK` or `-EAGAIN`)
 * - `msg_type *name_begin_send(name *ch)` (zero-copy slot, `NULL` if full)
 * - `void name_end_send(name *ch)` (commits slot and wakes waiting consumer)
 * - `msg_type *name_begin_recv(name *ch)` (zero-copy peek, `NULL` if empty)
 * - `void name_end_recv(name *ch)` (releases slot and wakes waiting producer)
 * - `int name_send(name *ch, msg_type msg)` (blocks on `tx_wq` if full; returns `EOK`)
 * - `int name_recv(name *ch, msg_type *out)` (blocks on `rx_wq` if empty; returns `EOK`)
 *
 * `name_send()` and `name_recv()` recheck ring state inside `critical_enter()`
 * before sleeping so concurrent preemption cannot cause a lost wakeup.
 *
 * @param name     Typedef struct name and function prefix.
 * @param msg_type Element type stored in the channel ring buffer.
 * @param cap_pow2 Ring capacity (power of 2 in `[2, 2^31]`).
 */
#define MSG_CHANNEL_DEFINE(name, msg_type, cap_pow2)                      \
    SPSC_DEFINE(name##_ring_, msg_type, (cap_pow2));                      \
    typedef struct name {                                                 \
        name##_ring_ ring;                                                \
        wait1_t      rx_wq;                                               \
        wait1_t      tx_wq;                                               \
    } name;                                                               \
    SPSC_MAYBE_UNUSED static inline void name##_reset(name *ch)           \
    {                                                                     \
        name##_ring__reset(&ch->ring);                                    \
        wait1_init(&ch->rx_wq);                                           \
        wait1_init(&ch->tx_wq);                                           \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline size_t name##_count(const name *ch)   \
    {                                                                     \
        return name##_ring__count(&ch->ring);                             \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline bool name##_empty(const name *ch)     \
    {                                                                     \
        return name##_ring__empty(&ch->ring);                             \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline bool name##_full(const name *ch)      \
    {                                                                     \
        return name##_ring__full(&ch->ring);                              \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_try_send(name *ch, msg_type msg) \
    {                                                                     \
        int rc = name##_ring__push(&ch->ring, msg);                       \
        if (rc == EOK) {                                                  \
            __atomic_signal_fence(__ATOMIC_SEQ_CST);                      \
            if (!wait1_empty(&ch->rx_wq)) {                               \
                (void)wait1_wake_one(&ch->rx_wq);                         \
            }                                                             \
        }                                                                 \
        return rc;                                                        \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_try_recv(name *ch, msg_type *out) \
    {                                                                     \
        int rc = name##_ring__pop(&ch->ring, out);                        \
        if (rc == EOK) {                                                  \
            __atomic_signal_fence(__ATOMIC_SEQ_CST);                      \
            if (!wait1_empty(&ch->tx_wq)) {                               \
                (void)wait1_wake_one(&ch->tx_wq);                         \
            }                                                             \
        }                                                                 \
        return rc;                                                        \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline msg_type *name##_begin_send(name *ch) \
    {                                                                     \
        return name##_ring__write_slot(&ch->ring);                        \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline void name##_end_send(name *ch)        \
    {                                                                     \
        name##_ring__write_commit(&ch->ring);                             \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
        if (!wait1_empty(&ch->rx_wq)) {                                   \
            (void)wait1_wake_one(&ch->rx_wq);                             \
        }                                                                 \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline msg_type *name##_begin_recv(name *ch) \
    {                                                                     \
        return name##_ring__read_slot(&ch->ring);                         \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline void name##_end_recv(name *ch)        \
    {                                                                     \
        name##_ring__read_commit(&ch->ring);                              \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
        if (!wait1_empty(&ch->tx_wq)) {                                   \
            (void)wait1_wake_one(&ch->tx_wq);                             \
        }                                                                 \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_recv(name *ch, msg_type *out) \
    {                                                                     \
        while (name##_try_recv(ch, out) != EOK) {                         \
            uint32_t key = critical_enter();                              \
            if (!name##_ring__empty(&ch->ring)) {                         \
                critical_exit(key);                                       \
                continue;                                                 \
            }                                                             \
            wait1_wait_locked(&ch->rx_wq, key);                           \
        }                                                                 \
        return EOK;                                                       \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_send(name *ch, msg_type msg) \
    {                                                                     \
        while (name##_try_send(ch, msg) != EOK) {                         \
            uint32_t key = critical_enter();                              \
            if (!name##_ring__full(&ch->ring)) {                          \
                critical_exit(key);                                       \
                continue;                                                 \
            }                                                             \
            wait1_wait_locked(&ch->tx_wq, key);                           \
        }                                                                 \
        return EOK;                                                       \
    }                                                                     \
    SPSC_STATIC_ASSERT(sizeof(name) >= sizeof(name##_ring_),              \
                       "MSG channel struct invariant")

/** @brief Static initializer for a channel defined with @ref MSG_CHANNEL_DEFINE. */
#define MSG_CHANNEL_INIT { SPSC_INIT, WAIT1_INIT, WAIT1_INIT }

/** @brief Returns the compile-time capacity of a message channel. */
#define MSG_CHANNEL_CAPACITY(ch) SPSC_CAPACITY(&(ch)->ring)

#endif /* OS_IPC_H */
