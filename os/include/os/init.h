/**
 * @file os/include/os/init.h
 * @brief Boot-time initcall registration macros ordered via `.init.*` linker sections.
 */

#ifndef OS_INIT_H
#define OS_INIT_H

#include <os/compiler.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Signature of a boot-time initialization callback (`0` on success). */
typedef int (*init_call_t)(void);

/** @brief Section placement attribute for initcall function pointers. */
#define INIT_SECTION_ATTR(sec) \
    __attribute__((section(sec), used, aligned(OS_ALIGNOF(init_call_t))))

/**
 * @brief Registers an initcall function identifier under section @p sec.
 *
 * Uses `&(fn)` without emitting a forward prototype so `static` functions remain valid
 * while `NULL`, `0`, or non-lvalue expressions fail compilation. Emits a unique global
 * `init_<ident>` symbol for link-time duplicate rejection.
 *
 * @param sec   Target ELF section name (`.init.1`, `.init.2`, `.init.3`).
 * @param ident Unique C identifier suffix for link-time anchor `init_<ident>`.
 * @param fn    Declared `int fn(void)` function identifier.
 */
#define INIT_DEFINE(sec, ident, fn) \
    extern const init_call_t init_##ident; \
    const init_call_t init_##ident INIT_SECTION_ATTR(sec) = &(fn)

/** @brief Registers an architecture/board initcall executed first during boot (`.init.1`). */
#define INIT_ARCH(fn)   INIT_DEFINE(".init.1", fn, fn)
/** @brief Registers a device driver initcall executed after arch init (`.init.2`). */
#define INIT_DRIVER(fn) INIT_DEFINE(".init.2", fn, fn)
/** @brief Registers a filesystem initcall executed after driver init (`.init.3`). */
#define INIT_FS(fn)     INIT_DEFINE(".init.3", fn, fn)

#ifdef __cplusplus
}
#endif

#endif /* OS_INIT_H */
