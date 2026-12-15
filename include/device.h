/**
 * @file include/device.h
 * @brief Static device driver descriptor and `.devices` linker-section registration.
 */

#ifndef OS_DEVICE_H
#define OS_DEVICE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;

typedef struct {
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

#define DEV_SECTION_ATTR(sec) \
    __attribute__((section(sec), used, aligned(DEV_ALIGNOF(device_t))))

#define DEVICE_DEFINE(...) \
    static const device_t DEV_CAT(_dev_, __COUNTER__) DEV_SECTION_ATTR(".devices") = { __VA_ARGS__ }

#define DEVICE_OPS(...) { __VA_ARGS__ }

#define DEV_DEFINE_OPS_INNER(id, dev_name, dev_ctx, ...)                          \
    static const file_ops_t DEV_CAT(_dev_ops_, id) = { __VA_ARGS__ };             \
    static const device_t DEV_CAT(_dev_, id)                                      \
        __attribute__((section(".devices"), used, aligned(DEV_ALIGNOF(device_t)))) = { \
        .name = (dev_name),                                                       \
        .ops  = &DEV_CAT(_dev_ops_, id),                                          \
        .ctx  = (dev_ctx),                                                        \
    }

#define DEVICE_DEFINE_WITH_OPS(dev_name, dev_ctx, ...) \
    DEV_DEFINE_OPS_INNER(__COUNTER__, (dev_name), (dev_ctx), __VA_ARGS__)

#define DEVICE_DEFINE_SIMPLE(dev_name, read_fn, write_fn) \
    DEV_DEFINE_OPS_INNER(__COUNTER__, (dev_name), NULL,   \
                         .open  = NULL,                   \
                         .close = NULL,                   \
                         .read  = (read_fn),              \
                         .write = (write_fn),             \
                         .ioctl = NULL)

const device_t *device_find(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* OS_DEVICE_H */
