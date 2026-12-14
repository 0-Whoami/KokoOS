/**
 * @file tools/bench_platform.c
 * @brief Host libc baseline for KokoOS performance comparisons.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define BENCH_SAMPLES 25u
#define BENCH_WARMUP  5u
#define BENCH_ITERS   10000u

static volatile uintptr_t bench_sink;
static void *(*volatile bench_memcpy)(void *, const void *, size_t) = memcpy;
static void *(*volatile bench_memset)(void *, int, size_t) = memset;
static void *(*volatile bench_memmove)(void *, const void *, size_t) = memmove;
static int (*volatile bench_memcmp)(const void *, const void *, size_t) = memcmp;

static uint64_t bench_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void sort(uint64_t *values, size_t count)
{
    for (size_t i = 1u; i < count; i++) {
        uint64_t value = values[i];
        size_t j = i;
        while (j > 0u && values[j - 1u] > value) {
            values[j] = values[j - 1u];
            j--;
        }
        values[j] = value;
    }
}

static void report(const char *name, uint64_t *samples)
{
    sort(samples, BENCH_SAMPLES);
    printf("%s\t%.2f\n", name,
           (double)samples[BENCH_SAMPLES / 2u] / (double)BENCH_ITERS);
}

static void bench_copy(const char *name, size_t size)
{
    uint8_t src[4096];
    uint8_t dst[4096];
    uint64_t samples[BENCH_SAMPLES];
    memset(src, 0x5a, sizeof(src));

    for (size_t round = 0u; round < BENCH_WARMUP + BENCH_SAMPLES; round++) {
        uint64_t start = bench_now();
        for (uint32_t i = 0u; i < BENCH_ITERS; i++) {
            bench_sink += (uintptr_t)bench_memcpy(dst, src, size);
        }
        if (round >= BENCH_WARMUP) {
            samples[round - BENCH_WARMUP] = bench_now() - start;
        }
    }
    report(name, samples);
}

static void bench_fill(const char *name, size_t size)
{
    uint8_t dst[4096];
    uint64_t samples[BENCH_SAMPLES];

    for (size_t round = 0u; round < BENCH_WARMUP + BENCH_SAMPLES; round++) {
        uint64_t start = bench_now();
        for (uint32_t i = 0u; i < BENCH_ITERS; i++) {
            bench_sink += (uintptr_t)bench_memset(dst, 0x5a, size);
        }
        if (round >= BENCH_WARMUP) {
            samples[round - BENCH_WARMUP] = bench_now() - start;
        }
    }
    report(name, samples);
}

static void bench_compare(const char *name, size_t size)
{
    uint8_t a[4096];
    uint8_t b[4096];
    uint64_t samples[BENCH_SAMPLES];
    memset(a, 0x5a, sizeof(a));
    memset(b, 0x5a, sizeof(b));

    for (size_t round = 0u; round < BENCH_WARMUP + BENCH_SAMPLES; round++) {
        uint64_t start = bench_now();
        for (uint32_t i = 0u; i < BENCH_ITERS; i++) {
            bench_sink += (uintptr_t)bench_memcmp(a, b, size);
        }
        if (round >= BENCH_WARMUP) {
            samples[round - BENCH_WARMUP] = bench_now() - start;
        }
    }
    report(name, samples);
}

static void bench_move(const char *name, size_t size)
{
    uint8_t data[4096];
    uint64_t samples[BENCH_SAMPLES];
    memset(data, 0x5a, sizeof(data));

    for (size_t round = 0u; round < BENCH_WARMUP + BENCH_SAMPLES; round++) {
        uint64_t start = bench_now();
        for (uint32_t i = 0u; i < BENCH_ITERS; i++) {
            bench_sink += (uintptr_t)bench_memmove(data + 1u, data, size);
        }
        if (round >= BENCH_WARMUP) {
            samples[round - BENCH_WARMUP] = bench_now() - start;
        }
    }
    report(name, samples);
}

int main(void)
{
    bench_copy("os_memcpy_64B_aligned", 64u);
    bench_fill("os_memset_64B_aligned", 64u);
    bench_compare("os_memcmp_64B_aligned", 64u);
    bench_move("os_memmove_64B_overlap", 64u);
    bench_copy("os_memcpy_512B_aligned", 512u);
    bench_fill("os_memset_512B_aligned", 512u);
    bench_compare("os_memcmp_512B_aligned", 512u);
    bench_move("os_memmove_512B_overlap", 512u);
    bench_copy("os_memcpy_4096B_aligned", 4096u);
    bench_fill("os_memset_4096B_aligned", 4096u);
    bench_compare("os_memcmp_4096B_aligned", 4096u);
    bench_move("os_memmove_4096B_overlap", 4096u);
    return 0;
}
