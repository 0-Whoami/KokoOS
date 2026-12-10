#ifndef SYS_DEVICE_H
#define SYS_DEVICE_H

#include <stddef.h>

typedef struct file_ops {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;

typedef struct device {
    const char       *name;
    const file_ops_t *ops;
    void             *ctx;
} device_t;

#define DEV_CAT_INNER(a, b) a##b
#define DEV_CAT(a, b)       DEV_CAT_INNER(a, b)

#ifdef __cplusplus
#define DEV_ALIGNOF(t) alignof(t)
#else
#define DEV_ALIGNOF(t) _Alignof(t)
#endif

/** Defines a device entry placed in the `.devices` linker section. */
#if defined(__has_attribute)
#if __has_attribute(retain)
#define DEV_SECTION_ATTR(sec)                                                 \
    __attribute__((section(sec), used, retain, aligned(DEV_ALIGNOF(device_t))))
#else
#define DEV_SECTION_ATTR(sec)                                                 \
    __attribute__((section(sec), used, aligned(DEV_ALIGNOF(device_t))))
#endif
#else
#define DEV_SECTION_ATTR(sec)                                                 \
    __attribute__((section(sec), used, aligned(DEV_ALIGNOF(device_t))))
#endif

#define DEVICE_DEFINE(...)                                                    \
    static const device_t DEV_CAT(_dev_, __COUNTER__)                         \
        DEV_SECTION_ATTR(".devices") = { __VA_ARGS__ }

/** Builds a `file_ops_t` designated initializer; omitted handlers default to NULL. */
#define DEVICE_OPS(...) { __VA_ARGS__ }

#define DEV_DEFINE_OPS_INNER(id, dev_name, dev_ctx, ...)                      \
    static const file_ops_t DEV_CAT(_dev_ops_, id) = { __VA_ARGS__ };         \
    static const device_t DEV_CAT(_dev_, id)                                  \
        __attribute__((section(".devices"), used, retain,                     \
                       aligned(DEV_ALIGNOF(device_t)))) = {                   \
        .name = (dev_name),                                                   \
        .ops  = &DEV_CAT(_dev_ops_, id),                                      \
        .ctx  = (dev_ctx),                                                    \
    }

/** Defines a device and its inline `file_ops_t` table together. */
#define DEVICE_DEFINE_WITH_OPS(dev_name, dev_ctx, ...)                        \
    DEV_DEFINE_OPS_INNER(__COUNTER__, (dev_name), (dev_ctx), __VA_ARGS__)

/** Defines a stateless read/write device with NULL open/close/ioctl handlers. */
#define DEVICE_DEFINE_SIMPLE(dev_name, read_fn, write_fn)                     \
    DEV_DEFINE_OPS_INNER(__COUNTER__, (dev_name), NULL,                       \
                         .open  = NULL,                                       \
                         .close = NULL,                                       \
                         .read  = (read_fn),                                  \
                         .write = (write_fn),                                 \
                         .ioctl = NULL)

/** Looks up a registered device by name (without "/dev/" prefix). */
const device_t *device_find(const char *name);

#endif /* SYS_DEVICE_H */
