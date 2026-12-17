/**
 * @file os/boot.c
 * @brief Mandatory OS boot composition, initcall dispatch, and static opaque-task verification.
 */

#include "internal.h"
#include <kernel/internal/arch.h>
#include <kernel/internal/sched.h>
#include <os/init.h>
#include <os/io.h>
#include <string.h>

_Static_assert(sizeof(task_t) <= sizeof(task_storage_t),
               "Public task_storage_t is smaller than kernel task_t");
_Static_assert(_Alignof(task_t) <= _Alignof(task_storage_t),
               "Public task_storage_t alignment is smaller than kernel task_t");

extern const init_call_t __start_init_1[];
extern const init_call_t __stop_init_1[];
extern const init_call_t __start_init_2[];
extern const init_call_t __stop_init_2[];
extern const init_call_t __start_init_3[];
extern const init_call_t __stop_init_3[];

extern const app_entry_t __start_apps[];
extern const app_entry_t __stop_apps[];

#if ENABLE_HOOKS
extern const app_init_fn_t __start_app_init[];
extern const app_init_fn_t __stop_app_init[];
#endif

static void run_init_range(const init_call_t *begin, const init_call_t *end)
{
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (void)(*fn)();
        }
    }
}

__attribute__((weak)) void os_app_run_exit_hooks(const app_entry_t *e)
{
    (void)e;
}

static void *boot_entry_runner(void *raw)
{
    const app_entry_t *e               = (const app_entry_t *)raw;
    char              *default_argv[2] = { (char *)e->name, NULL };
    int                rc              = e->entry(1, default_argv);
    os_app_run_exit_hooks(e);
    return (void *)(uintptr_t)(unsigned int)rc;
}

int os_task_create_static(task_storage_t *storage, void *stack_addr, size_t stack_bytes,
                          uint8_t priority, uint8_t detached,
                          void *(*entry)(void *), void *arg, task_id_t *out_id)
{
    return task_create_static((task_t *)(void *)storage, stack_addr, stack_bytes,
                              priority, detached, entry, arg, out_id);
}

uint32_t os_critical_enter(void)
{
    return arch_irq_lock();
}

void os_critical_exit(uint32_t key)
{
    arch_irq_unlock(key);
}

#if !ENABLE_DEVFS
/* Weak fallback io_write when devfs is omitted so libc printf/puts links cleanly. */
__attribute__((weak)) long io_write(int fd, const void *buf, size_t count)
{
    (void)fd;
    (void)buf;
    return (long)count;
}
#endif

void os_boot(void)
{
    sched_init();

#if ENABLE_HOOKS
    sched_set_idle_hooks(app_notify_sleep, app_notify_wake);
#endif

    run_init_range(__start_init_1, __stop_init_1);
    run_init_range(__start_init_2, __stop_init_2);
    run_init_range(__start_init_3, __stop_init_3);

#if ENABLE_HOOKS
    for (const app_init_fn_t *fn = __start_app_init; fn < __stop_app_init; fn++) {
        if (*fn) {
            (void)(*fn)();
        }
    }
#endif

    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if ((e->flags & APP_FLAG_NO_AUTOSTART) == 0u &&
            (e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) != 0u &&
            e->entry && e->tcb && e->stack) {
            (void)os_task_create_static(e->tcb, e->stack, e->stack_size,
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
