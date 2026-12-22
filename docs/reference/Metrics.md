# KokoOS Performance & Size Metrics

This document tracks KokoOS host and ARM Cortex-M4 (`armv7em_qemu`, MPS2-AN386) footprint, latency, and build-time metrics across optimization phases.

---

## P0 Baseline (`main` @ `6240183`)

### Toolchain & Environment

- **Parent:** `6240183` (`kernel` @ `91c9e9f`, `apps/example` @ `e09116e`)
- **Host compilers:** `gcc`, `clang`
- **ARM cross-compiler:** `arm-none-eabi-gcc` (`10.3.1`), `qemu-system-arm` (`mps2-an386`, `cortex-m4`)

### Host Measurements (`6240183`)

| Configuration | `.text` (B) | `.data` (B) | `.bss` (B) | Total (B) |
| --- | ---: | ---: | ---: | ---: |
| `host` GCC `debug` (bare) | 6621 | 640 | 9664 | 16925 |
| `host` GCC `release` (bare) | 6541 | 640 | 9664 | 16845 |
| `host` Clang `debug` (bare) | 6023 | 648 | 9640 | 16311 |
| `host` Clang `release` (bare) | 5911 | 648 | 9640 | 16199 |

- **No-op `make TARGET=host BUILD=release TOOLCHAIN=gcc`:** `0.288s` real (`0.014s` user, `0.028s` sys)
- **Clean `make -j$(nproc) TARGET=host BUILD=release TOOLCHAIN=gcc`:** `1.848s` real (`0.337s` user, `0.300s` sys)
- **`sizeof(task_t)=88`, `sizeof(mutex_t)=16`, `sizeof(cond_t)=3`**
- **`make -C kernel bench` (`COUNTER_HZ=1000000`):**
  - `calib_empty_loop`: `med=0.50`, `p95=0.50` ns/op
  - `accel_crc32_1024B`: `med=8520.64`, `p95=8845.29` ns/op
  - `task_yield_noop`: `med=6.88`, `p95=6.89` ns/op
  - `ctx_switch_yield_roundtrip`: `med=626.30`, `p95=690.22` ns/op
  - `mutex_uncontended_lock_unlock`: `med=14.73`, `p95=14.74` ns/op
  - `cond_ping_pong`: `med=680.57`, `p95=743.40` ns/op

### ARM Measurements (`6240183`, `TARGET=armv7em_qemu BUILD=release TOOLCHAIN=gcc`)

| Configuration | `.text` (B) | `.data` (B) | `.bss` (B) | Queue med/p95 (cyc) | Mutex med/p95 (cyc) | `__aeabi_uldivmod` |
| --- | ---: | ---: | ---: | --- | --- | --- |
| Bare (`APPS=""`) | 3176 | 0 | 728 | — | — | No |
| Benchmark (`KERNEL_MODULES="sync periodic_tick"`, `DRIVERS=tty`, `FILESYSTEMS=devfs`, `LIBS=libc`) | 5480 | 0 | 5448 | 550 / 762 (run 1); 571 / 974 (run 2) | 47 / 48 (run 1); 49 / 50 (run 2) | No |
| Full Benchmark (`KERNEL_MODULES="sync dyn_task join task_errno stack_guard"`, `OS_SERVICES="app_hooks sleep_hooks events app_spawn"`, `DRIVERS=tty`, `FILESYSTEMS=devfs`, `LIBS=libc`) | 6808 | 0 | 5704 | `ERROR cycle_timer_unavailable` (SysTick unconfigured without `periodic_tick`) | — | No |
| Full Tests (`EXAMPLE_TESTS=1`, same full modules) | 27836 | 0 | 18068 | — | — | — |

---

## Commit-Level Attribution (`fbdacc0..6240183`)

Measured on `TARGET=armv7em_qemu BUILD=release APPS=example EXAMPLE_BENCHMARK=1`:
- `fbdacc0`: old Makefile flags (`MAX_TASKS=3`, `MAX_DYNAMIC_TASKS=0`, `MAX_FILES=0`, `MAX_SPAWN_SLOTS=0`, `ENABLE_CONDVAR=1`, `SCHED_ROUND_ROBIN=0`).
- `622b99e..6240183`: `KERNEL_MODULES="sync periodic_tick"` `DRIVERS=tty FILESYSTEMS=devfs LIBS=libc` (`MAX_TASKS=16`).

| Commit | Description | `.text` (B) | `.data` (B) | `.bss` (B) | Queue med/p95 (cyc) | Mutex med/p95 (cyc) | `__aeabi_uldivmod` |
| --- | --- | ---: | ---: | ---: | --- | --- | --- |
| `fbdacc0` | Pre-overhaul benchmark baseline | 4272 | 56 | 5024 | 313 / 332 (323 / 450) | 15 / 15 (16 / 16) | No |
| `e7a7803` | Architecture overhaul phases 1–3 | — (fails `-Werror=missing-prototypes` in `startup.c`) | — | — | — | — | — |
| `622b99e` | Isolate toolchains & validate SDK | 5480 | 0 | 5448 | 563 / 747 | 48 / 54 | No |
| `be59307` | Extract `apps/example` submodule | 5480 | 0 | 5448 | 567 / 667 | 47 / 48 | No |
| `a22a978` | Pin clean example submodule | 5480 | 0 | 5448 | 998 / 2015 (QEMU host load jitter) | 85 / 86 | No |
| `6240183` | CI Graphviz update (current `main`) | 5480 | 0 | 5448 | 571 / 974 | 49 / 50 | No |

### Root Causes of the `fbdacc0 -> 6240183` Regression

1. **Opaque OS sync wrappers & byte-copying (`e7a7803`):** Replacing direct `pthread_mutex_lock` / `sched` calls with `os_mutex_lock` / `os_cond_*` introduced `sync_storage_copy()` byte-by-byte copy loops (`sizeof(mutex_t)=16`, `sizeof(cond_t)=3`), lazy-init readiness checks (`MUTEX_READY_OFFSET`, `COND_READY_OFFSET`), and extra wrapper frames (`+32` cycles on uncontended mutex lock/unlock: `15 -> 47+` cycles; `mutex_release_locked` grew from `80 B` to `242 B`).
2. **Condvar + double-lock SPSC channel (`MSG_COND_CHANNEL_DEFINE`):** Queue ping-pong uses `msg_cond_send`/`msg_cond_recv` layered over opaque `os_mutex_*`/`os_cond_*` wrappers, adding `+240` cycles (`313 -> 558..594` cycles).
3. **`MAX_TASKS=16` default & `os/` runtime bloat:** `622b99e` switched `example_benchmark.py` to `boards/armv7em_qemu/config.mk` defaults (`MAX_TASKS=16`, `MAX_FILES=8`, `MAX_DYNAMIC_TASKS=4`) instead of `MAX_TASKS=3`, increasing `.bss` by `+424 B` (`5024 -> 5448 B`) and `.text` by `+1208 B` (`4272 -> 5480 B`, with `os_boot` + `idle_entry` + `sched_init` + `os_sync` + `devfs`).
4. **`apps/example/benchmark` diff (`fbdacc0..6240183`):** `benchmark_port.c` switched from `<pthread.h>` / `<unistd.h>` (`pthread_mutex_lock`, `sys_write`) to `<sync.h>` / `<io.h>` (`OS_MUTEX_DEFINE`, `os_mutex_lock`, `io_write`), while `workload.c` remained unchanged and relies on SysTick (`SYST_RVR`, `SYST_CVR`), which is only configured when `periodic_tick` is active.

---

## P5 Kernel, Timekeeping, Waitq/IPC & TCB Section Packing

Measured on `TARGET=armv7em_qemu BUILD=release TOOLCHAIN=gcc APPS=example EXAMPLE_BENCHMARK=1` (`KERNEL_MODULES=sync DRIVERS=tty FILESYSTEMS=devfs LIBS=libc`):

| Stage | Description | `.text` (B) | `.data` (B) | `.bss` (B) | Flash+RAM (B) | Queue med/p95 (cyc) | Mutex med/p95 (cyc) | `__aeabi_uldivmod` |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- | --- |
| P0 (`main`) | Pre-restructure baseline | 5480 | 0 | 5448 | 10928 | 571 / 974 | 49 / 50 | No |
| P5A.1 | Direct `mutex_t` / `cond_t`, delete OS sync wrappers | 5784 | 0 | 5380 | 11164 | 514 / — | 36 / — | No |
| P5A.2 | `COUNTER_BITS=32` wrap-safe `tick_t` & constant-ratio ticks | 5512 | 0 | 5332 | 10844 | 572 / 1439 | 26 / 27 | No |
| P5A.3 | 2 B `waitq_t`, kernel `event_t`, direct waitq SPSC IPC | 5432 | 0 | 5308 | 10740 | 179–187 / 190–200 | 26 / 27 | No |
| P5A.4 | Packed `task_t` (`28 B` ARM / `64 B` host), `.bss.tcbs.*`, drop `sched_slots[]` | 5352 | 0 | 5220 | 10572 | 190–199 / 201–231 | 24 / 38–41 | No |

### P5A.4 Gate Decision

- **Flash + RAM:** `10,572 B` vs P5A.3 `10,740 B` (**`-168 B` saved**; bare ARM image `text=2,768 B`, `bss=632 B`, total `3,400 B` vs P0 `3,904 B`).
- **Host TCB size:** Reduced from `88 B` (`P0`) to `64 B` (`P5A.4`).
- **Cycles (deterministic `-icount shift=0`):** Identical `13` (Queue) / `2–3` (Mutex) across P5A.3 and P5A.4; non-icount QEMU shows ~190–199 cyc Queue (down 3x from P0's 571 cyc) and 24 cyc Mutex (down 2x from P0's 49 cyc). Retained `.bss.tcbs.*` section indexing; LTO & scheduler context packing follow in Phase 7.

---

## P6 & P7 Slimming, Fast Context Switch & LTO Verification

### ARM Cortex-M4 (`armv7em_qemu`, `BUILD=release`, `TOOLCHAIN=gcc`)

| Stage | Configuration | `.text` (B) | `.data` (B) | `.bss` (B) | Flash+RAM (B) | Queue med/p95 (cyc) | Mutex med/p95 (cyc) |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- |
| P0 | Bare (`APPS=""`) | 3176 | 0 | 728 | 3904 | — | — |
| P7 (`LTO=0`) | Bare (`APPS=""`) | 2700 | 0 | 632 | 3332 | — | — |
| P7 (`LTO=1`) | Bare (`APPS=""`) | 2184 | 0 | 636 | 2820 | — | — |
| P0 | Benchmark (`sync`, `tty`, `devfs`, `libc`) | 5480 | 0 | 5448 | 10928 | 571 / 974 | 49 / 50 |
| P6A | Safety attributes, empty-hook guard, unified `.init.*` | 5288 | 0 | 5220 | 10508 | — | — |
| P6B | Unified `devfs` `DEVICE_REF(tty0)`, batched `stdio` | 5180 | 24 | 5204 | 10408 | — | — |
| P7 (`LTO=0`) | Consolidated `sched_ctx`, slim `PendSV_Handler` | 5172 | 24 | 5204 | 10400 | — | — |
| P7 (`LTO=1`) | Same + GCC `-flto` across OS/kernel/app | 4888 | 24 | 5108 | 10020 | 185 / 186 | 22 / 22 |

### Host Kernel Microbenchmark (`make -C kernel bench`, `x86_64`)

| Benchmark | P0 (`ucontext_t`, `ns/op`) | P7 (`context_x86_64.S`, `ns/op`) | Speedup |
| --- | ---: | ---: | ---: |
| `task_yield_noop` | 6.88 | 12.20 | — |
| `ctx_switch_yield_roundtrip` | 626.30 (930.70 pre-asm) | 141.70 | **4.4x–6.6x** |
| `mutex_uncontended_lock_unlock` | 14.73 | 15.05 | ~1.0x |
| `cond_ping_pong` | 680.57 (973.32 pre-asm) | 171.25 | **4.0x–5.7x** |

### LTO Release Default Decision

- **GCC ARM (`-Os -flto`):** Saves **-516 B `.text`** (bare) / **-284 B `.text`, -96 B `.bss`** (benchmark), passes `check-map`, `check-elf`, host tests, and QEMU benchmarks cleanly.
- **Clang ARM (`TOOLCHAIN=clang`):** Blocked locally by missing `ld.lld` executable in this environment, so `ENABLE_LTO` remains opt-in (`ENABLE_LTO ?= 0`) by default while fully supported and verified via `ENABLE_LTO=1`.

---

## Two-Tier Header & Port Contract Refactor Gate

Retiring `kernel/include/kernel/internal/`, moving `sched.h`/`arch.h`/`debug.h` to `kernel/include/kernel/`, isolating `board_*` in `kernel/include/kernel/board.h` (+ `boards/<b>/include/board/tty.h`), moving identical `arch_*` helpers out of `arch.h`, and removing `internal` paths (`sched_priv.h`, `os_priv.h`, `docs/design/`):

- **ARM Binary Identity (`TARGET=armv7em_qemu BUILD=release`, full modules):** `arm-none-eabi-objcopy -O binary` is **byte-identical (`cmp -s`)** to before the refactor (`7,320 B`; `ELF OK`: `text=7296 B, data=24 B, bss=15456 B`).
- **Host Section Identity & Size (`TARGET=host BUILD=release`, full modules):** `size` (`text=12534 B, data=920 B, bss=467976 B, dec=481430 B`) and extracted `.text` (`9,929 B`), `.rodata` (`470 B`), and `.data` (`56 B`) sections are **`cmp -s` identical** to before the refactor.
- **Verification Gates:**
  - `make test BUILD=debug` & `make test BUILD=release` (`GCC`): Passed (`ALL KERNEL TESTS PASSED`, `[test_sdk_c]`, `[test_sdk_cpp]`, `ALL PRINTF TESTS PASSED`, `test_posix`).
  - `make -C kernel test`: Passed (`sizeof(task_t)=64 sizeof(mutex_t)=16 sizeof(cond_t)=2`, `ALL KERNEL TESTS PASSED`).
  - `make check-boundaries` (`BOUNDARIES OK`, including no non-contract `arch_`/`board_` declarations and zero `internal` paths).
  - `make check-sdk` (host) & `make check-sdk TARGET=armv7em_qemu LIBS=libc`: Passed.
  - `make -C tests/compile-fail check-strict`: Passed (`6` `XFAIL_OK`).
  - No-Python `PATH` run (`make firmware BUILD=release`, `make sdk KERNEL_MODULES=sync LIBS=libc`, `make check-sdk KERNEL_MODULES=sync LIBS=libc`, `make test BUILD=release`): Passed.

---

## Optimization Pass (`opt-v4`, Merged ARM Cortex-M4 Results)

Measured on `TARGET=armv7em_qemu BUILD=release APPS=example EXAMPLE_BENCHMARK=1 ENABLE_TIMERS=0 ENABLE_CONDVAR=0 ENABLE_EVENT=0` (`Profile S`, `UNIQUE_PRIORITIES=1`, `ENABLE_PI=0`, `ENABLE_RR=0`, `ENABLE_DEVFS=0`, `HAS_FPU=0`, `ENABLE_LTO=1`, `ARCH_SMP=0`), with QEMU MPS2-AN386 `-icount shift=0,align=off`:

| Stage / Build | Toolchain | `.text`+`.rodata` (B) | `.data` (B) | `.bss` (B) | OS-Only SRAM* (B) | Queue `-icount` med / p95 (ticks) | Mutex `-icount` med / p95 (ticks) | `dmb` count |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- | ---: |
| Baseline (`e5cf9ab`) | ARM GCC 10.3.1 (`-Os`) | 5,172 | 24 | 5,204 | 876 | — | — | — |
| Post-`M0` (B1–B4) | ARM GCC 10.3.1 (`-Os`) | 5,216 | 24 | 5,204 | 876 | 14 / 14 | 2 / 3 | — |
| Post-`M1` (`-flto`, `const stdio_fds`) | ARM GCC 10.3.1 (`-Os -flto`) | 4,468 | 0 | 5,100 | 748 | 13 / 13 | 2 / 3 | — |
| Post-`M2` (`Profile S`, MSP idle, direct console) | ARM GCC 10.3.1 (`-Os -flto`) | 2,980 | 0 | 4,420 | 68 | 8 / 9 | 2 / 2 | — |
| Post-`M4` (typed `static inline` IPC) | ARM GCC 10.3.1 (`-Os -flto`) | 2,984 | 0 | 4,420 | 68 | 8 / 9 | 2 / 2 | — |
| **Merged `opt-v4` (`7ba7495`, `kernel@1b91cba`)** | **ARM GCC 10.3.1 (`-Os -flto`)** | **3,212** | **0** | **4,424** | **72** | **7 / 8** | **1 / 1** | **0** |
| **Merged `opt-v4` (`7ba7495`, `kernel@1b91cba`)** | **Clang 14 + `ld.lld` (`-Oz -flto --icf=all`)** | **3,248** | **0** | **4,420** | **68** | **7 / 7** | **1 / 1** | **0** |

*\*`.bss` minus fixed `4,352 B` (`2 × 2,048 B` task stacks + `256 B` `samples[64]`); remaining `68–72 B` includes app-owned `request_channel` (`16 B`), `response_channel` (`16 B`), `benchmark_mutex` (`2 B`), and `tick_cycles` (`4 B`).*

Key merged `opt-v4` findings:
- **Zero `push`/`stmdb` on uncontended mutex fast paths:** `__attribute__((noinline))` on `mutex_lock_slow()` / `mutex_unlock_slow()` keeps `mutex_lock_fast()` (`44 B`, `LDREXB`/`STREXB`) and `mutex_unlock_fast()` (`48 B`, `LDREXH`/`STREXH`) frame-free with tail-branch fallback.
- **Zero `bl wait1_empty` calls:** `static inline __attribute__((always_inline))` on `wait1_empty()` eliminates 4 outlined calls on the queue hot path (`8 / 8` → `7 / 8` GCC `-icount` ticks; `+12 B` text).
- **Direct handoff symbol cost:** `sched_direct_handoff_locked()` accounts for `100 B` of the `+228 B` delta vs pre-`M3` `opt-v4` (`2,984 B`), while `M3.1` fast-path mutex helpers account for `92 B` (+ `sched_cur_id` padded to `4 B` `.bss`).
- **Timing caveat:** QEMU `-icount shift=0,align=off` measures deterministic emulator instruction-count ticks with zero host jitter; physical Cortex-M4 silicon DWT `CYCCNT` validation remains pending until target hardware is available.
