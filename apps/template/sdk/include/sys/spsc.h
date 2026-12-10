#ifndef SYS_SPSC_H
#define SYS_SPSC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#include <errno.h>
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#define SPSC_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
template <size_t Cap> struct spsc_idx_sel_ { using type = uint32_t; };
template <size_t Cap> requires (Cap <= 32768u) struct spsc_idx_sel_<Cap> { using type = uint16_t; };
#define SPSC_IDX_TYPE_(cap) typename spsc_idx_sel_<(cap)>::type
#else
#define SPSC_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#define SPSC_IDX_TYPE_(cap)                                                   \
    __typeof__(_Generic((char(*)[((cap) <= 32768u) ? 1 : 2])0,                \
                        char(*)[1]: (uint16_t)0,                              \
                        char(*)[2]: (uint32_t)0))
#endif

/**
 * Defines a lock-free single-producer single-consumer typed ring buffer type.
 * Uses 16-bit indices (4 B metadata) when cap_pow2 <= 32768, else 32-bit.
 */
#define SPSC_DEFINE(name, elem_type, cap_pow2)                                \
    typedef struct name {                                                     \
        SPSC_STATIC_ASSERT(                                                   \
            (cap_pow2) >= 2u && (cap_pow2) <= 0x80000000u &&                  \
            (((cap_pow2) & ((cap_pow2) - 1u)) == 0u),                         \
            "SPSC capacity must be a power of 2 in [2, 2^31]");               \
        SPSC_IDX_TYPE_(cap_pow2) head;                                        \
        SPSC_IDX_TYPE_(cap_pow2) tail;                                        \
        elem_type buf[(cap_pow2)];                                            \
    } name

#define SPSC_INIT {}

/** Returns the compile-time element capacity of an SPSC queue pointer. */
#define SPSC_CAPACITY(q) (sizeof((q)->buf) / sizeof((q)->buf[0]))

/** Resets queue indices to empty (caller must ensure no concurrent access). */
#define spsc_reset(q) do {                                                    \
    __typeof__(q) _spsc_q = (q);                                              \
    __atomic_store_n(&_spsc_q->head, (__typeof__(_spsc_q->head))0u,           \
                     __ATOMIC_RELAXED);                                       \
    __atomic_store_n(&_spsc_q->tail, (__typeof__(_spsc_q->tail))0u,           \
                     __ATOMIC_RELAXED);                                       \
} while (0)

/** Returns the number of elements currently stored in the SPSC queue. */
#define spsc_count(q) ({                                                      \
    const __typeof__(*(q)) *_spsc_q = (q);                                    \
    uint32_t _spsc_h =                                                        \
        (uint32_t)__atomic_load_n(&_spsc_q->head, __ATOMIC_ACQUIRE);          \
    uint32_t _spsc_t =                                                        \
        (uint32_t)__atomic_load_n(&_spsc_q->tail, __ATOMIC_ACQUIRE);          \
    (size_t)((sizeof(_spsc_q->head) == 2u)                                    \
                 ? (uint32_t)(uint16_t)(_spsc_h - _spsc_t)                    \
                 : (uint32_t)(_spsc_h - _spsc_t));                            \
})

/** Returns true if the SPSC queue is empty. */
#define spsc_empty(q) ({                                                      \
    const __typeof__(*(q)) *_spsc_q = (q);                                    \
    __atomic_load_n(&_spsc_q->head, __ATOMIC_ACQUIRE) ==                      \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_ACQUIRE);                    \
})

/** Returns true if the SPSC queue is full. */
#define spsc_full(q) (spsc_count(q) >= SPSC_CAPACITY(q))

/** Pushes val into the SPSC queue (producer only). Returns 0 or -EAGAIN. */
#define spsc_push(q, val) ({                                                  \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->head) _spsc_h =                                       \
        __atomic_load_n(&_spsc_q->head, __ATOMIC_RELAXED);                    \
    __typeof__(_spsc_q->tail) _spsc_t =                                       \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_ACQUIRE);                    \
    int _spsc_rc = -EAGAIN;                                                   \
    if ((size_t)((__typeof__(_spsc_q->head))(_spsc_h - _spsc_t)) <            \
        SPSC_CAPACITY(_spsc_q)) {                                             \
        _spsc_q->buf[(size_t)_spsc_h & (SPSC_CAPACITY(_spsc_q) - 1u)] = (val);\
        __atomic_store_n(&_spsc_q->head,                                      \
                         (__typeof__(_spsc_q->head))(_spsc_h + 1u),           \
                         __ATOMIC_RELEASE);                                   \
        _spsc_rc = 0;                                                         \
    }                                                                         \
    _spsc_rc;                                                                 \
})

/** Pops the oldest element into *out_ptr (consumer only). Returns 0 or -EAGAIN. */
#define spsc_pop(q, out_ptr) ({                                               \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->buf[0]) *_spsc_out = (out_ptr);                       \
    __typeof__(_spsc_q->tail) _spsc_t =                                       \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_RELAXED);                    \
    __typeof__(_spsc_q->head) _spsc_h =                                       \
        __atomic_load_n(&_spsc_q->head, __ATOMIC_ACQUIRE);                    \
    int _spsc_rc = -EAGAIN;                                                   \
    if (_spsc_h != _spsc_t) {                                                 \
        if (_spsc_out) {                                                      \
            *_spsc_out =                                                      \
                _spsc_q->buf[(size_t)_spsc_t & (SPSC_CAPACITY(_spsc_q) - 1u)];\
        }                                                                     \
        __atomic_store_n(&_spsc_q->tail,                                      \
                         (__typeof__(_spsc_q->tail))(_spsc_t + 1u),           \
                         __ATOMIC_RELEASE);                                   \
        _spsc_rc = 0;                                                         \
    }                                                                         \
    _spsc_rc;                                                                 \
})

/** Zero-copy producer slot pointer; returns NULL when full. */
#define spsc_write_slot(q) ({                                                 \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->head) _spsc_h =                                       \
        __atomic_load_n(&_spsc_q->head, __ATOMIC_RELAXED);                    \
    __typeof__(_spsc_q->tail) _spsc_t =                                       \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_ACQUIRE);                    \
    (__typeof__(_spsc_q->buf[0]) *)                                           \
        (((size_t)((__typeof__(_spsc_q->head))(_spsc_h - _spsc_t)) <          \
          SPSC_CAPACITY(_spsc_q))                                             \
             ? &_spsc_q->buf[(size_t)_spsc_h & (SPSC_CAPACITY(_spsc_q) - 1u)] \
             : NULL);                                                         \
})

/** Publishes the slot obtained from spsc_write_slot() (producer only). */
#define spsc_write_commit(q) do {                                             \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->head) _spsc_h =                                       \
        __atomic_load_n(&_spsc_q->head, __ATOMIC_RELAXED);                    \
    __atomic_store_n(&_spsc_q->head,                                          \
                     (__typeof__(_spsc_q->head))(_spsc_h + 1u),               \
                     __ATOMIC_RELEASE);                                       \
} while (0)

/** Zero-copy consumer slot pointer; returns NULL when empty. */
#define spsc_read_slot(q) ({                                                  \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->tail) _spsc_t =                                       \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_RELAXED);                    \
    __typeof__(_spsc_q->head) _spsc_h =                                       \
        __atomic_load_n(&_spsc_q->head, __ATOMIC_ACQUIRE);                    \
    (__typeof__(_spsc_q->buf[0]) *)                                           \
        ((_spsc_h != _spsc_t)                                                 \
             ? &_spsc_q->buf[(size_t)_spsc_t & (SPSC_CAPACITY(_spsc_q) - 1u)] \
             : NULL);                                                         \
})

/** Releases the slot obtained from spsc_read_slot() (consumer only). */
#define spsc_read_commit(q) do {                                              \
    __typeof__(q) _spsc_q = (q);                                              \
    __typeof__(_spsc_q->tail) _spsc_t =                                       \
        __atomic_load_n(&_spsc_q->tail, __ATOMIC_RELAXED);                    \
    __atomic_store_n(&_spsc_q->tail,                                          \
                     (__typeof__(_spsc_q->tail))(_spsc_t + 1u),               \
                     __ATOMIC_RELEASE);                                       \
} while (0)

/** Byte-oriented lock-free SPSC ring over a caller-supplied power-of-2 buffer. */
typedef struct spsc_ring {
    uint8_t *buf;
    uint32_t mask;
    uint32_t head;
    uint32_t tail;
} spsc_ring_t;

static inline void spsc_copy_bytes_(uint8_t *dst, const uint8_t *src, size_t n)
{
    for (size_t i = 0u; i < n; i++) {
        dst[i] = src[i];
    }
}

/** Initializes a byte ring; returns 0 or -EINVAL if cap_pow2 is not a power of 2 >= 2. */
static inline int spsc_ring_init(spsc_ring_t *r, void *buf, size_t cap_pow2)
{
    if (!r || !buf || cap_pow2 < 2u || cap_pow2 > 0x80000000u ||
        (cap_pow2 & (cap_pow2 - 1u)) != 0u) {
        return -EINVAL;
    }
    r->buf  = (uint8_t *)buf;
    r->mask = (uint32_t)(cap_pow2 - 1u);
    __atomic_store_n(&r->head, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&r->tail, 0u, __ATOMIC_RELAXED);
    return 0;
}

/** Returns bytes currently available to read from the byte ring. */
static inline size_t spsc_ring_avail(const spsc_ring_t *r)
{
    uint32_t h = __atomic_load_n(&r->head, __ATOMIC_ACQUIRE);
    uint32_t t = __atomic_load_n(&r->tail, __ATOMIC_ACQUIRE);
    return (size_t)(h - t);
}

/** Returns free byte capacity remaining in the byte ring. */
static inline size_t spsc_ring_free(const spsc_ring_t *r)
{
    return ((size_t)r->mask + 1u) - spsc_ring_avail(r);
}

/** Writes up to len bytes into the ring (producer only); returns bytes written. */
static inline size_t spsc_ring_write(spsc_ring_t *r, const void *data, size_t len)
{
    uint32_t h = __atomic_load_n(&r->head, __ATOMIC_RELAXED);
    uint32_t t = __atomic_load_n(&r->tail, __ATOMIC_ACQUIRE);
    size_t cap = (size_t)r->mask + 1u;
    size_t space = cap - (size_t)(h - t);
    size_t n = (len < space) ? len : space;
    if (n == 0u) {
        return 0u;
    }
    size_t idx = (size_t)(h & r->mask);
    size_t first = cap - idx;
    if (first > n) {
        first = n;
    }
    const uint8_t *src = (const uint8_t *)data;
    spsc_copy_bytes_(r->buf + idx, src, first);
    if (n > first) {
        spsc_copy_bytes_(r->buf, src + first, n - first);
    }
    __atomic_store_n(&r->head, (uint32_t)(h + (uint32_t)n), __ATOMIC_RELEASE);
    return n;
}

/** Reads up to len bytes from the ring (consumer only); returns bytes read. */
static inline size_t spsc_ring_read(spsc_ring_t *r, void *out, size_t len)
{
    uint32_t t = __atomic_load_n(&r->tail, __ATOMIC_RELAXED);
    uint32_t h = __atomic_load_n(&r->head, __ATOMIC_ACQUIRE);
    size_t avail = (size_t)(h - t);
    size_t n = (len < avail) ? len : avail;
    if (n == 0u) {
        return 0u;
    }
    size_t cap = (size_t)r->mask + 1u;
    size_t idx = (size_t)(t & r->mask);
    size_t first = cap - idx;
    if (first > n) {
        first = n;
    }
    uint8_t *dst = (uint8_t *)out;
    spsc_copy_bytes_(dst, r->buf + idx, first);
    if (n > first) {
        spsc_copy_bytes_(dst + first, r->buf, n - first);
    }
    __atomic_store_n(&r->tail, (uint32_t)(t + (uint32_t)n), __ATOMIC_RELEASE);
    return n;
}

#endif /* SYS_SPSC_H */
