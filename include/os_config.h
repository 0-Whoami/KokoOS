/**
 * @file include/os_config.h
 * @brief Public application-facing compile-time configuration defaults.
 */

#ifndef OS_CONFIG_H
#define OS_CONFIG_H

#if defined(__has_include)
#if __has_include("config.h")
#include "config.h"
#endif
#endif

#ifndef TARGET_HOST
#define TARGET_HOST 0
#endif

#ifndef TARGET_ARMV7EM
#define TARGET_ARMV7EM 0
#endif

#ifndef MAX_PRIORITIES
#define MAX_PRIORITIES 32
#endif

#ifndef DEFAULT_STACK_SIZE
#if TARGET_HOST
#define DEFAULT_STACK_SIZE 65536u
#else
#define DEFAULT_STACK_SIZE 2048u
#endif
#endif

#ifndef HAS_MPU
#define HAS_MPU 0
#endif

#if TARGET_HOST
#define OS_ABI_STACK_ALIGN 16u
#else
#define OS_ABI_STACK_ALIGN 8u
#endif

#ifndef TASK_STACK_ALIGN
#if HAS_MPU
#define TASK_STACK_ALIGN 32u
#else
#define TASK_STACK_ALIGN OS_ABI_STACK_ALIGN
#endif
#endif

/** @brief Number of 64-bit words reserved by opaque `task_storage_t`. */
#define TASK_OPAQUE_WORDS 12u

#ifndef ENABLE_SYNC
#define ENABLE_SYNC 0
#endif

#ifndef ENABLE_CONDVAR
#define ENABLE_CONDVAR 0
#endif

#ifndef ENABLE_DYN_TASK
#define ENABLE_DYN_TASK 0
#endif

#ifndef ENABLE_TASK_JOIN
#define ENABLE_TASK_JOIN 0
#endif

#ifndef ENABLE_TASK_ERRNO
#define ENABLE_TASK_ERRNO 0
#endif

#ifndef ENABLE_APP_HOOKS
#define ENABLE_APP_HOOKS 0
#endif

#ifndef ENABLE_SLEEP_HOOKS
#define ENABLE_SLEEP_HOOKS 0
#endif

#ifndef ENABLE_EVENTS
#define ENABLE_EVENTS 0
#endif

#ifndef ENABLE_APP_SPAWN
#define ENABLE_APP_SPAWN 0
#endif

#ifndef MAX_SPAWN_SLOTS
#if ENABLE_APP_SPAWN
#define MAX_SPAWN_SLOTS 4
#else
#define MAX_SPAWN_SLOTS 0
#endif
#endif

#ifndef ENABLE_POSIX
#define ENABLE_POSIX 0
#endif

#ifndef ENABLE_DEVFS
#define ENABLE_DEVFS 0
#endif

#ifndef MAX_FILES
#if ENABLE_DEVFS
#define MAX_FILES 16
#else
#define MAX_FILES 0
#endif
#endif

#ifndef ENABLE_FD_ACCESS_CHECK
#define ENABLE_FD_ACCESS_CHECK 0
#endif

#ifndef ENABLE_LIBC
#define ENABLE_LIBC 0
#endif

#ifndef ENABLE_PRINTF_64
#define ENABLE_PRINTF_64 0
#endif

#ifndef PRINTF_BUF_SIZE
#if TARGET_HOST
#define PRINTF_BUF_SIZE 256
#else
#define PRINTF_BUF_SIZE 64
#endif
#endif

#endif /* OS_CONFIG_H */
