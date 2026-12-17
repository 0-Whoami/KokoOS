/**
 * @file os/src/boot.c
 * @brief Mandatory OS boot composition, unified initcall dispatch, and autostart launcher.
 */

#include "internal.h"
#include <kernel/internal/sched.h>
#include <os/init.h>

extern const init_call_t __start_init[];
extern const init_call_t __stop_init[];

extern const app_entry_t __start_apps[];
extern const app_entry_t __stop_apps[];

#if ENABLE_HOOKS
extern const app_init_fn_t  __start_app_init[];
extern const app_init_fn_t  __stop_app_init[];
extern const app_sleep_fn_t __start_app_sleep[];
extern const app_sleep_fn_t __stop_app_sleep[];
extern const app_wake_fn_t  __start_app_wake[];
extern const app_wake_fn_t  __stop_app_wake[];
#endif

__attribute__((weak)) void os_app_run_exit_hooks(const app_entry_t *e)
{
    (void)e;
}

void *app_boot_runner(void *raw)
{
    const app_entry_t *e               = (const app_entry_t *)raw;
    char              *default_argv[2] = { (char *)e->name, NULL };
    int                rc              = e->entry(1, default_argv);
    os_app_run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

void os_boot(void)
{
    sched_init();

#if ENABLE_HOOKS
    if ((uintptr_t)__start_app_sleep != (uintptr_t)__stop_app_sleep ||
        (uintptr_t)__start_app_wake != (uintptr_t)__stop_app_wake) {
        sched_set_idle_hooks(
            ((uintptr_t)__start_app_sleep != (uintptr_t)__stop_app_sleep) ? app_notify_sleep : NULL,
            ((uintptr_t)__start_app_wake != (uintptr_t)__stop_app_wake) ? app_notify_wake : NULL);
    }
#endif

    for (const init_call_t *fn = __start_init; fn < __stop_init; fn++) {
        (void)(*fn)();
    }

#if ENABLE_HOOKS
    for (const app_init_fn_t *fn = __start_app_init; fn < __stop_app_init; fn++) {
        (void)(*fn)();
    }
#endif

    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if ((e->flags & APP_FLAG_NO_AUTOSTART) == 0u &&
            (e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) != 0u) {
            (void)task_create_static(e->tcb, e->stack, e->stack_size,
                                     e->priority, 1u, app_boot_runner,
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
