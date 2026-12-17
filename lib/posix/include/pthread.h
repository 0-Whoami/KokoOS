/**
 * @file include/posix/pthread.h
 * @brief Optional POSIX threads, mutex, and condvar compatibility API (`OS_SERVICES=posix`).
 *
 * Uses `os_pthread_*` symbol names with POSIX macros so host builds never interpose
 * on glibc's `pthread_*` dynamic symbols.
 */

#ifndef POSIX_PTHREAD_H
#define POSIX_PTHREAD_H

#include <kernel/config.h>
#include <os/sync.h>
#include <os/task.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef task_id_t pthread_t;

typedef struct {
    void   *stack_addr;
    size_t  stack_size;
    uint8_t priority;
    uint8_t detached;
} pthread_attr_t;

#define PTHREAD_CREATE_JOINABLE 0
#define PTHREAD_CREATE_DETACHED 1

int            os_pthread_attr_init(pthread_attr_t *attr);
int            os_pthread_attr_destroy(pthread_attr_t *attr);
int            os_pthread_attr_setstack(pthread_attr_t *attr, void *stack_addr, size_t stack_size);
int            os_pthread_attr_setstacksize(pthread_attr_t *attr, size_t stack_size);
int            os_pthread_attr_setdetachstate(pthread_attr_t *attr, int detachstate);
int            os_pthread_attr_setpriority(pthread_attr_t *attr, uint8_t priority);
int            os_pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                                 void *(*start_routine)(void *), void *arg);
_Noreturn void os_pthread_exit(void *retval);
int            os_pthread_join(pthread_t thread, void **retval);
int            os_pthread_detach(pthread_t thread);
pthread_t      os_pthread_self(void);
int            os_pthread_yield(void);

#define pthread_attr_init           os_pthread_attr_init
#define pthread_attr_destroy        os_pthread_attr_destroy
#define pthread_attr_setstack       os_pthread_attr_setstack
#define pthread_attr_setstacksize   os_pthread_attr_setstacksize
#define pthread_attr_setdetachstate os_pthread_attr_setdetachstate
#define pthread_attr_setpriority    os_pthread_attr_setpriority
#define pthread_create              os_pthread_create
#define pthread_exit                os_pthread_exit
#define pthread_join                os_pthread_join
#define pthread_detach              os_pthread_detach
#define pthread_self                os_pthread_self
#define pthread_yield               os_pthread_yield

#if ENABLE_SYNC
typedef os_mutex_t pthread_mutex_t;
typedef struct {
    uint8_t type;
} pthread_mutexattr_t;

#define PTHREAD_MUTEX_INITIALIZER OS_MUTEX_INITIALIZER

static inline int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr)
{
    (void)attr;
    return -os_mutex_init(m);
}
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { return -os_mutex_destroy(m); }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { return -os_mutex_lock(m); }
static inline int pthread_mutex_trylock(pthread_mutex_t *m) { return -os_mutex_trylock(m); }
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { return -os_mutex_unlock(m); }

#if ENABLE_CONDVAR
typedef os_cond_t pthread_cond_t;
typedef struct {
    uint8_t dummy;
} pthread_condattr_t;

#define PTHREAD_COND_INITIALIZER OS_COND_INITIALIZER

static inline int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr)
{
    (void)attr;
    return -os_cond_init(c);
}
static inline int pthread_cond_destroy(pthread_cond_t *c) { return -os_cond_destroy(c); }
static inline int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) { return -os_cond_wait(c, m); }
static inline int pthread_cond_signal(pthread_cond_t *c) { return -os_cond_signal(c); }
static inline int pthread_cond_broadcast(pthread_cond_t *c) { return -os_cond_broadcast(c); }
#endif /* ENABLE_CONDVAR */
#endif /* ENABLE_SYNC */

#ifdef __cplusplus
}
#endif

#endif /* POSIX_PTHREAD_H */
