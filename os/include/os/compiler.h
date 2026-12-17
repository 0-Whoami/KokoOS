/**
 * @file os/include/os/compiler.h
 * @brief Compiler attribute wrappers, static assertions, and build-mode check controls.
 */

#ifndef OS_COMPILER_H
#define OS_COMPILER_H

#include <kernel/config.h>

#if defined(__GNUC__) || defined(__clang__)
/** @brief Marks listed 1-based pointer parameters as non-null at call sites. */
#define OS_NONNULL(...) __attribute__((nonnull(__VA_ARGS__)))
/** @brief Hints branch is likely taken. */
#define OS_LIKELY(x)    __builtin_expect(!!(x), 1)
/** @brief Hints branch is unlikely taken. */
#define OS_UNLIKELY(x)  __builtin_expect(!!(x), 0)
/** @brief Marks pure function with no observable side effects and no global memory reads. */
#define OS_CONST        __attribute__((const))
/** @brief Marks pure function with no observable side effects. */
#define OS_PURE         __attribute__((pure))
#else
#define OS_NONNULL(...)
#define OS_LIKELY(x)   (x)
#define OS_UNLIKELY(x) (x)
#define OS_CONST
#define OS_PURE
#endif

/** @brief Marks fallible return values so accidental discard warns cleanly across C/C++. */
#if defined(__cplusplus)
#define OS_WARN_UNUSED [[nodiscard]]
#elif defined(__has_c_attribute)
#if __has_c_attribute(nodiscard)
#define OS_WARN_UNUSED [[nodiscard]]
#else
#define OS_WARN_UNUSED
#endif
#else
#define OS_WARN_UNUSED
#endif

#ifdef __cplusplus
/** @brief Portable C/C++ compile-time assertion. */
#define OS_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
/** @brief Portable C/C++ alignment query. */
#define OS_ALIGNOF(type)            alignof(type)
#else
/** @brief Portable C/C++ compile-time assertion. */
#define OS_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#define OS_ALIGNOF(type)            _Alignof(type)
#endif

/** @brief Enables redundant runtime defensive pointer/invariant checks in debug builds. */
#ifndef ENABLE_RUNTIME_CHECKS
#define ENABLE_RUNTIME_CHECKS BUILD_DEBUG
#endif

#endif /* OS_COMPILER_H */
