#ifndef SYS_INIT_H
#define SYS_INIT_H

typedef int (*init_call_t)(void);

#define INIT_CAT_INNER(a, b) a##b
#define INIT_CAT(a, b)       INIT_CAT_INNER(a, b)

#define INIT_ARCH(fn)                                                         \
    static const init_call_t INIT_CAT(_init1_, __COUNTER__)                   \
        __attribute__((section(".init_1"), used, retain,                      \
                       aligned(_Alignof(init_call_t)))) = (fn)

#define INIT_DRIVER(fn)                                                       \
    static const init_call_t INIT_CAT(_init2_, __COUNTER__)                   \
        __attribute__((section(".init_2"), used, retain,                      \
                       aligned(_Alignof(init_call_t)))) = (fn)

#define INIT_FS(fn)                                                           \
    static const init_call_t INIT_CAT(_init3_, __COUNTER__)                   \
        __attribute__((section(".init_3"), used, retain,                      \
                       aligned(_Alignof(init_call_t)))) = (fn)

#endif /* SYS_INIT_H */
