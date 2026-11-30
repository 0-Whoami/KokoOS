#include "config_defaults.h"
#include "pthread.h"
#include "sched.h"
#include "stdio.h"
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

typedef struct {
    const app_entry_t *entry;
    int                argc;
    char             **argv;
    char              *default_argv[2];
} app_launch_args_t;

static app_launch_args_t boot_launch_args[MAX_TASKS];

static void run_init_range(const init_call_t *begin, const init_call_t *end)
{
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

static void *app_thread_runner(void *raw)
{
    app_launch_args_t *launch = (app_launch_args_t *)raw;
    const app_entry_t *entry  = launch->entry;
    int rc = 0;
    if (entry->entry) {
        rc = entry->entry(launch->argc, launch->argv);
    }
#if ENABLE_APP_HOOKS
    if (entry->on_stop) {
        entry->on_stop();
    }
#endif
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
    const app_entry_t *entry = app_find(name);
    if (!entry || !entry->entry) {
        return -1;
    }

    static uint16_t next_slot = 0;
    uint16_t slot = next_slot++ % MAX_TASKS;
    app_launch_args_t *launch = &boot_launch_args[slot];
    launch->entry = entry;
    if (argc <= 0 || !argv) {
        launch->default_argv[0] = (char *)entry->name;
        launch->default_argv[1] = NULL;
        launch->argc = 1;
        launch->argv = launch->default_argv;
    } else {
        launch->argc = argc;
        launch->argv = argv;
    }

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    if (entry->priority > 0) {
        pthread_attr_setpriority(&attr, entry->priority);
    }
    if (entry->stack_size >= 512u) {
        pthread_attr_setstacksize(&attr, entry->stack_size);
    }
    if (!out_thread) {
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    }

    pthread_t tid = 0;
    int rc = pthread_create(&tid, &attr, app_thread_runner, launch);
    if (rc == 0 && out_thread) {
        *out_thread = tid;
    }
    return rc;
}

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
int app_broadcast_event(uint32_t event, void *data)
{
    int last_rc = 0;
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->on_event && ((e->roles & APP_ROLE_SERVICE) != 0u)) {
            int rc = e->on_event(event, data);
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
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->on_sleep) {
            e->on_sleep();
        }
    }
}

void app_notify_wake(void)
{
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->on_wake) {
            e->on_wake();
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
    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if (e->on_init) {
            e->on_init();
        }
    }
#endif

    for (const app_entry_t *e = __start_apps; e < __stop_apps; e++) {
        if ((e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) != 0u && e->entry) {
            app_spawn(e->name, 0, NULL, NULL);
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
