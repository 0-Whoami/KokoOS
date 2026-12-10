#ifndef SYS_IPC_H
#define SYS_IPC_H

#include "spsc.h"
#include "event.h"

enum {
    MSG_EVENT_DATA  = 1u << 0,
    MSG_EVENT_SPACE = 1u << 1,
};

/**
 * Defines a zero-copy, zero-heap inter-task typed message channel combining a
 * compile-time checked SPSC ring buffer and a 4-byte atomic event_flags_t.
 */
#define MSG_CHANNEL_DEFINE(name, msg_type, cap_pow2)                          \
    SPSC_DEFINE(name##_ring_, msg_type, (cap_pow2));                          \
    typedef struct name {                                                     \
        name##_ring_  ring;                                                   \
        event_flags_t events;                                                 \
    } name

#define MSG_CHANNEL_INIT { SPSC_INIT, EVENT_FLAGS_INIT }

/** Returns compile-time message capacity of the channel. */
#define MSG_CHANNEL_CAPACITY(ch) SPSC_CAPACITY(&(ch)->ring)

/** Resets channel ring and clears notification flags (when quiescent). */
#define msg_reset(ch) do {                                                    \
    __typeof__(ch) _msg_ch = (ch);                                            \
    spsc_reset(&_msg_ch->ring);                                               \
    event_flags_init(&_msg_ch->events);                                       \
} while (0)

#define msg_count(ch) spsc_count(&(ch)->ring)
#define msg_empty(ch) spsc_empty(&(ch)->ring)
#define msg_full(ch)  spsc_full(&(ch)->ring)

/** Non-blocking typed send (producer only). Returns 0 or -EAGAIN. */
#define msg_try_send(ch, msg) ({                                              \
    __typeof__(ch) _msg_ch = (ch);                                            \
    int _msg_rc = spsc_push(&_msg_ch->ring, (msg));                           \
    if (_msg_rc == 0) {                                                       \
        (void)event_flags_set(&_msg_ch->events, MSG_EVENT_DATA);              \
    }                                                                         \
    _msg_rc;                                                                  \
})

/** Non-blocking typed receive (consumer only). Returns 0 or -EAGAIN. */
#define msg_try_recv(ch, out_ptr) spsc_pop(&(ch)->ring, (out_ptr))

/** Zero-copy send: acquires writable slot pointer or NULL if full. */
#define msg_begin_send(ch) spsc_write_slot(&(ch)->ring)

/** Zero-copy send: publishes slot and notifies consumer. */
#define msg_end_send(ch) do {                                                 \
    __typeof__(ch) _msg_ch = (ch);                                            \
    spsc_write_commit(&_msg_ch->ring);                                        \
    (void)event_flags_set(&_msg_ch->events, MSG_EVENT_DATA);                  \
} while (0)

/** Zero-copy recv: acquires readable slot pointer or NULL if empty. */
#define msg_begin_recv(ch) spsc_read_slot(&(ch)->ring)

/** Zero-copy recv: releases consumed slot back to producer. */
#define msg_end_recv(ch) spsc_read_commit(&(ch)->ring)

/** Blocking receive (consumer only); yields while waiting for data. */
#define msg_recv(ch, out_ptr) ({                                              \
    __typeof__(ch) _msg_rch = (ch);                                           \
    __typeof__(_msg_rch->ring.buf[0]) *_msg_rout = (out_ptr);                 \
    while (spsc_pop(&_msg_rch->ring, _msg_rout) != 0) {                       \
        (void)event_flags_wait_any(&_msg_rch->events, MSG_EVENT_DATA);        \
    }                                                                         \
    0;                                                                        \
})

/** Blocking send (producer only); yields while ring is full. */
#define msg_send(ch, msg) ({                                                  \
    __typeof__(ch) _msg_sch = (ch);                                           \
    __typeof__(_msg_sch->ring.buf[0]) _msg_sval = (msg);                      \
    while (msg_try_send(_msg_sch, _msg_sval) != 0) {                          \
        (void)pthread_yield();                                                \
    }                                                                         \
    0;                                                                        \
})

#if ENABLE_CONDVAR

/** Condvar-backed typed message channel (ring + 12-byte event_wait_group_t). */
#define MSG_COND_CHANNEL_DEFINE(name, msg_type, cap_pow2)                     \
    SPSC_DEFINE(name##_ring_, msg_type, (cap_pow2));                          \
    typedef struct name {                                                     \
        name##_ring_       ring;                                              \
        event_wait_group_t wg;                                                \
    } name

#define MSG_COND_CHANNEL_INIT { SPSC_INIT, EVENT_WAIT_GROUP_INIT }

#define msg_cond_init(ch) ({                                                  \
    __typeof__(ch) _msg_ch = (ch);                                            \
    spsc_reset(&_msg_ch->ring);                                               \
    event_wait_group_init(&_msg_ch->wg);                                      \
})

#define msg_cond_destroy(ch) event_wait_group_destroy(&(ch)->wg)

#define msg_cond_try_send(ch, msg) ({                                         \
    __typeof__(ch) _msg_ch = (ch);                                            \
    int _msg_rc = spsc_push(&_msg_ch->ring, (msg));                           \
    if (_msg_rc == 0) {                                                       \
        event_wait_group_set(&_msg_ch->wg, MSG_EVENT_DATA);                   \
    }                                                                         \
    _msg_rc;                                                                  \
})

#define msg_cond_try_recv(ch, out_ptr) ({                                     \
    __typeof__(ch) _msg_ch = (ch);                                            \
    int _msg_rc = spsc_pop(&_msg_ch->ring, (out_ptr));                        \
    if (_msg_rc == 0) {                                                       \
        event_wait_group_set(&_msg_ch->wg, MSG_EVENT_SPACE);                  \
    }                                                                         \
    _msg_rc;                                                                  \
})

#define msg_cond_recv(ch, out_ptr) ({                                         \
    __typeof__(ch) _msg_crch = (ch);                                          \
    __typeof__(_msg_crch->ring.buf[0]) *_msg_crout = (out_ptr);               \
    while (msg_cond_try_recv(_msg_crch, _msg_crout) != 0) {                   \
        (void)event_wait_group_wait_any(&_msg_crch->wg, MSG_EVENT_DATA);      \
    }                                                                         \
    0;                                                                        \
})

#define msg_cond_send(ch, msg) ({                                             \
    __typeof__(ch) _msg_csch = (ch);                                          \
    __typeof__(_msg_csch->ring.buf[0]) _msg_csval = (msg);                    \
    while (msg_cond_try_send(_msg_csch, _msg_csval) != 0) {                   \
        (void)event_wait_group_wait_any(&_msg_csch->wg, MSG_EVENT_SPACE);     \
    }                                                                         \
    0;                                                                        \
})

#endif /* ENABLE_CONDVAR */

#endif /* SYS_IPC_H */
