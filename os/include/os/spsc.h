/**
 * @file os/include/os/spsc.h
 * @brief Lock-free single-producer single-consumer typed queues and byte rings.
 */

#ifndef OS_SPSC_H
#define OS_SPSC_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef ARCH_SMP
/** @brief Selects SMP hardware barriers (`1`) vs uniprocessor compiler fences (`0`). */
#define ARCH_SMP 0
#endif

#if ARCH_SMP
/** @brief Loads `*ptr` into `dst` with acquire ordering (SMP hardware barrier). */
#define SPSC_LOAD_ACQ(dst, ptr)  ((dst) = __atomic_load_n((ptr), __ATOMIC_ACQUIRE))
/** @brief Stores `val` to `*ptr` with release ordering (SMP hardware barrier). */
#define SPSC_STORE_REL(ptr, val) __atomic_store_n((ptr), (val), __ATOMIC_RELEASE)
/** @brief Full barrier synchronizing ring updates with waiter checks on SMP. */
#define SPSC_WAKE_FENCE()        __atomic_thread_fence(__ATOMIC_SEQ_CST)
#else
/** @brief Loads `*ptr` into `dst` relaxed followed by a UP compiler barrier (zero `dmb`). */
#define SPSC_LOAD_ACQ(dst, ptr)                                           \
    do {                                                                  \
        (dst) = __atomic_load_n((ptr), __ATOMIC_RELAXED);                 \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
    } while (0)
/** @brief UP compiler barrier followed by a relaxed store to `*ptr` (zero `dmb`). */
#define SPSC_STORE_REL(ptr, val)                                          \
    do {                                                                  \
        __atomic_signal_fence(__ATOMIC_SEQ_CST);                          \
        __atomic_store_n((ptr), (val), __ATOMIC_RELAXED);                 \
    } while (0)
/** @brief UP compiler barrier synchronizing ring updates with waiter checks (zero `dmb`). */
#define SPSC_WAKE_FENCE()        __atomic_signal_fence(__ATOMIC_SEQ_CST)
#endif

#ifdef __cplusplus
/** @brief Compile-time static assertion portable between C and C++. */
#define SPSC_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
/** @brief Marks generated inline helpers unused-safe under `-Wunused-function`. */
#define SPSC_MAYBE_UNUSED [[maybe_unused]]
template <size_t Cap> struct spsc_idx_sel_ {
    using type = uint32_t;
};
template <size_t Cap> requires (Cap > 128u && Cap <= 32768u) struct spsc_idx_sel_<Cap> {
    using type = uint16_t;
};
template <size_t Cap> requires (Cap <= 128u) struct spsc_idx_sel_<Cap> {
    using type = uint8_t;
};
#define SPSC_IDX_TYPE_(cap) typename spsc_idx_sel_<(cap)>::type
extern "C" {
#else
/** @brief Compile-time static assertion portable between C and C++. */
#define SPSC_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202000L
/** @brief Marks generated inline helpers unused-safe under `-Wunused-function`. */
#define SPSC_MAYBE_UNUSED [[maybe_unused]]
#else
/** @brief Marks generated inline helpers unused-safe under `-Wunused-function`. */
#define SPSC_MAYBE_UNUSED __attribute__((unused))
#endif
/**
 * @brief Selects the narrowest unsigned index type able to track `cap` unambiguously.
 *
 * Strictly used by the 3-argument convenience macro @ref SPSC_DEFINE; all queue
 * operations are pure typed `static inline` functions with zero GNU extensions.
 */
#define SPSC_IDX_TYPE_(cap)                                               \
    __typeof__(_Generic((char(*)[((cap) <= 128u) ? 1                      \
                                 : (((cap) <= 32768u) ? 2 : 3)])0,        \
                        char(*)[1]: (uint8_t)0,                           \
                        char(*)[2]: (uint16_t)0,                          \
                        char(*)[3]: (uint32_t)0))
#endif

/**
 * @brief Defines a typed lock-free SPSC queue struct and its `static inline` operations.
 *
 * Pure ISO C23 / C++20 generator (zero `_Generic`, zero GNU statement expressions).
 * Generates the following functions for queue type `name`:
 * - `void name_reset(name *q)` (single-threaded reset only)
 * - `size_t name_count(const name *q)`
 * - `bool name_empty(const name *q)`
 * - `bool name_full(const name *q)`
 * - `int name_push(name *q, elem_type val)` (`0` on success, `-EAGAIN` when full)
 * - `int name_pop(name *q, elem_type *out)` (`0` on success, `-EAGAIN` when empty)
 * - `elem_type *name_write_slot(name *q)` (zero-copy slot, `NULL` when full)
 * - `void name_write_commit(name *q)`
 * - `elem_type *name_read_slot(name *q)` (zero-copy peek, `NULL` when empty)
 * - `void name_read_commit(name *q)`
 *
 * @param name      Typedef struct name and function prefix.
 * @param elem_type Element type stored in the ring buffer.
 * @param cap_pow2  Capacity (power of 2 in `[2, 2^31]`).
 * @param idx_type  Unsigned index type (`uint8_t` for `<= 128`, `uint16_t` for `<= 32768`, `uint32_t` otherwise).
 */
#define SPSC_DEFINE_EX(name, elem_type, cap_pow2, idx_type)               \
    typedef idx_type name##_idx_t;                                        \
    typedef struct name {                                                 \
        SPSC_STATIC_ASSERT(                                               \
            (cap_pow2) >= 2u && (cap_pow2) <= 0x80000000u &&              \
            (((cap_pow2) & ((cap_pow2) - 1u)) == 0u),                     \
            "SPSC capacity must be a power of 2 in [2, 2^31]");           \
        SPSC_STATIC_ASSERT(                                               \
            sizeof(name##_idx_t) == 4u ||                                 \
            (sizeof(name##_idx_t) == 2u && (cap_pow2) <= 32768u) ||       \
            (sizeof(name##_idx_t) == 1u && (cap_pow2) <= 128u),           \
            "SPSC index type is too narrow for capacity");                \
        name##_idx_t head;                                                \
        name##_idx_t tail;                                                \
        elem_type    buf[(cap_pow2)];                                     \
    } name;                                                               \
    SPSC_MAYBE_UNUSED static inline void name##_reset(name *q)            \
    {                                                                     \
        __atomic_store_n(&q->head, (name##_idx_t)0u, __ATOMIC_RELAXED);   \
        __atomic_store_n(&q->tail, (name##_idx_t)0u, __ATOMIC_RELAXED);   \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline size_t name##_count(const name *q)    \
    {                                                                     \
        name##_idx_t h, t;                                                \
        SPSC_LOAD_ACQ(h, &q->head);                                       \
        SPSC_LOAD_ACQ(t, &q->tail);                                       \
        return (size_t)(name##_idx_t)(h - t);                             \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline bool name##_empty(const name *q)      \
    {                                                                     \
        name##_idx_t h, t;                                                \
        SPSC_LOAD_ACQ(h, &q->head);                                       \
        SPSC_LOAD_ACQ(t, &q->tail);                                       \
        return h == t;                                                    \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline bool name##_full(const name *q)       \
    {                                                                     \
        return name##_count(q) >= (size_t)(cap_pow2);                     \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_push(name *q, elem_type val) \
    {                                                                     \
        name##_idx_t h = __atomic_load_n(&q->head, __ATOMIC_RELAXED);     \
        name##_idx_t t;                                                   \
        SPSC_LOAD_ACQ(t, &q->tail);                                       \
        if ((size_t)(name##_idx_t)(h - t) >= (size_t)(cap_pow2)) {        \
            return -EAGAIN;                                               \
        }                                                                 \
        q->buf[(size_t)h & ((size_t)(cap_pow2) - 1u)] = val;              \
        SPSC_STORE_REL(&q->head, (name##_idx_t)(h + 1u));                 \
        return 0;                                                         \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline int name##_pop(name *q, elem_type *out) \
    {                                                                     \
        name##_idx_t t = __atomic_load_n(&q->tail, __ATOMIC_RELAXED);     \
        name##_idx_t h;                                                   \
        SPSC_LOAD_ACQ(h, &q->head);                                       \
        if (h == t) {                                                     \
            return -EAGAIN;                                               \
        }                                                                 \
        if (out != NULL) {                                                \
            *out = q->buf[(size_t)t & ((size_t)(cap_pow2) - 1u)];         \
        }                                                                 \
        SPSC_STORE_REL(&q->tail, (name##_idx_t)(t + 1u));                 \
        return 0;                                                         \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline elem_type *name##_write_slot(name *q) \
    {                                                                     \
        name##_idx_t h = __atomic_load_n(&q->head, __ATOMIC_RELAXED);     \
        name##_idx_t t;                                                   \
        SPSC_LOAD_ACQ(t, &q->tail);                                       \
        if ((size_t)(name##_idx_t)(h - t) >= (size_t)(cap_pow2)) {        \
            return NULL;                                                  \
        }                                                                 \
        return &q->buf[(size_t)h & ((size_t)(cap_pow2) - 1u)];            \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline void name##_write_commit(name *q)     \
    {                                                                     \
        name##_idx_t h = __atomic_load_n(&q->head, __ATOMIC_RELAXED);     \
        SPSC_STORE_REL(&q->head, (name##_idx_t)(h + 1u));                 \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline elem_type *name##_read_slot(name *q)  \
    {                                                                     \
        name##_idx_t t = __atomic_load_n(&q->tail, __ATOMIC_RELAXED);     \
        name##_idx_t h;                                                   \
        SPSC_LOAD_ACQ(h, &q->head);                                       \
        if (h == t) {                                                     \
            return NULL;                                                  \
        }                                                                 \
        return &q->buf[(size_t)t & ((size_t)(cap_pow2) - 1u)];            \
    }                                                                     \
    SPSC_MAYBE_UNUSED static inline void name##_read_commit(name *q)      \
    {                                                                     \
        name##_idx_t t = __atomic_load_n(&q->tail, __ATOMIC_RELAXED);     \
        SPSC_STORE_REL(&q->tail, (name##_idx_t)(t + 1u));                 \
    }                                                                     \
    SPSC_STATIC_ASSERT(sizeof(name) >= sizeof(name##_idx_t) * 2u,         \
                       "SPSC struct invariant")

/**
 * @brief Convenience wrapper around @ref SPSC_DEFINE_EX that picks the narrowest index type.
 *
 * Uses `_Generic` (C11/C23) or a C++20 `requires` specialization strictly once
 * for the `name_idx_t` typedef; all generated queue operations are typed
 * `static inline` functions.
 *
 * @param name      Typedef struct name and function prefix.
 * @param elem_type Element type stored in the ring buffer.
 * @param cap_pow2  Capacity (power of 2 in `[2, 2^31]`).
 */
#define SPSC_DEFINE(name, elem_type, cap_pow2)                            \
    SPSC_DEFINE_EX(name, elem_type, (cap_pow2), SPSC_IDX_TYPE_(cap_pow2))

/** @brief Static initializer for a queue defined with @ref SPSC_DEFINE or @ref SPSC_DEFINE_EX. */
#define SPSC_INIT {}

/** @brief Returns the compile-time capacity of a queue. */
#define SPSC_CAPACITY(q) (sizeof((q)->buf) / sizeof((q)->buf[0]))

/** @brief Lock-free single-producer single-consumer byte ring buffer. */
typedef struct spsc_ring {
    uint8_t *buf;  /**< Backing byte buffer (power-of-two length). */
    uint32_t mask; /**< Capacity minus one. */
    uint32_t head; /**< Producer write index. */
    uint32_t tail; /**< Consumer read index. */
} spsc_ring_t;

/**
 * @brief Initializes a byte ring buffer.
 *
 * @param r        Ring descriptor.
 * @param buf      Backing storage pointer.
 * @param cap_pow2 Buffer size in bytes (power of 2 in `[2, 2^31]`).
 * @return `0` on success, `-EINVAL` on invalid parameters.
 */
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

/** @brief Returns bytes currently available to read from `r`. */
static inline size_t spsc_ring_avail(const spsc_ring_t *r)
{
    uint32_t h, t;
    SPSC_LOAD_ACQ(h, &r->head);
    SPSC_LOAD_ACQ(t, &r->tail);
    return (size_t)(h - t);
}

/** @brief Returns free bytes available to write into `r`. */
static inline size_t spsc_ring_free(const spsc_ring_t *r)
{
    return ((size_t)r->mask + 1u) - spsc_ring_avail(r);
}

/**
 * @brief Writes up to `len` bytes into `r`.
 *
 * @param r    Ring descriptor.
 * @param data Source bytes.
 * @param len  Requested byte count.
 * @return Number of bytes actually written.
 */
static inline size_t spsc_ring_write(spsc_ring_t *r, const void *data, size_t len)
{
    uint32_t h = __atomic_load_n(&r->head, __ATOMIC_RELAXED);
    uint32_t t;
    SPSC_LOAD_ACQ(t, &r->tail);
    size_t   cap   = (size_t)r->mask + 1u;
    size_t   space = cap - (size_t)(h - t);
    size_t   n     = (len < space) ? len : space;
    if (n == 0u) {
        return 0u;
    }
    size_t idx   = (size_t)(h & r->mask);
    size_t first = cap - idx;
    if (first > n) {
        first = n;
    }
    const uint8_t *src = (const uint8_t *)data;
    __builtin_memcpy(r->buf + idx, src, first);
    size_t rem = n - first;
    if (rem > 0u && rem <= idx) {
        __builtin_memcpy(r->buf, src + first, rem);
    }
    SPSC_STORE_REL(&r->head, (uint32_t)(h + (uint32_t)n));
    return n;
}

/**
 * @brief Reads up to `len` bytes from `r`.
 *
 * @param r   Ring descriptor.
 * @param out Destination buffer.
 * @param len Maximum bytes to read.
 * @return Number of bytes actually read.
 */
static inline size_t spsc_ring_read(spsc_ring_t *r, void *out, size_t len)
{
    uint32_t t = __atomic_load_n(&r->tail, __ATOMIC_RELAXED);
    uint32_t h;
    SPSC_LOAD_ACQ(h, &r->head);
    size_t   avail = (size_t)(h - t);
    size_t   n     = (len < avail) ? len : avail;
    if (n == 0u) {
        return 0u;
    }
    size_t cap   = (size_t)r->mask + 1u;
    size_t idx   = (size_t)(t & r->mask);
    size_t first = cap - idx;
    if (first > n) {
        first = n;
    }
    uint8_t *dst = (uint8_t *)out;
    __builtin_memcpy(dst, r->buf + idx, first);
    size_t rem = n - first;
    if (rem > 0u && rem <= idx) {
        __builtin_memcpy(dst + first, r->buf, rem);
    }
    SPSC_STORE_REL(&r->tail, (uint32_t)(t + (uint32_t)n));
    return n;
}

#ifdef __cplusplus
}
#endif

#endif /* OS_SPSC_H */
