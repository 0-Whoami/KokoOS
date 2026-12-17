/**
 * @file lib/posix/include/pthread.h
 * @brief Header-only POSIX threads, mutex, and condvar wrappers (`LIBS=posix`).
 *
 * Pure `static inline` implementation generating zero global ELF symbols and
 * negating KokoOS `EOK`/`-Exxx` status codes into positive POSIX `0`/`Exxx` returns.
 */

#ifndef POSIX_PTHREAD_H
#define POSIX_PTHREAD_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <kernel/sync.h>
#include <kernel/task.h>
#include <stddef.h>
#include <stdint.h>

#if !ENABLE_SYNC
#error "POSIX <pthread.h> requires KERNEL_MODULES+=sync (ENABLE_SYNC=1)"
#endif
#if !ENABLE_DYN_TASK
#error "POSIX <pthread.h> requires KERNEL_MODULES+=dyn_task (ENABLE_DYN_TASK=1)"
#endif
#if !ENABLE_TASK_JOIN
#error "POSIX <pthread.h> requires KERNEL_MODULES+=join (ENABLE_TASK_JOIN=1)"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** @brief POSIX thread handle mapped onto native @ref task_id_t. */
typedef task_id_t pthread_t;

/** @brief Thread creation attributes supported by KokoOS. */
typedef struct {
    void   *stack_addr; /**< Optional caller-supplied stack buffer (`NULL` = dynamic pool). */
    size_t  stack_size; /**< Stack size in bytes. */
    uint8_t priority;   /**< Scheduler priority (`0..MAX_PRIORITIES-2`). */
    uint8_t detached;   /**< `PTHREAD_CREATE_JOINABLE` or `PTHREAD_CREATE_DETACHED`. */
} pthread_attr_t;

#define PTHREAD_CREATE_JOINABLE 0 /**< Joinable thread detach state. */
#define PTHREAD_CREATE_DETACHED 1 /**< Detached thread detach state. */

/** @brief Converts KokoOS `EOK`/`-Exxx` return code to POSIX `0`/`+Exxx` without branching. */
static inline int posix_status_(int rc)
{
    return -rc;
}

#define POSIX_DEF_PRIO_ ((uint8_t)((MAX_PRIORITIES > 17u) ? 16u : ((MAX_PRIORITIES) / 2u)))

/** @brief Initializes thread attributes `attr` to KokoOS defaults. */
static inline int pthread_attr_init(pthread_attr_t *attr)
{
    if (!attr) {
        return EINVAL;
    }
    attr->stack_addr = NULL;
    attr->stack_size = DEFAULT_STACK_SIZE;
    attr->priority   = POSIX_DEF_PRIO_;
    attr->detached   = PTHREAD_CREATE_JOINABLE;
    return 0;
}

/** @brief Destroys thread attributes `attr` (no-op). */
static inline int pthread_attr_destroy(pthread_attr_t *attr)
{
    return attr ? 0 : EINVAL;
}

/** @brief Configures explicit stack address and size on `attr`. */
static inline int pthread_attr_setstack(pthread_attr_t *attr, void *stack_addr, size_t stack_size)
{
    if (!attr || !stack_addr || stack_size < 512u) {
        return EINVAL;
    }
    attr->stack_addr = stack_addr;
    attr->stack_size = stack_size;
    return 0;
}

/** @brief Records desired stack size on `attr` (`>= 512`). */
static inline int pthread_attr_setstacksize(pthread_attr_t *attr, size_t stack_size)
{
    if (!attr || stack_size < 512u) {
        return EINVAL;
    }
    attr->stack_size = stack_size;
    return 0;
}

/** @brief Sets joinable or detached state on `attr`. */
static inline int pthread_attr_setdetachstate(pthread_attr_t *attr, int detachstate)
{
    if (!attr || (detachstate != PTHREAD_CREATE_JOINABLE && detachstate != PTHREAD_CREATE_DETACHED)) {
        return EINVAL;
    }
    attr->detached = (uint8_t)detachstate;
    return 0;
}

/** @brief Extension: sets KokoOS scheduling priority on `attr`. */
static inline int pthread_attr_setpriority(pthread_attr_t *attr, uint8_t priority)
{
    if (!attr || priority >= (uint8_t)(MAX_PRIORITIES - 1u)) {
        return EINVAL;
    }
    attr->priority = priority;
    return 0;
}

/** @brief Spawns a new dynamic thread starting at `start_routine(arg)`. */
static inline int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                                 void *(*start_routine)(void *), void *arg)
{
    if (!thread || !start_routine) {
        return EINVAL;
    }
    void   *stack_addr = attr ? attr->stack_addr : NULL;
    size_t  stack_size = attr ? attr->stack_size : DEFAULT_STACK_SIZE;
    uint8_t priority   = attr ? attr->priority : POSIX_DEF_PRIO_;
    uint8_t detached   = attr ? attr->detached : PTHREAD_CREATE_JOINABLE;
    return posix_status_(task_create(thread, stack_addr, stack_size,
                                     priority, detached, start_routine, arg));
}

/** @brief Terminates the calling thread with exit status `retval`. */
#ifdef __cplusplus
[[noreturn]]
#else
_Noreturn
#endif
static inline void pthread_exit(void *retval)
{
    task_exit(retval);
}

/** @brief Blocks until `thread` exits and collects `retval`. */
static inline int pthread_join(pthread_t thread, void **retval)
{
    return posix_status_(task_join(thread, retval));
}

/** @brief Marks `thread` detached so resources reclaim on exit. */
static inline int pthread_detach(pthread_t thread)
{
    return posix_status_(task_detach(thread));
}

/** @brief Returns the calling thread's @ref pthread_t handle. */
static inline pthread_t pthread_self(void)
{
    return task_self();
}

/** @brief Yields the processor to ready threads of equal or higher priority. */
static inline int pthread_yield(void)
{
    task_yield();
    return 0;
}

/** @brief POSIX mutex mapped onto native @ref mutex_t. */
typedef mutex_t pthread_mutex_t;
/** @brief Dummy POSIX mutex attribute struct. */
typedef struct {
    uint8_t type; /**< Unused attribute field. */
} pthread_mutexattr_t;

#define PTHREAD_MUTEX_INITIALIZER MUTEX_INITIALIZER /**< Static mutex initializer. */

/** @brief Initializes mutex `m`. */
static inline int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr)
{
    (void)attr;
    return posix_status_(mutex_init(m));
}
/** @brief Destroys unlocked mutex `m`. */
static inline int pthread_mutex_destroy(pthread_mutex_t *m)
{
    return posix_status_(mutex_destroy(m));
}
/** @brief Acquires mutex `m`. */
static inline int pthread_mutex_lock(pthread_mutex_t *m)
{
    return posix_status_(mutex_lock(m));
}
/** @brief Non-blocking attempt to lock `m` (returns `EBUSY` if held). */
static inline int pthread_mutex_trylock(pthread_mutex_t *m)
{
    return posix_status_(mutex_trylock(m));
}
/** @brief Releases mutex `m`. */
static inline int pthread_mutex_unlock(pthread_mutex_t *m)
{
    return posix_status_(mutex_unlock(m));
}

#if ENABLE_CONDVAR
/** @brief POSIX condition variable mapped onto native @ref cond_t. */
typedef cond_t pthread_cond_t;
/** @brief Dummy POSIX condvar attribute struct. */
typedef struct {
    uint8_t dummy; /**< Unused attribute field. */
} pthread_condattr_t;

#define PTHREAD_COND_INITIALIZER COND_INITIALIZER /**< Static condvar initializer. */

/** @brief Initializes condition variable `c`. */
static inline int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr)
{
    (void)attr;
    return posix_status_(cond_init(c));
}
/** @brief Destroys condition variable `c`. */
static inline int pthread_cond_destroy(pthread_cond_t *c)
{
    return posix_status_(cond_destroy(c));
}
/** @brief Atomically unlocks `m` and waits on `c`. */
static inline int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m)
{
    return posix_status_(cond_wait(c, m));
}
/** @brief Wakes one waiter blocked on `c`. */
static inline int pthread_cond_signal(pthread_cond_t *c)
{
    return posix_status_(cond_signal(c));
}
/** @brief Wakes all waiters blocked on `c`. */
static inline int pthread_cond_broadcast(pthread_cond_t *c)
{
    return posix_status_(cond_broadcast(c));
}
#endif /* ENABLE_CONDVAR */

#ifdef __cplusplus
}
#endif

#endif /* POSIX_PTHREAD_H */
