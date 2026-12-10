#ifndef SYS_APP_H
#define SYS_APP_H

#include "config_defaults.h"
#include "pthread.h"
#include "sched.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    enum
    {
        APP_ROLE_NONE = 0u,
        APP_ROLE_DAEMON = 1u << 0,  /* Auto-started persistent thread at boot */
        APP_ROLE_ONESHOT = 1u << 1, /* Auto-started once at boot and exits */
        APP_ROLE_COMMAND = 1u << 2, /* Callable on demand via /bin/<name> or app_spawn */
        APP_ROLE_SERVICE = 1u << 3, /* Event / lifecycle-hook driven service */
    };

    enum
    {
        APP_FLAG_NONE = 0u,
        APP_FLAG_AUTO_RESTART = 1u << 0,
        APP_FLAG_NEEDS_FPU = 1u << 1,
    };

    typedef struct app_entry
    {
        const char *name;
        int (*entry)(int argc, char **argv);
        task_t *tcb;
        void *stack;
        uint32_t stack_size;
        uint8_t roles;
        uint8_t flags;
        uint8_t priority;
        uint8_t reserved;
    } app_entry_t;

    typedef int (*app_init_fn_t)(void);
    typedef struct
    {
        const app_entry_t *entry;
        void (*fn)(void);
    } app_exit_hook_t;
    typedef int (*app_event_fn_t)(uint32_t event, void *data);
    typedef void (*app_sleep_fn_t)(void);
    typedef void (*app_wake_fn_t)(void);

#define APP_CAT_INNER(a, b) a##b
#define APP_CAT(a, b) APP_CAT_INNER(a, b)

#ifdef __cplusplus
#define APP_ALIGNOF(t) alignof(t)
#define APP_STATIC_ASSERT(c, msg) static_assert((c), msg)
#else
#define APP_ALIGNOF(t) _Alignof(t)
#define APP_STATIC_ASSERT(c, msg) _Static_assert((c), msg)
#endif

#if defined(__has_attribute)
#if __has_attribute(retain)
#define APP_SECTION_ATTR(sec, align_bytes) \
    __attribute__((section(sec), used, retain, aligned(align_bytes)))
#else
#define APP_SECTION_ATTR(sec, align_bytes) \
    __attribute__((section(sec), used, aligned(align_bytes)))
#endif
#else
#define APP_SECTION_ATTR(sec, align_bytes) \
    __attribute__((section(sec), used, aligned(align_bytes)))
#endif

/** Registers an entry point with static TCB/stack storage and explicit flags. */
#define ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    APP_STATIC_ASSERT((stack_bytes) >= 512u, "Entry stack must be >= 512 bytes");         \
    static task_t _app_tcb_##ident                                                        \
        APP_SECTION_ATTR(".bss.app_tcbs", 8);                                             \
    static uint8_t _app_stk_##ident[(stack_bytes)]                                        \
        APP_SECTION_ATTR(".bss.app_stacks", 16);                                          \
    static const app_entry_t _app_entry_##ident                                           \
        APP_SECTION_ATTR(".apps", APP_ALIGNOF(app_entry_t)) = {                           \
            .name = (name_str),                                                           \
            .entry = (fn),                                                                \
            .tcb = &_app_tcb_##ident,                                                     \
            .stack = _app_stk_##ident,                                                    \
            .stack_size = (uint32_t)(stack_bytes),                                        \
            .roles = (uint8_t)(roles_val),                                                \
            .flags = (uint8_t)(flags_val),                                                \
            .priority = (uint8_t)(prio_val),                                              \
            .reserved = 0u,                                                               \
    }

/** Registers an arbitrary entry point (daemon, command, service, oneshot). */
#define ENTRY_DEFINE(ident, name_str, fn, roles_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

/** Registers the app's primary entry point (identical syntax to ENTRY_DEFINE). */
#define APP_DEFINE_EX(name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(main, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)

/** Registers the app's primary entry point with default flags. */
#define APP_DEFINE(name_str, fn, roles_val, prio_val, stack_bytes) \
    APP_DEFINE_EX(name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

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

#define ENTRY_ON_EXIT(ident, fn_ptr)                               \
    static const app_exit_hook_t APP_CAT(_app_exit_, __COUNTER__)  \
        APP_SECTION_ATTR(".app_exit", APP_ALIGNOF(app_exit_hook_t)) = { \
            .entry = &_app_entry_##ident,                          \
            .fn = (fn_ptr),                                        \
    }
#else
#define APP_ON_INIT(fn) \
    APP_HOOK_NOOP_1(fn)

#define ENTRY_ON_EXIT(ident, fn_ptr) \
    APP_HOOK_NOOP_2(&_app_entry_##ident, fn_ptr)
#endif

/** Registers an exit hook for the primary APP_DEFINE() entry point. */
#define APP_ON_EXIT(fn_ptr) ENTRY_ON_EXIT(main, fn_ptr)

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
#define APP_ON_EVENT(fn)                                          \
    static const app_event_fn_t APP_CAT(_app_event_, __COUNTER__) \
        APP_SECTION_ATTR(".app_event", APP_ALIGNOF(app_event_fn_t)) = (fn)
#else
#define APP_ON_EVENT(fn) \
    APP_HOOK_NOOP_1(fn)
#endif

#if ENABLE_SLEEP_HOOKS
#define APP_ON_SLEEP(fn)                                          \
    static const app_sleep_fn_t APP_CAT(_app_sleep_, __COUNTER__) \
        APP_SECTION_ATTR(".app_sleep", APP_ALIGNOF(app_sleep_fn_t)) = (fn)

#define APP_ON_WAKE(fn)                                         \
    static const app_wake_fn_t APP_CAT(_app_wake_, __COUNTER__) \
        APP_SECTION_ATTR(".app_wake", APP_ALIGNOF(app_wake_fn_t)) = (fn)
#else
#define APP_ON_SLEEP(fn) \
    APP_HOOK_NOOP_1(fn)

#define APP_ON_WAKE(fn) \
    APP_HOOK_NOOP_1(fn)
#endif

    /** Finds a registered entry point by its unique entry name. */
    const app_entry_t *app_find(const char *name);

    /** Copies pointers to registered entries into out; returns total count. */
    size_t app_list(const app_entry_t **out, size_t max_count);

    /** Spawns a registered entry point as a thread with given argc/argv. */
    int app_spawn(const char *name, int argc, char **argv, pthread_t *out_thread);

#if ENABLE_APP_HOOKS && ENABLE_EVENTS
    /** Broadcasts a system/IPC event to registered .app_event handlers. */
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

#endif /* SYS_APP_H */
