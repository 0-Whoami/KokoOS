#include "stdio.h"
#include "unistd.h"
#include <stdint.h>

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

static void out_uint(fmt_out_t *out, uint64_t val, unsigned base, int upper,
                     int neg, int width, char pad)
{
    static const char lower_hex[] = "0123456789abcdef";
    static const char upper_hex[] = "0123456789ABCDEF";
    const char *digits = upper ? upper_hex : lower_hex;

    char tmp[24];
    int idx = 0;
    if (val == 0) {
        tmp[idx++] = '0';
    } else {
        while (val > 0) {
            tmp[idx++] = digits[val % base];
            val /= base;
        }
    }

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

        int is_long = 0;
        if (*fmt == 'l') {
            is_long = 1;
            fmt++;
        }

        switch (*fmt) {
        case 'c':
            out_char(&out, (char)va_arg(args, int));
            break;
        case 's':
            out_str(&out, va_arg(args, const char *), width, ' ');
            break;
        case 'd':
        case 'i': {
            int64_t v = is_long ? va_arg(args, long) : (int64_t)va_arg(args, int);
            int neg = v < 0;
            uint64_t uv = neg ? (uint64_t)(-v) : (uint64_t)v;
            out_uint(&out, uv, 10u, 0, neg, width, pad);
            break;
        }
        case 'u': {
            uint64_t v = is_long ? va_arg(args, unsigned long)
                                 : (uint64_t)va_arg(args, unsigned int);
            out_uint(&out, v, 10u, 0, 0, width, pad);
            break;
        }
        case 'x':
        case 'X': {
            uint64_t v = is_long ? va_arg(args, unsigned long)
                                 : (uint64_t)va_arg(args, unsigned int);
            out_uint(&out, v, 16u, *fmt == 'X', 0, width, pad);
            break;
        }
        case 'p': {
            uintptr_t p = (uintptr_t)va_arg(args, void *);
            out_str(&out, "0x", 0, ' ');
            out_uint(&out, (uint64_t)p, 16u, 0, 0, 0, '0');
            break;
        }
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
    return os_printf("%s\n", s ? s : "(null)");
}
