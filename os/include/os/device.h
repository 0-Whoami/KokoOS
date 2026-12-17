/**
 * @file os/include/os/device.h
 * @brief Static device driver descriptor and `.devices` linker-section registration.
 */

#ifndef OS_DEVICE_H
#define OS_DEVICE_H

#include <os/compiler.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Driver vtable registered in `.devices` for VFS/devfs dispatch.
 */
typedef struct {
    int  (*open)(void *ctx, int flags);                       /**< Optional open hook. */
    int  (*close)(void *ctx);                                 /**< Optional close hook. */
    long (*read)(void *ctx, void *buf, size_t count);         /**< Read up to `count` bytes. */
    long (*write)(void *ctx, const void *buf, size_t count);  /**< Write up to `count` bytes. */
    int  (*ioctl)(void *ctx, unsigned long request, void *arg); /**< Device-specific ioctl. */
} file_ops_t;

/**
 * @brief Named device descriptor placed in `.devices`.
 */
typedef struct {
    const char       *name; /**< NUL-terminated device name under `/dev/`. */
    const file_ops_t *ops;  /**< Driver vtable (non-null). */
    void             *ctx;  /**< Opaque driver context pointer passed to ops callbacks. */
} device_t;

/** @brief Section placement attribute for @ref device_t descriptors. */
#define DEV_SECTION_ATTR(sec) \
    __attribute__((section(sec), used, aligned(OS_ALIGNOF(device_t))))

/** @brief Declares an external device descriptor registered elsewhere via @ref DEVICE_DEFINE. */
#define DEVICE_DECLARE(ident) extern const device_t dev_##ident

/** @brief Returns a compile-time link-resolved pointer to device `dev_<ident>`. */
#define DEVICE_REF(ident) (&dev_##ident)

/**
 * @brief Defines a named device descriptor (`dev_<ident>`) with inline @ref file_ops_t fields.
 *
 * Enforces non-empty string literal `dev_name` at compile time and unique global anchor
 * `dev_<ident>` at link time.
 *
 * @param ident    Unique C identifier for link-time references (`DEVICE_REF(ident)`).
 * @param dev_name Non-empty string literal registered under `/dev/<dev_name>`.
 * @param dev_ctx  Driver context pointer passed to callbacks.
 */
#define DEVICE_DEFINE_WITH_OPS(ident, dev_name, dev_ctx, ...)                               \
    OS_STATIC_ASSERT(sizeof(dev_name) > 1u, "Device name must be a non-empty literal");     \
    static const file_ops_t _dev_ops_##ident = { __VA_ARGS__ };                             \
    extern const device_t   dev_##ident;                                                    \
    const device_t          dev_##ident DEV_SECTION_ATTR(".devices") = {                    \
        .name = (dev_name),                                                                 \
        .ops  = &_dev_ops_##ident,                                                          \
        .ctx  = (dev_ctx),                                                                  \
    }

/**
 * @brief Defines a simple stream device with explicit `read_fn` and `write_fn` identifiers.
 *
 * Takes function identifiers (`&(read_fn)`, `&(write_fn)`) to catch `NULL` or mismatched
 * signatures at compile time.
 *
 * @param ident    Unique C identifier (`dev_<ident>`).
 * @param dev_name Non-empty device name string literal.
 * @param read_fn  Read handler identifier (`long fn(void *, void *, size_t)`).
 * @param write_fn Write handler identifier (`long fn(void *, const void *, size_t)`).
 */
#define DEVICE_DEFINE_SIMPLE(ident, dev_name, read_fn, write_fn)                            \
    DEVICE_DEFINE_WITH_OPS(ident, dev_name, NULL,                                           \
                           .open  = NULL,                                                   \
                           .close = NULL,                                                   \
                           .read  = &(read_fn),                                             \
                           .write = &(write_fn),                                            \
                           .ioctl = NULL)

/** @brief Convenience alias matching `DEVICE_DEFINE(ident, dev_name, dev_ctx, ...)` naming. */
#define DEVICE_DEFINE(ident, dev_name, dev_ctx, ...) \
    DEVICE_DEFINE_WITH_OPS(ident, dev_name, dev_ctx, __VA_ARGS__)

/**
 * @brief Finds a registered device in `.devices` by name.
 *
 * @param[in] name NUL-terminated device name (non-null).
 * @return Matching descriptor or `NULL` if not found.
 */
const device_t *device_find(const char *name) OS_NONNULL(1) OS_PURE;

#ifdef __cplusplus
}
#endif

#endif /* OS_DEVICE_H */
