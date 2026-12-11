
# Chapter 7: Codebase Reading Guide

This chapter gives you a structured, top-to-bottom path for reading and understanding **KokoOS**. Because the codebase enforces flow-of-execution order (`AGENTS.md`), you can read each `.c` file straight down without jumping back and forth.


## Reading Rules (`AGENTS.md`)


1. **Top-down reading**: Internal `static` helpers are defined _before_ their callers, with no internal forward declarations.
2. **Compile-time resolution**: Feature flags and pool sizes (`#if`, `_Static_assert`) are resolved in `config.h` and `kernel/include/config_defaults.h`.
3. **Strict layer isolation**: `kernel/` never includes `usr/include/`, `fs/`, `drivers/`, `init/`, or `apps/`.

---

## Phase 1: Build System & Compile-Time Config

Start here to see how targets, headers, and ELF sections are wired together.

| Order | File                                                        | What to Look For                                                                                                                                                                                                                                                                                             |
| ----- | ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| 1     | `Makefile`                                                  | `CONFIG_KEYS` (30 keys) -> `config.h` generation; `size` target; isolated include paths (`KRN_FLAGS` for `kernel/`, `INC_FLAGS` for OS/apps, `HAL_CFLAGS` for host HAL); `APP_RULE` and `objcopy --redefine-sym main=app_<name>_main`; `-Wl,--whole-archive` linking of apps and `libos.a`.               |
| 2     | `boards/host/config.mk` & `boards/armv7em_qemu/config.mk`   | Board toolchain (`CC`, `CFLAGS`, `LDFLAGS`, `LDSCRIPT`, `SIZE`) and `?=` defaults for all 30 `CONFIG_KEYS`.                                                                                                                                                                                                  |
| 3     | `boards/host/sections.ld` & `boards/armv7em_qemu/memory.ld` | `KEEP()` and `__start_*` / `__stop_*` boundaries for `.init_1..3`, `.devices`, `.apps`, `.app_init`, `.app_exit`, `.app_event`, `.app_sleep`, `.app_wake`, `.bss.app_tcbs`, and `.bss.app_stacks`. |
| 4     | `kernel/include/config_defaults.h`                          | Fallback defaults when `config.h` is absent, plus `_Static_assert` checks (`MAX_PRIORITIES` in `[2, 32]`, `MAX_TASKS` in `[2, 254]`, `MAX_DYNAMIC_TASKS` in `[0, MAX_TASKS - 1]`, `TICK_HZ >= 1`, `DEFAULT_STACK_SIZE >= 512`, `IDLE_STACK_SIZE >= 256`, `!(HAS_MPU && TARGET_HOST)`, `MAX_SPAWN_SLOTS >= 0`, `KERNEL_IRQ_PRIO` in `[0x10, 0xE0]` 4-bit aligned). |

**Checkpoint:** You should understand how a `make` CLI override becomes a `#define` in `config.h` and why `--whole-archive` is required for `.apps`, `.app_*`, and `.devices`.

---

## Phase 2: Boot Sequence & Linker-Section Discovery

Trace how the system boots from reset/`main` into the scheduler without any hardcoded app or driver tables.

5. **`boards/armv7em_qemu/startup.c`** — `isr_vector` (`_estack`, `Reset_Handler`, weak `MemManage_Handler`, `PendSV_Handler`, `SysTick_Handler`) and `Reset_Handler` (copies `.data`, zeros `.bss`, calls `os_boot()`).
6. **`usr/include/sys/init.h`** — `INIT_ARCH` (`.init_1`), `INIT_DRIVER` (`.init_2`), `INIT_FS` (`.init_3`).
7. **`usr/include/sys/app.h` & `usr/include/sys/app.hpp`** — Compact `app_entry_t`, `APP_ROLE_*` bitmasks (including `APP_ROLE_APP`), `APP_STACK_ALIGN` (`32` when `HAS_MPU`, else `16`), `ENTRY_DEFINE*` / `APP_DEFINE*` (emitting `.bss.app_tcbs`, `.bss.app_stacks`, `.apps`), `SERVICE_DEFINE*` (zero `.bss` descriptor), opt-in `APP_ON_INIT`/`APP_ON_EXIT`/`ENTRY_ON_EXIT`/`APP_ON_EVENT`/`APP_ON_SLEEP`/`APP_ON_WAKE` hooks, `app_list_launchable()`, and C++23 `os::*` wrappers.
8. **`init/main.c`** — `os_boot()` execution order:
   1. `sched_init()`
   2. `run_init_range()` for `.init_1`, `.init_2`, `.init_3`
   3. `.app_init` hooks (`#if ENABLE_APP_HOOKS`)
   4. `sched_task_create_static()` for `APP_ROLE_DAEMON | APP_ROLE_ONESHOT` entries with non-NULL `entry`/`tcb`/`stack`
   5. `sched_start()`
      Also inspect `boot_entry_runner()`, `spawn_entry_runner()`, `run_exit_hooks()`, `list_apps()`, `app_list_launchable()`, `app_spawn()` (`spawn_slots[MAX_SPAWN_SLOTS]`), `app_broadcast_event()`, and `sched_on_sleep_enter()` / `sched_on_sleep_exit()`.

**Checkpoint:** You should be able to trace every function that executes between power-on (or `./build/host/os`) and the first user thread running.

---

## Phase 3: Kernel Core (`kernel/` Submodule)

Read the kernel in interface-then-implementation order:

1. **`kernel/include/arch.h`** — The HAL contract (`arch_init`, `arch_stack_init`, `arch_start_first_task`, `arch_switch_context`, `arch_yield`, `arch_prepare_next_task`, `arch_irq_lock`/`unlock`, `arch_idle_sleep`, `arch_tick_now`, plus `arch_stack_guard_*` and `arch_mpu_set_stack_guard`).
2. **`kernel/include/sched.h` & `kernel/src/sched.c`** — Compact `task_t` (`_Static_assert(offsetof(task_t, stack_ptr) == 0)`, `uint8_t` slot indices, `TASK_NONE = 0xFFu`, optional `stack_base`, `arg`/`exit_value` union), `task_slots[MAX_TASKS]`, `idle_task` + `idle_stack[IDLE_STACK_SIZE]`, opt-in `dyn_tasks[MAX_DYNAMIC_TASKS]` + `default_stacks[][]`, `sched_task_create_static()`, `sched_task()`, 32-bit `ready_mask` O(1) scheduler (`0` = highest, `MAX_PRIORITIES - 1` = idle), tickless delta sleep list, wait queues (`sched_wait_*`), `sched_tick_isr()`, `sched_set_priority()`, `sched_on_stack_overflow()`, and `arch_prepare_next_task()`.
3. **`kernel/include/pthread.h` & `kernel/src/pthread.c`** — `pthread_create`, `pthread_join` (`ENABLE_TASK_JOIN`), `pthread_detach`, 5-byte `pthread_mutex_t` (`MUTEX_PRIORITY_INHERIT`), and 2-byte `pthread_cond_t` (`ENABLE_CONDVAR`).
4. **`kernel/include/errno.h`** — Per-task `errno` via `(*errno_location())` (`ENABLE_TASK_ERRNO`).
5. **`kernel/include/accel.h`** — Compile-time `HAS_CRC`, `HAS_DMA`, and `HAS_DSP` (`smlad`) vs. scalar fallbacks.
6. **Architecture Backends**:
   - `kernel/arch/host/arch.c` — Linux host simulation using `<ucontext.h>` and monotonic clock syscalls.
   - `kernel/arch/arm/armv7em/arch.c` & `kernel/arch/arm/armv7em/context.S` — Cortex-M4 SysTick, `BASEPRI` (`KERNEL_IRQ_PRIO`), MPU region-7 guard (`HAS_MPU`), `0xA5A55A5Au` stack canary (`ENABLE_STACK_GUARD`), and `PendSV_Handler` (inline fast-path vs. `arch_prepare_next_task()`).
7. **`kernel/tests/test_kernel.c`** — Standalone verification of task creation, static TCBs, priority preemption, mutex priority inheritance, condvars, and sleep/wake.

  **Checkpoint:** You should understand how a `pthread_mutex_lock` blocks a task on a wait queue, boosts the owner's priority if `MUTEX_PRIORITY_INHERIT=1`, and triggers a reschedule.

---

## Phase 4: VFS, Device Drivers, IPC & Freestanding Libc

5. **`usr/include/sys/device.h` & `usr/include/sys/ioctl.h`** — `file_ops_t`, `device_t`, `DEVICE_DEFINE` / `DEVICE_DEFINE_WITH_OPS` / `DEVICE_DEFINE_SIMPLE` / `DEVICE_OPS`, and `IOCTL_*` / `ioctl_call`.
6. **`fs/file.c`** — `fs_init()` (`INIT_FS`) binding fd `0..2` to `"tty0"`, static `fd_table[MAX_FILES]` vs. `MAX_FILES == 0` zero-RAM mode, `sys_open`/`sys_read`/`sys_write`/`sys_close`/`sys_ioctl`, `sys_sleep`/`sys_usleep`, and `!TARGET_HOST` symbol aliases.
7. **`drivers/tty.c` & `drivers/tty_host.c`** — `/dev/tty0` driver using `DEVICE_DEFINE_SIMPLE` (host `SYS_read`/`SYS_write` bridge vs. ARM `UART0_DR`/`UART0_FR`).
8. **`usr/include/{unistd.h,fcntl.h,stdio.h,stdlib.h,string.h}` & `lib/libc/`** — Zero-heap `os_memcpy`, `os_vsnprintf` (`ENABLE_PRINTF_64`), `os_strtol`, etc.
9. **`usr/include/sys/{spsc.h,event.h,ipc.h}`** — Compile-time typed SPSC rings (`SPSC_DEFINE`, `spsc_ring_t`), 4-byte `event_flags_t` / 12-byte `event_wait_group_t`, and `MSG_CHANNEL_DEFINE` / `MSG_COND_CHANNEL_DEFINE`.

**Checkpoint:** You should know how `printf(...)` in an app reaches `STDOUT_FILENO` -> `sys_write(1, ...)` -> `tty_write()` -> `UART0_DR` (ARM) or `SYS_write` (host).

---

## Phase 5: Applications & Standalone SDK

3. **`apps/template/Makefile` & `apps/template/sdk/standalone.{c,ld}`** — How `STANDALONE=0` (OS build) vs. `STANDALONE=1` (standalone host build with `ucontext` threads, 5B mutex / 2B condvar ABI, weak section boundaries, and optional `standalone.ld`) works.
4. **`usr/include/sys/app.h` & `usr/include/sys/app.hpp`** — Authoritative C23 and C++23 entry, hook, RAII, and IPC definitions.

---

## Quick Lookup: "Where Do I Look If..."

| Goal                                   | Start Reading Here                                                                            |
| -------------------------------------- | --------------------------------------------------------------------------------------------- |
| Change boot order or app auto-start    | `init/main.c` (`os_boot`)                                                                     |
| Add a new `config.h` compile-time flag | `Makefile` (`CONFIG_KEYS`), `boards/*/config.mk`, `kernel/include/config_defaults.h`          |
| Add a `/dev/*` device driver           | `drivers/tty.c`, `usr/include/sys/device.h`, `fs/file.c`                                      |
| Debug task switching or priorities     | `kernel/src/sched.c`, `kernel/arch/*/arch.c`, `kernel/tests/test_kernel.c`                    |
| Understand mutex/condvar blocking      | `kernel/src/pthread.c`, `kernel/src/sched.c` (`sched_wait_*`)                                 |
| Port to a new MCU or board             | `kernel/include/arch.h`, `boards/armv7em_qemu/`, [Chapter 6](../internals/Porting-and-Hardware-Accel.md) |

---

**Previous:** [Chapter 6: Porting & Hardware Acceleration](../internals/Porting-and-Hardware-Accel.md) | **Back to:** [Docs Home](../README.md)
