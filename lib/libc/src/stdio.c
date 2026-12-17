/**
 * @file lib/libc/stdio.c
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

#if ENABLE_PRINTF_64
/** @brief Unsigned integer type used for formatted numeric conversion. */
typedef uint64_t fmt_uint_t;
/** @brief Signed integer type used for formatted numeric conversion. */
typedef int64_t  fmt_sint_t;
/** @brief Maximum representable value of @ref fmt_uint_t. */
#define FMT_UINT_MAX UINT64_MAX
/** @brief Scratch buffer size in bytes for base-10/16 conversion (20 digits max + margin). */
#define FMT_TMP_SIZE 21
#else
/** @brief Unsigned integer type used for formatted numeric conversion. */
typedef uint32_t fmt_uint_t;
/** @brief Signed integer type used for formatted numeric conversion. */
typedef int32_t  fmt_sint_t;
/** @brief Maximum representable value of @ref fmt_uint_t. */
#define FMT_UINT_MAX UINT32_MAX
/** @brief Scratch buffer size in bytes for base-10/16 conversion (10 digits max + margin). */
#define FMT_TMP_SIZE 11
#endif

/**
 * @brief Output cursor tracking destination writes, streaming flushes, and total length.
 */
typedef struct {
    char  *buf; /**< Destination or streaming chunk buffer (may be NULL if @ref stream_fd < 0). */
    size_t cap; /**< Capacity of @ref buf in bytes. */
    size_t pos; /**< Current write offset within @ref buf when streaming (`stream_fd >= 0`). */
    size_t len; /**< Total number of characters formatted so far (unclamped). */
    int    stream_fd; /**< Target file descriptor for streaming, or `-1` for bounded buffer mode. */
} fmt_out_t;

/**
 * @brief Appends a single character to the output cursor, flushing full chunks when streaming.
 *
 * @param out Output cursor state.
 * @param c   Character to emit.
 */
static void out_char(fmt_out_t *out, char c)
{
    if (out->stream_fd >= 0) {
        out->buf[out->pos++] = c;
        if (out->pos == out->cap) {
            (void)io_write(out->stream_fd, out->buf, out->pos);
            out->pos = 0u;
        }
    } else if (out->buf && out->len + 1u < out->cap) {
        out->buf[out->len] = c;
    }
    out->len++;
}

/**
 * @brief Emits a NUL-terminated string with optional left-padding.
 *
 * @param out   Output cursor state.
 * @param s     String to emit; substitutes `"(null)"` if @c NULL.
 * @param width Minimum field width in characters.
 * @param pad   Leading pad character used when @p s is shorter than @p width.
 */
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

/**
 * @brief Formats an unsigned integer magnitude with optional sign and width padding.
 *
 * Uses bit-shift/mask instead of division when @p base is `16u`.
 *
 * @param out   Output cursor state.
 * @param val   Unsigned magnitude to format.
 * @param base  Numeric radix (typically 10 or 16).
 * @param upper Non-zero to emit uppercase hex digits (`A`-`F`), zero for lowercase.
 * @param neg   Non-zero to prepend a `'-'` sign.
 * @param width Minimum total field width including sign.
 * @param pad   Padding character (`' '` or `'0'`).
 *
 * @note When @p neg is set and @p pad is `'0'`, the `'-'` sign is emitted before
 *       zero-padding; otherwise space-padding precedes the sign.
 */
static void out_uint(fmt_out_t *out, fmt_uint_t val, unsigned base, int upper,
                     int neg, int width, char pad)
{
    char tmp[FMT_TMP_SIZE];
    int idx = 0;
    const char hex_a = upper ? 'A' : 'a';

    if (base == 16u) {
        do {
            unsigned d = (unsigned)(val & 0xFu);
            tmp[idx++] = (char)(d < 10u ? '0' + d : hex_a + (d - 10u));
            val >>= 4;
        } while (val > 0);
    } else {
        do {
            unsigned d = (unsigned)(val % base);
            tmp[idx++] = (char)(d < 10u ? '0' + d : hex_a + (d - 10u));
            val /= base;
        } while (val > 0);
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

/**
 * @brief Formats a pointer value as a `0x`-prefixed lowercase hexadecimal address.
 *
 * @param out Output cursor state.
 * @param val Integer representation of the pointer address.
 */
static void out_ptr(fmt_out_t *out, uintptr_t val)
{
    out_char(out, '0');
    out_char(out, 'x');
#if UINTPTR_MAX <= FMT_UINT_MAX
    out_uint(out, (fmt_uint_t)val, 16u, 0, 0, 0, ' ');
#else
    char tmp[sizeof(uintptr_t) * 2u];
    unsigned idx = 0;

    do {
        unsigned d = (unsigned)(val & 0xFu);
        tmp[idx++] = (char)(d < 10u ? '0' + d : 'a' + (d - 10u));
        val >>= 4;
    } while (val > 0);
    while (idx > 0) {
        out_char(out, tmp[--idx]);
    }
#endif
}

/**
 * @brief Core printf formatter shared by bounded-buffer and streaming outputs.
 *
 * @param out  Initialized output cursor (`flush == NULL` for snprintf, non-NULL for streaming).
 * @param fmt  NUL-terminated format string.
 * @param args Variable argument list matching @p fmt.
 * @return Total number of characters formatted (excluding any NUL terminator).
 */
static int fmt_core(fmt_out_t *out, const char *fmt, va_list args)
{
    while (*fmt != '\0') {
        if (*fmt != '%') {
            out_char(out, *fmt++);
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
#else
        /* Consume a single 'l' modifier on 32-bit targets so %ld/%lu/%lx/%lX/%li work cleanly. */
        if (*fmt == 'l' && fmt[1] != 'l') {
            fmt++;
        }
#endif

        switch (*fmt) {
        case 'c':
            out_char(out, (char)va_arg(args, int));
            break;
        case 's':
            out_str(out, va_arg(args, const char *), width, ' ');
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
            /* Unsigned negation avoids signed overflow on the minimum signed value. */
            fmt_uint_t uv = neg ? (0u - (fmt_uint_t)v) : (fmt_uint_t)v;
            out_uint(out, uv, 10u, 0, neg, width, pad);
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
            out_uint(out, v, (*fmt == 'u') ? 10u : 16u, *fmt == 'X', 0, width, pad);
            break;
        }
        case 'p':
            out_ptr(out, (uintptr_t)va_arg(args, void *));
            break;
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
        /* Always NUL-terminate non-empty destination buffers, even on truncation. */
        size_t term = out->len < out->cap ? out->len : out->cap - 1u;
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
    char line[PRINTF_BUF_SIZE];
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
    if (len > 0u) {
        (void)io_write(IO_STDOUT, s, len);
    }
    (void)io_write(IO_STDOUT, "\n", 1u);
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
