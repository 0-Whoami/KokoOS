/**
 * @file lib/libc/tests/test_printf.c
 * @brief Golden formatting and single-write ordering tests for KokoOS minimal stdio.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Built standalone against lib/libc/src/{stdio,string}.c with host test io_write stub. */
#include "../include/stdio.h"
#include "../include/string.h"

static char   g_cap[512];
static size_t g_cap_len;
static int    g_write_calls;
static size_t g_write_sizes[16];

long io_write(int fd, const void *buf, size_t count);

long io_write(int fd, const void *buf, size_t count)
{
    if (fd != 1) {
        return -9;
    }
    if (g_write_calls < 16) {
        g_write_sizes[g_write_calls] = count;
    }
    g_write_calls++;
    if (g_cap_len + count < sizeof(g_cap)) {
        os_memcpy(g_cap + g_cap_len, buf, count);
        g_cap_len += count;
        g_cap[g_cap_len] = '\0';
    }
    return (long)count;
}

static void reset_capture(void)
{
    g_cap_len     = 0u;
    g_cap[0]      = '\0';
    g_write_calls = 0;
}

#define EXPECT_EQ_INT(a, b)                                                       \
    do {                                                                          \
        int _va = (a);                                                            \
        int _vb = (b);                                                            \
        if (_va != _vb) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %d != %d\n", __FILE__, __LINE__, _va, _vb); \
            return 1;                                                             \
        }                                                                         \
    } while (0)

#define EXPECT_EQ_STR(a, b)                                                       \
    do {                                                                          \
        const char *_sa = (a);                                                    \
        const char *_sb = (b);                                                    \
        if (strcmp(_sa, _sb) != 0) {                                              \
            fprintf(stderr, "FAIL %s:%d: '%s' != '%s'\n", __FILE__, __LINE__, _sa, _sb); \
            return 1;                                                             \
        }                                                                         \
    } while (0)

static const char *volatile g_pct_s = "%s";

int main(void)
{
    char buf[64];

    EXPECT_EQ_INT(os_snprintf(buf, sizeof(buf), "0x%08x", 0xBEEF12u), 10);
    EXPECT_EQ_STR(buf, "0x00beef12");

    EXPECT_EQ_INT(os_snprintf(buf, sizeof(buf), "%8s:%5d:%04d", "hi", -42, -7), 19);
    EXPECT_EQ_STR(buf, "      hi:  -42:-007");

    EXPECT_EQ_INT(os_snprintf(buf, sizeof(buf), "lit%%span %X %u %c", 0xABCDu, 12345u, 'Z'), 21);
    EXPECT_EQ_STR(buf, "lit%span ABCD 12345 Z");

    EXPECT_EQ_INT(os_snprintf(buf, sizeof(buf), "%d", INT32_MIN), 11);
    EXPECT_EQ_STR(buf, "-2147483648");

    EXPECT_EQ_INT(os_snprintf(buf, sizeof(buf), g_pct_s, (const char *)NULL), 6);
    EXPECT_EQ_STR(buf, "(null)");

    /* Truncation returns untruncated character count and always NUL-terminates. */
    char small[5];
    EXPECT_EQ_INT(os_snprintf(small, sizeof(small), "abcdef"), 6);
    EXPECT_EQ_STR(small, "abcd");

    reset_capture();
    EXPECT_EQ_INT(os_printf("count=%d hex=%04x", 7, 0x2Au), 16);
    EXPECT_EQ_STR(g_cap, "count=7 hex=002a");
    EXPECT_EQ_INT(g_write_calls, 1);

    reset_capture();
    EXPECT_EQ_INT(os_puts("hello"), 6);
    EXPECT_EQ_STR(g_cap, "hello\n");
    EXPECT_EQ_INT(g_write_calls, 1);

    fprintf(stdout, "ALL PRINTF TESTS PASSED\n");
    return 0;
}
