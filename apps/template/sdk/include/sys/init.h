#ifndef SYS_INIT_H
#define SYS_INIT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*init_call_t)(void);

#define INIT_CAT_INNER(a, b) a##b
#define INIT_CAT(a, b)       INIT_CAT_INNER(a, b)

#ifdef __cplusplus
#define INIT_ALIGNOF(t) alignof(t)
#else
#define INIT_ALIGNOF(t) _Alignof(t)
#endif

#if defined(__has_attribute)
#if __has_attribute(retain)
#define INIT_SECTION_ATTR(sec)                                                \
    __attribute__((section(sec), used, retain, aligned(INIT_ALIGNOF(init_call_t))))
#else
#define INIT_SECTION_ATTR(sec)                                                \
    __attribute__((section(sec), used, aligned(INIT_ALIGNOF(init_call_t))))
#endif
#else
#define INIT_SECTION_ATTR(sec)                                                \
    __attribute__((section(sec), used, aligned(INIT_ALIGNOF(init_call_t))))
#endif

#define INIT_ARCH(fn)                                                         \
    static const init_call_t INIT_CAT(_init1_, __COUNTER__)                   \
        INIT_SECTION_ATTR(".init_1") = (fn)

#define INIT_DRIVER(fn)                                                       \
    static const init_call_t INIT_CAT(_init2_, __COUNTER__)                   \
        INIT_SECTION_ATTR(".init_2") = (fn)

#define INIT_FS(fn)                                                           \
    static const init_call_t INIT_CAT(_init3_, __COUNTER__)                   \
        INIT_SECTION_ATTR(".init_3") = (fn)

#ifdef __cplusplus
}
#endif

#endif /* SYS_INIT_H */
