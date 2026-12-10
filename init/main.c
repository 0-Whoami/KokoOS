#include "arch.h"
#include "config_defaults.h"
#include "errno.h"
#include "pthread.h"
#include "sched.h"
#include "string.h"
#include "sys/app.h"
#include "sys/init.h"

extern const init_call_t __start_init_1[];
extern const init_call_t __stop_init_1[];
extern const init_call_t __start_init_2[];
extern const init_call_t __stop_init_2[];
extern const init_call_t __start_init_3[];
extern const init_call_t __stop_init_3[];

extern const app_entry_t __start_apps[];
extern const app_entry_t __stop_apps[];

#if ENABLE_APP_HOOKS
extern const app_init_fn_t __start_app_init[];
extern const app_init_fn_t __stop_app_init[];
extern const app_exit_hook_t __start_app_exit[];
extern const app_exit_hook_t __stop_app_exit[];
#if ENABLE_EVENTS
extern const app_event_fn_t __start_app_event[];
extern const app_event_fn_t __stop_app_event[];
#endif
#endif

#if ENABLE_SLEEP_HOOKS
extern const app_sleep_fn_t __start_app_sleep[];
extern const app_sleep_fn_t __stop_app_sleep[];
extern const app_wake_fn_t __start_app_wake[];
extern const app_wake_fn_t __stop_app_wake[];
#endif

typedef struct {
    const app_entry_t *entry;
    int                argc;
    char             **argv;
} app_spawn_args_t;

#define MAX_SPAWN_SLOTS 4u
static app_spawn_args_t spawn_slots[MAX_SPAWN_SLOTS];

static void run_init_range(const init_call_t *begin, const init_call_t *end)
{
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

static void run_exit_hooks(const app_entry_t *e)
{
#if ENABLE_APP_HOOKS
    for (const app_exit_hook_t *h = __start_app_exit; h < __stop_app_exit; h++) {
        if (h->fn && h->entry == e) {
            h->fn();
        }
    }
#else
    (void)e;
#endif
}

static void *boot_entry_runner(void *raw)
{
    const app_entry_t *e = (const app_entry_t *)raw;
    char *default_argv[2] = { (char *)e->name, NULL };
    int rc = e->entry ? e->entry(1, default_argv) : 0;
    run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

static void *spawn_entry_runner(void *raw)
{
    app_spawn_args_t *slot = (app_spawn_args_t *)raw;
    const app_entry_t *e   = slot->entry;
    int argc               = slot->argc;
    char **argv            = slot->argv;
    slot->entry            = NULL;

    int rc = e->entry ? e->entry(argc, argv) : 0;
    run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

const app_entry_t *app_find(const char *name)
{
    if (!name) {
        return NULL;
    }
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->name && os_strcmp(e->name, name) == 0) {
            return e;
        }
    }
    return NULL;
}

size_t app_list(const app_entry_t **out, size_t max_count)
{
    size_t total = 0;
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (out && total < max_count) {
            out[total] = e;
        }
        total++;
    }
    return total;
}

int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread)
{
    const app_entry_t *e = app_find(name);
    if (!e || !e->entry) {
        return -1;
    }

    void *(*runner)(void *) = boot_entry_runner;
    void *arg               = (void *)e;
    app_spawn_args_t *slot  = NULL;

    if (argc > 0 && argv) {
        uint32_t key = arch_irq_lock();
        for (size_t i = 0; i < MAX_SPAWN_SLOTS; i++) {
            if (!spawn_slots[i].entry) {
                slot        = &spawn_slots[i];
                slot->entry = e;
                slot->argc  = argc;
                slot->argv  = argv;
                break;
            }
        }
        arch_irq_unlock(key);
        if (!slot) {
            return -EAGAIN;
        }
        runner = spawn_entry_runner;
        arg    = slot;
    }

    uint8_t detached = out_thread ? 0u : 1u;
    uint8_t prio     = e->priority;
    int rc;

    if (e->tcb && e->stack && e->tcb->state == TASK_UNUSED) {
        uint16_t tid = 0;
        rc = sched_task_create_static(e->tcb, e->stack, e->stack_size,
                                      prio, detached, runner, arg,
                                      out_thread ? &tid : NULL);
        if (rc == 0 && out_thread) {
            *out_thread = tid;
        }
    } else {
#if MAX_DYNAMIC_TASKS > 0
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setpriority(&attr, prio);
        if (e->stack_size >= 512u) {
            pthread_attr_setstacksize(&attr, e->stack_size);
        }
        if (!out_thread) {
            pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        }
        pthread_t tid = 0;
        rc = pthread_create(&tid, &attr, runner, arg);
        if (rc == 0 && out_thread) {
            *out_thread = tid;
        }
#else
        rc = -EBUSY;
#endif
    }

    if (rc != 0 && slot) {
        slot->entry = NULL;
    }
    return rc;
}

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
int app_broadcast_event(uint32_t event, void *data)
{
    int last_rc = 0;
    for (const app_event_fn_t *fn = __start_app_event; fn < __stop_app_event; fn++) {
        if (*fn) {
            int rc = (*fn)(event, data);
            if (rc != 0) {
                last_rc = rc;
            }
        }
    }
    return last_rc;
}
#endif

#if ENABLE_SLEEP_HOOKS
void app_notify_sleep(void)
{
    for (const app_sleep_fn_t *fn = __start_app_sleep; fn < __stop_app_sleep; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

void app_notify_wake(void)
{
    for (const app_wake_fn_t *fn = __start_app_wake; fn < __stop_app_wake; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

void sched_on_sleep_enter(void)
{
    app_notify_sleep();
}

void sched_on_sleep_exit(void)
{
    app_notify_wake();
}
#endif

void os_boot(void)
{
    sched_init();

    run_init_range(__start_init_1, __stop_init_1);
    run_init_range(__start_init_2, __stop_init_2);
    run_init_range(__start_init_3, __stop_init_3);

#if ENABLE_APP_HOOKS
    for (const app_init_fn_t *fn = __start_app_init; fn < __stop_app_init; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
#endif

    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if ((e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) != 0u &&
            e->entry && e->tcb && e->stack) {
            sched_task_create_static(e->tcb, e->stack, e->stack_size,
                                     e->priority, 1u, boot_entry_runner,
                                     (void *)e, NULL);
        }
    }

    sched_start();
}

#if TARGET_HOST
int main(void)
{
    os_boot();
    return 0;
}
#endif
