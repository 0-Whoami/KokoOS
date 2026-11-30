#ifndef SYS_APP_H
#define SYS_APP_H

#include "config_defaults.h"
#include "pthread.h"
#include <stddef.h>
#include <stdint.h>

enum {
    APP_ROLE_NONE    = 0u,
    APP_ROLE_DAEMON  = 1u << 0, /* Auto-started persistent thread at boot */
    APP_ROLE_ONESHOT = 1u << 1, /* Auto-started once at boot and exits */
    APP_ROLE_COMMAND = 1u << 2, /* Callable on demand via /bin/<name> or app_spawn */
    APP_ROLE_SERVICE = 1u << 3, /* Event / lifecycle-hook driven service */
};

enum {
    APP_FLAG_NONE         = 0u,
    APP_FLAG_AUTO_RESTART = 1u << 0,
    APP_FLAG_NEEDS_FPU    = 1u << 1,
};

typedef struct app_entry {
    const char *app;
    const char *name;
    uint32_t    roles;
    uint32_t    flags;
    uint32_t    stack_size;
    uint8_t     priority;
    int       (*entry)(int argc, char **argv);
#if ENABLE_APP_HOOKS
    int       (*on_init)(void);
    void      (*on_stop)(void);
#if ENABLE_EVENTS
    int       (*on_event)(uint32_t event, void *data);
#endif
#endif
#if ENABLE_SLEEP_HOOKS
    void      (*on_sleep)(void);
    void      (*on_wake)(void);
#endif
} app_entry_t;

#define APP_CAT_INNER(a, b) a##b
#define APP_CAT(a, b)       APP_CAT_INNER(a, b)

/** Registers an arbitrary entry point (daemon, command, service, oneshot). */
#define ENTRY_DEFINE(...)                                                     \
    static const app_entry_t APP_CAT(_app_entry_, __COUNTER__)                \
        __attribute__((section(".apps"), used, retain,                        \
                       aligned(_Alignof(app_entry_t)))) = { __VA_ARGS__ }

/** Registers the app's primary standard main(int argc, char **argv) entry. */
#define APP_DEFINE(...)                                                       \
    int main(int argc, char **argv);                                          \
    ENTRY_DEFINE(.entry = main, __VA_ARGS__)

/** Finds a registered entry point by its unique entry name. */
const app_entry_t *app_find(const char *name);

/** Copies pointers to registered entries into out; returns total count. */
size_t app_list(const app_entry_t **out, size_t max_count);

/** Spawns a registered entry point as a thread with given argc/argv. */
int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread);

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
/** Broadcasts a system/IPC event to entries with APP_ROLE_SERVICE or on_event. */
int app_broadcast_event(uint32_t event, void *data);
#else
static inline int app_broadcast_event(uint32_t event, void *data)
{
    (void)event;
    (void)data;
    return 0;
}
#endif

#if ENABLE_SLEEP_HOOKS
void app_notify_sleep(void);
void app_notify_wake(void);
#else
static inline void app_notify_sleep(void) {}
static inline void app_notify_wake(void) {}
#endif

#endif /* SYS_APP_H */
