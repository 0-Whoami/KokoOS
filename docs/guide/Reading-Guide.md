# Codebase reading guide

This guide presents a dependency-aware path through KokoOS: build rules first,
then boot composition, kernel scheduling, architecture/board ports, I/O and
libraries, and applications.

## Phase 1: Build and configuration

| Order | Source | Focus |
|---:|---|---|
| 1 | `Makefile`, `kernel/Makefile` | Component selection, `config.h`, app orchestration |
| 2 | `boards/common/toolchain.mk` | GCC/Clang toolchain flags and strict warnings |
| 3 | `boards/host/config.mk`, `boards/host/sections.ld` | Host defaults and section layout |
| 4 | `boards/armv7em_qemu/config.mk`, `boards/armv7em_qemu/memory.ld` | ARM defaults and memory map |
| 5 | `kernel/include/kernel_config.h`, `include/os_config.h` | Kernel vs OS/public defaults and `_Static_assert` checks |

## Phase 2: Reset and boot

| Order | Source | Focus |
|---:|---|---|
| 1 | `boards/armv7em_qemu/startup.c` | Reset handler, vector table, and `os_boot()` |
| 2 | `include/init.h`, `include/app.h` | Initcall and app descriptor registration macros |
| 3 | `os/boot.c`, `os/os_internal.h` | `os_boot()`, `task_storage_t` checks, initcall dispatch |
| 4 | `os/app_runtime.c` | App discovery, `app_spawn()`, hooks, and events |

## Phase 3: Kernel core and optional modules

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/kernel_status.h`, `kernel/include/kernel_debug.h` | Native kernel status codes and debug assertions |
| 2 | `kernel/include/sched.h`, `kernel/src/sched.c`, `kernel/src/sched_internal.h` | Core priority queues, 64-bit tickless deadlines, static tasks |
| 3 | `kernel/include/kernel_sync.h`, `kernel/modules/sync.c` | Native `mutex_t` (nested priority inheritance) and `cond_t` |
| 4 | `kernel/modules/dyn_task.c`, `kernel/modules/task_join.c`, `kernel/modules/task_errno.c`, `kernel/modules/stack_guard.c`, `kernel/modules/periodic_tick.c` | Compile-time optional kernel modules |
| 5 | `os/os_sync.c` | Opaque public `os_mutex_t` / `os_cond_t` bridge |

## Phase 4: Architecture and board timers

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/arch.h` | CPU and board timer port contract |
| 2 | `kernel/arch/host/arch.c`, `kernel/arch/host/host_test_hooks.h` | `ucontext_t` fibers, `CLOCK_MONOTONIC`, and fake-clock hooks |
| 3 | `kernel/arch/arm/armv7em/arch.c`, `kernel/arch/arm/armv7em/arch_inline.h`, `kernel/arch/arm/armv7em/context.S` | PendSV, BASEPRI, atomic `WFI`, FPU, MPU |
| 4 | `boards/armv7em_qemu/timer.c` | MPS2-AN386 CMSDK Dual-Timer 64-bit counter and one-shot compare |

## Phase 5: Devices, filesystems, and libc

| Order | Source | Focus |
|---:|---|---|
| 1 | `include/device.h`, `include/io.h`, `include/ioctl.h` | Device descriptors, native I/O, and ioctl encoding |
| 2 | `fs/file.c` | Descriptor table, `/dev/` lookup, and `-OS_EBADF` checks |
| 3 | `drivers/tty.c`, `drivers/tty_host.c`, `drivers/tty_host.h` | Console `"tty0"` driver for UART and host |
| 4 | `lib/libc/stdio.c`, `lib/libc/string.c`, `lib/libc/stdlib.c` | Freestanding C library |

## Phase 6: Applications, IPC, and optional POSIX compatibility

| Order | Source | Focus |
|---:|---|---|
| 1 | `include/task.h`, `include/sync.h`, `include/status.h` | Public native task, sleep, and sync APIs |
| 2 | `include/spsc.h`, `include/event.h`, `include/ipc.h` | Lock-free SPSC queues, event flags, and typed channels |
| 3 | `include/app.hpp` | C++23 RAII wrappers |
| 4 | `include/posix/` (`errno.h`, `fcntl.h`, `pthread.h`, `unistd.h`), `os/posix/` (`posix_pthread.c`, `posix_io.c`) | Optional POSIX compatibility service (`OS_SERVICES=posix`) |
| 5 | `apps/example/` | Example firmware app and C/C++ integration tests |

**Previous:** [Porting and hardware acceleration](../internals/Porting-and-Hardware-Accel.md) |
**Back to:** [Documentation home](../README.md)
