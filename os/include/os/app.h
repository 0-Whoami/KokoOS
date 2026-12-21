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

#ifndef UNIQUE_PRIORITIES
#define UNIQUE_PRIORITIES 0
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
    task_t         *tcb;        /**< Section-placed TCB in `.bss.tcbs.1` or `.bss.tcbs.pNN` (or `NULL`). */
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

#if UNIQUE_PRIORITIES
#define APP_PRIO_SEC_0   ".bss.tcbs.p00"
#define APP_PRIO_SEC_1   ".bss.tcbs.p01"
#define APP_PRIO_SEC_2   ".bss.tcbs.p02"
#define APP_PRIO_SEC_3   ".bss.tcbs.p03"
#define APP_PRIO_SEC_4   ".bss.tcbs.p04"
#define APP_PRIO_SEC_5   ".bss.tcbs.p05"
#define APP_PRIO_SEC_6   ".bss.tcbs.p06"
#define APP_PRIO_SEC_7   ".bss.tcbs.p07"
#define APP_PRIO_SEC_8   ".bss.tcbs.p08"
#define APP_PRIO_SEC_9   ".bss.tcbs.p09"
#define APP_PRIO_SEC_10  ".bss.tcbs.p10"
#define APP_PRIO_SEC_11  ".bss.tcbs.p11"
#define APP_PRIO_SEC_12  ".bss.tcbs.p12"
#define APP_PRIO_SEC_13  ".bss.tcbs.p13"
#define APP_PRIO_SEC_14  ".bss.tcbs.p14"
#define APP_PRIO_SEC_15  ".bss.tcbs.p15"
#define APP_PRIO_SEC_16  ".bss.tcbs.p16"
#define APP_PRIO_SEC_17  ".bss.tcbs.p17"
#define APP_PRIO_SEC_18  ".bss.tcbs.p18"
#define APP_PRIO_SEC_19  ".bss.tcbs.p19"
#define APP_PRIO_SEC_20  ".bss.tcbs.p20"
#define APP_PRIO_SEC_21  ".bss.tcbs.p21"
#define APP_PRIO_SEC_22  ".bss.tcbs.p22"
#define APP_PRIO_SEC_23  ".bss.tcbs.p23"
#define APP_PRIO_SEC_24  ".bss.tcbs.p24"
#define APP_PRIO_SEC_25  ".bss.tcbs.p25"
#define APP_PRIO_SEC_26  ".bss.tcbs.p26"
#define APP_PRIO_SEC_27  ".bss.tcbs.p27"
#define APP_PRIO_SEC_28  ".bss.tcbs.p28"
#define APP_PRIO_SEC_29  ".bss.tcbs.p29"
#define APP_PRIO_SEC_30  ".bss.tcbs.p30"
#define APP_PRIO_SEC_31  ".bss.tcbs.p31"

#define APP_PRIO_SEC_0u  APP_PRIO_SEC_0
#define APP_PRIO_SEC_1u  APP_PRIO_SEC_1
#define APP_PRIO_SEC_2u  APP_PRIO_SEC_2
#define APP_PRIO_SEC_3u  APP_PRIO_SEC_3
#define APP_PRIO_SEC_4u  APP_PRIO_SEC_4
#define APP_PRIO_SEC_5u  APP_PRIO_SEC_5
#define APP_PRIO_SEC_6u  APP_PRIO_SEC_6
#define APP_PRIO_SEC_7u  APP_PRIO_SEC_7
#define APP_PRIO_SEC_8u  APP_PRIO_SEC_8
#define APP_PRIO_SEC_9u  APP_PRIO_SEC_9
#define APP_PRIO_SEC_10u APP_PRIO_SEC_10
#define APP_PRIO_SEC_11u APP_PRIO_SEC_11
#define APP_PRIO_SEC_12u APP_PRIO_SEC_12
#define APP_PRIO_SEC_13u APP_PRIO_SEC_13
#define APP_PRIO_SEC_14u APP_PRIO_SEC_14
#define APP_PRIO_SEC_15u APP_PRIO_SEC_15
#define APP_PRIO_SEC_16u APP_PRIO_SEC_16
#define APP_PRIO_SEC_17u APP_PRIO_SEC_17
#define APP_PRIO_SEC_18u APP_PRIO_SEC_18
#define APP_PRIO_SEC_19u APP_PRIO_SEC_19
#define APP_PRIO_SEC_20u APP_PRIO_SEC_20
#define APP_PRIO_SEC_21u APP_PRIO_SEC_21
#define APP_PRIO_SEC_22u APP_PRIO_SEC_22
#define APP_PRIO_SEC_23u APP_PRIO_SEC_23
#define APP_PRIO_SEC_24u APP_PRIO_SEC_24
#define APP_PRIO_SEC_25u APP_PRIO_SEC_25
#define APP_PRIO_SEC_26u APP_PRIO_SEC_26
#define APP_PRIO_SEC_27u APP_PRIO_SEC_27
#define APP_PRIO_SEC_28u APP_PRIO_SEC_28
#define APP_PRIO_SEC_29u APP_PRIO_SEC_29
#define APP_PRIO_SEC_30u APP_PRIO_SEC_30
#define APP_PRIO_SEC_31u APP_PRIO_SEC_31

#define APP_PRIO_SLOT_0   prio_slot_00
#define APP_PRIO_SLOT_1   prio_slot_01
#define APP_PRIO_SLOT_2   prio_slot_02
#define APP_PRIO_SLOT_3   prio_slot_03
#define APP_PRIO_SLOT_4   prio_slot_04
#define APP_PRIO_SLOT_5   prio_slot_05
#define APP_PRIO_SLOT_6   prio_slot_06
#define APP_PRIO_SLOT_7   prio_slot_07
#define APP_PRIO_SLOT_8   prio_slot_08
#define APP_PRIO_SLOT_9   prio_slot_09
#define APP_PRIO_SLOT_10  prio_slot_10
#define APP_PRIO_SLOT_11  prio_slot_11
#define APP_PRIO_SLOT_12  prio_slot_12
#define APP_PRIO_SLOT_13  prio_slot_13
#define APP_PRIO_SLOT_14  prio_slot_14
#define APP_PRIO_SLOT_15  prio_slot_15
#define APP_PRIO_SLOT_16  prio_slot_16
#define APP_PRIO_SLOT_17  prio_slot_17
#define APP_PRIO_SLOT_18  prio_slot_18
#define APP_PRIO_SLOT_19  prio_slot_19
#define APP_PRIO_SLOT_20  prio_slot_20
#define APP_PRIO_SLOT_21  prio_slot_21
#define APP_PRIO_SLOT_22  prio_slot_22
#define APP_PRIO_SLOT_23  prio_slot_23
#define APP_PRIO_SLOT_24  prio_slot_24
#define APP_PRIO_SLOT_25  prio_slot_25
#define APP_PRIO_SLOT_26  prio_slot_26
#define APP_PRIO_SLOT_27  prio_slot_27
#define APP_PRIO_SLOT_28  prio_slot_28
#define APP_PRIO_SLOT_29  prio_slot_29
#define APP_PRIO_SLOT_30  prio_slot_30
#define APP_PRIO_SLOT_31  prio_slot_31

#define APP_PRIO_SLOT_0u  APP_PRIO_SLOT_0
#define APP_PRIO_SLOT_1u  APP_PRIO_SLOT_1
#define APP_PRIO_SLOT_2u  APP_PRIO_SLOT_2
#define APP_PRIO_SLOT_3u  APP_PRIO_SLOT_3
#define APP_PRIO_SLOT_4u  APP_PRIO_SLOT_4
#define APP_PRIO_SLOT_5u  APP_PRIO_SLOT_5
#define APP_PRIO_SLOT_6u  APP_PRIO_SLOT_6
#define APP_PRIO_SLOT_7u  APP_PRIO_SLOT_7
#define APP_PRIO_SLOT_8u  APP_PRIO_SLOT_8
#define APP_PRIO_SLOT_9u  APP_PRIO_SLOT_9
#define APP_PRIO_SLOT_10u APP_PRIO_SLOT_10
#define APP_PRIO_SLOT_11u APP_PRIO_SLOT_11
#define APP_PRIO_SLOT_12u APP_PRIO_SLOT_12
#define APP_PRIO_SLOT_13u APP_PRIO_SLOT_13
#define APP_PRIO_SLOT_14u APP_PRIO_SLOT_14
#define APP_PRIO_SLOT_15u APP_PRIO_SLOT_15
#define APP_PRIO_SLOT_16u APP_PRIO_SLOT_16
#define APP_PRIO_SLOT_17u APP_PRIO_SLOT_17
#define APP_PRIO_SLOT_18u APP_PRIO_SLOT_18
#define APP_PRIO_SLOT_19u APP_PRIO_SLOT_19
#define APP_PRIO_SLOT_20u APP_PRIO_SLOT_20
#define APP_PRIO_SLOT_21u APP_PRIO_SLOT_21
#define APP_PRIO_SLOT_22u APP_PRIO_SLOT_22
#define APP_PRIO_SLOT_23u APP_PRIO_SLOT_23
#define APP_PRIO_SLOT_24u APP_PRIO_SLOT_24
#define APP_PRIO_SLOT_25u APP_PRIO_SLOT_25
#define APP_PRIO_SLOT_26u APP_PRIO_SLOT_26
#define APP_PRIO_SLOT_27u APP_PRIO_SLOT_27
#define APP_PRIO_SLOT_28u APP_PRIO_SLOT_28
#define APP_PRIO_SLOT_29u APP_PRIO_SLOT_29
#define APP_PRIO_SLOT_30u APP_PRIO_SLOT_30
#define APP_PRIO_SLOT_31u APP_PRIO_SLOT_31

/** @brief Maps literal priority `0..31` (or `0u..31u`) to `.bss.tcbs.pNN`. */
#define APP_PRIO_SEC(p)  APP_CAT(APP_PRIO_SEC_, p)
/** @brief Maps literal priority `0..31` (or `0u..31u`) to link-unique `prio_slot_NN`. */
#define APP_PRIO_SLOT(p) APP_CAT(APP_PRIO_SLOT_, p)
/** @brief Emits a discarded 1-byte external marker rejecting duplicate priorities at link time. */
#define APP_PRIO_DECL(p)                                   \
    extern const uint8_t APP_PRIO_SLOT(p);                 \
    const uint8_t APP_PRIO_SLOT(p)                         \
        __attribute__((section(".discard.prio"), used)) = 0u;
#define APP_TCB_SEC(p) APP_PRIO_SEC(p)

#if MAX_PRIORITIES > 2
#if MAX_PRIORITIES == 32
#define APP_MAIN_PRIO 16
#elif MAX_PRIORITIES == 16
#define APP_MAIN_PRIO 8
#elif MAX_PRIORITIES == 8
#define APP_MAIN_PRIO 4
#elif MAX_PRIORITIES == 4
#define APP_MAIN_PRIO 2
#else
#define APP_MAIN_PRIO 1
#endif
#else
#define APP_MAIN_PRIO 0
#endif
#else
#define APP_PRIO_DECL(p)
#define APP_TCB_SEC(p) ".bss.tcbs.1"
#define APP_MAIN_PRIO  ((MAX_PRIORITIES > 2u) ? (MAX_PRIORITIES / 2u) : 0u)
#endif

/**
 * @brief Defines an executable application entry (`app_<ident>`) with a section-placed TCB.
 *
 * Uses `&(fn)` without emitting a prototype, rejecting `NULL`, `0`, and non-lvalues
 * at compile time while preserving `static` handlers. Link-time uniqueness is enforced
 * by the external anchor symbol `app_<ident>`. When `UNIQUE_PRIORITIES == 1`, `prio_val`
 * must be a decimal literal `0..31` (with optional `u` suffix); the TCB is placed in
 * `.bss.tcbs.pNN` and duplicate priorities fail link via `prio_slot_NN` in `.discard.prio`.
 *
 * @param ident       Unique C identifier suffix (`app_<ident>`).
 * @param name_str    Non-empty application name string literal.
 * @param fn          Entry function identifier (`int fn(int argc, char **argv)`).
 * @param roles_val   Role bitmask (`APP_ROLE_*`).
 * @param flags_val   Launch flag bitmask (`APP_FLAG_*`).
 * @param prio_val    Task priority (`0 <= prio < MAX_PRIORITIES - 1`; literal when `UNIQUE_PRIORITIES=1`).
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
    APP_PRIO_DECL(prio_val)                                                               \
    static task_t _app_tcb_##ident                                                        \
        APP_SECTION_ATTR(APP_TCB_SEC(prio_val), OS_ALIGNOF(task_t));                      \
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
#define APP_MAIN(name_str, fn)                                \
    APP_DEFINE(name_str, fn, APP_ROLE_ONESHOT | APP_ROLE_APP, \
               APP_MAIN_PRIO, DEFAULT_STACK_SIZE)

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
