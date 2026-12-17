/**
 * @file os/posix/posix_pthread.c
 * @brief Optional POSIX thread attribute/lifecycle compatibility layer (`OS_SERVICES=posix`).
 */

#include "posix/errno.h"
#include "posix/pthread.h"

#if ENABLE_POSIX

#define DEFAULT_THREAD_PRIORITY ((uint8_t)((MAX_PRIORITIES > 17u) ? 16u : ((MAX_PRIORITIES) / 2u)))

int os_pthread_attr_init(pthread_attr_t *attr)
{
    if (!attr) {
        return EINVAL;
    }
    attr->stack_addr = NULL;
    attr->stack_size = DEFAULT_STACK_SIZE;
    attr->priority   = DEFAULT_THREAD_PRIORITY;
    attr->detached   = PTHREAD_CREATE_JOINABLE;
    return 0;
}

int os_pthread_attr_destroy(pthread_attr_t *attr)
{
    return attr ? 0 : EINVAL;
}

int os_pthread_attr_setstack(pthread_attr_t *attr, void *stack_addr, size_t stack_size)
{
    if (!attr || !stack_addr || stack_size < 512u) {
        return EINVAL;
    }
    attr->stack_addr = stack_addr;
    attr->stack_size = stack_size;
    return 0;
}

int os_pthread_attr_setstacksize(pthread_attr_t *attr, size_t stack_size)
{
    if (!attr || stack_size < 512u) {
        return EINVAL;
    }
    attr->stack_size = stack_size;
    return 0;
}

int os_pthread_attr_setdetachstate(pthread_attr_t *attr, int detachstate)
{
    if (!attr || (detachstate != PTHREAD_CREATE_JOINABLE && detachstate != PTHREAD_CREATE_DETACHED)) {
        return EINVAL;
    }
    attr->detached = (uint8_t)detachstate;
    return 0;
}

int os_pthread_attr_setpriority(pthread_attr_t *attr, uint8_t priority)
{
    if (!attr || priority >= (uint8_t)(MAX_PRIORITIES - 1u)) {
        return EINVAL;
    }
    attr->priority = priority;
    return 0;
}

int os_pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                      void *(*start_routine)(void *), void *arg)
{
    if (!thread || !start_routine) {
        return EINVAL;
    }
    void   *stack_addr = attr ? attr->stack_addr : NULL;
    size_t  stack_size = attr ? attr->stack_size : DEFAULT_STACK_SIZE;
    uint8_t priority   = attr ? attr->priority : DEFAULT_THREAD_PRIORITY;
    uint8_t detached   = attr ? attr->detached : PTHREAD_CREATE_JOINABLE;
    return -task_create(thread, stack_addr, stack_size, priority, detached, start_routine, arg);
}

_Noreturn void os_pthread_exit(void *retval)
{
    task_exit(retval);
}

int os_pthread_join(pthread_t thread, void **retval)
{
    return -task_join(thread, retval);
}

int os_pthread_detach(pthread_t thread)
{
    return -task_detach(thread);
}

pthread_t os_pthread_self(void)
{
    return task_self();
}

int os_pthread_yield(void)
{
    task_yield();
    return 0;
}

#endif /* ENABLE_POSIX */
