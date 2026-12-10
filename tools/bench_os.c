/**
 * @file tools/bench_os.c
 * @brief OS-layer microbenchmark suite for libc memory ops, stdio, SPSC/IPC, and VFS calls.
 */

#include "fcntl.h"
#include "sched.h"
#include "stdio.h"
#include "string.h"
#include "sys/device.h"
#include "sys/init.h"
#include "sys/ipc.h"
#include "sys/spsc.h"
#include "unistd.h"

#include <stdint.h>

#if TARGET_HOST
#include <time.h>
extern int clock_gettime(int clk_id, struct timespec *tp);
#endif

/** @brief Linker-defined start of `.init_2` driver initcall table. */
extern const init_call_t __start_init_2[];
/** @brief Linker-defined end of `.init_2` driver initcall table. */
extern const init_call_t __stop_init_2[];
/** @brief Linker-defined start of `.init_3` filesystem initcall table. */
extern const init_call_t __start_init_3[];
/** @brief Linker-defined end of `.init_3` filesystem initcall table. */
extern const init_call_t __stop_init_3[];

/** @brief Number of timing samples collected per benchmark. */
#define OS_BENCH_SAMPLES 25
/** @brief Warmup rounds executed before recording samples. */
#define OS_BENCH_WARMUP  5

/** @brief Volatile sink preventing dead-code elimination of benchmark outputs. */
static volatile uintptr_t os_bench_sink;

/**
 * @brief Null sink device used to benchmark sys_write() / fd_resolve() without terminal I/O.
 * @param ctx   Unused context pointer.
 * @param buf   Input buffer.
 * @param count Byte count.
 * @return @p count always.
 */
static long null_dev_write(void *ctx, const void *buf, size_t count)
{
    (void)ctx;
    (void)buf;
    os_bench_sink += count;
    return (long)count;
}

DEVICE_DEFINE_SIMPLE("bench-null", NULL, null_dev_write);

/**
 * @brief Returns current monotonic timestamp in nanoseconds (host) or cycles (ARM).
 * @return Monotonic counter value.
 */
static inline uint64_t os_bench_now(void)
{
#if TARGET_HOST
    struct timespec ts;
    clock_gettime(1 /* CLOCK_MONOTONIC */, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#else
    return (uint64_t)arch_tick_now();
#endif
}

/**
 * @brief In-place insertion sort for small sample arrays.
 * @param arr Sample array to sort ascending.
 * @param n   Number of elements.
 */
static void os_sort_u64(uint64_t *arr, size_t n)
{
    for (size_t i = 1; i < n; i++) {
        uint64_t key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = key;
    }
}

/**
 * @brief Reports median, min, p95, and max per-operation latency via host stdout or os_printf.
 * @param name    Benchmark name.
 * @param samples Sample array of elapsed ticks/ns.
 * @param count   Sample count.
 * @param iters   Operations per sample.
 */
static void os_report_stats(const char *name, uint64_t *samples, size_t count, uint32_t iters)
{
    os_sort_u64(samples, count);
    double inv = 1.0 / (double)iters;
    double med = (double)samples[count / 2u] * inv;
    double mn  = (double)samples[0] * inv;
    double p95 = (double)samples[(count * 95u) / 100u] * inv;
    double mx  = (double)samples[count - 1u] * inv;
    os_printf("  %30s med=%6u  min=%6u  p95=%6u  max=%6u ns/op\n",
              name, (unsigned)med, (unsigned)mn, (unsigned)p95, (unsigned)mx);
    (void)p95;
    (void)mx;
}

/** @brief Typed SPSC message channel benchmark instance. */
typedef struct {
    uint32_t seq;
    uint32_t payload[7];
} bench_msg_t;

MSG_CHANNEL_DEFINE(bench_msg_chan_t, bench_msg_t, 16);
SPSC_DEFINE(bench_u32_ring_t, uint32_t, 64);

/**
 * @brief Executes libc, stdio, SPSC/IPC, and VFS benchmarks.
 * @return 0 on completion.
 */
static int bench_os_main(void)
{
    static uint8_t src[4096] __attribute__((aligned(16)));
    static uint8_t dst[4096] __attribute__((aligned(16)));
    static uint8_t ring_buf[1024] __attribute__((aligned(16)));
    uint64_t samples[OS_BENCH_SAMPLES];

    for (size_t i = 0; i < sizeof(src); i++) {
        src[i] = (uint8_t)(i & 0xFFu);
    }

    os_printf("=== KokoOS OS/Libc/IPC Benchmark ===\n");

    /* 1. os_memcpy aligned 64 B and 1024 B */
    const size_t sizes[3] = { 64u, 512u, 4096u };
    const char *mcpy_names[3] = { "os_memcpy_64B_aligned", "os_memcpy_512B_aligned", "os_memcpy_4096B_aligned" };
    const char *mset_names[3] = { "os_memset_64B_aligned", "os_memset_512B_aligned", "os_memset_4096B_aligned" };
    const char *mcmp_names[3] = { "os_memcmp_64B_aligned", "os_memcmp_512B_aligned", "os_memcmp_4096B_aligned" };
    const char *mmov_names[3] = { "os_memmove_64B_overlap", "os_memmove_512B_overlap", "os_memmove_4096B_overlap" };

    for (size_t idx = 0; idx < 3u; idx++) {
        size_t sz = sizes[idx];
        uint32_t iters = (sz <= 64u) ? 4000u : (sz <= 512u ? 1000u : 250u);

        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                os_memcpy(dst, src, sz);
                __asm__ volatile("" : "+m"(dst) :: "memory");
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats(mcpy_names[idx], samples, OS_BENCH_SAMPLES, iters);

        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                os_memset(dst, (int)(i & 0xFFu), sz);
                __asm__ volatile("" : "+m"(dst) :: "memory");
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats(mset_names[idx], samples, OS_BENCH_SAMPLES, iters);

        os_memcpy(dst, src, sz);
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            int acc = 0;
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                acc += os_memcmp(dst, src, sz);
            }
            uint64_t dt = os_bench_now() - t0;
            os_bench_sink += (uintptr_t)acc;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats(mcmp_names[idx], samples, OS_BENCH_SAMPLES, iters);

        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            size_t len = sz - 16u;
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                os_memmove(dst + 8u, dst, len);
                __asm__ volatile("" : "+m"(dst) :: "memory");
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats(mmov_names[idx], samples, OS_BENCH_SAMPLES, iters);
    }

    /* 2. Unaligned os_memcpy 512 B */
    {
        const uint32_t iters = 1000u;
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                os_memcpy(dst + 1u, src + 3u, 512u);
                __asm__ volatile("" : "+m"(dst) :: "memory");
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("os_memcpy_512B_unaligned", samples, OS_BENCH_SAMPLES, iters);
    }

    /* 3. SPSC typed push/pop and byte ring write/read */
    {
        static bench_u32_ring_t rq = SPSC_INIT;
        const uint32_t iters = 4000u;
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            spsc_reset(&rq);
            uint32_t out = 0u;
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                (void)spsc_push(&rq, i);
                (void)spsc_pop(&rq, &out);
                os_bench_sink += out;
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("spsc_u32_push_pop", samples, OS_BENCH_SAMPLES, iters);
    }

    {
        spsc_ring_t br;
        spsc_ring_init(&br, ring_buf, sizeof(ring_buf));
        const uint32_t iters = 2000u;
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                (void)spsc_ring_write(&br, src, 128u);
                (void)spsc_ring_read(&br, dst, 128u);
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("spsc_byte_ring_128B", samples, OS_BENCH_SAMPLES, iters);
    }

    /* 4. IPC copy vs zero-copy */
    {
        static bench_msg_chan_t ch = MSG_CHANNEL_INIT;
        const uint32_t iters = 2000u;
        bench_msg_t msg = { .seq = 1u, .payload = { 1u, 2u, 3u, 4u, 5u, 6u, 7u } };
        bench_msg_t out = { 0 };
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            msg_reset(&ch);
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                msg.seq = i;
                (void)msg_try_send(&ch, msg);
                (void)msg_try_recv(&ch, &out);
                os_bench_sink += out.seq;
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("ipc_copy_send_recv_32B", samples, OS_BENCH_SAMPLES, iters);

        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            msg_reset(&ch);
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                bench_msg_t *w = msg_begin_send(&ch);
                w->seq = i;
                msg_end_send(&ch);
                bench_msg_t *r = msg_begin_recv(&ch);
                os_bench_sink += r->seq;
                msg_end_recv(&ch);
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("ipc_zerocopy_send_recv_32B", samples, OS_BENCH_SAMPLES, iters);
    }

    /* 5. os_snprintf formatting (dec + hex) */
    {
        char line[128];
        const uint32_t iters = 2000u;
        for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
            uint64_t t0 = os_bench_now();
            for (uint32_t i = 0; i < iters; i++) {
                int n = os_snprintf(line, sizeof(line), "id=%u hex=0x%08x msg=%s",
                                    (unsigned)i, (unsigned)(i * 2654435761u), "koko");
                os_bench_sink += (uintptr_t)n;
            }
            uint64_t dt = os_bench_now() - t0;
            if (s >= 0) {
                samples[s] = dt;
            }
        }
        os_report_stats("os_snprintf_dec_hex_str", samples, OS_BENCH_SAMPLES, iters);
    }

    /* 6. VFS sys_write to /dev/bench-null */
    {
        int fd = sys_open("/dev/bench-null", 0);
        if (fd >= 0) {
            const uint32_t iters = 4000u;
            for (int s = -OS_BENCH_WARMUP; s < OS_BENCH_SAMPLES; s++) {
                uint64_t t0 = os_bench_now();
                for (uint32_t i = 0; i < iters; i++) {
                    (void)sys_write(fd, src, 32u);
                }
                uint64_t dt = os_bench_now() - t0;
                if (s >= 0) {
                    samples[s] = dt;
                }
            }
            os_report_stats("vfs_sys_write_32B", samples, OS_BENCH_SAMPLES, iters);
            (void)sys_close(fd);
        }
    }

    return 0;
}

/**
 * @brief Executes all non-NULL initcalls in `[begin, end)`.
 * @param begin Inclusive start of initcall section.
 * @param end   Exclusive end of initcall section.
 */
static void run_init(const init_call_t *begin, const init_call_t *end)
{
    for (const init_call_t *fn = begin; fn < end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

/**
 * @brief Entry point for the standalone OS/libc/IPC benchmark runner.
 * @return 0 on completion.
 */
int main(void)
{
    sched_init();
    run_init(__start_init_2, __stop_init_2);
    run_init(__start_init_3, __stop_init_3);
    return bench_os_main();
}
