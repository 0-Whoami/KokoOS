/*
 * Host standalone runtime for building and running KokoOS apps outside the OS image.
 * Provides ucontext-backed cooperative threads, 5-byte mutex / 2-byte condvar ABI,
 * linker-section app/hook/device discovery, and __wrap_main lifecycle runner.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

/* --- KokoOS ABI constants & types (compiled without -Isdk/include) --- */

enum {
    ST_EPERM  = 1,
    ST_ENOENT = 2,
    ST_EIO    = 5,
    ST_EAGAIN = 11,
    ST_ENOMEM = 12,
    ST_EBUSY  = 16,
    ST_EINVAL = 22,
    ST_ENOSYS = 38,
};

enum {
    APP_ROLE_NONE    = 0u,
    APP_ROLE_DAEMON  = 1u << 0,
    APP_ROLE_ONESHOT = 1u << 1,
    APP_ROLE_COMMAND = 1u << 2,
    APP_ROLE_SERVICE = 1u << 3,
};

#define PTHREAD_CREATE_JOINABLE 0
#define PTHREAD_CREATE_DETACHED 1

#define ST_MAX_THREADS       64u
#define ST_MAX_PRIORITIES    32u
#define ST_DEFAULT_PRIORITY  16u
#define ST_MIN_HOST_STACK    32768u
#define ST_DEFAULT_STACK     65536u
#define ST_NONE              0xFFu
#define ST_MAX_DEV_FDS       32

typedef uint16_t st_pthread_t;

typedef struct {
    void    *stack_addr;
    size_t   stack_size;
    uint8_t  priority;
    uint8_t  detached;
} st_pthread_attr_t;

typedef struct {
    uint8_t owner;
    uint8_t wait_head;
    uint8_t wait_tail;
    uint8_t locked;
    uint8_t type;
} st_pthread_mutex_t;

typedef struct {
    uint8_t type;
} st_pthread_mutexattr_t;

typedef struct {
    uint8_t wait_head;
    uint8_t wait_tail;
} st_pthread_cond_t;

typedef struct {
    uint8_t unused;
} st_pthread_condattr_t;

_Static_assert(sizeof(st_pthread_mutex_t) == 5, "pthread_mutex_t ABI mismatch");
_Static_assert(sizeof(st_pthread_cond_t) == 2, "pthread_cond_t ABI mismatch");

typedef struct app_entry {
    const char *name;
    int       (*entry)(int argc, char **argv);
    void       *tcb;
    void       *stack;
    uint32_t    stack_size;
    uint8_t     roles;
    uint8_t     flags;
    uint8_t     priority;
    uint8_t     reserved;
} app_entry_t;

typedef int (*init_call_t)(void);
typedef int (*app_init_fn_t)(void);
typedef int (*app_event_fn_t)(uint32_t event, void *data);
typedef void (*app_sleep_fn_t)(void);
typedef void (*app_wake_fn_t)(void);

typedef struct app_exit_hook {
    const app_entry_t *entry;
    void             (*fn)(void);
} app_exit_hook_t;

typedef struct file_ops {
    int  (*open)(void *ctx, int flags);
    int  (*close)(void *ctx);
    long (*read)(void *ctx, void *buf, size_t count);
    long (*write)(void *ctx, const void *buf, size_t count);
    int  (*ioctl)(void *ctx, unsigned long request, void *arg);
} file_ops_t;

typedef struct device {
    const char       *name;
    const file_ops_t *ops;
    void             *ctx;
} device_t;

/* --- Weak linker-section boundaries (degrade to NULL if linked without standalone.ld) --- */

__attribute__((weak)) extern const init_call_t     __start_init_1[];
__attribute__((weak)) extern const init_call_t     __stop_init_1[];
__attribute__((weak)) extern const init_call_t     __start_init_2[];
__attribute__((weak)) extern const init_call_t     __stop_init_2[];
__attribute__((weak)) extern const init_call_t     __start_init_3[];
__attribute__((weak)) extern const init_call_t     __stop_init_3[];
__attribute__((weak)) extern const device_t        __start_devices[];
__attribute__((weak)) extern const device_t        __stop_devices[];
__attribute__((weak)) extern const app_entry_t     __start_apps[];
__attribute__((weak)) extern const app_entry_t     __stop_apps[];
__attribute__((weak)) extern const app_init_fn_t   __start_app_init[];
__attribute__((weak)) extern const app_init_fn_t   __stop_app_init[];
__attribute__((weak)) extern const app_exit_hook_t __start_app_exit[];
__attribute__((weak)) extern const app_exit_hook_t __stop_app_exit[];
__attribute__((weak)) extern const app_event_fn_t  __start_app_event[];
__attribute__((weak)) extern const app_event_fn_t  __stop_app_event[];
__attribute__((weak)) extern const app_sleep_fn_t  __start_app_sleep[];
__attribute__((weak)) extern const app_sleep_fn_t  __stop_app_sleep[];
__attribute__((weak)) extern const app_wake_fn_t   __start_app_wake[];
__attribute__((weak)) extern const app_wake_fn_t   __stop_app_wake[];

/* --- Section-backed discovery & lifecycle hooks --- */

const device_t *device_find(const char *name)
{
    if (!name || !__start_devices || !__stop_devices) {
        return NULL;
    }
    for (const device_t *d = __start_devices; d < __stop_devices; d++) {
        if (d->name && strcmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

const app_entry_t *app_find(const char *name)
{
    if (!name || !__start_apps || !__stop_apps) {
        return NULL;
    }
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->name && strcmp(e->name, name) == 0) {
            return e;
        }
    }
    return NULL;
}

size_t app_list(const app_entry_t **out, size_t max_count)
{
    if (!__start_apps || !__stop_apps) {
        return 0u;
    }
    size_t total = 0u;
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (out && total < max_count) {
            out[total] = e;
        }
        total++;
    }
    return total;
}

int app_broadcast_event(uint32_t event, void *data)
{
    int last_rc = 0;
    if (__start_app_event && __stop_app_event) {
        for (const app_event_fn_t *fn = __start_app_event; fn < __stop_app_event; fn++) {
            if (*fn) {
                int rc = (*fn)(event, data);
                if (rc != 0) {
                    last_rc = rc;
                }
            }
        }
    }
    return last_rc;
}

void app_notify_sleep(void)
{
    if (__start_app_sleep && __stop_app_sleep) {
        for (const app_sleep_fn_t *fn = __start_app_sleep; fn < __stop_app_sleep; fn++) {
            if (*fn) {
                (*fn)();
            }
        }
    }
}

void app_notify_wake(void)
{
    if (__start_app_wake && __stop_app_wake) {
        for (const app_wake_fn_t *fn = __start_app_wake; fn < __stop_app_wake; fn++) {
            if (*fn) {
                (*fn)();
            }
        }
    }
}

/* --- Cooperative ucontext thread scheduler --- */

typedef enum {
    ST_UNUSED = 0,
    ST_READY,
    ST_RUNNING,
    ST_BLOCKED,
    ST_SLEEPING,
    ST_DEAD,
} st_state_t;

typedef struct {
    ucontext_t  ctx;
    void     *(*entry)(void *);
    void       *arg;
    void       *exit_val;
    void       *alloc_stack;
    uint64_t    wake_us;
    int         err;
    uint8_t     state;
    uint8_t     priority;
    uint8_t     detached;
    uint8_t     joiner;
    uint8_t     wait_next;
} st_thread_t;

static st_thread_t st_threads[ST_MAX_THREADS];
static uint8_t     st_current_id;
static uint8_t     st_initialized;
static void       *st_pending_free;
static int         st_fallback_errno;

static uint64_t st_now_us(void)
{
    struct timespec ts;
    syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ull + (uint64_t)ts.tv_nsec / 1000ull;
}

static void st_init_once(void)
{
    if (st_initialized) {
        return;
    }
    memset(st_threads, 0, sizeof(st_threads));
    for (uint8_t i = 0; i < ST_MAX_THREADS; i++) {
        st_threads[i].joiner    = ST_NONE;
        st_threads[i].wait_next = ST_NONE;
    }
    st_threads[0].state    = ST_RUNNING;
    st_threads[0].priority = ST_DEFAULT_PRIORITY;
    st_current_id          = 0u;
    st_initialized         = 1u;
}

int *errno_location(void)
{
    if (!st_initialized) {
        return &st_fallback_errno;
    }
    return &st_threads[st_current_id].err;
}

static void st_reap_pending(void)
{
    if (st_pending_free) {
        free(st_pending_free);
        st_pending_free = NULL;
    }
}

static void st_wait_enqueue(uint8_t *head, uint8_t *tail, uint8_t id)
{
    st_threads[id].wait_next = ST_NONE;
    if (*tail == ST_NONE) {
        *head = id;
        *tail = id;
    } else {
        st_threads[*tail].wait_next = id;
        *tail = id;
    }
}

static int st_wait_wake_one(uint8_t *head, uint8_t *tail)
{
    uint8_t id = *head;
    if (id == ST_NONE) {
        return 0;
    }
    *head = st_threads[id].wait_next;
    if (*head == ST_NONE) {
        *tail = ST_NONE;
    }
    st_threads[id].wait_next = ST_NONE;
    st_threads[id].state     = ST_READY;
    return 1;
}

static int st_wait_wake_all(uint8_t *head, uint8_t *tail)
{
    int woken = 0;
    while (st_wait_wake_one(head, tail)) {
        woken++;
    }
    return woken;
}

static uint8_t st_pick_next(uint64_t now_us)
{
    for (uint8_t i = 0; i < ST_MAX_THREADS; i++) {
        if (st_threads[i].state == ST_SLEEPING && st_threads[i].wake_us <= now_us) {
            st_threads[i].state = ST_READY;
        }
    }

    uint8_t best      = ST_NONE;
    uint8_t best_prio = ST_MAX_PRIORITIES;
    for (uint8_t offset = 1; offset <= ST_MAX_THREADS; offset++) {
        uint8_t idx = (uint8_t)((st_current_id + offset) % ST_MAX_THREADS);
        uint8_t s   = st_threads[idx].state;
        if (s == ST_READY || s == ST_RUNNING) {
            if (st_threads[idx].priority < best_prio) {
                best_prio = st_threads[idx].priority;
                best      = idx;
            }
        }
    }
    return best;
}

static void st_schedule(void)
{
    st_init_once();
    st_reap_pending();

    for (;;) {
        uint64_t now = st_now_us();
        uint8_t next = st_pick_next(now);
        if (next != ST_NONE) {
            if (next == st_current_id) {
                st_threads[next].state = ST_RUNNING;
                return;
            }
            if (st_threads[st_current_id].state == ST_RUNNING) {
                st_threads[st_current_id].state = ST_READY;
            }
            st_threads[next].state = ST_RUNNING;
            uint8_t prev = st_current_id;
            st_current_id = next;
            swapcontext(&st_threads[prev].ctx, &st_threads[next].ctx);
            st_reap_pending();
            return;
        }

        uint64_t earliest = UINT64_MAX;
        for (uint8_t i = 0; i < ST_MAX_THREADS; i++) {
            if (st_threads[i].state == ST_SLEEPING && st_threads[i].wake_us < earliest) {
                earliest = st_threads[i].wake_us;
            }
        }
        if (earliest == UINT64_MAX) {
            return;
        }

        uint64_t delta = (earliest > now) ? (earliest - now) : 0ull;
        struct timespec req = {
            .tv_sec  = (time_t)(delta / 1000000ull),
            .tv_nsec = (long)((delta % 1000000ull) * 1000ull),
        };
        app_notify_sleep();
        syscall(SYS_clock_nanosleep, CLOCK_MONOTONIC, 0, &req, NULL);
        app_notify_wake();
    }
}

_Noreturn void pthread_exit(void *retval)
{
    st_init_once();
    uint8_t self = st_current_id;
    st_thread_t *t = &st_threads[self];

    if (self == 0u) {
        exit((int)(uintptr_t)retval);
    }

    t->exit_val = retval;
    if (t->joiner != ST_NONE) {
        st_threads[t->joiner].state = ST_READY;
        t->joiner = ST_NONE;
    }

    if (t->detached) {
        st_reap_pending();
        st_pending_free = t->alloc_stack;
        t->alloc_stack  = NULL;
        t->state        = ST_UNUSED;
    } else {
        t->state = ST_DEAD;
    }

    st_schedule();
    __builtin_unreachable();
}

static void st_trampoline(uint32_t hi, uint32_t lo)
{
    uintptr_t raw = ((uintptr_t)hi << 32) | (uintptr_t)lo;
    st_thread_t *t = (st_thread_t *)raw;
    void *ret = t->entry(t->arg);
    pthread_exit(ret);
}

/* --- POSIX threads API --- */

int pthread_attr_init(st_pthread_attr_t *attr)
{
    if (!attr) {
        return ST_EINVAL;
    }
    attr->stack_addr = NULL;
    attr->stack_size = ST_DEFAULT_STACK;
    attr->priority   = ST_DEFAULT_PRIORITY;
    attr->detached   = PTHREAD_CREATE_JOINABLE;
    return 0;
}

int pthread_attr_destroy(st_pthread_attr_t *attr)
{
    return attr ? 0 : ST_EINVAL;
}

int pthread_attr_setstack(st_pthread_attr_t *attr, void *stack_addr, size_t stack_size)
{
    if (!attr || !stack_addr || stack_size < 512u) {
        return ST_EINVAL;
    }
    attr->stack_addr = stack_addr;
    attr->stack_size = stack_size;
    return 0;
}

int pthread_attr_setstacksize(st_pthread_attr_t *attr, size_t stack_size)
{
    if (!attr || stack_size < 512u) {
        return ST_EINVAL;
    }
    attr->stack_size = stack_size;
    return 0;
}

int pthread_attr_setdetachstate(st_pthread_attr_t *attr, int detachstate)
{
    if (!attr || (detachstate != PTHREAD_CREATE_JOINABLE && detachstate != PTHREAD_CREATE_DETACHED)) {
        return ST_EINVAL;
    }
    attr->detached = (uint8_t)detachstate;
    return 0;
}

int pthread_attr_setpriority(st_pthread_attr_t *attr, uint8_t priority)
{
    if (!attr || priority >= (uint8_t)(ST_MAX_PRIORITIES - 1u)) {
        return ST_EINVAL;
    }
    attr->priority = priority;
    return 0;
}

int pthread_create(st_pthread_t *restrict thread, const st_pthread_attr_t *restrict attr,
                   void *(*start_routine)(void *), void *restrict arg)
{
    if (!thread || !start_routine) {
        return ST_EINVAL;
    }
    st_init_once();

    uint8_t slot = ST_NONE;
    for (uint8_t i = 1; i < ST_MAX_THREADS; i++) {
        if (st_threads[i].state == ST_UNUSED) {
            slot = i;
            break;
        }
    }
    if (slot == ST_NONE) {
        return ST_EAGAIN;
    }

    size_t req_size = attr ? attr->stack_size : ST_DEFAULT_STACK;
    void  *stack    = (attr && attr->stack_addr && req_size >= ST_MIN_HOST_STACK)
                        ? attr->stack_addr
                        : NULL;
    size_t real_size = req_size < ST_MIN_HOST_STACK ? ST_MIN_HOST_STACK : req_size;
    void  *alloc_buf = NULL;
    if (!stack) {
        alloc_buf = malloc(real_size);
        if (!alloc_buf) {
            return ST_ENOMEM;
        }
        stack = alloc_buf;
    }

    st_thread_t *t = &st_threads[slot];
    memset(t, 0, sizeof(*t));
    getcontext(&t->ctx);
    t->ctx.uc_stack.ss_sp   = stack;
    t->ctx.uc_stack.ss_size = real_size;
    t->ctx.uc_link          = NULL;
    t->entry                = start_routine;
    t->arg                  = arg;
    t->alloc_stack          = alloc_buf;
    t->priority             = attr ? attr->priority : ST_DEFAULT_PRIORITY;
    t->detached             = attr ? attr->detached : PTHREAD_CREATE_JOINABLE;
    t->joiner               = ST_NONE;
    t->wait_next            = ST_NONE;
    t->state                = ST_READY;

    uint64_t ptr = (uint64_t)(uintptr_t)t;
    makecontext(&t->ctx, (void (*)(void))st_trampoline, 2,
                (uint32_t)(ptr >> 32), (uint32_t)(ptr & 0xFFFFFFFFu));

    *thread = slot;
    return 0;
}

int pthread_join(st_pthread_t thread, void **retval)
{
    st_init_once();
    if (thread == 0u || thread >= ST_MAX_THREADS || thread == st_current_id) {
        return ST_EINVAL;
    }
    st_thread_t *t = &st_threads[thread];
    if (t->state == ST_UNUSED || t->detached || t->joiner != ST_NONE) {
        return ST_EINVAL;
    }
    if (t->state != ST_DEAD) {
        t->joiner = st_current_id;
        st_threads[st_current_id].state = ST_BLOCKED;
        st_schedule();
    }
    if (retval) {
        *retval = t->exit_val;
    }
    free(t->alloc_stack);
    t->alloc_stack = NULL;
    t->state       = ST_UNUSED;
    return 0;
}

int pthread_detach(st_pthread_t thread)
{
    st_init_once();
    if (thread == 0u || thread >= ST_MAX_THREADS) {
        return ST_EINVAL;
    }
    st_thread_t *t = &st_threads[thread];
    if (t->state == ST_UNUSED || t->detached || t->joiner != ST_NONE) {
        return ST_EINVAL;
    }
    if (t->state == ST_DEAD) {
        free(t->alloc_stack);
        t->alloc_stack = NULL;
        t->state       = ST_UNUSED;
        return 0;
    }
    t->detached = PTHREAD_CREATE_DETACHED;
    return 0;
}

st_pthread_t pthread_self(void)
{
    st_init_once();
    return st_current_id;
}

int pthread_yield(void)
{
    st_schedule();
    return 0;
}

/* --- Mutex & CondVar matching KokoOS 5-byte / 2-byte ABI --- */

static int st_mutex_release(st_pthread_mutex_t *mutex)
{
    if (!mutex->locked || mutex->owner != st_current_id) {
        return ST_EPERM;
    }
    mutex->locked = 0u;
    mutex->owner  = ST_NONE;
    st_wait_wake_one(&mutex->wait_head, &mutex->wait_tail);
    return 0;
}

int pthread_mutex_init(st_pthread_mutex_t *restrict mutex,
                       const st_pthread_mutexattr_t *restrict attr)
{
    if (!mutex) {
        return ST_EINVAL;
    }
    mutex->owner     = ST_NONE;
    mutex->wait_head = ST_NONE;
    mutex->wait_tail = ST_NONE;
    mutex->locked    = 0u;
    mutex->type      = attr ? attr->type : 0u;
    return 0;
}

int pthread_mutex_destroy(st_pthread_mutex_t *mutex)
{
    if (!mutex) {
        return ST_EINVAL;
    }
    return mutex->locked ? ST_EBUSY : 0;
}

int pthread_mutex_lock(st_pthread_mutex_t *mutex)
{
    if (!mutex) {
        return ST_EINVAL;
    }
    st_init_once();
    while (mutex->locked) {
        st_wait_enqueue(&mutex->wait_head, &mutex->wait_tail, st_current_id);
        st_threads[st_current_id].state = ST_BLOCKED;
        st_schedule();
    }
    mutex->locked = 1u;
    mutex->owner  = st_current_id;
    return 0;
}

int pthread_mutex_trylock(st_pthread_mutex_t *mutex)
{
    if (!mutex) {
        return ST_EINVAL;
    }
    st_init_once();
    if (mutex->locked) {
        return ST_EBUSY;
    }
    mutex->locked = 1u;
    mutex->owner  = st_current_id;
    return 0;
}

int pthread_mutex_unlock(st_pthread_mutex_t *mutex)
{
    if (!mutex) {
        return ST_EINVAL;
    }
    st_init_once();
    return st_mutex_release(mutex);
}

int pthread_cond_init(st_pthread_cond_t *restrict cond,
                      const st_pthread_condattr_t *restrict attr)
{
    (void)attr;
    if (!cond) {
        return ST_EINVAL;
    }
    cond->wait_head = ST_NONE;
    cond->wait_tail = ST_NONE;
    return 0;
}

int pthread_cond_destroy(st_pthread_cond_t *cond)
{
    if (!cond) {
        return ST_EINVAL;
    }
    return (cond->wait_head != ST_NONE) ? ST_EBUSY : 0;
}

int pthread_cond_wait(st_pthread_cond_t *restrict cond,
                      st_pthread_mutex_t *restrict mutex)
{
    if (!cond || !mutex) {
        return ST_EINVAL;
    }
    st_init_once();
    int rc = st_mutex_release(mutex);
    if (rc != 0) {
        return rc;
    }
    st_wait_enqueue(&cond->wait_head, &cond->wait_tail, st_current_id);
    st_threads[st_current_id].state = ST_BLOCKED;
    st_schedule();
    return pthread_mutex_lock(mutex);
}

int pthread_cond_signal(st_pthread_cond_t *cond)
{
    if (!cond) {
        return ST_EINVAL;
    }
    st_init_once();
    st_wait_wake_one(&cond->wait_head, &cond->wait_tail);
    return 0;
}

int pthread_cond_broadcast(st_pthread_cond_t *cond)
{
    if (!cond) {
        return ST_EINVAL;
    }
    st_init_once();
    st_wait_wake_all(&cond->wait_head, &cond->wait_tail);
    return 0;
}

/* --- Sleep & File/Device syscalls --- */

int sys_usleep(uint32_t usec)
{
    st_init_once();
    if (usec == 0u) {
        st_schedule();
        return 0;
    }
    st_threads[st_current_id].wake_us = st_now_us() + (uint64_t)usec;
    st_threads[st_current_id].state   = ST_SLEEPING;
    st_schedule();
    return 0;
}

unsigned int sys_sleep(unsigned int seconds)
{
    st_init_once();
    if (seconds == 0u) {
        st_schedule();
        return 0u;
    }
    st_threads[st_current_id].wake_us = st_now_us() + (uint64_t)seconds * 1000000ull;
    st_threads[st_current_id].state   = ST_SLEEPING;
    st_schedule();
    return 0u;
}

static const device_t *st_dev_fds[ST_MAX_DEV_FDS];

int sys_open(const char *path, int flags)
{
    if (!path) {
        *errno_location() = ST_EINVAL;
        return -1;
    }
    if (strncmp(path, "/dev/", 5u) == 0) {
        const device_t *dev = device_find(path + 5);
        if (dev) {
            for (int fd = 3; fd < ST_MAX_DEV_FDS; fd++) {
                if (!st_dev_fds[fd]) {
                    if (dev->ops && dev->ops->open) {
                        int rc = dev->ops->open(dev->ctx, flags);
                        if (rc < 0) {
                            *errno_location() = -rc;
                            return -1;
                        }
                    }
                    st_dev_fds[fd] = dev;
                    return fd;
                }
            }
            *errno_location() = ST_ENOMEM;
            return -1;
        }
        /* Fallback for /dev/tty0 when drivers aren't linked into standalone */
        if (strcmp(path + 5, "tty0") == 0) {
            return 3;
        }
        *errno_location() = ST_ENOENT;
        return -1;
    }
    *errno_location() = ST_ENOENT;
    return -1;
}

long sys_read(int fd, void *buf, size_t count)
{
    if (fd >= 3 && fd < ST_MAX_DEV_FDS && st_dev_fds[fd]) {
        const device_t *dev = st_dev_fds[fd];
        if (!dev->ops || !dev->ops->read) {
            *errno_location() = ST_ENOSYS;
            return -1;
        }
        return dev->ops->read(dev->ctx, buf, count);
    }
    return (long)read(fd, buf, count);
}

long sys_write(int fd, const void *buf, size_t count)
{
    if (fd >= 3 && fd < ST_MAX_DEV_FDS && st_dev_fds[fd]) {
        const device_t *dev = st_dev_fds[fd];
        if (!dev->ops || !dev->ops->write) {
            *errno_location() = ST_ENOSYS;
            return -1;
        }
        return dev->ops->write(dev->ctx, buf, count);
    }
    if (fd > 2) {
        fd = 1;
    }
    return (long)write(fd, buf, count);
}

int sys_close(int fd)
{
    if (fd >= 3 && fd < ST_MAX_DEV_FDS && st_dev_fds[fd]) {
        const device_t *dev = st_dev_fds[fd];
        st_dev_fds[fd] = NULL;
        if (dev->ops && dev->ops->close) {
            return dev->ops->close(dev->ctx);
        }
        return 0;
    }
    return 0;
}

int sys_ioctl(int fd, unsigned long request, void *arg)
{
    if (fd >= 3 && fd < ST_MAX_DEV_FDS && st_dev_fds[fd]) {
        const device_t *dev = st_dev_fds[fd];
        if (!dev->ops || !dev->ops->ioctl) {
            *errno_location() = ST_ENOSYS;
            return -1;
        }
        return dev->ops->ioctl(dev->ctx, request, arg);
    }
    (void)request;
    (void)arg;
    return 0;
}

/* --- os_* libc wrappers --- */

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
    return vsnprintf(buf, size, fmt, args);
}

int os_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int rc = vsnprintf(buf, size, fmt, args);
    va_end(args);
    return rc;
}

int os_printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int rc = vprintf(fmt, args);
    va_end(args);
    return rc;
}

int os_puts(const char *s)
{
    return puts(s);
}

long os_strtol(const char *str, char **endptr, int base)
{
    return strtol(str, endptr, base);
}

void *os_memcpy(void *dst, const void *src, size_t n) { return memcpy(dst, src, n); }
void *os_memset(void *dst, int c, size_t n) { return memset(dst, c, n); }
void *os_memmove(void *dst, const void *src, size_t n) { return memmove(dst, src, n); }
int   os_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
size_t os_strlen(const char *s) { return strlen(s); }
int   os_strcmp(const char *a, const char *b) { return strcmp(a, b); }
int   os_strncmp(const char *a, const char *b, size_t n) { return strncmp(a, b, n); }
char *os_strchr(const char *s, int c) { return strchr(s, c); }

/* --- App spawning & standalone __wrap_main lifecycle --- */

typedef struct {
    const app_entry_t *entry;
    int                argc;
    char             **argv;
    char              *default_argv[2];
    uint8_t            in_use;
} st_launch_t;

static st_launch_t st_launch_pool[ST_MAX_THREADS];

static void st_run_exit_hooks(const app_entry_t *e)
{
    if (!__start_app_exit || !__stop_app_exit) {
        return;
    }
    for (const app_exit_hook_t *h = __start_app_exit; h < __stop_app_exit; h++) {
        if (h->fn && h->entry == e) {
            h->fn();
        }
    }
}

static void *st_app_runner(void *raw)
{
    st_launch_t *slot = (st_launch_t *)raw;
    const app_entry_t *entry = slot->entry;
    int argc                 = slot->argc;
    char *local_argv[2]      = { slot->default_argv[0], slot->default_argv[1] };
    char **argv              = (slot->argv == slot->default_argv) ? local_argv : slot->argv;
    slot->in_use             = 0u;

    int rc = 0;
    if (entry && entry->entry) {
        rc = entry->entry(argc, argv);
    }
    st_run_exit_hooks(entry);
    return (void *)(uintptr_t)(unsigned int)rc;
}

static int st_spawn_entry(const app_entry_t *e, int argc, char **argv, st_pthread_t *out_thread)
{
    if (!e || !e->entry) {
        return -1;
    }

    st_launch_t *slot = NULL;
    for (size_t i = 0; i < ST_MAX_THREADS; i++) {
        if (!st_launch_pool[i].in_use) {
            slot = &st_launch_pool[i];
            slot->in_use = 1u;
            break;
        }
    }
    if (!slot) {
        return -1;
    }

    slot->entry = e;
    if (argc <= 0 || !argv) {
        slot->default_argv[0] = (char *)e->name;
        slot->default_argv[1] = NULL;
        slot->argc            = 1;
        slot->argv            = slot->default_argv;
    } else {
        slot->argc = argc;
        slot->argv = argv;
    }

    st_pthread_attr_t attr;
    pthread_attr_init(&attr);
    if (e->priority > 0u && e->priority < (uint8_t)(ST_MAX_PRIORITIES - 1u)) {
        pthread_attr_setpriority(&attr, e->priority);
    }
    if (e->stack_size >= 512u) {
        pthread_attr_setstacksize(&attr, e->stack_size);
    }
    if (!out_thread) {
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    }

    st_pthread_t tid = 0;
    int rc = pthread_create(&tid, &attr, st_app_runner, slot);
    if (rc != 0) {
        slot->in_use = 0u;
        return -1;
    }
    if (out_thread) {
        *out_thread = tid;
    }
    return 0;
}

int app_spawn(const char *name, int argc, char **argv, st_pthread_t *out_thread)
{
    const app_entry_t *e = app_find(name);
    return st_spawn_entry(e, argc, argv, out_thread);
}

static void st_run_init_range(const init_call_t *begin, const init_call_t *end)
{
    if (!begin || !end) {
        return;
    }
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

__attribute__((weak)) int main(int argc, char **argv)
{
    st_init_once();

    st_run_init_range(__start_init_1, __stop_init_1);
    st_run_init_range(__start_init_2, __stop_init_2);
    st_run_init_range(__start_init_3, __stop_init_3);

    if (__start_app_init && __stop_app_init) {
        for (const app_init_fn_t *fn = __start_app_init; fn < __stop_app_init; fn++) {
            if (*fn) {
                (*fn)();
            }
        }
    }

    st_pthread_t boot_tids[ST_MAX_THREADS];
    size_t       boot_count = 0u;

    if (__start_apps && __stop_apps) {
        for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
            if ((e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) != 0u && e->entry) {
                if (boot_count >= ST_MAX_THREADS) {
                    break;
                }
                st_pthread_t tid = 0;
                int use_cli = (boot_count == 0u && argc > 0 && argv);
                if (st_spawn_entry(e, use_cli ? argc : 0, use_cli ? argv : NULL, &tid) == 0) {
                    boot_tids[boot_count++] = tid;
                }
            }
        }
    }

    int exit_rc = 0;
    for (size_t i = 0; i < boot_count; i++) {
        void *ret = NULL;
        pthread_join(boot_tids[i], &ret);
        if (i == 0u) {
            exit_rc = (int)(uintptr_t)ret;
        }
    }

    for (;;) {
        int active = 0;
        for (uint8_t i = 1; i < ST_MAX_THREADS; i++) {
            uint8_t s = st_threads[i].state;
            if (s == ST_READY || s == ST_SLEEPING) {
                active = 1;
                break;
            }
        }
        if (!active) {
            break;
        }
        st_schedule();
    }

    return exit_rc;
}
