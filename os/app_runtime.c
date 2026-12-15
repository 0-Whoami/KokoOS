/**
 * @file os/app_runtime.c
 * @brief Optional OS application discovery, spawn, lifecycle hooks, and event broadcast.
 */

#include "arch.h"
#include "os_internal.h"
#include "sched.h"
#include "status.h"
#include "string.h"

extern const app_entry_t __start_apps[];
extern const app_entry_t __stop_apps[];

#if ENABLE_APP_HOOKS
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
extern const app_wake_fn_t  __start_app_wake[];
extern const app_wake_fn_t  __stop_app_wake[];
#endif

#if MAX_SPAWN_SLOTS > 0
typedef struct {
    const app_entry_t *entry;
    int                argc;
    char             **argv;
} app_spawn_args_t;

static app_spawn_args_t spawn_slots[MAX_SPAWN_SLOTS];
#endif

void os_app_run_exit_hooks(const app_entry_t *e)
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

static void *app_boot_runner(void *raw)
{
    const app_entry_t *e               = (const app_entry_t *)raw;
    char              *default_argv[2] = { (char *)e->name, NULL };
    int                rc              = e->entry ? e->entry(1, default_argv) : 0;
    os_app_run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

#if MAX_SPAWN_SLOTS > 0
static void *app_spawn_runner(void *raw)
{
    app_spawn_args_t  *slot = (app_spawn_args_t *)raw;
    const app_entry_t *e    = slot->entry;
    int                argc = slot->argc;
    char             **argv = slot->argv;
    slot->entry             = NULL;

    int rc = e->entry ? e->entry(argc, argv) : 0;
    os_app_run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}
#endif

static size_t list_apps(const app_entry_t **out, size_t max_count, uint8_t launchable_only)
{
    size_t total = 0u;
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (launchable_only && ((e->roles & APP_ROLE_APP) == 0u || !e->entry)) {
            continue;
        }
        if (out && total < max_count) {
            out[total] = e;
        }
        total++;
    }
    return total;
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
    return list_apps(out, max_count, 0u);
}

size_t app_list_launchable(const app_entry_t **out, size_t max_count)
{
    return list_apps(out, max_count, 1u);
}

int app_spawn(const char *name, int argc, char **argv, task_id_t *out_tid)
{
    const app_entry_t *e = app_find(name);
    if (!e || !e->entry) {
        return -OS_ENOENT;
    }

    void *(*runner)(void *) = app_boot_runner;
    void *arg               = (void *)e;
#if MAX_SPAWN_SLOTS > 0
    app_spawn_args_t *slot = NULL;
#endif

    if (argc > 0 && argv) {
#if MAX_SPAWN_SLOTS > 0
        uint32_t key = arch_irq_lock();
        for (size_t i = 0u; i < (size_t)MAX_SPAWN_SLOTS; i++) {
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
            return -OS_EAGAIN;
        }
        runner = app_spawn_runner;
        arg    = slot;
#else
        return -OS_EAGAIN;
#endif
    }

    uint8_t detached = out_tid ? 0u : 1u;
    task_t *tcb      = (task_t *)(void *)e->tcb;
    int     rc;

    if (tcb && e->stack && tcb->state == TASK_UNUSED) {
        task_id_t tid = 0u;
        rc = os_task_create_static(e->tcb, e->stack, e->stack_size,
                                   e->priority, detached, runner, arg,
                                   out_tid ? &tid : NULL);
        if (rc == OS_OK && out_tid) {
            *out_tid = tid;
        }
    } else {
#if ENABLE_DYN_TASK
        task_id_t tid = 0u;
        rc = task_create(out_tid ? &tid : NULL, NULL,
                         (e->stack_size >= 512u) ? e->stack_size : 0u,
                         e->priority, detached, runner, arg);
        if (rc == OS_OK && out_tid) {
            *out_tid = tid;
        }
#else
        rc = -OS_EBUSY;
#endif
    }

#if MAX_SPAWN_SLOTS > 0
    if (rc != OS_OK && slot) {
        slot->entry = NULL;
    }
#endif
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
#endif
