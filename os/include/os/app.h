/**
 * @file os/include/os/app.h
 * @brief Application entry registration, lifecycle hooks, spawn, and event dispatch.
 */

#ifndef OS_APP_H
#define OS_APP_H

#include <kernel/config.h>
#include <kernel/task.h>
#include <kernel/time.h>
#include <os/compiler.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Application entry function signature (`argc`/`argv` main convention). */
typedef int (*app_entry_fn_t)(int argc, char **argv);

/** @brief Application classification role flags. */
enum {
    APP_ROLE_NONE    = 0u,      /**< Unclassified role. */
    APP_ROLE_ONESHOT = 1u << 0, /**< Autostarts once at boot. */
    APP_ROLE_DAEMON  = 1u << 1, /**< Autostarts as background daemon at boot. */
    APP_ROLE_SERVICE = 1u << 2, /**< Passive metadata / background service. */
    APP_ROLE_COMMAND = 1u << 3, /**< Interactive/spawnable command entry. */
    APP_ROLE_APP     = 1u << 4, /**< Discoverable via app_list_launchable(). */
};

/** @brief Application launch flags. */
enum {
    APP_FLAG_NONE         = 0u,      /**< Default flags. */
    APP_FLAG_NO_AUTOSTART = 1u << 0, /**< Skip launching during os_boot(). */
    APP_FLAG_DETACHED     = 1u << 1, /**< Unused reservation for detached flag. */
};

/**
 * @brief Static application descriptor stored in `.apps` section.
 */
typedef struct {
    const char     *name;       /**< NUL-terminated application name. */
    app_entry_fn_t  entry;      /**< Entry callback (`NULL` only for SERVICE_DEFINE entries). */
    task_t         *tcb;        /**< Section-placed TCB in `.bss.tcbs.1` (or `NULL`). */
    uint8_t        *stack;      /**< Aligned stack buffer in `.bss.app_stacks` (or `NULL`). */
    uint32_t        stack_size; /**< Stack buffer capacity in bytes. */
    uint8_t         roles;      /**< Bitmask of `APP_ROLE_*` flags. */
    uint8_t         flags;      /**< Bitmask of `APP_FLAG_*` flags. */
    uint8_t         priority;   /**< Task priority (`0..MAX_PRIORITIES-2`). */
    uint8_t         reserved;   /**< Reserved alignment padding byte. */
} app_entry_t;

/** @brief Application init hook signature. */
typedef int  (*app_init_fn_t)(void);
/** @brief Per-entry exit hook descriptor placed in `.app_exit`. */
typedef struct {
    const app_entry_t *entry; /**< Target entry whose completion runs `fn`. */
    void (*fn)(void);         /**< Exit callback pointer. */
} app_exit_hook_t;
/** @brief Application broadcast event handler signature. */
typedef int  (*app_event_fn_t)(uint32_t event, void *data);
/** @brief Idle pre-sleep hook signature. */
typedef void (*app_sleep_fn_t)(void);
/** @brief Idle post-wake hook signature. */
typedef void (*app_wake_fn_t)(void);

#define APP_CAT_INNER(a, b) a##b
#define APP_CAT(a, b)       APP_CAT_INNER(a, b)

#define APP_SECTION_ATTR(sec, align_bytes) \
    __attribute__((section(sec), used, aligned(align_bytes)))

/**
 * @brief Defines an executable application entry (`app_<ident>`) with `.bss.tcbs.1` TCB.
 *
 * Uses `&(fn)` without emitting a prototype, rejecting `NULL`, `0`, and non-lvalues
 * at compile time while preserving `static` handlers. Link-time uniqueness is enforced
 * by the external anchor symbol `app_<ident>`.
 *
 * @param ident       Unique C identifier suffix (`app_<ident>`).
 * @param name_str    Non-empty application name string literal.
 * @param fn          Entry function identifier (`int fn(int argc, char **argv)`).
 * @param roles_val   Role bitmask (`APP_ROLE_*`).
 * @param flags_val   Launch flag bitmask (`APP_FLAG_*`).
 * @param prio_val    Task priority (`0 <= prio < MAX_PRIORITIES - 1`).
 * @param stack_bytes Stack buffer size in bytes (`>= 512`, aligned).
 */
#define ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    OS_STATIC_ASSERT(sizeof(name_str) > 1u, "Entry name must be a non-empty literal");     \
    OS_STATIC_ASSERT((stack_bytes) >= 512u, "Entry stack must be >= 512 bytes");          \
    OS_STATIC_ASSERT(((stack_bytes) % 8u) == 0u, "Entry stack must be 8-byte aligned");   \
    OS_STATIC_ASSERT(!HAS_MPU || (((stack_bytes) % 32u) == 0u),                           \
                     "Entry stack must be 32-byte aligned when HAS_MPU=1");               \
    OS_STATIC_ASSERT((uint32_t)(prio_val) < (uint32_t)(MAX_PRIORITIES - 1u),              \
                     "Entry priority must be < MAX_PRIORITIES - 1");                      \
    static task_t _app_tcb_##ident                                                        \
        APP_SECTION_ATTR(".bss.tcbs.1", OS_ALIGNOF(task_t));                              \
    static uint8_t _app_stk_##ident[(stack_bytes)]                                        \
        APP_SECTION_ATTR(".bss.app_stacks", TASK_STACK_ALIGN);                            \
    extern const app_entry_t app_##ident;                                                 \
    const app_entry_t app_##ident                                                         \
        APP_SECTION_ATTR(".apps", OS_ALIGNOF(app_entry_t)) = {                            \
            .name       = (name_str),                                                     \
            .entry      = &(fn),                                                          \
            .tcb        = &_app_tcb_##ident,                                              \
            .stack      = _app_stk_##ident,                                               \
            .stack_size = (uint32_t)(stack_bytes),                                        \
            .roles      = (uint8_t)(roles_val),                                           \
            .flags      = (uint8_t)(flags_val),                                           \
            .priority   = (uint8_t)(prio_val),                                            \
            .reserved   = 0u,                                                             \
    }

/** @brief Convenience wrapper for @ref ENTRY_DEFINE_EX with `APP_FLAG_NONE`. */
#define ENTRY_DEFINE(ident, name_str, fn, roles_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(ident, name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

/** @brief Defines the primary application entry (`app_main`) with explicit flags. */
#define APP_DEFINE_EX(name_str, fn, roles_val, flags_val, prio_val, stack_bytes) \
    ENTRY_DEFINE_EX(main, name_str, fn, roles_val, flags_val, prio_val, stack_bytes)

/** @brief Defines the primary application entry (`app_main`) with `APP_FLAG_NONE`. */
#define APP_DEFINE(name_str, fn, roles_val, prio_val, stack_bytes) \
    APP_DEFINE_EX(name_str, fn, roles_val, APP_FLAG_NONE, prio_val, stack_bytes)

/** @brief Convenience wrapper defining `app_main` with default priority and stack size. */
#define APP_MAIN(name_str, fn)                                 \
    APP_DEFINE(name_str, fn, APP_ROLE_ONESHOT | APP_ROLE_APP,  \
               ((MAX_PRIORITIES > 2u) ? (MAX_PRIORITIES / 2u) : 0u), DEFAULT_STACK_SIZE)

/**
 * @brief Registers a non-executable service metadata entry (`app_<ident>`).
 *
 * Enforces non-empty literal name and disallows launchable `DAEMON`/`ONESHOT` roles.
 */
#define SERVICE_DEFINE_EX(ident, name_str, roles_val, flags_val)                         \
    OS_STATIC_ASSERT(sizeof(name_str) > 1u, "Service name must be a non-empty literal"); \
    OS_STATIC_ASSERT(((roles_val) & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT)) == 0u,         \
                     "SERVICE_DEFINE cannot specify DAEMON or ONESHOT launch roles");    \
    extern const app_entry_t app_##ident;                                                \
    const app_entry_t        app_##ident                                                 \
        APP_SECTION_ATTR(".apps", OS_ALIGNOF(app_entry_t)) = {                           \
            .name = (name_str), .entry = NULL, .tcb = NULL,                              \
            .stack = NULL, .stack_size = 0u,                                             \
            .roles = (uint8_t)(roles_val),                                               \
            .flags = (uint8_t)(flags_val),                                               \
            .priority = 0u, .reserved = 0u,                                              \
    }

/** @brief Registers a metadata service entry with `APP_FLAG_NONE`. */
#define SERVICE_DEFINE(ident, name_str, roles_val) \
    SERVICE_DEFINE_EX(ident, name_str, roles_val, APP_FLAG_NONE)

/** @brief Compile-time type/lvalue check helper used when `ENABLE_HOOKS == 0`. */
#define APP_HOOK_NOOP_1(type, fn)                                \
    static inline void APP_CAT(_app_noop_fn_, __COUNTER__)(void) \
    {                                                            \
        type _checked = &(fn);                                   \
        (void)_checked;                                          \
    }                                                            \
    typedef char APP_CAT(_app_noop_t_, __COUNTER__)

#define APP_HOOK_NOOP_2(entry_ptr, type, fn)                     \
    static inline void APP_CAT(_app_noop_fn_, __COUNTER__)(void) \
    {                                                            \
        type _checked = &(fn);                                   \
        (void)(entry_ptr);                                       \
        (void)_checked;                                          \
    }                                                            \
    typedef char APP_CAT(_app_noop_t_, __COUNTER__)

#if ENABLE_HOOKS
/** @brief Registers an app-init callback identifier in `.app_init`. */
#define APP_ON_INIT(fn)                                         \
    static const app_init_fn_t APP_CAT(_app_init_, __COUNTER__) \
        APP_SECTION_ATTR(".app_init", OS_ALIGNOF(app_init_fn_t)) = &(fn)

/** @brief Registers an exit callback identifier for entry `app_<ident>` in `.app_exit`. */
#define ENTRY_ON_EXIT(ident, fn_ident)                                  \
    static const app_exit_hook_t APP_CAT(_app_exit_, __COUNTER__)       \
        APP_SECTION_ATTR(".app_exit", OS_ALIGNOF(app_exit_hook_t)) = {  \
            .entry = &app_##ident,                                      \
            .fn    = &(fn_ident),                                       \
    }

/** @brief Registers a broadcast event listener identifier in `.app_event`. */
#define APP_ON_EVENT(fn)                                          \
    static const app_event_fn_t APP_CAT(_app_event_, __COUNTER__) \
        APP_SECTION_ATTR(".app_event", OS_ALIGNOF(app_event_fn_t)) = &(fn)

/** @brief Registers a pre-sleep idle hook identifier in `.app_sleep`. */
#define APP_ON_SLEEP(fn)                                          \
    static const app_sleep_fn_t APP_CAT(_app_sleep_, __COUNTER__) \
        APP_SECTION_ATTR(".app_sleep", OS_ALIGNOF(app_sleep_fn_t)) = &(fn)

/** @brief Registers a post-wake idle hook identifier in `.app_wake`. */
#define APP_ON_WAKE(fn)                                         \
    static const app_wake_fn_t APP_CAT(_app_wake_, __COUNTER__) \
        APP_SECTION_ATTR(".app_wake", OS_ALIGNOF(app_wake_fn_t)) = &(fn)
#else
#define APP_ON_INIT(fn)               APP_HOOK_NOOP_1(app_init_fn_t, fn)
#define ENTRY_ON_EXIT(ident, fn)      APP_HOOK_NOOP_2(&app_##ident, void (*)(void), fn)
#define APP_ON_EVENT(fn)              APP_HOOK_NOOP_1(app_event_fn_t, fn)
#define APP_ON_SLEEP(fn)              APP_HOOK_NOOP_1(app_sleep_fn_t, fn)
#define APP_ON_WAKE(fn)               APP_HOOK_NOOP_1(app_wake_fn_t, fn)
#endif

/** @brief Convenience wrapper registering exit hook on primary `app_main`. */
#define APP_ON_EXIT(fn_ident) ENTRY_ON_EXIT(main, fn_ident)

/** @brief Finds an application descriptor by name (`NULL` if absent). */
const app_entry_t *app_find(const char *name) OS_NONNULL(1) OS_PURE;
/** @brief Enumerates all registered `.apps` entries into `out`. */
size_t             app_list(const app_entry_t **out, size_t max_count);
/** @brief Enumerates all launchable (`APP_ROLE_APP` with non-null entry) entries into `out`. */
size_t             app_list_launchable(const app_entry_t **out, size_t max_count);
/** @brief Spawns a registered application by name with optional `argc`/`argv`. */
OS_WARN_UNUSED int app_spawn(const char *name, int argc, char **argv, task_id_t *out_tid) OS_NONNULL(1);

#if ENABLE_HOOKS
/** @brief Dispatches an application broadcast event to `.app_event` listeners. */
int  app_broadcast_event(uint32_t event, void *data);
/** @brief Runs registered `.app_sleep` callbacks prior to idle wait. */
void app_notify_sleep(void);
/** @brief Runs registered `.app_wake` callbacks after idle wait. */
void app_notify_wake(void);
#else
static inline int app_broadcast_event(uint32_t event, void *data)
{
    (void)event;
    (void)data;
    return 0;
}
static inline void app_notify_sleep(void) {}
static inline void app_notify_wake(void) {}
#endif

#ifdef __cplusplus
}
#endif

#endif /* OS_APP_H */
