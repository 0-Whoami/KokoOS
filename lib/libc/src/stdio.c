/**
 * @file lib/libc/src/stdio.c
 * @brief Minimal formatted I/O and standard output functions for KokoOS.
 */

#include <kernel/config.h>
#include <os/io.h>
#include "stdio.h"
#include "string.h"
#include <stdint.h>

#ifndef ENABLE_PRINTF_64
/** @brief Fallback disabling 64-bit integer formatting when unconfigured. */
#define ENABLE_PRINTF_64 0
#endif

#ifndef ENABLE_PRINTF_HEX
/** @brief Enables `%x`, `%X`, and `%p` hexadecimal format specifiers. */
#define ENABLE_PRINTF_HEX 1
#endif

#ifndef ENABLE_PRINTF_WIDTH
/** @brief Enables minimum field width and `'0'` zero-padding in printf/snprintf. */
#define ENABLE_PRINTF_WIDTH 1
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

/**
 * @brief Output cursor tracking destination writes, streaming flushes, and total length.
 */
typedef struct {
    char  *buf;       /**< Destination or streaming chunk buffer. */
    size_t cap;       /**< Capacity of `buf` in bytes. */
    size_t pos;       /**< Current buffered offset when streaming (`stream_fd >= 0`). */
    size_t len;       /**< Total formatted character count (unclamped). */
    int    stream_fd; /**< Target fd for streaming, or `-1` for bounded buffer mode. */
} fmt_out_t;

/** @brief Appends a contiguous span of `len` bytes to `out`, batch-copying or flushing chunks. */
static void out_span(fmt_out_t *out, const char *s, size_t len)
{
    if (len == 0u) {
        return;
    }
    out->len += len;

    if (out->stream_fd >= 0) {
        if (out->pos == 0u && len >= out->cap) {
            (void)io_write(out->stream_fd, s, len);
            return;
        }
        while (len > 0u) {
            size_t avail = out->cap - out->pos;
            size_t chunk = (len < avail) ? len : avail;
            os_memcpy(out->buf + out->pos, s, chunk);
            out->pos += chunk;
            s += chunk;
            len -= chunk;
            if (out->pos == out->cap) {
                (void)io_write(out->stream_fd, out->buf, out->cap);
                out->pos = 0u;
            }
        }
    } else if (out->buf && (out->len - len) + 1u < out->cap) {
        size_t start = out->len - len;
        size_t avail = out->cap - 1u - start;
        size_t chunk = (len < avail) ? len : avail;
        os_memcpy(out->buf + start, s, chunk);
    }
}

/** @brief Appends a single character to `out`. */
static void out_char(fmt_out_t *out, char c)
{
    if (out->stream_fd >= 0) {
        out->buf[out->pos++] = c;
        if (out->pos == out->cap) {
            (void)io_write(out->stream_fd, out->buf, out->cap);
            out->pos = 0u;
        }
    } else if (out->buf && out->len + 1u < out->cap) {
        out->buf[out->len] = c;
    }
    out->len++;
}

/** @brief Emits repeated `pad` characters when width exceeds content length. */
static void out_pad(fmt_out_t *out, char pad, int count)
{
#if ENABLE_PRINTF_WIDTH
    for (int i = 0; i < count; i++) {
        out_char(out, pad);
    }
#else
    (void)out;
    (void)pad;
    (void)count;
#endif
}

/** @brief Emits a NUL-terminated string with optional left space-padding. */
static void out_str(fmt_out_t *out, const char *s, int width)
{
    if (!s) {
        s = "(null)";
    }
    size_t slen = os_strlen(s);
    out_pad(out, ' ', width - (int)slen);
    out_span(out, s, slen);
}

/** @brief Formats an unsigned integer magnitude in decimal or hexadecimal. */
static void out_uint(fmt_out_t *out, fmt_uint_t val, unsigned base, int upper,
                     int neg, int width, char pad)
{
    char       tmp[FMT_TMP_SIZE];
    int        idx   = 0;
    const char hex_a = upper ? 'A' : 'a';

#if ENABLE_PRINTF_HEX
    if (base == 16u) {
        do {
            unsigned d = (unsigned)(val & 0xFu);
            tmp[idx++] = (char)(d < 10u ? '0' + d : hex_a + (d - 10u));
            val >>= 4;
        } while (val > 0);
    } else
#else
    (void)base;
    (void)hex_a;
#endif
    {
        do {
            unsigned d = (unsigned)(val % 10u);
            tmp[idx++] = (char)('0' + d);
            val /= 10u;
        } while (val > 0);
    }

#if ENABLE_PRINTF_WIDTH
    int total = idx + (neg ? 1 : 0);
    if (neg && pad == '0') {
        out_char(out, '-');
        neg = 0;
    }
    out_pad(out, pad, width - total);
#else
    (void)width;
    (void)pad;
#endif
    if (neg) {
        out_char(out, '-');
    }
    while (idx > 0) {
        out_char(out, tmp[--idx]);
    }
}

#if ENABLE_PRINTF_HEX
/** @brief Formats a pointer value as a `0x`-prefixed lowercase hexadecimal address. */
static void out_ptr(fmt_out_t *out, uintptr_t val)
{
    out_span(out, "0x", 2u);
#if UINTPTR_MAX <= UINT32_MAX || ENABLE_PRINTF_64
    out_uint(out, (fmt_uint_t)val, 16u, 0, 0, 0, ' ');
#else
    char     tmp[sizeof(uintptr_t) * 2u];
    unsigned idx = 0u;
    do {
        unsigned d = (unsigned)(val & 0xFu);
        tmp[idx++] = (char)(d < 10u ? '0' + d : 'a' + (d - 10u));
        val >>= 4;
    } while (val > 0u);
    while (idx > 0u) {
        out_char(out, tmp[--idx]);
    }
#endif
}
#endif

/** @brief Core formatter shared by bounded-buffer `vsnprintf` and streaming `printf`. */
static int fmt_core(fmt_out_t *out, const char *fmt, va_list args)
{
    while (*fmt != '\0') {
        const char *lit = fmt;
        while (*fmt != '\0' && *fmt != '%') {
            fmt++;
        }
        if (fmt > lit) {
            out_span(out, lit, (size_t)(fmt - lit));
            continue;
        }
        fmt++;

        char pad   = ' ';
        int  width = 0;
#if ENABLE_PRINTF_WIDTH
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
#else
        if (*fmt == '0') {
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            fmt++;
        }
#endif

#if ENABLE_PRINTF_64
        int long_cnt = 0;
        while (*fmt == 'l' && long_cnt < 2) {
            long_cnt++;
            fmt++;
        }
#else
        if (*fmt == 'l' && fmt[1] != 'l') {
            fmt++;
        }
#endif

        switch (*fmt) {
        case 'c':
            out_char(out, (char)va_arg(args, int));
            break;
        case 's':
            out_str(out, va_arg(args, const char *), width);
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
            int        neg = v < 0;
            fmt_uint_t uv  = neg ? (0u - (fmt_uint_t)v) : (fmt_uint_t)v;
            out_uint(out, uv, 10u, 0, neg, width, pad);
            break;
        }
        case 'u':
#if ENABLE_PRINTF_HEX
        case 'x':
        case 'X':
#endif
        {
#if ENABLE_PRINTF_64
            fmt_uint_t v = (long_cnt == 2) ? (fmt_uint_t)va_arg(args, unsigned long long)
                         : (long_cnt == 1) ? (fmt_uint_t)va_arg(args, unsigned long)
                                           : (fmt_uint_t)va_arg(args, unsigned int);
#else
            fmt_uint_t v = (fmt_uint_t)va_arg(args, unsigned int);
#endif
            out_uint(out, v, (*fmt == 'u') ? 10u : 16u, *fmt == 'X', 0, width, pad);
            break;
        }
#if ENABLE_PRINTF_HEX
        case 'p':
            out_ptr(out, (uintptr_t)va_arg(args, void *));
            break;
#endif
        case '%':
            out_char(out, '%');
            break;
        default:
            out_char(out, '%');
            if (*fmt != '\0') {
                out_char(out, *fmt);
            }
            break;
        }
        if (*fmt != '\0') {
            fmt++;
        }
    }

    if (out->stream_fd >= 0) {
        if (out->pos > 0u) {
            (void)io_write(out->stream_fd, out->buf, out->pos);
            out->pos = 0u;
        }
    } else if (out->buf && out->cap > 0u) {
        size_t term    = out->len < out->cap ? out->len : out->cap - 1u;
        out->buf[term] = '\0';
    }
    return (int)out->len;
}

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
    fmt_out_t out = {
        .buf       = buf,
        .cap       = size,
        .pos       = 0u,
        .len       = 0u,
        .stream_fd = -1,
    };
    return fmt_core(&out, fmt, args);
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
    char      line[PRINTF_BUF_SIZE];
    fmt_out_t out = {
        .buf       = line,
        .cap       = sizeof(line),
        .pos       = 0u,
        .len       = 0u,
        .stream_fd = IO_STDOUT,
    };
    va_list args;
    va_start(args, fmt);
    int len = fmt_core(&out, fmt, args);
    va_end(args);
    return len;
}

int os_puts(const char *s)
{
    if (!s) {
        s = "(null)";
    }
    size_t len = os_strlen(s);
    if (len + 1u <= (size_t)PRINTF_BUF_SIZE) {
        char line[PRINTF_BUF_SIZE];
        if (len > 0u) {
            os_memcpy(line, s, len);
        }
        line[len] = '\n';
        (void)io_write(IO_STDOUT, line, len + 1u);
    } else {
        if (len > 0u) {
            (void)io_write(IO_STDOUT, s, len);
        }
        (void)io_write(IO_STDOUT, "\n", 1u);
    }
    return (int)(len + 1u);
}

#if !ENABLE_DEVFS
/* Weak fallback when devfs/tty are omitted (e.g. minimal LIBS=libc SDK consumer builds). */
__attribute__((weak)) long io_write(int fd, const void *buf, size_t count)
{
    (void)fd;
    (void)buf;
    return (long)count;
}
#endif
