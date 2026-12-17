/**
 * @file os/include/os/ipc.h
 * @brief Typed SPSC inter-task message channels backed directly by 2-byte kernel wait queues.
 */

#ifndef OS_IPC_H
#define OS_IPC_H

#include <kernel/critical.h>
#include <kernel/status.h>
#include <kernel/waitq.h>
#include <os/spsc.h>

/**
 * @brief Defines a typed blocking SPSC channel struct (`ring` + `rx_wq` + `tx_wq`).
 *
 * @param name     Typedef struct name to define.
 * @param msg_type Element type stored in the channel ring buffer.
 * @param cap_pow2 Ring capacity (power of 2 in `[2, 2^31]`).
 */
#define MSG_CHANNEL_DEFINE(name, msg_type, cap_pow2)                      \
    SPSC_DEFINE(name##_ring_, msg_type, (cap_pow2));                      \
    typedef struct name {                                                 \
        name##_ring_ ring;                                                \
        waitq_t      rx_wq;                                               \
        waitq_t      tx_wq;                                               \
    } name

/** @brief Static initializer for a channel defined with @ref MSG_CHANNEL_DEFINE. */
#define MSG_CHANNEL_INIT { SPSC_INIT, WAITQ_INIT, WAITQ_INIT }

/** @brief Returns the compile-time capacity of a message channel. */
#define MSG_CHANNEL_CAPACITY(ch) SPSC_CAPACITY(&(ch)->ring)

/**
 * @brief Resets a message channel ring and both wait queues to empty.
 *
 * Must only be called when no concurrent producer or consumer is accessing `ch`.
 *
 * @param ch Channel pointer.
 */
#define msg_reset(ch) do {                                                \
    __typeof__(ch) _msg_ch = (ch);                                        \
    spsc_reset(&_msg_ch->ring);                                           \
    waitq_init(&_msg_ch->rx_wq);                                          \
    waitq_init(&_msg_ch->tx_wq);                                          \
} while (0)

/** @brief Returns the current number of queued messages in `ch`. */
#define msg_count(ch) spsc_count(&(ch)->ring)
/** @brief Returns true when no messages are queued in `ch`. */
#define msg_empty(ch) spsc_empty(&(ch)->ring)
/** @brief Returns true when `ch` has no free message slots. */
#define msg_full(ch)  spsc_full(&(ch)->ring)

/**
 * @brief Non-blocking send; wakes a blocked consumer if `rx_wq` is non-empty.
 *
 * @param ch  Channel pointer.
 * @param msg Value to enqueue.
 * @return `EOK` on success, `-EAGAIN` when full.
 */
#define msg_try_send(ch, msg) ({                                          \
    __typeof__(ch) _msg_ch = (ch);                                        \
    int _msg_rc = spsc_push(&_msg_ch->ring, (msg));                       \
    if (_msg_rc == EOK) {                                                 \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
        if (!waitq_empty(&_msg_ch->rx_wq)) {                              \
            (void)waitq_wake_one(&_msg_ch->rx_wq);                        \
        }                                                                 \
    }                                                                     \
    _msg_rc;                                                              \
})

/**
 * @brief Non-blocking receive; wakes a blocked producer if `tx_wq` is non-empty.
 *
 * @param ch      Channel pointer.
 * @param out_ptr Destination pointer for popped message.
 * @return `EOK` on success, `-EAGAIN` when empty.
 */
#define msg_try_recv(ch, out_ptr) ({                                      \
    __typeof__(ch) _msg_ch = (ch);                                        \
    int _msg_rc = spsc_pop(&_msg_ch->ring, (out_ptr));                    \
    if (_msg_rc == EOK) {                                                 \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
        if (!waitq_empty(&_msg_ch->tx_wq)) {                              \
            (void)waitq_wake_one(&_msg_ch->tx_wq);                        \
        }                                                                 \
    }                                                                     \
    _msg_rc;                                                              \
})

/** @brief Zero-copy producer slot reservation (`NULL` if full). */
#define msg_begin_send(ch) spsc_write_slot(&(ch)->ring)

/** @brief Commits a slot reserved by msg_begin_send() and wakes a waiting consumer. */
#define msg_end_send(ch) do {                                             \
    __typeof__(ch) _msg_ch = (ch);                                        \
    spsc_write_commit(&_msg_ch->ring);                                    \
    __atomic_signal_fence(__ATOMIC_SEQ_CST);                              \
    if (!waitq_empty(&_msg_ch->rx_wq)) {                                  \
        (void)waitq_wake_one(&_msg_ch->rx_wq);                            \
    }                                                                     \
} while (0)

/** @brief Zero-copy consumer slot peek (`NULL` if empty). */
#define msg_begin_recv(ch) spsc_read_slot(&(ch)->ring)

/** @brief Releases a slot peeked by msg_begin_recv() and wakes a waiting producer. */
#define msg_end_recv(ch) do {                                             \
    __typeof__(ch) _msg_ch = (ch);                                        \
    spsc_read_commit(&_msg_ch->ring);                                     \
    __atomic_signal_fence(__ATOMIC_SEQ_CST);                              \
    if (!waitq_empty(&_msg_ch->tx_wq)) {                                  \
        (void)waitq_wake_one(&_msg_ch->tx_wq);                            \
    }                                                                     \
} while (0)

/**
 * @brief Receives one message, blocking cleanly on `rx_wq` until data arrives.
 *
 * Rechecks `spsc_empty()` inside critical_enter() before sleeping so concurrent
 * preemption cannot cause a lost wakeup.
 *
 * @param ch      Channel pointer.
 * @param out_ptr Destination pointer for received message.
 * @return `EOK`.
 */
#define msg_recv(ch, out_ptr) ({                                          \
    __typeof__(ch) _msg_rch = (ch);                                       \
    __typeof__(_msg_rch->ring.buf[0]) *_msg_rout = (out_ptr);             \
    while (msg_try_recv(_msg_rch, _msg_rout) != EOK) {                    \
        uint32_t _msg_key = critical_enter();                             \
        if (!spsc_empty(&_msg_rch->ring)) {                               \
            critical_exit(_msg_key);                                      \
            continue;                                                     \
        }                                                                 \
        waitq_wait_locked(&_msg_rch->rx_wq, _msg_key);                    \
    }                                                                     \
    EOK;                                                                  \
})

/**
 * @brief Sends one message, blocking cleanly on `tx_wq` if the channel is full.
 *
 * Rechecks `spsc_full()` inside critical_enter() before sleeping so concurrent
 * preemption cannot cause a lost wakeup.
 *
 * @param ch  Channel pointer.
 * @param msg Value to send.
 * @return `EOK`.
 */
#define msg_send(ch, msg) ({                                              \
    __typeof__(ch) _msg_sch = (ch);                                       \
    __typeof__(_msg_sch->ring.buf[0]) _msg_sval = (msg);                  \
    while (msg_try_send(_msg_sch, _msg_sval) != EOK) {                    \
        uint32_t _msg_key = critical_enter();                             \
        if (!spsc_full(&_msg_sch->ring)) {                                \
            critical_exit(_msg_key);                                      \
            continue;                                                     \
        }                                                                 \
        waitq_wait_locked(&_msg_sch->tx_wq, _msg_key);                    \
    }                                                                     \
    EOK;                                                                  \
})

#endif /* OS_IPC_H */
