/**
 * @file include/os_config.h
 * @brief Public application-facing compile-time configuration (single-source via `config.h`).
 */

#ifndef OS_CONFIG_H
#define OS_CONFIG_H

#include "config.h"

#ifndef KERNEL_CONFIG_H
/** @brief Host target flag derived from `TARGET_ARMV7EM`. */
#define TARGET_HOST (!TARGET_ARMV7EM)

/** @brief Enables (`1`) condition variables (`os_cond_*`) when `ENABLE_SYNC == 1`. */
#define ENABLE_CONDVAR ENABLE_SYNC

#if TARGET_HOST
#define OS_ABI_STACK_ALIGN 16u
#else
#define OS_ABI_STACK_ALIGN 8u
#endif

#if HAS_MPU
#define TASK_STACK_ALIGN 32u
#elif TARGET_HOST
#define TASK_STACK_ALIGN 16u
#else
#define TASK_STACK_ALIGN 8u
#endif
#endif /* KERNEL_CONFIG_H */

/** @brief Number of 64-bit words reserved by opaque `task_storage_t`. */
#define TASK_OPAQUE_WORDS 12u

#endif /* OS_CONFIG_H */
