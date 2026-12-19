# Codebase reading guide

This guide presents a dependency-aware path through KokoOS: build rules first,
then boot composition, kernel scheduling, architecture/board ports, I/O and
libraries, and applications.

## Phase 1: Build and configuration

| Order | Source | Focus |
|---:|---|---|
| 1 | `Makefile`, `mk/{select,config,toolchain,rules,sdk,check,extra}.mk` | Component selection, `config.h`, build orchestration |
| 2 | `kernel/module.mk`, `os/module.mk` | Component manifests and configuration defaults |
| 3 | `boards/host/board.mk`, `boards/host/sections.ld` | Host defaults and section layout |
| 4 | `boards/armv7em_qemu/board.mk`, `boards/armv7em_qemu/link.ld` | ARM defaults and memory map |
| 5 | `kernel/include/kernel/{config,config_check}.h` | Generated config import and `_Static_assert` validation |

## Phase 2: Reset and boot

| Order | Source | Focus |
|---:|---|---|
| 1 | `boards/armv7em_qemu/src/startup.c` | Reset handler, vector table, and `os_boot()` |
| 2 | `os/include/os/{init,app,compiler}.h` | Initcall/app registration macros and compile-time checks |
| 3 | `os/src/boot.c`, `os/src/os_priv.h` | `os_boot()`, `.init.*` table dispatch, app launch |
| 4 | `os/src/apps.c` | App discovery, `app_spawn()`, hooks, and events |

## Phase 3: Kernel core and optional modules

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/kernel/status.h`, `kernel/include/kernel/debug.h` | Unified `-Exxx` status codes and debug assertions |
| 2 | `kernel/include/kernel/{task,task_layout,time,waitq,sched}.h`, `kernel/src/{sched.c,sched_priv.h}` | Priority queues, 32-bit tickless deadlines, `.bss.tcbs.*` static tasks |
| 3 | `kernel/include/kernel/{sync,event}.h`, `kernel/src/{sync.c,event.c}` | Direct `mutex_t` (PI), `cond_t`, and blocking `event_t` |
| 4 | `kernel/src/{dyn_task.c,task_join.c,task_errno.c,stack_guard.c}` | Compile-time optional kernel modules |

## Phase 4: Architecture and board timers

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/kernel/arch.h`, `kernel/include/kernel/board.h` | CPU and board timer port contracts |
| 2 | `kernel/arch/host/include/{arch_inline,arch_hooks}.h`, `kernel/arch/host/src/{arch.c,context_x86_64.S}` | x86-64 / `ucontext_t` fibers, `CLOCK_MONOTONIC`, and fake-clock hooks |
| 3 | `kernel/arch/arm/armv7em/{src/arch.c,include/arch_inline.h,src/context.S}` | PendSV, BASEPRI, atomic `WFI`, FPU, MPU |
| 4 | `boards/armv7em_qemu/src/timer.c` | MPS2-AN386 CMSDK Dual-Timer 32-bit counter and one-shot compare |

## Phase 5: Devices, filesystems, and libc

| Order | Source | Focus |
|---:|---|---|
| 1 | `os/include/os/{device,io,ioctl}.h` | Device descriptors, native I/O, and ioctl encoding |
| 2 | `fs/devfs/src/devfs.c` | Bound `stdio_fds[0..2]` + `fd_table` and `-EBADF` checks |
| 3 | `drivers/tty/src/tty.c`, `boards/host/src/{tty_host.c,tty_host.h}` | Console `"tty0"` driver for UART and host |
| 4 | `lib/libc/src/{stdio.c,string.c,stdlib.c}` | Freestanding C library |

## Phase 6: Applications, IPC, and optional POSIX compatibility

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/kernel/{task,sync,status}.h` | Public native task, sleep, and direct sync APIs |
| 2 | `os/include/os/{spsc,event,ipc}.h` | Lock-free SPSC queues, event flags, and blocking typed channels |
| 3 | `os/include/os/app.hpp` | C++23 RAII wrappers |
| 4 | `lib/posix/include/{errno,fcntl,pthread,unistd}.h` | Header-only optional POSIX compatibility layer (`LIBS=posix`) |
| 5 | `apps/example/` | Example firmware app and C/C++ integration tests |

**Previous:** [Porting and hardware acceleration](../design/Porting-and-Hardware-Accel.md) |
**Back to:** [Documentation home](../README.md)
