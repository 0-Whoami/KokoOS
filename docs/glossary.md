# Glossary

## app

A named program entry that KokoOS can start or expose as a command.
See `os/include/os/app.h` (`app_entry_t`).

## architecture

A CPU-specific implementation of KokoOS's task and interrupt contracts.
See `kernel/include/kernel/internal/arch.h`.

## architecture backend

The target-specific code that starts tasks, switches contexts, and manages interrupts.
See `kernel/include/kernel/internal/arch.h` (`arch_init`).

## ARMv7E-M

The ARM Cortex-M4/M7 target supported by KokoOS.
See `kernel/include/kernel/config.h` (`TARGET_ARMV7EM`).

## BASEPRI

An ARMv7E-M register that masks interrupts at or below a selected priority.
See `kernel/include/kernel/internal/arch.h` (`arch_irq_lock`).

## bss

The part of an image that holds zero-initialized data at runtime.
See `boards/host/sections.ld` (`.bss`).

## build target

A named Make command that builds, runs, tests, or analyzes an image.
See `Makefile` (`make all`).

## build variable

A Make value that selects tools, files, flags, or configuration.
See `Makefile` (`CONFIG_KEYS`).

## canary

A known value placed near a stack boundary to detect overwrite.
See `kernel/include/kernel/internal/arch.h` (`arch_stack_guard_init`).

## command

An application entry started on demand by name.
See `os/include/os/app.h` (`APP_ROLE_COMMAND`).

## command-line override

A Make variable value passed on the command line that replaces a board default.
See `Makefile` (`CONFIG_KEYS`).

## compile-time

A setting or check resolved while compiling rather than while running.
See `kernel/include/kernel/config.h`.

## condition variable

A synchronization object that lets a task wait until another task signals a change.
See `kernel/include/kernel/sync.h` (`cond_t`).

## CONFIG_KEYS

The list of configuration names written to generated `config.h`.
See `Makefile` (`CONFIG_KEYS`).

## context switch

The save-and-restore operation that moves CPU execution from one task to another.
See `kernel/include/kernel/internal/arch.h` (`arch_switch_context`).

## critical section

A short region where interrupts or signals are masked to protect shared state.
See `kernel/include/kernel/internal/arch.h` (`arch_irq_lock`).

## daemon

An application entry that starts automatically and keeps running.
See `os/include/os/app.h` (`APP_ROLE_DAEMON`).

## device

A named object that supplies open, read, write, close, and control callbacks.
See `os/include/os/device.h` (`device_t`).

## device driver

Code that connects a registered device name to its hardware operations.
See `os/include/os/device.h` (`file_ops_t`).

## Doxygen

A tool that creates API documentation from source comments.
See `Makefile` (`make docs`).

## driver callback

A function in a device operation table that handles one I/O operation.
See `os/include/os/device.h` (`file_ops_t`).

## dynamic task pool

A fixed set of task control blocks and stacks reused for dynamically created tasks.
See `kernel/include/kernel/config.h` (`MAX_DYNAMIC_TASKS`).

## embedded target

A board-based build that runs directly on microcontroller hardware.
See `kernel/include/kernel/config.h` (`TARGET_ARMV7EM`).

## errno

The active error code: per-task after scheduling starts when `ENABLE_TASK_ERRNO` is enabled, or shared otherwise.
See `kernel/src/task_errno.c` (`task_errno_location`).

## event flags

A 32-bit atomic bitmask used to signal and consume events.
See `os/include/os/event.h` (`event_flags_t`).

## exception frame

The saved CPU register set that an ARM exception uses to enter and leave a handler.
See `kernel/include/kernel/internal/arch.h` (`arch_stack_init`).

## file descriptor

A small integer that identifies an open device or standard I/O stream.
See `os/include/os/io.h` (`STDIN_FILENO`).

## FPU

Hardware that stores and processes floating-point registers.
See `kernel/include/kernel/config.h` (`HAS_FPU`).

## freestanding

A C environment without the usual hosted operating-system runtime.
See `lib/libc/include/string.h` (`os_memcpy`).

## hardware abstraction

A boundary that lets the OS use a common interface across different hardware.
See `kernel/include/kernel/internal/arch.h`.

## host target

A build that runs KokoOS as a Linux process using host system calls.
See `kernel/include/kernel/config.h` (`TARGET_HOST`).

## idle task

A dedicated task that runs when no user task is ready.
See `kernel/include/kernel/task_layout.h` (`task_t`).

## initcall

A boot-time function registered in a linker section for ordered startup.
See `os/include/os/init.h` (`init_call_t`).

## ioctl

A device-specific control operation identified by an encoded request value.
See `os/include/os/ioctl.h` (`IOCTL_CMD_SIZE`).

## IRQ

A hardware interrupt that can pause normal execution.
See `kernel/include/kernel/internal/arch.h` (`arch_irq_lock`).

## ISR

A function that handles a hardware interrupt.
See `kernel/include/kernel/task.h` (`sched_tick_isr`).

## kernel

The scheduler and architecture layer that manages tasks and CPU state.
See `kernel/include/kernel/task.h`.

## libc

The small freestanding C library provided for KokoOS applications.
See `lib/libc/include/stdio.h` (`os_printf`).

## linker script

A file that assigns sections to memory regions and defines boundary symbols.
See `boards/host/sections.ld`.

## linker section

A named region in an object file used to collect related data or functions.
See `os/include/os/init.h` (`INIT_SECTION_ATTR`).

## lock-free

An algorithm that makes progress without a mutex or other blocking lock.
See `os/include/os/spsc.h` (`SPSC_DEFINE`).

## MPU

An ARM memory protection unit that can enforce a no-access stack guard.
See `kernel/include/kernel/config.h` (`HAS_MPU`).

## mutex

A lock that lets one task own a shared resource at a time.
See `kernel/include/kernel/sync.h` (`mutex_t`).

## NOLOAD

A linker directive that reserves memory without loading initial contents.
See `boards/host/sections.ld` (`.bss.app_stacks`).

## one-shot

An application entry that starts once at boot and then exits.
See `os/include/os/app.h` (`APP_ROLE_ONESHOT`).

## PendSV

An ARM exception used to defer a task context switch until interrupt exit.
See `kernel/include/arch.h` (`arch_switch_context`).

## POSIX

A set of portable operating-system API conventions used by KokoOS wrappers.
See `kernel/include/kernel/sync.h`.

## priority

A number that ranks runnable tasks; lower values run first.
See `kernel/include/kernel/task_layout.h` (`task_t`).

## priority inheritance

A rule that temporarily raises a mutex owner's priority to help a waiting task.
See `kernel/include/kernel/sync.h` (`mutex_lock`).

## ready queue

A first-in, first-out list of tasks ready to run at one priority.
See `kernel/include/kernel/task.h` (`task_yield`).

## round-robin scheduling

A policy that rotates equal-priority tasks after their time slice.
See `kernel/include/kernel/config.h` (`SCHED_ROUND_ROBIN`).

## RTOS

A real-time operating system that schedules tasks and coordinates timing.
See `kernel/include/kernel/task.h`.

## scheduler

The kernel component that selects, blocks, wakes, and switches tasks.
See `kernel/include/kernel/task.h` (`sched_start`).

## SDK

The allowlisted public headers (`kernel/include/`, `os/include/`, `drivers/tty/include/`, `lib/libc/include/`, `lib/posix/include/`), generated `config.h`, `kokoos-sdk.mk`, linker script, and static libraries packaged by `make sdk` and validated by `make check-sdk` and `tests/sdk-consumer/`.
See `Makefile` (`make sdk`, `make components-list`).

## service

An application entry that supplies event or lifecycle hooks without a normal app stack.
See `os/include/os/app.h` (`SERVICE_DEFINE`).

## sleep hook

A callback invoked immediately before or after the idle task sleeps.
See `kernel/include/kernel/config.h` (`ENABLE_HOOKS`).

## sleep list

A list of sleeping tasks ordered by their wake deadline tick.
See `kernel/include/kernel/time.h` (`task_sleep_ticks`).

## SPSC

A queue with exactly one producer and one consumer.
See `os/include/os/spsc.h` (`SPSC_DEFINE`).

## stack frame

The saved register and local-data area associated with one task or function context.
See `kernel/include/kernel/internal/arch.h` (`arch_stack_init`).

## stack guard

A check that detects when a task stack overwrites its protected boundary.
See `kernel/include/arch.h` (`arch_stack_guard_check`).

## stack pointer

The CPU value that identifies the current top of a task's saved stack.
See `kernel/include/kernel/task_layout.h` (`task_t`).

## static allocation

Storage supplied by the caller instead of a runtime heap or dynamic task pool.
See `kernel/include/kernel/task.h` (`task_create_static`).

## _Static_assert

A C compile-time check that stops compilation when a condition is false.
See `kernel/include/kernel/config.h` (`MAX_TASKS`).

## submodule

A separate Git repository recorded inside another repository.
See `.gitmodules`.

## SysTick

The ARMv7E-M timer that advances KokoOS ticks.
See `kernel/include/kernel/internal/arch.h` (`arch_init`).

## task

A schedulable unit of execution with its own state, stack, and priority.
See `kernel/include/kernel/task_layout.h` (`task_t`).

## task slot

A fixed table entry that identifies one task or an unused task position.
See `kernel/include/kernel/task.h` (`TASK_NONE`).

## TCB

A task control block that stores a task's stack pointer, state, priority, and links.
See `kernel/include/kernel/task_layout.h` (`task_t`).

## tick

One unit of KokoOS time at the configured `TICK_HZ` rate.
See `kernel/include/kernel/config.h` (`TICK_HZ`).

## typed channel

A fixed-size message queue whose elements have a compile-time type.
See `os/include/os/ipc.h` (`MSG_CHANNEL_DEFINE`).

## UART

A serial hardware interface used by the KokoOS console.
See `drivers/tty/src/tty.c`.

## ucontext_t

A POSIX structure that stores a host task's machine context.
See `kernel/arch/host/src/arch.c`.

## wait queue

A FIFO list of tasks blocked until a synchronization event wakes them.
See `kernel/include/kernel/waitq.h` (`waitq_wait`).

## zero-heap

A design that uses fixed or caller-owned storage instead of heap allocation.
See `kernel/include/kernel/task.h` (`TASK_DEFINE`).
