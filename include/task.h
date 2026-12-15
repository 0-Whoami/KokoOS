/**
 * @file include/task.h
 * @brief Public task creation, lifecycle, sleep, and monotonic time APIs.
 */

#ifndef OS_TASK_H
#define OS_TASK_H

#include "os_config.h"
#include "status.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Opaque public task identifier (`0` = idle/invalid, `>= 1` = user task). */
typedef uint16_t task_id_t;

/**
 * @brief Opaque caller-owned static task control block storage.
 *
 * Verified at OS build time against the kernel's internal `task_t` size and alignment.
 */
typedef struct {
    uint64_t words[TASK_OPAQUE_WORDS];
} __attribute__((aligned(16))) task_storage_t;

/** @brief Declares a `TASK_STACK_ALIGN`-aligned static stack buffer. */
#define TASK_STACK_DEFINE(name, bytes) \
    uint8_t name[(bytes)] __attribute__((aligned(TASK_STACK_ALIGN)))

/** @brief Defines static opaque task storage (`<name>_tcb`) and stack (`<name>_stack`). */
#define TASK_STORAGE_DEFINE(name, stack_bytes)                                        \
    _Static_assert((stack_bytes) >= 512u, "Task stack must be >= 512 bytes");         \
    _Static_assert(((stack_bytes) % TASK_STACK_ALIGN) == 0u,                          \
                   "Task stack must be a multiple of TASK_STACK_ALIGN");              \
    static task_storage_t name##_tcb;                                                 \
    static TASK_STACK_DEFINE(name##_stack, (stack_bytes))

/**
 * @brief Creates a statically backed task from caller-owned `task_storage_t` and stack.
 *
 * @param[in]  storage     Pointer to `task_storage_t` (must outlive the task).
 * @param[in]  stack_addr  Aligned stack buffer (`>= 512` bytes).
 * @param[in]  stack_bytes Size of `stack_addr` in bytes.
 * @param[in]  priority    Priority in `[0, MAX_PRIORITIES - 2]` (`0` = highest).
 * @param[in]  detached    Non-zero for auto-reclaim on exit; `0` for joinable.
 * @param[in]  entry       Entry function (`void *(*)(void *)`).
 * @param[in]  arg         Argument passed to `entry`.
 * @param[out] out_id      Optional pointer receiving assigned `task_id_t`.
 * @return `OS_OK` on success or negative/positive `OS_E*` status (`OS_EINVAL`, `OS_EAGAIN`).
 */
int os_task_create_static(task_storage_t *storage, void *stack_addr, size_t stack_bytes,
                          uint8_t priority, uint8_t detached,
                          void *(*entry)(void *), void *arg, task_id_t *out_id);

/**
 * @brief Creates a pooled dynamic task (`ENABLE_DYN_TASK != 0`).
 */
int task_create(task_id_t *out_id, void *stack_addr, size_t stack_bytes,
                uint8_t priority, uint8_t detached,
                void *(*entry)(void *), void *arg);

/**
 * @brief Terminates the calling task.
 */
_Noreturn void task_exit(void *exit_value);

/**
 * @brief Waits for task @p id to exit and reclaims its slot (`ENABLE_TASK_JOIN != 0`).
 */
int task_join(task_id_t id, void **out_value);

/**
 * @brief Detaches task @p id (`ENABLE_TASK_JOIN != 0`).
 */
int task_detach(task_id_t id);

/**
 * @brief Returns the calling task's identifier.
 */
task_id_t task_self(void);

/**
 * @brief Yields execution to ready peers of equal or higher priority.
 */
void task_yield(void);

/**
 * @brief Returns elapsed monotonic time in microseconds since boot.
 */
uint64_t time_now_us(void);

/**
 * @brief Suspends the calling task for @p us microseconds (`0` yields).
 */
int task_sleep_us(uint64_t us);

/**
 * @brief Suspends the calling task for @p ms milliseconds (`0` yields).
 */
static inline int task_sleep_ms(uint32_t ms)
{
    return task_sleep_us((uint64_t)ms * 1000ULL);
}

#ifdef __cplusplus
}
#endif

#endif /* OS_TASK_H */
