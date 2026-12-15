/**
 * @file include/app.h
 * @brief Application entry registration, lifecycle hooks, spawn, and event dispatch.
 */

#ifndef OS_APP_H
#define OS_APP_H

#include "os_config.h"
#include "task.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*app_entry_fn_t)(int argc, char **argv);

enum {
    APP_ROLE_NONE    = 0u,
    APP_ROLE_ONESHOT = 1u << 0,
    APP_ROLE_DAEMON  = 1u << 1,
    APP_ROLE_SERVICE = 1u << 2,
    APP_ROLE_COMMAND = 1u << 3,
    APP_ROLE_APP     = 1u << 4,
};

enum {
    APP_FLAG_NONE        = 0u,
    APP_FLAG_NO_AUTOSTART = 1u << 0,
    APP_FLAG_DETACHED     = 1u << 1,
};

typedef struct {
    const char     *name;
    app_entry_fn_t  entry;
    task_storage_t *tcb;
    uint8_t        *stack;
    uint32_t        stack_size;
    uint8_t         roles;
    uint8_t         flags;
    uint8_t         priority;
    uint8_t         reserved;
} app_entry_t;

typedef int  (*app_init_fn_t)(void);
typedef struct {
    const app_entry_t *entry;
    void (*fn)(void);
} app_exit_hook_t;
typedef int  (*app_event_fn_t)(uint32_t event, void *data);
typedef void (*app_sleep_fn_t)(void);
typedef void (*app_wake_fn_t)(void);

#define APP_CAT_INNER(a, b) a##b
#define APP_CAT(a, b)       APP_CAT_INNER(a, b)

#ifdef __cplusplus
#define APP_ALIGNOF(t)           alignof(t)
#define APP_STATIC_ASSERT(c, m)  static_assert((c), m)
#else
#define APP_ALIGNOF(t)           _Alignof(t)
#define APP_STATIC_ASSERT(c, m)  _Static_assert((c), m)
#endif

#define APP_SECTION_ATTR(sec, align_bytes) \
    __attribute__((section(sec), used, aligned(align_bytes)))

#define ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    APP_STATIC_ASSERT((stack_bytes) >= 512u, "Entry stack must be >= 512 bytes");        \
    APP_STATIC_ASSERT(((stack_bytes) % 8u) == 0u, "Entry stack must be 8-byte aligned"); \
    APP_STATIC_ASSERT(!HAS_MPU || (((stack_bytes) % 32u) == 0u),                         \
                      "Entry stack must be 32-byte aligned when HAS_MPU=1");             \
    APP_STATIC_ASSERT((uint32_t)(prio_val) < (uint32_t)(MAX_PRIORITIES - 1u),            \
                      "Entry priority must be < MAX_PRIORITIES - 1");                    \
    static task_storage_t _app_tcb_##ident                                               \
        APP_SECTION_ATTR(".bss.app_tcbs", 16);                                           \
    static uint8_t _app_stk_##ident[(stack_bytes)]                                       \
        APP_SECTION_ATTR(".bss.app_stacks", TASK_STACK_ALIGN);                           \
    static const app_entry_t _app_entry_##ident                                          \
        APP_SECTION_ATTR(".apps", APP_ALIGNOF(app_entry_t)) = {                          \
            .name       = (name_str),                                                    \
            .entry      = (fn),                                                          \
            .tcb        = &_app_tcb_##ident,                                             \
            .stack      = _app_stk_##ident,                                              \
            .stack_size = (uint32_t)(stack_bytes),                                       \
            .roles      = (uint8_t)(roles_val),                                          \
            .flags      = (uint8_t)(flags_val),                                          \
            .priority   = (uint8_t)(prio_val),                                           \
            .reserved   = 0u,                                                            \
    }

#define ENTRY_DEFINE(ident, name_str, fn, roles_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

#define APP_DEFINE_EX(name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(main, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)

#define APP_DEFINE(name_str, fn, roles_val, prio_val, stack_bytes) \
    APP_DEFINE_EX(name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

#define APP_MAIN(name_str, fn)                                 \
    APP_DEFINE(name_str, fn, APP_ROLE_ONESHOT | APP_ROLE_APP,  \
               ((MAX_PRIORITIES > 2u) ? (MAX_PRIORITIES / 2u) : 0u), DEFAULT_STACK_SIZE)

#define SERVICE_DEFINE_EX(ident, name_str, roles_val, flags_val) \
    static const app_entry_t _app_entry_##ident                  \
        APP_SECTION_ATTR(".apps", APP_ALIGNOF(app_entry_t)) = {  \
            .name = (name_str), .entry = NULL, .tcb = NULL,      \
            .stack = NULL, .stack_size = 0u,                     \
            .roles = (uint8_t)(roles_val),                       \
            .flags = (uint8_t)(flags_val),                       \
            .priority = 0u, .reserved = 0u,                      \
    }

#define SERVICE_DEFINE(ident, name_str, roles_val) \
    SERVICE_DEFINE_EX(ident, name_str, roles_val, APP_FLAG_NONE)

#define APP_HOOK_NOOP_1(a)                                       \
    static inline void APP_CAT(_app_noop_fn_, __COUNTER__)(void) \
    {                                                            \
        (void)(a);                                               \
    }                                                            \
    typedef char APP_CAT(_app_noop_t_, __COUNTER__)

#define APP_HOOK_NOOP_2(a, b)                                    \
    static inline void APP_CAT(_app_noop_fn_, __COUNTER__)(void) \
    {                                                            \
        (void)(a);                                               \
        (void)(b);                                               \
    }                                                            \
    typedef char APP_CAT(_app_noop_t_, __COUNTER__)

#if ENABLE_APP_HOOKS
#define APP_ON_INIT(fn)                                         \
    static const app_init_fn_t APP_CAT(_app_init_, __COUNTER__) \
        APP_SECTION_ATTR(".app_init", APP_ALIGNOF(app_init_fn_t)) = (fn)

#define ENTRY_ON_EXIT(ident, fn_ptr)                                    \
    static const app_exit_hook_t APP_CAT(_app_exit_, __COUNTER__)       \
        APP_SECTION_ATTR(".app_exit", APP_ALIGNOF(app_exit_hook_t)) = { \
            .entry = &_app_entry_##ident,                               \
            .fn    = (fn_ptr),                                          \
    }
#else
#define APP_ON_INIT(fn)               APP_HOOK_NOOP_1(fn)
#define ENTRY_ON_EXIT(ident, fn_ptr)  APP_HOOK_NOOP_2(&_app_entry_##ident, fn_ptr)
#endif

#define APP_ON_EXIT(fn_ptr) ENTRY_ON_EXIT(main, fn_ptr)

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
#define APP_ON_EVENT(fn)                                          \
    static const app_event_fn_t APP_CAT(_app_event_, __COUNTER__) \
        APP_SECTION_ATTR(".app_event", APP_ALIGNOF(app_event_fn_t)) = (fn)
#else
#define APP_ON_EVENT(fn) APP_HOOK_NOOP_1(fn)
#endif

#if ENABLE_SLEEP_HOOKS
#define APP_ON_SLEEP(fn)                                          \
    static const app_sleep_fn_t APP_CAT(_app_sleep_, __COUNTER__) \
        APP_SECTION_ATTR(".app_sleep", APP_ALIGNOF(app_sleep_fn_t)) = (fn)

#define APP_ON_WAKE(fn)                                         \
    static const app_wake_fn_t APP_CAT(_app_wake_, __COUNTER__) \
        APP_SECTION_ATTR(".app_wake", APP_ALIGNOF(app_wake_fn_t)) = (fn)
#else
#define APP_ON_SLEEP(fn) APP_HOOK_NOOP_1(fn)
#define APP_ON_WAKE(fn)  APP_HOOK_NOOP_1(fn)
#endif

const app_entry_t *app_find(const char *name);
size_t             app_list(const app_entry_t **out, size_t max_count);
size_t             app_list_launchable(const app_entry_t **out, size_t max_count);
int                app_spawn(const char *name, int argc, char **argv, task_id_t *out_tid);

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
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

#ifdef __cplusplus
}
#endif

#endif /* OS_APP_H */
