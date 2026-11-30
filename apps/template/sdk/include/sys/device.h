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

#define DEVICE_DEFINE(...)                                                    \
    static const device_t DEV_CAT(_dev_, __COUNTER__)                         \
        __attribute__((section(".devices"), used, retain,                     \
                       aligned(_Alignof(device_t)))) = { __VA_ARGS__ }

/** Looks up a registered device by name (without "/dev/" prefix). */
const device_t *device_find(const char *name);

#endif /* SYS_DEVICE_H */
