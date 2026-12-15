/**
 * @file include/init.h
 * @brief Boot-time initcall registration macros and linker sections.
 */

#ifndef OS_INIT_H
#define OS_INIT_H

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

#define INIT_SECTION_ATTR(sec) \
    __attribute__((section(sec), used, aligned(INIT_ALIGNOF(init_call_t))))

#define INIT_ARCH(fn) \
    static const init_call_t INIT_CAT(_init1_, __COUNTER__) INIT_SECTION_ATTR(".init_1") = (fn)

#define INIT_DRIVER(fn) \
    static const init_call_t INIT_CAT(_init2_, __COUNTER__) INIT_SECTION_ATTR(".init_2") = (fn)

#define INIT_FS(fn) \
    static const init_call_t INIT_CAT(_init3_, __COUNTER__) INIT_SECTION_ATTR(".init_3") = (fn)

#ifdef __cplusplus
}
#endif

#endif /* OS_INIT_H */
