# Codebase reading guide

This guide presents a dependency-aware path through KokoOS. Read the build
rules before the code they compile, then follow boot, kernel execution,
devices, applications, and portability.

The purpose is to reduce reverse-engineering. Each phase identifies the
interfaces, state, and source files needed to understand the next layer.

## Reading strategy

Use this sequence:

1. Read declarations before implementations.
2. Follow a single runtime path from entry to callback.
3. Record the state that each subsystem owns.
4. Check compile-time configuration before assuming a field or function exists.
5. Verify linker symbols and section placement when reading startup code.
6. Follow the return and error path, not only the success path.

Do not assume that every internal function is defined before its caller.
The project uses headers and forward declarations where a source file needs
them. Follow declarations to definitions.

## Phase 1: Build and configuration

Start with the build graph and target defaults.

| Order | Source | Focus |
|---:|---|---|
| 1 | `Makefile` | Source lists, configuration generation, archives, link rules |
| 2 | `boards/host/config.mk` | Host toolchain and defaults |
| 3 | `boards/armv7em_qemu/config.mk` | ARM toolchain, CPU flags, and defaults |
| 4 | `kernel/include/config_defaults.h` | Fallback values and assertions |
| 5 | `boards/*/sections.ld`, `memory.ld` | Memory and registration sections |

Trace one configuration key from command line to `config.h` and from
`config.h` to a conditional source path. For example, follow
`MAX_DYNAMIC_TASKS` into `sched.c`, `HAS_FPU` into `arch.c` and `context.S`,
and `MAX_FILES` into `fs/file.c`.

Checkpoint: explain how `make run` differs from `make qemu`, and why
`--whole-archive` is required for app sections.

## Phase 2: Reset and boot

Read target entry before `os_boot()`.

| Order | Source | Focus |
|---:|---|---|
| 1 | `boards/armv7em_qemu/startup.c` | Reset, `.data`, `.bss`, and `os_boot()` |
| 2 | `boards/armv7em_qemu/memory.ld` | Flash, RAM, load and run addresses |
| 3 | `usr/include/sys/init.h` | Initcall registration macros |
| 4 | `usr/include/sys/app.h` | App descriptor and registration macros |
| 5 | `init/main.c` | Initcall dispatch, app hooks, startup, and spawn |

Trace these state changes:

1. startup initializes RAM;
2. `sched_init()` creates idle state and architecture state;
3. initcall levels run in `.init_1`, `.init_2`, `.init_3`;
4. app init hooks run;
5. daemon and one-shot descriptors create tasks;
6. `sched_start()` enters the first task.

Checkpoint: identify every linker symbol used by `init/main.c` and explain
which script defines it.

## Phase 3: Kernel objects and scheduling

Read the public interface before the implementation.

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/sched.h` | `task_t`, states, APIs, and ownership |
| 2 | `kernel/src/sched.c` | Task tables, queues, sleep, exit, and join |
| 3 | `kernel/include/pthread.h` | Thread and synchronization ABI |
| 4 | `kernel/src/pthread.c` | Mutex, condition variable, and thread wrappers |
| 5 | `kernel/include/errno.h` | Task-local and shared errno |

Follow one task from creation through ready queue, running state, blocking,
wakeup, exit, and reap. Then follow a mutex acquisition through its waiter
queue and priority inheritance.

Checkpoint: explain why `pthread_mutex_lock()` rechecks the lock after wake,
and why a joinable dead task remains in `task_slots[]`.

## Phase 4: Architecture and context switching

Read the architecture interface before each backend.

| Order | Source | Focus |
|---:|---|---|
| 1 | `kernel/include/arch.h` | Required operations and contracts |
| 2 | `kernel/arch/host/arch.c` | Fiber contexts and monotonic time |
| 3 | `kernel/arch/arm/armv7em/arch.c` | SysTick, FPU, MPU, and stack guards |
| 4 | `kernel/arch/arm/armv7em/arch_inline.h` | BASEPRI and inline switching helpers |
| 5 | `kernel/arch/arm/armv7em/context.S` | Initial launch and PendSV |

Trace one context switch:

1. scheduler selects a task;
2. architecture switch or yield is requested;
3. outgoing registers are saved;
4. `sched_current_task` changes;
5. incoming registers are restored;
6. execution resumes at the saved PC.

Checkpoint: explain the difference between host synchronous switching and ARM
deferred PendSV switching.

## Phase 5: Devices and I/O

Start with the data contracts and then follow dispatch.

| Order | Source | Focus |
|---:|---|---|
| 1 | `usr/include/sys/device.h` | Device and operation-table ABI |
| 2 | `usr/include/sys/ioctl.h` | Request encoding |
| 3 | `fs/file.c` | Descriptor state and dispatch |
| 4 | `drivers/tty.c` | Console callbacks |
| 5 | `drivers/tty_host.c` | Host I/O backend |

Trace `open()` through name lookup, descriptor allocation, callback, and
storage. Then trace `write()` through descriptor resolution, access check,
callback, and errno translation.

Checkpoint: explain why `MAX_FILES == 0` has no descriptor table and how
descriptors 0-2 still reach `tty0`.

## Phase 6: Library and communication

Read the interfaces and their storage models.

| Order | Source | Focus |
|---|---|---|
| 1 | `lib/libc/stdio.c` | Formatter state and streaming |
| 2 | `lib/libc/string.c` | Memory operations and bare-metal aliases |
| 3 | `lib/libc/stdlib.c` | Integer conversion |
| 4 | `usr/include/sys/spsc.h` | Producer/consumer ownership |
| 5 | `usr/include/sys/event.h` | Event and wait-group models |
| 6 | `usr/include/sys/ipc.h` | Typed channel composition |

Checkpoint: identify every heap dependency in the library path and explain
which operations are zero-heap.

## Phase 7: Applications and standalone SDK

Finish with app registration and its host compatibility runtime.

| Order | Source | Focus |
|---|---|---|
| 1 | `apps/template/src/main.c` | Entry, hooks, IPC, I/O, and spawn example |
| 2 | `apps/template/Makefile` | Integrated and standalone build modes |
| 3 | `apps/template/sdk/standalone.c` | Host runtime and section discovery |
| 4 | `apps/template/sdk/standalone.ld` | Host section boundaries |
| 5 | `usr/include/sys/app.h`, `usr/include/sys/app.hpp` | C and C++ interfaces |

Trace one descriptor from macro expansion through `.apps`, boot startup,
entry runner, exit hooks, and task exit.

Checkpoint: explain which parts of the standalone runtime are compatibility
code and which parts are the real KokoOS kernel.

## Phase 8: Tests and benchmarks

Read tests after understanding the implementation they exercise.

| Area | Sources |
|---|---|
| Kernel scheduler | `kernel/tests/` |
| OS and libc behavior | `tools/bench_os.c`, app tests |
| SDK ABI and APIs | `apps/template/tests/` |
| Build integration | root `Makefile` and app Makefiles |

Use tests to confirm edge behavior, but do not treat a passing test as proof
that an undocumented branch is correct. Read the implementation and test
fixtures together.

## Source map

| Goal | Start here |
|---|---|
| Change boot or app startup | `init/main.c`, `usr/include/sys/app.h` |
| Add configuration | `Makefile`, board `config.mk`, `config_defaults.h` |
| Add a device | `usr/include/sys/device.h`, `fs/file.c`, `drivers/` |
| Debug scheduling | `kernel/src/sched.c`, architecture backend |
| Add a CPU architecture | `kernel/include/arch.h`, `kernel/arch/` |
| Understand app spawn | `init/main.c`, `usr/include/sys/app.h` |
| Analyze stack use | `Makefile`, `tools/stack_usage.py` |

**Previous:** [Porting and hardware acceleration](../internals/Porting-and-Hardware-Accel.md) |
**Back to:** [Documentation home](../README.md)
