/**
 * @file os/include/os/task.h
 * @brief Public task storage wrappers over `<kernel/task.h>` and `<kernel/time.h>`.
 */

#ifndef OS_TASK_H
#define OS_TASK_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <kernel/task.h>
#include <kernel/time.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Number of 64-bit words reserved by opaque `task_storage_t`. */
#define TASK_OPAQUE_WORDS 12u

/**
 * @brief Opaque caller-owned static task control block storage.
 */
typedef struct {
    uint64_t words[TASK_OPAQUE_WORDS];
} __attribute__((aligned(16))) task_storage_t;

/** @brief Defines static opaque task storage (`<name>_tcb`) and stack (`<name>_stack`). */
#define TASK_STORAGE_DEFINE(name, stack_bytes)                                        \
    _Static_assert((stack_bytes) >= 512u, "Task stack must be >= 512 bytes");         \
    _Static_assert(((stack_bytes) % TASK_STACK_ALIGN) == 0u,                          \
                   "Task stack must be a multiple of TASK_STACK_ALIGN");              \
    static task_storage_t name##_tcb;                                                 \
    static TASK_STACK_DEFINE(name##_stack, (stack_bytes))

int os_task_create_static(task_storage_t *storage, void *stack_addr, size_t stack_bytes,
                          uint8_t priority, uint8_t detached,
                          void *(*entry)(void *), void *arg, task_id_t *out_id);

#ifdef __cplusplus
}
#endif

#endif /* OS_TASK_H */
