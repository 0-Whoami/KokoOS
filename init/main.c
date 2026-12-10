/**
 * @file init/main.c
 * @brief System boot sequence, initcall dispatch, and application lifecycle management.
 */

#include "arch.h"
#include "config_defaults.h"
#include "errno.h"
#include "pthread.h"
#include "sched.h"
#include "string.h"
#include "sys/app.h"
#include "sys/init.h"

/** @brief Linker-defined start of level-1 (`.init_1`) architecture initcall table. */
extern const init_call_t __start_init_1[];
/** @brief Linker-defined end of level-1 (`.init_1`) architecture initcall table. */
extern const init_call_t __stop_init_1[];
/** @brief Linker-defined start of level-2 (`.init_2`) driver initcall table. */
extern const init_call_t __start_init_2[];
/** @brief Linker-defined end of level-2 (`.init_2`) driver initcall table. */
extern const init_call_t __stop_init_2[];
/** @brief Linker-defined start of level-3 (`.init_3`) filesystem initcall table. */
extern const init_call_t __start_init_3[];
/** @brief Linker-defined end of level-3 (`.init_3`) filesystem initcall table. */
extern const init_call_t __stop_init_3[];

/** @brief Linker-defined start of the registered `.apps` descriptor table. */
extern const app_entry_t __start_apps[];
/** @brief Linker-defined end of the registered `.apps` descriptor table. */
extern const app_entry_t __stop_apps[];

#if ENABLE_APP_HOOKS
/** @brief Linker-defined start of `.app_init` pre-task initialization hook table. */
extern const app_init_fn_t __start_app_init[];
/** @brief Linker-defined end of `.app_init` pre-task initialization hook table. */
extern const app_init_fn_t __stop_app_init[];
/** @brief Linker-defined start of `.app_exit` per-app exit hook table. */
extern const app_exit_hook_t __start_app_exit[];
/** @brief Linker-defined end of `.app_exit` per-app exit hook table. */
extern const app_exit_hook_t __stop_app_exit[];
#if ENABLE_EVENTS
/** @brief Linker-defined start of `.app_event` broadcast event handler table. */
extern const app_event_fn_t __start_app_event[];
/** @brief Linker-defined end of `.app_event` broadcast event handler table. */
extern const app_event_fn_t __stop_app_event[];
#endif
#endif

#if ENABLE_SLEEP_HOOKS
/** @brief Linker-defined start of `.app_sleep` pre-sleep notification callback table. */
extern const app_sleep_fn_t __start_app_sleep[];
/** @brief Linker-defined end of `.app_sleep` pre-sleep notification callback table. */
extern const app_sleep_fn_t __stop_app_sleep[];
/** @brief Linker-defined start of `.app_wake` post-wake notification callback table. */
extern const app_wake_fn_t __start_app_wake[];
/** @brief Linker-defined end of `.app_wake` post-wake notification callback table. */
extern const app_wake_fn_t __stop_app_wake[];
#endif

#if MAX_SPAWN_SLOTS > 0
/**
 * @brief Argument handoff slot for dynamically spawned application threads.
 */
typedef struct {
    const app_entry_t *entry; /**< Target entry descriptor, or `NULL` when slot is free. */
    int                argc;  /**< Argument count forwarded to the application entry point. */
    char             **argv;  /**< Argument vector forwarded to the application entry point. */
} app_spawn_args_t;

/** @brief Fixed pool of handoff slots passing `argc`/`argv` to spawned runners. */
static app_spawn_args_t spawn_slots[MAX_SPAWN_SLOTS];
#endif

/**
 * @brief Executes all non-NULL initcall function pointers in `[begin, end)`.
 *
 * @param begin Inclusive start of the initcall array.
 * @param end   Exclusive end of the initcall array.
 */
static void run_init_range(const init_call_t *begin, const init_call_t *end)
{
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

/**
 * @brief Invokes all registered `.app_exit` hooks matching @p e.
 *
 * @param e Application entry descriptor whose exit hooks should run.
 */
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

/**
 * @brief Thread trampoline for boot-started or no-argument applications.
 *
 * Constructs `argv = { (char *)e->name, NULL }`, invokes `e->entry`, runs
 * matching exit hooks, and returns the entry return code cast to `void *`.
 *
 * @param raw Pointer to the @ref app_entry_t descriptor.
 * @return Application exit code encoded as `void *`.
 */
static void *boot_entry_runner(void *raw)
{
    const app_entry_t *e = (const app_entry_t *)raw;
    char *default_argv[2] = { (char *)e->name, NULL };
    int rc = e->entry ? e->entry(1, default_argv) : 0;
    run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

#if MAX_SPAWN_SLOTS > 0
/**
 * @brief Thread trampoline for app_spawn() invocations supplying `argc`/`argv`.
 *
 * Copies the handoff fields out of the @ref app_spawn_args_t slot and releases
 * the slot (`slot->entry = NULL`) before invoking `e->entry`.
 *
 * @param raw Pointer to an allocated element of @ref spawn_slots.
 * @return Application exit code encoded as `void *`.
 */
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
#endif

/**
 * @brief Shared helper enumerating registered `.apps` entries.
 *
 * @param out             Optional destination array for descriptor pointers, or `NULL`.
 * @param max_count       Maximum number of pointers to write to `out`.
 * @param launchable_only Non-zero to include only `APP_ROLE_APP` entries with non-NULL `entry`.
 * @return Total number of matching entries in `.apps`.
 */
static size_t list_apps(const app_entry_t **out, size_t max_count, uint8_t launchable_only)
{
    size_t total = 0;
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

int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread)
{
    const app_entry_t *e = app_find(name);
    if (!e || !e->entry) {
        return -1;
    }

    void *(*runner)(void *) = boot_entry_runner;
    void *arg               = (void *)e;
#if MAX_SPAWN_SLOTS > 0
    app_spawn_args_t *slot  = NULL;
#endif

    if (argc > 0 && argv) {
#if MAX_SPAWN_SLOTS > 0
        /* Guard spawn_slots reservation against concurrent tasks/ISRs. */
        uint32_t key = arch_irq_lock();
        for (size_t i = 0; i < (size_t)MAX_SPAWN_SLOTS; i++) {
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
#else
        return -EAGAIN;
#endif
    }

    uint8_t detached = out_thread ? 0u : 1u;
    uint8_t prio     = e->priority;
    int rc;

    /* Prefer the entry's static TCB/stack when idle; otherwise spawn dynamically. */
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

#if MAX_SPAWN_SLOTS > 0
    /* Release handoff slot immediately if task/thread creation failed. */
    if (rc != 0 && slot) {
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

/**
 * @brief Kernel idle-sleep enter hook overriding the weak no-op in `sched.c`.
 *
 * Dispatches registered `.app_sleep` callbacks via app_notify_sleep() before
 * the idle loop enters low-power sleep.
 */
void sched_on_sleep_enter(void)
{
    app_notify_sleep();
}

/**
 * @brief Kernel idle-sleep exit hook overriding the weak no-op in `sched.c`.
 *
 * Dispatches registered `.app_wake` callbacks via app_notify_wake() after
 * waking from low-power sleep.
 */
void sched_on_sleep_exit(void)
{
    app_notify_wake();
}
#endif

/**
 * @brief Initializes kernel, subsystems, and auto-started apps, then starts scheduling.
 *
 * Executes initcall sections in deterministic boot order (`.init_1` architecture,
 * `.init_2` drivers, `.init_3` filesystem, then `.app_init` hooks), creates
 * static tasks for `APP_ROLE_DAEMON` and `APP_ROLE_ONESHOT` entries, and transfers
 * control to sched_start().
 *
 * @note Never returns on bare-metal targets; on host builds, returns once all
 *       user tasks exit.
 */
void os_boot(void)
{
    sched_init();

    /* Dispatch linker-ordered initcall levels: arch -> drivers -> filesystem. */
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
/**
 * @brief Host process entry point launching the KokoOS scheduler via os_boot().
 *
 * @return Always returns `0` after the host scheduler exits.
 */
int main(void)
{
    os_boot();
    return 0;
}
#endif
