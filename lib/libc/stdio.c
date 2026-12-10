#include "config_defaults.h"
#include "stdio.h"
#include "unistd.h"
#include <stdint.h>

#ifndef ENABLE_PRINTF_64
#define ENABLE_PRINTF_64 0
#endif

#if ENABLE_PRINTF_64
typedef uint64_t fmt_uint_t;
typedef int64_t  fmt_sint_t;
#define FMT_TMP_SIZE 21
#else
typedef uint32_t fmt_uint_t;
typedef int32_t  fmt_sint_t;
#define FMT_TMP_SIZE 11
#endif

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
} fmt_out_t;

static void out_char(fmt_out_t *out, char c)
{
    if (out->buf && out->len + 1u < out->cap) {
        out->buf[out->len] = c;
    }
    out->len++;
}

static void out_str(fmt_out_t *out, const char *s, int width, char pad)
{
    if (!s) {
        s = "(null)";
    }
    int slen = 0;
    while (s[slen] != '\0') {
        slen++;
    }
    for (int i = slen; i < width; i++) {
        out_char(out, pad);
    }
    for (int i = 0; i < slen; i++) {
        out_char(out, s[i]);
    }
}

static void out_uint(fmt_out_t *out, fmt_uint_t val, unsigned base, int upper,
                     int neg, int width, char pad)
{
    char tmp[FMT_TMP_SIZE];
    int idx = 0;
    const char hex_a = upper ? 'A' : 'a';

    do {
        unsigned d = (unsigned)(val % base);
        tmp[idx++] = (char)(d < 10u ? '0' + d : hex_a + (d - 10u));
        val /= base;
    } while (val > 0);

    int total = idx + (neg ? 1 : 0);
    if (neg && pad == '0') {
        out_char(out, '-');
        neg = 0;
    }
    for (int i = total; i < width; i++) {
        out_char(out, pad);
    }
    if (neg) {
        out_char(out, '-');
    }
    while (idx > 0) {
        out_char(out, tmp[--idx]);
    }
}

static void out_ptr(fmt_out_t *out, uintptr_t val)
{
    char tmp[sizeof(uintptr_t) * 2u];
    unsigned idx = 0;

    out_char(out, '0');
    out_char(out, 'x');
    do {
        unsigned d = (unsigned)(val & 0xFu);
        tmp[idx++] = (char)(d < 10u ? '0' + d : 'a' + (d - 10u));
        val >>= 4;
    } while (val > 0);
    while (idx > 0) {
        out_char(out, tmp[--idx]);
    }
}

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
    fmt_out_t out = { .buf = buf, .cap = size, .len = 0 };

    while (*fmt != '\0') {
        if (*fmt != '%') {
            out_char(&out, *fmt++);
            continue;
        }
        fmt++;

        char pad = ' ';
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

#if ENABLE_PRINTF_64
        int long_cnt = 0;
        while (*fmt == 'l' && long_cnt < 2) {
            long_cnt++;
            fmt++;
        }
#endif

        switch (*fmt) {
        case 'c':
            out_char(&out, (char)va_arg(args, int));
            break;
        case 's':
            out_str(&out, va_arg(args, const char *), width, ' ');
            break;
        case 'd':
        case 'i': {
#if ENABLE_PRINTF_64
            fmt_sint_t v = (long_cnt == 2) ? (fmt_sint_t)va_arg(args, long long)
                         : (long_cnt == 1) ? (fmt_sint_t)va_arg(args, long)
                                           : (fmt_sint_t)va_arg(args, int);
#else
            fmt_sint_t v = (fmt_sint_t)va_arg(args, int);
#endif
            int neg = v < 0;
            fmt_uint_t uv = neg ? (0u - (fmt_uint_t)v) : (fmt_uint_t)v;
            out_uint(&out, uv, 10u, 0, neg, width, pad);
            break;
        }
        case 'u':
        case 'x':
        case 'X': {
#if ENABLE_PRINTF_64
            fmt_uint_t v = (long_cnt == 2) ? (fmt_uint_t)va_arg(args, unsigned long long)
                         : (long_cnt == 1) ? (fmt_uint_t)va_arg(args, unsigned long)
                                           : (fmt_uint_t)va_arg(args, unsigned int);
#else
            fmt_uint_t v = (fmt_uint_t)va_arg(args, unsigned int);
#endif
            out_uint(&out, v, (*fmt == 'u') ? 10u : 16u, *fmt == 'X', 0, width, pad);
            break;
        }
        case 'p':
            out_ptr(&out, (uintptr_t)va_arg(args, void *));
            break;
        case '%':
            out_char(&out, '%');
            break;
        default:
            out_char(&out, '%');
            if (*fmt != '\0') {
                out_char(&out, *fmt);
            }
            break;
        }
        if (*fmt != '\0') {
            fmt++;
        }
    }

    if (buf && size > 0) {
        size_t term = out.len < size ? out.len : size - 1u;
        buf[term] = '\0';
    }
    return (int)out.len;
}

int os_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int ret = os_vsnprintf(buf, size, fmt, args);
    va_end(args);
    return ret;
}

int os_printf(const char *fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    int len = os_vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);

    size_t write_len = (size_t)len < sizeof(line) ? (size_t)len : sizeof(line) - 1u;
    sys_write(STDOUT_FILENO, line, write_len);
    return len;
}

int os_puts(const char *s)
{
    return os_printf("%s\n", s);
}
